"""Combinazioni di tasti, scritte come "ctrl+maiusc+s"."""

import ctypes
from ctypes import wintypes

MODIFIERS = {"ctrl": 0x11, "alt": 0x12, "maiusc": 0x10, "win": 0x5B}
_ALIASES = {
    "control": "ctrl",
    "shift": "maiusc",
    "windows": "win",
    "enter": "invio",
    "return": "invio",
    "escape": "esc",
    "space": "spazio",
    "del": "canc",
    "delete": "canc",
    "insert": "ins",
    "home": "inizio",
    "end": "fine",
    "pageup": "pagsu",
    "pagedown": "paggiu",
    "up": "su",
    "down": "giu",
    "left": "sinistra",
    "right": "destra",
    "printscreen": "stamp",
    "plus": "più",
    "minus": "meno",
}
_KEYS = {
    "backspace": 0x08,
    "tab": 0x09,
    "invio": 0x0D,
    "esc": 0x1B,
    "spazio": 0x20,
    "pagsu": 0x21,
    "paggiu": 0x22,
    "fine": 0x23,
    "inizio": 0x24,
    "sinistra": 0x25,
    "su": 0x26,
    "destra": 0x27,
    "giu": 0x28,
    "stamp": 0x2C,
    "ins": 0x2D,
    "canc": 0x2E,
    "più": 0xBB,
    "meno": 0xBD,
    "virgola": 0xBC,
    "punto": 0xBE,
}
_KEYS |= {chr(code).lower(): code for code in (*range(0x30, 0x3A), *range(0x41, 0x5B))}
_KEYS |= {f"f{number}": 0x6F + number for number in range(1, 25)}
# Tasti che sulla tastiera estesa hanno un codice proprio.
_EXTENDED = {0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2C, 0x2D, 0x2E, 0x5B}

_INPUT_KEYBOARD = 1
_KEYEVENTF_EXTENDEDKEY, _KEYEVENTF_KEYUP = 1, 2


class KeysError(ValueError):
    """Combinazione non valida, con un messaggio adatto all'utente."""


class _KeyboardInput(ctypes.Structure):
    _fields_ = [
        ("key", wintypes.WORD),
        ("scan", wintypes.WORD),
        ("flags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("extra", ctypes.c_size_t),
    ]


class _InputData(ctypes.Union):
    # La struttura per il mouse, la più grande, ne stabilisce la dimensione.
    _fields_ = [("keyboard", _KeyboardInput), ("size", ctypes.c_byte * 32)]


class _Input(ctypes.Structure):
    _fields_ = [("kind", wintypes.DWORD), ("data", _InputData)]


def parse(text: str) -> list[int]:
    """Codici dei tasti, nell'ordine in cui premerli."""
    names = [name.strip().lower() for name in text.split("+")]
    names = [_ALIASES.get(name, name) for name in names]
    if "" in names:
        raise KeysError("scrivi i tasti separati da +, per esempio ctrl+maiusc+s")
    modifiers = [name for name in MODIFIERS if name in names]
    keys = [name for name in names if name not in MODIFIERS]
    for name in keys:
        if name not in _KEYS:
            raise KeysError(f"il tasto '{name}' non esiste")
    if len(keys) > 1 or len(names) != len(modifiers) + len(keys):
        raise KeysError("dopo ctrl, alt, maiusc e win serve un solo tasto")
    if not keys and modifiers != ["win"]:
        raise KeysError("manca il tasto da premere")
    if keys == ["l"] and modifiers == ["win"]:
        raise KeysError("Windows non permette win+l: usa l'azione Blocca il PC")
    if keys == ["canc"] and {"ctrl", "alt"} <= set(modifiers):
        raise KeysError("Windows non permette ctrl+alt+canc")
    return [MODIFIERS[name] for name in modifiers] + [_KEYS[name] for name in keys]


def press(text: str) -> None:
    """Preme la combinazione e la rilascia. Solleva OSError se Windows la rifiuta."""
    keys = parse(text)
    events = [(key, 0) for key in keys] + [(key, _KEYEVENTF_KEYUP) for key in reversed(keys)]
    if _send(events) != len(events):
        _send(events[len(keys) :])  # Nessun tasto deve restare premuto.
        raise OSError("Windows ha rifiutato la combinazione")


def _send(events: list[tuple[int, int]]) -> int:
    inputs = (_Input * len(events))()
    for item, (key, flags) in zip(inputs, events, strict=True):
        item.kind = _INPUT_KEYBOARD
        extended = _KEYEVENTF_EXTENDEDKEY if key in _EXTENDED else 0
        # Alcuni programmi leggono il codice fisico del tasto.
        scan = ctypes.windll.user32.MapVirtualKeyW(key, 0)
        item.data.keyboard = _KeyboardInput(key, scan, flags | extended, 0, 0)
    return ctypes.windll.user32.SendInput(len(inputs), inputs, ctypes.sizeof(_Input))
