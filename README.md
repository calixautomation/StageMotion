# StageMotion

Independent STM32G474RE project for modular linear and rotary stages.

- [System requirements](docs/requirements/system.md)
- [Firmware requirements and verification](docs/requirements/firmware.md)
- [Implementation status and GitHub issue backlog](docs/implementation-status.md)

## Checkout

Use Git with submodules. A GitHub source ZIP omits the dependency files.

```sh
git clone --recurse-submodules https://github.com/calixautomation/StageMotion.git
cd StageMotion
git submodule update --init
```

After switching branches or pulling changes, run `git submodule update --init` again.
See [dependencies and build checks](docs/dependencies.md) before changing any pin.

## First board check

1. Initialize the five submodules. In STM32CubeIDE, use File → Import → General → Existing Projects into Workspace.
2. Select the firmware/STM32CubeIDE directory. Leave “Copy projects into workspace” unchecked because sources are linked from the parent folder.
3. Build Debug and run via ST-LINK with no drivers attached. LD2 should toggle every 500 ms.
4. Open the ST-LINK virtual COM port at 115200 8N1 without flow control. Send one line at a time with CR, LF or CRLF.

| Request | Expected reply |
|---|---|
| PING | PONG |
| SYS.STATUS | OK CLK=170000000 MOTION=OFF |
| MOVE | ERR COMMAND |
| 32 printable characters | ERR FRAME |

Repeat PING after an error. The LED should continue blinking. Blank lines are ignored.
The clock field reports the checked configuration, not a frequency measurement.

## Resources

| Function | Allocation |
|---|---|
| System clock | HSI16 / 4 × 85 / 2, boost mode, HCLK and PCLK1 checked at 170 MHz |
| PC serial | LPUART1 PA2 TX and PA3 RX, AF12, RX interrupt priority 6, 128-entry queue |
| Scheduler | FreeRTOS 11.2.0 GCC ARM_CM4F, heap_4, 1 kHz shared HAL/RTOS SysTick, PendSV and SysTick priority 15 |
| Debug and heartbeat | PA13/PA14 SWD, PA5 LD2 |
| Candidate STEP 1–5 | HRTIM1 CHA1 PA8, CHB1 PA10, CHC1 PB12, CHD1 PB14, CHE1 PC8 |

The STEP pins are reserved on paper only. No driver, pulse generation, watchdog supervision or movement commands are enabled. The console task combines reception and decoding for this board check. Keep motor power disconnected.

The .ioc records clocks and pin assignments. Native FreeRTOS, interrupt ownership and the console are maintained manually. Regenerating in place can overwrite them. Compare generated files in a separate directory.

## Host-side unit tests

The UART console parser supports two platform-independent test
profiles selected at compile time. Both profiles run on the host
machine without requiring STM32 hardware.

Run all commands from the repository root using a native C compiler.

| Profile | Framework | Compiler flag |
|---------|-----------|---------------|
| Basic | Standard C assertions | None (default) |
| Extended | Unity v2.6.1 | `-DTEST_EXTENDED` |

### Basic profile

Runs the original console tests covering command parsing, invalid
commands, buffer overflow and UART error recovery.

No external testing framework is required.

**Linux / macOS**

```sh
cc -std=c11 -Wall -Wextra -Werror -Ifirmware/Inc tests/console.c -o /tmp/stage-console && /tmp/stage-console
```

**Windows (PowerShell)**

```powershell
gcc -std=c11 -Wall -Wextra -Werror -Ifirmware/Inc tests/console.c -o "$env:TEMP\stage-basic.exe"
& "$env:TEMP\stage-basic.exe"
$LASTEXITCODE
```

Successful execution produces no console output and returns exit code 0.

### Extended profile

Uses [Unity](https://github.com/ThrowTheSwitch/Unity) to provide
individual test results, assertion diagnostics and a test summary.

The extended suite covers:

- Fragmented GUI messages
- Consecutive GUI frames
- Linear stage button commands
- Frame size boundaries and overflow recovery
- UART error handling and recovery
- Existing console command regression

#### Initialise Unity

Unity is included as a Git submodule. Initialise it before building
the extended profile.

```sh
git submodule update --init tests/Unity
```

#### Build and run

**Linux / macOS**

```sh
cc -std=c11 -Wall -Wextra -Werror -DTEST_EXTENDED \
    -Ifirmware/Inc -Itests/Unity/src \
    tests/console.c tests/console_unity.c tests/Unity/src/unity.c \
    -o /tmp/stage-extended && /tmp/stage-extended
```

**Windows (PowerShell)**

```powershell
gcc -std=c11 -Wall -Wextra -Werror -DTEST_EXTENDED -Ifirmware/Inc -Itests/Unity/src tests/console.c tests/console_unity.c tests/Unity/src/unity.c -o "$env:TEMP\stage-extended.exe"
& "$env:TEMP\stage-extended.exe"
$LASTEXITCODE
```

#### Expected test summary

```text
-----------------------
6 Tests 0 Failures 0 Ignored
OK
```

Both profiles return exit code 0 on success and a non-zero exit
code on failure.

### Test profile selection

Conditional compilation ensures that only one test entry point
is active in each build.

| Source file | Conditional guard |
|-------------|-------------------|
| `tests/console.c` | `#ifndef TEST_EXTENDED` |
| `tests/console_unity.c` | `#ifdef TEST_EXTENDED` |

The basic profile remains the default and preserves the original
testing workflow.

## Upstream sources

Adapted from STMicroelectronics [STM32CubeG4 GPIO_IOToggle](https://github.com/STMicroelectronics/STM32CubeG4/tree/master/Projects/NUCLEO-G474RE/Examples/GPIO/GPIO_IOToggle). Project names and links were adjusted for this repository. Included sources come from STM32CubeG4, cmsis-device-g4, stm32g4xx-hal-driver and stm32g4xx-nucleo-bsp. See the bundled license files under firmware and Drivers.

[Memory measurements and feature history](docs/memory-budget.md)
