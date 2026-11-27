#!/usr/bin/env python3
"""
Ancient Realms - region generator ("Die gruenen Lande" + borders of the old forest and highlands).

Produces everything Unreal needs to build the first open-world region:
  heightmap.png            16-bit grayscale, Landscape "Import from file"
  layers/<Layer>.png       8-bit weightmaps (Grass, Meadow, ForestFloor, Rock, Snow, Sand, Mud, Road)
  forest_density.png       8-bit density for PCG forest graphs
  layout.json              world-space data: village site, roads, river, lake, POIs, region boxes,
                           landscape import settings (scale, location)
  preview.png              shaded, colored overview map

Geography (north = top of the image = -Y in Unreal):
  north   : Hochgebirge  - ridged mountains up to ~700 m with snow caps and a pass
  west    : Alter Wald   - hilly, densely forested
  center  : Gruene Lande - rolling plains and meadows, the first village
  south   : a lake fed by a river that comes down from the mountains
Only numpy + Pillow are required.
"""

from __future__ import annotations

import argparse
import heapq
import json
import math
import os
from dataclasses import dataclass

import numpy as np
from PIL import Image

# ----------------------------------------------------------------------------------------------
# Noise
# ----------------------------------------------------------------------------------------------


def spectral_noise(n: int, beta: float, rng: np.random.Generator, low_cut: float = 0.0, high_cut: float = 1e9) -> np.ndarray:
    """Fractal noise by spectral synthesis: amplitude ~ 1/f^(beta/2). Result normalized to [-1, 1]."""
    size = 1 << (n - 1).bit_length()
    fx = np.fft.fftfreq(size)[None, :]
    fy = np.fft.fftfreq(size)[:, None]
    f = np.sqrt(fx * fx + fy * fy) * size
    f[0, 0] = 1.0
    amp = f ** (-beta / 2.0)
    amp[(f < low_cut) | (f > high_cut)] = 0.0
    amp[0, 0] = 0.0
    phase = rng.uniform(0, 2 * np.pi, (size, size))
    spectrum = amp * (np.cos(phase) + 1j * np.sin(phase))
    field = np.real(np.fft.ifft2(spectrum))[:n, :n]
    field -= field.mean()
    field /= np.abs(field).max() + 1e-9
    return field.astype(np.float32)


def smoothstep(e0: float, e1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def bilinear_sample(img: np.ndarray, x: np.ndarray, y: np.ndarray) -> np.ndarray:
    h, w = img.shape
    x = np.clip(x, 0, w - 1.001)
    y = np.clip(y, 0, h - 1.001)
    x0 = x.astype(np.int32)
    y0 = y.astype(np.int32)
    fx = x - x0
    fy = y - y0
    a = img[y0, x0]
    b = img[y0, x0 + 1]
    c = img[y0 + 1, x0]
    d = img[y0 + 1, x0 + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def resize(img: np.ndarray, size: int) -> np.ndarray:
    h, w = img.shape
    ys = np.linspace(0, h - 1, size, dtype=np.float32)
    xs = np.linspace(0, w - 1, size, dtype=np.float32)
    gx, gy = np.meshgrid(xs, ys)
    return bilinear_sample(img, gx, gy).astype(np.float32)


def box_blur(img: np.ndarray, radius: int) -> np.ndarray:
    """Separable box blur via cumulative sums (edge-clamped)."""
    if radius <= 0:
        return img
    out = img
    for axis in (0, 1):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (radius + 1, radius)
        p = np.pad(out, pad, mode="edge")
        c = np.cumsum(p, axis=axis, dtype=np.float64)
        if axis == 0:
            out = (c[2 * radius + 1:, :] - c[:-2 * radius - 1, :]) / (2 * radius + 1)
        else:
            out = (c[:, 2 * radius + 1:] - c[:, :-2 * radius - 1]) / (2 * radius + 1)
    return out.astype(np.float32)


def slope_degrees(h: np.ndarray, cell: float) -> np.ndarray:
    gy, gx = np.gradient(h, cell)
    return np.degrees(np.arctan(np.sqrt(gx * gx + gy * gy))).astype(np.float32)


# ----------------------------------------------------------------------------------------------
# Paths
# ----------------------------------------------------------------------------------------------


def astar(cost: np.ndarray, start: tuple[int, int], goal: tuple[int, int], height: np.ndarray | None = None,
          slope_weight: float = 0.0, cell: float = 1.0) -> list[tuple[int, int]]:
    """8-connected A* on a cost grid. Optional height adds a penalty for climbing (roads)."""
    h, w = cost.shape
    sy, sx = start
    gy, gx = goal
    open_heap = [(0.0, sy, sx)]
    g = np.full(cost.shape, np.inf, dtype=np.float64)
    g[sy, sx] = 0.0
    parent = -np.ones((h, w, 2), dtype=np.int32)
    closed = np.zeros(cost.shape, dtype=bool)
    min_cost = float(cost.min())
    steps = [(-1, -1, 1.414), (-1, 0, 1.0), (-1, 1, 1.414), (0, -1, 1.0), (0, 1, 1.0), (1, -1, 1.414), (1, 0, 1.0), (1, 1, 1.414)]
    while open_heap:
        _, y, x = heapq.heappop(open_heap)
        if closed[y, x]:
            continue
        closed[y, x] = True
        if (y, x) == (gy, gx):
            break
        for dy, dx, dist in steps:
            ny, nx = y + dy, x + dx
            if ny < 0 or nx < 0 or ny >= h or nx >= w or closed[ny, nx]:
                continue
            step = dist * 0.5 * (cost[y, x] + cost[ny, nx])
            if height is not None and slope_weight > 0:
                grade = abs(height[ny, nx] - height[y, x]) / (dist * cell)
                step += dist * slope_weight * grade * grade * 100.0
            ng = g[y, x] + step
            if ng < g[ny, nx]:
                g[ny, nx] = ng
                parent[ny, nx] = (y, x)
                heur = math.hypot(ny - gy, nx - gx) * min_cost
                heapq.heappush(open_heap, (ng + heur, ny, nx))
    path = []
    y, x = gy, gx
    if not closed[gy, gx]:
        return path
    while (y, x) != (sy, sx):
        path.append((y, x))
        y, x = parent[y, x]
    path.append((sy, sx))
    path.reverse()
    return path


def chaikin(points: np.ndarray, iterations: int = 3) -> np.ndarray:
    pts = points
    for _ in range(iterations):
        if len(pts) < 3:
            return pts
        q = 0.75 * pts[:-1] + 0.25 * pts[1:]
        r = 0.25 * pts[:-1] + 0.75 * pts[1:]
        mid = np.empty((len(q) * 2, 2), dtype=pts.dtype)
        mid[0::2] = q
        mid[1::2] = r
        pts = np.vstack([pts[:1], mid, pts[-1:]])
    return pts


def simplify(points: np.ndarray, min_spacing: float) -> np.ndarray:
    out = [points[0]]
    for p in points[1:-1]:
        if np.linalg.norm(p - out[-1]) >= min_spacing:
            out.append(p)
    out.append(points[-1])
    return np.array(out)


def distance_to_polyline(n: int, pts: np.ndarray, grid: int, max_dist_px: float | None = None) -> np.ndarray:
    """Distance (in output pixels) from each cell of an n x n map to the polyline (pixel coords).

    Evaluated on a coarse grid and upsampled. Each segment only updates cells inside its bounding
    box grown by max_dist_px; farther cells keep the cap value, which is all callers need.
    """
    scale = n / grid
    cap = float(max_dist_px if max_dist_px is not None else n)
    pts = simplify(pts, scale * 3.0)
    best = np.full((grid, grid), cap, dtype=np.float32)
    pad = int(math.ceil(cap / scale)) + 1
    for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
        x0 = max(int(min(ax, bx) / scale) - pad, 0)
        x1 = min(int(max(ax, bx) / scale) + pad + 1, grid)
        y0 = max(int(min(ay, by) / scale) - pad, 0)
        y1 = min(int(max(ay, by) / scale) + pad + 1, grid)
        if x0 >= x1 or y0 >= y1:
            continue
        ys, xs = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        px = (xs + 0.5) * scale
        py = (ys + 0.5) * scale
        abx, aby = bx - ax, by - ay
        l2 = max(abx * abx + aby * aby, 1e-6)
        t = np.clip(((px - ax) * abx + (py - ay) * aby) / l2, 0.0, 1.0)
        dx = px - (ax + t * abx)
        dy = py - (ay + t * aby)
        window = best[y0:y1, x0:x1]
        np.minimum(window, np.sqrt(dx * dx + dy * dy), out=window)
    return resize(best, n)


def nearest_index_along(pts: np.ndarray, n: int, grid: int) -> np.ndarray:
    """For each cell, the parameter (0..1) of the closest polyline vertex (coarse, for bed heights)."""
    scale = n / grid
    ys, xs = np.mgrid[0:grid, 0:grid].astype(np.float32)
    px = (xs + 0.5) * scale
    py = (ys + 0.5) * scale
    best = np.full((grid, grid), np.inf, dtype=np.float32)
    idx = np.zeros((grid, grid), dtype=np.float32)
    for i, (x, y) in enumerate(pts):
        d = (px - x) ** 2 + (py - y) ** 2
        mask = d < best
        best[mask] = d[mask]
        idx[mask] = i
    return resize(idx / max(len(pts) - 1, 1), n)


def meander_polyline(pts: np.ndarray, flatness: np.ndarray, rng: np.random.Generator, m: float) -> np.ndarray:
    """Displaces a river polyline sideways with varying-wavelength sines.

    Rivers meander strongly in flat land and run straight in steep terrain, so the amplitude is
    scaled by the flatness mask sampled along the path. The spring and the mouth stay fixed.
    """
    dense = simplify(pts, 4.0 / m)
    seg = np.diff(dense, axis=0)
    length = np.concatenate([[0.0], np.cumsum(np.linalg.norm(seg, axis=1))])
    tangent = np.gradient(dense, axis=0)
    tangent /= np.linalg.norm(tangent, axis=1, keepdims=True) + 1e-6
    normal = np.stack([-tangent[:, 1], tangent[:, 0]], axis=1)
    flat = np.clip(bilinear_sample(flatness.astype(np.float32), dense[:, 0], dense[:, 1]), 0.0, 1.0)
    offset = np.zeros(len(dense))
    for wavelength_m, amplitude_m in ((520.0, 75.0), (230.0, 28.0)):
        wl = wavelength_m / m
        phase = rng.uniform(0, 2 * np.pi)
        warp = np.sin(length / (wl * 3.1) + rng.uniform(0, 6.0)) * 0.6
        offset += (amplitude_m / m) * np.sin(2 * np.pi * length / wl * (1.0 + 0.25 * warp) + phase)
    ends = np.clip(np.minimum(length, length[-1] - length) / (300.0 / m), 0.0, 1.0)
    offset *= flat ** 1.5 * ends
    return chaikin(dense + normal * offset[:, None], 2)


def scatter_vegetation(s, rng, height, slope, forest_density, layers, mountain_mask, plains_mask,
                       road_d, dist_v, water_dist, snowline, village_r, frame, cell_m: float = 256.0) -> None:
    """Writes vegetation.json: per World-Partition-sized cell the instances of each generated mesh.

    Trees use a jittered grid (natural, non-repeating spacing) thinned by the forest density;
    species follow the region (broadleaf in the old forest and copses, pines towards the mountains),
    bushes form the forest edge, rocks follow the Rock layer and slopes, cliffs the steepest faces.
    """
    print("[+] vegetation scatter")
    n = height.shape[0]
    m = s.meters_per_px
    loc_x, loc_y, xy = frame
    cells: dict[tuple[int, int], dict[str, list]] = {}

    def emit(mesh, px, py, scale_range, yaw_random=True, sink=0.0, tilt=0.0):
        if len(px) == 0:
            return
        hz = bilinear_sample(height, px, py) - sink
        sc = rng.uniform(scale_range[0], scale_range[1], len(px))
        yaw = rng.uniform(0, 360, len(px)) if yaw_random else np.zeros(len(px))
        wx = loc_x + px * xy
        wy = loc_y + py * xy
        cx = ((px * m) // cell_m).astype(int)
        cy = ((py * m) // cell_m).astype(int)
        for i in range(len(px)):
            key = (int(cx[i]), int(cy[i]))
            cells.setdefault(key, {}).setdefault(mesh, []).append(
                [round(float(wx[i]), 1), round(float(wy[i]), 1), round(float(hz[i]) * 100.0, 1), round(float(yaw[i]), 1), round(float(sc[i]), 3)])

    def jittered(spacing_m):
        step = spacing_m / m
        g = np.arange(step * 0.5, n - 1, step)
        gx, gy = np.meshgrid(g, g)
        gx = gx + rng.uniform(-0.45, 0.45, gx.shape) * step
        gy = gy + rng.uniform(-0.45, 0.45, gy.shape) * step
        gx, gy = np.clip(gx.ravel(), 0, n - 1.01), np.clip(gy.ravel(), 0, n - 1.01)
        return gx.astype(np.float32), gy.astype(np.float32)

    def sample(field, gx, gy):
        return bilinear_sample(field.astype(np.float32), gx, gy)

    # --- trees --------------------------------------------------------------------------
    gx, gy = jittered(7.0)
    dens = sample(forest_density, gx, gy)
    keep = rng.random(len(gx)) < dens * 0.85
    gx, gy = gx[keep], gy[keep]
    alpine = sample(mountain_mask, gx, gy) + smoothstep(240, 420, sample(height, gx, gy))
    pick = rng.random(len(gx))
    pine = pick < np.clip(alpine * 0.9 + 0.08, 0, 0.97)
    dead = (~pine) & (pick > 0.985)
    broad = ~(pine | dead)
    which = rng.random(len(gx))
    emit("SM_Pine_01", gx[pine & (which < 0.55)], gy[pine & (which < 0.55)], (0.75, 1.2), sink=0.3)
    emit("SM_Pine_02", gx[pine & (which >= 0.55)], gy[pine & (which >= 0.55)], (0.8, 1.25), sink=0.3)
    emit("SM_Oak_01", gx[broad & (which < 0.35)], gy[broad & (which < 0.35)], (0.8, 1.2), sink=0.3)
    emit("SM_Oak_02", gx[broad & (which >= 0.35) & (which < 0.65)], gy[broad & (which >= 0.35) & (which < 0.65)], (0.8, 1.25), sink=0.3)
    emit("SM_Beech_01", gx[broad & (which >= 0.65)], gy[broad & (which >= 0.65)], (0.75, 1.15), sink=0.3)
    emit("SM_DeadTree_01", gx[dead], gy[dead], (0.8, 1.3), sink=0.2)

    # Solitary trees in the open land make the plains read as countryside, not lawn.
    gx, gy = jittered(45.0)
    ok = (sample(plains_mask, gx, gy) > 0.5) & (sample(road_d, gx, gy) > 12) & (sample(dist_v, gx, gy) * m > village_r * m * 1.1) \
        & (sample(water_dist, gx, gy) > 10) & (rng.random(len(gx)) < 0.18)
    emit("SM_Oak_01", gx[ok], gy[ok], (1.0, 1.4), sink=0.3)

    # --- bushes: forest edges and hedgerows ----------------------------------------------
    gx, gy = jittered(5.0)
    d = sample(forest_density, gx, gy)
    edge = np.exp(-((d - 0.35) / 0.18) ** 2)
    ok = (rng.random(len(gx)) < edge * 0.5) & (sample(road_d, gx, gy) > 4) & (sample(water_dist, gx, gy) > 2) \
        & (sample(slope, gx, gy) < 35)
    which = rng.random(ok.sum())
    bx, by = gx[ok], gy[ok]
    emit("SM_Bush_01", bx[which < 0.5], by[which < 0.5], (0.7, 1.3), sink=0.1)
    emit("SM_Bush_02", bx[which >= 0.5], by[which >= 0.5], (0.6, 1.1), sink=0.1)

    # --- rocks ---------------------------------------------------------------------------
    gx, gy = jittered(9.0)
    rocky = sample(layers["Rock"], gx, gy)
    sl = sample(slope, gx, gy)
    base_chance = rocky * 0.35 + (sample(forest_density, gx, gy) > 0.4) * 0.03 + 0.004
    ok = (rng.random(len(gx)) < base_chance) & (sample(road_d, gx, gy) > 5) & (sample(water_dist, gx, gy) > 1) \
        & (sample(dist_v, gx, gy) * m > village_r * m * 0.9)
    rx, ry = gx[ok], gy[ok]
    kind = rng.integers(0, 4, len(rx))
    for k in range(4):
        emit(f"SM_Rock_{k + 1:02d}", rx[kind == k], ry[kind == k], (0.6, 1.6), sink=0.2)
    gx, gy = jittered(40.0)
    ok = (sample(slope, gx, gy) > 24) & (rng.random(len(gx)) < 0.35) & (sample(water_dist, gx, gy) > 3)
    emit("SM_Boulder_01", gx[ok], gy[ok], (0.6, 1.4), sink=1.0)
    ok = (sample(slope, gx, gy) > 40) & (rng.random(len(gx)) < 0.5)
    emit("SM_Cliff_01", gx[ok], gy[ok], (0.7, 1.5), sink=3.0)

    total = {}
    for layers_ in cells.values():
        for mesh, inst in layers_.items():
            total[mesh] = total.get(mesh, 0) + len(inst)
    out = {
        "cell_size_cm": cell_m * 100.0,
        "cells": [{"index": [k[0], k[1]],
                   "center": [loc_x + (k[0] + 0.5) * cell_m * 100.0, loc_y + (k[1] + 0.5) * cell_m * 100.0],
                   "layers": v} for k, v in sorted(cells.items())],
        "totals": total,
    }
    with open(os.path.join(s.out, "vegetation.json"), "w", encoding="utf-8") as f:
        json.dump(out, f, separators=(",", ":"))
    print("    " + ", ".join(f"{k}: {v}" for k, v in sorted(total.items())))


# ----------------------------------------------------------------------------------------------
# Generator
# ----------------------------------------------------------------------------------------------


@dataclass
class Settings:
    size: int
    seed: int
    meters_per_px: float
    out: str
    erosion: int


def generate(s: Settings) -> None:
    n = s.size
    m = s.meters_per_px
    rng = np.random.default_rng(s.seed)
    os.makedirs(os.path.join(s.out, "layers"), exist_ok=True)
    print(f"[1/9] noise fields ({n}x{n}, {n * m / 1000:.1f} km)")

    v, u = np.mgrid[0:n, 0:n].astype(np.float32) / (n - 1)  # u = x (east), v = y (south)

    # Frequencies are given in cycles per map; high cuts keep the terrain free of meter-scale noise.
    warp_x = spectral_noise(n, 3.2, rng, high_cut=40) * 0.07
    warp_y = spectral_noise(n, 3.2, rng, high_cut=40) * 0.07
    wu = u + warp_x
    wv = v + warp_y

    # --- region masks --------------------------------------------------------------------
    border_noise = spectral_noise(n, 2.6, rng, high_cut=60) * 0.11
    mountain_mask = smoothstep(0.36, 0.08, wv + border_noise)              # north
    forest_mask = smoothstep(0.42, 0.12, wu + border_noise * 0.8) * (1 - mountain_mask * 0.7)  # west
    plains_mask = np.clip(1.0 - mountain_mask - forest_mask * 0.6, 0.0, 1.0)

    # --- height components (meters) ------------------------------------------------------
    print("[2/9] terrain shapes")
    rolling = spectral_noise(n, 2.6, rng, high_cut=120) * 0.5 + 0.5
    detail = spectral_noise(n, 2.0, rng, low_cut=40, high_cut=500)
    ridges = np.zeros_like(u)
    # Ridged multifractal: a few large massifs carry most of the height, finer ridges add rock detail.
    for beta, lo, hi, weight in ((3.2, 2, 18, 1.0), (2.8, 6, 60, 0.32), (2.4, 20, 200, 0.1)):
        band = spectral_noise(n, beta, rng, low_cut=lo, high_cut=hi)
        ridges += weight * (1.0 - np.abs(band)) ** 2
    ridges = (ridges - ridges.min()) / (ridges.max() - ridges.min())

    hills = (spectral_noise(n, 2.6, rng, high_cut=150) * 0.5 + 0.5) ** 1.3

    height = (
        25.0 + 22.0 * rolling                                       # base plains, 25..47 m
        + forest_mask * (35.0 + 85.0 * hills)                       # forest hills
        + mountain_mask ** 1.4 * (120.0 + 560.0 * ridges)           # mountains
        + 1.2 * detail                                              # small bumps (>= 8 m wavelength)
    ).astype(np.float32)

    # --- lake (south) --------------------------------------------------------------------
    print("[3/9] lake and river")
    lake_cx, lake_cy = 0.56 + rng.uniform(-0.05, 0.05), 0.84
    lake_rx, lake_ry = 0.085, 0.05
    lake_d = np.sqrt(((wu - lake_cx) / lake_rx) ** 2 + ((wv - lake_cy) / lake_ry) ** 2)
    lake_level = float(np.percentile(height[lake_d < 1.0], 20)) - 4.0
    lake_floor = lake_level - 8.0
    basin = smoothstep(1.6, 0.6, lake_d)
    height = height * (1 - basin) + np.minimum(height, lake_level + (lake_d - 0.6) * 25.0) * basin
    height = np.where(lake_d < 1.0, np.minimum(height, lake_floor + lake_d * 7.0), height)

    # --- river: A* downhill from a mountain spring to the lake ---------------------------
    grid = 384
    hs = resize(height, grid)
    spring = (int(grid * 0.08), int(grid * (0.74 + rng.uniform(-0.06, 0.06))))
    mouth = (int(grid * (lake_cy - lake_ry * 0.6)), int(grid * lake_cx))
    meander = resize(spectral_noise(n, 2.8, rng, low_cut=5, high_cut=36), grid) * 0.5 + 0.5
    river_cost = 1.0 + (hs - hs.min()) / (hs.max() - hs.min()) * 40.0 + meander ** 2 * 30.0
    path = astar(river_cost.astype(np.float64), spring, mouth)
    river_px = np.array([(x + 0.5, y + 0.5) for y, x in path], dtype=np.float32) * (n / grid)
    river_px = chaikin(simplify(river_px, n / grid * 2.5), 3)
    river_px = meander_polyline(river_px, plains_mask + forest_mask * 0.5, rng, m)
    river_d = distance_to_polyline(n, river_px, 768, 900.0 / m) * m                  # meters
    river_t = nearest_index_along(river_px, n, 512)                       # 0 at spring, 1 at mouth

    # Bed height: monotonically falling along the river.
    samples = bilinear_sample(height, river_px[:, 0], river_px[:, 1])
    bed = np.minimum.accumulate(samples) - 2.5
    bed = np.maximum(bed, lake_floor + 1.0)
    bed_map = np.interp(river_t.ravel(), np.linspace(0, 1, len(bed)), bed).reshape(n, n).astype(np.float32)
    width = 6.0 + 10.0 * river_t                                          # half width, meters
    valley = 140.0 + 260.0 * (1 - river_t)                                # valley half width
    carve = bed_map + np.clip(river_d - width, 0.0, None) * 0.12 + smoothstep(0, valley, river_d) * (height - bed_map)
    channel = river_d < width
    height = np.where(river_d < valley, np.minimum(height, carve), height)
    height = np.where(channel, np.minimum(height, bed_map - 1.5 * (1 - river_d / np.maximum(width, 1))), height)

    # --- erosion (thermal) ---------------------------------------------------------------
    print(f"[4/9] erosion x{s.erosion}")
    talus = math.tan(math.radians(34.0)) * m
    for _ in range(s.erosion):
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            neighbor = np.roll(height, (dy, dx), axis=(0, 1))
            diff = height - neighbor
            move = np.where(diff > talus, (diff - talus) * 0.25, 0.0).astype(np.float32)
            height -= move
            height += np.roll(move, (-dy, -dx), axis=(0, 1))
    height = height * 0.85 + box_blur(height, 1) * 0.15

    # --- village site --------------------------------------------------------------------
    print("[5/9] village site")
    slope = slope_degrees(height, m)
    slope_s = box_blur(slope, max(2, int(60 / m)))
    cand = (plains_mask > 0.75) & (river_d > 120) & (river_d < 420) & (lake_d > 1.8) \
        & (u > 0.3) & (u < 0.8) & (v > 0.35) & (v < 0.72)
    score = np.where(cand, slope_s + np.abs(river_d - 220) / 60.0, np.inf)
    vy, vx = np.unravel_index(np.argmin(score), score.shape)
    village_r = 180.0 / m
    dist_v = np.sqrt((np.arange(n)[None, :] - vx) ** 2 + (np.arange(n)[:, None] - vy) ** 2).astype(np.float32)
    flat = box_blur(height, int(village_r * 0.5))
    blend = smoothstep(village_r * 1.4, village_r * 0.6, dist_v) * 0.85
    height = height * (1 - blend) + flat * blend

    # --- points of interest --------------------------------------------------------------
    def pick(mask: np.ndarray, prefer: np.ndarray) -> tuple[int, int]:
        sc = np.where(mask, prefer, np.inf)
        y, x = np.unravel_index(np.argmin(sc), sc.shape)
        return int(x), int(y)

    slope = slope_degrees(height, m)
    noise_pick = rng.random((n, n), dtype=np.float32)
    bandit_camp = pick((forest_mask > 0.6) & (slope < 12) & (dist_v > 900 / m) & (river_d > 80), noise_pick)
    wolf_den = pick((forest_mask > 0.45) & (slope < 18) & (dist_v > 700 / m) & (river_d > 60), noise_pick * 0.5 + (1 - forest_mask))
    ruins = pick((plains_mask > 0.4) & (slope < 10) & (dist_v > 1100 / m) & (river_d > 100) & (lake_d > 1.5), -height + noise_pick * 10)
    pass_col = pick((mountain_mask > 0.5) & (v > 0.04) & (v < 0.22) & (u > 0.35) & (u < 0.65), height + slope * 3)
    fishing = pick((lake_d > 1.05) & (lake_d < 1.3) & (slope < 10), np.abs(u - vx / n) + noise_pick * 0.1)

    # --- roads ---------------------------------------------------------------------------
    print("[6/9] roads (A* on slope cost)")
    rgrid = 512
    k = n / rgrid
    h_r = resize(height, rgrid)
    s_r = slope_degrees(h_r, m * k)
    water_r = (resize(river_d, rgrid) < resize(width, rgrid) + 4) | (resize(lake_d, rgrid) < 1.02)
    forest_r = resize(forest_mask, rgrid)
    road_cost = 1.0 + forest_r * 0.6 + np.where(s_r > 22, 60.0, 0.0) + np.where(water_r, 25.0, 0.0)

    def to_grid(p: tuple[int, int]) -> tuple[int, int]:
        return (min(rgrid - 1, int(p[1] / k)), min(rgrid - 1, int(p[0] / k)))

    destinations = {
        "Pass": pass_col,
        "Westwald": (int(n * 0.03), int(n * 0.5)),
        "Osthandel": (int(n * 0.98), int(n * 0.55)),
        "Seeufer": fishing,
        "Ruine": ruins,
    }
    village = (int(vx), int(vy))
    roads = {}
    bridges = []
    road_d = np.full((n, n), np.inf, dtype=np.float32)
    for name, dest in destinations.items():
        p = astar(road_cost.astype(np.float64), to_grid(village), to_grid(dest), h_r, slope_weight=1.0, cell=m * k)
        if not p:
            continue
        pts = np.array([(x + 0.5, y + 0.5) for y, x in p], dtype=np.float32) * k
        pts = chaikin(simplify(pts, k * 3), 3)
        roads[name] = pts
        road_d = np.minimum(road_d, distance_to_polyline(n, pts, 768, 120.0 / m) * m)
        # Bridges: where the road crosses the river channel.
        wet = bilinear_sample((river_d < width + 3).astype(np.float32), pts[:, 0], pts[:, 1]) > 0.5
        if wet.any():
            idx = np.where(wet)[0]
            for group in np.split(idx, np.where(np.diff(idx) > 1)[0] + 1):
                a, b = pts[max(group[0] - 1, 0)], pts[min(group[-1] + 1, len(pts) - 1)]
                bridges.append({"road": name, "start_px": a.tolist(), "end_px": b.tolist()})

    # Flatten road corridors slightly (cut and fill) so they read as built roads.
    road_flat = box_blur(height, max(1, int(6 / m)))
    road_blend = smoothstep(9.0, 2.5, road_d) * 0.7 * (1 - channel)
    height = height * (1 - road_blend) + road_flat * road_blend

    # --- layers --------------------------------------------------------------------------
    print("[7/9] material layers")
    slope = slope_degrees(height, m)
    lay_noise = spectral_noise(n, 2.2, rng, high_cut=300) * 0.5 + 0.5
    snowline = 520.0 + lay_noise * 90.0
    water_dist = np.minimum(river_d - width, (lake_d - 1.0) * lake_rx * n * m)

    forest_density = np.clip(forest_mask * 1.25 + (lay_noise - 0.55) * 0.9, 0, 1) * smoothstep(38, 26, slope)
    forest_density *= smoothstep(10, 30, road_d) * smoothstep(180 / m, 320 / m, dist_v) * smoothstep(5, 25, water_dist)
    forest_density *= 1 - smoothstep(snowline - 120, snowline - 40, height)
    # Copses in the plains so the green lands are not empty.
    copses = smoothstep(0.72, 0.85, spectral_noise(n, 2.4, rng, high_cut=200) * 0.5 + 0.5) * plains_mask
    forest_density = np.maximum(forest_density, copses * smoothstep(15, 40, road_d) * smoothstep(250 / m, 400 / m, dist_v))

    layers = {}
    layers["Rock"] = smoothstep(30, 42, slope) + smoothstep(snowline - 220, snowline - 60, height) * 0.5 * smoothstep(20, 30, slope)
    layers["Snow"] = smoothstep(snowline - 20, snowline + 40, height) * (1 - smoothstep(42, 55, slope))
    layers["Sand"] = smoothstep(4.0, 0.0, water_dist) * (1 - layers["Rock"])
    layers["Mud"] = smoothstep(14.0, 4.0, water_dist) * (1 - layers["Sand"]) * (height < lake_level + 25)
    layers["Road"] = smoothstep(5.5, 2.0, road_d) + smoothstep(village_r * 0.35, village_r * 0.15, dist_v)
    layers["ForestFloor"] = smoothstep(0.25, 0.6, forest_density)
    meadow_noise = spectral_noise(n, 2.4, rng, high_cut=150) * 0.5 + 0.5
    layers["Meadow"] = smoothstep(0.55, 0.75, meadow_noise) * plains_mask
    layers["Grass"] = np.ones_like(height)

    order = ["Snow", "Rock", "Road", "Sand", "Mud", "ForestFloor", "Meadow", "Grass"]
    remaining = np.ones_like(height)
    final = {}
    for name in order:
        w = np.clip(layers[name], 0, 1) * remaining
        final[name] = w
        remaining = remaining - w
    for name in order:
        img = np.clip(final[name] * 255.0 + 0.5, 0, 255).astype(np.uint8)
        Image.fromarray(img).save(os.path.join(s.out, "layers", f"{name}.png"))
    Image.fromarray(np.clip(forest_density * 255 + 0.5, 0, 255).astype(np.uint8)).save(os.path.join(s.out, "forest_density.png"))

    # --- heightmap export ----------------------------------------------------------------
    print("[8/9] heightmap + layout")
    hmin = float(height.min()) - 5.0
    hmax = float(height.max()) + 5.0
    hrange_cm = (hmax - hmin) * 100.0
    z_scale = math.ceil(hrange_cm * 128.0 / 65535.0 * 10.0) / 10.0    # Landscape Z scale (%)
    h16 = np.clip((height - hmin) * 100.0 / (z_scale / 128.0), 0, 65535).astype(np.uint16)
    Image.fromarray(h16).save(os.path.join(s.out, "heightmap.png"))

    xy_scale = m * 100.0
    loc_x = -(n - 1) * 0.5 * xy_scale
    loc_y = -(n - 1) * 0.5 * xy_scale
    # Unreal: Z(cm) = LocationZ + (value - 32768) * ZScale / 128
    loc_z = hmin * 100.0 + 32768.0 * z_scale / 128.0

    def world(px: float, py: float) -> list[float]:
        hz = float(bilinear_sample(height, np.array([px], dtype=np.float32), np.array([py], dtype=np.float32))[0])
        return [round(loc_x + px * xy_scale, 1), round(loc_y + py * xy_scale, 1), round(hz * 100.0, 1)]

    def poly(pts: np.ndarray, spacing_px: float) -> list[list[float]]:
        return [world(float(x), float(y)) for x, y in simplify(pts, spacing_px)]

    half = (n - 1) * 0.5 * xy_scale
    layout = {
        "generator": "Tools/WorldGen/generate_region.py",
        "seed": s.seed,
        "size_px": n,
        "meters_per_px": m,
        "north": "-Y",
        "landscape": {
            "location": [loc_x, loc_y, round(loc_z, 1)],
            "scale": [xy_scale, xy_scale, z_scale],
            "height_min_m": round(hmin, 2),
            "height_max_m": round(hmax, 2),
            "recommended_section_size": 127 if n <= 2017 else 255,
            "recommended_sections_per_component": 1 if n <= 4033 else 2,
            "layers": order,
        },
        "water": {
            "lake_level_cm": round(lake_level * 100.0, 1),
            "lake_center": world(lake_cx * n, lake_cy * n),
            "lake_radii_cm": [round(lake_rx * n * xy_scale, 1), round(lake_ry * n * xy_scale, 1)],
            "river": poly(river_px, 40 / m),
            "river_half_width_m": [6.0, 16.0],
        },
        "village": {
            "name": "Eichenfurt",
            "center": world(vx, vy),
            "radius_cm": round(village_r * xy_scale * 0.9, 1),
            "seed": s.seed * 31 + 7,
        },
        "roads": {name: poly(pts, 30 / m) for name, pts in roads.items()},
        "bridges": [{"road": b["road"], "start": world(*b["start_px"]), "end": world(*b["end_px"])} for b in bridges],
        "poi": {
            "bandit_camp": world(*bandit_camp),
            "wolf_den": world(*wolf_den),
            "ruins": world(*ruins),
            "mountain_pass": world(*pass_col),
            "fishing_spot": world(*fishing),
        },
        "regions": [
            {"name": "Die grünen Lande", "tag": "Region.GreenLands", "climate": "Temperate", "priority": 0,
             "center": [0.0, 0.0, 0.0], "extent": [half, half, 200000.0]},
            {"name": "Der alte Wald", "tag": "Region.OldForest", "climate": "Forest", "priority": 1,
             "center": [loc_x + 0.15 * n * xy_scale, 0.0, 0.0], "extent": [0.15 * n * xy_scale, half, 200000.0]},
            {"name": "Das Hochgebirge", "tag": "Region.Highlands", "climate": "Alpine", "priority": 2,
             "center": [0.0, loc_y + 0.14 * n * xy_scale, 0.0], "extent": [half, 0.14 * n * xy_scale, 200000.0]},
        ],
    }
    with open(os.path.join(s.out, "layout.json"), "w", encoding="utf-8") as f:
        json.dump(layout, f, indent=2, ensure_ascii=False)

    scatter_vegetation(s, rng, height, slope, forest_density, final, mountain_mask, plains_mask,
                       road_d, dist_v, water_dist, snowline, village_r, (loc_x, loc_y, xy_scale))

    # --- preview -------------------------------------------------------------------------
    print("[9/9] preview")
    pv = 1024
    hp = resize(height, pv)
    gy, gx = np.gradient(hp, m * n / pv)
    normal = np.dstack([-gx, -gy, np.ones_like(gx)])
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    sun = np.array([-0.5, -0.6, 0.62]) / np.linalg.norm([-0.5, -0.6, 0.62])
    light = np.clip(0.45 + 0.75 * (normal @ sun) - 0.2, 0.25, 1.1)
    colors = {
        "Grass": (88, 128, 60), "Meadow": (132, 150, 70), "ForestFloor": (42, 78, 38), "Rock": (120, 112, 104),
        "Snow": (236, 238, 242), "Sand": (196, 182, 140), "Mud": (96, 80, 56), "Road": (150, 120, 84),
    }
    rgb = np.zeros((pv, pv, 3), dtype=np.float32)
    for name, col in colors.items():
        rgb += resize(final[name], pv)[..., None] * np.array(col, dtype=np.float32)
    trees = resize(forest_density, pv)[..., None]
    rgb = rgb * (1 - trees * 0.45) + np.array((28, 58, 30), dtype=np.float32) * trees * 0.45
    rgb *= light[..., None]
    water = (resize(river_d, pv) < resize(width, pv)) | (resize(lake_d, pv) < 1.0)
    rgb[water] = (48, 92, 140)
    img = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8))
    px = img.load()
    sc = pv / n
    for pts in roads.values():
        for x, y in pts:
            for oy in (0, 1):
                for ox in (0, 1):
                    xx, yy = int(x * sc) + ox, int(y * sc) + oy
                    if 0 <= xx < pv and 0 <= yy < pv:
                        px[xx, yy] = (196, 160, 104)
    def dot(p: tuple[float, float], color: tuple[int, int, int], r: int) -> None:
        cx, cy = int(p[0] * sc), int(p[1] * sc)
        for yy in range(max(0, cy - r), min(pv, cy + r + 1)):
            for xx in range(max(0, cx - r), min(pv, cx + r + 1)):
                if (xx - cx) ** 2 + (yy - cy) ** 2 <= r * r:
                    px[xx, yy] = color
    dot((vx, vy), (250, 220, 90), 7)
    dot(bandit_camp, (200, 40, 30), 5)
    dot(wolf_den, (90, 90, 95), 5)
    dot(ruins, (180, 160, 200), 5)
    dot(pass_col, (255, 255, 255), 5)
    img.save(os.path.join(s.out, "preview.png"))

    area = (n * m / 1000.0) ** 2
    print(f"done: {area:.1f} km^2, height {hmin:.0f}..{hmax:.0f} m, Z scale {z_scale}, "
          f"village at px ({vx},{vy}), {len(roads)} roads, {len(bridges)} bridge(s)")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--size", type=int, default=4033, choices=[1009, 2017, 4033, 8129],
                        help="heightmap resolution (Unreal recommended landscape sizes)")
    parser.add_argument("--seed", type=int, default=7)
    parser.add_argument("--meters-per-px", type=float, default=1.0)
    parser.add_argument("--erosion", type=int, default=24, help="thermal erosion iterations")
    parser.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "output"))
    args = parser.parse_args()
    generate(Settings(args.size, args.seed, args.meters_per_px, args.out, args.erosion))


if __name__ == "__main__":
    main()
