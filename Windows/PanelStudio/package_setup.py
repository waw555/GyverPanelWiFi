"""Assemble the x64 Windows installer using pinned upstream runtime archives."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
from urllib.request import urlretrieve
import zipfile

STUDIO = Path(__file__).resolve().parent
REPO = STUDIO.parents[1]
ASSETS = {
    "python.tar.gz": (
        "https://github.com/astral-sh/python-build-standalone/releases/download/20251205/"
        "cpython-3.12.12%2B20251205-x86_64-pc-windows-msvc-install_only_stripped.tar.gz",
        "56c5c94db15eb622778bae9e9854b1d7eb6ba100f681ddc0f5b6c0f764a35d45",
    ),
    "qemu.tar.xz": (
        "https://github.com/espressif/qemu/releases/download/esp-develop-9.2.2-20250817/"
        "qemu-xtensa-softmmu-esp_develop_9.2.2_20250817-x86_64-w64-mingw32.tar.xz",
        "ef550b912726997f3c1ff4a4fb13c1569e2b692efdc5c9f9c3c926a8f7c540fa",
    ),
    "arduino.zip": (
        "https://github.com/arduino/arduino-cli/releases/download/v1.3.1/arduino-cli_1.3.1_Windows_64bit.zip",
        "cfece6f356fdc9ca003cc3f0a488470030719c8e0e7bfce5e42ac9410d87441f",
    ),
}


def verified_asset(name, cache):
    url, expected = ASSETS[name]
    file = cache / name
    if not file.exists():
        urlretrieve(url, file)
    with file.open("rb") as stream:
        actual = hashlib.file_digest(stream, "sha256").hexdigest()
    if actual != expected:
        raise ValueError(f"SHA256 mismatch for {file}")
    return file


def stage(payload, cache, image):
    if image.stat().st_size != 4 * 1024 * 1024 or b"@GPF %u %u %d" not in image.read_bytes():
        raise ValueError("Expected a complete ESP32 emulator image produced by build.py")
    for item in ("python.tar.gz", "qemu.tar.xz"):
        with tarfile.open(verified_asset(item, cache)) as archive:
            archive.extractall(payload, filter="data")
    with zipfile.ZipFile(verified_asset("arduino.zip", cache)) as archive:
        archive.extractall(payload / "arduino/bin")
    for name in ("studio.py", "setup_dependencies.py", "InstallArduino.cmd", "README.md"):
        shutil.copyfile(STUDIO / name, payload / name)
    shutil.copyfile(image, payload / "base-flash.bin")
    ignore = shutil.ignore_patterns("__pycache__", "*.pyc")
    shutil.copytree(REPO / "libraries", payload / "libraries", ignore=ignore)
    shutil.copytree(REPO / "tools/FirmwareEmulator", payload / "tools/FirmwareEmulator", ignore=ignore)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--flash", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--makensis", default="makensis")
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    args.output.resolve().parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="gyver-studio-payload-") as work:
        payload = Path(work)
        stage(payload, args.cache, args.flash)
        prefix = "/" if os.name == "nt" else "-"
        subprocess.run([args.makensis, f"{prefix}DPAYLOAD={payload}",
                        f"{prefix}DOUTPUT={args.output.resolve()}", str(STUDIO / "Studio.nsi")], check=True)


if __name__ == "__main__":
    main()
