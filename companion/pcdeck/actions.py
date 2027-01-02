"""Azioni pronte, da assegnare ai pulsanti della scheda App.

Ogni azione restituisce un testo breve da mostrare sul display, o nulla. Solleva OSError se non
riesce.
"""

import ctypes

import comtypes

from . import keyboard


def _lock() -> None:
    # Win+L non si può simulare: Windows ha una funzione apposita.
    if not ctypes.windll.user32.LockWorkStation():
        raise OSError("Windows non permette di bloccare il PC")


def _screenshot() -> None:
    keyboard.press("win+maiusc+s")


def _desktop() -> None:
    keyboard.press("win+d")


def _mute_microphone() -> str:
    """Spegne o riaccende i microfoni predefiniti, quello per le chiamate e quello generale."""
    from pycaw.constants import EDataFlow, ERole
    from pycaw.pycaw import AudioUtilities, IAudioEndpointVolume

    endpoints = []
    for role in (ERole.eCommunications, ERole.eConsole):
        try:
            device = AudioUtilities.GetDeviceEnumerator().GetDefaultAudioEndpoint(
                EDataFlow.eCapture.value, role.value
            )
            interface = device.Activate(IAudioEndpointVolume._iid_, comtypes.CLSCTX_ALL, None)
            endpoints.append(interface.QueryInterface(IAudioEndpointVolume))
        except comtypes.COMError:
            continue
    if not endpoints:
        raise OSError("nessun microfono")
    mute = not endpoints[0].GetMute()
    for endpoint in endpoints:
        endpoint.SetMute(mute, None)
    return "Microfono disattivato" if mute else "Microfono attivo"


# Nome in config.toml: testo per l'utente e funzione.
ACTIONS = {
    "lock": ("Blocca il PC", _lock),
    "screenshot": ("Cattura schermo", _screenshot),
    "mute_microphone": ("Muto del microfono", _mute_microphone),
    "desktop": ("Mostra il desktop", _desktop),
}


def run(name: str) -> str | None:
    return ACTIONS[name][1]()
