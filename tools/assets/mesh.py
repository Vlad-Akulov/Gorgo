"""Tiny low-poly mesh builder and binary glTF (.glb) writer. Standard library only.

Conventions: metres, Y up, model front faces +Z (glTF convention; Godot imports
it as-is, so rotate 180 degrees about Y if you want "forward" to be -Z).
Origin sits at the centre of the base footprint, on the ground plane.
"""
import json
import math
import struct


def _rot(v, rx, ry, rz):
    x, y, z = v
    if rx:
        c, s = math.cos(rx), math.sin(rx)
        y, z = y * c - z * s, y * s + z * c
    if ry:
        c, s = math.cos(ry), math.sin(ry)
        x, z = x * c + z * s, -x * s + z * c
    if rz:
        c, s = math.cos(rz), math.sin(rz)
        x, y = x * c - y * s, x * s + y * c
    return (x, y, z)


class Mesh:
    def __init__(self):
        self.tris = {}  # material name -> list of (v0, v1, v2)
        self.materials = {}  # name -> (r, g, b, roughness, metallic)

    def material(self, name, rgb, rough=0.85, metal=0.0):
        self.materials[name] = (*rgb, rough, metal)
        return name

    def _add(self, mat, tris, pos, rot):
        """Shapes are convex, so wind each triangle to face away from the shape centre."""
        out = self.tris.setdefault(mat, [])
        verts = [v for t in tris for v in t]
        c = [sum(v[i] for v in verts) / len(verts) for i in range(3)]
        for a, b, d in tris:
            n = _normal(a, b, d)
            m = [(a[i] + b[i] + d[i]) / 3 - c[i] for i in range(3)]
            if sum(n[i] * m[i] for i in range(3)) < 0:
                b, d = d, b
            out.append(tuple(tuple(x + y for x, y in zip(_rot(v, *rot), pos)) for v in (a, b, d)))

    def box(self, mat, pos, size, rot=(0, 0, 0), y0=True):
        """Box of `size` (x,y,z). pos is the centre of the bottom face if y0 else the centre."""
        sx, sy, sz = (s / 2 for s in size)
        oy = sy if y0 else 0
        p = [(x * sx, y * sy + oy, z * sz) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
        faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
        tris = []
        for a, b, c, d in faces:
            tris += [(p[a], p[b], p[c]), (p[a], p[c], p[d])]
        self._add(mat, tris, pos, rot)

    def cyl(self, mat, pos, r, h, seg=8, r_top=None, rot=(0, 0, 0), cap=True):
        """Cylinder or cone frustum standing on pos (r_top=0 gives a cone)."""
        rt = r if r_top is None else r_top
        tris = []
        ring = lambda rad, y: [(rad * math.cos(2 * math.pi * i / seg), y, rad * math.sin(2 * math.pi * i / seg)) for i in range(seg)]
        b, t = ring(r, 0), ring(rt, h)
        for i in range(seg):
            j = (i + 1) % seg
            tris.append((b[i], t[i], b[j]))
            if rt > 1e-6:
                tris.append((b[j], t[i], t[j]))
            if cap:
                tris.append(((0, 0, 0), b[i], b[j]))
                if rt > 1e-6:
                    tris.append(((0, h, 0), t[j], t[i]))
        self._add(mat, tris, pos, rot)

    def sphere(self, mat, pos, r, rings=4, seg=8, squash=1.0, rot=(0, 0, 0)):
        pts = []
        for i in range(rings + 1):
            phi = math.pi * i / rings
            pts.append([(r * math.sin(phi) * math.cos(2 * math.pi * j / seg),
                         r * math.cos(phi) * squash,
                         r * math.sin(phi) * math.sin(2 * math.pi * j / seg)) for j in range(seg)])
        tris = []
        for i in range(rings):
            for j in range(seg):
                k = (j + 1) % seg
                a, b, c, d = pts[i][j], pts[i][k], pts[i + 1][k], pts[i + 1][j]
                if i > 0:
                    tris.append((a, b, c))
                if i < rings - 1:
                    tris.append((a, c, d))
        self._add(mat, tris, pos, rot)

    def flip_front(self):
        """Rotate 180 degrees about Y (x,z -> -x,-z); winding is preserved."""
        for k, ts in self.tris.items():
            self.tris[k] = [tuple((-v[0], v[1], -v[2]) for v in t) for t in ts]

    def bounds(self):
        vs = [v for ts in self.tris.values() for t in ts for v in t]
        return tuple(min(v[i] for v in vs) for i in range(3)), tuple(max(v[i] for v in vs) for i in range(3))

    def tri_count(self):
        return sum(len(t) for t in self.tris.values())


def _normal(a, b, c):
    u = [b[i] - a[i] for i in range(3)]
    v = [c[i] - a[i] for i in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    l = math.sqrt(sum(x * x for x in n)) or 1.0
    return tuple(x / l for x in n)


def write_glb(mesh, path, name):
    mats = list(mesh.tris.keys())
    bin_chunks, views, accessors, prims = bytearray(), [], [], []
    for mi, m in enumerate(mats):
        pos, nor, idx = [], [], []
        for a, b, c in mesh.tris[m]:
            n = _normal(a, b, c)
            for v in (a, b, c):
                idx.append(len(pos))
                pos.append(v)
                nor.append(n)

        def push(data, fmt, target, count, typ, ctype, mn=None, mx=None):
            off = len(bin_chunks)
            bin_chunks.extend(struct.pack(f"<{len(data)}{fmt}", *data))
            while len(bin_chunks) % 4:
                bin_chunks.append(0)
            views.append({"buffer": 0, "byteOffset": off, "byteLength": struct.calcsize(f"<{len(data)}{fmt}"), "target": target})
            acc = {"bufferView": len(views) - 1, "componentType": ctype, "count": count, "type": typ}
            if mn:
                acc["min"], acc["max"] = mn, mx
            accessors.append(acc)
            return len(accessors) - 1

        flat = lambda L: [x for v in L for x in v]
        mn = [min(p[i] for p in pos) for i in range(3)]
        mx = [max(p[i] for p in pos) for i in range(3)]
        ap = push(flat(pos), "f", 34962, len(pos), "VEC3", 5126, mn, mx)
        an = push(flat(nor), "f", 34962, len(nor), "VEC3", 5126)
        ai = push(idx, "I", 34963, len(idx), "SCALAR", 5125)
        prims.append({"attributes": {"POSITION": ap, "NORMAL": an}, "indices": ai, "material": mi})
    gm = [{"name": m, "pbrMetallicRoughness": {"baseColorFactor": [*mesh.materials[m][:3], 1.0],
                                                "roughnessFactor": mesh.materials[m][3],
                                                "metallicFactor": mesh.materials[m][4]}} for m in mats]
    doc = {"asset": {"version": "2.0", "generator": "gorgo tools/assets"},
           "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": name, "mesh": 0}],
           "meshes": [{"name": name, "primitives": prims}], "materials": gm,
           "buffers": [{"byteLength": len(bin_chunks)}], "bufferViews": views, "accessors": accessors}
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    total = 12 + 8 + len(js) + 8 + len(bin_chunks)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, total))
        f.write(struct.pack("<I4s", len(js), b"JSON") + js)
        f.write(struct.pack("<I4s", len(bin_chunks), b"BIN\0") + bytes(bin_chunks))
