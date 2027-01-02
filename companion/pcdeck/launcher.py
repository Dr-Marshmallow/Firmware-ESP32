"""Avvio delle applicazioni scelte dall'utente."""

import os
import subprocess

from . import actions, keyboard
from .config import AppEntry
from .foreground import Foreground


def launch(app: AppEntry) -> str | None:
    """Fa ciò che è assegnato al pulsante. Solleva OSError se non riesce.

    I programmi si aprono in primo piano, come con un doppio clic. Il testo restituito va mostrato
    sul display.
    """
    if app.keys:
        keyboard.press(app.keys)
        return None
    if app.action:
        return actions.run(app.action)
    target = os.path.expandvars(app.target)
    foreground = Foreground()
    os.startfile(target, arguments=subprocess.list2cmdline(app.args))
    foreground.raise_new_window()
    return None
