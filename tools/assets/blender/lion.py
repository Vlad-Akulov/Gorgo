"""The Nemean lion, whose hide no blade goes through: pale gold, a black mane running down its spine and under its
belly, a heavy black-tufted tail. Built on the chimera's lion (chimera.py), recoloured and made its own.
    python tools/assets/blender/lion.py      # writes assets/models/monster_lion.glb
"""
import math
import os
import random

import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
import chimera  # noqa: E402

chimera.TAWNY, chimera.CREAM, chimera.DUSK = (0.90, 0.74, 0.42), (0.98, 0.92, 0.72), (0.66, 0.47, 0.20)
chimera.MANE, chimera.MANE_TIP, chimera.MANE_FACE = (0.11, 0.065, 0.05), (0.025, 0.018, 0.018), (0.36, 0.17, 0.07)
chimera.CLAW = (0.80, 0.52, 0.16)  # claws like bronze

FRAME, CENTER = 1.3, 1.15
HEAD_AT, HEAD_FROM_CAM = (0, 1.55, 1.38), (1.4, 2.4, 0.2)
TAIL = [(0, -0.82, 1.16), (0, -1.20, 0.86), (0, -1.55, 0.66), (0, -1.90, 0.68), (0, -2.12, 0.94)]

BONES = [b for b in chimera.BONES if not b[0].startswith(("goat", "snake", "tail"))]
BONES += [("tail%d" % (i + 1), TAIL[i], "hips" if i == 0 else "tail%d" % i) for i in range(4)]


def body_clay():
    c = [bl for bl in chimera.body_clay() if not bl.bone.startswith("goat")]
    for i in range(4):
        c.append(Blob(TAIL[i], TAIL[i + 1], 0.11 - i * 0.015, 0.095 - i * 0.015, chimera.TAWNY, "tail%d" % (i + 1)))
    return c


def shade(p, n, c):
    c = mix(c, chimera.CREAM, max(0.0, min(1.0, (-n.z - 0.15) * 1.6)) * 0.8)
    c = mix(c, chimera.DUSK, max(0.0, min(1.0, (n.z - 0.45) * 1.8)) * (0.7 if p.z > 1.2 and p.y < 0.75 else 0.0))
    if p.y > 1.42 and p.z < 1.50:
        c = mix(c, chimera.LIP, 0.75)
    return c


def soft_mane(mat):
    """A heavy mane as hair really lies: long locks in layers, combed back from the face and hanging under their own
    weight, warm brown round the face and black behind, over one rounded mass."""
    clay = chimera.mane_clay()
    mass = skin("manemass", clay, mat, voxel=0.028, smooth=16, tris=3000)
    bm = bmesh.new()
    bm.from_mesh(mass.data)
    gone = [v for v in bm.verts if v.co.y > 1.07 and abs(v.co.x) < 0.25 and 1.36 < v.co.z < 1.89]
    bmesh.ops.delete(bm, geom=gone, context="VERTS")
    bm.to_mesh(mass.data)
    bm.free()

    def colour(p):
        r = math.hypot(p.x, p.z - 1.64)
        if p.y > 0.98 and r < 0.46:
            return mix(chimera.MANE_FACE, chimera.MANE, max(0.0, min(1.0, (r - 0.30) * 6)))
        return mix(chimera.MANE, chimera.MANE_TIP, max(0.0, min(1.0, (1.45 - p.z) * 1.4 + (0.8 - p.y) * 1.2)))

    for v in mass.data.vertices:  # fuller over the crown and shoulders
        v.co = V((0, 0.85, 1.52)) + (v.co - V((0, 0.85, 1.52))) * (1.10 if v.co.y < 1.0 else 1.0)
    set_colors(mass, [mix(colour(v.co), (0.0, 0.0, 0.0), 0.15) for v in mass.data.vertices])

    def flow(p):  # out from the face, then back and down
        away = V((p.x, 0, p.z - 1.64))
        return away.normalized() * (0.25 + max(0.0, p.y - 0.9) * 1.6) + V((0, -0.85, -0.75))

    under = coat("maneunder", mass, mat, 260, flow, 0.44, 0.056, colour, chimera.MANE_TIP, lift=0.04, jitter=0.10,
                 wave=0.42, seed=5, rings=6, fall=0.18, shade_root=0.80, clumps=True, flick=0.01)
    over = coat("maneover", mass, mat, 220, flow, lambda p: 0.40 + max(0.0, min(0.16, (1.1 - p.y) * 0.28)), 0.036, colour,
                mix(chimera.MANE_FACE, chimera.MANE, 0.35), lift=0.12, jitter=0.16, wave=0.46, seed=8, rings=6, fall=0.34,
                shade_root=0.85, clumps=True, flick=0.07)
    frame = []
    rnd = random.Random(11)
    for row, (count, reach, shade) in enumerate(((34, 0.34, chimera.MANE_FACE), (34, 0.47, mix(chimera.MANE_FACE, chimera.MANE, 0.5)),
                                                 (30, 0.58, chimera.MANE))):
        for i in range(count):  # tresses round the face: out, back and down, their ends tossed up again
            a = 2 * math.pi * (i + 0.5 * row) / count + rnd.uniform(-0.09, 0.09)
            out = V((math.cos(a), 0, math.sin(a)))
            along = V((-out.z, 0, out.x))
            root = V((out.x * (0.205 + row * 0.060), 1.14 - row * 0.078, 1.64 + out.z * (0.235 + row * 0.064)))
            bib = max(0.0, -out.z - 0.25)  # under the chin it grows long and hangs on the chest
            ln = reach * rnd.uniform(0.65, 1.40) * (1.0 + bib * 0.25)
            top = max(0.0, out.z)  # on the crown they lie back along the skull, not up in the air
            fall = V((0, 0, -ln * (0.52 + bib * 0.1 + top * 0.25)))
            bend = along * ln * rnd.uniform(0.10, 0.18) * (1 if out.x > 0 else -1)  # both sides sweep alike
            toss = out * ln * rnd.uniform(-0.06, 0.12) * (1.0 - top) + V((0, 0, ln * rnd.uniform(0.0, 0.14) * (1.0 - top)))
            bend *= 1.0 - 0.7 * top
            out = V((out.x, 0, out.z * (1.0 - 0.45 * top)))
            path = [root, root + out * ln * 0.34 + V((0, -ln * 0.20, 0)) + bend,
                    root + out * ln * 0.46 + V((0, -ln * 0.55, 0)) - bend * 0.6 + fall * 0.40,
                    root + out * ln * 0.46 + V((0, -ln * 0.90, 0)) + fall * 0.85 + toss]
            pts = spline(path, 6)
            up = (V((0, 0.8, 0)) + out * 0.6).normalized()
            ups = [up.lerp(out, min(1.0, k / 3)).normalized() for k in range(6)]
            frame.append(clump("frame", pts, ups, 0.036, lambda t, c=shade: mix(mix(c, (0, 0, 0), 0.12), mix(c, chimera.MANE, 0.35), min(1.0, t * 1.6)),
                               mat, fork=(rnd.uniform(0.6, 1.4), rnd.uniform(0.2, 1.0))))
    for i in range(26):  # the forelock: rooted on the brow and swept back up into the mane
        x = (i / 25 - 0.5) * 0.30 + rnd.uniform(-0.01, 0.01)
        z = 1.835 - x * x * 1.6 - (0.03 if i % 2 else 0.0)
        root = V((x, 1.30 - x * x * 2.0, z))
        ln = rnd.uniform(0.22, 0.32)
        path = [root, root + V((x * 0.15, -ln * 0.30, ln * 0.32)), root + V((x * 0.35, -ln * 0.68, ln * 0.45)), root + V((x * 0.5, -ln * 1.05, ln * 0.40))]
        frame.append(ribbon("frame", spline(path, 7), [V((x, 0.45, 1)).normalized()] * 7, 0.030, profile=LOCK, mat=mat,
                            colour=lambda t: mix(chimera.MANE_FACE, mix(chimera.MANE_FACE, chimera.MANE, 0.6), t)))
    return mass, join([under, over] + frame, "manehair")


def black_hair(mat, body):
    """The mane does not stop at the shoulders: down the spine, under the belly, at the elbows and the tail's end."""
    dark = lambda p: mix(chimera.MANE, chimera.MANE_TIP, max(0.0, min(1.0, -p.y)))
    ridge = coat("ridge", body, mat, 150, lambda p: (p.x * 0.3, -1.0, 0.0), lambda p: 0.14 + max(0.0, p.y + 0.3) * 0.22, 0.026, dark,
                 chimera.MANE_TIP, keep=lambda p, n: n.z > 0.6 and abs(p.x) < 0.11 and -0.75 < p.y < 0.55 and p.z > 1.2,
                 lift=0.14, wave=0.15, fall=0.0)
    belly = coat("belly", body, mat, 220, lambda p: (p.x * 0.3, -0.8, -0.8), 0.12, 0.030, mix(chimera.DUSK, chimera.MANE, 0.55), chimera.MANE,
                 keep=lambda p, n: n.z < -0.25 and abs(p.x) < 0.24 and -0.2 < p.y < 0.75 and 0.55 < p.z < 0.98,
                 lift=0.0, jitter=0.07, wave=0.15, fall=0.05, rings=7, shade_root=1.0)
    chest = coat("chest", body, mat, 150, lambda p: (p.x * 0.5, -0.25, -1.0), 0.26, 0.030, chimera.MANE_FACE, chimera.MANE,
                 keep=lambda p, n: n.y > 0.15 and p.y > 0.55 and abs(p.x) < 0.27 and 0.88 < p.z < 1.34,
                 lift=0.08, jitter=0.07, wave=0.25, fall=0.1, rings=7, profile=LOCK, shade_root=0.85)
    belly = join([belly, chest], "belly")
    elbows = coat("elbows", body, mat, 80, lambda p: (p.x * 0.3, -1.0, -0.8), 0.12, 0.028, mix(chimera.DUSK, chimera.MANE, 0.6), chimera.MANE,
                  keep=lambda p, n: 0.55 < p.z < 0.80 and 0.3 < p.y < 0.52 and n.y < -0.3 and abs(p.x) > 0.18,
                  lift=0.0, wave=0.15, fall=0.05)
    rnd = random.Random(9)
    tip = V(TAIL[4])
    tuft = []
    for row, (count, rad, ln, bulge) in enumerate(((22, 0.035, 0.30, 0.095), (18, 0.022, 0.36, 0.070), (12, 0.008, 0.42, 0.040))):
        for i in range(count):  # a full, rounded brush, its locks curving in together at the end
            a = 2 * math.pi * (i + 0.5 * row) / count + rnd.uniform(-0.2, 0.2)
            out = V((math.cos(a), 0, math.sin(a)))
            axis = V((0, -0.35, 1.0)).normalized()
            out = (out - axis * out.dot(axis)).normalized()
            root = tip + V((0, 0.05, -0.08)) + out * rad
            length = ln * rnd.uniform(0.85, 1.12)
            path = [root, root + axis * length * 0.35 + out * bulge, root + axis * length * 0.70 + out * bulge,
                    root + axis * length + out * bulge * 0.3]
            pts = spline(path, 6)
            tuft.append(ribbon("tuft", pts, [out] * 6, 0.024, lambda t: mix(chimera.MANE, chimera.MANE_TIP, t), mat))
    return ridge, belly, elbows, join(tuft, "tuft")


def build():
    reset()
    mat = material("hide", 0.6)
    hair = material("hair", 0.65)
    hair.use_backface_culling = False
    glow = material("eyes", 0.4, emit=(1.0, 0.65, 0.1))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.022, smooth=6, tris=16000)
    paint(body, clay, shade=shade)
    face_ob, jaw_ob, claws = chimera.face(mat, glow, round_ears=True)
    mass_ob, locks_ob = soft_mane(hair)
    ridge, belly, elbows, tuft = black_hair(hair, body)
    bake_occlusion([body, mass_ob, face_ob, jaw_ob, locks_ob, ridge, belly, elbows, tuft],
                   coats=(locks_ob, ridge, belly, elbows, tuft))
    mane_ob = join([mass_ob, locks_ob], "mane")

    rig = skeleton(BONES)
    for ob in (body, ridge, belly, elbows):
        weigh_by_blobs(ob, clay, sharp=0.06)
    weigh_by_blobs(mane_ob, [b for b in clay if b.bone in ("head", "neck", "chest")], sharp=0.09)
    weigh_one(face_ob, "head")
    weigh_one(jaw_ob, "jaw")
    weigh_one(tuft, "tail4")
    pieces = [body, mane_ob, face_ob, jaw_ob, ridge, belly, elbows, tuft]
    for name, ob in claws.items():
        weigh_one(ob, name)
        pieces.append(ob)
    near = join(pieces, "near")
    chimera.stalk(near, rig)
    bind(near, rig)
    far = near.copy()
    far.data = near.data.copy()
    far.name = "far"
    bpy.context.scene.collection.objects.link(far)
    far.modifiers.clear()
    d = far.modifiers.new("decimate", "DECIMATE")
    d.ratio = 0.14
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_lion.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
