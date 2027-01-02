"""Punto d'ingresso: installazione, oppure icona e collegamento con la scheda."""

import argparse
import ctypes
import logging
import logging.handlers
import os
import sys
import threading

import comtypes

from . import claude_alerts, config, editor, installer
from .config import ConfigError, ConfigFile
from .paths import APP_NAME, CONFIG_PATH, DATA_DIR, FROZEN, LOG_PATH
from .service import Control, Service
from .tray import MenuItem, Tray

_ERROR_ALREADY_EXISTS = 183

log = logging.getLogger("pcdeck")


class Program:
    """Icona nel thread principale, collegamento con la scheda in un altro."""

    def __init__(self):
        self._control = Control(on_change=lambda: self.tray.refresh())
        self.tray = Tray(
            lambda: self._control.status,
            lambda: self._control.port is not None,
            self._menu,
            self._on_data,
        )
        self._thread = threading.Thread(target=self._serve, daemon=True)

    def run(self) -> None:
        self._thread.start()
        self.tray.run()
        self._control.stop()
        self._thread.join(timeout=5)

    def _serve(self) -> None:
        comtypes.CoInitialize()  # Volume e luminosità usano COM da questo thread.
        try:
            Service.for_this_pc(ConfigFile(), self._control).run()
        except Exception:
            log.exception("Errore imprevisto")
            self.tray.close()

    def _menu(self) -> list[MenuItem]:
        control = self._control
        status = control.status
        items = [
            MenuItem(status[0].upper() + status[1:]),
            MenuItem(),
            MenuItem("Riattiva", control.resume)
            if control.paused
            else MenuItem("Disattiva", control.pause),
            MenuItem("Scegli le applicazioni...", choose_apps),
            MenuItem("Avvisi di Claude", self._toggle_alerts, claude_alerts.enabled()),
        ]
        if FROZEN:
            enabled = installer.autostart_enabled()
            items.append(
                MenuItem("Avvia con Windows", lambda: installer.set_autostart(not enabled), enabled)
            )
        return [*items, MenuItem(), MenuItem("Chiudi", self.tray.close)]

    def _toggle_alerts(self) -> None:
        try:
            if claude_alerts.enabled():
                claude_alerts.disable()
                return
            claude_alerts.enable()
        except claude_alerts.SettingsError as error:
            installer.show_error(str(error))
            return
        self.tray.announce(
            "Avvisi di Claude attivi. Ho aggiunto un comando alle impostazioni di Claude Code: "
            "disattivandoli lo tolgo."
        )

    def _on_data(self, data: bytes) -> None:
        if message := claude_alerts.received(data):
            log.info("Avviso di Claude: %s", message["v"])
            self._control.alert(message)


def choose_apps() -> None:
    try:
        editor.show(config.load, config.save)
    except ConfigError as error:
        installer.show_error(f"Il file config.toml contiene un errore: {error}.\n\nOra si apre.")
        os.startfile("notepad.exe", arguments=f'"{CONFIG_PATH}"')


def start_logging(verbose: bool) -> None:
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    handlers: list[logging.Handler] = [
        logging.handlers.RotatingFileHandler(
            LOG_PATH, maxBytes=200_000, backupCount=1, encoding="utf-8"
        )
    ]
    if sys.stderr is not None:  # Senza console non esiste.
        handlers.append(logging.StreamHandler())
    logging.basicConfig(
        level=logging.DEBUG if verbose else logging.INFO,
        format="%(asctime)s %(levelname)s %(message)s",
        handlers=handlers,
    )
    logging.getLogger("comtypes").setLevel(logging.WARNING)


def main() -> None:
    parser = argparse.ArgumentParser(prog="pcdeck", description="Collega il PC a PC Deck.")
    parser.add_argument("--verbose", action="store_true", help="registra più dettagli")
    parser.add_argument("--welcome", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument(
        claude_alerts.FLAG, dest="alert", action="store_true", help=argparse.SUPPRESS
    )
    parser.add_argument("--uninstall", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()

    if args.alert:
        claude_alerts.notify()
        return
    if FROZEN and args.uninstall:
        installer.ask_and_uninstall()
        return
    if FROZEN and not installer.is_installed_copy():
        installer.ask_and_install()
        return

    # Il nome esiste finché il programma è aperto: un secondo avvio si ferma qui.
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.CreateMutexW(None, False, "PCDeckRunning")
    if ctypes.get_last_error() == _ERROR_ALREADY_EXISTS:
        return

    start_logging(args.verbose)
    try:
        try:
            claude_alerts.update()
        except claude_alerts.SettingsError as error:
            log.warning("Avvisi di Claude: %s", error)
        program = Program()
        if args.welcome:
            program.tray.announce(
                f"{APP_NAME} è attivo. Lo trovi qui, accanto all'orologio, "
                "per disattivarlo o chiuderlo."
            )
        program.run()
    except Exception as error:
        log.exception("Errore imprevisto")
        installer.show_error(
            f"PC Deck si è chiuso per un errore: {error}\n\nDettagli in {LOG_PATH}"
        )


if __name__ == "__main__":
    main()
