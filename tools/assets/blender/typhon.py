"""Typhon, the Gods' Giant: a storm-dark man from the waist up, two serpents for legs, ragged wings and a mane of
snakes; and the little runners he throws.
    python tools/assets/blender/typhon.py      # writes assets/models/monster_typhon.glb and monster_brood.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403

SKIN, SKIN_DARK, BELLY = (0.25, 0.23, 0.33), (0.11, 0.10, 0.18), (0.46, 0.40, 0.42)
SCALE, SCALE_DARK, SCALE_BELLY = (0.16, 0.27, 0.22), (0.06, 0.11, 0.11), (0.58, 0.52, 0.30)
MEMBRANE, BONE_W, MAW = (0.20, 0.09, 0.17), (0.86, 0.80, 0.64), (0.50, 0.04, 0.03)
EYE = (1.0, 0.55, 0.05)
FRAME, CENTER = 4.6, 6.0  # for render.py
HEAD_AT, HEAD_FROM_CAM = (0, 1.0, 10.4), (3.5, 9.0, 0.6)
SNAKES = 14      # the long necks that writhe on their own
STUBS = 26       # short heads crowding the shoulders, so that they read as a hundred


def leg_path(s):
    """One serpent leg: down from the hip, out along the ground, its tail curling up behind."""
    return [(s * 0.9, 0.0, 4.9), (s * 2.7, 0.3, 3.5), (s * 1.6, 1.5, 1.8), (s * 3.3, 1.5, 0.65),
            (s * 4.7, -0.5, 0.55), (s * 3.3, -2.8, 0.55), (s * 1.2, -3.0, 1.9)]


LEG_R = [1.05, 0.95, 0.80, 0.62, 0.45, 0.30, 0.06]
BONES = [("root", (0, 0, 0), None), ("hips", (0, 0, 4.9), "root"), ("spine", (0, 0.05, 5.9), "hips"),
         ("chest", (0, 0.1, 7.3), "spine"), ("neck", (0, 0.4, 9.0), "chest"), ("head", (0, 0.65, 9.9), "neck"),
         ("jaw", (0, 0.9, 9.75), "head")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("arm_%s" % side, (s * 2.1, 0.0, 8.5), "chest"), ("fore_%s" % side, (s * 3.3, -0.1, 6.7), "arm_%s" % side),
              ("hand_%s" % side, (s * 3.6, 0.9, 5.0), "fore_%s" % side),
              ("wing_%s" % side, (s * 1.0, -0.9, 8.4), "chest")]
    for i in range(6):
        BONES.append(("leg_%s%d" % (side, i), leg_path(s)[i], "hips" if i == 0 else "leg_%s%d" % (side, i - 1)))


def snake_path(k):
    """The k-th long snake: fanned over the shoulders and behind the head, heads forward."""
    u = k / (SNAKES - 1) * 2.0 - 1.0  # -1 .. 1, left to right
    rnd = random.Random(40 + k)
    high = k % 2
    a = (u * 1.9, -0.55, 8.5 + 0.7 * (1 - abs(u)))
    m = (u * (3.4 + 0.8 * high), -0.9, 9.4 + 1.9 * (1 - u * u) + 0.9 * high + rnd.uniform(-0.3, 0.3))
    t = (u * (3.9 + 1.1 * high) + rnd.uniform(-0.3, 0.3), 0.7 + rnd.uniform(-0.3, 0.6), m[2] + rnd.uniform(-0.3, 0.7))
    return [V(a), V(m), V(t)]


for k in range(SNAKES):
    p = snake_path(k)
    BONES += [("s%da" % k, tuple(p[0]), "chest"), ("s%db" % k, tuple(p[1]), "s%da" % k)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=SKIN, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, 0.0, 4.7), (0, 0.1, 5.7), 1.15, 1.05, "hips", SCALE, (1.2, 0.9, 1))
    add((0, 0.2, 5.6), (0, 0.25, 6.6), 1.0, 1.15, "spine", BELLY, (1.1, 0.85, 1))
    add((0, 0.05, 7.2), (0, 0.05, 8.1), 1.45, 1.55, "chest", SKIN, (1.35, 0.75, 1))
    add((0, -0.4, 8.0), (0, -0.1, 8.9), 1.3, 0.7, "chest", SKIN_DARK, (1.45, 1, 1))
    for s, side in ((-1, "l"), (1, "r")):
        add((s * 0.35, 0.85, 7.75), (s * 1.25, 0.6, 8.0), 0.62, 0.55, "chest")
        add((s * 1.3, -0.1, 8.6), (s * 2.2, 0.0, 8.5), 0.95, 0.90, "chest")
        add((s * 2.2, 0.0, 8.4), (s * 3.25, -0.1, 6.8), 0.80, 0.50, "arm_%s" % side)
        add((s * 2.7, 0.15, 7.7), (s * 2.95, 0.1, 7.3), 0.66, 0.55, "arm_%s" % side)
        add((s * 3.3, -0.1, 6.6), (s * 3.6, 0.8, 5.2), 0.55, 0.50, "fore_%s" % side)
        add((s * 3.4, 0.1, 6.2), (s * 3.45, 0.3, 5.85), 0.74, 0.66, "fore_%s" % side)
        add((s * 3.6, 0.95, 4.95), (s * 3.6, 1.15, 4.55), 0.58, 0.62, "hand_%s" % side)
        for f in range(4):
            x = s * 3.6 + (f - 1.5) * 0.3
            add((x, 1.55, 4.7), (x, 1.65, 4.1), 0.19, 0.13, "hand_%s" % side, SKIN_DARK)
        pts, radii = leg_path(s), LEG_R
        for i in range(6):
            add(pts[i], pts[i + 1], radii[i], radii[i + 1], "leg_%s%d" % (side, i), SCALE)
    add((0, 0.1, 8.7), (0, 0.6, 9.6), 0.75, 0.55, "neck", SKIN, (1.2, 1, 1))
    add((0, 0.7, 10.0), (0, 1.05, 10.15), 0.82, 0.74, "head", SKIN, (1.05, 1, 1))
    for s in (-1, 1):
        add((s * 0.66, 1.45, 10.55), (0.06 * s, 1.85, 10.32), 0.17, 0.26, "head", SKIN_DARK)   # a heavy brow
        add((s * 0.55, 1.45, 9.95), (s * 0.45, 1.65, 9.80), 0.28, 0.22, "head")
    add((0, 1.75, 10.15), (0, 1.95, 9.9), 0.16, 0.2, "head")
    add((0, 0.9, 9.55), (0, 1.6, 9.2), 0.55, 0.34, "jaw", SKIN_DARK, (1.15, 1, 0.75))
    return c


def shade(p, n, c):
    mott = noise.noise(p * 1.3)
    c = mix(c, SKIN_DARK, max(0.0, mott - 0.15) * 0.9)
    if p.z < 5.2:  # scales in bands down the serpents, a sallow belly under them
        band = math.sin((abs(p.x) + abs(p.y) * 0.9 + p.z * 0.9) * 5.5)
        c = mix(c, SCALE_DARK, max(0.0, band) * 0.95)
        c = mix(c, SCALE_BELLY, max(0.0, -band - 0.6) * 1.8)
        c = mix(c, SCALE_BELLY, max(0.0, -n.z - 0.1) * 0.9 + max(0.0, n.y - 0.6) * 0.6)
    # storm light crawling over him in thin veins
    vein = abs(noise.noise(p * 0.9 + V((7, 3, 1))))
    if vein < 0.035 and p.z > 5.6:
        c = mix(c, (0.45, 0.65, 0.95), 0.8 * (1.0 - vein / 0.035))
    return c


def snake_head(at, d, r, mat, glow, bone, parts):
    """A serpent's head at `at` looking along d: skull, open jaw, two fangs and two burning eyes."""
    d = V(d).normalized()
    x = d.cross(V((0, 0, 1))).normalized()
    up = x.cross(d).normalized()
    bits = [tube("skull", [at - d * r * 0.4, at + d * r * 0.8 + up * r * 0.15, at + d * r * 2.2], [r * 0.9, r * 1.15, r * 0.25], SCALE, mat, sides=8, flat=0.7, rings=7),
            tube("jaw", [at, at + d * r * 0.9 - up * r * 0.75, at + d * r * 1.9 - up * r * 0.95], [r * 0.6, r * 0.55, r * 0.12], SCALE_BELLY, mat, sides=6, flat=0.45, rings=5),
            tube("maw", [at + d * r * 0.2, at + d * r * 1.5 - up * r * 0.45], [r * 0.5, r * 0.15], MAW, mat, sides=6, flat=0.4, rings=3)]
    for s in (-1, 1):
        bits.append(tube("fang", [at + d * r * 1.75 + x * s * r * 0.3 - up * r * 0.05, at + d * r * 1.85 + x * s * r * 0.3 - up * r * 0.75], [r * 0.14, 0.002], BONE_W, mat, sides=5, rings=3))
        bits.append(ball("eye", at + d * r * 0.95 + x * s * r * 0.72 + up * r * 0.45, r * 0.28, EYE, glow, sub=2))
    for b in bits:
        weigh_one(b, bone)
        parts.append(b)


def build():
    reset()
    mat = material("hide", 0.7)
    glow = material("ember", 0.5, emit=EYE)
    blobs = body_clay()
    body = skin("body", blobs, mat, voxel=0.11, smooth=6, tris=16000)
    paint(body, blobs, shade, sharp=0.14, grain=0.05)
    bake_occlusion([body], rays=16, reach=1.4)
    weigh_by_blobs(body, blobs, sharp=0.25)
    parts = [body]

    for k in range(SNAKES):
        a, m, t = snake_path(k)
        neck = tube("snake%d" % k, [a, a.lerp(m, 0.5) + V((0, -0.35, 0.1)), m, m.lerp(t, 0.55) + V((0, 0, 0.3)), t], [0.34, 0.27, 0.22, 0.17, 0.15],
                    lambda u, ang: mix(SCALE_BELLY if math.sin(ang) > 0.75 else SCALE, SCALE_DARK, max(0.0, math.sin(u * 40))), mat, sides=8, rings=18)
        weigh_by_blobs(neck, [Blob(a, m, 0.3, 0.2, SCALE, "s%da" % k), Blob(m, t, 0.2, 0.15, SCALE, "s%db" % k)], sharp=0.2)
        parts.append(neck)
        snake_head(t, (0.12 * (t.x / 4.0), 1.0, -0.25), 0.27, mat, glow, "s%db" % k, parts)

    rnd = random.Random(5)
    for k in range(STUBS):  # crowding the shoulders and the back of the head
        u = k / (STUBS - 1) * 2.0 - 1.0
        base = V((u * 2.3, -0.5 + rnd.uniform(-0.3, 0.5), 8.7 + (1 - abs(u)) * 0.8 + rnd.uniform(-0.2, 0.3)))
        tip = base + V((u * rnd.uniform(0.3, 1.0), rnd.uniform(-0.2, 1.0), rnd.uniform(0.5, 1.5)))
        stub = tube("stub", [base, base.lerp(tip, 0.5) + V((0, -0.3, 0.2)), tip], [0.18, 0.13, 0.10], SCALE, mat, sides=6, rings=7)
        weigh_one(stub, "chest")
        parts.append(stub)
        snake_head(tip, (u * 0.3, 1.0, -0.1), 0.15, mat, glow, "chest", parts)

    for s in (-1, 1):
        side = "l" if s < 0 else "r"
        # the eyes, and horns of black cloud-stone
        for e in [ball("eye", (s * 0.34, 1.82, 10.20), 0.15, EYE, glow, (1.3, 0.8, 0.8))]:
            weigh_one(e, "head")
            parts.append(e)
        horn = tube("horn", [(s * 0.55, 0.9, 10.7), (s * 1.3, 0.5, 11.4), (s * 1.5, 0.7, 12.5)], [0.3, 0.18, 0.01], SKIN_DARK, mat, sides=8, tip_color=BONE_W)
        weigh_one(horn, "head")
        parts.append(horn)
        for i in range(5):
            x = s * (0.08 + 0.13 * i)
            for z, dz, bone, y in ((9.72, -0.34, "head", 1.78), (9.33, 0.32, "jaw", 1.68)):
                fang = tube("fang", [(x, y - 0.05 * i, z), (x, y + 0.04 - 0.05 * i, z + dz * (1.4 if i == 3 else 1.0))], [0.07, 0.002], BONE_W, mat, sides=5, rings=3)
                weigh_one(fang, bone)
                parts.append(fang)
        # a ragged wing: three spars and the torn skin between them
        root_ = V((s * 1.0, -0.9, 8.4))
        elbow = V((s * 4.0, -1.8, 11.0))
        tips = [V((s * 8.0, -2.2, 10.6)), V((s * 6.8, -2.3, 8.0)), V((s * 4.6, -2.0, 6.4))]
        bits = [tube("spar", [root_, elbow], [0.3, 0.2], SKIN_DARK, mat, sides=8, rings=6)]
        for t in tips:
            bits.append(tube("spar", [elbow, elbow.lerp(t, 0.5) + V((0, 0, 0.5)), t], [0.18, 0.11, 0.01], SKIN_DARK, mat, sides=6, rings=9))
        rim = [elbow] + tips + [root_]
        for i in range(1, len(rim) - 1):
            a, b = rim[i], rim[i + 1]
            hub = elbow if i < 3 else root_
            sag = a.lerp(b, 0.5).lerp(hub, 0.28)  # the torn edge draws back between the points
            for tri in ((hub, a, sag), (hub, sag, b)):
                bm = bmesh.new()
                vs = [bm.verts.new(p) for p in tri]
                vt = [bm.verts.new(p + V((0, -0.04, 0))) for p in tri]
                bm.faces.new(vs)
                bm.faces.new(list(reversed(vt)))
                film = new_object("film", bm, mat)
                set_colors(film, [MEMBRANE] * len(film.data.vertices))
                bits.append(film)
        for b in bits:
            weigh_one(b, "wing_%s" % side)
            parts.append(b)

    whole = join(parts, "body_all")
    rig = skeleton(BONES)
    bind(whole, rig)
    return whole, _speck(), rig


def _speck():
    return ball("speck", (0, 0, -5), 0.01, SCALE, material("speck"), sub=1)


def build_brood():
    """A runner: a fat snake with two bird's legs, mostly mouth."""
    reset()
    mat = material("hide", 0.7)
    glow = material("ember", 0.5, emit=EYE)
    bones = [("root", (0, 0, 0), None), ("body", (0, 0, 0.75), "root"), ("tail", (0, -0.5, 0.65), "body"), ("head", (0, 0.45, 1.05), "body"),
             ("leg_l", (-0.28, 0, 0.62), "body"), ("leg_r", (0.28, 0, 0.62), "body")]
    parts = []
    neck = tube("body", [(0, -0.6, 0.65), (0, -0.15, 0.7), (0, 0.25, 0.85), (0, 0.45, 1.1)], [0.24, 0.40, 0.30, 0.22],
                lambda u, ang: mix(SCALE_BELLY if math.sin(ang) > 0.7 else SCALE, SCALE_DARK, max(0.0, math.sin(u * 26))), mat, sides=10, rings=14)
    weigh_one(neck, "body")
    tail = tube("tail", [(0, -0.55, 0.65), (0, -1.0, 0.55), (0, -1.35, 0.8), (0, -1.55, 1.15)], [0.24, 0.15, 0.08, 0.01], SCALE, mat, sides=8, rings=12)
    weigh_one(tail, "tail")
    parts += [neck, tail]
    snake_head(V((0, 0.42, 1.12)), (0, 1.0, -0.05), 0.30, mat, glow, "head", parts)
    for s, side in ((-1, "l"), (1, "r")):
        leg = tube("leg", [(s * 0.28, 0, 0.65), (s * 0.34, -0.25, 0.36), (s * 0.33, 0.05, 0.08)], [0.13, 0.08, 0.06], SKIN_DARK, mat, sides=7, rings=9)
        foot = tube("foot", [(s * 0.33, 0.0, 0.06), (s * 0.36, 0.32, 0.04)], [0.09, 0.02], BONE_W, mat, sides=6, rings=4)
        for o in (leg, foot):
            weigh_one(o, "leg_%s" % side)
            parts.append(o)
    whole = join(parts, "body_all")
    rig = skeleton(bones)
    bind(whole, rig)
    return whole


if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models")
    near, far, rig = build()
    bpy.data.objects.remove(far)
    export(os.path.join(out, "monster_typhon.glb"))
    print("typhon", triangles(near), "triangles")
    brood = build_brood()
    export(os.path.join(out, "monster_brood.glb"))
    print("brood", triangles(brood), "triangles")
