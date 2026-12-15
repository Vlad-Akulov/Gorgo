"""Units F: Argonaut heroes (Jason, Orpheus, Atalanta, twins, Boreads, Lynceus, Tiphys, Telamon,
wounded) plus the landing boat, golden fleece relic and mission banner post."""
import math

from mesh import Mesh
from registry import asset

PI = math.pi
TEAL = (0.12, 0.50, 0.52)
GOLD = (0.85, 0.68, 0.20)


# ---- local helpers (builders face +Z, y up) -------------------------------------

def hexa(m, mat, p):
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    tris = []
    for a, b, c, d in faces:
        tris += [(p[a], p[b], p[c]), (p[a], p[c], p[d])]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def tbox(m, mat, y0, y1, w0, d0, w1, d1, cx=0.0, cz0=0.0, cz1=0.0, cx1=None):
    cx1 = cx if cx1 is None else cx1
    p = []
    for xi in (-1, 1):
        for yi in (0, 1):
            for zi in (-1, 1):
                w, d, y, cz, c = (w0, d0, y0, cz0, cx) if yi == 0 else (w1, d1, y1, cz1, cx1)
                p.append((c + xi * w, y, cz + zi * d))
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


def blade(m, mat, base, tip, w, t=0.02, edge=(1, 0, 0)):
    d = [tip[i] - base[i] for i in range(3)]
    a = [base[i] + d[i] * 0.35 for i in range(3)]
    L = tuple(a[i] + edge[i] * w for i in range(3))
    R = tuple(a[i] - edge[i] * w for i in range(3))
    nrm = (edge[1] * d[2] - edge[2] * d[1], edge[2] * d[0] - edge[0] * d[2], edge[0] * d[1] - edge[1] * d[0])
    nl = math.sqrt(sum(x * x for x in nrm)) or 1
    nrm = [x / nl * t for x in nrm]
    B0, T0 = tuple(base), tuple(tip)
    F = tuple(a[i] + nrm[i] for i in range(3))
    K = tuple(a[i] - nrm[i] for i in range(3))
    tris = []
    for s in (F, K):
        tris += [(B0, L, s), (L, T0, s), (T0, R, s), (R, B0, s)]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def arms(m, mat, skin, sh, hands, r=0.05, y=1.45):
    for s, h in zip((-1, 1), hands):
        if h is None:
            continue
        S = (sh * s, y, 0)
        E = tuple((S[i] + h[i]) / 2 for i in range(3))
        E = (E[0] + 0.03 * s, E[1] - 0.05, E[2] - 0.02)
        tube(m, mat, S, E, r * 1.15, r * 0.95)
        tube(m, skin, E, h, r * 0.9, r * 0.75)
        m.sphere(skin, h, r * 0.9, 2, 5)


def body(m, A, B, bulk=1.0, skirt=True, legs=True, greaves=True):
    """Standing figure 1.8 m. A tunic/armour, B skin+trim. Returns shoulder half width."""
    sw = 0.27 * bulk
    if legs:
        for s in (-1, 1):
            tube(m, B, (0.1 * s, 0.9, 0), (0.1 * s, 0.1, 0.0), 0.075, 0.05)
            if greaves:
                tube(m, B, (0.1 * s, 0.5, 0.01), (0.1 * s, 0.1, 0.01), 0.085, 0.06)
            m.box(A, (0.1 * s, 0, 0.04), (0.1, 0.08, 0.24))
    if skirt:
        tbox(m, A, 0.66, 1.0, 0.24 * bulk, 0.15, 0.2 * bulk, 0.13)
    tbox(m, A, 0.98, 1.5, 0.2 * bulk, 0.12, sw, 0.16)
    tbox(m, B, 0.96, 1.04, 0.21 * bulk, 0.135, 0.205 * bulk, 0.135)  # belt
    for s in (-1, 1):
        m.sphere(B, (sw * s, 1.45, 0), 0.075 * bulk, 2, 6)
    tube(m, B, (0, 1.48, 0), (0, 1.56, 0), 0.06, 0.05)
    m.sphere(B, (0, 1.63, 0), 0.105, 3, 7)
    return sw


def hair(m, mat, y=1.66, r=0.115, back=0.0):
    m.sphere(mat, (0, y, -back), r, 3, 8, squash=0.85)


def sub(m, fn, A, B, pos=(0, 0, 0), ry=0.0, s=1.0):
    """Build fn into a temp mesh, then transform (scale, yaw, move) into m."""
    t = Mesh()
    fn(t, A, B)
    c, sn = math.cos(ry), math.sin(ry)
    for k, ts in t.tris.items():
        out = m.tris.setdefault(k, [])
        for tri in ts:
            out.append(tuple((pos[0] + s * (v[0] * c + v[2] * sn), pos[1] + s * v[1],
                              pos[2] + s * (-v[0] * sn + v[2] * c)) for v in tri))


def scaled(h):
    def deco(fn):
        def wrap(m, A, B):
            fn(m, A, B)
            f = h / 1.8
            for k, ts in m.tris.items():
                m.tris[k] = [tuple((v[0] * f, v[1] * f, v[2] * f) for v in t) for t in ts]
        wrap.__module__ = fn.__module__
        wrap.__name__ = fn.__name__
        return wrap
    return deco


def feather_wing(m, mat, root, sign, span, drop, tilt, n=4):
    """Wing of n tapered feathers fanning out from root (x sign)."""
    for i in range(n):
        f = i / (n - 1)
        ang = 0.35 + f * 0.9
        L = span * (1 - 0.25 * f)
        tip = (root[0] + sign * L * math.cos(ang * 0.6), root[1] + L * 0.9 * math.sin(ang) * tilt - drop * f,
               root[2] - 0.05 - 0.03 * i)
        blade(m, mat, root, tip, 0.16 - 0.02 * i, 0.02, edge=(0, 0, 1))


# ---- heroes ------------------------------------------------------------------------

def jason_fn(m, A, B):
    sw = body(m, A, B, bulk=1.1)
    m.sphere(B, (0, 1.66, 0), 0.12, 3, 8, squash=0.9)  # head
    hair(m, B, 1.70, 0.12)
    m.cyl(A, (0, 1.78, 0), 0.0, 0.0) if False else None
    # laurel/head band
    tbox(m, B, 1.72, 1.75, 0.125, 0.125, 0.125, 0.125)
    # golden fleece cape: thick shimmering gold, big, wavy layers behind
    tbox(m, B, 0.30, 1.5, 0.30, 0.03, 0.30, 0.03, 0, -0.30, -0.14)
    tbox(m, B, 0.18, 0.5, 0.34, 0.05, 0.30, 0.04, 0, -0.38, -0.30)
    for i, x in enumerate((-0.2, 0.0, 0.2)):  # fleece tufts
        tbox(m, B, 0.1 + 0.05 * i, 0.4, 0.08, 0.06, 0.07, 0.05, x, -0.40, -0.34)
    for s in (-1, 1):
        m.sphere(B, (0.3 * s, 1.52, -0.12), 0.1, 2, 6)  # fluffy shoulder fleece
    # sword raised overhead (right), shield-less left hand open on hip
    arms(m, A, B, sw, ((-0.30, 1.0, 0.12), (0.30, 1.85, 0.12)), 0.055)
    blade(m, B, (0.30, 1.86, 0.12), (0.30, 2.45, 0.12), 0.055, 0.016)
    m.box(B, (0.30, 1.86, 0.12), (0.2, 0.035, 0.05), y0=False)
    # teal breastplate with gold plume crest
    tbox(m, A, 1.74, 1.9, 0.02, 0.2, 0.02, 0.06, 0, -0.04, -0.15)


@asset("argonaut_jason_hero", "argo", "Jason, Argonaut captain: golden fleece cape, sword raised",
       TEAL, GOLD, 0.6)
@scaled(1.9)
def argonaut_jason_hero(m, A, B):
    jason_fn(m, A, B)


def lyre(m, A, B, c, s=1.0):
    x, y, z = c
    tube(m, B, (x - 0.14 * s, y - 0.2 * s, z), (x - 0.12 * s, y + 0.25 * s, z), 0.025, 0.022, 4)
    tube(m, B, (x + 0.14 * s, y - 0.2 * s, z), (x + 0.12 * s, y + 0.25 * s, z), 0.025, 0.022, 4)
    tube(m, B, (x - 0.14 * s, y + 0.25 * s, z), (x + 0.14 * s, y + 0.25 * s, z), 0.025, 0.025, 4)
    m.sphere(B, (x, y - 0.22 * s, z), 0.12 * s, 3, 7, squash=0.8)
    for dx in (-0.06, 0.0, 0.06):
        tube(m, A, (x + dx * s, y - 0.12 * s, z + 0.02), (x + dx * s, y + 0.25 * s, z + 0.02), 0.006, 0.006, 3)


@asset("argonaut_orpheus_bard", "argo", "Orpheus the bard: support unit, robed, plays a big lyre",
       TEAL, GOLD, 0.5)
@scaled(1.75)
def argonaut_orpheus_bard(m, A, B):
    sw = body(m, A, B, bulk=0.9, skirt=False, legs=False)
    # long flared robe to the ground
    tbox(m, A, 0.0, 1.0, 0.3, 0.22, 0.22, 0.15)
    tbox(m, B, 0.0, 0.07, 0.31, 0.23, 0.30, 0.22)  # gold hem
    tbox(m, B, 1.0, 1.5, 0.01, 0.01, 0.01, 0.01) if False else None
    tbox(m, B, 0.55, 1.48, 0.025, 0.155, 0.025, 0.155)  # gold sash down front
    # long wavy hair and laurel
    m.sphere(B, (0, 1.68, -0.03), 0.12, 3, 8)
    tbox(m, B, 1.15, 1.7, 0.1, 0.05, 0.13, 0.05, 0, -0.12, -0.1)
    tbox(m, A, 1.75, 1.78, 0.125, 0.125, 0.125, 0.125)
    # floating music note ornaments (gold) beside the lyre
    for i, (x, y) in enumerate(((0.55, 1.95), (0.68, 1.75), (-0.5, 1.9))):
        m.sphere(B, (x, y, 0.2), 0.045, 2, 5)
        tube(m, B, (x + 0.04, y, 0.2), (x + 0.04, y + 0.16, 0.2), 0.012, 0.012, 3)
    arms(m, A, B, sw, ((-0.30, 1.1, 0.3), (0.2, 1.2, 0.35)), 0.05)
    lyre(m, A, B, (-0.18, 1.2, 0.34), 1.45)


@asset("argonaut_atalanta_scout", "argo", "Atalanta, light scout: short tunic, drawn bow, quiver, ponytail",
       TEAL, GOLD, 0.5)
@scaled(1.7)
def argonaut_atalanta_scout(m, A, B):
    sw = body(m, A, B, bulk=0.82, greaves=False)
    # slender lean pose handled by arms; hair ponytail and headband
    m.sphere(B, (0, 1.69, 0), 0.115, 3, 8, squash=0.8)
    tbox(m, A, 1.64, 1.7, 0.12, 0.12, 0.12, 0.12)
    tube(m, B, (0, 1.7, -0.1), (0, 1.35, -0.28), 0.05, 0.02, 5)  # ponytail
    # quiver on back with gold-fletched arrows
    tbox(m, A, 0.95, 1.5, 0.07, 0.06, 0.09, 0.06, 0.1, -0.2, -0.24)
    for dx in (-0.03, 0.0, 0.03):
        tube(m, B, (0.1 + dx, 1.5, -0.26), (0.1 + dx * 2, 1.72, -0.28), 0.014, 0.02, 4)
    # bow held forward (left arm), string hand pulled back (right)
    arms(m, A, B, sw, ((-0.32, 1.48, 0.55), (0.18, 1.5, 0.12)), 0.042)
    bx = -0.32
    tube(m, B, (bx, 1.0, 0.5), (bx - 0.02, 1.48, 0.62), 0.025, 0.03, 4)
    tube(m, B, (bx - 0.02, 1.48, 0.62), (bx, 1.95, 0.5), 0.03, 0.025, 4)
    tube(m, A, (bx, 1.0, 0.5), (0.18, 1.5, 0.12), 0.008, 0.008, 3)
    tube(m, A, (0.18, 1.5, 0.12), (bx, 1.95, 0.5), 0.008, 0.008, 3)
    tube(m, B, (0.18, 1.5, 0.12), (bx, 1.5, 0.75), 0.012, 0.012, 4)  # nocked arrow
    tube(m, B, (bx, 1.5, 0.75), (bx, 1.5, 0.92), 0.04, 0.0, 4)


def twin(m, A, B, flip):
    """One duelist: mirrored sword stance, plumed helmet."""
    s = flip
    sw = body(m, A, B, bulk=0.95)
    m.sphere(A, (0, 1.66, 0), 0.125, 3, 8, squash=0.95)
    m.box(B, (0, 1.6, 0.12), (0.03, 0.12, 0.03))
    tbox(m, B, 1.74, 1.92, 0.02, 0.17, 0.02, 0.04, 0, 0, -0.17)  # gold ridge crest
    tbox(m, A, 0.5, 1.5, 0.14, 0.02, 0.24, 0.02, 0, -0.2, -0.13)  # cape
    arms(m, A, B, sw, ((-0.3 * s, 1.15, 0.45), (0.32 * s, 1.5, 0.45)) if s > 0 else ((-0.32, 1.5, 0.45), (0.3, 1.15, 0.45)), 0.05)
    # thrusting blade on the high hand
    hx = 0.32 * s
    blade(m, B, (hx, 1.5, 0.46), (hx * 0.9, 1.52, 1.1), 0.045, 0.015, edge=(0, 1, 0))
    # parrying dagger low
    lx = -0.3 * s
    blade(m, B, (lx, 1.15, 0.46), (lx, 1.1, 0.8), 0.03, 0.012, edge=(0, 1, 0))


@asset("argonaut_castor_pollux_twins", "argo", "Castor and Pollux: two duelists sharing one tile, back to back",
       TEAL, GOLD, 0.8)
def argonaut_castor_pollux_twins(m, A, B):
    sub(m, lambda t, a, b: twin(t, a, b, 1), A, B, (-0.3, 0, 0.05), 0.35, 0.78)
    sub(m, lambda t, a, b: twin(t, a, b, -1), A, B, (0.3, 0, -0.05), -0.35, 0.78)
    # twin stars floating (gold) between them: shared identity marker
    for y, r in ((1.6, 0.07), ):
        m.sphere(B, (0, y + 0.1, 0), r, 2, 6)


@asset("argonaut_boreads_flyer", "argo", "Boreads, winged brothers: hovering flyer with great wings and spear",
       TEAL, GOLD, 0.9, floating=True)
def argonaut_boreads_flyer(m, A, B):
    # hovering: feet 0.8 above ground, single figure with huge wings
    def fig(t, a, b):
        sw = body(t, a, b, bulk=0.95, greaves=False)
        # legs trailing back
        t.sphere(a, (0, 1.66, 0), 0.125, 3, 8, squash=0.95)
        tbox(t, b, 1.72, 1.8, 0.1, 0.1, 0.1, 0.1)
        arms(t, a, b, sw, ((-0.28, 1.1, 0.3), (0.28, 1.5, 0.3)), 0.05)
        tube(t, b, (0.28, 0.5, 0.3), (0.28, 2.2, 0.3), 0.022, 0.02)
        tube(t, b, (0.28, 2.2, 0.3), (0.28, 2.5, 0.3), 0.06, 0.0)
        for sgn in (-1, 1):
            feather_wing(t, a, (0.15 * sgn, 1.4, -0.14), sgn, 1.5, 0.55, 1.0, 5)
            feather_wing(t, b, (0.17 * sgn, 1.35, -0.18), sgn, 1.0, 0.3, 0.8, 4)
    sub(m, fig, A, B, (0, 0.8, 0), 0, 0.95)
    # small cloud puffs of wind under feet (gold)
    for dx, dz in ((-0.15, 0.0), (0.15, 0.1), (0.0, -0.15)):
        m.sphere(B, (dx, 0.75, dz), 0.1, 2, 6, squash=0.6)


@asset("argonaut_lynceus_sharpshooter", "argo", "Lynceus, sharpshooter: long rifle-like bow, scope eye ornament on brow",
       TEAL, GOLD, 0.55)
@scaled(1.85)
def argonaut_lynceus_sharpshooter(m, A, B):
    sw = body(m, A, B, bulk=0.9)
    m.sphere(B, (0, 1.66, 0), 0.115, 3, 8)
    tbox(m, A, 1.7, 1.78, 0.125, 0.13, 0.125, 0.13)  # cap
    tube(m, A, (0, 1.78, 0), (0, 1.9, -0.08), 0.1, 0.02, 5)  # hood point
    # scope: brass tube hanging over right eye plus big gold eye disc on cap
    tube(m, B, (0.05, 1.68, 0.1), (0.05, 1.68, 0.3), 0.04, 0.05, 6)
    m.cyl(B, (0.05, 1.68, 0.31), 0.065, 0.02, 8, rot=(PI / 2, 0, 0))
    m.cyl(B, (0, 1.82, 0.1), 0.07, 0.025, 8, rot=(PI / 2, 0, 0))
    m.sphere(A, (0, 1.82, 0.125), 0.03, 2, 5)
    tbox(m, A, 0.55, 1.5, 0.14, 0.02, 0.2, 0.02, 0, -0.19, -0.13)
    # long bow braced against shoulder, aimed forward
    arms(m, A, B, sw, ((-0.2, 1.5, 0.55), (0.12, 1.5, 0.3)), 0.045)
    tube(m, B, (-0.2, 1.1, 0.45), (-0.2, 1.5, 0.6), 0.03, 0.035, 4)
    tube(m, B, (-0.2, 1.5, 0.6), (-0.2, 1.95, 0.45), 0.035, 0.03, 4)
    tube(m, A, (-0.2, 1.1, 0.45), (0.12, 1.5, 0.3), 0.008, 0.008, 3)
    tube(m, A, (0.12, 1.5, 0.3), (-0.2, 1.95, 0.45), 0.008, 0.008, 3)
    tube(m, B, (0.12, 1.5, 0.3), (-0.2, 1.52, 1.3), 0.014, 0.014, 4)
    tube(m, B, (-0.2, 1.52, 1.3), (-0.2, 1.52, 1.5), 0.04, 0.0, 4)


@asset("argonaut_tiphys_navigator", "argo", "Tiphys, helmsman: steering oar and star-chart staff, tall sailor hat",
       TEAL, GOLD, 0.55)
@scaled(1.8)
def argonaut_tiphys_navigator(m, A, B):
    sw = body(m, A, B, bulk=1.0)
    m.sphere(B, (0, 1.64, 0), 0.11, 3, 8)
    # tall conical pilos hat with gold knob
    tube(m, A, (0, 1.7, 0), (0, 2.1, -0.03), 0.14, 0.0, 8)
    tube(m, B, (0, 1.72, 0), (0, 1.74, 0), 0.17, 0.17, 8)
    # beard
    tbox(m, B, 1.5, 1.6, 0.06, 0.04, 0.03, 0.02, 0, 0.1, 0.12)
    tbox(m, A, 0.5, 1.5, 0.15, 0.02, 0.25, 0.02, 0, -0.2, -0.13)
    arms(m, A, B, sw, ((-0.33, 1.1, 0.25), (0.34, 1.15, 0.28)), 0.052)
    # steering oar held upright right side, wide gold blade
    tube(m, B, (0.34, 0.0, 0.28), (0.34, 2.2, 0.28), 0.03, 0.03)
    tbox(m, A, 1.9, 2.5, 0.16, 0.03, 0.16, 0.03, 0.34, 0.28, 0.28) if False else None
    tbox(m, A, 0.0, 0.7, 0.14, 0.03, 0.14, 0.03, 0.34, 0.28, 0.28)
    # astrolabe disc held in left hand
    m.cyl(B, (-0.33, 1.2, 0.34), 0.17, 0.04, 12, rot=(PI / 2, 0, 0))
    m.cyl(A, (-0.33, 1.2, 0.37), 0.12, 0.03, 12, rot=(PI / 2, 0, 0))
    m.box(B, (-0.33, 1.2, 0.4), (0.22, 0.025, 0.02), y0=False)
    m.box(B, (-0.33, 1.2, 0.4), (0.025, 0.22, 0.02), y0=False)
    # rope coil on hip
    m.cyl(B, (0.2, 0.8, 0.0), 0.12, 0.08, 8, rot=(0, 0, PI / 2))


@asset("argonaut_telamon_shieldbearer", "argo", "Telamon, heavy shieldbearer: broad armour and a tower shield that doubles as cover",
       TEAL, GOLD, 0.7)
@scaled(1.95)
def argonaut_telamon_shieldbearer(m, A, B):
    sw = body(m, A, B, bulk=1.35)
    # heavy crested helm with cheek plates
    m.sphere(A, (0, 1.66, 0), 0.14, 3, 8, squash=0.95)
    m.box(B, (0, 1.58, 0.14), (0.04, 0.16, 0.03))
    for s in (-1, 1):
        m.box(A, (0.13 * s, 1.5, 0.02), (0.04, 0.18, 0.18))
    tbox(m, B, 1.78, 1.98, 0.025, 0.2, 0.02, 0.06, 0, 0, -0.14)
    # pauldrons
    for s in (-1, 1):
        m.sphere(A, (0.37 * s, 1.5, 0), 0.14, 3, 7, squash=0.7)
        m.sphere(B, (0.37 * s, 1.58, 0), 0.04, 2, 5)
    arms(m, A, B, sw, ((-0.4, 1.0, 0.35), (0.4, 1.2, 0.3)), 0.07)
    # tower shield held in front-left: tall teal slab with gold boss and rim
    tbox(m, A, 0.0, 1.9, 0.38, 0.06, 0.38, 0.06, -0.36, 0.5, 0.5)
    tbox(m, B, 0.0, 0.08, 0.41, 0.09, 0.41, 0.09, -0.36, 0.5, 0.5)
    tbox(m, B, 1.84, 1.94, 0.41, 0.09, 0.41, 0.09, -0.36, 0.5, 0.5)
    tbox(m, B, 0.0, 1.9, 0.03, 0.08, 0.03, 0.08, -0.36, 0.5, 0.5)
    m.sphere(B, (-0.36, 1.0, 0.6), 0.14, 3, 8, squash=0.8)
    # short heavy sword hand
    blade(m, B, (0.4, 1.2, 0.3), (0.4, 1.0, 0.85), 0.05, 0.02, edge=(0, 1, 0))


@asset("argonaut_wounded_downed", "argo", "Downed wounded Argonaut lying on the ground with broken spear, for status display",
       TEAL, GOLD, 0.9)
def argonaut_wounded_downed(m, A, B):
    # body lying along z axis; centred on origin
    # legs
    for s in (-1, 1):
        tube(m, B, (0.1 * s, 0.1, -0.9), (0.1 * s + 0.04 * s, 0.1, -0.1), 0.075, 0.07)
        m.box(A, (0.1 * s + 0.04 * s, 0, -0.95), (0.1, 0.08, 0.22))
    tbox(m, A, 0.0, 0.3, 0.24, 0.3, 0.2, 0.28, 0, -0.4, -0.4) if False else None
    m.box(A, (0, 0, -0.35), (0.42, 0.28, 0.5))   # hips tunic
    m.box(A, (0, 0, 0.1), (0.5, 0.3, 0.55))    # chest
    m.box(B, (0, 0.28, 0.08), (0.52, 0.04, 0.12))  # gold chest strap
    m.sphere(B, (0.0, 0.12, 0.6), 0.11, 3, 8)   # head
    m.sphere(A, (0, 0.14, 0.62), 0.12, 3, 8, squash=0.7)  # cap
    # arms: one across chest, one flung out
    tube(m, B, (-0.25, 0.22, 0.2), (-0.1, 0.32, 0.0), 0.055, 0.05)
    tube(m, B, (0.25, 0.22, 0.2), (0.7, 0.07, 0.4), 0.055, 0.045)
    m.sphere(B, (0.7, 0.07, 0.4), 0.05, 2, 5)
    # shield dropped beside, broken spear
    m.cyl(A, (-0.65, 0.0, -0.1), 0.38, 0.06, 12)
    m.sphere(B, (-0.65, 0.07, -0.1), 0.09, 2, 6, squash=0.6)
    tube(m, B, (0.45, 0.06, -0.3), (0.9, 0.06, 0.6), 0.025, 0.02)
    tube(m, B, (0.9, 0.06, 0.6), (0.97, 0.06, 0.78), 0.05, 0.0)
    # blood-red cross banner scrap marks wounded: gold bandage on thigh
    tbox(m, B, 0.06, 0.2, 0.09, 0.07, 0.09, 0.07, 0.1, -0.5, -0.5) if False else None
    m.box(B, (0.12, 0.17, -0.55), (0.18, 0.04, 0.12))


@asset("argo_rowing_boat_small", "argo", "Small landing boat with oars, for mission landings",
       TEAL, GOLD, 2.0)
def argo_rowing_boat_small(m, A, B):
    # hull as tapered boxes: waterline hull and raised stem/stern
    tbox(m, A, 0.15, 0.7, 0.45, 2.0, 0.9, 2.6, 0, 0, 0.0)
    tbox(m, A, 0.0, 0.2, 0.3, 2.2, 0.5, 2.3)
    # pointed bow and stern
    tbox(m, A, 0.15, 0.7, 0.45, 0.2, 0.9, 0.2, 0, 2.2, 2.9)
    tbox(m, A, 0.15, 0.7, 0.45, 0.2, 0.9, 0.2, 0, -2.2, -2.9)
    tbox(m, B, 0.7, 1.4, 0.06, 0.12, 0.05, 0.12, 0, 3.0, 3.3)  # bow post
    tbox(m, B, 0.7, 1.1, 0.06, 0.12, 0.05, 0.12, 0, -3.0, -3.2)
    m.sphere(B, (0, 1.5, 3.35), 0.12, 2, 6)
    # gold gunwale rim both sides
    for s in (-1, 1):
        tbox(m, B, 0.7, 0.78, 0.04, 2.9, 0.04, 3.0, 0.9 * s, 0, 0)
    # thwarts
    for z in (-1.6, -0.5, 0.6, 1.7):
        m.box(B, (0, 0.5, z), (1.5, 0.08, 0.3))
    # oars poking out
    for z in (-1.6, 0.0, 1.6):
        for s in (-1, 1):
            tube(m, B, (0.4 * s, 0.9, z), (2.2 * s, 0.4, z + 0.2), 0.04, 0.035, 4)
            tbox(m, A, 0.25, 0.55, 0.12, 0.01, 0.1, 0.02, 2.4 * s, z + 0.2, z + 0.35) if False else None
            m.box(A, (2.35 * s, 0.25, z + 0.2), (0.4, 0.06, 0.2))
            m.box(A, (2.5 * s, 0.2, z + 0.2), (0.1, 0.06, 0.2))


@asset("argo_golden_fleece_relic", "argo", "The Golden Fleece hanging from a tall wooden-and-gold frame; win-condition prop",
       TEAL, GOLD, 0.9)
def argo_golden_fleece_relic(m, A, B):
    # base plinth
    m.box(A, (0, 0, 0), (1.6, 0.2, 1.0))
    m.box(A, (0, 0.2, 0), (1.3, 0.15, 0.8))
    # frame posts and crossbeam (A) with gold finials (B)
    for s in (-1, 1):
        m.box(A, (0.55 * s, 0.35, 0), (0.14, 2.0, 0.14))
        m.sphere(B, (0.55 * s, 2.45, 0), 0.12, 3, 6)
    m.box(A, (0, 2.2, 0), (1.3, 0.14, 0.14))
    m.cyl(B, (0, 2.3, 0), 0.0, 0.0) if False else None
    tube(m, B, (0, 2.34, 0), (0, 2.7, 0), 0.1, 0.0, 6)  # crowning spike
    # the fleece: layered scalloped gold slab with curled tufts and horns
    tbox(m, B, 0.65, 2.1, 0.46, 0.05, 0.5, 0.05, 0, 0.0, 0.0)
    for i in range(7):
        x = -0.42 + i * 0.14
        h = 0.2 if i % 2 else 0.32
        tbox(m, B, 0.65 - h, 0.7, 0.06, 0.05, 0.06, 0.05, x, 0.04, 0.04)
    for i, (x, y) in enumerate(((-0.3, 1.9), (0.3, 1.7), (-0.2, 1.3), (0.25, 1.1), (0.0, 1.55))):
        m.sphere(B, (x, y, 0.06), 0.14, 2, 6, squash=0.8)
    # ram horns curling at the top
    for s in (-1, 1):
        tube(m, B, (0.2 * s, 2.05, 0.04), (0.4 * s, 2.15, 0.1), 0.06, 0.05, 5)
        tube(m, B, (0.4 * s, 2.15, 0.1), (0.5 * s, 1.95, 0.14), 0.05, 0.02, 5)
    # hanging rings in teal
    for s in (-1, 1):
        tube(m, A, (0.45 * s, 2.2, 0.0), (0.45 * s, 2.05, 0.04), 0.03, 0.03, 4)


@asset("argo_mission_banner_post", "argo", "Mission banner post: tall pole with teal pennant and gold finial, marks objective",
       TEAL, GOLD, 0.6)
def argo_mission_banner_post(m, A, B):
    m.cyl(A, (0, 0, 0), 0.4, 0.2, 8, r_top=0.3)
    m.cyl(A, (0, 0.2, 0), 0.22, 0.2, 8)
    tube(m, B, (0, 0.4, 0), (0, 3.4, 0), 0.06, 0.04)
    for y in (0.9, 2.5):
        m.cyl(B, (0, y, 0), 0.09, 0.05, 8)
    m.sphere(B, (0, 3.5, 0), 0.12, 3, 7)
    tube(m, B, (0, 3.55, 0), (0, 3.85, 0), 0.07, 0.0, 6)
    # crossbar and pennant (swallow-tail) facing +Z side
    tube(m, B, (-0.5, 3.2, 0), (0.5, 3.2, 0), 0.025, 0.025, 4)
    tbox(m, A, 2.2, 3.18, 0.46, 0.015, 0.46, 0.015, 0, 0.03, 0.03)
    tbox(m, A, 1.8, 2.2, 0.0, 0.015, 0.46, 0.015, 0, 0.03, 0.03)
    # gold sun-star emblem
    m.cyl(B, (0, 2.65, 0.05), 0.2, 0.03, 8, rot=(PI / 2, 0, 0))
    for a in range(0, 360, 60):
        r = math.radians(a)
        tube(m, B, (0, 2.65, 0.07), (0.3 * math.cos(r), 2.65 + 0.3 * math.sin(r), 0.07), 0.025, 0.0, 4)
