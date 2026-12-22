# StageMotion implementation status and issue backlog

Reviewed 22 December 2026 against the baseline merged in PR #1 (f20b788). The first milestone is one working axis on the NUCLEO-G474RE. The release target is three to five independent axes.

**Current boundary** — The firmware starts a console and a heartbeat. It cannot drive a motor. Keep motor power disconnected during board bring-up and pulse testing. The host parser tests pass. Target builds, board operation and physical measurements remain unverified in this review.

[System requirements S01–S07](requirements/system.md) · [Firmware requirements F01–F10 and acceptance tests](requirements/firmware.md) · [Board check and host test instructions](../README.md#first-board-check)

## What exists

| Area | Implemented in the merged firmware | Evidence and remaining checks |
|---|---|---|
| Board and build | STM32CubeIDE Debug and Release configurations, STM32G474RE, HSI16 and PLL configured for 170 MHz, SWD | [Project settings](../firmware/STM32CubeIDE/.cproject) and [startup](../firmware/Src/main.c). Confirm both builds and linker script resolution. HCLK and PCLK1 checks use configured values. |
| Kernel | FreeRTOS 11.2.0, preemption, five priority levels, 1 kHz shared HAL and RTOS SysTick, heap_4 | [Configuration](../firmware/Inc/FreeRTOSConfig.h) and [interrupts](../firmware/Src/stm32g4xx_it.c). Native RTOS integration is maintained manually. Review CubeMX regeneration separately. |
| Tasks | Console at priority 2, LED at priority 1, kernel idle at priority 0. LD2 on PA5 toggles every 500 ms. | [Board initialization](../firmware/Src/bringup.c). The LED shows that one task runs. It does not supervise other tasks. |
| PC communication | LPUART1 on PA2/PA3, 115200 8N1, RX interrupt priority 6, bounded 128-entry queue, blocking TX with 50 ms timeout | UART faults and dropped data invalidate a frame. Test bursts, overflow recovery and TX failure on target. |
| Parser | Up to 31 printable characters, CR/LF/CRLF, blank lines ignored. PING returns PONG. SYS.STATUS returns fixed clock and motion fields. Unsupported commands including MOVE return ERR COMMAND. Invalid frames return ERR FRAME. | [Parser](../firmware/Inc/console.h) and [host tests](../tests/console.c). Tests cover fragmented input, status, unsupported commands, overflow, injected error and recovery. No live axis telemetry. |
| Faults | Initialization checks, assertions and terminal error loops | No reset history, task deadlines, watchdog recovery or verified driver inhibition. |
| Motion hardware | Candidate HRTIM1 A–E outputs on PA8, PA10, PB12, PB14 and PC8 respectively | Planning only. No STEP generation, DIR/ENABLE control, card discovery or TMC2209 interface. Verify alternate functions and board conflicts before committing the pinout. |

## Memory baseline

The [linker script](../firmware/STM32CubeIDE/STM32G474RETX_FLASH.ld) defines 512 KiB flash and 128 KiB RAM. It reserves a minimum 512 B C heap and 1,024 B main stack. The FreeRTOS heap (portable/MemMang/heap_4.c in the FreeRTOS submodule) is a 16,384 B static array expected in .bss. **Do not subtract it again from linker-reported free RAM.** Confirm placement in the map file.

| Allocation inside the FreeRTOS heap | Bytes |
|---|---:|
| Console stack, 512 words | 2,048 |
| LED stack, 256 words | 1,024 |
| Idle stack, 128 words | 512 |
| RX storage, 128 × uint16_t | 256 |
| Known subtotal | 3,840 |

The remaining 12,544 B is an upper bound before task and queue control structures, alignment and allocator overhead. Record actual free heap, minimum-ever free heap and stack margins on hardware. No measured memory figures are available here.

## Requirements coverage

| Firmware | System | Current state | Backlog references |
|---|---|---|---|
| F01 | S01 | Partial. RX and decoding share the console task. No motion dispatch or supervisor. | SM-02, SM-06, SM-08, SM-13 |
| F02 | S01, S06 | Partial. Basic parser tests pass. Motion parameters and on-board recovery remain untested. | SM-02, SM-07, SM-08 |
| F03 | S02, S04 | Pending slot discovery and addressing | SM-04, SM-09 |
| F04 | S03 | Pending driver configuration and readback | SM-11 |
| F05 | S03, S04 | Pending physical unit conversion | SM-10 |
| F06 | S03, S05 | Pending pulse generation and direction timing | SM-12 |
| F07 | S05 | Pending motion execution and independent stops | SM-13, SM-16 |
| F08 | S06 | Pending per-axis telemetry and latched faults | SM-14 |
| F09 | S07 | Pending supervised watchdog | SM-06 |
| F10 | S07 | Pending reset capture and safe restart | SM-05, SM-15 |

## GitHub issue candidates

SM identifiers are local planning references. Use each title as an issue, copy its dependencies and acceptance criteria, and link the applicable requirements above. Replace the dash in the Issue column with the GitHub issue link when filed. Attach test logs, measurements or review decisions before marking a requirement verified.

### Milestone 1 — Verify the board and expose diagnostics

| ID | Issue | Title | Depends on | Acceptance criteria |
|---|---|---|---|---|
| SM-01 | — | Reproduce Debug and Release builds and record memory usage | None | Initialize submodules recursively and import a clean checkout with linked sources. Both configurations find the linker script and build. Enable `-Wl,--print-memory-usage` in both. Attach toolchain versions, region totals, remaining bytes and map evidence for ucHeap. |
| SM-02 | — | Verify scheduler and UART on the Nucleo | SM-01 | With drivers disconnected, capture LD2 toggling at 500 ms intervals and the README serial exchanges. Send a burst that overflows RX, verify rejection and recovery with a fresh PING. |
| SM-03 | — | Add live system and memory diagnostics | SM-01 | Expose firmware version, uptime, current and minimum-ever free heap, task states and stack high-water marks with units. Retain task handles, enable required APIs and test under UART load. Verify allocation failure and stack overflow hooks in a controlled test build. |

### Milestone 2 — Define interfaces and safe startup

| ID | Issue | Title | Depends on | Acceptance criteria |
|---|---|---|---|---|
| SM-04 | — | Agree on the five-slot electrical and mechanical interface | None | Review keyed connectors, power budget, driver UART selection and isolation, presence detection, STEP/DIR/ENABLE pins, reset bias, limits and home inputs. Document per-stage specifications and resolve the open decisions below. |
| SM-05 | — | Inhibit drivers at reset and record reset causes | SM-04 | Capture reset flags before clearing. Verify STEP inactive and drivers inhibited during power-up, reset and brownout. Record BOR settings and scope traces. Discard queued moves and require explicit re-enable plus a fresh command. |
| SM-06 | — | Supervise critical tasks with IWDG | SM-02, SM-05 | Document deadlines and feed only when all critical tasks are healthy. Stall each separately and verify reset cause and inhibited restart. Repeat as tasks are added. |
| SM-07 | — | Specify the PC command protocol | None | Review framing, length, addressing, units, ranges, acknowledgements, errors, asynchronous events and communication-loss policy. Include valid and invalid exchanges and preserve bring-up commands. |
| SM-08 | — | Separate UART transport, decoding and dispatch | SM-02, SM-07 | Use bounded messages and non-blocking TX. Trace a valid command to a mock motion handler. Reject malformed, out-of-range and overflowed requests without dispatch. Verify recovery and error counters. |

### Milestone 3 — Prove one axis

| ID | Issue | Title | Depends on | Acceptance criteria |
|---|---|---|---|---|
| SM-09 | — | Discover cards and manage axis state | SM-04 | Keep slot identity separate from linear or rotary profiles. Simulate slots 1, 3 and 5 populated, reject absent slots and verify explicit enable, stop and fault transitions. Repeat on the motherboard when available. |
| SM-10 | — | Convert mm and degrees into signed pulse counts | None | Host-test 200 steps/rev, 16× and 1:1 gearing. Verify 90° gives 800 pulses and 5 mm at 5 mm/rev gives 3,200. Cover reverse travel, rounding, invalid inputs and overflow. |
| SM-11 | — | Configure and verify one TMC2209 | SM-05, SM-09 | Test UART CRC, current and microstep writes, readback and fault reporting. With the driver inhibited, disconnect UART and confirm enable remains blocked. |
| SM-12 | — | Generate and measure finite HRTIM STEP trains | SM-04 | With motor power disconnected, verify timer clock, calibration, frequency limits, pulse widths and DIR setup/hold. Capture exactly 1, 10 and 3,200 pulses in both directions during UART traffic. Verify output inhibition. |
| SM-13 | — | Execute single-axis motion profiles | SM-08, SM-09, SM-10, SM-12 | Using disconnected outputs or simulation, demonstrate jog, finite moves, acceleration, deceleration, repeated cycles and stop. Verify pulse counts and responsiveness during motion. |
| SM-14 | — | Report live axis status and latched faults | SM-09, SM-11, SM-13 | Report slot presence, state, commanded position and faults. Distinguish measured feedback from commanded position. Compare against pulse captures and injected faults. |
| SM-15 | — | Validate limits, homing and stopping before powered trials | SM-05, SM-06, SM-11, SM-13, SM-14 | Test limit, home, communication-loss and emergency-stop responses with simulated inputs and inhibited outputs. Review load-specific risks and hardware protections before a controlled powered test. Record travel, direction, stop and restart results. |

### Milestone 4 — Expand to five axes

| ID | Issue | Title | Depends on | Acceptance criteria |
|---|---|---|---|---|
| SM-16 | — | Run independent motion on five axes | SM-15 | Verify all five output mappings and simultaneous profiles. Stop one axis without disturbing the others. Test sparse card population and isolate a driver fault according to the agreed fault policy. |
| SM-17 | — | Run endurance and resource regression tests | SM-03, SM-16 | Agree on duration and limits. Log pulse counts, UART errors, CPU load, free heap, stack margins, missed deadlines and resets during sustained concurrent motion. Compare with the single-axis baseline. |

## Decisions to resolve before implementation

- **Hardware and mechanics (SM-04)** — Confirm power-off card changes, motor current and voltage, travel, lead, gearing, speed range, acceleration, precision, load orientation and feedback hardware. Agree on safe stopping for vertical loads.
- **Protocol and recovery (SM-07)** — Decide ASCII or binary framing, communication timeout and recovery behaviour. Define how profiles change without rebuilding and whether they must persist across power cycles.
- **Scope** — Independent axes are the draft target. Treat coordinated interpolation, backlash compensation, S-curves, StallGuard and persistent storage as separate proposals until approved.

A practical first split is SM-01 for firmware build support, SM-04 for hardware, SM-07 for the PC interface and SM-10 for host-tested motion mathematics. These can start independently.
