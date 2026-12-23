"""The dire wolf: gaunt, ash-grey with a black saddle, pale blue eyes, hackles up and jaws open, head carried low.
    python tools/assets/blender/wolf.py      # writes assets/models/monster_wolf.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

ASH, ASH_DARK, PALE = (0.66, 0.69, 0.75), (0.24, 0.27, 0.36), (0.95, 0.95, 0.93)
NOSE, GUM, TONGUE, TOOTH, CLAW = (0.03, 0.025, 0.03), (0.34, 0.03, 0.05), (0.66, 0.10, 0.16), (0.97, 0.94, 0.82), (0.05, 0.04, 0.04)
FRAME, CENTER = 1.05, 0.75
HEAD_AT, HEAD_FROM_CAM = (0, 1.05, 0.95), (1.1, 1.9, 0.2)

BONES = [("root", (0, 0, 0), None), ("body", (0, -0.15, 0.85), "root"), ("chest", (0, 0.28, 0.95), "body"),
         ("neck", (0, 0.55, 1.05), "chest"), ("head", (0, 0.82, 1.02), "neck"), ("jaw", (0, 0.92, 0.90), "head"),
         ("tail1", (0, -0.68, 0.90), "body"), ("tail2", (0, -1.02, 0.72), "tail1"), ("tail3", (0, -1.30, 0.56), "tail2")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("fl_%s_up" % side, (s * 0.20, 0.38, 0.82), "chest"), ("fl_%s_lo" % side, (s * 0.23, 0.34, 0.44), "fl_%s_up" % side),
              ("fl_%s_paw" % side, (s * 0.23, 0.42, 0.11), "fl_%s_lo" % side),
              ("hl_%s_up" % side, (s * 0.18, -0.55, 0.84), "body"), ("hl_%s_lo" % side, (s * 0.23, -0.40, 0.48), "hl_%s_up" % side),
              ("hl_%s_paw" % side, (s * 0.23, -0.68, 0.24), "hl_%s_lo" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=ASH, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, 0.18, 0.90), (0, 0.40, 0.95), 0.30, 0.31, "chest", ASH, (0.82, 1, 1.12))   # deep chest
    add((0, 0.12, 0.94), (0, -0.42, 0.92), 0.22, 0.14, "body", ASH, (0.85, 1, 1))      # starved waist
    add((0, -0.50, 0.90), (0, -0.66, 0.88), 0.19, 0.14, "body")
    add((0, 0.50, 1.02), (0, 0.82, 1.02), 0.23, 0.15, "neck")
    path = [(0, -0.68, 0.90), (0, -1.02, 0.72), (0, -1.30, 0.56), (0, -1.55, 0.55)]
    for i in range(3):
        add(path[i], path[i + 1], 0.075 + (0.015 if i == 1 else 0.0), 0.085 - i * 0.025, "tail%d" % (i + 1), ASH_DARK)
    for s, side in ((-1, "l"), (1, "r")):
        up, lo, paw = "fl_%s_up" % side, "fl_%s_lo" % side, "fl_%s_paw" % side
        add((s * 0.19, 0.36, 0.92), (s * 0.23, 0.33, 0.46), 0.15, 0.072, up)
        add((s * 0.23, 0.33, 0.46), (s * 0.23, 0.42, 0.12), 0.064, 0.048, lo, PALE)
        add((s * 0.23, 0.44, 0.075), (s * 0.23, 0.55, 0.065), 0.075, 0.068, paw, PALE, (1.15, 1, 0.8))
        for k in range(4):
            x = s * 0.23 + (k - 1.5) * 0.042
            add((x, 0.57, 0.05), (x, 0.61, 0.04), 0.030, 0.027, paw, PALE)
        up, lo, paw = "hl_%s_up" % side, "hl_%s_lo" % side, "hl_%s_paw" % side
        add((s * 0.17, -0.55, 0.90), (s * 0.23, -0.40, 0.52), 0.18, 0.090, up, ASH, (0.65, 1, 1))
        add((s * 0.23, -0.40, 0.50), (s * 0.23, -0.68, 0.26), 0.075, 0.045, lo)
        add((s * 0.23, -0.68, 0.25), (s * 0.23, -0.60, 0.08), 0.046, 0.044, paw, PALE)
        add((s * 0.23, -0.58, 0.065), (s * 0.23, -0.48, 0.060), 0.066, 0.062, paw, PALE, (1.15, 1, 0.8))
    return c


def shade(p, n, c):
    saddle = max(0.0, min(1.0, (n.z - 0.1) * 1.6)) * max(0.0, min(1.0, (p.z - 0.6) * 3))
    c = mix(c, ASH_DARK, saddle)
    return mix(c, PALE, max(0.0, min(1.0, (-n.z - 0.2) * 1.8)) * 0.8)


def head_clay():
    c = []

    def add(a, b, ra, rb, color=ASH, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 0.80, 1.05), (0, 1.00, 1.04), 0.185, 0.155, ASH, (1.05, 1, 0.95))
    add((0, 1.00, 1.00), (0, 1.36, 0.95), 0.100, 0.062, ASH, (1.0, 1, 0.85))
    for s in (-1, 1):
        add((s * 0.125, 0.97, 1.13), (s * 0.030, 1.14, 1.065), 0.050, 0.032, ASH_DARK)   # a hard scowl
        add((s * 0.12, 0.88, 0.98), (s * 0.085, 1.02, 0.93), 0.09, 0.05, PALE)           # cheek ruff
    return c


def head_shade(p, n, c):
    if n.z > 0.25 and abs(p.x) < 0.075 and p.y > 0.9:
        c = mix(c, ASH_DARK, 0.8)
    if p.z < 0.965 and p.y > 0.95:
        c = mix(c, PALE, 0.7)
    for s in (-1, 1):
        d = (p - V((s * 0.115, 1.065, 1.075))).length
        c = mix(c, ASH_DARK, max(0.0, min(1.0, (0.085 - d) * 30)))
    return c


def face(mat, glow, iris=(0.40, 0.80, 1.0)):
    parts, jaw = [], []
    for s in (-1, 1):
        parts.append(ball("eye", (s * 0.112, 1.082, 1.070), 0.040, iris, glow, (0.85, 1.1, 0.6), 3))
        parts.append(ball("pupil", (s * 0.140, 1.098, 1.070), 0.012, (0.0, 0.0, 0.02), mat, (0.5, 0.8, 1.5), 1))
        parts.append(tube("ear", [(s * 0.11, 0.86, 1.16), (s * 0.18, 0.77, 1.32), (s * 0.20, 0.66, 1.44)], [0.090, 0.060, 0.002],
                          ASH_DARK, mat, sides=8, flat=0.35))
        parts.append(tube("fang", [(s * 0.050, 1.31, 0.93), (s * 0.058, 1.34, 0.87), (s * 0.050, 1.32, 0.81)], [0.022, 0.012, 0.001], TOOTH, mat, sides=6))
        jaw.append(tube("fang", [(s * 0.040, 1.27, 0.80), (s * 0.045, 1.29, 0.89)], [0.017, 0.001], TOOTH, mat, sides=6))
        for k in range(5):
            y = 1.26 - k * 0.055
            x = s * (0.056 + k * 0.007)
            parts.append(tube("tooth", [(x, y, 0.925), (x, y, 0.875)], [0.012, 0.001], TOOTH, mat, sides=4))
            jaw.append(tube("tooth", [(x * 0.9, y - 0.028, 0.815), (x * 0.9, y - 0.028, 0.862)], [0.011, 0.001], TOOTH, mat, sides=4))
        parts.append(tube("lip", [(s * 0.025, 1.36, 0.928), (s * 0.085, 1.20, 0.925), (s * 0.12, 1.00, 0.935)], [0.014, 0.020, 0.012], NOSE, mat, sides=6))
    parts.append(ball("nose", (0, 1.395, 0.975), 0.048, NOSE, mat, (1.15, 0.9, 0.85), 3))
    parts.append(ball("roof", (0, 1.12, 0.915), 0.075, GUM, mat, (1.0, 2.6, 0.28), 2))
    jaw.append(tube("chin", [(0, 0.90, 0.86), (0, 1.10, 0.80), (0, 1.29, 0.785)], [0.085, 0.060, 0.028], ASH, mat, sides=10, flat=0.45, rings=8))
    jaw.append(tube("gums", [(0, 0.95, 0.875), (0, 1.12, 0.825), (0, 1.27, 0.808)], [0.070, 0.048, 0.018], GUM, mat, sides=8, flat=0.28))
    jaw.append(tube("tongue", [(0, 0.98, 0.84), (0, 1.20, 0.835), (0, 1.33, 0.82), (0, 1.38, 0.75)], [0.030, 0.028, 0.020, 0.008], TONGUE, mat, sides=6, flat=0.35))
    hinge = V((0, 0.92, 0.90))
    drop = Matrix.Translation(hinge) @ Matrix.Rotation(-0.24, 4, "X") @ Matrix.Translation(-hinge)
    for o in jaw:
        o.data.transform(drop)
    return join(parts, "face"), join(jaw, "jawparts")


def claws(mat, x, y):
    parts = []
    for k in range(4):
        cx = x + (k - 1.5) * 0.042
        parts.append(tube("claw", [(cx, y, 0.050), (cx, y + 0.035, 0.035), (cx, y + 0.050, 0.004)], [0.012, 0.008, 0.001], CLAW, mat, sides=5))
    return join(parts, "claws")


STALK = {"neck": 0.6, "head": 1.0, "jaw": 1.0}  # how far each bone goes with the lowered head
STALK_BY = V((0, 0.04, -0.15))


def build():
    reset()
    mat = material("hide", 0.82)
    hair = material("hair", 0.75)
    glow = material("eyes", 0.3, emit=(0.35, 0.75, 1.0))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.015, smooth=5, tris=11000)
    paint(body, clay, shade=shade)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.008, smooth=4, tris=3500)
    paint(head, hclay, shade=head_shade, sharp=0.015)
    face_ob, jaw_ob = face(mat, glow)
    colour = lambda p: mix(ASH, ASH_DARK, max(0.0, min(1.0, (p.z - 0.98) * 6)))
    fur = flow_hair("fur", body, hair, 1000, lambda p: (p.x * 0.3, -1.0, -0.5), lambda p: 0.075 + max(0.0, p.y) * 0.04 + (0.06 if p.y < -0.75 else 0.0),
                    0.022, colour, PALE, keep=lambda p, n: p.z > 0.45, lift=0.18, jitter=0.16, sides=3, flat=0.25)
    hackles = flow_hair("hackles", body, hair, 260, lambda p: (p.x * 0.4, -1.0, -0.2), lambda p: 0.15 + max(0.0, p.y) * 0.10, 0.028, ASH_DARK, ASH,
                        keep=lambda p, n: n.z > 0.45 and p.y > -0.35 and p.y < 0.75 and p.z > 0.9, lift=0.55, jitter=0.15, sides=3, flat=0.25, droop=0.0)
    ruff = flow_hair("ruff", head, hair, 200, lambda p: (p.x * 0.8, -1.0, -0.5), 0.12, 0.022, lambda p: mix(ASH, PALE, max(0.0, min(1.0, (1.0 - p.z) * 7))), PALE,
                     keep=lambda p, n: p.y < 0.98 and (p.z < 1.10 or abs(p.x) > 0.11), lift=0.30, jitter=0.2, sides=3, flat=0.25)
    paws = {}
    for s, side in ((-1, "l"), (1, "r")):
        paws["fl_%s_paw" % side] = claws(mat, s * 0.23, 0.615)
        paws["hl_%s_paw" % side] = claws(mat, s * 0.23, -0.44)
    bake_occlusion([body, head, face_ob, jaw_ob, fur, hackles, ruff], reach=0.22, strength=0.45)

    rig = skeleton(BONES)
    for ob in (body, fur, hackles):
        weigh_by_blobs(ob, clay, sharp=0.04)
    for ob, bone in ((head, "head"), (face_ob, "head"), (ruff, "head"), (jaw_ob, "jaw")):
        weigh_one(ob, bone)
    pieces = [body, fur, hackles, head, face_ob, ruff, jaw_ob]
    for name, ob in paws.items():
        weigh_one(ob, name)
        pieces.append(ob)
    near = join(pieces, "near")
    names = {g.index: g.name for g in near.vertex_groups}
    for v in near.data.vertices:  # the head carried low, ahead of high shoulders
        v.co += STALK_BY * sum(g.weight * STALK.get(names[g.group], 0.0) for g in v.groups)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, share in STALK.items():
        b = rig.data.edit_bones[name]
        b.head, b.tail = b.head + STALK_BY * share, b.tail + STALK_BY * share
    bpy.ops.object.mode_set(mode="OBJECT")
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
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_wolf.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
