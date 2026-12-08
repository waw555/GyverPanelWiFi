"""Install Arduino board definitions in Studio's private tool directory."""
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
SDK = ROOT / "arduino"
CLI = SDK / "bin" / "arduino-cli.exe"
CONFIG = SDK / "arduino-cli.yaml"
INDEXES = [
    "https://raw.githubusercontent.com/esp8266/esp8266.github.io/master/stable/package_esp8266com_index.json",
    "https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json",
]
PLATFORMS = ("esp32:esp32@1.0.6", "esp8266:esp8266@2.7.4")


def main():
    conf = {
        "board_manager": {"additional_urls": INDEXES},
        "directories": {key: str(SDK / key) for key in ("data", "downloads", "user")},
        "build_cache": {"path": str(SDK / "cache")},
    }
    CONFIG.write_text(json.dumps(conf, ensure_ascii=False), encoding="utf-8")
    command = [str(CLI), "--config-file", str(CONFIG)]
    with (ROOT / "dependencies.log").open("w", encoding="utf-8") as log:
        for arguments in (("core", "update-index"), ("core", "install", *PLATFORMS)):
            try:
                subprocess.run(command + list(arguments), stdout=log, stderr=subprocess.STDOUT,
                               check=True, timeout=1200)
            except (OSError, subprocess.SubprocessError) as error:
                print(error, file=log)
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
