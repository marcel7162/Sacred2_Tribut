#!/usr/bin/env python3
"""Renders a contact sheet of all generated .glb meshes (reads the files back, so it also validates
them). Software rasterizer with z-buffer, textured with the generated base color maps."""
from __future__ import annotations

import argparse
import glob
import json
import os
import struct

import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
TEXTURE_FOR = {"MI_Bark": "Bark", "MI_Leaves": "Leaves", "MI_Needles": "Needles", "MI_Rock": "Rock",
               "MI_Planks": "Planks", "MI_Timber": "Timber", "MI_Metal": "Metal", "MI_Leather": "Leather",
               "MI_Cloth": "Cloth", "MI_Crystal": None}


def load_glb(path):
    data = open(path, "rb").read()
    magic, version, length = struct.unpack_from("<III", data, 0)
    assert magic == 0x46546C67 and version == 2 and length == len(data), "bad glb header"
    jlen, jtype = struct.unpack_from("<II", data, 12)
    assert jtype == 0x4E4F534A
    gltf = json.loads(data[20:20 + jlen])
    blen, btype = struct.unpack_from("<II", data, 20 + jlen)
    assert btype == 0x004E4942
    buf = data[28 + jlen:28 + jlen + blen]

    def accessor(i):
        a = gltf["accessors"][i]
        v = gltf["bufferViews"][a["bufferView"]]
        comps = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        dtype = {5126: np.float32, 5125: np.uint32}[a["componentType"]]
        arr = np.frombuffer(buf, dtype, a["count"] * comps, v["byteOffset"])
        return arr.reshape(a["count"], comps) if comps > 1 else arr

    prims = []
    for p in gltf["meshes"][0]["primitives"]:
        mat = gltf["materials"][p["material"]]["name"]
        pos = accessor(p["attributes"]["POSITION"])
        idx = accessor(p["indices"])
        assert idx.max() < len(pos), "index out of range"
        prims.append((mat, pos, accessor(p["attributes"]["NORMAL"]), accessor(p["attributes"]["TEXCOORD_0"]), idx.reshape(-1, 3)))
    return prims


ELEMENT_COLORS = {"Fire": (1.0, 0.42, 0.08), "Ice": (0.4, 0.8, 1.0), "Poison": (0.45, 1.0, 0.25), "Arcane": (0.75, 0.35, 1.0)}
STEEL = {"Fire": (0.22, 0.2, 0.2), "Ice": (0.72, 0.76, 0.82), "Poison": (0.25, 0.28, 0.2), "Arcane": (0.3, 0.3, 0.38)}
TRIM = {"Fire": (0.85, 0.62, 0.2), "Ice": (0.85, 0.88, 0.95), "Poison": (0.5, 0.38, 0.18), "Arcane": (0.75, 0.75, 0.82)}


def flat_color(mat):
    for e, c in ELEMENT_COLORS.items():
        if mat.endswith(e):
            if mat.startswith("MI_Glow"):
                return c, True
            if mat.startswith("MI_Steel"):
                return STEEL[e], False
            if mat.startswith("MI_Trim"):
                return TRIM[e], False
    if mat == "MI_Wrap":
        return (0.3, 0.16, 0.1), False
    return (0.5, 0.7, 1.0), True


def render(prims, size, textures, yaw_deg=35.0, pitch_deg=20.0):
    allp = np.concatenate([p[1] for p in prims])
    lo, hi = allp.min(0), allp.max(0)
    center = (lo + hi) / 2
    yaw, pitch = np.radians(yaw_deg), np.radians(pitch_deg)
    Ry = np.array([[np.cos(yaw), 0, np.sin(yaw)], [0, 1, 0], [-np.sin(yaw), 0, np.cos(yaw)]])
    Rx = np.array([[1, 0, 0], [0, np.cos(pitch), -np.sin(pitch)], [0, np.sin(pitch), np.cos(pitch)]])
    R = Rx @ Ry
    scale = size * 0.85 / max(np.max(hi - lo), 1e-3)
    img = np.full((size, size, 3), (52, 58, 66), np.float32)
    zbuf = np.full((size, size), -1e9, np.float32)
    light = np.array([0.4, 0.8, 0.45]) / np.linalg.norm([0.4, 0.8, 0.45])
    for mat, pos, nrm, uv, tris in prims:
        p = (pos - center) @ R.T * scale
        sx = p[:, 0] + size / 2
        sy = size / 2 - p[:, 1]
        sz = p[:, 2]
        tex = textures.get(mat)
        shade = np.clip(np.abs(nrm @ light) * 0.75 + 0.3, 0, 1.2) if mat in ("MI_Leaves", "MI_Needles") else np.clip(nrm @ light * 0.7 + 0.4, 0.15, 1.1)
        for t in tris:
            xs, ys = sx[t], sy[t]
            x0, x1 = int(max(min(xs.min(), size - 1), 0)), int(min(max(xs.max(), 0), size - 1))
            y0, y1 = int(max(min(ys.min(), size - 1), 0)), int(min(max(ys.max(), 0), size - 1))
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            (ax, bx, cx), (ay, by, cy) = xs, ys
            den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
            if abs(den) < 1e-9:
                continue
            w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
            w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
            w2 = 1 - w0 - w1
            inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
            if not inside.any():
                continue
            z = w0 * sz[t[0]] + w1 * sz[t[1]] + w2 * sz[t[2]]
            s = w0 * shade[t[0]] + w1 * shade[t[1]] + w2 * shade[t[2]]
            if tex is not None:
                u = w0 * uv[t[0], 0] + w1 * uv[t[1], 0] + w2 * uv[t[2], 0]
                v = w0 * uv[t[0], 1] + w1 * uv[t[1], 1] + w2 * uv[t[2], 1]
                th, tw = tex.shape[:2]
                texel = tex[((v % 1) * (th - 1)).astype(int), ((u % 1) * (tw - 1)).astype(int)]
                if texel.shape[-1] == 4:
                    inside &= texel[..., 3] > 0.4
                col = texel[..., :3]
            else:
                c, emissive = flat_color(mat)
                col = np.broadcast_to(np.array(c), gx.shape + (3,))
                if emissive:
                    s = np.full_like(s, 1.15)
            sub_z = zbuf[y0:y1 + 1, x0:x1 + 1]
            write = inside & (z > sub_z)
            sub_z[write] = z[write]
            img[y0:y1 + 1, x0:x1 + 1][write] = (col * s[..., None] * 255)[write]
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--meshes", default=os.path.join(ROOT, "SourceArt", "Meshes"))
    parser.add_argument("--textures", default=os.path.join(ROOT, "SourceArt", "Textures"))
    parser.add_argument("--out", default=os.path.join(ROOT, "Docs", "Images", "assets_preview.png"))
    parser.add_argument("--tile", type=int, default=220)
    parser.add_argument("--category", default="*")
    args = parser.parse_args()
    textures = {}
    for mat, name in TEXTURE_FOR.items():
        path = os.path.join(args.textures, f"T_{name}_D.png") if name else None
        if path and os.path.exists(path):
            im = Image.open(path)
            im = im.resize((256, 256))
            textures[mat] = np.asarray(im, np.float32) / 255.0
    files = sorted(glob.glob(os.path.join(args.meshes, args.category, "*.glb")))
    cols = 7
    rows = (len(files) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * args.tile, rows * (args.tile + 18)), (30, 32, 36))
    draw = ImageDraw.Draw(sheet)
    for i, f in enumerate(files):
        tile = render(load_glb(f), args.tile, textures, *((8.0, 4.0) if 'Weapons' in f else (35.0, 20.0)))
        x, y = (i % cols) * args.tile, (i // cols) * (args.tile + 18)
        sheet.paste(tile, (x, y))
        draw.text((x + 4, y + args.tile + 3), os.path.basename(f)[3:-4], fill=(220, 220, 220))
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    sheet.save(args.out)
    print(f"{len(files)} meshes validated -> {args.out}")


if __name__ == "__main__":
    main()
