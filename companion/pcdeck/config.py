"""Lettura di config.toml."""

import hashlib
import json
import shutil
import tomllib
from dataclasses import dataclass
from pathlib import Path

from . import actions, keyboard
from .paths import CONFIG_PATH, EXAMPLE_PATH

MAX_APPS = 12
MAX_NAME_LENGTH = 24
BACKUP_NAME = "config-precedente.toml"

# Impronte dei config.example.toml distribuiti in passato: chi non li ha mai modificati
# riceve le applicazioni aggiunte dopo.
OLD_EXAMPLES = {
    "64b4afa0cc828f20aba3dda758f813dfeaed7a2867d84ca49bb0fe3a2e5927cc",
    "b5111a730558a707fae04de13cf40aa33eda8e8b1cc0db657b3376f998e76528",
}


class ConfigError(Exception):
    """Configurazione non valida, con un messaggio adatto all'utente."""


@dataclass(frozen=True)
class AppEntry:
    """Pulsante della scheda App: ha uno solo tra `target`, `keys` e `action`."""

    name: str
    target: str = ""
    args: tuple[str, ...] = ()
    keys: str = ""
    action: str = ""

    @property
    def kind(self) -> str:
        """Lettera con cui la scheda ne sceglie il simbolo."""
        return "k" if self.keys else "a" if self.action else "p"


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
        name, args = entry.get("name"), entry.get("args", [])
        if not isinstance(name, str) or not name.strip():
            raise ConfigError(f"applicazione {number}: manca 'name'")
        uses = {key: entry[key] for key in ("target", "keys", "action") if key in entry}
        if not all(isinstance(value, str) for value in uses.values()):
            raise ConfigError(f"'{name}': {' e '.join(uses)} deve essere un testo")
        if len(uses) > 1:
            raise ConfigError(f"'{name}': scegli uno solo tra 'target', 'keys' e 'action'")
        if not isinstance(args, list) or not all(isinstance(a, str) for a in args):
            raise ConfigError(f"'{name}': 'args' deve essere un elenco di testi")
        app = AppEntry(name, args=tuple(args), **uses)
        check(app)
        apps.append(app)
    return Config(port, tuple(apps))


def check(app: AppEntry) -> None:
    """Solleva ConfigError se il pulsante non è completo."""
    if not app.name.strip():
        raise ConfigError("manca il nome di un pulsante")
    if len(app.name) > MAX_NAME_LENGTH:
        raise ConfigError(f"'{app.name}': il nome supera {MAX_NAME_LENGTH} caratteri")
    if app.keys:
        try:
            keyboard.parse(app.keys)
        except keyboard.KeysError as error:
            raise ConfigError(f"'{app.name}': {error}") from error
    elif app.action:
        if app.action not in actions.ACTIONS:
            raise ConfigError(f"'{app.name}': l'azione '{app.action}' non esiste")
    elif not app.target.strip():
        raise ConfigError(f"'{app.name}': manca che cosa aprire ('target', 'keys' o 'action')")


_HEADER = """\
# Configurazione di PC Deck, scritta dalla finestra "Scegli le applicazioni".
# Si può modificare anche a mano: le modifiche valgono subito, senza riavviare.
"""


def dump(config: Config) -> str:
    """Testo di config.toml. I testi di JSON sono validi anche in TOML."""

    def quote(text: str) -> str:
        return json.dumps(text, ensure_ascii=False).replace("\x7f", "\\u007f")

    blocks = [_HEADER, f"port = {quote(config.port)}\n"]
    for app in config.apps:
        lines = ["[[apps]]", f"name = {quote(app.name)}"]
        for key in ("target", "keys", "action"):
            if value := getattr(app, key):
                lines.append(f"{key} = {quote(value)}")
        if app.target and app.args:
            lines.append(f"args = [{', '.join(map(quote, app.args))}]")
        blocks.append("\n".join(lines) + "\n")
    return "\n".join(blocks)


def load(path: Path = CONFIG_PATH) -> Config:
    """Legge il file adesso. Solleva ConfigError se non è valido."""
    try:
        return parse(path.read_text(encoding="utf-8-sig"))
    except (OSError, UnicodeDecodeError) as error:
        raise ConfigError(f"non si legge {path}") from error


def save(config: Config, path: Path = CONFIG_PATH) -> None:
    """Scrive il file. Di uno modificato a mano, che può avere commenti, conserva una copia."""
    text = dump(config)
    parse(text)
    try:
        written_here = path.read_text(encoding="utf-8-sig").startswith(_HEADER)
    except (OSError, UnicodeDecodeError):
        written_here = False
    if path.exists() and not written_here:
        shutil.copyfile(path, path.with_name(BACKUP_NAME))
    temporary = path.with_suffix(".new")
    temporary.write_text(text, encoding="utf-8")
    temporary.replace(path)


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
