"""Porta in primo piano la finestra di un'applicazione appena avviata.

Windows lo permette solo al programma che l'utente sta usando: PC Deck, che lavora in sottofondo,
deve prima risultare l'ultimo ad aver ricevuto un comando.
"""

import ctypes
import threading
import time
from ctypes import wintypes

SEARCH_SECONDS = 10.0  # Alcuni programmi impiegano diversi secondi ad aprire la finestra.
_POLL_SECONDS = 0.1

_ASFW_ANY = 0xFFFFFFFF
_GWL_EXSTYLE = -20
_WS_EX_TOOLWINDOW, _WS_EX_NOACTIVATE = 0x80, 0x08000000
_DWMWA_CLOAKED = 14

_user32 = ctypes.WinDLL("user32")
_dwmapi = ctypes.WinDLL("dwmapi")
_EnumWindowsProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
_user32.EnumWindows.argtypes = (_EnumWindowsProc, wintypes.LPARAM)
_user32.GetForegroundWindow.restype = wintypes.HWND
for _function in ("SetForegroundWindow", "IsWindowVisible", "GetWindowTextLengthW"):
    getattr(_user32, _function).argtypes = (wintypes.HWND,)
_user32.GetWindowLongW.argtypes = (wintypes.HWND, ctypes.c_int)
_user32.AllowSetForegroundWindow.argtypes = (wintypes.DWORD,)
_dwmapi.DwmGetWindowAttribute.argtypes = (
    wintypes.HWND,
    wintypes.DWORD,
    ctypes.c_void_p,
    wintypes.DWORD,
)


def _claim() -> None:
    """Un movimento nullo del mouse: non fa nulla, ma Windows lo conta come un comando."""
    _user32.mouse_event(0x01, 0, 0, 0, 0)


def _is_app_window(window: int) -> bool:
    """Esclude notifiche, barre e finestre che Windows tiene nascoste."""
    if not _user32.IsWindowVisible(window) or not _user32.GetWindowTextLengthW(window):
        return False
    if _user32.GetWindowLongW(window, _GWL_EXSTYLE) & (_WS_EX_TOOLWINDOW | _WS_EX_NOACTIVATE):
        return False
    cloaked = wintypes.DWORD()
    _dwmapi.DwmGetWindowAttribute(window, _DWMWA_CLOAKED, ctypes.byref(cloaked), 4)
    return not cloaked.value


def _app_windows() -> list[int]:
    """Finestre delle applicazioni, da quella più in alto."""
    found = []

    def visit(window, _):
        if _is_app_window(window):
            found.append(window)
        return True

    _user32.EnumWindows(_EnumWindowsProc(visit), 0)
    return found


class Foreground:
    """Da creare prima di avviare l'applicazione; raise_new_window() si chiama subito dopo."""

    def __init__(self):
        self._windows = set(_app_windows())
        self._current = _user32.GetForegroundWindow()
        _claim()
        # Chi era già aperto, come il browser, porta avanti da solo la propria finestra.
        _user32.AllowSetForegroundWindow(_ASFW_ANY)

    def raise_new_window(self) -> threading.Thread:
        """Aspetta la finestra in un altro thread, per non fermare il collegamento."""
        thread = threading.Thread(target=self._wait_and_raise, daemon=True)
        thread.start()
        return thread

    def _wait_and_raise(self) -> None:
        deadline = time.monotonic() + SEARCH_SECONDS
        while time.monotonic() < deadline:
            # Una finestra diversa è già davanti: quella giusta, o una scelta ora dall'utente.
            if _user32.GetForegroundWindow() not in (None, self._current):
                return
            new = [window for window in _app_windows() if window not in self._windows]
            if new:
                _claim()
                _user32.SetForegroundWindow(new[0])
            time.sleep(_POLL_SECONDS)
