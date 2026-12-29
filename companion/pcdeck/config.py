"""Lettura di config.toml."""

import shutil
import tomllib
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONFIG_PATH = ROOT / "config.toml"
EXAMPLE_PATH = ROOT / "config.example.toml"

MAX_APPS = 12
MAX_NAME_LENGTH = 20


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


class ConfigFile:
    """Tiene aggiornata la configurazione rileggendo il file quando cambia."""

    def __init__(self, path: Path = CONFIG_PATH, example: Path = EXAMPLE_PATH):
        self._path = path
        if not path.exists():
            shutil.copyfile(example, path)
        self._mtime = None
        self.config = Config()

    def reload_if_changed(self) -> bool:
        """Restituisce True se è stata caricata una nuova configurazione.

        Se il file non è valido solleva ConfigError una volta sola e conserva
        la configurazione precedente.
        """
        try:
            mtime = self._path.stat().st_mtime_ns
            if mtime == self._mtime:
                return False
            text = self._path.read_text(encoding="utf-8-sig")
        except OSError:
            return False  # Alcuni editor sostituiscono il file: si riprova al giro dopo.
        self._mtime = mtime
        self.config = parse(text)
        return True
