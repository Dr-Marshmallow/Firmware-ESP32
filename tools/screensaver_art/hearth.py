"""Caminetto: un focolare in mattoni 3D disegnato con il ray marching.

render() restituisce le immagini che il firmware combina con le fiamme animate:
il colore in piena luce, quanta luce arriva dal lato sinistro del fuoco, le braci
e ciò che sta davanti alle fiamme.
"""

import numpy as np

from noise import fbm3, mix, noise3, smoothstep

WIDTH, HEIGHT, SAMPLES = 240, 320, 2
CAMERA = np.array([0.0, 0.83, -2.9], np.float32)
HALF_VIEW = 0.42  # Metà altezza dell'immagine a distanza 1.

BRICK, FIREBOX, STONE, WOOD, BARK, IRON, EMBER = range(7)

OPENING = 0.63  # Metà larghezza della bocca.
SPRING = 0.62  # Altezza a cui inizia l'arco.
ARCH = 0.42  # Altezza dell'arco.
DEPTH = 0.75

# Ceppi: inizio, fine, raggio. Quelli davanti coprono la base delle fiamme.
LOGS = [
    ((-0.47, 0.215, 0.42), (0.44, 0.235, 0.47), 0.085),
    ((-0.40, 0.200, 0.17), (0.46, 0.190, 0.20), 0.078),
    ((-0.36, 0.330, 0.21), (0.20, 0.385, 0.46), 0.068),
    ((0.40, 0.330, 0.24), (-0.06, 0.460, 0.40), 0.058),
]
FRONT_LOGS = (1,)

# Luci del fuoco: posizione e lato (1 sinistra, 0 destra).
LIGHTS = [((-0.26, 0.62, 0.22), 1.0), ((0.0, 0.80, 0.30), 0.5), ((0.26, 0.60, 0.22), 0.0)]


def _box(p, center, half, rounding=0.0):
    q = np.abs(p - np.array(center, np.float32)) - np.array(half, np.float32) + rounding
    return (np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0)) - rounding


def _log(p, a, b, radius):
    """Distanza da un ceppo cilindrico e coordinate su di esso: lunghezza e raggio."""
    a, b = np.array(a, np.float32), np.array(b, np.float32)
    axis = (b - a) / np.linalg.norm(b - a)
    along = (p - a) @ axis
    radial = np.linalg.norm(p - a - along[:, None] * axis, axis=1)
    length = np.linalg.norm(b - a)
    side = radial - radius
    cap = np.abs(along - length / 2) - length / 2
    d = np.minimum(np.maximum(side, cap), 0) + np.hypot(np.maximum(side, 0), np.maximum(cap, 0))
    return d, along, radial / radius


def _joints(u, v, width, height, gap):
    """Mattoni sfalsati: distanza dalla fuga più vicina (0..1) e numero del mattone."""
    row = np.floor(v / height)
    shifted = u / width + 0.5 * (row % 2)
    column = np.floor(shifted)
    du = np.minimum(shifted - column, 1 - shifted + column) * width
    dv = np.minimum(v / height - row, 1 - v / height + row) * height
    return smoothstep(gap * 0.5, gap * 1.6, np.minimum(du, dv)), row * 17.0 + column * 5.3


def _arch(x, y):
    """Distanza approssimata dal bordo della bocca, negativa all'interno."""
    top = np.hypot(x / OPENING, np.maximum(y - SPRING, 0) / ARCH) - 1
    return top * np.where(y > SPRING, 0.5, OPENING)


def _wall_bricks(x, y):
    """Mattoni della facciata: in corsi orizzontali, a raggiera attorno alla bocca."""
    face = _joints(x, y, 0.27, 0.092, 0.011)
    edge = _arch(x, y)
    angle = np.arctan2(np.maximum(y - SPRING, 0) / ARCH, x / OPENING)
    along = np.where(y > SPRING, angle * 0.62, np.where(x > 0, 0, np.pi * 0.62) + np.sign(x)
                     * (y - SPRING))
    ring_row = np.floor(along / 0.083)
    fraction = along / 0.083 - ring_row
    near = np.minimum(np.minimum(fraction, 1 - fraction) * 0.083, np.abs(edge - 0.155))
    ring = smoothstep(0.0055, 0.0176, near), ring_row * 3.7 + 100
    use_ring = edge < 0.155
    return np.where(use_ring, ring[0], face[0]), np.where(use_ring, ring[1], face[1])


def distance(p, detail=True):
    """Distanza dalla superficie più vicina e suo materiale."""
    x, y, z = p.T
    best, material = np.full(len(p), 1e3, np.float32), np.zeros(len(p), int)

    def add(d, kind):
        nonlocal best, material
        material = np.where(d < best, kind, material)
        best = np.minimum(best, d)

    edge = _arch(x, y)
    wall = np.maximum(-z, -edge)
    if detail:
        close = wall < 0.06
        if close.any():
            q = p[close]
            raised, _ = _wall_bricks(q[:, 0], q[:, 1])
            rough = fbm3(*(q.T * 14), 3)
            wall[close] += 0.016 * (1 - raised) - 0.012 * rough
    add(wall, BRICK)

    # Interno: fondo e fianchi che si stringono verso il fondo.
    back = DEPTH - z
    side = (OPENING + 0.03 - z * 0.24 - np.abs(x)) * 0.97
    inner = np.minimum(back, side)
    if detail:
        close = (inner < 0.06) & (z > 0)
        if close.any():
            q = p[close]
            u = np.where(back[close] < side[close], q[:, 0], q[:, 2])
            raised, _ = _joints(u, q[:, 1], 0.24, 0.092, 0.011)
            inner[close] += 0.012 * (1 - raised) - 0.010 * fbm3(*(q.T * 14), 3)
    add(np.where(z > 0.02, inner, 1e3), FIREBOX)

    slab = y.copy()
    if detail:
        joint = np.abs(x % 0.82 - 0.41)
        slab = slab + 0.012 * (1 - smoothstep(0.004, 0.014, joint)) - 0.012 * fbm3(
            x * 7, y * 7, z * 7, 4)
    add(slab, STONE)

    beam = _box(p, (0, 1.70, -0.10), (1.5, 0.105, 0.17), 0.02)
    close = beam < 0.08
    if detail and close.any():
        q = p[close].T
        beam[close] -= 0.022 * fbm3(q[0] * 1.6, q[1] * 15, q[2] * 15, 4)
    add(beam, WOOD)
    for cx in (-0.80, 0.80):
        add(_box(p, (cx, 1.51, -0.08), (0.075, 0.09, 0.13), 0.02), WOOD)

    for a, b, radius in LOGS:
        d, along, _ = _log(p, a, b, radius)
        close = d < 0.05
        if detail and close.any():
            q = p[close].T
            bark = np.abs(noise3(q[0] * 9, q[1] * 34, q[2] * 34) - 0.5)
            d[close] += 0.030 * (0.25 - bark) - 0.03 * fbm3(*(q * 6), 3)
        add(d * 0.7, BARK)

    # Griglia di ferro con due alari.
    for gz in (0.10, 0.28, 0.46):
        add(np.maximum(np.hypot(y - 0.105, z - gz) - 0.013, np.abs(x) - 0.50), IRON)
    for gx in (-0.44, 0.44):
        post = np.maximum(np.hypot(x - gx, z - 0.06) - 0.016, np.abs(y - 0.17) - 0.17)
        ball = np.linalg.norm(p - np.array((gx, 0.365, 0.06), np.float32), axis=1) - 0.034
        rail = np.maximum(np.hypot(x - gx, y - 0.105) - 0.013, np.abs(z - 0.28) - 0.24)
        add(np.minimum(np.minimum(post, ball), rail), IRON)

    heap = y - 0.075 * np.clip(1 - (x / 0.56) ** 2, 0, 1) * smoothstep(0.02, 0.16, z)
    if detail:
        close = heap < 0.1
        if close.any():
            q = p[close].T
            heap[close] -= 0.05 * np.abs(noise3(*(q * 21)) - 0.5) + 0.03 * fbm3(*(q * 9), 3)
    add(np.where((z > 0.02) & (np.abs(x) < 0.58), heap, 1e3) * 0.7, EMBER)
    return best * 0.8, material


def _color(p, material):
    """Colore della superficie e intensità delle braci, senza luce."""
    x, y, z = p.T
    grain = noise3(x * 70, y * 70, z * 70)[:, None]
    patches = fbm3(x * 5, y * 5, z * 5, 4)[:, None] + 0.5

    raised, number = _wall_bricks(x, y)
    tint = noise3(number * 1.37, number * 0.71, number * 0 + 3)[:, None]
    brick = mix(np.array([0.40, 0.145, 0.085]), np.array([0.68, 0.32, 0.20]), tint)
    brick = mix(brick, np.array([0.30, 0.13, 0.10]), smoothstep(0.72, 0.9, 1 - tint) * 0.6)
    brick = brick * (0.70 + 0.32 * grain + 0.30 * patches)
    brick = mix(np.array([0.50, 0.43, 0.36]) * (0.7 + 0.4 * grain), brick, raised[:, None])
    soot = np.exp(-np.clip(_arch(x, y), 0, 1) / 0.10) * smoothstep(0.55, 1.05, y)
    brick = brick * (1 - 0.70 * soot[:, None])

    raised, number = _joints(np.where(z > DEPTH - 0.06, x, z), y, 0.24, 0.092, 0.011)
    tint = noise3(number * 1.37, number * 0.71, number * 0 + 5)[:, None]
    box = mix(np.array([0.30, 0.17, 0.11]), np.array([0.44, 0.27, 0.18]), tint)
    box = box * (0.6 + 0.4 * raised[:, None]) * (0.55 + 0.9 * patches)
    box = box * 0.72 * (1 - 0.72 * smoothstep(0.35, 1.0, y))[:, None]

    stone = mix(np.array([0.36, 0.32, 0.29]), np.array([0.56, 0.50, 0.44]), patches)
    stone = stone * (0.8 + 0.4 * grain)
    fibre = fbm3(x * 2.2, y * 34, z * 34, 4)[:, None] + 0.5
    wood = mix(np.array([0.20, 0.105, 0.05]), np.array([0.50, 0.29, 0.15]), fibre)

    # Ceppi: corteccia scura, teste segate con gli anelli, crepe incandescenti.
    bark = mix(np.array([0.13, 0.085, 0.06]), np.array([0.44, 0.30, 0.20]), patches * grain * 1.5)
    ember = np.zeros(len(p))
    nearest = np.full(len(p), 1e3)
    for i, (a, b, radius) in enumerate(LOGS):
        d, along, ring = _log(p, a, b, radius)
        length = np.linalg.norm(np.subtract(b, a))
        mine = d < nearest
        nearest = np.minimum(nearest, d)
        end = mine & ((along < 0.012) | (along > length - 0.012)) & (ring < 0.97)
        rings = 0.72 + 0.28 * np.sin(ring * 26 + 3 * noise3(x * 20, y * 20, z * 20))
        bark = np.where(end[:, None], np.array([0.62, 0.42, 0.25]) * rings[:, None], bark)
        middle = np.exp(-(((along / length - 0.5) / 0.27) ** 4))
        crack = 1 - smoothstep(0.0, 0.085, np.abs(noise3(x * 15 + i, y * 30, z * 30) - 0.5))
        hot = crack * middle * smoothstep(0.30, 0.62, noise3(x * 5 + 9 * i, y * 6, z * 6))
        ember = np.where(mine, np.where(end, 0, hot * 0.9), ember)
        char = mine[:, None] * middle[:, None] * (~end)[:, None]
        bark = mix(bark, bark * np.array([0.42, 0.38, 0.38]), char)
    iron = np.array([0.09, 0.09, 0.10]) * (0.8 + 0.5 * grain)
    ash = np.array([0.34, 0.30, 0.28]) * (0.5 + 0.8 * grain)
    lump = np.abs(noise3(x * 21, y * 21, z * 21) - 0.5) * 2
    coal = (1 - smoothstep(0.05, 0.55, lump)) * smoothstep(0.62, 0.30, np.abs(x)) * smoothstep(
        0.03, 0.14, z)

    glow = np.select([material == BARK, material == EMBER], [ember, coal * 0.95], 0.0)
    layers = np.stack([brick, box, stone, wood, bark, np.broadcast_to(iron, brick.shape), ash])
    return layers[material, np.arange(len(p))], glow


def _shadow(p, target):
    """Quanta luce arriva da `target`, tra 0 e 1, con il bordo sfumato."""
    to = np.array(target, np.float32) - p
    length = np.linalg.norm(to, axis=1)
    to /= length[:, None]
    light, reach = np.ones(len(p)), np.full(len(p), 0.03, np.float32)
    for _ in range(18):
        gap = distance(p + to * reach[:, None], False)[0]
        beyond = reach > length - 0.05
        light = np.minimum(light, np.where(beyond, 1, np.clip(0.35 + 5 * gap / reach, 0, 1)))
        reach += np.clip(gap, 0.02, 0.2)
    return light, to, length


def render():
    w, h = WIDTH * SAMPLES, HEIGHT * SAMPLES
    gx, gy = np.meshgrid(((np.arange(w) + 0.5) / w * 2 - 1) * HALF_VIEW * WIDTH / HEIGHT,
                         (1 - (np.arange(h) + 0.5) / h * 2) * HALF_VIEW)
    rays = np.stack([gx, gy, np.ones_like(gx)], -1).reshape(-1, 3).astype(np.float32)
    rays /= np.linalg.norm(rays, axis=1, keepdims=True)

    travelled = np.full(len(rays), 1.6, np.float32)
    active = np.arange(len(rays))
    for _ in range(110):
        d, _kind = distance(CAMERA + rays[active] * travelled[active, None])
        travelled[active] += d
        active = active[(d > 0.0008) & (travelled[active] < 6)]
        if len(active) == 0:
            break
    p = CAMERA + rays * travelled[:, None]
    _, material = distance(p)
    epsilon = 0.0025
    normal = np.stack([distance(p + epsilon * e)[0] - distance(p - epsilon * e)[0]
                       for e in np.eye(3, dtype=np.float32)], -1)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True) + 1e-9
    p = p + normal * 0.006

    occlusion = np.ones(len(p))
    for step in (0.03, 0.08, 0.18):
        gap = distance(p + normal * step, False)[0] / 0.8
        occlusion -= np.clip(step - gap, 0, step) * 0.40 / step
    occlusion = np.clip(occlusion, 0.15, 1)

    left, total = np.zeros(len(p)), np.zeros(len(p))
    for position, side in LIGHTS:
        visible, to, length = _shadow(p, position)
        # Le fiamme sono grandi: la luce avvolge un po' anche le superfici di taglio.
        facing = np.clip((normal * to).sum(1) * 0.8 + 0.2, 0, 1)
        amount = visible * facing * 0.17 / (length**2 + 0.05)
        total += amount
        left += amount * side
    # La stanza rimanda verso la facciata una parte della luce.
    room = np.array([0.0, 0.35, -2.4]) - p
    distance_room = np.linalg.norm(room, axis=1)
    bounce = np.clip((normal * room).sum(1) / distance_room, 0, 1) * occlusion
    falloff = np.exp(-(((p[:, 1] - 0.55) / 1.15) ** 2) - (p[:, 0] / 1.35) ** 2)
    bounce *= 0.42 * falloff * np.where(p[:, 2] > 0.05, 0.25, 1)
    ambient = 0.05 * occlusion

    color, glow = _color(p, material)
    light = total[:, None] * np.array([1.0, 0.56, 0.24]) * 1.25
    light = light + (bounce + ambient)[:, None] * np.array([1.0, 0.66, 0.40])
    color = color * light * 1.55
    share = (left + (bounce + ambient) * 0.5) / (total + bounce + ambient + 1e-6)

    # La facciata nasconde del tutto le fiamme, il ceppo davanti ne lascia passare un velo.
    near = (material == IRON) & (p[:, 2] < 0.13)
    for i in FRONT_LOGS:
        near |= (material == BARK) & (_log(p, *LOGS[i])[0] < 0.035)
    front = np.where((material == BRICK) | (material == WOOD), 1.0, near * 0.8)

    def shrink(image):
        return image.reshape(HEIGHT, SAMPLES, WIDTH, SAMPLES, -1).mean((1, 3))

    color = shrink(1 - np.exp(-np.clip(color, 0, None) * 1.5)) ** (1 / 1.5)
    return (np.clip(color, 0, 1), *(np.clip(shrink(v)[..., 0], 0, 1)
                                    for v in (share, glow, front)))
