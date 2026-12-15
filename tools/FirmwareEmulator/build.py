#!/usr/bin/env python3
"""Build a full GyverPanelWiFi ESP32 flash image for the virtual panel."""
import argparse
import csv
from io import BytesIO
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
from tempfile import TemporaryDirectory

TOOL = Path(__file__).resolve().parent
REPO = TOOL.parents[1]
SKETCH = Path("firmware/GyverPanelWiFi_v1.16")
PREVIOUS_SKETCH = Path("firmware/GyverPanelWiFi_v1.15")
LEGACY_SKETCH = Path("firmware/GyverPanelWiFi_v1.14")
DEFAULT_ARDUINO = Path("/workspace/gyver-arduino")
FLASH_SIZE = 4 * 1024 * 1024
APP_OFFSET = 0x10000


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Expected exactly one occurrence of {old!r}")
    return text.replace(old, new)


def prepare_sketch(directory, ref):
    if ref is None and (REPO / SKETCH).is_dir():
        shutil.copytree(REPO / SKETCH, directory / SKETCH, ignore=shutil.ignore_patterns("*.zip"))
        return directory / SKETCH

    revision = ref or "origin/master"
    for sketch in (SKETCH, PREVIOUS_SKETCH, LEGACY_SKETCH):
        main = sketch / f"{sketch.name}.ino"
        if subprocess.run(["git", "cat-file", "-e", f"{revision}:{main.as_posix()}"],
                          cwd=REPO, stderr=subprocess.DEVNULL).returncode == 0:
            archive = subprocess.check_output(
                ["git", "archive", revision, "--", sketch.as_posix()], cwd=REPO,
            )
            with tarfile.open(fileobj=BytesIO(archive)) as files:
                files.extractall(directory, filter="data")
            return directory / sketch
    raise ValueError(f"No supported firmware sketch in {revision}")


def adapt_sketch(sketch, width, height, matrix_options):
    hard = sketch / "a_def_hard.h"
    text = hard.read_text(encoding="utf-8")
    start = text.index("#if defined(ESP32)\n#define WIDTH")
    end = text.index("#endif", start)
    profile = text[start:end]
    audio_options = {"USE_MP3": 0} if "#define USE_MP3 " in profile else {}
    for name, value in {
        "WIDTH": width, "HEIGHT": height, "USE_MQTT": 0, "USE_WEATHER": 0,
        "USE_POWER": 0, "USE_E131": 0, "USE_TM1637": 0,
        **audio_options, **matrix_options,
    }.items():
        profile, count = re.subn(rf"(?m)^(#define {name}[ \t]+)\d+", rf"\g<1>{value}", profile)
        if count != 1:
            raise ValueError(f"ESP32 profile is missing {name}")
    hard.write_text(text[:start] + profile + text[end:], encoding="utf-8")

    serial_log = sketch / "serial_log.h"
    if serial_log.is_file():
        # The virtual panel streams frames and receives commands over UART.
        config = serial_log.read_text(encoding="utf-8")
        config = re.sub(r"(?m)^(#define PANEL_SERIAL_LOG\s+)[01]\b", r"\g<1>1", config)
        serial_log.write_text(config, encoding="utf-8")

    main = sketch / f"{sketch.name}.ino"
    text = main.read_text(encoding="utf-8")
    led_setup = (
        "  startPanelLeds();" if "  startPanelLeds();" in text else
        "  FastLED.addLeds<WS2812, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS).setCorrection( TypicalLEDStrip );"
    )
    for old, new in [
        ('#include "a_def_soft.h"', '#include "bridge.h"'),
        (led_setup,
         "  FastLED.addLeds(&virtualPanel, leds, NUM_LEDS).setCorrection(TypicalLEDStrip);"),
        ("void setup() {", "void setup() {\n  virtualPanelInit();"),
        ("(int)(analogRead(0) ^ micros())", "1337"),
        ("  connectToNetwork();", "  // QEMU virtual panel is controlled over UART."),
        ("  ArduinoOTA.begin();", ""),
        ("  udp.begin(localPort);", ""),
        ("  setIdleTimer();\n}", "  setIdleTimer();\n  virtualPanelStart();\n}"),
        ("void loop() {", "void loop() {\n  virtualPanelRead();"),
    ]:
        if old.startswith("#include"):
            line = next(line for line in text.splitlines() if line.startswith(old))
            text = replace_once(text, line, line + "\n" + new)
        else:
            text = replace_once(text, old, new)
    text = text.replace("  startPanelHttp();", "").replace("  pollPanelHttp();", "")
    panel_api = sketch / "panel_api.ino"
    if panel_api.is_file() and "String panelEffectControl(" in panel_api.read_text(encoding="utf-8"):
        text = "#define VIRTUAL_PANEL_METADATA 1\n" + text
    main.write_text(text, encoding="utf-8")
    shutil.copyfile(TOOL / "bridge.h", sketch / "bridge.h")

    sd_card = sketch / "sdcard.ino"
    text = sd_card.read_text(encoding="utf-8")
    text = replace_once(text, "sd_card_ok = SD.begin(SD_CS_PIN);", "sd_card_ok = spiffs_ok;")
    sd_card.write_text(text.replace("SD.", "LittleFS."), encoding="utf-8")


def make_flash(output, sketch, core, arduino, width, height, sd, directory):
    partitions = core / "tools/partitions/huge_app.csv"
    with partitions.open() as table:
        fs = next(row for row in csv.reader(table, skipinitialspace=True) if row and row[0] == "spiffs")
    fs_offset, fs_size = int(fs[3], 0), int(fs[4], 0)
    data = sketch / "data"
    sd_files = data / f"{width}x{height}"
    if sd:
        sd_files.mkdir(exist_ok=True)
        for out_file in sorted(sd.glob("*.out")):
            shutil.copyfile(out_file, sd_files / out_file.name)
        if not any(sd_files.glob("*.out")):
            raise ValueError("--sd must contain Jinx! .out files")
    else:
        sd_files.mkdir(exist_ok=True)
        # Jinx! frames contain a marker byte followed by RGB pixels in strip order.
        with (sd_files / "demo.out").open("wb") as file:
            for frame in range(min(32, 262144 // (width * height * 3 + 1))):
                file.write(bytes([0]) + bytes(
                    channel
                    for pixel in range(width * height)
                    for channel in (
                        (pixel * 5 + frame * 8) % 256,
                        (pixel * 3 + frame * 4) % 256,
                        (pixel * 7 - frame * 8) % 256,
                    )
                ))
    packers = list((arduino / "data/packages/esp8266/tools/mklittlefs").glob("*/mklittlefs.exe" if os.name == "nt" else "*/mklittlefs"))
    if not packers:
        raise ValueError("mklittlefs is missing; install ESP8266 core 2.7.4 or provide its toolchain")
    fs_image = directory / "littlefs.bin"
    subprocess.run([str(packers[0]), "-c", str(data), "-b", "4096", "-p", "256",
                    "-s", str(fs_size), str(fs_image)], check=True)
    layout = [
        (0x1000, core / "tools/sdk/bin/bootloader_dio_40m.bin"),
        (0x8000, output / f"{sketch.name}.ino.partitions.bin"),
        (0xE000, core / "tools/partitions/boot_app0.bin"),
        (APP_OFFSET, output / f"{sketch.name}.ino.bin"),
        (fs_offset, fs_image),
    ]
    flash = bytearray(b"\xff" * FLASH_SIZE)
    limit = 0
    for offset, path in layout:
        content = path.read_bytes()
        if offset < limit or offset + len(content) > FLASH_SIZE:
            raise ValueError(f"Flash section is out of bounds: {path.name}")
        flash[offset:offset + len(content)] = content
        limit = offset + len(content)
    image = output / f"{sketch.name.replace('_v', '-v')}-flash.bin"
    image.write_bytes(flash)
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=DEFAULT_ARDUINO)
    parser.add_argument("--sketch", type=Path, help="Local Arduino sketch directory")
    parser.add_argument("--ref", help="Git ref with a supported firmware sketch; defaults to the current working sketch")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--width", type=int, default=16)
    parser.add_argument("--height", type=int, default=16)
    parser.add_argument("--angle", type=int, choices=range(4),
                        help="First LED corner: 0 bottom left, 1 top left, 2 top right, 3 bottom right")
    parser.add_argument("--direction", type=int, choices=range(4),
                        help="First strip direction: 0 right, 1 up, 2 left, 3 down")
    parser.add_argument("--layout", choices=("serpentine", "parallel"),
                        help="Strip routing (defaults to the sketch setting)")
    parser.add_argument("--sd", type=Path, help="Directory with Jinx! .out files for this matrix size")
    args = parser.parse_args()
    if not (1 <= args.width <= 127 and 1 <= args.height <= 127):
        parser.error("Matrix dimensions must be in 1..127")
    if (args.angle is None) != (args.direction is None):
        parser.error("--angle and --direction must be supplied together")
    matrix_options = {}
    if args.angle is not None:
        allowed = ((0, 1), (0, 3), (2, 3), (2, 1))
        if args.direction not in allowed[args.angle]:
            parser.error("--direction must point into the matrix from --angle")
        matrix_options.update(CONNECTION_ANGLE=args.angle, STRIP_DIRECTION=args.direction)
    if args.layout is not None:
        matrix_options["MATRIX_TYPE"] = int(args.layout == "parallel")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    core = args.arduino / "data/packages/esp32/hardware/esp32/1.0.6"
    env = os.environ.copy()
    if (args.arduino / "python").is_dir():
        env["PYTHONPATH"] = os.pathsep.join(filter(None, [str(args.arduino / "python"), env.get("PYTHONPATH")]))
    executable = ".exe" if os.name == "nt" else ""
    cli = args.arduino / "bin" / ("arduino-cli" + executable)
    ctags = args.arduino / "bin" / ("ctags" + executable)
    ctags_option = ["--build-property", f"runtime.tools.ctags.path={ctags.parent}"] if ctags.is_file() else []
    with TemporaryDirectory(prefix="gyver-firmware-") as work:
        directory = Path(work)
        if args.sketch:
            sketch = directory / args.sketch.name
            shutil.copytree(args.sketch.resolve(), sketch)
        else:
            sketch = prepare_sketch(directory, args.ref)
        adapt_sketch(sketch, args.width, args.height, matrix_options)
        subprocess.run(
            [str(cli), "--config-file", str(args.arduino / "arduino-cli.yaml"),
             "compile", "--fqbn", "esp32:esp32:esp32:PartitionScheme=huge_app,FlashMode=dio",
             "--jobs", "4", "--libraries", str(REPO / "libraries"),
             *ctags_option,
             "--build-property", "compiler.c.elf.extra_flags="
             "-Wl,--wrap=esp_dport_access_stall_other_cpu_start "
             "-Wl,--wrap=esp_dport_access_stall_other_cpu_end",
             "--output-dir", str(output), str(sketch)],
            check=True, env=env,
        )
        image = make_flash(output, sketch, core, args.arduino, args.width, args.height, args.sd, directory)
    print(image)


if __name__ == "__main__":
    main()
