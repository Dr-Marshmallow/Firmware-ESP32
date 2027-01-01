"""Volume e luminosità di Windows. Va usato da un solo thread, con COM inizializzato."""

import ctypes
from ctypes import wintypes

import comtypes
import comtypes.client
from pycaw.constants import EDataFlow, ERole
from pycaw.pycaw import AudioUtilities, IAudioEndpointVolume


class Volume:
    """Volume dell'uscita audio predefinita, riletta ogni volta perché può cambiare."""

    @staticmethod
    def _endpoint():
        # AudioUtilities.GetSpeakers() legge anche tutte le proprietà dell'uscita, e impiega quasi
        # due decimi di secondo: troppi per un ciclo che muove anche il mouse.
        try:
            device = AudioUtilities.GetDeviceEnumerator().GetDefaultAudioEndpoint(
                EDataFlow.eRender.value, ERole.eMultimedia.value
            )
        except comtypes.COMError:
            return None
        interface = device.Activate(IAudioEndpointVolume._iid_, comtypes.CLSCTX_ALL, None)
        return interface.QueryInterface(IAudioEndpointVolume)

    def read(self) -> tuple[int, bool] | None:
        """Volume da 0 a 100 e stato muto, o None senza uscite audio."""
        endpoint = self._endpoint()
        if endpoint is None:
            return None
        return round(endpoint.GetMasterVolumeLevelScalar() * 100), bool(endpoint.GetMute())

    def set(self, percent: int) -> None:
        if endpoint := self._endpoint():
            endpoint.SetMasterVolumeLevelScalar(percent / 100, None)

    def set_mute(self, mute: bool) -> None:
        if endpoint := self._endpoint():
            endpoint.SetMute(mute, None)


# Codici dei tasti multimediali di Windows.
MEDIA_KEYS = {"next": 0xB0, "previous": 0xB1, "playpause": 0xB3}
_KEYEVENTF_EXTENDEDKEY, _KEYEVENTF_KEYUP = 1, 2


def press_media_key(name: str) -> None:
    """Preme un tasto multimediale: risponde il programma che sta riproducendo."""
    key = MEDIA_KEYS[name]
    for flags in (0, _KEYEVENTF_KEYUP):
        ctypes.windll.user32.keybd_event(key, 0, _KEYEVENTF_EXTENDEDKEY | flags, 0)


# Pulsanti del mouse: pressione e rilascio.
MOUSE_BUTTONS = {"left": (0x02, 0x04), "right": (0x08, 0x10)}
_MOUSEEVENTF_MOVE, _MOUSEEVENTF_WHEEL = 0x01, 0x800
_MOUSEEVENTF_ABSOLUTE, _MOUSEEVENTF_VIRTUALDESK = 0x8000, 0x4000
_VIRTUAL_SCREEN = (76, 77, 78, 79)  # Posizione e dimensioni dell'insieme degli schermi.
_PER_MONITOR_AWARE_V2 = -4


def _mouse_event(flags: int, x: int = 0, y: int = 0, data: int = 0) -> None:
    ctypes.windll.user32.mouse_event(flags, x, y, data, 0)


class Mouse:
    """Mouse di Windows, comandato dal trackpad della scheda."""

    def __init__(self):
        self._rest = [0.0, 0.0]  # Frazioni di pixel non ancora applicate.
        self._held: set[str] = set()

    @property
    def held(self) -> bool:
        return bool(self._held)

    def move(self, x: int, y: int) -> None:
        """Sposta il puntatore di pochi punti, ingranditi come il resto dello schermo.

        La posizione è assoluta: con quella relativa Windows aggiunge la propria accelerazione,
        che su spostamenti così piccoli e frequenti dà un movimento a scatti.
        """
        user32 = ctypes.windll.user32
        # Senza, con lo schermo ingrandito le coordinate sarebbero arrotondate.
        user32.SetThreadDpiAwarenessContext(ctypes.c_void_p(_PER_MONITOR_AWARE_V2))
        scale = user32.GetDpiForSystem() / 96
        point = wintypes.POINT()
        if not user32.GetCursorPos(ctypes.byref(point)):
            return  # Schermata protetta, es. una richiesta di amministratore.
        left, top, width, height = (user32.GetSystemMetrics(i) for i in _VIRTUAL_SCREEN)
        target = []
        for axis, (step, now) in enumerate(((x, point.x), (y, point.y))):
            exact = step * scale + self._rest[axis]
            self._rest[axis] = exact - int(exact)
            target.append(now + int(exact))
        _mouse_event(
            _MOUSEEVENTF_MOVE | _MOUSEEVENTF_ABSOLUTE | _MOUSEEVENTF_VIRTUALDESK,
            normalize(target[0] - left, width),
            normalize(target[1] - top, height),
        )

    def press(self, button: str, down: bool) -> None:
        """Preme o rilascia un pulsante. Ripetere lo stato attuale non ha effetto."""
        if down == (button in self._held):
            return
        _mouse_event(MOUSE_BUTTONS[button][0 if down else 1])
        if down:
            self._held.add(button)
        else:
            self._held.discard(button)

    def release(self) -> None:
        for button in tuple(self._held):
            self.press(button, False)

    def click(self, button: str) -> None:
        self.press(button, True)
        self.press(button, False)

    def scroll(self, amount: int) -> None:
        """Gira la rotellina: 120 è uno scatto verso l'alto."""
        _mouse_event(_MOUSEEVENTF_WHEEL, data=amount)


def normalize(position: int, size: int) -> int:
    """Centro di un pixel nelle coordinate assolute di Windows, da 0 a 65535."""
    position = max(0, min(size - 1, position))
    return (2 * position + 1) * 65536 // (2 * size)


class Brightness:
    """Luminosità dello schermo integrato, tramite WMI."""

    def __init__(self):
        self._wmi = comtypes.client.CoGetObject(r"winmgmts:\\.\root\wmi", dynamic=True)

    def _first(self, class_name: str):
        for item in self._wmi.ExecQuery(f"SELECT * FROM {class_name} WHERE Active = TRUE"):
            return item
        return None

    def read(self) -> int | None:
        """Luminosità da 0 a 100, o None se lo schermo non la permette."""
        monitor = self._first("WmiMonitorBrightness")
        return None if monitor is None else int(monitor.Properties_.Item("CurrentBrightness").Value)

    def set(self, percent: int) -> None:
        methods = self._first("WmiMonitorBrightnessMethods")
        if methods is None:
            return
        name = "WmiSetBrightness"
        arguments = methods.Methods_.Item(name).InParameters.SpawnInstance_()
        arguments.Properties_.Item("Timeout").Value = 0
        arguments.Properties_.Item("Brightness").Value = percent
        methods.ExecMethod_(name, arguments)
