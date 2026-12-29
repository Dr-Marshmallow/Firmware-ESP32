"""Piante e anemone, fissati in basso: il firmware li fa ondeggiare riga per riga."""

import numpy as np

from fish import SAMPLES, Canvas, rgb
from noise import blur, mix, noise3, smoothstep


def _blade(canvas, base, tip, bend, width, color, *, tip_color=None, bulb=0.0, taper=1.0):
    """Nastro curvo da `base` a `tip`, sfumato ai lati come un cilindro."""
    t = np.clip((canvas.y - base[1]) / (tip[1] - base[1]), 0, 1)
    middle = base[0] + (tip[0] - base[0]) * t + bend * np.sin(t * np.pi)
    half = width * (1 - t**2 * taper * 0.85) * (0.75 + 0.25 * np.sin(t * 9 + bend * 90))
    half = half + bulb * np.exp(-(((t - 0.955) / 0.045) ** 2))
    side = (canvas.x - middle) / np.maximum(half, 1e-4)
    mask = (np.abs(side) < 1) & (canvas.y >= base[1]) & (canvas.y <= tip[1])
    round_light = np.sqrt(np.clip(1 - side**2, 0, 1))
    light = 0.38 + 0.50 * round_light + 0.25 * np.clip(-side, 0, 1)
    light = light * (0.45 + 0.75 * t) * (0.9 + 0.2 * noise3(canvas.x * 40, canvas.y * 12, t * 0))
    tone = np.broadcast_to(np.asarray(color, float), canvas.color.shape)
    if tip_color is not None:
        tone = mix(tone, np.asarray(tip_color), smoothstep(0.80, 0.95, t)[..., None])
    vein = 1 - 0.18 * np.exp(-((side / 0.12) ** 2)) * (bulb == 0)
    # La base sfuma: la pianta sembra uscire dal terreno invece di esservi appoggiata.
    alpha = blur(mask * 1.0, SAMPLES * 0.3) * smoothstep(0, 5 * SAMPLES / canvas.scale, canvas.y)
    canvas.over(np.clip(tone * (light * vein)[..., None], 0, 1), alpha)


def seaweed():
    """Ciuffo di foglie lunghe a nastro."""
    c = Canvas(52, 136, 130, (26, 134))
    rng = np.random.default_rng(12)
    for i in range(17):
        depth = i / 16
        x = rng.normal(0, 0.035)
        height = rng.uniform(0.45, 1.0) * mix(1.0, 0.72, depth)
        color = mix(rgb(0x1F5A2A), rgb(0x7DB53A), depth) * rng.uniform(0.85, 1.12)
        _blade(c, (x, 0), (x * 1.8 + rng.normal(0, 0.055), height), rng.normal(0, 0.035),
               rng.uniform(0.013, 0.020), color)
    return c.result()


def red_algae():
    """Alga rossa bassa e fitta."""
    c = Canvas(56, 62, 58, (28, 60))
    rng = np.random.default_rng(5)
    for i in range(42):
        depth = i / 41
        lean = rng.uniform(-1, 1)
        height = (1 - 0.45 * abs(lean)) * rng.uniform(0.55, 1.0) * mix(1.0, 0.7, depth)
        color = mix(rgb(0x5A1426), rgb(0xD04A50), depth) * rng.uniform(0.8, 1.15)
        _blade(c, (lean * 0.12, 0), (lean * 0.42, height), lean * 0.06, rng.uniform(0.016, 0.026),
               color)
    return c.result()


def anemone():
    """Anemone: tentacoli chiari con la punta rosa."""
    c = Canvas(76, 44, 70, (38, 42))
    rng = np.random.default_rng(21)
    for i in range(95):
        depth = i / 94
        lean = rng.uniform(-1, 1)
        height = 0.55 * np.sqrt(1 - 0.62 * lean**2) * rng.uniform(0.75, 1.0) * mix(1.0, 0.55, depth)
        color = mix(rgb(0x6E5A48), rgb(0xD8C49A), depth) * rng.uniform(0.85, 1.1)
        _blade(c, (lean * 0.30, 0), (lean * 0.47, height), lean * 0.05, 0.017, color,
               tip_color=rgb(0xE86FB0), bulb=0.010, taper=0.5)
    return c.result()


PLANTS = {"Seaweed": seaweed, "RedAlgae": red_algae, "Anemone": anemone}
