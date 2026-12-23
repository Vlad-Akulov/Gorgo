"""Lycaon the werewolf: the king Zeus cursed. Upright and hunched, russet-black, long arms ending in hooked claws, a
wolf's head with yellow eyes, and what is left of his gold and crimson.
    python tools/assets/blender/werewolf.py      # writes assets/models/monster_werewolf.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402
import wolf  # noqa: E402

PELT, PELT_DARK, CHEST = (0.56, 0.23, 0.09), (0.24, 0.085, 0.04), (0.82, 0.54, 0.28)
GOLD, CLOTH, CLOTH_DARK, CLAW = (0.95, 0.70, 0.14), (0.55, 0.04, 0.05), (0.26, 0.02, 0.03), (0.92, 0.86, 0.68)
FRAME, CENTER = 1.6, 1.3
HEAD_AT, HEAD_FROM_CAM = (0, 0.75, 2.12), (1.4, 2.4, 0.2)

W_AT, H_AT, HEAD_SCALE = V((0, 0.92, 1.03)), V((0, 0.55, 2.16)), 1.3  # the wolf's head, carried up onto these shoulders

BONES = [("root", (0, 0, 0), None), ("hips", (0, -0.12, 1.15), "root"), ("spine", (0, -0.05, 1.40), "hips"),
         ("chest", (0, 0.08, 1.75), "spine"), ("neck", (0, 0.30, 2.02), "chest"), ("head", (0, 0.42, 2.13), "neck"),
         ("jaw", (0, 0.55, 2.00), "head"), ("tail1", (0, -0.35, 1.12), "hips"), ("tail2", (0, -0.72, 0.88), "tail1")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("arm_%s" % side, (s * 0.52, 0.10, 1.88), "chest"), ("fore_%s" % side, (s * 0.80, 0.06, 1.34), "arm_%s" % side),
              ("hand_%s" % side, (s * 0.86, 0.36, 0.80), "fore_%s" % side),
              ("leg_%s_up" % side, (s * 0.24, -0.12, 1.14), "hips"), ("leg_%s_lo" % side, (s * 0.34, 0.20, 0.72), "leg_%s_up" % side),
              ("leg_%s_paw" % side, (s * 0.34, -0.20, 0.36), "leg_%s_lo" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=PELT, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, -0.12, 1.16), (0, -0.04, 1.40), 0.24, 0.19, "hips", PELT_DARK, (1.1, 0.85, 1))
    add((0, -0.04, 1.40), (0, 0.04, 1.66), 0.19, 0.32, "spine", PELT, (1.15, 0.8, 1))
    add((0, 0.06, 1.74), (0, 0.12, 1.88), 0.38, 0.34, "chest", PELT, (1.35, 0.85, 1))   # a great wedge of chest
    add((0, -0.02, 1.95), (0, 0.16, 1.98), 0.30, 0.24, "chest", PELT_DARK, (1.3, 1, 1))  # the hunch
    add((0, 0.18, 1.96), (0, 0.46, 2.13), 0.23, 0.15, "neck", PELT)
    add((0, -0.30, 1.14), (0, -0.72, 0.88), 0.09, 0.13, "tail1", PELT_DARK)
    add((0, -0.72, 0.88), (0, -1.05, 0.76), 0.13, 0.04, "tail2", PELT_DARK)
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.40, 0.08, 1.90), (s * 0.55, 0.10, 1.86), 0.23, 0.22, "arm_%s" % side)
        add((s * 0.55, 0.10, 1.84), (s * 0.80, 0.06, 1.36), 0.17, 0.11, "arm_%s" % side)
        add((s * 0.80, 0.06, 1.34), (s * 0.86, 0.34, 0.84), 0.13, 0.085, "fore_%s" % side, PELT_DARK)
        hand = "hand_%s" % side
        add((s * 0.86, 0.36, 0.80), (s * 0.87, 0.42, 0.68), 0.095, 0.095, hand, PELT_DARK, (0.8, 1.1, 1))
        for k in range(4):
            y = 0.33 + k * 0.070
            add((s * 0.87, y, 0.66), (s * 0.89, y + 0.015, 0.50), 0.038, 0.028, hand, PELT_DARK)
        add((s * 0.80, 0.42, 0.76), (s * 0.72, 0.50, 0.64), 0.042, 0.028, hand, PELT_DARK)
        up, lo, paw = "leg_%s_up" % side, "leg_%s_lo" % side, "leg_%s_paw" % side
        add((s * 0.22, -0.12, 1.16), (s * 0.34, 0.20, 0.74), 0.21, 0.12, up)
        add((s * 0.34, 0.20, 0.72), (s * 0.34, -0.20, 0.38), 0.11, 0.070, lo)
        add((s * 0.34, -0.20, 0.36), (s * 0.34, -0.02, 0.09), 0.068, 0.070, paw, PELT_DARK)
        add((s * 0.34, -0.02, 0.085), (s * 0.34, 0.20, 0.075), 0.095, 0.080, paw, PELT_DARK, (1.2, 1, 0.8))
        for k in range(3):
            x = s * 0.34 + (k - 1) * 0.075
            add((x, 0.22, 0.065), (x, 0.31, 0.05), 0.045, 0.036, paw, PELT_DARK)
    return c


def shade(p, n, c):
    front = max(0.0, min(1.0, (n.y - 0.3) * 1.8)) * max(0.0, 1.0 - abs(p.x) / 0.45)
    if 1.05 < p.z < 2.0:
        c = mix(c, CHEST, front * (0.75 if int(p.z * 9) % 3 else 0.55))  # the slabs of chest and belly
    return mix(c, PELT_DARK, max(0.0, min(1.0, (-n.y - 0.3) * 1.5)) * 0.7)


def claws(mat):
    out = {}
    for s, side in ((-1, "l"), (1, "r")):
        parts = []
        for k in range(4):
            y = 0.345 + k * 0.070
            parts.append(tube("claw", [(s * 0.89, y, 0.52), (s * 0.90, y + 0.025, 0.40), (s * 0.87, y + 0.085, 0.32)],
                              [0.032, 0.020, 0.001], CLAW, mat, sides=7, rings=8))
        parts.append(tube("claw", [(s * 0.72, 0.50, 0.65), (s * 0.69, 0.56, 0.55), (s * 0.71, 0.64, 0.50)], [0.028, 0.018, 0.001], CLAW, mat, sides=7))
        out["hand_%s" % side] = join(parts, "claws")
        toes = []
        for k in range(3):
            x = s * 0.34 + (k - 1) * 0.075
            toes.append(tube("toeclaw", [(x, 0.30, 0.065), (x, 0.37, 0.055), (x, 0.40, 0.005)], [0.022, 0.014, 0.001], CLAW, mat, sides=5))
        out["leg_%s_paw" % side] = join(toes, "toes")
    return out


def regalia(mat):
    """What is left of the king: arm rings, a broken circlet, a torn crimson kilt on a gold belt."""
    rnd = random.Random(5)

    def ring(centre, axis, r, thick, gap=0.0):
        axis = V(axis).normalized()
        x = axis.orthogonal().normalized()
        y = axis.cross(x)
        n = 20
        pts = [V(centre) + (x * math.cos(a) + y * math.sin(a)) * r for a in (gap + (2 * math.pi - gap) * i / n for i in range(n + 1))]
        return tube("ring", pts, [thick, thick], GOLD, mat, sides=8, rings=n * 2)

    arms = {"arm_l": ring((-0.69, 0.08, 1.57), (-0.25, -0.04, -0.48), 0.138, 0.026), "arm_r": ring((0.69, 0.08, 1.57), (0.25, -0.04, -0.48), 0.138, 0.026),
            "fore_l": ring((-0.845, 0.27, 0.96), (-0.06, 0.30, -0.50), 0.094, 0.024), "fore_r": ring((0.845, 0.27, 0.96), (0.06, 0.30, -0.50), 0.094, 0.024)}
    hips = [ring((0, -0.08, 1.22), (0, -0.2, 1), 0.222, 0.036)]
    for i in range(17):  # the torn kilt
        a = 2 * math.pi * i / 17
        d = V((math.cos(a), math.sin(a), 0))
        root = V((0, -0.08, 1.20)) + d * 0.25
        end = root + d * rnd.uniform(0.05, 0.14) + V((0, 0, -rnd.uniform(0.28, 0.55)))
        hips.append(tube("rag", [root, root.lerp(end, 0.55) + d * 0.05, end], [0.075, 0.070, 0.006], CLOTH if i % 3 else CLOTH_DARK,
                         mat, sides=6, flat=0.14))
    return arms, join(hips, "kilt")


def circlet(mat):
    pts = [(math.cos(a) * 0.19, 0.84 + math.sin(a) * 0.14, 1.185) for a in (0.15 + (2 * math.pi - 0.9) * i / 18 for i in range(19))]
    parts = [tube("circlet", pts, [0.016, 0.016], GOLD, mat, sides=6, rings=36)]
    for x, h in ((-0.07, 0.09), (0.0, 0.13), (0.07, 0.07)):
        y = 0.84 + 0.14 * math.sqrt(max(0.0, 1 - (x / 0.19) ** 2))
        parts.append(tube("point", [(x, y, 1.19), (x * 1.1, y + 0.01, 1.19 + h)], [0.020, 0.001], GOLD, mat, sides=5))
    return join(parts, "circlet")


def build():
    reset()
    mat = material("hide", 0.82)
    hair = material("hair", 0.75)
    glow = material("eyes", 0.3, emit=(1.0, 0.70, 0.05))
    metal = material("gold", 0.35)
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.020, smooth=5, tris=14000)
    paint(body, clay, shade=shade)
    wolf.ASH, wolf.ASH_DARK, wolf.PALE = PELT, PELT_DARK, CHEST
    hclay = wolf.head_clay()
    head = skin("headskin", hclay, mat, voxel=0.008, smooth=4, tris=3500)
    paint(head, hclay, shade=wolf.head_shade, sharp=0.015)
    face_ob, jaw_ob = wolf.face(mat, glow, iris=(1.0, 0.72, 0.05))
    ruff = flow_hair("ruff", head, hair, 220, lambda p: (p.x * 0.8, -1.0, -0.5), 0.13, 0.024, PELT, PELT_DARK,
                     keep=lambda p, n: p.y < 0.98 and (p.z < 1.10 or abs(p.x) > 0.11 or p.y < 0.86), lift=0.30, jitter=0.2, sides=3, flat=0.25)
    crown = circlet(metal)
    fur = flow_hair("fur", body, hair, 800, lambda p: (p.x * 0.3, -0.35, -1.0), 0.095, 0.023,
                    lambda p: mix(PELT, PELT_DARK, max(0.0, min(1.0, (abs(p.x) - 0.55) * 4))), PELT_DARK,
                    keep=lambda p, n: not (n.y > 0.55 and abs(p.x) < 0.35 and 1.0 < p.z < 1.95) and p.z > 0.45 and abs(p.x) < 0.83,
                    lift=0.18, jitter=0.18, sides=3, flat=0.25)
    mane = flow_hair("mane", body, hair, 320, lambda p: (p.x * 0.6, -0.7, -1.0), lambda p: 0.20 + max(0.0, p.z - 1.8) * 0.3, 0.034, PELT_DARK, PELT,
                     keep=lambda p, n: p.z > 1.72 and abs(p.x) < 0.62 and (n.y < 0.2 or n.z > 0.5), lift=0.45, jitter=0.15, sides=3, flat=0.25)
    arms, kilt = regalia(metal)
    for ob in (head, face_ob, jaw_ob, ruff, crown):
        for v in ob.data.vertices:
            v.co = H_AT + (v.co - W_AT) * HEAD_SCALE
    nails = claws(mat)
    bake_occlusion([body, head, face_ob, jaw_ob, fur, mane, ruff, kilt], reach=0.3, strength=0.45)

    rig = skeleton(BONES)
    for ob in (body, fur, mane):
        weigh_by_blobs(ob, clay, sharp=0.05)
    for ob, bone in ((head, "head"), (face_ob, "head"), (ruff, "head"), (crown, "head"), (jaw_ob, "jaw"), (kilt, "hips")):
        weigh_one(ob, bone)
    pieces = [body, fur, mane, head, face_ob, ruff, crown, jaw_ob, kilt]
    for name, ob in list(arms.items()) + list(nails.items()):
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
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_werewolf.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
