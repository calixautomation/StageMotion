# StageMotion system requirements · Draft 0.1

The first prototype uses one axis. The release target is three to five axes.

| ID | The system shall | Acceptance check |
|---|---|---|
| S01 | Use an STM32G474RE controller and communicate with a PC over UART through a USB serial bridge. | Exchange a status request and reply on the NUCLEO-G474RE. |
| S02 | Accept one to five removable single-axis cards through keyed high-density connectors on a custom motherboard. | Power down, change slot population and verify only fitted slots are available after restart. |
| S03 | Drive one 200-full-step/rev bipolar motor per card using a TMC2209 and HRTIM STEP output. | At 16× microstepping measure 3,200 STEP edges for one commanded motor revolution. |
| S04 | Allow any slot to control a linear stage in mm or rotary stage in degrees. | Swap stage profiles without rebuilding firmware and check the commanded pulse counts. |
| S05 | Support jog, incremental move, repeated cycles and stop on independently moving axes. | Run five different move profiles concurrently and stop one without interrupting the others. |
| S06 | Report slot presence, commanded position, motion state and faults to the PC. | Compare status with an empty slot, a moving axis and an injected fault. |
| S07 | Inhibit unintended motion at startup, watchdog reset and brownout recovery. | Capture STEP and enable during resets. Require explicit re-enable and a new command. |

## Decisions pending

- Confirm power-off card changes. Live insertion is outside this draft.
- Specify travel, speed, acceleration, accuracy, load, phase current and supply voltage per stage.
- Define travel limits, homing, communication-loss response and safe stopping for vertical loads before powered stage trials.
