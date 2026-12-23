#!/usr/bin/env python3
"""
hirestiles.py - high-resolution surface and elevation tiles around a site on Earth

Downloads public-domain USGS data (NAIP orthoimagery, 3DEP elevation) for rings
around a point and writes them as loose Orbiter tiles:

    <out>/Surf/<lvl>/<ilat>/<ilng>.dds   512x512 DXT1 with mipmaps
    <out>/Elev/<lvl>/<ilat>/<ilng>.elv   259x259 int16, 0.5 m steps

Orbiter reads loose tiles before its tile archives, so the new tiles take over
inside the rings and everything outside stays as it was. Each ring gives a tile
level and the half-width in km of the square around the site that it covers:

    hirestiles.py --out ~/orbiter/Textures/Earth --site -97.1557 25.9970 \\
        --surf 20:3,19:8,18:16,17:30,16:50,15:80,14:120 --elev 18:6,17:12,16:24,15:50

Elevation rings deeper than the body's MaxPatchResolution minus 3 are of no use:
the simulation does not read them, the graphics client does, and a vessel then
stands on ground that is drawn somewhere else. Surface rings deeper than the
imagery's own resolution (about level 20 for NAIP) only add size.

Coverage is the United States only (that is what the two services hold).
Needs Python 3 with numpy and Pillow.
"""

import argparse
import concurrent.futures
import io
import math
import os
import struct
import sys
import time
import urllib.parse
import urllib.request

import numpy as np
from PIL import Image, ImageFile

NAIP = "https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage"
DEM = "https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage"
BLOCK = 4            # tiles per side fetched in one request
TILE = 512           # surface tile size [px]
GRID = 256           # elevation intervals per tile
ELEV_RES = 0.5       # metres per int16 step (Earth.cfg ElevationResolution)
EARTH_RADIUS = 6.371e6


def tile_counts(lvl):
    """Rows and columns of tiles at a level (level 4 is the two hemisphere tiles)."""
    return 1 << (lvl - 4), 2 << (lvl - 4)


def tile_bounds(lvl, ilat, ilng):
    """(lat_south, lat_north, lng_west, lng_east) in degrees; row 0 is at the north pole."""
    nlat, nlng = tile_counts(lvl)
    return (90.0 - 180.0 * (ilat + 1) / nlat, 90.0 - 180.0 * ilat / nlat,
            360.0 * ilng / nlng - 180.0, 360.0 * (ilng + 1) / nlng - 180.0)


def tiles_in_square(lvl, lng, lat, half_km):
    nlat, nlng = tile_counts(lvl)
    dlat = math.degrees(half_km * 1e3 / EARTH_RADIUS)
    dlng = dlat / max(0.05, math.cos(math.radians(lat)))
    r0 = int((90.0 - (lat + dlat)) / 180.0 * nlat)
    r1 = int((90.0 - (lat - dlat)) / 180.0 * nlat)
    c0 = int((lng - dlng + 180.0) / 360.0 * nlng)
    c1 = int((lng + dlng + 180.0) / 360.0 * nlng)
    return [(r, c) for r in range(max(0, r0), min(nlat - 1, r1) + 1)
            for c in range(max(0, c0), min(nlng - 1, c1) + 1)]


def fetch(url, params, tries=6):
    q = url + "?" + urllib.parse.urlencode(params)
    delay = 3.0
    for attempt in range(tries):
        try:
            req = urllib.request.Request(q, headers={"User-Agent": "orbiter-hirestiles/1.0"})
            with urllib.request.urlopen(req, timeout=120) as r:
                data = r.read()
                if r.headers.get_content_type().startswith("image/"):
                    return data
        except Exception:  # noqa: BLE001 - the services fail in many transient ways
            pass
        time.sleep(delay)
        delay *= 1.7
    raise RuntimeError("no image after %d tries: %s" % (tries, q[:160]))


# ----------------------------------------------------------------------------
# DXT1
# ----------------------------------------------------------------------------
def _rgb565(c):
    c = c.astype(np.uint32)
    return ((c[..., 0] >> 3) << 11) | ((c[..., 1] >> 2) << 5) | (c[..., 2] >> 3)


def _from565(v):
    r = (v >> 11) & 31
    g = (v >> 5) & 63
    b = v & 31
    return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], axis=-1).astype(np.float32)


def dxt1(img):
    """Compress an (H, W, 3) uint8 array, H and W multiples of 4, to DXT1 bytes."""
    h, w, _ = img.shape
    blocks = img.reshape(h // 4, 4, w // 4, 4, 3).swapaxes(1, 2).reshape(-1, 16, 3).astype(np.float32)
    lo = blocks.min(axis=1)
    hi = blocks.max(axis=1)
    inset = (hi - lo) / 16.0
    c0 = _rgb565(np.clip(hi - inset, 0, 255).round())
    c1 = _rgb565(np.clip(lo + inset, 0, 255).round())
    swap = c0 < c1
    c0, c1 = np.where(swap, c1, c0), np.where(swap, c0, c1)
    p0, p1 = _from565(c0), _from565(c1)
    palette = np.stack([p0, p1, (2 * p0 + p1) / 3, (p0 + 2 * p1) / 3], axis=1)        # (n, 4, 3)
    dist = ((blocks[:, :, None, :] - palette[:, None, :, :]) ** 2).sum(axis=-1)       # (n, 16, 4)
    idx = dist.argmin(axis=-1).astype(np.uint32)
    idx[c0 == c1] = 0  # equal endpoints select the 3-colour mode, where index 3 is transparent
    bits = (idx << (2 * np.arange(16, dtype=np.uint32))).sum(axis=1).astype(np.uint32)
    out = np.empty(len(blocks), dtype=[("c0", "<u2"), ("c1", "<u2"), ("bits", "<u4")])
    out["c0"], out["c1"], out["bits"] = c0, c1, bits
    return out.tobytes()


def write_dds(path, img):
    """img: PIL RGB image, square, power of two."""
    size = img.size[0]
    levels = []
    im = img
    while True:
        a = np.asarray(im, dtype=np.uint8)
        if a.shape[0] < 4:  # blocks are 4x4: repeat the pixels to fill one
            a = np.repeat(np.repeat(a, 4 // a.shape[0], axis=0), 4 // a.shape[1], axis=1)
        levels.append(dxt1(a))
        if im.size[0] == 1:
            break
        im = im.resize((im.size[0] // 2, im.size[1] // 2), Image.BOX)
    hdr = struct.pack("<4s7I44x", b"DDS ", 124, 0x000A1007, size, size, len(levels[0]), 0, len(levels))
    hdr += struct.pack("<2I4s5I", 32, 0x4, b"DXT1", 0, 0, 0, 0, 0)
    hdr += struct.pack("<5I", 0x00401008, 0, 0, 0, 0)
    assert len(hdr) == 128
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".tmp", "wb") as f:
        f.write(hdr)
        for lv in levels:
            f.write(lv)
    os.replace(path + ".tmp", path)


def write_elv(path, lvl, ilat, ilng, grid):
    """grid: (259, 259) float metres, row 0 at the southern padding row."""
    s, n, w, e = tile_bounds(lvl, ilat, ilng)
    raw = np.clip(np.round(grid / ELEV_RES), -32768, 32767).astype("<i2")
    inner = grid[1:-1, 1:-1]
    hdr = struct.pack("<4s6i2d4d3d", b"ELE\x01", 100, -16, GRID + 3, GRID + 3, 1, 1, ELEV_RES, 0.0,
                      math.radians(s), math.radians(n), math.radians(w), math.radians(e),
                      float(inner.min()), float(inner.max()), float(inner.mean()))
    assert len(hdr) == 100
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".tmp", "wb") as f:
        f.write(hdr)
        f.write(raw.tobytes())
    os.replace(path + ".tmp", path)


# ----------------------------------------------------------------------------
# Blocks of tiles
# ----------------------------------------------------------------------------
def tile_path(out, layer, lvl, ilat, ilng, ext):
    return os.path.join(out, layer, "%02d" % lvl, "%06d" % ilat, "%06d.%s" % (ilng, ext))


def do_surf_block(out, lvl, brow, bcol, wanted, force):
    todo = [(r, c) for (r, c) in wanted if force or not os.path.exists(tile_path(out, "Surf", lvl, r, c, "dds"))]
    if not todo:
        return 0, 0
    r0, c0 = brow * BLOCK, bcol * BLOCK
    s, _, w, _ = tile_bounds(lvl, r0 + BLOCK - 1, c0)
    _, n, _, e = tile_bounds(lvl, r0, c0 + BLOCK - 1)
    data = fetch(NAIP, {"bbox": "%.10f,%.10f,%.10f,%.10f" % (w, s, e, n), "bboxSR": 4326, "imageSR": 4326,
                        "size": "%d,%d" % (TILE * BLOCK, TILE * BLOCK), "format": "jpg",
                        "compressionQuality": 92, "interpolation": "RSP_BilinearInterpolation", "f": "image"})
    block = np.asarray(Image.open(io.BytesIO(data)).convert("RGB"))
    written = skipped = 0
    for (r, c) in todo:
        y, x = (r - r0) * TILE, (c - c0) * TILE
        a = block[y:y + TILE, x:x + TILE]
        nodata = (a.max(axis=-1) < 6)
        if nodata.mean() > 0.1:  # outside the imagery (open sea, abroad): keep what Orbiter already has
            skipped += 1
            continue
        if nodata.any():  # a thin gap: close it with the tile's typical colour
            a = a.copy()
            a[nodata] = np.median(a[~nodata], axis=0).astype(np.uint8)
        write_dds(tile_path(out, "Surf", lvl, r, c, "dds"), Image.fromarray(a))
        written += 1
    return written, skipped


def read_elevation(data):
    """Decode an elevation GeoTIFF to metres, with 0 where there is no data.

    The service leaves out the blocks of the image it has nothing for (open sea, abroad):
    their offset in the file's block table is zero. A decoder that does not know reads
    whatever bytes it finds there, so those blocks are blanked here from the table.
    Returns None if nothing in the image is data."""
    ImageFile.LOAD_TRUNCATED_IMAGES = True  # a file ending in left-out blocks is shorter than its header says
    im = Image.open(io.BytesIO(data))
    tags = im.tag_v2
    a = np.array(im, dtype=np.float32)
    have = np.ones(a.shape, bool)
    if 324 in tags and 322 in tags and 323 in tags:
        tw, th = int(tags[322]), int(tags[323])
        across = -(-a.shape[1] // tw)
        counts = tags.get(325, ())
        for k, off in enumerate(tags[324]):
            if off == 0 or (k < len(counts) and counts[k] == 0):
                y, x = (k // across) * th, (k % across) * tw
                have[y:y + th, x:x + tw] = False
    with np.errstate(invalid="ignore"):
        have &= np.isfinite(a) & (a > -500.0) & (a < 9000.0)  # the no-data marker inside a block is far outside
    if not have.any():
        return None
    return np.where(have, a, 0.0).astype(np.float32)


def do_elev_block(out, lvl, brow, bcol, wanted, force):
    todo = [(r, c) for (r, c) in wanted if force or not os.path.exists(tile_path(out, "Elev", lvl, r, c, "elv"))]
    if not todo:
        return 0, 0
    r0, c0 = brow * BLOCK, bcol * BLOCK
    s, _, w, _ = tile_bounds(lvl, r0 + BLOCK - 1, c0)
    _, n, _, e = tile_bounds(lvl, r0, c0 + BLOCK - 1)
    px = GRID * BLOCK + 3  # nodes of the block plus one padding node on each side
    dlat = (n - s) / (GRID * BLOCK)
    dlng = (e - w) / (GRID * BLOCK)
    # The service returns cell centres; widen the box so the centres fall on the grid nodes
    bbox = (w - 1.5 * dlng, s - 1.5 * dlat, e + 1.5 * dlng, n + 1.5 * dlat)
    data = fetch(DEM, {"bbox": "%.10f,%.10f,%.10f,%.10f" % bbox, "bboxSR": 4326, "imageSR": 4326,
                       "size": "%d,%d" % (px, px), "format": "tiff", "pixelType": "F32",
                       # Nearest neighbour: any blending would smear the junk in no-data areas into real heights
                       "interpolation": "RSP_NearestNeighbor", "f": "image"})
    a = read_elevation(data)
    if a is None or a.shape != (px, px):
        return 0, len(todo)
    a = a[::-1]  # south first
    written = 0
    for (r, c) in todo:
        y = (r0 + BLOCK - 1 - r) * GRID  # rows counted from the south of the block
        x = (c - c0) * GRID
        write_elv(tile_path(out, "Elev", lvl, r, c, "elv"), lvl, r, c, a[y:y + GRID + 3, x:x + GRID + 3])
        written += 1
    return written, 0


def parse_rings(text):
    rings = []
    for part in filter(None, (text or "").split(",")):
        lvl, km = part.split(":")
        rings.append((int(lvl), float(km)))
    return rings


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True, help="the body's texture directory, e.g. Textures/Earth")
    ap.add_argument("--site", nargs=2, type=float, required=True, metavar=("LNG", "LAT"))
    ap.add_argument("--surf", default="", help="surface rings, level:km,...")
    ap.add_argument("--elev", default="", help="elevation rings, level:km,...")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--force", action="store_true", help="rewrite tiles that already exist")
    args = ap.parse_args()
    lng, lat = args.site

    work = []
    for layer, rings, fn in (("Surf", parse_rings(args.surf), do_surf_block),
                             ("Elev", parse_rings(args.elev), do_elev_block)):
        for lvl, km in rings:
            blocks = {}
            for (r, c) in tiles_in_square(lvl, lng, lat, km):
                blocks.setdefault((r // BLOCK, c // BLOCK), []).append((r, c))
            for (br, bc), wanted in sorted(blocks.items()):
                work.append((layer, fn, lvl, br, bc, wanted))
    print("%d requests for %d tiles" % (len(work), sum(len(w[5]) for w in work)), flush=True)

    done = written = skipped = failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futs = {ex.submit(fn, args.out, lvl, br, bc, wanted, args.force): (layer, lvl, br, bc)
                for (layer, fn, lvl, br, bc, wanted) in work}
        for fut in concurrent.futures.as_completed(futs):
            done += 1
            try:
                w, s = fut.result()
                written += w
                skipped += s
            except Exception as exc:  # noqa: BLE001
                failed += 1
                print("failed %s: %s" % (futs[fut], exc), flush=True)
            if done % 20 == 0 or done == len(work):
                print("%d/%d requests, %d tiles written, %d without data, %d failed"
                      % (done, len(work), written, skipped, failed), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
