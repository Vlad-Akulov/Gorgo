"""A shade: one of the risen dead. A hooded shroud of night with no legs, its hem torn into burning tatters that hang
clear of the ground, long arms ending in claws, and two eyes in an empty hood. Dark inside and hot magenta at every
edge, so it stands out on grass, rock and sky alike. Its bones are named as the Spartos' are, so it moves as one.
    python tools/assets/blender/shade.py      # writes assets/models/monster_shade.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403

INK, PLUM = (0.07, 0.015, 0.10), (0.24, 0.03, 0.27)
HOT, PINK = (1.0, 0.06, 0.55), (1.0, 0.55, 0.85)
VOID, WHITE = (0.01, 0.0, 0.02), (1.0, 0.92, 0.97)

BONES = [("root", (0, 0, 0), None), ("hips", (0, 0, 1.12), "root"), ("spine", (0, -0.02, 1.32), "hips"),
         ("chest", (0, 0, 1.56), "spine"), ("neck", (0, 0.04, 1.82), "chest"), ("head", (0, 0.08, 1.95), "neck"),
         ("jaw", (0, 0.14, 1.96), "head")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("arm_%s" % side, (s * 0.32, 0.0, 1.70), "chest"), ("fore_%s" % side, (s * 0.55, 0.04, 1.36), "arm_%s" % side),
              ("hand_%s" % side, (s * 0.62, 0.34, 1.16), "fore_%s" % side)]

rnd = random.Random(13)


def burning(z_low, z_high):
    """Dark above, catching fire toward z_low."""
    def colour(p):
        t = max(0.0, min(1.0, (z_high - p.z) / (z_high - z_low)))
        flick = 0.12 * math.sin(p.x * 23 + p.y * 17)
        if t + flick < 0.5:
            return mix(INK, PLUM, max(0.0, (t + flick) * 2.0))
        return mix(PLUM, HOT, min(1.0, (t + flick - 0.5) * 2.4))
    return colour


def robe(mat):
    clay = [Blob(V((0, 0, 1.68)), V((0, 0.02, 1.55)), 0.23, 0.22, INK, "chest", (1.35, 0.85, 1.0)),
            Blob(V((0, 0.02, 1.55)), V((0, -0.01, 1.22)), 0.22, 0.18, INK, "spine", (1.1, 0.85, 1.0)),
            Blob(V((0, -0.01, 1.22)), V((0, -0.06, 0.78)), 0.19, 0.30, INK, "hips", (1.1, 0.9, 1.0)),
            Blob(V((-0.27, 0.0, 1.70)), V((0.27, 0.0, 1.70)), 0.11, 0.11, INK, "chest")]
    body = skin("robe", clay, mat, voxel=0.022, smooth=8, tris=5000)
    fire = burning(0.55, 1.45)
    for v in body.data.vertices:  # deep folds that widen toward the hem
        a = math.atan2(v.co.y, v.co.x)
        k = max(0.0, (1.35 - v.co.z) / 0.8)
        f = 1.0 + 0.22 * k * math.sin(a * 9.0) + 0.08 * k * math.sin(a * 17.0 + 1.3)
        v.co.x *= f
        v.co.y *= f
    set_colors(body, [fire(v.co) for v in body.data.vertices])
    weigh_by_blobs(body, clay, sharp=0.1)
    return body


def tatter(mat, start, way, length, width, colour=HOT):
    """A torn strip: flat, curling, drawn out to a point."""
    a, d = V(start), V(way).normalized()
    side = d.orthogonal().normalized()
    wave = side * rnd.uniform(-0.09, 0.09)
    path = [a, a + d * length * 0.4 + wave, a + d * length * 0.75 - wave * 0.6, a + d * length]
    return tube("tatter", path, [width, width * 0.8, width * 0.45, 0.002],
                lambda t, ang: mix(PLUM, colour, min(1.0, t * 1.7)) if t < 0.85 else mix(colour, PINK, (t - 0.85) * 6.0), mat, sides=8, flat=0.22, rings=14)


def hem(mat):
    parts = []
    for i in range(22):
        a = math.pi * 2 * i / 22 + rnd.uniform(-0.1, 0.1)
        r = rnd.uniform(0.22, 0.32)
        z = rnd.uniform(0.76, 0.92)
        start = (math.cos(a) * r * 1.05, math.sin(a) * r * 0.85 - 0.05, z)
        way = (math.cos(a) * 0.3, math.sin(a) * 0.3 - 0.35, -1.0)  # streaming down and back
        parts.append(tatter(mat, start, way, rnd.uniform(0.35, 0.72), rnd.uniform(0.05, 0.095)))
    parts.append(tube("tail", [(0, -0.04, 0.95), (0, -0.14, 0.62), (0.06, -0.30, 0.38), (-0.02, -0.52, 0.24)],
                      [0.19, 0.11, 0.05, 0.002], lambda t, a: mix(PLUM, HOT, min(1.0, t * 1.5)), mat, sides=12, rings=20))
    return join(parts, "hem")


def hood(mat, glow):
    H = V((0, 0.08, 2.02))

    def point(u, v):  # a cowl open to the front, drawn up to a point behind
        az = math.pi * 0.27 + u * math.pi * 1.46  # 0 is ahead
        el = math.pi / 2 - v * (math.pi / 2 + 0.75)
        back = max(0.0, -math.cos(az))
        r = 0.20 + 0.05 * max(0.0, -el) + 0.015 * math.sin(u * 40) * v
        peak = back * math.exp(-((el - 0.7) ** 2) * 6.0) * 0.20
        return V((math.sin(az) * r * math.cos(el), math.cos(az) * (r + peak) * math.cos(el) * 1.1, math.sin(el) * 0.21 + peak * 0.8))

    rows, cols = 14, 30
    bm = bmesh.new()
    grid = [[bm.verts.new(H + point(i / cols, j / rows)) for i in range(cols + 1)] for j in range(rows + 1)]
    for j in range(rows):
        for i in range(cols):
            bm.faces.new((grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]))
    back = bmesh.ops.duplicate(bm, geom=bm.faces[:])
    bmesh.ops.reverse_faces(bm, faces=[g for g in back["geom"] if isinstance(g, bmesh.types.BMFace)])
    bm.normal_update()
    for v in [g for g in back["geom"] if isinstance(g, bmesh.types.BMVert)]:
        v.co += v.normal * 0.014
    shell = new_object("cowl", bm, mat)
    set_colors(shell, [mix(INK, PLUM, max(0.0, min(1.0, (v.co.z - 1.85) * 2.5))) for v in shell.data.vertices])
    parts = [shell]
    for u in (0.0, 1.0):  # the burning edge round the face
        rim = [H + point(u, j / 12) for j in range(13)]
        parts.append(tube("rim", rim, [0.02, 0.034, 0.022], HOT, mat, sides=8, rings=30))
    face = ball("face", H + V((0, -0.02, -0.02)), 0.15, VOID, mat, (1.0, 0.9, 1.15), sub=3)
    eyes = []
    for s in (-1, 1):
        at = H + V((s * 0.062, 0.122, 0.012))
        eyes.append(ball("eye", at, 0.033, WHITE, glow, (1.25, 0.6, 0.75), sub=2))
        eyes.append(tube("flare", [at + V((s * 0.015, 0.005, 0.005)), at + V((s * 0.075, -0.005, 0.045)), at + V((s * 0.13, -0.04, 0.11))],
                         [0.018, 0.010, 0.001], HOT, glow, sides=6, rings=10))
    return join(parts + [face], "hood"), join(eyes, "eyes")


def arm(mat, glow, s):
    sh, el, wr = V((s * 0.30, 0.0, 1.70)), V((s * 0.55, 0.04, 1.36)), V((s * 0.62, 0.34, 1.16))
    upper = [tube("sleeve", [sh, sh.lerp(el, 0.5), el], [0.12, 0.09, 0.085], lambda t, a: mix(INK, PLUM, t), mat, sides=14, rings=14)]
    fore = [tube("cuff", [el, el.lerp(wr, 0.55), el.lerp(wr, 0.85)], [0.085, 0.10, 0.14], lambda t, a: mix(PLUM, HOT, max(0.0, t - 0.55) * 2.2), mat, sides=14, rings=14),
            tube("wrist", [el.lerp(wr, 0.6), wr], [0.045, 0.035], PINK, mat, sides=8, rings=8)]
    for k in range(4):  # rags off the elbow and cuff
        a = el.lerp(wr, 0.2 + 0.2 * k) + V((0, 0, -0.06))
        fore.append(tatter(mat, a, (s * 0.1, -0.35, -1.0), rnd.uniform(0.22, 0.42), 0.045))
    hand = [ball("palm", wr + V((0, 0.035, -0.01)), 0.055, PINK, mat, (1.1, 1.0, 0.6), sub=2)]
    for k in range(4):
        x = (k - 1.5) * 0.05
        a = wr + V((x * 0.6, 0.05, -0.01))
        pts = [a, a + V((x * 0.6, 0.10, 0.01)), a + V((x, 0.18, -0.05)), a + V((x * 1.1, 0.20, -0.15))]
        hand.append(tube("claw", pts, [0.024, 0.02, 0.013, 0.001], PINK, mat, sides=6, rings=12, tip_color=WHITE))
    return join(upper, "upper"), join(fore, "fore"), join(hand, "hand")


def build():
    reset()
    mat = material("shroud", 0.9)
    glow = material("eyes", 0.3, emit=(1.0, 0.45, 0.8))
    edge = material("edge", 0.7, emit=(0.45, 0.02, 0.24))  # the burning parts show in shade too
    rnd.seed(13)
    body = robe(mat)
    rags = hem(edge)
    cowl, eyes = hood(mat, glow)
    pieces = [(rags, "hips"), (cowl, "head"), (eyes, "head")]
    for side, s in (("l", -1), ("r", 1)):
        upper, fore, hand = arm(edge, glow, s)
        pieces += [(upper, "arm_%s" % side), (fore, "fore_%s" % side), (hand, "hand_%s" % side)]
    bake_occlusion([body] + [ob for ob, _ in pieces if ob is not eyes], reach=0.14, strength=0.35)
    rig = skeleton(BONES)
    for ob, name in pieces:
        weigh_one(ob, name)
    near = join([body] + [ob for ob, _ in pieces], "near")
    bind(near, rig)
    far = near.copy()
    far.data = near.data.copy()
    far.name = "far"
    bpy.context.scene.collection.objects.link(far)
    far.modifiers.clear()
    d = far.modifiers.new("decimate", "DECIMATE")
    d.ratio = 0.25
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_shade.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
