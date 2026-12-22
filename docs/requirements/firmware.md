# StageMotion firmware requirements · Draft 0.1

Parent IDs refer to [system requirements](system.md). Each row defines a planned test.

| ID | Parent | Firmware shall | Verify by |
|---|---|---|---|
| F01 | S01 | Run FreeRTOS tasks for UART reception, command decoding, motion control and health supervision. Pass bounded messages between tasks. | Trace a PC command from RX to motion dispatch. |
| F02 | S01, S06 | Reject malformed, oversized and unsupported commands with an error and no motion. | Send invalid frames followed by a valid status request. |
| F03 | S02, S04 | Discover occupied slots at boot and keep slot ID separate from stage type. Reject moves to absent slots. | Populate only slots 1, 3 and 5 and address all five. |
| F04 | S03 | Configure and verify each TMC2209 current and microstep setting before enabling it. | Disconnect one driver UART and confirm that axis remains disabled. |
| F05 | S03, S04 | Convert distance or angle to integer pulses using 200 steps/rev, microsteps, gearing and linear lead. | At 1:1 and 16×, check 90° gives 800 pulses and 5 mm with 5 mm/rev gives 3,200. |
| F06 | S03, S05 | Generate STEP edges with independent HRTIM timing units and enforce driver DIR timing. | Capture 1, 10 and 3,200 pulses in both directions during UART traffic. |
| F07 | S05 | Execute jog, finite moves, cycles and per-axis stops without blocking other axes. | Check five simultaneous pulse trains and cycle counts. |
| F08 | S06 | Report commanded position separately from physical feedback, plus presence, state and latched faults. | Compare reports against pulse captures and induced driver faults. |
| F09 | S07 | Refresh IWDG only while all critical tasks meet their health deadlines. | Stall each critical task separately and verify watchdog reset. |
| F10 | S07 | Record reset flags before clearing them, discard pending moves and start with STEP inactive and drivers inhibited. | Test watchdog reset and supply ramps with BOR configured. Verify no automatic restart. |

Board dependencies include hardware disable bias during reset and verified BOR option bytes. Confirm the timing range, watchdog deadlines and BOR threshold during bring-up.
