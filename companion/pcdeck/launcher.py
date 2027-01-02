"""Avvio delle applicazioni scelte dall'utente."""

import os
import subprocess

from .config import AppEntry
from .foreground import Foreground


def launch(app: AppEntry) -> None:
    """Apre l'applicazione in primo piano, come un doppio clic. Solleva OSError se non riesce."""
    target = os.path.expandvars(app.target)
    foreground = Foreground()
    os.startfile(target, arguments=subprocess.list2cmdline(app.args))
    foreground.raise_new_window()
