"""Fondale dell'acquario: una scogliera 3D disegnata con il ray marching.

render() restituisce il colore di ogni pixel in piena luce e quanto ogni pixel
riceve i riflessi dell'acqua, che il firmware anima.
"""

import numpy as np

from noise import fbm3, mix, noise3, smoothstep

WIDTH, HEIGHT, SAMPLES = 320, 320, 2
CAMERA = np.array([0.0, 1.2, 0.0], np.float32)
PITCH = np.radians(11.0)
HALF_VIEW = 0.62  # Metà altezza dell'immagine a distanza 1.
SUN = np.array([0.25, 0.9, -0.36]) / np.linalg.norm([0.25, 0.9, -0.36])

SAND, ROCK, BRAIN, STAGHORN, TUBE, PLATE = range(6)

# Centro e raggi degli scogli.
ROCKS = [
    ((-1.75, 0.35, 4.3), (0.95, 1.25, 0.9)),
    ((-1.15, 0.05, 3.7), (0.60, 0.55, 0.6)),
    ((-2.0, 1.5, 4.8), (0.75, 0.8, 0.7)),
    ((1.75, 0.15, 4.4), (0.85, 0.85, 0.8)),
    ((1.0, -0.1, 4.0), (0.60, 0.42, 0.6)),
    ((0.9, 0.2, 8.5), (1.5, 1.3, 1.2)),
    ((-2.6, 0.6, 9.0), (2.0, 2.6, 1.2)),
    ((3.6, 0.8, 9.0), (1.4, 2.6, 1.2)),
]
BRAINS = [((1.12, 0.42, 3.62), 0.33), ((-0.70, 0.10, 3.3), 0.19), ((-1.35, 1.32, 3.85), 0.24)]
PLATES = [((-1.02, 0.78, 3.65), 0.42), ((-1.28, 0.98, 3.75), 0.33), ((1.62, 0.95, 4.0), 0.42)]


def _staghorn():
    """Rami di corallo: segmenti (inizio, fine, raggio)."""
    rng = np.random.default_rng(3)
    segments = []

    def grow(start, direction, length, radius, level):
        end = start + direction * length
        segments.append((start, end, radius))
        if level == 0:
            return
        for _ in range(3):
            turned = direction + rng.normal(0, 0.55, 3) + np.array([0, 0.25, 0])
            grow(end, turned / np.linalg.norm(turned), length * 0.8, radius * 0.82, level - 1)

    for base in ((-1.18, 0.42, 3.15), (1.05, 0.10, 4.45)):
        for _ in range(5):
            lean = np.array([rng.normal(0, 0.7), 1.0, rng.normal(0, 0.4)])
            grow(np.array(base), lean / np.linalg.norm(lean), 0.17, 0.024, 2)
    return segments


STAGHORNS = _staghorn()
TUBES = [
    ((1.42, 0.55, 3.65), (1.34, 1.02, 3.55), 0.052),
    ((1.55, 0.55, 3.65), (1.50, 1.24, 3.55), 0.058),
    ((1.70, 0.55, 3.65), (1.66, 0.95, 3.55), 0.048),
]


def _capsule(p, a, b, radius):
    a, b = np.array(a, np.float32), np.array(b, np.float32)
    ab = b - a
    t = np.clip(((p - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(p - a - t[:, None] * ab, axis=1) - radius, t


def _ellipsoid(p, center, radii):
    q = (p - np.array(center, np.float32)) / np.array(radii, np.float32)
    k = np.linalg.norm(q, axis=1)
    return (k - 1) * min(radii)


def _smooth_min(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def distance(p, detail=True):
    """Distanza dalla superficie più vicina e suo materiale."""
    x, y, z = p.T
    ripples = 0.012 * np.sin(z * 17 + 2.2 * np.sin(x * 1.7) + 3 * noise3(x * 2, z * 0 + 3, z * 2))
    sand = y - ripples - 0.10 * (noise3(x * 0.9, z * 0 + 9, z * 0.9) - 0.5)
    best, material = sand, np.full(len(p), SAND)

    def add(d, kind):
        nonlocal best, material
        closer = d < best
        material = np.where(closer, kind, material)
        best = np.minimum(best, d)

    rock = np.full(len(p), 1e3, np.float32)
    for center, radii in ROCKS:
        rock = _smooth_min(rock, _ellipsoid(p, center, radii), 0.25)
    near = rock < 0.7
    if near.any():
        q = p[near].T
        bumps = fbm3(*(q * 2.1), 6 if detail else 3) * 0.75
        pits = np.abs(noise3(*(q * 5.5)) - 0.5) * 0.16
        rock[near] += bumps + pits
    add(rock, ROCK)

    for center, radius in BRAINS:
        d = _ellipsoid(p, center, (radius, radius * 0.85, radius))
        close = d < 0.1
        if close.any():
            d[close] -= 0.005 * _meander(p[close])
        add(d, BRAIN)
    for center, radius in PLATES:
        dx, dy, dz = (p - np.array(center, np.float32)).T
        r = np.hypot(dx, dz)
        wave = 0.013 * np.sin(np.arctan2(dz, dx) * 11 + radius * 40)
        cup = 0.45 * r * r + wave * r / radius
        add(np.maximum(np.abs(dy - cup) - 0.012, r - radius - wave) * 0.7, PLATE)
    bound = np.minimum(*(np.linalg.norm(p - np.array(c), axis=1) - 0.75 for c in
                         ((-1.18, 0.67, 3.15), (1.05, 0.35, 4.45))))
    close = bound < 0.15
    horn = np.maximum(bound, 0.1).astype(np.float32)
    if close.any():
        d = np.full(close.sum(), 1e3, np.float32)
        for a, b, radius in STAGHORNS:
            d = _smooth_min(d, _capsule(p[close], a, b, radius)[0], 0.02)
        horn[close] = d
    add(horn, STAGHORN)
    for a, b, radius in TUBES:
        d, t = _capsule(p, a, b, radius)
        hole = _capsule(p, np.array(a) * 0.2 + np.array(b) * 0.8, np.array(b) * 1.0
                        + np.array([0, 0.3, 0]), radius * 0.62)[0]
        top = p[:, 1] - b[1]
        add(np.maximum(np.maximum(d + 0.03 * (noise3(*(p.T * 9)) - 0.5), -hole), top), TUBE)
    return best * 0.75, material


def _meander(p):
    """Solchi sinuosi del corallo cervello, in -1..1."""
    x, y, z = p.T * 5
    field = noise3(x, y, z) + 0.5 * noise3(x * 2 + 7, y * 2, z * 2)
    return np.sin(field * 62)


def _color(p, normal, material):
    """Colore della superficie, senza luce."""
    x, y, z = p.T
    grain = noise3(x * 45, y * 45, z * 45)[:, None]
    patches = fbm3(x * 2.6 + 4, y * 2.6, z * 2.6, 4)[:, None] + 0.5
    spots = noise3(x * 8 + 2, y * 8, z * 8)[:, None]

    sand = np.array([0.92, 0.77, 0.55]) * (0.80 + 0.28 * grain) * (0.86 + 0.25 * patches)
    rock = mix(np.array([0.34, 0.27, 0.22]), np.array([0.56, 0.47, 0.37]), patches)
    rock = mix(rock, np.array([0.60, 0.26, 0.44]), smoothstep(0.53, 0.66, patches) * 0.85)
    up = np.clip(normal[:, 1:2], 0, 1)
    rock = mix(rock, np.array([0.34, 0.42, 0.16]), up * smoothstep(0.45, 0.7, spots) * 0.8)
    rock = mix(rock, np.array([0.85, 0.42, 0.20]), smoothstep(0.80, 0.86, spots) * 0.8)
    rock = rock * (0.7 + 0.6 * grain)
    groove = _meander(p)[:, None] * 0.5 + 0.5
    brain = mix(np.array([0.36, 0.30, 0.13]), np.array([0.70, 0.62, 0.32]), groove)
    height = np.clip((y[:, None] - np.where(x[:, None] < 0, 0.42, 0.10)) / 0.45, 0, 1)
    horn = mix(np.array([0.42, 0.24, 0.60]), np.array([0.92, 0.80, 0.98]), height**1.5)
    tube = np.array([0.80, 0.36, 0.12]) * (0.75 + 0.5 * spots)
    plate = mix(np.array([0.20, 0.44, 0.42]), np.array([0.46, 0.78, 0.66]), spots)
    layers = np.stack([sand, rock, brain, horn, tube, plate])
    return layers[material, np.arange(len(p))]


def water(direction):
    """Colore dell'acqua lontana nella direzione data."""
    t = np.clip(direction[:, 1:2] * 0.95 + 0.42, 0, 1)
    deep, middle, top = (np.array(c) for c in
                         ((0.006, 0.075, 0.18), (0.010, 0.17, 0.36), (0.10, 0.56, 0.72)))
    return mix(mix(deep, middle, smoothstep(0, 0.5, t)), top, smoothstep(0.45, 1.05, t) ** 1.4)


def render():
    w, h = WIDTH * SAMPLES, HEIGHT * SAMPLES
    sx = ((np.arange(w) + 0.5) / w * 2 - 1) * HALF_VIEW * WIDTH / HEIGHT
    sy = (1 - (np.arange(h) + 0.5) / h * 2) * HALF_VIEW
    gx, gy = np.meshgrid(sx, sy)
    cos, sin = np.cos(PITCH), np.sin(PITCH)
    rays = np.stack([gx, gy * cos + sin, cos - gy * sin], -1).reshape(-1, 3).astype(np.float32)
    rays /= np.linalg.norm(rays, axis=1, keepdims=True)

    travelled = np.full(len(rays), 1.5, np.float32)
    active = np.arange(len(rays))
    for _ in range(140):
        d, _kind = distance(CAMERA + rays[active] * travelled[active, None])
        travelled[active] += d
        active = active[(d > 0.0015 * travelled[active]) & (travelled[active] < 22)]
        if len(active) == 0:
            break

    background = water(rays)
    color, light = background.copy(), np.zeros(len(rays))
    hit = np.nonzero(travelled < 22)[0]
    p = CAMERA + rays[hit] * travelled[hit, None]
    _, material = distance(p)
    epsilon = 0.004
    normal = np.stack([
        distance(p + epsilon * axis)[0] - distance(p - epsilon * axis)[0]
        for axis in np.eye(3, dtype=np.float32)
    ], -1)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True) + 1e-9

    occlusion = np.ones(len(hit))
    for step in (0.04, 0.1, 0.22, 0.45):
        gap = distance(p + normal * step, False)[0] / 0.75
        occlusion -= np.clip(step - gap, 0, step) * 0.42 / step
    occlusion = np.clip(occlusion, 0.12, 1)
    shadow = np.ones(len(hit))
    reach = np.full(len(hit), 0.05, np.float32)
    for _ in range(26):
        gap = distance(p + normal * 0.02 + SUN.astype(np.float32) * reach[:, None], False)[0]
        shadow = np.minimum(shadow, np.clip(0.5 + 7 * gap / reach, 0, 1))
        reach += np.clip(gap, 0.03, 0.3)

    direct = np.clip(normal @ SUN, 0, 1) * smoothstep(0, 1, shadow)
    sky = 0.5 + 0.5 * normal[:, 1]
    bounce = np.clip(-normal[:, 1], 0, 1) * 0.12
    lamp = np.clip(-(normal * rays[hit]).sum(1), 0, 1)
    lighting = (direct[:, None] * np.array([1.55, 1.50, 1.30])
                + (sky * occlusion)[:, None] * np.array([0.26, 0.42, 0.50])
                + (lamp * occlusion)[:, None] * 0.16 + bounce[:, None])
    fog = np.exp(-np.clip(travelled[hit] - 2.0, 0, None) * np.array([0.25, 0.155, 0.13])[:, None]).T
    color[hit] = _color(p, normal, material) * lighting * fog + background[hit] * (1 - fog)
    light[hit] = np.clip(direct * 1.25, 0, 1) * fog[:, 1]

    def shrink(image):
        return image.reshape(HEIGHT, SAMPLES, WIDTH, SAMPLES, -1).mean((1, 3))

    color = np.clip(color, 0, None)
    color = shrink(1 - np.exp(-color * 1.6)) ** (1 / 1.45)
    gray = color.mean(-1, keepdims=True)
    color = np.clip(gray + (color - gray) * 1.3, 0, 1)
    return color, np.clip(shrink(light)[..., 0], 0, 1)
