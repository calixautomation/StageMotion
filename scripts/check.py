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

# Resolve the linker options used by the IDE, including the Release profile.
profiles = {c.get("name"): c for c in ET.parse(ide / ".cproject").iter("configuration")}
scripts = set()
for name in ("Debug", "Release"):
    for lang in ("c", "cpp"):
        key = f"com.st.stm32cube.ide.mcu.gnu.managedbuild.tool.{lang}.linker.option.script"
        option = profiles[name].find(f".//option[@superClass='{key}']")
        if option is None:
            raise ValueError(f"{name} {lang}: missing linker script setting")
        value = option.get("value", "").replace("${ProjDirPath}", str(ide.resolve()))
        script = (ide / name / value).resolve()
        if not script.is_file():
            raise FileNotFoundError(f"{name} {lang}: {script}")
        scripts.add(script)
if len(scripts) != 1:
    raise ValueError(f"Inconsistent linker scripts: {scripts}")
linker_script = scripts.pop()

elf = out / "StageMotion.elf"
run("arm-none-eabi-gcc", "-mcpu=cortex-m4", "-mthumb", "-mfpu=fpv4-sp-d16",
    "-mfloat-abi=hard", "-Os", "-g", "-ffunction-sections", "-fdata-sections",
    "-DUSE_HAL_DRIVER", "-DSTM32G474xx", "-DUSE_NUCLEO_64",
    *["-I" + str(path) for path in includes], *sources,
    "-T", linker_script, "-Wl,--gc-sections,--print-memory-usage", "-Wl,-Map=build/StageMotion.map", "-lnosys", "-o", elf)
run("arm-none-eabi-size", elf)
symbols = subprocess.check_output(["arm-none-eabi-nm", elf], text=True)
for handler in ("SysTick_Handler", "SVC_Handler", "PendSV_Handler", "LPUART1_IRQHandler", "HRTIM1_TIMA_IRQHandler"):
    if " T " + handler + "\n" not in symbols:
        raise RuntimeError("Missing strong handler " + handler)
