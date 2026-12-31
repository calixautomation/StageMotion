# TMC2209 probe bench record

[Issue #12](https://github.com/calixautomation/StageMotion/issues/12) remains open. This record summarizes local work on a NUCLEO-G474RE. The tested firmware commit and original captures are pending. The documentation commit does not identify the tested binary.

## Local implementation and host tests

The local implementation uses a driver instance with a copied configuration, a UART transport and a host fake. Initialization validates the configuration without UART traffic. The read path handles optional local echo, frame validation, CRC and 32-bit register reconstruction. The probe reads IOIN once at startup and checks VERSION. The existing GUI and console use LPUART1 separately.

The developer reported H1–H6 and the console suite passing. A deliberate assertion failure returned nonzero and the restored suite returned zero. The final runner log still needs to be attached. The firmware and host tests are pending upload.

For the implementation branch, use a POSIX shell and a C11 compiler with assertions enabled. From the repository root run `sh tests/run_host.sh` and record the exit status immediately. Check the filename before review because an earlier run used `tests/run_hosts.sh`. The required runner builds each suite with `-std=c11 -Wall -Wextra -Werror`, reports each result and exits nonzero on compile or test failure. To extend it, add a separate test executable, link the production module with any host fakes, then add its build and execution to the runner. Keep fakes out of CubeIDE.

## Bench configuration

Motor disconnected. USART1 at 115200 baud, 8N1, address 0, 10 ms configured timeout. MS1 and MS2 grounded. The two 10 kΩ resistors remained in place for the combined reset test.

| Nucleo | Signal | Intended connection |
| --- | --- | --- |
| D1 / PC4 | USART1 TX | Series 1 kΩ branch to PDN_UART |
| D0 / PC5 | USART1 RX | Direct PDN_UART branch |
| D8 / PA9 | ENN | 10 kΩ pull-up to 3.3 V |
| D6 / PB10 | STEP | 10 kΩ pull-down to GND |
| D7 / PA8 | DIR | Initially low |
| 3V3 and GND | VIO and reference | Common logic ground with analyzer |

The carrier's printed CLK/TX labels and onboard resistor routing remain unverified. Check the actual carrier against its schematic before reuse. The powered capture showed unexpected activity on the channels assigned to ENN and NRST. Keep the supply isolated during wiring checks. Verify grounding, probe placement, supply protection and local bulk decoupling before repeating the powered test.

## Expected and observed results

| Test | Expected | Observed |
| --- | --- | --- |
| B1 connected | Request `05 00 06 6F`, valid eight-byte reply, VERSION `0x21` and raw IOIN | No successful identification. Debugger showed HAL_OK for initialization, probe_complete 1, TMC2209_UART_ERROR, elapsed 0 ticks. No verified reply. A fresh probe after VM became available was not confirmed. |
| B2 absent | Bounded timeout and responsive console, then successful B1 after reconnection | Request decoded correctly. TMC2209_TIMEOUT after 11 ms for a 10 ms setting. Cause of the extra tick unverified. Reconnection check remains open. |
| B3 reset | ENN stays high and STEP has zero rising edges through reset and both probe outcomes | With driver absent, STEP initially rose during reset. After adding the pull-down it stayed low. Combined capture with both resistors showed ENN high and STEP low. Connected result inconclusive. |
| B4 regression | Each console reply and GUI echo once in order after both outcomes | Passed after timeout. Successful-probe path pending. |

For B3, record 20 M samples at 4 MHz across reset. Label the probes in each capture. The absent combined test used D0 ENN, D1 STEP and D4 NRST. The connected setup assigned D0 TX, D1 RX, D2 ENN, D3 STEP and D4 NRST. Recheck CH4 independently because an earlier ground check failed. For B1, correlate reset release and the UART trace with a fresh probe_complete transition. A four-byte echo alone cannot establish success.

For B4, check `PING` → `PONG` and `SYS.STATUS` → `OK CLK=170000000 MOTION=OFF`. Close the terminal before opening the GUI. In Linear Stage mode press and release Forward, press and release Reverse, then step forward and reverse. The reported echo sequence was `C1Z S1Z D1Z S1Z F1Z G1Z`.

## Build evidence

Reported Debug totals in bytes. Repeat comparable clean builds before review.

| Region | Baseline | Local incremental build | Change |
| --- | ---: | ---: | ---: |
| Flash | 19,272 | 21,744 | +2,472 |
| RAM | 18,400 | 18,576 | +176 |

Before marking ready, attach the tested Git SHA, runner output, analyzer captures, successful IOIN value, connected reset and regression results, and clean build totals.
