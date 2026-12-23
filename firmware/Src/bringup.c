#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "step_bench.h"

static bool trigger_ready(void)
{
    static bool initialized;
    if (initialized) return true;
    if (HAL_RCC_GetPCLK2Freq() != 170000000U) return false;
    __HAL_RCC_HRTIM1_CLK_ENABLE();
    __HAL_RCC_HRTIM1_FORCE_RESET();
    __HAL_RCC_HRTIM1_RELEASE_RESET();
    HRTIM1->sCommonRegs.DLLCR = HRTIM_DLLCR_CAL;
    uint32_t start = HAL_GetTick();
    while (!(HRTIM1->sCommonRegs.ISR & HRTIM_ISR_DLLRDY)) {
        if (HAL_GetTick() - start >= 10U) return false;
    }

    /* RM0440: CK_PSC=7, 170 MHz / 4. Retriggerable single shot,
     * no free-running counter. CMP3 occurs long after STEP falls. */
    HRTIM_Timerx_TypeDef *a = &HRTIM1->sTimerxRegs[0];
    a->TIMxCR = HRTIM_TIMCR_CK_PSC | HRTIM_TIMCR_RETRIG;
    a->PERxR = 51000U;
    a->CMP1xR = 850U;    /* 20 us direction setup */
    a->CMP2xR = 1275U;   /* 10 us high */
    a->CMP3xR = 42500U;  /* 1 ms plus interrupt latency between shots */
    a->SETx1R = HRTIM_SET1R_CMP1;
    a->RSTx1R = HRTIM_RST1R_CMP2;
    a->TIMxICR = HRTIM_TIMICR_CMP3C;
    a->TIMxDIER = HRTIM_TIMDIER_CMP3IE;
    HAL_NVIC_SetPriority(HRTIM1_TIMA_IRQn, 4, 0);
    HAL_NVIC_EnableIRQ(HRTIM1_TIMA_IRQn);

    GPIO_InitTypeDef pin = { .Pin = GPIO_PIN_9, .Mode = GPIO_MODE_OUTPUT_PP,
        .Pull = GPIO_PULLDOWN, .Speed = GPIO_SPEED_FREQ_LOW };
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, GPIO_PIN_RESET);
    HAL_GPIO_Init(GPIOA, &pin);
    pin.Pin = GPIO_PIN_8;
    pin.Mode = GPIO_MODE_AF_PP;
    pin.Alternate = GPIO_AF13_HRTIM1;
    HAL_GPIO_Init(GPIOA, &pin);
    HRTIM1->sMasterRegs.MCR |= HRTIM_MCR_TACEN;
    HRTIM1->sCommonRegs.OENR = HRTIM_OENR_TA1OEN;
    initialized = true;
    return true;
}

static void set_direction(bool positive)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, positive ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void trigger_shot(void)
{
    HRTIM1->sCommonRegs.CR2 = HRTIM_CR2_TARST;
}

void HRTIM1_TIMA_IRQHandler(void)
{
    HRTIM_Timerx_TypeDef *a = &HRTIM1->sTimerxRegs[0];
    if (a->TIMxISR & HRTIM_TIMISR_CMP3) {
        a->TIMxICR = HRTIM_TIMICR_CMP3C;
        shot_complete();
        __DSB();
    }
}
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
