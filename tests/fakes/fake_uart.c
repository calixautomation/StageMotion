#include "fake_uart.h"
#include "tmc2209_uart.h"
#include <string.h>
#include <assert.h>

static uint32_t simulated_time_ms;

void fake_uart_reset(fake_uart_t *uart)
{
    assert(uart != NULL);

    memset(uart, 0, sizeof(*uart));
    simulated_time_ms = 0;
}

void fake_uart_load_rx(fake_uart_t *uart,
                       const uint8_t *data,
                       size_t length)
{
    assert(uart != NULL);
    assert(data != NULL || length == 0);
    assert(length <= sizeof(uart->rx_buffer));

    if (length > 0)
        memcpy(uart->rx_buffer, data, length);

    uart->rx_length = length;
    uart->rx_index = 0;
}

tmc2209_result_t tmc2209_uart_tx(
    void *uart,
    const uint8_t *data,
    size_t length,
    uint32_t timeout_ms)
{
    fake_uart_t *fake = uart;

    // Simulate instantaneous transmission
    (void)timeout_ms;

    if (fake == NULL || data == NULL || length == 0)
        return TMC2209_INVALID_ARGUMENT;

    fake->tx_calls++;

    // Check remaining buffer capacity
    if (length > sizeof(fake->tx_buffer) - fake->tx_length)
        return TMC2209_UART_ERROR;

    // Append transmitted bytes to the capture buffer
    memcpy(fake->tx_buffer + fake->tx_length, data, length);

    fake->tx_length += length;

    return TMC2209_OK;
}

tmc2209_result_t tmc2209_uart_rx(
    void *uart,
    uint8_t *byte,
    uint32_t timeout_ms)
{
    fake_uart_t *fake = uart;

    if (fake == NULL || byte == NULL)
        return TMC2209_INVALID_ARGUMENT;

    fake->rx_calls++;

    // Simulate silence when no response bytes remain
    if (fake->rx_index >= fake->rx_length) {
        simulated_time_ms += timeout_ms;
        return TMC2209_TIMEOUT;
    }

    // Simulate a response arriving too late
    if (fake->rx_delay_ms > timeout_ms) {
        simulated_time_ms += timeout_ms;
        return TMC2209_TIMEOUT;
    }

    // Advance simulated time by the reception delay
    simulated_time_ms += fake->rx_delay_ms;

    // Return the next available byte
    *byte = fake->rx_buffer[fake->rx_index];

    fake->rx_index++;

    return TMC2209_OK;
}

uint32_t tmc2209_uart_now_ms(void)
{
    return simulated_time_ms;
}