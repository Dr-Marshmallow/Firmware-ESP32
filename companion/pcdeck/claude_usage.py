"""Limiti del piano Claude, letti con il comando /usage di Claude Code.

Il comando non consuma token e usa l'accesso già fatto in Claude Code: qui non
si leggono né si conservano credenziali.
"""

import json
import os
import re
import shutil
import subprocess
import threading
from dataclasses import dataclass
from datetime import datetime, timedelta
from pathlib import Path

REFRESH_SECONDS = 300
_TIMEOUT_SECONDS = 60

_WINDOWS = {"session": "Current session", "week": "Current week (all models)"}
_MONTHS = "jan feb mar apr may jun jul aug sep oct nov dec".split()
_DAYS = "lun mar mer gio ven sab dom".split()
_RESET = re.compile(
    r"resets (?:(?P<month>[A-Z][a-z]{2}) (?P<day>\d{1,2})(?:, (?P<year>\d{4}))?(?:,| at) )?"
    r"(?P<hour>\d{1,2})(?::(?P<minute>\d{2}))?(?P<half>[ap]m)(?: \(|$)"
)


@dataclass(frozen=True)
class Window:
    percent: int
    resets_at: datetime | None


class UsageError(Exception):
    """Lettura non riuscita, con un messaggio breve adatto al display."""


def parse_reset(text: str, now: datetime) -> datetime | None:
    """Interpreta il reset mostrato da /usage, che è già nell'ora locale.

    Esempi: "resets 7:50pm (Europe/Rome)", "resets Jan 3, 2027, 10am (Europe/Rome)".
    """
    match = _RESET.search(text)
    if not match:
        return None
    hour = int(match["hour"]) % 12 + (12 if match["half"] == "pm" else 0)
    try:
        moment = now.replace(hour=hour, minute=int(match["minute"] or 0), second=0, microsecond=0)
        if not match["month"]:
            return moment if moment > now else moment + timedelta(days=1)
        return moment.replace(
            year=int(match["year"] or now.year),
            month=_MONTHS.index(match["month"].lower()) + 1,
            day=int(match["day"]),
        )
    except ValueError:
        return None


def parse_usage(text: str, now: datetime) -> dict[str, Window]:
    windows = {}
    for key, title in _WINDOWS.items():
        match = re.search(rf"^\W*{re.escape(title)}: (\d+)% used(.*)$", text, re.MULTILINE)
        if match:
            windows[key] = Window(min(int(match[1]), 100), parse_reset(match[2], now))
    if not windows:
        raise UsageError("Dati di Claude non disponibili")
    return windows


def describe_reset(resets_at: datetime | None, now: datetime) -> str:
    """Testo per il display, es. "19:50, tra 4h 31m" o "dom 10:00, tra 4g 18h"."""
    if resets_at is None:
        return ""
    minutes = max(0, int((resets_at - now).total_seconds() // 60))
    hours, minutes = divmod(minutes, 60)
    days, day_hours = divmod(hours, 24)
    left = f"{days}g {day_hours}h" if days else f"{hours}h {minutes}m" if hours else f"{minutes}m"
    day = "" if resets_at.date() == now.date() else f"{_DAYS[resets_at.weekday()]} "
    return f"{day}{resets_at:%H:%M}, tra {left}"


def query() -> str:
    """Esegue /usage e ne restituisce il testo."""
    executable = shutil.which("claude")
    if executable is None:
        raise UsageError("Claude Code non trovato")
    try:
        result = subprocess.run(
            [executable, "-p", "/usage", "--output-format", "json"],
            stdin=subprocess.DEVNULL,
            capture_output=True,
            timeout=_TIMEOUT_SECONDS,
            creationflags=subprocess.CREATE_NO_WINDOW,
            cwd=Path.home(),
            env=os.environ | {"PCDECK": "1"},  # Non è una sessione da segnalare sulla scheda.
        )
        reply = json.loads(result.stdout)
    except (OSError, subprocess.TimeoutExpired, ValueError) as error:
        raise UsageError("Claude Code non risponde") from error
    text = str(reply.get("result", ""))
    if reply.get("is_error"):
        expired = "auth" in text.lower() or "login" in text.lower()
        raise UsageError("Accesso a Claude scaduto" if expired else "Errore di Claude Code")
    return text


class UsageMonitor:
    """Aggiorna i limiti in un thread separato: la lettura dura alcuni secondi."""

    def __init__(self, read=query):
        self._read = read
        self._lock = threading.Lock()
        self._windows: dict[str, Window] = {}
        self._error = "Lettura in corso"
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()

    def refresh(self) -> None:
        """Rilegge i limiti. Se non riesce conserva gli ultimi valori e segnala l'errore."""
        try:
            windows = parse_usage(self._read(), datetime.now())
        except UsageError as failure:
            with self._lock:
                self._error = str(failure)
        else:
            with self._lock:
                self._windows, self._error = windows, ""

    def message(self, now: datetime) -> dict:
        """Messaggio "claude" per la scheda."""
        with self._lock:
            windows, error = self._windows, self._error
        message: dict = {"t": "claude", "error": error}
        for key, window in windows.items():
            expired = window.resets_at is not None and window.resets_at <= now
            message[key] = {
                "pct": 0 if expired else window.percent,
                "reset": "" if expired else describe_reset(window.resets_at, now),
            }
        return message

    def _run(self) -> None:
        while not self._stop.is_set():
            self.refresh()
            self._stop.wait(REFRESH_SECONDS)
