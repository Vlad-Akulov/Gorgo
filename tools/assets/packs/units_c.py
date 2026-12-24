"""Units C: Spartan hoplite line, champion, helot runner, peltast, krypteia scout,
cavalry, war horse, Leonidas, corpse and first-person arms.

Colour plan (2 flat materials): A = crimson (tunic, cloak, shield face, crest, horse
blanket), B = bronze/tan (skin, armour, shield rim, spear heads, horse coat).
"""
import math

from mesh import Mesh
from registry import asset

SPARTA = ((0.62, 0.10, 0.10), (0.72, 0.52, 0.22))
PI = math.pi
R = SPARTA[0], SPARTA[1]


# ---- local helpers (builders face +Z, y up) ------------------------------------

def hexa(m, mat, p):
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    tris = []
    for a, b, c, d in faces:
        tris += [(p[a], p[b], p[c]), (p[a], p[c], p[d])]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def tbox(m, mat, y0, y1, w0, d0, w1, d1, cx=0.0, cz0=0.0, cz1=0.0):
    p = []
    for xi in (-1, 1):
        for yi in (0, 1):
            for zi in (-1, 1):
                w, d, y, cz = (w0, d0, y0, cz0) if yi == 0 else (w1, d1, y1, cz1)
                p.append((cx + xi * w, y, cz + zi * d))
    hexa(m, mat, p)


def tube(m, mat, p0, p1, r0, r1=None, seg=6):
    r1 = r0 if r1 is None else r1
    d = [p1[i] - p0[i] for i in range(3)]
    L = math.sqrt(sum(x * x for x in d)) or 1e-6
    d = [x / L for x in d]
    ref = (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0)
    u = [d[1] * ref[2] - d[2] * ref[1], d[2] * ref[0] - d[0] * ref[2], d[0] * ref[1] - d[1] * ref[0]]
    ul = math.sqrt(sum(x * x for x in u))
    u = [x / ul for x in u]
    v = [d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0]]
    ring = lambda c, r: [tuple(c[k] + r * (math.cos(2 * PI * i / seg) * u[k] + math.sin(2 * PI * i / seg) * v[k]) for k in range(3)) for i in range(seg)]
    b, t = ring(p0, r0), ring(p1, r1)
    tris = []
    for i in range(seg):
        j = (i + 1) % seg
        tris.append((b[i], t[i], b[j]))
        if r1 > 1e-6:
            tris.append((b[j], t[i], t[j]))
            tris.append((tuple(p1), t[j], t[i]))
        tris.append((tuple(p0), b[i], b[j]))
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def place(m, sub, off=(0, 0, 0), ry=0.0, s=1.0):
    """Copy every triangle of sub into m, rotated about Y, scaled, then moved."""
    c, sn = math.cos(ry), math.sin(ry)
    m.materials.update(sub.materials)
    for k, ts in sub.tris.items():
        out = m.tris.setdefault(k, [])
        for t in ts:
            out.append(tuple(((v[0] * c + v[2] * sn) * s + off[0], v[1] * s + off[1], (-v[0] * sn + v[2] * c) * s + off[2]) for v in t))


def scale_all(m, s):
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0] * s, v[1] * s, v[2] * s) for v in t) for t in ts]


def drop_to_ground(m):
    lo, _ = m.bounds()
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo[1], v[2]) for v in t) for t in ts]


def arm(m, mat, S, H, r=0.05, bend=(0, -0.08, 0.05)):
    E = tuple((S[i] + H[i]) / 2 + bend[i] for i in range(3))
    tube(m, mat, S, E, r * 1.15, r * 0.95)
    tube(m, mat, E, H, r * 0.95, r * 0.8)
    m.sphere(mat, H, r, 2, 5)


def aspis(m, A, B, pos, r, tilt=0.0):
    """Round shield facing +Z: bronze rim, crimson face, boss and lambda in bronze."""
    rot = (PI / 2 + tilt, 0, 0)
    m.cyl(B, pos, r, 0.05, 12, rot=rot)
    # face sits slightly forward of the rim
    fz = (pos[0], pos[1] + 0.0, pos[2] + 0.03)
    m.cyl(A, fz, r * 0.86, 0.05, 12, rot=rot)
    m.sphere(B, (pos[0], pos[1], pos[2] + 0.1), r * 0.16, 2, 6)


def lambda_mark(m, B, cx, cy, z, h, t=0.035):
    """Lambda glyph (two strokes) centred on (cx, cy) at depth z, height h."""
    tube(m, B, (cx, cy + h / 2, z), (cx - h * 0.32, cy - h / 2, z), t, t, 4)
    tube(m, B, (cx - 0.03, cy + h * 0.05, z), (cx + h * 0.32, cy - h / 2, z), t, t, 4)


def spear(m, A, B, base, tip, hl=0.22, hr=0.035):
    tube(m, B, base, tip, 0.022, 0.02, 5)
    d = [tip[i] - base[i] for i in range(3)]
    L = math.sqrt(sum(x * x for x in d))
    d = [x / L for x in d]
    t2 = tuple(tip[i] + d[i] * hl for i in range(3))
    tube(m, B, tip, t2, hr, 0.0, 5)
    tube(m, B, base, tuple(base[i] - d[i] * 0.1 for i in range(3)), 0.03, 0.0, 5)  # butt spike


def helmet(m, A, B, kind="corinthian", cy=1.65):
    """Head + helmet at height cy. B is skin/bronze, A the crest."""
    m.sphere(B, (0, cy, 0), 0.115, 3, 8, squash=0.95)
    if kind == "bare":
        return
    if kind == "pilos":
        tube(m, B, (0, cy + 0.02, 0), (0, cy + 0.2, 0), 0.12, 0.03, 8)
        return
    m.sphere(B, (0, cy + 0.03, -0.01), 0.14, 3, 8, squash=0.95)
    m.box(B, (0, cy - 0.11, 0.1), (0.05, 0.14, 0.04))  # nasal
    for s in (-1, 1):
        m.box(B, (0.12 * s, cy - 0.17, 0.03), (0.03, 0.13, 0.15))
    if kind == "crest":
        tbox(m, B, cy + 0.12, cy + 0.17, 0.03, 0.17, 0.03, 0.16)
        tbox(m, A, cy + 0.16, cy + 0.42, 0.04, 0.22, 0.05, 0.1, 0, 0, -0.1)
    elif kind == "fan":  # transverse officer-style fan crest, ear to ear
        tbox(m, B, cy + 0.12, cy + 0.17, 0.03, 0.17, 0.03, 0.16)
        tbox(m, A, cy + 0.16, cy + 0.52, 0.1, 0.04, 0.34, 0.04)


def man(m, A, B, bulk=1.0, legs=True, greaves=True, tunic=True, bare_chest=False,
        cuirass=True, helm="crest", cape=0.0, hands=None, r=0.052, pose_stance=0.0):
    """Standing figure 1.8 m tall. hands = (left, right) world points or None."""
    sw = 0.27 * bulk
    if legs:
        for s in (-1, 1):
            tube(m, B, (0.1 * s, 0.9, 0), (0.1 * s, 0.1, 0.0), 0.075, 0.05)
            if greaves:
                tube(m, B, (0.1 * s, 0.5, 0.012), (0.1 * s, 0.1, 0.012), 0.088, 0.062)
                m.sphere(B, (0.1 * s, 0.52, 0.03), 0.06, 2, 5)
            m.box(B, (0.1 * s, 0, 0.04), (0.1, 0.07, 0.24))
    if tunic:
        tbox(m, A, 0.62, 1.0, 0.25 * bulk, 0.15, 0.2 * bulk, 0.13)
    torso_mat = B if (bare_chest or cuirass) else A
    tbox(m, torso_mat, 0.98, 1.5, 0.2 * bulk, 0.12, sw, 0.16)
    if cuirass and not bare_chest:
        for y in (1.2, 1.32):
            m.box(A, (0, y, 0.15), (0.34 * bulk, 0.03, 0.03))
    tbox(m, A, 0.96, 1.05, 0.215 * bulk, 0.14, 0.21 * bulk, 0.14)  # belt
    for s in (-1, 1):
        m.sphere(B, (sw * s, 1.45, 0), 0.075 * bulk, 2, 6)
    tube(m, B, (0, 1.48, 0), (0, 1.55, 0), 0.06, 0.05)
    helmet(m, A, B, helm)
    if cape:
        tbox(m, A, 0.45, 1.5, 0.17, 0.02, 0.3 * bulk, 0.02, 0, -0.27 * cape, -0.16 * cape)
    if hands:
        for s, h in zip((-1, 1), hands):
            if h is not None:
                arm(m, B, (sw * s, 1.45, 0), h, r)


def newsub(m):
    sub = Mesh()
    sub.materials = dict(m.materials)
    return sub


def hoof_leg(m, A, B, x, z, front):
    if front:
        tube(m, B, (x, 1.0, z), (x, 0.52, z + 0.03), 0.1, 0.06)
        tube(m, B, (x, 0.52, z + 0.03), (x, 0.08, z + 0.04), 0.055, 0.045)
    else:
        tube(m, B, (x, 1.05, z + 0.05), (x, 0.58, z - 0.1), 0.12, 0.065)
        tube(m, B, (x, 0.58, z - 0.1), (x, 0.08, z - 0.03), 0.055, 0.045)
    m.cyl(A, (x, 0, z + (0.04 if front else -0.03)), 0.065, 0.1, 6, r_top=0.05)  # hoof boot


def horse(m, A, B, barding=False):
    """Horse facing +Z, withers ~1.5 m, nose ~1.35 m forward of centre."""
    tbox(m, B, 0.85, 1.45, 0.26, 0.55, 0.28, 0.55, 0, -0.05, 0.0)
    m.sphere(B, (0, 1.15, 0.5), 0.33, 3, 8, squash=1.0)   # chest
    m.sphere(B, (0, 1.17, -0.5), 0.33, 3, 8, squash=1.0)  # haunch
    tube(m, B, (0, 1.3, 0.55), (0, 1.85, 0.95), 0.2, 0.11)   # neck
    tube(m, B, (0, 1.88, 0.93), (0, 1.55, 1.38), 0.12, 0.07)  # head
    m.sphere(B, (0, 1.52, 1.4), 0.075, 2, 6)  # muzzle
    for s in (-1, 1):
        tube(m, B, (0.06 * s, 1.95, 0.88), (0.08 * s, 2.1, 0.86), 0.03, 0.0, 4)  # ears
    tbox(m, A, 1.45, 1.98, 0.02, 0.1, 0.03, 0.03, 0, 0.56, 0.78)  # mane
    tube(m, A, (0, 1.4, -0.65), (0, 0.5, -0.92), 0.07, 0.025, 5)  # tail
    for s in (-1, 1):
        hoof_leg(m, A, B, 0.17 * s, 0.45, True)
        hoof_leg(m, A, B, 0.17 * s, -0.52, False)
    # crimson saddle blanket
    tbox(m, A, 1.4, 1.5, 0.3, 0.3, 0.29, 0.3, 0, -0.05, -0.05)
    tbox(m, A, 0.95, 1.42, 0.31, 0.3, 0.3, 0.3, 0, -0.05, -0.05)
    if barding:
        tbox(m, A, 1.35, 1.88, 0.09, 0.06, 0.07, 0.04, 0, 0.62, 0.86)  # chamfron-ish neck cover
    # bridle
    tube(m, A, (0.0, 1.62, 1.33), (0.0, 1.5, 1.36), 0.085, 0.085, 6)


# ---- 1. hoplite line --------------------------------------------------------------

@asset("spartan_hoplite_line", "sparta",
       "Shield-wall rank of three Spartan hoplites: overlapping aspides, spears overhead",
       R[0], R[1], 1.1)
def spartan_hoplite_line(m, A, B):
    for x, dz in ((-0.7, 0.0), (0.0, 0.05), (0.7, 0.0)):
        s = newsub(m)
        man(s, A, B, bulk=1.0, helm="crest",
            hands=((-0.28, 1.18, 0.32), (0.33, 1.9, 0.2)), r=0.05)
        # overhead spear, point down-forward over the shield rim
        spear(s, A, B, (0.33, 1.75, -0.3), (0.33, 2.0, 0.85), 0.2, 0.034)
        # big aspis, centre ahead of the chest
        aspis(s, A, B, (-0.2, 1.1, 0.3), 0.46)
        lambda_mark(s, B, -0.2, 1.1, 0.375, 0.4, 0.03)
        place(m, s, (x, 0, dz))


# ---- 2. champion -----------------------------------------------------------------

@asset("spartan_champion", "sparta",
       "Named Spartan champion: full bronze panoply, huge crest, long cloak, spear and aspis",
       R[0], R[1], 0.7)
def spartan_champion(m, A, B):
    s = newsub(m)
    man(s, A, B, bulk=1.2, helm="bare", cape=1.0,
        hands=((-0.3, 1.15, 0.38), (0.34, 1.2, 0.3)), r=0.062)
    # full helm built by hand, tall and wide
    tube(s, B, (0, 1.6, 0), (0, 1.78, 0), 0.15, 0.13, 8)
    s.sphere(B, (0, 1.78, -0.01), 0.15, 3, 8, squash=0.85)
    for sg in (-1, 1):
        s.box(B, (0.14 * sg, 1.5, 0.03), (0.04, 0.2, 0.2))
    s.box(B, (0, 1.58, 0.14), (0.06, 0.2, 0.04))
    tbox(s, B, 1.9, 1.96, 0.035, 0.22, 0.035, 0.2)
    tbox(s, A, 1.95, 2.45, 0.06, 0.26, 0.06, 0.1, 0, 0, -0.22)   # towering crest
    tbox(s, A, 2.25, 2.5, 0.05, 0.14, 0.05, 0.05, 0, -0.18, -0.22)
    # pauldrons
    for sg in (-1, 1):
        s.sphere(B, (0.35 * sg * 1.0, 1.5, 0), 0.15, 3, 7, squash=0.7)
    spear(s, A, B, (0.34, 0.1, -0.5), (0.34, 1.9, 1.0), 0.28, 0.04)
    aspis(s, A, B, (-0.4, 1.15, 0.35), 0.5)
    lambda_mark(s, B, -0.4, 1.15, 0.42, 0.5, 0.04)
    # bronze tasset skirt
    for x in (-0.16, 0.0, 0.16):
        s.box(B, (x, 0.7, 0.14), (0.1, 0.3, 0.025))
    place(m, s, s=1.12)


# ---- 3. helot runner -------------------------------------------------------------

@asset("spartan_helot_slave_runner", "sparta",
       "Helot messenger/runner: unarmoured, light, mid-stride, satchel and short staff",
       R[0], R[1], 0.4)
def spartan_helot_slave_runner(m, A, B):
    s = newsub(m)
    # stride: planted rear leg, forward leg lifted
    tube(s, B, (0.1, 0.9, 0), (0.1, 0.1, -0.35), 0.07, 0.045)
    m.box(B, (0.1, 0.02, -0.4), (0.1, 0.06, 0.22))
    tube(s, B, (-0.1, 0.9, 0), (-0.1, 0.5, 0.35), 0.07, 0.05)
    tube(s, B, (-0.1, 0.5, 0.35), (-0.1, 0.4, 0.05), 0.05, 0.04)
    tbox(s, A, 0.7, 1.0, 0.2, 0.12, 0.17, 0.11, 0, 0.05, 0.08)   # short tunic
    tbox(s, B, 0.98, 1.45, 0.17, 0.1, 0.22, 0.12, 0, 0.08, 0.12)  # bare torso, leaning
    s.sphere(B, (0, 1.6, 0.18), 0.1, 3, 7)
    s.sphere(A, (0, 1.65, 0.16), 0.105, 2, 7, squash=0.6)         # headband cap
    tube(s, B, (0, 1.46, 0.12), (0, 1.55, 0.16), 0.055, 0.05)
    # arms pumping
    arm(s, B, (-0.22, 1.4, 0.1), (-0.25, 1.1, 0.4), 0.04)
    arm(s, B, (0.22, 1.4, 0.1), (0.28, 1.2, -0.25), 0.04)
    # satchel + staff
    tbox(s, A, 0.95, 1.3, 0.04, 0.12, 0.04, 0.12, 0.26, -0.05, -0.05)
    tube(s, A, (-0.22, 1.4, 0.0), (0.2, 1.0, 0.0), 0.012, 0.012, 3)
    tube(s, B, (-0.25, 0.7, 0.2), (-0.25, 1.1, 0.45), 0.02, 0.02, 5)
    tube(s, B, (-0.25, 1.1, 0.45), (-0.25, 1.35, 0.75), 0.02, 0.02, 5)
    place(m, s, s=0.97)
    drop_to_ground(m)


# ---- 4. peltast ------------------------------------------------------------------

@asset("spartan_peltast", "sparta",
       "Spartan peltast: light skirmisher, wicker pelte (crescent) shield and javelins",
       R[0], R[1], 0.45)
def spartan_peltast(m, A, B):
    s = newsub(m)
    man(s, A, B, bulk=0.9, greaves=False, cuirass=False, helm="pilos",
        hands=((-0.3, 1.2, 0.3), (0.34, 1.78, -0.05)), r=0.045)
    # crescent pelte: wide ellipse-like shield made of a squat disc with a bite taken out
    s.cyl(A, (-0.34, 1.2, 0.32), 0.27, 0.04, 10, rot=(PI / 2, 0, 0))
    tbox(s, B, 1.1, 1.3, 0.28, 0.03, 0.28, 0.03, -0.34, 0.37, 0.37)
    s.sphere(B, (-0.34, 1.2, 0.4), 0.05, 2, 5)
    # javelin cocked overhead + spares on the back
    tube(s, B, (0.34, 1.6, -0.5), (0.34, 1.9, 0.5), 0.018, 0.015, 5)
    tube(s, B, (0.34, 1.9, 0.5), (0.34, 1.96, 0.78), 0.035, 0.0, 5)
    for i, x in enumerate((-0.07, 0.0, 0.07)):
        tube(s, B, (x, 1.0, -0.18), (x * 2, 1.85 + 0.03 * i, -0.28), 0.014, 0.012, 4)
    tbox(s, A, 0.95, 1.4, 0.1, 0.05, 0.13, 0.05, 0, -0.18, -0.18)
    place(m, s, s=1.0)


# ---- a hooded human head ---------------------------------------------------------

def surface(m, mat, rows, centre, both=False):
    """Triangles between rows of points, wound to face away from `centre` (and also toward it if `both`)."""
    out = m.tris.setdefault(mat, [])
    for r0, r1 in zip(rows, rows[1:]):
        for i in range(len(r0) - 1):
            for a, b, c in ((r0[i], r1[i], r1[i + 1]), (r0[i], r1[i + 1], r0[i + 1])):
                u = [b[k] - a[k] for k in range(3)]
                v = [c[k] - a[k] for k in range(3)]
                n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                if n == (0, 0, 0):
                    continue
                if sum(n[k] * ((a[k] + b[k] + c[k]) / 3 - centre[k]) for k in range(3)) < 0:
                    b, c = c, b
                out.append((a, b, c))
                if both:
                    out.append((a, c, b))


def oval(c, rx, ry, rz, az, el):
    """A point of an ellipsoid: azimuth 0 is straight ahead (+z), elevation 90 degrees the top."""
    az, el = math.radians(az), math.radians(el)
    return (c[0] + rx * math.sin(az) * math.cos(el), c[1] + ry * math.sin(el), c[2] + rz * math.cos(az) * math.cos(el))


def hooded_head(m, cloth, c):
    """A man's head in a cloth hood that is open at the front, a scarf over his mouth."""
    skin = m.material("krypteia_skin", (0.50, 0.26, 0.15))
    dark = m.material("krypteia_scarf", (0.035, 0.045, 0.085))
    x, y, z = c
    tube(m, skin, (x, y - 0.21, z - 0.045), (x, y - 0.07, z - 0.01), 0.058, 0.052, 10)  # the neck

    def face(az, el, grow=0.0):
        chin = 1.0 - 0.28 * max(0.0, -math.sin(math.radians(el))) ** 2  # the jaw narrows to the chin
        return oval(c, (0.108 + grow) * chin, 0.138 + grow, 0.118 + grow, az, el)

    round_ = [i * 18 - 180 for i in range(21)]
    surface(m, skin, [[face(az, el) for az in round_] for el in (-90, -68, -48, -30, -12, 4, 20, 38, 56, 74, 90)], c)
    front = [i * 14 - 112 for i in range(17)]  # the scarf: from the bridge of the nose down round the jaw
    surface(m, dark, [[face(az, el, 0.009) for az in front] for el in (-86, -66, -46, -28, -8)], c)
    tube(m, dark, (x, y - 0.115, z - 0.005), (x, y - 0.165, z - 0.015), 0.088, 0.07, 12)  # wound once round the neck
    surface(m, dark, [[face(-40, -70, 0.012), face(0, -80, 0.02), face(40, -70, 0.012)],
                      [(x - 0.03, y - 0.27, z + 0.085), (x, y - 0.3, z + 0.09), (x + 0.03, y - 0.27, z + 0.085)]], c, both=True)
    nose = [face(0, 14, 0.0), face(-11, -8, 0.014), face(0, -8, 0.046), face(11, -8, 0.014)]
    surface(m, skin, [[nose[0], nose[0], nose[0], nose[0]], [nose[1], nose[2], nose[3], nose[3]]], c)
    for side in (-1, 1):  # eyes under straight brows
        surface(m, dark, [[face(side * 26 + d, 9, 0.006) for d in (-8, 0, 8)], [face(side * 26 + d, -1, 0.006) for d in (-8, 0, 8)]], c)
        surface(m, dark, [[face(side * 26 + d, 20, 0.009) for d in (-12, 0, 12)], [face(side * 26 + d, 15, 0.009) for d in (-12, 0, 12)]], c)

    # the hood: rows from the crown down, each open by `gap` degrees either side of straight ahead
    hc = (x, y + 0.012, z - 0.022)
    rows = []
    for el, gap, rx, ry, rz in ((90, 0, 0.150, 0.170, 0.165), (74, 0, 0.152, 0.170, 0.168), (58, 0, 0.152, 0.170, 0.170),
                                (47, 40, 0.152, 0.170, 0.170), (30, 56, 0.150, 0.168, 0.166), (10, 62, 0.146, 0.168, 0.160),
                                (-12, 62, 0.140, 0.170, 0.152), (-34, 56, 0.138, 0.180, 0.146), (-52, 46, 0.180, 0.200, 0.180),
                                (-60, 34, 0.270, 0.230, 0.235)):
        row = []
        for i in range(21):
            az = gap + (360 - 2 * gap) * i / 20
            back = max(0.0, -math.cos(math.radians(az)))
            p = oval(hc, rx, ry, rz, az, el)
            peak = back ** 3 * max(0.0, 1.0 - abs(el - 50) / 45.0)  # the cloth falls to a soft point behind
            row.append((p[0], p[1] - 0.01 * peak, p[2] - 0.075 * peak))
        rows.append(row)
    surface(m, cloth, rows, hc, both=True)
    for edge in (0, -1):  # the hem round the face
        line = [row[edge] for row in rows[3:]]
        for p0, p1 in zip(line, line[1:]):
            tube(m, cloth, p0, p1, 0.016, 0.016, 6)
    brow = rows[3]
    tube(m, cloth, brow[0], (x, brow[0][1] + 0.012, brow[0][2] + 0.012), 0.016, 0.016, 6)
    tube(m, cloth, (x, brow[0][1] + 0.012, brow[0][2] + 0.012), brow[-1], 0.016, 0.016, 6)


# ---- 5. krypteia scout -----------------------------------------------------------

@asset("spartan_krypteia_scout", "sparta",
       "Krypteia scout: hooded dark cloak, crouched, dagger drawn low",
       R[0], R[1], 0.45, mats=4)
def spartan_krypteia_scout(m, A, B):
    s = newsub(m)
    # crouched legs
    for sg in (-1, 1):
        tube(s, B, (0.12 * sg, 0.78, -0.05), (0.14 * sg, 0.5, 0.3), 0.08, 0.06)
        tube(s, B, (0.14 * sg, 0.5, 0.3), (0.13 * sg, 0.05, 0.2), 0.06, 0.045)
        s.box(B, (0.13 * sg, 0, 0.26), (0.1, 0.06, 0.24))
    # hunched torso (bronze-tan jerkin) and long crimson cloak sweeping down the back
    tbox(s, B, 0.72, 1.12, 0.2, 0.12, 0.22, 0.14, 0, 0.0, 0.16)
    tbox(s, A, 0.12, 1.2, 0.32, 0.05, 0.24, 0.05, 0, -0.36, 0.02)
    hooded_head(s, A, (0, 1.313, 0.25))
    # arms: dagger low forward, other hand steadying
    arm(s, B, (0.25, 1.05, 0.15), (0.3, 0.7, 0.62), 0.045)
    tbox(s, B, 0.66, 0.74, 0.04, 0.02, 0.04, 0.02, 0.3, 0.62, 0.62)  # guard
    tube(s, B, (0.3, 0.7, 0.62), (0.3, 0.72, 0.98), 0.03, 0.0, 4)     # dagger blade
    arm(s, B, (-0.25, 1.05, 0.15), (-0.28, 0.85, 0.5), 0.045)
    place(m, s, s=1.0)


# ---- 6. cavalry ------------------------------------------------------------------

@asset("spartan_hippeus_cavalry", "sparta",
       "Spartan hippeus: mounted hoplite on a chestnut horse, long spear levelled forward",
       R[0], R[1], 1.0)
def spartan_hippeus_cavalry(m, A, B):
    hs = newsub(m)
    horse(hs, A, B)
    place(m, hs, s=1.2)
    # rider seated on the blanket (blanket top ~1.7 after scale)
    r = newsub(m)
    man(r, A, B, bulk=1.0, legs=False, tunic=True, helm="crest", cape=1.0,
        hands=((-0.28, 1.0, 0.35), (0.3, 1.1, 0.4)), r=0.05)
    for sg in (-1, 1):  # legs straddle the barrel
        tube(r, B, (0.12 * sg, 0.95, 0), (0.34 * sg, 0.55, 0.12), 0.09, 0.07)
        tube(r, B, (0.34 * sg, 0.55, 0.12), (0.36 * sg, 0.12, 0.05), 0.065, 0.05)
        r.box(B, (0.36 * sg, 0.08, 0.1), (0.07, 0.05, 0.18))
    aspis(r, A, B, (-0.42, 1.1, 0.25), 0.34)
    spear(r, A, B, (0.3, 1.1, -0.55), (0.3, 1.18, 1.95), 0.26, 0.035)
    # hips at 1.8*0.9... rider is placed with feet dangling; seat at y ~1.62
    place(m, r, (0, 0.78, -0.02), s=1.0)


# ---- 7. war horse ----------------------------------------------------------------

@asset("spartan_war_horse_empty", "sparta",
       "Riderless Spartan war horse with crimson saddle blanket and crest plume",
       R[0], R[1], 0.9)
def spartan_war_horse_empty(m, A, B):
    hs = newsub(m)
    horse(hs, A, B, barding=True)
    # head plume
    tube(hs, A, (0, 2.0, 0.85), (0, 2.25, 0.7), 0.05, 0.03, 5)
    tbox(hs, A, 1.5, 1.52, 0.02, 0.0, 0.02, 0.0)
    place(m, hs, s=1.2)


# ---- 8. Leonidas -----------------------------------------------------------------

@asset("spartan_leonidas_hero", "sparta",
       "Named hero Leonidas: bare chest, long crimson cape, tall crest, spear, lambda shield",
       R[0], R[1], 0.8)
def spartan_leonidas_hero(m, A, B):
    s = newsub(m)
    man(s, A, B, bulk=1.15, helm="bare", bare_chest=True, cuirass=False, cape=1.0,
        hands=((-0.3, 1.2, 0.42), (0.36, 1.5, 0.3)), r=0.062)
    # long cape: wider and to the ankles, with shoulder clasps
    tbox(s, A, 0.2, 1.5, 0.22, 0.02, 0.34, 0.025, 0, -0.34, -0.17)
    tbox(s, B, 1.42, 1.5, 0.35, 0.05, 0.34, 0.05, 0, -0.13, -0.13)  # bronze collar
    # corinthian helm with great transverse crest
    s.sphere(B, (0, 1.68, 0), 0.14, 3, 8, squash=0.95)
    for sg in (-1, 1):
        s.box(B, (0.13 * sg, 1.5, 0.03), (0.035, 0.18, 0.18))
    s.box(B, (0, 1.58, 0.13), (0.05, 0.17, 0.04))
    tbox(s, B, 1.8, 1.85, 0.035, 0.2, 0.035, 0.19)
    tbox(s, A, 1.85, 2.35, 0.07, 0.3, 0.07, 0.07, 0, 0, -0.16)
    # beard hint
    s.box(B, (0, 1.42, 0.1), (0.1, 0.1, 0.05))
    # leather straps crossing the chest (crimson)
    tube(s, A, (-0.2, 1.48, 0.15), (0.2, 1.05, 0.15), 0.025, 0.025, 4)
    tube(s, A, (0.2, 1.48, 0.15), (-0.2, 1.05, 0.15), 0.025, 0.025, 4)
    # spear: grounded butt low behind, tip up and forward
    spear(s, A, B, (0.36, 0.2, -0.2), (0.36, 2.2, 0.7), 0.3, 0.04)
    # aspis with lambda
    aspis(s, A, B, (-0.42, 1.12, 0.38), 0.5)
    lambda_mark(s, B, -0.42, 1.12, 0.46, 0.5, 0.045)
    place(m, s, s=1.1)
    drop_to_ground(m)


# ---- 9. corpse -------------------------------------------------------------------

@asset("spartan_ranked_dead_corpse", "sparta",
       "Fallen Spartan hoplite lying on his back, dropped aspis and broken spear",
       R[0], R[1], 0.9)
def spartan_ranked_dead_corpse(m, A, B):
    s = newsub(m)
    man(s, A, B, bulk=1.0, helm="crest",
        hands=((-0.38, 0.95, 0.22), (0.4, 1.05, 0.1)), r=0.05)
    # rotate standing figure to lie on its back: y -> -z (head toward -z), z -> +y
    c, sn = 0.0, -1.0
    for k, ts in s.tris.items():
        m.tris.setdefault(k, [])
        for t in ts:
            m.tris[k].append(tuple((v[0], v[1] * c - v[2] * sn, v[1] * sn + v[2] * c) for v in t))
    # one knee bent: nothing needed, keep simple
    drop_to_ground(m)
    _, hi = m.bounds()
    # recentre in z
    lo, hi = m.bounds()
    cz = (lo[2] + hi[2]) / 2
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1], v[2] - cz) for v in t) for t in ts]
    # dropped shield beside body, face up
    sh = newsub(m)
    aspis(sh, A, B, (0, 0, 0), 0.45, tilt=0.0)
    for k, ts in sh.tris.items():
        for t in ts:
            m.tris[k].append(tuple((v[0] + 0.85, v[2] + 0.06, -v[1]) for v in t))
    # broken spear shaft
    tube(m, B, (-0.55, 0.03, -0.9), (-0.55, 0.03, 0.6), 0.022, 0.022, 5)
    tube(m, B, (-0.55, 0.03, 0.6), (-0.55, 0.03, 0.9), 0.03, 0.0, 5)
    drop_to_ground(m)


# ---- 10. first-person arms -------------------------------------------------------

@asset("spartan_hero_fp_arms", "sparta",
       "First-person viewmodel: two forearms holding spear (right) and aspis (left), pointing -Z",
       R[0], R[1], 0.5, floating=True)
def spartan_hero_fp_arms(m, A, B):
    # builder faces +Z; after the flip it points -Z and builder -x becomes +x (right hand).
    # right hand (final +x) = builder -x: spear
    hr = (-0.22, -0.28, 0.55)
    tube(m, A, (-0.34, -0.7, -0.15), (-0.27, -0.4, 0.2), 0.075, 0.062)   # crimson sleeve
    tube(m, B, (-0.27, -0.4, 0.2), hr, 0.052, 0.042)                       # forearm
    m.sphere(B, hr, 0.058, 2, 6)
    m.box(B, (hr[0], hr[1] - 0.03, hr[2] + 0.07), (0.1, 0.07, 0.12), y0=False)  # fist
    spear(m, A, B, (-0.2, -0.45, -0.1), (-0.2, -0.05, 2.1), 0.3, 0.04)
    # left hand (final -x) = builder +x: aspis held at the forearm, face forward-out
    hl = (0.3, -0.2, 0.45)
    tube(m, A, (0.4, -0.7, -0.1), (0.36, -0.4, 0.25), 0.075, 0.062)
    tube(m, B, (0.36, -0.4, 0.25), hl, 0.052, 0.042)
    m.sphere(B, hl, 0.058, 2, 6)
    aspis(m, A, B, (0.38, -0.02, 0.62), 0.42)
    lambda_mark(m, B, 0.38, -0.02, 0.7, 0.4, 0.03)
