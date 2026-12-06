#!/usr/bin/env python3
"""Build a native renderer from the firmware sources and serve its debugger."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
from urllib.parse import parse_qs, urlsplit

TOOL = Path(__file__).resolve().parent
REPO = TOOL.parents[1]
SKETCH = Path("firmware/GyverPanelWiFi_v1.15/effects.ino")
LEGACY_SKETCH = Path("firmware/GyverPanelWiFi_v1.14/effects.ino")
FASTLED = REPO / "libraries/FastLED/src"
EFFECTS = {
    48: ("Светлячки 2", "lightersRoutine2"),
    51: ("Радуга 2", "rainbow2Routine"),
    52: ("Синелон", "sinelonRoutine"),
    53: ("Жонглёр", "juggleRoutine"),
    54: ("Радуга 3", "rainbow3Routine"),
    55: ("Конфетти 2", "confettiRoutine"),
    56: ("Синелон 2", "sinelone2Routine"),
}


def source(path, ref):
    if ref is None and (REPO / path).is_file():
        return (REPO / path).read_text(encoding="utf-8-sig")
    return subprocess.check_output(
        ["git", "show", f"{ref or 'origin/master'}:{path.as_posix()}"],
        cwd=REPO, encoding="utf-8-sig", stderr=subprocess.DEVNULL,
    )


def function(text, signature):
    # The firmware keeps the closing brace of top-level functions at column zero.
    match = re.search(rf"^{signature}\s*\{{.*?^\}}", text, re.MULTILINE | re.DOTALL)
    if not match:
        raise ValueError(f"Function not found: {signature}")
    return match.group()


def build_renderer(directory, ref):
    try:
        firmware = source(SKETCH, ref)
    except subprocess.CalledProcessError:
        firmware = source(LEGACY_SKETCH, ref)
    signatures = [rf"void {symbol}\(\s*\)" for _, symbol in EFFECTS.values()]
    signatures += [
        r"void addGlitter\([^\n]*\)", r"void nblendU8TowardU8\([^\n]*\)",
        r"CRGB fadeTowardColor\([^\n]*\)", r"void fadeTowardColor\([^\n]*\)",
    ]
    globals_ = re.search(r"^#define FRAMES_PER_SECOND[^\n]*\n(?:\s*\n)*uint8_t gHue[^\n]*", firmware, re.MULTILINE)
    if not globals_:
        raise ValueError("Firmware timing and hue declarations not found")
    (directory / "effects.inc").write_text(
        "\n\n".join([globals_.group(), *(function(firmware, s) for s in signatures)]),
        encoding="utf-8",
    )
    color = (FASTLED / "hsv2rgb.cpp").read_text()
    constants = "\n".join(re.findall(r"^#define K\d+[^\n]*", color, re.MULTILINE))
    (directory / "color.inc").write_text(
        constants + "\n" + function(color, r"void hsv2rgb_rainbow\( const CHSV& hsv, CRGB& rgb\)"),
    )
    trig = (FASTLED / "lib8tion/trig8.h").read_text()
    (directory / "wave.inc").write_text(function(trig, r"LIB8STATIC int16_t sin16_C\([^\n]*\)"))
    exe = directory / "renderer"
    subprocess.run(
        ["g++", "-std=c++17", "-O1", "-g", "-fsanitize=address,undefined",
         "-fno-sanitize-recover=all", "-no-pie", "-I", str(directory),
         "-I", str(FASTLED / "lib8tion"), str(TOOL / "renderer.cpp"), "-o", str(exe)],
        check=True,
    )
    return exe


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, renderer, **kwargs):
        self.renderer = renderer
        super().__init__(*args, directory=str(TOOL / "web"), **kwargs)

    def log_message(self, format, *args):
        try:
            super().log_message(format, *args)
        except OSError:
            # The cloud terminal can detach while the HTTP server is still running.
            pass

    def send_data(self, content, mime):
        self.send_response(200)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(content)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(content)

    def do_GET(self):
        url = urlsplit(self.path)
        if url.path == "/effects.json":
            self.send_data(json.dumps({key: value[0] for key, value in EFFECTS.items()}).encode(),
                           "application/json")
            return
        if url.path != "/frames":
            super().do_GET()
            return

        params = parse_qs(url.query)
        limits = {
            "effect": (48, 56), "width": (1, 128), "height": (1, 128),
            "seed": (0, 65535), "count": (1, 32), "step": (5, 200), "start": (0, 1200),
        }
        try:
            values = {key: int(params[key][0]) for key in limits}
            if values["effect"] not in EFFECTS or any(
                not low <= values[key] <= high for key, (low, high) in limits.items()
            ):
                raise ValueError()
        except (KeyError, ValueError):
            self.send_error(400, "Invalid simulation parameters")
            return

        pixels = values["width"] * values["height"]
        args = [values["effect"], pixels, values["seed"], values["count"],
                values["step"], values["start"]]
        try:
            result = subprocess.run([self.renderer, *map(str, args)], capture_output=True, timeout=10)
        except subprocess.TimeoutExpired:
            self.send_error(504, "Renderer timed out")
            return
        if result.returncode:
            print(result.stderr.decode(errors="replace"), flush=True)
            reason = result.stderr.decode(errors="replace").splitlines()
            detail = next((line for line in reason if line.startswith("Frame ")), "")
            self.send_error(422, detail or "Renderer reported an invalid memory access; see server log")
            return
        if len(result.stdout) != pixels * 3 * values["count"]:
            self.send_error(500, "Incomplete frame buffer")
            return
        self.send_data(result.stdout, "application/octet-stream")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--ref", help="Git ref for v1.14 (uses the working sketch if present)")
    args = parser.parse_args()
    with TemporaryDirectory(prefix="gyver-renderer-") as build:
        exe = build_renderer(Path(build), args.ref)
        with ThreadingHTTPServer((args.host, args.port), partial(Handler, renderer=exe)) as server:
            print(f"http://{args.host}:{server.server_port}", flush=True)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass


if __name__ == "__main__":
    main()
