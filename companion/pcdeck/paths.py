"""Posizione dei file, diversa tra il programma installato e quello avviato dai sorgenti."""

import os
import sys
from pathlib import Path

APP_NAME = "PC Deck"
ROOT = Path(__file__).resolve().parent.parent

# Nel programma compilato i sorgenti e le risorse stanno in una cartella temporanea.
FROZEN = getattr(sys, "frozen", False)
LOCAL_APP_DATA = Path(os.environ.get("LOCALAPPDATA", Path.home() / "AppData/Local"))
DATA_DIR = LOCAL_APP_DATA / APP_NAME if FROZEN else ROOT

CONFIG_PATH = DATA_DIR / "config.toml"
EXAMPLE_PATH = ROOT / "config.example.toml"
LOG_PATH = DATA_DIR / "pcdeck.log"
ICONS = ROOT / "pcdeck/icons"
