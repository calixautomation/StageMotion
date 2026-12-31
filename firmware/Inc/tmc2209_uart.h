#ifndef TMC2209_UART_H
#define TMC2209_UART_H

#include <stdint.h>
#include <stddef.h>
#include "tmc2209.h"

tmc2209_result_t tmc2209_uart_tx(
    void *uart,
    const uint8_t *data,
    size_t length,
    uint32_t timeout_ms
);

tmc2209_result_t tmc2209_uart_rx(
    void *uart,
    uint8_t *byte,
    uint32_t timeout_ms
);

uint32_t tmc2209_uart_now_ms(void);


#endif