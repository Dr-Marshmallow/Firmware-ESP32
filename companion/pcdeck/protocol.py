"""Messaggi scambiati con la scheda: vedi docs/protocollo-pc-deck.md."""

import json

VERSION = 1
MAX_LINE = 1023
_SLIDERS = ("volume", "brightness")


def encode(message: dict) -> bytes:
    return json.dumps(message, ensure_ascii=False, separators=(",", ":")).encode() + b"\n"


def decode(line: bytes) -> dict | None:
    """Interpreta una riga. Restituisce None per i log del firmware e le righe corrotte."""
    if not line.startswith(b"{"):
        return None
    try:
        message = json.loads(line)
    except ValueError:
        return None
    return message if isinstance(message, dict) and isinstance(message.get("t"), str) else None


def percent(message: dict) -> int | None:
    """Valore percentuale del messaggio, o None se non è un numero intero."""
    value = message.get("v")
    if isinstance(value, bool) or not isinstance(value, int):
        return None
    return max(0, min(100, value))


def integer(message: dict, key: str, limit: int) -> int | None:
    """Numero intero del messaggio, tra -limit e limit, o None se non è valido."""
    value = message.get(key)
    if isinstance(value, bool) or not isinstance(value, int):
        return None
    return max(-limit, min(limit, value))


def latest(lines: list[bytes]) -> list[dict]:
    """Decodifica le righe, tenendo solo l'ultimo valore di ogni cursore.

    Muovendo un cursore arrivano molti valori: applicare solo l'ultimo evita ritardi.
    """
    messages = [message for line in lines if (message := decode(line)) is not None]
    last = {m["t"]: i for i, m in enumerate(messages) if m["t"] in _SLIDERS}
    return [m for i, m in enumerate(messages) if last.get(m["t"], i) == i]
