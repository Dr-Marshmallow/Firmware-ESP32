"""Installazione per l'utente corrente, senza diritti di amministratore.

Il programma è un solo file: aperto fuori dalla cartella di installazione, per
esempio dall'unità della scheda, propone di installarsi.
"""

import ctypes
import os
import shutil
import subprocess
import sys
import time
import winreg
from html import escape
from pathlib import Path

import comtypes
import comtypes.client

from . import claude_alerts
from .paths import APP_NAME, LOCAL_APP_DATA
from .tray import close_running

INSTALL_DIR = LOCAL_APP_DATA / "Programs" / APP_NAME
EXECUTABLE = INSTALL_DIR / f"{APP_NAME}.exe"
START_MENU = Path(os.environ.get("APPDATA", "")) / "Microsoft/Windows/Start Menu/Programs"
SHORTCUT = START_MENU / f"{APP_NAME}.lnk"

_RUN_KEY = r"Software\Microsoft\Windows\CurrentVersion\Run"
_UNINSTALL_KEY = r"Software\Microsoft\Windows\CurrentVersion\Uninstall\PCDeck"
_MB_YESNO, _MB_ICONERROR, _MB_ICONQUESTION, _MB_ICONINFORMATION = 0x04, 0x10, 0x20, 0x40
_MB_SETFOREGROUND = 0x10000
_IDYES = 6


def _message(text: str, flags: int) -> int:
    return ctypes.windll.user32.MessageBoxW(None, text, APP_NAME, flags | _MB_SETFOREGROUND)


def show_error(text: str) -> None:
    _message(text, _MB_ICONERROR)


def is_installed_copy() -> bool:
    return Path(sys.executable).resolve() == EXECUTABLE.resolve()


# Avvio automatico
#
# Windows apre i programmi della chiave Run uno alla volta, aspettando ogni volta il precedente:
# PC Deck può arrivare minuti dopo l'accesso. Un'attività pianificata non passa da quella coda.

_TASK_XML = """<Task version="1.2" xmlns="http://schemas.microsoft.com/windows/2004/02/mit/task">
  <Triggers><LogonTrigger><UserId>{user}</UserId></LogonTrigger></Triggers>
  <Principals><Principal>
    <UserId>{user}</UserId>
    <LogonType>InteractiveToken</LogonType>
    <RunLevel>LeastPrivilege</RunLevel>
  </Principal></Principals>
  <Settings>
    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>
    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>
    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>
    <Priority>5</Priority>
  </Settings>
  <Actions><Exec><Command>{command}</Command></Exec></Actions>
</Task>"""
_TASK_CREATE_OR_UPDATE, _TASK_LOGON_INTERACTIVE_TOKEN = 6, 3


def _task_scheduler():
    """Servizio delle attività pianificate e sua cartella principale."""
    service = comtypes.client.CreateObject("Schedule.Service", dynamic=True)
    service.Connect()
    return service, service.GetFolder("\\")


def _task_enabled() -> bool:
    try:
        return bool(_task_scheduler()[1].GetTask(APP_NAME).Enabled)
    except (comtypes.COMError, OSError):
        return False  # Non esiste.


def _create_task() -> bool:
    try:
        service, folder = _task_scheduler()
        xml = _TASK_XML.format(
            user=escape(f"{service.ConnectedDomain}\\{service.ConnectedUser}"),
            command=escape(str(EXECUTABLE)),
        )
        folder.RegisterTask(
            APP_NAME, xml, _TASK_CREATE_OR_UPDATE, None, None, _TASK_LOGON_INTERACTIVE_TOKEN
        )
        return True
    except (comtypes.COMError, OSError):
        return False  # Vietato dall'amministratore del PC.


def _delete_task() -> None:
    try:
        _task_scheduler()[1].DeleteTask(APP_NAME, 0)
    except (comtypes.COMError, OSError):
        pass  # Non esiste.


def _run_key_enabled() -> bool:
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, _RUN_KEY) as key:
            winreg.QueryValueEx(key, APP_NAME)
        return True
    except FileNotFoundError:
        return False


def autostart_enabled() -> bool:
    return _task_enabled() or _run_key_enabled()


def set_autostart(enabled: bool) -> None:
    """Usa un'attività pianificata, o la chiave Run se il PC non permette di crearla."""
    task = enabled and _create_task()
    if not enabled:
        _delete_task()
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, _RUN_KEY) as key:
        if enabled and not task:
            winreg.SetValueEx(key, APP_NAME, 0, winreg.REG_SZ, f'"{EXECUTABLE}"')
        elif _run_key_enabled():  # Anche quella lasciata dalle versioni fino alla 0.5.0.
            winreg.DeleteValue(key, APP_NAME)


# Installazione


def ask_and_install() -> None:
    update = EXECUTABLE.exists()
    question = (
        "Vuoi aggiornare PC Deck su questo computer?"
        if update
        else "Vuoi installare PC Deck su questo computer?\n\n"
        "Permette alla scheda di mostrare lo stato del PC, regolare volume e luminosità, "
        "comandare il mouse e avviare le applicazioni che scegli.\n\n"
        "Partirà a ogni accesso a Windows, con un'icona accanto all'orologio. "
        "Si può rimuovere da Impostazioni > App."
    )
    if _message(question, _MB_YESNO | _MB_ICONQUESTION) != _IDYES:
        return
    try:
        install(Path(sys.executable), autostart=autostart_enabled() or not update)
    except OSError as error:
        show_error(f"Installazione non riuscita.\n\n{error}")


def install(source: Path, autostart: bool) -> None:
    if not close_running():
        raise OSError("PC Deck è già aperto e non si chiude. Chiudilo e riprova.")
    INSTALL_DIR.mkdir(parents=True, exist_ok=True)
    temporary = EXECUTABLE.with_suffix(".new")
    shutil.copyfile(source, temporary)
    _replace(temporary, EXECUTABLE)
    set_autostart(autostart)
    _create_shortcut()
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, _UNINSTALL_KEY) as key:
        for name, value in {
            "DisplayName": APP_NAME,
            "DisplayIcon": str(EXECUTABLE),
            "InstallLocation": str(INSTALL_DIR),
            "UninstallString": f'"{EXECUTABLE}" --uninstall',
        }.items():
            winreg.SetValueEx(key, name, 0, winreg.REG_SZ, value)
        for name in ("NoModify", "NoRepair"):
            winreg.SetValueEx(key, name, 0, winreg.REG_DWORD, 1)
    _start("--welcome")


def ask_and_uninstall() -> None:
    question = "Vuoi rimuovere PC Deck da questo computer?"
    if _message(question, _MB_YESNO | _MB_ICONQUESTION) != _IDYES:
        return
    if not close_running():
        show_error("Chiudi PC Deck e riprova.")
        return
    try:
        claude_alerts.disable()
    except (claude_alerts.SettingsError, OSError) as error:
        show_error(f"Il comando per gli avvisi resta nelle impostazioni di Claude Code.\n\n{error}")
    set_autostart(False)
    SHORTCUT.unlink(missing_ok=True)
    try:
        winreg.DeleteKey(winreg.HKEY_CURRENT_USER, _UNINSTALL_KEY)
    except FileNotFoundError:
        pass
    _message(
        "PC Deck è stato rimosso. L'elenco delle applicazioni resta in\n"
        f"{LOCAL_APP_DATA / APP_NAME}",
        _MB_ICONINFORMATION,
    )
    # Un programma non può eliminare il proprio file mentre è aperto: lo fa cmd subito dopo.
    subprocess.Popen(
        f'cmd /d /c "ping -n 4 127.0.0.1 >nul & rmdir /s /q "{INSTALL_DIR}""',
        creationflags=subprocess.CREATE_NO_WINDOW,
        cwd=LOCAL_APP_DATA,
    )


def _replace(source: Path, target: Path) -> None:
    """Il file resta occupato per qualche istante dopo la chiusura del programma."""
    for attempt in range(20):
        try:
            source.replace(target)
            return
        except PermissionError:
            if attempt == 19:
                raise
            time.sleep(0.25)


def _create_shortcut() -> None:
    shell = comtypes.client.CreateObject("WScript.Shell", dynamic=True)
    shortcut = shell.CreateShortcut(str(SHORTCUT))
    shortcut.TargetPath = str(EXECUTABLE)
    shortcut.WorkingDirectory = str(INSTALL_DIR)
    shortcut.Save()


def _start(*arguments: str) -> None:
    # Senza questa variabile PyInstaller riuserebbe i file temporanei di questo processo.
    environment = os.environ | {"PYINSTALLER_RESET_ENVIRONMENT": "1"}
    subprocess.Popen([EXECUTABLE, *arguments], env=environment, cwd=INSTALL_DIR, close_fds=True)
