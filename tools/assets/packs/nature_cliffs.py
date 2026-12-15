"""Cliff and rock-formation pack: large terrain-dressing pieces for the Crete-style
coast and mountains (limestone faces, sea stacks, arches, spires, scree).

TILING RULE (modular `cliff_*` pieces)
  * Every modular piece occupies one 8 m x 8 m cell: x and z both run -4..+4,
    origin at the cell centre on the ground, so pieces snap on a 4 m grid.
  * Builders face +Z (the open / sea side); the generator flips the model so in
    the game the open side is -Z. Mass sits behind the face (towards -Z in the
    builder frame). Rotate pieces in 90 degree steps about Y to turn corners.
  * Shared edge profile: wherever a piece meets a neighbour (x = +-4 on straight
    pieces, and the two open edges of the corners) the vertices are exactly the
    same, because all wall noise is faded to zero at the ends of the face path
    and the face offset per height row, P(y), is one shared function:
        wall pieces (face, corners, cave): P(y) = 2 m +- 0.3 m ledges, 9 m tall,
          12 rows of 0.75 m. A straight wall's end profile (z = P(y)) equals the
          end profile of both corners, so any mix of straight / outer / inner /
          cave pieces lines up. Corner outer: its x=-4 edge meets a straight
          piece's +x end; its z=-4 edge meets a straight piece turned 90 deg.
          Corner inner: x=+4 and z=+4 edges, same rule.
        ground pieces (plateau_edge, rubble_slope, terraced_ledge): the row
          heights per z are fixed tables, noise fades to zero at x = +-4, so
          they tile side by side along x.
        cliff_top_cap: all four edges are at a flat height of 0.5 m, so it
          tiles in both directions and can be laid on top of the wall (y=9).
  * Free-standing `formation_*` pieces are not modular; place them anywhere.
"""
import math
import random

from mesh import _normal  # noqa: F401
from registry import asset
from packs.nature_util import blob

LIME = (0.72, 0.66, 0.54)
OCHRE = (0.52, 0.41, 0.30)

L = 12      # wall rows
WH = 9.0    # wall height


def H(*k):
    """Deterministic noise in [-1, 1]."""
    return random.Random(repr(k)).uniform(-1.0, 1.0)


def tri(m, mat, a, b, c, out):
    """Add a triangle wound so its normal faces `out` (skips degenerate ones)."""
    u = [b[i] - a[i] for i in range(3)]
    v = [c[i] - a[i] for i in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    if n[0] ** 2 + n[1] ** 2 + n[2] ** 2 < 1e-10:
        return
    if sum(n[i] * out[i] for i in range(3)) < 0:
        b, c = c, b
    m.tris.setdefault(mat, []).append((a, b, c))


def quad(m, mat, a, b, c, d, out):
    tri(m, mat, a, b, c, out)
    tri(m, mat, a, c, d, out)


def fan(m, mat, centre, ring, out):
    for i in range(len(ring)):
        tri(m, mat, centre, ring[i], ring[(i + 1) % len(ring)], out)


def loft(m, matfn, rings, cens):
    """Closed rings (equal point counts, star-shaped about cens[k])."""
    for k in range(len(rings) - 1):
        r0, r1 = rings[k], rings[k + 1]
        n = len(r0)
        c0 = [(cens[k][a] + cens[k + 1][a]) / 2 for a in range(3)]
        for i in range(n):
            q = [r0[i], r0[(i + 1) % n], r1[(i + 1) % n], r1[i]]
            cc = [sum(p[a] for p in q) / 4 for a in range(3)]
            quad(m, matfn(k), *q, [cc[a] - c0[a] for a in range(3)])


# ---- wall pieces ---------------------------------------------------------------

def prof(k):
    """Face offset (z) at wall row k. Shared by every wall piece."""
    return 2.0 + 0.3 * math.sin(1.7 * k) + 0.03 * k


def straight_path(k):
    P = prof(k)
    return [(-4 + 0.5 * i, P, 0, 1) for i in range(17)]


def outer_path(k):
    P, r = prof(k), 1.4
    pts = [(-4 + (P - r + 4) * i / 4, P, 0, 1) for i in range(5)]
    for th in (67.5, 45, 22.5):
        t = math.radians(th)
        pts.append((P - r + r * math.cos(t), P - r + r * math.sin(t), math.cos(t), math.sin(t)))
    pts += [(P, (P - r) + (-4 - (P - r)) * i / 4, 1, 0) for i in range(5)]
    return pts


def inner_path(k):
    P, r = prof(k), 1.0
    pts = [(4 + (P + r - 4) * i / 4, P, 0, 1) for i in range(5)]
    c = P + r
    for th in (-112.5, -135, -157.5):
        t = math.radians(th)
        pts.append((c + r * math.cos(t), c + r * math.sin(t), -math.cos(t), -math.sin(t)))
    pts += [(P, c + (4 - c) * i / 4, 1, 0) for i in range(5)]
    return pts


def wall_rings(pathfn, seed, amp=0.35):
    rings = []
    for k in range(L + 1):
        y = WH * k / L
        pts = pathfn(k)
        n = len(pts)
        ring = []
        for i, (x, z, nx, nz) in enumerate(pts):
            t = i / (n - 1)
            w = min(1.0, 6 * min(t, 1 - t))
            d = amp * H(seed, i, k) * w
            ring.append((x + nx * d, y, z + nz * d))
        rings.append(ring)
    nrm = [(p[2], 0, p[3]) for p in pathfn(0)]
    return rings, nrm


def emit_wall(m, rings, nrm, matfn, skip=()):
    n = len(rings[0])
    for k in range(L):
        for i in range(n - 1):
            if (i, k) in skip:
                continue
            out = ((nrm[i][0] + nrm[i + 1][0]) / 2, 0, (nrm[i][2] + nrm[i + 1][2]) / 2)
            quad(m, matfn(k), rings[k][i], rings[k][i + 1], rings[k + 1][i + 1], rings[k + 1][i], out)


def wall_cap(m, mat, rings, back, centre):
    top = [(p[0], p[2]) for p in rings[L]] + back
    y = WH
    c = (centre[0], y, centre[1])
    fan(m, mat, c, [(x, y, z) for x, z in top], (0, 1, 0))


def bands(A, B):
    return lambda k: B if k % 4 == 2 else A


@asset("cliff_face_straight", "neutral", "Modular cliff wall, 8 m wide, 9 m tall; open side +Z in builder, strata bands",
       LIME, OCHRE, 5.7)
def cliff_face_straight(m, A, B):
    rings, nrm = wall_rings(straight_path, "s")
    emit_wall(m, rings, nrm, bands(A, B))
    wall_cap(m, A, rings, [(4, -4), (-4, -4)], (0, -1))


@asset("cliff_corner_outer", "neutral", "Modular outer (convex) cliff corner; joins straight faces on its -X and -Z edges",
       LIME, OCHRE, 5.7)
def cliff_corner_outer(m, A, B):
    rings, nrm = wall_rings(outer_path, "o")
    emit_wall(m, rings, nrm, bands(A, B))
    wall_cap(m, A, rings, [(-4, -4)], (-1, -1))


@asset("cliff_corner_inner", "neutral", "Modular inner (concave) cliff corner; joins straight faces on its +X and +Z edges",
       LIME, OCHRE, 5.7)
def cliff_corner_inner(m, A, B):
    rings, nrm = wall_rings(inner_path, "i")
    emit_wall(m, rings, nrm, bands(A, B))
    wall_cap(m, A, rings, [(-4, 4), (-4, -4), (4, -4)], (-1, -1))


@asset("cliff_cave_mouth", "neutral", "Modular cliff wall with a dark cave opening (accent is the near-black interior)",
       LIME, (0.05, 0.045, 0.045), 5.7)
def cliff_cave_mouth(m, A, B):
    rings, nrm = wall_rings(straight_path, "c", amp=0.3)
    skip = set()
    for k in range(L):
        yc = WH * (k + 0.5) / L
        for i in range(16):
            xc = -4 + 0.5 * (i + 0.5)
            if (abs(xc) < 1.6 and yc < 1.5) or (yc >= 1.5 and (xc / 1.6) ** 2 + ((yc - 1.5) / 2.2) ** 2 < 1):
                skip.add((i, k))
    emit_wall(m, rings, nrm, lambda k: A, skip)
    wall_cap(m, A, rings, [(4, -4), (-4, -4)], (0, -1))
    back = lambda i, k: (rings[k][i][0], rings[k][i][1], rings[k][i][2] - 2.2)
    for (i, k) in skip:
        quad(m, B, back(i, k), back(i + 1, k), back(i + 1, k + 1), back(i, k + 1), (0, 0, 1))
        for di, dk, out in ((-1, 0, (1, 0, 0)), (1, 0, (-1, 0, 0)), (0, -1, (0, 1, 0)), (0, 1, (0, -1, 0))):
            if (i + di, k + dk) in skip:
                continue
            if di:
                e = i if di < 0 else i + 1
                f = [(e, k), (e, k + 1)]
            else:
                e = k if dk < 0 else k + 1
                f = [(i, e), (i + 1, e)]
            quad(m, B, rings[f[0][1]][f[0][0]], rings[f[1][1]][f[1][0]], back(*f[1]), back(*f[0]), out)


# ---- ground pieces (height fields) ----------------------------------------------

def wx(x):
    return min(1.0, (4 - abs(x)) / 1.0)


def hfield(m, ni, nj, pt, matfn):
    g = [[pt(i, j) for j in range(nj)] for i in range(ni)]
    for i in range(ni - 1):
        for j in range(nj - 1):
            quad(m, matfn(i, j), g[i][j], g[i + 1][j], g[i + 1][j + 1], g[i][j + 1], (0, 1, 0))
    return g


@asset("cliff_plateau_edge", "neutral", "Modular plateau rim: flat top at 3 m falling to ground in rough steps",
       LIME, OCHRE, 5.7)
def cliff_plateau_edge(m, A, B):
    hz = [3.0, 3.0, 3.0, 3.0, 2.4, 1.5, 0.9, 0.3, 0.0]

    def pt(i, j):
        x, z = -4 + 0.5 * i, -4 + j
        w = wx(x)
        y = hz[j]
        if 0 < j < 8:
            y += 0.25 * H("pe", i, j) * w
            z += 0.3 * H("pz", i, j) * w
        x += 0.15 * H("px", i, j) * w * (0 < j < 8)
        return (x, max(0.0, y), z)
    hfield(m, 17, 9, pt, lambda i, j: B if j >= 4 and (i + j) % 3 == 0 else A)


@asset("cliff_rubble_slope", "neutral", "Modular scree slope, 4 m at the back down to ground, strewn with boulders",
       LIME, OCHRE, 5.7)
def cliff_rubble_slope(m, A, B):
    hz = [4.0, 3.4, 2.7, 2.1, 1.5, 1.0, 0.6, 0.25, 0.0]

    def pt(i, j):
        x, z = -4 + 0.5 * i, -4 + j
        w = wx(x)
        y = hz[j] + (0.3 * H("re", i, j) * w if 0 < j < 8 else 0)
        return (x + 0.2 * H("rx", i, j) * w, max(0.0, y), z)
    hfield(m, 17, 9, pt, lambda i, j: B if (i * 3 + j) % 5 == 0 else A)
    for n, (x, z, r) in enumerate([(-2.2, -1.0, 0.9), (1.5, 0.5, 0.7), (-0.5, 2.2, 0.55), (2.6, -2.4, 1.0), (-2.8, 2.9, 0.5)]):
        zi = min(7, max(0, int(z + 4)))
        y = hz[zi] + (hz[zi + 1] - hz[zi]) * ((z + 4) - zi)
        blob(m, B if n % 2 else A, (x, max(0.0, y - 0.15), z), (r * 1.1, r * 0.8, r), 40 + n, flat_base=True)


@asset("cliff_terraced_ledge", "neutral", "Modular terraced hillside: three stepped treads (6, 4, 2 m) with steep risers",
       LIME, OCHRE, 5.7)
def cliff_terraced_ledge(m, A, B):
    rows = [(-4, 6), (-2.6, 6), (-2.2, 4), (-0.8, 4), (-0.4, 2), (1.2, 2), (1.6, 0.8), (3.0, 0.8), (4, 0)]

    def pt(i, j):
        x = -4 + 0.5 * i
        z, y = rows[j]
        w = wx(x)
        if 0 < j < 8:
            y += 0.12 * H("te", i, j) * w
            z += 0.15 * H("tz", i, j) * w
        return (x, max(0.0, y), z)
    hfield(m, 17, 9, pt, lambda i, j: B if abs(rows[j][1] - rows[j + 1][1]) > 1 else A)


@asset("cliff_top_cap", "neutral", "Modular 8x8 rocky slab, 0.5 m thick, edges flat so it tiles; lay on top of cliff walls",
       LIME, OCHRE, 5.7)
def cliff_top_cap(m, A, B):
    def pt(i, j):
        x, z = -4 + 0.5 * i, -4 + 0.5 * j
        w = min(wx(x), wx(z))
        return (x + 0.15 * H("cx", i, j) * w, 0.5 + 0.3 * H("cy", i, j) * w, z + 0.15 * H("cz", i, j) * w)
    g = hfield(m, 17, 17, pt, lambda i, j: B if (i + 2 * j) % 7 == 0 else A)
    for j in range(16):
        for e, out in ((0, (-1, 0, 0)), (16, (1, 0, 0))):
            a, b = g[e][j], g[e][j + 1]
            quad(m, A, a, b, (b[0], 0, b[2]), (a[0], 0, a[2]), out)
    for i in range(16):
        for e, out in ((0, (0, 0, -1)), (16, (0, 0, 1))):
            a, b = g[i][e], g[i + 1][e]
            quad(m, A, a, b, (b[0], 0, b[2]), (a[0], 0, a[2]), out)
    for n, (x, z, r) in enumerate([(-1.8, 1.2, 0.55), (1.6, -1.5, 0.45), (0.3, 2.2, 0.35)]):
        blob(m, B, (x, 0.45, z), (r * 1.2, r * 0.7, r), 60 + n, flat_base=True)


# ---- free-standing formations -----------------------------------------------------

def column(m, matfn, cx, cz, h, rfn, seed, n=9, L_=12, lean=(0, 0), el=(1, 1), jit=0.18, cap_mat=None):
    rings, cens = [], []
    for k in range(L_ + 1):
        t = k / L_
        y = h * t
        c = (cx + lean[0] * t * t, y, cz + lean[1] * t * t)
        r = rfn(t)
        ring = []
        for i in range(n):
            a = 2 * math.pi * (i + 0.2 * H(seed, i, "a")) / n
            rr = r * (1 + jit * H(seed, i, k))
            ring.append((c[0] + rr * el[0] * math.cos(a), y, c[2] + rr * el[1] * math.sin(a)))
        rings.append(ring)
        cens.append(c)
    loft(m, matfn, rings, cens)
    if rfn(1.0) > 1e-6:
        fan(m, cap_mat, cens[-1], rings[-1], (0, 1, 0))


@asset("formation_sea_stack", "neutral", "Tall free-standing coastal pillar, 14 m, flared foot with fallen boulders",
       LIME, OCHRE, 4.8)
def sea_stack(m, A, B):
    rfn = lambda t: 2.3 + 1.4 * (1 - t) ** 3 + 0.3 * math.sin(10 * t) - 0.5 * t * t
    column(m, lambda k: B if k % 4 == 2 else A, 0, 0, 14.0, rfn, "ss", n=11, L_=14, el=(1.15, 0.9), cap_mat=A)
    for n, (x, z, r) in enumerate([(4.0, 0.8, 1.0), (-3.6, -1.8, 0.8), (1.2, 3.8, 0.6)]):
        blob(m, B if n % 2 else A, (x, 0, z), (r * 1.2, r * 0.8, r), 70 + n, flat_base=True)


@asset("formation_rock_spire", "neutral", "Slender leaning needle of rock, 12 m, with two smaller satellite spires",
       (0.66, 0.62, 0.56), (0.48, 0.42, 0.35), 3.4)
def rock_spire(m, A, B):
    def spire(cx, cz, h, s, lean, seed, n, L_):
        rfn = lambda t: s * (1.7 * (1 - t) ** 0.9 + 0.28 * math.sin(9 * t) * (1 - t))
        column(m, lambda k: B if k % 3 == 1 else A, cx, cz, h, rfn, seed, n=n, L_=L_, lean=lean)
    spire(0, 0, 12.0, 1.0, (1.4, 0.6), "sp0", 7, 14)
    spire(2.4, 1.0, 6.5, 0.6, (-0.5, 0.3), "sp1", 6, 8)
    spire(-2.0, -1.4, 4.2, 0.5, (0.3, -0.4), "sp2", 6, 8)


@asset("formation_rock_arch", "neutral", "Natural sea arch, about 13 m wide and 7 m tall, with rubble at the feet",
       LIME, OCHRE, 7.0)
def rock_arch(m, A, B):
    S, n, R, Hh = 16, 10, 5.0, 6.0
    rings, cens = [], []
    for s in range(S + 1):
        th = math.pi * s / S
        c = (R * math.cos(th), Hh * math.sin(th), 0)
        tx, ty = -R * math.sin(th), Hh * math.cos(th)
        l = math.hypot(tx, ty)
        tx, ty = tx / l, ty / l
        nx, ny = ty, -tx
        a = 1.15 - 0.3 * math.sin(th)
        wz = 1.9 - 0.5 * math.sin(th)
        ring = []
        for i in range(n):
            ph = 2 * math.pi * (i + 0.15 * H("ar", i)) / n
            k = 1 + 0.12 * H("a", s, i)
            ca, sa = a * k * math.cos(ph), wz * k * math.sin(ph)
            ring.append((c[0] + ca * nx, max(0.0, c[1] + ca * ny), sa))
        rings.append(ring)
        cens.append((c[0], c[1], 0))
    loft(m, lambda k: B if k % 5 == 3 else A, rings, cens)
    for n_, (x, z, r) in enumerate([(5.0, 1.8, 1.0), (-5.2, -1.6, 0.9), (-4.4, 2.2, 0.55), (4.6, -2.0, 0.6)]):
        blob(m, B if n_ % 2 else A, (x, 0, z), (r * 1.2, r * 0.8, r), 80 + n_, flat_base=True)


@asset("formation_stratified_outcrop", "neutral", "Large layered limestone outcrop, 7 strata alternating hard/soft, 8 m tall",
       LIME, OCHRE, 7.0)
def stratified_outcrop(m, A, B):
    n = 12
    heights = [1.2, 0.8, 1.3, 0.7, 1.1, 0.8, 0.9]
    y = 0.0
    prev_top = None
    for l, hh in enumerate(heights):
        soft = l % 2 == 1
        mat = B if soft else A
        rx, rz = 5.8 - 0.45 * l, 4.4 - 0.35 * l
        ox, oz = 0.3 * H("ox", l), 0.25 * H("oz", l)
        s0 = 0.95 if l == 0 else 1.0
        s1 = 0.82 if soft else 1.04

        def ring(s, yy):
            pts = []
            for i in range(n):
                a = 2 * math.pi * (i + 0.2 * H("oa", l, i)) / n
                q = 1 + 0.2 * H("or", l, i)
                x, z = ox + s * rx * q * math.cos(a), oz + s * rz * q * math.sin(a)
                pts.append((x, yy + (0.08 * x if yy > 0 else 0), z))
            return pts
        r0, r1 = ring(s0, y), ring(s1, y + hh)
        loft(m, lambda k: mat, [r0, r1], [(ox, y, oz), (ox, y + hh, oz)])
        fan(m, mat, (ox, y + hh, oz), r1, (0, 1, 0))
        y += hh
    for n_, (x, z, r) in enumerate([(5.9, 2.4, 1.1), (-5.6, -1.2, 0.9), (4.2, -3.8, 0.7)]):
        blob(m, B if n_ % 2 else A, (x, 0, z), (r * 1.2, r * 0.8, r), 90 + n_, flat_base=True)
