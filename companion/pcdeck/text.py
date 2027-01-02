"""Testi per il display, che ha solo i caratteri delle lingue dell'Europa occidentale."""

import unicodedata

_REPLACEMENTS = str.maketrans(
    {"’": "'", "‘": "'", "“": '"', "”": '"', "–": "-", "—": "-", "…": "...", "•": "-", "œ": "oe"}
)


def _fits(character: str) -> bool:
    return " " <= character <= "~" or "\xa0" < character <= "\xff" and character != "\xad"


def readable(text: str, limit: int) -> str:
    """Testo che la scheda sa scrivere, al massimo di `limit` caratteri.

    I simboli che non ha si tolgono; con lettere di un altro alfabeto il risultato è vuoto.
    """
    result = []
    for character in unicodedata.normalize("NFC", text).translate(_REPLACEMENTS):
        if _fits(character):
            result.append(character)
        elif base := "".join(filter(_fits, unicodedata.normalize("NFKD", character))):
            result.append(base)  # Per esempio "ő" diventa "o".
        elif character.isalnum():
            return ""
        else:
            result.append(" ")
    line = " ".join("".join(result).split())
    return line if len(line) <= limit else line[: limit - 3].rstrip() + "..."
