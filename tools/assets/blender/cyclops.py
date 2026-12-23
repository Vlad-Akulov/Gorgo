"""The cyclops: a hunched giant of scarred grey muscle, one burning eye, tusks, and the trophies of those he has eaten.
    python tools/assets/blender/cyclops.py      # writes assets/models/monster_cyclops.glb and monster_cyclops_rock.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

SKIN, SKIN_DARK, BELLY, SCAR = (0.43, 0.49, 0.52), (0.21, 0.25, 0.30), (0.58, 0.58, 0.54), (0.72, 0.46, 0.44)
LIP, MAW = (0.24, 0.12, 0.13), (0.24, 0.02, 0.02)
LEATHER, LEATHER_DARK = (0.34, 0.19, 0.09), (0.13, 0.07, 0.04)
BONE_W, HORN, IRON = (0.88, 0.83, 0.68), (0.30, 0.22, 0.15), (0.20, 0.20, 0.22)
STONE, STONE_DARK = (0.48, 0.46, 0.43), (0.24, 0.23, 0.22)
FRAME, HEAD_AT = 1.75, (0, 1.0, 3.4)  # for render.py
HEAD_FROM_CAM = (1.7, 3.6, 0.3)
CENTER = 2.2
HEAD_FROM = V((0, 0.62, 3.34))

BONES = [("root", (0, 0, 0), None), ("hips", (0, 0, 1.75), "root"), ("spine", (0, 0.02, 2.15), "hips"),
         ("chest", (0, 0.05, 2.75), "spine"), ("neck", (0, 0.42, 3.28), "chest"), ("head", (0, 0.68, 3.42), "neck"),
         ("jaw", (0, 0.82, 3.28), "head")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("arm_%s" % side, (s * 1.08, 0.08, 3.18), "chest"), ("fore_%s" % side, (s * 1.52, -0.04, 2.27), "arm_%s" % side),
              ("hand_%s" % side, (s * 1.62, 0.36, 1.32), "fore_%s" % side),
              ("leg_%s_up" % side, (s * 0.46, 0, 1.70), "hips"), ("leg_%s_lo" % side, (s * 0.64, 0.18, 0.98), "leg_%s_up" % side),
              ("leg_%s_paw" % side, (s * 0.62, -0.02, 0.30), "leg_%s_lo" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=SKIN, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, 0.02, 1.70), (0, 0.10, 2.15), 0.48, 0.50, "hips", SKIN, (1.15, 0.9, 1))
    add((0, 0.14, 2.10), (0, 0.16, 2.45), 0.52, 0.55, "spine", BELLY, (1.1, 0.92, 1))                 # the gut
    add((0, 0.00, 2.70), (0, 0.00, 3.05), 0.66, 0.70, "chest", SKIN, (1.35, 0.82, 1))
    add((0, -0.22, 3.02), (0, 0.00, 3.52), 0.58, 0.34, "chest", SKIN_DARK, (1.35, 1, 1))              # the hump of the shoulders
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.14, 0.44, 2.90), (s * 0.62, 0.30, 3.05), 0.30, 0.28, "chest")                      # slab of a breast
        add((s * 0.55, -0.05, 3.30), (s * 1.08, 0.05, 3.22), 0.44, 0.46, "chest")                     # shoulder
        add((s * 1.14, 0.08, 3.14), (s * 1.50, -0.02, 2.36), 0.40, 0.25, "arm_%s" % side)
        add((s * 1.30, 0.14, 2.82), (s * 1.40, 0.10, 2.58), 0.30, 0.26, "arm_%s" % side)              # biceps
        add((s * 1.53, -0.02, 2.22), (s * 1.62, 0.33, 1.40), 0.27, 0.22, "fore_%s" % side)
        add((s * 1.55, 0.06, 2.02), (s * 1.57, 0.14, 1.85), 0.34, 0.31, "fore_%s" % side)             # forearm, thicker than the arm
        add((s * 1.62, 0.40, 1.22), (s * 1.62, 0.52, 0.98), 0.30, 0.32, "hand_%s" % side, SKIN, (1.05, 1, 1))
        for k in range(4):  # knuckles and fingers
            x = s * 1.62 + (k - 1.5) * 0.16
            add((x, 0.72, 1.06), (x, 0.74, 0.78), 0.10, 0.082, "hand_%s" % side, SKIN)
        add((s * 1.36, 0.60, 1.14), (s * 1.34, 0.72, 0.92), 0.11, 0.08, "hand_%s" % side)             # thumb
        up, lo, paw = "leg_%s_up" % side, "leg_%s_lo" % side, "leg_%s_paw" % side
        add((s * 0.44, 0.00, 1.66), (s * 0.63, 0.18, 1.04), 0.38, 0.27, up)
        add((s * 0.64, 0.16, 0.96), (s * 0.62, -0.02, 0.36), 0.27, 0.17, lo)
        add((s * 0.66, 0.02, 0.78), (s * 0.64, -0.02, 0.60), 0.25, 0.22, lo)                          # calf
        add((s * 0.62, -0.04, 0.20), (s * 0.66, 0.36, 0.15), 0.21, 0.19, paw, SKIN, (1.25, 1, 0.72))
        for k in range(3):
            x = s * 0.66 + (k - 1) * 0.17
            add((x, 0.52, 0.11), (x, 0.66, 0.09), 0.095, 0.072, paw, SKIN_DARK)
    add((0, 0.05, 3.28), (0, 0.55, 3.38), 0.42, 0.32, "neck", SKIN, (1.2, 1, 1))                      # no neck to speak of
    return c


def shade(p, n, c):
    c = mix(c, SKIN_DARK, max(0.0, min(1.0, (-n.y - 0.1) * 1.2)) * 0.6 if p.z > 2.0 else 0.0)
    mott = noise.noise(p * 2.6)
    c = mix(c, SKIN_DARK, max(0.0, mott - 0.25) * 0.9)
    for a, b, w in (((-0.75, 0.75, 3.20), (0.05, 0.75, 2.62), 0.030), ((0.45, 0.72, 2.45), (0.15, 0.75, 2.20), 0.024),
                    ((1.25, 0.45, 2.95), (1.55, 0.30, 2.55), 0.024), ((-1.60, 0.30, 2.05), (-1.75, 0.45, 1.75), 0.022)):
        a, b = V(a), V(b)
        ab = b - a
        t = max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
        d = (V((p.x, a.y + ab.y * t, p.z)) - (a + ab * t)).length
        if d < w and p.y > 0.0:
            c = mix(c, SCAR, 0.85 * (1.0 - d / w))  # old wounds
    if p.z < 1.0 and abs(p.x) > 1.2:
        c = mix(c, (0.50, 0.30, 0.30), min(1.0, (1.0 - p.z) * 3))  # raw knuckles
    return c


def head_clay():
    c = []

    def add(a, b, ra, rb, color=SKIN, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 0.66, 3.50), (0, 0.82, 3.56), 0.42, 0.40, SKIN, (1.1, 1, 1))
    add((-0.34, 0.94, 3.76), (0, 1.17, 3.68), 0.11, 0.15, SKIN_DARK)     # one great brow, drawn down to the middle
    add((0.34, 0.94, 3.76), (0, 1.17, 3.68), 0.11, 0.15, SKIN_DARK)
    for s in (-1, 1):
        add((s * 0.30, 0.98, 3.36), (s * 0.24, 1.08, 3.28), 0.17, 0.13)  # cheekbones
        add((s * 0.07, 1.20, 3.30), (s * 0.09, 1.23, 3.27), 0.075, 0.065)  # a smashed nose
    add((0, 1.13, 3.40), (0, 1.20, 3.31), 0.085, 0.09)
    add((-0.26, 1.02, 3.20), (0.26, 1.02, 3.20), 0.10, 0.10)             # upper lip
    return c


def head_shade(p, n, c):
    d = (p - V((0, 1.16, 3.51))).length
    c = mix(c, (0.13, 0.06, 0.08), max(0.0, min(1.0, (0.30 - d) * 9)))
    if p.z < 3.22 and p.y > 0.95:
        c = mix(c, LIP, min(1.0, (3.22 - p.z) * 14))
    return c


def face(mat, glow):
    parts, jaw_parts = [], []
    eye_at = V((0, 1.13, 3.50))
    parts.append(ball("eyewhite", eye_at, 0.185, (1.0, 0.82, 0.35), mat, (1.15, 0.85, 0.82)))
    parts.append(ball("iris", eye_at + V((0, 0.145, -0.005)), 0.088, (1.0, 0.22, 0.02), glow, (1, 0.35, 1)))
    parts.append(ball("pupil", eye_at + V((0, 0.178, -0.005)), 0.045, (0.02, 0.0, 0.0), mat, (0.34, 0.3, 1.3), 2))
    parts.append(tube("lid", [(-0.25, 1.17, 3.52), (-0.11, 1.30, 3.62), (0.04, 1.31, 3.57), (0.25, 1.18, 3.55)],
                      [0.02, 0.055, 0.055, 0.02], SKIN_DARK, mat, sides=8))
    parts.append(tube("lidlow", [(-0.23, 1.17, 3.46), (0, 1.30, 3.36), (0.23, 1.17, 3.46)], [0.015, 0.033, 0.015], SKIN_DARK, mat, sides=7))
    for s in (-1, 1):
        parts.append(ball("nostril", (s * 0.075, 1.29, 3.275), 0.032, (0.05, 0.01, 0.01), mat, (1.1, 0.7, 0.8), 2))
        parts.append(tube("ear", [(s * 0.44, 0.70, 3.50), (s * 0.66, 0.60, 3.62), (s * 0.80, 0.45, 3.82)], [0.12, 0.08, 0.004],
                          SKIN, mat, sides=8, flat=0.3, tip_color=SKIN_DARK))
        parts.append(tube("earring", [(s * 0.62, 0.62, 3.50), (s * 0.70, 0.60, 3.40), (s * 0.66, 0.63, 3.30), (s * 0.58, 0.65, 3.40),
                                      (s * 0.62, 0.62, 3.50)], [0.022, 0.022], (0.72, 0.52, 0.14), mat, sides=6))
        # tusks from the underjaw, up past the lip
        jaw_parts.append(tube("tusk", [(s * 0.23, 1.14, 3.02), (s * 0.33, 1.34, 3.13), (s * 0.34, 1.36, 3.34), (s * 0.31, 1.30, 3.48)],
                              [0.075, 0.056, 0.032, 0.002], BONE_W, mat, sides=9, rings=14))
    rnd = random.Random(2)
    for i in range(-4, 5):
        x = i * 0.055 + rnd.uniform(-0.01, 0.01)
        y = 1.14 - abs(x) * 0.35
        parts.append(tube("tooth", [(x, y, 3.17), (x + rnd.uniform(-0.01, 0.01), y + 0.01, 3.17 - rnd.uniform(0.05, 0.11))],
                          [0.028, 0.004], (0.82, 0.74, 0.52), mat, sides=6))
        jaw_parts.append(tube("tooth", [(x * 0.95, y, 2.99), (x * 0.95, y + 0.01, 2.99 + rnd.uniform(0.05, 0.11))],
                              [0.026, 0.004], (0.82, 0.74, 0.52), mat, sides=6))
    jaw_clay = [Blob((-0.24, 0.98, 2.98), (0.24, 0.98, 2.98), 0.14, 0.14, SKIN, "jaw"),
                Blob((0, 0.80, 3.08), (0, 1.08, 2.93), 0.24, 0.17, SKIN, "jaw", (1.35, 1, 0.75))]
    jaw = skin("jawskin", jaw_clay, mat, voxel=0.025, smooth=4, tris=1400)
    paint(jaw, jaw_clay, shade=lambda p, n, c: mix(c, MAW, max(0.0, n.z - 0.3) * 1.6))
    jaw_parts.append(jaw)
    parts.append(ball("throat", (0, 0.95, 3.12), 0.2, (0.09, 0.0, 0.0), mat, (1.4, 1.0, 0.55)))
    parts.append(tube("horn", [(0, 0.98, 3.84), (0, 1.16, 4.08), (0, 1.14, 4.34), (0, 0.98, 4.50)], [0.13, 0.09, 0.05, 0.002],
                      HORN, mat, sides=10, rings=16, tip_color=BONE_W))
    for i in range(46):  # a greasy black thatch down the back of the skull
        a = rnd.uniform(-0.1, math.pi + 0.1)
        root = V((math.cos(a) * 0.41, rnd.uniform(0.36, 0.74), 3.52 + math.sin(a) * rnd.uniform(0.33, 0.41)))
        ln = rnd.uniform(0.2, 0.95)
        parts.append(tube("hair", [root, root + V((root.x * 0.25 + rnd.uniform(-0.12, 0.12), -ln * 0.5, rnd.uniform(-0.04, 0.14))), root + V((root.x * 0.35, -ln * 0.78, -ln * 0.45))],
                          [0.035, 0.022, 0.002], (0.07, 0.05, 0.05), mat, sides=4, flat=0.4, rings=5))
    hinge = V((0, 0.82, 3.20))
    drop = Matrix.Translation(hinge) @ Matrix.Rotation(-0.20, 4, "X") @ Matrix.Translation(-hinge)
    for o in jaw_parts:  # the jaw hangs open
        o.data.transform(drop)
    return join(parts, "face"), join(jaw_parts, "jawparts")


def skull(at, size, mat):
    at = V(at)
    out = [ball("skull", at, 0.13 * size, BONE_W, mat, (1, 0.9, 1.05)),
           ball("snout", at + V((0, 0.05, -0.09)) * size, 0.07 * size, BONE_W, mat, (1.1, 1, 0.8))]
    for s in (-1, 1):
        out.append(ball("socket", at + V((s * 0.052, 0.105, -0.005)) * size, 0.036 * size, (0.05, 0.03, 0.02), mat, (1, 0.6, 1), 2))
    return out


def gear(mat):
    """A kilt of ragged hides on a rope belt, skulls hung from it, a strap across the chest, and broken irons."""
    rnd = random.Random(6)
    hips, chest, wrists = [], [], {}
    ring = []
    for i in range(25):
        a = 2 * math.pi * i / 24
        ring.append((math.cos(a) * 0.66, math.sin(a) * 0.55 + 0.08, 1.93 + 0.05 * math.sin(a * 2)))
    hips.append(tube("belt", ring, [0.09, 0.09], LEATHER_DARK, mat, sides=8, rings=60))
    for i in range(26):
        a = 2 * math.pi * i / 26 + rnd.uniform(-0.08, 0.08)
        top = V((math.cos(a) * 0.66, math.sin(a) * 0.55 + 0.08, 1.92))
        out = V((math.cos(a), math.sin(a), 0))
        ln = rnd.uniform(0.55, 0.95)
        hips.append(tube("hide", [top, top + out * 0.13 + V((0, 0, -ln * 0.5)), top + out * 0.17 + V((0, 0, -ln))],
                         [0.13, 0.12, rnd.uniform(0.01, 0.05)], mix(LEATHER, LEATHER_DARK, rnd.random()), mat, sides=6, flat=0.18, rings=6))
    for x, y, z, k in ((-0.42, 0.62, 1.74, 1.1), (0.05, 0.70, 1.70, 0.95), (0.48, 0.58, 1.76, 1.2)):
        hips += skull((x, y, z), k, mat)
    chest.append(tube("strap", [(-0.82, 0.30, 3.50), (-0.45, 0.66, 3.12), (0.05, 0.76, 2.65), (0.48, 0.66, 2.25), (0.66, 0.30, 2.00)],
                      [0.085, 0.085], LEATHER_DARK, mat, sides=8, flat=0.5, rings=24))
    chest += skull((-0.32, 0.82, 2.92), 1.0, mat)
    for i in range(9):  # spurs of horn down the hump
        t = i / 8
        root = V((0, -0.55 - 0.08 * math.sin(math.pi * t), 3.62 - t * 1.05))
        chest.append(tube("spur", [root + V((0, 0.14, -0.04)), root + V((0, -0.12, 0.08)), root + V((0, -0.24, 0.02))],
                          [0.085 - t * 0.03, 0.045, 0.002], HORN, mat, sides=7))
    for s, side in ((-1, "l"), (1, "r")):
        cuff = []
        mid = V((s * 1.615, 0.30, 1.47))
        axis = (V((s * 1.62, 0.34, 1.35)) - V((s * 1.53, -0.02, 2.22))).normalized()
        u = axis.cross(V((1, 0, 0))).normalized()
        w = axis.cross(u).normalized()
        cuff.append(tube("cuff", [mid + (u * math.cos(a) + w * math.sin(a)) * 0.27 for a in [2 * math.pi * i / 16 for i in range(17)]],
                         [0.07, 0.07], IRON, mat, sides=8, rings=36))
        start = mid + V((s * 0.27, 0, -0.04))
        for k in range(5 if s < 0 else 3):  # the chain that could not hold him
            c = start + V((s * 0.012 * k, 0, -0.13 * k - 0.06))
            flat_x = V((1, 0, 0)) if k % 2 else V((0, 1, 0))
            cuff.append(tube("link", [c + flat_x * math.cos(a) * 0.055 + V((0, 0, math.sin(a) * 0.09)) for a in [2 * math.pi * i / 10 for i in range(11)]],
                             [0.022, 0.022], IRON, mat, sides=6, rings=20))
        wrists[side] = join(cuff, "cuff")
    claws = {}
    for s, side in ((-1, "l"), (1, "r")):
        claws["hand_%s" % side] = join([tube("nail", [(s * 1.62 + (k - 1.5) * 0.16, 0.76, 0.80), (s * 1.62 + (k - 1.5) * 0.17, 0.82, 0.66)],
                                             [0.05, 0.004], HORN, mat, sides=6) for k in range(4)], "nails")
        claws["leg_%s_paw" % side] = join([tube("nail", [(s * 0.66 + (k - 1) * 0.17, 0.68, 0.10), (s * 0.66 + (k - 1) * 0.18, 0.84, 0.03)],
                                                [0.052, 0.004], HORN, mat, sides=6) for k in range(3)], "nails")
    return join(hips, "hipgear"), join(chest, "chestgear"), wrists, claws


def build():
    reset()
    mat = material("hide", 0.8)
    glow = material("eyes", 0.3, emit=(1.0, 0.25, 0.02))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.038, smooth=5, tris=18000)
    paint(body, clay, shade=shade)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.022, smooth=4, tris=4500)
    paint(head, hclay, shade=head_shade)
    face_ob, jaw_ob = face(mat, glow)
    hips_ob, chest_ob, wrists, claws = gear(mat)
    bake_occlusion([body, head, face_ob, jaw_ob, hips_ob, chest_ob], reach=0.7)

    rig = skeleton(BONES)
    weigh_by_blobs(body, clay, sharp=0.09)
    weigh_one(head, "head")
    weigh_one(face_ob, "head")
    weigh_one(jaw_ob, "jaw")
    weigh_one(hips_ob, "hips")
    weigh_one(chest_ob, "chest")
    for ob in (head, face_ob, jaw_ob):
        for v in ob.data.vertices:
            v.co = HEAD_FROM + (v.co - HEAD_FROM) * 1.14
    pieces = [body, head, face_ob, jaw_ob, hips_ob, chest_ob]
    for side, ob in wrists.items():
        weigh_one(ob, "fore_%s" % side)
        pieces.append(ob)
    for name, ob in claws.items():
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


def boulder():
    """The rock he bowls, about its own middle: 0.85 m, as the server's is wide."""
    reset()
    mat = material("stone", 0.95)
    rnd = random.Random(8)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=4, radius=0.85)
    for v in bm.verts:
        v.co *= 1.0 + 0.22 * noise.noise(v.co * 1.7) + 0.10 * noise.noise(v.co * 4.3)
    ob = new_object("rock", bm, mat)
    for p in ob.data.polygons:
        p.use_smooth = False
    set_colors(ob, [mix(STONE, STONE_DARK, max(0.0, min(1.0, 0.45 + noise.noise(v.co * 2.6) * 1.2 + rnd.uniform(-0.15, 0.15)))) for v in ob.data.vertices])
    bake_occlusion([ob])
    return ob


if __name__ == "__main__":
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models")
    for make, name in ((build, "monster_cyclops"), (boulder, "monster_cyclops_rock")):
        make()
        out = os.path.normpath(os.path.join(here, name + ".glb"))
        export(out)
        print("wrote", out, os.path.getsize(out) // 1024, "KB")
