"""The Calydonian boar: a black, hump-shouldered brute with great curved tusks, red eyes, a crest of bristles and the
broken spears of the men who tried.
    python tools/assets/blender/boar.py      # writes assets/models/monster_boar.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403

HIDE, HIDE_DARK, BELLY = (0.20, 0.13, 0.11), (0.07, 0.05, 0.05), (0.34, 0.22, 0.17)
BRISTLE, BRISTLE_TIP = (0.06, 0.045, 0.045), (0.95, 0.42, 0.08)
SNOUT, IVORY, IVORY_ROOT, HOOF = (0.31, 0.16, 0.15), (0.96, 0.91, 0.74), (0.55, 0.40, 0.20), (0.09, 0.07, 0.06)
WOOD, IRON, BLOOD = (0.50, 0.32, 0.15), (0.45, 0.47, 0.50), (0.38, 0.03, 0.02)
FRAME, CENTER = 1.35, 1.0
HEAD_AT, HEAD_FROM_CAM = (0, 1.7, 1.0), (1.5, 2.4, 0.25)

BONES = [("root", (0, 0, 0), None), ("body", (0, -0.2, 1.1), "root"), ("chest", (0, 0.35, 1.25), "body"),
         ("neck", (0, 0.85, 1.20), "chest"), ("head", (0, 1.20, 1.10), "neck"), ("jaw", (0, 1.40, 0.82), "head"),
         ("tail1", (0, -1.25, 1.15), "body")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("fl_%s_up" % side, (s * 0.42, 0.55, 0.95), "chest"), ("fl_%s_lo" % side, (s * 0.47, 0.62, 0.48), "fl_%s_up" % side),
              ("hl_%s_up" % side, (s * 0.36, -0.90, 0.95), "body"), ("hl_%s_lo" % side, (s * 0.40, -1.05, 0.50), "hl_%s_up" % side)]


def body_clay():
    c = []

    def add(a, b, ra, rb, bone, color=HIDE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, bone, squash))

    add((0, 0.30, 1.28), (0, 0.55, 1.22), 0.66, 0.60, "chest", HIDE, (0.92, 1, 1.05))     # the hump
    add((0, 0.25, 1.18), (0, -0.55, 1.08), 0.60, 0.46, "body", HIDE, (0.90, 1, 1))
    add((0, -0.70, 1.08), (0, -1.00, 1.05), 0.46, 0.34, "body")
    add((0, 0.75, 1.22), (0, 1.15, 1.10), 0.50, 0.36, "neck")
    add((0, -1.22, 1.14), (0, -1.45, 0.82), 0.06, 0.035, "tail1", HIDE_DARK)
    for s, side in ((-1, "l"), (1, "r")):
        up, lo = "fl_%s_up" % side, "fl_%s_lo" % side
        add((s * 0.38, 0.52, 1.02), (s * 0.47, 0.62, 0.52), 0.31, 0.16, up)
        add((s * 0.47, 0.62, 0.52), (s * 0.48, 0.66, 0.14), 0.145, 0.10, lo, HIDE_DARK)
        up, lo = "hl_%s_up" % side, "hl_%s_lo" % side
        add((s * 0.30, -0.85, 1.02), (s * 0.40, -1.05, 0.54), 0.32, 0.14, up, HIDE, (0.75, 1, 1))
        add((s * 0.40, -1.05, 0.54), (s * 0.40, -0.92, 0.14), 0.12, 0.085, lo, HIDE_DARK)
    return c


def shade(p, n, c):
    c = mix(c, BELLY, max(0.0, min(1.0, (-n.z - 0.3) * 1.8)) * 0.8)
    return mix(c, HIDE_DARK, max(0.0, min(1.0, (n.z - 0.3) * 1.6)))


def head_clay():
    c = []

    def add(a, b, ra, rb, color=HIDE, squash=(1, 1, 1)):
        c.append(Blob(a, b, ra, rb, color, "head", squash))

    add((0, 1.15, 1.15), (0, 1.45, 1.04), 0.40, 0.29, HIDE, (1.05, 1, 0.95))
    add((0, 1.45, 1.02), (0, 1.98, 0.88), 0.26, 0.17, HIDE, (1.0, 1, 0.88))
    add((0, 2.00, 0.88), (0, 2.09, 0.87), 0.175, 0.185, SNOUT, (1.1, 0.55, 0.85))  # the flat of the snout
    for s in (-1, 1):
        add((s * 0.30, 1.36, 1.34), (s * 0.12, 1.62, 1.19), 0.12, 0.075, HIDE_DARK)  # brows drawn down to the snout
        add((s * 0.26, 1.35, 0.98), (s * 0.16, 1.70, 0.86), 0.17, 0.10)               # jowls
    return c


def jaw_clay():
    return [Blob((0, 1.40, 0.80), (0, 1.86, 0.60), 0.20, 0.09, HIDE_DARK, "jaw", (1.0, 1, 0.65))]


def face(mat, glow):
    parts, jaw = [], []
    for s in (-1, 1):
        parts.append(ball("eye", (s * 0.255, 1.55, 1.205), 0.064, (1.0, 0.12, 0.02), glow, (0.85, 1.15, 0.55), 3))
        parts.append(ball("pupil", (s * 0.30, 1.575, 1.205), 0.022, (0.02, 0.0, 0.0), mat, (0.5, 0.8, 1.5), 1))
        parts.append(ball("nostril", (s * 0.075, 2.185, 0.885), 0.052, (0.03, 0.01, 0.01), mat, (0.8, 0.5, 1.2), 2))
        parts.append(tube("ear", [(s * 0.29, 1.15, 1.42), (s * 0.45, 1.02, 1.62), (s * 0.55, 0.82, 1.72)], [0.12, 0.085, 0.002],
                          HIDE_DARK, mat, sides=8, flat=0.35, tip_color=BRISTLE_TIP))
        # the great tusks, out of the lower jaw and curving up past the eyes
        jaw.append(tube("tusk", [(s * 0.15, 1.72, 0.66), (s * 0.40, 1.95, 0.64), (s * 0.55, 2.06, 0.93), (s * 0.50, 1.96, 1.24), (s * 0.38, 1.82, 1.36)],
                        [0.092, 0.078, 0.058, 0.035, 0.001], lambda t, a: mix(IVORY_ROOT, IVORY, min(1.0, t * 2.5)), mat, sides=10, rings=22))
        parts.append(tube("whet", [(s * 0.14, 1.90, 0.84), (s * 0.30, 2.04, 0.91), (s * 0.34, 2.02, 1.08)], [0.048, 0.030, 0.001], IVORY, mat, sides=8))
        for k in range(3):
            jaw.append(tube("tooth", [(s * (0.10 - k * 0.012), 1.80 - k * 0.10, 0.66), (s * (0.11 - k * 0.012), 1.80 - k * 0.10, 0.76)],
                            [0.026, 0.001], IVORY, mat, sides=5))
    jaw.append(ball("tongue", (0, 1.60, 0.71), 0.10, (0.55, 0.07, 0.08), mat, (0.9, 2.4, 0.25), 2))
    parts.append(ball("maw", (0, 1.52, 0.80), 0.15, BLOOD, mat, (1.0, 1.7, 0.4), 2))
    return join(parts, "face"), join(jaw, "jawparts")


def crest(mat):
    """The ridge of stiff bristles from brow to rump, tallest on the hump."""
    rnd = random.Random(2)
    front, back = [], []
    for i in range(150):
        t = i / 149
        y = 1.30 - t * 2.35
        top = 1.45 + 0.50 * math.exp(-((y - 0.35) / 0.55) ** 2) - max(0.0, -y - 0.3) * 0.10
        h = 0.20 + 0.34 * math.exp(-((y - 0.45) / 0.6) ** 2)
        x = rnd.uniform(-0.09, 0.09)
        root = V((x, y, top - 0.10 - abs(x) * 0.5))
        end = root + V((x * 1.2, -h * 0.75, h * rnd.uniform(0.75, 1.2)))
        ob = tube("crest", [root, root.lerp(end, 0.55) + V((0, 0, h * 0.10)), end], [0.055, 0.032, 0.001], BRISTLE, mat,
                  sides=4, flat=0.4, rings=4, tip_color=BRISTLE_TIP)
        (front if y > 0.0 else back).append(ob)
    return join(front, "crest_f"), join(back, "crest_b")


def spears(mat):
    out = []
    for root, lean, ln in (((0.36, 0.15, 1.62), (0.45, -0.55, 0.70), 0.85), ((-0.44, -0.40, 1.40), (-0.70, -0.30, 0.62), 0.70),
                           ((-0.20, 0.55, 1.78), (-0.30, -0.70, 0.66), 0.55)):
        a, d = V(root), V(lean).normalized()
        out.append(tube("shaft", [a - d * 0.15, a + d * ln], [0.032, 0.030], WOOD, mat, sides=7))
        out.append(ball("wound", a + d * 0.02, 0.075, BLOOD, mat, (1, 1, 0.6), 2))
        for k in range(4):  # the splintered end
            off = d.orthogonal().normalized()
            from mathutils import Quaternion
            off.rotate(Quaternion(d, k * math.pi / 2))
            out.append(tube("splinter", [a + d * ln + off * 0.018, a + d * (ln + 0.09 + 0.03 * (k % 2)) + off * 0.035], [0.015, 0.001], IVORY_ROOT, mat, sides=4))
    return join(out, "spears")


def hoof(mat, x, y):
    parts = []
    for dx in (-0.055, 0.055):
        parts.append(tube("hoof", [(x + dx, y - 0.02, 0.17), (x + dx * 1.2, y + 0.05, 0.075), (x + dx * 1.4, y + 0.13, 0.0)],
                          [0.075, 0.070, 0.030], HOOF, mat, sides=8, rings=8))
    return join(parts, "hooves")


def build():
    reset()
    mat = material("hide", 0.85)
    hair = material("hair", 0.75)
    ivory = material("eyes", 0.3, emit=(1.0, 0.10, 0.02))
    clay = body_clay()
    body = skin("body", clay, mat, voxel=0.026, smooth=5, tris=11000)
    paint(body, clay, shade=shade)
    hclay = head_clay()
    head = skin("headskin", hclay, mat, voxel=0.015, smooth=4, tris=4500)
    paint(head, hclay, shade=lambda p, n, c: c if c[0] > 0.3 else shade(p, n, c), sharp=0.02)
    jclay = jaw_clay()
    jaw = skin("jawskin", jclay, mat, voxel=0.015, smooth=3, tris=900)
    paint(jaw, jclay)
    face_ob, jawparts = face(mat, ivory)
    fur = flow_hair("fur", body, hair, 850, lambda p: (p.x * 0.3, -1.0, -0.55), lambda p: 0.13 + max(0.0, p.y) * 0.08, 0.030,
                    lambda p: mix(HIDE_DARK, HIDE, max(0.0, min(1.0, (1.3 - p.z) * 1.5))), BRISTLE_TIP,
                    keep=lambda p, n: p.z > 0.65, lift=0.20, jitter=0.16, sides=3, flat=0.25)
    beard = flow_hair("beard", head, hair, 260, lambda p: (p.x * 0.5, -1.0, -0.6), 0.15, 0.028, HIDE_DARK, BRISTLE_TIP,
                      keep=lambda p, n: p.y < 1.50 or (p.z < 0.95 and p.y < 1.75), lift=0.25, jitter=0.2, sides=3, flat=0.25)
    crest_f, crest_b = crest(hair)
    spear_ob = spears(mat)
    hooves = {}
    for s, side in ((-1, "l"), (1, "r")):
        hooves["fl_%s_lo" % side] = hoof(mat, s * 0.48, 0.66)
        hooves["hl_%s_lo" % side] = hoof(mat, s * 0.40, -0.92)
    bake_occlusion([body, head, jaw, face_ob, jawparts, fur, beard, crest_f, crest_b], reach=0.35, strength=0.45)

    rig = skeleton(BONES)
    weigh_by_blobs(body, clay, sharp=0.06)
    weigh_by_blobs(fur, clay, sharp=0.06)
    for ob, bone in ((head, "head"), (face_ob, "head"), (beard, "head"), (jaw, "jaw"), (jawparts, "jaw"), (crest_f, "chest"),
                     (crest_b, "body"), (spear_ob, "body")):
        weigh_one(ob, bone)
    pieces = [body, fur, head, face_ob, beard, jaw, jawparts, crest_f, crest_b, spear_ob]
    for name, ob in hooves.items():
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
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_boar.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
