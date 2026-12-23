#!/usr/bin/env python3
"""
gen_normals.py - normal maps for textures that come without one

Reads colour textures (DDS or anything Pillow opens) and writes, next to each,
<name>_norm.dds: a tangent-space normal map that the graphics clients pick up
by that name. Relief is read off the painting itself: dark thin features
(panel lines, seams, rivets, folds) become recesses. Brightness is taken as
the strongest colour channel, so a change of paint colour makes no step.

    gen_normals.py [--strength 1.6] [--scale 2] Textures/DG/dgmk4_1.dds ...

The result is a guess at the surface, not a measurement of it. A map made by
the texture's author should replace it wherever one exists; files that are
already there are kept unless --force is given.

Needs Python 3 with numpy and Pillow.
"""

import argparse
import os
import struct
import sys

import numpy as np
from PIL import Image


def blur(a, sigma):
    """Gaussian blur that wraps at the borders."""
    r = max(1, int(3.0 * sigma + 0.5))
    x = np.arange(-r, r + 1, dtype=np.float32)
    k = np.exp(-0.5 * (x / sigma) ** 2)
    k /= k.sum()
    out = a.astype(np.float32)
    for axis in (0, 1):
        acc = np.zeros_like(out)
        for i, w in enumerate(k):
            acc += w * np.roll(out, i - r, axis=axis)
        out = acc
    return out


def height_from_colour(rgb, scale):
    """Height field in arbitrary units from an (H, W, 3) uint8 image, enlarged by scale."""
    im = Image.fromarray(rgb)
    if scale != 1:
        im = im.resize((im.size[0] * scale, im.size[1] * scale), Image.BICUBIC)
    v = np.asarray(im, dtype=np.float32).max(axis=-1) / 255.0
    s = float(scale)
    # Fine features against their surroundings, at two sizes; broad shading is not relief
    fine = blur(v, 0.6 * s) - blur(v, 3.0 * s)
    broad = blur(v, 2.0 * s) - blur(v, 10.0 * s)
    return np.clip(fine, -0.25, 0.25) + 0.2 * np.clip(broad, -0.15, 0.15)


def normals_from_height(h, strength):
    # Texture space wraps on most hull textures; wrapping also avoids a seam at the border
    dx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5
    dy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * 0.5
    nx, ny = -dx * strength * 8.0, -dy * strength * 8.0
    nz = np.ones_like(h)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    n = np.stack([nx * inv, ny * inv, nz * inv], axis=-1)
    return np.clip(np.round((n * 0.5 + 0.5) * 255.0), 0, 255).astype(np.uint8)


def write_dds_bgra(path, rgb):
    """Uncompressed 32-bit DDS with a full mip chain."""
    levels = []
    im = Image.fromarray(rgb)
    while True:
        a = np.asarray(im, dtype=np.uint8)
        bgra = np.dstack([a[..., 2], a[..., 1], a[..., 0], np.full(a.shape[:2], 255, np.uint8)])
        levels.append(bgra.tobytes())
        if im.size[0] == 1 and im.size[1] == 1:
            break
        im = im.resize((max(1, im.size[0] // 2), max(1, im.size[1] // 2)), Image.BOX)
    h, w = rgb.shape[:2]
    hdr = struct.pack("<4s7I44x", b"DDS ", 124, 0x0002100F, h, w, w * 4, 0, len(levels))
    hdr += struct.pack("<2I4s5I", 32, 0x41, b"\0\0\0\0", 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    hdr += struct.pack("<5I", 0x00401008, 0, 0, 0, 0)
    assert len(hdr) == 128
    with open(path + ".tmp", "wb") as f:
        f.write(hdr)
        for lv in levels:
            f.write(lv)
    os.replace(path + ".tmp", path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("textures", nargs="+")
    ap.add_argument("--strength", type=float, default=1.6)
    ap.add_argument("--scale", type=int, default=2, help="size of the map relative to the texture")
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()
    for path in args.textures:
        base, _ = os.path.splitext(path)
        out = base + "_norm.dds"
        if os.path.exists(out) and not args.force:
            print("kept   ", out)
            continue
        rgb = np.asarray(Image.open(path).convert("RGB"))
        write_dds_bgra(out, normals_from_height(height_from_colour(rgb, args.scale), args.strength))
        print("written", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
