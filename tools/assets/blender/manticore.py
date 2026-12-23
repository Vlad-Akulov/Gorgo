"""The manticore: a crimson hunting cat with a man's face and too many teeth, bat wings and a scorpion's tail.
    python tools/assets/blender/manticore.py            # writes assets/models/monster_manticore.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

HIDE, BELLY, DARK = (0.60, 0.09, 0.06), (0.80, 0.34, 0.20), (0.17, 0.02, 0.03)
FACE, FACE_DARK, LIP, MAW = (0.78, 0.64, 0.55), (0.42, 0.26, 0.24), (0.22, 0.04, 0.05), (0.28, 0.01, 0.02)
QUILL, QUILL_TIP = (0.07, 0.04, 0.05), (0.55, 0.07, 0.04)
TOOTH, CLAW = (0.95, 0.92, 0.80), (0.08, 0.06, 0.06)
MEMBRANE, MEMBRANE_EDGE, SPAR = (0.36, 0.04, 0.07), (0.09, 0.01, 0.04), (0.16, 0.03, 0.05)
CHITIN, CHITIN_EDGE, VENOM = (0.20, 0.03, 0.04), (0.52, 0.10, 0.05), (0.55, 1.0, 0.18)

TAIL = [(0, -0.80, 1.10), (0, -1.36, 1.22), (0, -1.70, 1.75), (0, -1.60, 2.38), (0, -1.15, 2.80), (0, -0.58, 2.84), (0, -0.14, 2.58)]
STING_TIP = V((0, 0.34, 2.06))
STALK = {"neck": 0.6, "head": 1.0, "jaw": 1.0}
STALK_BY = V((0, 0.08, -0.16))
HEAD_FROM = V((0, 1.02, 1.56))
FRAME, HEAD_AT = 1.35, (0, 1.40, 1.45)  # for render.py

BONES = [("root", (0, 0, 0), None), ("hips", (0, -0.62, 1.05), "root"), ("spine", (0, -0.12, 1.08), "hips"),
         ("chest", (0, 0.40, 1.12), "spine"), ("neck", (0, 0.74, 1.30), "chest"), ("head", (0, 1.04, 1.56), "neck"),
         ("jaw", (0, 1.13, 1.50), "head")]
for i in range(6):
    BONES.append(("tail%d" % (i + 1), TAIL[i], "hips" if i == 0 else "tail%d" % i))
BONES.append(("sting", TAIL[6], "tail6"))
for side, s in (("l", -1), ("r", 1)):
    BONES += [("wing_%s1" % side, (s * 0.22, 0.20, 1.40), "chest"), ("wing_%s2" % side, (s * 0.95, -0.02, 2.14), "wing_%s1" % side),
              ("fl_%s_up" % side, (s * 0.32, 0.50, 0.98), "chest"), ("fl_%s_lo" % side, (s * 0.44, 0.48, 0.58), "fl_%s_up" % side),
              ("fl_%s_paw" % side, (s * 0.44, 0.66, 0.16), "fl_%s_lo" % side),
              ("hl_%s_up" % side, (s * 0.26, -0.62, 1.00), "hips"), ("hl_%s_lo" % side, (s * 0.36, -0.40, 0.64), "hl_%s_up" % side),
              ("hl_%s_paw" % side, (s * 0.37, -0.86, 0.38), "hl_%s_lo" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=HIDE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    # leaner and longer than a lion: deep chest, starved waist, sharp hips and spine
    add((0, 0.10, 1.06), (0, 0.50, 1.08), 0.32, 0.41, "chest", HIDE, (0.82, 1, 1.08))
    add((0, 0.60, 0.95), (0, 0.76, 1.00), 0.30, 0.25, "chest")
    add((0, 0.14, 1.10), (0, -0.46, 1.08), 0.29, 0.19, "spine", HIDE, (0.80, 1, 0.98))
    add((0, -0.54, 1.09), (0, -0.74, 1.08), 0.25, 0.19, "hips")
    for i in range(9):  # the knuckles of the spine
        y = 0.45 - i * 0.14
        z = 1.47 - 0.10 * math.sin(math.pi * i / 8) - (0.10 if i > 6 else 0.0)
        add((0, y, z - 0.02), (0, y - 0.03, z + 0.02), 0.055, 0.035, "spine" if -0.5 < y < 0.2 else ("chest" if y >= 0.2 else "hips"), DARK)
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.20, 0.36, 1.38), (s * 0.30, 0.55, 1.02), 0.11, 0.19, "chest")             # shoulder blade, standing proud
        add((s * 0.10, 0.80, 0.98), (s * 0.22, 0.68, 0.84), 0.12, 0.11, "chest")
        up, lo, paw = "fl_%s_up" % side, "fl_%s_lo" % side, "fl_%s_paw" % side  # elbows out: crouched to spring
        add((s * 0.31, 0.53, 0.96), (s * 0.45, 0.44, 0.62), 0.19, 0.12, up)
        add((s * 0.44, 0.49, 0.58), (s * 0.44, 0.63, 0.26), 0.14, 0.085, lo)
        add((s * 0.44, 0.64, 0.26), (s * 0.44, 0.68, 0.12), 0.085, 0.085, lo)
        add((s * 0.44, 0.69, 0.09), (s * 0.44, 0.79, 0.09), 0.125, 0.11, paw, HIDE, (1.2, 1, 0.7))
        for k in range(4):  # long splayed toes
            x = s * 0.44 + (k - 1.5) * 0.075
            add((x, 0.82, 0.07), (x + (k - 1.5) * 0.03, 0.93, 0.05), 0.045, 0.032, paw, DARK)
        up, lo, paw = "hl_%s_up" % side, "hl_%s_lo" % side, "hl_%s_paw" % side
        add((s * 0.22, -0.62, 1.08), (s * 0.36, -0.44, 0.74), 0.25, 0.15, up, HIDE, (0.66, 1, 1))
        add((s * 0.36, -0.46, 0.66), (s * 0.37, -0.84, 0.40), 0.12, 0.068, lo)
        add((s * 0.37, -0.86, 0.40), (s * 0.37, -0.72, 0.11), 0.072, 0.066, paw)
        add((s * 0.37, -0.70, 0.08), (s * 0.37, -0.60, 0.08), 0.105, 0.098, paw, HIDE, (1.15, 1, 0.72))
        for k in range(4):
            x = s * 0.37 + (k - 1.5) * 0.065
            add((x, -0.56, 0.065), (x + (k - 1.5) * 0.02, -0.48, 0.048), 0.040, 0.030, paw, DARK)
    add((0, 0.62, 1.16), (0, 0.98, 1.50), 0.27, 0.19, "neck")
    add((0, -0.74, 1.09), (0, -0.98, 1.14), 0.17, 0.13, "hips", DARK)  # the root of the tail
    return c


def stripes(p, n, c):
    """A tiger's bars down the flanks and legs, a dark back, a paler belly."""
    wave = math.sin(p.y * 19.0 + math.sin(p.z * 8.0) * 1.6 + noise.noise(p * 3.0) * 2.0)
    flank = max(0.0, min(1.0, (abs(n.x) + max(0.0, n.z) - 0.35) * 1.6))
    if wave > 0.55 and p.y < 0.55:
        c = mix(c, DARK, min(1.0, (wave - 0.55) * 4.0) * flank * 0.9)
    c = mix(c, BELLY, max(0.0, min(1.0, (-n.z - 0.15) * 1.6)) * 0.8)
    c = mix(c, DARK, max(0.0, min(1.0, (n.z - 0.5) * 2.0)) * (0.8 if p.z > 1.2 else 0.0))
    if p.z < 0.45:
        c = mix(c, DARK, min(1.0, (0.45 - p.z) * 2.6))  # black stockings
    return c


def head_clay():
    """A man's head, gaunt: a high skull, heavy brow, hollow cheeks, a hooked nose."""
    c = []

    def add(a, b, ra, rb, color=FACE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 1.10, 1.68), (0, 1.17, 1.70), 0.20, 0.19, FACE, (1.0, 1, 1.02))
    add((0, 1.22, 1.62), (0, 1.27, 1.56), 0.15, 0.12, FACE, (1.1, 1, 1))              # the middle of the face
    for s in (-1, 1):
        add((s * 0.17, 1.26, 1.745), (s * 0.03, 1.375, 1.715), 0.040, 0.050, FACE_DARK)   # brow, drawn down hard
        add((s * 0.145, 1.27, 1.615), (s * 0.085, 1.34, 1.58), 0.052, 0.040)             # cheekbone
        add((s * 0.14, 1.20, 1.54), (s * 0.12, 1.26, 1.50), 0.060, 0.050, FACE_DARK)      # hollow of the cheek
        add((s * 0.11, 1.25, 1.50), (s * 0.04, 1.37, 1.495), 0.045, 0.035)               # upper lip, spread wide
    add((0, 1.36, 1.70), (0, 1.445, 1.60), 0.028, 0.040)                               # the hooked nose
    add((0, 1.445, 1.60), (0, 1.42, 1.575), 0.040, 0.022)
    return c


def head_shade(p, n, c):
    for s in (-1, 1):  # deep sockets
        d = (p - V((s * 0.082, 1.36, 1.675))).length
        c = mix(c, (0.10, 0.02, 0.04), max(0.0, min(1.0, (0.095 - d) * 22)))
    if p.z < 1.53 and p.y > 1.27:
        c = mix(c, LIP, min(1.0, (1.53 - p.z) * 30))
    # war paint: red from the hairline down through each eye
    if abs(abs(p.x) - 0.085) < 0.022 and p.y > 1.22 and (p.z > 1.70 or 1.55 < p.z < 1.645):
        c = mix(c, (0.50, 0.02, 0.02), 0.85)
    return c


def face(mat, glow):
    parts, jaw_parts = [], []
    for s in (-1, 1):
        eye = ball("eye", (0, 0, 0), 0.036, (0.70, 0.95, 1.0), glow, (1.2, 0.7, 0.5))
        eye.data.transform(Matrix.Translation((s * 0.082, 1.368, 1.672)) @ Matrix.Rotation(-s * 0.42, 4, "Y"))
        parts.append(eye)
        parts.append(ball("pupil", (s * 0.081, 1.394, 1.671), 0.009, (0.0, 0.0, 0.0), mat, (0.6, 0.6, 1.6), 2))
        parts.append(tube("lid", [(s * 0.14, 1.34, 1.722), (s * 0.085, 1.393, 1.698), (s * 0.032, 1.392, 1.668)],
                          [0.006, 0.016, 0.008], DARK, mat, sides=6))
        parts.append(tube("eyebrow", [(s * 0.19, 1.29, 1.80), (s * 0.10, 1.40, 1.738), (s * 0.02, 1.418, 1.706)],
                          [0.004, 0.022, 0.012], QUILL, mat, sides=6))
        parts.append(ball("nostril", (s * 0.022, 1.438, 1.578), 0.012, (0.05, 0.0, 0.0), mat, (1.1, 0.8, 0.7), 2))
        # pointed ears and black horns swept back
        parts.append(tube("ear", [(s * 0.18, 1.13, 1.66), (s * 0.29, 1.07, 1.73), (s * 0.36, 0.95, 1.86)], [0.060, 0.044, 0.002],
                          FACE_DARK, mat, sides=8, flat=0.35))
        parts.append(tube("horn", [(s * 0.10, 1.24, 1.84), (s * 0.19, 1.14, 2.02), (s * 0.26, 0.92, 2.10), (s * 0.30, 0.72, 2.02)],
                          [0.052, 0.042, 0.026, 0.002], (0.12, 0.08, 0.08), mat, sides=10, rings=18, tip_color=(0.45, 0.30, 0.22)))
    # the grin, ear to ear, and rows of needles in it
    for s in (-1, 1):
        parts.append(tube("grin", [(0, 1.405, 1.492), (s * 0.075, 1.375, 1.495), (s * 0.130, 1.29, 1.515), (s * 0.165, 1.20, 1.548)],
                          [0.008, 0.016, 0.012, 0.004], LIP, mat, sides=7))
    for i in range(-7, 8):
        t = i / 7.0
        x = t * 0.135
        y = 1.400 - t * t * 0.13
        long = 0.075 if abs(i) == 4 else 0.040 + 0.006 * (i % 2)
        parts.append(tube("tooth", [(x, y, 1.492 + t * t * 0.02), (x, y + 0.008, 1.492 + t * t * 0.02 - long)], [0.011, 0.0008], TOOTH, mat, sides=5))
        parts.append(tube("tooth2", [(x * 0.82, y - 0.04, 1.490), (x * 0.82, y - 0.038, 1.455)], [0.008, 0.0008], TOOTH, mat, sides=4))
        jaw_parts.append(tube("tooth", [(x * 0.94, y - 0.018, 1.392 + t * t * 0.045), (x * 0.94, y - 0.012, 1.392 + t * t * 0.045 + long * 0.85)],
                              [0.010, 0.0008], TOOTH, mat, sides=5))
    jaw_clay = [Blob((0, 1.20, 1.43), (0, 1.36, 1.375), 0.095, 0.058, FACE, "jaw", (1.3, 1, 0.62)),
                Blob((0, 1.34, 1.36), (0, 1.385, 1.335), 0.048, 0.034, FACE_DARK, "jaw", (1.0, 1, 0.9))]
    jaw = skin("jawskin", jaw_clay, mat, voxel=0.012, smooth=4, tris=900)
    paint(jaw, jaw_clay, shade=lambda p, n, c: mix(c, MAW, max(0.0, n.z - 0.35) * 1.6))
    jaw_parts.append(jaw)
    jaw_parts.append(tube("tongue", [(0, 1.22, 1.44), (0, 1.34, 1.40), (0, 1.43, 1.35), (0, 1.47, 1.27)], [0.028, 0.034, 0.022, 0.004],
                          (0.55, 0.05, 0.10), mat, sides=8, flat=0.35))
    parts.append(ball("throat", (0, 1.25, 1.46), 0.10, (0.08, 0.0, 0.0), mat, (1.2, 1.1, 0.55)))
    hinge = V((0, 1.14, 1.49))
    drop = Matrix.Translation(hinge) @ Matrix.Rotation(-0.24, 4, "X") @ Matrix.Translation(-hinge)
    for o in jaw_parts:
        o.data.transform(drop)
    claws = {}
    for s, side in ((-1, "l"), (1, "r")):
        for front, y, x0, step in (("fl", 0.93, 0.44, 0.105), ("hl", -0.48, 0.37, 0.085)):
            claws["%s_%s_paw" % (front, side)] = join([
                tube("claw", [(s * x0 + (k - 1.5) * step, y, 0.06), (s * x0 + (k - 1.5) * step * 1.08, y + 0.08, 0.055),
                              (s * x0 + (k - 1.5) * step * 1.1, y + 0.13, 0.008)], [0.022, 0.015, 0.001], CLAW, mat, sides=6) for k in range(4)], "claws")
    return join(parts, "face"), join(jaw_parts, "jawparts"), claws


def quills(mat, hair, body):
    """A crest of black quills, red at the points, from the brow down the neck and along the back."""
    rnd = random.Random(9)
    spikes = []
    for i in range(150):  # the ruff: around the back of the head
        a = rnd.uniform(-0.55, math.pi + 0.55)
        back = rnd.random()
        out = V((math.cos(a), 0, math.sin(a)))
        root = V((out.x * (0.17 + back * 0.06), 1.12 - back * 0.30, 1.66 - back * 0.14 + out.z * (0.17 + back * 0.08)))
        d = (out * 0.75 + V((0, -1.0, 0.12))).normalized()
        ln = rnd.uniform(0.26, 0.46) * (1.35 if out.z > 0.6 else 1.0)
        spikes.append(tube("quill", [root, root + d * ln * 0.55 + out * ln * 0.10, root + d * ln + out * ln * 0.06],
                           [0.024, 0.014, 0.001], QUILL, mat, sides=4, rings=5, tip_color=QUILL_TIP))
    for i in range(34):  # and the ridge down the back
        t = i / 33
        y = 0.62 - t * 1.30
        z = 1.47 - 0.10 * math.sin(math.pi * t) - 0.06 * t
        x = rnd.uniform(-0.05, 0.05)
        ln = (0.34 - 0.20 * t) * rnd.uniform(0.8, 1.2)
        root = V((x, y, z - 0.03))
        spikes.append(tube("quill", [root, root + V((x * 0.8, -ln * 0.45, ln * 0.7)), root + V((x * 1.6, -ln * 1.0, ln * 0.82))],
                           [0.022, 0.013, 0.001], QUILL, mat, sides=4, rings=5, tip_color=QUILL_TIP))
    return join(spikes, "quills")


def wing(s, mat, skin_mat):
    """One wing, half raised: an arm, a wrist, long fingers and the torn membrane between them."""
    root, elbow, wrist = V((s * 0.22, 0.20, 1.40)), V((s * 0.95, -0.02, 2.14)), V((s * 1.62, 0.02, 2.62))
    fingers = [V((s * 2.72, -0.42, 2.50)), V((s * 2.42, -0.78, 1.82)), V((s * 1.78, -0.92, 1.42)), V((s * 0.98, -0.82, 1.24))]
    spars = [tube("arm", [root, elbow], [0.085, 0.052], SPAR, mat, sides=8),
             tube("forearm", [elbow, wrist], [0.052, 0.040], SPAR, mat, sides=8),
             tube("thumb", [wrist, wrist + V((s * 0.04, 0.16, 0.14)), wrist + V((s * 0.02, 0.26, 0.05))], [0.028, 0.018, 0.001], TOOTH, mat, sides=6)]
    lines = []
    for tip in fingers:
        mid = wrist.lerp(tip, 0.5) + V((0, 0.05, 0.10))
        lines.append([wrist, mid, tip])
        spars.append(tube("finger", [wrist, mid, tip], [0.032, 0.018, 0.003], SPAR, mat, sides=6, rings=9))
        spars.append(tube("hook", [tip, tip + (tip - mid).normalized() * 0.07 + V((0, 0, -0.04))], [0.010, 0.001], TOOTH, mat, sides=4))
    lines.append([elbow, elbow.lerp(V((s * 0.45, -0.55, 1.20)), 0.5), V((s * 0.45, -0.55, 1.20))])
    bm = bmesh.new()
    cols = []
    rnd = random.Random(3 + s)

    def sheet(a, b, scallop, nu=10, nv=8):
        pa, pb = spline(a, nu + 1), spline(b, nu + 1)
        grid = []
        for i in range(nu + 1):
            u = i / nu
            row = []
            for j in range(nv + 1):
                v = j / nv
                k = u * (1.0 - scallop * math.sin(math.pi * v) * u ** 3)  # the trailing edge bites in between fingers
                at = k * nu
                i0 = min(int(at), nu - 1)
                p = pa[i0].lerp(pa[i0 + 1], at - i0).lerp(pb[i0].lerp(pb[i0 + 1], at - i0), v)
                p += V((0, 0, -0.07 * math.sin(math.pi * v) * u))  # slack between the bones
                row.append(bm.verts.new(p))
                vein = 0.5 + 0.5 * math.sin(v * 17 + u * 5 + rnd.random())
                c = mix(MEMBRANE, MEMBRANE_EDGE, min(1.0, u ** 2.2 + 0.25 * vein * u + (0.35 if j in (0, nv) else 0.0)))
                cols.append(c)
            grid.append(row)
        for i in range(nu):
            for j in range(nv):
                q = [grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]]
                if i == 0:
                    if a[0] == b[0]:
                        q = [grid[0][0], grid[1][j], grid[1][j + 1]]
                        if len(set(q)) < 3:
                            continue
                try:
                    bm.faces.new(q)
                except ValueError:
                    pass

    for i in range(len(lines) - 2):
        sheet(lines[i], lines[i + 1], 0.30)
    # between the last finger, the elbow and the flank
    sheet(lines[3], [wrist, elbow, V((s * 0.45, -0.55, 1.20))], 0.18)
    sheet([elbow, lines[4][1], lines[4][2]], [elbow, root.lerp(elbow, 0.4), root], 0.10)
    loose = [v for v in bm.verts if not v.link_faces]
    keep = [i for i, v in enumerate(bm.verts) if v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    cols = [cols[i] for i in keep]
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    membrane = new_object("membrane", bm, skin_mat)
    set_colors(membrane, cols)
    return join([membrane] + spars, "wing")


def weigh_wing(ob, side, s):
    g1, g2 = ob.vertex_groups.new(name="wing_%s1" % side), ob.vertex_groups.new(name="wing_%s2" % side)
    body = ob.vertex_groups.new(name="chest")
    for v in ob.data.vertices:
        x = v.co.x * s
        out = max(0.0, min(1.0, (x - 0.75) / 0.45))
        held = max(0.0, min(1.0, (0.55 - x) / 0.33)) * (1.0 if v.co.z < 1.55 else 0.0)  # the flank edge stays put
        g2.add([v.index], out * (1 - held), "REPLACE")
        g1.add([v.index], (1 - out) * (1 - held), "REPLACE")
        body.add([v.index], held, "REPLACE")


def tail(mat, glow):
    """Armoured segments arched over the back, a swollen bulb, and the sting hanging over the head."""
    segs = []
    path = spline(TAIL, 121)
    for i in range(6):
        for k in range(2):  # two plates to each bone
            a, b = path[i * 20 + k * 10], path[i * 20 + k * 10 + 10]
            d = (b - a)
            r = 0.150 - 0.008 * (i * 2 + k) * 0.55
            plate = [a - d * 0.10, a + d * 0.22, a + d * 0.80, b + d * 0.06]
            parts = [tube("plate", plate, [r * 0.55, r * 1.12, r * 0.86, r * 0.45], lambda t, ang: mix(CHITIN, CHITIN_EDGE, max(0.0, 1.0 - abs(t - 0.28) * 4.0)),
                          mat, sides=12, rings=9)]
            out = V((0, -1, 0)) if i < 2 else V((0, 0, 1))
            n = (out - d.normalized() * out.dot(d.normalized())).normalized()
            at = a + d * 0.35 + n * r * 0.9
            parts.append(tube("barb", [at, at + n * 0.11 - d.normalized() * 0.07], [0.028, 0.001], QUILL, mat, sides=5))
            seg = join(parts, "seg")
            weigh_one(seg, "tail%d" % (i + 1))
            segs.append(seg)
    top = V(TAIL[6])
    d = (STING_TIP - top).normalized()
    bulb = [ball("bulb", top + d * 0.13, 0.19, CHITIN_EDGE, mat, (1.0, 1.15, 0.95)),
            tube("sting", [top + d * 0.24, top + d * 0.48 + V((0, 0.14, 0.02)), STING_TIP + V((0, 0.04, 0.08)), STING_TIP + V((0, -0.05, -0.16))],
                 [0.095, 0.060, 0.030, 0.001], (0.10, 0.05, 0.04), mat, sides=10, rings=16),
            ball("venom", STING_TIP + V((0, -0.05, -0.20)), 0.034, VENOM, glow, (0.8, 0.8, 1.4), 2)]
    for s in (-1, 1):
        bulb.append(ball("sac", top + d * 0.14 + V((s * 0.14, 0.02, 0)), 0.065, VENOM, glow, (0.6, 1.2, 0.9)))
    rnd = random.Random(4)
    for i in range(22):  # the spines it throws
        a = rnd.uniform(0, 2 * math.pi)
        out = V((math.cos(a), -0.5, math.sin(a))).normalized()
        root = top + d * rnd.uniform(0.02, 0.2) + out * 0.14
        bulb.append(tube("dart", [root, root + out * rnd.uniform(0.14, 0.26)], [0.018, 0.001], QUILL, mat, sides=4, tip_color=(0.9, 0.8, 0.6)))
    sting = join(bulb, "stinger")
    weigh_one(sting, "sting")
    return segs + [sting]


def stalk(ob, rig):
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
    mat = material("hide", 0.72)
    hair = material("quill", 0.55)
    thin = material("membrane", 0.6)
    thin.use_backface_culling = False
    glow = material("eyes", 0.4, emit=(0.6, 0.9, 1.0))
    venom = material("venom", 0.3, emit=VENOM)
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.020, smooth=5, tris=16000)
    paint(body, clay, shade=stripes)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.011, smooth=4, tris=5000)
    paint(head, hclay, shade=head_shade, sharp=0.02, grain=0.03)
    face_ob, jaw_ob, claws = face(mat, glow)
    quill_ob = quills(hair, hair, body)
    wings = [wing(s, mat, thin) for s in (-1, 1)]
    tail_obs = tail(mat, venom)
    bake_occlusion([body, head, face_ob, jaw_ob, quill_ob] + wings + tail_obs)

    rig = skeleton(BONES)
    weigh_by_blobs(body, clay, sharp=0.06)
    weigh_one(head, "head")
    weigh_one(face_ob, "head")
    weigh_one(jaw_ob, "jaw")
    weigh_by_blobs(quill_ob, [b for b in clay if b.bone in ("neck", "chest", "spine", "hips")] + [Blob((0, 1.1, 1.7), (0, 1.15, 1.7), 0.2, 0.2, QUILL, "head")], sharp=0.05)
    for ob, side, s in zip(wings, ("l", "r"), (-1, 1)):
        weigh_wing(ob, side, s)
    for ob in (head, face_ob, jaw_ob):  # the man's face, a little larger than life
        for v in ob.data.vertices:
            v.co = HEAD_FROM + (v.co - HEAD_FROM) * 1.2
    pieces = [body, head, face_ob, jaw_ob, quill_ob] + wings + tail_obs
    for name, ob in claws.items():
        weigh_one(ob, name)
        pieces.append(ob)
    near = join(pieces, "near")
    stalk(near, rig)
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
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_manticore.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
