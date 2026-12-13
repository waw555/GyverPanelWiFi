#!/usr/bin/env python3
"""Run ESP32 flash images in QEMU and serve their UART frames."""
import argparse
from hmac import compare_digest
from collections import deque
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
from threading import Condition, Lock, Thread
from time import monotonic
from urllib.parse import urlsplit

TOOL = Path(__file__).resolve().parent
FLASH_SIZE = 4 * 1024 * 1024
APP_OFFSET = 0x10000
APP_SIZE = 0x300000
BRIDGE_MARKER = b"@GPF %u %u %d"


class Firmware:
    def __init__(self, qemu, image):
        self.directory = TemporaryDirectory(prefix="gyver-qemu-")
        flash = Path(self.directory.name) / "flash.bin"
        flash.write_bytes(image)
        self.lock = Lock()
        self.ready = Condition(self.lock)
        self.configuration = False
        self.configuration_version = 0
        self.config_controls = None
        self.config_reply = None
        self.config_lock = Lock()
        self.effects = []
        self.selected = None
        self.frame = b""
        self.log = deque(maxlen=32)
        self.started = monotonic()
        try:
            self.process = subprocess.Popen(
                [str(qemu), "-machine", "esp32", "-display", "none", "-monitor", "none",
                 "-nic", "none", "-serial", "stdio", "-drive", f"file={flash},if=mtd,format=raw"],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            )
        except OSError:
            self.directory.cleanup()
            raise
        self.reader = Thread(target=self.read_serial, daemon=True)
        self.reader.start()

    def read_serial(self):
        serial = self.process.stdout
        while line := serial.readline(8192):
            header = re.search(rb"@GPF (\d{1,3}) (\d{1,3}) (-?\d+)\r?\n$", line)
            if header:
                width, height, effect = map(int, header.groups())
                if not 1 <= width <= 127 or not 1 <= height <= 127:
                    continue
                count = width * height * 3
                pixels = serial.read(count)
                if len(pixels) != count:
                    return
                with self.lock:
                    self.frame = bytes((width, height, effect & 0xFF)) + pixels
                continue
            with self.lock:
                event = line.find(b"@GPE ")
                selection = re.search(rb"@GPS (\d+)\r?\n$", line)
                if event >= 0:
                    self.effects = line[event + 5:].decode(errors="replace").strip().split(",")
                elif match := re.search(rb"@GPA ([12])\r?\n$", line):
                    self.configuration = True
                    self.configuration_version = int(match[1])
                elif match := re.search(rb"@GPM (\d+)\t([^\t\r\n]*)\t([^\r\n]*)\r?\n$", line):
                    self.config_controls = (int(match[1]), *(part.decode("utf-8", "replace") for part in match.groups()[1:]))
                    self.ready.notify_all()
                elif match := re.search(rb"@GPC (\d+) (\d+) (\d+) (\d+) (\d+)\r?\n$", line):
                    self.config_reply = tuple(map(int, match.groups()))
                    self.ready.notify_all()
                elif selection:
                    self.selected = int(selection[1])
                elif line.strip():
                    self.log.append(line.decode(errors="replace").strip()[-400:])

    def select(self, effect):
        with self.lock:
            if not 0 <= effect < len(self.effects) or not self.effects[effect]:
                raise ValueError("Эффект отсутствует в загруженной прошивке")
            self.process.stdin.write(f"{effect}\n".encode())
            self.process.stdin.flush()

    def config(self, payload):
        if not isinstance(payload, dict) or type(payload.get("id")) is not int:
            raise ValueError("Неверный номер эффекта")
        effect = payload["id"]
        action = payload.get("action")
        if action in ("read", "reset"):
            command = f"{'Q' if action == 'read' else 'R'} {effect}"
        elif action == "write":
            values = [payload.get(name) for name in ("speed", "contrast", "density", "style")]
            if any(type(n) is not int or not 0 <= n <= 255 for n in values) or values[1] < 10:
                raise ValueError("Неверные параметры эффекта")
            command = " ".join(map(str, ["P", effect, *values]))
        else:
            raise ValueError("Неизвестная операция")
        with self.config_lock, self.ready:
            if not self.configuration or not 0 <= effect < len(self.effects) or not self.effects[effect]:
                raise ValueError("Настройки недоступны для загруженного образа")
            self.config_reply = None
            self.config_controls = None
            self.process.stdin.write((command + "\n").encode())
            self.process.stdin.flush()
            if not self.ready.wait_for(lambda: self.config_reply is not None and
                                       self.config_reply[0] == effect and
                                       (self.configuration_version < 2 or (
                                           self.config_controls is not None and
                                           self.config_controls[0] == effect)), timeout=3):
                raise ValueError("Прошивка не ответила на запрос параметров")
            response = dict(zip(("id", "speed", "contrast", "density", "style"), self.config_reply))
            if self.config_controls:
                response["densityControl"], response["styleControl"] = self.config_controls[1:]
            return response

    def status(self):
        with self.lock:
            return dict(effects=self.effects, selected=self.selected, configuration=self.configuration, log="\n".join(self.log),
                        running=self.process.poll() is None, timedOut=not self.effects and monotonic() - self.started > 12)

    def close(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.reader.join(timeout=3)
        self.process.stdin.close()
        self.process.stdout.close()
        self.directory.cleanup()


class Emulator:
    def __init__(self, qemu, flash):
        self.qemu = qemu
        self.base = flash
        self.lock = Lock()
        self.firmware = Firmware(qemu, flash)

    def load(self, uploaded):
        if len(uploaded) == FLASH_SIZE and uploaded[0x1000] == 0xE9 and uploaded[APP_OFFSET] == 0xE9:
            image = uploaded
        elif 24 <= len(uploaded) <= APP_SIZE and uploaded[0] == 0xE9:
            image = (self.base[:APP_OFFSET] + uploaded +
                     b"\xff" * (APP_SIZE - len(uploaded)) + self.base[APP_OFFSET + APP_SIZE:])
        else:
            raise ValueError("Ожидается ESP32 .ino.bin или полный образ flash 4 МБ")
        if BRIDGE_MARKER not in image[APP_OFFSET:APP_OFFSET + APP_SIZE]:
            raise ValueError("В прошивке отсутствует UART-мост виртуальной панели. Соберите образ через build.py")
        with self.lock:
            new = Firmware(self.qemu, image)
            old, self.firmware = self.firmware, new
            old.close()


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, emulator, shutdown_token=None, **kwargs):
        self.emulator = emulator
        self.shutdown_token = shutdown_token
        super().__init__(*args, directory=str(TOOL / "web"), **kwargs)

    def log_message(self, format, *args):
        try:
            super().log_message(format, *args)
        except OSError:
            # The cloud terminal can detach while the HTTP server is still running.
            pass

    def log_request(self, code="-", size="-"):
        if self.path not in ("/api/frame", "/api/status") or str(code)[0] != "2":
            super().log_request(code, size)

    def reply(self, body, mime="application/json", status=200):
        if mime == "application/json":
            body = json.dumps(body, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = urlsplit(self.path).path
        if path == "/api/status":
            self.reply(self.emulator.firmware.status())
        elif path == "/api/frame":
            self.reply(self.emulator.firmware.frame, "application/octet-stream")
        else:
            super().do_GET()

    def do_POST(self):
        path = urlsplit(self.path).path
        if path == "/api/shutdown":
            supplied = self.headers.get("X-Studio-Token", "")
            if not self.shutdown_token or not supplied.isascii() or not compare_digest(self.shutdown_token, supplied):
                self.send_error(403)
                return
            self.reply({"ok": True})
            Thread(target=self.server.shutdown, daemon=True).start()
            return
        if path not in ("/api/firmware", "/api/effect", "/api/config"):
            self.send_error(404)
            return
        try:
            size = int(self.headers.get("Content-Length", "-1"))
            limit = {"/api/firmware": FLASH_SIZE, "/api/effect": 3, "/api/config": 256}[path]
            if not 1 <= size <= limit:
                raise ValueError("Недопустимый размер запроса")
            self.connection.settimeout(10)
            body = self.rfile.read(size)
            if len(body) != size:
                raise ValueError("Неполный запрос")
            if path == "/api/firmware":
                self.emulator.load(body)
            elif path == "/api/config":
                self.reply(self.emulator.firmware.config(json.loads(body)))
                return
            else:
                if not body.isdigit():
                    raise ValueError("Некорректный номер эффекта")
                self.emulator.firmware.select(int(body))
        except (ValueError, OSError) as error:
            self.reply({"error": str(error)}, status=400)
            return
        self.reply({"ok": True})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True, help="Espressif qemu-system-xtensa")
    parser.add_argument("--flash", type=Path, required=True, help="Default 4 MiB emulator image")
    parser.add_argument("--port", type=int, default=8766)
    parser.add_argument("--shutdown-token", help=argparse.SUPPRESS)
    args = parser.parse_args()
    base = args.flash.read_bytes()
    if (len(base) != FLASH_SIZE or base[0x1000] != 0xE9 or base[APP_OFFSET] != 0xE9
            or BRIDGE_MARKER not in base[APP_OFFSET:APP_OFFSET + APP_SIZE]):
        parser.error("--flash must be the full ESP32 image produced by build.py")
    emulator = Emulator(args.qemu.resolve(), base)
    try:
        with ThreadingHTTPServer(("127.0.0.1", args.port), partial(Handler, emulator=emulator, shutdown_token=args.shutdown_token)) as server:
            print(f"http://127.0.0.1:{server.server_port}", flush=True)
            server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        emulator.firmware.close()


if __name__ == "__main__":
    main()
