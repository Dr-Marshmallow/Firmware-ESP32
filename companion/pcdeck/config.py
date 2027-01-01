"""Lettura di config.toml."""

import hashlib
import shutil
import tomllib
from dataclasses import dataclass
from pathlib import Path

from .paths import CONFIG_PATH, EXAMPLE_PATH

MAX_APPS = 12
MAX_NAME_LENGTH = 24

# Impronte dei config.example.toml distribuiti in passato: chi non li ha mai modificati
# riceve le applicazioni aggiunte dopo.
OLD_EXAMPLES = {"64b4afa0cc828f20aba3dda758f813dfeaed7a2867d84ca49bb0fe3a2e5927cc"}


class ConfigError(Exception):
    """Configurazione non valida, con un messaggio adatto all'utente."""


@dataclass(frozen=True)
class AppEntry:
    name: str
    target: str
    args: tuple[str, ...] = ()


@dataclass(frozen=True)
class Config:
    port: str = ""
    apps: tuple[AppEntry, ...] = ()


def parse(text: str) -> Config:
    try:
        data = tomllib.loads(text)
    except tomllib.TOMLDecodeError as error:
        raise ConfigError(f"sintassi non valida: {error}") from error

    port = data.get("port", "")
    if not isinstance(port, str):
        raise ConfigError("'port' deve essere un testo, es. \"COM5\"")

    entries = data.get("apps", [])
    if not isinstance(entries, list) or not all(isinstance(e, dict) for e in entries):
        raise ConfigError("ogni applicazione va scritta sotto [[apps]]")
    if len(entries) > MAX_APPS:
        raise ConfigError(f"le applicazioni sono {len(entries)}, il massimo è {MAX_APPS}")

    apps = []
    for number, entry in enumerate(entries, start=1):
        name, target, args = entry.get("name"), entry.get("target"), entry.get("args", [])
        if not isinstance(name, str) or not name.strip():
            raise ConfigError(f"applicazione {number}: manca 'name'")
        if len(name) > MAX_NAME_LENGTH:
            raise ConfigError(f"'{name}': il nome supera {MAX_NAME_LENGTH} caratteri")
        if not isinstance(target, str) or not target.strip():
            raise ConfigError(f"'{name}': manca 'target'")
        if not isinstance(args, list) or not all(isinstance(a, str) for a in args):
            raise ConfigError(f"'{name}': 'args' deve essere un elenco di testi")
        apps.append(AppEntry(name, target, tuple(args)))
    return Config(port, tuple(apps))


def _is_old_example(path: Path) -> bool:
    try:
        text = path.read_text(encoding="utf-8")  # Uniforma i fine riga.
    except (OSError, UnicodeDecodeError):
        return False
    return hashlib.sha256(text.encode()).hexdigest() in OLD_EXAMPLES


class ConfigFile:
    """Tiene aggiornata la configurazione rileggendo il file quando cambia."""

    def __init__(self, path: Path = CONFIG_PATH, example: Path = EXAMPLE_PATH):
        self._path = path
        if not path.exists() or _is_old_example(path):
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(example, path)
        self._version = None  # Data e dimensione: due salvataggi ravvicinati hanno la stessa data.
        self.config = Config()

    def reload_if_changed(self) -> bool:
        """Restituisce True se è stata caricata una nuova configurazione.

        Se il file non è valido solleva ConfigError una volta sola e conserva
        la configurazione precedente.
        """
        try:
            stat = self._path.stat()
            version = (stat.st_mtime_ns, stat.st_size)
            if version == self._version:
                return False
            text = self._path.read_text(encoding="utf-8-sig")
        except OSError:
            return False  # Alcuni editor sostituiscono il file: si riprova al giro dopo.
        self._version = version
        self.config = parse(text)
        return True
