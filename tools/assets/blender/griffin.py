"""The griffin: an eagle's white head and hooked gold beak, great dark wings, a lion's hindquarters.
    python tools/assets/blender/griffin.py     # writes assets/models/monster_griffin.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

PELT, PELT_DARK, BELLY = (0.66, 0.42, 0.16), (0.36, 0.21, 0.08), (0.86, 0.68, 0.40)
PLUME, PLUME_END, COVER = (0.34, 0.18, 0.08), (0.07, 0.045, 0.04), (0.50, 0.29, 0.11)
WHITE, WHITE_SHADE = (0.95, 0.93, 0.87), (0.62, 0.56, 0.48)
GOLD, GOLD_DARK, TALON, MAW = (0.93, 0.66, 0.10), (0.56, 0.34, 0.05), (0.07, 0.05, 0.04), (0.30, 0.03, 0.03)
FRAME, CENTER = 1.45, 1.35
HEAD_AT, HEAD_FROM_CAM = (0, 1.20, 1.96), (1.3, 2.9, 0.15)

BONES = [("root", (0, 0, 0), None), ("body", (0, -0.20, 1.10), "root"), ("chest", (0, 0.30, 1.20), "body"),
         ("neck", (0, 0.66, 1.45), "chest"), ("head", (0, 0.95, 1.90), "neck"), ("jaw", (0, 1.14, 1.87), "head"),
         ("tail1", (0, -0.86, 1.14), "body"), ("tail2", (0, -1.35, 1.00), "tail1"), ("tail3", (0, -1.78, 1.04), "tail2")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("wing_%s1" % side, (s * 0.28, 0.22, 1.52), "chest"), ("wing_%s2" % side, (s * 1.20, -0.02, 2.28), "wing_%s1" % side),
              ("arm_%s_up" % side, (s * 0.30, 0.48, 1.05), "chest"), ("arm_%s_lo" % side, (s * 0.36, 0.56, 0.60), "arm_%s_up" % side),
              ("leg_%s_up" % side, (s * 0.26, -0.62, 1.04), "body"), ("leg_%s_lo" % side, (s * 0.30, -0.42, 0.66), "leg_%s_up" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=PELT, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, 0.18, 1.14), (0, 0.55, 1.22), 0.38, 0.42, "chest", COVER, (0.86, 1, 1.05))     # a deep keeled breast
    add((0, 0.12, 1.14), (0, -0.46, 1.12), 0.34, 0.24, "body", PELT, (0.85, 1, 1))
    add((0, -0.55, 1.13), (0, -0.78, 1.12), 0.29, 0.21, "body")
    add((0, 0.60, 1.34), (0, 0.90, 1.84), 0.28, 0.17, "neck", WHITE)
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.20, 0.34, 1.42), (s * 0.30, 0.52, 1.10), 0.14, 0.20, "chest", COVER)
        up, lo = "arm_%s_up" % side, "arm_%s_lo" % side                                       # an eagle's forelegs
        add((s * 0.30, 0.50, 1.04), (s * 0.36, 0.55, 0.62), 0.20, 0.11, up, COVER)
        add((s * 0.36, 0.55, 0.62), (s * 0.37, 0.68, 0.18), 0.085, 0.072, lo, GOLD)
        up, lo = "leg_%s_up" % side, "leg_%s_lo" % side                                       # a lion's hind legs
        add((s * 0.23, -0.62, 1.12), (s * 0.30, -0.46, 0.78), 0.29, 0.18, up, PELT, (0.68, 1, 1))
        add((s * 0.30, -0.46, 0.70), (s * 0.31, -0.84, 0.42), 0.135, 0.080, lo)
        add((s * 0.31, -0.86, 0.42), (s * 0.31, -0.72, 0.13), 0.084, 0.076, lo)
        add((s * 0.31, -0.70, 0.09), (s * 0.31, -0.60, 0.09), 0.115, 0.108, lo, PELT, (1.15, 1, 0.76))
        for k in range(4):
            x = s * 0.31 + (k - 1.5) * 0.06
            add((x, -0.55, 0.07), (x, -0.50, 0.055), 0.045, 0.040, lo, BELLY)
    path = [(0, -0.80, 1.14), (0, -1.35, 1.00), (0, -1.78, 1.04), (0, -2.05, 1.30)]
    for i in range(3):
        add(path[i], path[i + 1], 0.085 - i * 0.014, 0.072 - i * 0.014, "tail%d" % (i + 1))
    return c


def shade(p, n, c):
    if p.z < 1.5 and p.y < 0.2:
        c = mix(c, BELLY, max(0.0, min(1.0, (-n.z - 0.15) * 1.6)) * 0.8)
        c = mix(c, PELT_DARK, max(0.0, min(1.0, (n.z - 0.45) * 1.8)) * (0.7 if p.z > 1.2 else 0.0))
    if p.z < 0.50 and p.y > 0.3:
        c = mix(c, GOLD_DARK, 0.5 if int(p.z * 22) % 2 else 0.0)  # scaled shanks
    return c


def head_clay():
    c = []

    def add(a, b, ra, rb, color=WHITE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 0.94, 1.94), (0, 1.10, 1.99), 0.21, 0.19, WHITE, (1.0, 1, 0.98))
    add((0, 1.10, 1.96), (0, 1.24, 1.93), 0.15, 0.10)
    for s in (-1, 1):
        add((s * 0.15, 1.05, 2.09), (s * 0.05, 1.25, 2.035), 0.062, 0.050)  # the hunter's brow
    return c


def head_shade(p, n, c):
    for s in (-1, 1):
        d = (p - V((s * 0.145, 1.17, 1.985))).length
        c = mix(c, (0.22, 0.12, 0.06), max(0.0, min(1.0, (0.10 - d) * 28)))
    return c


def face(mat, glow):
    parts, jaw_parts = [], []
    for s in (-1, 1):
        parts.append(ball("eye", (s * 0.135, 1.178, 1.985), 0.052, (1.0, 0.50, 0.02), glow, (0.85, 1.0, 0.82), 3))
        parts.append(ball("pupil", (s * 0.176, 1.195, 1.985), 0.022, (0.01, 0.0, 0.0), mat, (0.6, 1, 1.1), 2))
        parts.append(tube("lid", [(s * 0.14, 1.09, 2.075), (s * 0.185, 1.18, 2.035), (s * 0.10, 1.275, 1.995)], [0.010, 0.032, 0.008],
                          (0.20, 0.11, 0.05), mat, sides=7))
        parts.append(ball("nostril", (s * 0.058, 1.36, 1.965), 0.017, (0.20, 0.10, 0.02), mat, (0.6, 1.4, 0.6), 2))
    # the beak: a deep hooked upper mandible and a short lower one, open to shriek
    parts.append(tube("beak", [(0, 1.21, 1.945), (0, 1.40, 1.955), (0, 1.54, 1.905), (0, 1.585, 1.80), (0, 1.555, 1.715)],
                      [0.125, 0.095, 0.070, 0.042, 0.002], GOLD, mat, sides=12, rings=20, tip_color=(0.20, 0.14, 0.06)))
    jaw_parts.append(tube("lower", [(0, 1.15, 1.85), (0, 1.31, 1.80), (0, 1.43, 1.775), (0, 1.47, 1.80)], [0.090, 0.055, 0.028, 0.002],
                          GOLD_DARK, mat, sides=10, flat=0.55, rings=12))
    jaw_parts.append(tube("tongue", [(0, 1.18, 1.87), (0, 1.32, 1.835), (0, 1.43, 1.83)], [0.032, 0.026, 0.004], (0.70, 0.10, 0.12), mat, sides=7, flat=0.35))
    parts.append(ball("gape", (0, 1.19, 1.885), 0.07, MAW, mat, (1.15, 1.1, 0.6)))
    hinge = V((0, 1.14, 1.87))
    drop = Matrix.Translation(hinge) @ Matrix.Rotation(-0.30, 4, "X") @ Matrix.Translation(-hinge)
    for o in jaw_parts:
        o.data.transform(drop)
    return join(parts, "face"), join(jaw_parts, "jawparts")


def plumage(mat, body, headskin):
    ruff = coat("ruff", body, mat, 470, lambda p: (p.x * 0.5, -1.0, -0.75), lambda p: 0.17 + max(0.0, 1.75 - p.z) * 0.10, 0.047,
                lambda p: mix(COVER, WHITE, max(0.0, min(1.0, (p.z - 1.38) * 5))), WHITE_SHADE,
                keep=lambda p, n: p.y > 0.28 and p.z > 0.98, lift=0.09, jitter=0.10, rings=6, profile=FUR, shade_root=0.80)
    # small feathers over the whole back of the head, laid flat from the beak toward the neck
    crest = coat("crest", headskin, mat, 260, lambda p: (p.x * 0.25, -1.0, -0.15), lambda p: 0.11 + max(0.0, 1.14 - p.y) * 0.40, 0.027,
                 WHITE, WHITE_SHADE, keep=lambda p, n: p.y < 0.98, lift=0.04, jitter=0.07,
                 fall=0.05, rings=5, profile=VANE, shade_root=0.94, seed=3)
    head = [crest]
    for s in (-1, 1):  # the ear tufts: three rounded feathers each, swept back
        for k, (spread, rise, ln) in enumerate(((0.16, 0.46, 0.34), (0.30, 0.30, 0.29), (0.10, 0.20, 0.26))):
            head.append(soft_feather((s * (0.11 + 0.02 * k), 0.99 - 0.02 * k, 2.09 - 0.02 * k), (s * spread, -0.85, rise), ln, 0.052,
                                     mix(WHITE, COVER, 0.25 * k), PLUME, mat, (s * 0.4, 0.55, 0.75), droop=0.14, rings=7))
    tuft = []
    for row, (count, rad, ln) in enumerate(((12, 0.030, 0.34), (7, 0.012, 0.42))):
        for i in range(count):
            a = 2 * math.pi * (i + 0.5 * row) / count
            out = V((math.cos(a), 0, math.sin(a)))
            tuft.append(soft_feather(V((0, -2.02, 1.27)) + out * rad, (out.x * 0.35, -0.75, 0.55 + out.z * 0.35), ln, 0.050,
                                     PELT_DARK, PLUME_END, mat, out, droop=-0.04))
    return ruff, join(head, "crest"), join(tuft, "tuft")


def feet(mat):
    out = {}
    for s, side in ((-1, "l"), (1, "r")):
        toes = []
        base = V((s * 0.37, 0.69, 0.17))
        for dx, dy, ln in ((-0.62, 0.8, 0.27), (0.0, 1.0, 0.31), (0.62, 0.8, 0.27), (0.0, -1.0, 0.20)):
            d = V((dx, dy, 0)).normalized()
            k = base + d * ln * 0.55 + V((0, 0, -0.02))
            e = base + d * ln + V((0, 0, -0.09))
            toes.append(tube("toe", [base, k, e], [0.058, 0.044, 0.034], GOLD, mat, sides=8, rings=8))
            toes.append(tube("talon", [e, e + d * 0.10 + V((0, 0, -0.015)), e + d * 0.14 + V((0, 0, -0.10)), e + d * 0.09 + V((0, 0, -0.15))],
                             [0.036, 0.026, 0.014, 0.001], TALON, mat, sides=7, rings=10))
        out["arm_%s_lo" % side] = join(toes, "talons")
        claws = [tube("claw", [(s * 0.31 + (k - 1.5) * 0.06, -0.50, 0.075), (s * 0.31 + (k - 1.5) * 0.06, -0.45, 0.05),
                               (s * 0.31 + (k - 1.5) * 0.06, -0.43, 0.012)], [0.020, 0.013, 0.001], TALON, mat, sides=6) for k in range(4)]
        out["leg_%s_lo" % side] = join(claws, "claws")
    return out


def build():
    reset()
    mat = material("hide", 0.7)
    thin = material("plume", 0.55)
    thin.use_backface_culling = False
    glow = material("eyes", 0.3, emit=(1.0, 0.45, 0.02))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.022, smooth=5, tris=13000)
    paint(body, clay, shade=shade)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.010, smooth=4, tris=3500)
    paint(head, hclay, shade=head_shade, sharp=0.015, grain=0.03)
    face_ob, jaw_ob = face(mat, glow)
    ruff_ob, crest_ob, tuft_ob = plumage(thin, body, head)
    talons = feet(mat)
    wings = [feather_wing(s, (0.28, 0.22, 1.52), (1.20, -0.02, 2.28), (2.00, 0.14, 2.62), (2.95, 0.04, 2.80), PLUME, PLUME_END, COVER, thin,
                          ragged=0.05, scale=1.35, bone_r=0.085, hang=0.75, soft=True) for s in (-1, 1)]
    bake_occlusion([body, head, face_ob, jaw_ob, ruff_ob, crest_ob, tuft_ob] + wings, reach=0.35, strength=0.45, coats=(ruff_ob, crest_ob, tuft_ob))

    rig = skeleton(BONES)
    weigh_by_blobs(body, clay, sharp=0.055)
    weigh_by_blobs(ruff_ob, clay, sharp=0.055)
    for ob, bone in ((head, "head"), (face_ob, "head"), (jaw_ob, "jaw"), (crest_ob, "head"), (tuft_ob, "tail3")):
        weigh_one(ob, bone)
    for ob, side, s in zip(wings, ("l", "r"), (-1, 1)):
        weigh_span(ob, side, s, 1.20)
    for ob in (head, face_ob, jaw_ob, crest_ob):
        for v in ob.data.vertices:
            v.co = V((0, 0.92, 1.90)) + (v.co - V((0, 0.92, 1.90))) * 1.12
    pieces = [body, ruff_ob, head, face_ob, jaw_ob, crest_ob, tuft_ob] + wings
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
    d.ratio = 0.17
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_griffin.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
