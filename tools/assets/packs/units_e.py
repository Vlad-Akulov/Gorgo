"""Units E: Athenian workers, philosopher, phalanx, heroes, ships, cart and owl scout."""
import math

from registry import asset

BLUE = (0.22, 0.38, 0.68)
WASH = (0.90, 0.87, 0.78)
PI = math.pi


# ---- local helpers (builders face +Z, y up; positions in metres) ---------------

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


def chain(m, mat, pts, r0, r1=None, seg=5):
    """Polyline of tubes (bent shafts, curved blades)."""
    r1 = r0 if r1 is None else r1
    n = len(pts) - 1
    for i in range(n):
        a = r0 + (r1 - r0) * i / n
        b = r0 + (r1 - r0) * (i + 1) / n
        tube(m, mat, pts[i], pts[i + 1], a, b, seg)


def slab(m, mat, c, size, rot=(0, 0, 0)):
    """Box centred at c."""
    m.box(mat, c, size, rot, y0=False)


def scaled(h):
    def deco(fn):
        def wrap(m, A, B):
            fn(m, A, B)
            for k, ts in m.tris.items():
                m.tris[k] = [tuple((v[0] * h / 1.8, v[1] * h / 1.8, v[2] * h / 1.8) for v in t) for t in ts]
        wrap.__module__ = fn.__module__
        wrap.__name__ = fn.__name__
        return wrap
    return deco


def arm(m, mat, S, H, bend=(0, -0.1, 0.06), r=0.05):
    E = tuple((S[i] + H[i]) / 2 + bend[i] for i in range(3))
    tube(m, mat, S, E, r * 1.1, r * 0.9, 5)
    tube(m, mat, E, H, r * 0.9, r * 0.75, 5)
    m.sphere(mat, H, r * 0.95, 2, 5)


def person(m, A, B, bulk=1.0, skirt=0.55, skirt_w=0.24, tunic=None, head=True, hands=None, legs=True, stoop=0.0):
    """Standing 1.8 m figure. A = clothes, B = skin. Returns (left_shoulder, right_shoulder)."""
    tunic = A if tunic is None else tunic
    sw = 0.26 * bulk
    if legs:
        for s in (-1, 1):
            tube(m, B, (0.1 * s, 0.9, 0), (0.1 * s, 0.07, 0), 0.075, 0.05, 5)
            m.box(B, (0.1 * s, 0, 0.04), (0.1, 0.07, 0.24))
    if skirt:
        tbox(m, tunic, skirt, 1.0, skirt_w * bulk, 0.16, 0.2 * bulk, 0.13)
    tbox(m, tunic, 0.98, 1.5, 0.2 * bulk, 0.12 + stoop * 0.0, sw, 0.15, 0, 0, stoop)
    for s in (-1, 1):
        m.sphere(tunic, (sw * s, 1.45, stoop), 0.07 * bulk, 2, 5)
    tube(m, B, (0, 1.48, stoop), (0, 1.55, stoop), 0.055, 0.05, 5)
    if head:
        m.sphere(B, (0, 1.63, stoop * 1.4), 0.105, 3, 7)
    return (-sw, 1.45, stoop), (sw, 1.45, stoop)


def hoplite_shield(m, A, B, pos, r=0.34, seg=12):
    m.cyl(B, pos, r, 0.05, seg, rot=(PI / 2, 0, 0))
    m.cyl(A, (pos[0], pos[1], pos[2] + 0.05), r * 0.82, 0.03, seg, rot=(PI / 2, 0, 0))
    m.sphere(B, (pos[0], pos[1], pos[2] + 0.09), 0.06, 2, 6)


def crest_helm(m, A, B, y=1.65, big=False, ridge=True, z=0.0):
    m.sphere(B, (0, y, z), 0.125, 3, 8, squash=0.95)
    m.box(B, (0, y - 0.05, z), (0.26, 0.07, 0.25), y0=False)
    for s in (-1, 1):
        m.box(B, (0.115 * s, y - 0.15, z + 0.02), (0.03, 0.14, 0.16))
    m.box(B, (0, y - 0.07, z + 0.115), (0.03, 0.12, 0.03))
    if big:
        tbox(m, A, y + 0.09, y + 0.12, 0.03, 0.19, 0.03, 0.18, 0, z, z)
        tbox(m, A, y + 0.11, y + 0.44, 0.03, 0.2, 0.025, 0.12, 0, z - 0.02, z - 0.15)
    elif ridge:
        tbox(m, A, y + 0.09, y + 0.25, 0.02, 0.2, 0.02, 0.07, 0, z - 0.05, z - 0.12)


def sword(m, B, base, tip, w=0.05):
    d = [tip[i] - base[i] for i in range(3)]
    mid = tuple(base[i] + d[i] * 0.35 for i in range(3))
    tube(m, B, base, mid, 0.02, w, 4)
    tube(m, B, mid, tip, w, 0.0, 4)


# ---- hull lofting for ships -------------------------------------------------------

def hull_ring(w, ytop, yk, full=0.6):
    """Convex ring (x, y): keel, three points up the right side (deck edge last), mirrored."""
    H = ytop - yk
    r = [(0, yk), (0.45 * w, yk + 0.12 * H), (0.9 * w, yk + 0.5 * H), (w, ytop)]
    l = [(-x, y) for x, y in reversed(r[1:])]
    return r + l


def loft(m, mat, stations, cap_ends=True):
    """stations: list of (z, ring). Each pair of stations becomes one convex piece."""
    for (z0, r0), (z1, r1) in zip(stations, stations[1:]):
        n = len(r0)
        tris = []
        for i in range(n):
            j = (i + 1) % n
            a, b = (r0[i][0], r0[i][1], z0), (r0[j][0], r0[j][1], z0)
            c, d = (r1[j][0], r1[j][1], z1), (r1[i][0], r1[i][1], z1)
            tris += [(a, b, c), (a, c, d)]
        if cap_ends and stations[0][0] == z0:
            cc = (sum(p[0] for p in r0) / n, sum(p[1] for p in r0) / n, z0)
            tris += [(cc, (r0[i][0], r0[i][1], z0), (r0[(i + 1) % n][0], r0[(i + 1) % n][1], z0)) for i in range(n)]
        if cap_ends and stations[-1][0] == z1:
            cc = (sum(p[0] for p in r1) / n, sum(p[1] for p in r1) / n, z1)
            tris += [(cc, (r1[i][0], r1[i][1], z1), (r1[(i + 1) % n][0], r1[(i + 1) % n][1], z1)) for i in range(n)]
        m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def ground(m):
    """Clamp stray vertices (oar blades dipping below the keel) up to y=0."""
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], max(v[1], 0.0), v[2]) for v in t) for t in ts]


def oar(m, mat, inboard, out_x, drop, back, seg=4, blade=True):
    """Oar from an inboard handle point out through the port, angled down and aft."""
    x0, y0, z0 = inboard
    sx = 1 if out_x > 0 else -1
    tip = (x0 + out_x, y0 - drop, z0 - back)
    tube(m, mat, (x0 - 0.5 * sx, y0 + 0.2, z0 + 0.05), tip, 0.035, 0.03, seg)
    if blade:
        tip2 = (tip[0] + 0.55 * sx * 0.5, tip[1] - 0.35, tip[2] - 0.12)
        tube(m, mat, tip, tip2, 0.09, 0.07, seg)


# ---- Athenian workers ----------------------------------------------------------

@asset("athenian_builder_mason", "athens", "Athenian mason: leather cap, apron, carries a stone block and raises mallet and chisel",
       BLUE, WASH, 0.55)
@scaled(1.75)
def athenian_builder_mason(m, A, B):
    L, R = person(m, A, B, bulk=1.05, skirt=0.5, skirt_w=0.25)
    m.sphere(A, (0, 1.69, 0), 0.115, 3, 8, squash=0.8)  # cap
    m.box(A, (0, 1.62, 0), (0.24, 0.04, 0.24), y0=False)
    tbox(m, B, 0.58, 1.3, 0.17, 0.02, 0.15, 0.02, 0, 0.16, 0.16)  # apron
    tbox(m, B, 0.94, 1.0, 0.215, 0.14, 0.21, 0.14)  # belt
    # left arm cradles a squared stone block against the belly
    arm(m, B, L, (-0.2, 1.05, 0.34), bend=(-0.04, -0.1, 0.05), r=0.052)
    arm(m, B, R, (0.2, 1.05, 0.34), bend=(0.04, -0.1, 0.05), r=0.052)
    m.box(B, (0, 0.88, 0.38), (0.46, 0.34, 0.3))
    m.box(A, (0, 1.22, 0.38), (0.42, 0.04, 0.26))  # lighter dressed top face band
    # chisel and mallet: tucked in the belt on the back
    tube(m, A, (0.18, 1.0, -0.16), (0.2, 1.35, -0.2), 0.02, 0.02, 4)
    m.box(A, (0.2, 1.38, -0.2), (0.12, 0.09, 0.09), y0=False)
    tube(m, A, (-0.15, 0.95, -0.16), (-0.15, 1.35, -0.2), 0.016, 0.01, 4)


@asset("athenian_farmer_with_scythe", "athens", "Athenian farmer: straw petasos hat, long sickle-scythe swung low across the field",
       BLUE, WASH, 0.9)
@scaled(1.7)
def athenian_farmer_with_scythe(m, A, B):
    L, R = person(m, A, B, bulk=0.95, skirt=0.52, skirt_w=0.22, stoop=0.1)
    # petasos: wide brim and low dome, chin cord
    m.cyl(B, (0, 1.69, 0.14), 0.3, 0.025, 12)
    m.sphere(B, (0, 1.69, 0.14), 0.12, 3, 8, squash=0.7)
    tbox(m, A, 0.94, 1.0, 0.205, 0.14, 0.2, 0.14, 0, 0, 0.05)  # sash
    tbox(m, A, 1.0, 1.5, 0.12, 0.02, 0.2, 0.02, 0, -0.18, -0.12)  # worn shoulder cape / bag
    # scythe snath: gripped by both hands, blade sweeping across the front
    snath = [(0.12, 1.62, 0.0), (0.15, 1.15, 0.28), (0.18, 0.62, 0.55), (0.12, 0.22, 0.78)]
    chain(m, B, snath, 0.026, 0.02, 5)
    m.sphere(B, snath[1], 0.04, 2, 5)
    arm(m, B, R, (0.15, 1.15, 0.28 + 0.05), bend=(0.05, -0.08, 0.04), r=0.05)
    arm(m, B, L, (0.14, 1.38, 0.1 + 0.05), bend=(-0.08, -0.1, 0.1), r=0.05)
    blade = [(0.12, 0.22, 0.78), (-0.2, 0.17, 0.94), (-0.55, 0.15, 0.96), (-0.85, 0.2, 0.86), (-1.05, 0.28, 0.72)]
    chain(m, A, blade, 0.05, 0.005, 4)
    # sheaf of grain tied at the belt
    tube(m, B, (-0.22, 0.55, -0.05), (-0.34, 1.0, -0.12), 0.05, 0.1, 6)
    tube(m, A, (-0.25, 0.7, -0.06), (-0.27, 0.74, -0.08), 0.1, 0.1, 6)


@asset("athenian_miner_with_pick", "athens", "Athenian Laurion silver miner: oil-lamp cap, ore sack and pick over the shoulder",
       BLUE, WASH, 0.6)
@scaled(1.65)
def athenian_miner_with_pick(m, A, B):
    L, R = person(m, A, B, bulk=1.1, skirt=0.45, skirt_w=0.24, stoop=0.12)
    # pointed felt cap with tiny lamp
    tube(m, A, (0, 1.7, 0.17), (0, 1.9, 0.08), 0.13, 0.0, 7)
    m.cyl(A, (0, 1.66, 0.17), 0.14, 0.05, 8)
    m.sphere(B, (0, 1.72, 0.31), 0.05, 2, 5)  # lamp
    tbox(m, A, 0.94, 1.0, 0.22, 0.14, 0.215, 0.14, 0, 0, 0.05)
    # heavy ore sack on the back
    m.sphere(B, (0, 1.05, -0.28), 0.3, 3, 8, squash=1.1)
    tube(m, A, (0, 1.38, -0.28), (0, 1.52, -0.26), 0.08, 0.03, 6)
    # pick: handle on right shoulder, double-pointed head forward
    tube(m, A, (0.3, 0.75, 0.3), (0.2, 1.75, -0.1), 0.028, 0.026, 5)
    tube(m, B, (0.2, 1.76, -0.55), (0.2, 1.76, 0.4), 0.04, 0.04, 5)
    tube(m, B, (0.2, 1.76, 0.4), (0.2, 1.76, 0.55), 0.04, 0.0, 5)
    tube(m, B, (0.2, 1.76, -0.55), (0.2, 1.76, -0.7), 0.04, 0.0, 5)
    arm(m, B, R, (0.3, 0.85, 0.28), bend=(0.04, -0.05, 0.05), r=0.058)
    arm(m, B, L, (-0.15, 1.65, 0.0), bend=(-0.1, 0.05, 0.1), r=0.058)  # steadying the handle... on shoulder
    # nugget of ore in left hand
    m.sphere(B, (-0.15, 1.72, 0.03), 0.06, 2, 5)


@asset("athenian_philosopher", "athens", "Athenian philosopher (support): long himation, gnarled staff and unrolled scroll, gesturing",
       BLUE, WASH, 0.55)
@scaled(1.8)
def athenian_philosopher(m, A, B):
    L, R = person(m, A, B, bulk=1.0, skirt=0.04, skirt_w=0.3, tunic=A)
    tbox(m, B, 0.04, 0.12, 0.31, 0.22, 0.3, 0.21)  # border stripe at the hem
    # himation drape across the chest and over the left shoulder
    tbox(m, B, 1.1, 1.52, 0.22, 0.16, 0.28, 0.17, 0, 0.0, 0.0)
    tbox(m, A, 1.25, 1.52, 0.12, 0.17, 0.3, 0.2, -0.07, 0.01, 0.0)
    tbox(m, A, 0.3, 1.5, 0.13, 0.02, 0.3, 0.02, -0.1, -0.2, -0.17)  # cloth hanging behind
    # long forked beard and hair
    tube(m, A, (0, 1.58, 0.1), (0, 1.3, 0.14), 0.07, 0.03, 6)
    m.sphere(A, (0, 1.68, -0.03), 0.115, 3, 7, squash=0.7)
    # left hand: staff planted
    chain(m, B, [(-0.32, 0.01, 0.2), (-0.34, 0.9, 0.22), (-0.32, 1.55, 0.2), (-0.36, 1.98, 0.2)], 0.028, 0.022, 5)
    m.sphere(B, (-0.36, 2.0, 0.2), 0.05, 2, 5)
    arm(m, B, L, (-0.33, 1.1, 0.24), bend=(-0.04, -0.1, 0.05))
    # right arm raised teaching, scroll in hand
    arm(m, B, R, (0.3, 1.5, 0.45), bend=(0.1, 0.1, 0.0))
    tube(m, B, (0.3, 1.38, 0.45), (0.3, 1.62, 0.45), 0.05, 0.05, 6)  # rolled scroll
    tube(m, A, (0.3, 1.38, 0.45), (0.3, 1.2, 0.5), 0.03, 0.02, 4)  # unrolled tail
    m.cyl(A, (0.3, 1.62, 0.45), 0.055, 0.02, 6)


def hoplite(m, A, B, ox=0.0, oz=0.0, spear_up=0.0):
    """Compact hoplite, scaled by 1 at 1.8 m; offset by (ox, oz)."""
    n = len(m.tris.get(A, [])), len(m.tris.get(B, []))
    L, R = person(m, A, B, bulk=1.0, skirt=0.5, skirt_w=0.26)
    crest_helm(m, A, B, big=False)
    tbox(m, A, 0.98, 1.1, 0.215, 0.135, 0.22, 0.135)
    # right hand overhand spear aimed forward over the shield rim
    arm(m, B, R, (0.2, 1.5, 0.42), bend=(0.04, 0.05, 0.1), r=0.048)
    tube(m, B, (0.2, 1.4, -0.5), (0.18, 1.55, 1.3), 0.022, 0.02, 5)
    tube(m, B, (0.18, 1.55, 1.3), (0.18, 1.57, 1.56), 0.038, 0.0, 5)
    arm(m, B, L, (-0.3, 1.1, 0.3), bend=(-0.04, -0.05, 0.05), r=0.048)
    hoplite_shield(m, A, B, (-0.3, 1.1, 0.3), 0.36, 10)
    new = {k: m.tris[k][n[i]:] for i, k in enumerate((A, B))}
    for k in (A, B):
        del m.tris[k][n[(A, B).index(k)]:]
        for t in new[k]:
            m.tris[k].append(tuple((v[0] + ox, v[1], v[2] + oz) for v in t))


@asset("athenian_hoplite_phalanx_rank", "athens", "Athenian phalanx rank: three hoplites shoulder to shoulder, shields locked, spears levelled",
       BLUE, WASH, 1.6)
def athenian_hoplite_phalanx_rank(m, A, B):
    for i, x in enumerate((-0.78, 0.0, 0.78)):
        hoplite(m, A, B, ox=x, oz=0.0)


@asset("athenian_strategos_hero", "athens", "Named Athenian strategos: tall transverse-crested helm, bronze cuirass, flowing blue cloak, sword pointing the charge",
       BLUE, WASH, 0.7)
@scaled(1.9)
def athenian_strategos_hero(m, A, B):
    L, R = person(m, A, B, bulk=1.15, skirt=0.5, skirt_w=0.27)
    crest_helm(m, A, B, big=True)
    # muscle cuirass and pteruges
    tbox(m, B, 1.0, 1.5, 0.21, 0.13, 0.27, 0.16)
    for x in (-0.17, -0.06, 0.06, 0.17):
        m.box(B, (x, 0.72, 0.13), (0.09, 0.3, 0.03))
    tbox(m, A, 0.96, 1.04, 0.225, 0.14, 0.22, 0.14)
    for s in (-1, 1):
        m.sphere(B, (0.3 * s * 1.15, 1.47, 0), 0.1, 3, 6, squash=0.7)
    # big cloak: pinned at shoulders, streaming back
    tbox(m, A, 0.25, 1.5, 0.18, 0.02, 0.32, 0.02, 0, -0.38, -0.17)
    tbox(m, A, 1.4, 1.52, 0.32, 0.07, 0.3, 0.06, 0, -0.14, -0.12)
    # sword arm thrust out, left arm holds shield
    arm(m, B, R, (0.32, 1.75, 0.35), bend=(0.06, 0.05, 0.0), r=0.058)
    sword(m, B, (0.32, 1.75, 0.35), (0.34, 2.3, 0.5), 0.07)
    m.box(B, (0.32, 1.76, 0.36), (0.2, 0.04, 0.05), y0=False)
    arm(m, B, L, (-0.4, 1.1, 0.28), bend=(-0.04, -0.05, 0.05), r=0.058)
    hoplite_shield(m, A, B, (-0.42, 1.1, 0.28), 0.4, 12)
    for s in (-1, 1):
        tube(m, B, (0.1 * s, 0.5, 0.03), (0.1 * s, 0.1, 0.03), 0.09, 0.065, 6)  # greaves


@asset("athenian_orator_hero", "athens", "Athenian statesman-orator (Pericles): Corinthian helm pushed back, long robe, arm outstretched, scroll in hand, on a low bema",
       BLUE, WASH, 0.7)
@scaled(1.85)
def athenian_orator_hero(m, A, B):
    m.box(B, (0, 0, 0), (1.0, 0.16, 0.8))  # bema step
    m.box(B, (0, 0.16, 0), (0.8, 0.1, 0.6))
    # raise figure by building at origin then shifting
    n0 = {k: len(v) for k, v in m.tris.items()}
    L, R = person(m, A, B, bulk=1.0, skirt=0.04, skirt_w=0.3)
    tbox(m, B, 0.04, 0.1, 0.31, 0.2, 0.3, 0.2)
    tbox(m, B, 1.05, 1.52, 0.22, 0.15, 0.27, 0.16)  # sash
    tbox(m, A, 1.1, 1.54, 0.1, 0.17, 0.3, 0.19, 0.08, 0.0, 0.0)
    tbox(m, A, 0.3, 1.5, 0.14, 0.02, 0.28, 0.02, 0, -0.17, -0.15)
    # Pericles: elongated skull under a Corinthian helm pushed back
    m.sphere(B, (0, 1.69, -0.05), 0.12, 3, 8, squash=1.2)
    m.sphere(A, (0, 1.76, -0.08), 0.15, 3, 8, squash=0.95)
    m.box(A, (0, 1.68, 0.08), (0.28, 0.1, 0.12), y0=False)
    tbox(m, A, 1.86, 1.98, 0.02, 0.18, 0.02, 0.08, 0, -0.1, -0.2)  # crest
    tube(m, A, (0, 1.98, -0.12), (0, 1.8, -0.3), 0.04, 0.02, 4)  # plume tail
    # right arm outstretched mid-speech, left holds a scroll to the chest
    arm(m, B, R, (0.62, 1.55, 0.35), bend=(0.0, 0.08, 0.0), r=0.055)
    arm(m, B, L, (-0.15, 1.2, 0.3), bend=(-0.05, -0.05, 0.08), r=0.055)
    tube(m, B, (-0.15, 1.1, 0.3), (-0.15, 1.35, 0.3), 0.05, 0.05, 6)
    m.cyl(A, (-0.15, 1.35, 0.3), 0.055, 0.02, 6)
    for k, v in m.tris.items():
        for i in range(n0.get(k, 0), len(v)):
            v[i] = tuple((p[0], p[1] + 0.26, p[2]) for p in v[i])


# ---- ships ---------------------------------------------------------------------

@asset("athenian_trireme", "athens", "Athenian trireme warship: three oar banks, bronze ram, high stern with aphlaston, brailed sail (scaled to 20 m)",
       BLUE, WASH, 11.0, floating=False)
def athenian_trireme(m, A, B):
    st = [(-10.0, 0.45, 2.3, 1.1), (-9.0, 0.8, 1.9, 0.5), (-7.0, 1.05, 1.5, 0.05), (-3.0, 1.2, 1.4, 0.0),
          (3.0, 1.2, 1.4, 0.0), (6.5, 1.05, 1.45, 0.05), (8.5, 0.65, 1.6, 0.4), (9.4, 0.3, 1.8, 0.8)]
    loft(m, A, [(z, hull_ring(w, yt, yk)) for z, w, yt, yk in st])
    # deck planking and stripe
    m.box(B, (0, 1.4, -0.5), (1.6, 0.07, 14.0))
    m.box(B, (0, 1.43, -8.4), (0.8, 0.5, 1.6))  # stern cabin
    # wale stripe in whitewash along the hull sides
    for s in (-1, 1):
        tube(m, B, (1.16 * s, 1.0, -7.0), (1.17 * s, 1.02, 7.0), 0.07, 0.07, 4)
    # stern: curved aphlaston fan and stern post
    chain(m, A, [(0, 2.2, -9.9), (0, 2.9, -10.4), (0, 3.6, -10.2), (0, 4.0, -9.7)], 0.16, 0.08, 5)
    tbox(m, B, 3.7, 4.2, 0.02, 0.35, 0.3, 0.05, 0, -9.7, -9.6)
    # bow: raised stempost and bronze ram
    chain(m, A, [(0, 1.7, 9.2), (0, 2.1, 9.7), (0, 2.5, 9.55)], 0.12, 0.07, 5)
    tube(m, B, (0, 0.5, 9.0), (0, 0.45, 11.0), 0.2, 0.05, 6)
    # outriggers (parexeiresia) carrying the top oar bank
    for s in (-1, 1):
        m.box(B, (1.5 * s, 1.15, -0.5), (0.9, 0.12, 11.0), (0, 0, 0.12 * s), y0=False)
        for z in (-5.5, -2.5, 0.5, 3.5):
            tube(m, B, (1.1 * s, 0.9, z), (1.75 * s, 1.15, z), 0.05, 0.05, 4)
    # three oar banks: 9 oars each per side, staggered
    for s in (-1, 1):
        for i in range(9):
            z = -6.2 + i * 1.3
            oar(m, B, (0.95 * s, 0.85, z), 2.2 * s, 0.7, 0.5, blade=True)           # thalamite
            oar(m, B, (1.05 * s, 1.2, z + 0.43), 2.2 * s, 1.1, 0.5, blade=True)      # zygite
            oar(m, B, (1.6 * s, 1.55, z + 0.86), 2.3 * s, 1.2, 0.5, blade=True)      # thranite
    # mast with yard and brailed-up sail
    tube(m, B, (0, 1.4, 1.0), (0, 7.2, 1.0), 0.16, 0.1, 6)
    m.box(B, (0, 6.4, 1.0), (7.5, 0.1, 0.1), y0=False)
    tbox(m, A, 5.8, 6.35, 3.4, 0.04, 3.4, 0.04, 0, 1.1, 1.1)
    m.box(B, (0, 3.5, 1.0), (0.2, 0.06, 0.06), y0=False)
    # steering oars on the quarters
    for s in (-1, 1):
        tube(m, B, (0.8 * s, 2.0, -9.0), (1.1 * s, 0.1, -9.9), 0.07, 0.06, 5)
    ground(m)


@asset("athenian_merchant_ship", "athens", "Athenian round-hulled cargo ship (holkas): deep belly, single square sail, amphora cargo, 14 m",
       BLUE, WASH, 7.5)
def athenian_merchant_ship(m, A, B):
    st = [(-7.0, 0.5, 2.8, 1.3), (-6.0, 1.3, 2.2, 0.4), (-3.5, 2.0, 1.9, 0.0), (0.0, 2.3, 1.8, 0.0),
          (3.5, 2.1, 1.85, 0.0), (6.0, 1.3, 2.2, 0.5), (7.0, 0.45, 2.7, 1.2)]
    loft(m, A, [(z, hull_ring(w, yt, yk)) for z, w, yt, yk in st])
    m.box(B, (0, 1.8, 0.0), (3.9, 0.08, 11.5))  # deck
    for s in (-1, 1):
        tube(m, B, (2.28 * s, 1.15, -4.0), (2.3 * s, 1.17, 4.0), 0.09, 0.09, 4)
        tube(m, B, (2.0 * s, 1.75, -5.5), (2.05 * s, 1.75, 5.5), 0.1, 0.1, 5)  # rail
    # bow and stern curves
    chain(m, A, [(0, 2.4, 6.9), (0, 3.0, 7.2), (0, 3.5, 6.8)], 0.15, 0.09, 5)
    chain(m, A, [(0, 2.6, -6.9), (0, 3.4, -7.2), (0, 4.1, -6.7)], 0.18, 0.1, 5)
    m.box(B, (0, 1.8, -4.8), (2.6, 1.3, 2.6))  # aft cabin
    tbox(m, A, 3.1, 3.4, 1.5, 1.5, 1.7, 1.7, 0, -4.8, -4.8)
    # mast, yard, sail
    tube(m, B, (0, 1.8, 1.3), (0, 9.5, 1.3), 0.2, 0.12, 7)
    m.box(B, (0, 8.8, 1.3), (7.0, 0.14, 0.14), y0=False)
    tbox(m, A, 4.4, 8.75, 3.3, 0.05, 3.5, 0.05, 0, 1.45, 1.45)
    m.box(B, (0, 6.5, 1.55), (0.14, 3.0, 0.05), y0=False)  # whitewash stripe
    # cargo: amphorae and bales on deck
    for i, (x, z) in enumerate([(-1.0, 3.6), (0.0, 3.8), (1.0, 3.6), (-0.5, 2.9), (0.5, 2.9), (-1.0, -0.3), (1.0, -0.3), (0.0, 0.0)]):
        tube(m, B, (x, 1.85, z), (x, 2.55, z), 0.33, 0.16, 6)
        m.sphere(B, (x, 2.1, z), 0.36, 2, 6)
    # steering oars
    for s in (-1, 1):
        chain(m, B, [(1.9 * s, 3.0, -5.9), (2.5 * s, 1.4, -6.6), (2.7 * s, 0.1, -7.1)], 0.1, 0.07, 4)
    tube(m, B, (0, 3.3, 6.9), (0, 3.5, 7.8), 0.1, 0.06, 5)  # bowsprit-like spar


@asset("athenian_fishing_boat", "athens", "Athenian fishing boat: small open skiff with mast stub, oars, net and catch basket, 5 m",
       BLUE, WASH, 2.8)
def athenian_fishing_boat(m, A, B):
    st = [(-2.4, 0.3, 1.0, 0.45), (-1.8, 0.65, 0.95, 0.1), (0.0, 0.85, 0.95, 0.0), (1.6, 0.7, 0.98, 0.1), (2.5, 0.2, 1.3, 0.6)]
    loft(m, A, [(z, hull_ring(w, yt, yk)) for z, w, yt, yk in st])
    for z in (-1.2, 0.2, 1.2):
        m.box(B, (0, 0.8, z), (1.5, 0.07, 0.3), y0=False)  # thwarts
    # inner floor lighter strip
    m.box(B, (0, 0.5, 0), (0.9, 0.05, 3.5), y0=False)
    # pair of oars
    for s in (-1, 1):
        oar(m, B, (0.8 * s, 0.9, 0.2), 1.3 * s, 0.7, 0.2, seg=4)
    # mast and small lateen-ish sail furled
    tube(m, B, (0, 0.5, 0.9), (0, 3.2, 0.9), 0.06, 0.04, 5)
    tube(m, B, (0.0, 2.9, 0.9), (0.15, 2.5, -1.4), 0.04, 0.03, 4)
    m.box(A, (0, 1.4, 0.0), (0.04, 1.5, 1.8), (0, 0, 0), y0=False)  # compact sail panel
    # net bundle (rope-ish ball) and catch basket
    m.sphere(B, (0.0, 0.75, -1.6), 0.4, 3, 7, squash=0.6)
    tube(m, A, (0.3, 0.55, 1.5), (0.35, 0.95, 1.55), 0.22, 0.28, 7)
    m.sphere(B, (0.32, 1.0, 1.55), 0.18, 2, 6, squash=0.5)
    # stem post
    chain(m, A, [(0, 0.9, 2.45), (0, 1.3, 2.7)], 0.07, 0.05, 4)
    ground(m)


@asset("athenian_donkey_cart", "athens", "Athenian donkey cart: pack donkey in harness pulling a two-wheeled blue-sided goods cart",
       BLUE, WASH, 1.7)
def athenian_donkey_cart(m, A, B):
    # donkey (front at +Z), body centred at z = 1.2
    z0 = 1.15
    for sx in (-1, 1):
        for sz in (-1, 1):
            tube(m, B, (0.17 * sx, 0.75, z0 + 0.38 * sz), (0.17 * sx, 0.07, z0 + 0.38 * sz), 0.06, 0.035, 5)
            m.box(B, (0.17 * sx, 0, z0 + 0.38 * sz + 0.01), (0.09, 0.08, 0.1))
    tbox(m, B, 0.7, 1.15, 0.25, 0.55, 0.27, 0.55, 0, z0, z0)  # barrel
    tbox(m, A, 0.78, 1.0, 0.28, 0.2, 0.28, 0.2, 0, z0 - 0.1, z0 - 0.1)  # saddle blanket
    tube(m, B, (0, 1.05, z0 + 0.5), (0, 1.5, z0 + 0.78), 0.12, 0.09, 6)  # neck
    tbox(m, B, 1.35, 1.6, 0.09, 0.12, 0.11, 0.16, 0, z0 + 0.88, z0 + 0.93)  # head
    tube(m, B, (0, 1.38, z0 + 0.9), (0, 1.33, z0 + 1.25), 0.08, 0.06, 6)  # muzzle
    for s in (-1, 1):
        tube(m, B, (0.06 * s, 1.58, z0 + 0.82), (0.1 * s, 1.88, z0 + 0.78), 0.035, 0.0, 4)  # ears
    tube(m, B, (0, 1.1, z0 - 0.5), (0, 0.55, z0 - 0.62), 0.03, 0.015, 4)  # tail
    tube(m, A, (-0.27, 0.9, z0 + 0.45), (0.27, 0.9, z0 + 0.45), 0.04, 0.04, 4)  # collar strap
    # shafts from donkey flanks back to the cart
    for s in (-1, 1):
        tube(m, B, (0.3 * s, 0.85, z0 + 0.4), (0.4 * s, 0.85, -0.6), 0.03, 0.03, 4)
    # cart bed and wheels
    zc = -1.0
    tbox(m, A, 0.62, 0.72, 0.55, 0.9, 0.55, 0.9, 0, zc, zc)  # floor
    for s in (-1, 1):
        tbox(m, A, 0.72, 1.1, 0.03, 0.9, 0.03, 0.9, 0.52 * s, zc, zc)  # side boards
    tbox(m, A, 0.72, 1.1, 0.5, 0.03, 0.5, 0.03, 0, zc - 0.87, zc - 0.87)
    for s in (-1, 1):
        m.cyl(B, (0.62 * s, 0.45, zc), 0.45, 0.07, 12, rot=(0, 0, PI / 2))
        m.cyl(A, (0.65 * s, 0.45, zc), 0.1, 0.06, 6, rot=(0, 0, PI / 2))
    tube(m, B, (-0.6, 0.45, zc), (0.6, 0.45, zc), 0.04, 0.04, 4)
    # goods: amphorae and a sack
    for x, z in ((-0.25, zc + 0.3), (0.25, zc + 0.3), (0.0, zc - 0.35)):
        tube(m, B, (x, 0.72, z), (x, 1.3, z), 0.17, 0.1, 6)
        m.sphere(B, (x, 0.98, z), 0.19, 2, 6)


@asset("athenian_owl_scout", "athens", "Athena's owl scout: wings spread in glide, big round eyes, hovers (origin at centre)",
       BLUE, WASH, 0.4, floating=True)
def athenian_owl_scout(m, A, B):
    # body: plump egg tilted slightly
    m.sphere(B, (0, 0, 0), 0.11, 3, 8, squash=1.3, rot=(0.25, 0, 0))
    m.sphere(B, (0, 0.13, 0.07), 0.085, 3, 8, squash=0.9)  # head
    for s in (-1, 1):
        m.sphere(A, (0.04 * s, 0.14, 0.14), 0.035, 2, 6)  # eyes
        m.sphere(B, (0.04 * s, 0.14, 0.17), 0.015, 2, 5)
        tube(m, A, (0.05 * s, 0.2, 0.06), (0.07 * s, 0.27, 0.05), 0.02, 0.0, 4)  # ear tufts
    tube(m, A, (0, 0.12, 0.17), (0, 0.09, 0.22), 0.02, 0.0, 4)  # beak
    # wings: three feather tiers each, swept up a little
    for s in (-1, 1):
        for i, (ln, wd, dz) in enumerate(((0.3, 0.2, 0.0), (0.28, 0.18, -0.12), (0.22, 0.14, -0.22))):
            tip = (0.1 * s + s * ln * 1.9, 0.03 + 0.08 * i + 0.03 * i, dz - 0.04 * i)
            base = (0.08 * s, 0.03, dz + 0.05)
            hexa(m, A, [(base[0], base[1] - 0.015, base[2] - 0.0),
                        (base[0], base[1] - 0.015, base[2] + wd * 0.5),
                        (base[0], base[1] + 0.015, base[2] - 0.0),
                        (base[0], base[1] + 0.015, base[2] + wd * 0.5),
                        (tip[0], tip[1] - 0.005, tip[2] - wd * 0.6),
                        (tip[0], tip[1] - 0.005, tip[2] - wd * 0.2),
                        (tip[0], tip[1] + 0.005, tip[2] - wd * 0.6),
                        (tip[0], tip[1] + 0.005, tip[2] - wd * 0.2)] if s > 0 else
                 [(base[0], base[1] - 0.015, base[2]), (base[0], base[1] - 0.015, base[2] + wd * 0.5),
                  (base[0], base[1] + 0.015, base[2]), (base[0], base[1] + 0.015, base[2] + wd * 0.5),
                  (tip[0], tip[1] - 0.005, tip[2] - wd * 0.6), (tip[0], tip[1] - 0.005, tip[2] - wd * 0.2),
                  (tip[0], tip[1] + 0.005, tip[2] - wd * 0.6), (tip[0], tip[1] + 0.005, tip[2] - wd * 0.2)])
    # tail fan and feet
    tbox(m, A, -0.06, -0.02, 0.06, 0.02, 0.1, 0.02, 0, -0.17, -0.3)
    for s in (-1, 1):
        tube(m, B, (0.04 * s, -0.12, 0.02), (0.04 * s, -0.2, 0.06), 0.015, 0.01, 4)
