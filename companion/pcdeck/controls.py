"""Volume e luminosità di Windows. Va usato da un solo thread, con COM inizializzato."""

import ctypes

import comtypes.client
from pycaw.pycaw import AudioUtilities


class Volume:
    """Volume dell'uscita audio predefinita, riletta ogni volta perché può cambiare."""

    @staticmethod
    def _endpoint():
        device = AudioUtilities.GetSpeakers()
        return device.EndpointVolume if device else None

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


def _mouse_event(flags: int, x: int = 0, y: int = 0, data: int = 0) -> None:
    ctypes.windll.user32.mouse_event(flags, x, y, data, 0)


def move_mouse(x: int, y: int) -> None:
    """Sposta il puntatore rispetto a dov'è, con la velocità scelta in Windows."""
    _mouse_event(_MOUSEEVENTF_MOVE, x, y)


def click_mouse(button: str) -> None:
    for flags in MOUSE_BUTTONS[button]:
        _mouse_event(flags)


def scroll_mouse(amount: int) -> None:
    """Gira la rotellina: 120 è uno scatto verso l'alto."""
    _mouse_event(_MOUSEEVENTF_WHEEL, data=amount)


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
