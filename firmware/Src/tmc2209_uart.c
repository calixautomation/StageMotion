#include "tmc2209_uart.h"
#include "stm32g4xx_hal.h"

static tmc2209_result_t map_hal_status(HAL_StatusTypeDef status)
{
    switch (status)
    {
        case HAL_OK:
            return TMC2209_OK;

        case HAL_TIMEOUT:
            return TMC2209_TIMEOUT;

        case HAL_BUSY:
        case HAL_ERROR:
        default:
            return TMC2209_UART_ERROR;
    }
}

tmc2209_result_t tmc2209_uart_tx(
    void *uart,
    const uint8_t *data,
    size_t length,
    uint32_t timeout_ms)
{
    UART_HandleTypeDef *huart = uart;

    if (huart == NULL || data == NULL ||
        length == 0 || length > UINT16_MAX)
        return TMC2209_INVALID_ARGUMENT;

    // Discard stale data from previous transactions
    __HAL_UART_SEND_REQ(huart, UART_RXDATA_FLUSH_REQUEST);

    // Clear previous UART error flags
    __HAL_UART_CLEAR_FLAG(huart,
                          UART_CLEAR_OREF |
                          UART_CLEAR_FEF  |
                          UART_CLEAR_NEF  |
                          UART_CLEAR_PEF);

    HAL_StatusTypeDef status = HAL_UART_Transmit(
        huart,
        data,
        (uint16_t)length,
        timeout_ms
    );

    return map_hal_status(status);
}

tmc2209_result_t tmc2209_uart_rx(
    void *uart,
    uint8_t *byte,
    uint32_t timeout_ms)
{
    UART_HandleTypeDef *huart = uart;

    if (huart == NULL || byte == NULL)
        return TMC2209_INVALID_ARGUMENT;

    uint8_t received_byte;

    HAL_StatusTypeDef status = HAL_UART_Receive(
        huart,
        &received_byte,
        1U,
        timeout_ms
    );

    uint32_t errors = huart->Instance->ISR &
        (USART_ISR_ORE |
         USART_ISR_FE  |
         USART_ISR_NE  |
         USART_ISR_PE);

    if (errors != 0U)
    {
        __HAL_UART_CLEAR_FLAG(huart,
                              UART_CLEAR_OREF |
                              UART_CLEAR_FEF  |
                              UART_CLEAR_NEF  |
                              UART_CLEAR_PEF);

        return TMC2209_UART_ERROR;
    }

    if (status != HAL_OK)
        return map_hal_status(status);

    *byte = received_byte;

    return TMC2209_OK;
}

uint32_t tmc2209_uart_now_ms(void)
{
    return HAL_GetTick();
}