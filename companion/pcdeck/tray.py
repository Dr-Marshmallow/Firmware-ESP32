"""Icona accanto all'orologio di Windows, con il menu del programma."""

import ctypes
import threading
from collections.abc import Callable
from ctypes import wintypes
from dataclasses import dataclass
from pathlib import Path

from .paths import APP_NAME, ICONS

WINDOW_CLASS = "PCDeckTray"

_WM_DESTROY, _WM_CLOSE, _WM_ENDSESSION = 0x0002, 0x0010, 0x0016
_WM_LBUTTONUP, _WM_RBUTTONUP, _WM_COPYDATA = 0x0202, 0x0205, 0x004A
_WM_TRAY, _WM_REFRESH = 0x8001, 0x8002  # Da WM_APP in su: messaggi del programma.
_NIM_ADD, _NIM_MODIFY, _NIM_DELETE = 0, 1, 2
_NIF_MESSAGE, _NIF_ICON, _NIF_TIP, _NIF_INFO = 0x01, 0x02, 0x04, 0x10
_NIIF_INFO = 0x01
_MF_GRAYED, _MF_CHECKED, _MF_SEPARATOR = 0x0001, 0x0008, 0x0800
_TPM_RIGHTBUTTON, _TPM_NONOTIFY, _TPM_RETURNCMD = 0x0002, 0x0080, 0x0100
_IMAGE_ICON, _LR_LOADFROMFILE = 1, 0x0010
_SM_CXSMICON, _SM_CYSMICON = 49, 50
_DPI_PER_MONITOR = -4

_LRESULT = ctypes.c_ssize_t
_WindowProc = ctypes.WINFUNCTYPE(
    _LRESULT, wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM
)


class _WindowClass(ctypes.Structure):
    _fields_ = [
        ("style", wintypes.UINT),
        ("procedure", _WindowProc),
        ("class_extra", ctypes.c_int),
        ("window_extra", ctypes.c_int),
        ("instance", wintypes.HINSTANCE),
        ("icon", wintypes.HICON),
        ("cursor", wintypes.HANDLE),
        ("background", wintypes.HBRUSH),
        ("menu_name", wintypes.LPCWSTR),
        ("class_name", wintypes.LPCWSTR),
    ]


class _NotifyIconData(ctypes.Structure):
    _fields_ = [
        ("size", wintypes.DWORD),
        ("window", wintypes.HWND),
        ("id", wintypes.UINT),
        ("flags", wintypes.UINT),
        ("callback_message", wintypes.UINT),
        ("icon", wintypes.HICON),
        ("tip", wintypes.WCHAR * 128),
        ("state", wintypes.DWORD),
        ("state_mask", wintypes.DWORD),
        ("info", wintypes.WCHAR * 256),
        ("version", wintypes.UINT),
        ("info_title", wintypes.WCHAR * 64),
        ("info_flags", wintypes.DWORD),
        ("guid", ctypes.c_byte * 16),
        ("balloon_icon", wintypes.HICON),
    ]


def _load_functions():
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    shell32 = ctypes.WinDLL("shell32", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    hwnd, uint, handle, text = wintypes.HWND, wintypes.UINT, wintypes.HANDLE, wintypes.LPCWSTR
    integer, message = ctypes.c_int, ctypes.POINTER(wintypes.MSG)
    signatures = [
        (kernel32.GetModuleHandleW, (wintypes.HMODULE, text)),
        (user32.RegisterClassW, (wintypes.ATOM, ctypes.POINTER(_WindowClass))),
        (user32.RegisterWindowMessageW, (uint, text)),
        (
            user32.CreateWindowExW,
            (
                (hwnd, wintypes.DWORD, text, text, wintypes.DWORD)
                + (integer,) * 4
                + (hwnd, handle, wintypes.HINSTANCE, wintypes.LPVOID)
            ),
        ),
        (user32.DefWindowProcW, (_LRESULT, hwnd, uint, wintypes.WPARAM, wintypes.LPARAM)),
        (user32.DestroyWindow, (wintypes.BOOL, hwnd)),
        (user32.PostMessageW, (wintypes.BOOL, hwnd, uint, wintypes.WPARAM, wintypes.LPARAM)),
        (user32.PostQuitMessage, (None, integer)),
        (user32.GetMessageW, (integer, message, hwnd, uint, uint)),
        (user32.TranslateMessage, (wintypes.BOOL, message)),
        (user32.DispatchMessageW, (_LRESULT, message)),
        (user32.LoadImageW, (handle, wintypes.HINSTANCE, text, uint, integer, integer, uint)),
        (user32.GetSystemMetrics, (integer, integer)),
        (user32.CreatePopupMenu, (wintypes.HMENU,)),
        (user32.AppendMenuW, (wintypes.BOOL, wintypes.HMENU, uint, ctypes.c_size_t, text)),
        (user32.DestroyMenu, (wintypes.BOOL, wintypes.HMENU)),
        (
            user32.TrackPopupMenu,
            ((integer, wintypes.HMENU, uint) + (integer,) * 3 + (hwnd, wintypes.LPVOID)),
        ),
        (user32.GetCursorPos, (wintypes.BOOL, ctypes.POINTER(wintypes.POINT))),
        (user32.SetForegroundWindow, (wintypes.BOOL, hwnd)),
        (
            shell32.Shell_NotifyIconW,
            (
                wintypes.BOOL,
                wintypes.DWORD,
                ctypes.POINTER(_NotifyIconData),
            ),
        ),
    ]
    for function, (result, *arguments) in signatures:
        function.restype, function.argtypes = result, arguments
    return user32, shell32, kernel32


class _CopyData(ctypes.Structure):
    _fields_ = [("kind", ctypes.c_size_t), ("size", wintypes.DWORD), ("data", ctypes.c_void_p)]


_COPY_LIMIT = 4096


@dataclass(frozen=True)
class MenuItem:
    """Voce del menu: senza azione è un'informazione, senza testo un separatore."""

    text: str = ""
    action: Callable[[], None] | None = None
    checked: bool = False


class Tray:
    """Va creata e fatta girare dallo stesso thread; refresh() e close() valgono da tutti."""

    def __init__(
        self,
        status: Callable[[], str],
        active: Callable[[], bool],
        menu: Callable[[], list[MenuItem]],
        on_data: Callable[[bytes], None] = lambda data: None,
    ):
        self._status, self._active, self._menu = status, active, menu
        self._on_data = on_data  # Riceve ciò che arriva da send_to_running().
        self._user32, self._shell32, kernel32 = _load_functions()
        # Icona e menu alla risoluzione reale, senza sfocature con lo schermo ingrandito.
        self._user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(_DPI_PER_MONITOR))
        self._icons = {name: self._load_icon(ICONS / f"{name}.ico") for name in ("on", "off")}
        # Windows lo invia quando la barra delle applicazioni riparte: l'icona va rimessa.
        self._taskbar_created = self._user32.RegisterWindowMessageW("TaskbarCreated")
        self._procedure = _WindowProc(self._on_message)  # Usata da Windows: va conservata.

        instance = kernel32.GetModuleHandleW(None)
        window_class = _WindowClass(
            procedure=self._procedure, instance=instance, class_name=WINDOW_CLASS
        )
        if not self._user32.RegisterClassW(ctypes.byref(window_class)):
            raise ctypes.WinError(ctypes.get_last_error())
        self._window = self._user32.CreateWindowExW(
            0, WINDOW_CLASS, APP_NAME, 0, 0, 0, 0, 0, None, None, instance, None
        )
        if not self._window:
            raise ctypes.WinError(ctypes.get_last_error())
        self._notify(_NIM_ADD)

    def run(self) -> None:
        """Gestisce l'icona fino alla chiusura del programma."""
        message = wintypes.MSG()
        while self._user32.GetMessageW(ctypes.byref(message), None, 0, 0) > 0:
            self._user32.TranslateMessage(ctypes.byref(message))
            self._user32.DispatchMessageW(ctypes.byref(message))

    def refresh(self) -> None:
        self._user32.PostMessageW(self._window, _WM_REFRESH, 0, 0)

    def close(self) -> None:
        self._user32.PostMessageW(self._window, _WM_CLOSE, 0, 0)

    def announce(self, text: str) -> None:
        """Mostra una notifica di Windows."""
        self._notify(_NIM_MODIFY, info=text)

    def _load_icon(self, path: Path):
        size = (self._user32.GetSystemMetrics(m) for m in (_SM_CXSMICON, _SM_CYSMICON))
        return self._user32.LoadImageW(None, str(path), _IMAGE_ICON, *size, _LR_LOADFROMFILE)

    def _notify(self, operation: int, info: str = "") -> None:
        data = _NotifyIconData(
            size=ctypes.sizeof(_NotifyIconData),
            window=self._window,
            id=1,
            flags=_NIF_MESSAGE | _NIF_ICON | _NIF_TIP | (_NIF_INFO if info else 0),
            callback_message=_WM_TRAY,
            icon=self._icons["on" if self._active() else "off"],
            tip=f"{APP_NAME}: {self._status()}"[:127],
            info=info[:255],
            info_title=APP_NAME if info else "",
            info_flags=_NIIF_INFO,
        )
        shown = self._shell32.Shell_NotifyIconW(operation, ctypes.byref(data))
        if not shown and operation == _NIM_MODIFY:
            # All'accesso la barra può non essere ancora pronta, e l'icona va aggiunta ora.
            self._shell32.Shell_NotifyIconW(_NIM_ADD, ctypes.byref(data))

    def _on_message(self, window, message, wparam, lparam):
        if message == _WM_TRAY:
            if lparam & 0xFFFF in (_WM_LBUTTONUP, _WM_RBUTTONUP):
                self._show_menu()
        elif message == _WM_COPYDATA:
            copied = ctypes.cast(lparam, ctypes.POINTER(_CopyData)).contents
            if copied.data and copied.size <= _COPY_LIMIT:
                self._on_data(ctypes.string_at(copied.data, copied.size))
        elif message == _WM_REFRESH:
            self._notify(_NIM_MODIFY)
        elif message == self._taskbar_created:
            self._notify(_NIM_ADD)
        elif message == _WM_CLOSE or (message == _WM_ENDSESSION and wparam):
            self._user32.DestroyWindow(window)
        elif message == _WM_DESTROY:
            self._notify(_NIM_DELETE)
            self._user32.PostQuitMessage(0)
        else:
            return self._user32.DefWindowProcW(window, message, wparam, lparam)
        return 0

    def _show_menu(self) -> None:
        items = self._menu()
        menu = self._user32.CreatePopupMenu()
        for number, item in enumerate(items, start=1):
            flags = 0 if item.text else _MF_SEPARATOR
            flags |= 0 if item.action else _MF_GRAYED
            flags |= _MF_CHECKED if item.checked else 0
            self._user32.AppendMenuW(menu, flags, number, item.text)
        point = wintypes.POINT()
        self._user32.GetCursorPos(ctypes.byref(point))
        # Senza il primo piano il menu non si chiuderebbe facendo clic altrove.
        self._user32.SetForegroundWindow(self._window)
        flags = _TPM_RIGHTBUTTON | _TPM_NONOTIFY | _TPM_RETURNCMD
        chosen = self._user32.TrackPopupMenu(menu, flags, point.x, point.y, 0, self._window, None)
        self._user32.DestroyMenu(menu)
        if chosen and (action := items[chosen - 1].action):
            action()


def close_running(timeout: float = 15) -> bool:
    """Chiude il programma già in esecuzione. False se non si chiude in tempo."""
    user32 = ctypes.WinDLL("user32")
    user32.FindWindowW.restype = wintypes.HWND
    user32.PostMessageW.argtypes = (
        wintypes.HWND,
        wintypes.UINT,
        wintypes.WPARAM,
        wintypes.LPARAM,
    )
    wait = threading.Event()
    for _ in range(int(timeout / 0.25)):
        window = user32.FindWindowW(WINDOW_CLASS, None)
        if not window:
            return True
        user32.PostMessageW(window, _WM_CLOSE, 0, 0)
        wait.wait(0.25)
    return False


def send_to_running(data: bytes, timeout: float = 2) -> bool:
    """Passa dei dati al programma già in esecuzione. False se è chiuso."""
    user32 = ctypes.WinDLL("user32")
    user32.FindWindowW.restype = wintypes.HWND
    user32.SendMessageTimeoutW.argtypes = (
        wintypes.HWND,
        wintypes.UINT,
        wintypes.WPARAM,
        ctypes.c_void_p,
        wintypes.UINT,
        wintypes.UINT,
        ctypes.c_void_p,
    )
    window = user32.FindWindowW(WINDOW_CLASS, None)
    if not window:
        return False
    block = ctypes.create_string_buffer(data, len(data))
    copied = _CopyData(0, len(data), ctypes.cast(block, ctypes.c_void_p))
    return bool(
        user32.SendMessageTimeoutW(
            window, _WM_COPYDATA, 0, ctypes.byref(copied), 0, int(timeout * 1000), None
        )
    )
