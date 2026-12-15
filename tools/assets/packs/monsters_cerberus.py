"""Cerberus: the only monster not already covered by monsters_a/monsters_b."""
import math

from registry import *  # noqa: F401,F403
from registry import asset


def _ell(m, mat, pos, r, seg=8, rings=4):
    """Ellipsoid with per-axis radii r=(rx,ry,rz) centred on pos."""
    pts = []
    for i in range(rings + 1):
        p = math.pi * i / rings
        pts.append([(r[0] * math.sin(p) * math.cos(2 * math.pi * j / seg),
                     r[1] * math.cos(p),
                     r[2] * math.sin(p) * math.sin(2 * math.pi * j / seg)) for j in range(seg)])
    t = []
    for i in range(rings):
        for j in range(seg):
            k = (j + 1) % seg
            a, b, c, d = pts[i][j], pts[i][k], pts[i + 1][k], pts[i + 1][j]
            if i > 0:
                t.append((a, b, c))
            if i < rings - 1:
                t.append((a, c, d))
    m._add(mat, t, pos, (0, 0, 0))


def _fr(m, mat, p0, p1, r0, r1, seg=6, cap0=True):
    """Frustum / cone between two points (r1=0 gives a point at p1)."""
    d = [p1[i] - p0[i] for i in range(3)]
    L = math.sqrt(sum(x * x for x in d)) or 1e-6
    w = [x / L for x in d]
    h = (1, 0, 0) if abs(w[0]) < 0.9 else (0, 1, 0)
    u = [w[1] * h[2] - w[2] * h[1], w[2] * h[0] - w[0] * h[2], w[0] * h[1] - w[1] * h[0]]
    ul = math.sqrt(sum(x * x for x in u))
    u = [x / ul for x in u]
    v = [w[1] * u[2] - w[2] * u[1], w[2] * u[0] - w[0] * u[2], w[0] * u[1] - w[1] * u[0]]

    def ring(c, r):
        return [tuple(c[i] + r * (math.cos(2 * math.pi * k / seg) * u[i] + math.sin(2 * math.pi * k / seg) * v[i]) for i in range(3)) for k in range(seg)]
    b, t = ring(p0, r0), ring(p1, r1)
    tr = []
    for i in range(seg):
        j = (i + 1) % seg
        tr.append((b[i], t[i], b[j]))
        if r1 > 1e-6:
            tr.append((b[j], t[i], t[j]))
            tr.append((tuple(p1), t[j], t[i]))
        if cap0:
            tr.append((tuple(p0), b[i], b[j]))
    m._add(mat, tr, (0, 0, 0), (0, 0, 0))


def _ground(m):
    lo = min(v[1] for ts in m.tris.values() for t in ts for v in t)
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def _flat(m, mat, p, q, hw):
    """Thin flat blade from p to q, width hw (in x), thin in y: a feather."""
    mid = [(p[i] + q[i]) / 2 for i in range(3)]
    a = (p[0] - hw, p[1], p[2]); b = (p[0] + hw, p[1], p[2])
    t = [(a, b, tuple(q)), (b, a, tuple(q))]
    # give it volume so winding helper (convex) works: small thickness
    a2 = (p[0], p[1] + 0.02, p[2])
    t = [(a, b, a2), (a, tuple(q), b), (b, tuple(q), a2), (a2, tuple(q), a)]
    m._add(mat, t, (0, 0, 0), (0, 0, 0))


# ---------------------------------------------------------------------------

@asset("cerberus", "neutral", "Three-headed hound with a snake tail; guards the labyrinth and roams",
       (0.16, 0.12, 0.12), (1.0, 0.45, 0.08), 1.2)
def cerberus(m, A, B):
    # torso and chest
    _ell(m, A, (0, 1.4, -0.35), (0.55, 0.6, 0.95), 8, 4)
    _ell(m, A, (0, 1.55, 0.6), (0.65, 0.7, 0.6), 8, 4)
    # legs (feet touch y=0)
    for x, z, f in ((-0.42, 0.7, 1), (0.42, 0.7, 1), (-0.4, -0.9, 0.8), (0.4, -0.9, 0.8)):
        _fr(m, A, (x, 0, z + 0.12), (x * 0.9, 1.25, z), 0.12 * f, 0.2, 5)
        m.box(A, (x, 0, z + 0.18), (0.2, 0.08, 0.34))
    # three necks and heads, fanned
    for hx, hy, hz, yaw in ((-0.75, 1.95, 1.4, 0.35), (0.0, 2.1, 1.55, 0.0), (0.75, 1.95, 1.4, -0.35)):
        _fr(m, A, (hx * 0.3, 1.8, 0.85), (hx, hy - 0.05, hz - 0.25), 0.3, 0.2, 6, cap0=False)
        _ell(m, A, (hx, hy, hz), (0.26, 0.24, 0.32), 6, 3)
        sx, sz = math.sin(yaw), math.cos(yaw)
        sn = (hx - sx * 0.55, hy - 0.06, hz + sz * 0.55)
        _fr(m, A, (hx, hy - 0.04, hz + 0.05), (hx - sx * 0.6, hy - 0.1, hz + sz * 0.6), 0.2, 0.13, 5)
        for s in (-1, 1):
            m.box(B, (sn[0] + s * 0.07, hy - 0.2, sn[2] - 0.02), (0.03, 0.12, 0.03))  # fang
            _fr(m, A, (hx + s * 0.14, hy + 0.16, hz - 0.02), (hx + s * 0.2, hy + 0.42, hz - 0.18), 0.08, 0.0, 4)  # ear
            m.box(B, (hx + s * 0.13 - sx * 0.2, hy + 0.04, hz + 0.18), (0.07, 0.05, 0.06))  # eye
    # mane spikes along the back
    for i in range(4):
        _fr(m, B, (0, 1.95 - 0.05 * i, 0.5 - 0.5 * i), (0, 2.35 - 0.08 * i, 0.35 - 0.5 * i), 0.07, 0.0, 4)
    # snake tail curving up and back
    pts = [(0, 1.6, -1.1), (0, 1.5, -1.4), (0, 1.6, -1.7), (0, 1.9, -1.9)]
    rs = [0.16, 0.12, 0.1, 0.08]
    for i in range(3):
        _fr(m, A, pts[i], pts[i + 1], rs[i], rs[i + 1], 5)
    _ell(m, B, (0, 1.95, -1.98), (0.1, 0.09, 0.14), 5, 3)  # snake head, glowing
    _ground(m)
