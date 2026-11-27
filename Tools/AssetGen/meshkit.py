"""Minimal mesh building kit + binary glTF (.glb) writer. glTF conventions: meters, +Y up."""
from __future__ import annotations

import json
import math
import struct
from collections import OrderedDict

import numpy as np


def normalize(v):
    v = np.asarray(v, np.float64)
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-9)


def rotation_matrix(axis, angle):
    axis = normalize(axis)
    x, y, z = axis
    c, s = math.cos(angle), math.sin(angle)
    C = 1 - c
    return np.array([[c + x * x * C, x * y * C - z * s, x * z * C + y * s],
                     [y * x * C + z * s, c + y * y * C, y * z * C - x * s],
                     [z * x * C - y * s, z * y * C + x * s, c + z * z * C]])


class Primitive:
    def __init__(self):
        self.pos, self.nrm, self.uv, self.idx = [], [], [], []
        self.count = 0

    def add(self, positions, normals, uvs, indices):
        positions = np.asarray(positions, np.float32).reshape(-1, 3)
        self.pos.append(positions)
        self.nrm.append(normalize(np.asarray(normals, np.float32).reshape(-1, 3)).astype(np.float32))
        self.uv.append(np.asarray(uvs, np.float32).reshape(-1, 2))
        self.idx.append(np.asarray(indices, np.uint32).reshape(-1) + self.count)
        self.count += len(positions)


class Mesh:
    """A mesh with one primitive per material name."""

    def __init__(self, name: str):
        self.name = name
        self.prims: OrderedDict[str, Primitive] = OrderedDict()

    def prim(self, material: str) -> Primitive:
        if material not in self.prims:
            self.prims[material] = Primitive()
        return self.prims[material]

    # -------------------------------------------------------------------------------------
    def box(self, material, center, size, rot=None, uv_scale=1.0):
        """Axis box (optionally rotated by 3x3 matrix) with per-face normals and metric UVs."""
        c = np.asarray(center, np.float64)
        h = np.asarray(size, np.float64) * 0.5
        R = np.eye(3) if rot is None else np.asarray(rot)
        faces = [((1, 0, 0), (0, 1, 0), (0, 0, 1)), ((-1, 0, 0), (0, 1, 0), (0, 0, -1)),
                 ((0, 1, 0), (0, 0, 1), (1, 0, 0)), ((0, -1, 0), (0, 0, -1), (1, 0, 0)),
                 ((0, 0, 1), (0, 1, 0), (-1, 0, 0)), ((0, 0, -1), (0, 1, 0), (1, 0, 0))]
        pos, nrm, uv, idx = [], [], [], []
        for f, (n, up, right) in enumerate(faces):
            n, up, right = map(lambda a: np.asarray(a, np.float64), (n, up, right))
            fc = n * h
            ru = np.abs(right) @ h
            uu = np.abs(up) @ h
            for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = fc + right * h * su + up * h * sv
                pos.append(c + R @ p)
                nrm.append(R @ n)
                uv.append(((su + 1) * ru * uv_scale, (1 - sv) * uu * uv_scale))
            b = f * 4
            idx += [b, b + 1, b + 2, b, b + 2, b + 3]
        # Ensure counter-clockwise winding seen from outside.
        self._append_oriented(material, pos, nrm, uv, idx)

    def _append_oriented(self, material, pos, nrm, uv, idx):
        pos = np.asarray(pos)
        nrm = np.asarray(nrm)
        idx = np.asarray(idx).reshape(-1, 3)
        for t in idx:
            a, b, c = pos[t[0]], pos[t[1]], pos[t[2]]
            fn = np.cross(b - a, c - a)
            if np.dot(fn, nrm[t[0]] + nrm[t[1]] + nrm[t[2]]) < 0:
                t[1], t[2] = t[2], t[1]
        self.prim(material).add(pos, nrm, uv, idx)

    def tube(self, material, path, radii, sides=8, v_scale=1.0, cap=False, twist=0.0):
        """Generalized cylinder along a polyline with parallel-transport frames."""
        P = np.asarray(path, np.float64)
        r = np.broadcast_to(np.asarray(radii, np.float64), (len(P),))
        T = np.gradient(P, axis=0)
        T = normalize(T)
        ref = np.array([1.0, 0, 0]) if abs(T[0][1]) > 0.9 else np.array([0, 1.0, 0])
        N = normalize(np.cross(T[0], ref))
        frames = []
        for i in range(len(P)):
            if i > 0:
                axis = np.cross(T[i - 1], T[i])
                s = np.linalg.norm(axis)
                if s > 1e-8:
                    ang = math.atan2(s, float(np.dot(T[i - 1], T[i])))
                    N = rotation_matrix(axis, ang) @ N
            B = np.cross(T[i], N)
            frames.append((N.copy(), B))
        seg = np.linalg.norm(np.diff(P, axis=0), axis=1)
        length = np.concatenate([[0], np.cumsum(seg)])
        circumference = 2 * math.pi * max(float(r.mean()), 0.01)
        pos, nrm, uv, idx = [], [], [], []
        for i, (Ni, Bi) in enumerate(frames):
            for k in range(sides + 1):
                a = 2 * math.pi * k / sides + twist * i
                d = math.cos(a) * Ni + math.sin(a) * Bi
                pos.append(P[i] + d * r[i])
                nrm.append(d)
                uv.append((k / sides * max(1.0, round(circumference)), length[i] * v_scale))
        ring = sides + 1
        for i in range(len(P) - 1):
            for k in range(sides):
                a = i * ring + k
                b = a + 1
                c = a + ring
                d = c + 1
                idx += [a, c, b, b, c, d]
        if cap:
            base = len(pos)
            pos.append(P[-1])
            nrm.append(T[-1])
            uv.append((0.5, 0.5))
            last = (len(P) - 1) * ring
            for k in range(sides):
                idx += [last + k, base, last + k + 1]
        self._append_oriented(material, pos, nrm, uv, idx)

    def card(self, material, base, up, side, width, height, uv_rect, normal_from=None):
        """Quad growing from base along 'up' (texture bottom at base). Two-sided material expected."""
        base, up, side = map(lambda a: np.asarray(a, np.float64), (base, up, side))
        up = normalize(up)
        side = normalize(side - up * np.dot(side, up))
        u0, v0, u1, v1 = uv_rect
        corners = [base - side * width / 2, base + side * width / 2,
                   base + side * width / 2 + up * height, base - side * width / 2 + up * height]
        n = normalize(np.cross(side, up))
        if normal_from is not None:
            nrms = [normalize(c - normal_from) * 0.7 + n * 0.3 for c in corners]
        else:
            nrms = [n] * 4
        uvs = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        self.prim(material).add(corners, nrms, uvs, [0, 1, 2, 0, 2, 3])

    def surface(self, material, positions, indices, uv_scale=0.5):
        """Arbitrary triangle surface with smooth normals and box-projected UVs."""
        pos = np.asarray(positions, np.float64)
        idx = np.asarray(indices, np.int64).reshape(-1, 3)
        nrm = np.zeros_like(pos)
        fn = np.cross(pos[idx[:, 1]] - pos[idx[:, 0]], pos[idx[:, 2]] - pos[idx[:, 0]])
        for k in range(3):
            np.add.at(nrm, idx[:, k], fn)
        nrm = normalize(nrm)
        an = np.abs(nrm)
        uv = np.where((an[:, 1] >= an[:, 0]) & (an[:, 1] >= an[:, 2]), 0, np.where(an[:, 0] >= an[:, 2], 1, 2))
        uvs = np.stack([np.where(uv == 1, pos[:, 2], pos[:, 0]), np.where(uv == 0, pos[:, 2], pos[:, 1])], axis=1) * uv_scale
        self.prim(material).add(pos, nrm, uvs, idx.reshape(-1))

    # -------------------------------------------------------------------------------------
    def bounds(self):
        allp = np.concatenate([np.concatenate(p.pos) for p in self.prims.values()])
        return allp.min(0), allp.max(0)

    def triangle_count(self):
        return sum(int(sum(len(i) for i in p.idx) // 3) for p in self.prims.values())

    def write_glb(self, path: str, double_sided: set[str] = frozenset()):
        materials = list(self.prims.keys())
        buffer = bytearray()
        views, accessors, primitives = [], [], []

        def add_view(data: bytes, target: int):
            while len(buffer) % 4:
                buffer.append(0)
            views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(data), "target": target})
            buffer.extend(data)
            return len(views) - 1

        for mi, name in enumerate(materials):
            p = self.prims[name]
            pos = np.concatenate(p.pos).astype(np.float32)
            nrm = np.concatenate(p.nrm).astype(np.float32)
            uv = np.concatenate(p.uv).astype(np.float32)
            idx = np.concatenate(p.idx).astype(np.uint32)
            attrs = {}
            for key, arr, typ in (("POSITION", pos, "VEC3"), ("NORMAL", nrm, "VEC3"), ("TEXCOORD_0", uv, "VEC2")):
                v = add_view(arr.tobytes(), 34962)
                acc = {"bufferView": v, "componentType": 5126, "count": len(arr), "type": typ}
                if key == "POSITION":
                    acc["min"] = pos.min(0).tolist()
                    acc["max"] = pos.max(0).tolist()
                accessors.append(acc)
                attrs[key] = len(accessors) - 1
            v = add_view(idx.tobytes(), 34963)
            accessors.append({"bufferView": v, "componentType": 5125, "count": len(idx), "type": "SCALAR"})
            primitives.append({"attributes": attrs, "indices": len(accessors) - 1, "material": mi})

        gltf = {
            "asset": {"version": "2.0", "generator": "AncientRealms AssetGen"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0, "name": self.name}],
            "meshes": [{"name": self.name, "primitives": primitives}],
            "materials": [{"name": m, "doubleSided": m in double_sided,
                           "pbrMetallicRoughness": {"metallicFactor": 0.0, "roughnessFactor": 0.8},
                           **({"alphaMode": "MASK", "alphaCutoff": 0.4} if m in double_sided else {})} for m in materials],
            "buffers": [{"byteLength": len(buffer)}],
            "bufferViews": views,
            "accessors": accessors,
        }
        js = json.dumps(gltf, separators=(",", ":")).encode()
        js += b" " * ((4 - len(js) % 4) % 4)
        while len(buffer) % 4:
            buffer.append(0)
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(buffer)))
            f.write(struct.pack("<II", len(js), 0x4E4F534A))
            f.write(js)
            f.write(struct.pack("<II", len(buffer), 0x004E4942))
            f.write(bytes(buffer))


# ---------------------------------------------------------------------------------------------
# Procedural helpers
# ---------------------------------------------------------------------------------------------

def icosphere(subdivisions: int):
    t = (1 + 5 ** 0.5) / 2
    verts = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t),
             (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2),
             (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11),
             (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    verts = [np.array(v, np.float64) / np.linalg.norm(v) for v in verts]
    for _ in range(subdivisions):
        cache = {}

        def mid(a, b):
            key = (min(a, b), max(a, b))
            if key not in cache:
                m = verts[a] + verts[b]
                verts.append(m / np.linalg.norm(m))
                cache[key] = len(verts) - 1
            return cache[key]

        new = []
        for a, b, c in faces:
            ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
            new += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        faces = new
    return np.array(verts), np.array(faces)


def value_noise3(p: np.ndarray, seed: int) -> np.ndarray:
    """Smooth 3D value noise in [-1, 1] for an (N, 3) array."""
    rng = np.random.default_rng(seed)
    perm = rng.permutation(256)
    vals = rng.uniform(-1, 1, 256)
    pi = np.floor(p).astype(np.int64)
    pf = p - pi
    w = pf * pf * (3 - 2 * pf)

    def h(ix, iy, iz):
        return vals[perm[(perm[(perm[ix & 255] + iy) & 255] + iz) & 255]]

    out = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                weight = (w[:, 0] if dx else 1 - w[:, 0]) * (w[:, 1] if dy else 1 - w[:, 1]) * (w[:, 2] if dz else 1 - w[:, 2])
                out = out + weight * h(pi[:, 0] + dx, pi[:, 1] + dy, pi[:, 2] + dz)
    return out


def fbm3(p, seed, octaves=5, lacunarity=2.0, gain=0.5, ridged=False):
    total, amp, freq = 0, 1.0, 1.0
    for o in range(octaves):
        n = value_noise3(p * freq, seed + o * 17)
        if ridged:
            n = 1 - np.abs(n)
        total = total + n * amp
        amp *= gain
        freq *= lacunarity
    return total
