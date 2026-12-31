#!/bin/sh

set -eu

# Compiler and compiler flags
CC="${CC:-gcc}"
CFLAGS="-std=c11 -Wall -Wextra -Werror -UNDEBUG"

# Create temporary build directory
BUILD_DIR=$(mktemp -d)

# Automatically remove temporary files on exit
trap 'rm -rf "$BUILD_DIR"' EXIT

# Build and run console tests
echo "[BUILD] Console tests"

"$CC" $CFLAGS -Ifirmware/Inc \
    tests/console.c \
    -o "$BUILD_DIR/console_test"

echo "[RUN] Console tests"

"$BUILD_DIR/console_test"

echo "[PASS] Console tests"

# Build and run TMC2209 tests
echo "[BUILD] TMC2209 tests"

"$CC" $CFLAGS -Ifirmware/Inc -Itests/fakes \
    tests/tmc2209.c \
    firmware/Src/tmc2209.c \
    tests/fakes/fake_uart.c \
    -o "$BUILD_DIR/tmc2209_test"

echo "[RUN] TMC2209 tests"

"$BUILD_DIR/tmc2209_test"

echo "[PASS] TMC2209 tests"

echo "All host test suites passed."