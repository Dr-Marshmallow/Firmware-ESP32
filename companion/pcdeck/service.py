"""Ciclo principale: collega la scheda ai controlli del PC."""

import calendar
import logging
import queue
import threading
import time
from collections.abc import Callable
from datetime import datetime

import psutil
import serial
from serial.tools import list_ports

from . import controls, gpu, launcher, protocol, temperature
from .camera import KEEP_SECONDS, Camera
from .claude_usage import UsageMonitor
from .config import ConfigError, ConfigFile
from .controls import Brightness, Mouse, Volume
from .media import MediaMonitor
from .transfer import Transfer

log = logging.getLogger("pcdeck")

STATE_SECONDS = 1.0
RETRY_SECONDS = 3.0
# Alcune letture possono essere lente: mentre si usa il mouse, e per questo tempo dopo, si
# rimanda l'ultimo stato per non far scattare il puntatore.
MOUSE_SECONDS = 0.5
# Finché un pulsante è premuto la scheda lo ripete ogni mezzo secondo: se tace, si rilascia.
HOLD_SECONDS = 2.0
MOUSE_LIMIT = 2000  # Spostamento massimo di un messaggio.
TIME_SECONDS = 60.0  # Tra un invio dell'ora e il successivo.
TIME_ERROR = 2.0  # Secondi di differenza che anticipano l'invio, es. per l'ora legale.
PREVIEW_LIMIT = 320  # Lato dello schermo della scheda.

# Porta USB del firmware (seriale e unità con l'installer).
USB_VID, USB_PID = 0x303A, 0x4003


class Control:
    """Stato del collegamento, letto e comandato dall'icona da un altro thread."""

    def __init__(self, on_change: Callable[[], None] = lambda: None):
        self._on_change = on_change
        self._wake = threading.Event()
        self.paused = False
        self.stopped = False
        self.port: str | None = None
        self._alerts: queue.SimpleQueue[dict] = queue.SimpleQueue()

    @property
    def active(self) -> bool:
        return not (self.paused or self.stopped)

    @property
    def status(self) -> str:
        if self.paused:
            return "disattivato"
        return f"collegato a {self.port}" if self.port else "in attesa della scheda"

    def pause(self) -> None:
        self.paused = True
        self._changed()

    def resume(self) -> None:
        self.paused = False
        self._changed()

    def stop(self) -> None:
        self.stopped = True
        self._changed()

    def set_port(self, port: str | None) -> None:
        if port != self.port:
            self.port = port
            self._on_change()

    def alert(self, message: dict) -> None:
        """Avviso per la scheda. Se non è collegata si perde: più tardi non servirebbe."""
        if self.port is not None:
            self._alerts.put(message)

    def take_alerts(self) -> list[dict]:
        messages = []
        while not self._alerts.empty():
            messages.append(self._alerts.get())
        return messages

    def wait(self, seconds: float | None) -> None:
        """Attende, ma torna subito se arriva un comando."""
        self._wake.wait(seconds)
        self._wake.clear()

    def _changed(self) -> None:
        self._wake.set()
        self._on_change()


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
    # DTR segnala alla scheda che il programma ascolta. RTS resta a riposo: insieme
    # comandano il riavvio per l'aggiornamento del firmware.
    port.dtr = True
    port.rts = False
    port.open()
    return port


class Service:
    def __init__(
        self,
        config_file: ConfigFile,
        volume,
        brightness,
        thermometer,
        gpu_load,
        usage,
        control: Control | None = None,
        mouse: Mouse | None = None,
        camera: Camera | None = None,
        media: MediaMonitor | None = None,
    ):
        self._config_file = config_file
        self._volume = volume
        self._brightness = brightness
        self._thermometer = thermometer
        self._gpu_load = gpu_load
        self._usage = usage
        self._control = control or Control()
        self._mouse = mouse or Mouse()
        self._camera = camera or Camera()
        self._media = media or MediaMonitor()
        self._transfer = Transfer()
        self._camera_until = 0.0  # Fino a quando le immagini spettano alla webcam.
        self._cover = None  # Copertina già arrivata sulla scheda.
        self._track: dict | None = None
        self._mouse_used = -MOUSE_SECONDS
        self._last_state: dict | None = None
        psutil.cpu_percent()  # La prima lettura serve solo come riferimento.

    @classmethod
    def for_this_pc(cls, config_file: ConfigFile, control: Control) -> "Service":
        usage = UsageMonitor()
        usage.start()
        media = MediaMonitor()
        media.start()
        return cls(
            config_file,
            Volume(),
            Brightness(),
            temperature.open_source(),
            gpu.open_load(),
            usage,
            control,
            media=media,
        )

    # Messaggi verso la scheda

    def state(self) -> dict:
        mouse_idle = time.monotonic() - self._mouse_used >= MOUSE_SECONDS
        if self._last_state is None or mouse_idle:
            self._last_state = self._read_state()
        return self._last_state

    def _read_state(self) -> dict:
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
            # "mouse" vale per la versione 0.4.0 del firmware, "drag" per le successive.
            "mouse": True,
            "drag": True,
            "camera": True,
        }

    def apps(self) -> dict:
        apps = self._config_file.config.apps
        return {
            "t": "apps",
            "names": [app.name for app in apps],
            "kinds": "".join(app.kind for app in apps),
        }

    @staticmethod
    def time() -> dict:
        """Ora locale, in secondi dal 1970 come se il fuso orario fosse quello di Greenwich."""
        return {"t": "time", "v": calendar.timegm(time.localtime())}

    def track(self) -> dict:
        self._track = self._media.message()
        return self._track

    def everything(self) -> list[dict]:
        """Ciò che la scheda deve sapere appena si collega."""
        self._cover = None
        return [self.time(), self.apps(), self.claude(), self.track(), self.state()]

    def claude(self) -> dict:
        return self._usage.message(datetime.now())

    # Comandi dalla scheda

    def handle(self, message: dict) -> list[dict]:
        """Esegue un comando e restituisce i messaggi di risposta."""
        kind, value = message["t"], protocol.percent(message)
        if kind == "hello":
            if message.get("v") != protocol.VERSION:
                log.warning("Versione del protocollo diversa: aggiornare firmware o programma")
            return self.everything()
        if kind == "volume" and value is not None:
            _attempt("volume", lambda: self._volume.set(value))
        elif kind == "brightness" and value is not None:
            _attempt("luminosità", lambda: self._brightness.set(value))
        elif kind == "mute" and isinstance(message.get("v"), bool):
            _attempt("muto", lambda: self._volume.set_mute(message["v"]))
        elif kind == "media" and message.get("v") in tuple(controls.MEDIA_KEYS):
            controls.press_media_key(message["v"])
        elif kind in ("move", "button", "click", "scroll"):
            self._use_mouse(message)
        elif kind == "camera":
            self._use_camera(message)
        elif kind == "shoot":
            self._camera.shoot()
        elif kind == "got":
            return self._transfer.confirm(message.get("id"), message.get("v"))
        elif kind == "launch":
            return self._launch(message.get("v"))
        return []

    def _use_mouse(self, message: dict) -> None:
        self._mouse_used = time.monotonic()
        kind = message["t"]
        if kind == "move":
            x, y = (protocol.integer(message, axis, MOUSE_LIMIT) for axis in ("x", "y"))
            if x is not None and y is not None:
                self._mouse.move(x, y)
        elif kind == "scroll":
            if (amount := protocol.integer(message, "v", MOUSE_LIMIT)) is not None:
                self._mouse.scroll(amount)
        elif message.get("v") in tuple(controls.MOUSE_BUTTONS):
            if kind == "click":
                self._mouse.click(message["v"])
            elif isinstance(message.get("down"), bool):
                self._mouse.press(message["v"], message["down"])

    def _use_camera(self, message: dict) -> None:
        if message.get("v") is not True:
            self.stop_camera()
            return
        width, height = (protocol.integer(message, side, PREVIEW_LIMIT) for side in ("w", "h"))
        if width and height and min(width, height) > 0:
            if self._transfer.sending_cover:
                self._transfer.cancel()  # Si riprende alla fine.
            self._camera_until = time.monotonic() + KEEP_SECONDS
            self._camera.preview(width, height)

    def stop_camera(self) -> None:
        self._camera.stop()
        self._camera_until = 0.0
        self._transfer.cancel()

    def images(self) -> list[dict]:
        """Messaggi con le immagini: una parte quando l'altra è arrivata."""
        messages = self._transfer.check()
        if (error := self._camera.take_error()) is not None:
            messages.append({"t": "camera", "error": error})
        if not self._transfer.busy and (image := self._camera.take()):
            messages += self._transfer.start(image)
        messages += self._send_cover()
        return messages

    def _send_cover(self) -> list[dict]:
        cover = self._media.cover()
        if self._transfer.delivered is not None and self._transfer.delivered.cover:
            self._cover, self._transfer.delivered = self._transfer.delivered, None
        waiting = self._transfer.busy or time.monotonic() < self._camera_until
        if cover is None or cover is self._cover or waiting:
            return []
        # La scheda butta la copertina quando cambia brano: il titolo deve arrivare prima.
        messages = [] if self._media.message() == self._track else [self.track()]
        if (
            self._media.cover() is not cover
        ):  # Cambiato proprio adesso: si riprova al prossimo giro.
            return messages
        return messages + self._transfer.start(cover)

    def release_mouse(self, silence: float = 0) -> None:
        """Rilascia i pulsanti se la scheda tace da `silence` secondi."""
        if self._mouse.held and time.monotonic() - self._mouse_used >= silence:
            self._mouse.release()

    def _launch(self, index) -> list[dict]:
        apps = self._config_file.config.apps
        if isinstance(index, bool) or not isinstance(index, int) or not 0 <= index < len(apps):
            return []
        app = apps[index]
        try:
            notice = launcher.launch(app)
        except OSError as error:
            log.error("%s non si avvia: %s", app.name, error)
            failed = "non si avvia" if app.target else "non riesce"
            return [{"t": "error", "text": f"{app.name} {failed}"}]
        log.info("Avviato %s", app.name)
        return [{"t": "error", "text": notice}] if notice else []

    # Ciclo principale

    def reload_config(self) -> bool:
        try:
            return self._config_file.reload_if_changed()
        except ConfigError as error:
            log.error("config.toml: %s", error)
            return False

    def run(self) -> None:
        """Tiene collegata la scheda finché non arriva Control.stop()."""
        control = self._control
        problem = None
        while not control.stopped:
            if control.paused:
                control.wait(None)
                continue
            self.reload_config()
            name = find_port(self._config_file.config.port)
            if name is not None:
                try:
                    with open_port(name) as port:
                        log.info("Collegato a %s", name)
                        problem = None
                        control.set_port(name)
                        self.serve(port)
                    log.info("Collegamento chiuso")
                except serial.SerialException as error:
                    if str(error) != problem:  # Non si ripete a ogni tentativo.
                        problem = str(error)
                        log.warning("%s: %s", name, error)
                finally:
                    control.set_port(None)
            if control.active:
                control.wait(RETRY_SECONDS)

    def serve(self, port) -> None:
        """Scambia messaggi finché il collegamento è attivo.

        Solleva SerialException se la scheda viene scollegata.
        """
        self._media.set_active(True)
        try:
            self._exchange(port)
        finally:
            self._media.set_active(False)
            # Nessuno potrebbe più farlo.
            self.release_mouse()
            self.stop_camera()

    def _exchange(self, port) -> None:
        self._control.take_alerts()
        claude = None
        for message in self.everything():
            if message["t"] == "claude":
                claude = message
            port.write(protocol.encode(message))
        clock = self.time()["v"] - time.monotonic()  # Differenza tra l'ora e il tempo trascorso.
        next_time = time.monotonic() + TIME_SECONDS
        buffer = b""
        next_state = time.monotonic() + STATE_SECONDS
        while self._control.active:
            buffer += port.read(max(1, port.in_waiting))
            *lines, buffer = buffer.split(b"\n")
            buffer = buffer[-protocol.MAX_LINE :]
            replies = []
            for message in protocol.latest(lines):
                replies += self.handle(message)
            self.release_mouse(HOLD_SECONDS)
            replies += self._control.take_alerts()
            replies += self.images()

            now = time.monotonic()
            if now >= next_state:
                next_state = now + STATE_SECONDS
                if self.reload_config():
                    replies.append(self.apps())
                replies.append(self.state())
                moment = self.time()
                if now >= next_time or abs(moment["v"] - now - clock) > TIME_ERROR:
                    clock, next_time = moment["v"] - now, now + TIME_SECONDS
                    replies.append(moment)
                if self._media.message() != self._track:
                    replies.append(self.track())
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
