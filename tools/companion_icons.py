"""Genera le icone di PC Deck per Windows in companion/pcdeck/icons (serve Pillow).

`on` è anche l'icona del programma; `off` indica che la scheda non è collegata.
"""

from pathlib import Path

from PIL import Image, ImageDraw

OUTPUT = Path(__file__).resolve().parents[1] / "companion/pcdeck/icons"
SIZES = [(size, size) for size in (16, 20, 24, 32, 48, 64, 256)]
SCALE = 1024  # Si disegna in grande e si riduce, per avere bordi morbidi.


def draw(body: str, screen: str, bars: tuple[str, str, str]) -> Image.Image:
    image = Image.new("RGBA", (SCALE, SCALE))
    pen = ImageDraw.Draw(image)
    pen.rounded_rectangle((32, 128, 992, 896), 150, fill=body)
    pen.rounded_rectangle((128, 224, 896, 800), 70, fill=screen)
    for number, (color, top) in enumerate(zip(bars, (540, 400, 310))):
        left = 232 + number * 205
        pen.rounded_rectangle((left, top, left + 150, 720), 30, fill=color)
    return image


OUTPUT.mkdir(parents=True, exist_ok=True)
draw("#2196F3", "#15202B", ("#4CAF50", "#FFC107", "#F44336")).save(
    OUTPUT / "on.ico", sizes=SIZES
)
draw("#7A868F", "#2B3238", ("#9AA5AD",) * 3).save(OUTPUT / "off.ico", sizes=SIZES)
