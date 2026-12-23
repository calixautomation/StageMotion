# StageMotion memory budget

Use bytes throughout. Keep separate rows for CubeIDE Debug, Release and scripts/check.py (-Os). Compare the same compiler, flags and test workload. A dash means unmeasured. Record commit and toolchain with each result.

| Revision / build | Flash used | RAM reserved | RAM left | RAM change | Minimum free RTOS heap | Minimum stack left (console / LED / idle) |
|---|---:|---:|---:|---:|---:|---|
| [Baseline cc58bad](https://github.com/calixautomation/StageMotion/actions/runs/51225937725) | 13396 | 18800 | 112272 | baseline | — | — |
| [Diagnostics 15a2c47](https://github.com/calixautomation/StageMotion/actions/runs/51226141350) | 14052 | 18904 | 112168 | +104 | — | — |
| [HRTIM 4e62c0b](https://github.com/calixautomation/StageMotion/actions/runs/51228174797) | 14852 | 18912 | 112160 | +8 | — | — |
| Driver and first axis | — | — | — | — | — | — |
| Five axes | — | — | — | — | — | — |

All three measured rows use scripts/check.py with Arm GCC 13.2.rel1 at -Os. Diagnostics added 656 bytes of flash. The single-axis bench test added 800 bytes of flash and 8 bytes of RAM over diagnostics. Runtime margins require board testing.

1. Initialize submodules and clean-build both IDE profiles. Run python3 scripts/check.py for the separate GCC build. Save linker region reports and the map (build/StageMotion.map for GCC).
2. Subtract RAM used from 131072 and flash used from 524288. Check ucHeap in the map. The 16384-byte FreeRTOS arena includes dynamic task stacks and queues. Never subtract it twice. Linker headroom excludes additional runtime growth of the C heap and main stack.
3. Compare the diagnostics build with its parent. Investigate static RAM growth of 512 bytes or more. Exercise serial traffic, malformed frames and repeated queries. Record minimum heap and stack margins after each workload. Pre-diagnostics runtime values may be unavailable.
4. Repeat after each motion feature. Measure incremental cost per axis before deciding on external RAM. Revisit storage for OTA only in the final phase. No bootloader space is reserved yet.

UP_MS is the 1 kHz scheduler tick count modulo 2^32. RX_PENDING_ERROR indicates a pending receive error marker, not a cumulative fault count. Query SYS.TASKS again after a burst to capture the previous call’s stack use. Allocation failure and stack overflow hooks halt for debugger inspection.
