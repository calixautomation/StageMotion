#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "console.h"
#include "tmc2209.h"

#define DRIVER_ENN_PORT    GPIOA
#define DRIVER_ENN_PIN     GPIO_PIN_9

#define DRIVER_DIR_PORT    GPIOA
#define DRIVER_DIR_PIN     GPIO_PIN_8

#define DRIVER_STEP_PORT   GPIOB
#define DRIVER_STEP_PIN    GPIO_PIN_10

#define DRIVER_UART_PORT   GPIOC
#define DRIVER_TX_PIN      GPIO_PIN_4
#define DRIVER_RX_PIN      GPIO_PIN_5

#define DRIVER_BAUD_RATE   115200U
#define DRIVER_SLAVE_ADDRESS  0U
#define DRIVER_TIMEOUT_MS     10U

static UART_HandleTypeDef serial;
static UART_HandleTypeDef driver_uart;
static QueueHandle_t rx;
static volatile bool dropped;
static volatile HAL_StatusTypeDef driver_uart_status;

static tmc2209_t driver;
static volatile tmc2209_result_t probe_result;
static volatile uint32_t probe_ioin;
static volatile uint8_t probe_version;
static volatile uint32_t probe_elapsed_ms;
static volatile uint8_t probe_complete;

void LPUART1_IRQHandler(void)
{
    BaseType_t wake = pdFALSE;
    uint32_t flags = LPUART1->ISR;
    uint32_t errors = flags & (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE | USART_ISR_PE);
    if (errors)
        LPUART1->ICR = USART_ICR_ORECF | USART_ICR_NECF | USART_ICR_FECF | USART_ICR_PECF;
    if (flags & USART_ISR_RXNE_RXFNE) {
        uint16_t ch = LPUART1->RDR & 0xffU;
        if (errors || dropped) ch |= 0x100U;
        dropped = xQueueSendFromISR(rx, &ch, &wake) != pdPASS;
    } else if (errors) {
        dropped = true;
    }
    portYIELD_FROM_ISR(wake);
}

static void console_task(void *arg)
{
    (void)arg;
    Line line = {0};
    uint16_t ch;
    HAL_NVIC_SetPriority(LPUART1_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(LPUART1_IRQn);
    __HAL_UART_ENABLE_IT(&serial, UART_IT_RXNE);
    for (;;) {
        if (xQueueReceive(rx, &ch, portMAX_DELAY) != pdPASS) continue;
        const char *reply = consume(&line, ch);
        if (reply && HAL_UART_Transmit(&serial, (uint8_t *)reply, strlen(reply), 50) != HAL_OK)
            Error_Handler();
    }
}

static void heartbeat(void *arg)
{
    (void)arg;
    for (;;) {
        HAL_GPIO_TogglePin(LED2_GPIO_PORT, LED2_PIN);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

static void driver_gpio_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    // Preload safe output levels before enabling output mode
    HAL_GPIO_WritePin(DRIVER_ENN_PORT,
                      DRIVER_ENN_PIN,
                      GPIO_PIN_SET);

    HAL_GPIO_WritePin(DRIVER_STEP_PORT,
                      DRIVER_STEP_PIN,
                      GPIO_PIN_RESET);

    HAL_GPIO_WritePin(DRIVER_DIR_PORT,
                      DRIVER_DIR_PIN,
                      GPIO_PIN_RESET);

    GPIO_InitTypeDef pins = {
        .Mode = GPIO_MODE_OUTPUT_PP,
        .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW
    };

    // Configure driver enable
    pins.Pin = DRIVER_ENN_PIN;
    HAL_GPIO_Init(DRIVER_ENN_PORT, &pins);

    // Configure STEP
    pins.Pin = DRIVER_STEP_PIN;
    HAL_GPIO_Init(DRIVER_STEP_PORT, &pins);

    // Configure direction
    pins.Pin = DRIVER_DIR_PIN;
    HAL_GPIO_Init(DRIVER_DIR_PORT, &pins);
}

static HAL_StatusTypeDef driver_uart_init(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    GPIO_InitTypeDef pins = {
        .Pin = DRIVER_TX_PIN | DRIVER_RX_PIN,
        .Mode = GPIO_MODE_AF_PP,
        .Pull = GPIO_PULLUP,
        .Speed = GPIO_SPEED_FREQ_LOW,
        .Alternate = GPIO_AF7_USART1
    };

    HAL_GPIO_Init(DRIVER_UART_PORT, &pins);

    driver_uart.Instance = USART1;

    driver_uart.Init.BaudRate = DRIVER_BAUD_RATE;
    driver_uart.Init.WordLength = UART_WORDLENGTH_8B;
    driver_uart.Init.StopBits = UART_STOPBITS_1;
    driver_uart.Init.Parity = UART_PARITY_NONE;
    driver_uart.Init.Mode = UART_MODE_TX_RX;
    driver_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    driver_uart.Init.OverSampling = UART_OVERSAMPLING_16;
    driver_uart.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    driver_uart.Init.ClockPrescaler = UART_PRESCALER_DIV1;

    driver_uart.AdvancedInit.AdvFeatureInit =
        UART_ADVFEATURE_NO_INIT;

    HAL_StatusTypeDef status = HAL_UART_Init(&driver_uart);

    if (status != HAL_OK)
        return status;

    // Enable hardware FIFO for UART echo reception
    return HAL_UARTEx_EnableFifoMode(&driver_uart);
}

static void driver_probe_once(void)
{
    uint32_t raw_ioin = 0;

    probe_complete = 0;

    uint32_t start_ms = HAL_GetTick();

    const tmc2209_config_t cfg = {
        .uart = &driver_uart,
        .slave_address = DRIVER_SLAVE_ADDRESS,
        .timeout_ms = DRIVER_TIMEOUT_MS
    };

    tmc2209_result_t result;

    // Verify that USART1 initialized successfully
    if (driver_uart_status != HAL_OK)
    {
        result = TMC2209_UART_ERROR;
    }
    else
    {
        result = tmc2209_init(&driver, &cfg);

        if (result == TMC2209_OK)
            result = tmc2209_probe(&driver, &raw_ioin);
    }

    probe_elapsed_ms = HAL_GetTick() - start_ms;

    // Publish register information only on success
    if (result == TMC2209_OK)
    {
        probe_ioin = raw_ioin;
        probe_version = (uint8_t)(raw_ioin >> 24);
    }

    probe_result = result;
    probe_complete = 1;
}

void start_board(void)
{
    if (HAL_RCC_GetHCLKFreq() != configCPU_CLOCK_HZ ||
        HAL_RCC_GetPCLK1Freq() != configCPU_CLOCK_HZ) 
    Error_Handler();

    driver_gpio_init();
    driver_uart_status = driver_uart_init();

    driver_probe_once();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_LPUART1_CLK_ENABLE();
    GPIO_InitTypeDef pins = {
        .Pin = GPIO_PIN_2 | GPIO_PIN_3, .Mode = GPIO_MODE_AF_PP,
        .Pull = GPIO_PULLUP, .Speed = GPIO_SPEED_FREQ_LOW, .Alternate = GPIO_AF12_LPUART1
    };
    HAL_GPIO_Init(GPIOA, &pins);
    serial.Instance = LPUART1;
    serial.Init.BaudRate = 115200;
    serial.Init.WordLength = UART_WORDLENGTH_8B;
    serial.Init.StopBits = UART_STOPBITS_1;
    serial.Init.Parity = UART_PARITY_NONE;
    serial.Init.Mode = UART_MODE_TX_RX;
    serial.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    if (HAL_UART_Init(&serial) != HAL_OK) Error_Handler();
    rx = xQueueCreate(128, sizeof(uint16_t));
    if (!rx || xTaskCreate(console_task, "console", 512, NULL, 2, NULL) != pdPASS ||
        xTaskCreate(heartbeat, "led", 256, NULL, 1, NULL) != pdPASS) Error_Handler();
    vTaskStartScheduler();
    Error_Handler();
}
