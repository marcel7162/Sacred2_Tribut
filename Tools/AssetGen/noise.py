"""Tileable noise helpers shared by the asset generators (numpy only)."""
from __future__ import annotations

import numpy as np


def periodic_noise(n: int, beta: float, rng: np.random.Generator, low: float = 1.0, high: float = 1e9,
                   aspect: tuple[float, float] = (1.0, 1.0)) -> np.ndarray:
    """Seamlessly tiling fractal noise (FFT synthesis is periodic by construction), range [-1, 1].

    aspect stretches the spectrum: (1, 8) gives features elongated along X (wood grain, straw)."""
    fx = np.fft.fftfreq(n)[None, :] * n * aspect[0]
    fy = np.fft.fftfreq(n)[:, None] * n * aspect[1]
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = f ** (-beta / 2.0)
    amp[(f < low) | (f > high)] = 0.0
    amp[0, 0] = 0.0
    phase = rng.uniform(0, 2 * np.pi, (n, n))
    field = np.real(np.fft.ifft2(amp * np.exp(1j * phase)))
    field -= field.mean()
    return (field / (np.abs(field).max() + 1e-9)).astype(np.float32)


def voronoi(n: int, count: int, rng: np.random.Generator, jitter: float = 1.0):
    """Tileable Voronoi: returns (F1 distance, F2 distance, cell id), distances in pixels."""
    gx = int(np.ceil(np.sqrt(count)))
    cell = n / gx
    pts = []
    for j in range(gx):
        for i in range(gx):
            pts.append(((i + 0.5 + rng.uniform(-0.5, 0.5) * jitter) * cell, (j + 0.5 + rng.uniform(-0.5, 0.5) * jitter) * cell))
    pts = np.array(pts, dtype=np.float32)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    f1 = np.full((n, n), 1e9, np.float32)
    f2 = np.full((n, n), 1e9, np.float32)
    ids = np.zeros((n, n), np.int32)
    for k, (px, py) in enumerate(pts):
        dx = np.abs(xx - px)
        dx = np.minimum(dx, n - dx)
        dy = np.abs(yy - py)
        dy = np.minimum(dy, n - dy)
        d = np.sqrt(dx * dx + dy * dy)
        closer = d < f1
        f2 = np.where(closer, f1, np.minimum(f2, d))
        ids = np.where(closer, k, ids)
        f1 = np.where(closer, d, f1)
    return f1, f2, ids


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def normal_from_height(h: np.ndarray, strength: float) -> np.ndarray:
    """Tangent-space normal map (DirectX/Unreal convention: green = -Y) from a tileable height field."""
    dx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5 * strength
    dy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * 0.5 * strength
    nx, ny, nz = -dx, dy, np.ones_like(h)
    length = np.sqrt(nx * nx + ny * ny + nz * nz)
    return np.dstack([nx / length, ny / length, nz / length])


def ambient_occlusion(h: np.ndarray, radius: int = 6) -> np.ndarray:
    """Cheap cavity AO: how far a texel sits below its blurred neighbourhood."""
    blurred = h.copy()
    for axis in (0, 1):
        acc = np.zeros_like(h)
        for o in range(-radius, radius + 1):
            acc += np.roll(blurred, o, axis=axis)
        blurred = acc / (2 * radius + 1)
    cavity = np.clip((blurred - h) * 4.0, 0, 1)
    return 1.0 - cavity * 0.8
