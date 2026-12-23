"""The harpy: a starved, shrieking hag from the neck up, a great ragged bird below, all talons.
    python tools/assets/blender/harpy.py       # writes assets/models/monster_harpy.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403

SKIN, SKIN_DARK = (0.66, 0.70, 0.58), (0.30, 0.34, 0.30)
PLUME, PLUME_END, COVER, BREAST = (0.14, 0.09, 0.24), (0.52, 0.16, 0.50), (0.24, 0.13, 0.34), (0.42, 0.36, 0.48)
HAIR, HAIR_END = (0.05, 0.03, 0.07), (0.30, 0.08, 0.30)
SHANK, TALON, LIP, MAW = (0.80, 0.55, 0.12), (0.06, 0.04, 0.04), (0.20, 0.05, 0.10), (0.22, 0.01, 0.03)
FRAME, CENTER = 1.15, 1.15
HEAD_AT, HEAD_FROM_CAM = (0, 0.40, 1.72), (0.9, 2.2, 0.15)

BONES = [("root", (0, 0, 0), None), ("body", (0, -0.08, 0.92), "root"), ("chest", (0, 0.04, 1.22), "body"),
         ("neck", (0, 0.16, 1.50), "chest"), ("head", (0, 0.28, 1.68), "neck"), ("jaw", (0, 0.36, 1.66), "head"),
         ("tail", (0, -0.30, 0.90), "body")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("wing_%s1" % side, (s * 0.20, 0.02, 1.42), "chest"), ("wing_%s2" % side, (s * 0.82, -0.12, 2.00), "wing_%s1" % side),
              ("leg_%s" % side, (s * 0.18, -0.06, 0.90), "body"), ("foot_%s" % side, (s * 0.24, 0.04, 0.34), "leg_%s" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=PLUME, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, -0.14, 0.92), (0, -0.02, 1.10), 0.21, 0.17, "body", COVER)                       # hips
    add((0, -0.02, 1.10), (0, 0.08, 1.38), 0.16, 0.235, "chest", BREAST, (1.05, 0.9, 1))
    add((0, -0.12, 1.34), (0, -0.02, 1.48), 0.19, 0.14, "chest", PLUME, (1.3, 1, 1))         # hunched shoulders
    add((0, 0.08, 1.44), (0, 0.27, 1.66), 0.085, 0.066, "neck", SKIN)                        # a scrawny neck
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.10, 0.01, 1.42), (s * 0.30, 0.0, 1.47), 0.11, 0.085, "chest", COVER)
        add((s * 0.17, -0.06, 0.90), (s * 0.24, 0.10, 0.60), 0.16, 0.085, "leg_%s" % side, COVER)   # feathered thigh
        add((s * 0.24, 0.10, 0.60), (s * 0.24, 0.03, 0.36), 0.058, 0.048, "leg_%s" % side, SHANK)
        add((s * 0.24, 0.03, 0.36), (s * 0.25, 0.10, 0.17), 0.050, 0.060, "foot_%s" % side, SHANK)
    return c


def head_clay():
    c = []

    def add(a, b, ra, rb, color=SKIN, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 0.27, 1.78), (0, 0.33, 1.80), 0.135, 0.13)
    add((0, 0.37, 1.74), (0, 0.41, 1.70), 0.095, 0.065, SKIN, (1.05, 1, 1))
    for s in (-1, 1):
        add((s * 0.10, 0.40, 1.835), (s * 0.015, 0.465, 1.805), 0.026, 0.030, SKIN_DARK)     # brow
        add((s * 0.095, 0.40, 1.745), (s * 0.055, 0.45, 1.725), 0.033, 0.026)                # sharp cheekbones
        add((s * 0.07, 0.40, 1.70), (s * 0.02, 0.46, 1.695), 0.026, 0.022)                   # drawn lip
    add((0, 0.455, 1.805), (0, 0.54, 1.73), 0.020, 0.022)                                    # a hooked beak of a nose
    add((0, 0.54, 1.73), (0, 0.535, 1.695), 0.020, 0.008)
    return c


def head_shade(p, n, c):
    for s in (-1, 1):
        d = (p - V((s * 0.052, 0.445, 1.782))).length
        c = mix(c, (0.08, 0.03, 0.09), max(0.0, min(1.0, (0.070 - d) * 30)))
    if p.z < 1.72 and p.y > 0.39:
        c = mix(c, LIP, min(1.0, (1.72 - p.z) * 40))
    return c


def face(mat, glow):
    parts, jaw_parts = [], []
    for s in (-1, 1):
        parts.append(ball("eye", (s * 0.052, 0.448, 1.780), 0.026, (1.0, 0.86, 0.10), glow, (1.2, 0.7, 0.8), 3))
        parts.append(ball("pupil", (s * 0.052, 0.466, 1.780), 0.008, (0.0, 0.0, 0.0), mat, (0.6, 0.6, 1.7), 2))
        parts.append(tube("lid", [(s * 0.10, 0.425, 1.822), (s * 0.052, 0.47, 1.806), (s * 0.012, 0.47, 1.776)], [0.004, 0.012, 0.006], HAIR, mat, sides=6))
        parts.append(tube("ear", [(s * 0.13, 0.27, 1.76), (s * 0.22, 0.20, 1.82), (s * 0.29, 0.08, 1.93)], [0.045, 0.030, 0.002], SKIN, mat, sides=8, flat=0.35))
        parts.append(tube("fang", [(s * 0.036, 0.47, 1.693), (s * 0.038, 0.48, 1.635)], [0.011, 0.001], (0.94, 0.90, 0.76), mat, sides=6))
        jaw_parts.append(tube("fang", [(s * 0.028, 0.455, 1.586), (s * 0.030, 0.466, 1.636)], [0.010, 0.001], (0.94, 0.90, 0.76), mat, sides=6))
    for i in range(-3, 4):
        x = i * 0.012
        parts.append(tube("tooth", [(x, 0.475 - abs(x) * 0.5, 1.690), (x, 0.478 - abs(x) * 0.5, 1.668)], [0.006, 0.001], (0.90, 0.85, 0.68), mat, sides=4))
        jaw_parts.append(tube("tooth", [(x, 0.458 - abs(x) * 0.5, 1.595), (x, 0.461 - abs(x) * 0.5, 1.617)], [0.006, 0.001], (0.90, 0.85, 0.68), mat, sides=4))
    jaw_clay = [Blob((0, 0.34, 1.62), (0, 0.435, 1.572), 0.062, 0.036, SKIN, "jaw", (1.15, 1, 0.7))]
    jaw = skin("jawskin", jaw_clay, mat, voxel=0.008, smooth=3, tris=600)
    paint(jaw, jaw_clay, shade=lambda p, n, c: mix(c, MAW, max(0.0, n.z - 0.3) * 1.6))
    jaw_parts.append(jaw)
    parts.append(ball("throat", (0, 0.39, 1.650), 0.055, (0.07, 0.0, 0.02), mat, (0.95, 1.0, 0.8)))
    return join(parts, "face"), join(jaw_parts, "jawparts")


def hair(mat):
    rnd = random.Random(12)
    locks = []
    for i in range(70):
        a = rnd.uniform(-0.35, math.pi + 0.35)
        root = V((math.cos(a) * 0.115, rnd.uniform(0.20, 0.36), 1.80 + math.sin(a) * 0.12))
        out = V((math.cos(a), 0, math.sin(a)))
        ln = rnd.uniform(0.35, 1.0)
        wild = V((rnd.uniform(-0.1, 0.1), 0, rnd.uniform(-0.06, 0.12)))
        locks.append(tube("lock", [root, root + out * 0.10 * ln + V((0, -0.30 * ln, 0.10 * ln)), root + out * 0.20 * ln + V((0, -0.66 * ln, 0.02)) + wild,
                                   root + out * 0.22 * ln + V((0, -ln, -0.14 * ln)) + wild * 1.6],
                          [0.020, 0.022, 0.012, 0.001], HAIR, mat, sides=4, flat=0.45, rings=8, tip_color=HAIR_END))
    return join(locks, "hair")


def plumage(mat, body):
    """Small feathers lying over the breast, back and thighs, and the long fan of the tail."""
    scales = flow_hair("down", body, mat, 420, lambda p: (0, -0.45, -1), lambda p: 0.13, 0.034,
                       lambda p: BREAST if p.y > 0.04 and p.z > 1.0 else COVER, PLUME_END,
                       keep=lambda p, n: 0.62 < p.z < 1.50, lift=0.20, jitter=0.15, sides=4, flat=0.2)
    fan = []
    for i in range(11):
        t = (i - 5) / 5.0
        fan.append(feather((t * 0.09, -0.28, 0.92 - abs(t) * 0.02), (t * 0.42, -1.0, -0.42), 1.05 - abs(t) * 0.28, 0.075, PLUME, PLUME_END, mat))
    return scales, join(fan, "tailfan")


def feet(mat):
    out = {}
    for s, side in ((-1, "l"), (1, "r")):
        toes = []
        base = V((s * 0.25, 0.09, 0.17))
        for dx, dy, ln in ((-0.62, 0.8, 0.30), (0.0, 1.0, 0.34), (0.62, 0.8, 0.30), (0.0, -1.0, 0.22)):
            d = V((dx, dy, 0)).normalized()
            k = base + d * ln * 0.55 + V((0, 0, -0.02))
            e = base + d * ln + V((0, 0, -0.09))
            toes.append(tube("toe", [base, k, e], [0.045, 0.033, 0.026], SHANK, mat, sides=8, rings=8))
            toes.append(tube("talon", [e, e + d * 0.10 + V((0, 0, -0.015)), e + d * 0.14 + V((0, 0, -0.11)), e + d * 0.09 + V((0, 0, -0.17))],
                             [0.030, 0.022, 0.012, 0.001], TALON, mat, sides=7, rings=10))
        out["foot_%s" % side] = join(toes, "talons")
    return out


def build():
    reset()
    mat = material("hide", 0.7)
    thin = material("plume", 0.55)
    thin.use_backface_culling = False
    glow = material("eyes", 0.3, emit=(1.0, 0.85, 0.1))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.015, smooth=4, tris=7000)
    paint(body, clay)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.007, smooth=4, tris=3500)
    paint(head, hclay, shade=head_shade, sharp=0.015, grain=0.03)
    face_ob, jaw_ob = face(mat, glow)
    hair_ob = hair(thin)
    down_ob, tail_ob = plumage(thin, body)
    talons = feet(mat)
    wings = [feather_wing(s, (0.20, 0.02, 1.42), (0.82, -0.12, 2.00), (1.42, 0.02, 2.30), (2.10, -0.05, 2.44), PLUME, PLUME_END, COVER, thin, hang=0.85) for s in (-1, 1)]
    bake_occlusion([body, head, face_ob, jaw_ob, hair_ob, down_ob, tail_ob] + wings, reach=0.3, strength=0.45)

    rig = skeleton(BONES)
    weigh_by_blobs(body, clay, sharp=0.045)
    weigh_by_blobs(down_ob, clay, sharp=0.045)
    for ob, bone in ((head, "head"), (face_ob, "head"), (jaw_ob, "jaw"), (hair_ob, "head"), (tail_ob, "tail")):
        weigh_one(ob, bone)
    for ob, side, s in zip(wings, ("l", "r"), (-1, 1)):
        weigh_span(ob, side, s, 0.82)
    for ob in (head, face_ob, jaw_ob, hair_ob):  # the face a little larger than life, to be read from below
        for v in ob.data.vertices:
            v.co = V((0, 0.24, 1.70)) + (v.co - V((0, 0.24, 1.70))) * 1.18
    pieces = [body, down_ob, head, face_ob, jaw_ob, hair_ob, tail_ob] + wings
    for name, ob in talons.items():
        weigh_one(ob, name)
        pieces.append(ob)
    near = join(pieces, "near")
    bind(near, rig)
    far = near.copy()
    far.data = near.data.copy()
    far.name = "far"
    bpy.context.scene.collection.objects.link(far)
    far.modifiers.clear()
    d = far.modifiers.new("decimate", "DECIMATE")
    d.ratio = 0.18
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_harpy.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
