"""The line soldiers: a Theban spearman and an Athenian hoplite, one build with two dressings.
    python tools/assets/blender/soldier.py     # writes assets/models/unit_theban_spearman.glb and unit_athenian_hoplite.glb
Few triangles (sixty and more stand on the field at once) and every piece hangs on one bone, so the armour never
stretches. client/scripts/soldier_rig.gd moves them. Thebes: bronze cap, ivory shield bitten in at the sides, wine
purple. Athens: tall white crest, round blue shield, azure.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403

SKIN, HAIR, LEATHER, WOOD = (0.82, 0.60, 0.44), (0.12, 0.07, 0.05), (0.36, 0.20, 0.09), (0.55, 0.36, 0.17)
BRONZE, BRONZE_DARK, IRON = (0.88, 0.62, 0.22), (0.52, 0.34, 0.12), (0.78, 0.80, 0.84)

SIDES = {
    "theban_spearman": dict(cloth=(0.56, 0.10, 0.46), cloth_dark=(0.32, 0.04, 0.28), armour=(0.42, 0.26, 0.14),
                            armour_dark=(0.22, 0.13, 0.07), shield=(0.93, 0.87, 0.68), rim=(0.45, 0.07, 0.38), emblem=(0.45, 0.07, 0.38)),
    "athenian_hoplite": dict(cloth=(0.10, 0.45, 0.95), cloth_dark=(0.05, 0.24, 0.62), armour=(0.95, 0.94, 0.88),
                             armour_dark=(0.68, 0.66, 0.60), shield=(0.12, 0.48, 0.96), rim=(0.92, 0.70, 0.26), emblem=(0.97, 0.97, 0.94)),
}

BONES = [("root", (0, 0, 0), None), ("hips", (0, 0, 0.96), "root"), ("chest", (0, 0, 1.12), "hips"), ("head", (0, 0.01, 1.53), "chest"),
         ("arm_r", (0.28, 0, 1.42), "chest"), ("fore_r", (0.36, -0.02, 1.14), "arm_r"), ("spear", (0.40, 0.24, 1.08), "fore_r"),
         ("arm_l", (-0.28, 0, 1.42), "chest"), ("fore_l", (-0.37, 0.02, 1.15), "arm_l"),
         ("leg_l_up", (-0.13, 0, 0.94), "hips"), ("leg_l_lo", (-0.14, 0.01, 0.52), "leg_l_up"),
         ("leg_r_up", (0.13, 0, 0.94), "hips"), ("leg_r_lo", (0.14, 0.01, 0.52), "leg_r_up")]


class Kit:
    def __init__(self, mat):
        self.mat, self.parts = mat, []

    def add(self, bone, ob):
        weigh_one(ob, bone)
        self.parts.append(ob)
        return ob

    def limb(self, bone, path, radii, color, sides=7, flat=1.0, rings=None):
        return self.add(bone, tube("limb", path, radii, color, self.mat, sides=sides, flat=flat, rings=rings or len(path) * 2))

    def ball(self, bone, center, r, color, stretch=(1, 1, 1), sub=2):
        return self.add(bone, ball("ball", center, r, color, self.mat, stretch, sub))

    def mesh(self, bone, verts, faces, colors):
        bm = bmesh.new()
        vs = [bm.verts.new(V(v)) for v in verts]
        for f in faces:
            bm.faces.new([vs[i] for i in f])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        ob = new_object("sheet", bm, self.mat)
        set_colors(ob, colors)
        return self.add(bone, ob)


LEAN = math.radians(24)  # the top of a shield tips back towards its bearer, so a high camera sees the face


def lean(v, center):
    y, z = v[1] - center[1], v[2] - center[2]
    return (v[0], center[1] + y * math.cos(LEAN) - z * math.sin(LEAN), center[2] + y * math.sin(LEAN) + z * math.cos(LEAN))


def shield(kit, center, half_w, half_h, bite, face, rim, depth=0.10, n=24):
    """A dished shield facing forward; `bite` takes a scallop out of each side (the Boeotian shape)."""
    cx, cy, cz = center
    rings = [(0.0, 1.0), (0.45, 0.86), (0.78, 0.50), (0.86, 0.30), (1.0, 0.0)]  # (out from the middle, forward of the edge)
    verts, colors, faces = [], [], []
    for k, (r, f) in enumerate(rings):
        for i in range(n):
            a = 2 * math.pi * i / n
            cut = 1.0 - bite * math.exp(-(math.sin(a) / 0.30) ** 2)
            verts.append((cx + math.cos(a) * half_w * r * cut, cy + depth * f, cz + math.sin(a) * half_h * r))
            colors.append(rim if k >= 3 else face)
    back = len(verts)
    verts.append((cx, cy - 0.015, cz))
    colors.append(LEATHER)
    for k in range(len(rings) - 1):
        for i in range(n):
            j = (i + 1) % n
            faces.append((k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i))
    last = (len(rings) - 1) * n
    faces += [(last + i, last + (i + 1) % n, back) for i in range(n)]
    kit.mesh("fore_l", [lean(v, center) for v in verts], faces, colors)


def cloak(kit, color, dark):
    verts, colors, faces = [], [], []
    rows = [(1.47, 0.22, -0.13), (1.22, 0.25, -0.22), (0.90, 0.28, -0.24), (0.55, 0.31, -0.28)]
    for r, (z, w, y) in enumerate(rows):
        for i in range(5):
            u = i / 4 * 2 - 1
            verts.append((u * w, y + 0.07 * u * u - (0.035 if i % 2 and r else 0.0), z))
            colors.append(dark if r == 3 or (i % 2 and r) else color)
    for r in range(len(rows) - 1):
        for i in range(4):
            a = r * 5 + i
            faces.append((a, a + 1, a + 6, a + 5))
            faces.append((a + 5, a + 6, a + 1, a))  # seen from both sides
    bm_verts = verts + [(x, y + 0.012, z) for x, y, z in verts]
    faces = faces[::2] + [tuple(len(verts) + i for i in f) for f in faces[1::2]]
    kit.mesh("chest", bm_verts, faces, colors + colors)


def body(kit, c):
    for s, side in ((-1, "l"), (1, "r")):
        up, lo = "leg_%s_up" % side, "leg_%s_lo" % side
        kit.limb(up, [(s * 0.12, 0, 0.98), (s * 0.135, 0.01, 0.74), (s * 0.14, 0.01, 0.50)], [0.115, 0.095, 0.068], SKIN)
        kit.limb(lo, [(s * 0.14, 0.01, 0.54), (s * 0.14, 0.02, 0.36), (s * 0.14, 0.0, 0.10)], [0.075, 0.088, 0.052], BRONZE)  # greaves
        kit.ball(lo, (s * 0.14, 0.035, 0.53), 0.078, BRONZE_DARK)
        kit.limb(lo, [(s * 0.14, -0.06, 0.055), (s * 0.14, 0.08, 0.055), (s * 0.14, 0.19, 0.035)], [0.062, 0.068, 0.038], LEATHER, flat=0.8)
    # the kilt: a skirt of cloth with strips of leather over it
    kit.limb("hips", [(0, 0, 1.08), (0, 0, 0.90), (0, 0, 0.74)], [0.20, 0.25, 0.29], c["cloth"], sides=10, flat=0.72)
    for i in range(10):
        a = 2 * math.pi * (i + 0.5) / 10
        d = V((math.cos(a), math.sin(a) * 0.72, 0))
        kit.limb("hips", [V((0, 0, 1.0)) + d * 0.235, V((0, 0, 0.79)) + d * 0.30], [0.05, 0.045], c["armour_dark"], sides=4, flat=0.4, rings=2)
    kit.limb("chest", [(0, 0, 1.03), (0, 0, 1.22), (0, 0.01, 1.40), (0, 0, 1.52)], [0.19, 0.23, 0.265, 0.13], c["armour"], sides=10, flat=0.66, rings=7)
    kit.limb("chest", [(0, 0, 1.035), (0, 0, 1.095)], [0.215, 0.218], BRONZE, sides=10, flat=0.70, rings=2)  # belt
    kit.limb("chest", [(0, 0, 1.50), (0, 0.005, 1.57)], [0.072, 0.066], SKIN, rings=2)
    for s, side in ((-1, "l"), (1, "r")):
        arm, fore = "arm_%s" % side, "fore_%s" % side
        kit.ball(arm, (s * 0.285, 0, 1.425), 0.125, c["cloth"], (1.05, 1.0, 0.85))  # shoulder guard, in the side's colour
        kit.ball(arm, (s * 0.30, 0, 1.385), 0.105, BRONZE, (1.05, 1.05, 0.5))
        kit.limb(arm, [(s * 0.29, 0, 1.40), (s * 0.36, -0.02, 1.14)], [0.082, 0.062], SKIN, rings=3)
    kit.limb("fore_r", [(0.36, -0.02, 1.14), (0.40, 0.22, 1.08)], [0.068, 0.048], SKIN, rings=3)
    kit.ball("fore_r", (0.40, 0.245, 1.08), 0.062, SKIN, (1, 1, 1), 1)
    kit.limb("fore_l", [(-0.37, 0.02, 1.15), (-0.34, 0.23, 1.11)], [0.068, 0.050], SKIN, rings=3)
    # spear: held upright; the game levels it to thrust
    kit.limb("spear", [(0.40, 0.25, 0.22), (0.40, 0.25, 2.38)], [0.030, 0.030], WOOD, sides=5, rings=2)
    kit.limb("spear", [(0.40, 0.25, 2.34), (0.40, 0.25, 2.46), (0.40, 0.25, 2.66)], [0.030, 0.062, 0.001], IRON, sides=4, flat=0.3, rings=5)
    kit.limb("spear", [(0.40, 0.25, 0.26), (0.40, 0.25, 0.14)], [0.028, 0.001], BRONZE, sides=5, rings=2)


def face(kit):
    kit.ball("head", (0, 0.015, 1.66), 0.135, SKIN, (0.92, 0.98, 1.08))
    for s in (-1, 1):
        kit.ball("head", (s * 0.048, 0.138, 1.675), 0.018, (0.05, 0.03, 0.02), (1.2, 0.6, 0.8), 1)
    kit.limb("head", [(-0.085, 0.09, 1.60), (0, 0.13, 1.55), (0.085, 0.09, 1.60)], [0.030, 0.062, 0.030], HAIR, sides=6, rings=5)  # beard


def theban_head(kit, c):
    face(kit)
    # the pilos: a plain bronze cone with a broad lip and a purple knot on top
    kit.limb("head", [(0, 0, 1.70), (0, 0, 1.745)], [0.205, 0.175], BRONZE_DARK, sides=12, rings=2)
    kit.limb("head", [(0, 0, 1.735), (0, 0, 1.83), (0, -0.01, 1.93)], [0.158, 0.11, 0.015], BRONZE, sides=10, rings=5)
    kit.limb("head", [(0, -0.01, 1.91), (0, -0.09, 2.01), (0, -0.22, 1.93), (0, -0.29, 1.70), (0, -0.30, 1.50)], [0.030, 0.062, 0.080, 0.062, 0.006],
             c["cloth"], sides=6, flat=0.8, rings=8)


def athenian_head(kit, c):
    face(kit)
    # a closed bronze helm: cheek pieces, nose bar and a tall crest of white horsehair, front to back
    kit.ball("head", (0, -0.005, 1.715), 0.158, BRONZE, (1.0, 1.06, 0.92))
    for s in (-1, 1):
        kit.limb("head", [(s * 0.135, 0.02, 1.69), (s * 0.105, 0.10, 1.58)], [0.062, 0.028], BRONZE, sides=5, flat=0.45, rings=2)
    kit.limb("head", [(0, 0.165, 1.73), (0, 0.158, 1.63)], [0.020, 0.014], BRONZE, sides=4, rings=2)
    crest = [(0, 0.18, 1.84), (0, 0.13, 2.06), (0, -0.04, 2.16), (0, -0.22, 2.06), (0, -0.31, 1.82), (0, -0.30, 1.55)]
    verts, colors, faces = [], [], []
    for i, p in enumerate(crest):
        q = V(p)
        base = V((0, -0.005, 1.74))
        inner = base + (q - base) * 0.62
        for x, v, col in ((-0.022, inner, BRONZE_DARK), (-0.062, q, (0.97, 0.97, 0.95)), (0.062, q, (0.97, 0.97, 0.95)), (0.022, inner, BRONZE_DARK)):
            verts.append((x, v.y, v.z))
            colors.append(col)
    for i in range(len(crest) - 1):
        a = i * 4
        for j in range(4):
            faces.append((a + j, a + (j + 1) % 4, a + 4 + (j + 1) % 4, a + 4 + j))
    faces += [(0, 3, 2, 1), tuple((len(crest) - 1) * 4 + j for j in range(4))]
    kit.mesh("head", verts, faces, colors)


def on_shield(kit, center, ob):
    """Lean a piece of a shield's blazon along with the shield."""
    for v in ob.data.vertices:
        v.co = lean(v.co, center)
    return ob


def theban_arms(kit, c):
    shield(kit, (-0.20, 0.30, 1.08), 0.43, 0.64, 0.46, c["shield"], c["rim"])
    # the club of Heracles
    mid = (-0.20, 0.30, 1.08)
    on_shield(kit, mid, kit.limb("fore_l", [(-0.28, 0.415, 0.74), (-0.20, 0.425, 1.08), (-0.10, 0.41, 1.43)], [0.032, 0.058, 0.115],
                                 c["emblem"], sides=7, flat=0.45, rings=6))
    for x, z, r in [(-0.185, 1.35, 0.045), (-0.02, 1.33, 0.04), (-0.17, 1.17, 0.038)]:
        on_shield(kit, mid, kit.ball("fore_l", (x, 0.425, z), r, c["emblem"], (1, 0.5, 1), 1))


def athenian_arms(kit, c):
    shield(kit, (-0.20, 0.30, 1.14), 0.48, 0.48, 0.0, c["shield"], c["rim"])
    # the owl of Athena, in white: a squat body, gold eyes under a frowning brow
    mid = (-0.20, 0.30, 1.14)
    x0 = mid[0]
    on_shield(kit, mid, kit.ball("fore_l", (x0, 0.395, 1.07), 0.15, c["emblem"], (0.9, 0.22, 1.25)))
    on_shield(kit, mid, kit.ball("fore_l", (x0, 0.400, 1.25), 0.135, c["emblem"], (1.15, 0.25, 0.8)))
    for s in (-1, 1):
        on_shield(kit, mid, kit.ball("fore_l", (x0 + s * 0.064, 0.430, 1.245), 0.044, BRONZE, (1, 0.35, 1), 1))
        on_shield(kit, mid, kit.ball("fore_l", (x0 + s * 0.064, 0.446, 1.243), 0.019, (0.03, 0.03, 0.08), (1, 0.5, 1), 1))
        on_shield(kit, mid, kit.limb("fore_l", [(x0 + s * 0.005, 0.45, 1.265), (x0 + s * 0.175, 0.415, 1.355)], [0.026, 0.008], c["cloth_dark"],
                                     sides=4, flat=0.5, rings=2))
        on_shield(kit, mid, kit.limb("fore_l", [(x0 + s * 0.11, 0.41, 1.08), (x0 + s * 0.17, 0.39, 0.93)], [0.040, 0.004], c["emblem"],
                                     sides=4, flat=0.3, rings=2))  # folded wing tips
    on_shield(kit, mid, kit.limb("fore_l", [(x0, 0.445, 1.23), (x0, 0.45, 1.17)], [0.022, 0.001], BRONZE, sides=4, rings=2))


def build(name="theban_spearman"):
    reset()
    mat = material("cloth", 0.7)
    c = SIDES[name]
    kit = Kit(mat)
    body(kit, c)
    cloak(kit, c["cloth"], c["cloth_dark"])
    theban = name.startswith("theban")
    (theban_head if theban else athenian_head)(kit, c)
    (theban_arms if theban else athenian_arms)(kit, c)
    bake_occlusion(kit.parts, rays=14, reach=0.25, strength=0.35)
    near = join(kit.parts, "near")
    for p in near.data.polygons:
        p.use_smooth = False
    rig = skeleton(BONES)
    bind(near, rig)
    far = near.copy()
    far.data = near.data.copy()
    far.name = "far"
    bpy.context.scene.collection.objects.link(far)
    far.modifiers.clear()
    d = far.modifiers.new("decimate", "DECIMATE")
    d.ratio = 0.45
    apply_modifiers(far)
    bind(far, rig)
    print(name, "triangles near", triangles(near), "far", triangles(far))
    return near, far, rig


if __name__ == "__main__":
    for name in SIDES:
        build(name)
        out = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "unit_%s.glb" % name))
        export(out)
        print("wrote", out, os.path.getsize(out) // 1024, "KB")
