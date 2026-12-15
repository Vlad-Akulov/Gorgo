"""Monsters W2 H: Calydonian boar, Cerynitian hind, Mare of Diomedes, Orthrus, harpy alpha.

Neutral faction, builders face +Z. A = primary body colour, B = accent
(tusks, antlers, bronze, eyes). Pieces are convex so Mesh._add winding works.
"""
import math

from mesh import _rot
from registry import asset

NEUTRAL = "neutral"


def _sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def _dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def _cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def _norm(a):
    l = math.sqrt(_dot(a, a)) or 1.0
    return (a[0] / l, a[1] / l, a[2] / l)
def _lerp(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
def _bez(a, c, b, t): return _lerp(_lerp(a, c, t), _lerp(c, b, t), t)


def _frame(a, b, up=(0, 1, 0)):
    ez = _norm(_sub(b, a))
    if abs(_dot(ez, up)) > 0.97:
        up = (1, 0, 0) if abs(ez[0]) < 0.9 else (0, 0, 1)
    ex = _norm(_cross(up, ez))
    ey = _cross(ez, ex)
    return ex, ey, ez


class W:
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

    def chain(self, mat, pts, r0, r1, seg=6, ball=False):
        n = len(pts) - 1
        rad = lambda i: r0 + (r1 - r0) * i / n
        for i in range(n):
            self.limb(mat, pts[i], pts[i + 1], rad(i), rad(i + 1), seg, caps=(i == 0 or i == n - 1) or ball)
            if ball and i > 0:
                self.ell(mat, pts[i], rad(i) * 1.05, rings=2, seg=seg)

    def cone(self, mat, base, tip, r, seg=5):
        self.limb(mat, base, tip, r, 0.0, seg)

    def curve(self, mat, a, c, b, r0, r1, n=5, seg=5):
        self.chain(mat, [_bez(a, c, b, k / n) for k in range(n + 1)], r0, r1, seg)


def _ground(m):
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def _scale(m, k):
    for key, ts in m.tris.items():
        m.tris[key] = [tuple((v[0] * k, v[1] * k, v[2] * k) for v in t) for t in ts]
    _ground(m)


def _leg(w, mat, hoof, s, top, z, fore, h, r, kneeback=0.12, hoofr=None):
    """Four-segment leg: shoulder/hip, knee/hock, fetlock, hoof. h = ground clearance of joint top."""
    hip = (s, top, z)
    knee = (s, top - h * 0.45, z + (0.05 if fore else -0.02))
    hock = (s, h * 0.2, z + (0.0 if fore else -kneeback))
    foot = (s, 0.0, z + (0.04 if fore else -0.06))
    w.limb(mat, hip, knee, r, r * 0.72, 6)
    w.limb(mat, knee, hock, r * 0.72, r * 0.5, 6)
    hr = hoofr or r * 0.62
    w.limb(hoof, hock, foot, r * 0.5, hr, 6)


# ---- Calydonian boar --------------------------------------------------------------

@asset("calydonian_boar", NEUTRAL, "Hero beast: huge tusked boar with a scarred flank and a broken spear in it",
       (0.30, 0.22, 0.16), (0.90, 0.84, 0.66), 1.3)
def calydonian_boar(m, A, B):
    w = W(m)
    # body: massive front, hump at shoulders, tapering rear
    w.ell(A, (0, 1.0, 0.45), (0.62, 0.62, 0.7), rings=4, seg=10)       # shoulders
    w.ell(A, (0, 1.12, 0.35), (0.5, 0.5, 0.55), rot=(0.0, 0, 0), rings=3, seg=8)  # hump
    w.ell(A, (0, 0.92, -0.35), (0.55, 0.52, 0.7), rings=4, seg=10)      # belly/haunch
    w.ell(A, (0, 0.88, -0.85), (0.45, 0.44, 0.38), rings=3, seg=8)      # rump
    # bristle ridge along spine
    for i in range(9):
        z = 0.85 - i * 0.22
        y = 1.62 - 0.1 * i * 0.6 - (0.1 if i > 5 else 0)
        w.cone(A, (0, y - 0.18, z), (0, y + 0.22, z - 0.12), 0.07, 4)
    # legs: short, thick, hoofed
    for s in (-1, 1):
        _leg(w, A, B, s * 0.38, 0.75, 0.7, True, 0.75, 0.17)
        _leg(w, A, B, s * 0.34, 0.7, -0.7, False, 0.7, 0.18)
    # head: heavy wedge, low
    hd = W(m, (0, 0.85, 1.1), 0, 1.0, 0.18)
    hd.ell(A, (0, 0, 0), (0.42, 0.42, 0.5), rings=4, seg=9)
    hd.obox(A, (0, -0.05, 0.3), (0, -0.2, 0.95), 0.5, 0.42, 0.34, 0.3)   # snout
    hd.ell(B, (0, -0.2, 1.0), (0.2, 0.14, 0.1), rings=2, seg=6)          # nose disc
    hd.obox(A, (0, -0.3, 0.3), (0, -0.4, 0.85), 0.34, 0.1, 0.26, 0.08)   # lower jaw
    for s in (-1, 1):
        hd.curve(B, (s * 0.2, -0.3, 0.7), (s * 0.5, -0.3, 0.95), (s * 0.38, 0.12, 1.12), 0.07, 0.01, 5, 5)  # tusks
        hd.ell(B, (s * 0.26, 0.12, 0.38), (0.05, 0.04, 0.05), rings=2, seg=5)  # eyes
        hd.cone(A, (s * 0.3, 0.3, 0.0), (s * 0.5, 0.65, -0.2), 0.14, 4)    # ears
        hd.cone(B, (s * 0.15, -0.28, 0.6), (s * 0.18, -0.55, 0.62), 0.05, 4)  # lower fangs
    # tail
    w.curve(A, (0, 1.0, -1.15), (0, 1.35, -1.35), (0.1, 1.15, -1.5), 0.05, 0.02, 4, 5)
    # scar stripes on flank (accent)
    for i in range(3):
        w.obox(B, (0.57 - 0.0, 1.25 - i * 0.1, -0.1 + i * 0.18), (0.6, 0.85 - i * 0.05, -0.25 + i * 0.18), 0.04, 0.03, 0.03, 0.03, up=(0, 0, 1))
    # broken spear stuck in right flank, slanting up and back
    w.obox(B, (0.45, 0.95, 0.15), (0.95, 1.65, -0.45), 0.06, 0.06, up=(0, 0, 1))
    w.cone(B, (0.95, 1.65, -0.45), (1.05, 1.85, -0.62), 0.05, 4)
    w.obox(B, (0.45, 0.95, 0.15), (0.1, 0.8, 0.3), 0.05, 0.05)
    _ground(m)


# ---- Cerynitian hind -------------------------------------------------------------------

@asset("cerynitian_hind", NEUTRAL, "Sacred golden-antlered hind with bronze hooves; slender and swift",
       (0.80, 0.60, 0.28), (0.95, 0.78, 0.30), 0.6)
def cerynitian_hind(m, A, B):
    w = W(m)
    w.ell(A, (0, 1.2, 0.35), (0.3, 0.34, 0.45), rings=4, seg=9)     # chest
    w.ell(A, (0, 1.18, -0.2), (0.28, 0.3, 0.5), rings=4, seg=9)     # barrel
    w.ell(A, (0, 1.22, -0.65), (0.3, 0.34, 0.34), rings=3, seg=8)   # haunch
    for s in (-1, 1):
        _leg(w, A, B, s * 0.17, 1.05, 0.5, True, 1.05, 0.07, hoofr=0.055)
        _leg(w, A, B, s * 0.19, 1.1, -0.75, False, 1.1, 0.1, kneeback=0.2, hoofr=0.06)
    # long neck up and forward
    w.chain(A, [(0, 1.3, 0.6), (0, 1.62, 0.78), (0, 1.9, 0.9)], 0.17, 0.1, 7)
    hd = W(m, (0, 2.0, 1.0), 0, 1.0, 0.5)
    hd.ell(A, (0, 0, 0), (0.12, 0.13, 0.17), rings=3, seg=8)
    hd.obox(A, (0, -0.03, 0.12), (0, -0.07, 0.4), 0.14, 0.12, 0.09, 0.08)
    hd.ell(B, (0, -0.07, 0.42), (0.05, 0.04, 0.04), rings=2, seg=5)
    for s in (-1, 1):
        hd.ell(B, (s * 0.1, 0.04, 0.1), (0.03, 0.03, 0.03), rings=2, seg=5)
        hd.cone(A, (s * 0.1, 0.1, -0.08), (s * 0.3, 0.2, -0.2), 0.05, 4)
    # tall branching golden antlers
    for s in (-1, 1):
        base = (s * 0.07, 2.12, 0.98)
        tip = (s * 0.32, 2.78, 0.88)
        mid = (s * 0.2, 2.45, 0.9)
        w.chain(B, [base, mid, tip], 0.03, 0.018, 5)
        for t, (dx, dy, dz) in ((0.35, (0.25, 0.3, 0.1)), (0.65, (0.22, 0.3, -0.05))):
            p = _lerp(base, tip, t)
            w.cone(B, p, (p[0] + s * dx, p[1] + dy, p[2] + dz), 0.02, 4)
        w.cone(B, tip, (tip[0] + s * 0.08, tip[1] + 0.22, tip[2] - 0.05), 0.02, 4)
        w.cone(B, _lerp(base, tip, 0.5), (_lerp(base, tip, 0.5)[0] - s * 0.1, 2.75, 0.75), 0.018, 4)
    w.cone(A, (0, 1.35, -0.95), (0, 1.5, -1.12), 0.07, 5)  # short tail
    _scale(m, 0.7)


# ---- Mare of Diomedes -------------------------------------------------------------------

@asset("diomedes_mare", NEUTRAL, "Man-eating bronze-hoofed mare, iron chains trailing, fanged jaws",
       (0.22, 0.17, 0.16), (0.80, 0.52, 0.22), 1.0)
def diomedes_mare(m, A, B):
    w = W(m)
    w.ell(A, (0, 1.55, 0.55), (0.42, 0.5, 0.65), rings=4, seg=10)
    w.ell(A, (0, 1.5, -0.2), (0.4, 0.45, 0.7), rings=4, seg=10)
    w.ell(A, (0, 1.55, -0.85), (0.42, 0.48, 0.45), rings=3, seg=9)
    for s in (-1, 1):
        _leg(w, A, B, s * 0.25, 1.3, 0.6, True, 1.3, 0.12, hoofr=0.11)
        _leg(w, A, B, s * 0.27, 1.35, -0.85, False, 1.35, 0.15, kneeback=0.25, hoofr=0.11)
    # arched, thick neck rising high
    w.chain(A, [(0, 1.7, 0.8), (0, 2.05, 1.05), (0, 2.35, 1.25)], 0.3, 0.2, 8)
    # mane: ragged spikes
    for i in range(6):
        t = i / 5
        p = (0, 1.95 + 0.4 * t + 0.1, 0.85 + 0.4 * t - 0.2)
        w.cone(B, (0, p[1] - 0.05, p[2] - 0.12), (0, p[1] + 0.22, p[2] - 0.4), 0.06, 4)
    hd = W(m, (0, 2.5, 1.35), 0, 1.0, 0.75)
    hd.ell(A, (0, 0, 0), (0.2, 0.22, 0.26), rings=4, seg=9)
    hd.obox(A, (0, -0.03, 0.2), (0, -0.07, 0.65), 0.24, 0.2, 0.17, 0.15)
    hd.obox(A, (0, -0.15, 0.2), (0, -0.28, 0.6), 0.2, 0.06, 0.15, 0.05)      # open lower jaw
    for s in (-1, 1):
        hd.cone(B, (s * 0.06, -0.1, 0.55), (s * 0.06, -0.3, 0.57), 0.035, 4)  # fangs
        hd.cone(B, (s * 0.07, -0.2, 0.5), (s * 0.07, -0.03, 0.52), 0.03, 4)
        hd.ell(B, (s * 0.17, 0.06, 0.1), (0.04, 0.04, 0.05), rings=2, seg=5)  # eyes (glow)
        hd.cone(A, (s * 0.1, 0.18, -0.08), (s * 0.14, 0.45, -0.18), 0.06, 4)  # ears
    # iron bridle, chains hanging from the jaw and neck
    hd.obox(B, (0, 0.0, 0.3), (0, 0.0, 0.32), 0.3, 0.3, 0.3, 0.3)
    w.chain(B, [(0.0, 2.3, 1.45), (0.3, 2.0, 1.5), (0.38, 1.55, 1.35), (0.3, 1.1, 1.25)], 0.035, 0.035, 5, ball=True)
    w.chain(B, [(0.3, 2.05, 0.9), (0.45, 1.6, 0.85), (0.5, 1.2, 0.9), (0.55, 0.8, 1.0)], 0.03, 0.03, 5, ball=True)
    w.limb(B, (0, 1.95, 0.9), (0, 1.55, 0.95), 0.03, 0.03, 4)
    # bronze shackles on the forelegs
    for s in (-1, 1):
        w.limb(B, (s * 0.25, 0.25, 0.6), (s * 0.25, 0.4, 0.6), 0.1, 0.1, 6)
    w.curve(A, (0, 1.75, -1.25), (0, 1.9, -1.6), (0, 0.9, -1.75), 0.1, 0.03, 6, 5)  # tail
    _scale(m, 0.8)


# ---- Orthrus --------------------------------------------------------------------------

def _hound_head(w, A, B, pos, d, sc, open_):
    d = _norm(d)
    yaw = math.atan2(d[0], d[2])
    pitch = -math.asin(max(-1, min(1, d[1])))
    h = W(w.m, pos, yaw, sc, pitch)
    h.ell(A, (0, 0, 0), (0.3, 0.28, 0.34), rings=4, seg=8)
    h.obox(A, (0, 0.0, 0.25), (0, -0.02, 0.8), 0.3, 0.26, 0.2, 0.18)
    h.obox(A, (0, -0.17, 0.2), (0, -0.17 - 0.3 * open_, 0.7), 0.24, 0.08, 0.15, 0.06)
    h.ell(B, (0, 0.0, 0.82), (0.07, 0.05, 0.05), rings=2, seg=5)
    for s in (-1, 1):
        h.cone(A, (s * 0.17, 0.2, -0.03), (s * 0.34, 0.6, -0.15), 0.12, 4)
        h.cone(B, (s * 0.07, -0.08, 0.7), (s * 0.07, -0.3, 0.72), 0.04, 4)
        h.cone(B, (s * 0.06, -0.2 - 0.3 * open_ + 0.06, 0.6), (s * 0.06, -0.02, 0.62), 0.035, 4)
        h.ell(B, (s * 0.16, 0.1, 0.22), (0.045, 0.04, 0.05), rings=2, seg=5)


@asset("orthrus_two_headed_hound", NEUTRAL, "Two-headed hound with a snake tail, little brother of Cerberus",
       (0.45, 0.20, 0.14), (0.95, 0.72, 0.15), 1.0)
def orthrus_two_headed_hound(m, A, B):
    w = W(m)
    w.ell(A, (0, 0.95, 0.35), (0.38, 0.4, 0.5), rings=4, seg=9)
    w.ell(A, (0, 0.85, -0.2), (0.3, 0.32, 0.5), rings=4, seg=9)
    w.ell(A, (0, 0.85, -0.6), (0.3, 0.32, 0.3), rings=3, seg=8)
    for s in (-1, 1):
        _leg(w, A, B, s * 0.25, 0.8, 0.5, True, 0.8, 0.12)
        _leg(w, A, B, s * 0.25, 0.8, -0.65, False, 0.8, 0.13, kneeback=0.2)
        w.cone(B, (s * 0.25, 0.05, 0.65), (s * 0.25, 0.0, 0.8), 0.04, 4)
        w.cone(B, (s * 0.25, 0.05, -0.55), (s * 0.25, 0.0, -0.7), 0.04, 4)
    # two necks and heads, splayed
    for s in (-1, 1):
        w.chain(A, [(s * 0.12, 1.0, 0.65), (s * 0.28, 1.15, 0.9), (s * 0.4, 1.3, 1.05)], 0.2, 0.15, 7)
        _hound_head(w, A, B, (s * 0.46, 1.35, 1.15), (s * 0.35, -0.15, 1.0), 1.0, 0.7 if s > 0 else 0.3)
    # spine spikes
    for i in range(5):
        w.cone(B, (0, 1.2 - 0.04 * i, 0.5 - 0.25 * i), (0, 1.5 - 0.06 * i, 0.4 - 0.25 * i), 0.05, 4)
    # snake tail, arched up, with a snake head
    pts = [_bez((0, 0.95, -0.85), (0, 1.8, -1.4), (0, 1.5, -0.95), k / 7) for k in range(8)]
    w.chain(A, pts, 0.1, 0.05, 6)
    w.ell(B, (0, 1.5, -0.88), (0.07, 0.06, 0.1), rot=(-0.6, 0, 0), rings=3, seg=6)
    w.cone(B, (0, 1.5, -0.8), (0, 1.38, -0.7), 0.025, 4)
    _ground(m)


# ---- Harpy alpha ----------------------------------------------------------------------

@asset("harpy_alpha", NEUTRAL, "Harpy leader: large winged woman-bird with a crown of feathers",
       (0.30, 0.22, 0.34), (0.92, 0.74, 0.30), 1.6, floating=True)
def harpy_alpha(m, A, B):
    w = W(m, sc=1.3)
    SK = B
    w.ell(A, (0, 1.68, 0.02), (0.22, 0.32, 0.17), rot=(0.3, 0, 0))       # chest feathers
    w.ell(A, (0, 1.28, -0.05), (0.25, 0.32, 0.22), rot=(0.55, 0, 0))
    w.limb(A, (0, 1.9, 0.0), (0, 2.0, 0.07), 0.07, 0.06, 5)
    w.ell(B, (0, 2.12, 0.1), (0.12, 0.14, 0.12), rings=3, seg=7)          # face
    w.ell(A, (0, 2.16, 0.02), (0.16, 0.17, 0.15), rings=3, seg=7)         # hair
    for s in (-1, 1):
        w.ell(A, (s * 0.04, 2.14, 0.2), (0.025, 0.02, 0.02), rings=2, seg=4)
        w.chain(A, [(s * 0.08, 2.25, 0), (s * 0.15, 1.95, -0.2), (s * 0.13, 1.6, -0.4)], 0.08, 0.04, 5)
    # crown of feathers
    for i in range(7):
        a = -1.2 + i * 0.4
        tip = (math.sin(a) * 0.3, 2.62 + 0.12 * math.cos(a * 1.3), 0.0 - 0.05 * abs(a))
        w.obox(B, (math.sin(a) * 0.1, 2.3, 0.0), tip, 0.07, 0.015, 0.03, 0.01, up=(0, 0, 1))
    for s in (-1, 1):
        sh, wr = (s * 0.2, 1.82, 0.0), (s * 1.1, 2.35, -0.1)
        w.limb(A, sh, wr, 0.1, 0.06, 5)
        for k in range(7):
            ang = -0.25 + k * 0.26
            L = 1.35 - 0.05 * k
            tip = (wr[0] + s * L * math.cos(ang), wr[1] + 0.15 - 0.2 * k * 0.4, wr[2] - L * math.sin(ang) * 0.9)
            w.obox(B if k % 3 == 0 else A, wr, tip, 0.26, 0.03, 0.14, 0.02)
        for k in range(5):
            u = 0.15 + 0.17 * k
            b = _lerp(sh, wr, u)
            w.obox(A, b, (b[0] + s * 0.12, b[1] - 0.12, b[2] - 1.05 + 0.05 * k), 0.26, 0.03, 0.16, 0.02)
        w.chain(B, [(s * 0.11, 1.2, 0.02), (s * 0.11, 0.92, 0.18), (s * 0.11, 0.66, 0.3)], 0.075, 0.045, 5)
        for q in (-0.08, 0, 0.08):
            w.cone(B, (s * 0.11, 0.66, 0.3), (s * 0.11 + q, 0.42, 0.58), 0.04, 4)
        w.obox(A, (s * 0.05, 1.1, -0.15), (s * 0.16, 0.92, -0.95), 0.18, 0.02, 0.11, 0.02)
    w.obox(A, (0, 1.1, -0.15), (0, 0.95, -1.05), 0.18, 0.02, 0.11, 0.02)
    _scale(m, 0.8)
