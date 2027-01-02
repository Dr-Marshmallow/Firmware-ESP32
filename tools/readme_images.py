"""Prepara le immagini del README dalle schermate salvate dal test dell'interfaccia.

Ogni immagine mostra la stessa schermata nei cinque stili, affiancati.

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
    "pc-deck-monitor": "pc-deck",
    "settings": "impostazioni",
}
STYLES = ("", "-mosaic", "-dashboard", "-metro", "-pocket")
GAP = 16

if len(sys.argv) != 2:
    sys.exit(__doc__)
OUTPUT.mkdir(parents=True, exist_ok=True)
for source, name in IMAGES.items():
    screens = [Image.open(Path(sys.argv[1]) / f"{source}{style}.ppm") for style in STYLES]
    width, height = screens[0].size
    strip = Image.new("RGBA", (len(screens) * (width + GAP) - GAP, height))
    for index, screen in enumerate(screens):
        strip.paste(screen, (index * (width + GAP), 0))
    strip.save(OUTPUT / f"{name}.png", optimize=True)
