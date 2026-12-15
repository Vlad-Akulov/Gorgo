"""Monsters D: neutral wanderers, the hydra and the cyclops."""
import math

from registry import *  # noqa: F401,F403
from registry import asset


def _tube(m, mat, pts, radii, seg=5):
    """Chain of uncapped cylinders from point to point (builder cyl points along +Y)."""
    for (p, q), (r0, r1) in zip(zip(pts, pts[1:]), zip(radii, radii[1:])):
        d = [q[i] - p[i] for i in range(3)]
        l = math.sqrt(sum(x * x for x in d))
        dx, dy, dz = (x / l for x in d)
        a = math.asin(max(-1, min(1, dz)))
        b = math.atan2(-dx, dy)
        m.cyl(mat, p, r0, l, seg, r_top=r1, rot=(a, 0, b), cap=False)


def _dir(p, q):
    d = [q[i] - p[i] for i in range(3)]
    l = math.sqrt(sum(x * x for x in d))
    return [x / l for x in d]


def _aim(d):
    return (math.asin(max(-1, min(1, d[2]))), 0, math.atan2(-d[0], d[1]))


# (base x, base z, heading angle, reach, height, sway, head droop)
_NECKS = [
    (0.0, 1.5, 0.0, 1.0, 3.6, 0.5, 0.6),
    (-0.8, 0.9, -0.6, 2.2, 2.6, -0.6, 0.8),
    (0.8, 0.9, 0.5, 1.6, 3.9, 0.6, 0.5),
    (-1.1, 0.0, -1.5, 2.4, 2.0, 0.5, 0.9),
    (1.1, 0.0, 1.3, 2.0, 3.0, -0.6, 0.7),
    (0.0, -0.2, 0.3, 0.6, 4.2, 0.4, 0.4),
    (-0.8, -1.0, -2.4, 2.1, 3.3, -0.5, 0.8),
    (0.8, -1.0, 2.2, 2.5, 2.3, 0.6, 0.9),
    (0.0, -1.7, 3.1, 1.6, 3.0, -0.5, 0.7),
]


@asset("hydra", "neutral", "Swamp serpent with nine necks; wanders the marsh and bites from every side",
       (0.30, 0.24, 0.44), (0.97, 0.82, 0.38), 2.3)
def hydra(m, A, B):
    # wide, low coiled body (~1.2m) with pale belly flanks
    m.sphere(A, (0, 0.7, 0.6), 1.5, 3, 8, squash=0.45)
    m.sphere(A, (0, 0.72, -0.8), 1.7, 3, 8, squash=0.42)
    m.sphere(B, (0, 0.45, 0.2), 1.3, 2, 8, squash=0.3)  # pale belly seen at the flanks
    for i in range(5):  # tail coil
        a = 3.0 + i * 0.55
        m.sphere(A, (math.cos(a) * 1.7, 0.55, -0.9 + math.sin(a) * 1.9), 0.62 - i * 0.08, 2, 6, squash=0.8)
    for k, (bx, bz, th, reach, H, sw, droop) in enumerate(_NECKS):
        sx, sz = math.sin(th), math.cos(th)
        px, pz = sz, -sx
        base = 0.8
        pts = []
        for i in range(5):
            t = i / 4
            h = base + (H - base) * math.sin(t * math.pi / 2)
            r = reach * (t ** 1.3)
            lat = sw * math.sin(t * math.pi * 2)  # S-curve
            pts.append((bx + sx * r + px * lat, h, bz + sz * r + pz * lat))
        _tube(m, A, pts, [0.42, 0.34, 0.28, 0.24, 0.2], 5)
        d = _dir(pts[-2], pts[-1])
        hd = [sx * 0.7 + d[0] * 0.3, -droop * 0.6, sz * 0.7 + d[2] * 0.3]
        l = math.sqrt(sum(x * x for x in hd))
        hd = [x / l for x in hd]
        tip = pts[-1]
        m.sphere(A, tip, 0.27, 2, 5)  # skull
        m.cyl(A, tip, 0.27, 0.7, 4, r_top=0.12, rot=_aim(hd), cap=False)  # upper jaw
        lj = _dir((0, 0, 0), [hd[0], hd[1] - 0.8, hd[2]])
        m.cyl(B, tip, 0.2, 0.65, 4, r_top=0.07, rot=_aim(lj), cap=False)  # gaping pale lower jaw
    m.box(A, (0, 0, 0.2), (1.0, 0.05, 2.0))  # ground contact


@asset("cyclops", "neutral", "One-eyed hill giant with a huge club; hunched, slow, hits hard",
       (0.50, 0.36, 0.30), (1.0, 0.92, 0.25), 1.7)
def cyclops(m, A, B):
    # legs (thick, bent), feet
    for x in (-0.55, 0.55):
        m.box(A, (x, 0, 0.1), (0.7, 1.6, 0.8))
        m.box(A, (x, 0, 0.45), (0.8, 0.3, 1.0))
    # loincloth pelt
    m.cyl(A, (0, 1.2, 0), 0.95, 0.75, 8, r_top=0.8, cap=False)
    m.box(A, (0, 0.55, 0.62), (0.9, 0.9, 0.1), rot=(0.1, 0, 0))
    # torso hunched forward
    m.box(A, (0, 1.7, -0.1), (1.7, 1.8, 1.1), rot=(0.35, 0, 0))
    m.box(A, (0, 3.0, 0.1), (2.2, 0.8, 1.2), rot=(0.4, 0, 0))  # shoulders
    m.sphere(A, (0, 2.0, -0.7), 0.7, 2, 6)  # hump
    # head: bulky, forward and low
    m.sphere(A, (0, 3.75, 0.85), 0.62, 3, 8, squash=0.9)
    m.box(A, (0, 3.35, 1.1), (0.7, 0.45, 0.5))  # heavy jaw
    m.box(A, (0, 4.1, 1.15), (1.0, 0.18, 0.4))  # brow ridge
    m.sphere(B, (0, 3.85, 1.3), 0.45, 3, 8)  # the big eye
    m.sphere(A, (0, 3.85, 1.7), 0.17, 2, 6)  # pupil
    for x in (-0.2, 0.2):
        m.box(B, (x, 3.3, 1.38), (0.12, 0.2, 0.1))  # teeth
    for x in (-0.55, 0.55):
        m.box(A, (x, 3.85, 0.8), (0.2, 0.3, 0.2))  # ears/horn nubs
    # arms: left hangs, right raises club
    m.box(A, (-1.25, 1.3, 0.2), (0.55, 1.9, 0.55), rot=(-0.15, 0, -0.1))
    m.sphere(A, (-1.3, 1.2, 0.3), 0.35, 2, 6)
    m.box(A, (1.25, 2.3, 0.5), (0.55, 1.0, 0.55), rot=(-0.9, 0, 0.1))
    m.box(A, (1.3, 2.9, 1.1), (0.5, 0.5, 0.9), rot=(0.3, 0, 0))
    # club planted/raised on the right: cone from fist upward
    m.cyl(A, (1.35, 2.2, 1.2), 0.1, 1.4, 6, r_top=0.14, rot=(0.25, 0, 0))
    m.cyl(A, (1.35, 3.6, 1.35), 0.4, 1.3, 7, r_top=0.7)
