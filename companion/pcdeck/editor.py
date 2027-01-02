"""Finestra per scegliere i pulsanti della scheda App, fatta con i controlli di Windows."""

import ctypes
import logging
import subprocess
import threading
from collections.abc import Callable
from ctypes import wintypes
from dataclasses import replace

from . import config
from .actions import ACTIONS
from .config import MAX_APPS, MAX_NAME_LENGTH, AppEntry, Config, ConfigError
from .paths import APP_NAME, ICONS
from .tray import _load_functions, _WindowClass, _WindowProc

log = logging.getLogger("pcdeck")

TITLE = f"{APP_NAME}: scegli le applicazioni"
KINDS = ("Apri un programma, un file o un sito", "Premi una combinazione di tasti", "Azione pronta")
_LETTERS = "pka"  # Nello stesso ordine: vedi AppEntry.kind.


class AppList:
    """Elenco dei pulsanti in corso di modifica."""

    def __init__(self, apps: tuple[AppEntry, ...]):
        self.apps = list(apps)

    def add(self) -> int:
        self.apps.append(AppEntry("Nuovo"))
        return len(self.apps) - 1

    def remove(self, index: int) -> int:
        """Restituisce il pulsante da selezionare dopo, -1 se non ne restano."""
        del self.apps[index]
        return min(index, len(self.apps) - 1)

    def move(self, index: int, step: int) -> int:
        target = max(0, min(len(self.apps) - 1, index + step))
        self.apps.insert(target, self.apps.pop(index))
        return target

    def set_kind(self, index: int, kind: int) -> None:
        """Cambia ciò che fa il pulsante. Un'azione pronta dà anche il nome, se non c'era."""
        name = self.apps[index].name
        letter = _LETTERS[kind]
        if letter == self.apps[index].kind:
            return
        if letter == "a":
            self.apps[index] = AppEntry(name)
            self.set_action(index, 0)
        else:
            self.apps[index] = AppEntry(name, keys="ctrl+c" if letter == "k" else "")

    def set_action(self, index: int, action: int) -> None:
        key = list(ACTIONS)[action]
        name = self.apps[index].name
        titles = [title for title, _run in ACTIONS.values()]
        if not name or name == "Nuovo" or name in titles:
            name = ACTIONS[key][0]
        self.apps[index] = AppEntry(name, action=key)

    def set_arguments(self, index: int, text: str) -> None:
        self.apps[index] = replace(self.apps[index], args=tuple(split_arguments(text)))

    def first_error(self) -> tuple[int, str] | None:
        for index, app in enumerate(self.apps):
            try:
                config.check(app)
            except ConfigError as error:
                return index, str(error)
        return None


def split_arguments(text: str) -> list[str]:
    """Divide gli argomenti con le regole di Windows, inverse di subprocess.list2cmdline()."""
    if not text.strip():
        return []
    shell32 = ctypes.WinDLL("shell32")
    shell32.CommandLineToArgvW.restype = ctypes.POINTER(wintypes.LPWSTR)
    shell32.CommandLineToArgvW.argtypes = (wintypes.LPCWSTR, ctypes.POINTER(ctypes.c_int))
    count = ctypes.c_int()
    # Il primo nome, del programma, segue regole diverse: se ne mette uno finto.
    found = shell32.CommandLineToArgvW(f"x {text}", ctypes.byref(count))
    result = [found[i] for i in range(1, count.value)]
    ctypes.WinDLL("kernel32").LocalFree(ctypes.cast(found, ctypes.c_void_p))
    return result


_WS_CHILD, _WS_VISIBLE, _WS_TABSTOP = 0x40000000, 0x10000000, 0x00010000
_WS_BORDER, _WS_VSCROLL = 0x00800000, 0x00200000
_WINDOW_STYLE = 0x00C00000 | 0x00080000 | 0x00020000  # Titolo, menu di sistema e riduzione.
_WS_EX_CONTROLPARENT, _WS_EX_CLIENTEDGE = 0x00010000, 0x00000200
_ES_AUTOHSCROLL, _LBS_NOTIFY, _CBS_DROPDOWNLIST, _BS_DEFPUSHBUTTON = 0x80, 0x01, 0x03, 0x01
_WM_DESTROY, _WM_SETFONT, _WM_CLOSE, _WM_COMMAND = 0x0002, 0x0030, 0x0010, 0x0111
_EM_SETLIMITTEXT, _EM_SETCUEBANNER = 0x00C5, 0x1501
_LB_ADDSTRING, _LB_RESETCONTENT, _LB_SETCURSEL, _LB_GETCURSEL = 0x0180, 0x0184, 0x0186, 0x0188
_CB_ADDSTRING, _CB_SETCURSEL, _CB_GETCURSEL = 0x0143, 0x014E, 0x0147
_BN_CLICKED, _LBN_SELCHANGE, _CBN_SELCHANGE, _EN_CHANGE = 0, 1, 1, 0x0300
_SW_HIDE, _SW_SHOW, _SW_RESTORE = 0, 5, 9
_COLOR_BTNFACE, _IDC_ARROW = 15, 32512
_IDOK, _IDCANCEL = 1, 2
_MB_ICONWARNING, _MB_YESNO = 0x30, 0x04
_IDYES = 6
_OFN_FLAGS = 0x00080000 | 0x00001000 | 0x00000008  # Esplora file, esistente, cartella invariata.


class _OpenFileName(ctypes.Structure):
    _fields_ = [
        ("size", wintypes.DWORD),
        ("owner", wintypes.HWND),
        ("instance", wintypes.HINSTANCE),
        ("filter", wintypes.LPCWSTR),
        ("custom_filter", wintypes.LPWSTR),
        ("custom_filter_size", wintypes.DWORD),
        ("filter_index", wintypes.DWORD),
        ("file", wintypes.LPWSTR),
        ("file_size", wintypes.DWORD),
        ("file_title", wintypes.LPWSTR),
        ("file_title_size", wintypes.DWORD),
        ("initial_dir", wintypes.LPCWSTR),
        ("title", wintypes.LPCWSTR),
        ("flags", wintypes.DWORD),
        ("file_offset", wintypes.WORD),
        ("extension_offset", wintypes.WORD),
        ("extension", wintypes.LPCWSTR),
        ("data", wintypes.LPARAM),
        ("hook", ctypes.c_void_p),
        ("template", wintypes.LPCWSTR),
        ("reserved", ctypes.c_void_p),
        ("reserved_size", wintypes.DWORD),
        ("flags_ex", wintypes.DWORD),
    ]


def _load_editor_functions():
    user32, _shell32, kernel32 = _load_functions()
    gdi32 = ctypes.WinDLL("gdi32")
    comdlg32 = ctypes.WinDLL("comdlg32")
    hwnd, uint, text, integer = wintypes.HWND, wintypes.UINT, wintypes.LPCWSTR, ctypes.c_int
    boolean = wintypes.BOOL
    signatures = [
        (user32.SendMessageW, (ctypes.c_ssize_t, hwnd, uint, wintypes.WPARAM, ctypes.c_void_p)),
        (user32.SetWindowTextW, (boolean, hwnd, text)),
        (user32.GetWindowTextLengthW, (integer, hwnd)),
        (user32.GetWindowTextW, (integer, hwnd, wintypes.LPWSTR, integer)),
        (user32.ShowWindow, (boolean, hwnd, integer)),
        (user32.EnableWindow, (boolean, hwnd, boolean)),
        (user32.SetFocus, (hwnd, hwnd)),
        (user32.IsDialogMessageW, (boolean, hwnd, ctypes.POINTER(wintypes.MSG))),
        (user32.UnregisterClassW, (boolean, text, wintypes.HINSTANCE)),
        (user32.GetDpiForSystem, (uint,)),
        (user32.LoadCursorW, (wintypes.HANDLE, wintypes.HINSTANCE, ctypes.c_void_p)),
        (user32.MessageBoxW, (integer, hwnd, text, text, uint)),
        (
            user32.AdjustWindowRectExForDpi,
            (
                boolean,
                ctypes.POINTER(wintypes.RECT),
                wintypes.DWORD,
                boolean,
                wintypes.DWORD,
                uint,
            ),
        ),
        (gdi32.DeleteObject, (boolean, wintypes.HANDLE)),
        (gdi32.CreateFontW, (wintypes.HANDLE, *(integer,) * 5, *(wintypes.DWORD,) * 8, text)),
        (comdlg32.GetOpenFileNameW, (boolean, ctypes.POINTER(_OpenFileName))),
    ]
    for function, (result, *arguments) in signatures:
        function.restype, function.argtypes = result, arguments
    return user32, kernel32, gdi32, comdlg32


class Editor:
    """Finestra di modifica. Va creata e fatta girare dallo stesso thread."""

    CLASS = "PCDeckEditor"
    _WIDTH, _HEIGHT = 560, 346

    def __init__(self, current: Config, save: Callable[[Config], None]):
        self._config = current
        self._save = save
        self._list = AppList(current.apps)
        self._loading = True  # Mentre si riempiono i campi i loro avvisi non contano.
        self._user32, self._kernel32, self._gdi32, self._comdlg32 = _load_editor_functions()
        self._handlers: dict[tuple[int, int], Callable[[], None]] = {}
        self._next_id = 100
        self._procedure = _WindowProc(self._on_message)
        self._dpi = self._user32.GetDpiForSystem()
        self._instance = self._kernel32.GetModuleHandleW(None)
        window_class = _WindowClass(
            procedure=self._procedure,
            instance=self._instance,
            class_name=self.CLASS,
            background=_COLOR_BTNFACE + 1,
            cursor=self._user32.LoadCursorW(None, _IDC_ARROW),
            icon=self._user32.LoadImageW(None, str(ICONS / "on.ico"), 1, 0, 0, 0x0010),
        )
        if not self._user32.RegisterClassW(ctypes.byref(window_class)):
            raise ctypes.WinError(ctypes.get_last_error())
        # Segoe UI 9, il carattere delle finestre di Windows.
        self._font = self._gdi32.CreateFontW(
            -round(12 * self._dpi / 96), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, "Segoe UI"
        )
        self.window = self._create_window()
        self._create_controls()
        self._show_list(0 if self._list.apps else -1)
        self._user32.ShowWindow(self.window, _SW_SHOW)
        self._user32.SetForegroundWindow(self.window)

    def run(self) -> None:
        message = wintypes.MSG()
        while self._user32.GetMessageW(ctypes.byref(message), None, 0, 0) > 0:
            # Gestisce Tab, Invio ed Esc come nelle finestre di dialogo.
            if not self._user32.IsDialogMessageW(self.window, ctypes.byref(message)):
                self._user32.TranslateMessage(ctypes.byref(message))
                self._user32.DispatchMessageW(ctypes.byref(message))
        self._gdi32.DeleteObject(self._font)
        self._user32.UnregisterClassW(self.CLASS, self._instance)

    # Costruzione

    def _scale(self, *values: int) -> list[int]:
        return [round(value * self._dpi / 96) for value in values]

    def _create_window(self):
        width, height = self._scale(self._WIDTH, self._HEIGHT)
        area = wintypes.RECT(0, 0, width, height)
        self._user32.AdjustWindowRectExForDpi(
            ctypes.byref(area), _WINDOW_STYLE, False, _WS_EX_CONTROLPARENT, self._dpi
        )
        width, height = area.right - area.left, area.bottom - area.top
        screen = (self._user32.GetSystemMetrics(i) for i in (0, 1))
        x, y = ((side - size) // 2 for side, size in zip(screen, (width, height), strict=True))
        window = self._user32.CreateWindowExW(
            _WS_EX_CONTROLPARENT,
            self.CLASS,
            TITLE,
            _WINDOW_STYLE,
            x,
            y,
            width,
            height,
            None,
            None,
            self._instance,
            None,
        )
        if not window:
            raise ctypes.WinError(ctypes.get_last_error())
        return window

    def _add(self, kind, text, x, y, width, height, style=0, edge=0, number=0):
        if not number:
            number = self._next_id
            self._next_id += 1
        x, y, width, height = self._scale(x, y, width, height)
        style |= _WS_CHILD | _WS_VISIBLE
        control = self._user32.CreateWindowExW(
            edge, kind, text, style, x, y, width, height, self.window, number, self._instance, None
        )
        self._user32.SendMessageW(control, _WM_SETFONT, self._font, None)
        return control, number

    def _label(self, text, x, y, width=314):
        return self._add("STATIC", text, x, y, width, 18)[0]

    def _button(self, text, x, y, width, action, number=0, style=0):
        control, number = self._add(
            "BUTTON", text, x, y, width, 26, _WS_TABSTOP | style, number=number
        )
        self._handlers[number, _BN_CLICKED] = action
        return control

    def _edit(self, x, y, width, action, hint="", limit=0):
        style = _WS_TABSTOP | _ES_AUTOHSCROLL
        control, number = self._add("EDIT", "", x, y, width, 23, style, _WS_EX_CLIENTEDGE)
        self._handlers[number, _EN_CHANGE] = action
        if hint:
            self._user32.SendMessageW(control, _EM_SETCUEBANNER, 1, _text(hint))
        if limit:
            self._user32.SendMessageW(control, _EM_SETLIMITTEXT, limit, None)
        return control

    def _combo(self, x, y, width, choices, action):
        style = _WS_TABSTOP | _CBS_DROPDOWNLIST | _WS_VSCROLL
        control, number = self._add("COMBOBOX", "", x, y, width, 200, style)
        for choice in choices:
            self._user32.SendMessageW(control, _CB_ADDSTRING, 0, _text(choice))
        self._handlers[number, _CBN_SELCHANGE] = action
        return control

    def _create_controls(self) -> None:
        self._label("Pulsanti della scheda App", 14, 12, 220)
        self._box, number = self._add(
            "LISTBOX", "", 14, 32, 200, 214, _WS_TABSTOP | _LBS_NOTIFY | _WS_VSCROLL, 0x200
        )
        self._handlers[number, _LBN_SELCHANGE] = lambda: self._show_fields()
        self._new = self._button("Aggiungi", 14, 252, 97, self._on_add)
        self._remove = self._button("Togli", 117, 252, 97, self._on_remove)
        self._up = self._button("Sposta su", 14, 282, 97, lambda: self._on_move(-1))
        self._down = self._button("Sposta giù", 117, 282, 97, lambda: self._on_move(1))

        left, width = 232, 314
        self._label("Nome sul display", left, 12)
        self._name = self._edit(left, 32, width, self._on_name, limit=MAX_NAME_LENGTH)
        self._label("Che cosa fa", left, 68)
        self._kind = self._combo(left, 88, width, KINDS, self._on_kind)
        # Un gruppo di campi per ogni tipo: si vede solo quello che serve.
        self._target = self._edit(
            left, 144, width - 86, self._on_target, "Programma, file, cartella o indirizzo web"
        )
        self._arguments = self._edit(left, 200, width, self._on_arguments)
        self._keys = self._edit(left, 144, width, self._on_keys, "ctrl+maiusc+s")
        titles = [title for title, _run in ACTIONS.values()]
        self._action = self._combo(left, 144, width, titles, self._on_action)
        self._groups = (
            (
                self._label("Che cosa aprire", left, 124),
                self._target,
                self._button("Sfoglia...", left + width - 80, 142, 80, self._on_browse),
                self._label("Argomenti (facoltativi)", left, 180),
                self._arguments,
            ),
            (
                self._label("Combinazione", left, 124),
                self._keys,
                self._label("Unisci i tasti con +. Usa ctrl, alt, maiusc, win,", left, 176),
                self._label("lettere, numeri, f1-f24, invio, esc, tab, spazio,", left, 196),
                self._label("canc, stamp, inizio, fine, pagsu, paggiu,", left, 214),
                self._label("su, giu, sinistra, destra.", left, 232),
            ),
            (self._label("Azione", left, 124), self._action),
        )
        self._button("Salva", 346, 306, 97, self._on_save, _IDOK, _BS_DEFPUSHBUTTON)
        self._button("Annulla", 449, 306, 97, self._on_cancel, _IDCANCEL)

    # Dati nei controlli

    @property
    def _selected(self) -> int:
        return self._user32.SendMessageW(self._box, _LB_GETCURSEL, 0, None)

    @property
    def _app(self) -> AppEntry:
        return self._list.apps[self._selected]

    def _change(self, **fields) -> None:
        index = self._selected
        if index >= 0:
            self._list.apps[index] = replace(self._list.apps[index], **fields)

    def _read(self, control) -> str:
        length = self._user32.GetWindowTextLengthW(control)
        text = ctypes.create_unicode_buffer(length + 1)
        self._user32.GetWindowTextW(control, text, length + 1)
        return text.value

    def _show_list(self, selected: int) -> None:
        send = self._user32.SendMessageW
        send(self._box, _LB_RESETCONTENT, 0, None)
        for app in self._list.apps:
            send(self._box, _LB_ADDSTRING, 0, _text(app.name or " "))
        send(self._box, _LB_SETCURSEL, selected, None)
        self._show_fields()

    def _show_fields(self) -> None:
        index, count = self._selected, len(self._list.apps)
        app = self._list.apps[index] if index >= 0 else AppEntry("")
        kind = _LETTERS.index(app.kind)
        self._loading = True
        for control, text in (
            (self._name, app.name),
            (self._target, app.target),
            (self._arguments, subprocess.list2cmdline(app.args)),
            (self._keys, app.keys),
        ):
            if self._read(control) != text:
                self._user32.SetWindowTextW(control, text)
        self._user32.SendMessageW(self._kind, _CB_SETCURSEL, kind, None)
        action = list(ACTIONS).index(app.action) if app.action else 0
        self._user32.SendMessageW(self._action, _CB_SETCURSEL, action, None)
        for number, group in enumerate(self._groups):
            for control in group:
                self._user32.ShowWindow(control, _SW_SHOW if number == kind else _SW_HIDE)
                self._user32.EnableWindow(control, index >= 0)
        for control, enabled in (
            (self._new, count < MAX_APPS),
            (self._remove, index >= 0),
            (self._up, index > 0),
            (self._down, 0 <= index < count - 1),
            (self._name, index >= 0),
            (self._kind, index >= 0),
        ):
            self._user32.EnableWindow(control, enabled)
        self._loading = False

    # Comandi

    def _on_message(self, window, message, wparam, lparam):
        if message == _WM_COMMAND:
            handler = self._handlers.get((wparam & 0xFFFF, wparam >> 16 & 0xFFFF))
            if handler and not self._loading:
                try:
                    handler()
                except Exception:
                    log.exception("Finestra delle applicazioni")
        elif message == _WM_CLOSE:
            self._on_cancel()
        elif message == _WM_DESTROY:
            self._user32.PostQuitMessage(0)
        else:
            return self._user32.DefWindowProcW(window, message, wparam, lparam)
        return 0

    def _on_add(self) -> None:
        self._show_list(self._list.add())
        self._user32.SetFocus(self._name)

    def _on_remove(self) -> None:
        self._show_list(self._list.remove(self._selected))

    def _on_move(self, step: int) -> None:
        self._show_list(self._list.move(self._selected, step))

    def _on_name(self) -> None:
        self._change(name=self._read(self._name))
        self._show_list(self._selected)

    def _on_kind(self) -> None:
        self._list.set_kind(
            self._selected, self._user32.SendMessageW(self._kind, _CB_GETCURSEL, 0, None)
        )
        self._show_list(self._selected)

    def _on_action(self) -> None:
        self._list.set_action(
            self._selected, self._user32.SendMessageW(self._action, _CB_GETCURSEL, 0, None)
        )
        self._show_list(self._selected)

    def _on_target(self) -> None:
        self._change(target=self._read(self._target).strip().strip('"'))

    def _on_arguments(self) -> None:
        self._list.set_arguments(self._selected, self._read(self._arguments))

    def _on_keys(self) -> None:
        # Vuoto sarebbe un altro tipo di pulsante: uno spazio si controlla al salvataggio.
        self._change(keys=self._read(self._keys).strip() or " ")

    def _on_browse(self) -> None:
        path = ctypes.create_unicode_buffer(1024)
        request = _OpenFileName(
            size=ctypes.sizeof(_OpenFileName),
            owner=self.window,
            filter="Programmi\0*.exe;*.lnk;*.bat;*.cmd\0Tutti i file\0*.*\0",
            file=ctypes.cast(path, wintypes.LPWSTR),
            file_size=len(path),
            title="Scegli che cosa aprire",
            flags=_OFN_FLAGS,
        )
        if self._comdlg32.GetOpenFileNameW(ctypes.byref(request)):
            self._user32.SetWindowTextW(self._target, path.value)

    def _on_save(self) -> None:
        if error := self._list.first_error():
            index, text = error
            self._show_list(index)
            self._warn(f"{text[0].upper()}{text[1:]}.")
            return
        try:
            self._save(replace(self._config, apps=tuple(self._list.apps)))
        except (OSError, ConfigError) as error:
            self._warn(f"Salvataggio non riuscito.\n\n{error}")
            return
        self._user32.DestroyWindow(self.window)

    def _on_cancel(self) -> None:
        changed = tuple(self._list.apps) != self._config.apps
        question = "Chiudere senza salvare le modifiche?"
        if changed and self._warn(question, _MB_YESNO) != _IDYES:
            return
        self._user32.DestroyWindow(self.window)

    def _warn(self, text: str, buttons: int = 0) -> int:
        return self._user32.MessageBoxW(self.window, text, TITLE, _MB_ICONWARNING | buttons)


def _text(value: str):
    """Testo per un messaggio, che come ultimo argomento accetta un indirizzo."""
    return ctypes.cast(ctypes.c_wchar_p(value), ctypes.c_void_p)


_open = threading.Lock()


def show(load: Callable[[], Config], save: Callable[[Config], None]) -> threading.Thread | None:
    """Apre la finestra in un proprio thread, o porta davanti quella già aperta.

    Solleva ConfigError se la configurazione attuale non si può leggere.
    """
    if not _open.acquire(blocking=False):
        user32 = _load_editor_functions()[0]
        user32.FindWindowW.restype = wintypes.HWND
        window = user32.FindWindowW(Editor.CLASS, None)
        user32.ShowWindow(window, _SW_RESTORE)
        user32.SetForegroundWindow(window)
        return None
    try:
        current = load()
    except BaseException:
        _open.release()
        raise

    def run() -> None:
        try:
            Editor(current, save).run()
        except Exception:
            log.exception("Finestra delle applicazioni")
        finally:
            _open.release()

    thread = threading.Thread(target=run, daemon=True)
    thread.start()
    return thread
