#include "tmc2209.h"
#include "tmc2209_uart.h"
#include <stddef.h>
#include <string.h>

#define TMC2209_SYNC          0x05U
#define TMC2209_REG_MASK      0x7FU
#define TMC2209_REQUEST_SIZE  4U
#define TMC2209_RESPONSE_SIZE 8U
#define TMC2209_MASTER_ADDRESS 0xFFU
#define TMC2209_REG_IOIN       0x06U
#define TMC2209_VERSION        0x21U
#define TMC2209_VERSION_SHIFT  24U

static uint8_t tmc2209_crc8(const uint8_t *data, size_t length)
{
    uint8_t crc = 0;
    for (size_t i = 0; i < length; i++)
    {
        uint8_t current_byte = data[i];
        // Process eight individual bits
        for(uint8_t bit = 0; bit < 8; bit++)
        {
            if ((crc >> 7) ^ (current_byte & 0x01))
                crc = (crc << 1) ^ 0x07;
            else
                crc <<= 1;
            current_byte >>= 1;
        }
    }
    return crc;
}

static tmc2209_result_t read_byte_bounded(
    tmc2209_t *dev,
    uint8_t *byte,
    uint32_t start_ms)
{
    uint32_t elapsed_ms = tmc2209_uart_now_ms() - start_ms;

    if (elapsed_ms >= dev->config.timeout_ms)
        return TMC2209_TIMEOUT;

    uint32_t remaining_ms = dev->config.timeout_ms - elapsed_ms;

    return tmc2209_uart_rx(
        dev->config.uart,
        byte,
        remaining_ms
    );
}

static tmc2209_result_t receive_response(
    tmc2209_t *dev,
    const uint8_t *request,
    uint8_t *response,
    uint32_t start_ms)
{
    size_t received = 0;
    tmc2209_result_t result;

    // Receive enough bytes to identify a local echo
    while (received < TMC2209_REQUEST_SIZE)
    {
        result = read_byte_bounded(
            dev, &response[received], start_ms);

        if (result != TMC2209_OK)
        {
            if (result == TMC2209_TIMEOUT && received > 0)
                return TMC2209_INVALID_FRAME;

            return result;
        }

        received++;
    }

    // Discard an exact copy of the transmitted request
    if (memcmp(response, request, TMC2209_REQUEST_SIZE) == 0)
        received = 0;

    // Receive the remaining response bytes
    while (received < TMC2209_RESPONSE_SIZE)
    {
        result = read_byte_bounded(
            dev, &response[received], start_ms);

        if (result != TMC2209_OK)
        {
            if (result == TMC2209_TIMEOUT && received > 0)
                return TMC2209_INVALID_FRAME;

            return result;
        }

        received++;
    }

    return TMC2209_OK;
}

tmc2209_result_t tmc2209_init(tmc2209_t *dev,
                              const tmc2209_config_t *cfg)
{
    if (dev==NULL || cfg==NULL || cfg->uart==NULL)      //rejects invalid inputs provided
        return TMC2209_INVALID_ARGUMENT;

    if (cfg->slave_address > 3)
        return TMC2209_INVALID_ARGUMENT;

    if (cfg->timeout_ms==0)
        return TMC2209_INVALID_ARGUMENT;

    dev->config = *cfg;

    return TMC2209_OK;
}  

tmc2209_result_t tmc2209_read_reg(
    tmc2209_t *dev,
    uint8_t reg,
    uint32_t *value)
{
    // Validate input arguments
    if (dev == NULL || value == NULL ||
        dev->config.uart == NULL || reg > TMC2209_REG_MASK)
        return TMC2209_INVALID_ARGUMENT;

    // Construct the read request
    uint8_t request[TMC2209_REQUEST_SIZE];

    request[0] = TMC2209_SYNC;
    request[1] = dev->config.slave_address;
    request[2] = reg & TMC2209_REG_MASK;
    request[3] = tmc2209_crc8(request, sizeof(request) - 1U);

    uint32_t start_ms = tmc2209_uart_now_ms();

    // Transmit the request
    tmc2209_result_t result = tmc2209_uart_tx(
        dev->config.uart,
        request,
        sizeof(request),
        dev->config.timeout_ms
    );

    if (result != TMC2209_OK)
        return result;

    // Receive response and handle optional echo
    uint8_t response[TMC2209_RESPONSE_SIZE];

    result = receive_response(dev, request, response, start_ms);

    if (result != TMC2209_OK)
        return result;

    // Validate response header and register
    if (response[0] != TMC2209_SYNC ||
        response[1] != TMC2209_MASTER_ADDRESS ||
        response[2] != reg)
        return TMC2209_INVALID_FRAME;

    // Verify response CRC
    uint8_t calculated_crc = tmc2209_crc8(
        response, sizeof(response) - 1U);

    if (calculated_crc != response[7])
        return TMC2209_CRC_ERROR;

    // Reconstruct the 32-bit register value
    *value = ((uint32_t)response[3] << 24) |
             ((uint32_t)response[4] << 16) |
             ((uint32_t)response[5] << 8)  |
             ((uint32_t)response[6]);

    return TMC2209_OK;
}

tmc2209_result_t tmc2209_probe(
    tmc2209_t *dev,
    uint32_t *ioin)
{
    // Validate input arguments
    if (dev == NULL || ioin == NULL)
        return TMC2209_INVALID_ARGUMENT;

    uint32_t raw_ioin;

    // Read the IOIN register
    tmc2209_result_t result = tmc2209_read_reg(
        dev,
        TMC2209_REG_IOIN,
        &raw_ioin
    );

    if (result != TMC2209_OK)
        return result;

    // Extract the device version
    uint8_t version =
        (uint8_t)(raw_ioin >> TMC2209_VERSION_SHIFT);

    if (version != TMC2209_VERSION)
        return TMC2209_VERSION_MISMATCH;

    // Publish the register value only on success
    *ioin = raw_ioin;

    return TMC2209_OK;
}