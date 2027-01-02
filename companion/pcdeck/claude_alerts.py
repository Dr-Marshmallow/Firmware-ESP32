"""Avvisi di Claude Code sulla scheda.

Claude Code può eseguire un comando a ogni notifica. Attivando gli avvisi, quel comando si aggiunge
alle impostazioni dell'utente; disattivandoli si toglie, e il resto non cambia. Il comando è questo
stesso programma, che passa l'evento a quello già aperto e termina: vedi notify().
"""

import ctypes
import json
import logging
import os
import sys
from ctypes import wintypes
from pathlib import Path

from .paths import DATA_DIR, FROZEN, ROOT
from .text import readable
from .tray import send_to_running

log = logging.getLogger("pcdeck")

FLAG = "--claude-alert"  # Riconosce il comando aggiunto da PC Deck.
FOLDER_LIMIT = 40
_UNDO_PATH = DATA_DIR / "claude-settings.json"
# Evento di Claude Code e avviso sulla scheda.
_NOTIFICATIONS = {
    "idle_prompt": "question",
    "agent_completed": "done",
}
KINDS = frozenset(("permission", "question", "done"))


class SettingsError(Exception):
    """Impostazioni di Claude Code non modificabili, con un messaggio adatto all'utente."""


def settings_path() -> Path:
    folder = os.environ.get("CLAUDE_CONFIG_DIR")
    return (Path(folder) if folder else Path.home() / ".claude") / "settings.json"


# Impostazioni di Claude Code


def _command() -> dict:
    if FROZEN:
        command, args = sys.executable, [FLAG]
    else:
        command = str(Path(sys.executable).with_name("pythonw.exe"))
        args = [str(ROOT / "pcdeck_app.py"), FLAG]
    return {"type": "command", "command": command, "args": args, "timeout": 30, "async": True}


def _is_ours(hook) -> bool:
    return isinstance(hook, dict) and FLAG in (hook.get("args") or ())


def _read(path: Path) -> str | None:
    """Testo del file con i fine riga originali, o None se non esiste."""
    try:
        return path.read_bytes().decode("utf-8")
    except FileNotFoundError:
        return None
    except (OSError, UnicodeDecodeError) as error:
        raise SettingsError(f"Non riesco a leggere {path}") from error


def _write(path: Path, text: str) -> None:
    """Sostituisce il file in un colpo solo: Claude Code non lo vede mai a metà."""
    path = path.resolve()  # Può essere un collegamento.
    temporary = path.with_name(path.name + ".pcdeck")
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        temporary.write_bytes(text.encode("utf-8"))
        temporary.replace(path)
    except OSError as error:
        raise SettingsError(f"Non riesco a scrivere {path}") from error


def _parse(text: str | None, path: Path) -> dict:
    """Impostazioni, controllando che la parte da modificare abbia la forma prevista."""
    try:
        settings = json.loads((text or "").removeprefix("\ufeff").strip() or "{}")
        hooks = settings.get("hooks", {})
        groups = [group for event in hooks.values() for group in event]
        if all(isinstance(group.get("hooks", []), list) for group in groups):
            return settings
    except (ValueError, AttributeError, TypeError):
        pass
    raise SettingsError(f"Il file {path} contiene errori: correggilo e riprova")


def _without_ours(settings: dict) -> bool:
    """Toglie i comandi di PC Deck, e ciò che resta vuoto. Vero se ce n'erano."""
    found = False
    hooks = settings.get("hooks", {})
    for event, groups in list(hooks.items()):
        before = len(groups)
        for group in list(groups):
            others = [hook for hook in group.get("hooks", []) if not _is_ours(hook)]
            if len(others) == len(group.get("hooks", [])):
                continue
            found = True
            group["hooks"] = others
            if not others:
                groups.remove(group)
        if before and not groups:
            del hooks[event]
    if found and not hooks:
        del settings["hooks"]
    return found


def _dump(settings: dict, like: str | None) -> str:
    newline = "\r\n" if like and "\r\n" in like else "\n"
    text = json.dumps(settings, ensure_ascii=False, indent=2) + "\n"
    return text.replace("\n", newline)


def enabled() -> bool:
    path = settings_path()
    try:
        return _without_ours(_parse(_read(path), path))
    except SettingsError:
        return False


def _add_ours(settings: dict) -> None:
    hooks = settings.setdefault("hooks", {})
    notification = {"matcher": "|".join(_NOTIFICATIONS), "hooks": [_command()]}
    hooks.setdefault("Notification", []).append(notification)
    # La notifica dei permessi arriva solo dopo 6 secondi: questo evento è immediato.
    hooks.setdefault("PermissionRequest", []).append({"hooks": [_command()]})
    # Le notifiche segnalano la fine dei soli agenti in secondo piano: questo evento, di tutte.
    hooks.setdefault("Stop", []).append({"hooks": [_command()]})


def enable() -> None:
    path = settings_path()
    original = _read(path)
    settings = _parse(original, path)
    if _without_ours(settings):  # Di una versione precedente.
        original = _dump(settings, original)
    _add_ours(settings)
    written = _dump(settings, original)
    _write(_UNDO_PATH, json.dumps({"original": original, "written": written}))
    _write(path, written)


def update() -> None:
    """Se gli avvisi sono attivi, adegua i comandi aggiunti da una versione precedente."""
    path = settings_path()
    current = _parse(_read(path), path)
    wanted = _parse(_read(path), path)
    if _without_ours(wanted):
        _add_ours(wanted)
        if current != wanted:
            disable()
            enable()


def disable() -> None:
    """Toglie il comando. Se nel frattempo nessuno ha cambiato il file, torna identico a prima."""
    path = settings_path()
    current = _read(path)
    try:
        undo = json.loads(_read(_UNDO_PATH) or "{}")
    except (SettingsError, ValueError):
        undo = {}
    if current is not None:
        if current == undo.get("written"):
            if undo["original"] is None:
                path.unlink()
            else:
                _write(path, undo["original"])
        else:
            settings = _parse(current, path)
            if _without_ours(settings):
                _write(path, _dump(settings, current))
    _UNDO_PATH.unlink(missing_ok=True)


# Eventi


def alert(event: dict) -> dict | None:
    """Messaggio per la scheda. Contiene solo il motivo e il nome della cartella di lavoro."""
    name = event.get("hook_event_name")
    if name == "Notification":
        kind = _NOTIFICATIONS.get(event.get("notification_type"))
    elif name == "PermissionRequest":
        kind = "question" if event.get("tool_name") == "AskUserQuestion" else "permission"
    elif name == "Stop" and not event.get("stop_hook_active") and not event.get("background_tasks"):
        kind = "done"
    else:
        kind = None
    if kind is None:
        return None
    return message(kind, Path(str(event.get("cwd") or "")).name)


def message(kind: str, folder: str) -> dict:
    return {"t": "alert", "v": kind, "folder": readable(folder, FOLDER_LIMIT)}


def notify() -> None:
    """Eseguito da Claude Code: legge l'evento e lo passa al programma aperto, se c'è."""
    if os.environ.get("PCDECK"):  # È PC Deck che legge i limiti.
        return
    try:
        event = json.loads(_standard_input())
    except (OSError, ValueError):
        return
    if isinstance(event, dict) and (found := alert(event)):
        send_to_running(json.dumps(found).encode())


def received(data: bytes) -> dict | None:
    """Controlla un avviso arrivato al programma aperto: qualunque altro può mandarne."""
    try:
        found = json.loads(data)
        if found["t"] == "alert" and found["v"] in KINDS:
            return message(found["v"], str(found["folder"]))
    except (ValueError, KeyError, TypeError):
        pass
    return None


def _standard_input() -> bytes:
    """Un programma senza console non ha sys.stdin, ma Windows gli passa comunque il flusso."""
    if sys.stdin is not None:
        return sys.stdin.buffer.read()
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.GetStdHandle.restype = wintypes.HANDLE
    kernel32.ReadFile.argtypes = (
        wintypes.HANDLE,
        ctypes.c_void_p,
        wintypes.DWORD,
        ctypes.POINTER(wintypes.DWORD),
        ctypes.c_void_p,
    )
    handle = kernel32.GetStdHandle(wintypes.DWORD(-10))
    data, block, count = b"", ctypes.create_string_buffer(65536), wintypes.DWORD()
    while kernel32.ReadFile(handle, block, len(block), ctypes.byref(count), None) and count.value:
        data += block.raw[: count.value]
    return data
