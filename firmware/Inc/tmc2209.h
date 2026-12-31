#ifndef TMC2209_H
#define TMC2209_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    TMC2209_OK = 0,
    TMC2209_INVALID_ARGUMENT,
    TMC2209_TIMEOUT,
    TMC2209_INVALID_FRAME,
    TMC2209_CRC_ERROR,
    TMC2209_VERSION_MISMATCH,
    TMC2209_UART_ERROR
} tmc2209_result_t;

typedef struct {
    void *uart;
    uint8_t slave_address;
    uint32_t timeout_ms;
} tmc2209_config_t;

typedef struct {
    tmc2209_config_t config;
} tmc2209_t;

tmc2209_result_t tmc2209_init(tmc2209_t *dev,
                              const tmc2209_config_t *cfg);

tmc2209_result_t tmc2209_read_reg(tmc2209_t *dev,
                                  uint8_t reg,
                                  uint32_t *value);

tmc2209_result_t tmc2209_probe(tmc2209_t *dev,
                               uint32_t *ioin);




#endif