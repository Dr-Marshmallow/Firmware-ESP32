"""Genera i caratteri e le icone degli stili dell'interfaccia in lib/ui/src/fonts.

Uso: python tools/ui_fonts.py
Richiede Node.js (per lv_font_conv) e i pacchetti fonttools, pillow e resvg_py.
I caratteri si scaricano da Google Fonts; le icone sono descritte qui sotto.
"""

import shutil
import subprocess
import sys
import tempfile
import urllib.request
from io import BytesIO
from pathlib import Path
from urllib.parse import unquote

import resvg_py
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from PIL import Image

OUTPUT = Path(__file__).resolve().parents[1] / "lib/ui/src/fonts"
SOURCE = "https://raw.githubusercontent.com/google/fonts/main/ofl/"

TEXT = ["-r", "0x20-0x7E", "-r", "0xA0-0xFF"]
DIGITS = ["--symbols", "0123456789-%"]

# Nome: file, assi del peso e dell'ottica, dimensione, caratteri, bit per pixel, riserva.
SAIRA = "sairasemicondensed/SairaSemiCondensed-"
OVERPASS = "overpass/Overpass%5Bwght%5D.ttf"
BRICOLAGE = "bricolagegrotesque/BricolageGrotesque%5Bopsz,wdth,wght%5D.ttf"
JERSEY_10 = "jersey10/Jersey10-Regular.ttf"
JERSEY_15 = "jersey15/Jersey15-Regular.ttf"


def bricolage(weight, size):
    return {"wght": weight, "wdth": 100, "opsz": min(max(size, 12), 96)}


FONTS = {
    "mosaic_small": (BRICOLAGE, bricolage(600, 13), 13, TEXT, 4, "ui_font_14"),
    "mosaic_text": (BRICOLAGE, bricolage(650, 15), 15, TEXT, 4, "ui_font_14"),
    "mosaic_title": (BRICOLAGE, bricolage(700, 21), 21, TEXT, 4, "ui_font_20"),
    "mosaic_value": (BRICOLAGE, bricolage(800, 27), 27, TEXT, 4, "ui_font_20"),
    "mosaic_huge": (BRICOLAGE, bricolage(800, 54), 54, DIGITS, 4, "ui_font_20"),
    "dashboard_small": (SAIRA + "SemiBold.ttf", None, 13, TEXT, 4, "ui_font_14"),
    "dashboard_text": (SAIRA + "SemiBold.ttf", None, 15, TEXT, 4, "ui_font_14"),
    "dashboard_title": (SAIRA + "SemiBold.ttf", None, 20, TEXT, 4, "ui_font_20"),
    "dashboard_value": (SAIRA + "Bold.ttf", None, 18, TEXT, 4, "ui_font_20"),
    "dashboard_huge": (SAIRA + "Bold.ttf", None, 50, DIGITS, 4, "ui_font_20"),
    "metro_small": (OVERPASS, {"wght": 600}, 13, TEXT, 4, "ui_font_14"),
    "metro_text": (OVERPASS, {"wght": 700}, 15, TEXT, 4, "ui_font_14"),
    "metro_title": (OVERPASS, {"wght": 800}, 20, TEXT, 4, "ui_font_20"),
    "metro_value": (OVERPASS, {"wght": 800}, 17, TEXT, 4, "ui_font_20"),
    "metro_huge": (OVERPASS, {"wght": 800}, 50, DIGITS, 4, "ui_font_20"),
    # A queste dimensioni ogni quadretto del disegno occupa esattamente un pixel (o due).
    "pocket_text": (JERSEY_10, None, 19, TEXT, 1, "ui_font_14"),
    "pocket_title": (JERSEY_15, None, 27, TEXT, 1, "ui_font_20"),
    "pocket_huge": (JERSEY_15, None, 54, DIGITS, 1, "ui_font_20"),
}

# Altezza della riga e spazio sotto la linea di base, dove quelli del carattere contano anche
# accenti che l'italiano non usa.
LINES = {
    "metro_small": (16, 3),
    "metro_text": (18, 4),
    "metro_title": (24, 5),
    "metro_value": (20, 4),
    "mosaic_value": (29, 5),
}

# Icone a tratto su una griglia 24x24.
STROKES = {
    "keyboard": '<rect x="2" y="6" width="20" height="12" rx="2"/>'
    '<path d="M6 10h.01M10 10h.01M14 10h.01M18 10h.01M8 14h8"/>',
    "image": '<rect x="3" y="4" width="18" height="16" rx="2"/><circle cx="8.5" cy="9.5" r="1.5"/>'
    '<path d="M21 16l-5-5-9 9"/>',
    "gamepad": '<rect x="2" y="7" width="20" height="11" rx="5.5"/>'
    '<path d="M7.5 10.5v4M5.5 12.5h4M15 14h.01M18 11.5h.01"/>',
    "sliders": '<path d="M4 7h9M19 7h1M4 17h1M11 17h9"/><circle cx="16" cy="7" r="2.6"/>'
    '<circle cx="8" cy="17" r="2.6"/>',
    "drop": '<path d="M12 3c4 5 6 8 6 11a6 6 0 0 1-12 0c0-3 2-6 6-11z"/>',
    "card": '<path d="M7 3h8l4 4v12a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2z'
    'M9 7v3M12 7v3M15 8v2"/>',
    "camera": '<path d="M4 7h3.5l1.5-2.5h6L16.5 7H20a1.5 1.5 0 0 1 1.5 1.5v9A1.5 1.5 0 0 1 20 19H4'
    'a1.5 1.5 0 0 1-1.5-1.5v-9A1.5 1.5 0 0 1 4 7z"/><circle cx="12" cy="12.8" r="3.5"/>',
    "wave": '<path d="M4 10v4M8 6.5v11M12 3v18M16 7.5v9M20 10.5v3"/>',
    "piano": '<rect x="3" y="4" width="18" height="16" rx="2"/>'
    '<path d="M8 4v8h2V4M14 4v8h2V4M9 12v8M15 12v8"/>',
    "speaker": '<path d="M4 9v6h4l5 4V5L8 9zM16.5 9a4 4 0 0 1 0 6M19 6.5a8 8 0 0 1 0 11"/>',
    "mute": '<path d="M4 9v6h4l5 4V5L8 9zM16.5 9.5l5 5M21.5 9.5l-5 5"/>',
    "previous": '<path d="M19 6v12l-10-6zM5 6v12"/>',
    "play_pause": '<path d="M3 6v12l9-6zM16.5 6v12M21 6v12"/>',
    "play": '<path d="M7 5v14l12-7z"/>',
    "next": '<path d="M5 6v12l10-6zM19 6v12"/>',
    "left": '<path d="M15 5l-7 7 7 7"/>',
    "right": '<path d="M9 5l7 7-7 7"/>',
    "sun": '<circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.4 1.4'
    'M17.6 17.6L19 19M5 19l1.4-1.4M17.6 6.4L19 5"/>',
    "down": '<path d="M5 9l7 7 7-7"/>',
    "refresh": '<path d="M19.500 12a7.500 7.500 0 1 1-2.300-5.400M19.500 3.500v4h-4"/>',
    "download": '<path d="M12 3v11M7 9.500l5 5 5-5M5 20h14"/>',
    "pause": '<path d="M8 5v14M16 5v14"/>',
    "flag": '<path d="M7 21V4l10 4-10 4"/>',
    "usb": '<path d="M12 21V4M9 7l3-3 3 3M12 17l-5-4v-3M12 15l5-3V9"/>'
    '<circle cx="12" cy="20" r="1.5"/>',
    "ok": '<path d="M5 12.5l4.5 4.5L19 7"/>',
    "bell": '<path d="M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 1.500h-15zM10 21h4M12 3v2"/>',
    "trash": '<path d="M4 6.5h16M9 6.5V4h6v2.5M6 6.5l1 14h10l1-14M10 10.5v6M14 10.5v6"/>',
    "portrait": '<rect x="5.5" y="2" width="13" height="20" rx="2"/><path d="M10 18.5h4"/>',
    "landscape": '<rect x="2" y="5.5" width="20" height="13" rx="2"/><path d="M18.5 10v4"/>',
    "portrait_flipped": '<rect x="5.5" y="2" width="13" height="20" rx="2"/><path d="M10 5.5h4"/>',
    "landscape_flipped": '<rect x="2" y="5.5" width="20" height="13" rx="2"/><path d="M5.5 10v4"/>',
}

# Le stesse icone a quadretti, 12x12.
PIXELS = {
    "keyboard": (
        "............ ............ ############ #..........# #.#.#.#.#.## #..........# "
        "#.#.#.#.#.## #..........# #..######..# #..........# ############ ............"
    ),
    "image": (
        "............ ############ #..........# #.##.......# #.##....#..# #......###.# "
        "#..#..###### #.###.###### #.########## ############ ............ ............"
    ),
    "gamepad": (
        "............ ............ .##########. #..........# #..#....#..# #.###..#...# "
        "#..#......## #..........# #..######..# .##......##. ............ ............"
    ),
    "sliders": (
        ".....##..... .#..##..#... ..########.. ..##....##.. .##......##. ###..##..### "
        "###..##..### .##......##. ..##....##.. ..########.. .#..##..#... .....##....."
    ),
    "drop": (
        ".....##..... .....##..... ....####.... ...######... ...######... ..########.. "
        "..########.. ..##.#####.. ..##.#####.. ...##.###... ....####.... ............"
    ),
    "card": (
        "..#######... ..########.. ..#.#.#.##.. ..#.#.#.##.. ..########.. ..########.. "
        "..#......#.. ..#......#.. ..#......#.. ..########.. ..########.. ............"
    ),
    "piano": (
        "............ ############ #..##..##..# #..##..##..# #..##..##..# #..##..##..# "
        "#..##..##..# #...#...#..# #...#...#..# #...#...#..# ############ ............"
    ),
    "camera": (
        "............ ...####..... ...####..... ############ #..........# #...####...# "
        "#..##..##..# #..#....#..# #..##..##..# #...####...# ############ ............"
    ),
    "wave": (
        ".....##..... .....##..... ..#..##..#.. ..#..##..#.. #.#..##..#.# #.#..##..#.# "
        "#.#..##..#.# #.#..##..#.# ..#..##..#.. ..#..##..#.. .....##..... .....##....."
    ),
    "flag": (
        "............ ...##....... ...#####.... ...#######.. ...#####.... ...##....... "
        "...##....... ...##....... ...##....... .######..... ............ ............"
    ),
    "download": (
        ".....##..... .....##..... .....##..... .....##..... .##..##..##. ..##.##.##.. "
        "...######... ....####.... .....##..... ............ ############ ############"
    ),
    "usb": (
        ".....##..... ....####.... ...######... .....##..... .....##..##. .##..##..##. "
        ".##..##..##. ..##.##.##.. ...######... .....##..... ....####.... ....####...."
    ),
    "trash": (
        "....####.... ....#..#.... ############ ############ ............ .##########. "
        ".##.#..#.##. .##.#..#.##. .##.#..#.##. .##.#..#.##. .##########. ..########.."
    ),
    "bell": (
        ".....##..... ....####.... ...######... ..##....##.. ..##....##.. ..##....##.. "
        "..##....##.. ..##....##.. .##......##. ############ ............ ....####...."
    ),
    "ok": (
        "............ ..........## .........### ........###. .......###.. ##....###... "
        "###..###.... .######..... ..####...... ...##....... ............ ............"
    ),
    "refresh": (
        "...#####..#. ..##...##.#. .##.....###. .#.....####. #........... #..........# "
        "#..........# .#........#. .##......##. ..##....##.. ....####.... ............"
    ),
    "mute": (
        "............ .....#...... ....##...... ...###.#...# ######..#.#. ######...#.. "
        "######...#.. ######..#.#. ...###.#...# ....##...... .....#...... ............"
    ),
    "speaker": (
        "............ .....#...... ....##...#.. ...###.#..#. ######..#.#. ######..#.#. "
        "######..#.#. ######..#.#. ...###.#..#. ....##...#.. .....#...... ............"
    ),
    "previous": (
        "............ ............ .##......##. .##....####. .##..######. .##########. "
        ".##########. .##..######. .##....####. .##......##. ............ ............"
    ),
    "play": (
        "............ ..##........ ..####...... ..######.... ..########.. ..#########. "
        "..#########. ..########.. ..######.... ..####...... ..##........ ............"
    ),
    "play_pause": (
        "............ ............ ##....##.##. ####..##.##. #####.##.##. #####.##.##. "
        "#####.##.##. #####.##.##. ####..##.##. ##....##.##. ............ ............"
    ),
    "pause": (
        "............ ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. "
        "..###..###.. ..###..###.. ..###..###.. ..###..###.. ............ ............"
    ),
    "next": (
        "............ ............ .##......##. .####....##. .######..##. .##########. "
        ".##########. .######..##. .####....##. .##......##. ............ ............"
    ),
    "left": (
        "............ .......###.. ......###... .....###.... ....###..... ...###...... "
        "....###..... .....###.... ......###... .......###.. ............ ............"
    ),
    "right": (
        "............ ..###....... ...###...... ....###..... .....###.... ......###... "
        ".....###.... ....###..... ...###...... ..###....... ............ ............"
    ),
    "down": (
        "............ ............ ##........## ###......### .###....###. ..###..###.. "
        "...######... ....####.... .....##..... ............ ............ ............"
    ),
}

# Nome: disegno, larghezza del tratto, dimensione.
ICONS = {
    "mosaic_icons": (STROKES, 2.3, 24),
    "mosaic_icons_large": (STROKES, 2.3, 46),
    "dashboard_icons": (STROKES, 2.0, 24),
    "dashboard_icons_large": (STROKES, 2.0, 32),
    "metro_icons": (STROKES, 2.3, 22),
    "metro_icons_large": (STROKES, 2.3, 32),
    "pocket_icons": (PIXELS, 0, 24),
    "pocket_icons_large": (PIXELS, 0, 48),
}

# I simboli che LVGL ha già mantengono il suo codice, così LV_SYMBOL_* vale in ogni stile.
# Gli altri codici sono in UiIcons.h.
CODES = {
    "keyboard": 0xE000,
    "image": 0xE001,
    "gamepad": 0xE002,
    "sliders": 0xE003,
    "drop": 0xE004,
    "card": 0xE005,
    "camera": 0xE006,
    "wave": 0xE007,
    "sun": 0xE008,
    "portrait": 0xE009,
    "landscape": 0xE00A,
    "portrait_flipped": 0xE00B,
    "landscape_flipped": 0xE00C,
    "flag": 0xE00D,
    "piano": 0xE00E,
    "play_pause": 0xE00F,
    "ok": 0xF00C,
    "download": 0xF019,
    "refresh": 0xF021,
    "mute": 0xF026,
    "speaker": 0xF028,
    "previous": 0xF048,
    "play": 0xF04B,
    "pause": 0xF04C,
    "next": 0xF051,
    "left": 0xF053,
    "right": 0xF054,
    "down": 0xF078,
    "bell": 0xF0F3,
    "usb": 0xF287,
    "trash": 0xF2ED,
}


def download(name, folder):
    path = folder / name.split("/")[-1].replace("%5B", "-").replace("%5D", "")
    if not path.exists():
        with urllib.request.urlopen(SOURCE + name) as response:
            path.write_bytes(response.read())
    return path


def prepare(name, axes, folder, output):
    font = TTFont(download(name, folder))
    if axes:
        font = instantiateVariableFont(font, axes)
    if name == JERSEY_10:
        # 75 unità per quadretto: con 1425 per em, a 19 pixel ognuno occupa un pixel esatto.
        font["head"].unitsPerEm = 1425
    font.save(output)


def convert_font(name, folder):
    source, axes, size, characters, bpp, fallback = FONTS[name]
    prepared = folder / "prepared.ttf"
    prepare(source, axes, folder, prepared)
    target = OUTPUT / f"ui_{name}.c"
    command = [
        shutil.which("npx"), "--yes", "lv_font_conv@1.5.3", "--no-compress", "--no-prefilter",
        "--bpp", str(bpp), "--size", str(size), "--font", str(prepared), *characters,
        "--format", "lvgl", "--force-fast-kern-format", "--lv-include", "lvgl.h",
        "--lv-fallback", fallback, "--lv-font-name", f"ui_{name}", "-o", str(target),
    ]  # fmt: skip
    if bpp == 1:
        command.insert(command.index("--font") + 2, "--autohint-off")
    subprocess.run(command, check=True)
    # L'intestazione riporta il comando, con i percorsi di questo computer.
    lines = target.read_text(encoding="utf-8").splitlines()
    lines[3] = f" * Generato da tools/ui_fonts.py da {unquote(source.split('/')[-1])}"
    for field, value in zip(("line_height", "base_line"), LINES.get(name, ()), strict=False):
        index = next(i for i, line in enumerate(lines) if f".{field} =" in line)
        lines[index] = f"    .{field} = {value},"
    target.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def draw_icon(drawing, stroke, size):
    """Opacità da 0 a 15 di ogni pixel, riga per riga."""
    if not stroke:
        rows = drawing.split()
        scale = size // 12
        assert len(rows) == 12 and all(len(row) == 12 for row in rows), rows
        side = range(size)
        return [15 * (rows[y // scale][x // scale] == "#") for y in side for x in side]
    svg = (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" '
        f'viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="{stroke}" '
        f'stroke-linecap="round" stroke-linejoin="round">{drawing}</svg>'
    )
    png = resvg_py.svg_to_bytes(svg_string=svg)
    alpha = Image.open(BytesIO(bytes(png))).convert("RGBA").getchannel("A")
    return [round(value / 17) for value in alpha.getdata()]


def convert_icons(name):
    drawings, stroke, size = ICONS[name]
    font = f"ui_{name}"
    bitmap, glyphs = [], ["    {0}, /* riservato */"]
    icons = [icon for icon in CODES if icon in drawings]
    assert len(icons) == len(drawings)
    first = CODES[icons[0]]
    codes = ", ".join(f"0x{CODES[icon] - first:X}" for icon in icons)
    for icon in icons:
        glyphs.append(
            f"    {{.bitmap_index = {len(bitmap)}, .adv_w = {size * 16}, .box_w = {size}, "
            f".box_h = {size}}}, /* {icon} */"
        )
        pixels = draw_icon(drawings[icon], stroke, size)
        bitmap += [pixels[i] << 4 | pixels[i + 1] for i in range(0, len(pixels), 2)]
    rows = [
        "    " + ", ".join(f"0x{value:02x}" for value in bitmap[i : i + 16]) + ","
        for i in range(0, len(bitmap), 16)
    ]
    text = f"""/* Icone a {size} pixel, generate da tools/ui_fonts.py. */

#include "lvgl.h"

static const uint8_t bitmap[] = {{
{chr(10).join(rows)}
}};

static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {{
{chr(10).join(glyphs)}
}};

static const uint16_t codes[] = {{
    {codes},
}};

static const lv_font_fmt_txt_cmap_t cmap = {{
    .range_start = 0x{first:X},
    .range_length = 0x{CODES[icons[-1]] - first + 1:X},
    .glyph_id_start = 1,
    .unicode_list = codes,
    .list_length = {len(icons)},
    .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY,
}};

static const lv_font_fmt_txt_dsc_t dsc = {{
    .glyph_bitmap = bitmap,
    .glyph_dsc = glyphs,
    .cmaps = &cmap,
    .cmap_num = 1,
    .bpp = 4,
}};

const lv_font_t {font} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {size},
    .dsc = &dsc,
    .fallback = &lv_font_montserrat_20,
}};
"""
    (OUTPUT / f"{font}.c").write_text(text, encoding="utf-8", newline="\n")


def main():
    wanted = sys.argv[1:]
    with tempfile.TemporaryDirectory() as folder:
        for name in FONTS:
            if not wanted or name in wanted:
                convert_font(name, Path(folder))
    for name in ICONS:
        if not wanted or name in wanted:
            convert_icons(name)


if __name__ == "__main__":
    main()
