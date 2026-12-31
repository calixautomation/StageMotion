#ifndef FAKE_UART_H
#define FAKE_UART_H

#include <stdint.h>
#include <stddef.h>

#define FAKE_UART_BUFFER_SIZE 64U

typedef struct {
    uint8_t tx_buffer[FAKE_UART_BUFFER_SIZE];
    size_t tx_length;
    uint32_t tx_calls; 
    
    uint8_t rx_buffer[FAKE_UART_BUFFER_SIZE];
    size_t rx_length;
    size_t rx_index;
    uint32_t rx_calls; 
    uint32_t rx_delay_ms;
} fake_uart_t;

void fake_uart_reset(fake_uart_t *uart);
void fake_uart_load_rx(
    fake_uart_t *uart,
    const uint8_t *data,
    size_t length);

#endif