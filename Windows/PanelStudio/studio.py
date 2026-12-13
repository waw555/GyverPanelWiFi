"""Native desktop control and QEMU preview for GyverPanelWiFi."""

import ipaddress
import json
import os
import socket
import sys
from pathlib import Path, PurePosixPath, PureWindowsPath
import queue
import secrets
import stat
import subprocess
import tempfile
import threading
import time
import tkinter as tk
from tkinter import filedialog, messagebox, ttk
from urllib.error import URLError
from urllib.request import build_opener, ProxyHandler, Request
from urllib.parse import urlencode
import zipfile


IMAGE_LIMIT = 4 * 1024 * 1024
HTTP = build_opener(ProxyHandler({}))


def unpack_sketch(archive, directory):
    with zipfile.ZipFile(archive) as source:
        entries = source.infolist()
        if len(entries) > 1024 or sum(entry.file_size for entry in entries) > 32 * 1024 * 1024:
            raise ValueError("Архив слишком большой")
        for entry in entries:
            name = PurePosixPath(entry.filename)
            if (name.is_absolute() or ".." in name.parts or "\\" in entry.filename or
                    ":" in entry.filename or stat.S_ISLNK(entry.external_attr >> 16) or
                    any(part.rstrip(" .") != part or PureWindowsPath(part).is_reserved() for part in name.parts)):
                raise ValueError("Недопустимый путь в архиве")
        source.extractall(directory)
    candidates = [p for p in directory.rglob("*.ino") if p.stem == p.parent.name]
    if len(candidates) != 1:
        raise ValueError("В ZIP должен быть один скетч Arduino с именем папки")
    return candidates[0].parent


EFFECT_FIELDS = {
    "speed": ("Скорость", 0), "contrast": ("Яркость эффекта", 10),
    "density": ("Параметр 1", 0), "style": ("Параметр 2", 0),
}
CORNERS = ("Нижний левый", "Верхний левый", "Верхний правый", "Нижний правый")
DIRECTIONS = ("Вправо", "Вверх", "Влево", "Вниз")
LAYOUTS = ("Зигзаг", "Параллельная")
VALID_DIRECTIONS = ((0, 1), (0, 3), (2, 3), (2, 1))
WINDOWS_FLAGS = getattr(subprocess, "CREATE_NO_WINDOW", 0)
PYTHON = Path(sys.executable).with_name("python.exe") if os.name == "nt" else sys.executable
INSTALLED = Path(__file__).resolve().parent
REPO = Path(os.environ.get("GYVER_STUDIO_REPO", INSTALLED if (INSTALLED / "tools").exists() else INSTALLED.parents[1]))
ARDUINO = Path(os.environ.get("GYVER_STUDIO_ARDUINO", str(INSTALLED / "arduino" if os.name == "nt" else "/workspace/gyver-arduino")))
QEMU = Path(os.environ.get("GYVER_STUDIO_QEMU", str(INSTALLED / "qemu/bin/qemu-system-xtensa.exe" if os.name == "nt" else "/workspace/gyver-qemu/qemu/bin/qemu-system-xtensa")))
BASE_IMAGE = Path(os.environ.get("GYVER_STUDIO_FLASH", str(INSTALLED / "base-flash.bin" if os.name == "nt" else "/workspace/gyver-qemu/studio/panel-16x16/GyverPanelWiFi-v1.16-flash.bin")))


def request(base, path, data=None, mode="json", headers=None):
    headers = dict(headers or {})
    if isinstance(data, dict):
        if path.startswith("/api/v1/"):
            data = urlencode(data).encode()
            headers = {"Content-Type": "application/x-www-form-urlencoded", "X-Panel-Control": "1"}
        else:
            data = json.dumps(data).encode()
            headers = {"Content-Type": "application/json"}
    with HTTP.open(Request(base + path, data=data, headers=headers), timeout=12) as response:
        payload = response.read()
    return json.loads(payload) if mode == "json" else payload


class PanelClient:
    def __init__(self, address):
        self.base = f"http://{ipaddress.IPv4Address(address)}"

    def snapshot(self):
        state = request(self.base, "/api/v1/status")
        effects = request(self.base, "/api/v1/effects", mode="raw").decode().split(",")
        if not isinstance(state, dict) or "version" not in state:
            raise ValueError("Ожидается панель с HTTP API GyverPanelWiFi.")
        return effects, state

    def settings(self, effect, action="read", values=None):
        if action == "read":
            return request(self.base, f"/api/v1/effect?id={effect}")
        return self.control("effect" if action == "write" else action, id=effect, **(values or {}))

    def control(self, action, **values):
        return request(self.base, "/api/v1/control", {"action": action, **values})

    def select(self, effect):
        return self.control("select", id=effect)


class EmulatorClient:
    def __init__(self):
        self.process = None
        self.base = None
        self.work = tempfile.TemporaryDirectory(prefix="gyver-studio-")
        self.directory = Path(self.work.name)
        self.log = self.directory / "emulator.log"
        self.shutdown_token = secrets.token_urlsafe(24)

    def load(self, selected, geometry):
        width, height, angle, direction, layout = geometry
        with tempfile.TemporaryDirectory(dir=self.directory) as temporary:
            work = Path(temporary)
            image = selected
            if selected.suffix.lower() == ".zip":
                sketch = unpack_sketch(selected, work)
                output = work / "output"
                result = subprocess.run(
                    [str(PYTHON), str(REPO / "tools/FirmwareEmulator/build.py"), "--arduino", str(ARDUINO),
                     "--sketch", str(sketch), "--output", str(output), "--width", str(width), "--height", str(height),
                     "--angle", str(angle), "--direction", str(direction), "--layout",
                     ("serpentine", "parallel")[layout]],
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
                    timeout=900, creationflags=WINDOWS_FLAGS,
                )
                if result.returncode:
                    raise ValueError("Ошибка сборки:\n" + "\n".join(result.stdout.splitlines()[-12:]))
                image, = output.glob("*-flash.bin")
            if image.stat().st_size > IMAGE_LIMIT:
                raise ValueError("Размер образа превышает 4 МиБ.")
            data = image.read_bytes()
            if not self.process or self.process.poll() is not None:
                self.start()
            request(self.base, "/api/firmware", data)

        deadline = time.monotonic() + 22
        while time.monotonic() < deadline:
            status = request(self.base, "/api/status")
            if status["effects"]:
                return status
            if not status["running"] or status["timedOut"]:
                break
            time.sleep(0.20)
        raise ValueError("Прошивка не запустилась в эмуляторе.\n" + status.get("log", "")[-1200:])

    def start(self):
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            port = listener.getsockname()[1]
        self.base = f"http://127.0.0.1:{port}"
        with self.log.open("wb") as stream:
            self.process = subprocess.Popen(
                [str(PYTHON), str(REPO / "tools/FirmwareEmulator/serve.py"),
                 "--qemu", str(QEMU), "--flash", str(BASE_IMAGE), "--port", str(port),
                 "--shutdown-token", self.shutdown_token],
                stdout=stream, stderr=subprocess.STDOUT, creationflags=WINDOWS_FLAGS,
            )
        deadline = time.monotonic() + 12
        while self.process.poll() is None and time.monotonic() < deadline:
            try:
                request(self.base, "/api/status")
                return
            except (URLError, TimeoutError):
                time.sleep(0.15)
        raise ValueError("Не удалось запустить эмулятор.\n" + self.log.read_text(errors="replace")[-1200:])

    def settings(self, effect, action="read", values=None):
        return request(self.base, "/api/config", {"action": action, "id": effect, **(values or {})})

    def select(self, effect):
        return request(self.base, "/api/effect", str(effect).encode())

    def close(self):
        if self.process and self.process.poll() is None:
            # Give the server time to close its QEMU subprocess.
            try:
                request(self.base, "/api/shutdown", b"", headers={"X-Studio-Token": self.shutdown_token})
                self.process.wait(timeout=6)
            except (OSError, subprocess.SubprocessError):
                self.process.terminate()
                self.process.wait(timeout=4)
        self.work.cleanup()


class Geometry:
    def __init__(self, parent):
        self.frame = ttk.LabelFrame(parent, text="Геометрия", padding=8)
        self.width = tk.StringVar(value="16")
        self.height = tk.StringVar(value="16")
        shape = ttk.Frame(self.frame)
        shape.pack(fill="x")
        ttk.Label(shape, text="Ширина × высота").pack(side="left")
        for variable in (self.width, self.height):
            ttk.Spinbox(shape, from_=1, to=127, textvariable=variable, width=5).pack(side="left", padx=4)
        self.choices = []
        for label, options, chosen in zip(("Старт", "Направление", "Разводка"), (CORNERS, DIRECTIONS, LAYOUTS), (0, 1, 0)):
            row = ttk.Frame(self.frame)
            row.pack(fill="x", pady=(5, 0))
            ttk.Label(row, text=label).pack(side="left")
            combo = ttk.Combobox(row, state="readonly", values=options, width=20)
            combo.current(chosen)
            combo.pack(side="right")
            self.choices.append(combo)

    def set(self, state):
        self.width.set(state["width"])
        self.height.set(state["height"])
        for combo, key in zip(self.choices, ("angle", "direction", "layout")):
            value = state[key]
            if 0 <= value < len(combo["values"]):
                combo.current(value)
            else:
                combo.set("")

    def get(self, physical=False):
        w, h = int(self.width.get()), int(self.height.get())
        angle, direction, layout = (choice.current() for choice in self.choices)
        low, high = (4, 64) if physical else (1, 127)
        if not (low <= w <= high and low <= h <= high) or (physical and w*h > 1024):
            raise ValueError(f"Допустимые размеры {low}–{high}" + (" и до 1024 диодов." if physical else "."))
        if angle < 0 or direction not in VALID_DIRECTIONS[angle] or layout < 0:
            raise ValueError("Направление первого столбца или строки должно вести внутрь матрицы.")
        return w, h, angle, direction, layout


class EffectEditor:
    def __init__(self, parent, run):
        self.run = run
        self.client = None
        self.configuration = False
        self.frame = ttk.LabelFrame(parent, text="Эффекты", padding=8)
        self.choice = ttk.Combobox(self.frame, state="disabled", width=33)
        self.choice.pack(fill="x")
        self.choice.bind("<<ComboboxSelected>>", self.read)
        self.enable = ttk.Button(self.frame, text="Включить", command=self.select, state="disabled")
        self.enable.pack(anchor="w", pady=6)
        self.fields = ttk.Frame(self.frame)
        self.fields.pack(fill="x")
        self.controls = {}
        self.values = {}

    def attach(self, client, effects, selected, configuration=True):
        self.client = client
        self.configuration = configuration
        self.effect_ids = [effect for effect, name in enumerate(effects) if name]
        self.choice.configure(values=[effects[effect] for effect in self.effect_ids], state="readonly")
        if not self.effect_ids:
            self.choice.set("")
            self.enable.configure(state="disabled")
            self.clear()
            return
        self.choice.current(self.effect_ids.index(selected) if selected in self.effect_ids else 0)
        self.enable.configure(state="normal")
        if configuration:
            self.read()
        else:
            self.clear()
            ttk.Label(self.fields, text="Этот образ поддерживает выбор эффекта.", wraplength=250).pack(anchor="w")

    def clear(self):
        for widget in self.fields.winfo_children():
            widget.destroy()
        self.controls = {}

    def selected_effect(self):
        index = self.choice.current()
        return self.effect_ids[index] if index >= 0 else None

    def read(self, _event=None):
        if self.client and self.configuration:
            effect, client = self.selected_effect(), self.client
            self.run(lambda: client.settings(effect), self.populate)

    def select(self):
        if self.client:
            effect, client = self.selected_effect(), self.client
            self.run(lambda: client.select(effect), lambda _result: None)

    def populate(self, settings):
        if settings["id"] != self.selected_effect():
            return
        self.clear()
        self.values = settings
        for key, (default, low) in EFFECT_FIELDS.items():
            description = settings.get(key + "Control", default)
            if description == "X":
                continue
            row = ttk.Frame(self.fields)
            row.pack(fill="x", pady=3)
            kind, _, options = (description.split(">", 2) + ["", ""])[:3]
            if kind == "L" and options:
                ttk.Label(row, text=default).pack(anchor="w")
                field = ttk.Combobox(row, state="readonly", values=options.split(","), width=27)
                if settings[key] < len(field["values"]):
                    field.current(settings[key])
                field.pack(fill="x")
                read = lambda field=field, key=key: field.current() if field.current() >= 0 else settings[key]
            elif kind == "C" and options:
                variable = tk.IntVar(value=int(bool(settings[key])))
                ttk.Checkbutton(row, text=options, variable=variable).pack(anchor="w")
                read = variable.get
            else:
                title = default if description.isdigit() else description
                ttk.Label(row, text=title).pack(side="left")
                variable = tk.StringVar(value=str(settings[key]))
                ttk.Spinbox(row, from_=low, to=255, textvariable=variable, width=5).pack(side="right")
                read = lambda variable=variable: int(variable.get())
            self.controls[key] = read
        buttons = ttk.Frame(self.fields)
        buttons.pack(fill="x", pady=(8, 0))
        ttk.Button(buttons, text="Применить", command=self.save).pack(side="left")
        ttk.Button(buttons, text="По умолчанию", command=lambda: self.edit("reset")).pack(side="right")

    def save(self):
        try:
            values = {key: self.controls[key]() if key in self.controls else self.values[key] for key in EFFECT_FIELDS}
            if any(not low <= values[key] <= 255 for key, (_, low) in EFFECT_FIELDS.items()):
                raise ValueError("Проверьте диапазоны параметров эффекта.")
        except ValueError as error:
            messagebox.showerror("Параметры эффекта", str(error))
            return
        self.edit("write", values)

    def edit(self, action, values=None):
        effect, client = self.selected_effect(), self.client
        self.run(lambda: client.settings(effect, action, values), self.populate)


class Studio:
    def __init__(self, root):
        self.root = root
        self.root.title("GyverPanel Studio")
        self.root.geometry("790x555")
        self.root.minsize(720, 515)
        self.events = queue.Queue()
        self.client = None
        self.busy = False
        self.emulator = EmulatorClient()
        self.frames = queue.Queue(maxsize=1)
        self.keep_frames = threading.Event()
        self.keep_frames.set()
        self.last_zip = None
        self.ready_preview = False
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        body = ttk.Frame(root, padding=12)
        body.pack(fill="both", expand=True)
        tabs = ttk.Notebook(body)
        tabs.pack(fill="both", expand=True)
        self.make_panel(tabs)
        self.make_emulator(tabs)
        self.status = tk.StringVar(value="Подключитесь к панели или загрузите прошивку.")
        ttk.Label(body, textvariable=self.status, wraplength=740).pack(anchor="w", pady=(8, 0))
        self.root.after(70, self.poll)
        threading.Thread(target=self.read_frames, daemon=True).start()

    def make_panel(self, tabs):
        view = ttk.Frame(tabs, padding=10)
        tabs.add(view, text="Физическая панель")
        row = ttk.Frame(view)
        row.pack(fill="x")
        ttk.Label(row, text="IPv4-адрес панели").pack(side="left")
        self.host = tk.StringVar(value="192.168.4.1")
        ttk.Entry(row, textvariable=self.host, width=18).pack(side="left", padx=7)
        ttk.Button(row, text="Подключить / обновить", command=self.connect).pack(side="left")
        column = ttk.Frame(view)
        column.pack(fill="both", expand=True, pady=10)
        self.real_editor = EffectEditor(column, self.run)
        self.real_editor.frame.pack(side="left", fill="both", expand=True, padx=(0, 12))
        panel = ttk.Frame(column)
        panel.pack(side="right", fill="y")
        self.geometry = Geometry(panel)
        self.geometry.frame.pack(fill="x")
        ttk.Button(self.geometry.frame, text="Сохранить с перезапуском", command=self.save_geometry).pack(anchor="w", pady=(8, 0))
        general = ttk.LabelFrame(panel, text="Яркость и питание", padding=8)
        general.pack(fill="x", pady=(8, 0))
        self.brightness = tk.StringVar(value="32")
        self.on = tk.IntVar(value=1)
        ttk.Spinbox(general, from_=0, to=255, textvariable=self.brightness, width=5).pack(side="left")
        ttk.Checkbutton(general, text="Вкл.", variable=self.on).pack(side="left", padx=5)
        ttk.Button(general, text="Применить", command=self.save_panel).pack(side="right")

    def make_emulator(self, tabs):
        view = ttk.Frame(tabs, padding=10)
        tabs.add(view, text="Эмулятор")
        left = ttk.Frame(view)
        left.pack(side="left", fill="both", expand=True, padx=(0, 12))
        bar = ttk.Frame(left)
        bar.pack(fill="x")
        ttk.Button(bar, text="Открыть BIN или ZIP", command=self.choose_image).pack(side="left")
        ttk.Button(bar, text="Пересобрать ZIP", command=self.rebuild).pack(side="left", padx=5)
        self.picture = tk.Canvas(left, width=350, height=300, background="#101719", highlightthickness=0)
        self.picture.pack(fill="both", expand=True, pady=(8, 0))
        self.photo_id = self.picture.create_image(175, 150)
        self.frame_text = tk.StringVar(value="Откройте образ прошивки или скетч.")
        ttk.Label(left, textvariable=self.frame_text).pack(anchor="w")
        right = ttk.Frame(view)
        right.pack(side="right", fill="y")
        self.virtual_editor = EffectEditor(right, self.run)
        self.virtual_editor.frame.pack(fill="x")
        self.preview_geometry = Geometry(right)
        self.preview_geometry.frame.configure(text="Геометрия при сборке ZIP")
        self.preview_geometry.frame.pack(fill="x", pady=(8, 0))

    def run(self, action, done):
        if self.busy:
            self.status.set("Дождитесь завершения текущей операции.")
            return
        self.busy = True
        self.status.set("Выполняется запрос…")
        def worker():
            try:
                self.events.put((done, action(), None))
            except Exception as error:
                message = error.read().decode(errors="replace") if hasattr(error, "read") else str(error)
                self.events.put((None, None, message))
        threading.Thread(target=worker, daemon=True).start()

    def connect(self):
        try:
            client = PanelClient(self.host.get().strip())
        except ValueError:
            self.status.set("Введите IPv4-адрес панели.")
            return
        def attached(result):
            effects, state = result
            self.client = client
            self.update_panel(state)
            self.real_editor.attach(client, effects, state["effect"])
        self.run(client.snapshot, attached)

    def update_panel(self, state):
        self.geometry.set(state)
        self.brightness.set(str(state["brightness"]))
        self.on.set(state["on"])
        self.status.set(f'{state["version"]} · {state["width"]}×{state["height"]}')

    def save_panel(self):
        if self.client:
            try:
                value = int(self.brightness.get())
                if not 0 <= value <= 255:
                    raise ValueError()
            except ValueError:
                self.status.set("Яркость должна быть от 0 до 255.")
                return
            client, on = self.client, self.on.get()
            self.run(lambda: client.control("panel", brightness=value, on=on), self.update_panel)

    def save_geometry(self):
        if not self.client:
            return
        try:
            geometry = self.geometry.get(physical=True)
        except ValueError as error:
            self.status.set(str(error))
            return
        client = self.client
        fields = dict(zip(("width", "height", "angle", "direction", "layout"), geometry))
        if messagebox.askyesno("Геометрия панели", "Применить разводку и перезапустить панель?"):
            self.run(lambda: client.control("geometry", **fields),
                     lambda _result: self.status.set("Панель перезапускается. Подключитесь снова через несколько секунд."))

    def choose_image(self):
        path = filedialog.askopenfilename(filetypes=[("Прошивка или скетч", "*.bin *.zip")])
        if path:
            self.load(Path(path))

    def rebuild(self):
        if self.last_zip:
            self.load(self.last_zip)
        else:
            self.status.set("Сначала откройте ZIP со скетчем.")

    def load(self, path):
        if self.busy:
            return
        geometry = (16, 16, 0, 1, 0)
        if path.suffix.lower() == ".zip":
            try:
                geometry = self.preview_geometry.get()
            except ValueError as error:
                self.status.set(str(error))
                return
        self.ready_preview = False
        def loaded(state):
            self.ready_preview = True
            if path.suffix.lower() == ".zip":
                self.last_zip = path
            self.virtual_editor.attach(self.emulator, state["effects"], state["selected"], state["configuration"])
        self.run(lambda: self.emulator.load(path, geometry), loaded)
        self.status.set("Загружается образ. Сборка ZIP может занять несколько минут.")

    def read_frames(self):
        while self.keep_frames.is_set():
            if self.ready_preview and self.emulator.base:
                try:
                    frame = request(self.emulator.base, "/api/frame", mode="raw")
                    if self.frames.empty():
                        self.frames.put_nowait(frame)
                except (OSError, queue.Full):
                    pass
            time.sleep(0.08)

    def show_frame(self, frame):
        if not self.ready_preview or len(frame) < 3:
            return
        w, h, effect = frame[:3]
        if not w or not h or len(frame) != 3 + w*h*3:
            return
        zoom = max(1, min(self.picture.winfo_width() // w, self.picture.winfo_height() // h, 22))
        image = tk.PhotoImage(data=f"P6 {w} {h} 255\n".encode() + frame[3:], format="PPM")
        self.photo = image.zoom(zoom)
        self.picture.itemconfigure(self.photo_id, image=self.photo)
        self.picture.coords(self.photo_id, self.picture.winfo_width()//2, self.picture.winfo_height()//2)
        names = self.virtual_editor.choice["values"]
        self.frame_text.set(f"{w}×{h} · {names[effect] if effect < len(names) else '…'}")

    def poll(self):
        while not self.events.empty():
            done, result, error = self.events.get()
            self.busy = False
            if error:
                self.status.set(error)
                if len(error) > 140:
                    messagebox.showerror("GyverPanel Studio", error)
            else:
                self.status.set("Готово.")
                done(result)
        if not self.frames.empty():
            self.show_frame(self.frames.get_nowait())
        self.root.after(70, self.poll)

    def close(self):
        if self.busy:
            self.status.set("Дождитесь окончания операции перед закрытием.")
            return
        self.keep_frames.clear()
        try:
            self.emulator.close()
        finally:
            self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    Studio(window)
    window.mainloop()
