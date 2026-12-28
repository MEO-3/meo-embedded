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
import sv_ttk

REPO = Path(__file__).resolve().parents[2]
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
MAX_LOG_LINES = 5000
BAUD_RATE = 115200
POLL_MS = 50


class Setting(NamedTuple):
    group: str
    key: str
    label: str
    is_int: bool = False
    is_secret: bool = False


NODE_ID = "PROXY_NODE_ID"
PROXY_ID = "PROXY_ID"
BROKER_URI = "PROXY_BROKER_URI"
SETTINGS = [
    Setting("Wi-Fi", "PROXY_WIFI_SSID", "SSID"),
    Setting("Wi-Fi", "PROXY_WIFI_PASSWORD", "Password", is_secret=True),
    Setting("Hub", NODE_ID, "Node ID"),
    Setting("Hub", PROXY_ID, "Proxy ID", is_int=True),
    Setting("Hub", BROKER_URI, "Broker URI"),
    Setting("Hub", "PROXY_BROKER_USERNAME", "Username"),
    Setting("Hub", "PROXY_BROKER_PASSWORD", "Password", is_secret=True),
]


def find_apps(kind):
    return {path.parent.name: path.parent for path in sorted(REPO.glob(f"apps/{kind}/*/platformio.ini"))}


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
    node_id = values.get(NODE_ID, "")
    if node_id and not re.fullmatch(r"[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}", node_id):
        return "Node ID must be a UUID, lowercase with hyphens."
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


class SettingsForm(ttk.Frame):
    """Edits the settings of one app; empty if it has none."""

    def __init__(self, parent, app):
        super().__init__(parent)
        self.app = app
        settings = app_settings(app)
        saved = load_settings(sdkconfig_path(app), settings)
        self.values = {key: tk.StringVar(value=value) for key, value in saved.items()}

        for column, name in enumerate(dict.fromkeys(setting.group for setting in settings)):
            group = ttk.LabelFrame(self, text=name, padding=12)
            group.grid(row=0, column=column, sticky="nsew", padx=(16 if column else 0, 0), pady=(0, 16))
            group.columnconfigure(1, weight=1)
            self.columnconfigure(column, weight=1, uniform="group")
            for row, setting in enumerate(setting for setting in settings if setting.group == name):
                self.add_field(group, row, setting)

    def add_field(self, group, row, setting):
        ttk.Label(group, text=setting.label).grid(row=row, column=0, sticky="w", padx=(0, 12))
        entry = ttk.Entry(group, textvariable=self.values[setting.key])
        entry.grid(row=row, column=1, sticky="ew", pady=4, columnspan=1 if setting.is_secret else 2)
        if setting.is_secret:
            entry["show"] = "•"
            toggle = ttk.Button(group, text="Show", width=5)
            toggle["command"] = lambda: self.toggle_secret(entry, toggle)
            toggle.grid(row=row, column=2, padx=(8, 0))

    def toggle_secret(self, entry, toggle):
        hidden = bool(entry["show"])
        entry["show"] = "" if hidden else "•"
        toggle["text"] = "Hide" if hidden else "Show"

    def save(self):
        values = {key: value.get() for key, value in self.values.items()}
        error = check_settings(values)
        if error:
            messagebox.showerror("Invalid settings", error)
            return False
        save_settings(sdkconfig_path(self.app), app_settings(self.app), values)
        return True


class Window(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("MEO 3 flasher")
        self.geometry("1080x760")
        self.minsize(960, 600)
        sv_ttk.set_theme("light")
        self.runner = Runner()
        self.port = tk.StringVar()
        self.status = tk.StringVar(value="Ready")

        self.sidebar = ttk.Frame(self, padding=16)
        self.sidebar.pack(side="left", fill="y")
        ttk.Separator(self, orient="vertical").pack(side="left", fill="y")
        main = ttk.Frame(self, padding=16)
        main.pack(side="left", fill="both", expand=True)

        self.board = tk.StringVar()
        ttk.Label(main, textvariable=self.board, font="SunValleySubtitleFont").pack(anchor="w", pady=(0, 16))
        self.form_area = ttk.Frame(main)
        self.form_area.pack(fill="x")
        self.forms = {}
        ttk.Style().configure("Board.Toggle.TButton", anchor="w")
        self.add_boards("Devices", "devices")
        self.add_boards("Radio proxies", "radio_proxies")
        self.board.set(next(iter(self.forms)))
        self.show_form()

        actions = ttk.Frame(main)
        actions.pack(fill="x", pady=(0, 16))
        ttk.Label(actions, text="Port").pack(side="left", padx=(0, 8))
        self.port_box = ttk.Combobox(actions, textvariable=self.port, state="readonly", width=16)
        self.port_box.pack(side="left")
        ttk.Button(actions, text="Refresh", command=self.refresh_ports).pack(side="left", padx=(8, 24))
        self.buttons = [
            ttk.Button(actions, text="Build", command=self.build),
            ttk.Button(actions, text="Flash", command=self.flash, style="Accent.TButton"),
            ttk.Button(actions, text="Monitor", command=self.monitor),
        ]
        self.stop_button = ttk.Button(actions, text="Stop", command=self.runner.stop, state="disabled")
        for button in [*self.buttons, self.stop_button]:
            button.pack(side="left", padx=(0, 8))
        ttk.Label(actions, textvariable=self.status).pack(side="right")

        log = ttk.Frame(main)
        log.pack(fill="both", expand=True)
        self.log = tk.Text(log, state="disabled", wrap="char", font="TkFixedFont", padx=12, pady=8)
        # The theme recolors text widgets when it loads, which is after this; bind_all runs after that
        self.bind_all("<<ThemeChanged>>", lambda _: self.log.configure(background="#1e1e1e", foreground="#d4d4d4"))
        self.log.configure(relief="flat", highlightthickness=0)
        scroll = ttk.Scrollbar(log, command=self.log.yview)
        self.log.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        self.log.pack(fill="both", expand=True)
        # Stay at the newest line when the log gets smaller
        self.following = True
        self.log.bind("<Configure>", lambda _: self.following and self.log.see("end"))

        self.protocol("WM_DELETE_WINDOW", self.close)
        self.refresh_ports()
        self.poll()

    @property
    def form(self):
        return self.forms[self.board.get()]

    def add_boards(self, title, kind):
        ttk.Label(self.sidebar, text=title, font="SunValleyBodyStrongFont").pack(anchor="w", pady=(0, 8))
        for name, app in find_apps(kind).items():
            self.forms[name] = SettingsForm(self.form_area, app)
            button = ttk.Radiobutton(self.sidebar, text=name, value=name, variable=self.board, width=18)
            button.configure(style="Board.Toggle.TButton", command=self.show_form)
            button.pack(fill="x", pady=(0, 4))
        ttk.Frame(self.sidebar, height=16).pack()

    def show_form(self):
        for form in self.forms.values():
            form.pack_forget()
        if self.form.values:
            self.form.pack(fill="x")
        else:
            self.form_area.configure(height=1)  # an emptied frame keeps its old size

    def refresh_ports(self):
        ports = find_ports()
        self.port_box["values"] = ports
        if self.port.get() not in ports:
            self.port.set(ports[0] if ports else "")

    def has_port(self):
        if not self.port.get():
            messagebox.showerror("No port", "Connect a board, then press Refresh.")
        return bool(self.port.get())

    def build(self):
        if self.form.save():
            self.run(f"Building {self.form.app.name}", "run", "-d", str(self.form.app))

    def flash(self):
        if self.has_port() and self.form.save():
            port = self.port.get()
            self.run(f"Flashing {self.form.app.name}", "run", "-d", str(self.form.app), "-t", "upload", "--upload-port", port)

    def monitor(self):
        if not self.has_port():
            return
        try:
            self.runner.monitor(self.port.get())
        except serial.SerialException as e:
            self.write(f"{e}\n")
            return
        self.write(f"Monitoring {self.port.get()}\n")
        self.set_running(f"Monitoring {self.port.get()}")

    def run(self, status, *args):
        self.write(f"$ pio {' '.join(args)}\n")
        try:
            self.runner.start([find_pio(), *args])
        except OSError as e:
            self.write(f"Could not run PlatformIO: {e}\n")
            return
        self.set_running(status)

    def set_running(self, status):
        self.status.set(status)
        for button in self.buttons:
            button["state"] = "disabled"
        self.stop_button["state"] = "normal"

    def set_finished(self, result):
        self.status.set(result)
        for button in self.buttons:
            button["state"] = "normal"
        self.stop_button["state"] = "disabled"

    def poll(self):
        lines = []
        while not self.runner.output.empty():
            item = self.runner.output.get()
            if isinstance(item, int):
                result = "Stopped" if item < 0 else "Done" if item == 0 else f"Failed (exit code {item})"
                lines.append(f"{result}\n\n")
                self.set_finished(result)
            else:
                lines.append(item)
        if lines:
            self.write("".join(lines))
        self.after(POLL_MS, self.poll)

    def write(self, text):
        self.following = self.log.yview()[1] == 1.0
        self.log["state"] = "normal"
        self.log.insert("end", text)
        extra = int(self.log.index("end-1c").split(".")[0]) - MAX_LOG_LINES
        if extra > 0:
            self.log.delete("1.0", f"{extra + 1}.0")
        self.log["state"] = "disabled"
        if self.following:
            self.log.see("end")

    def close(self):
        self.runner.stop()
        self.destroy()


if __name__ == "__main__":
    Window().mainloop()
