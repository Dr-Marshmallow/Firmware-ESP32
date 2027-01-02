"""Genera i caratteri dello screen saver Orologio in lib/screensavers/src/assets.

Uso: python tools/clock_font.py
Richiede gli stessi pacchetti di tools/ui_fonts.py, da cui prende il carattere Saira.
"""

import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from ui_fonts import SAIRA, download

ASSETS = Path(__file__).resolve().parents[1] / "lib/screensavers/src/assets"
HEADER = "// Generato da tools/clock_font.py: non modificare a mano.\n"

# Nome: file, dimensione, caratteri.
FONTS = {
    "kClockDigits": (SAIRA + "SemiBold.ttf", 88, "0123456789:-"),
    "kClockText": (SAIRA + "SemiBold.ttf", 23, " 0123456789abcdefghijklmnopqrstuvwxyzì"),
}


def convert(name, path, size, characters):
    font = ImageFont.truetype(str(path), size)
    boxes = [font.getbbox(character) for character in characters if character != " "]
    top, bottom = min(box[1] for box in boxes), max(box[3] for box in boxes)
    height = bottom - top
    # Le cifre hanno tutte la stessa larghezza: l'ora non si sposta quando cambia.
    digits = max(round(font.getlength(character)) for character in "0123456789")
    glyphs, data = [], []
    for character in characters:
        advance = round(font.getlength(character))
        width = digits if character.isdigit() else advance
        width += width % 2
        image = Image.new("L", (width, height))
        ImageDraw.Draw(image).text(((width - advance) // 2, -top), character, 255, font)
        pixels = [round(value / 17) for value in image.getdata()]
        glyphs.append(f"    {{{ord(character)}, {width}, {len(data)}}},")
        data += [pixels[i] << 4 | pixels[i + 1] for i in range(0, len(pixels), 2)]
    rows = [
        "    " + ",".join(f"0x{value:02X}" for value in data[i : i + 20]) + ","
        for i in range(0, len(data), 20)
    ]
    print(f"{name}: {height} pixel, {len(data)} byte")
    return (
        f"const uint8_t {name}Data[] = {{\n" + "\n".join(rows) + "\n};\n\n"
        f"const ClockGlyph {name}Glyphs[] = {{\n" + "\n".join(glyphs) + "\n};\n"
    ), f"const ClockFont {name} = {{{height}, {len(glyphs)}, {name}Glyphs, {name}Data}};\n"


def main():
    parts, fonts = zip(
        *(
            convert(name, download(source, Path(folder)), size, characters)
            for folder in [tempfile.gettempdir()]
            for name, (source, size, characters) in FONTS.items()
        ),
        strict=True,
    )
    text = (
        HEADER
        + '#include "../ClockFont.h"\n\nnamespace {\n'
        + "\n".join(parts)
        + "}  // namespace\n\n"
    )
    (ASSETS / "clock.cpp").write_text(text + "".join(fonts), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
