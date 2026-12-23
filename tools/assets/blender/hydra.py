"""The Lernaean Hydra: a great sprawling reptile carrying five horned serpent necks. A neck cut off is a raw stump.
    python tools/assets/blender/hydra.py      # writes assets/models/monster_hydra.glb
The necks are built along the same curves client/scripts/skinned_monster.gd moves them on: keep the numbers together.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

SKIN, SKIN_DARK, BELLY, BELLY_DARK = (0.16, 0.36, 0.22), (0.05, 0.15, 0.13), (0.78, 0.70, 0.36), (0.50, 0.42, 0.20)
FIN, HORN, TOOTH = (0.72, 0.20, 0.06), (0.16, 0.12, 0.09), (0.95, 0.92, 0.78)
MAW, TONGUE, GORE, VENOM = (0.36, 0.02, 0.05), (0.60, 0.05, 0.30), (0.45, 0.03, 0.03), (0.70, 1.0, 0.15)
FRAME, CENTER = 1.9, 1.7
HEAD_AT, HEAD_FROM_CAM = (0, 1.55, 3.0), (1.3, 2.9, 0.15)

# bearing from dead ahead (degrees), head height, how far out the head hangs; neck 0 is the middle one
NECKS = [(0.0, 3.1, 1.25), (-48.0, 2.45, 1.55), (48.0, 2.6, 1.5), (-105.0, 1.95, 1.6), (105.0, 2.1, 1.55)]
JOINTS = 6


def along(i):
    """The neck's rest curve: a point and the unit way ahead for this neck."""
    bearing, height, reach = NECKS[i]
    d = V((math.sin(math.radians(bearing)), math.cos(math.radians(bearing)), 0))
    up = V((0, 0, 1))
    tip = d * reach + up * height
    p0 = d * 0.45 + up * 1.15
    p1 = p0 + up * 1.25 - d * 0.1
    p2 = tip - d * 0.75 + up * 0.45

    def at(t):
        u = 1.0 - t
        return p0 * u ** 3 + p1 * 3 * u * u * t + p2 * 3 * u * t * t + tip * t ** 3

    return at, d


def scales(p, c, dark=SKIN_DARK):
    k = math.sin(p.x * 17 + p.z * 11) + math.sin(p.y * 19 - p.z * 13) + math.sin(p.x * 13 - p.y * 15)
    return mix(c, dark, max(0.0, min(1.0, k - 0.7)) * 0.8)


def neck_parts(i, mat, glow):
    at, d = along(i)
    side = d.cross(V((0, 0, 1))).normalized()
    pts = [at(t / 24) for t in range(25)]
    clay = [Blob(pts[k], pts[k + 1], 0.33 - 0.17 * k / 24, 0.33 - 0.17 * (k + 1) / 24, SKIN, "x") for k in range(24)]
    ob = skin("neck%d" % i, clay, mat, voxel=0.030, smooth=4, tris=2600)

    def colour(p, n, c):
        k = min(range(25), key=lambda j: (pts[j] - p).length_squared)
        tan = (pts[min(k + 1, 24)] - pts[max(k - 1, 0)]).normalized()
        front = d - tan * d.dot(tan)
        front = front.normalized() if front.length > 0.1 else V((0, 0, -1))
        if n.dot(front) > 0.45:  # plates down the throat
            return BELLY_DARK if int(k * 1.7 + p.z * 3) % 2 else BELLY
        return scales(p, c)

    paint(ob, clay, shade=colour)
    fins = []
    for k in range(2, 23, 2):  # a saw of spines down the back of the neck
        tan = (pts[k + 1] - pts[k - 1]).normalized()
        back = -(d - tan * d.dot(tan))
        back = back.normalized() if back.length > 0.1 else V((0, 0, 1))
        r = 0.33 - 0.17 * k / 24
        root = pts[k] + back * r * 0.8
        fins.append(tube("fin", [root, root + back * (0.10 + r * 0.45) - tan * 0.12], [0.055, 0.001], FIN, mat, sides=5, flat=0.3,
                         tip_color=HORN))
    return ob, join(fins, "fins%d" % i), clay


def head_parts(i, mat, glow):
    """Built looking along +Y at the origin, then carried to the end of its neck."""
    at, d = along(i)
    look = (d + V((0, 0, -0.22))).normalized()
    turn = V((0, 1, 0)).rotation_difference(look).to_matrix().to_4x4()
    if i in (3, 4):
        turn = Matrix.Rotation(-math.radians(NECKS[i][0]), 4, "Z") @ V((0, 1, 0)).rotation_difference(V((0, 0.976, -0.215))).to_matrix().to_4x4()
    place = Matrix.Translation(at(1.0)) @ turn
    clay = [Blob((0, -0.04, 0.03), (0, 0.14, 0.04), 0.22, 0.19, SKIN, "x", (1.15, 1, 0.82)),
            Blob((0, 0.18, 0.02), (0, 0.52, -0.01), 0.15, 0.085, SKIN, "x", (1.05, 1, 0.72)),
            Blob((-0.14, 0.04, 0.16), (-0.07, 0.24, 0.11), 0.065, 0.05, SKIN_DARK, "x"),
            Blob((0.14, 0.04, 0.16), (0.07, 0.24, 0.11), 0.065, 0.05, SKIN_DARK, "x"),
            Blob((-0.055, 0.52, 0.035), (0.055, 0.52, 0.035), 0.05, 0.05, SKIN_DARK, "x")]
    skull = skin("skull%d" % i, clay, mat, voxel=0.016, smooth=4, tris=1500)
    paint(skull, clay, shade=lambda p, n, c: mix(scales(p * 1.6, c), MAW, max(0.0, -n.z - 0.6) * 2))
    top, jaw = [], []
    for s in (-1, 1):
        top.append(ball("eye", (s * 0.178, 0.20, 0.082), 0.064, (1.0, 0.80, 0.05), glow, (0.7, 1.15, 0.7), 2))
        top.append(ball("slit", (s * 0.222, 0.22, 0.082), 0.028, (0.02, 0.0, 0.0), mat, (0.35, 0.5, 1.6), 1))
        top.append(tube("horn", [(s * 0.13, 0.02, 0.17), (s * 0.20, -0.18, 0.30), (s * 0.24, -0.42, 0.32), (s * 0.24, -0.56, 0.24)],
                        [0.065, 0.045, 0.024, 0.001], HORN, mat, sides=7, rings=10, tip_color=BELLY))
        for k in range(3):  # a frill of spikes behind the jaw
            top.append(tube("frill", [(s * 0.19, 0.0 - k * 0.02, 0.05 - k * 0.075), (s * (0.34 + k * 0.01), -0.17, 0.08 - k * 0.13),
                                      (s * (0.43 - k * 0.02), -0.34, 0.10 - k * 0.17)], [0.045, 0.026, 0.001], FIN, mat, sides=5, flat=0.35,
                            tip_color=HORN))
        top.append(ball("nostril", (s * 0.045, 0.565, 0.045), 0.018, (0.02, 0.01, 0.01), mat, (1, 0.7, 0.8), 1))
        top.append(tube("fang", [(s * 0.085, 0.47, -0.04), (s * 0.095, 0.50, -0.13), (s * 0.085, 0.47, -0.21)], [0.030, 0.018, 0.001], TOOTH, mat, sides=6))
        for k in range(5):
            y = 0.40 - k * 0.065
            x = s * (0.095 + k * 0.012)
            top.append(tube("tooth", [(x, y, -0.05), (x, y, -0.115)], [0.015, 0.001], TOOTH, mat, sides=4))
            jaw.append(tube("tooth", [(x * 0.92, y - 0.03, -0.165), (x * 0.92, y - 0.03, -0.10)], [0.014, 0.001], TOOTH, mat, sides=4))
        jaw.append(tube("fang", [(s * 0.055, 0.45, -0.17), (s * 0.06, 0.47, -0.07)], [0.022, 0.001], TOOTH, mat, sides=6))
    top.append(ball("roof", (0, 0.20, -0.055), 0.11, MAW, mat, (1.0, 2.0, 0.28), 2))
    jaw.append(tube("chin", [(0, -0.02, -0.11), (0, 0.22, -0.175), (0, 0.48, -0.19)], [0.14, 0.095, 0.035], BELLY_DARK, mat, sides=10, flat=0.45, rings=8))
    jaw.append(tube("gums", [(0, 0.02, -0.075), (0, 0.22, -0.135), (0, 0.44, -0.158)], [0.11, 0.072, 0.018], MAW, mat, sides=8, flat=0.25))
    jaw.append(tube("tongue", [(0, 0.10, -0.14), (0, 0.38, -0.13), (0, 0.56, -0.14), (0, 0.66, -0.11)], [0.032, 0.026, 0.016, 0.006], TONGUE, mat, sides=5, flat=0.4))
    top_ob, jaw_ob = join(top + [skull], "head%d" % i), join(jaw, "jaw%d" % i)
    drop = Matrix.Translation((0, 0.0, -0.08)) @ Matrix.Rotation(-0.22, 4, "X") @ Matrix.Translation((0, 0.0, 0.08))
    jaw_ob.data.transform(drop)
    for o in (top_ob, jaw_ob):
        o.data.transform(place @ Matrix.Scale(1.18, 4))
    return top_ob, jaw_ob, place @ Matrix.Scale(1.18, 4) @ V((0, 0.0, -0.08)), at(1.0)


def stump(i, mat, glow):
    at, d = along(i)
    t = 4.0 / JOINTS
    p, ahead = at(t), (at(t + 0.02) - at(t - 0.02)).normalized()
    x = ahead.orthogonal().normalized()
    y = ahead.cross(x)
    r = 0.33 - 0.17 * t
    rnd = random.Random(20 + i)
    parts = [ball("wound", p, r * 0.95, GORE, mat, (1, 1, 1), 2), ball("ooze", p + ahead * r * 0.55, r * 0.55, VENOM, glow, (1, 1, 1), 2),
             tube("spur", [p, p + ahead * (r + 0.2)], [0.07, 0.02], TOOTH, mat, sides=6)]
    for k in range(11):  # torn flesh round the cut
        a = 2 * math.pi * k / 11 + rnd.uniform(-0.2, 0.2)
        out = x * math.cos(a) + y * math.sin(a)
        root = p + out * r * 0.85
        parts.append(tube("torn", [root - ahead * 0.05, root + ahead * rnd.uniform(0.08, 0.26) + out * rnd.uniform(0.0, 0.08)], [0.065, 0.001],
                          GORE if k % 3 else SKIN_DARK, mat, sides=5, flat=0.4))
    return join(parts, "stump%d" % i), p


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=SKIN, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, -0.55, 0.92), (0, 0.15, 1.02), 0.72, 0.78, "body", SKIN, (1.3, 1, 0.82))
    add((0, 0.15, 1.05), (0, 0.45, 1.22), 0.66, 0.50, "body", SKIN, (1.4, 1, 0.9))       # the great chest the necks grow from
    for i in range(5):
        at, d = along(i)
        add(at(0.0) - d * 0.35 - V((0, 0, 0.15)), at(0.06), 0.44, 0.33, "body")
    add((0, -0.9, 0.92), (0, -1.7, 0.66), 0.55, 0.34, "tail1")
    add((0, -1.7, 0.66), (0, -2.45, 0.34), 0.34, 0.18, "tail2")
    add((0, -2.45, 0.34), (0.25, -3.05, 0.22), 0.18, 0.05, "tail3")
    for s, side in ((-1, "l"), (1, "r")):
        for fb, y, fy in (("f", 0.25, 0.75), ("h", -0.80, -0.75)):
            up, lo = "leg_%s%s_up" % (fb, side), "leg_%s%s_lo" % (fb, side)
            add((s * 0.75, y, 0.95), (s * 1.45, y + (fy - y) * 0.3, 0.70), 0.40, 0.26, up)
            add((s * 1.45, y + (fy - y) * 0.3, 0.70), (s * 1.55, fy, 0.20), 0.25, 0.17, lo)
            add((s * 1.55, fy, 0.14), (s * 1.62, fy + 0.20, 0.11), 0.20, 0.18, lo, SKIN, (1.2, 1, 0.65))
            for k in range(3):
                add((s * 1.62 + (k - 1) * 0.17, fy + 0.34, 0.09), (s * 1.62 + (k - 1) * 0.24, fy + 0.52, 0.07), 0.09, 0.06, lo, SKIN_DARK)
    return c


def body_shade(p, n, c):
    if n.z < -0.45 or (p.y > 0.6 and n.y > 0.55 and abs(p.x) < 0.55 and p.z < 1.3):
        return BELLY_DARK if int((p.y + p.z) * 7) % 2 else BELLY
    c = mix(c, SKIN_DARK, max(0.0, n.z - 0.5) * 1.2)
    return scales(p, c)


def body_extras(mat):
    spines, claws = [], {}
    for k in range(13):  # the ridge down back and tail
        t = k / 12
        y = -0.35 - t * 2.45
        z = 1.62 - t * 0.55 if t < 0.25 else 1.48 - (t - 0.25) * 1.62
        h = 0.34 * (1.0 - t * 0.75)
        bone = "body" if y > -0.9 else "tail1" if y > -1.7 else "tail2" if y > -2.45 else "tail3"
        ob = tube("ridge", [(0, y, z - 0.14), (0, y - h * 0.55, z + h * 0.8)], [h * 0.34, 0.001], FIN, mat, sides=6, flat=0.3, tip_color=HORN)
        spines.append((ob, bone))
    for s, side in ((-1, "l"), (1, "r")):
        for fb, fy in (("f", 0.75), ("h", -0.75)):
            claws["leg_%s%s_lo" % (fb, side)] = join(
                [tube("claw", [(s * 1.62 + (k - 1) * 0.24, fy + 0.50, 0.09), (s * 1.62 + (k - 1) * 0.27, fy + 0.64, 0.07),
                               (s * 1.62 + (k - 1) * 0.28, fy + 0.70, 0.0)], [0.055, 0.036, 0.002], HORN, mat, sides=6) for k in range(3)], "claws")
    return spines, claws


def build():
    reset()
    mat = material("hide", 0.55)
    glow = material("eyes", 0.3, emit=(1.0, 0.75, 0.05))
    ooze = material("ooze", 0.3, emit=VENOM)
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.045, smooth=5, tris=11000)
    paint(body, clay, shade=body_shade)
    spines, claws = body_extras(mat)
    necks, stumps, heads = [], [], []
    for i in range(5):
        necks.append(neck_parts(i, mat, glow))
        heads.append(head_parts(i, mat, glow))
        stumps.append(stump(i, mat, ooze))
    bake_occlusion([body] + [n[0] for n in necks] + [h[0] for h in heads] + [h[1] for h in heads], reach=0.5, strength=0.45)

    bones = [("root", (0, 0, 0), None), ("body", (0, -0.2, 1.0), "root"), ("tail1", (0, -0.9, 0.92), "body"),
             ("tail2", (0, -1.7, 0.66), "tail1"), ("tail3", (0, -2.45, 0.34), "tail2")]
    for s, side in ((-1, "l"), (1, "r")):
        for fb, y, fy in (("f", 0.25, 0.75), ("h", -0.80, -0.75)):
            bones += [("leg_%s%s_up" % (fb, side), (s * 0.75, y, 0.95), "body"),
                      ("leg_%s%s_lo" % (fb, side), (s * 1.45, y + (fy - y) * 0.3, 0.70), "leg_%s%s_up" % (fb, side))]
    for i in range(5):
        at, d = along(i)
        for k in range(JOINTS):
            bones.append(("n%d_%d" % (i, k + 1), tuple(at(k / JOINTS)), "body" if k == 0 else "n%d_%d" % (i, k)))
        bones.append(("n%d_head" % i, tuple(heads[i][3]), "n%d_%d" % (i, JOINTS)))
        bones.append(("n%d_jaw" % i, tuple(heads[i][2]), "n%d_head" % i))
        bones.append(("n%d_stump" % i, tuple(stumps[i][1]), "n%d_4" % i))
    rig = skeleton(bones)
    weigh_by_blobs(body, clay, sharp=0.09)
    pieces = [body]
    for ob, bone in spines:
        weigh_one(ob, bone)
        pieces.append(ob)
    for name, ob in claws.items():
        weigh_one(ob, name)
        pieces.append(ob)
    for i in range(5):
        at, d = along(i)
        names = ["n%d_%d" % (i, k + 1) for k in range(JOINTS)] + ["n%d_head" % i]
        joints = [at(k / JOINTS) for k in range(JOINTS + 1)]
        for ob in necks[i][:2]:
            groups = {n: ob.vertex_groups.new(name=n) for n in names}
            for v in ob.data.vertices:
                best = None
                for k in range(JOINTS):  # between the two joints it lies along
                    a, ab = joints[k], joints[k + 1] - joints[k]
                    t = max(0.0, min(1.0, (v.co - a).dot(ab) / ab.length_squared))
                    dist = (v.co - (a + ab * t)).length_squared
                    if best is None or dist < best[0]:
                        best = (dist, k, t)
                _, k, t = best
                groups[names[k]].add([v.index], 1.0 - t, "REPLACE")
                groups[names[k + 1]].add([v.index], t, "REPLACE")
            pieces.append(ob)
        weigh_one(heads[i][0], "n%d_head" % i)
        weigh_one(heads[i][1], "n%d_jaw" % i)
        weigh_one(stumps[i][0], "n%d_stump" % i)
        pieces += [heads[i][0], heads[i][1], stumps[i][0]]
    near = join(pieces, "near")
    bind(near, rig)
    far = near.copy()
    far.data = near.data.copy()
    far.name = "far"
    bpy.context.scene.collection.objects.link(far)
    far.modifiers.clear()
    dec = far.modifiers.new("decimate", "DECIMATE")
    dec.ratio = 0.2
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_hydra.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
