"""Pesci visti di lato, con il muso a sinistra.

Ogni specie è descritta dal profilo del corpo, dalle pinne e da una funzione che
dà il colore. Il volume nasce dalla luce calcolata sulla forma del corpo.
paint() restituisce colore e opacità alle dimensioni finali.
"""

import numpy as np
from PIL import Image, ImageDraw

from noise import blur, curve, mix, noise3, smoothstep

SAMPLES = 8


def rgb(value):
    return np.array([value >> 16 & 255, value >> 8 & 255, value & 255]) / 255


class Canvas:
    """Coordinate in lunghezze del corpo: muso in (0, 0), y verso l'alto."""

    def __init__(self, width, height, scale, origin):
        self.size = (width, height)
        self.scale = scale * SAMPLES
        self.origin = np.array(origin) * SAMPLES
        w, h = width * SAMPLES, height * SAMPLES
        self.x = ((np.arange(w) + 0.5 - self.origin[0]) / self.scale)[None, :].repeat(h, 0)
        self.y = (-(np.arange(h) + 0.5 - self.origin[1]) / self.scale)[:, None].repeat(w, 1)
        self.color = np.zeros((h, w, 3))
        self.alpha = np.zeros((h, w))

    def polygon(self, points):
        """Maschera di un contorno chiuso, addolcito passando per i punti."""
        p = np.array(points, float)
        t = np.arange(len(p) + 1)
        p = np.vstack([p, p[:1]])
        fine = np.linspace(0, len(p) - 1, 240)
        smooth = np.stack([np.interp(fine, t, p[:, i]) for i in (0, 1)], -1)
        for _ in range(5):
            smooth = (np.roll(smooth, 1, 0) + 2 * smooth + np.roll(smooth, -1, 0)) / 4
        pixels = smooth * [self.scale, -self.scale] + self.origin
        image = Image.new("L", self.x.shape[::-1])
        ImageDraw.Draw(image).polygon([tuple(q) for q in pixels], fill=255)
        return np.asarray(image) / 255.0

    def over(self, color, alpha):
        """Sovrappone un colore a ciò che è già disegnato."""
        color = np.broadcast_to(color, self.color.shape)
        a = alpha[..., None]
        total = a + self.alpha[..., None] * (1 - a)
        self.color = np.where(
            total > 0,
            (color * a + self.color * self.alpha[..., None] * (1 - a)) / np.maximum(total, 1e-6),
            color)
        self.alpha = total[..., 0]

    def result(self):
        w, h = self.size
        a = self.alpha.reshape(h, SAMPLES, w, SAMPLES)
        c = (self.color * self.alpha[..., None]).reshape(h, SAMPLES, w, SAMPLES, 3)
        alpha = a.mean((1, 3))
        premultiplied = c.mean((1, 3))
        color = premultiplied / np.maximum(alpha, 1e-6)[..., None]
        # Il colore si estende oltre il bordo: l'interpolazione non lo scurisce.
        weight, spread = alpha.copy(), premultiplied.copy()
        for sigma in (1.0, 3.0, 9.0):
            w2, s2 = blur(weight, sigma), blur(spread, sigma)
            near = (alpha < 0.02) & (w2 > 1e-4) & (color.sum(-1) == 0)
            color[near] = s2[near] / w2[near][:, None]
        return np.clip(color, 0, 1), alpha


def fin(canvas, points, root, color, *, rays=70, opacity=0.9, edge=None, sweep=0.0):
    """Pinna con i raggi che partono da `root`."""
    mask = canvas.polygon(points)
    dx, dy = canvas.x - root[0], canvas.y - root[1]
    angle = np.arctan2(dy, dx + 1e-9) + sweep * np.hypot(dx, dy)
    ray = 0.5 + 0.5 * np.sin(angle * rays * 1.7)
    inside = np.clip(blur(mask, SAMPLES * 0.9) * 2 - 1, 0, 1)
    tone = (0.80 + 0.26 * ray) * (0.86 + 0.14 * noise3(dx * 20, dy * 20, dx * 0))
    shade = np.asarray(color)
    if shade.ndim == 1:
        shade = np.broadcast_to(shade, canvas.color.shape)
    if edge is not None:
        shade = mix(np.asarray(edge), shade, smoothstep(0.55, 0.95, inside)[..., None])
    alpha = mask * mix(0.45, 1.0, ray * 0.22 + 0.78 * inside) * opacity
    canvas.over(np.clip(shade * tone[..., None], 0, 1), alpha)


def body(canvas, top, bottom, length, pattern, *, gloss=0.35, scales=58, belly=0.25):
    """Corpo: profilo, colore, squame e luce dall'alto."""
    x, y = canvas.x, canvas.y
    up, down = curve(top, np.clip(x, 0, length)), curve(bottom, np.clip(x, 0, length))
    half = np.maximum((up - down) / 2, 1e-4)
    v = (y - (up + down) / 2) / half
    mask = ((np.abs(v) < 1) & (x > 0) & (x < length)).astype(float)
    mask = np.clip(blur(mask, SAMPLES * 0.35), 0, 1)

    bulge = np.sqrt(np.clip(1 - np.abs(v) ** 2.3, 0, 1)) * half * 0.62
    bulge = blur(bulge * (mask > 0.5), SAMPLES * 0.9)
    ny, nx = np.gradient(bulge * canvas.scale)
    nz = 1 / np.sqrt(nx**2 + ny**2 + 1)
    nx, ny = -nx * nz, ny * nz  # L'asse y dell'immagine è rovesciato.
    light = np.array([-0.28, 0.72, 0.63])
    diffuse = np.clip(nx * light[0] + ny * light[1] + nz * light[2], 0, 1)
    half_way = (light + [0, 0, 1]) / np.linalg.norm(light + [0, 0, 1])
    shine = np.clip(nx * half_way[0] + ny * half_way[1] + nz * half_way[2], 0, 1) ** 26

    row = np.floor(y * scales * 1.15)
    cx = (x * scales + 0.5 * (row % 2)) % 1 - 0.5
    cy = (y * scales * 1.15) % 1 - 0.5
    scale_tone = 1 - 0.16 * smoothstep(0.30, 0.55, np.hypot(cx + 0.25, cy)) * smoothstep(
        0.24, 0.34, x)
    grain = 0.93 + 0.14 * noise3(x * 60, y * 60, x * 0)
    color = pattern(x, y, v)
    lit = 0.34 + 0.92 * diffuse + belly * np.clip(-v, 0, 1) * 0.5
    color = color * (lit * scale_tone * grain)[..., None]
    color = color + (shine * gloss * scale_tone)[..., None] * np.array([0.92, 1.0, 1.0])
    canvas.over(np.clip(color, 0, 1), mask)
    return mask


def gill(canvas, x0, height, strength=0.35, bend=0.05):
    """Bordo dell'opercolo: un arco scuro con un riflesso accanto."""
    arc = x0 + bend * (1 - (canvas.y / height) ** 2)
    inside = (np.abs(canvas.y) < height * 0.9) * canvas.alpha
    for offset, tone, amount in ((0, 0.0, strength), (0.012, 1.0, strength * 0.35)):
        line = np.exp(-(((canvas.x - arc - offset) / 0.008) ** 2))
        canvas.color = mix(canvas.color, tone, (line * inside * amount)[..., None])


def mouth(canvas, points):
    p = np.array(points) * [canvas.scale, -canvas.scale] + canvas.origin
    image = Image.new("L", canvas.x.shape[::-1])
    ImageDraw.Draw(image).line([tuple(q) for q in p], fill=255, width=int(canvas.scale * 0.011))
    line = blur(np.asarray(image) / 255.0, SAMPLES * 0.15) * canvas.alpha
    canvas.color = mix(canvas.color, canvas.color * 0.25, line[..., None])


def eye(canvas, x, y, radius, iris):
    d = np.hypot(canvas.x - x, canvas.y - y) / radius
    soft = SAMPLES / canvas.scale / radius * 0.5
    disc = 1 - smoothstep(1 - soft, 1 + soft, d)
    socket = np.exp(-(((d - 1.08) / 0.16) ** 2)) * canvas.alpha
    canvas.color = mix(canvas.color, canvas.color * 0.35, socket[..., None])
    tone = np.asarray(iris) * (0.65 + 0.5 * np.clip(d, 0, 1))[..., None]
    tone = mix(tone, np.array([0.01, 0.01, 0.02]), (1 - smoothstep(0.56, 0.68, d))[..., None])
    glint = np.exp(-((np.hypot(canvas.x - x + radius * 0.3, canvas.y - y - radius * 0.36)
                      / (radius * 0.27)) ** 2))
    canvas.over(np.clip(tone + glint[..., None], 0, 1), disc)


def clownfish():
    c = Canvas(96, 56, 78, (4, 29))
    orange, white, black = rgb(0xFF7A12), rgb(0xF6F8FA), rgb(0x0A0806)
    fin(c, [(0.80, 0.07), (0.93, 0.155), (1.10, 0.15), (1.165, 0.06), (1.17, -0.04),
            (1.12, -0.13), (0.95, -0.15), (0.80, -0.07)], (0.70, 0), orange, edge=black, rays=60)
    fin(c, [(0.27, 0.18), (0.33, 0.30), (0.44, 0.315), (0.53, 0.26), (0.60, 0.285), (0.70, 0.28),
            (0.80, 0.19), (0.79, 0.08), (0.5, 0.12)], (0.50, -0.45), orange, edge=black, rays=110)
    fin(c, [(0.55, -0.16), (0.61, -0.29), (0.71, -0.29), (0.79, -0.19), (0.78, -0.08)],
        (0.55, 0.30), orange, edge=black, rays=90)
    fin(c, [(0.30, -0.18), (0.36, -0.33), (0.45, -0.33), (0.47, -0.24), (0.42, -0.15)],
        (0.30, 0.0), orange, edge=black, rays=60)
    top = [(0, 0.0), (0.03, 0.055), (0.10, 0.125), (0.22, 0.195), (0.38, 0.225), (0.55, 0.195),
           (0.72, 0.125), (0.84, 0.080), (0.92, 0.078)]
    bottom = [(0, -0.02), (0.03, -0.06), (0.10, -0.12), (0.22, -0.185), (0.38, -0.215),
              (0.55, -0.185), (0.72, -0.115), (0.84, -0.074), (0.92, -0.075)]

    def pattern(x, y, v):
        color = mix(orange, rgb(0xFFA22B), (np.clip(-v, 0, 1) * 0.6)[..., None])
        color = mix(color, rgb(0xE2520A), (np.clip(v, 0, 1) * 0.55)[..., None])
        for center, half in ((0.265 + 0.10 * y - 0.35 * y * y, 0.042),
                             (0.545 - 0.075 * np.exp(-((y / 0.075) ** 2)), 0.050),
                             (0.855 + 0 * y, 0.022)):
            d = np.abs(x - center)
            color = mix(color, black, (1 - smoothstep(half + 0.012, half + 0.026, d))[..., None])
            color = mix(color, white, (1 - smoothstep(half - 0.006, half + 0.004, d))[..., None])
        return color

    body(c, top, bottom, 0.90, pattern)
    gill(c, 0.215, 0.16, 0.18)
    mouth(c, [(0.0, -0.022), (0.035, -0.034), (0.06, -0.05)])
    eye(c, 0.125, 0.045, 0.037, rgb(0xD8751C))
    fin(c, [(0.36, -0.01), (0.44, 0.075), (0.54, 0.06), (0.565, -0.03), (0.52, -0.12),
            (0.42, -0.12), (0.36, -0.06)], (0.33, -0.03), orange * 1.05, edge=black, rays=34,
        opacity=0.92)
    return c.result()


def blue_tang():
    c = Canvas(96, 60, 76, (4, 30))
    blue, black, yellow = rgb(0x1450E8), rgb(0x05070F), rgb(0xFFD21A)
    tail = mix(black, yellow, smoothstep(0.0, 0.035, 0.115 - np.abs(c.y)
                                         - (c.x - 0.93) * 0.10)[..., None])
    fin(c, [(0.88, 0.045), (0.98, 0.12), (1.17, 0.215), (1.115, 0.08), (1.10, 0.0), (1.115, -0.08),
            (1.17, -0.215), (0.98, -0.12), (0.88, -0.045)], (0.74, 0), tail, rays=60, opacity=0.97)
    ridge = mix(blue * 0.95, black, smoothstep(0.235, 0.262, np.abs(c.y)
                                               + 0.25 * (c.x - 0.5) ** 2)[..., None])
    fin(c, [(0.20, 0.17), (0.26, 0.255), (0.45, 0.305), (0.66, 0.275), (0.83, 0.185), (0.86, 0.10),
            (0.86, 0.04), (0.5, 0.1)], (0.42, -0.9), ridge, rays=230, opacity=0.96)
    fin(c, [(0.36, -0.21), (0.48, -0.295), (0.66, -0.265), (0.83, -0.175), (0.86, -0.10),
            (0.86, -0.04), (0.5, -0.1)], (0.42, 0.9), ridge, rays=230, opacity=0.96)
    top = [(0, 0.0), (0.03, 0.045), (0.09, 0.115), (0.20, 0.200), (0.38, 0.248), (0.56, 0.225),
           (0.74, 0.135), (0.87, 0.052), (0.96, 0.048)]
    bottom = [(0, -0.025), (0.03, -0.06), (0.09, -0.115), (0.20, -0.190), (0.38, -0.238),
              (0.56, -0.215), (0.74, -0.125), (0.87, -0.050), (0.96, -0.048)]

    def pattern(x, y, v):
        color = mix(blue, rgb(0x2C7BFF), (np.clip(0.5 - np.abs(v), 0, 1) * 0.9)[..., None])
        upper = 0.075 + 0.10 * np.sin(np.clip((x - 0.17) / 0.75, 0, 1) * np.pi)
        band = smoothstep(0.0, 0.02, y - upper + 0.05) * smoothstep(0.17, 0.20, x)
        hook = 1 - smoothstep(0.036, 0.052, np.abs(np.hypot((x - 0.52) * 0.72, y - 0.045) - 0.155))
        hook = hook * smoothstep(0.42, 0.47, x + 0.7 * np.clip(y, 0, 1))
        rear = smoothstep(0.66, 0.74, x) * (1 - smoothstep(0.035, 0.06, np.abs(y) - 0.02))
        dark = np.clip(np.maximum(np.maximum(band, hook), rear), 0, 1)
        color = mix(color, black, (dark * 0.97)[..., None])
        spine = smoothstep(0, 0.02, 0.035 - np.abs(y) + (x - 0.90) * 0.4) * smoothstep(
            0.80, 0.86, x)
        return mix(color, yellow, spine[..., None])

    body(c, top, bottom, 0.94, pattern, gloss=0.30, scales=80)
    gill(c, 0.195, 0.14, 0.4)
    mouth(c, [(0.0, -0.02), (0.03, -0.028)])
    eye(c, 0.125, 0.062, 0.028, rgb(0x3A3520))
    fin(c, [(0.25, 0.0), (0.33, 0.055), (0.43, 0.03), (0.42, -0.045), (0.33, -0.085),
            (0.26, -0.05)], (0.21, -0.01), mix(
            blue, yellow, smoothstep(0.34, 0.40, c.x)[..., None]),
        rays=34, opacity=0.9)
    return c.result()


def yellow_tang():
    c = Canvas(88, 74, 70, (4, 38))
    yellow = rgb(0xFFDA14)
    fin(c, [(0.90, 0.04), (0.99, 0.12), (1.15, 0.19), (1.12, 0.07), (1.115, 0.0), (1.12, -0.07),
            (1.15, -0.19), (0.99, -0.12), (0.90, -0.04)], (0.76, 0), yellow, rays=60)
    fin(c, [(0.24, 0.20), (0.27, 0.34), (0.40, 0.44), (0.60, 0.455), (0.78, 0.38), (0.86, 0.25),
            (0.87, 0.08), (0.5, 0.1)], (0.30, -0.75), yellow * 0.98, rays=170)
    fin(c, [(0.40, -0.24), (0.50, -0.38), (0.66, -0.41), (0.80, -0.34), (0.86, -0.22),
            (0.87, -0.08), (0.5, -0.1)], (0.36, 0.7), yellow * 0.96, rays=170)
    top = [(0, -0.05), (0.03, -0.015), (0.10, 0.055), (0.20, 0.180), (0.36, 0.285), (0.55, 0.280),
           (0.74, 0.175), (0.88, 0.052), (0.97, 0.046)]
    bottom = [(0, -0.085), (0.03, -0.105), (0.10, -0.135), (0.20, -0.205), (0.36, -0.275),
              (0.55, -0.265), (0.74, -0.165), (0.88, -0.050), (0.97, -0.046)]

    def pattern(x, y, v):
        color = mix(yellow, rgb(0xFFEE55), (np.clip(0.6 - np.abs(v), 0, 1) * 0.7)[..., None])
        color = mix(color, rgb(0xF0A800), (np.clip(np.abs(v) - 0.55, 0, 1) * 0.9)[..., None])
        spine = (1 - smoothstep(0.012, 0.018, np.abs(y))) * smoothstep(0.80, 0.82, x) * (
            1 - smoothstep(0.89, 0.91, x))
        return mix(color, np.ones(3), spine[..., None])

    body(c, top, bottom, 0.95, pattern, gloss=0.22, scales=85)
    gill(c, 0.235, 0.18, 0.22)
    mouth(c, [(0.0, -0.068), (0.025, -0.072)])
    eye(c, 0.185, 0.075, 0.032, rgb(0xC79A10))
    fin(c, [(0.30, -0.01), (0.38, 0.055), (0.48, 0.03), (0.47, -0.05), (0.38, -0.10),
            (0.31, -0.06)], (0.26, -0.02), yellow * 1.02, rays=34, opacity=0.85)
    return c.result()


def moorish_idol():
    c = Canvas(96, 100, 68, (4, 63))
    white, black, yellow = rgb(0xF4F3EA), rgb(0x0B0A0A), rgb(0xFFD029)
    fin(c, [(0.93, 0.05), (1.02, 0.12), (1.13, 0.16), (1.10, 0.0), (1.13, -0.16), (1.02, -0.12),
            (0.93, -0.05)], (0.78, 0), mix(black, white, smoothstep(1.085, 1.10, c.x)[..., None]),
        rays=60, opacity=0.97)

    def bands(x):
        color = mix(white, yellow, (smoothstep(0.42, 0.62, x) * 0.85)[..., None])
        for start, end in ((0.155, 0.40), (0.72, 0.89)):
            stripe = smoothstep(start, start + 0.012, x) * (1 - smoothstep(end - 0.012, end, x))
            color = mix(color, black, stripe[..., None])
        return color

    slant = c.x - 0.10 * np.abs(c.y)
    fin(c, [(0.28, 0.24), (0.34, 0.44), (0.44, 0.66), (0.62, 0.82), (0.86, 0.89), (1.18, 0.87),
            (0.88, 0.83), (0.68, 0.70), (0.60, 0.52), (0.72, 0.38), (0.90, 0.24), (0.93, 0.06),
            (0.5, 0.1)], (0.25, -0.5),
        mix(bands(slant), white, smoothstep(0.42, 0.52, c.y)[..., None]), rays=110)
    fin(c, [(0.42, -0.26), (0.56, -0.42), (0.72, -0.47), (0.82, -0.36), (0.92, -0.18),
            (0.93, -0.06), (0.5, -0.1)], (0.35, 0.6), bands(slant), rays=130)
    top = [(0, -0.055), (0.05, -0.035), (0.12, 0.02), (0.20, 0.155), (0.32, 0.285), (0.50, 0.325),
           (0.72, 0.225), (0.90, 0.062), (0.98, 0.055)]
    bottom = [(0, -0.085), (0.05, -0.10), (0.12, -0.135), (0.20, -0.215), (0.32, -0.295),
              (0.50, -0.320), (0.72, -0.215), (0.90, -0.060), (0.98, -0.055)]

    def pattern(x, y, v):
        color = bands(x - 0.10 * np.abs(y))
        saddle = (1 - smoothstep(0.0, 0.014, np.abs(y + 0.02 + (x - 0.08) * 0.1) - 0.012
                                 + np.abs(x - 0.08) * 0.35))
        return mix(color, rgb(0xFF8A1E), saddle[..., None])

    body(c, top, bottom, 0.965, pattern, gloss=0.28, scales=85)
    mouth(c, [(0.0, -0.07), (0.025, -0.074)])
    eye(c, 0.205, 0.075, 0.030, rgb(0x5A3A18))
    fin(c, [(0.33, -0.02), (0.41, 0.04), (0.49, 0.01), (0.47, -0.07), (0.39, -0.10),
            (0.33, -0.07)], (0.29, -0.03), white * 0.8, rays=34, opacity=0.6)
    return c.result()


def royal_gramma():
    c = Canvas(64, 34, 52, (3, 17))
    purple, yellow = rgb(0x9A1FD0), rgb(0xFFC81E)

    def blend(x, y):
        dots = noise3(x * 26, y * 26, x * 0) - 0.5
        return mix(purple, yellow, smoothstep(0.40, 0.62, x + dots * 0.25)[..., None])

    tone = blend(c.x, c.y)
    fin(c, [(0.84, 0.05), (0.95, 0.12), (1.13, 0.14), (1.09, 0.0), (1.13, -0.14), (0.95, -0.12),
            (0.84, -0.05)], (0.70, 0), tone, rays=50)
    fin(c, [(0.26, 0.11), (0.32, 0.21), (0.55, 0.225), (0.78, 0.215), (0.86, 0.13), (0.80, 0.05),
            (0.5, 0.05)], (0.4, -0.6), tone, rays=110)
    fin(c, [(0.50, -0.10), (0.58, -0.20), (0.74, -0.20), (0.82, -0.12), (0.80, -0.05)],
        (0.45, 0.4), tone, rays=90)
    fin(c, [(0.28, -0.11), (0.38, -0.20), (0.50, -0.23), (0.42, -0.12)], (0.26, 0), purple, rays=50)
    top = [(0, 0.0), (0.03, 0.04), (0.12, 0.095), (0.28, 0.135), (0.45, 0.135), (0.65, 0.10),
           (0.82, 0.065), (0.92, 0.062)]
    bottom = [(0, -0.02), (0.03, -0.05), (0.12, -0.095), (0.28, -0.13), (0.45, -0.13),
              (0.65, -0.09), (0.82, -0.060), (0.92, -0.060)]
    body(c, top, bottom, 0.90, lambda x, y, v: blend(x, y), gloss=0.3, scales=50)
    gill(c, 0.23, 0.11, 0.3)
    mouth(c, [(0.0, -0.02), (0.05, -0.045)])
    eye(c, 0.115, 0.030, 0.036, rgb(0xB8A030))
    return c.result()


def chromis():
    c = Canvas(48, 26, 38, (3, 13))
    green, blue = rgb(0x6FE8C8), rgb(0x3FA8E8)
    fin(c, [(0.84, 0.05), (0.96, 0.13), (1.15, 0.21), (1.02, 0.0), (1.15, -0.21), (0.96, -0.13),
            (0.84, -0.05)], (0.70, 0), blue, rays=40, opacity=0.85)
    fin(c, [(0.28, 0.13), (0.38, 0.25), (0.60, 0.22), (0.78, 0.16), (0.80, 0.05), (0.5, 0.05)],
        (0.4, -0.6), green * 0.9, rays=80, opacity=0.8)
    fin(c, [(0.50, -0.12), (0.62, -0.23), (0.76, -0.16), (0.80, -0.05)], (0.45, 0.4), green * 0.9,
        rays=70, opacity=0.8)
    top = [(0, 0.0), (0.04, 0.055), (0.14, 0.125), (0.32, 0.175), (0.50, 0.155), (0.70, 0.09),
           (0.84, 0.050), (0.93, 0.050)]
    bottom = [(0, -0.02), (0.04, -0.06), (0.14, -0.125), (0.32, -0.170), (0.50, -0.150),
              (0.70, -0.085), (0.84, -0.048), (0.93, -0.050)]

    def pattern(x, y, v):
        color = mix(green, blue, smoothstep(0.0, 0.9, v)[..., None])
        return mix(color, rgb(0xE8FFF4), (np.clip(-v, 0, 1) * 0.6)[..., None])

    body(c, top, bottom, 0.91, pattern, gloss=0.55, scales=34)
    eye(c, 0.115, 0.030, 0.045, rgb(0x90C0C8))
    return c.result()


SPECIES = {
    "Clownfish": clownfish,
    "BlueTang": blue_tang,
    "YellowTang": yellow_tang,
    "MoorishIdol": moorish_idol,
    "RoyalGramma": royal_gramma,
    "Chromis": chromis,
}
