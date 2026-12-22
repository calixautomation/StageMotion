"""Build the CubeIDE source list with GNU Arm and run native console tests."""
from pathlib import Path
import os
import subprocess
import xml.etree.ElementTree as ET

os.chdir(Path(__file__).resolve().parents[1])
ide = Path("firmware/STM32CubeIDE")
out = Path("build")
out.mkdir(exist_ok=True)

def run(*cmd):
    subprocess.run(cmd, check=True)

run("cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Ifirmware/Inc",
    "tests/console.c", "-o", out / "console")
run(out / "console")
print("Console tests passed", flush=True)

sources = sorted(ide.glob("Application/User/*.c")) + sorted(ide.glob("Application/Startup/*.s"))
for link in ET.parse(ide / ".project").iter("locationURI"):
    prefix = "$%7BPARENT-1-PROJECT_LOC%7D/"
    if not link.text.startswith(prefix):
        raise ValueError(link.text)
    path = ide.parent / link.text[len(prefix):]
    if not path.is_file():
        raise FileNotFoundError(path)
    if path.suffix == ".c":
        sources.append(path)

includes = []
for option in ET.parse(ide / ".cproject").iter("option"):
    if option.get("valueType") != "includePath":
        continue
    for item in option.findall("listOptionValue"):
        path = (ide / "Debug" / item.get("value")).resolve()
        if not path.is_dir():
            raise FileNotFoundError(path)
        if path not in includes:
            includes.append(path)

elf = out / "StageMotion.elf"
run("arm-none-eabi-gcc", "-mcpu=cortex-m4", "-mthumb", "-mfpu=fpv4-sp-d16",
    "-mfloat-abi=hard", "-Os", "-g", "-ffunction-sections", "-fdata-sections",
    "-DUSE_HAL_DRIVER", "-DSTM32G474xx", "-DUSE_NUCLEO_64",
    *["-I" + str(path) for path in includes], *sources,
    "-T", ide / "STM32G474RETX_FLASH.ld", "-Wl,--gc-sections", "-lnosys", "-o", elf)
run("arm-none-eabi-size", elf)
symbols = subprocess.check_output(["arm-none-eabi-nm", elf], text=True)
for handler in ("SysTick_Handler", "SVC_Handler", "PendSV_Handler", "LPUART1_IRQHandler"):
    if " T " + handler + "\n" not in symbols:
        raise RuntimeError("Missing strong handler " + handler)
