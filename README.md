# StageMotion

Independent STM32G474RE project for modular linear and rotary stages.

- [System requirements](docs/requirements/system.md)
- [Firmware requirements and verification](docs/requirements/firmware.md)

## First board check

1. Extract the entire repository. In STM32CubeIDE, use File → Import → General → Existing Projects into Workspace.
2. Select the firmware/STM32CubeIDE directory. Leave “Copy projects into workspace” unchecked because sources are linked from the parent folder.
3. Build Debug and run via ST-LINK on a NUCLEO-G474RE with no motor hardware attached. Expect LD2 to toggle every 100 ms.

This baseline tests board startup only. FreeRTOS, UART command processing, HRTIM and TMC2209 are planned. The CubeMX file firmware/StageMotion.ioc accompanies the ST example. The LED setup is in C. Generate into a temporary folder and compare changes before replacing project files.

## Upstream sources

Adapted from STMicroelectronics [STM32CubeG4 GPIO_IOToggle](https://github.com/STMicroelectronics/STM32CubeG4/tree/master/Projects/NUCLEO-G474RE/Examples/GPIO/GPIO_IOToggle). Project names and links were adjusted for this repository. Included sources come from STM32CubeG4, cmsis-device-g4, stm32g4xx-hal-driver and stm32g4xx-nucleo-bsp. See the bundled license files under firmware and Drivers.
