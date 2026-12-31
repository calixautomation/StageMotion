#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include "tmc2209.h"
#include "fake_uart.h"
#include <string.h>
#include "tmc2209_uart.h"

static fake_uart_t uart;

static const uint8_t ioin_request[] = {
    0x05, 0x00, 0x06, 0x6F
};

static const uint8_t ioin_response[] = {
    0x05, 0xFF, 0x06, 0x21,
    0x00, 0x00, 0x01, 0xC8
};

static const uint8_t ioin_echo_response[] = {
    // Local echo 
    0x05, 0x00, 0x06, 0x6F,

    // Actual response 
    0x05, 0xFF, 0x06, 0x21,
    0x00, 0x00, 0x01, 0xC8
};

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

static void check_invalid_response(
    const uint8_t *response,
    size_t length,
    tmc2209_result_t expected_result)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    uint32_t value = 0xDEADBEEFU;
    tmc2209_result_t result = tmc2209_init(&dev, &cfg);
    assert(result == TMC2209_OK);
    fake_uart_load_rx(&uart, response, length);
    result = tmc2209_read_reg(&dev, 0x06, &value);
    assert(result == expected_result);

    // Failed reads must preserve the caller's output
    assert(value == 0xDEADBEEFU);

    // Only one request should be transmitted
    assert(uart.tx_calls == 1);
}

static void test_truncated_frame(void)
{
    const uint8_t response[] = {
        0x05, 0xFF, 0x06, 0x21, 0x00
    };

    check_invalid_response(
        response,
        sizeof(response),
        TMC2209_INVALID_FRAME
    );
}

static void test_invalid_sync(void)
{
    const uint8_t response[] = {
        0x04, 0xFF, 0x06, 0x21,
        0x00, 0x00, 0x01, 0x42
    };

    check_invalid_response(
        response,
        sizeof(response),
        TMC2209_INVALID_FRAME
    );
}

static void test_invalid_master_address(void)
{
    const uint8_t response[] = {
        0x05, 0xFE, 0x06, 0x21,
        0x00, 0x00, 0x01, 0x24
    };

    check_invalid_response(
        response,
        sizeof(response),
        TMC2209_INVALID_FRAME
    );
}

static void test_invalid_register(void)
{
    const uint8_t response[] = {
        0x05, 0xFF, 0x01, 0x21,
        0x00, 0x00, 0x01, 0xF3
    };

    check_invalid_response(
        response,
        sizeof(response),
        TMC2209_INVALID_FRAME
    );
}

static void test_crc_error(void)
{
    const uint8_t response[] = {
        0x05, 0xFF, 0x06, 0x21,
        0x00, 0x00, 0x01, 0xC9
    };

    check_invalid_response(
        response,
        sizeof(response),
        TMC2209_CRC_ERROR
    );
}



static void test_probe_without_echo(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    uint32_t ioin = 0xDEADBEEF;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    fake_uart_load_rx(&uart,
                      ioin_response,
                      sizeof(ioin_response));

    result = tmc2209_probe(&dev, &ioin);

    assert(result == TMC2209_OK);
    assert(ioin == 0x21000001U);

    assert(uart.tx_calls == 1);
    assert(uart.tx_length == sizeof(ioin_request));

    assert(memcmp(uart.tx_buffer,
                  ioin_request,
                  sizeof(ioin_request)) == 0);

    assert(uart.rx_index == sizeof(ioin_response));
}

static void test_probe_with_echo(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    uint32_t ioin = 0xDEADBEEF;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    fake_uart_load_rx(&uart,
                      ioin_echo_response,
                      sizeof(ioin_echo_response));

    result = tmc2209_probe(&dev, &ioin);

    assert(result == TMC2209_OK);
    assert(ioin == 0x21000001U);

    assert(uart.tx_calls == 1);
    assert(uart.tx_length == sizeof(ioin_request));

    assert(memcmp(uart.tx_buffer,
                  ioin_request,
                  sizeof(ioin_request)) == 0);

    assert(uart.rx_index == sizeof(ioin_echo_response));
}

static void test_probe_echo_only(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    uint32_t ioin = 0xDEADBEEF;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    // Only the transmitted request is echoed
    fake_uart_load_rx(&uart,
                      ioin_request,
                      sizeof(ioin_request));

    result = tmc2209_probe(&dev, &ioin);

    assert(result == TMC2209_TIMEOUT);

    // Failed probe must preserve caller output
    assert(ioin == 0xDEADBEEF);

    assert(uart.tx_calls == 1);
    assert(uart.rx_index == sizeof(ioin_request));

    // Verify bounded timeout
    assert(tmc2209_uart_now_ms() == cfg.timeout_ms);
}

// Valid communication with unexpected device version
static void test_version_mismatch(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    const uint8_t response[] = {
        0x05, 0xFF, 0x06, 0x20,
        0x00, 0x00, 0x01, 0xF9
    };

    uint32_t value = 0xDEADBEEFU;
    uint32_t ioin = 0xDEADBEEFU;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    // A valid register read must succeed
    fake_uart_load_rx(&uart, response, sizeof(response));

    result = tmc2209_read_reg(&dev, 0x06, &value);

    assert(result == TMC2209_OK);
    assert(value == 0x20000001U);

    // Reload the same response for device identification
    fake_uart_load_rx(&uart, response, sizeof(response));

    result = tmc2209_probe(&dev, &ioin);

    assert(result == TMC2209_VERSION_MISMATCH);
    assert(ioin == 0xDEADBEEFU);
    assert(uart.tx_calls == 2);
}

// Timeout followed by successful recovery
static void test_timeout_recovery(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;

    uint32_t ioin = 0xDEADBEEFU;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    // First attempt: simulate a disconnected driver
    uint32_t start_ms = tmc2209_uart_now_ms();

    result = tmc2209_probe(&dev, &ioin);

    uint32_t elapsed_ms = tmc2209_uart_now_ms() - start_ms;

    assert(result == TMC2209_TIMEOUT);
    assert(elapsed_ms == cfg.timeout_ms);
    assert(ioin == 0xDEADBEEFU);
    assert(uart.tx_calls == 1);

    // Second attempt: simulate driver reconnection
    fake_uart_load_rx(&uart,
                      ioin_response,
                      sizeof(ioin_response));

    result = tmc2209_probe(&dev, &ioin);

    assert(result == TMC2209_OK);
    assert(ioin == 0x21000001U);
    assert(uart.tx_calls == 2);
    assert(uart.rx_index == sizeof(ioin_response));
}

// Verify that reception respects the total timeout budget
static void test_bounded_reception(void)
{
    fake_uart_reset(&uart);

    tmc2209_t dev = {0};
    tmc2209_config_t cfg = valid_config();

    cfg.slave_address = 0;
    cfg.timeout_ms = 10;

    uint32_t value = 0xDEADBEEFU;

    tmc2209_result_t result = tmc2209_init(&dev, &cfg);

    assert(result == TMC2209_OK);

    fake_uart_load_rx(&uart,
                      ioin_response,
                      sizeof(ioin_response));

    uart.rx_delay_ms = 2;

    uint32_t start_ms = tmc2209_uart_now_ms();

    result = tmc2209_read_reg(&dev, 0x06, &value);

    uint32_t elapsed_ms = tmc2209_uart_now_ms() - start_ms;

    assert(result == TMC2209_INVALID_FRAME);
    assert(elapsed_ms == cfg.timeout_ms);
    assert(uart.rx_index == 5);
    assert(value == 0xDEADBEEFU);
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

    test_probe_without_echo();
    printf("[PASS] H3.1 Probe without echo\n");
    test_probe_with_echo();
    printf("[PASS] H3.2 Probe with echo\n");
    test_probe_echo_only();
    printf("[PASS] H3.3 Echo-only rejection\n");

    test_truncated_frame();
    printf("[PASS] H4.1 Truncated frame rejection\n");
    test_invalid_sync();
    printf("[PASS] H4.2 Invalid synchronization byte\n");
    test_invalid_master_address();
    printf("[PASS] H4.3 Invalid master address\n");
    test_invalid_register();
    printf("[PASS] H4.4 Incorrect register address\n");
    test_crc_error();
    printf("[PASS] H4.5 CRC error detection\n");

    test_version_mismatch();
    printf("[PASS] H5 Unexpected device version\n");
    test_timeout_recovery();
    printf("[PASS] H6 Timeout and recovery\n");
    test_bounded_reception();
    printf("[PASS] Bounded reception timeout\n");
    
    return 0;
}