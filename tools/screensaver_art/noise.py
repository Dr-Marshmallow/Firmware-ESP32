"""Funzioni di base condivise: rumore, sfocatura e curve."""

import numpy as np

_table = np.random.default_rng(7).random((32, 32, 32)).astype(np.float32)


def noise3(x, y, z):
    """Rumore di valore 3D in 0..1."""
    xi, yi, zi = np.floor(x), np.floor(y), np.floor(z)
    fx, fy, fz = x - xi, y - yi, z - zi
    fx, fy, fz = (f * f * (3 - 2 * f) for f in (fx, fy, fz))
    x0, y0, z0 = (a.astype(np.int32) & 31 for a in (xi, yi, zi))
    x1, y1, z1 = (x0 + 1) & 31, (y0 + 1) & 31, (z0 + 1) & 31

    def edge(yy, zz):
        a = _table[x0, yy, zz]
        return a + (_table[x1, yy, zz] - a) * fx

    near = edge(y0, z0) * (1 - fy) + edge(y1, z0) * fy
    far = edge(y0, z1) * (1 - fy) + edge(y1, z1) * fy
    return near + (far - near) * fz


def fbm3(x, y, z, octaves):
    """Somma di ottave di rumore, circa in -0.5..0.5."""
    total, amplitude = 0.0, 0.5
    for i in range(octaves):
        total = total + amplitude * (noise3(x + 11.3 * i, y + 5.7 * i, z + 3.1 * i) - 0.5)
        x, y, z, amplitude = x * 2.03, y * 2.03, z * 2.03, amplitude * 0.5
    return total * 1.1


def blur(image, sigma):
    """Sfocatura gaussiana sui primi due assi."""
    radius = max(1, int(sigma * 3))
    kernel = np.exp(-0.5 * (np.arange(-radius, radius + 1) / sigma) ** 2)
    kernel /= kernel.sum()
    for axis in (0, 1):
        pad = [(0, 0)] * image.ndim
        pad[axis] = (radius, radius)
        padded = np.pad(image, pad, mode="edge")
        out = np.zeros(image.shape, np.float32)
        for i, weight in enumerate(kernel):
            window = [slice(None)] * image.ndim
            window[axis] = slice(i, i + image.shape[axis])
            out += weight * padded[tuple(window)]
        image = out
    return image


def smoothstep(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * t


def curve(points, x):
    """Curva di Catmull-Rom per i punti (x, y), con x crescenti."""
    px, py = (np.array(v, float) for v in zip(*points))
    slope = np.gradient(py, px)
    i = np.clip(np.searchsorted(px, x) - 1, 0, len(px) - 2)
    h = px[i + 1] - px[i]
    t = np.clip((x - px[i]) / h, 0, 1)
    return (
        (2 * t**3 - 3 * t**2 + 1) * py[i]
        + (t**3 - 2 * t**2 + t) * h * slope[i]
        + (-2 * t**3 + 3 * t**2) * py[i + 1]
        + (t**3 - t**2) * h * slope[i + 1]
    )
