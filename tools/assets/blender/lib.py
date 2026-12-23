"""Sculpting monsters in Blender from code (run with the `bpy` package from PyPI, no display needed).

A creature is a clay of tapered capsules, each with a colour and a bone. The clay is voxel-remeshed into one
continuous skin, smoothed, decimated, painted (colour by the nearest clay, baked ambient occlusion) and weighted to
a skeleton by how near each vertex is to each bone's clay. Hard parts (horns, teeth, eyes) and hair are added as
separate meshes on a single bone. Blender space: X right, Y forward, Z up, metres.
"""
import math
import random

import bpy
import bmesh
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree

V = Vector


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def lin(c):
    """sRGB (as picked by eye) to the linear values glTF stores."""
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


class Blob:
    def __init__(self, a, b, ra, rb, color, bone, squash=(1.0, 1.0, 1.0)):
        self.a, self.b, self.ra, self.rb = V(a), V(b), ra, rb
        self.color, self.bone, self.squash = color, bone, V(squash)

    def dist(self, p):
        c = (self.a + self.b) * 0.5
        s = self.squash
        q = V(((p.x - c.x) / s.x, (p.y - c.y) / s.y, (p.z - c.z) / s.z)) + c
        ab = self.b - self.a
        t = 0.0 if ab.length_squared < 1e-9 else max(0.0, min(1.0, (q - self.a).dot(ab) / ab.length_squared))
        return ((q - (self.a + ab * t)).length - (self.ra + (self.rb - self.ra) * t)) * min(s)


def _ball(bm, center, r, seg=16):
    bmesh.ops.create_icosphere(bm, subdivisions=3 if r > 0.08 else 2, radius=r, matrix=Matrix.Translation(center))


def _capsule(bm, blob):
    start = len(bm.verts)
    a, b = blob.a, blob.b
    _ball(bm, a, blob.ra)
    ab = b - a
    if ab.length > 1e-4:
        _ball(bm, b, blob.rb)
        rot = V((0, 0, 1)).rotation_difference(ab.normalized()).to_matrix().to_4x4()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=24, radius1=blob.ra, radius2=blob.rb, depth=ab.length,
                              matrix=Matrix.Translation((a + b) * 0.5) @ rot)
    bm.verts.ensure_lookup_table()
    c = (a + b) * 0.5
    for v in bm.verts[start:]:
        d = v.co - c
        v.co = c + V((d.x * blob.squash.x, d.y * blob.squash.y, d.z * blob.squash.z))


def new_object(name, bm, material):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(material)
    for p in me.polygons:
        p.use_smooth = True
    return ob


def apply_modifiers(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    old = ob.data
    ob.modifiers.clear()
    ob.data = me
    bpy.data.meshes.remove(old)


def material(name="skin", rough=0.8, emit=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Specular IOR Level"].default_value = 0.25
    attr = nt.nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Col"
    nt.links.new(attr.outputs["Color"], bsdf.inputs["Base Color"])
    if emit:
        bsdf.inputs["Emission Color"].default_value = (*lin(emit), 1.0)
        bsdf.inputs["Emission Strength"].default_value = 0.8
    m.use_backface_culling = True
    return m


def skin(name, blobs, mat, voxel=0.028, smooth=8, tris=12000):
    bm = bmesh.new()
    for bl in blobs:
        _capsule(bm, bl)
    ob = new_object(name, bm, mat)
    r = ob.modifiers.new("remesh", "REMESH")
    r.mode, r.voxel_size = "VOXEL", voxel
    s = ob.modifiers.new("smooth", "SMOOTH")
    s.factor, s.iterations = 0.7, smooth
    apply_modifiers(ob)
    n = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if n > tris:
        d = ob.modifiers.new("decimate", "DECIMATE")
        d.ratio = tris / n
        apply_modifiers(ob)
    for p in ob.data.polygons:
        p.use_smooth = True
    return ob


def set_colors(ob, per_vertex):
    me = ob.data
    layer = me.color_attributes.get("Col") or me.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
    for i, c in enumerate(per_vertex):
        layer.data[i].color = (*lin(c), 1.0)
    me.color_attributes.active_color = layer
    me.color_attributes.render_color_index = me.color_attributes.find("Col")


def paint(ob, blobs, shade=None, sharp=0.035, grain=0.05, seed=3):
    """Colour each vertex from the clay it came from; shade(p, n, color) may change it."""
    random.seed(seed)
    me = ob.data
    out = []
    for v in me.vertices:
        ds = [bl.dist(v.co) for bl in blobs]
        m = min(ds)
        total, c = 0.0, [0.0, 0.0, 0.0]
        for bl, d in zip(blobs, ds):
            w = math.exp(-(d - m) / sharp)
            total += w
            for i in range(3):
                c[i] += bl.color[i] * w
        c = tuple(x / total for x in c)
        if shade:
            c = shade(v.co, v.normal, c)
        k = 1.0 + grain * 2.2 * noise.noise(v.co * 7.0) + grain * noise.noise(v.co * 23.0)
        out.append(tuple(max(0.0, min(1.0, x * k)) for x in c))
    set_colors(ob, out)


def bake_occlusion(objects, rays=20, reach=0.45, strength=0.55):
    """Darkens creases and undersides into the vertex colours, so forms read under flat game light."""
    verts, polys = [], []
    for ob in objects:
        base = len(verts)
        verts += [v.co.copy() for v in ob.data.vertices]
        polys += [[base + i for i in p.vertices] for p in ob.data.polygons]
    tree = BVHTree.FromPolygons(verts, polys)
    rnd = random.Random(7)
    dirs = []
    while len(dirs) < rays:
        d = V((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1)))
        if 0.1 < d.length <= 1.0:
            dirs.append(d.normalized())
    for ob in objects:
        layer = ob.data.color_attributes["Col"]
        for i, v in enumerate(ob.data.vertices):
            n = v.normal
            hit = 0.0
            for d in dirs:
                if d.dot(n) < 0:
                    d = d - n * (2 * d.dot(n))
                h = tree.ray_cast(v.co + n * 0.012, d, reach)
                if h[0] is not None:
                    hit += 1.0 - h[3] / reach
            light = 1.0 - strength * min(1.0, hit / rays * 1.8)
            light *= 0.86 + 0.14 * max(0.0, min(1.0, n.z + 0.5))  # a little sky from above
            c = layer.data[i].color
            layer.data[i].color = (c[0] * light, c[1] * light, c[2] * light, 1.0)


# ---- hard parts and hair --------------------------------------------------------------------------

def tube(name, path, radii, color, mat, sides=10, flat=1.0, rings=None, tip_color=None):
    """A smooth tapered tube along a path (horns, claws, serpents, locks). color may be a function of (t, angle)."""
    pts = spline(path, rings or max(6, len(path) * 4))
    bm = bmesh.new()
    loops, cols = [], []
    n = len(pts)
    ref = V((0, 0, 1))
    if abs((pts[1] - pts[0]).normalized().dot(ref)) > 0.9:
        ref = V((0, 1, 0))
    for i, p in enumerate(pts):
        t = i / (n - 1)
        d = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
        x = d.cross(ref).normalized()
        y = x.cross(d).normalized()
        ref = y
        f = t * (len(radii) - 1)
        k = min(int(f), len(radii) - 2)
        r = radii[k] + (radii[k + 1] - radii[k]) * (f - k)
        loop = []
        for s in range(sides):
            a = 2 * math.pi * s / sides
            loop.append(bm.verts.new(p + x * math.cos(a) * r + y * math.sin(a) * r * flat))
            c = color(t, a) if callable(color) else color
            if tip_color:
                c = mix(c, tip_color, t)
            cols.append(c)
        loops.append(loop)
    for i in range(n - 1):
        for s in range(sides):
            bm.faces.new((loops[i][s], loops[i][(s + 1) % sides], loops[i + 1][(s + 1) % sides], loops[i + 1][s]))
    bm.faces.new(list(reversed(loops[0])))
    bm.faces.new(loops[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    ob = new_object(name, bm, mat)
    set_colors(ob, cols)
    return ob


def flow_hair(name, surface, mat, count, flow, length, width, base, tip, keep=None, lift=0.22, seed=4, jitter=0.25, sides=3, rings=4, droop=0.12, flat=0.45, wave=0.0):
    """Locks rooted on a skin and lying along it the way `flow(p)` runs: fur that follows the form under it."""
    rnd = random.Random(seed)
    me = surface.data
    spots = [(v.co.copy(), v.normal.copy()) for v in me.vertices if keep is None or keep(v.co, v.normal)]
    rnd.shuffle(spots)
    chosen, gap = [], 0.0
    if spots:
        area = sum(p.area for p in me.polygons) * len(spots) / max(1, len(me.vertices))
        gap = math.sqrt(area / max(1, count)) * 0.7
    for p, n in spots:
        if all((p - q).length > gap for q, _ in chosen):
            chosen.append((p, n))
            if len(chosen) >= count:
                break
    locks = []
    for p, n in chosen:
        d = V(flow(p))
        d = d - n * d.dot(n)
        d = d.normalized() if d.length > 0.05 else V((0, 0, -1))
        side = d.cross(n).normalized()
        d = (d + side * rnd.uniform(-jitter, jitter)).normalized()
        ln = length(p) * rnd.uniform(0.75, 1.25) if callable(length) else length * rnd.uniform(0.75, 1.25)
        a = p - n * 0.012
        b = a + d * ln * 0.55 + n * ln * lift
        c = a + d * ln + n * ln * lift * 0.85 + V((0, 0, -ln * droop))
        col = base(p) if callable(base) else base
        col = mix(col, tip, rnd.uniform(0, 0.3))
        if wave:  # a flame-shaped lock, groomed: narrow at the root, full, then drawn out to a point that flicks outward
            path = [a, a + d * ln * 0.38 + n * ln * lift, a + d * ln * 0.74 + n * ln * lift * 0.6 + V((0, 0, -ln * droop * 0.5)),
                    c + n * ln * wave]
            radii = [width * 0.62, width, width * 0.66, 0.002]
        else:
            path, radii = [a, b, c], [width, width * 0.72, 0.002]
        locks.append(tube(name, path, radii, col, mat, sides=sides, flat=flat, rings=rings, tip_color=mix(col, tip, 0.6)))
    return join(locks, name)


def ball(name, center, r, color, mat, stretch=(1, 1, 1), sub=3):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=r)
    for v in bm.verts:
        v.co = V((v.co.x * stretch[0], v.co.y * stretch[1], v.co.z * stretch[2])) + V(center)
    ob = new_object(name, bm, mat)
    set_colors(ob, [color] * len(ob.data.vertices))
    return ob


def spline(path, count):
    """Catmull-Rom through the given points."""
    p = [V(q) for q in path]
    if len(p) == 2:
        return [p[0].lerp(p[1], i / (count - 1)) for i in range(count)]
    out = []
    segs = len(p) - 1
    for i in range(count):
        u = i / (count - 1) * segs
        k = min(int(u), segs - 1)
        t = u - k
        p0, p1, p2, p3 = p[max(k - 1, 0)], p[k], p[k + 1], p[min(k + 2, segs)]
        out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    return out


def join(objects, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    objects[0].name = name
    return objects[0]


# ---- skeleton --------------------------------------------------------------------------------------

def skeleton(bones):
    """bones: list of (name, head, parent). Every bone points straight up, so a game can turn it about model axes."""
    arm = bpy.data.armatures.new("rig")
    ob = bpy.data.objects.new("rig", arm)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, parent in bones:
        b = arm.edit_bones.new(name)
        b.head, b.tail = V(head), V(head) + V((0, 0, 0.1))
        if parent:
            b.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return ob


def weigh_by_blobs(ob, blobs, sharp=0.07):
    """Vertex weights from how near each bone's clay is."""
    groups = {}
    for v in ob.data.vertices:
        near = {}
        for bl in blobs:
            d = bl.dist(v.co)
            near[bl.bone] = min(d, near.get(bl.bone, 1e9))
        m = min(near.values())
        w = {b: math.exp(-(d - m) / sharp) for b, d in near.items()}
        top = sorted(w.items(), key=lambda kv: -kv[1])[:4]
        total = sum(x for _, x in top)
        for b, x in top:
            if b not in groups:
                groups[b] = ob.vertex_groups.new(name=b)
            groups[b].add([v.index], x / total, "REPLACE")


def weigh_one(ob, bone):
    g = ob.vertex_groups.new(name=bone)
    g.add(list(range(len(ob.data.vertices))), 1.0, "REPLACE")


def bind(ob, rig):
    ob.parent = rig
    mod = ob.modifiers.new("rig", "ARMATURE")
    mod.object = rig


def export(path):
    for ob in bpy.context.scene.collection.objects:
        if ob.type == "MESH":
            ob.data.validate()
            # the client's renderer shows stored colours as they are (models.gd says the same of the other assets),
            # so what is written is the colour as it should look, not linear light
            layer = ob.data.color_attributes.get("Col")
            for c in layer.data if layer else []:
                r, g, b, al = c.color
                c.color = (*(12.92 * x if x <= 0.0031308 else 1.055 * x ** (1 / 2.4) - 0.055 for x in (r, g, b)), al)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True, export_skins=True,
                              export_animations=False, export_vertex_color="ACTIVE", export_all_vertex_colors=False,
                              export_apply=False, export_normals=True, export_texcoords=False)


def triangles(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


# ---- feathers -------------------------------------------------------------------------------------------

def feather(a, direction, length, width, main, end, mat, droop=0.06, rings=6, sides=6):
    """One flight feather: a flat blade on a quill, darker or brighter toward the point."""
    a, d = V(a), V(direction).normalized()
    path = [a, a + d * length * 0.35, a + d * length * 0.72 + V((0, 0, -length * droop * 0.4)), a + d * length + V((0, 0, -length * droop))]
    return tube("feather", path, [width * 0.25, width, width * 0.8, 0.002], lambda t, ang: mix(main, end, max(0.0, t - 0.45) * 1.7),
                mat, sides=sides, flat=0.14, rings=rings)


def feather_wing(s, shoulder, elbow, wrist, tip, main, end, cover, mat, ragged=0.22, seed=1, scale=1.0, bone_r=0.075, hang=0.0):
    """A bird's wing held out: the arm, long primaries fanned from the hand, secondaries trailing from the forearm and
    two rows of coverts over the joint. s is -1 for the left wing, +1 for the right; points are given for the right."""
    rnd = random.Random(seed + s)
    sh, el, wr, tp = [V((s * p[0], p[1], p[2])) for p in (shoulder, elbow, wrist, tip)]
    parts = [tube("arm", [sh, el, wr, wr.lerp(tp, 0.45)], [bone_r, bone_r * 0.8, bone_r * 0.55, bone_r * 0.2], cover, mat, sides=8, rings=14)]

    def add(at, d, ln, w, lift=0.0, c=main, e=end):
        ln *= 1.0 - (rnd.random() * ragged if rnd.random() < 0.6 else 0.0)
        parts.append(feather(at + V((0, 0, lift)), d, ln, w, c, e, mat))

    for i in range(13):  # primaries
        t = i / 12
        at = wr.lerp(tp, 0.45 * t)
        d = V((s * (0.12 + 0.88 * t), -(1.0 - 0.72 * t) * (1.0 - 0.6 * hang), -0.05 + 0.07 * t - hang * (1.0 - 0.8 * t)))
        add(at, d, (0.85 + 0.45 * math.sin(math.pi * (0.25 + 0.75 * t) * 0.85)) * scale, 0.105 * scale, -0.006 * i)
    for i in range(16):  # secondaries
        t = i / 15
        at = sh.lerp(el, t * 2) if t < 0.5 else el.lerp(wr, t * 2 - 1)
        add(at, V((s * 0.14 * t, -1.0 + 0.55 * hang, -0.14 - hang)), (0.62 + 0.24 * t) * scale, 0.11 * scale, -0.02)
    for row, (ln, w, lift) in enumerate(((0.44, 0.075, 0.025), (0.24, 0.06, 0.055))):
        for i in range(18):
            t = (i + 0.5 * row) / 18
            at = sh.lerp(el, t * 2) if t < 0.5 else el.lerp(wr, min(1.0, t * 2 - 1))
            add(at + V((0, 0.03 * hang, 0)), V((s * 0.25 * t, -1.0 + 0.55 * hang, -0.10 - hang)), ln * scale, w * scale, lift, cover, main)
    parts.append(tube("claw", [wr, wr + V((s * 0.04, 0.13, 0.05)), wr + V((s * 0.02, 0.19, -0.05))], [0.035, 0.022, 0.001], (0.08, 0.06, 0.05), mat, sides=6))
    return join(parts, "wing")


def weigh_span(ob, side, s, elbow_x):
    """A wing: the inner part turns with the shoulder bone, the outer with the elbow's."""
    g1, g2 = ob.vertex_groups.new(name="wing_%s1" % side), ob.vertex_groups.new(name="wing_%s2" % side)
    for v in ob.data.vertices:
        out = max(0.0, min(1.0, (v.co.x * s - elbow_x + 0.22) / 0.44))
        g2.add([v.index], out, "REPLACE")
        g1.add([v.index], 1.0 - out, "REPLACE")
