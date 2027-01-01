"""Prepara le immagini del README dalle schermate salvate dal test dell'interfaccia.

Uso, dalla cartella del progetto (serve Pillow):

    $env:SNAPSHOT_DIR = "snapshots"
    pio test -e native -f test_ui
    python tools/readme_images.py snapshots
"""

import sys
from pathlib import Path

from PIL import Image

OUTPUT = Path(__file__).resolve().parents[1] / "docs/images"
IMAGES = {
    "home": "schermata-principale",
    "pc-deck-monitor": "pc-deck-monitor",
    "pc-deck-media": "pc-deck-media",
    "pc-deck-apps": "pc-deck-app",
    "pc-deck-trackpad": "pc-deck-trackpad",
    "screen-saver-0": "acquario",
    "screen-saver-1": "caminetto",
    "screen-saver-2": "game-of-life",
    "tetris": "tetris",
    "minesweeper": "prato-fiorito",
    "blackjack": "blackjack",
    "sd-card": "sd-card",
    "sd-card-zoom": "sd-card-ingrandita",
    "camera-saved": "fotocamera",
    "sound-meter": "fonometro",
    "led": "led",
    "settings": "impostazioni",
    "system-info": "sistema",
    "display-test": "test-schermo",
    "home-landscape": "schermata-principale-orizzontale",
    "pc-deck-media-landscape": "pc-deck-media-orizzontale",
    "screen-saver-0-landscape": "acquario-orizzontale",
    "screen-saver-1-landscape": "caminetto-orizzontale",
}

if len(sys.argv) != 2:
    sys.exit(__doc__)
OUTPUT.mkdir(parents=True, exist_ok=True)
for source, name in IMAGES.items():
    with Image.open(Path(sys.argv[1]) / f"{source}.ppm") as image:
        image.save(OUTPUT / f"{name}.png", optimize=True)
