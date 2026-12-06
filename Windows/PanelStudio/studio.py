"""GyverPanel Studio. Uses Espressif QEMU and Arduino CLI inside WSL on Windows."""

import os
from pathlib import Path, PurePosixPath
import queue
import stat
import subprocess
import tempfile
import threading
import time
import tkinter as tk
from tkinter import filedialog, ttk
from urllib.error import URLError
from urllib.request import build_opener, ProxyHandler, Request
import webbrowser
import zipfile


PORT = 8766
IMAGE_LIMIT = 4 * 1024 * 1024
PREVIEW = f"http://127.0.0.1:{PORT}"
HTTP = build_opener(ProxyHandler({}))


def unpack_sketch(archive, directory):
    with zipfile.ZipFile(archive) as source:
        entries = source.infolist()
        if len(entries) > 1024 or sum(entry.file_size for entry in entries) > 32 * 1024 * 1024:
            raise ValueError("Архив слишком большой")
        for entry in entries:
            name = PurePosixPath(entry.filename)
            if (name.is_absolute() or ".." in name.parts or "\\" in entry.filename or
                    ":" in entry.filename or stat.S_ISLNK(entry.external_attr >> 16)):
                raise ValueError("Недопустимый путь в архиве")
        source.extractall(directory)
    candidates = [p for p in directory.rglob("*.ino") if p.stem == p.parent.name]
    if len(candidates) != 1:
        raise ValueError("В ZIP должен быть один скетч Arduino с именем папки")
    return candidates[0].parent


def linux_path(path):
    if os.name == "nt":
        return subprocess.check_output(["wsl.exe", "--", "wslpath", "-a", str(path)], text=True).strip()
    return str(path)


def linux_command(*args):
    return ["wsl.exe", "--", *args] if os.name == "nt" else list(args)


class Studio:
    def __init__(self, root):
        self.root = root
        self.root.title("GyverPanel Studio")
        self.root.geometry("680x420")
        self.events = queue.Queue()
        self.process = None
        self.work = tempfile.TemporaryDirectory(prefix="gyver-studio-")
        self.directory = Path(self.work.name)
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        body = ttk.Frame(root, padding=18)
        body.pack(fill="both", expand=True)
        body.columnconfigure(1, weight=1)
        self.host = self.entry(body, 0, "Адрес панели", "192.168.4.1")
        ttk.Button(body, text="Панель в браузере", command=self.open_panel).grid(row=0, column=2, padx=8)
        self.repo = self.entry(body, 1, "Репозиторий в WSL", "/workspace/GyverPanelWiFi")
        self.arduino = self.entry(body, 2, "Arduino SDK", "/workspace/gyver-arduino")
        self.qemu = self.entry(body, 3, "Espressif QEMU", "/workspace/gyver-qemu/qemu/bin/qemu-system-xtensa")
        self.base = self.entry(body, 4, "Базовый flash-образ", "/workspace/gyver-qemu/v1.16/panel-16x16/GyverPanelWiFi-v1.16-flash.bin")
        dims = ttk.Frame(body)
        dims.grid(row=5, column=0, columnspan=3, sticky="w", pady=6)
        ttk.Label(dims, text="Размер").pack(side="left")
        self.width = tk.StringVar(value="16")
        self.height = tk.StringVar(value="16")
        for entry in (self.width, self.height):
            ttk.Entry(dims, width=5, textvariable=entry).pack(side="left", padx=5)
        ttk.Label(dims, text="Первый столбец вверх · зигзаг").pack(side="left", padx=8)
        self.corner = ttk.Combobox(dims, values=["Снизу слева", "Снизу справа"], state="readonly", width=16)
        self.corner.current(0)
        self.corner.pack(side="left")
        self.load_button = ttk.Button(body, text="Загрузить BIN или ZIP", command=self.select_file)
        self.load_button.grid(row=6, column=0, sticky="w", pady=12)
        ttk.Button(body, text="Открыть эмулятор", command=lambda: webbrowser.open(PREVIEW)).grid(row=6, column=1, sticky="w")
        self.status = tk.StringVar(value="Подключитесь к панели или выберите образ для эмулятора.")
        ttk.Label(body, textvariable=self.status, wraplength=620).grid(row=7, column=0, columnspan=3, sticky="w")
        root.after(100, self.poll)

    def entry(self, parent, row, label, default):
        ttk.Label(parent, text=label).grid(row=row, column=0, sticky="w", padx=(0, 10), pady=5)
        value = tk.StringVar(value=default)
        ttk.Entry(parent, textvariable=value).grid(row=row, column=1, sticky="ew")
        return value

    def open_panel(self):
        import ipaddress
        try:
            address = ipaddress.IPv4Address(self.host.get().strip())
        except ipaddress.AddressValueError:
            self.status.set("Введите IPv4-адрес панели.")
            return
        webbrowser.open(f"http://{address}/")

    def select_file(self):
        path = filedialog.askopenfilename(filetypes=[("Прошивка или скетч", "*.bin *.zip")])
        if not path:
            return
        try:
            width, height = int(self.width.get()), int(self.height.get())
            if not (1 <= width <= 127 and 1 <= height <= 127):
                raise ValueError()
        except ValueError:
            self.status.set("Ширина и высота должны быть от 1 до 127.")
            return
        self.load_button.configure(state="disabled")
        self.status.set("Подготовка образа…")
        config = tuple(field.get().strip() for field in (self.repo, self.arduino, self.qemu, self.base))
        angle = "0" if self.corner.current() == 0 else "3"
        threading.Thread(target=self.worker, args=(Path(path), config, width, height, angle), daemon=True).start()

    def worker(self, path, config, width, height, angle):
        repo, arduino, qemu, base = config
        try:
            with tempfile.TemporaryDirectory(dir=self.directory) as temporary:
                working = Path(temporary)
                if path.suffix.lower() == ".zip":
                    sketch = unpack_sketch(path, working)
                    output = working / "output"
                    build = linux_command("python3", repo + "/tools/FirmwareEmulator/build.py",
                                          "--arduino", arduino, "--sketch", linux_path(sketch), "--output",
                                          linux_path(output), "--width", str(width), "--height", str(height),
                                          "--angle", angle, "--direction", "1", "--layout", "serpentine")
                    result = subprocess.run(build, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=360)
                    if result.returncode:
                        raise ValueError("Сборка остановилась: " + "\n".join(result.stdout.strip().splitlines()[-8:]))
                    path, = output.glob("*-flash.bin")
                if path.stat().st_size > IMAGE_LIMIT:
                    raise ValueError("Размер образа превышает 4 МиБ")
                try:
                    with HTTP.open(PREVIEW + "/api/status", timeout=1):
                        pass
                except (URLError, TimeoutError):
                    if path.stat().st_size == IMAGE_LIMIT:
                        start_image = self.directory / "base-flash.bin"
                        start_image.write_bytes(path.read_bytes())
                        base = linux_path(start_image)
                    self.process = subprocess.Popen(linux_command("python3", repo + "/tools/FirmwareEmulator/serve.py",
                                                    "--qemu", qemu, "--flash", base, "--port", str(PORT)))
                    deadline = time.monotonic() + 12
                    while True:
                        try:
                            with HTTP.open(PREVIEW + "/api/status", timeout=1):
                                break
                        except (URLError, TimeoutError):
                            if self.process.poll() is not None or time.monotonic() >= deadline:
                                raise ValueError("Эмулятор не запустился. Проверьте пути QEMU и базового образа.")
                            time.sleep(0.25)
                request = Request(PREVIEW + "/api/firmware", data=path.read_bytes(), method="POST")
                with HTTP.open(request, timeout=25) as response:
                    response.read()
            self.events.put((True, "Образ загружен. Список эффектов появится после запуска прошивки."))
        except (OSError, ValueError, zipfile.BadZipFile, subprocess.SubprocessError) as error:
            body = error.read().decode(errors="replace") if hasattr(error, "read") else str(error)
            self.events.put((False, body))

    def poll(self):
        while not self.events.empty():
            ok, message = self.events.get()
            self.status.set(message)
            self.load_button.configure(state="normal")
            if ok:
                webbrowser.open(PREVIEW)
        self.root.after(100, self.poll)

    def close(self):
        if self.process and self.process.poll() is None:
            self.process.terminate()
        self.work.cleanup()
        self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    Studio(window)
    window.mainloop()
