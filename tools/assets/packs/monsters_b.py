"""Monsters B: sea monsters, harpies, Gorgon kin, satyrs. Neutral faction.

All builders face +Z. Pieces are convex (limb frustums, tapered boxes, ellipsoids)
so the mesh winding fix in Mesh._add works.
"""
import math

from mesh import _rot
from registry import asset

NEUTRAL = "neutral"


def _sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def _add3(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def _mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def _dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def _cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def _norm(a):
    l = math.sqrt(_dot(a, a)) or 1.0
    return (a[0] / l, a[1] / l, a[2] / l)
def _lerp(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def _jit(i, k=0):
    """Deterministic pseudo random in [-1, 1]."""
    v = math.sin(i * 12.9898 + k * 78.233) * 43758.5453
    return (v - math.floor(v)) * 2 - 1


def _frame(a, b, up=(0, 1, 0)):
    ez = _norm(_sub(b, a))
    if abs(_dot(ez, up)) > 0.97:
        up = (1, 0, 0) if abs(ez[0]) < 0.9 else (0, 0, 1)
    ex = _norm(_cross(up, ez))
    ey = _cross(ez, ex)
    return ex, ey, ez


class W:
    """Local-frame drawing helper: scale, then pitch/yaw, then translate."""

    def __init__(self, m, pos=(0, 0, 0), yaw=0.0, sc=1.0, pitch=0.0):
        self.m, self.pos, self.yaw, self.sc, self.pitch = m, pos, yaw, sc, pitch

    def p(self, v):
        x, y, z = _rot((v[0] * self.sc, v[1] * self.sc, v[2] * self.sc), self.pitch, self.yaw, 0)
        return (x + self.pos[0], y + self.pos[1], z + self.pos[2])

    def put(self, mat, tris):
        self.m._add(mat, [tuple(self.p(v) for v in t) for t in tris], (0, 0, 0), (0, 0, 0))

    def limb(self, mat, a, b, r0, r1, seg=6, caps=True):
        ex, ey, _ = _frame(a, b)
        ring = lambda c, r: [tuple(c[k] + r * (ex[k] * math.cos(2 * math.pi * i / seg) + ey[k] * math.sin(2 * math.pi * i / seg))
                                   for k in range(3)) for i in range(seg)]
        ra, rb = ring(a, r0), ring(b, r1)
        tris = []
        for i in range(seg):
            j = (i + 1) % seg
            tris.append((ra[i], rb[i], ra[j]))
            if r1 > 1e-6:
                tris.append((ra[j], rb[i], rb[j]))
            if caps and r0 > 1e-6:
                tris.append((a, ra[j], ra[i]))
            if caps and r1 > 1e-6:
                tris.append((b, rb[i], rb[j]))
        self.put(mat, tris)

    def obox(self, mat, a, b, w0, t0, w1=None, t1=None, up=(0, 1, 0)):
        w1 = w0 if w1 is None else w1
        t1 = t0 if t1 is None else t1
        ex, ey, _ = _frame(a, b, up)
        v = []
        for c, w, t in ((a, w0, t0), (b, w1, t1)):
            for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                v.append(tuple(c[k] + ex[k] * sx * w / 2 + ey[k] * sy * t / 2 for k in range(3)))
        tris = []
        for q in ((0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            tris += [(v[q[0]], v[q[1]], v[q[2]]), (v[q[0]], v[q[2]], v[q[3]])]
        self.put(mat, tris)

    def ell(self, mat, c, r, rot=(0, 0, 0), rings=4, seg=8):
        rx, ry, rz = r if isinstance(r, tuple) else (r, r, r)
        pts = []
        for i in range(rings + 1):
            ph = math.pi * i / rings
            row = []
            for j in range(seg):
                th = 2 * math.pi * j / seg
                q = _rot((rx * math.sin(ph) * math.cos(th), ry * math.cos(ph), rz * math.sin(ph) * math.sin(th)), *rot)
                row.append((q[0] + c[0], q[1] + c[1], q[2] + c[2]))
            pts.append(row)
        tris = []
        for i in range(rings):
            for j in range(seg):
                k = (j + 1) % seg
                a, b, cc, d = pts[i][j], pts[i][k], pts[i + 1][k], pts[i + 1][j]
                if i > 0:
                    tris.append((a, b, cc))
                if i < rings - 1:
                    tris.append((a, cc, d))
        self.put(mat, tris)

    def chain(self, mat, pts, r0, r1, seg=6, ball=False, caps_ends=True):
        n = len(pts) - 1
        rad = lambda i: r0 + (r1 - r0) * i / n
        for i in range(n):
            self.limb(mat, pts[i], pts[i + 1], rad(i), rad(i + 1), seg,
                      caps=(caps_ends and (i == 0 or i == n - 1)) or ball)
            if ball and i > 0:
                self.ell(mat, pts[i], rad(i) * 1.05, rings=2, seg=seg)

    def cone(self, mat, base, tip, r, seg=5):
        self.limb(mat, base, tip, r, 0.0, seg)


def _ground(m):
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def _bez(a, c, b, t):
    return _lerp(_lerp(a, c, t), _lerp(c, b, t), t)


# ---- dog head used by Scylla --------------------------------------------------

def dog_head(m, A, B, pos, d, sc=1.0, open_=0.35):
    d = _norm(d)
    yaw = math.atan2(d[0], d[2])
    pitch = -math.asin(max(-1, min(1, d[1])))
    w = W(m, pos, yaw, sc, pitch)
    w.ell(A, (0, 0, 0), (0.5, 0.45, 0.55), rings=4, seg=8)
    w.obox(A, (0, 0.0, 0.4), (0, -0.02, 1.25), 0.52, 0.42, 0.34, 0.3)  # upper snout
    w.obox(A, (0, -0.28, 0.3), (0, -0.28 - 0.5 * open_, 1.1), 0.4, 0.14, 0.26, 0.1)  # lower jaw, open
    for s in (-1, 1):
        w.cone(A, (s * 0.3, 0.3, -0.05), (s * 0.6, 0.85, -0.3), 0.2, 4)  # ears
        w.cone(B, (s * 0.12, -0.15, 1.1), (s * 0.12, -0.15 - 0.3, 1.1), 0.07, 4)  # fangs
        w.cone(B, (s * 0.1, -0.3, 0.9), (s * 0.1, -0.3 + 0.22, 0.9), 0.06, 4)
    w.ell(B, (0, 0.0, 1.27), (0.1, 0.07, 0.07), rings=2, seg=5)  # nose


# ---- Scylla ---------------------------------------------------------------------

@asset("scylla", NEUTRAL, "Heroic sea monster: woman torso on a sea rock with six dog-head tentacles",
       (0.33, 0.48, 0.42), (0.46, 0.43, 0.38), 3.8)
def scylla(m, A, B):
    w = W(m)
    # sea rock
    w.limb(B, (0, 0, 0), (0, 1.9, 0), 3.4, 2.3, 9)
    w.limb(B, (0.2, 1.9, 0), (0.2, 2.9, 0), 2.2, 1.5, 8)
    for i in range(5):
        a = i * 2.4 + 0.5
        w.ell(B, (3.5 * math.cos(a), 0.5, 3.5 * math.sin(a)), (1.0 + 0.2 * _jit(i), 0.8, 0.9), rot=(0.2, a, 0.1), rings=3, seg=6)
    for i in range(4):
        a = i * 1.7 + 1.0
        w.cone(B, (2.2 * math.cos(a), 2.0, 2.2 * math.sin(a)), (2.4 * math.cos(a), 3.4 + 0.3 * i, 2.4 * math.sin(a)), 0.4, 5)
    t = W(m, (0, 3.0 - 3.0 * 1.15, 0), 0.0, 1.15)
    # lower body and torso
    t.ell(A, (0, 3.3, 0), (1.5, 0.9, 1.3), rings=3, seg=8)
    t.ell(A, (0, 4.2, 0), (1.1, 1.0, 0.8))
    t.ell(A, (0, 5.2, 0.05), (1.45, 1.05, 0.95))
    t.ell(B, (0, 5.0, 0.8), (1.5, 0.28, 0.4), rot=(0.1, 0, 0), rings=2, seg=8)  # rock-grey bandeau
    t.limb(A, (0, 5.8, 0), (0, 6.3, 0.1), 0.38, 0.32, 6)
    t.ell(A, (0, 6.7, 0.15), (0.62, 0.7, 0.6))
    for s in (-1, 1):  # eyes ridge and hair
        t.ell(B, (s * 0.25, 6.8, 0.68), (0.14, 0.08, 0.06), rings=2, seg=5)
        t.chain(A, [(s * 0.35, 7.2, -0.1), (s * 0.75, 6.6, -0.5), (s * 0.95, 5.7, -0.6), (s * 0.8, 4.9, -0.45)], 0.25, 0.1, 5)
        t.chain(A, [(s * 1.5, 5.6, 0), (s * 2.3, 6.3, 0.35), (s * 2.5, 7.5, 0.8)], 0.38, 0.26, 6, ball=True)  # raised arms
        t.ell(A, (s * 2.5, 7.8, 0.8), (0.3, 0.38, 0.2), rings=3, seg=6)
    t.chain(A, [(0, 7.2, -0.2), (0, 7.4, -0.55), (0, 6.5, -0.75)], 0.3, 0.12, 5)
    # six dog-head tentacles
    ends = [(5.2, 6.4), (4.6, 4.6), (4.8, 7.8), (4.8, 3.6), (4.2, 6.8), (5.4, 5.2)]
    for i in range(6):
        a = i * math.pi / 3 + 0.25
        ca, sa = math.cos(a), math.sin(a)
        R, H = ends[i]
        p0 = (0.9 * ca, 3.1, 0.9 * sa)
        T = (R * ca, H, R * sa)
        C = (0.5 * R * ca, max(3.1, H) + 1.0 + 0.4 * _jit(i), 0.5 * R * sa)
        pts = [_bez(p0, C, T, k / 6) for k in range(7)]
        w.chain(A, pts, 0.8, 0.38, 6, ball=True)
        dh = _norm(_sub(T, pts[5]))
        dog_head(m, A, B, _add3(T, _mul(dh, 0.4)), (dh[0] + 0.3 * ca, dh[1] - 0.15, dh[2] + 0.3 * sa), 1.25, 0.35 + 0.1 * (i % 2))
    _ground(m)


# ---- Charybdis ------------------------------------------------------------------

@asset("charybdis", NEUTRAL, "Whirlpool maw: spiral of ripple ramps ringed with foam teeth, 14 m wide",
       (0.12, 0.30, 0.38), (0.86, 0.92, 0.90), 7.0)
def charybdis(m, A, B):
    w = W(m)
    N, TURNS = 54, 3
    def rr(t): return 6.4 * (1 - t) + 2.3 * t
    def hh(t): return 1.15 * (1 - t) + 0.3
    for i in range(N):
        t0, t1 = i / N, (i + 1) / N
        a0, a1 = TURNS * 2 * math.pi * t0, TURNS * 2 * math.pi * t1
        p0 = (rr(t0) * math.cos(a0), hh(t0) / 2, rr(t0) * math.sin(a0))
        p1 = (rr(t1) * math.cos(a1), hh(t1) / 2, rr(t1) * math.sin(a1))
        w.obox(A, p0, p1, 1.5 - 0.5 * t0, hh(t0), 1.5 - 0.5 * t1, hh(t1))
        if i % 3 == 0:  # foam crest on the ramp
            q0 = (p0[0], hh(t0) + 0.04, p0[2])
            q1 = (p1[0], hh(t1) + 0.04, p1[2])
            w.obox(B, q0, q1, 0.35, 0.1, 0.3, 0.1)
    # rim of curling wave-teeth
    for i in range(16):
        a = i * 2 * math.pi / 16 + 0.1
        ca, sa = math.cos(a), math.sin(a)
        w.limb(B, (7.0 * ca, 0, 7.0 * sa), (5.7 * ca, 1.9 + 0.15 * _jit(i), 5.7 * sa), 0.55, 0.0, 5)
    # inner maw: ring of teeth leaning over the hole
    for i in range(12):
        a = i * 2 * math.pi / 12
        ca, sa = math.cos(a), math.sin(a)
        w.limb(B, (2.5 * ca, 0, 2.5 * sa), (1.1 * ca, 1.5 + 0.2 * _jit(i, 3), 1.1 * sa), 0.38, 0.0, 5)
    for i in range(6):
        a = i * math.pi / 3 + 0.3
        ca, sa = math.cos(a), math.sin(a)
        w.limb(A, (2.3 * ca, 0, 2.3 * sa), (1.6 * ca, 1.0, 1.6 * sa), 0.5, 0.2, 5)
    _ground(m)


# ---- Harpy figures ----------------------------------------------------------------

def harpy_fig(w, A, B, mode="fly", y0=0.0, sing=False):
    """Winged woman-bird. A = feathers/hair/rock, B = skin and talons."""
    if mode == "fly":
        w.ell(B, (0, 1.68, 0.02), (0.2, 0.3, 0.15), rot=(0.3, 0, 0))
        w.ell(A, (0, 1.3, -0.05), (0.22, 0.3, 0.2), rot=(0.55, 0, 0))
        w.limb(B, (0, 1.9, 0.0), (0, 2.0, 0.07), 0.06, 0.05, 5)
        w.ell(B, (0, 2.12, 0.1), (0.12, 0.14, 0.12), rings=3, seg=7)
        w.ell(A, (0, 2.16, 0.02), (0.15, 0.16, 0.14), rings=3, seg=7)
        for s in (-1, 1):
            w.chain(A, [(s * 0.08, 2.25, 0), (s * 0.14, 1.95, -0.2), (s * 0.12, 1.65, -0.35)], 0.07, 0.04, 5)
            sh, wr = (s * 0.18, 1.8, 0.0), (s * 1.0, 2.3, -0.1)
            w.limb(A, sh, wr, 0.08, 0.05, 5)
            for k in range(6):  # primaries fan
                ang = -0.25 + k * 0.28
                L = 1.15 - 0.04 * k
                tip = (wr[0] + s * L * math.cos(ang), wr[1] + 0.12 - 0.22 * k * 0.4, wr[2] - L * math.sin(ang) * 0.9)
                w.obox(A, wr, tip, 0.22, 0.03, 0.12, 0.02)
            for k in range(5):  # secondaries
                u = 0.15 + 0.17 * k
                b = _lerp(sh, wr, u)
                w.obox(A, b, (b[0] + s * 0.12, b[1] - 0.12, b[2] - 0.95 + 0.05 * k), 0.22, 0.03, 0.14, 0.02)
            w.chain(B, [(s * 0.1, 1.2, 0.02), (s * 0.1, 0.92, 0.18), (s * 0.1, 0.7, 0.28)], 0.06, 0.04, 5)
            for q in (-0.07, 0, 0.07):
                w.cone(B, (s * 0.1, 0.7, 0.28), (s * 0.1 + q, 0.5, 0.52), 0.035, 4)
            w.obox(A, (s * 0.05, 1.1, -0.15), (s * 0.08 * 2, 0.95, -0.85), 0.16, 0.02, 0.1, 0.02)
        w.obox(A, (0, 1.1, -0.15), (0, 0.98, -0.95), 0.16, 0.02, 0.1, 0.02)
        return
    # perched / sitting
    for s in (-1, 1):
        w.chain(B, [(s * 0.1, y0 + 0.7, 0.0), (s * 0.12, y0 + 0.45, 0.15), (s * 0.12, y0 + 0.06, 0.15)], 0.07, 0.04, 5)
        for q in (-0.07, 0, 0.07):
            w.cone(B, (s * 0.12, y0 + 0.05, 0.15), (s * 0.12 + q, y0, 0.4), 0.035, 4)
        w.cone(B, (s * 0.12, y0 + 0.05, 0.15), (s * 0.12, y0, -0.05), 0.03, 4)
        sh = (s * 0.2, y0 + 1.35, 0.0)
        w.chain(A, [sh, (s * 0.34, y0 + 1.1, -0.15)], 0.09, 0.07, 5)
        for k in range(4):  # folded wing feathers
            w.obox(A, (s * (0.28 + 0.03 * k), y0 + 1.25 - 0.05 * k, -0.1 - 0.04 * k),
                   (s * (0.3 + 0.04 * k), y0 + 0.18 - 0.03 * k, -0.55 - 0.08 * k), 0.2, 0.04, 0.1, 0.03)
        if sing:
            w.chain(B, [(s * 0.2, y0 + 1.35, 0.05), (s * 0.45, y0 + 1.45, 0.3), (s * 0.7, y0 + 1.85, 0.3)], 0.05, 0.035, 5)
            w.ell(B, (s * 0.7, y0 + 1.95, 0.3), (0.05, 0.08, 0.04), rings=2, seg=5)
    w.ell(A, (0, y0 + 0.75, -0.05), (0.24, 0.32, 0.22), rot=(0.2, 0, 0))
    w.ell(B, (0, y0 + 1.2, 0.05), (0.2, 0.28, 0.15), rot=(0.2, 0, 0))
    w.limb(B, (0, y0 + 1.4, 0.05), (0, y0 + 1.5, 0.1), 0.06, 0.05, 5)
    tilt = -0.35 if sing else 0.0
    w.ell(B, (0, y0 + 1.62, 0.13), (0.12, 0.14, 0.12), rot=(tilt, 0, 0), rings=3, seg=7)
    w.ell(A, (0, y0 + 1.66, 0.05), (0.15, 0.16, 0.14), rot=(tilt, 0, 0), rings=3, seg=7)
    n = 4 if sing else 2
    for s in (-1, 1):
        w.chain(A, [(s * 0.1, y0 + 1.75, 0.0), (s * 0.17, y0 + 1.4, -0.2), (s * 0.15, y0 + 1.0 - 0.12 * n, -0.3)], 0.07, 0.04, 5)
    for k in (-1, 0, 1):
        w.obox(A, (k * 0.05, y0 + 0.55, -0.15), (k * 0.14, y0 + 0.08, -0.7), 0.14, 0.02, 0.09, 0.02)


@asset("harpy", NEUTRAL, "Minor flyer: winged woman-bird, wings spread, talons trailing",
       (0.45, 0.33, 0.24), (0.86, 0.70, 0.58), 0.9, floating=True)
def harpy(m, A, B):
    harpy_fig(W(m), A, B, "fly")
    _ground(m)


def _stump(w, A, y0=0.0, h=0.9):
    w.limb(A, (0, y0, 0), (0, y0 + h, 0), 0.65, 0.45, 7)
    w.cone(A, (-0.2, y0 + h, -0.15), (-0.28, y0 + h + 0.25, -0.2), 0.14, 4)


@asset("harpy_perched", NEUTRAL, "Minor harpy sitting on a rock, wings folded",
       (0.45, 0.33, 0.24), (0.86, 0.70, 0.58), 0.7)
def harpy_perched(m, A, B):
    w = W(m)
    _stump(w, A)
    harpy_fig(w, A, B, "perch", y0=0.9)
    _ground(m)


@asset("harpy_flock_roost", NEUTRAL, "Rocky roost with three perched harpies; spawns the flock",
       (0.50, 0.45, 0.38), (0.86, 0.70, 0.58), 2.8)
def harpy_flock_roost(m, A, B):
    w = W(m)
    w.limb(A, (0, 0, 0), (0, 1.8, 0), 2.7, 1.6, 8)
    w.limb(A, (-1.0, 0, -0.6), (-1.0, 3.3, -0.6), 1.0, 0.6, 6)
    w.limb(A, (1.9, 0, 0.7), (1.9, 1.0, 0.7), 1.0, 0.7, 6)
    w.cone(A, (0.0, 1.8, 0.9), (0.2, 2.9, 0.9), 0.35, 5)
    for i in range(5):  # guano splashes
        a = i * 1.3
        w.limb(B, (0.9 * math.cos(a), 1.8, 0.9 * math.sin(a) + 0.2), (0.9 * math.cos(a), 1.84, 0.9 * math.sin(a) + 0.2), 0.22, 0.2, 5)
    harpy_fig(W(m, (0.5, 0, 0.3), 0.5, 0.9), A, B, "perch", y0=1.8 / 0.9)
    harpy_fig(W(m, (-1.0, 3.3, -0.6), 3.6, 0.85), A, B, "perch", y0=0.0)
    harpy_fig(W(m, (1.9, 1.0, 0.7), -0.8, 0.85), A, B, "perch", y0=0.0)
    _ground(m)


# ---- Stymphalian bird ---------------------------------------------------------------

@asset("stymphalian_bird", NEUTRAL, "Minor bird with razor bronze feathers, wings raised",
       (0.40, 0.30, 0.17), (0.88, 0.66, 0.28), 0.7)
def stymphalian_bird(m, A, B):
    w = W(m)
    w.ell(A, (0, 0.62, 0), (0.26, 0.22, 0.5), rot=(0.12, 0, 0))
    w.chain(A, [(0, 0.7, 0.35), (0, 0.95, 0.5), (0, 1.1, 0.55)], 0.1, 0.07, 6)
    w.ell(A, (0, 1.14, 0.6), (0.1, 0.1, 0.14), rings=3, seg=7)
    w.limb(B, (0, 1.12, 0.7), (0, 1.07, 1.2), 0.05, 0.0, 5)  # long beak
    for s in (-1, 1):
        w.ell(B, (s * 0.07, 1.18, 0.65), 0.03, rings=2, seg=5)
        w.chain(B, [(s * 0.12, 0.45, 0.05), (s * 0.14, 0.3, 0.12), (s * 0.14, 0.03, 0.1)], 0.05, 0.03, 5)
        for q in (-0.06, 0, 0.06):
            w.cone(B, (s * 0.14, 0.04, 0.1), (s * 0.14 + q, 0.0, 0.36), 0.03, 4)
        sh = (s * 0.22, 0.8, 0.05)
        w.limb(A, sh, (s * 0.5, 1.05, -0.05), 0.08, 0.05, 5)
        for k in range(7):  # razor blades fan
            ang = -0.4 + 0.38 * k
            L = 0.95 - 0.05 * k
            tip = (sh[0] + s * L * 0.85 * math.cos(ang), sh[1] + 0.45 * L - 0.05 * k, sh[2] - L * math.sin(ang))
            w.obox(B, sh, tip, 0.14, 0.02, 0.01, 0.01)
    for k in range(5):
        ang = (k - 2) * 0.28
        w.obox(B, (0, 0.65, -0.35), (math.sin(ang) * 0.8, 0.42, -0.35 - 0.7 * math.cos(ang)), 0.12, 0.02, 0.01, 0.01)
    for k in range(3):
        w.cone(B, (0, 1.2, 0.5), (0, 1.35 + 0.05 * k, 0.4 - 0.1 * k), 0.025, 4)
    _ground(m)


# ---- Satyr raider ----------------------------------------------------------------------

@asset("satyr_raider", NEUTRAL, "Goat-legged raider with a knotted club",
       (0.38, 0.26, 0.17), (0.80, 0.58, 0.40), 0.6)
def satyr_raider(m, A, B):
    w = W(m, sc=0.95)
    for s in (-1, 1):
        w.chain(A, [(s * 0.14, 1.0, 0.0), (s * 0.15, 0.68, 0.2), (s * 0.13, 0.4, -0.08), (s * 0.12, 0.08, 0.1)], 0.11, 0.05, 6, ball=True)
        w.limb(A, (s * 0.12, 0.14, 0.07), (s * 0.12, 0.0, 0.16), 0.05, 0.07, 5)  # hoof
        w.chain(B, [(s * 0.3, 1.58, 0.12), (s * 0.4, 1.38, 0.22), (s * 0.35, 1.3, 0.5)] if s < 0 else
                [(0.3, 1.58, 0.12), (0.5, 1.7, 0.25), (0.55, 1.78, 0.3)], 0.07, 0.05, 5, ball=True)
        w.ell(B, (s * 0.3, 1.58, 0.12), 0.1, rings=2, seg=6)
        w.cone(A, (s * 0.1, 1.78, 0.05), (s * 0.35, 1.78, -0.1), 0.06, 4)  # ears
        w.chain(B, [(s * 0.09, 1.92, 0.2), (s * 0.18, 2.05, 0.18), (s * 0.27, 2.12, 0.22), (s * 0.3, 2.22, 0.3)], 0.05, 0.01, 4)  # horns
    w.ell(A, (0, 1.02, 0.02), (0.24, 0.16, 0.17), rings=3, seg=7)
    w.ell(B, (0, 1.26, 0.06), (0.2, 0.25, 0.15), rot=(0.2, 0, 0))
    w.ell(B, (0, 1.5, 0.12), (0.28, 0.22, 0.17), rot=(0.2, 0, 0))
    w.limb(B, (0, 1.65, 0.12), (0, 1.74, 0.2), 0.07, 0.06, 5)
    w.ell(B, (0, 1.85, 0.24), (0.13, 0.15, 0.14), rings=3, seg=7)
    w.ell(A, (0, 1.95, 0.2), (0.15, 0.1, 0.14), rings=2, seg=7)  # shaggy hair
    w.cone(A, (0, 1.76, 0.36), (0, 1.55, 0.36), 0.06, 4)  # beard
    # club raised over the shoulder
    w.limb(B, (0.56, 1.5, 0.25), (0.78, 2.35, -0.05), 0.045, 0.13, 6)
    w.ell(B, (0.78, 2.4, -0.05), 0.15, rings=2, seg=6)
    for k in range(3):
        w.cone(B, (0.7 + 0.03 * k, 2.0 + 0.1 * k, 0.1), (0.9 + 0.03 * k, 2.05 + 0.1 * k, 0.15), 0.04, 4)
    # pan pipe on the belt
    for k in range(3):
        w.limb(B, (-0.12 + 0.06 * k, 1.05, 0.2), (-0.12 + 0.06 * k, 1.05 + 0.2 - 0.05 * k, 0.2), 0.025, 0.025, 5)
    w.cone(A, (0, 1.02, -0.17), (0, 0.9, -0.4), 0.05, 4)  # tail
    _ground(m)


# ---- Kraken tentacle cluster ---------------------------------------------------------------

@asset("kraken_tentacle_cluster", NEUTRAL, "Sea hazard/decor: five curling kraken tentacles from a rocky shoal",
       (0.28, 0.20, 0.38), (0.88, 0.62, 0.66), 3.0)
def kraken_tentacle_cluster(m, A, B):
    w = W(m)
    w.limb(A, (0, 0, 0), (0, 0.6, 0), 1.9, 1.1, 8)
    for i in range(5):
        th = i * 2 * math.pi / 5 + 0.3
        rad, up = (math.cos(th), math.sin(th)), (0, 1, 0)
        H = [4.6, 3.6, 5.4, 3.0, 4.2][i]
        curl = [1.1, -0.2, 0.9, 1.6, 0.4][i]
        pos = (0.9 * rad[0], 0.5, 0.9 * rad[1])
        b = 0.15  # heading from vertical, toward outside
        pts = [pos]
        n = 8
        L = H / n * 1.4
        for k in range(n):
            b += 0.06 + curl * (k / n) ** 1.6 * 0.5
            dx, dy = math.sin(b), math.cos(b)
            tang = 0.12 * _jit(i, k)
            pos = (pos[0] + L * (dx * rad[0] - tang * rad[1]), pos[1] + L * dy, pos[2] + L * (dx * rad[1] + tang * rad[0]))
            pts.append(pos)
        pts = [(p[0], max(p[1], 0.1), p[2]) for p in pts]
        w.chain(A, pts, 0.55, 0.06, 6, ball=True)
        for k in range(1, n - 1):
            a, c = pts[k], pts[k + 1]
            d = _norm(_sub(c, a))
            inner = _norm(_cross(_cross(d, (-rad[0], 0, -rad[1])), d))
            r_here = 0.55 - 0.49 * k / n
            w.ell(B, _add3(a, _mul(inner, r_here * 0.85)), (r_here * 0.35 + 0.02), rings=2, seg=5)
    _ground(m)


# ---- Siren rock ------------------------------------------------------------------------------

@asset("siren_rock", NEUTRAL, "Sea rock with a singing siren perched on top; lures ships",
       (0.50, 0.50, 0.50), (0.88, 0.80, 0.72), 2.6)
def siren_rock(m, A, B):
    w = W(m)
    w.limb(A, (0, 0, 0), (0, 1.4, 0), 2.5, 1.7, 8)
    w.limb(A, (0.1, 1.4, 0), (0.1, 2.5, 0), 1.6, 0.9, 7)
    w.cone(A, (-1.2, 0.8, 0.5), (-1.5, 2.3, 0.5), 0.5, 5)
    w.cone(A, (1.3, 0.5, -0.7), (1.6, 1.9, -0.7), 0.45, 5)
    for i in range(9):  # foam ring
        a = i * 2 * math.pi / 9
        w.limb(B, (2.9 * math.cos(a), 0, 2.9 * math.sin(a)), (2.9 * math.cos(a), 0.12, 2.9 * math.sin(a)), 0.5, 0.45, 6)
    harpy_fig(W(m, (0.1, 2.5, 0), 0.0, 1.7), A, B, "perch", y0=0.0, sing=True)
    _ground(m)


# ---- Petrified warrior ---------------------------------------------------------------------------

@asset("gorgon_statue_victim", NEUTRAL, "Grey petrified warrior frozen in terror, shield up, amber light glowing in the cracks",
       (0.62, 0.62, 0.64), (1.0, 0.55, 0.15), 0.95)
def gorgon_statue_victim(m, A, B):
    m.box(A, (0, 0, 0), (1.5, 0.14, 2.0))
    w = W(m, (0, 0.14, 0.0))
    # recoiling stance: weight on back leg, front foot lifted
    w.chain(A, [(-0.14, 0.95, -0.1), (-0.17, 0.55, -0.3), (-0.17, 0.1, -0.5)], 0.15, 0.09, 6, ball=True)
    w.ell(A, (-0.17, 0.05, -0.42), (0.1, 0.06, 0.22), rings=2, seg=6)
    w.chain(A, [(0.14, 0.95, -0.1), (0.16, 0.7, 0.2), (0.16, 0.38, 0.12)], 0.15, 0.09, 6, ball=True)
    w.ell(A, (0.16, 0.3, 0.2), (0.1, 0.06, 0.2), rot=(0.5, 0, 0), rings=2, seg=6)
    w.limb(A, (0, 0.7, -0.1), (0, 1.1, -0.1), 0.34, 0.24, 8)  # skirt
    w.ell(A, (0, 1.1, -0.1), (0.25, 0.14, 0.18), rings=3, seg=8)
    w.ell(A, (0, 1.42, -0.18), (0.3, 0.36, 0.2), rot=(-0.3, 0, 0))  # chest leaning back
    w.limb(A, (0, 1.7, -0.25), (0, 1.8, -0.3), 0.1, 0.09, 6)
    # head thrown back, mouth open in a scream
    w.ell(A, (0, 1.95, -0.3), (0.17, 0.2, 0.18), rot=(-0.5, 0, 0), rings=3, seg=8)
    w.ell(A, (0, 2.02, -0.32), (0.19, 0.12, 0.2), rot=(-0.5, 0, 0), rings=2, seg=8)  # helmet
    w.obox(A, (0, 2.12, -0.5), (0, 2.2, 0.0), 0.06, 0.2, 0.05, 0.1)  # crest
    for sx in (-1, 1):
        w.ell(B, (sx * 0.075, 1.98, -0.16), (0.05, 0.04, 0.04), rings=2, seg=5)  # glowing eyes
    w.ell(B, (0, 1.82, -0.17), (0.045, 0.06, 0.03), rings=2, seg=5)  # open mouth
    w.obox(A, (0, 1.7, -0.35), (0, 1.0, -0.95), 0.55, 0.05, 0.4, 0.05)  # cloak flung back
    # shield arm flung out to the side, shield held high
    w.chain(A, [(0.32, 1.6, -0.15), (0.6, 1.75, 0.05), (0.6, 2.0, 0.25)], 0.1, 0.08, 6, ball=True)
    w.limb(A, (0.62, 1.95, 0.3), (0.62, 1.95, 0.38), 0.4, 0.4, 10)
    w.ell(A, (0.62, 1.95, 0.42), (0.12, 0.12, 0.06), rings=2, seg=6)
    # other hand clawing at the face
    w.chain(A, [(-0.32, 1.6, -0.15), (-0.5, 1.85, 0.0), (-0.3, 2.0, 0.08)], 0.1, 0.07, 6, ball=True)
    w.ell(A, (-0.27, 2.02, 0.1), (0.07, 0.06, 0.05), rings=2, seg=5)
    # dropped spear pinned under the back foot
    w.limb(A, (-0.5, 0.1, -0.9), (-0.45, 0.2, 0.6), 0.04, 0.04, 5)
    w.cone(A, (-0.45, 0.2, 0.6), (-0.44, 0.22, 0.85), 0.08, 5)
    # warm cracks glowing through the stone
    w.obox(B, (-0.05, 1.62, 0.0), (0.12, 1.2, 0.02), 0.03, 0.03)
    w.obox(B, (0.12, 1.2, 0.02), (0.04, 1.05, 0.02), 0.03, 0.03)
    w.obox(B, (0.17, 0.7, 0.25), (0.15, 0.45, 0.2), 0.03, 0.03)
    _ground(m)


# ---- Medusa --------------------------------------------------------------------------------------

@asset("medusa_gorgon", NEUTRAL, "Heroic Gorgon: snake-haired woman on a coiled serpent tail, golden wings",
       (0.36, 0.62, 0.34), (0.95, 0.78, 0.22), 1.9)
def medusa_gorgon(m, A, B):
    w = W(m)
    # coiled tail, tip outside to base under the torso
    N = 26
    pts = []
    for i in range(N + 1):
        t = i / N
        ang = 0.4 + t * 2 * math.pi * 2.0
        R = 1.7 * (1 - t) ** 0.9 + 0.2
        r = 0.1 + 0.34 * t
        pts.append(((R * math.cos(ang), r + 0.28 * t * t, R * math.sin(ang)), r))
    for i in range(N):
        (a, ra), (b, rb) = pts[i], pts[i + 1]
        w.limb(A, a, b, ra, rb, 6, caps=(i == 0))
        w.ell(A, b, rb * 1.02, rings=2, seg=6)
        if i % 3 == 1:
            w.limb(B, _lerp(a, b, 0.2), _lerp(a, b, 0.7), ra * 1.3, rb * 1.3, 6)
    # tail rises into the waist
    w.chain(A, [(0.2 * math.cos(0.4 + 4 * math.pi), 0.55, 0.2 * math.sin(0.4 + 4 * math.pi)), (0, 0.85, -0.1), (0, 1.15, 0.08), (0, 1.4, 0)], 0.42, 0.3, 7, ball=True)
    # torso
    w.ell(A, (0, 1.55, 0), (0.34, 0.24, 0.25), rings=3, seg=8)
    w.ell(A, (0, 1.85, 0.02), (0.28, 0.25, 0.2))
    w.ell(A, (0, 2.15, 0.03), (0.4, 0.28, 0.24), rot=(0.1, 0, 0))
    w.ell(B, (0, 2.12, 0.14), (0.41, 0.15, 0.2), rot=(0.1, 0, 0), rings=3, seg=8)  # gold breastband
    w.ell(B, (0, 1.62, 0.1), (0.36, 0.07, 0.27), rings=2, seg=8)  # gold belt
    w.limb(A, (0, 2.35, 0.02), (0, 2.5, 0.07), 0.1, 0.08, 6)
    w.ell(A, (0, 2.7, 0.1), (0.26, 0.3, 0.25), rings=4, seg=8)
    for s in (-1, 1):
        w.ell(B, (s * 0.11, 2.74, 0.33), (0.075, 0.05, 0.04), rings=2, seg=5)  # glowing eyes
        w.cone(B, (s * 0.08, 2.55, 0.3), (s * 0.08, 2.35, 0.32), 0.04, 4)  # fangs
        # arms: one out and open, one holding a golden crook
        w.chain(A, [(s * 0.45, 2.25, 0.0), (s * 0.7, 2.0, 0.25), (s * 0.7, 1.95 if s < 0 else 2.3, 0.7)], 0.1, 0.07, 6, ball=True)
        w.limb(B, (s * 0.7, 2.0 if s < 0 else 2.12, 0.42), (s * 0.7, 1.98 if s < 0 else 2.26, 0.55), 0.1, 0.09, 6)  # bracer
        hand = (s * 0.7, 1.95 if s < 0 else 2.3, 0.7)
        for q in (-0.05, 0, 0.05):
            w.cone(B, hand, (hand[0] + q, hand[1] + (-0.03 if s < 0 else 0.0), hand[2] + 0.22), 0.025, 4)  # claws
        # golden wings, fanned up behind
        for k in range(5):
            tip = (s * (0.5 + 0.28 * k), 3.3 + 0.1 * math.sin(k * 0.9) - 0.2 * k, -0.5 - 0.05 * k)
            w.obox(B, (s * 0.2, 2.3, -0.2), tip, 0.5, 0.05, 0.22, 0.04, up=(0, 0, 1))
    # snake hair
    for i in range(10):
        ph = i * 2 * math.pi / 10
        u = (math.cos(ph), math.sin(ph))
        base = (0.16 * u[0], 2.9, 0.06 + 0.15 * u[1])
        pts = []
        for k in range(5):
            d = 0.05 + 0.17 * k
            h = 0.08 + 0.15 * k - (0.17 * (k - 2) if k > 2 and i % 2 else 0) + 0.05 * _jit(i, k)
            side = 0.1 * math.sin(k * 1.7 + i)
            pts.append((base[0] + u[0] * d - u[1] * side, base[1] + h, base[2] + u[1] * d + u[0] * side))
        mat = A if i % 2 else B
        w.chain(mat, pts, 0.07, 0.035, 5, caps_ends=True)
        d = _norm(_sub(pts[4], pts[3]))
        hc = _add3(pts[4], _mul(d, 0.06))
        w.ell(mat, hc, (0.05, 0.04, 0.07), rot=(-math.asin(max(-1, min(1, d[1]))), math.atan2(d[0], d[2]), 0), rings=2, seg=6)
    _ground(m)


# ---- Brood hatchling --------------------------------------------------------------------------------

@asset("gorgon_brood_hatchling", NEUTRAL, "Minor Gorgon spawn: tiny snake-haired lizard with glowing eyes",
       (0.30, 0.50, 0.28), (0.95, 0.80, 0.25), 0.5)
def gorgon_brood_hatchling(m, A, B):
    w = W(m)
    w.ell(A, (0, 0.25, 0), (0.18, 0.13, 0.32), rings=3, seg=8)
    for s in (-1, 1):
        for z in (-0.15, 0.17):
            w.chain(A, [(s * 0.14, 0.25, z), (s * 0.3, 0.2, z + 0.03), (s * 0.34, 0.02, z + 0.08)], 0.05, 0.035, 5)
        w.ell(B, (s * 0.1, 0.4, 0.47), (0.08, 0.09, 0.06), rings=2, seg=6)  # big eyes
        w.cone(B, (s * 0.07, 0.3, 0.53), (s * 0.07, 0.24, 0.55), 0.015, 3)
    w.ell(A, (0, 0.33, 0.4), (0.17, 0.14, 0.19), rings=3, seg=7)
    w.obox(A, (0, 0.27, 0.45), (0, 0.25, 0.65), 0.12, 0.08, 0.08, 0.05)  # snout
    w.chain(A, [(0, 0.24, -0.25), (0.08, 0.2, -0.5), (0.22, 0.14, -0.7), (0.32, 0.08, -0.88)], 0.1, 0.02, 5)
    for k in range(4):
        w.cone(B, (0, 0.34 - 0.02 * k, 0.15 - 0.12 * k), (0, 0.47 - 0.02 * k, 0.12 - 0.12 * k), 0.03, 4)  # spine
    for i in range(5):  # tiny snake hair
        ph = i * 2 * math.pi / 5 + 0.3
        base = (0.07 * math.cos(ph), 0.42, 0.34 + 0.05 * math.sin(ph))
        pts = [base, (base[0] * 1.9, base[1] + 0.12, base[2] + 0.02 * math.sin(ph) - 0.04),
               (base[0] * 2.6, base[1] + 0.2 + 0.04 * _jit(i), base[2] - 0.08), (base[0] * 2.4, base[1] + 0.28, base[2] - 0.12)]
        w.chain(B if i % 2 == 0 else A, pts, 0.025, 0.012, 4)
    _ground(m)
