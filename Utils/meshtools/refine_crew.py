"""
refine_crew.py - smoother crew figures in an Orbiter mesh, made with Blender

    blender -b --python refine_crew.py -- in.msh out.msh [--levels 1]

Works on the groups that draw the crew: every group whose texture is a pilot or
passenger texture, and every group whose label names a head or a visor. Each
is welded, subdivided (Catmull-Clark) and written back with new normals; edges
that were hard in the original stay hard. Groups keep their place in the file,
so group indices compiled into a vessel module stay valid.

The visor material becomes an opaque, mirror-coated sun visor: the figures in
these meshes have a photograph stretched over a few polygons for a face, and a
closed visor is what a suited pilot shows from outside anyway.
"""

import re
import sys

import bmesh
import bpy
from mathutils import Vector

CREW_TEXTURE = re.compile(r"(dgpilot|psngr)\d*\.dds", re.I)
CREW_LABEL = re.compile(r"(head|visor)", re.I)
VISOR_MATERIAL = re.compile(r"visor", re.I)
# diffuse, ambient, specular + power, emissive
VISOR_LINES = [
    "0.300 0.220 0.070 1.000",
    "0.300 0.220 0.070 1.000",
    "1.000 0.780 0.340 1.000 400",
    "0.000 0.000 0.000 1",
]


def parse(lines):
    """Index the file: groups (header span, GEOM line, counts), materials, textures."""
    groups, i, n = [], 0, len(lines)
    head_start = None
    mat_at = tex_at = None
    while i < n:
        t = lines[i].split()
        key = t[0].upper() if t else ""
        if key == "GEOM":
            nv, nt = int(t[1].rstrip(",")), int(t[2].rstrip(";"))
            hdr = lines[head_start:i] if head_start is not None else []
            groups.append({"hdr": (head_start if head_start is not None else i, i), "geom": i,
                           "nv": nv, "nt": nt, "header": hdr})
            i += 1 + nv + nt
            head_start = None
            continue
        if key == "MATERIALS":
            mat_at = i
            break
        if key in ("LABEL", "MATERIAL", "TEXTURE", "FLAG", "NONORMAL", "ZBIAS", "TEXWRAP", "STATIC", "DYNAMIC", "LOCK"):
            if head_start is None:
                head_start = i
        i += 1
    for j in range(mat_at, n):
        if lines[j].split() and lines[j].split()[0].upper() == "TEXTURES":
            tex_at = j
            break
    return groups, mat_at, tex_at


def group_state(groups):
    """MATERIAL and TEXTURE carry over from group to group until set again."""
    mat = tex = 0
    for g in groups:
        g["label"] = ""
        g["nonormal"] = False
        for l in g["header"]:
            t = l.split()
            k = t[0].upper()
            if k == "MATERIAL":
                mat = int(t[1].rstrip(";"))
            elif k == "TEXTURE":
                tex = int(t[1].rstrip(";"))
            elif k == "LABEL":
                g["label"] = " ".join(t[1:])
            elif k == "NONORMAL":
                g["nonormal"] = True
        g["mat"], g["tex"] = mat, tex


def refine(verts, tris, levels):
    """verts: list of (pos, normal or None, uv or None); tris: index triples. Returns the same, refined."""
    has_uv = verts[0][2] is not None
    bm = bmesh.new()
    bverts = [bm.verts.new(v[0]) for v in verts]
    bm.verts.ensure_lookup_table()
    uv_layer = bm.loops.layers.uv.new("uv") if has_uv else None
    n_layer = bm.loops.layers.float_vector.new("orig_n")
    for (a, b, c) in tris:
        if len({a, b, c}) < 3:
            continue
        try:
            f = bm.faces.new((bverts[a], bverts[b], bverts[c]))
        except ValueError:
            continue  # the same triangle twice
        for loop, idx in zip(f.loops, (a, b, c)):
            if has_uv:
                loop[uv_layer].uv = verts[idx][2]
            loop[n_layer] = verts[idx][1] if verts[idx][1] is not None else (0.0, 0.0, 0.0)
        f.smooth = True
    bm.normal_update()

    # Which way do the faces look, compared with the normals in the file?
    agree = sum(f.normal.dot(Vector(l[n_layer])) for f in bm.faces for l in f.loops)
    flipped = agree < 0.0
    if flipped:
        bmesh.ops.reverse_faces(bm, faces=bm.faces[:])

    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bm.normal_update()

    # An edge was hard if the two faces met at it with different normals in the file
    crease = bm.edges.layers.float.new("crease_edge")
    for e in bm.edges:
        if len(e.link_faces) != 2:
            continue
        hard = False
        for v in e.verts:
            ns = [Vector(l[n_layer]) for f in e.link_faces for l in f.loops if l.vert == v]
            if len(ns) == 2 and ns[0].length > 0.5 and ns[1].length > 0.5 and ns[0].angle(ns[1]) > 0.7:
                hard = True
        if hard:
            e.smooth = False
            e[crease] = 0.9

    me = bpy.data.meshes.new("crew")
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new("crew", me)
    bpy.context.scene.collection.objects.link(obj)
    mod = obj.modifiers.new("subd", "SUBSURF")
    mod.levels = levels
    mod.uv_smooth = "PRESERVE_BOUNDARIES"
    mod.boundary_smooth = "PRESERVE_CORNERS"
    tri = obj.modifiers.new("tri", "TRIANGULATE")
    tri.keep_custom_normals = True

    ev = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    out = ev.to_mesh()
    uvs = out.uv_layers.active.data if has_uv and out.uv_layers.active else None
    cn = out.corner_normals

    index, overts, otris = {}, [], []
    for poly in out.polygons:
        tri_idx = []
        for li in poly.loop_indices:
            co = out.vertices[out.loops[li].vertex_index].co
            nrm = cn[li].vector
            uv = uvs[li].uv if uvs else None
            key = (round(co.x, 6), round(co.y, 6), round(co.z, 6),
                   round(nrm.x, 4), round(nrm.y, 4), round(nrm.z, 4),
                   round(uv.x, 6) if uv else 0, round(uv.y, 6) if uv else 0)
            if key not in index:
                index[key] = len(overts)
                overts.append(((co.x, co.y, co.z), (nrm.x, nrm.y, nrm.z), (uv.x, uv.y) if uv else None))
            tri_idx.append(index[key])
        if flipped:
            tri_idx.reverse()
            # (normals were computed on the reversed faces; turn them back too)
        otris.append(tuple(tri_idx))
    if flipped:
        overts = [(p, (-n[0], -n[1], -n[2]), uv) for (p, n, uv) in overts]
    ev.to_mesh_clear()
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(me)
    return overts, otris


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    src, dst = argv[0], argv[1]
    levels = int(argv[argv.index("--levels") + 1]) if "--levels" in argv else 1

    with open(src, encoding="latin-1", newline="") as f:
        raw = f.read()
    eol = "\r\n" if "\r\n" in raw else "\n"
    lines = raw.split(eol)
    groups, mat_at, tex_at = parse(lines)
    group_state(groups)

    ntex = int(lines[tex_at].split()[1])
    textures = [lines[tex_at + 1 + k] for k in range(ntex)]
    crew_tex = {k + 1 for k, name in enumerate(textures) if CREW_TEXTURE.search(name)}

    out, cursor = [], 0
    for gi, g in enumerate(groups):
        target = g["tex"] in crew_tex or CREW_LABEL.search(g["label"])
        if not target or g["nv"] > 20000:
            continue
        verts = []
        for l in lines[g["geom"] + 1: g["geom"] + 1 + g["nv"]]:
            v = [float(x) for x in l.split()]
            pos, rest = tuple(v[0:3]), v[3:]
            nrm = None
            if not g["nonormal"] and len(rest) >= 3:
                nrm, rest = tuple(rest[0:3]), rest[3:]
            uv = tuple(rest[0:2]) if len(rest) >= 2 else None
            verts.append((pos, nrm, uv))
        if any(v[2] is None for v in verts) and any(v[2] is not None for v in verts):
            continue
        tris = [tuple(int(x) for x in l.split()[:3])
                for l in lines[g["geom"] + 1 + g["nv"]: g["geom"] + 1 + g["nv"] + g["nt"]]]
        # A visor is a handful of polygons bent into a curve: it needs the extra steps most
        nverts, ntris = refine(verts, tris, levels + 2 if g["nt"] < 100 else levels)
        if len(nverts) > 65000:
            continue  # indices are 16 bit

        out.extend(lines[cursor:g["geom"]])
        comment = lines[g["geom"]].split(";", 1)
        out.append("GEOM %d %d%s" % (len(nverts), len(ntris), ("\t;" + comment[1]) if len(comment) > 1 else ""))
        for (p, n, uv) in nverts:
            s = "%.6f %.6f %.6f" % p
            if not g["nonormal"]:
                s += " %.6f %.6f %.6f" % n
            if uv is not None:
                s += " %.6f %.6f" % uv
            out.append(s)
        out.extend("%d %d %d" % t for t in ntris)
        cursor = g["geom"] + 1 + g["nv"] + g["nt"]
        print("group %d %-18s %5d/%5d -> %5d/%5d" % (gi, g["label"] or "(tex %d)" % g["tex"], g["nv"], g["nt"], len(nverts), len(ntris)))
    out.extend(lines[cursor:])

    # Visor material
    for i, l in enumerate(out):
        t = l.split()
        if len(t) >= 2 and t[0].upper() == "MATERIAL" and VISOR_MATERIAL.search(t[1]) and not t[1].isdigit():
            out[i + 1:i + 5] = VISOR_LINES
            print("material", t[1], "-> sun visor")

    with open(dst, "w", encoding="latin-1", newline="") as f:
        f.write(eol.join(out))


main()
