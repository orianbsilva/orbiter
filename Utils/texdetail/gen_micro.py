#!/usr/bin/env python3
"""
gen_micro.py - ground detail textures for bodies whose surface imagery runs out up close

Aerial imagery stops at about half a metre per pixel. Closer than a few hundred
metres the ground turns into a smear. The graphics clients can lay three detail
textures over the surface at different scales (Config/MicroTex.cfg); this
writes such a set from band-limited noise, which tiles without a seam:

    gen_micro.py --out Textures --name EarthMicro

writes EarthMicro_A.dds (grain), _B.dds (clumps) and _C.dds (patches) in the
layout the clients expect with NORMALS 1: alpha and green hold the surface
slope, blue the brightness, each neutral at one half. Then, in MicroTex.cfg:

    BODY Earth
    NORMALS 1
    LEVEL 0 EarthMicro_A.dds 40.0
    LEVEL 1 EarthMicro_B.dds 6.0
    LEVEL 2 EarthMicro_C.dds 0.8

It is texture, not data: it says nothing true about what the ground is made of
at a given place. Needs Python 3 with numpy.
"""

import argparse
import os
import struct
import sys

import numpy as np

SIZE = 512


def noise(rng, lo, hi, slope):
    """Tileable noise with spatial frequencies between lo and hi cycles per tile, falling off as f^-slope."""
    f = np.fft.fftfreq(SIZE, 1.0 / SIZE)
    fx, fy = np.meshgrid(f, f)
    r = np.sqrt(fx * fx + fy * fy)
    amp = np.where((r >= lo) & (r <= hi), 1.0 / np.maximum(r, 1.0) ** slope, 0.0)
    spec = amp * np.exp(2j * np.pi * rng.random((SIZE, SIZE)))
    h = np.real(np.fft.ifft2(spec))
    return h / np.abs(h).max()


def pack(h, relief, contrast):
    """relief and contrast are the standard deviations of slope and brightness around one half.

    The clients add the three textures up, so each has to stay gentle: a tenth
    here is already a visibly rough surface."""
    dx = np.roll(h, -1, 1) - np.roll(h, 1, 1)
    dy = np.roll(h, -1, 0) - np.roll(h, 1, 0)
    s = max(float(np.sqrt(0.5 * (dx.var() + dy.var()))), 1e-9)
    nx = np.clip(0.5 - dx / s * relief, 0.0, 1.0)
    ny = np.clip(0.5 - dy / s * relief, 0.0, 1.0)
    lum = np.clip(0.5 + h / max(float(h.std()), 1e-9) * contrast, 0.0, 1.0)
    to8 = lambda a: np.round(a * 255.0).astype(np.uint8)
    # B, G, R, A in file order: brightness, slope y, unused, slope x
    return np.dstack([to8(lum), to8(ny), np.full(h.shape, 128, np.uint8), to8(nx)])


def write_dds(path, bgra):
    levels, a = [], bgra
    while True:
        levels.append(a.tobytes())
        if a.shape[0] == 1:
            break
        f = a.astype(np.float32)
        a = np.round((f[0::2, 0::2] + f[1::2, 0::2] + f[0::2, 1::2] + f[1::2, 1::2]) * 0.25).astype(np.uint8)
    n = bgra.shape[0]
    hdr = struct.pack("<4s7I44x", b"DDS ", 124, 0x0002100F, n, n, n * 4, 0, len(levels))
    hdr += struct.pack("<2I4s5I", 32, 0x41, b"\0\0\0\0", 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    hdr += struct.pack("<5I", 0x00401008, 0, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(hdr)
        for lv in levels:
            f.write(lv)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True)
    ap.add_argument("--name", default="EarthMicro")
    ap.add_argument("--seed", type=int, default=7)
    args = ap.parse_args()
    rng = np.random.default_rng(args.seed)
    # (suffix, lowest and highest frequency per tile, spectral slope, relief, contrast)
    sets = [("A", 6, 200, 0.8, 0.045, 0.025),   # grain: sand, aggregate in concrete
            ("B", 3, 90, 1.2, 0.040, 0.030),    # clumps: tufts, stones, wear
            ("C", 2, 40, 1.6, 0.025, 0.030)]    # patches: soil and vegetation changing over tens of metres
    for suffix, lo, hi, slope, relief, contrast in sets:
        path = os.path.join(args.out, "%s_%s.dds" % (args.name, suffix))
        write_dds(path, pack(noise(rng, lo, hi, slope), relief, contrast))
        print("written", path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
