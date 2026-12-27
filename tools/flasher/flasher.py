import configparser
import os
import queue
import re
import shutil
import signal
import subprocess
import threading
import tkinter as tk
from pathlib import Path
from tkinter import messagebox, ttk
from typing import NamedTuple

import serial

REPO = Path(__file__).resolve().parents[2]
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
MAX_LOG_LINES = 5000
BAUD_RATE = 115200
POLL_MS = 50


class Setting(NamedTuple):
    key: str
    label: str
    is_int: bool = False
    is_secret: bool = False


PROXY_ID = "PROXY_ID"
BROKER_URI = "PROXY_BROKER_URI"
SETTINGS = [
    Setting("PROXY_WIFI_SSID", "Wi-Fi SSID"),
    Setting("PROXY_WIFI_PASSWORD", "Wi-Fi password", is_secret=True),
    Setting(PROXY_ID, "Proxy ID", is_int=True),
    Setting(BROKER_URI, "Broker URI"),
    Setting("PROXY_BROKER_USERNAME", "Broker username"),
    Setting("PROXY_BROKER_PASSWORD", "Broker password", is_secret=True),
]


def find_apps():
    return {path.parent.name: path.parent for path in sorted(REPO.glob("apps/*/*/platformio.ini"))}


def find_ports():
    return sorted(str(path) for name in ("ttyACM*", "ttyUSB*") for path in Path("/dev").glob(name))


def find_pio():
    return shutil.which("pio") or str(Path.home() / ".platformio/penv/bin/pio")


def app_settings(app):
    kconfig = app / "src/Kconfig.projbuild"
    names = re.findall(r"^\s*config (\w+)", kconfig.read_text(), re.M) if kconfig.exists() else []
    return [setting for setting in SETTINGS if setting.key in names]


def sdkconfig_path(app):
    config = configparser.ConfigParser(interpolation=None)
    config.read(app / "platformio.ini")
    env = next(name for name in config.sections() if name.startswith("env:"))
    return app / f"sdkconfig.{env.removeprefix('env:')}"


def load_settings(path, settings):
    text = path.read_text() if path.exists() else ""
    values = {}
    for setting in settings:
        match = re.search(rf"^CONFIG_{setting.key}=(.*)$", text, re.M)
        value = match[1] if match else ("0" if setting.is_int else "")
        if not setting.is_int:
            value = re.sub(r"\\(.)", r"\1", value.removeprefix('"').removesuffix('"'))
        values[setting.key] = value
    return values


def save_settings(path, settings, values):
    old = path.read_text() if path.exists() else ""
    text = old
    for setting in settings:
        value = values[setting.key]
        if not setting.is_int:
            value = '"' + re.sub(r'(["\\])', r"\\\1", value) + '"'
        line = f"CONFIG_{setting.key}={value}"
        # A function, so backslashes in the value are not read as escapes
        text, count = re.subn(rf"^CONFIG_{setting.key}=.*$", lambda _: line, text, flags=re.M)
        if not count:
            text += line + "\n"
    if text != old:  # a newer file makes PlatformIO rebuild
        path.write_text(text)


def check_settings(values):
    if any(not value.isprintable() for value in values.values()):
        return "Settings cannot contain line breaks or control characters."
    proxy_id = values.get(PROXY_ID, "0")
    if not re.fullmatch(r"0|[1-9][0-9]{0,4}", proxy_id) or int(proxy_id) > 65535:
        return "Proxy ID must be from 0 to 65535, without leading zeros."
    uri = values.get(BROKER_URI, "")
    if uri and not re.match(r"mqtts?://.", uri):
        return "Broker URI must start with mqtt:// or mqtts://."
    return None


class Runner:
    """Runs one task at a time. Its output, then its exit code, arrive in the queue."""

    def __init__(self):
        self.output = queue.Queue()
        self.process = None
        self.monitoring = False

    def start(self, command):
        env = {key: value for key, value in os.environ.items() if key != "VIRTUAL_ENV"}
        env["PYTHONUNBUFFERED"] = "1"
        self.process = subprocess.Popen(
            command,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            env=env,
            start_new_session=True,
        )
        threading.Thread(target=self._read_process, args=(self.process,), daemon=True).start()

    def monitor(self, port):
        board = serial.Serial(port, BAUD_RATE, timeout=0.2)
        self.monitoring = True
        threading.Thread(target=self._read_serial, args=(board,), daemon=True).start()

    def stop(self):
        self.monitoring = False
        # The whole group: pio starts compilers and esptool as children
        if self.process and self.process.poll() is None:
            os.killpg(self.process.pid, signal.SIGTERM)

    def _read_process(self, process):
        for line in process.stdout:
            self.output.put(ANSI.sub("", line))
        self.output.put(process.wait())

    def _read_serial(self, board):
        code = 0
        buffer = b""
        with board:
            while self.monitoring:
                try:
                    buffer += board.readline()
                except serial.SerialException as e:
                    self.output.put(f"{e}\n")
                    code = 1
                    break
                if buffer.endswith(b"\n"):
                    text = buffer.decode(errors="replace").replace("\r", "")
                    self.output.put(ANSI.sub("", text))
                    buffer = b""
        self.output.put(code)


class Window(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("MEO 3 flasher")
        self.geometry("900x600")
        self.runner = Runner()
        self.apps = find_apps()
        self.app = tk.StringVar(value=next(iter(self.apps)))
        self.port = tk.StringVar()
        self.values = {}

        top = ttk.Frame(self, padding=8)
        top.pack(fill="x")
        ttk.Label(top, text="App").pack(side="left")
        self.app_box = ttk.Combobox(top, textvariable=self.app, values=list(self.apps), state="readonly")
        self.app_box.pack(side="left", padx=(4, 16))
        self.app_box.bind("<<ComboboxSelected>>", lambda _: self.show_settings())
        ttk.Label(top, text="Port").pack(side="left")
        self.port_box = ttk.Combobox(top, textvariable=self.port, state="readonly")
        self.port_box.pack(side="left", padx=4)
        ttk.Button(top, text="Refresh", command=self.refresh_ports).pack(side="left")

        self.form = ttk.Frame(self, padding=(8, 0))
        self.form.pack(fill="x")
        self.form.columnconfigure((1, 3), weight=1)

        actions = ttk.Frame(self, padding=8)
        actions.pack(fill="x")
        self.buttons = [
            ttk.Button(actions, text="Build", command=self.build),
            ttk.Button(actions, text="Flash", command=self.flash),
            ttk.Button(actions, text="Monitor", command=self.monitor),
        ]
        self.stop_button = ttk.Button(actions, text="Stop", command=self.runner.stop, state="disabled")
        for button in [*self.buttons, self.stop_button]:
            button.pack(side="left", padx=(0, 4))

        log = ttk.Frame(self, padding=(8, 0, 8, 8))
        log.pack(fill="both", expand=True)
        self.log = tk.Text(log, state="disabled", wrap="char", font="TkFixedFont")
        scroll = ttk.Scrollbar(log, command=self.log.yview)
        self.log.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        self.log.pack(fill="both", expand=True)

        self.protocol("WM_DELETE_WINDOW", self.close)
        self.show_settings()
        self.refresh_ports()
        self.poll()

    @property
    def app_dir(self):
        return self.apps[self.app.get()]

    def show_settings(self):
        for child in self.form.winfo_children():
            child.destroy()
        settings = app_settings(self.app_dir)
        saved = load_settings(sdkconfig_path(self.app_dir), settings)
        self.values = {key: tk.StringVar(value=value) for key, value in saved.items()}
        for i, setting in enumerate(settings):
            row, column = i // 2, i % 2 * 2
            ttk.Label(self.form, text=setting.label).grid(row=row, column=column, sticky="w", padx=4)
            show = "•" if setting.is_secret else ""
            entry = ttk.Entry(self.form, textvariable=self.values[setting.key], show=show)
            entry.grid(row=row, column=column + 1, sticky="ew", padx=4, pady=2)
        if not settings:
            self.form.configure(height=1)  # an emptied frame keeps its old size

    def refresh_ports(self):
        ports = find_ports()
        self.port_box["values"] = ports
        if self.port.get() not in ports:
            self.port.set(ports[0] if ports else "")

    def save(self):
        values = {key: value.get() for key, value in self.values.items()}
        error = check_settings(values)
        if error:
            messagebox.showerror("Invalid settings", error)
            return False
        save_settings(sdkconfig_path(self.app_dir), app_settings(self.app_dir), values)
        return True

    def has_port(self):
        if not self.port.get():
            messagebox.showerror("No port", "Connect a board, then press Refresh.")
        return bool(self.port.get())

    def build(self):
        if self.save():
            self.run("run", "-d", str(self.app_dir))

    def flash(self):
        if self.has_port() and self.save():
            self.run("run", "-d", str(self.app_dir), "-t", "upload", "--upload-port", self.port.get())

    def monitor(self):
        if not self.has_port():
            return
        self.write(f"Monitoring {self.port.get()}\n")
        try:
            self.runner.monitor(self.port.get())
        except serial.SerialException as e:
            self.write(f"{e}\n")
            return
        self.set_running(True)

    def run(self, *args):
        self.write(f"$ pio {' '.join(args)}\n")
        try:
            self.runner.start([find_pio(), *args])
        except OSError as e:
            self.write(f"Could not run PlatformIO: {e}\n")
            return
        self.set_running(True)

    def set_running(self, running):
        for button in self.buttons:
            button["state"] = "disabled" if running else "normal"
        self.app_box["state"] = "disabled" if running else "readonly"
        self.stop_button["state"] = "normal" if running else "disabled"

    def poll(self):
        lines = []
        while not self.runner.output.empty():
            item = self.runner.output.get()
            if isinstance(item, int):
                result = "Stopped" if item < 0 else "Done" if item == 0 else f"Failed (exit code {item})"
                lines.append(f"{result}\n\n")
                self.set_running(False)
            else:
                lines.append(item)
        if lines:
            self.write("".join(lines))
        self.after(POLL_MS, self.poll)

    def write(self, text):
        at_end = self.log.yview()[1] == 1.0
        self.log["state"] = "normal"
        self.log.insert("end", text)
        extra = int(self.log.index("end-1c").split(".")[0]) - MAX_LOG_LINES
        if extra > 0:
            self.log.delete("1.0", f"{extra + 1}.0")
        self.log["state"] = "disabled"
        if at_end:
            self.log.see("end")

    def close(self):
        self.runner.stop()
        self.destroy()


if __name__ == "__main__":
    Window().mainloop()
