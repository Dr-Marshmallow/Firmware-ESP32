"""Ciclo principale: collega la scheda ai controlli del PC."""

import logging
import time
from datetime import datetime

import psutil
import serial
from serial.tools import list_ports

from . import gpu, launcher, protocol, temperature
from .claude_usage import UsageMonitor
from .config import ConfigError, ConfigFile
from .controls import Brightness, Volume

log = logging.getLogger("pcdeck")

STATE_SECONDS = 1.0
RETRY_SECONDS = 3.0

# Porta USB integrata dell'ESP32-S3.
USB_VID, USB_PID = 0x303A, 0x1001


def find_port(configured: str) -> str | None:
    if configured:
        return configured
    for port in list_ports.comports():
        if (port.vid, port.pid) == (USB_VID, USB_PID):
            return port.device
    return None


def open_port(name: str) -> serial.Serial:
    port = serial.Serial()
    port.port = name
    port.baudrate = 115200
    port.timeout = 0.05
    port.write_timeout = 1
    # Sull'ESP32-S3 queste linee comandano il riavvio: vanno tenute a riposo.
    port.dtr = False
    port.rts = False
    port.open()
    return port


class Service:
    def __init__(self, config_file: ConfigFile, volume, brightness, thermometer, gpu_load, usage):
        self._config_file = config_file
        self._volume = volume
        self._brightness = brightness
        self._thermometer = thermometer
        self._gpu_load = gpu_load
        self._usage = usage
        psutil.cpu_percent()  # La prima lettura serve solo come riferimento.

    @classmethod
    def for_this_pc(cls, config_file: ConfigFile) -> "Service":
        usage = UsageMonitor()
        usage.start()
        return cls(
            config_file,
            Volume(),
            Brightness(),
            temperature.open_source(),
            gpu.open_load(),
            usage,
        )

    # Messaggi verso la scheda

    def state(self) -> dict:
        audio = _attempt("volume", self._volume.read)
        volume, mute = audio if audio else (None, False)
        return {
            "t": "state",
            "cpu": round(psutil.cpu_percent()),
            "ram": round(psutil.virtual_memory().percent),
            "temp": self._thermometer.read() if self._thermometer else None,
            "gpu": _attempt("GPU", self._gpu_load.read) if self._gpu_load else None,
            "gputemp": self._thermometer.read_gpu() if self._thermometer else None,
            "vol": volume,
            "mute": mute,
            "bri": _attempt("luminosità", self._brightness.read),
        }

    def apps(self) -> dict:
        return {"t": "apps", "names": [app.name for app in self._config_file.config.apps]}

    def claude(self) -> dict:
        return self._usage.message(datetime.now())

    # Comandi dalla scheda

    def handle(self, message: dict) -> list[dict]:
        """Esegue un comando e restituisce i messaggi di risposta."""
        kind, value = message["t"], protocol.percent(message)
        if kind == "hello":
            if message.get("v") != protocol.VERSION:
                log.warning("Versione del protocollo diversa: aggiornare firmware o programma")
            return [self.apps(), self.claude(), self.state()]
        if kind == "volume" and value is not None:
            _attempt("volume", lambda: self._volume.set(value))
        elif kind == "brightness" and value is not None:
            _attempt("luminosità", lambda: self._brightness.set(value))
        elif kind == "mute" and isinstance(message.get("v"), bool):
            _attempt("muto", lambda: self._volume.set_mute(message["v"]))
        elif kind == "launch":
            return self._launch(message.get("v"))
        return []

    def _launch(self, index) -> list[dict]:
        apps = self._config_file.config.apps
        if isinstance(index, bool) or not isinstance(index, int) or not 0 <= index < len(apps):
            return []
        app = apps[index]
        try:
            launcher.launch(app)
        except OSError as error:
            log.error("%s non si avvia: %s", app.name, error)
            return [{"t": "error", "text": f"{app.name} non si avvia"}]
        log.info("Avviato %s", app.name)
        return []

    # Ciclo principale

    def reload_config(self) -> bool:
        try:
            return self._config_file.reload_if_changed()
        except ConfigError as error:
            log.error("config.toml: %s", error)
            return False

    def run(self) -> None:
        waiting = False
        while True:
            self.reload_config()
            name = find_port(self._config_file.config.port)
            if name is None:
                if not waiting:
                    log.info("In attesa della scheda...")
                waiting = True
            else:
                try:
                    with open_port(name) as port:
                        log.info("Collegato a %s", name)
                        waiting = False
                        self.serve(port)
                except serial.SerialException as error:
                    if not waiting:
                        log.warning("%s: %s", name, error)
                    waiting = True
            time.sleep(RETRY_SECONDS)

    def serve(self, port) -> None:
        """Scambia messaggi finché la porta resta aperta (poi solleva SerialException)."""
        claude = self.claude()
        for message in (self.apps(), claude, self.state()):
            port.write(protocol.encode(message))
        buffer = b""
        next_state = time.monotonic() + STATE_SECONDS
        while True:
            buffer += port.read(max(1, port.in_waiting))
            *lines, buffer = buffer.split(b"\n")
            buffer = buffer[-protocol.MAX_LINE:]
            replies = []
            for message in protocol.latest(lines):
                replies += self.handle(message)

            now = time.monotonic()
            if now >= next_state:
                next_state = now + STATE_SECONDS
                if self.reload_config():
                    replies.append(self.apps())
                replies.append(self.state())
                # Cambia a ogni lettura e, per il tempo che manca al reset, ogni minuto.
                if (current := self.claude()) != claude:
                    claude = current
                    replies.append(claude)
            for reply in replies:
                port.write(protocol.encode(reply))


def _attempt(what: str, action):
    """Un controllo che fallisce, es. a schermo spento, non deve fermare gli altri."""
    try:
        return action()
    except Exception as error:  # COM solleva tipi diversi a seconda del driver.
        log.debug("%s non disponibile: %s", what, error)
        return None
