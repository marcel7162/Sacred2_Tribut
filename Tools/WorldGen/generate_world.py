#!/usr/bin/env python3
"""
Ancient Realms - world generator: one continuous open world with all five regions.

Default: 8129 x 8129 height samples at 2 m = 16.3 x 16.3 km (265 km^2, of which ~200 km^2 are
playable inside the bordering mountain ring). For comparison: the reference game's surface is about
57 km^2; this world is deliberately larger so regions have room for towns, wilderness and dungeons.

Regions (north = top = -Y in Unreal):
  Northlands  (NW)  snow fields, frozen lake, pine woods
  Highlands   (N)   high mountains up to ~1300 m, passes, mines, a dragon cave
  OldForest   (W)   dense hilly broadleaf forest, temple, wolf dens
  GreenLands  (C/S) rolling plains, farmland, the largest town, a lake
  DarkLands   (E)   low swamps, ponds, dead woods, crypts and graveyards
Borders between regions are soft (blended over ~600 m), never straight lines.

Two-resolution pipeline: macro shapes, rivers, settlements and roads at 8 m/px (fast),
then upsampled with tileable meter-scale detail, carved river channels and layers at full res.

Outputs (in --out): heightmap.png, layers/*.png, forest_density.png, layout.json,
vegetation.json, preview.png. Requires numpy + Pillow (~6 GB RAM at default size).
"""
from __future__ import annotations

import argparse
import json
import math
import os
import time

import numpy as np
from PIL import Image, ImageDraw

from generate_region import (astar, bilinear_sample, box_blur, chaikin, distance_to_polyline, meander_polyline,
                             nearest_index_along, resize, simplify, slope_degrees, smoothstep, spectral_noise)

REGIONS = [
    {"key": "GreenLands", "name": "Die grünen Lande", "tag": "Region.GreenLands", "climate": "Temperate", "center": (0.52, 0.64)},
    {"key": "OldForest", "name": "Der alte Wald", "tag": "Region.OldForest", "climate": "Forest", "center": (0.19, 0.58)},
    {"key": "Highlands", "name": "Das Hochgebirge", "tag": "Region.Highlands", "climate": "Alpine", "center": (0.56, 0.2)},
    {"key": "DarkLands", "name": "Die dunklen Lande", "tag": "Region.DarkLands", "climate": "Swamp", "center": (0.84, 0.62)},
    {"key": "Northlands", "name": "Die nördlichen Lande", "tag": "Region.Northlands", "climate": "Arctic", "center": (0.17, 0.17)},
]
RKEY = [r["key"] for r in REGIONS]

# Settlements per region: (kind, building count, radius m)
SETTLEMENTS = {
    "GreenLands": [("town", 40, 320), ("village", 16, 190), ("village", 12, 170), ("hamlet", 7, 120)],
    "OldForest": [("village", 12, 170), ("hamlet", 7, 120)],
    "Highlands": [("village", 11, 160), ("hamlet", 6, 110)],
    "DarkLands": [("village", 10, 160), ("hamlet", 6, 110)],
    "Northlands": [("village", 12, 170), ("hamlet", 6, 110)],
}
NAMES = ["Eichenfurt", "Lindenhain", "Mühlbach", "Weidenau", "Tannengrund", "Moosheim", "Hohenwacht", "Steinbruch",
         "Moorbrück", "Rabensenke", "Frosthall", "Eisgrund", "Kesselfeld", "Birkenrode"]

# Points of interest per region: (type, count, spawner archetype or None, group size)
POIS = {
    "GreenLands": [("bandit_camp", 3, "bandit", 4), ("wolf_den", 2, "wolf", 3), ("ruins", 3, "bandit", 3), ("shrine", 2, None, 0)],
    "OldForest": [("bandit_camp", 2, "bandit", 5), ("wolf_den", 4, "wolf", 4), ("temple", 1, "bandit", 4), ("cave", 2, "wolf", 3)],
    "Highlands": [("dragon_cave", 1, None, 0), ("mine", 2, "bandit", 4), ("castle_ruin", 1, "bandit", 6), ("wolf_den", 2, "wolf", 3)],
    "DarkLands": [("crypt", 2, "bandit", 4), ("graveyard", 2, None, 0), ("bandit_camp", 2, "bandit", 5), ("cave", 1, "wolf", 4)],
    "Northlands": [("ice_cave", 1, "wolf", 4), ("fortress_ruin", 1, "bandit", 5), ("wolf_den", 3, "wolf", 4)],
}


def log(msg: str, t0: float) -> None:
    print(f"[{time.time() - t0:6.1f}s] {msg}", flush=True)


def tiled_detail(n: int, rng, tile: int = 2048) -> np.ndarray:
    """Meter-scale detail without a full-resolution FFT: a periodic tile repeated (invisible at this scale)."""
    t = spectral_noise(tile, 2.0, rng, low_cut=24, high_cut=700)
    reps = int(math.ceil(n / tile))
    return np.tile(t, (reps, reps))[:n, :n]


def carve_lake(h, wu, wv, cx, cy, rx, ry, depth=8.0):
    d = np.sqrt(((wu - cx) / rx) ** 2 + ((wv - cy) / ry) ** 2)
    level = float(np.percentile(h[d < 1.0], 25)) - 3.0
    basin = smoothstep(1.7, 0.6, d)
    h[:] = h * (1 - basin) + np.minimum(h, level + (d - 0.6) * 30.0) * basin
    h[:] = np.where(d < 1.0, np.minimum(h, level - depth + d * (depth - 1)), h)
    return d, level


def generate(size: int, m: float, seed: int, out: str, macro: int = 2048) -> None:
    t0 = time.time()
    rng = np.random.default_rng(seed)
    os.makedirs(os.path.join(out, "layers"), exist_ok=True)
    G = macro
    mg = m * size / G                                  # meters per macro pixel
    km = size * m / 1000
    log(f"world {km:.1f} x {km:.1f} km, macro {G}px @ {mg:.1f} m", t0)

    # ------------------------------------------------------------------------------------
    # 1. Macro: region weights and terrain
    # ------------------------------------------------------------------------------------
    v, u = np.mgrid[0:G, 0:G].astype(np.float32) / (G - 1)
    wu = u + spectral_noise(G, 3.2, rng, high_cut=24) * 0.06
    wv = v + spectral_noise(G, 3.2, rng, high_cut=24) * 0.06

    dists = []
    for r in REGIONS:
        cx, cy = r["center"]
        jitter = spectral_noise(G, 2.8, rng, high_cut=40) * 0.05
        dists.append(np.sqrt((wu - cx) ** 2 + (wv - cy) ** 2) + jitter)
    dists = np.stack(dists)
    dmin = dists.min(0)
    weights = np.exp(-(dists - dmin) / 0.03)
    weights /= weights.sum(0)
    W = {k: weights[i] for i, k in enumerate(RKEY)}
    del dists, weights

    edge = np.minimum(np.minimum(u, v), np.minimum(1 - u, 1 - v)) + spectral_noise(G, 2.6, rng, high_cut=40) * 0.02
    border = smoothstep(0.055, 0.0, edge)

    rolling = spectral_noise(G, 2.6, rng, high_cut=90) * 0.5 + 0.5
    hills = (spectral_noise(G, 2.5, rng, high_cut=140) * 0.5 + 0.5) ** 1.4
    ridges = np.zeros_like(u)
    for beta, lo, hi, wgt in ((3.2, 3, 30, 1.0), (2.8, 10, 100, 0.32), (2.4, 30, 400, 0.1)):
        ridges += wgt * (1 - np.abs(spectral_noise(G, beta, rng, low_cut=lo, high_cut=hi))) ** 2
    ridges = (ridges - ridges.min()) / (ridges.max() - ridges.min())
    hummocks = (spectral_noise(G, 2.0, rng, low_cut=20, high_cut=300) * 0.5 + 0.5)
    peaks = smoothstep(0.55, 0.8, spectral_noise(G, 3.0, rng, high_cut=20) * 0.5 + 0.5)

    profiles = {
        "GreenLands": 30 + 28 * rolling + 35 * hills,
        "OldForest": 70 + 130 * hills + 25 * rolling,
        "Highlands": 260 + 1050 * ridges ** 1.35,
        "DarkLands": 10 + 14 * rolling + 7 * hummocks,
        "Northlands": 190 + 230 * hills + 420 * ridges * peaks,
    }
    height = sum(W[k] * profiles[k] for k in RKEY).astype(np.float32)
    height += border * (450 + 350 * ridges)
    del profiles

    # ------------------------------------------------------------------------------------
    # 2. Lakes and rivers (macro)
    # ------------------------------------------------------------------------------------
    log("lakes and rivers", t0)
    lakes = [("Spiegelsee", 0.43, 0.85, 0.045, 0.028), ("Frostsee", 0.27, 0.3, 0.035, 0.022), ("Moorsee", 0.82, 0.8, 0.04, 0.03)]
    lake_info, lake_masks = [], []
    for name, cx, cy, rx, ry in lakes:
        d, level = carve_lake(height, wu, wv, cx, cy, rx, ry)
        lake_info.append({"name": name, "center_uv": (cx, cy), "radii_uv": (rx, ry), "level": level})
        lake_masks.append(d)
    lake_d = np.min(np.stack(lake_masks), 0)
    del lake_masks

    # Dark-land ponds.
    ponds = smoothstep(0.72, 0.8, spectral_noise(G, 2.6, rng, low_cut=8, high_cut=200) * 0.5 + 0.5) * smoothstep(0.6, 0.9, W["DarkLands"])
    pond_level = 6.0
    height = np.where(ponds > 0.01, np.minimum(height, pond_level + 1.5 - ponds * 4.0), height)

    rivers_px = []
    grid = 512
    hs = resize(height, grid)
    river_specs = [((0.12, 0.5), 0), ((0.1, 0.27), 1), ((0.18, 0.72), 2)]  # spring (v,u) -> lake index
    for (sv, su), li in river_specs:
        lcx, lcy = lake_info[li]["center_uv"]
        lry = lake_info[li]["radii_uv"][1]
        meander = resize(spectral_noise(G, 2.8, rng, low_cut=5, high_cut=36), grid) * 0.5 + 0.5
        cost = 1.0 + (hs - hs.min()) / (hs.max() - hs.min()) * 40.0 + meander ** 2 * 30.0
        start = (int(sv * grid), int(su * grid))
        goal = (int((lcy - lry * 0.7) * grid), int(lcx * grid))
        path = astar(cost.astype(np.float64), start, goal)
        if not path:
            continue
        pts = np.array([(x + 0.5, y + 0.5) for y, x in path], np.float32) * (G / grid)
        pts = chaikin(simplify(pts, G / grid * 2.5), 3)
        flat = W["GreenLands"] + W["DarkLands"] + W["OldForest"] * 0.5
        pts = meander_polyline(pts, flat, rng, mg)
        rivers_px.append(pts)

    river_d_macro = np.full((G, G), 1e6, np.float32)
    for pts in rivers_px:
        d = distance_to_polyline(G, pts, 768, 900.0 / mg) * mg
        t = nearest_index_along(pts, G, 384)
        samples = bilinear_sample(height, pts[:, 0], pts[:, 1])
        bed = np.maximum(np.minimum.accumulate(samples) - 2.5, 0.0)
        bed_map = np.interp(t.ravel(), np.linspace(0, 1, len(bed)), bed).reshape(G, G).astype(np.float32)
        valley = 160.0 + 300.0 * (1 - t)
        carve = bed_map + np.clip(d - 12, 0, None) * 0.1 + smoothstep(0, valley, d) * (height - bed_map)
        height = np.where(d < valley, np.minimum(height, carve), height)
        river_d_macro = np.minimum(river_d_macro, d)

    # ------------------------------------------------------------------------------------
    # 3. Erosion (macro)
    # ------------------------------------------------------------------------------------
    log("erosion", t0)
    talus = math.tan(math.radians(38.0)) * mg
    for _ in range(30):
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            diff = height - np.roll(height, (dy, dx), axis=(0, 1))
            move = np.where(diff > talus, (diff - talus) * 0.25, 0.0).astype(np.float32)
            height -= move
            height += np.roll(move, (-dy, -dx), axis=(0, 1))

    # ------------------------------------------------------------------------------------
    # 4. Settlements
    # ------------------------------------------------------------------------------------
    log("settlements", t0)
    slope_m = slope_degrees(height, mg)
    flatness = box_blur(slope_m, max(1, int(80 / mg)))
    water = (lake_d < 1.25) | (river_d_macro < 40) | (ponds > 0.01)
    settlements = []
    gx_all = np.arange(G)[None, :]
    gy_all = np.arange(G)[:, None]
    name_iter = iter(NAMES)
    for region in RKEY:
        for kind, buildings, radius in SETTLEMENTS[region]:
            score = flatness * 1.0 + np.where(river_d_macro < 700, 0.0, 2.0) + np.abs(river_d_macro - 250) / 250.0
            # Mountain settlements sit in steeper valleys; everywhere else the ground must be calm.
            max_flat = 14 if region == "Highlands" else 8
            ok = (W[region] > (0.6 if region == "Highlands" else 0.75)) & (border < 0.05) & ~water & (flatness < max_flat) & (lake_d > 1.4)
            for s in settlements:
                dd = np.sqrt((gx_all - s["px"][0]) ** 2 + (gy_all - s["px"][1]) ** 2) * mg
                ok &= dd > 2000.0
            score = np.where(ok, score + rng.random((G, G), dtype=np.float32) * 0.8, np.inf)
            if not np.isfinite(score.min()):
                continue
            y, x = np.unravel_index(np.argmin(score), score.shape)
            s = {"name": next(name_iter), "region": region, "kind": kind, "buildings": buildings, "radius_m": radius,
                 "px": (int(x), int(y)), "seed": int(rng.integers(1, 1 << 30))}
            settlements.append(s)
            # Flatten the site.
            r_px = radius / mg
            dd = np.sqrt((gx_all - x) ** 2 + (gy_all - y) ** 2).astype(np.float32)
            blend = smoothstep(r_px * 1.5, r_px * 0.6, dd) * 0.9
            height = height * (1 - blend) + box_blur(height, max(1, int(r_px * 0.5))) * blend

    # ------------------------------------------------------------------------------------
    # 5. Roads: minimum spanning tree over settlements + a few extra links, A* over slope cost
    # ------------------------------------------------------------------------------------
    log("roads", t0)
    rg = 640
    k = G / rg
    h_r = resize(height, rg)
    s_r = slope_degrees(h_r, mg * k)
    water_r = resize(water.astype(np.float32), rg) > 0.5
    forest_r = resize(W["OldForest"], rg)
    border_r = resize(border, rg)
    road_cost = 1.0 + forest_r * 0.5 + np.where(s_r > 20, 80.0, 0.0) + np.where(water_r, 30.0, 0.0) + border_r * 200
    nodes = [s["px"] for s in settlements]
    nn = len(nodes)
    dist = np.array([[math.dist(a, b) for b in nodes] for a in nodes])
    in_tree, edges = {0}, []
    while len(in_tree) < nn:
        best = min(((dist[i, j], i, j) for i in in_tree for j in range(nn) if j not in in_tree))
        edges.append((best[1], best[2]))
        in_tree.add(best[2])
    for i in range(nn):  # loops: connect each node to its 2nd nearest if not already
        order = np.argsort(dist[i])
        j = int(order[2]) if nn > 2 else int(order[1])
        if (i, j) not in edges and (j, i) not in edges and dist[i, j] * mg < 6000:
            edges.append((i, j))
    roads = []
    for i, j in edges:
        a = (min(rg - 1, int(nodes[i][1] / k)), min(rg - 1, int(nodes[i][0] / k)))
        b = (min(rg - 1, int(nodes[j][1] / k)), min(rg - 1, int(nodes[j][0] / k)))
        p = astar(road_cost.astype(np.float64), a, b, h_r, slope_weight=1.0, cell=mg * k)
        if p:
            pts = np.array([(x + 0.5, y + 0.5) for y, x in p], np.float32) * k
            roads.append({"from": settlements[i]["name"], "to": settlements[j]["name"], "px": chaikin(simplify(pts, k * 3), 3)})

    # ------------------------------------------------------------------------------------
    # 6. Points of interest
    # ------------------------------------------------------------------------------------
    log("points of interest", t0)
    road_d_macro = np.full((G, G), 1e6, np.float32)
    for r in roads:
        road_d_macro = np.minimum(road_d_macro, distance_to_polyline(G, r["px"], 768, 200.0 / mg) * mg)
    slope_m = slope_degrees(height, mg)
    pois = []
    for region in RKEY:
        for ptype, count, archetype, group in POIS[region]:
            for _ in range(count):
                ok = (W[region] > 0.7) & ~water & (border < 0.1) & (road_d_macro > 60) & (slope_m < (30 if "cave" in ptype else 14))
                if ptype in ("dragon_cave", "mine", "ice_cave", "cave"):
                    ok &= box_blur(slope_m, 4) > 12  # caves sit at hill sides
                for s in settlements:
                    ok &= np.sqrt((gx_all - s["px"][0]) ** 2 + (gy_all - s["px"][1]) ** 2) * mg > s["radius_m"] + 600
                for p in pois:
                    ok &= np.sqrt((gx_all - p["px"][0]) ** 2 + (gy_all - p["px"][1]) ** 2) * mg > 700
                cand = np.argwhere(ok)
                if len(cand) == 0:
                    continue
                y, x = cand[rng.integers(len(cand))]
                pois.append({"type": ptype, "region": region, "px": (int(x), int(y)), "archetype": archetype, "group": group})

    # ------------------------------------------------------------------------------------
    # 7. Full resolution: upsample, detail, river channels, roads
    # ------------------------------------------------------------------------------------
    log(f"upsampling to {size}px", t0)
    n = size
    full = resize(height, n)
    full += tiled_detail(n, rng) * 1.4 * resize(1 - W["DarkLands"] * 0.7, n)
    scale = n / G

    river_d = np.full((n, n), 1e6, np.float32)
    river_w = np.zeros((n, n), np.float32)
    for pts in rivers_px:
        fp = pts * scale
        d = distance_to_polyline(n, fp, 1024, 120.0 / m) * m
        t = nearest_index_along(fp, n, 256)
        half_w = 5.0 + 10.0 * t
        samples = bilinear_sample(full, fp[:, 0], fp[:, 1])
        bed = np.interp(t.ravel(), np.linspace(0, 1, len(samples)), np.minimum.accumulate(samples) - 2.0).reshape(n, n)
        channel = d < half_w + 6
        full = np.where(channel, np.minimum(full, bed + np.clip(d - half_w, 0, None) * 0.5 - 1.5 * (d < half_w)), full)
        river_w = np.where(d < river_d, half_w, river_w)
        river_d = np.minimum(river_d, d)
        del d, t, bed, channel

    road_d = np.full((n, n), 1e6, np.float32)
    for r in roads:
        road_d = np.minimum(road_d, distance_to_polyline(n, r["px"] * scale, 1536, 40.0 / m) * m)
    road_flat = box_blur(full, max(1, int(5 / m)))
    rb = smoothstep(8.0, 2.5, road_d) * 0.75 * (river_d > river_w + 2)
    full = full * (1 - rb) + road_flat * rb
    del road_flat, rb

    # ------------------------------------------------------------------------------------
    # 8. Layers and forest density
    # ------------------------------------------------------------------------------------
    log("layers", t0)
    slope = slope_degrees(full, m)
    Wf = {key: resize(W[key], n) for key in RKEY}
    lake_d_f = resize(lake_d, n)
    ponds_f = resize(ponds, n)
    water_dist = np.minimum(np.minimum(river_d - river_w, (lake_d_f - 1.0) * 400.0), np.where(ponds_f > 0.01, 0.0, 50.0))
    lay_noise = tiled_detail(n, rng) * 0.25 + resize(spectral_noise(G, 2.2, rng, high_cut=200), n) * 0.5 + 0.5
    snowline = 1050.0 - Wf["Northlands"] * 820.0 + lay_noise * 90.0

    forest = (Wf["OldForest"] * 1.15 + Wf["Northlands"] * 0.55 + Wf["Highlands"] * 0.35 + Wf["DarkLands"] * 0.4
              + Wf["GreenLands"] * 0.05 + (lay_noise - 0.55) * 0.9)
    copses = smoothstep(0.72, 0.85, resize(spectral_noise(G, 2.4, rng, high_cut=250), n) * 0.5 + 0.5) * Wf["GreenLands"]
    forest = np.maximum(forest, copses)
    forest = np.clip(forest, 0, 1) * smoothstep(38, 26, slope) * smoothstep(10, 28, road_d) * smoothstep(4, 20, water_dist)
    forest *= 1 - smoothstep(snowline - 80, snowline + 20, full)
    for s in settlements:
        cx, cy = s["px"][0] * scale, s["px"][1] * scale
        x0, x1 = int(max(cx - s["radius_m"] * 2 / m, 0)), int(min(cx + s["radius_m"] * 2 / m, n))
        y0, y1 = int(max(cy - s["radius_m"] * 2 / m, 0)), int(min(cy + s["radius_m"] * 2 / m, n))
        yy, xx = np.mgrid[y0:y1, x0:x1]
        dd = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) * m
        forest[y0:y1, x0:x1] *= smoothstep(s["radius_m"] * 1.1, s["radius_m"] * 1.6, dd)

    layers = {
        "Snow": smoothstep(snowline - 20, snowline + 40, full) * (1 - smoothstep(42, 55, slope)),
        "Rock": smoothstep(30, 42, slope) + Wf["Highlands"] * smoothstep(20, 32, slope) * 0.6,
        "Road": smoothstep(5.5, 2.0, road_d),
        "Sand": smoothstep(4.0, 0.0, water_dist) * (1 - Wf["DarkLands"]),
        "Mud": smoothstep(14.0, 3.0, water_dist) * 0.8 + Wf["DarkLands"] * smoothstep(0.35, 0.75, lay_noise),
        "ForestFloor": smoothstep(0.25, 0.6, forest),
        "Meadow": smoothstep(0.55, 0.75, resize(spectral_noise(G, 2.4, rng, high_cut=180), n) * 0.5 + 0.5) * Wf["GreenLands"],
        "Grass": np.ones((n, n), np.float32),
    }
    order = ["Snow", "Rock", "Road", "Sand", "Mud", "ForestFloor", "Meadow", "Grass"]
    remaining = np.ones((n, n), np.float32)
    final = {}
    for name in order:
        w = np.clip(layers[name], 0, 1) * remaining
        final[name] = w.astype(np.float32)
        remaining -= w
        Image.fromarray(np.clip(w * 255 + 0.5, 0, 255).astype(np.uint8)).save(os.path.join(out, "layers", f"{name}.png"))
    del layers, remaining
    Image.fromarray(np.clip(forest * 255 + 0.5, 0, 255).astype(np.uint8)).save(os.path.join(out, "forest_density.png"))

    # ------------------------------------------------------------------------------------
    # 9. Export heightmap + layout
    # ------------------------------------------------------------------------------------
    log("heightmap + layout", t0)
    hmin, hmax = float(full.min()) - 5, float(full.max()) + 5
    z_scale = math.ceil((hmax - hmin) * 100 * 128 / 65535 * 10) / 10
    Image.fromarray(np.clip((full - hmin) * 100 / (z_scale / 128), 0, 65535).astype(np.uint16)).save(os.path.join(out, "heightmap.png"))
    xy = m * 100
    loc_x = loc_y = -(n - 1) * 0.5 * xy
    loc_z = hmin * 100 + 32768 * z_scale / 128

    def world_px(px, py):
        hz = float(bilinear_sample(full, np.array([px], np.float32), np.array([py], np.float32))[0])
        return [round(loc_x + px * xy, 1), round(loc_y + py * xy, 1), round(hz * 100, 1)]

    def world_macro(p):
        return world_px(p[0] * scale, p[1] * scale)

    # Region volumes: 1 km grid, dominant region per cell, merged into horizontal strips.
    cell = int(round(1000 / mg))
    boxes = []
    for gy in range(0, G, cell):
        row = []
        for gx in range(0, G, cell):
            block = [W[key][gy:gy + cell, gx:gx + cell].mean() for key in RKEY]
            row.append(int(np.argmax(block)))
        start = 0
        for i in range(1, len(row) + 1):
            if i == len(row) or row[i] != row[start]:
                x0, x1 = start * cell * mg, i * cell * mg
                y0, y1 = gy * mg, min(gy + cell, G) * mg
                boxes.append({"region": RKEY[row[start]], "center": [loc_x + (x0 + x1) * 50, loc_y + (y0 + y1) * 50, 0.0],
                              "extent": [(x1 - x0) * 50, (y1 - y0) * 50, 300000.0]})
                start = i

    layout = {
        "generator": "Tools/WorldGen/generate_world.py",
        "format": "world-v1",
        "seed": seed, "size_px": n, "meters_per_px": m, "north": "-Y",
        "landscape": {
            "location": [loc_x, loc_y, round(loc_z, 1)], "scale": [xy, xy, z_scale],
            "height_min_m": round(hmin, 1), "height_max_m": round(hmax, 1),
            "recommended_section_size": 255, "recommended_sections_per_component": 2 if n > 4033 else 1,
            "layers": order,
        },
        "regions": [{"key": r["key"], "name": r["name"], "tag": r["tag"], "climate": r["climate"]} for r in REGIONS],
        "region_boxes": boxes,
        "lakes": [{"name": l["name"], "center": world_px(l["center_uv"][0] * n, l["center_uv"][1] * n),
                   "radii_cm": [l["radii_uv"][0] * n * xy, l["radii_uv"][1] * n * xy],
                   "level_cm": round(l["level"] * 100 - 300, 1)} for l in lake_info],
        "rivers": [[world_px(float(x), float(y)) for x, y in simplify(p * scale, 50 / m)] for p in rivers_px],
        "settlements": [{"name": s["name"], "region": s["region"], "kind": s["kind"], "buildings": s["buildings"],
                         "radius_cm": s["radius_m"] * 100.0, "seed": s["seed"], "center": world_macro(s["px"])} for s in settlements],
        "roads": [{"from": r["from"], "to": r["to"], "points": [world_px(float(x), float(y)) for x, y in simplify(r["px"] * scale, 30 / m)]} for r in roads],
        "poi": [{"type": p["type"], "region": p["region"], "archetype": p["archetype"], "group": p["group"],
                 "location": world_macro(p["px"])} for p in pois],
    }
    with open(os.path.join(out, "layout.json"), "w", encoding="utf-8") as f:
        json.dump(layout, f, indent=1, ensure_ascii=False)

    # ------------------------------------------------------------------------------------
    # 10. Vegetation (region-aware species)
    # ------------------------------------------------------------------------------------
    log("vegetation", t0)
    scatter(out, rng, full, slope, forest, final, Wf, road_d, water_dist, snowline, settlements, scale, m, (loc_x, loc_y, xy))

    # ------------------------------------------------------------------------------------
    # 11. Preview
    # ------------------------------------------------------------------------------------
    log("preview", t0)
    preview(out, full, final, forest, river_d, river_w, lake_d_f, ponds_f, roads, settlements, pois, rivers_px, scale, m, Wf)
    log(f"done: {km:.1f} x {km:.1f} km, {hmin:.0f}..{hmax:.0f} m, {len(settlements)} settlements, "
        f"{len(roads)} roads, {len(pois)} POIs, {len(rivers_px)} rivers, {len(lakes)} lakes", t0)


SPECIES = {  # region -> list of (mesh, weight)
    "GreenLands": [("SM_Oak_01", 4), ("SM_Oak_02", 3), ("SM_Beech_01", 3)],
    "OldForest": [("SM_Oak_01", 3), ("SM_Oak_02", 3), ("SM_Beech_01", 4), ("SM_DeadTree_01", 0.15)],
    "Highlands": [("SM_Pine_01", 5), ("SM_Pine_02", 4), ("SM_Beech_01", 1)],
    "DarkLands": [("SM_DeadTree_01", 4), ("SM_Pine_02", 3), ("SM_Oak_02", 1)],
    "Northlands": [("SM_Pine_01", 5), ("SM_Pine_02", 5)],
}


def scatter(out, rng, height, slope, forest, layers, Wf, road_d, water_dist, snowline, settlements, scale, m, frame, cell_m=256.0):
    n = height.shape[0]
    loc_x, loc_y, xy = frame
    cells: dict = {}

    def jittered(spacing):
        step = spacing / m
        g = np.arange(step * 0.5, n - 1, step, dtype=np.float32)
        gx, gy = np.meshgrid(g, g)
        gx = np.clip(gx + rng.uniform(-0.45, 0.45, gx.shape).astype(np.float32) * step, 0, n - 1.01).ravel()
        gy = np.clip(gy + rng.uniform(-0.45, 0.45, gy.shape).astype(np.float32) * step, 0, n - 1.01).ravel()
        return gx, gy

    def at(field, gx, gy):
        return field[gy.astype(np.int64), gx.astype(np.int64)]

    def emit(mesh, px, py, scale_range, sink):
        if len(px) == 0:
            return
        hz = bilinear_sample(height, px, py) - sink
        sc = rng.uniform(*scale_range, len(px))
        yaw = rng.uniform(0, 360, len(px))
        cx = (px * m // cell_m).astype(int)
        cy = (py * m // cell_m).astype(int)
        for i in range(len(px)):
            cells.setdefault((int(cx[i]), int(cy[i])), {}).setdefault(mesh, []).append(
                [round(float(loc_x + px[i] * xy), 1), round(float(loc_y + py[i] * xy), 1), round(float(hz[i]) * 100, 1),
                 round(float(yaw[i]), 1), round(float(sc[i]), 3)])

    # Trees: pick species by the dominant region at each point.
    gx, gy = jittered(7.5)
    keep = rng.random(len(gx)) < at(forest, gx, gy) * 0.85
    gx, gy = gx[keep], gy[keep]
    reg = np.argmax(np.stack([at(Wf[k], gx, gy) for k in RKEY]), axis=0)
    for ri, key in enumerate(RKEY):
        sel = reg == ri
        names = [s for s, _ in SPECIES[key]]
        probs = np.array([w for _, w in SPECIES[key]], np.float64)
        choice = rng.choice(len(names), size=int(sel.sum()), p=probs / probs.sum())
        for ci, mesh in enumerate(names):
            mask = choice == ci
            emit(mesh, gx[sel][mask], gy[sel][mask], (0.75, 1.25), 0.3)

    # Solitary trees in the open green lands.
    gx, gy = jittered(50.0)
    ok = (at(Wf["GreenLands"], gx, gy) > 0.6) & (at(road_d, gx, gy) > 12) & (at(water_dist, gx, gy) > 10) & (rng.random(len(gx)) < 0.2) \
        & (at(forest, gx, gy) < 0.2)
    emit("SM_Oak_01", gx[ok], gy[ok], (1.0, 1.4), 0.3)

    # Bushes at forest edges.
    gx, gy = jittered(5.5)
    d = at(forest, gx, gy)
    ok = (rng.random(len(gx)) < np.exp(-((d - 0.35) / 0.18) ** 2) * 0.45) & (at(road_d, gx, gy) > 4) & (at(water_dist, gx, gy) > 2) & (at(slope, gx, gy) < 35)
    which = rng.random(int(ok.sum()))
    emit("SM_Bush_01", gx[ok][which < 0.5], gy[ok][which < 0.5], (0.7, 1.3), 0.1)
    emit("SM_Bush_02", gx[ok][which >= 0.5], gy[ok][which >= 0.5], (0.6, 1.1), 0.1)

    # Rocks, boulders, cliffs.
    gx, gy = jittered(10.0)
    chance = at(layers["Rock"], gx, gy) * 0.3 + at(Wf["Highlands"], gx, gy) * 0.03 + 0.004
    ok = (rng.random(len(gx)) < chance) & (at(road_d, gx, gy) > 5) & (at(water_dist, gx, gy) > 1)
    kind = rng.integers(0, 4, int(ok.sum()))
    for kk in range(4):
        emit(f"SM_Rock_{kk + 1:02d}", gx[ok][kind == kk], gy[ok][kind == kk], (0.6, 1.7), 0.2)
    gx, gy = jittered(45.0)
    sl = at(slope, gx, gy)
    ok = (sl > 24) & (rng.random(len(gx)) < 0.35)
    emit("SM_Boulder_01", gx[ok], gy[ok], (0.6, 1.5), 1.0)
    ok = (sl > 40) & (rng.random(len(gx)) < 0.5)
    emit("SM_Cliff_01", gx[ok], gy[ok], (0.8, 1.8), 3.0)

    totals = {}
    for layers_ in cells.values():
        for mesh, inst in layers_.items():
            totals[mesh] = totals.get(mesh, 0) + len(inst)
    data = {"cell_size_cm": cell_m * 100, "totals": totals,
            "cells": [{"index": list(key), "center": [loc_x + (key[0] + 0.5) * cell_m * 100, loc_y + (key[1] + 0.5) * cell_m * 100],
                       "layers": val} for key, val in sorted(cells.items())]}
    with open(os.path.join(out, "vegetation.json"), "w", encoding="utf-8") as f:
        json.dump(data, f, separators=(",", ":"))
    print("    vegetation: " + ", ".join(f"{k} {v}" for k, v in sorted(totals.items())) + f"  (total {sum(totals.values())})")


def preview(out, height, final, forest, river_d, river_w, lake_d, ponds, roads, settlements, pois, rivers_px, scale, m, Wf, pv=1400):
    n = height.shape[0]
    hp = resize(height, pv)
    gy, gx = np.gradient(hp, m * n / pv)
    nrm = np.dstack([-gx, -gy, np.ones_like(gx)])
    nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
    sun = np.array([-0.5, -0.6, 0.62]) / np.linalg.norm([-0.5, -0.6, 0.62])
    light = np.clip(0.25 + 0.75 * (nrm @ sun), 0.25, 1.1)
    colors = {"Grass": (88, 128, 60), "Meadow": (132, 150, 70), "ForestFloor": (42, 78, 38), "Rock": (120, 112, 104),
              "Snow": (236, 238, 242), "Sand": (196, 182, 140), "Mud": (80, 70, 50), "Road": (150, 120, 84)}
    rgb = np.zeros((pv, pv, 3), np.float32)
    for name, col in colors.items():
        rgb += resize(final[name], pv)[..., None] * np.array(col, np.float32)
    trees = resize(forest, pv)[..., None]
    dark = resize(Wf["DarkLands"], pv)[..., None]
    tree_col = np.array((28, 58, 30), np.float32) * (1 - dark) + np.array((40, 42, 32), np.float32) * dark
    rgb = rgb * (1 - trees * 0.5) + tree_col * trees * 0.5
    rgb *= light[..., None]
    water = (resize(river_d, pv) < resize(river_w, pv) + 3 * m) | (resize(lake_d, pv) < 1.0) | (resize(ponds, pv) > 0.05)
    rgb[water] = (48, 92, 140)
    img = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8))
    draw = ImageDraw.Draw(img)
    sc = pv / n
    for r in roads:
        pts = [(float(x * scale * sc), float(y * scale * sc)) for x, y in r["px"]]
        draw.line(pts, fill=(205, 170, 110), width=2)
    icons = {"bandit_camp": (200, 40, 30), "wolf_den": (90, 90, 95), "ruins": (180, 160, 200), "castle_ruin": (180, 160, 200),
             "fortress_ruin": (180, 160, 200), "temple": (240, 240, 160), "shrine": (240, 240, 160), "crypt": (120, 60, 160),
             "graveyard": (120, 60, 160), "cave": (60, 40, 20), "mine": (60, 40, 20), "ice_cave": (150, 220, 255), "dragon_cave": (255, 90, 0)}
    for p in pois:
        x, y = p["px"][0] * scale * sc, p["px"][1] * scale * sc
        draw.rectangle([x - 4, y - 4, x + 4, y + 4], fill=icons.get(p["type"], (255, 255, 255)), outline=(0, 0, 0))
    for s in settlements:
        x, y = s["px"][0] * scale * sc, s["px"][1] * scale * sc
        r = {"town": 9, "village": 6, "hamlet": 4}[s["kind"]]
        draw.ellipse([x - r, y - r, x + r, y + r], fill=(250, 220, 90), outline=(60, 40, 0))
        draw.text((x + r + 3, y - 6), s["name"], fill=(255, 255, 255))
    img.save(os.path.join(out, "preview.png"))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--size", type=int, default=8129, choices=[2017, 4033, 8129])
    parser.add_argument("--meters-per-px", type=float, default=2.0)
    parser.add_argument("--seed", type=int, default=7)
    parser.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "output"))
    args = parser.parse_args()
    generate(args.size, args.meters_per_px, args.seed, args.out)


if __name__ == "__main__":
    main()
