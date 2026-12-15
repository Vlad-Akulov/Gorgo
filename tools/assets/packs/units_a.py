"""Units A: Spartan officer, skirmisher, banner bearer; Theban spearman, archer, champion, sower."""
import math

from registry import asset

SPARTA = ((0.62, 0.10, 0.10), (0.72, 0.52, 0.22))
THEBES = ((0.42, 0.50, 0.28), (0.80, 0.78, 0.66))
PI = math.pi


# ---- local helpers (builders face +Z, y up; positions in metres) -------------

def hexa(m, mat, p):
    """Convex hexahedron from 8 corners, index = xi*4+yi*2+zi (same order as Mesh.box)."""
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    tris = []
    for a, b, c, d in faces:
        tris += [(p[a], p[b], p[c]), (p[a], p[c], p[d])]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def tbox(m, mat, y0, y1, w0, d0, w1, d1, cx=0.0, cz0=0.0, cz1=0.0):
    """Tapered box: half-widths w, half-depths d at bottom (y0) and top (y1)."""
    p = []
    for xi in (-1, 1):
        for yi in (0, 1):
            for zi in (-1, 1):
                w, d, y, cz = (w0, d0, y0, cz0) if yi == 0 else (w1, d1, y1, cz1)
                p.append((cx + xi * w, y, cz + zi * d))
    hexa(m, mat, p)


def tube(m, mat, p0, p1, r0, r1=None, seg=6):
    """Cylinder/cone frustum between two points."""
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


def blade(m, mat, base, tip, w, t=0.025, edge_dir=(1, 0, 0)):
    """Flat leaf blade from base to tip, widest at 35 percent, pointed tip."""
    d = [tip[i] - base[i] for i in range(3)]
    a = [base[i] + d[i] * 0.35 for i in range(3)]
    e = [x * w for x in edge_dir]
    n = [0, 0, t]
    pts = [tuple(base), (a[0] + e[0], a[1] + e[1], a[2] + e[2]), (a[0] - e[0], a[1] - e[1], a[2] - e[2]), tuple(tip)]
    # build as hull of base, side points (front/back), tip
    fr = [tuple(base[i] + (n[i] if i == 2 else 0) * 0.5 for i in range(3))]
    tris = []
    top = [(p[0], p[1], p[2] + t) for p in pts]
    bot = [(p[0], p[1], p[2] - t) for p in pts]
    # convex: diamond with thickness; use only mid points thick, ends thin
    L, R = pts[1], pts[2]
    B0, T0 = pts[0], pts[3]
    F = [(( L[0] + R[0]) / 2, (L[1] + R[1]) / 2, (L[2] + R[2]) / 2 + t)]
    K = [(( L[0] + R[0]) / 2, (L[1] + R[1]) / 2, (L[2] + R[2]) / 2 - t)]
    for s in (F[0], K[0]):
        tris += [(B0, L, s), (L, T0, s), (T0, R, s), (R, B0, s)]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def arms(m, mat, sh, hand, r=0.05, bend=(0, -0.08, 0.06)):
    for s, h in zip((-1, 1), hand):
        if h is None:
            continue
        S = (sh * s, 1.45, 0)
        E = tuple((S[i] + h[i]) / 2 + bend[i] for i in range(3))
        E = (E[0] + (0.04 * s if h[0] * s < sh else 0), E[1], E[2])
        tube(m, mat, S, E, r * 1.1, r * 0.9)
        tube(m, mat, E, h, r * 0.9, r * 0.75)
        m.sphere(mat, h, r * 0.95, 2, 5)


def body(m, A, B, h=1.8, bulk=1.0, tunic=True, greaves=True, belt=True):
    """Standing figure. Returns shoulder half-width. h scales everything uniformly."""
    # built at 1.8 m then scaled by wrapping tris after - simpler: build then scale
    sw = 0.27 * bulk
    for s in (-1, 1):
        tube(m, B, (0.1 * s, 0.9, 0), (0.1 * s, 0.1, 0.0), 0.075, 0.05)
        if greaves:
            tube(m, A, (0.1 * s, 0.52, 0.01), (0.1 * s, 0.1, 0.01), 0.088, 0.06, 6)
            m.sphere(A, (0.1 * s, 0.52, 0.03), 0.06, 2, 5)  # knee guard
        m.box(B, (0.1 * s, 0, 0.04), (0.1, 0.07, 0.24))
    if tunic:
        tbox(m, A, 0.68, 1.0, 0.24 * bulk, 0.15, 0.2 * bulk, 0.13)
    tbox(m, A, 0.98, 1.5, 0.2 * bulk, 0.12, sw, 0.16)
    if belt:
        tbox(m, B, 0.96, 1.05, 0.21 * bulk, 0.135, 0.205 * bulk, 0.135)
        m.box(B, (0, 0.95, 0.145), (0.08, 0.1, 0.03))
    for s in (-1, 1):
        m.sphere(B, (sw * s, 1.45, 0), 0.075 * bulk, 2, 6)
    tube(m, B, (0, 1.48, 0), (0, 1.56, 0), 0.06, 0.05)
    m.sphere(B, (0, 1.63, 0.0), 0.105, 3, 7)
    return sw


def finish(m, h):
    """Rescale to height h while keeping feet on y=0 (called last in builders)."""
    return h


def scaled(fn_h):
    def deco(fn):
        def wrap(m, A, B):
            fn(m, A, B)
            # scale every vertex to target height
            for k, ts in m.tris.items():
                m.tris[k] = [tuple((v[0] * fn_h / 1.8, v[1] * fn_h / 1.8, v[2] * fn_h / 1.8) for v in t) for t in ts]
        wrap.__module__ = fn.__module__
        wrap.__name__ = fn.__name__
        return wrap
    return deco


def helm(m, A, B, crest=None, cheek=True):
    m.sphere(A, (0, 1.65, 0), 0.125, 3, 8, squash=0.95)
    m.box(A, (0, 1.6, 0.0), (0.26, 0.07, 0.25), y0=False)  # brow band
    if cheek:
        for s in (-1, 1):
            m.box(A, (0.115 * s, 1.5, 0.02), (0.03, 0.14, 0.16))
        m.box(B, (0, 1.58, 0.115), (0.03, 0.12, 0.03))  # nose guard
    if crest == "transverse":
        tbox(m, B, 1.72, 1.77, 0.03, 0.2, 0.03, 0.19)  # crest rail
        # fan along x: wide plume
        tbox(m, A, 1.76, 2.08, 0.1, 0.04, 0.3, 0.04, 0, 0, 0)
    elif crest == "ridge":
        tbox(m, A, 1.74, 1.9, 0.02, 0.2, 0.02, 0.07, 0, -0.05, -0.12)


def hoplite_shield(m, A, B, pos, r=0.34):
    m.cyl(B, pos, r, 0.05, 12, rot=(PI / 2, 0, 0))
    m.cyl(A, (pos[0], pos[1], pos[2] + 0.05), r * 0.82, 0.03, 12, rot=(PI / 2, 0, 0))
    m.sphere(B, (pos[0], pos[1], pos[2] + 0.09), 0.06, 2, 6)


def spear(m, shaft, head, base, tip, hr=0.035, hl=0.22):
    tube(m, shaft, base, tip, 0.022, 0.02)
    d = [tip[i] - base[i] for i in range(3)]
    L = math.sqrt(sum(x * x for x in d))
    d = [x / L for x in d]
    t2 = tuple(tip[i] + d[i] * hl for i in range(3))
    tube(m, head, tip, t2, hr, 0.0)


# ---- Sparta -------------------------------------------------------------------

@asset("spartan_officer", "sparta", "Spartan officer: taller, big transverse crest and cape, short sword raised",
       SPARTA[0], SPARTA[1], 0.55)
@scaled(1.95)
def spartan_officer(m, A, B):
    sw = body(m, A, B, bulk=1.1)
    helm(m, A, B, "transverse")
    # cape
    tbox(m, A, 0.45, 1.5, 0.17, 0.02, 0.3, 0.02, 0, -0.26, -0.15)
    tbox(m, B, 1.42, 1.5, 0.3, 0.05, 0.3, 0.04, 0, -0.14, -0.14)  # cape collar
    # bronze cuirass band + pteruges
    for x in (-0.15, -0.05, 0.05, 0.15):
        m.box(B, (x, 0.78, 0.13), (0.07, 0.22, 0.02))
    # right arm raised with short sword, left arm holds round shield on the forearm
    arms(m, B, sw, ((-0.30, 1.0, 0.25), (0.28, 1.75, 0.2)), 0.052)
    blade(m, B, (0.28, 1.78, 0.2), (0.28, 2.38, 0.2), 0.05, 0.015)
    m.box(B, (0.28, 1.8, 0.2), (0.16, 0.03, 0.04), y0=False)
    hoplite_shield(m, A, B, (-0.38, 1.0, 0.22), 0.33)


@asset("spartan_skirmisher", "sparta", "Light Spartan skirmisher with javelin in throwing pose",
       SPARTA[0], SPARTA[1], 0.45)
@scaled(1.75)
def spartan_skirmisher(m, A, B):
    sw = body(m, A, B, bulk=0.85, greaves=False, tunic=True)
    # lean forward slightly via cap and bare head with headband
    m.sphere(A, (0, 1.69, 0), 0.115, 3, 8, squash=0.8)
    m.box(A, (0, 1.62, 0), (0.24, 0.04, 0.24), y0=False)
    # satchel with javelins on the back
    tbox(m, A, 0.95, 1.4, 0.1, 0.05, 0.14, 0.05, 0, -0.2, -0.2)
    for i, x in enumerate((-0.07, 0.0, 0.07)):
        tube(m, B, (x, 1.0, -0.22), (x * 2, 1.8 + 0.04 * i, -0.3), 0.015, 0.012, 4)
    # right arm cocked back, left arm forward pointing
    arms(m, B, sw, ((-0.34, 1.35, 0.4), (0.38, 1.6, -0.18)), 0.045)
    # javelin: drawn back over right shoulder, pointing forward-down
    tube(m, B, (0.38, 1.6, -0.5), (0.34, 1.74, 0.75), 0.018, 0.016, 5)
    tube(m, B, (0.34, 1.74, 0.75), (0.33, 1.77, 1.0), 0.04, 0.0, 5)
    # small buckler
    m.cyl(A, (-0.34, 1.35, 0.42), 0.17, 0.04, 10, rot=(PI / 2, 0, 0))
    m.sphere(B, (-0.34, 1.35, 0.48), 0.04, 2, 5)


@asset("spartan_ephor_banner_bearer", "sparta", "Ephor banner bearer: tall crimson standard with lambda, carries sword",
       SPARTA[0], SPARTA[1], 0.55)
@scaled(1.85)
def spartan_ephor_banner_bearer(m, A, B):
    sw = body(m, A, B, bulk=1.05)
    helm(m, A, B, "ridge")
    tbox(m, A, 0.5, 1.5, 0.15, 0.02, 0.26, 0.02, 0, -0.22, -0.14)  # cloak
    # pole held in right hand, banner on top
    arms(m, B, sw, ((-0.34, 1.05, 0.18), (0.32, 1.2, 0.2)), 0.05)
    tube(m, B, (0.32, 0, 0.2), (0.32, 3.1, 0.2), 0.03, 0.025)
    m.box(B, (0.32, 3.1, 0.2), (0.12, 0.1, 0.12))
    tube(m, B, (0.32, 3.2, 0.2), (0.32, 3.45, 0.2), 0.06, 0.0)  # finial spear
    m.box(B, (0.32, 2.85, 0.2), (0.9, 0.05, 0.05), y0=False)  # crossbar
    tbox(m, A, 1.95, 2.8, 0.4, 0.015, 0.42, 0.015, 0.32, 0.2, 0.2)  # banner cloth
    tbox(m, A, 1.75, 1.95, 0.42, 0.015, 0.0, 0.015, 0.32, 0.2, 0.2)  # swallow-tail
    # lambda on banner
    tube(m, B, (0.32, 2.65, 0.23), (0.15, 2.05, 0.23), 0.04, 0.04, 4)
    tube(m, B, (0.32, 2.65, 0.23), (0.49, 2.05, 0.23), 0.04, 0.04, 4)
    # sword at hip
    blade(m, B, (-0.28, 0.9, 0.0), (-0.28, 0.35, 0.05), 0.03, 0.012)
    hoplite_shield(m, A, B, (-0.4, 1.05, 0.2), 0.0001) if False else None


# ---- Thebes -------------------------------------------------------------------

def theban_helm(m, A, B, horns=False):
    m.sphere(B, (0, 1.65, 0), 0.125, 3, 8, squash=0.95)
    m.box(A, (0, 1.6, 0), (0.26, 0.06, 0.25), y0=False)
    m.box(A, (0, 1.58, 0.12), (0.04, 0.12, 0.03))
    tbox(m, A, 1.74, 1.86, 0.015, 0.12, 0.01, 0.05, 0, -0.02, -0.08)
    if horns:
        for s in (-1, 1):
            tube(m, B, (0.12 * s, 1.7, 0), (0.3 * s, 1.78, 0.0), 0.05, 0.03)
            tube(m, B, (0.3 * s, 1.78, 0), (0.36 * s, 2.0, 0.05), 0.03, 0.0)


@asset("theban_spearman", "thebes", "Theban spearman: bone-faced round shield, spear held at the ready",
       THEBES[0], THEBES[1], 0.5)
@scaled(1.8)
def theban_spearman(m, A, B):
    sw = body(m, A, B, bulk=1.0)
    theban_helm(m, A, B)
    tbox(m, A, 0.5, 1.5, 0.14, 0.02, 0.24, 0.02, 0, -0.2, -0.14)  # ragged cloak
    for s in (-1, 1):
        m.box(B, (0.1 * s, 0.5, 0.08), (0.03, 0.12, 0.03))
    arms(m, B, sw, ((-0.34, 1.1, 0.3), (0.3, 1.1, 0.35)), 0.05)
    spear(m, B, B, (0.3, 0.2, -0.5), (0.3, 1.5, 1.2))
    m.cyl(B, (0.3, 1.1, 0.33), 0.04, 0.05, 5, rot=(PI / 2, 0, 0))
    # shield: bone ring with green face and boss
    hoplite_shield(m, B, A, (-0.4, 1.1, 0.3), 0.36)
    tube(m, B, (-0.4, 1.46, 0.36), (-0.4, 0.74, 0.36), 0.015, 0.015, 4)


@asset("theban_archer", "thebes", "Theban archer: bone bow drawn, quiver of arrows on the back",
       THEBES[0], THEBES[1], 0.45)
@scaled(1.72)
def theban_archer(m, A, B):
    sw = body(m, A, B, bulk=0.85, greaves=False)
    # hood
    m.sphere(A, (0, 1.66, -0.01), 0.14, 3, 8, squash=0.95)
    tube(m, A, (0, 1.78, -0.05), (0, 1.74, -0.22), 0.05, 0.0, 5)
    tbox(m, A, 0.5, 1.45, 0.15, 0.02, 0.22, 0.02, 0, -0.18, -0.12)
    # quiver
    tube(m, B, (-0.08, 1.0, -0.2), (-0.14, 1.6, -0.25), 0.06, 0.06, 6)
    for i, x in enumerate((-0.18, -0.12, -0.15)):
        tube(m, A, (x, 1.6, -0.25), (x - 0.02, 1.75 + 0.03 * i, -0.26), 0.012, 0.012, 4)
    # left arm extends with bow, right arm draws
    arms(m, B, sw, ((-0.3, 1.5, 0.5), (0.12, 1.5, 0.15)), 0.045)
    bx = -0.3
    # bow limbs (bone), curved by 3 segments each side
    pts = [(bx, 1.05, 0.5), (bx, 1.25, 0.56), (bx, 1.42, 0.55), (bx, 1.58, 0.55), (bx, 1.75, 0.56), (bx, 1.95, 0.5)]
    pts = [(bx, 0.98, 0.42), (bx, 1.25, 0.54), (bx, 1.5, 0.55), (bx, 1.75, 0.54), (bx, 2.02, 0.42)]
    for a, b in zip(pts, pts[1:]):
        tube(m, B, a, b, 0.025, 0.025, 5)
    tube(m, A, pts[0], (0.12, 1.5, 0.12), 0.007, 0.007, 3)
    tube(m, A, pts[-1], (0.12, 1.5, 0.12), 0.007, 0.007, 3)
    # nocked arrow
    tube(m, B, (0.12, 1.5, 0.12), (bx, 1.5, 0.9), 0.012, 0.012, 4)
    tube(m, B, (bx, 1.5, 0.9), (bx, 1.5, 1.0), 0.03, 0.0, 4)


@asset("theban_champion", "thebes", "Named Theban elite: horned helm, spiked pauldrons, huge bone-edged blade",
       THEBES[0], THEBES[1], 0.7)
@scaled(2.15)
def theban_champion(m, A, B):
    sw = body(m, A, B, bulk=1.35)
    theban_helm(m, A, B, horns=True)
    # heavy pauldrons with spikes
    for s in (-1, 1):
        m.sphere(A, (sw * s, 1.5, 0), 0.14, 3, 7, squash=0.7)
        tube(m, B, (sw * s * 1.2, 1.55, 0), (sw * s * 1.5, 1.78, 0), 0.04, 0.0, 5)
    # breastplate ribs
    for y in (1.12, 1.24, 1.36):
        m.box(B, (0, y, 0.15), (0.3, 0.04, 0.03))
    tbox(m, A, 0.4, 1.5, 0.2, 0.02, 0.36, 0.02, 0, -0.28, -0.18)  # heavy cloak
    # greatsword held two-handed, point up and forward
    arms(m, B, sw, ((-0.2, 1.1, 0.4), (0.2, 1.3, 0.4)), 0.065)
    tube(m, B, (0.0, 0.85, 0.45), (0.0, 1.4, 0.45), 0.03, 0.03, 5)  # grip
    m.box(B, (0, 1.4, 0.45), (0.4, 0.06, 0.07), y0=False)  # crossguard
    blade(m, B, (0, 1.42, 0.45), (0, 2.6, 0.5), 0.1, 0.025, edge_dir=(1, 0, 0))
    blade(m, A, (0, 1.5, 0.46), (0, 2.1, 0.47), 0.04, 0.03, edge_dir=(1, 0, 0))  # dark fuller
    m.sphere(B, (0, 0.82, 0.45), 0.05, 2, 5)


@asset("theban_sower", "thebes", "Theban sower: hooded tooth-planting priest with sack and bone trowel",
       THEBES[0], THEBES[1], 0.5)
@scaled(1.7)
def theban_sower(m, A, B):
    sw = body(m, A, B, bulk=0.95, greaves=False, tunic=False, belt=True)
    # long robe
    tbox(m, A, 0.04, 1.0, 0.3, 0.2, 0.21, 0.15)
    # hood and cowl
    m.sphere(A, (0, 1.66, -0.02), 0.15, 3, 8, squash=1.0)
    tube(m, A, (0, 1.78, -0.04), (0, 1.9, -0.2), 0.07, 0.0, 6)
    m.box(B, (0, 1.6, 0.11), (0.16, 0.12, 0.03))  # bone mask
    # big sack on the back
    m.sphere(B, (0, 1.05, -0.3), 0.32, 3, 8, squash=1.15)
    tube(m, A, (0, 1.4, -0.3), (0, 1.55, -0.28), 0.08, 0.03, 6)
    # teeth spilling from the sack and necklace of teeth
    for i, x in enumerate((-0.2, -0.1, 0.0, 0.1, 0.2)):
        tube(m, B, (x, 1.4, 0.13), (x * 1.1, 1.3 - 0.02 * (i % 2), 0.16), 0.02, 0.0, 4)
    # right arm holds trowel low and forward, left holds a tooth up
    arms(m, B, sw, ((-0.3, 1.25, 0.35), (0.3, 0.95, 0.4)), 0.045)
    tube(m, B, (0.3, 0.95, 0.4), (0.3, 0.95, 0.56), 0.02, 0.02, 4)  # handle
    blade(m, B, (0.3, 0.95, 0.56), (0.3, 0.72, 0.85), 0.06, 0.012, edge_dir=(1, 0, 0))
    tube(m, B, (-0.3, 1.25, 0.35), (-0.3, 1.45, 0.38), 0.03, 0.0, 5)  # tooth held up
