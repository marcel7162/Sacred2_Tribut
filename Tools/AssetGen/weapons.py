"""
Ornate elemental weapons (original designs). Each weapon type exists in four elements whose
shape language and materials differ:

  Fire    : flame-waved blades, upswept flame horns, ember-glowing cores, blackened steel + gold
  Ice     : straight crystalline blades with glowing edges, radiating crystal shards, silver steel
  Poison  : barbed blades, down-hooked fangs, thorn wraps, green glow, dark bronze
  Arcane  : crescent guards with rings, floating orbs, violet glow, dark steel + silver

Material slots (resolved in Unreal by ar_import_assets.py):
  MI_Steel_<E>  blade/head metal      MI_Trim_<E>  guard / ornaments
  MI_Glow_<E>   emissive core / gems  MI_Wrap      leather grip wrapping
Orientation: grip at origin, blade/head along +Y (glTF), flat side facing Z.
"""
from __future__ import annotations

import math

import numpy as np

from meshkit import Mesh, icosphere, normalize, rotation_matrix

ELEMENTS = ("Fire", "Ice", "Poison", "Arcane")
UP = np.array([0.0, 1.0, 0.0])


# ---------------------------------------------------------------------------------------------
# Building blocks
# ---------------------------------------------------------------------------------------------

def blade(m: Mesh, material: str, y0: float, length: float, width_fn, thickness: float, stations: int = 28,
          offset_fn=None, z_scale: float = 1.0):
    """Lens/diamond-section blade. width_fn(t) = half width at t in [0, 1]; offset_fn shifts the
    center line sideways (curved / waved blades)."""
    ring = [(-1, 0), (-0.6, 0.55), (0, 1), (0.6, 0.55), (1, 0), (0.6, -0.55), (0, -1), (-0.6, -0.55)]
    pos, idx = [], []
    for i in range(stations + 1):
        t = i / stations
        w = max(width_fn(t), 0.0005)
        th = thickness * (1 - 0.6 * t) * z_scale
        cx = offset_fn(t) if offset_fn else 0.0
        y = y0 + t * length
        for rx, rz in ring:
            pos.append((cx + rx * w, y, rz * th))
    r = len(ring)
    for i in range(stations):
        for k in range(r):
            a, b = i * r + k, i * r + (k + 1) % r
            idx += [a, b, a + r, b, b + r, a + r]
    # Close the base.
    base = len(pos)
    pos.append((offset_fn(0) if offset_fn else 0.0, y0, 0))
    for k in range(r):
        idx += [base, (k + 1) % r, k]
    m.surface(material, np.array(pos), np.array(idx), uv_scale=2.0)


def crystal(m: Mesh, material: str, base, direction, length: float, radius: float, sides: int = 6):
    d = normalize(direction)
    pts = [np.asarray(base) - d * length * 0.1, np.asarray(base) + d * length * 0.25, np.asarray(base) + d * length * 0.7, np.asarray(base) + d * length]
    m.tube(material, pts, [radius * 0.3, radius, radius * 0.85, 0.0005], sides=sides)


def horn(m: Mesh, material: str, base, direction, bend_axis, length: float, radius: float, curl: float, segments: int = 10):
    """Tapered curved spike (guard arms, flame horns, fangs)."""
    pts = [np.asarray(base, np.float64)]
    d = normalize(direction)
    step = length / segments
    rot = rotation_matrix(bend_axis, curl / segments)
    for _ in range(segments):
        d = rot @ d
        pts.append(pts[-1] + d * step)
    radii = np.linspace(radius, 0.0008, len(pts))
    m.tube(material, pts, radii, sides=6)


def gem(m: Mesh, material: str, center, size, stretch=(1.0, 1.4, 0.8)):
    v, f = icosphere(1)
    m.surface(material, v * np.array(stretch) * size + np.asarray(center), f)


def wrapped_grip(m: Mesh, y0: float, y1: float, radius: float, trim: str):
    m.tube("MI_Wrap", [[0, y0, 0], [0, y1, 0]], radius, sides=10)
    turns = int((y1 - y0) / 0.028)
    for i in range(turns):
        y = y0 + (i + 0.5) * (y1 - y0) / turns
        ring = [[radius * 1.08 * math.cos(a), y + 0.006 * math.sin(a), radius * 1.08 * math.sin(a)] for a in np.linspace(0, 2 * math.pi, 13)]
        m.tube("MI_Wrap", ring, 0.004, sides=4)
    for y in (y0, y1):
        m.tube(trim, [[0, y - 0.008, 0], [0, y + 0.008, 0]], radius * 1.35, sides=12)


def pommel(m: Mesh, element: str, y: float, size: float):
    trim, glow = f"MI_Trim_{element}", f"MI_Glow_{element}"
    m.tube(trim, [[0, y + size * 0.4, 0], [0, y - size * 0.2, 0]], [size * 0.35, size * 0.55], sides=10)
    gem(m, glow, [0, y - size * 0.55, 0], size * 0.45)
    for a in range(4):
        ang = a * math.pi / 2 + math.pi / 4
        out = np.array([math.cos(ang), 0, math.sin(ang)])
        horn(m, trim, [0, y - size * 0.1, 0] + out * size * 0.3, out - UP * 0.6, np.cross(out, UP), size * 0.9, size * 0.08, -1.2)


def guard(m: Mesh, element: str, y: float, span: float, scale: float = 1.0):
    """Element-specific cross guard centered at height y, spreading along X."""
    trim, glow = f"MI_Trim_{element}", f"MI_Glow_{element}"
    m.box(trim, [0, y, 0], [span * 0.28, 0.06 * scale, 0.07 * scale])
    gem(m, glow, [0, y, 0.035 * scale], 0.03 * scale, (1.0, 1.3, 0.6))
    gem(m, glow, [0, y, -0.035 * scale], 0.03 * scale, (1.0, 1.3, 0.6))
    for side in (-1, 1):
        sx = np.array([side, 0.0, 0.0])
        fwd = np.array([0.0, 0.0, 1.0])
        if element == "Fire":
            # Upswept flame horns with a smaller counter-curl.
            horn(m, trim, [side * span * 0.12, y, 0], sx + UP * 0.3, fwd * side, span * 0.55, 0.022 * scale, 1.6)
            horn(m, trim, [side * span * 0.14, y - 0.01, 0], sx - UP * 0.4, -fwd * side, span * 0.3, 0.014 * scale, -1.1)
            horn(m, f"MI_Glow_{element}", [side * span * 0.18, y + 0.02, 0], sx * 0.3 + UP, fwd * side, span * 0.25, 0.01 * scale, 0.9)
        elif element == "Ice":
            for k, (ang, ln) in enumerate(((0.15, 0.55), (0.6, 0.38), (-0.35, 0.32))):
                d = normalize(sx * math.cos(ang) + UP * math.sin(ang))
                crystal(m, glow if k == 0 else trim, [side * span * 0.12, y, 0], d, span * ln, 0.022 * scale)
        elif element == "Poison":
            # Down-hooked fangs and a thorny secondary hook.
            horn(m, trim, [side * span * 0.12, y, 0], sx + UP * 0.2, -fwd * side, span * 0.5, 0.022 * scale, -2.0)
            horn(m, glow, [side * span * 0.16, y + 0.01, 0], sx * 0.4 + UP, -fwd * side, span * 0.22, 0.01 * scale, -0.6)
            for k in range(3):
                horn(m, trim, [side * span * (0.18 + 0.08 * k), y - 0.015, 0], -UP + sx * 0.2, fwd, span * 0.09, 0.008 * scale, 0.4)
        else:  # Arcane: crescent arms + ring
            horn(m, trim, [side * span * 0.12, y, 0], sx - UP * 0.3, fwd * side, span * 0.5, 0.02 * scale, 2.4)
    for side in (-1, 1):
        sx = np.array([side, 0.0, 0.0])
        # Second tier: short winglets towards the blade and a drop spike below - gives every guard a layered silhouette.
        horn(m, trim, [side * span * 0.08, y + 0.03 * scale, 0], sx * 0.5 + UP, np.array([0, 0, side]), span * 0.22, 0.014 * scale, 0.7)
        horn(m, trim, [side * span * 0.06, y - 0.03 * scale, 0], sx * 0.3 - UP, np.array([0, 0, -side]), span * 0.16, 0.012 * scale, 0.5)
    if element == "Arcane":
        ring = [[0.11 * scale * math.cos(a), y + 0.1 * scale + 0.11 * scale * math.sin(a), 0] for a in np.linspace(0, 2 * math.pi, 25)]
        m.tube(f"MI_Trim_{element}", ring, 0.008 * scale, sides=6)
        gem(m, glow, [0, y + 0.1 * scale, 0], 0.035 * scale, (1, 1, 1))


def blade_profile(element: str, base_w: float, tip: float = 0.2):
    """Half-width function and center offset per element."""
    def straight(t):
        return base_w * (1 - 0.18 * t) * min(1.0, (1 - t) / tip)

    if element == "Fire":
        return (lambda t: straight(t) * (1 + 0.22 * math.sin(t * math.pi * 7) * (1 - t))), (lambda t: base_w * 0.12 * math.sin(t * math.pi * 7) * (1 - t))
    if element == "Ice":
        return (lambda t: base_w * (1.05 - 0.1 * t) * min(1.0, (1 - t) / (tip * 1.6))), None
    if element == "Poison":
        return (lambda t: straight(t) * (1 + 0.25 * max(0.0, math.sin(t * math.pi * 1.2)))), (lambda t: base_w * 0.25 * t * t)
    return (lambda t: straight(t) * (1 + 0.15 * math.sin(t * math.pi))), None


def elemental_blade(m: Mesh, element: str, y0: float, length: float, width: float, thickness: float):
    steel, glow = f"MI_Steel_{element}", f"MI_Glow_{element}"
    wfn, off = blade_profile(element, width)
    trim = f"MI_Trim_{element}"
    blade(m, steel, y0, length, wfn, thickness, offset_fn=off)
    # Ornamental plate over the lower third (arrow-head shaped), raised above the blade.
    blade(m, trim, y0 - 0.005, length * 0.34, lambda t: wfn(t * 0.34) * (0.62 - 0.25 * t) * min(1.0, (1 - t) / 0.35),
          thickness * 1.45, offset_fn=(lambda t: off(t * 0.34)) if off else None)
    # Glowing fuller / core, thicker than the blade so it shows on both faces.
    blade(m, glow, y0 + length * 0.03, length * 0.88, lambda t: wfn(t * 0.88) * (0.3 - 0.12 * t), thickness * 1.3,
          offset_fn=(lambda t: off(t * 0.88)) if off else None)
    if element == "Ice":
        blade(m, glow, y0 + length * 0.02, length * 0.98, lambda t: wfn(t) * 1.07, thickness * 0.4)
    if element == "Fire":
        blade(m, glow, y0 + length * 0.05, length * 0.9, lambda t: wfn(t * 0.9 + 0.05) * 1.05 * (1 - t * 0.2), thickness * 0.3,
              offset_fn=(lambda t: off(t * 0.9 + 0.05)) if off else None)
    if element == "Poison":
        for k in range(5):
            t = 0.15 + 0.15 * k
            y = y0 + t * length
            for side in (-1, 1):
                x = side * wfn(t) * 0.95 + (off(t) if off else 0)
                horn(m, steel, [x, y, 0], [side * 0.6, -1, 0], [0, 0, side], width * 0.9, thickness * 0.8, 0.5, segments=4)
    if element == "Arcane":
        for k in range(3):
            y = y0 + length * (0.25 + 0.22 * k)
            ring = [[width * 1.6 * math.cos(a), y, width * 1.6 * math.sin(a)] for a in np.linspace(0, 2 * math.pi, 21)]
            m.tube(f"MI_Trim_{element}", ring, 0.004, sides=4)


# ---------------------------------------------------------------------------------------------
# Weapon types
# ---------------------------------------------------------------------------------------------

def sword(element: str, two_handed: bool = False) -> Mesh:
    name = f"SM_Sword_{'TwoHand' if two_handed else 'OneHand'}_{element}"
    m = Mesh(name)
    grip = 0.36 if two_handed else 0.2
    length = 1.35 if two_handed else 0.92
    width = 0.11 if two_handed else 0.075
    wrapped_grip(m, 0.0, grip, 0.019, f"MI_Trim_{element}")
    pommel(m, element, -0.02, 0.06)
    guard(m, element, grip + 0.03, 0.62 if two_handed else 0.46, 1.5 if two_handed else 1.2)
    # Ricasso collar with glow socket.
    m.tube(f"MI_Trim_{element}", [[0, grip + 0.06, 0], [0, grip + 0.11, 0]], [0.03, 0.022], sides=8)
    elemental_blade(m, element, grip + 0.1, length, width, 0.012 if not two_handed else 0.016)
    return m


def dagger(element: str) -> Mesh:
    m = Mesh(f"SM_Dagger_{element}")
    wrapped_grip(m, 0.0, 0.12, 0.015, f"MI_Trim_{element}")
    pommel(m, element, -0.015, 0.045)
    guard(m, element, 0.14, 0.28, 0.85)
    elemental_blade(m, element, 0.16, 0.36, 0.045, 0.01)
    return m


def axe(element: str) -> Mesh:
    m = Mesh(f"SM_Axe_{element}")
    steel, trim, glow = f"MI_Steel_{element}", f"MI_Trim_{element}", f"MI_Glow_{element}"
    m.tube("MI_Wrap", [[0, -0.05, 0], [0, 1.0, 0]], [0.022, 0.02], sides=10)
    wrapped_grip(m, 0.0, 0.3, 0.024, trim)
    pommel(m, element, -0.06, 0.05)
    # Crescent bit: outline sampled from two arcs, extruded with a sharpened edge.
    head_y = 0.88
    outline = []
    for a in np.linspace(-1.1, 1.1, 21):
        r = 0.3 if element != "Fire" else 0.3 * (1 + 0.08 * math.sin(a * 9))
        outline.append((0.06 + r * math.cos(a) * 0.9, head_y + r * math.sin(a)))
    inner = [(0.05 + 0.12 * math.cos(a), head_y + 0.18 * math.sin(a)) for a in np.linspace(1.0, -1.0, 9)]
    poly = outline + inner
    pos, idx = [], []
    n = len(poly)
    for x, y in poly:
        pos.append((x, y, 0.025))
    for x, y in poly:
        edge = x > 0.2
        pos.append((x, y, -0.025))
    # Sharpened edge: front ring at z=0 slightly outward.
    for i in range(n):
        j = (i + 1) % n
        idx += [i, j, n + i, j, n + j, n + i]
    centroid_f = len(pos)
    pos.append((0.2, head_y, 0.025))
    centroid_b = len(pos)
    pos.append((0.2, head_y, -0.025))
    for i in range(n):
        j = (i + 1) % n
        idx += [centroid_f, i, j, centroid_b, n + j, n + i]
    m.surface(steel, np.array(pos), np.array(idx), uv_scale=2.0)
    # Glowing cutting edge, ornamental inlay arc and back spike.
    edge = [[0.06 + 0.303 * math.cos(a) * 0.9, head_y + 0.303 * math.sin(a), 0.0] for a in np.linspace(-1.05, 1.05, 24)]
    m.tube(glow, edge, 0.01, sides=6)
    arc = [[0.06 + 0.21 * math.cos(a) * 0.9, head_y + 0.21 * math.sin(a), 0.0] for a in np.linspace(-0.8, 0.8, 12)]
    m.tube(trim, arc, 0.03, sides=6)
    m.tube(glow, arc, 0.012, sides=6)
    m.box(trim, [0, head_y, 0], [0.09, 0.2, 0.07])
    gem(m, glow, [0, head_y, 0.04], 0.025)
    if element == "Ice":
        for k in range(3):
            crystal(m, glow, [-0.04, head_y - 0.05 + 0.05 * k, 0], [-1, 0.3 * (k - 1), 0], 0.2, 0.02)
    elif element == "Poison":
        horn(m, trim, [-0.04, head_y, 0], [-1, -0.2, 0], [0, 0, 1], 0.24, 0.025, -1.5)
    elif element == "Fire":
        horn(m, trim, [-0.04, head_y + 0.02, 0], [-1, 0.5, 0], [0, 0, -1], 0.22, 0.024, 1.4)
    else:
        horn(m, trim, [-0.04, head_y, 0], [-1, 0, 0], [0, 0, 1], 0.2, 0.022, 2.6)
    horn(m, trim, [0, head_y + 0.1, 0], UP, [0, 0, 1], 0.18, 0.02, 0.2)
    return m


def mace(element: str) -> Mesh:
    m = Mesh(f"SM_Mace_{element}")
    trim, glow, steel = f"MI_Trim_{element}", f"MI_Glow_{element}", f"MI_Steel_{element}"
    m.tube("MI_Wrap", [[0, -0.05, 0], [0, 0.78, 0]], 0.02, sides=10)
    wrapped_grip(m, 0.0, 0.26, 0.023, trim)
    pommel(m, element, -0.06, 0.05)
    head = np.array([0, 0.86, 0])
    m.tube(trim, [head - UP * 0.12, head + UP * 0.12], [0.05, 0.06], sides=8, cap=True)
    gem(m, glow, head, 0.075, (1, 1, 1))
    for k in range(6):
        ang = k * math.pi / 3
        out = np.array([math.cos(ang), 0, math.sin(ang)])
        if element == "Ice":
            crystal(m, glow if k % 2 == 0 else steel, head + out * 0.04, out + UP * 0.15, 0.2, 0.025)
        elif element == "Poison":
            horn(m, steel, head + out * 0.04, out, np.cross(out, UP), 0.17, 0.028, -1.2)
        elif element == "Fire":
            horn(m, steel, head + out * 0.04, out + UP * 0.5, np.cross(UP, out), 0.18, 0.03, 1.0)
        else:
            m.box(steel, head + out * 0.1, [0.13, 0.26, 0.025], rot=rotation_matrix(UP, -ang))
    horn(m, trim, head + UP * 0.12, UP, [0, 0, 1], 0.16, 0.02, 0.0)
    return m


def staff(element: str) -> Mesh:
    m = Mesh(f"SM_Staff_{element}")
    trim, glow = f"MI_Trim_{element}", f"MI_Glow_{element}"
    m.tube("MI_Wrap", [[0, -0.8, 0], [0, 1.1, 0]], [0.02, 0.024], sides=10, cap=True)
    for y in (-0.7, -0.2, 0.4, 0.95):
        m.tube(trim, [[0, y - 0.015, 0], [0, y + 0.015, 0]], 0.03, sides=10)
    wrapped_grip(m, -0.1, 0.25, 0.026, trim)
    top = np.array([0, 1.32, 0])
    # Crown collar below the focus.
    m.tube(trim, [[0, 1.08, 0], [0, 1.16, 0], [0, 1.2, 0]], [0.03, 0.07, 0.05], sides=12)
    for k in range(6):
        ang = k * math.pi / 3
        out = np.array([math.cos(ang), 0, math.sin(ang)])
        horn(m, trim, [0, 1.17, 0] + out * 0.06, out + UP * 1.4, np.cross(out, UP), 0.16, 0.012, -0.6)
    gem(m, glow, top, 0.11, (1, 1.6, 1) if element != "Arcane" else (1, 1, 1))
    # Cage around the focus gem.
    for k in range(4):
        ang = k * math.pi / 2
        out = np.array([math.cos(ang), 0, math.sin(ang)])
        if element == "Ice":
            crystal(m, glow, top - UP * 0.12 + out * 0.05, out * 0.7 + UP * 1.6, 0.45, 0.035)
        elif element == "Fire":
            horn(m, trim, top - UP * 0.15, out + UP, np.cross(UP, out), 0.45, 0.022, 1.6)
        elif element == "Poison":
            horn(m, trim, top - UP * 0.15, out * 0.6 + UP, np.cross(out, UP), 0.46, 0.022, -1.5)
        else:
            horn(m, trim, top - UP * 0.15, out + UP * 0.2, np.cross(UP, out), 0.42, 0.02, 2.6)
    if element == "Arcane":
        for tilt in (0.0, 1.0, 2.1):
            R = rotation_matrix([1, 0, 0], tilt)
            ring = [top + R @ np.array([0.2 * math.cos(a), 0, 0.2 * math.sin(a)]) for a in np.linspace(0, 2 * math.pi, 25)]
            m.tube(trim, ring, 0.008, sides=5)
    m.tube(trim, [[0, -0.8, 0], [0, -0.92, 0]], [0.024, 0.002], sides=8)
    return m


def bow(element: str) -> Mesh:
    m = Mesh(f"SM_Bow_{element}")
    trim, glow, steel = f"MI_Trim_{element}", f"MI_Glow_{element}", f"MI_Steel_{element}"
    ys = np.linspace(-0.85, 0.85, 31)
    t = ys / 0.85
    xs = -0.16 * (1 - t ** 2) + 0.1 * t ** 4  # recurve
    limb = np.stack([xs, ys, np.zeros_like(ys)], 1)
    m.tube(trim, limb, 0.018 - 0.008 * np.abs(t), sides=8)
    m.tube(glow, limb[3:-3] + np.array([0.014, 0, 0]), 0.007, sides=5)
    # Flat blade plates riding on each limb (outer side), widest near the grip.
    for s in (-1, 1):
        seg = limb[17:29] if s > 0 else limb[2:14][::-1]
        widths = np.linspace(0.05, 0.008, len(seg))
        pos, idx = [], []
        for p, w in zip(seg, widths):
            pos += [p + np.array([-0.012, 0, 0.012]), p + np.array([-0.012 - w, 0, 0]), p + np.array([-0.012, 0, -0.012])]
        for i in range(len(seg) - 1):
            a = i * 3
            idx += [a, a + 1, a + 3, a + 1, a + 4, a + 3, a + 1, a + 2, a + 4, a + 2, a + 5, a + 4]
        m.surface(steel, np.array(pos), np.array(idx))
    wrapped_grip(m, -0.09, 0.09, 0.024, trim)
    for s in (-1, 1):
        tip = limb[-1] if s > 0 else limb[0]
        if element == "Ice":
            crystal(m, glow, tip, [0.4, s, 0], 0.18, 0.02)
        else:
            horn(m, steel, tip, [0.6, s, 0], [0, 0, s if element != "Poison" else -s], 0.2, 0.018, 1.2 if element != "Arcane" else 2.4)
        # Blade fins along the limb (the bow doubles as a melee weapon).
        mid = limb[8] if s < 0 else limb[-9]
        horn(m, steel, mid, [-1, s * 0.6, 0], [0, 0, -s], 0.16, 0.02, 0.8)
    gem(m, glow, [-0.03, 0, 0], 0.03)
    m.tube("MI_Wrap", [limb[0], limb[-1]], 0.0025, sides=3)
    return m


def shield(element: str) -> Mesh:
    m = Mesh(f"SM_Shield_{element}")
    steel, trim, glow = f"MI_Steel_{element}", f"MI_Trim_{element}", f"MI_Glow_{element}"
    # Kite outline, slightly domed.
    outline = []
    for a in np.linspace(0, 2 * math.pi, 41)[:-1]:
        x = 0.36 * math.sin(a)
        y = 0.42 * math.cos(a)
        if y < 0:
            y *= 1.5 + 0.2 * (1 - abs(math.sin(a)))
        outline.append((x, y))
    pos = [(0.0, 0.0, 0.06)] + [(x, y, 0.0) for x, y in outline] + [(0.0, 0.0, -0.01)] + [(x, y, -0.02) for x, y in outline]
    n = len(outline)
    idx = []
    for i in range(n):
        j = i % n + 1
        k = (i + 1) % n + 1
        idx += [0, j, k]
        idx += [n + 1, n + 1 + k, n + 1 + j]
        idx += [j, n + 1 + j, k, k, n + 1 + j, n + 1 + k]
    m.surface(steel, np.array(pos), np.array(idx), uv_scale=1.5)
    rim = [(x * 1.02, y * 1.02, 0.0) for x, y in outline] + [(outline[0][0] * 1.02, outline[0][1] * 1.02, 0.0)]
    m.tube(trim, rim, 0.018, sides=6)
    # Emblem per element.
    gem(m, glow, [0, 0.05, 0.065], 0.06, (1, 1.3, 0.5))
    for k in range(6 if element != "Arcane" else 0):
        ang = k * math.pi / 3 + math.pi / 6
        d = np.array([math.sin(ang), math.cos(ang), 0.0])
        if element == "Ice":
            crystal(m, glow if k % 2 else trim, [0, 0.05, 0.06], d, 0.22, 0.018)
        elif element == "Fire":
            horn(m, trim, [0, 0.05, 0.06], d, [0, 0, 1], 0.24, 0.016, 1.3)
        else:
            horn(m, trim, [0, 0.05, 0.06], d, [0, 0, -1], 0.22, 0.016, -1.0)
    if element == "Arcane":
        for r in (0.12, 0.2):
            ring = [[r * math.cos(a), 0.05 + r * math.sin(a), 0.055] for a in np.linspace(0, 2 * math.pi, 31)]
            m.tube(trim if r > 0.15 else glow, ring, 0.008, sides=5)
    # Top spikes.
    for s in (-1, 1):
        horn(m, trim, [s * 0.25, 0.32, 0.0], [s * 0.6, 1, 0], [0, 0, s], 0.16, 0.02, 0.6 if element != "Poison" else -0.8)
    m.box("MI_Wrap", [0, 0.0, -0.05], [0.04, 0.22, 0.03])
    return m


def build_elemental():
    meshes = []
    for e in ELEMENTS:
        meshes += [sword(e), sword(e, True), dagger(e), axe(e), mace(e), staff(e), bow(e), shield(e)]
    return meshes
