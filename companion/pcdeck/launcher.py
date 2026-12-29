"""Avvio delle applicazioni scelte dall'utente."""

import os
import subprocess

from .config import AppEntry


def launch(app: AppEntry) -> None:
    """Apre l'applicazione come farebbe un doppio clic. Solleva OSError se non riesce."""
    target = os.path.expandvars(app.target)
    os.startfile(target, arguments=subprocess.list2cmdline(app.args))
