#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include "tmc2209.h"
#include "fake_uart.h"
#include <string.h>
#include "tmc2209_uart.h"

static fake_uart_t uart;

// Return a valid driver configuration
static tmc2209_config_t valid_config(void)
{
    return (tmc2209_config_t) {
        .uart = &uart,
        .slave_address = 3,
        .timeout_ms = 10
    };
}

// Verify that initialization performs no UART communication
static void assert_no_uart_io(void)
{
    assert(uart.tx_calls == 0);
    assert(uart.rx_calls == 0);
}

// Valid initialization
static void test_init_valid(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);
    assert(dev.config.uart == &uart);
    assert(dev.config.slave_address == 3);
    assert(dev.config.timeout_ms == 10);

    assert_no_uart_io();
}

// NULL device pointer
static void test_init_null_device(void)
{
    fake_uart_reset(&uart);

    tmc2209_config_t cfg = valid_config();

    tmc2209_result_t result = tmc2209_init(NULL, &cfg);

    assert(result == TMC2209_INVALID_ARGUMENT);
    assert_no_uart_io();
}

// NULL configuration pointer
static void test_init_null_config(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};

    tmc2209_result_t result = tmc2209_init(&dev, NULL);

    assert(result == TMC2209_INVALID_ARGUMENT);
    assert_no_uart_io();
}

// NULL UART handle 
static void test_init_null_uart(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.uart = NULL;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_INVALID_ARGUMENT);
    assert_no_uart_io();
}

// Invalid slave addresses
static void test_init_invalid_address(void)
{
    const uint8_t invalid_addresses[] = {4, UINT8_MAX};

    for (size_t i = 0;
         i < sizeof(invalid_addresses) / sizeof(invalid_addresses[0]);
         i++) {

        fake_uart_reset(&uart);

        tmc2209_t dev = {0};
        tmc2209_config_t cfg = valid_config();

        cfg.slave_address = invalid_addresses[i];

        tmc2209_result_t result = tmc2209_init(&dev, &cfg);

        assert(result == TMC2209_INVALID_ARGUMENT);
        assert_no_uart_io();
    }
}

// Zero timeout
static void test_init_zero_timeout(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    dev.config.timeout_ms = 25;
    cfg.timeout_ms = 0;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_INVALID_ARGUMENT);

    // Failed initialization must preserve the previous timeout
    assert(dev.config.timeout_ms == 25);

    assert_no_uart_io();
}

static void test_read_request(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    const uint8_t expected[] = {
        0x05, 0x00, 0x06, 0x6F
    };

    uint32_t value = 0xDEADBEEF;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);
    assert(result == TMC2209_OK);

    result = tmc2209_read_reg(&dev, 0x06, &value);

    assert(result == TMC2209_TIMEOUT);
    assert(uart.rx_calls == 1);
    assert(tmc2209_uart_now_ms() == cfg.timeout_ms);

    // Verify transmission count and packet length
    assert(uart.tx_calls == 1);
    assert(uart.tx_length == sizeof(expected));

    // Verify request bytes and CRC
    assert(memcmp(uart.tx_buffer, expected, sizeof(expected)) == 0);

    // Verify output remains unchanged on failure
    assert(value == 0xDEADBEEF);
}

// Read IOIN with a known valid response
static void test_read_ioin(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    const uint8_t expected_request[] = {
        0x05, 0x00, 0x06, 0x6F
    };

    const uint8_t response[] = {
        0x05, 0xFF, 0x06, 0x21,
        0x00, 0x00, 0x01, 0xC8
    };

    uint32_t value = 0xDEADBEEF;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    // Supply a simulated driver response
    fake_uart_load_rx(&uart, response, sizeof(response));

    result = tmc2209_read_reg(&dev, 0x06, &value);

    assert(result == TMC2209_OK);

    // Verify transmitted request
    assert(uart.tx_calls == 1);
    assert(uart.tx_length == sizeof(expected_request));

    assert(memcmp(uart.tx_buffer,
                  expected_request,
                  sizeof(expected_request)) == 0);

    // Verify received register value
    assert(value == 0x21000001U);

    // Verify complete response consumption
    assert(uart.rx_index == sizeof(response));
}

int main(void)
{
    test_init_valid();
    test_init_null_device();
    test_init_null_config();
    test_init_null_uart();
    test_init_invalid_address();
    test_init_zero_timeout();

    printf("H1: All 6 initialization tests passed.\n");
    test_read_request();
    printf("[PASS] IOIN request generation and CRC\n");
    test_read_ioin();
    printf("[PASS] H2: IOIN register read\n");
    return 0;
}