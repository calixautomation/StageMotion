# StageMotion — Host and Hardware Tests

This directory contains the host-side unit tests and hardware verification
procedures for the StageMotion firmware.

The current test framework covers the existing console implementation and
the TMC2209 UART driver introduced in Issue #12.

## 1. Directory structure

```text
tests/
├── README.md
├── run_host.sh
├── console.c
├── console_unity.c
├── tmc2209.c
├── Unity/
└── fakes/
    ├── fake_uart.c
    └── fake_uart.h
```

| File | Purpose |
|------|---------|
| `run_host.sh` | Builds and executes the assert-based host test suites |
| `console.c` | Existing console and command parser tests |
| `console_unity.c` | Extended Unity-based console tests |
| `tmc2209.c` | TMC2209 driver unit tests |
| `fakes/fake_uart.c` | Simulated UART transport and timing |
| `fakes/fake_uart.h` | Fake UART structures and helper declarations |

The Unity-based extended console tests remain separate from the
assert-based host runner.

## 2. Host test prerequisites

The host tests require:

- A C11-compatible compiler, such as GCC.
- A POSIX-compatible shell.
- Standard shell utilities, including `mktemp` and `rm`.

On Windows, Git Bash with GCC available in PATH can be used.

No STM32 development board, STM32 HAL installation, motor driver or
STM32CubeIDE installation is required to execute the host tests.

### Compiler flags

```text
-std=c11 -Wall -Wextra -Werror -UNDEBUG
```

| Flag | Purpose |
|------|---------|
| `-std=c11` | Compile using the C11 standard |
| `-Wall` | Enable common compiler warnings |
| `-Wextra` | Enable additional warnings |
| `-Werror` | Treat warnings as compilation errors |
| `-UNDEBUG` | Keep assertions enabled |

## 3. Running host tests

Run the following command from the repository root.

```sh
sh tests/run_host.sh
```

The runner performs the following operations:

1. Creates a temporary build directory.
2. Compiles and executes the console test suite.
3. Compiles the production TMC2209 driver with the fake UART transport.
4. Executes the TMC2209 test suite.
5. Removes temporary build artifacts automatically.

The runner uses `set -eu` to stop execution when a command fails
or an unset variable is referenced.

### Expected output

```text
[BUILD] Console tests
[RUN] Console tests
[PASS] Console tests
[BUILD] TMC2209 tests
[RUN] TMC2209 tests
H1: All 6 initialization tests passed.
[PASS] IOIN request generation and CRC
[PASS] H2: IOIN register read
[PASS] H3.1 Probe without echo
[PASS] H3.2 Probe with echo
[PASS] H3.3 Echo-only rejection
[PASS] H4.1 Truncated frame rejection
[PASS] H4.2 Invalid synchronization byte
[PASS] H4.3 Invalid master address
[PASS] H4.4 Incorrect register address
[PASS] H4.5 CRC error detection
[PASS] H5 Unexpected device version
[PASS] H6 Timeout and recovery
[PASS] Bounded reception timeout
[PASS] TMC2209 tests
All host test suites passed.
```

### Exit status

| Exit status | Meaning |
|-------------|---------|
| `0` | All test suites passed |
| Nonzero | Compilation or test execution failed |

To check the exit status in a POSIX shell:

```sh
echo $?
```

To check the exit status in PowerShell:

```powershell
$LASTEXITCODE
```

An alternative compiler can be selected through the `CC` environment
variable.

```sh
CC=clang sh tests/run_host.sh
```

## 4. TMC2209 test architecture

The host tests compile the production driver implementation from
`firmware/Src/tmc2209.c`.

The UART transport is substituted at link time to allow deterministic
testing without physical hardware.

| Component | Host build | Firmware build |
|-----------|------------|----------------|
| Driver logic | `firmware/Src/tmc2209.c` | `firmware/Src/tmc2209.c` |
| UART interface | `firmware/Inc/tmc2209_uart.h` | `firmware/Inc/tmc2209_uart.h` |
| UART implementation | `tests/fakes/fake_uart.c` | `firmware/Src/tmc2209_uart.c` |
| Timing source | Simulated time | `HAL_GetTick()` |
| Hardware dependency | None | STM32 HAL |

The transport interface provides three functions:

```c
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
```

The fake UART supports:

- Capturing transmitted bytes.
- Counting transmit and receive operations.
- Loading predefined response bytes.
- Simulating local transmit echo.
- Simulating truncated responses.
- Simulating receive delays and timeouts.
- Tracking simulated elapsed time.

Fake peripherals are excluded from firmware builds.

## 5. TMC2209 protocol fixtures

The tests use predefined request and response byte sequences.

The expected CRC bytes are stored directly in the fixtures and are
not generated at runtime using the production CRC implementation.

### IOIN read request

| Field | Value |
|-------|-------|
| Synchronization byte | `0x05` |
| Slave address | `0x00` |
| IOIN register address | `0x06` |
| CRC | `0x6F` |

```text
05 00 06 6F
```

### Valid IOIN response fixture

```text
05 FF 06 21 00 00 01 C8
```

| Field | Value |
|-------|-------|
| Synchronization byte | `0x05` |
| Master address | `0xFF` |
| Register address | `0x06` |
| Register data | `0x21000001` |
| CRC | `0xC8` |
| Expected VERSION | `0x21` |

The register data is reconstructed in big-endian byte order.

The physical IOIN register value may differ from the fixture depending
on the input pin states. The expected TMC2209 VERSION field remains
`0x21`.

### Response with local echo

```text
05 00 06 6F 05 FF 06 21 00 00 01 C8
```

The first four bytes represent the local transmit echo. The following
eight bytes represent the driver response.

An echo alone must never be accepted as a valid driver response.

## 6. Host test coverage

### H1 — Initialization

Verify configuration validation and initialization without UART
communication.

| Test | Input | Expected result |
|------|-------|-----------------|
| H1.1 | Valid configuration | `TMC2209_OK` |
| H1.2 | NULL device pointer | `TMC2209_INVALID_ARGUMENT` |
| H1.3 | NULL configuration pointer | `TMC2209_INVALID_ARGUMENT` |
| H1.4 | NULL UART handle | `TMC2209_INVALID_ARGUMENT` |
| H1.5 | Slave address outside 0–3 | `TMC2209_INVALID_ARGUMENT` |
| H1.6 | Zero timeout | `TMC2209_INVALID_ARGUMENT` |

Initialization must perform zero UART transmit and receive operations.

### H2 — Register read

Verify that the driver:

- Generates the expected four-byte IOIN request.
- Generates the correct CRC.
- Accepts a valid eight-byte response.
- Reconstructs the expected 32-bit register value.
- Returns `TMC2209_OK` on success.

Expected register value for the supplied fixture:

```text
0x21000001
```

### H3 — Driver probe and local echo

| Test | Input | Expected result |
|------|-------|-----------------|
| H3.1 | Valid response without echo | `TMC2209_OK` |
| H3.2 | Local echo followed by valid response | `TMC2209_OK` |
| H3.3 | Local echo without driver response | `TMC2209_TIMEOUT` |

A successful probe must identify VERSION `0x21`.

### H4 — Invalid response handling

| Test | Injected fault | Expected result |
|------|----------------|-----------------|
| H4.1 | Truncated response | `TMC2209_INVALID_FRAME` |
| H4.2 | Invalid synchronization byte | `TMC2209_INVALID_FRAME` |
| H4.3 | Invalid master address | `TMC2209_INVALID_FRAME` |
| H4.4 | Incorrect register address | `TMC2209_INVALID_FRAME` |
| H4.5 | Corrupted CRC | `TMC2209_CRC_ERROR` |

The caller's output value must remain unchanged when a read fails.

### H5 — Unexpected device version

Supply a structurally valid IOIN response with a valid CRC and an
unexpected VERSION field.

Expected behaviour:

- The register read succeeds.
- The probe returns `TMC2209_VERSION_MISMATCH`.
- The probe output remains unchanged.

### H6 — Timeout and recovery

Simulate an absent driver followed by a valid response.

Expected behaviour:

1. The first transaction returns `TMC2209_TIMEOUT`.
2. The simulated timeout remains within the configured budget.
3. A subsequent transaction succeeds without reinitialization.
4. The returned register value matches the expected fixture.

An additional bounded reception test verifies that delayed incoming
bytes cannot extend the transaction indefinitely.

## 7. Verifying test failure propagation

A deliberately failing assertion was used to confirm that the test
runner propagates failures.

Inside `tests/tmc2209.c`, temporarily change the following assertion
in `assert_no_uart_io()`.

Original assertion:

```c
assert(uart.tx_calls == 0);
```

Deliberately failing assertion:

```c
assert(uart.tx_calls == 1);
```

Execute the runner.

```sh
sh tests/run_host.sh
```

The TMC2209 suite must fail and the runner must return a nonzero exit
status.

Restore the original assertion and execute the runner again.

```sh
sh tests/run_host.sh
```

### Verification results

| Condition | Observed result |
|-----------|-----------------|
| Deliberately incorrect assertion | Nonzero exit status |
| Restored assertion | Exit status 0 |
| Complete host test suite | Passed |

The deliberately failing assertion must not be committed.

## 8. Adding a new test suite

1. Create a new test source file under `tests/`.
2. Add a `main()` function that executes the test cases.
3. Use `assert()` to verify expected behaviour.
4. Add fake peripheral implementations under `tests/fakes/` if required.
5. Compile the production module with its host-side dependencies.
6. Add a build and execution block to `tests/run_host.sh`.
7. Place the new block before the final success message.

Example:

```sh
echo "[BUILD] Example tests"

"$CC" $CFLAGS -Ifirmware/Inc -Itests/fakes \
    tests/example.c \
    firmware/Src/example.c \
    tests/fakes/fake_example.c \
    -o "$BUILD_DIR/example_test"

echo "[RUN] Example tests"

"$BUILD_DIR/example_test"

echo "[PASS] Example tests"
```

Run the complete host test runner after adding or modifying a suite.

New suites must return a nonzero exit status on failure and must not
introduce hardware dependencies into the host build.

## 9. Hardware verification

### Required equipment

- NUCLEO-G474RE development board.
- TMC2209 V3.0 driver module.
- STM32CubeIDE and ST-LINK.
- USB logic analyzer.
- PulseView.
- Two 10 kΩ resistors.
- Suitable isolated DC supply with appropriate protection and decoupling.
- Jumper wires and a suitable test fixture.
- Serial terminal and StageMotion Python GUI.

### Verification scope

The hardware tests cover UART communication and read-only driver
identification.

The motor must remain disconnected throughout these tests.

Register writes, motor enable, motor movement and pulse generation
are outside the scope of this assignment.

Power down the complete setup before changing wiring.

### Firmware configuration

| Parameter | Configuration |
|-----------|---------------|
| MCU | STM32G474RE |
| Driver UART | USART1 |
| GUI and console UART | LPUART1 |
| Baud rate | 115200 |
| Data bits | 8 |
| Parity | None |
| Stop bits | 1 |
| Hardware flow control | None |
| Slave address | 0 |
| Probe timeout | 10 ms |
| Register | IOIN (`0x06`) |
| Expected VERSION | `0x21` |

The firmware performs a single driver probe during startup.

The existing GUI and console communication remains on LPUART1.

## 10. Bench wiring

### NUCLEO-G474RE to TMC2209

| Nucleo pin | MCU pin | Driver connection |
|------------|---------|-------------------|
| D1 | PC4 | UART transmit branch through 1 kΩ |
| D0 | PC5 | Direct PDN_UART receive branch |
| D6 | PB10 | STEP |
| D7 | PA8 | DIR |
| D8 | PA9 | ENN |
| 3V3 | — | VIO |
| GND | — | Logic GND |
| GND | — | MS1 |
| GND | — | MS2 |

MS1 and MS2 are connected to ground to select slave address 0.

The UART connection uses the TMC2209 single-wire interface.

The intended carrier routing uses a 1 kΩ series resistor on the
host transmit branch and a direct receive connection.

Verify the actual carrier pin mapping and onboard resistor routing
before applying power. Carrier revisions may use different printed
pin labels.

### External GPIO biasing

| Signal | Connection | Purpose |
|--------|------------|---------|
| STEP | 10 kΩ to GND | Maintain the inactive LOW state during reset |
| ENN | 10 kΩ to 3.3 V | Maintain the disabled HIGH state during reset |

The resistors are connected to their respective signal nodes.

Firmware initialization preloads the GPIO output levels before
configuring the pins as outputs.

External biasing is required on this bench to maintain defined
signal levels while the MCU GPIOs are in their reset state.

### Driver power

- Connect VM to a suitable protected motor supply.
- Connect the driver power ground to the DC supply negative.
- Establish a common DC ground reference with the Nucleo and analyzer.
- Provide suitable local bulk capacitance and transient protection.
- Keep all motor output terminals disconnected.
- Never connect the logic analyzer directly to VM.

For a 24 V bench supply, the recommended local bulk capacitor is at
least 100 µF with a suitable voltage rating, such as 50 V.

## 11. Logic analyzer configuration

### Combined UART and GPIO capture

| Analyzer input | PulseView channel | Nucleo connection |
|----------------|-------------------|-------------------|
| CH1 | D0 | D1 — UART TX |
| CH2 | D1 | D0 — UART RX |
| CH3 | D2 | D8 — ENN |
| CH4 | D3 | D6 — STEP |
| CH5 | D4 | NRST |
| GND | — | GND |

### Dedicated reset safety capture

| Analyzer input | PulseView channel | Nucleo connection |
|----------------|-------------------|-------------------|
| CH1 | D0 | D8 — ENN |
| CH2 | D1 | D6 — STEP |
| CH5 | D4 | NRST |
| GND | — | GND |

### Capture settings

| Parameter | Value |
|-----------|-------|
| Sampling frequency | 4 MHz |
| Sample count | 20 M |
| Capture duration | 5 seconds |
| UART decoder | 115200, 8N1 |
| Bit order | LSB first |
| Signal inversion | Disabled |
| Display format | Hexadecimal |

Verify analyzer channel connectivity before relying on captured
signal levels.

## 12. Debugger observability

The following variables are exposed through STM32CubeIDE Live
Expressions.

| Variable | Description |
|----------|-------------|
| `driver_uart_status` | HAL UART initialization result |
| `probe_complete` | Indicates completion of the startup probe |
| `probe_result` | Typed TMC2209 result |
| `probe_ioin` | Raw IOIN register value on success |
| `probe_version` | Decoded VERSION field on success |
| `probe_elapsed_ms` | Probe duration measured using HAL ticks |

The probe result is valid only after `probe_complete` becomes 1.

Register data and VERSION are published only after a successful probe.

## 13. Board test procedures

### B1 — Driver present

#### Procedure

1. Power down the setup.
2. Verify the driver connections, supply protection and signal routing.
3. Keep the motor disconnected.
4. Start the board with the driver correctly powered.
5. Begin logic analyzer capture and reset the MCU.
6. Capture the UART request and response.
7. Inspect the probe result in STM32CubeIDE.
8. Record the raw IOIN value and decoded VERSION.

#### Expected results

| Parameter | Expected value |
|-----------|----------------|
| UART request | `05 00 06 6F` |
| UART response | Valid eight-byte IOIN response |
| `driver_uart_status` | `HAL_OK` |
| `probe_complete` | `1` |
| `probe_result` | `TMC2209_OK` |
| `probe_version` | `0x21` |
| ENN | HIGH |
| STEP | LOW |

A four-byte local echo alone does not establish successful driver
communication.

#### Current observation

The connected-driver investigation produced the following debugger
values.

| Parameter | Observed value |
|-----------|----------------|
| `driver_uart_status` | `HAL_OK` |
| `probe_complete` | `1` |
| `probe_result` | `TMC2209_UART_ERROR` |
| `probe_ioin` | `0` |
| `probe_version` | `0` |
| `probe_elapsed_ms` | `0` |

A successful transaction with the driver powered before the startup
probe has not yet been confirmed.

**Status: Pending successful hardware verification.**

### B2 — Driver absent

#### Procedure

1. Power down and disconnect the TMC2209.
2. Start the Nucleo using USB power.
3. Capture the UART request.
4. Inspect the probe result and elapsed time.
5. Verify that the firmware remains responsive.
6. Power down before reconnecting the driver.
7. Repeat B1 after reconnection.

#### Expected results

- Correct four-byte IOIN request.
- Bounded timeout.
- `TMC2209_TIMEOUT` returned.
- No motor enable or STEP pulse generation.
- Continued console and GUI operation.

#### Observed results

| Parameter | Observed value |
|-----------|----------------|
| UART request | `05 00 06 6F` |
| Configured timeout | 10 ms |
| Measured elapsed time | 11 ms |
| `probe_result` | `TMC2209_TIMEOUT` |
| `probe_complete` | `1` |
| Firmware responsiveness | Maintained |

The observed elapsed time exceeded the configured timeout by 1 ms.

This behaviour is consistent with millisecond tick granularity and
the strict greater-than timeout comparison used by the STM32 HAL UART
waiting implementation.

The exact cause of the timing difference has not been independently
isolated. No HAL library modifications were made.

**Status: Absent-driver behaviour verified. Timing deviation recorded.
Reconnection verification pending.**

### B3 — GPIO safety during reset

#### Procedure

1. Connect the logic analyzer to ENN, STEP, NRST and GND.
2. Begin a five-second capture.
3. Assert RESET for approximately one second.
4. Release RESET.
5. Inspect ENN and STEP before, during and after reset.
6. Repeat with the driver connected and powered under verified bench
   conditions.

#### Acceptance criteria

- ENN remains HIGH throughout reset and probing.
- STEP remains LOW.
- Zero STEP rising edges.
- No unintended motor enable.

#### Initial observation

With the driver disconnected and without an external STEP pull-down,
the analyzer recorded a LOW-to-HIGH transition on STEP while RESET
was asserted.

The signal returned LOW after firmware initialization.

#### Corrective action

- Added a 10 kΩ pull-down resistor to STEP.
- Added a 10 kΩ pull-up resistor to ENN.
- Repeated the reset capture.

#### Driver-absent verification

| Signal | Before reset | During reset | After reset |
|--------|--------------|--------------|-------------|
| ENN | HIGH | HIGH | HIGH |
| STEP | LOW | LOW | LOW |
| NRST | HIGH | LOW | HIGH |

Zero unintended STEP rising edges were observed in the corrected
driver-absent capture.

#### Driver-connected verification

The powered setup produced unexpected activity on the analyzer
channels assigned to ENN and NRST.

An analyzer channel also showed inconsistent behaviour during an
earlier grounding check.

Further investigation of probe connectivity, grounding, supply
integrity and GPIO levels is required before confirming the
connected-driver result.

**Status: Driver-absent verification passed. Connected-driver
verification pending.**

### B4 — Console and GUI regression

#### Console procedure

1. Allow the startup probe to complete.
2. Open the ST-LINK virtual COM port using a serial terminal.
3. Configure the terminal for 115200 baud, 8N1.
4. Send each command individually.
5. Verify that each response appears exactly once and in order.

| Command | Expected response |
|---------|-------------------|
| `PING` | `PONG` |
| `SYS.STATUS` | `OK CLK=170000000 MOTION=OFF` |

#### GUI procedure

Close the serial terminal before opening the GUI.

From the repository root:

```sh
python gui_app/motor_control_app.py
```

Connect to the ST-LINK virtual COM port and select Linear Stage.

Perform the following actions individually.

| Action | Expected echo |
|--------|---------------|
| Press Move Forward | `C1Z` |
| Release Move Forward | `S1Z` |
| Press Move Reverse | `D1Z` |
| Release Move Reverse | `S1Z` |
| Step Forward | `F1Z` |
| Step Reverse | `G1Z` |

Each echo must appear exactly once and in the expected order.

Repeat both the console and GUI procedures after a successful probe
and after a probe timeout.

#### Observed results

| Test condition | Result |
|----------------|--------|
| PING after timeout | Passed |
| SYS.STATUS after timeout | Passed |
| Six GUI echoes after timeout | Passed |
| Console after successful probe | Pending |
| GUI echoes after successful probe | Pending |

**Status: Timeout-path regression passed. Successful-probe regression
pending.**

## 14. Firmware memory usage

The following values were recorded from STM32CubeIDE Debug builds.

| Memory region | Baseline | Updated firmware | Change |
|---------------|---------:|-----------------:|-------:|
| Flash | 19,272 B | 21,744 B | +2,472 B |
| RAM | 18,400 B | 18,576 B | +176 B |

These are preliminary measurements from the available build outputs.
Comparable clean builds should be recorded before final review.

## 15. Verification summary

| Test | Description | Status |
|------|-------------|--------|
| H1 | Initialization and argument validation | PASS |
| H2 | Request generation and register read | PASS |
| H3 | Probe with and without local echo | PASS |
| H4 | Invalid frame and CRC handling | PASS |
| H5 | Unexpected device version | PASS |
| H6 | Timeout and recovery | PASS |
| B1 | Physical driver identification | PENDING |
| B2 | Absent-driver timeout | PARTIAL |
| B3 | GPIO safety through reset | PARTIAL |
| B4 | Console and GUI regression | PARTIAL |

## 16. Remaining verification

- [ ] Confirm physical UART routing on the driver carrier.
- [ ] Verify analyzer connectivity and common grounding.
- [ ] Investigate the connected-driver UART error.
- [ ] Capture a valid IOIN request and response.
- [ ] Confirm VERSION `0x21`.
- [ ] Record the raw physical IOIN register value.
- [ ] Review the observed hardware timeout deviation.
- [ ] Repeat reset safety verification with the driver connected.
- [ ] Repeat console and GUI regression after successful probing.
- [ ] Record comparable clean-build memory measurements.
- [ ] Attach the tested firmware commit and supporting captures to the PR.

## 17. References

- [Issue #12 — Single-axis driver detection](https://github.com/calixautomation/StageMotion/issues/12)
- [TMC2209 product page and datasheet](https://www.analog.com/en/products/tmc2209.html)
- [STM32G4 HAL UART implementation](https://github.com/STMicroelectronics/stm32g4xx-hal-driver/blob/v1.2.7/Src/stm32g4xx_hal_uart.c)
- [STM32G4 Nucleo-64 board user manual](https://www.st.com/resource/en/user_manual/dm00556337-stm32g4-nucleo64-boards-mb1367-stmicroelectronics.pdf)