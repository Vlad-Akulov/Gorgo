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


def black_hair(mat, body):
    """The mane does not stop at the shoulders: down the spine, under the belly, at the elbows and the tail's end."""
    dark = lambda p: mix(chimera.MANE, chimera.MANE_TIP, max(0.0, min(1.0, -p.y)))
    ridge = flow_hair("ridge", body, mat, 150, lambda p: (p.x * 0.3, -1.0, 0.1), lambda p: 0.14 + max(0.0, p.y + 0.3) * 0.22, 0.036, dark,
                      chimera.MANE_TIP, keep=lambda p, n: n.z > 0.6 and abs(p.x) < 0.11 and -0.75 < p.y < 0.55 and p.z > 1.2,
                      lift=0.55, jitter=0.12, sides=4, flat=0.25, droop=0.0)
    belly = flow_hair("belly", body, mat, 130, lambda p: (p.x * 0.4, -0.5, -1.0), 0.17, 0.034, chimera.MANE, chimera.MANE_TIP,
                      keep=lambda p, n: n.z < -0.4 and abs(p.x) < 0.22 and -0.2 < p.y < 0.75 and 0.55 < p.z < 0.95,
                      lift=0.15, jitter=0.15, sides=4, flat=0.25)
    elbows = flow_hair("elbows", body, mat, 90, lambda p: (p.x * 0.3, -1.0, -0.8), 0.19, 0.030, chimera.MANE, chimera.MANE_TIP,
                       keep=lambda p, n: 0.55 < p.z < 0.80 and 0.3 < p.y < 0.52 and n.y < -0.3 and abs(p.x) > 0.18,
                       lift=0.25, jitter=0.15, sides=4, flat=0.25)
    rnd = random.Random(9)
    tip = V(TAIL[4])
    tuft = []
    for i in range(44):
        a, b = rnd.uniform(0, 2 * math.pi), rnd.uniform(0.02, 0.13)
        d = V((math.cos(a) * b, -rnd.uniform(0.02, 0.18), math.sin(a) * b + rnd.uniform(0.05, 0.30)))
        root = tip + V((0, 0.05, -0.07))
        tuft.append(tube("tuft", [root, root + d * 0.6 + V((math.cos(a) * 0.05, 0, 0)), root + d * 1.25], [0.040, 0.034, 0.002],
                         chimera.MANE, mat, sides=5, flat=0.4, rings=5, tip_color=chimera.MANE_TIP))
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
    face_ob, jaw_ob, claws = chimera.face(mat, glow)
    mane_ob = chimera.mane(hair)
    ridge, belly, elbows, tuft = black_hair(hair, body)
    bake_occlusion([body, mane_ob, face_ob, jaw_ob, ridge, belly, elbows])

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
