#ifdef TEST_EXTENDED

#include "unity.h"
#include "console.h"

// Parser instance for unit testing
static Line line;

// Reset parser before every test
void setUp(void)
{
    line = (Line){0};
}

// Cleanup after every test
void tearDown(void)
{
}

// Simulate UART reception and verify complete response
static void expect_frame(const char *input,
                         const char *expected)
{
    while (input[1]) {

        TEST_ASSERT_NULL(
            consume(&line, (unsigned char)*input)
        );

        ++input;
    }

    const char *reply =
        consume(&line, (unsigned char)*input);

    TEST_ASSERT_EQUAL_STRING(expected, reply);
}

// Test 1: Fragmented GUI input
static void test_fragmented(void)
{
    TEST_ASSERT_NULL(consume(&line, 'C'));
    TEST_ASSERT_NULL(consume(&line, '1'));

    expect_frame("Z", "C1Z\r\n");
}

// Test 2: Consecutive GUI frames
static void test_consecutive(void)
{
    const char *s = "C1ZS1Z";

    for (int i = 0; s[i]; ++i) {

        const char *reply = consume(&line, s[i]);

        if (i == 2) {
            TEST_ASSERT_EQUAL_STRING("C1Z\r\n", reply);
        }
        else if (i == 5) {
            TEST_ASSERT_EQUAL_STRING("S1Z\r\n", reply);
        }
        else {
            TEST_ASSERT_NULL(reply);
        }
    }
}

// Test 3: Linear stage GUI button commands
static void test_buttons(void)
{
    expect_frame("C1Z", "C1Z\r\n");
    expect_frame("S1Z", "S1Z\r\n");

    expect_frame("D1Z", "D1Z\r\n");
    expect_frame("S1Z", "S1Z\r\n");

    expect_frame("F1Z", "F1Z\r\n");
    expect_frame("G1Z", "G1Z\r\n");
}

// Test 4: Maximum frame size and overflow recovery
static void test_limits(void)
{
    expect_frame(
        "012345678901234567890123456789Z",
        "012345678901234567890123456789Z\r\n"
    );

    expect_frame(
        "0123456789012345678901234567890Z",
        "ERR FRAME\r\n"
    );

    expect_frame("PING\n", "PONG\r\n");
}

// Test 5: UART error handling and recovery
static void test_uart_error(void)
{
    TEST_ASSERT_NULL(consume(&line, 0x100));

    expect_frame("C1Z", "ERR FRAME\r\n");

    expect_frame("G1Z", "G1Z\r\n");
}

// Test 6: Existing console command regression
static void test_console(void)
{
    expect_frame("C1Z", "C1Z\r\n");

    expect_frame("PING\r", "PONG\r\n");

    TEST_ASSERT_NULL(consume(&line, '\n'));

    expect_frame(
        "SYS.STATUS\n",
        "OK CLK=170000000 MOTION=OFF\r\n"
    );
}

// Unity test runner
int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_fragmented);
    RUN_TEST(test_consecutive);
    RUN_TEST(test_buttons);
    RUN_TEST(test_limits);
    RUN_TEST(test_uart_error);
    RUN_TEST(test_console);

    return UNITY_END();
}

#endif // TEST_EXTENDED