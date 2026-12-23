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

The STEP pins are reserved on paper only. No driver, pulse generation, watchdog supervision or movement commands are enabled. The console task combines reception and decoding for this board check. Keep motor power disconnected.

The .ioc records clocks and pin assignments. Native FreeRTOS, interrupt ownership and the console are maintained manually. Regenerating in place can overwrite them. Compare generated files in a separate directory.

Host test from the repository root

```sh
cc -std=c11 -Wall -Wextra -Werror -Ifirmware/Inc tests/console.c -o /tmp/stage-console && /tmp/stage-console
```

## Upstream sources

Adapted from STMicroelectronics [STM32CubeG4 GPIO_IOToggle](https://github.com/STMicroelectronics/STM32CubeG4/tree/master/Projects/NUCLEO-G474RE/Examples/GPIO/GPIO_IOToggle). Project names and links were adjusted for this repository. Included sources come from STM32CubeG4, cmsis-device-g4, stm32g4xx-hal-driver and stm32g4xx-nucleo-bsp. See the bundled license files under firmware and Drivers.

[Memory measurements and feature history](docs/memory-budget.md)
