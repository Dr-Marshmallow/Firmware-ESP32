"""Genera la grafica dell'acquario in lib/screensavers/src/assets.

Uso, dalla cartella del progetto (servono numpy e Pillow, circa un minuto):

    python tools/screensaver_art/generate.py [--preview FILE.png]
"""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

import fish
import plants
import reef

ASSETS = Path(__file__).resolve().parents[2] / "lib/screensavers/src/assets"
CAUSTICS_SIZE = 64
HEADER = "// Generato da tools/screensaver_art/generate.py: non modificare a mano.\n"

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - 0.47


def caustics():
    """Trama dei riflessi dell'acqua, ripetibile sui quattro lati, in 0..1."""
    axis = np.arange(CAUSTICS_SIZE) / CAUSTICS_SIZE * 2 * np.pi
    px, py = np.meshgrid(axis, axis)
    px, py = px - 250, py - 250
    ix, iy, total = px, py, np.ones_like(px)
    for n in range(5):
        t = 23.0 * (1 - 3.5 / (n + 1))
        ix, iy = (px + np.cos(t - ix) + np.sin(t + iy), py + np.sin(t - iy) + np.cos(t + ix))
        total += 1 / np.hypot(px / (np.sin(ix + t) / 0.005), py / (np.cos(iy + t) / 0.005))
    value = np.abs(1.17 - (total / 5) ** 1.4) ** 8
    rank = value.argsort(axis=None).argsort().reshape(value.shape) / value.size
    return 0.35 * rank + 0.65 * np.clip(value / np.quantile(value, 0.985), 0, 1) ** 0.8


def to_rgb565(color, dither):
    h, w, _ = color.shape
    offset = np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w] if dither else np.zeros((h, w))
    levels = np.array([31, 63, 31])
    q = np.clip(np.floor(color * levels + 0.5 + offset[..., None]), 0, levels).astype(int)
    return q[..., 0] << 11 | q[..., 1] << 5 | q[..., 2]


def to_bytes(values):
    return np.clip(np.round(values * 255), 0, 255).astype(int)


def c_array(kind, name, values, digits):
    flat = values.reshape(-1)
    per_line = 14 if digits == 4 else 20
    lines = [
        "    " + ",".join(f"0x{v:0{digits}X}" for v in flat[i:i + per_line]) + ","
        for i in range(0, len(flat), per_line)
    ]
    return f"const {kind} {name}[{len(flat)}] = {{\n" + "\n".join(lines) + "\n};\n"


def write(name, text):
    (ASSETS / name).write_text(text, encoding="utf-8", newline="\n")


def write_reef():
    color, light = reef.render()
    write("reef.cpp", HEADER + '#include "assets.h"\n\n'
          + c_array("uint16_t", "kReefPixels", to_rgb565(color, True), 4) + "\n"
          + c_array("uint8_t", "kReefLight", to_bytes(light), 2) + "\n"
          + c_array("uint8_t", "kCaustics", to_bytes(caustics()), 2))
    return color


def write_sprites():
    sprites = {name: paint() for name, paint in {**fish.SPECIES, **plants.PLANTS}.items()}
    body = [HEADER + '#include "assets.h"\n\nnamespace {']
    definitions = []
    for name, (pixels, alpha) in sprites.items():
        # Bordo trasparente richiesto da Sprite.
        pixels = np.pad(pixels, ((1, 1), (1, 1), (0, 0)), mode="edge")
        alpha = np.pad(alpha, 1)
        h, w = alpha.shape
        body.append(c_array("uint16_t", f"p{name}", to_rgb565(pixels, False), 4))
        body.append(c_array("uint8_t", f"a{name}", to_bytes(alpha), 2))
        definitions.append(f"const Sprite k{name} = {{{w}, {h}, p{name}, a{name}}};")
    write("sprites.cpp",
          "\n".join(body) + "}  // namespace\n\n" + "\n".join(definitions) + "\n")
    return sprites


def write_header():
    w, h = reef.WIDTH, reef.HEIGHT
    lines = [HEADER + '#pragma once\n\n#include "../Sprite.h"\n',
             f"constexpr int kReefWidth = {w};",
             f"constexpr int kReefHeight = {h};",
             f"constexpr int kCausticsSize = {CAUSTICS_SIZE};",
             f"extern const uint16_t kReefPixels[{w * h}];  ///< Colori in piena luce.",
             f"extern const uint8_t kReefLight[{w * h}];    ///< Quanto si vedono i riflessi.",
             f"extern const uint8_t kCaustics[{CAUSTICS_SIZE**2}];      ///< Trama dei riflessi.\n"]
    lines += [f"extern const Sprite k{name};" for name in {**fish.SPECIES, **plants.PLANTS}]
    write("assets.h", "\n".join(lines) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", type=Path, help="salva anche un'immagine di controllo")
    args = parser.parse_args()
    ASSETS.mkdir(parents=True, exist_ok=True)

    # Fondale e figure sono indipendenti: in parallelo si dimezza l'attesa.
    with ProcessPoolExecutor(2) as pool:
        painted_reef, painted_sprites = pool.submit(write_reef), pool.submit(write_sprites)
        write_header()
        color, sprites = painted_reef.result(), painted_sprites.result()

    if args.preview:
        sheet = Image.new("RGB", (760, 330), (30, 100, 140))
        sheet.paste(Image.fromarray(to_bytes(color).astype("uint8")), (0, 0))
        tile = to_bytes(caustics()).astype("uint8")
        sheet.paste(Image.fromarray(np.tile(tile, (2, 2))), (620, 190))
        x, y, row = 245, 5, 0
        for pixels, alpha in sprites.values():
            rgba = to_bytes(np.dstack([pixels, alpha])).astype("uint8")
            image = Image.fromarray(rgba, "RGBA")
            if x + image.width > 755:
                x, y, row = 245, y + row + 5, 0
            sheet.paste(image, (x, y), image)
            x, row = x + image.width + 5, max(row, image.height)
        sheet.resize((1520, 660), Image.LANCZOS).save(args.preview)


if __name__ == "__main__":
    main()
