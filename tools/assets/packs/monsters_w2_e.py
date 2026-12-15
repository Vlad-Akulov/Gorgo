"""Monsters W2 E: Python of Delphi, Argus Panoptes, Geryon. Neutral faction.

All builders face +Z. Pieces are convex so the mesh winding fix in Mesh._add works.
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
    """Local-frame drawing helper: scale, pitch/yaw, translate."""

    def __init__(self, m, pos=(0, 0, 0), yaw=0.0, sc=1.0, pitch=0.0):
        self.m, self.pos, self.yaw, self.sc, self.pitch = m, pos, yaw, sc, pitch
        self.off = (0.0, 0.0, 0.0)

    def p(self, v):
        x, y, z = _rot(((v[0] + self.off[0]) * self.sc, (v[1] + self.off[1]) * self.sc, (v[2] + self.off[2]) * self.sc), self.pitch, self.yaw, 0)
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

    def tube(self, mat, pts, rads, seg=6, joints=True):
        n = len(pts) - 1
        for i in range(n):
            self.limb(mat, pts[i], pts[i + 1], rads[i], rads[i + 1], seg, caps=(i == 0 or i == n - 1))
            if joints and 0 < i:
                self.ell(mat, pts[i], rads[i] * 1.04, rings=2, seg=seg)

    def cone(self, mat, base, tip, r, seg=5):
        self.limb(mat, base, tip, r, 0.0, seg)


def _ground(m):
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def _eyes(w, mat, c, r, n, size, dmin=(0, 0, 0), cos_lim=-2.0, facing=(0, 0, 1), phase=0.0):
    """Scatter n small eyes over an ellipsoid (centre c, radii r) on a golden spiral,
    keeping those whose direction has dot(facing) > cos_lim."""
    ga = math.pi * (3 - math.sqrt(5))
    tot = n * 6 if cos_lim > -1.5 else n
    cnt = 0
    for i in range(tot):
        y = 1 - 2 * (i + 0.5) / tot
        rr = math.sqrt(max(0, 1 - y * y))
        th = ga * i + phase
        d = (rr * math.cos(th), y, rr * math.sin(th))
        if _dot(d, facing) <= cos_lim:
            continue
        p = (c[0] + d[0] * r[0], c[1] + d[1] * r[1], c[2] + d[2] * r[2])
        w.ell(mat, p, size, rings=2, seg=4)
        cnt += 1
        if cnt >= n:
            break


# ---- Python of Delphi -----------------------------------------------------------

@asset("python_delphic", NEUTRAL, "Heroic serpent: giant Delphic python coiled around a rocky shrine, rearing head 5 m up",
       (0.30, 0.42, 0.17), (0.98, 0.78, 0.14), 3.7)
def python_delphic(m, A, B):
    w = W(m)
    # rocky shrine mound with a golden tripod bowl on top
    w.limb(A, (0, 0, 0), (0, 1.5, 0), 1.9, 1.5, 9)
    w.limb(A, (0.1, 1.5, 0), (0.1, 2.5, 0), 1.3, 0.8, 8)
    for i in range(5):
        a = i * 1.3 + 0.4
        w.ell(A, (1.5 * math.cos(a), 0.55, 1.5 * math.sin(a)), (0.7, 0.55, 0.6), rot=(0.2, a, 0.1), rings=3, seg=6)
    w.limb(B, (0.1, 2.5, 0), (0.1, 2.75, 0), 0.8, 0.95, 8)  # glowing bowl rim
    for k in range(3):
        a = k * 2.094 + 0.5
        w.limb(B, (0.1 + 0.7 * math.cos(a), 2.5, 0.7 * math.sin(a)), (0.1 + 0.35 * math.cos(a), 3.4, 0.35 * math.sin(a)), 0.07, 0.05, 4)
    w.ell(B, (0.1, 3.5, 0), (0.28, 0.18, 0.28), rings=2, seg=6)

    # body path: helix of ~2.6 turns around the mound, then an S-curve neck
    N, TURNS = 34, 2.6
    pts, rad = [], []
    for i in range(N + 1):
        t = i / N
        a = (t - 1) * TURNS * 2 * math.pi  # ends at angle 0 -> +Z (front)
        r_tube = 0.18 + 0.52 * min(1.0, t * 1.3)
        R = 3.0 - 1.1 * t
        y = r_tube + 0.0 + 2.1 * t ** 1.1 + 0.15 * math.sin(i)
        pts.append((R * math.sin(a), y, R * math.cos(a)))
        rad.append(r_tube)
    top = pts[-1]
    neck = [(0.0, top[1] + 0.2, top[2] - 0.1), (0.1, top[1] + 1.0, top[2] - 0.8), (-0.1, top[1] + 1.9, top[2] - 0.7),
            (0.0, top[1] + 2.5, top[2] - 0.2), (0.0, top[1] + 2.65, top[2] + 0.5)]
    nrad = [0.66, 0.6, 0.5, 0.42, 0.38]
    pts += neck
    rad += nrad
    w.tube(A, pts, rad, seg=6)
    # big golden scale rings
    for i in range(3, len(pts) - 1, 2):
        p, q = pts[i], pts[i + 1]
        d = _sub(q, p)
        mid = _lerp(p, q, 0.5)
        h = 0.14
        e = _norm(d)
        a0 = (mid[0] - e[0] * h, mid[1] - e[1] * h, mid[2] - e[2] * h)
        a1 = (mid[0] + e[0] * h, mid[1] + e[1] * h, mid[2] + e[2] * h)
        rr = (rad[i] + rad[i + 1]) / 2 * 1.14
        w.limb(B, a0, a1, rr, rr, 6, caps=False)
    # head
    hc = pts[-1]
    hw = W(m, hc, sc=1.35)
    hy = 0.0
    hw.ell(A, (0, 0.05, 0.35), (0.5, 0.36, 0.62), rot=(0.3, 0, 0), rings=3, seg=8)
    hw.obox(A, (0, -0.05, 0.7), (0, -0.3, 1.45), 0.5, 0.34, 0.3, 0.2)
    hw.obox(A, (0, -0.22, 0.6), (0, -0.6, 1.3), 0.4, 0.12, 0.22, 0.08)
    for s in (-1, 1):
        hw.ell(B, (s * 0.36, 0.22, 0.55), (0.12, 0.1, 0.16), rings=2, seg=6)  # eyes
        hw.cone(B, (s * 0.4, 0.3, 0.1), (s * 0.75, 0.6, -0.7), 0.1, 4)  # horns
        hw.cone(B, (s * 0.12, -0.32, 1.15), (s * 0.12, -0.8, 1.25), 0.05, 4)  # fangs
    # forked tongue
    tb = (0, -0.42, 1.45)
    hw.limb(B, (0, -0.42, 1.2), tb, 0.03, 0.03, 4)
    for s in (-1, 1):
        hw.cone(B, tb, (s * 0.18, -0.5, 1.85), 0.03, 4)
    # dorsal ridge spikes along the neck
    for i in range(len(pts) - 6, len(pts) - 1):
        p = pts[i]
        w.cone(B, (p[0], p[1] + 0.3, p[2] - 0.25), (p[0], p[1] + 0.75, p[2] - 0.55), 0.09, 4)
    _ground(m)


# ---- Argus Panoptes ---------------------------------------------------------------

@asset("argus_panoptes", NEUTRAL, "Heroic giant: hundred-eyed watchman covered in small glowing eyes, carrying a spear",
       (0.45, 0.52, 0.78), (1.0, 0.82, 0.12), 1.3)
def argus_panoptes(m, A, B):
    w = W(m)
    # legs and feet
    for s in (-1, 1):
        w.limb(A, (s * 0.38, 1.0, 0), (s * 0.4, 0.15, 0.05), 0.3, 0.22, 7)
        w.limb(A, (s * 0.36, 1.85, 0), (s * 0.38, 1.0, 0.04), 0.33, 0.3, 7)
        w.obox(A, (s * 0.4, 0, 0.1), (s * 0.4, 0, 0.5), 0.34, 0.2)
        _eyes(w, B, (s * 0.37, 1.4, 0), (0.33, 0.45, 0.33), 4, 0.05, cos_lim=0.15)
        _eyes(w, B, (s * 0.38, 0.55, 0.03), (0.28, 0.4, 0.28), 2, 0.045, cos_lim=0.3)
    # tunic, pelvis, belt of eyes
    w.ell(A, (0, 1.95, 0), (0.7, 0.35, 0.45), rings=3, seg=10)
    w.limb(A, (0, 1.0, 0), (0, 2.0, 0), 0.8, 0.62, 10)  # kilt skirt
    _eyes(w, B, (0, 1.5, 0), (0.78, 0.5, 0.6), 7, 0.06, cos_lim=0.2)
    # torso and chest
    w.ell(A, (0, 2.5, 0), (0.7, 0.75, 0.46), rings=4, seg=10)
    w.ell(A, (0, 2.85, 0.02), (0.9, 0.5, 0.5), rings=3, seg=10)  # shoulders
    _eyes(w, B, (0, 2.5, 0), (0.72, 0.78, 0.5), 15, 0.075, cos_lim=0.3, phase=0.4)
    _eyes(w, B, (0, 2.5, 0), (0.72, 0.78, 0.5), 8, 0.07, cos_lim=0.4, facing=(0, 0, -1), phase=1.1)
    # neck, head
    w.limb(A, (0, 3.0, 0), (0, 3.2, 0.03), 0.22, 0.2, 6)
    w.ell(A, (0, 3.2, 0.05), (0.3, 0.34, 0.31), rings=4, seg=8)
    # eyes on face and crown
    _eyes(w, B, (0, 3.22, 0.05), (0.3, 0.34, 0.31), 13, 0.05, cos_lim=0.25, phase=0.2)
    _eyes(w, B, (0, 3.22, 0.05), (0.3, 0.34, 0.31), 5, 0.05, cos_lim=0.4, facing=(0, 0.8, -0.6), phase=2.0)
    # crown of golden rays
    for k in range(7):
        a = (k - 3) * 0.38
        w.cone(B, (0.27 * math.sin(a), 3.4, 0.05 - 0.05 + 0.15 * math.cos(a) - 0.05), (0.5 * math.sin(a), 3.62, 0.05 + 0.1 * math.cos(a) - 0.1), 0.06, 4)
    # arms: right holds spear, left reaches forward watchfully
    for s in (-1, 1):
        sh = (s * 0.9, 2.85, 0)
        el = (s * 1.05, 2.15, 0.25)
        hd = (s * 0.95, 1.5, 0.55) if s < 0 else (s * 1.0, 1.7, 0.5)
        w.limb(A, sh, el, 0.24, 0.2, 7)
        w.ell(A, sh, 0.27, rings=2, seg=7)
        w.limb(A, el, hd, 0.2, 0.15, 7)
        w.ell(A, hd, 0.17, rings=2, seg=6)
        _eyes(w, B, el, (0.26, 0.26, 0.26), 4, 0.05, cos_lim=0.0, facing=(s, 0.2, 0.8), phase=s)
        mid = _lerp(sh, el, 0.3)
        _eyes(w, B, mid, (0.27, 0.27, 0.27), 3, 0.045, cos_lim=0.2, facing=(s, 0.5, 0.2), phase=s * 2)
        fm = _lerp(el, hd, 0.5)
        _eyes(w, B, fm, (0.2, 0.2, 0.2), 3, 0.04, cos_lim=0.1, facing=(s, 0, 0.7), phase=s * 3)
    # spear in right hand, planted a bit forward, head well above
    hand = (1.0, 1.7, 0.5)
    w.limb(A, (1.05, 0.0, 0.6), (1.0, 3.8, 0.5), 0.07, 0.06, 5)
    w.obox(B, (1.0, 3.75, 0.5), (1.0, 4.55, 0.5), 0.26, 0.07, 0.01, 0.07, up=(0, 0, 1))
    w.obox(B, (1.0, 3.75, 0.5), (1.0, 4.55, 0.5), 0.07, 0.26, 0.07, 0.01, up=(0, 0, 1))
    w.limb(B, (1.0, 3.6, 0.5), (1.0, 3.8, 0.5), 0.1, 0.1, 6)
    _ground(m)


# ---- Geryon -----------------------------------------------------------------------

@asset("geryon", NEUTRAL, "Heroic giant: three-bodied warrior fused at the waist, three heads, six arms, shields and spears",
       (0.55, 0.20, 0.15), (0.96, 0.76, 0.20), 2.0)
def geryon(m, A, B):
    W(m).ell(A, (0, 1.9, 0), (1.3, 0.42, 1.3), rings=3, seg=12)  # fused pelvis
    for k in range(3):
        yaw = k * 2 * math.pi / 3
        w = W(m, (0, 0, 0), yaw)
        w.off = (0, 0, 0.4)
        # two legs per torso
        for s in (-1, 1):
            w.limb(A, (s * 0.38, 1.0, 0.6), (s * 0.4, 0.15, 0.72), 0.3, 0.2, 6)
            w.limb(A, (s * 0.35, 1.9, 0.5), (s * 0.38, 1.0, 0.62), 0.32, 0.3, 6)
            w.obox(B, (s * 0.4, 0, 0.72), (s * 0.4, 0, 1.12), 0.3, 0.18)  # gold greaves
        w.limb(B, (0, 1.85, 0.55), (0, 2.0, 0.55), 0.62, 0.62, 8, caps=False)  # belt
        # torso fused tilting outward
        w.ell(A, (0, 2.55, 0.6), (0.6, 0.7, 0.42), rot=(0.12, 0, 0), rings=4, seg=8)
        w.ell(A, (0, 3.0, 0.68), (0.78, 0.4, 0.44), rings=3, seg=8)
        w.limb(A, (0, 3.3, 0.7), (0, 3.55, 0.78), 0.2, 0.18, 6)
        # head, helmet with crest and glowing eyes
        w.ell(A, (0, 3.75, 0.84), (0.27, 0.3, 0.28), rings=3, seg=8)
        w.ell(B, (0, 3.9, 0.82), (0.31, 0.22, 0.32), rings=3, seg=8)
        w.obox(B, (0, 4.05, 0.55), (0, 4.4, 0.85), 0.08, 0.22, 0.08, 0.35, up=(0, 0, 1))
        for s in (-1, 1):
            w.ell(B, (s * 0.11, 3.76, 1.1), (0.07, 0.05, 0.04), rings=2, seg=5)
        # left arm with big round shield, right arm with spear
        sh_l, sh_r = (-0.78, 3.1, 0.65), (0.78, 3.1, 0.65)
        h_l, h_r = (-1.0, 2.55, 1.15), (1.0, 2.7, 1.2)
        w.ell(A, sh_l, 0.24, rings=2, seg=6)
        w.ell(A, sh_r, 0.24, rings=2, seg=6)
        w.limb(A, sh_l, (-1.0, 2.8, 0.95), 0.2, 0.17, 6)
        w.limb(A, (-1.0, 2.8, 0.95), h_l, 0.17, 0.14, 6)
        w.limb(A, sh_r, (1.0, 2.95, 1.0), 0.2, 0.17, 6)
        w.limb(A, (1.0, 2.95, 1.0), h_r, 0.17, 0.14, 6)
        # shield: gold disc built as a short frustum, boss in primary
        w.limb(B, (-1.15, 2.7, 1.0), (-1.15, 2.7, 1.12), 0.72, 0.68, 10)
        w.ell(A, (-1.15, 2.7, 1.14), (0.22, 0.22, 0.12), rings=2, seg=7)
        # spear angled up and forward
        base, tip = (1.05, 1.7, 1.0), (1.3, 4.3, 1.6)
        w.limb(A, base, tip, 0.06, 0.05, 5)
        d = _norm(_sub(tip, base))
        t2 = (tip[0] + d[0] * 0.7, tip[1] + d[1] * 0.7, tip[2] + d[2] * 0.7)
        w.limb(B, tip, t2, 0.1, 0.0, 5)
    _ground(m)
