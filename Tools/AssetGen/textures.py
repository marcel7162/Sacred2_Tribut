#!/usr/bin/env python3
"""
Ancient Realms - procedural PBR texture generator (original content, numpy + Pillow).

Every set is seamless and written as
  T_<Name>_D.png    base color (sRGB; alpha = opacity for foliage)
  T_<Name>_N.png    tangent-space normal (DirectX / Unreal convention)
  T_<Name>_ORM.png  R = ambient occlusion, G = roughness, B = metallic (linear)
"""
from __future__ import annotations

import argparse
import os

import numpy as np
from PIL import Image

from noise import ambient_occlusion, normal_from_height, periodic_noise, smoothstep, voronoi


def lerp(a, b, t):
    t = np.asarray(t)[..., None] if np.ndim(t) == 2 else t
    return np.asarray(a, np.float32) * (1 - t) + np.asarray(b, np.float32) * t


def save_set(out: str, name: str, color: np.ndarray, height: np.ndarray, rough: np.ndarray,
             normal_strength: float, metal: float | np.ndarray = 0.0, alpha: np.ndarray | None = None,
             ao: np.ndarray | None = None) -> None:
    n = height.shape[0]
    rgb = np.clip(color, 0, 1)
    if alpha is not None:
        img = np.dstack([rgb, np.clip(alpha, 0, 1)[..., None]])
        Image.fromarray((img * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(out, f"T_{name}_D.png"))
    else:
        Image.fromarray((rgb * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, f"T_{name}_D.png"))
    nrm = normal_from_height(height, normal_strength * 3.0 * n / 1024.0)
    Image.fromarray(((nrm * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, f"T_{name}_N.png"))
    occlusion = ao if ao is not None else ambient_occlusion(height)
    metal_map = np.broadcast_to(np.asarray(metal, np.float32), height.shape)
    rough_map = np.broadcast_to(np.clip(np.asarray(rough, np.float32), 0.02, 1), height.shape)
    orm = np.dstack([occlusion, rough_map, metal_map])
    Image.fromarray((orm * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, f"T_{name}_ORM.png"))
    print(f"  {name}")


# ------------------------------------------------------------------------------------------------
# Landscape layers
# ------------------------------------------------------------------------------------------------

def grass(n, rng, meadow=False):
    base = periodic_noise(n, 2.4, rng, high=40) * 0.5 + 0.5
    blades = periodic_noise(n, 1.2, rng, low=80, aspect=(1.0, 0.25)) * 0.5 + 0.5
    clumps = periodic_noise(n, 2.0, rng, low=6, high=60) * 0.5 + 0.5
    dry = smoothstep(0.6, 0.8, periodic_noise(n, 2.6, rng, high=20) * 0.5 + 0.5)
    color = lerp((0.10, 0.20, 0.04), (0.24, 0.38, 0.08), base * 0.6 + blades * 0.4)
    color = lerp(color, (0.36, 0.34, 0.14), dry * 0.6)
    color *= (0.75 + 0.35 * clumps)[..., None]
    height = blades * 0.7 + clumps * 0.3
    if meadow:
        f1, _, ids = voronoi(n, 1600, rng)
        palette = np.array([(0.95, 0.85, 0.2), (0.95, 0.95, 0.92), (0.6, 0.35, 0.8), (0.9, 0.35, 0.25)], np.float32)
        pick = rng.integers(0, 7, ids.max() + 1)[ids]
        has_flower = pick < 4
        petals = smoothstep(4.0, 2.0, f1) * has_flower
        flower_col = palette[np.minimum(pick, 3)]
        color = lerp(color, flower_col, petals)
        height = height + petals * 0.6
    rough = 0.82 + 0.12 * blades
    return color, height, rough, 3.0


def forest_floor(n, rng):
    soil = periodic_noise(n, 2.2, rng) * 0.5 + 0.5
    color = lerp((0.10, 0.07, 0.04), (0.20, 0.14, 0.08), soil)
    height = soil * 0.3
    # Leaf litter: overlapping elliptical leaves in autumn tones.
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    leaf_tones = [(0.35, 0.18, 0.06), (0.45, 0.30, 0.08), (0.24, 0.14, 0.06), (0.30, 0.28, 0.10)]
    for _ in range(int(n * n / 900)):
        cx, cy = rng.uniform(0, n, 2)
        a = rng.uniform(0, np.pi)
        r = rng.uniform(6, 14) * n / 1024
        x0, x1, y0, y1 = int(cx - r * 2), int(cx + r * 2), int(cy - r * 2), int(cy + r * 2)
        sy = np.arange(y0, y1) % n
        sx = np.arange(x0, x1) % n
        lx, ly = np.meshgrid(np.arange(x0, x1) - cx, np.arange(y0, y1) - cy)
        u = lx * np.cos(a) + ly * np.sin(a)
        v = -lx * np.sin(a) + ly * np.cos(a)
        mask = ((u / r) ** 2 + (v / (r * 0.45)) ** 2) < 1
        tone = np.array(leaf_tones[rng.integers(len(leaf_tones))], np.float32) * rng.uniform(0.8, 1.15)
        idx = np.ix_(sy, sx)
        sub = color[idx]
        sub[mask] = tone
        color[idx] = sub
        hsub = height[idx]
        hsub[mask] = np.maximum(hsub[mask], 0.5 + rng.uniform(0, 0.3))
        height[idx] = hsub
    moss = smoothstep(0.55, 0.75, periodic_noise(n, 2.4, rng, high=30) * 0.5 + 0.5)
    color = lerp(color, (0.12, 0.22, 0.05), moss * 0.8)
    rough = 0.9 - moss * 0.1
    return color, height, rough, 4.0


def rock(n, rng):
    strata_n = periodic_noise(n, 2.8, rng, high=30)
    yy = np.mgrid[0:n, 0:n][0].astype(np.float32) / n
    strata = np.sin((yy * 12 + strata_n * 1.5) * 2 * np.pi) * 0.5 + 0.5
    f1, f2, _ = voronoi(n, 25, rng)
    cracks = smoothstep(0.0, 3.0 * n / 1024, f2 - f1) * 0.5 + 0.5 * smoothstep(-0.9, -0.6, -np.abs(periodic_noise(n, 2.2, rng, low=3, high=60)))
    detail = periodic_noise(n, 1.6, rng, low=30) * 0.5 + 0.5
    big = periodic_noise(n, 2.4, rng, high=16) * 0.5 + 0.5
    height = big * 0.55 + strata * 0.25 + detail * 0.12 + cracks * 0.12
    color = lerp((0.22, 0.21, 0.20), (0.46, 0.43, 0.39), big * 0.5 + detail * 0.5)
    color = lerp(color, (0.40, 0.33, 0.24), strata * 0.35)
    color *= (0.78 + 0.22 * cracks)[..., None]
    lichen = smoothstep(0.62, 0.8, periodic_noise(n, 2.2, rng, high=40) * 0.5 + 0.5)
    color = lerp(color, (0.42, 0.44, 0.26), lichen * 0.5)
    rough = 0.72 + 0.2 * detail
    return color, height, rough, 6.0


def snow(n, rng):
    soft = periodic_noise(n, 2.8, rng, high=30) * 0.5 + 0.5
    fine = periodic_noise(n, 1.5, rng, low=60) * 0.5 + 0.5
    color = lerp((0.78, 0.82, 0.90), (0.95, 0.96, 0.98), soft)
    sparkle = (fine > 0.93).astype(np.float32)
    rough = 0.55 - sparkle * 0.35 + soft * 0.1
    return color, soft * 0.8 + fine * 0.2, rough, 1.5


def sand(n, rng):
    xx = np.mgrid[0:n, 0:n][1].astype(np.float32) / n
    warp = periodic_noise(n, 3.0, rng, high=10)
    ripples = np.sin((xx * 24 + warp * 2.0) * 2 * np.pi) * 0.5 + 0.5
    grain = periodic_noise(n, 0.8, rng, low=200) * 0.5 + 0.5
    pf1, _, pids = voronoi(n, 900, rng)
    pebbles = smoothstep(3.0, 1.5, pf1) * (rng.random(pids.max() + 1) > 0.6)[pids]
    color = lerp((0.52, 0.45, 0.31), (0.68, 0.60, 0.44), ripples * 0.4 + grain * 0.6)
    color = lerp(color, (0.40, 0.38, 0.35), pebbles)
    return color, ripples * 0.4 + grain * 0.3 + pebbles * 0.5, 0.9 - grain * 0.08, 2.5


def mud(n, rng):
    base = periodic_noise(n, 2.4, rng) * 0.5 + 0.5
    puddles = smoothstep(0.62, 0.7, periodic_noise(n, 2.8, rng, high=20) * 0.5 + 0.5)
    tracks = periodic_noise(n, 1.8, rng, low=20, aspect=(0.3, 1.0)) * 0.5 + 0.5
    color = lerp((0.10, 0.07, 0.04), (0.22, 0.16, 0.10), base)
    color = lerp(color, (0.07, 0.06, 0.05), puddles * 0.7)
    height = base * 0.5 + tracks * 0.3 - puddles * 0.4
    rough = 0.65 - puddles * 0.55
    return color, height, rough, 3.0


def road(n, rng):
    dirt = periodic_noise(n, 2.2, rng) * 0.5 + 0.5
    xx = np.mgrid[0:n, 0:n][1].astype(np.float32) / n
    # Two wheel ruts along Y (texture V runs along the road when UVs follow the spline).
    ruts = np.exp(-((xx - 0.3) / 0.05) ** 2) + np.exp(-((xx - 0.7) / 0.05) ** 2)
    f1, f2, ids = voronoi(n, 2500, rng)
    stones = smoothstep(4.5, 2.0, f1) * (rng.random(ids.max() + 1) < 0.3)[ids]
    color = lerp((0.24, 0.18, 0.12), (0.40, 0.32, 0.22), dirt)
    color = lerp(color, (0.17, 0.13, 0.09), ruts * 0.6)
    color = lerp(color, (0.45, 0.42, 0.38), stones)
    height = dirt * 0.4 - ruts * 0.3 + stones * 0.5
    return color, height, 0.85 + 0.1 * dirt - ruts * 0.1, 3.0


# ------------------------------------------------------------------------------------------------
# Architecture / props
# ------------------------------------------------------------------------------------------------

def cobblestone(n, rng):
    f1, f2, ids = voronoi(n, 220, rng, jitter=0.7)
    edge = f2 - f1
    stone = smoothstep(2.0, 10.0 * n / 1024, edge)
    dome = np.sqrt(np.clip(stone, 0, 1))
    tone = rng.random(ids.max() + 1).astype(np.float32)[ids]
    detail = periodic_noise(n, 1.6, rng, low=40) * 0.5 + 0.5
    color = lerp((0.30, 0.29, 0.27), (0.52, 0.49, 0.45), tone * 0.7 + detail * 0.3)
    color = lerp((0.16, 0.13, 0.10), color, stone)
    return color, dome * 0.8 + detail * 0.1, 0.65 + 0.3 * (1 - stone), 7.0


def plaster(n, rng):
    base = periodic_noise(n, 2.0, rng) * 0.5 + 0.5
    stains = smoothstep(0.55, 0.8, periodic_noise(n, 2.8, rng, high=12) * 0.5 + 0.5)
    yy = np.mgrid[0:n, 0:n][0].astype(np.float32) / n
    drip = stains * smoothstep(0.3, 1.0, yy)
    color = lerp((0.80, 0.75, 0.64), (0.88, 0.84, 0.75), base)
    color = lerp(color, (0.52, 0.48, 0.38), drip * 0.5)
    chips = smoothstep(0.86, 0.9, periodic_noise(n, 2.0, rng, low=10) * 0.5 + 0.5)
    color = lerp(color, (0.55, 0.40, 0.28), chips)
    return color, base * 0.4 - chips * 0.6, 0.92, 2.0


def planks(n, rng, dark=False):
    rows = 6
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n
    plank_id = np.floor(yy * rows)
    v = yy * rows - plank_id
    seam = smoothstep(0.0, 0.04, v) * smoothstep(1.0, 0.96, v)
    offsets = rng.uniform(0, 1, rows + 1).astype(np.float32)
    grain = periodic_noise(n, 2.0, rng, low=4, aspect=(0.08, 1.0))
    rings = np.sin((grain * 6 + plank_id * 1.7) * np.pi) * 0.5 + 0.5
    butt = ((xx + offsets[plank_id.astype(int)]) % 1.0)
    butt_seam = smoothstep(0.0, 0.01, butt) * smoothstep(1.0, 0.99, butt)
    tone = offsets[plank_id.astype(int)][..., None] * 0.25 + 0.85
    light, darkc = ((0.42, 0.28, 0.15), (0.24, 0.14, 0.07)) if not dark else ((0.20, 0.13, 0.08), (0.09, 0.06, 0.04))
    color = lerp(darkc, light, rings) * tone
    color *= (seam * butt_seam)[..., None] * 0.6 + 0.4
    height = rings * 0.2 + seam * butt_seam * 0.8
    return color, height, 0.75 + rings * 0.15, 4.0


def roof_tiles(n, rng):
    rows, cols = 10, 8
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n
    r = np.floor(yy * rows)
    v = yy * rows - r
    u = (xx * cols + (r % 2) * 0.5) % 1.0
    arc = np.sqrt(np.clip(1 - ((u - 0.5) * 2) ** 2, 0, 1))
    overlap = smoothstep(0.0, 0.15, v)
    height = arc * 0.6 * overlap + v * 0.4
    tile_id = (r * 31 + np.floor(xx * cols + (r % 2) * 0.5)) % 17 / 17.0
    weather = periodic_noise(n, 2.4, rng) * 0.5 + 0.5
    color = lerp((0.42, 0.16, 0.08), (0.62, 0.28, 0.14), tile_id * 0.6 + weather * 0.4)
    color *= ((0.55 + 0.45 * overlap) * (0.7 + 0.3 * arc))[..., None]
    moss = smoothstep(0.65, 0.8, weather) * (1 - overlap)
    color = lerp(color, (0.20, 0.25, 0.08), moss)
    return color, height, 0.7 + 0.2 * weather, 6.0


def thatch(n, rng):
    straw = periodic_noise(n, 1.4, rng, low=20, aspect=(1.0, 0.06)) * 0.5 + 0.5
    layers = periodic_noise(n, 2.6, rng, high=12) * 0.5 + 0.5
    yy = np.mgrid[0:n, 0:n][0].astype(np.float32) / n
    bands = (yy * 5 + layers * 0.3) % 1.0
    color = lerp((0.30, 0.24, 0.12), (0.62, 0.52, 0.28), straw * 0.7 + bands * 0.3)
    return color, straw * 0.6 + bands * 0.4, 0.9, 5.0


def bark(n, rng):
    ridges = periodic_noise(n, 1.8, rng, low=6, aspect=(1.0, 0.12))
    ridged = 1 - np.abs(ridges)
    detail = periodic_noise(n, 1.4, rng, low=60) * 0.5 + 0.5
    color = lerp((0.06, 0.05, 0.04), (0.38, 0.31, 0.24), smoothstep(0.3, 1.0, ridged) * 0.8 + detail * 0.2)
    moss = smoothstep(0.6, 0.8, periodic_noise(n, 2.4, rng, high=20) * 0.5 + 0.5)
    color = lerp(color, (0.18, 0.24, 0.08), moss * 0.6)
    return color, ridged * 0.8 + detail * 0.2, 0.88, 7.0


def metal(n, rng):
    brushed = periodic_noise(n, 1.0, rng, low=30, aspect=(1.0, 0.05)) * 0.5 + 0.5
    wear = periodic_noise(n, 2.4, rng) * 0.5 + 0.5
    rust = smoothstep(0.65, 0.85, wear)
    color = lerp((0.55, 0.56, 0.58), (0.70, 0.71, 0.72), brushed)
    color = lerp(color, (0.35, 0.18, 0.08), rust * 0.7)
    rough = 0.3 + brushed * 0.15 + rust * 0.5
    return color, brushed * 0.1 + rust * 0.3, rough, 1.0, 1.0 - rust


def leather(n, rng):
    f1, f2, _ = voronoi(n, 3000, rng)
    pores = smoothstep(0, 3, f2 - f1)
    base = periodic_noise(n, 2.2, rng) * 0.5 + 0.5
    color = lerp((0.18, 0.10, 0.05), (0.34, 0.20, 0.10), base) * (0.85 + 0.15 * pores)[..., None]
    return color, pores * 0.3 + base * 0.2, 0.6 + base * 0.2, 2.0


def cloth(n, rng):
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    weave = (np.sin(xx * np.pi / 3) * np.sin(yy * np.pi / 3)) * 0.5 + 0.5
    base = periodic_noise(n, 2.2, rng) * 0.5 + 0.5
    color = lerp((0.50, 0.46, 0.40), (0.66, 0.62, 0.55), base * 0.6 + weave * 0.4)
    return color, weave * 0.4, 0.95, 2.0


def leaves_atlas(n, rng, conifer=False):
    """4x4 atlas of leaf clusters on transparent background (for leaf cards)."""
    color = np.zeros((n, n, 3), np.float32)
    alpha = np.zeros((n, n), np.float32)
    height = np.zeros((n, n), np.float32)
    cell = n // 2
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    tones = [(0.10, 0.22, 0.05), (0.16, 0.30, 0.07), (0.22, 0.34, 0.09), (0.12, 0.18, 0.06)]
    for cy in range(2):
        for cx in range(2):
            ox, oy = cx * cell, cy * cell
            # Branch twig through the cell.
            for _ in range(140 if not conifer else 420):
                t = rng.uniform(0.1, 0.95)
                bx = ox + cell * 0.5 + rng.uniform(-0.3, 0.3) * cell * (1 - t * 0.6)
                by = oy + cell * (1 - t)
                ang = rng.uniform(-1.2, 1.2) + (np.pi / 2 if conifer else 0)
                length = rng.uniform(0.12, 0.22) * cell if not conifer else rng.uniform(0.08, 0.14) * cell
                width = length * (0.45 if not conifer else 0.06)
                lx = bx + np.cos(ang) * length * 0.6 * (1 if rng.random() > 0.5 else -1)
                ly = by - np.sin(abs(ang)) * length * 0.3
                r = int(length) + 2
                y0, y1 = max(int(ly) - r, oy), min(int(ly) + r, oy + cell)
                x0, x1 = max(int(lx) - r, ox), min(int(lx) + r, ox + cell)
                if y0 >= y1 or x0 >= x1:
                    continue
                sx, sy = xx[y0:y1, x0:x1] - lx, yy[y0:y1, x0:x1] - ly
                u = sx * np.cos(ang) + sy * np.sin(ang)
                v = -sx * np.sin(ang) + sy * np.cos(ang)
                shape = 1 - (u / (length * 0.5)) ** 2 - (v / (width * 0.5)) ** 2
                mask = shape > 0
                tone = np.array(tones[rng.integers(len(tones))], np.float32) * rng.uniform(0.85, 1.2)
                vein = 1 - 0.25 * np.exp(-(v / max(width * 0.05, 0.5)) ** 2)
                color[y0:y1, x0:x1][mask] = (tone * vein[..., None])[mask]
                alpha[y0:y1, x0:x1][mask] = 1.0
                height[y0:y1, x0:x1][mask] = np.sqrt(shape[mask])
            # Twig.
            twig = (np.abs(xx[oy:oy + cell, ox:ox + cell] - (ox + cell * 0.5)) < 2) & (yy[oy:oy + cell, ox:ox + cell] > oy + cell * 0.08)
            color[oy:oy + cell, ox:ox + cell][twig] = (0.18, 0.12, 0.07)
            alpha[oy:oy + cell, ox:ox + cell][twig] = 1.0
    return color, height, 0.6 + 0.2 * height, 2.0, alpha


SETS = {
    "Grass": lambda n, r: grass(n, r),
    "Meadow": lambda n, r: grass(n, r, meadow=True),
    "ForestFloor": forest_floor,
    "Rock": rock,
    "Snow": snow,
    "Sand": sand,
    "Mud": mud,
    "Road": road,
    "Cobblestone": cobblestone,
    "Plaster": plaster,
    "Planks": planks,
    "Timber": lambda n, r: planks(n, r, dark=True),
    "RoofTiles": roof_tiles,
    "Thatch": thatch,
    "Bark": bark,
    "Metal": metal,
    "Leather": leather,
    "Cloth": cloth,
    "Leaves": lambda n, r: leaves_atlas(n, r),
    "Needles": lambda n, r: leaves_atlas(n, r, conifer=True),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--size", type=int, default=1024)
    parser.add_argument("--seed", type=int, default=11)
    parser.add_argument("--only", nargs="*")
    parser.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "SourceArt", "Textures"))
    args = parser.parse_args()
    os.makedirs(args.out, exist_ok=True)
    for i, (name, fn) in enumerate(SETS.items()):
        if args.only and name not in args.only:
            continue
        rng = np.random.default_rng(args.seed * 1000 + i)
        result = fn(args.size, rng)
        color, height, rough, strength = result[:4]
        metal = result[4] if len(result) > 4 and name == "Metal" else 0.0
        alpha = result[4] if name in ("Leaves", "Needles") else None
        if name == "Metal":
            save_set(args.out, name, color, height, rough, strength, metal=metal)
        else:
            save_set(args.out, name, color, height, rough, strength, alpha=alpha)


if __name__ == "__main__":
    main()
