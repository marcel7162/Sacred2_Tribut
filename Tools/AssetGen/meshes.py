#!/usr/bin/env python3
"""
Ancient Realms - procedural mesh generator (original content).

Writes binary glTF files (meters, +Y up) to SourceArt/Meshes/<Category>/SM_<Name>.glb.
Material slot names (MI_Bark, MI_Leaves, MI_Rock, ...) are matched by Tools/Unreal/ar_import_assets.py.

Categories: Rocks, Trees, Foliage, Props, Weapons (common tier), WeaponsElemental (ornate fire/ice/poison/arcane).
"""
from __future__ import annotations

import argparse
import math
import os

import numpy as np

from meshkit import Mesh, fbm3, icosphere, normalize, rotation_matrix
from weapons import build_elemental

FOLIAGE = {"MI_Leaves", "MI_Needles"}
ATLAS = [(0.0, 0.0, 0.5, 0.5), (0.5, 0.0, 1.0, 0.5), (0.0, 0.5, 0.5, 1.0), (0.5, 0.5, 1.0, 1.0)]
UP = np.array([0.0, 1.0, 0.0])


# ---------------------------------------------------------------------------------------------
# Rocks
# ---------------------------------------------------------------------------------------------

def rock(name, seed, size, squash=(1.0, 0.7, 0.9), roughness=0.35, ridged=False, subdiv=4):
    rng = np.random.default_rng(seed)
    v, f = icosphere(subdiv)
    n = fbm3(v * 1.6 + rng.uniform(0, 50, 3), seed, octaves=5, ridged=ridged)
    n = n / (np.abs(n).max() + 1e-9)
    # Planar facets: blend towards a few random cutting planes for a fractured look.
    pts = v * (1 + n[:, None] * roughness)
    for _ in range(rng.integers(3, 6)):
        pn = normalize(rng.normal(size=3))
        d = rng.uniform(0.55, 0.85)
        proj = pts @ pn
        over = np.maximum(proj - d, 0)
        pts = pts - np.outer(over * 0.85, pn)
    pts *= np.array(squash) * size * 0.5
    # Sink the bottom and flatten it so rocks sit on terrain.
    minY = pts[:, 1].min()
    pts[:, 1] -= minY + size * 0.12
    pts[:, 1] = np.maximum(pts[:, 1], -size * 0.12)
    m = Mesh(name)
    m.surface("MI_Rock", pts, f, uv_scale=0.5)
    return m


# ---------------------------------------------------------------------------------------------
# Trees
# ---------------------------------------------------------------------------------------------

def branch_path(start, direction, length, segments, gravity, rng, wobble=0.15):
    pts = [np.asarray(start, np.float64)]
    d = normalize(direction)
    step = length / segments
    for _ in range(segments):
        d = normalize(d + rng.normal(size=3) * wobble + UP * gravity)
        pts.append(pts[-1] + d * step)
    return np.array(pts)


def leaf_cluster(m, material, center, size, count, rng, crown_center, atlas=ATLAS, growth=None):
    for _ in range(count):
        offset = rng.normal(size=3) * size * 0.35
        base = center + offset
        up = normalize((growth if growth is not None else normalize(offset + UP * 0.3)) + rng.normal(size=3) * 0.5)
        side = normalize(np.cross(up, rng.normal(size=3)))
        s = size * rng.uniform(0.7, 1.2)
        m.card(material, base - up * s * 0.3, up, side, s, s, atlas[rng.integers(len(atlas))], normal_from=crown_center)


def broadleaf(name, seed, height=13.0, crown=0.55, trunk_r=0.45):
    rng = np.random.default_rng(seed)
    m = Mesh(name)
    lean = normalize(UP + rng.normal(size=3) * 0.08 * np.array([1, 0, 1]))
    trunk = branch_path([0, -0.3, 0], lean, height * crown + 0.3, 8, 0.12, rng, wobble=0.05)
    radii = np.linspace(trunk_r, trunk_r * 0.55, len(trunk))
    radii[0] *= 1.5  # root flare
    m.tube("MI_Bark", trunk, radii, sides=10, v_scale=0.5)
    crown_center = trunk[-1] + UP * height * (1 - crown) * 0.45
    tips = []
    n_main = rng.integers(5, 8)
    for i in range(n_main):
        t = rng.uniform(0.55, 1.0)
        k = min(int(t * (len(trunk) - 1)), len(trunk) - 2)
        start = trunk[k]
        ang = 2 * math.pi * i / n_main + rng.uniform(-0.4, 0.4)
        out = np.array([math.cos(ang), 0, math.sin(ang)])
        d = normalize(out + UP * rng.uniform(0.5, 1.2))
        length = height * rng.uniform(0.28, 0.42)
        path = branch_path(start, d, length, 6, 0.06, rng)
        m.tube("MI_Bark", path, np.linspace(radii[k] * 0.55, 0.05, len(path)), sides=6, v_scale=0.5)
        tips.append((path[-1], d))
        for j in range(rng.integers(2, 4)):
            kk = rng.integers(2, len(path) - 1)
            d2 = normalize(d + rng.normal(size=3) * 0.7 + UP * 0.3)
            sub = branch_path(path[kk], d2, length * rng.uniform(0.3, 0.5), 4, 0.05, rng)
            m.tube("MI_Bark", sub, np.linspace(0.06, 0.02, len(sub)), sides=4, v_scale=0.5)
            tips.append((sub[-1], d2))
    for tip, d in tips:
        leaf_cluster(m, "MI_Leaves", tip, height * 0.17, 9, rng, crown_center)
    # Fill the crown interior so it does not look hollow.
    for _ in range(14):
        p = crown_center + rng.normal(size=3) * np.array([1, 0.6, 1]) * height * 0.16
        leaf_cluster(m, "MI_Leaves", p, height * 0.15, 4, rng, crown_center)
    return m


def conifer(name, seed, height=17.0, trunk_r=0.35):
    rng = np.random.default_rng(seed)
    m = Mesh(name)
    trunk = branch_path([0, -0.3, 0], UP, height, 10, 0.0, rng, wobble=0.02)
    radii = np.linspace(trunk_r, 0.03, len(trunk))
    radii[0] *= 1.4
    m.tube("MI_Bark", trunk, radii, sides=8, v_scale=0.5)
    whorls = int(height / 0.9)
    for w in range(whorls):
        t = 0.18 + 0.8 * w / whorls
        y = height * t
        k = t * (len(trunk) - 1)
        base = trunk[int(k)] * (1 - (k % 1)) + trunk[min(int(k) + 1, len(trunk) - 1)] * (k % 1)
        reach = (1 - t) ** 0.9 * height * 0.28 + 0.4
        count = rng.integers(4, 7)
        for b in range(count):
            ang = 2 * math.pi * (b + rng.uniform(-0.3, 0.3)) / count + w * 0.7
            out = np.array([math.cos(ang), 0, math.sin(ang)])
            d = normalize(out + UP * rng.uniform(-0.25, 0.05))
            path = branch_path(base, d, reach, 3, -0.12, rng, wobble=0.05)
            if reach > 1.2:
                m.tube("MI_Bark", path, np.linspace(0.05, 0.015, len(path)), sides=4, v_scale=0.5)
            # Needle cards lie along the branch, slightly tilted, two crossed per segment.
            for s in range(len(path) - 1):
                seg_dir = normalize(path[s + 1] - path[s])
                for roll in (0.0, 1.3):
                    side = rotation_matrix(seg_dir, roll) @ normalize(np.cross(seg_dir, UP) + 1e-6)
                    m.card("MI_Needles", path[s] - seg_dir * 0.1, seg_dir, side,
                           reach * 0.55 + 0.3, np.linalg.norm(path[s + 1] - path[s]) * 1.4,
                           ATLAS[rng.integers(4)])
    # Top tuft.
    leaf_cluster(m, "MI_Needles", trunk[-1], 1.0, 4, rng, trunk[-1] - UP, growth=UP)
    return m


def dead_tree(name, seed, height=10.0):
    rng = np.random.default_rng(seed)
    m = Mesh(name)
    trunk = branch_path([0, -0.3, 0], UP, height * 0.8, 7, 0.0, rng, wobble=0.1)
    radii = np.linspace(0.4, 0.12, len(trunk))
    radii[0] *= 1.5
    m.tube("MI_Bark", trunk, radii, sides=8, v_scale=0.5, cap=True)
    for i in range(rng.integers(4, 7)):
        k = rng.integers(2, len(trunk) - 1)
        d = normalize(rng.normal(size=3) * np.array([1, 0, 1]) + UP * rng.uniform(0.2, 0.9))
        path = branch_path(trunk[k], d, height * rng.uniform(0.2, 0.35), 5, 0.02, rng, wobble=0.25)
        m.tube("MI_Bark", path, np.linspace(radii[k] * 0.5, 0.02, len(path)), sides=5, v_scale=0.5)
    return m


def bush(name, seed, size=1.6):
    rng = np.random.default_rng(seed)
    m = Mesh(name)
    center = UP * size * 0.45
    for i in range(7):
        d = normalize(rng.normal(size=3) * np.array([1, 0, 1]) + UP * 1.2)
        path = branch_path([0, 0, 0], d, size * 0.7, 3, 0.0, rng, wobble=0.2)
        m.tube("MI_Bark", path, np.linspace(0.04, 0.012, len(path)), sides=4)
        leaf_cluster(m, "MI_Leaves", path[-1], size * 0.45, 6, rng, center)
    for _ in range(6):
        leaf_cluster(m, "MI_Leaves", center + rng.normal(size=3) * size * 0.2, size * 0.4, 3, rng, center)
    return m


# ---------------------------------------------------------------------------------------------
# Props
# ---------------------------------------------------------------------------------------------

def barrel(name="SM_Barrel"):
    m = Mesh(name)
    h, r = 1.0, 0.34
    ys = np.linspace(0, h, 9)
    radii = r * (1 + 0.12 * np.sin(np.pi * ys / h))
    m.tube("MI_Planks", np.stack([np.zeros_like(ys), ys, np.zeros_like(ys)], 1), radii, sides=16, v_scale=1.0)
    for y in (0.12, 0.38, 0.62, 0.88):
        rr = r * (1 + 0.12 * math.sin(math.pi * y)) + 0.012
        m.tube("MI_Metal", [[0, y - 0.025, 0], [0, y + 0.025, 0]], rr, sides=16)
    for y, s in ((h - 0.03, 1), (0.03, -1)):
        m.tube("MI_Planks", [[0, y, 0], [0, y + 0.001 * s, 0]], r * 1.08, sides=16, cap=True)
    return m


def crate(name="SM_Crate", size=0.8):
    m = Mesh(name)
    s = size
    m.box("MI_Planks", [0, s / 2, 0], [s * 0.96] * 3)
    t = 0.06
    for x in (-1, 1):
        for z in (-1, 1):
            m.box("MI_Timber", [x * (s / 2 - t / 2), s / 2, z * (s / 2 - t / 2)], [t + 0.01, s, t + 0.01])
    for y in (t / 2, s - t / 2):
        for z in (-1, 1):
            m.box("MI_Timber", [0, y, z * (s / 2 - t / 2)], [s, t, t + 0.01])
        for x in (-1, 1):
            m.box("MI_Timber", [x * (s / 2 - t / 2), y, 0], [t + 0.01, t, s])
    return m


def fence(name="SM_Fence", length=2.5):
    m = Mesh(name)
    for x in (-length / 2, length / 2):
        m.box("MI_Timber", [x, 0.55, 0], [0.12, 1.3, 0.12], rot=rotation_matrix(UP, 0.1 * x))
    for y in (0.45, 0.9):
        m.box("MI_Planks", [0, y, 0.07], [length + 0.2, 0.1, 0.04], rot=rotation_matrix([0, 0, 1], 0.02 * (y - 0.6)))
    return m


def log_pile(name="SM_LogPile", seed=3):
    rng = np.random.default_rng(seed)
    m = Mesh(name)
    rows = [5, 4, 3]
    for r, count in enumerate(rows):
        for i in range(count):
            x = (i - (count - 1) / 2) * 0.32
            y = 0.15 + r * 0.27
            L = rng.uniform(1.6, 1.9)
            z0 = rng.uniform(-0.1, 0.1)
            m.tube("MI_Bark", [[x, y, z0 - L / 2], [x, y, z0 + L / 2]], 0.15, sides=10, cap=True)
    return m


def sack(name="SM_Sack", seed=5):
    m = Mesh(name)
    v, f = icosphere(3)
    p = v.copy()
    p[:, 1] = (p[:, 1] + 1) * 0.35
    p[:, [0, 2]] *= 0.3 * (1 + 0.15 * np.cos(p[:, 1] * 6))[:, None]
    p[:, 1] = np.maximum(p[:, 1], 0.0)
    p += np.outer(fbm3(v * 3, seed, octaves=3), [0.02, 0.02, 0.02])
    m.surface("MI_Cloth", p, f, uv_scale=1.5)
    m.tube("MI_Cloth", [[0, 0.68, 0], [0, 0.82, 0]], [0.06, 0.1], sides=8)
    return m


def anvil(name="SM_Anvil"):
    m = Mesh(name)
    m.tube("MI_Bark", [[0, 0, 0], [0, 0.55, 0]], 0.3, sides=12, cap=True)  # stump
    m.box("MI_Metal", [0, 0.62, 0], [0.22, 0.14, 0.22])
    m.box("MI_Metal", [0, 0.74, 0], [0.62, 0.12, 0.2])
    m.tube("MI_Metal", [[0.31, 0.74, 0], [0.5, 0.76, 0]], [0.06, 0.005], sides=8)
    return m


def bench(name="SM_Bench", length=1.8):
    m = Mesh(name)
    m.box("MI_Planks", [0, 0.45, 0], [length, 0.06, 0.32])
    for x in (-length / 2 + 0.2, length / 2 - 0.2):
        m.box("MI_Timber", [x, 0.21, 0], [0.08, 0.42, 0.28])
    return m


def table(name="SM_Table"):
    m = Mesh(name)
    m.box("MI_Planks", [0, 0.76, 0], [1.6, 0.06, 0.9])
    for x in (-0.7, 0.7):
        for z in (-0.35, 0.35):
            m.box("MI_Timber", [x, 0.37, z], [0.08, 0.74, 0.08])
    return m


def market_stall(name="SM_MarketStall"):
    m = Mesh(name)
    m.box("MI_Planks", [0, 0.5, 0.4], [2.4, 0.08, 0.9])
    m.box("MI_Planks", [0, 0.25, 0.83], [2.4, 0.5, 0.04])
    for x in (-1.15, 1.15):
        for z, h in ((0.85, 2.3), (-0.6, 2.6)):
            m.box("MI_Timber", [x, h / 2, z], [0.1, h, 0.1])
    tilt = rotation_matrix([1, 0, 0], -0.2)
    m.box("MI_Cloth", [0, 2.5, 0.12], [2.7, 0.03, 1.8], rot=tilt)
    return m


def cart(name="SM_Cart"):
    m = Mesh(name)
    m.box("MI_Planks", [0, 0.7, 0], [2.0, 0.08, 1.2])
    for z in (-0.6, 0.6):
        m.box("MI_Planks", [0, 0.9, z], [2.0, 0.35, 0.05])
    for x in (-1.0, 1.0):
        m.box("MI_Planks", [x, 0.9, 0], [0.05, 0.35, 1.2])
    for z in (-0.68, 0.68):
        ring = [[0.45 * math.cos(a), 0.5 + 0.45 * math.sin(a), z] for a in np.linspace(0, 2 * math.pi, 25)]
        m.tube("MI_Timber", ring, 0.04, sides=6)
        for a in np.linspace(0, math.pi, 4, endpoint=False):
            m.box("MI_Timber", [0, 0.5, z], [0.9, 0.05, 0.04], rot=rotation_matrix([0, 0, 1], a))
    m.tube("MI_Metal", [[0, 0.5, -0.75], [0, 0.5, 0.75]], 0.04, sides=8)
    for z in (-0.35, 0.35):
        m.box("MI_Timber", [1.9, 0.7, z], [1.8, 0.07, 0.07])
    return m


def signpost(name="SM_Signpost"):
    m = Mesh(name)
    m.box("MI_Timber", [0, 1.2, 0], [0.12, 2.4, 0.12])
    for y, a in ((2.0, 0.3), (1.65, -0.5)):
        m.box("MI_Planks", [0.45, y, 0], [0.9, 0.22, 0.04], rot=rotation_matrix(UP, a))
    return m


# ---------------------------------------------------------------------------------------------
# Weapons (grip at origin, blade along +Y; Unreal sockets attach at the grip)
# ---------------------------------------------------------------------------------------------

def blade(m, length, width, thickness, y0, material="MI_Metal", tip=0.18):
    """Diamond-section blade from y0 to y0+length with a pointed tip."""
    stations = np.linspace(0, 1, 9)
    pos, idx = [], []
    for t in stations:
        w = width * (1 - max(0, t - (1 - tip)) / tip) * (1 - 0.15 * t)
        y = y0 + t * length
        pos += [[-w / 2, y, 0], [0, y, thickness / 2], [w / 2, y, 0], [0, y, -thickness / 2]]
    for i in range(len(stations) - 1):
        for k in range(4):
            a = i * 4 + k
            b = i * 4 + (k + 1) % 4
            c = a + 4
            d = b + 4
            idx += [a, b, c, b, d, c]
    m.surface(material, np.array(pos), np.array(idx), uv_scale=2.0)


def sword(name="SM_Sword_OneHand", blade_len=0.8, grip_len=0.18, guard=0.24):
    m = Mesh(name)
    m.tube("MI_Leather", [[0, -0.02, 0], [0, grip_len, 0]], 0.017, sides=8)
    m.box("MI_Metal", [0, grip_len + 0.015, 0], [guard, 0.03, 0.04])
    m.tube("MI_Metal", [[0, -0.05, 0], [0, -0.02, 0]], 0.028, sides=10, cap=True)
    blade(m, blade_len, 0.05, 0.008, grip_len + 0.03)
    return m


def axe(name="SM_Axe"):
    m = Mesh(name)
    m.tube("MI_Timber", [[0, -0.05, 0], [0, 0.75, 0]], [0.02, 0.018], sides=8, cap=True)
    head = []
    pts = np.array([[0.02, 0.58, 0], [0.2, 0.52, 0], [0.24, 0.65, 0], [0.2, 0.78, 0], [0.02, 0.72, 0]])
    for z in (-0.012, 0.012):
        head += [p + [0, 0, z] for p in pts]
    head = np.array(head)
    f = [0, 1, 2, 0, 2, 3, 0, 3, 4, 5, 7, 6, 5, 8, 7, 5, 9, 8]
    for i in range(5):
        j = (i + 1) % 5
        f += [i, i + 5, j, j, i + 5, j + 5]
    m.surface("MI_Metal", head, f, uv_scale=2.0)
    m.box("MI_Metal", [-0.03, 0.65, 0], [0.06, 0.1, 0.04])
    return m


def hammer(name="SM_Hammer"):
    m = Mesh(name)
    m.tube("MI_Timber", [[0, -0.05, 0], [0, 0.85, 0]], 0.022, sides=8, cap=True)
    m.box("MI_Metal", [0, 0.82, 0], [0.26, 0.12, 0.12])
    m.tube("MI_Leather", [[0, 0.0, 0], [0, 0.22, 0]], 0.026, sides=8)
    return m


def staff(name="SM_Staff"):
    m = Mesh(name)
    rng = np.random.default_rng(9)
    path = branch_path([0, -0.6, 0], UP, 1.9, 8, 0.0, rng, wobble=0.03)
    m.tube("MI_Timber", path, np.linspace(0.02, 0.025, len(path)), sides=8, cap=True)
    top = path[-1]
    for a in range(3):
        d = rotation_matrix(UP, a * 2.1) @ normalize([1, 1.6, 0])
        claw = branch_path(top - UP * 0.05, d, 0.18, 3, 0.4, rng, wobble=0.05)
        m.tube("MI_Timber", claw, np.linspace(0.015, 0.004, len(claw)), sides=5)
    v, f = icosphere(2)
    m.surface("MI_Crystal", v * 0.06 * np.array([1, 1.5, 1]) + top + UP * 0.1, f)
    return m


def bow(name="SM_Bow"):
    m = Mesh(name)
    ys = np.linspace(-0.75, 0.75, 21)
    xs = -0.12 * (1 - (ys / 0.75) ** 2) + 0.05 * (ys / 0.75) ** 4
    m.tube("MI_Timber", np.stack([xs, ys, np.zeros_like(ys)], 1), 0.016 - 0.008 * np.abs(ys / 0.75), sides=6)
    m.tube("MI_Leather", [[xs[10], -0.08, 0], [xs[10], 0.08, 0]], 0.02, sides=8)
    m.tube("MI_Cloth", [[xs[0], ys[0], 0], [xs[-1], ys[-1], 0]], 0.002, sides=3)
    return m


def round_shield(name="SM_Shield_Round"):
    m = Mesh(name)
    m.tube("MI_Planks", [[0, 0, 0.0], [0, 0, 0.025]], 0.4, sides=24, cap=True)
    m.tube("MI_Planks", [[0, 0, 0.0], [0, 0, -0.0001]], 0.4, sides=24, cap=True)
    m.tube("MI_Metal", [[0, 0, -0.005], [0, 0, 0.03]], 0.41, sides=24)
    v, f = icosphere(2)
    m.surface("MI_Metal", v * np.array([0.08, 0.08, 0.05]) + [0, 0, 0.03], f)
    m.tube("MI_Leather", [[-0.1, 0, -0.03], [0.1, 0, -0.03]], 0.015, sides=6)
    return m


def dagger(name="SM_Dagger"):
    m = Mesh(name)
    m.tube("MI_Leather", [[0, -0.01, 0], [0, 0.1, 0]], 0.014, sides=8)
    m.box("MI_Metal", [0, 0.11, 0], [0.09, 0.02, 0.025])
    blade(m, 0.24, 0.035, 0.007, 0.12, tip=0.3)
    return m


# ---------------------------------------------------------------------------------------------

def build_all():
    out = {"Rocks": [], "Trees": [], "Foliage": [], "Props": [], "Weapons": [], "WeaponsElemental": []}
    for i, (size, squash, rough) in enumerate([(1.2, (1.0, 0.7, 0.85), 0.35), (2.0, (1.2, 0.6, 1.0), 0.3),
                                               (3.0, (1.0, 0.8, 0.9), 0.4), (1.5, (1.1, 0.5, 0.9), 0.25)]):
        out["Rocks"].append(rock(f"SM_Rock_{i + 1:02d}", 100 + i, size, squash, rough))
    out["Rocks"].append(rock("SM_Boulder_01", 120, 6.0, (1.1, 0.75, 1.0), 0.35, ridged=True))
    out["Rocks"].append(rock("SM_Cliff_01", 130, 14.0, (1.0, 1.4, 0.55), 0.45, ridged=True, subdiv=5))
    out["Trees"] += [broadleaf("SM_Oak_01", 1, 13.0, 0.5, 0.5), broadleaf("SM_Oak_02", 2, 11.0, 0.45, 0.42),
                     broadleaf("SM_Beech_01", 3, 17.0, 0.62, 0.38), conifer("SM_Pine_01", 4, 18.0),
                     conifer("SM_Pine_02", 5, 13.0, 0.28), dead_tree("SM_DeadTree_01", 6)]
    out["Foliage"] += [bush("SM_Bush_01", 7, 1.6), bush("SM_Bush_02", 8, 2.2)]
    out["Props"] += [barrel(), crate(), fence(), log_pile(), sack(), anvil(), bench(), table(), market_stall(), cart(), signpost()]
    out["Weapons"] += [sword(), sword("SM_Sword_TwoHand", 1.15, 0.32, 0.36), axe(), hammer(), dagger(), staff(), bow(), round_shield()]
    out["WeaponsElemental"] += build_elemental()
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "SourceArt", "Meshes"))
    args = parser.parse_args()
    for category, meshes in build_all().items():
        folder = os.path.join(args.out, category)
        os.makedirs(folder, exist_ok=True)
        for m in meshes:
            m.write_glb(os.path.join(folder, f"{m.name}.glb"), double_sided=FOLIAGE)
            lo, hi = m.bounds()
            print(f"  {category}/{m.name}: {m.triangle_count()} tris, size {np.round(hi - lo, 2).tolist()} m")


if __name__ == "__main__":
    main()
