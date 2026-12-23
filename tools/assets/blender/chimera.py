"""The chimera: a lion with a goat's head rising from its back and a serpent for a tail.
    python tools/assets/blender/chimera.py            # writes assets/models/monster_chimera.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

TAWNY, CREAM, DUSK = (0.80, 0.56, 0.27), (0.93, 0.80, 0.56), (0.58, 0.36, 0.15)
NOSE, LIP, MAW = (0.30, 0.15, 0.12), (0.20, 0.10, 0.08), (0.45, 0.07, 0.07)
MANE, MANE_TIP, MANE_FACE = (0.40, 0.15, 0.05), (0.09, 0.035, 0.02), (0.74, 0.40, 0.11)
BONE_W, CLAW = (0.95, 0.91, 0.78), (0.16, 0.12, 0.09)
GOAT, GOAT_DARK, HORN = (0.74, 0.70, 0.62), (0.40, 0.36, 0.31), (0.40, 0.31, 0.20)
SCALE, SCALE_DARK, SCALE_BELLY = (0.25, 0.45, 0.17), (0.09, 0.19, 0.07), (0.82, 0.72, 0.30)

SNAKE = [(0, -0.78, 1.16), (0, -1.24, 1.02), (0.16, -1.66, 1.18), (0.12, -1.80, 1.66), (-0.08, -1.62, 2.10), (-0.14, -1.24, 2.20)]
SNAKE_HEAD = V((-0.14, -1.02, 2.17))

BONES = [("root", (0, 0, 0), None), ("hips", (0, -0.6, 1.1), "root"), ("spine", (0, -0.1, 1.1), "hips"),
         ("chest", (0, 0.45, 1.1), "spine"), ("neck", (0, 0.78, 1.28), "chest"), ("head", (0, 1.10, 1.58), "neck"),
         ("jaw", (0, 1.22, 1.50), "head"),
         ("goat1", (0, 0.02, 1.42), "chest"), ("goat2", (0, 0.04, 1.74), "goat1"), ("goat_head", (0, 0.12, 2.06), "goat2"),
         ("snake_head", tuple(SNAKE_HEAD), "tail5")]
for i in range(5):
    BONES.insert(-1, ("tail%d" % (i + 1), SNAKE[i], "hips" if i == 0 else "tail%d" % i))
for side, s in (("l", -1), ("r", 1)):
    BONES += [("fl_%s_up" % side, (s * 0.28, 0.52, 1.02), "chest"), ("fl_%s_lo" % side, (s * 0.31, 0.53, 0.60), "fl_%s_up" % side),
              ("fl_%s_paw" % side, (s * 0.31, 0.64, 0.17), "fl_%s_lo" % side),
              ("hl_%s_up" % side, (s * 0.24, -0.60, 1.06), "hips"), ("hl_%s_lo" % side, (s * 0.28, -0.40, 0.68), "hl_%s_up" % side),
              ("hl_%s_paw" % side, (s * 0.28, -0.84, 0.40), "hl_%s_lo" % side)]


GOAT_SIZE, GOAT_BASE = 1.16, V((0, -0.02, 1.34))
GOAT_BACK = V((0, -0.16, 0.04))  # it rises clear of the mane


def goat_grow(p):
    return GOAT_BASE + (V(p) - GOAT_BASE) * GOAT_SIZE + GOAT_BACK


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=TAWNY, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    # trunk: deep chest, tucked belly, round rump
    add((0, 0.12, 1.06), (0, 0.52, 1.08), 0.37, 0.43, "chest", TAWNY, (0.80, 1, 1.08))
    add((0, 0.62, 0.94), (0, 0.80, 1.00), 0.33, 0.28, "chest", TAWNY, (0.92, 1, 1.05))
    add((0, 0.18, 1.10), (0, -0.42, 1.12), 0.36, 0.29, "spine", TAWNY, (0.82, 1, 0.98))
    add((0, -0.52, 1.13), (0, -0.74, 1.12), 0.30, 0.24, "hips", TAWNY, (0.90, 1, 1.0))
    add((0, -0.6, 1.37), (0, 0.45, 1.45), 0.07, 0.10, "spine", DUSK)  # the ridge of the back
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.19, 0.42, 1.32), (s * 0.25, 0.60, 1.04), 0.17, 0.23, "chest")                     # shoulder blade
        add((s * 0.09, 0.82, 1.00), (s * 0.20, 0.70, 0.86), 0.13, 0.12, "chest")                     # breast muscle
        up, lo, paw = "fl_%s_up" % side, "fl_%s_lo" % side, "fl_%s_paw" % side
        add((s * 0.27, 0.56, 1.00), (s * 0.31, 0.50, 0.68), 0.245, 0.175, up)                          # upper arm
        add((s * 0.31, 0.46, 0.66), (s * 0.31, 0.50, 0.66), 0.10, 0.10, up)                           # elbow
        add((s * 0.31, 0.55, 0.62), (s * 0.31, 0.63, 0.30), 0.185, 0.12, lo)                          # forearm
        add((s * 0.31, 0.63, 0.30), (s * 0.31, 0.66, 0.14), 0.112, 0.112, lo)                         # wrist
        add((s * 0.31, 0.68, 0.10), (s * 0.31, 0.77, 0.10), 0.155, 0.142, paw, TAWNY, (1.18, 1, 0.76))
        for k in range(4):
            x = s * 0.31 + (k - 1.5) * 0.066
            add((x, 0.82, 0.075), (x, 0.875, 0.06), 0.05, 0.043, paw, CREAM)
        up, lo, paw = "hl_%s_up" % side, "hl_%s_lo" % side, "hl_%s_paw" % side
        add((s * 0.21, -0.62, 1.12), (s * 0.27, -0.46, 0.80), 0.29, 0.19, up, TAWNY, (0.68, 1, 1))   # thigh
        add((s * 0.27, -0.45, 0.72), (s * 0.28, -0.41, 0.70), 0.135, 0.125, lo)                        # stifle
        add((s * 0.28, -0.50, 0.70), (s * 0.28, -0.82, 0.43), 0.145, 0.082, lo)                         # gaskin
        add((s * 0.28, -0.86, 0.43), (s * 0.28, -0.84, 0.40), 0.078, 0.075, paw)                       # hock
        add((s * 0.28, -0.84, 0.40), (s * 0.28, -0.72, 0.13), 0.084, 0.078, paw)
        add((s * 0.28, -0.70, 0.09), (s * 0.28, -0.61, 0.09), 0.115, 0.108, paw, TAWNY, (1.15, 1, 0.76))
        for k in range(4):
            x = s * 0.28 + (k - 1.5) * 0.06
            add((x, -0.56, 0.07), (x, -0.51, 0.055), 0.045, 0.040, paw, CREAM)
    # neck and head
    add((0, 0.66, 1.18), (0, 1.02, 1.54), 0.32, 0.23, "neck")
    add((0, 1.14, 1.67), (0, 1.20, 1.66), 0.225, 0.22, "head", TAWNY, (1.05, 1, 0.95))
    for s in (-1, 1):
        add((s * 0.13, 1.22, 1.57), (s * 0.10, 1.32, 1.55), 0.125, 0.095, "head")                    # cheek
        add((s * 0.088, 1.47, 1.525), (s * 0.066, 1.545, 1.522), 0.108, 0.090, "head", CREAM)          # whisker pad
        add((s * 0.19, 1.32, 1.765), (s * 0.038, 1.438, 1.705), 0.062, 0.056, "head", mix(TAWNY, DUSK, 0.6))            # brow, scowling
    add((0, 1.28, 1.585), (0, 1.50, 1.565), 0.148, 0.108, "head", TAWNY, (1.1, 1, 0.82))             # muzzle
    add((0, 1.29, 1.705), (0, 1.52, 1.625), 0.068, 0.058, "head", DUSK)                               # nose bridge
    # the goat rising from the back
    add((0, -0.02, 1.34), (0, 0.04, 1.62), 0.22, 0.135, "goat1", GOAT)
    add((0, 0.04, 1.62), (0, 0.08, 1.98), 0.135, 0.095, "goat2", GOAT)
    add((0, 0.10, 2.11), (0, 0.19, 2.13), 0.125, 0.118, "goat_head", GOAT)
    add((0, 0.20, 2.11), (0, 0.45, 1.975), 0.105, 0.062, "goat_head", GOAT, (0.82, 1, 1))
    add((0, 0.44, 1.975), (0, 0.49, 1.95), 0.068, 0.055, "goat_head", CREAM)
    for s in (-1, 1):
        add((s * 0.07, 0.19, 2.20), (s * 0.055, 0.27, 2.16), 0.045, 0.035, "goat_head", GOAT_DARK)
    for bl in c:
        if bl.bone.startswith("goat"):
            bl.a, bl.b, bl.ra, bl.rb = goat_grow(bl.a), goat_grow(bl.b), bl.ra * GOAT_SIZE, bl.rb * GOAT_SIZE
    return c


def lion_shade(p, n, c):
    goat = p.z > 1.62 and -0.36 < p.y < 0.65
    if goat:
        return c
    under = max(0.0, min(1.0, (-n.z - 0.15) * 1.6))
    c = mix(c, CREAM, under * 0.8)
    top = max(0.0, min(1.0, (n.z - 0.45) * 1.8)) * (1.0 if p.z > 1.2 and p.y < 0.75 else 0.0)
    c = mix(c, DUSK, top * 0.7)
    if p.y > 1.42 and p.z < 1.50:
        c = mix(c, LIP, 0.75)  # the black lips
    return c


def mane_clay():
    """The mass of the mane: a great ruff behind the face, a crest over the crown, heavy on the shoulders."""
    c = []

    def add(a, b, ra, rb, color=MANE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "neck", squash))

    add((0, 1.04, 1.68), (0, 0.97, 1.62), 0.39, 0.43, mix(MANE_FACE, MANE, 0.5), (1.08, 0.78, 1.05))
    add((0, 0.88, 1.60), (0, 0.60, 1.40), 0.50, 0.42, MANE, (1.02, 1, 1.02))
    add((0, 0.98, 1.34), (0, 0.88, 1.04), 0.28, 0.18, mix(MANE, MANE_TIP, 0.4), (1.1, 0.9, 1))
    for s in (-1, 1):  # down over the shoulders
        add((s * 0.24, 0.80, 1.40), (s * 0.29, 0.52, 1.18), 0.23, 0.13, mix(MANE, MANE_TIP, 0.3))
    add((0, 0.64, 1.54), (0, 0.34, 1.42), 0.30, 0.17, mix(MANE, MANE_TIP, 0.6), (0.9, 1, 0.95))
    return c


def mane(mat):
    clay = mane_clay()
    mass = skin("manemass", clay, mat, voxel=0.03, smooth=5, tris=2600)
    # the face looks out of the front of it
    bm = bmesh.new()
    bm.from_mesh(mass.data)
    gone = [v for v in bm.verts if v.co.y > 1.08 and abs(v.co.x) < 0.25 and 1.36 < v.co.z < 1.89]
    bmesh.ops.delete(bm, geom=gone, context="VERTS")
    bm.to_mesh(mass.data)
    bm.free()
    paint(mass, clay, grain=0.14)

    def flow(p):  # swept back from the face, like a beast running into the wind
        away = V((p.x, 0, p.z - 1.62))
        return away.normalized() * (0.5 + max(0.0, p.y - 0.85) * 2.5) + V((0, -1.3, -0.25))

    def colour(p):
        r = math.hypot(p.x, p.z - 1.64)
        if p.y > 1.0 and r < 0.40:
            return mix(MANE_FACE, MANE, max(0.0, min(1.0, (r - 0.28) * 7)))
        return mix(MANE, MANE_TIP, max(0.0, min(1.0, (1.45 - p.z) * 1.4 + (0.8 - p.y) * 1.2)))

    hair = flow_hair("manehair", mass, mat, 260, flow, lambda p: 0.37 + max(0.0, min(0.12, (1.1 - p.y) * 0.24)), 0.086, colour,
                     MANE_TIP, lift=0.10, jitter=0.04, sides=5, rings=7, droop=0.16, flat=0.34, wave=0.16)
    rim = []
    rnd = random.Random(11)
    # three rows of broad flames around the face, each row behind and between the last
    for row, (count, reach, shade) in enumerate(((18, 0.80, MANE_FACE), (18, 1.08, mix(MANE_FACE, MANE, 0.55)), (18, 1.30, MANE))):
        for i in range(count):
            a = 2 * math.pi * (i + 0.5 * row) / count + rnd.uniform(-0.025, 0.025)
            out = V((math.cos(a), 0, math.sin(a)))
            root = V((out.x * (0.245 + row * 0.05), 1.14 - row * 0.085, 1.64 + out.z * (0.262 + row * 0.055)))
            ln = reach * rnd.uniform(0.27, 0.31) * (1.18 if out.z > 0.55 else 0.72 if out.z < -0.6 else 1.0)
            back = V((0, -1, 0))
            rim.append(tube("rim", [root, root + out * ln * 0.48 + back * ln * 0.16, root + out * ln * 0.70 + back * ln * 0.55,
                                    root + out * ln * 0.90 + back * ln * 0.88],
                            [0.040, 0.064, 0.042, 0.002], shade, mat, sides=6, flat=0.32, rings=8, tip_color=MANE_TIP if row else MANE))
    return join([mass, hair] + rim, "mane")


def face(mat, glow, round_ears=False):
    parts, jaw_parts = [], []
    for s in (-1, 1):
        eye = ball("eyewhite", (0, 0, 0), 0.040, (1.0, 0.45, 0.02), glow, (1.15, 0.8, 0.46))
        eye.data.transform(Matrix.Translation((s * 0.100, 1.438, 1.662)) @ Matrix.Rotation(-s * 0.40, 4, "Y"))
        parts.append(eye)
        parts.append(ball("pupil", (s * 0.100, 1.471, 1.661), 0.011, (0.02, 0.0, 0.0), mat, (0.55, 0.6, 1.5), 2))
        parts.append(tube("lid", [(s * 0.165, 1.425, 1.716), (s * 0.103, 1.476, 1.690), (s * 0.045, 1.478, 1.652)],
                          [0.010, 0.022, 0.012], LIP, mat, sides=6))
        parts.append(tube("rim", [(s * 0.160, 1.42, 1.690), (s * 0.103, 1.468, 1.636), (s * 0.048, 1.472, 1.640)],
                          [0.007, 0.012, 0.010], LIP, mat, sides=6))
        parts.append(tube("tearline", [(s * 0.048, 1.476, 1.645), (s * 0.052, 1.52, 1.59), (s * 0.085, 1.555, 1.548)],
                          [0.012, 0.009, 0.002], LIP, mat, sides=6))
        for k in range(3):  # the muzzle drawn up into ridges
            z = 1.655 - k * 0.022
            y = 1.488 + k * 0.040
            parts.append(tube("wrinkle", [(0, y + 0.012, z - 0.006), (s * 0.038, y, z + 0.006), (s * 0.075, y - 0.035, z - 0.012)],
                              [0.010, 0.013, 0.003], DUSK, mat, sides=6))
        parts.append(tube("snarl", [(0, 1.615, 1.492), (s * 0.062, 1.612, 1.500), (s * 0.135, 1.545, 1.478), (s * 0.155, 1.44, 1.470)],
                          [0.008, 0.017, 0.015, 0.008], LIP, mat, sides=7))
        # ears
        if round_ears:  # a lion's: small round cups, half sunk in the mane
            parts.append(ball("ear", (s * 0.268, 1.135, 1.968), 0.074, mix(TAWNY, DUSK, 0.35), mat, (1.0, 0.45, 1.12)))
            parts.append(ball("earin", (s * 0.256, 1.160, 1.950), 0.044, mix(MANE_FACE, MAW, 0.3), mat, (0.9, 0.3, 1.15)))
        else:
            parts.append(tube("ear", [(s * 0.20, 1.17, 1.86), (s * 0.29, 1.13, 1.96), (s * 0.34, 1.05, 2.01)], [0.062, 0.048, 0.003], DUSK,
                              mat, sides=8, flat=0.4, tip_color=MANE_TIP))  # laid back, as a cat's before it strikes
        parts.append(ball("nostril", (s * 0.040, 1.636, 1.567), 0.020, (0.03, 0.01, 0.01), mat, (1.2, 0.7, 0.8), 2))
        parts.append(tube("fang", [(s * 0.082, 1.585, 1.502), (s * 0.090, 1.605, 1.425), (s * 0.080, 1.582, 1.350)],
                          [0.030, 0.019, 0.0015], BONE_W, mat, sides=8))
        jaw_parts.append(tube("fang", [(s * 0.060, 1.510, 1.345), (s * 0.072, 1.532, 1.415), (s * 0.066, 1.522, 1.480)],
                              [0.027, 0.017, 0.001], BONE_W, mat, sides=8))
        for k in range(3):  # back teeth along the gape
            parts.append(tube("tooth", [(s * (0.112 + k * 0.012), 1.53 - k * 0.055, 1.478), (s * (0.110 + k * 0.012), 1.532 - k * 0.055, 1.435)],
                              [0.013, 0.001], BONE_W, mat, sides=5))
            jaw_parts.append(tube("tooth", [(s * (0.078 + k * 0.008), 1.45 - k * 0.055, 1.385), (s * (0.084 + k * 0.008), 1.452 - k * 0.055, 1.425)],
                                  [0.011, 0.001], BONE_W, mat, sides=5))
    for s in (-1, 1):  # a broad flat nose, wider above than below
        parts.append(tube("nose", [(s * 0.072, 1.585, 1.628), (s * 0.028, 1.625, 1.612), (0, 1.628, 1.565)],
                          [0.018, 0.040, 0.016], NOSE, mat, sides=12, rings=9))
    parts.append(tube("bridge", [(0, 1.60, 1.632), (0, 1.63, 1.60), (0, 1.63, 1.56)], [0.030, 0.034, 0.010], NOSE, mat, sides=12, rings=7))
    parts.append(tube("philtrum", [(0, 1.628, 1.565), (0, 1.62, 1.525), (0, 1.597, 1.492)], [0.008, 0.006, 0.004], LIP, mat, sides=5))
    for i in range(7):
        x = (i - 3) * 0.02
        parts.append(tube("tooth", [(x, 1.575 - abs(x) * 0.4, 1.485), (x, 1.578 - abs(x) * 0.4, 1.455)], [0.009, 0.001], BONE_W, mat, sides=5))
        jaw_parts.append(tube("tooth", [(x, 1.515 - abs(x) * 0.4, 1.365), (x, 1.517 - abs(x) * 0.4, 1.394)], [0.008, 0.001], BONE_W, mat, sides=5))
    jaw_clay = [Blob((0, 1.22, 1.43), (0, 1.47, 1.325), 0.11, 0.076, mix(TAWNY, CREAM, 0.6), "jaw", (1.1, 1, 0.72)),
                Blob((0, 1.44, 1.32), (0, 1.51, 1.318), 0.058, 0.045, CREAM, "jaw", (1.25, 1, 0.8))]
    jaw = skin("jawskin", jaw_clay, mat, voxel=0.014, smooth=4, tris=900)
    paint(jaw, jaw_clay, shade=lambda p, n, c: mix(c, MAW, max(0.0, n.z - 0.4) * 1.6))
    jaw_parts.append(jaw)
    jaw_parts.append(tube("tongue", [(0, 1.26, 1.43), (0, 1.39, 1.385), (0, 1.47, 1.370), (0, 1.52, 1.355)], [0.035, 0.045, 0.034, 0.012],
                          (0.72, 0.22, 0.22), mat, sides=8, flat=0.4))
    parts.append(ball("throat", (0, 1.30, 1.45), 0.12, (0.10, 0.005, 0.005), mat, (1.05, 1.2, 0.62)))
    # the gape: the lower jaw hangs well open
    hinge = V((0, 1.22, 1.47))
    drop = Matrix.Translation(hinge) @ Matrix.Rotation(-0.30, 4, "X") @ Matrix.Translation(-hinge)
    for o in jaw_parts:
        o.data.transform(drop)
    # claws
    claws = {}
    for s, side in ((-1, "l"), (1, "r")):
        for front, y, x0, step in (("fl", 0.89, 0.31, 0.066), ("hl", -0.50, 0.28, 0.06)):
            claws["%s_%s_paw" % (front, side)] = join([
                tube("claw", [(s * x0 + (k - 1.5) * step, y, 0.075), (s * x0 + (k - 1.5) * step, y + 0.05, 0.05),
                              (s * x0 + (k - 1.5) * step, y + 0.07, 0.012)], [0.023, 0.015, 0.001], CLAW, mat, sides=6) for k in range(4)], "claws")
    return join(parts, "face"), join(jaw_parts, "jawparts"), claws


def goat_parts(mat, glow, body):
    rnd = random.Random(5)
    parts = []
    for s in (-1, 1):
        path = [(s * 0.055, 0.14, 2.21), (s * 0.11, 0.09, 2.44), (s * 0.20, -0.09, 2.58), (s * 0.31, -0.28, 2.52),
                (s * 0.37, -0.34, 2.34), (s * 0.37, -0.24, 2.22)]
        ridged = [(0.062 * (1 - i / 34)) * (1.0 if i % 2 else 0.80) + 0.004 for i in range(33)]
        parts.append(tube("horn", path, ridged, HORN, mat, sides=8, rings=33, tip_color=(0.66, 0.56, 0.38)))
        parts.append(tube("ear", [(s * 0.10, 0.12, 2.15), (s * 0.22, 0.10, 2.14), (s * 0.34, 0.11, 2.07)], [0.028, 0.052, 0.004],
                          GOAT_DARK, mat, sides=8, flat=0.35))
        parts.append(ball("goateye", (s * 0.093, 0.245, 2.145), 0.034, (0.95, 0.68, 0.10), glow, (0.7, 1, 1)))
        parts.append(ball("slit", (s * 0.116, 0.252, 2.145), 0.017, (0.02, 0.01, 0.0), mat, (0.5, 1.4, 0.4), 2))
        parts.append(ball("nostril", (s * 0.026, 0.525, 1.968), 0.013, (0.08, 0.05, 0.05), mat, (1, 0.7, 1.2), 2))
    parts.append(tube("lip", [(-0.045, 0.47, 1.925), (0, 0.515, 1.918), (0.045, 0.47, 1.925)], [0.006, 0.009, 0.006], LIP, mat, sides=5))
    for i in range(26):  # beard
        x = rnd.uniform(-0.035, 0.035)
        root = V((x, rnd.uniform(0.31, 0.41), 1.93 + rnd.uniform(-0.01, 0.02)))
        ln = rnd.uniform(0.14, 0.27)
        parts.append(tube("beard", [root, root + V((x * 0.3, -0.01, -ln * 0.55)), root + V((x * 0.5, -0.05, -ln))], [0.016, 0.01, 0.001],
                          GOAT, mat, sides=4, flat=0.5, tip_color=GOAT_DARK))
    parts.append(flow_hair("fur", body, mat, 330, lambda p: (0, -0.25, -1), lambda p: 0.10 + max(0.0, p.z - 1.5) * 0.05, 0.022,
                           lambda p: mix(GOAT, GOAT_DARK, max(0.0, min(0.55, (1.75 - p.z) * 1.1 + (-0.12 - p.y)))), GOAT_DARK,
                           keep=lambda p, n: 1.50 < p.z < 2.16 and -0.42 < p.y < 0.06 and abs(p.x) < 0.3, lift=0.14))
    hard = join(parts[:-1], "goatparts")
    for v in hard.data.vertices:
        v.co = goat_grow(v.co)
    return join([hard, parts[-1]], "goatparts")


def serpent(mat, glow):
    def scales(t, a):
        belly = math.cos(a) * 0.0 + max(0.0, -math.sin(a))
        u = t * 30.0
        diamond = abs((u % 2.0) - 1.0) + abs(((a / (2 * math.pi) * 8.0) % 2.0) - 1.0)
        c = SCALE if diamond > 0.75 else SCALE_DARK
        if int(u * 3) % 2 == 0:
            c = mix(c, SCALE_DARK, 0.25)
        return mix(c, SCALE_BELLY, min(1.0, max(0.0, belly - 0.55) * 3.0))

    body = tube("serpent", SNAKE + [tuple(SNAKE_HEAD)], [0.15, 0.125, 0.10, 0.088, 0.080, 0.070, 0.062], scales, mat, sides=20, rings=84)
    h = SNAKE_HEAD
    head = [ball("skull", h + V((0, 0.06, 0.01)), 0.10, SCALE, mat, (1.0, 1.45, 0.66))]
    head.append(ball("snout", h + V((0, 0.19, 0.0)), 0.065, SCALE, mat, (0.95, 1.35, 0.62)))
    for s in (-1, 1):
        head.append(ball("browscale", h + V((s * 0.068, 0.10, 0.052)), 0.033, SCALE_DARK, mat, (1, 1.5, 0.7)))
        head.append(ball("eye", h + V((s * 0.080, 0.125, 0.032)), 0.025, (1.0, 0.62, 0.05), glow, (0.8, 1, 1), 2))
        head.append(ball("slit", h + V((s * 0.100, 0.130, 0.032)), 0.014, (0.02, 0.01, 0.0), mat, (0.4, 0.5, 1.4), 2))
        head.append(tube("fang", [h + V((s * 0.038, 0.23, -0.012)), h + V((s * 0.04, 0.26, -0.07)), h + V((s * 0.036, 0.235, -0.115))],
                         [0.014, 0.008, 0.001], BONE_W, mat, sides=6))
    head.append(tube("lowerjaw", [h + V((0, -0.01, -0.04)), h + V((0, 0.11, -0.10)), h + V((0, 0.21, -0.135))], [0.075, 0.05, 0.014],
                     SCALE_BELLY, mat, sides=10, flat=0.42))
    head.append(tube("gums", [h + V((0, 0.0, -0.035)), h + V((0, 0.10, -0.072)), h + V((0, 0.19, -0.108))], [0.055, 0.038, 0.008], MAW, mat, sides=8, flat=0.3))
    red = (0.75, 0.06, 0.10)
    head.append(tube("tongue", [h + V((0, 0.10, -0.075)), h + V((0, 0.26, -0.075)), h + V((0, 0.34, -0.085))], [0.011, 0.008, 0.006], red, mat, sides=5, flat=0.4))
    for s in (-1, 1):
        head.append(tube("fork", [h + V((0, 0.34, -0.085)), h + V((s * 0.03, 0.40, -0.09))], [0.006, 0.001], red, mat, sides=4))
    spines = []
    for i in range(9):  # a row of spines down the neck
        t = 0.45 + i * 0.058
        p = spline(SNAKE + [tuple(SNAKE_HEAD)], 101)
        k = int(t * 100)
        d = (p[min(k + 2, 100)] - p[max(k - 2, 0)]).normalized()
        up = V((0, 0, 1)) - d * d.z
        up = up.normalized() if up.length > 0.2 else V((0, -1, 0))
        r = 0.15 - 0.088 * t
        head_or = p[k] + up * r * 0.75
        if t < 0.93:
            spines.append(tube("spine", [head_or, head_or + up * 0.08 - d * 0.05], [0.019, 0.001], SCALE_DARK, mat, sides=4, flat=0.35))
    whole = join(head, "snakehead")
    for v in whole.data.vertices:
        v.co = h + (v.co - h) * 1.28
    return join([body] + spines, "serpent"), whole


def weigh_along(ob, names, points):
    """A serpent: each vertex between the two bones nearest along the path."""
    groups = {n: ob.vertex_groups.new(name=n) for n in names}
    for v in ob.data.vertices:
        ds = sorted(((v.co - V(p)).length, n) for n, p in zip(names, points))[:2]
        a, b = ds
        wa = 1.0 / (a[0] + 0.02) ** 3
        wb = 1.0 / (b[0] + 0.02) ** 3
        groups[a[1]].add([v.index], wa / (wa + wb), "REPLACE")
        groups[b[1]].add([v.index], wb / (wa + wb), "REPLACE")


STALK = {"neck": 0.6, "head": 1.0, "jaw": 1.0}  # how far each bone goes with the lowered head
STALK_BY = V((0, 0.12, -0.27))


def stalk(ob, rig):
    """Carries the head low and forward of the high shoulders: what a cat does when it means to have you."""
    names = {g.index: g.name for g in ob.vertex_groups}
    for v in ob.data.vertices:
        share = sum(g.weight * STALK.get(names[g.group], 0.0) for g in v.groups)
        v.co += STALK_BY * share
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, share in STALK.items():
        b = rig.data.edit_bones[name]
        b.head, b.tail = b.head + STALK_BY * share, b.tail + STALK_BY * share
    bpy.ops.object.mode_set(mode="OBJECT")


def build():
    reset()
    mat = material("hide", 0.78)
    hair = material("hair", 0.7)
    hair.use_backface_culling = False
    glow = material("eyes", 0.4, emit=(1.0, 0.65, 0.1))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.022, smooth=6, tris=16000)
    paint(body, clay, shade=lion_shade)
    face_ob, jaw_ob, claws = face(mat, glow)
    mane_ob = mane(hair)
    goat_ob = goat_parts(mat, glow, body)
    serpent_ob, snake_head_ob = serpent(mat, glow)
    bake_occlusion([body, mane_ob, goat_ob, serpent_ob, face_ob, jaw_ob])

    rig = skeleton([(n, tuple(goat_grow(h)) if n.startswith("goat") else h, p) for n, h, p in BONES])
    weigh_by_blobs(body, clay, sharp=0.06)
    weigh_by_blobs(mane_ob, [b for b in clay if b.bone in ("head", "neck", "chest")], sharp=0.09)
    weigh_one(face_ob, "head")
    weigh_one(jaw_ob, "jaw")
    weigh_one(goat_ob, "goat_head")
    names = ["hips", "tail1", "tail2", "tail3", "tail4", "tail5", "snake_head"]
    weigh_along(serpent_ob, names, [(0, -0.68, 1.16)] + [SNAKE[1], SNAKE[2], SNAKE[3], SNAKE[4], SNAKE[5]] + [tuple(SNAKE_HEAD)])
    # (the shaggy goat neck hangs from the neck bones, not the head)
    goat_neck = goat_ob.vertex_groups.new(name="goat1")
    goat_mid = goat_ob.vertex_groups.new(name="goat2")
    for v in goat_ob.data.vertices:
        if v.co.z < 1.97 and v.co.y < 0.06:
            goat_ob.vertex_groups["goat_head"].remove([v.index])
            t = max(0.0, min(1.0, (v.co.z - 1.45) / 0.45))
            goat_neck.add([v.index], 1.0 - t, "REPLACE")
            goat_mid.add([v.index], t, "REPLACE")
    weigh_one(snake_head_ob, "snake_head")
    pieces = [body, mane_ob, face_ob, jaw_ob, goat_ob, serpent_ob, snake_head_ob]
    for name, ob in claws.items():
        weigh_one(ob, name)
        pieces.append(ob)
    near = join(pieces, "near")
    stalk(near, rig)
    bind(near, rig)

    # the same beast for far off: a fraction of the triangles, same skeleton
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
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_chimera.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
