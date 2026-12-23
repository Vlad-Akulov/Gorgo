"""The Minotaur: a man's body swollen to a bull's bulk, black-maned, long horns shod in bronze, a double axe in his
fist and the spears of those who failed still standing in his back.
    python tools/assets/blender/minotaur.py      # writes assets/models/monster_minotaur.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

HIDE, HIDE_DARK, CHEST = (0.42, 0.23, 0.15), (0.17, 0.09, 0.07), (0.55, 0.35, 0.25)
MUZZLE, NOSE, MAW = (0.62, 0.45, 0.38), (0.20, 0.11, 0.10), (0.30, 0.03, 0.03)
MANE, MANE_TIP, SCAR = (0.085, 0.05, 0.04), (0.20, 0.11, 0.07), (0.78, 0.50, 0.44)
HOOF, IVORY, IVORY_DARK = (0.10, 0.08, 0.07), (0.93, 0.87, 0.70), (0.45, 0.35, 0.22)
BRONZE, BRONZE_DARK = (0.80, 0.56, 0.20), (0.42, 0.28, 0.11)
LEATHER, RED, IRON, STEEL = (0.20, 0.11, 0.06), (0.52, 0.06, 0.05), (0.24, 0.24, 0.27), (0.60, 0.62, 0.66)
WOOD = (0.30, 0.19, 0.10)

FRAME, HEAD_AT, CENTER = 1.7, (0, 1.0, 3.0), 2.0  # for render.py
HEAD_FROM_CAM = (1.6, 3.8, 0.1)

BONES = [("root", (0, 0, 0), None), ("hips", (0, -0.02, 1.62), "root"), ("spine", (0, 0.02, 2.02), "hips"),
         ("chest", (0, 0.08, 2.55), "spine"), ("neck", (0, 0.44, 2.98), "chest"), ("head", (0, 0.76, 3.14), "neck"),
         ("jaw", (0, 0.92, 2.90), "head"), ("tail1", (0, -0.50, 1.70), "hips"), ("tail2", (0, -0.78, 1.20), "tail1")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("arm_%s" % side, (s * 0.86, 0.08, 2.86), "chest"), ("fore_%s" % side, (s * 1.20, -0.02, 2.14), "arm_%s" % side),
              ("hand_%s" % side, (s * 1.28, 0.38, 1.50), "fore_%s" % side),
              ("leg_%s_up" % side, (s * 0.36, 0.0, 1.58), "hips"), ("leg_%s_lo" % side, (s * 0.50, 0.34, 1.00), "leg_%s_up" % side),
              ("leg_%s_paw" % side, (s * 0.50, -0.20, 0.50), "leg_%s_lo" % side)]

GRIP = V((1.31, 0.52, 1.30))  # where the right fist holds the haft


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=HIDE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, 0.00, 1.58), (0, 0.06, 1.95), 0.36, 0.34, "hips", HIDE, (1.15, 0.85, 1))
    add((0, 0.10, 1.95), (0, 0.14, 2.28), 0.33, 0.40, "spine", HIDE, (1.1, 0.82, 1))        # a tight waist under all of it
    add((0, 0.06, 2.45), (0, 0.04, 2.80), 0.52, 0.60, "chest", HIDE, (1.3, 0.80, 1))
    add((0, -0.22, 2.80), (0, 0.04, 3.14), 0.52, 0.36, "chest", HIDE_DARK, (1.35, 1, 1))     # the bull's hump
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.12, 0.42, 2.66), (s * 0.54, 0.32, 2.80), 0.27, 0.24, "chest", CHEST)       # a slab of breast
        for k in range(3):                                                                    # and the belly's ridges
            add((s * 0.12, 0.40 - k * 0.015, 2.30 - k * 0.17), (s * 0.20, 0.36 - k * 0.015, 2.30 - k * 0.17), 0.10, 0.09, "spine", CHEST)
        add((s * 0.46, -0.04, 2.98), (s * 0.90, 0.06, 2.90), 0.36, 0.37, "chest")             # shoulder
        add((s * 0.92, 0.09, 2.82), (s * 1.19, 0.00, 2.20), 0.31, 0.18, "arm_%s" % side)
        add((s * 1.05, 0.16, 2.56), (s * 1.12, 0.11, 2.36), 0.24, 0.20, "arm_%s" % side)      # biceps
        add((s * 1.20, -0.01, 2.10), (s * 1.28, 0.34, 1.56), 0.19, 0.15, "fore_%s" % side)
        add((s * 1.22, 0.07, 1.96), (s * 1.24, 0.17, 1.80), 0.27, 0.23, "fore_%s" % side)     # forearm like a ham
        add((s * 1.29, 0.42, 1.42), (s * 1.30, 0.52, 1.26), 0.21, 0.21, "hand_%s" % side)
        for k in range(4):
            z = 1.40 - k * 0.095
            add((s * 1.24, 0.64, z), (s * 1.38, 0.62, z), 0.065, 0.060, "hand_%s" % side)    # fingers curled round
        up, lo, paw = "leg_%s_up" % side, "leg_%s_lo" % side, "leg_%s_paw" % side
        add((s * 0.34, 0.00, 1.54), (s * 0.50, 0.32, 1.04), 0.33, 0.19, up)                   # thigh, forward to the knee
        add((s * 0.50, 0.32, 1.00), (s * 0.50, -0.18, 0.55), 0.19, 0.11, lo)                  # shank, back to the hock
        add((s * 0.50, -0.20, 0.50), (s * 0.50, -0.02, 0.20), 0.11, 0.10, paw, HIDE_DARK)     # cannon
        add((s * 0.50, -0.01, 0.17), (s * 0.50, 0.05, 0.10), 0.14, 0.17, paw, HIDE_DARK)      # feathering over the hoof
    add((0, 0.12, 3.00), (0, 0.70, 3.08), 0.40, 0.27, "neck", HIDE, (1.15, 1, 1.05))
    add((0, 0.30, 2.82), (0, 0.72, 2.86), 0.22, 0.14, "neck", CHEST, (0.7, 1, 1.15))          # dewlap
    add((0, -0.42, 1.74), (0, -0.62, 1.50), 0.10, 0.07, "tail1")
    add((0, -0.62, 1.50), (0, -0.80, 1.15), 0.07, 0.05, "tail1")
    add((0, -0.80, 1.15), (0, -0.90, 0.80), 0.05, 0.04, "tail2")
    return c


def shade(p, n, c):
    c = mix(c, HIDE_DARK, max(0.0, noise.noise(p * 2.4) - 0.2) * 0.9)
    if abs(p.x) > 1.0 and p.z < 1.9:
        c = mix(c, HIDE_DARK, min(1.0, (1.9 - p.z) * 2.2))  # black to the fists
    if p.z < 0.9 and abs(p.x) < 0.9:
        c = mix(c, HIDE_DARK, min(1.0, (0.9 - p.z) * 2.2))  # and to the hooves
    for a, b, w in (((-0.62, 0.72, 2.98), (0.06, 0.72, 2.40), 0.030), ((-0.46, 0.72, 3.02), (0.20, 0.72, 2.46), 0.026),
                    ((-0.30, 0.72, 3.04), (0.32, 0.72, 2.54), 0.022), ((1.00, 0.45, 2.72), (1.20, 0.30, 2.40), 0.022)):
        a, b = V(a), V(b)
        ab = b - a
        t = max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
        d = (V((p.x, a.y + ab.y * t, p.z)) - (a + ab * t)).length
        if d < w and p.y > 0.2:
            c = mix(c, SCAR, 0.9 * (1.0 - d / w))  # something once clawed him
    return c


def head_clay():
    c = []

    def add(a, b, ra, rb, color=HIDE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 0.74, 3.16), (0, 0.96, 3.18), 0.31, 0.29, HIDE_DARK, (1.15, 1, 1))              # the broad poll
    add((0, 0.98, 3.12), (0, 1.36, 2.84), 0.24, 0.17, HIDE, (1.05, 1, 0.95))                # the long face
    add((0, 1.38, 2.82), (0, 1.48, 2.76), 0.18, 0.17, MUZZLE, (1.2, 1, 0.9))                # muzzle
    for s in (-1, 1):
        add((s * 0.26, 0.98, 3.30), (s * 0.05, 1.18, 3.18), 0.085, 0.085, HIDE_DARK)        # brows drawn down
        add((s * 0.20, 0.96, 3.02), (s * 0.13, 1.20, 2.90), 0.13, 0.09)                     # jowl
        add((s * 0.11, 1.52, 2.80), (s * 0.13, 1.54, 2.79), 0.085, 0.075, MUZZLE)           # flared nostril
    return c


def head_shade(p, n, c):
    for s in (-1, 1):
        d = (p - V((s * 0.17, 1.14, 3.11))).length
        c = mix(c, (0.03, 0.01, 0.01), max(0.0, min(1.0, (0.17 - d) * 14)))  # deep sockets, for the eyes to burn in
    if p.y > 1.36:
        c = mix(c, NOSE, max(0.0, min(1.0, (p.y - 1.50) * 9)))
    return c


def face(mat, glow):
    parts, jaw_parts = [], []
    for s in (-1, 1):
        eye = V((s * 0.175, 1.165, 3.10))
        parts.append(ball("eye", eye, 0.068, (1.0, 0.20, 0.02), glow, (1.1, 0.8, 0.75), 2))
        parts.append(ball("core", eye + V((s * 0.008, 0.045, 0)), 0.030, (1.0, 0.80, 0.25), glow, (1, 0.5, 0.7), 2))
        parts.append(tube("lid", [eye + V((-s * 0.10, 0.02, -0.01)), eye + V((0, 0.075, 0.045)), eye + V((s * 0.09, 0.0, 0.08))],
                          [0.02, 0.038, 0.02], HIDE_DARK, mat, sides=7))
        parts.append(tube("brow", [eye + V((-s * 0.13, 0.07, 0.035)), eye + V((0, 0.085, 0.085)), eye + V((s * 0.13, -0.02, 0.15))],
                          [0.035, 0.066, 0.020], HIDE_DARK, mat, sides=8))
        parts.append(ball("nostril", (s * 0.125, 1.605, 2.815), 0.034, (0.05, 0.0, 0.0), mat, (0.8, 0.45, 1.3), 2))
        parts.append(tube("ear", [(s * 0.30, 0.80, 3.20), (s * 0.54, 0.72, 3.16), (s * 0.72, 0.68, 3.06)], [0.09, 0.085, 0.004],
                          HIDE, mat, sides=8, flat=0.3, tip_color=HIDE_DARK))
        # the horns: out, then forward and up, to points that lead the charge
        path = [(s * 0.22, 0.84, 3.36), (s * 0.60, 0.80, 3.45), (s * 0.92, 0.96, 3.48), (s * 1.04, 1.24, 3.62), (s * 0.94, 1.48, 3.88)]
        parts.append(tube("horn", path, [0.135, 0.115, 0.082, 0.052, 0.003], lambda t, a: mix(IVORY_DARK, IVORY, min(1.0, t * 2.0)),
                          mat, sides=14, rings=36))
        for u in (0.10, 0.19, 0.28):  # bronze bands about the roots
            pts = spline(path, 101)
            k = int(u * 100)
            d = (pts[k + 2] - pts[k - 2]).normalized()
            x = d.cross(V((0, 0, 1))).normalized()
            y = x.cross(d).normalized()
            r = 0.135 - u * 0.14
            parts.append(tube("band", [pts[k] + (x * math.cos(a) + y * math.sin(a)) * r for a in [2 * math.pi * i / 16 for i in range(17)]],
                              [0.024, 0.024], BRONZE, mat, sides=6, rings=34))
        tip = spline(path, 101)
        parts.append(tube("shoe", [tip[86], tip[93], tip[100] + (tip[100] - tip[96])], [0.052, 0.034, 0.002], BRONZE, mat, sides=10, rings=8))
    ring = [(math.cos(a) * 0.09, 1.62 + max(0.0, -math.sin(a)) * 0.04, 2.69 + math.sin(a) * 0.09) for a in [2 * math.pi * i / 16 for i in range(17)]]
    parts.append(tube("ring", ring, [0.018, 0.018], BRONZE, mat, sides=8, rings=40))
    rnd = random.Random(2)
    for i in range(-3, 4):
        x = i * 0.05
        y = 1.52 - abs(x) * 0.5
        parts.append(tube("tooth", [(x, y, 2.70), (x, y + 0.01, 2.70 - rnd.uniform(0.04, 0.09))], [0.024, 0.003], IVORY, mat, sides=6))
        jaw_parts.append(tube("tooth", [(x, y - 0.06, 2.58), (x, y - 0.05, 2.58 + rnd.uniform(0.04, 0.09))], [0.022, 0.003], IVORY, mat, sides=6))
    jaw_clay = [Blob((0, 0.94, 2.82), (0, 1.40, 2.55), 0.16, 0.11, HIDE, "jaw", (1.3, 1, 0.75))]
    jaw = skin("jawskin", jaw_clay, mat, voxel=0.022, smooth=4, tris=900)
    paint(jaw, jaw_clay, shade=lambda p, n, c: mix(c, MAW, max(0.0, n.z - 0.2) * 1.6))
    jaw_parts.append(jaw)
    parts.append(ball("throat", (0, 1.16, 2.76), 0.14, (0.10, 0.0, 0.0), mat, (1.1, 1.8, 0.45)))
    hinge = V((0, 0.94, 2.84))
    drop = Matrix.Translation(hinge) @ Matrix.Rotation(-0.16, 4, "X") @ Matrix.Translation(-hinge)
    for o in jaw_parts:  # the jaw hangs open
        o.data.transform(drop)
    return join(parts, "face"), join(jaw_parts, "jawparts")


def mane(mat, body):
    """Black shag from the brow down the hump and over the shoulders, a beard under the jaw, a tuft on the tail."""
    dark = lambda p: mix(MANE, MANE_TIP, max(0.0, min(1.0, noise.noise(p * 3.0) + 0.3)))
    back = flow_hair("mane", body, mat, 420, lambda p: (p.x * 0.35, -0.7, -0.7), lambda p: 0.22 + max(0.0, p.z - 2.7) * 0.42, 0.050, dark, MANE_TIP,
                     keep=lambda p, n: p.z > 2.55 and (p.y < 0.10 or p.z > 3.12) and abs(p.x) < 1.05 and n.z > -0.2,
                     lift=0.35, jitter=0.2, sides=4, flat=0.35, droop=0.12)
    bib = flow_hair("bib", body, mat, 90, lambda p: (p.x * 0.2, 0.05, -1.0), 0.34, 0.040, dark, MANE_TIP,
                    keep=lambda p, n: 0.35 < p.y < 0.80 and 2.62 < p.z < 2.86 and abs(p.x) < 0.22,
                    lift=0.15, jitter=0.15, sides=4, flat=0.3)
    shins = flow_hair("shins", body, mat, 130, lambda p: (p.x * 0.2, -0.3, -1.0), 0.19, 0.030, dark, MANE_TIP,
                      keep=lambda p, n: p.z < 0.48 and abs(p.x) < 0.9, lift=0.3, jitter=0.2, sides=3)
    rnd = random.Random(5)
    lock = []
    for i in range(34):  # the forelock between the horns
        root = V((rnd.uniform(-0.24, 0.24), rnd.uniform(0.82, 1.02), 3.40 + rnd.uniform(-0.02, 0.04)))
        lock.append(tube("lock", [root, root + V((root.x * 0.4, 0.13, 0.10)), root + V((root.x * 0.6, 0.24, -rnd.uniform(0.0, 0.14)))],
                         [0.038, 0.030, 0.002], MANE, mat, sides=4, flat=0.4, rings=5, tip_color=MANE_TIP))
    tuft = []
    for i in range(30):
        a, b = rnd.uniform(0, 2 * math.pi), rnd.uniform(0.02, 0.10)
        root = V((0, -0.89, 0.86))
        d = V((math.cos(a) * b, -0.06 + math.sin(a) * b, -rnd.uniform(0.2, 0.46)))
        tuft.append(tube("tuft", [root, root + d * 0.6 + V((math.cos(a) * 0.04, 0, 0)), root + d], [0.035, 0.030, 0.002], MANE, mat,
                         sides=4, flat=0.4, rings=5, tip_color=MANE_TIP))
    return back, bib, shins, join(lock, "forelock"), join(tuft, "tuft")


def hooves(mat):
    out = {}
    for s, side in ((-1, "l"), (1, "r")):
        toes = [tube("hoof", [(s * 0.50 + k * 0.085, 0.02, 0.17), (s * 0.50 + k * 0.10, 0.12, 0.08), (s * 0.50 + k * 0.11, 0.19, 0.0)],
                     [0.095, 0.115, 0.095], HOOF, mat, sides=10, rings=8) for k in (-1, 1)]
        out["leg_%s_paw" % side] = join(toes, "hoof")
    return out


def loop(at, axis, r, thick, color, mat):
    at, axis = V(at), V(axis).normalized()
    u = axis.cross(V((0, 0, 1)) if abs(axis.z) < 0.9 else V((1, 0, 0))).normalized()
    w = axis.cross(u).normalized()
    return tube("loop", [at + (u * math.cos(a) + w * math.sin(a)) * r for a in [2 * math.pi * i / 16 for i in range(17)]],
                [thick, thick], color, mat, sides=8, rings=34)


def gear(mat):
    """A belt with a bronze bull's-head boss, a torn red kilt, straps of bronze scales, broken irons, old spears."""
    rnd = random.Random(6)
    hips, chest, wrists = [], [], {}
    ring = [(math.cos(a) * 0.47, math.sin(a) * 0.37 + 0.06, 1.78) for a in [2 * math.pi * i / 24 for i in range(25)]]
    hips.append(tube("belt", ring, [0.085, 0.085], LEATHER, mat, sides=8, rings=60))
    for i in range(18):  # bronze-shod straps
        a = 2 * math.pi * i / 18
        top = V((math.cos(a) * 0.49, math.sin(a) * 0.39 + 0.06, 1.75))
        out = V((math.cos(a), math.sin(a), 0))
        ln = 0.42 + rnd.uniform(-0.05, 0.10)
        hips.append(tube("strap", [top, top + out * 0.14 + V((0, 0, -ln * 0.55)), top + out * 0.19 + V((0, 0, -ln))],
                         [0.075, 0.072, 0.055], LEATHER, mat, sides=6, flat=0.2, rings=6))
        hips.append(ball("stud", top + out * 0.205 + V((0, 0, -ln)), 0.042, BRONZE, mat, (1, 1, 1.2), 2))
    for y, side in ((0.50, 1.0), (-0.38, -1.0)):  # the cloth hanging before and behind
        hips.append(tube("cloth", [(0, y, 1.74), (0, y + side * 0.14, 1.35), (0, y + side * 0.12, 0.92)],
                         [0.20, 0.22, 0.17], lambda t, a: mix(RED, (0.20, 0.02, 0.02), max(0.0, t - 0.55) * 2.2), mat, sides=10, flat=0.1, rings=10))
    boss = V((0, 0.54, 1.78))
    hips.append(ball("boss", boss, 0.14, BRONZE, mat, (1, 0.5, 1.15), 2))
    for s in (-1, 1):
        hips.append(tube("bosshorn", [boss + V((s * 0.07, 0.04, 0.07)), boss + V((s * 0.21, 0.05, 0.11)), boss + V((s * 0.22, 0.04, 0.23))],
                         [0.035, 0.024, 0.002], BRONZE, mat, sides=6))
        hips.append(ball("bosseye", boss + V((s * 0.045, 0.07, 0.02)), 0.022, (0.04, 0.02, 0.01), mat, (1, 0.5, 1), 2))
    path = [(-0.70, 0.32, 3.12), (-0.38, 0.66, 2.82), (0.05, 0.62, 2.35), (0.40, 0.42, 1.90)]
    chest.append(tube("baldric", path, [0.095, 0.095], LEATHER, mat, sides=8, flat=0.45, rings=30))
    for p in spline(path, 9)[1:-1]:
        chest.append(ball("scale", p + V((0, 0.05, 0)), 0.065, BRONZE_DARK, mat, (1, 0.6, 1), 2))
    for x, z, lean in ((-0.55, 3.20, -0.5), (0.20, 3.35, 0.25), (0.52, 3.02, 0.7)):  # the spears of those who failed
        root = V((x, -0.52, z))
        end = root + V((lean * 0.45, -0.62, 0.42))
        chest.append(tube("shaft", [root + V((0, 0.2, -0.12)), end], [0.030, 0.028], WOOD, mat, sides=6))
        for k in range(3):
            a = 2 * math.pi * k / 3
            chest.append(tube("flight", [end, end + V((math.cos(a) * 0.09, 0.08, math.sin(a) * 0.09))], [0.028, 0.002], RED, mat,
                              sides=4, flat=0.2))
    for s, side in ((-1, "l"), (1, "r")):
        mid = V((s * 1.262, 0.27, 1.66))
        axis = V((s * 0.08, 0.36, -0.54))
        cuff = [loop(mid, axis, 0.19, 0.055, IRON, mat), loop(mid + V((0, -0.07, 0.11)), axis, 0.21, 0.028, BRONZE, mat)]
        for k in range(5 if side == "l" else 2):  # the chain that could not hold him
            c = mid + V((s * (0.19 + 0.012 * k), 0, -0.13 * k - 0.07))
            cuff.append(loop(c, (0, 1, 0) if k % 2 else (1, 0, 0), 0.065, 0.020, IRON, mat))
        wrists[side] = join(cuff, "cuff")
        chest.append(loop((s * 0.98, 0.07, 2.66), (s * 0.27, -0.09, -0.62), 0.30, 0.045, BRONZE, mat))  # arm rings
    return join(hips, "hipgear"), join(chest, "chestgear"), wrists


def labrys(mat):
    """The double axe, as long as he is tall to the shoulder, held upright in the right fist."""
    parts = []
    foot, head = V((GRIP.x, GRIP.y, 0.45)), V((GRIP.x, GRIP.y, 2.55))
    parts.append(tube("haft", [foot, V((GRIP.x, GRIP.y, 1.5)), head + V((0, 0, 0.12))], [0.062, 0.062], WOOD, mat, sides=10, rings=12))
    for z in (0.55, 1.05, 1.62, 2.20):
        parts.append(loop((GRIP.x, GRIP.y, z), (0, 0, 1), 0.068, 0.022, BRONZE, mat))
    parts.append(tube("spike", [head + V((0, 0, 0.05)), head + V((0, 0, 0.52))], [0.075, 0.002], STEEL, mat, sides=8))
    parts.append(ball("butt", foot, 0.095, BRONZE, mat, (1, 1, 1.2), 2))
    for way in (-1, 1):  # two crescent blades, fore and aft
        bm = bmesh.new()
        rings = []
        for i in range(17):
            u = -1.0 + i / 8.0  # down the edge
            edge = V((0, way * (0.66 - 0.16 * u * u), u * 0.52))
            neck = V((0, way * 0.06, u * 0.13))
            rings.append([bm.verts.new(head + neck + V((-0.055, 0, 0))), bm.verts.new(head + neck.lerp(edge, 0.62) + V((-0.032, 0, 0))),
                          bm.verts.new(head + edge), bm.verts.new(head + neck.lerp(edge, 0.62) + V((0.032, 0, 0))),
                          bm.verts.new(head + neck + V((0.055, 0, 0)))])
        for a, b in zip(rings, rings[1:]):
            for k in range(4):
                bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
            bm.faces.new((a[4], a[0], b[0], b[4]))
        bm.faces.new(rings[0])
        bm.faces.new(list(reversed(rings[-1])))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        blade = new_object("blade", bm, mat)
        for p in blade.data.polygons:
            p.use_smooth = False
        cols = []
        for v in blade.data.vertices:
            out = abs(v.co.y - head.y)
            c = mix(IRON, STEEL, max(0.0, min(1.0, (out - 0.28) * 4.0)))
            cols.append(c)
        set_colors(blade, cols)
        parts.append(blade)
    return join(parts, "labrys")


def build():
    reset()
    mat = material("hide", 0.72)
    hair = material("hair", 0.7)
    hair.use_backface_culling = False
    steel = material("steel", 0.35)
    steel.use_backface_culling = False
    glow = material("eyes", 0.3, emit=(1.0, 0.22, 0.02))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.028, smooth=5, tris=17000)
    paint(body, clay, shade=shade)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.018, smooth=4, tris=4500)
    paint(head, hclay, shade=head_shade)
    face_ob, jaw_ob = face(mat, glow)
    back, bib, shins, forelock, tuft = mane(hair, body)
    feet = hooves(mat)
    hips_ob, chest_ob, wrists = gear(mat)
    axe = labrys(steel)
    bake_occlusion([body, head, face_ob, jaw_ob, back, bib, hips_ob, chest_ob], reach=0.6)

    rig = skeleton(BONES)
    for ob in (body, back, bib, shins):
        weigh_by_blobs(ob, clay, sharp=0.08)
    pieces = [body, back, bib, shins]
    for ob, bone in [(head, "head"), (face_ob, "head"), (forelock, "head"), (jaw_ob, "jaw"), (tuft, "tail2"), (hips_ob, "hips"),
                     (chest_ob, "chest"), (axe, "hand_r")]:
        weigh_one(ob, bone)
        pieces.append(ob)
    for side, ob in wrists.items():
        weigh_one(ob, "fore_%s" % side)
        pieces.append(ob)
    for name, ob in feet.items():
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
    d.ratio = 0.16
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_minotaur.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
