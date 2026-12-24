"""A Spartos: one of the Sown Men, grown from the dragon's teeth. A dead warrior still caked in the earth he came up
through, with what is left of his bronze: a dented crested helm, a split shield and a leaf-bladed sword. Labyrinth only.
    python tools/assets/blender/spartos.py      # writes assets/models/monster_spartos.glb
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403
from mathutils import Matrix  # noqa: E402

BONE, BONE_DARK, SOIL = (0.83, 0.76, 0.58), (0.52, 0.43, 0.29), (0.27, 0.18, 0.10)
BRONZE, VERDIGRIS, BRONZE_DARK = (0.68, 0.46, 0.18), (0.25, 0.52, 0.43), (0.30, 0.19, 0.08)
CRIMSON, CRIMSON_DARK, BLACK, LEATHER = (0.50, 0.06, 0.05), (0.24, 0.02, 0.03), (0.035, 0.025, 0.02), (0.24, 0.13, 0.07)
EYE = (0.45, 1.0, 0.55)
FRAME, CENTER = 1.35, 1.2
HEAD_AT, HEAD_FROM_CAM = (0, 0.45, 1.92), (1.0, 1.9, 0.0)

HEAD = V((0, 0.18, 2.06))  # the middle of the braincase
BONES = [("root", (0, 0, 0), None), ("hips", (0, -0.02, 1.12), "root"), ("spine", (0, -0.04, 1.32), "hips"),
         ("chest", (0, -0.02, 1.58), "spine"), ("neck", (0, 0.04, 1.85), "chest"), ("head", (0, 0.10, 1.96), "neck"),
         ("jaw", (0, 0.14, 1.98), "head")]
for side, s in (("l", -1), ("r", 1)):
    BONES += [("arm_%s" % side, (s * 0.34, 0.0, 1.76), "chest"), ("fore_%s" % side, (s * 0.52, -0.04, 1.34), "arm_%s" % side),
              ("hand_%s" % side, (s * 0.56, 0.20, 1.02), "fore_%s" % side),
              ("leg_%s_up" % side, (s * 0.17, -0.02, 1.08), "hips"), ("leg_%s_lo" % side, (s * 0.24, 0.10, 0.60), "leg_%s_up" % side),
              ("leg_%s_paw" % side, (s * 0.26, -0.02, 0.10), "leg_%s_lo" % side)]

rnd = random.Random(21)


def aged(t=0.0, a=0.0, z=None):
    k = rnd.random()
    c = mix(BONE, BONE_DARK, max(0.0, k - 0.6) * 1.6)
    return c


def stained(path):
    """Bone colour along a path: darker at the knuckles, soil clinging low down."""
    z0, z1 = path[0][2], path[-1][2]

    def colour(t, a):
        z = z0 + (z1 - z0) * t
        c = mix(BONE, BONE_DARK, abs(t - 0.5) ** 2 * 2.6 + 0.12 * math.sin(a * 3 + t * 17))
        return mix(c, SOIL, max(0.0, min(0.85, (0.75 - z) * 1.5 + 0.25 * math.sin(a * 2 + t * 9) * (z < 1.1))))

    return colour


def bone(mat, a, b, r, knob=1.7, name="bone"):
    """A long bone: a thin shaft that swells into both joints."""
    a, b = V(a), V(b)
    d = b - a
    path = [a, a + d * 0.1, a + d * 0.5, a + d * 0.9, b]
    return tube(name, path, [r * knob * 0.8, r * knob, r * 0.8, r * knob * 0.9, r * knob * 0.7], stained(path), mat, sides=10, rings=16)


def knot(mat, at, r, stretch=(1, 1, 1)):
    c = mix(BONE_DARK, SOIL, max(0.0, min(0.8, (0.8 - at[2]) * 1.4)))
    return ball("knot", at, r, mix(c, BONE, 0.35), mat, stretch, sub=2)


def torso(mat):
    out = {"hips": [], "spine": [], "chest": []}
    # the spine, one vertebra at a time, each with its spur
    for i in range(16):
        t = i / 15
        p = V((0, -0.05 - 0.05 * math.sin(t * math.pi), 1.14 + 0.72 * t))
        g = "hips" if t < 0.12 else "spine" if t < 0.5 else "chest"
        out[g].append(knot(mat, p, 0.048 - 0.008 * t, (1.15, 1.0, 0.62)))
        out[g].append(tube("spur", [p, p + V((0, -0.085, -0.02))], [0.02, 0.004], BONE_DARK, mat, sides=6))
    # ribs: eight pairs round a deep cage, the lower ones short and broken
    for i in range(7):
        z = 1.78 - i * 0.068
        w = 0.20 + 0.095 * math.sin((i + 1.2) / 8 * math.pi)
        deep = 0.17 + 0.04 * math.sin((i + 1) / 8 * math.pi)
        for s in (-1, 1):
            reach = 1.0 if i < 5 else (0.72 if (i + (s > 0)) % 2 else 0.55)
            pts = []
            for k in range(7):
                a = -math.pi / 2 + math.pi * reach * k / 6
                pts.append((s * (0.03 + w * math.cos(a) ** 0.8 if math.cos(a) > 0 else 0.02), deep * math.sin(a) - 0.01, z - 0.085 * (k / 6) * reach))
            out["chest" if i < 5 else "spine"].append(tube("rib", pts, [0.027, 0.025, 0.022, 0.014], stained(pts), mat, sides=8, flat=0.7, rings=18))
    for i in range(6):  # the neck, up into the skull
        t = i / 5
        p = V((0, -0.045 + 0.17 * t, 1.87 + 0.13 * t))
        out["chest"].append(knot(mat, p, 0.041, (1.15, 1.0, 0.62)))
        out["chest"].append(tube("spur", [p, p + V((0, -0.06, -0.015))], [0.016, 0.003], BONE_DARK, mat, sides=6))
    out["chest"].append(tube("sternum", [(0, 0.165, 1.74), (0, 0.19, 1.56), (0, 0.17, 1.40)], [0.045, 0.035, 0.01], BONE_DARK, mat, sides=8, flat=0.5))
    for s in (-1, 1):  # collar bones and shoulder blades
        out["chest"].append(tube("collar", [(s * 0.02, 0.15, 1.76), (s * 0.17, 0.12, 1.81), (s * 0.33, 0.0, 1.78)], [0.035, 0.024, 0.035], BONE, mat, sides=8))
        out["chest"].append(tube("blade", [(s * 0.30, -0.06, 1.77), (s * 0.19, -0.17, 1.68), (s * 0.12, -0.17, 1.52)], [0.08, 0.10, 0.015], BONE_DARK, mat, sides=8, flat=0.25))
        # the pelvis: two flared wings and the socket
        out["hips"].append(tube("ilium", [(s * 0.04, -0.09, 1.10), (s * 0.19, -0.05, 1.18), (s * 0.21, 0.07, 1.15)], [0.06, 0.11, 0.04], BONE_DARK, mat, sides=10, flat=0.35, rings=14))
        out["hips"].append(tube("pubis", [(s * 0.19, 0.0, 1.08), (s * 0.09, 0.09, 1.02), (0, 0.10, 1.02)], [0.05, 0.03, 0.03], BONE, mat, sides=8))
    return {k: join(v, k) for k, v in out.items()}


def limbs(mat):
    out = {}
    for s, side in ((-1, "l"), (1, "r")):
        sh, el, wr = V((s * 0.34, 0.0, 1.76)), V((s * 0.52, -0.04, 1.34)), V((s * 0.56, 0.20, 1.02))
        out["arm_%s" % side] = join([bone(mat, sh, el, 0.036), knot(mat, sh, 0.072), knot(mat, el, 0.052)], "arm")
        out["fore_%s" % side] = join([bone(mat, el + V((s * 0.025, 0, 0)), wr + V((s * 0.028, 0, 0)), 0.024),
                                      bone(mat, el - V((s * 0.02, 0, 0)), wr - V((s * 0.022, 0, 0)), 0.022)], "fore")
        hand = [knot(mat, wr, 0.045, (1.1, 1, 0.8))]
        for k in range(4):  # fingers curled round a grip
            x = wr.x + s * (k - 1.5) * 0.028
            pts = [(wr.x, wr.y, wr.z), (x, wr.y + 0.075, wr.z - 0.035), (x, wr.y + 0.095, wr.z - 0.10), (x, wr.y + 0.045, wr.z - 0.13)]
            hand.append(tube("finger", pts, [0.020, 0.017, 0.012, 0.006], BONE_DARK, mat, sides=6, rings=12))
            hand.append(knot(mat, pts[1], 0.018))
        out["hand_%s" % side] = join(hand, "hand")
        hip, knee, ankle = V((s * 0.17, -0.02, 1.08)), V((s * 0.24, 0.10, 0.60)), V((s * 0.26, -0.02, 0.10))
        out["leg_%s_up" % side] = join([bone(mat, hip, knee, 0.044), knot(mat, hip, 0.07), knot(mat, knee + V((0, 0.035, 0)), 0.045)], "thigh")
        out["leg_%s_lo" % side] = join([bone(mat, knee, ankle, 0.033), bone(mat, knee + V((s * 0.05, -0.02, -0.03)), ankle + V((s * 0.035, 0, 0.02)), 0.018)], "shin")
        foot = [knot(mat, ankle, 0.055), knot(mat, ankle + V((0, -0.06, -0.035)), 0.05)]
        for k in range(4):
            x = ankle.x + (k - 1.5) * 0.04
            foot.append(tube("toe", [(ankle.x, ankle.y, ankle.z - 0.02), (x, ankle.y + 0.11, 0.045), (x + (k - 1.5) * 0.012, ankle.y + 0.23, 0.02)],
                             [0.027, 0.022, 0.011], stained([(0, 0, 0.1), (0, 0, 0.0)]), mat, sides=6, rings=10))
        out["leg_%s_paw" % side] = join(foot, "foot")
    return out


def skull(mat, glow):
    H = HEAD
    clay = [Blob(H + V((0, -0.04, 0.035)), H + V((0, 0.03, 0.04)), 0.135, 0.128, BONE, "head", (1.0, 1.0, 0.95)),
            Blob(H + V((0, 0.085, -0.02)), H + V((0, 0.115, -0.085)), 0.085, 0.062, BONE, "head", (1.15, 0.85, 1)),
            Blob(H + V((-0.092, 0.085, -0.055)), H + V((-0.075, 0.12, -0.07)), 0.038, 0.030, BONE, "head"),
            Blob(H + V((0.092, 0.085, -0.055)), H + V((0.075, 0.12, -0.07)), 0.038, 0.030, BONE, "head")]
    dome = skin("skull", clay, mat, voxel=0.008, smooth=5, tris=3000)

    def shade(p, n, c):
        q = p - H
        for s in (-1, 1):  # deep in the sockets the bone is black
            d = math.hypot((q.x - s * 0.056) * 1.0, (q.z + 0.005) * 1.15)
            if q.y > 0.06 and d < 0.058:
                return mix(BLACK, c, max(0.0, (d - 0.042) / 0.016))
        if q.y > 0.11 and abs(q.x) < 0.028 * (1 - (q.z + 0.07) * 14) and -0.095 < q.z < -0.04:
            return BLACK  # the nose
        return mix(c, SOIL, max(0.0, noise.noise(p * 11.0) - 0.15) * 1.4)

    paint(dome, clay, shade=shade, sharp=0.012)
    parts = [dome]
    for s in (-1, 1):
        rim = [(H.x + s * 0.056 + 0.050 * math.cos(a), H.y + 0.148 - 0.02 * abs(math.cos(a)), H.z - 0.003 + 0.045 * math.sin(a) + (0.012 if math.sin(a) > 0 else 0) * s * -s)
               for a in (i * math.pi / 6 for i in range(13))]
        parts.append(tube("rim", rim, [0.013, 0.013], BONE_DARK, mat, sides=6, rings=30))
        brow = [(H.x + s * 0.008, H.y + 0.168, H.z + 0.030), (H.x + s * 0.060, H.y + 0.158, H.z + 0.058), (H.x + s * 0.118, H.y + 0.095, H.z + 0.040)]
        parts.append(tube("brow", brow, [0.015, 0.026, 0.012], BONE, mat, sides=8, rings=12))  # drawn down: a scowl
    for k in range(9):  # upper teeth, uneven, the eye teeth long
        x = (k - 4) * 0.018
        y = H.y + 0.165 - x * x * 9
        long = 0.052 if k in (2, 6) else 0.030 + rnd.uniform(-0.006, 0.006)
        parts.append(tube("tooth", [(x, y, H.z - 0.108), (x * 1.04, y + 0.004, H.z - 0.108 - long)], [0.0095, 0.002], mix(BONE, (1, 0.95, 0.8), 0.4), mat, sides=6))
    eyes = [ball("eye", (s * 0.056, H.y + 0.138, H.z - 0.006), 0.019, EYE, glow, sub=2) for s in (-1, 1)]

    jaw = []
    for s in (-1, 1):
        pts = [(s * 0.105, H.y + 0.0, H.z - 0.075), (s * 0.095, H.y + 0.035, H.z - 0.175), (s * 0.05, H.y + 0.125, H.z - 0.205), (0, H.y + 0.145, H.z - 0.205)]
        jaw.append(tube("mandible", pts, [0.022, 0.032, 0.026, 0.030], BONE_DARK, mat, sides=8, rings=18, flat=0.75))
    for k in range(8):
        x = (k - 3.5) * 0.018
        y = H.y + 0.145 - x * x * 8
        jaw.append(tube("tooth", [(x, y, H.z - 0.19), (x, y + 0.004, H.z - 0.19 + 0.028 + rnd.uniform(-0.006, 0.008))], [0.009, 0.002], BONE, mat, sides=6))
    return join(parts, "skull"), join(eyes, "eyes"), join(jaw, "jaw")


def shell(name, centre, rows, cols, point, colour, mat, both=True):
    """A thin curved plate: point(u, v) gives the offset from `centre`."""
    bm = bmesh.new()
    grid = [[bm.verts.new(V(centre) + V(point(i / cols, j / rows))) for i in range(cols + 1)] for j in range(rows + 1)]
    for j in range(rows):
        for i in range(cols):
            q = (grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i])
            bm.faces.new(q)
    bm.verts.ensure_lookup_table()
    back = bmesh.ops.duplicate(bm, geom=bm.faces[:])
    faces = [g for g in back["geom"] if isinstance(g, bmesh.types.BMFace)]
    bmesh.ops.reverse_faces(bm, faces=faces)
    bm.normal_update()
    for v in [g for g in back["geom"] if isinstance(g, bmesh.types.BMVert)]:
        v.co += v.normal * 0.012
    bm.verts.index_update()
    cols_ = [colour(v.co - V(centre)) for v in bm.verts]
    ob = new_object(name, bm, mat)
    set_colors(ob, cols_)
    return ob


def patina(p):
    n = noise.noise(p * 13.0 + V((3, 1, 2))) + 0.5 * noise.noise(p * 31.0)
    c = mix(BRONZE, VERDIGRIS, max(0.0, min(1.0, (n - 0.05) * 3.0)))
    return mix(c, BRONZE_DARK, max(0.0, min(1.0, (-n - 0.25) * 2.5)))


def helm(mat):
    H = HEAD

    def dome(u, v):  # from the crown down to the neck guard, open over the face
        az = math.pi * 0.36 + u * math.pi * 1.28  # 0 is ahead: the opening is either side of it
        el = math.pi / 2 - v * (math.pi / 2 + 0.55)
        low = max(0.0, -el / 0.55)
        r = 0.158 + 0.025 * low * max(0.0, -math.cos(az))  # flared behind
        return (math.sin(az) * r * math.cos(el), math.cos(az) * r * math.cos(el) * 1.08 - 0.01, math.sin(el) * 0.160 + 0.04)

    def cap(u, v):  # the brow of the helm, over the eyes
        az = -math.pi * 0.36 + u * math.pi * 0.72
        el = math.pi / 2 - v * (math.pi / 2 - 0.50)
        return (math.sin(az) * 0.158 * math.cos(el), math.cos(az) * 0.162 * math.cos(el) * 1.08 - 0.01, math.sin(el) * 0.160 + 0.04)

    parts = [shell("helm", H, 10, 20, dome, patina, mat), shell("helmfront", H, 6, 8, cap, patina, mat)]
    ridge = [(0, H.y + math.cos(a) * 0.185 - 0.01, H.z + 0.04 + math.sin(a) * 0.19) for a in (0.62 + i * 0.26 for i in range(10))]
    parts.append(tube("ridge", ridge, [0.018, 0.022, 0.016], BRONZE_DARK, mat, sides=8, rings=30))
    def plume(dx, lift, r, colour):  # the crest: one full brush, curving over and down behind
        path = []
        for i in range(8):
            a = 0.78 + i / 7 * 2.0
            path.append((dx, H.y + math.cos(a) * (0.19 + lift) - 0.01, H.z + 0.04 + math.sin(a) * (0.195 + lift)))
        path += [(dx, H.y - 0.27, H.z - 0.06), (dx, H.y - 0.30, H.z - 0.20)]
        parts.append(tube("plume", path, [r * 0.35, r * 0.8, r, r, r * 0.9, r * 0.75, r * 0.25],
                          lambda t, a_: mix(colour, CRIMSON_DARK, 0.5 * max(0.0, math.sin(t * 60 + a_ * 2))), mat, sides=14, flat=0.55, rings=48))

    plume(0.0, 0.085, 0.085, CRIMSON)
    plume(0.022, 0.05, 0.055, CRIMSON_DARK)
    plume(-0.022, 0.05, 0.055, CRIMSON_DARK)
    return join(parts, "helm")


def shield(mat):
    """A split round shield on the left forearm, a bite out of its rim."""
    c = V((-0.66, 0.27, 1.16))
    face = V((-0.35, 1.0, 0.08)).normalized()
    x = face.orthogonal().normalized()
    y = face.cross(x)

    def point(u, v):
        a = u * 2 * math.pi
        bite = 1.0 - 0.42 * max(0.0, 1 - abs(math.atan2(math.sin(a - 1.1), math.cos(a - 1.1))) / 0.55) - 0.04 * noise.noise(V((a * 4, 0, 0)))
        r = v * 0.40 * (bite if v > 0.6 else 1.0)
        return x * math.cos(a) * r + y * math.sin(a) * r + face * (0.09 * (1 - v * v))

    def colour(p):
        r = (p - face * p.dot(face)).length
        if r > 0.34:
            return patina(p * 1.7)
        lam = abs(math.atan2(p.dot(y), p.dot(x)))
        return mix(patina(p), CRIMSON_DARK, 0.75 if 0.12 < r < 0.27 and noise.noise(p * 8) > -0.2 else 0.0)

    parts = [shell("shield", c, 10, 36, point, colour, mat)]
    rim = [c + V(point(i / 36, 1.0)) for i in range(37)]
    parts.append(tube("rim", rim, [0.024, 0.024], BRONZE_DARK, mat, sides=8, rings=90))
    parts.append(ball("boss", c + face * 0.11, 0.08, BRONZE, mat, (1, 1, 1), sub=3))
    for k in range(10):
        a = k * 2 * math.pi / 10
        parts.append(ball("rivet", c + V(point(k / 10, 0.9)) + face * 0.015, 0.016, BRONZE, mat, sub=1))
    crack = [c + V(point(0.62, t)) + face * 0.02 for t in (0.05, 0.3, 0.55, 0.8, 1.0)]
    for i, p in enumerate(crack):
        crack[i] = p + x * rnd.uniform(-0.035, 0.035)
    parts.append(tube("crack", crack, [0.006, 0.012, 0.01], BLACK, mat, sides=5, rings=20))
    return join(parts, "shield")


def sword(mat):
    """A leaf-bladed sword in the right hand, held low and forward, notched."""
    grip = V((0.56, 0.255, 0.94))
    d = V((0.06, 0.82, 0.56)).normalized()
    parts = [tube("grip", [grip - d * 0.10, grip + d * 0.08], [0.028, 0.028], LEATHER, mat, sides=8),
             ball("pommel", grip - d * 0.13, 0.042, BRONZE, mat, sub=2)]
    side = d.cross(V((0, 0, 1))).normalized()
    parts.append(tube("guard", [grip + d * 0.09 - side * 0.11, grip + d * 0.11, grip + d * 0.09 + side * 0.11], [0.022, 0.034, 0.022], BRONZE_DARK, mat, sides=8))
    path = [grip + d * t for t in (0.10, 0.22, 0.42, 0.58, 0.72, 0.86)]
    parts.append(tube("blade", path, [0.040, 0.036, 0.062, 0.070, 0.045, 0.002],
                      lambda t, a: mix(patina(V((t * 0.6, a * 0.1, 0))), (0.86, 0.74, 0.48), 0.7 if abs(math.cos(a)) > 0.93 else 0.0), mat, sides=12, flat=0.16, rings=30))
    return join(parts, "sword")


def trappings(mat):
    """A rotted leather belt with bronze-studded strips, one greave, a torn cloak, and the roots that came up with him."""
    hips, chest, shin = [], [], []
    ring = [(0.21 * math.cos(a), 0.135 * math.sin(a) + 0.005, 1.14) for a in (i * math.pi / 8 for i in range(17))]
    hips.append(tube("belt", ring, [0.033, 0.033], LEATHER, mat, sides=8, rings=40, flat=1.6))
    for i in range(15):
        a = math.pi * 2 * i / 15 + 0.2
        root = V((0.215 * math.cos(a), 0.14 * math.sin(a) + 0.005, 1.12))
        out = V((math.cos(a), math.sin(a), 0))
        ln = rnd.uniform(0.20, 0.40)
        end = root + out * 0.07 + V((0, 0, -ln))
        hips.append(tube("strap", [root, root.lerp(end, 0.5) + out * 0.02, end], [0.045, 0.040, 0.020], LEATHER if i % 4 else CRIMSON_DARK, mat, sides=6, flat=0.18))
        hips.append(ball("stud", root.lerp(end, 0.7) + out * 0.025, 0.017, BRONZE, mat, sub=1))
    def drape(u, v):  # off both shoulders, falling in folds, the hem torn
        hem = 0.98 + 0.20 * noise.noise(V((u * 6.0, 0.3, 0))) - 0.30 * max(0.0, 1 - abs(u - 0.68) / 0.12)
        x = (0.30 - 0.60 * u) * (1.0 + 0.35 * v)
        fold = math.sin(u * math.pi * 7) * 0.035 * v
        y = -0.13 - 0.08 * math.sin(u * math.pi) - 0.22 * v ** 1.4 + fold
        return (x, y, -hem * v + 0.02 * math.sin(u * math.pi))

    chest.append(shell("cloak", (0, 0, 1.81), 12, 28, drape,
                       lambda p: mix(CRIMSON, CRIMSON_DARK, max(0.0, min(1.0, 0.5 + 0.8 * math.sin(p.x * 34) - p.z * 0.2))) if p.z > -0.9 else mix(CRIMSON_DARK, SOIL, 0.6), mat))
    for s in (1,):  # a greave on the right shin
        chest_h = []
        def plate(u, v):
            a = -1.9 + u * 3.8
            z = 0.56 - v * 0.42
            r = 0.072 - 0.018 * v
            y = 0.10 - 0.12 * v
            return (math.sin(a) * r, y + math.cos(a) * r, z)
        shin.append(shell("greave", (s * 0.25, 0, 0), 8, 10, plate, patina, mat))
    for k in range(9):  # roots and clods
        z = rnd.uniform(1.25, 1.75)
        s = rnd.choice((-1, 1))
        a = V((s * rnd.uniform(0.02, 0.22), rnd.uniform(0.0, 0.17), z))
        b = a + V((s * rnd.uniform(0.02, 0.12), rnd.uniform(-0.02, 0.06), -rnd.uniform(0.1, 0.3)))
        chest.append(tube("root", [a, a.lerp(b, 0.5) + V((rnd.uniform(-0.04, 0.04), 0.04, 0)), b, b + V((0, 0, -0.08))],
                          [0.012, 0.010, 0.007, 0.001], SOIL, mat, sides=5, rings=12))
    return join(hips, "belt"), join(chest, "cloak"), join(shin, "greave")


def build():
    reset()
    mat = material("bone", 0.8)
    metal = material("bronze", 0.42)
    glow = material("eyes", 0.3, emit=EYE)
    rnd.seed(21)
    body = torso(mat)
    limb = limbs(mat)
    head, eyes, jaw = skull(mat, glow)
    hat = helm(metal)
    ward = shield(metal)
    blade = sword(metal)
    belt, cloak, greave = trappings(mat)

    pieces = [(ob, name) for name, ob in body.items()] + [(ob, name) for name, ob in limb.items()]
    pieces += [(head, "head"), (eyes, "head"), (jaw, "jaw"), (hat, "head"), (ward, "fore_l"), (blade, "hand_r"),
               (belt, "hips"), (cloak, "chest"), (greave, "leg_r_lo")]
    pivot = V((0, -0.02, 1.12))
    stoop = Matrix.Rotation(-0.20, 3, "X")  # he stoops toward you, chin out
    upright = {"hips", "root"}
    for ob, name in pieces:
        if name not in upright and not name.startswith("leg"):
            for v in ob.data.vertices:
                v.co = pivot + stoop @ (v.co - pivot)
    bake_occlusion([ob for ob, _ in pieces if ob is not eyes], reach=0.16, strength=0.5)
    rig = skeleton([(n, head_at if n in upright or n.startswith("leg") else tuple(pivot + stoop @ (V(head_at) - pivot)), up) for n, head_at, up in BONES])
    for ob, name in pieces:
        weigh_one(ob, name)
    near = join([ob for ob, _ in pieces], "near")
    bind(near, rig)
    far = near.copy()
    far.data = near.data.copy()
    far.name = "far"
    bpy.context.scene.collection.objects.link(far)
    far.modifiers.clear()
    d = far.modifiers.new("decimate", "DECIMATE")
    d.ratio = 0.2
    apply_modifiers(far)
    bind(far, rig)
    print("triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "monster_spartos.glb")
    export(os.path.normpath(out))
    print("wrote", os.path.normpath(out), os.path.getsize(os.path.normpath(out)) // 1024, "KB")
