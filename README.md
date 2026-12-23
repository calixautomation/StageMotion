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
| SYS.STATUS | OK CLK=170000000 MOTION=OFF UP_MS=… RX_PENDING_ERROR=… |
| SYS.MEM | OK TOTAL=… FREE=… MIN_FREE=… (heap bytes) |
| SYS.TASKS | OK MIN_CONSOLE=… MIN_LED=… MIN_IDLE=… (minimum unused stack bytes) |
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

Only axis 1 has a bench pulse test. No driver enable, watchdog or motion controller is implemented. The console task combines reception and decoding for this board check. Keep motor power disconnected.

The .ioc records clocks and pin assignments. Native FreeRTOS, interrupt ownership and the console are maintained manually. Regenerating in place can overwrite them. Compare generated files in a separate directory.

Host test from the repository root

```sh
cc -std=c11 -Wall -Wextra -Werror -Ifirmware/Inc tests/console.c -o /tmp/stage-console && /tmp/stage-console
```

## Upstream sources

Adapted from STMicroelectronics [STM32CubeG4 GPIO_IOToggle](https://github.com/STMicroelectronics/STM32CubeG4/tree/master/Projects/NUCLEO-G474RE/Examples/GPIO/GPIO_IOToggle). Project names and links were adjusted for this repository. Included sources come from STM32CubeG4, cmsis-device-g4, stm32g4xx-hal-driver and stm32g4xx-nucleo-bsp. See the bundled license files under firmware and Drivers.

[Memory measurements and feature history](docs/memory-budget.md)

## SM-12 single-axis bench test

Disconnect all motor drivers and motor power. Connect only a logic analyzer to PA8 (HRTIM1 CHA1, AF13), PA9 (temporary DIR) and board ground. These pins are configured manually on the first valid request. Verify availability on the actual board before testing. The test owns HRTIM1 exclusively.

1. Reset and verify no STEP edges. Send BENCH.STATUS and expect OK IDLE. SYS.STATUS MOTION=OFF refers to the motor controller only.
2. At 115200 8N1 send BENCH.STEP +1 followed by a newline. Expect OK STARTED. Measure one rising edge on PA8 with PA9 high. Repeat with -1 for PA9 low.
3. Repeat with +10, -10, +3200 and -3200. Capture exact counts including the first and last edges. Check 20 us nominal setup, 10 us high and at least 970 us nominal low before direction can change. Compare measured times against the board clock tolerance.
4. During a long train send PING and SYS.MEM, then another start. Expect PONG, a heap report and ERR BUSY. Check BENCH.STATUS returns OK IDLE after completion. Invalid counts must produce no additional pulses. Record SYS.TASKS and SYS.MEM after the run.
5. If calibration fails expect ERR TIMER. Reset if completion stalls. Reset during a train and verify no automatic restart.

The Timer A retriggerable single shot stops by itself. Compare 3 requests another shot through the interrupt after 1 ms, so interrupt latency adds spacing jitter. An idle report indicates software completion only. This test has no travel limits, emergency stop or position feedback and must never drive a powered stage.
