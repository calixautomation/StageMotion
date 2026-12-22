# Firmware dependencies

Git records exact commits in the parent tree. The table describes the migration baseline.
Run `git submodule status` for current revisions. Each upstream license stays in its submodule.

| Component | Initial tag | Commit |
|---|---|---|
| [FreeRTOS/FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/0adc196d4bd52a2d91102b525b0aafc1e14a2386) | V11.2.0 | `0adc196d4bd52a2d91102b525b0aafc1e14a2386` |
| [STMicroelectronics/stm32g4xx-hal-driver](https://github.com/STMicroelectronics/stm32g4xx-hal-driver/tree/f5929f431f9effe45fbe18f5337e4753ced9ac92) | v1.2.7 | `f5929f431f9effe45fbe18f5337e4753ced9ac92` |
| [STMicroelectronics/cmsis-device-g4](https://github.com/STMicroelectronics/cmsis-device-g4/tree/25664ddc3a7624ae9627ae8c4c672073dc5b2539) | v1.2.6 | `25664ddc3a7624ae9627ae8c4c672073dc5b2539` |
| [STMicroelectronics/stm32g4xx-nucleo-bsp](https://github.com/STMicroelectronics/stm32g4xx-nucleo-bsp/tree/712b51b93c6eff3fc6da641ce0bd11d052d144c8) | v1.0.6 | `712b51b93c6eff3fc6da641ce0bd11d052d144c8` |
| [ARM-software/CMSIS_5](https://github.com/ARM-software/CMSIS_5/tree/2b7495b8535bdcb306dac29b9ded4cfb679d7e5c) | 5.9.0 | `2b7495b8535bdcb306dac29b9ded4cfb679d7e5c` |

The ST project template, startup, linker script and application configuration remain local.
The IDE links only required sources, including the GCC ARM_CM4F port and heap_4.
HAL v1.2.7 restores an explicit UART disable during deinitialization. CMSIS Core
now comes from the Arm CMSIS_5 release. Check LD2 and LPUART1 on the board after migration.

## Build

Initialize dependencies with `git submodule update --init`. On Ubuntu install
`gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi libnewlib-dev gcc libc6-dev python3`.
Run `python3 scripts/check.py` at the repository root. It tests the parser,
validates CubeIDE links, builds build/StageMotion.elf and checks interrupt symbols.
This verifies the source list with GCC. It does not launch CubeIDE or exercise hardware.
Dependency commits are pinned. Compiler package versions can vary between runners.

## Update review

Once the configuration lands on main, Dependabot checks Git submodules and Actions
each Monday at 09:00 India time. Follow StageMotion pull requests in GitHub notifications.
Submodule proposals can follow upstream branch commits between releases. For explicit
release alerts, use Watch → Custom → Releases on the upstream repositories listed above.

1. Review the diff and upstream release notes. Check that the proposed SHA belongs to the intended release.
2. For a manual change, fetch tags in the submodule and check out the selected tag detached.
   Stage only the submodule path in the parent repository. Avoid bulk remote updates.
3. Check the firmware build and test LD2, PING and SYS.STATUS on the board. Review manually before merging.
4. To roll back, revert the migration or update commit and run `git submodule update --init`.

The workflow never merges changes. Enforcing reviews or required checks uses separate repository settings.
