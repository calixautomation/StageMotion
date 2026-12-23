#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "console.h"

static UART_HandleTypeDef serial;
static QueueHandle_t rx;
static volatile bool dropped;
static TaskHandle_t console_handle, led_handle;

void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    Error_Handler();
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    taskDISABLE_INTERRUPTS();
    Error_Handler();
}

static uint32_t stack_left(TaskHandle_t task)
{
    return uxTaskGetStackHighWaterMark(task) * sizeof(StackType_t);
}

static void snapshot(Report kind, uint32_t values[3])
{
    if (kind == REPORT_MEMORY) {
        values[0] = configTOTAL_HEAP_SIZE;
        values[1] = xPortGetFreeHeapSize();
        values[2] = xPortGetMinimumEverFreeHeapSize();
    } else if (kind == REPORT_STACKS) {
        values[0] = stack_left(console_handle);
        values[1] = stack_left(led_handle);
        values[2] = stack_left(xTaskGetIdleTaskHandle());
    } else {
        values[0] = HAL_RCC_GetHCLKFreq();
        values[1] = xTaskGetTickCount(); /* 1 kHz, wraps after ~49.7 days */
        values[2] = dropped;
    }
}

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

void start_board(void)
{
    if (HAL_RCC_GetHCLKFreq() != configCPU_CLOCK_HZ ||
        HAL_RCC_GetPCLK1Freq() != configCPU_CLOCK_HZ) Error_Handler();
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
    if (!rx || xTaskCreate(console_task, "console", 512, NULL, 2, &console_handle) != pdPASS ||
        xTaskCreate(heartbeat, "led", 256, NULL, 1, &led_handle) != pdPASS) Error_Handler();
    vTaskStartScheduler();
    Error_Handler();
}
