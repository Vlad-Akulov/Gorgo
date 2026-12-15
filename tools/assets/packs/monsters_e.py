"""Monsters E: chimera, satyr_raider, gorgon. Neutral wandering monsters (placeholder models)."""
import math

from registry import *  # noqa: F401,F403
from registry import asset

PI = math.pi


def tube(m, mat, p0, p1, r0, r1=None, seg=5):
    """Cylinder/frustum from point p0 to p1 (radius r0 at p0, r1 at p1)."""
    d = [p1[i] - p0[i] for i in range(3)]
    L = math.sqrt(sum(c * c for c in d)) or 1e-6
    rx = math.acos(max(-1.0, min(1.0, d[1] / L)))
    ry = math.atan2(d[0], d[2])
    m.cyl(mat, p0, r0, L, seg, r_top=r0 if r1 is None else r1, rot=(rx, ry, 0))


def path(m, mat, pts, seg=5, joints=True):
    """Chain of tubes through (x,y,z,r) points with sphere joints."""
    for a, b in zip(pts, pts[1:]):
        tube(m, mat, a[:3], b[:3], a[3], b[3], seg)
    if joints:
        for p in pts[1:-1]:
            m.sphere(mat, p[:3], p[3], 2, seg)


def _dir_rot(elev, back=True):
    """rx that points a cylinder up-and-back (back) or up-and-forward at elevation `elev`."""
    return -(PI / 2 - elev) if back else (PI / 2 - elev)


@asset("chimera", "neutral", "Neutral monster: lion body, goat head on the back, serpent tail",
       (0.70, 0.52, 0.28), (0.30, 0.34, 0.20), 1.1)
def chimera(m, A, B):
    # legs: tapered, with paws (front pair under the chest, rear pair under the haunches)
    for x in (-0.3, 0.3):
        tube(m, B, (x, 0.1, 0.62), (x, 0.7, 0.55), 0.13, 0.11, 5)
        m.box(B, (x, 0, 0.74), (0.2, 0.12, 0.26))
        tube(m, B, (x * 1.05, 0.1, -0.55), (x * 1.05, 0.6, -0.5), 0.12, 0.15, 5)
        m.box(B, (x * 1.05, 0, -0.42), (0.2, 0.12, 0.26))
    # torso: deep chest, tucked waist, rounded haunches
    m.sphere(A, (0, 1.0, 0.5), 0.5, 3, 7, squash=0.95)
    m.box(A, (0, 0.62, -0.1), (0.55, 0.55, 0.9))
    for x in (-0.3, 0.3):
        m.sphere(A, (x, 0.95, -0.55), 0.38, 3, 6)
    # mane: ring of tufts behind and around the lion head
    for i in range(9):
        a = 2 * PI * i / 9
        tube(m, B, (0, 1.45, 0.8), (0.42 * math.cos(a), 1.45 + 0.42 * math.sin(a), 0.62), 0.12, 0.02, 4)
    # lion head, forward
    m.sphere(A, (0, 1.45, 1.0), 0.28, 3, 7)
    m.box(A, (0, 1.3, 1.2), (0.2, 0.15, 0.22))  # muzzle
    m.box(B, (0, 1.38, 1.33), (0.08, 0.06, 0.05))  # nose
    for x in (-0.16, 0.16):
        m.cyl(A, (x, 1.67, 0.95), 0.07, 0.1, 4, r_top=0.0)  # ears
    # goat neck and head, rising from the back
    tube(m, B, (0, 1.3, 0.1), (0, 1.9, -0.05), 0.17, 0.12, 5)
    m.sphere(B, (0, 2.0, 0.0), 0.17, 3, 6)
    m.box(A, (0, 1.82, 0.14), (0.12, 0.2, 0.2), rot=(0.4, 0, 0))  # snout
    for x in (-1, 1):
        tube(m, A, (x * 0.09, 2.12, -0.02), (x * 0.16, 2.35, -0.14), 0.05, 0.035, 4)
        tube(m, A, (x * 0.16, 2.35, -0.14), (x * 0.14, 2.45, -0.38), 0.035, 0.01, 4)
    # serpent tail arching up and back, with a clear snake head
    path(m, A, [(0, 1.0, -0.85, 0.11), (0, 1.0, -1.1, 0.09), (0, 1.3, -1.25, 0.075),
                (0, 1.65, -1.15, 0.065), (0, 1.9, -0.95, 0.06)], 5)
    m.sphere(B, (0, 2.0, -0.82), 0.1, 3, 6, squash=0.8)  # snake head
    m.cyl(B, (0, 1.98, -0.74), 0.04, 0.1, 4, r_top=0.0, rot=(PI / 2, 0, 0))  # snout/fang


@asset("satyr_raider", "neutral", "Neutral monster: small goat-legged horned biped with a club; wanders in packs",
       (0.45, 0.30, 0.17), (0.78, 0.62, 0.45), 0.4)
def satyr_raider(m, A, B):
    # goat legs: bent, thin, with hooves at ground
    for x in (-0.12, 0.12):
        m.box(A, (x, 0, 0.04), (0.12, 0.5, 0.14), rot=(0.0, 0, 0))
        m.box(B, (x, 0.5, 0.0), (0.14, 0.3, 0.16))
    m.box(B, (0, 0.8, 0.02), (0.38, 0.45, 0.24))  # torso
    m.box(B, (-0.27, 0.85, 0.02), (0.1, 0.38, 0.1))
    # head, horns
    m.sphere(B, (0, 1.3, 0.04), 0.13, 3, 6)
    m.box(A, (0, 1.23, 0.16), (0.1, 0.08, 0.1))  # snout/beard
    for x in (-1, 1):
        m.cyl(A, (x * 0.1, 1.4, 0.0), 0.04, 0.2, 4, r_top=0.0, rot=(0, 0, -x * 0.7))
    # right arm raised with club
    m.box(B, (0.27, 0.95, 0.08), (0.1, 0.3, 0.1), rot=(-0.8, 0, 0))
    m.cyl(A, (0.27, 1.0, 0.2), 0.05, 0.6, 5, r_top=0.09, rot=(-0.3, 0, 0))


@asset("gorgon", "neutral", "Neutral monster: snake-haired woman with a serpent tail, holding a short bow",
       (0.35, 0.45, 0.33), (0.35, 0.65, 0.25), 0.7)
def gorgon(m, A, B):
    # coiled serpent lower body (A scales): hips down, then coils behind her
    m.cyl(A, (0, 0, -0.35), 0.4, 0.14, 8, r_top=0.34)
    path(m, A, [(0, 1.05, 0.0, 0.2), (0, 0.8, 0.05, 0.26), (0, 0.5, 0.2, 0.27), (0.12, 0.28, 0.35, 0.24),
                (0.4, 0.24, 0.12, 0.2), (0.45, 0.22, -0.3, 0.18), (0.15, 0.2, -0.62, 0.16),
                (-0.3, 0.2, -0.55, 0.14), (-0.42, 0.32, -0.2, 0.11), (-0.25, 0.5, -0.05, 0.08),
                (-0.1, 0.72, -0.2, 0.05), (0.0, 0.9, -0.38, 0.025)], 5)
    # torso, chest and shoulders
    m.cyl(A, (0, 1.0, 0), 0.19, 0.3, 7, r_top=0.15)  # waist to ribs
    m.cyl(A, (0, 1.28, 0), 0.15, 0.2, 7, r_top=0.2)  # chest
    m.box(A, (0, 1.42, 0), (0.46, 0.1, 0.2))  # shoulder line
    m.cyl(A, (0, 1.5, 0), 0.07, 0.1, 5)  # neck
    for x in (-1, 1):
        m.sphere(A, (x * 0.25, 1.46, 0), 0.08, 2, 5)
    # arms: left holds the bow forward, right draws the string
    path(m, A, [(-0.25, 1.46, 0.0, 0.055), (-0.3, 1.25, 0.12, 0.045), (-0.22, 1.32, 0.42, 0.04)], 5)
    path(m, A, [(0.25, 1.46, 0.0, 0.055), (0.34, 1.26, 0.1, 0.045), (0.14, 1.3, 0.3, 0.04)], 5)
    # short bow held by the left hand
    path(m, B, [(-0.22, 1.72, 0.3, 0.025), (-0.22, 1.32, 0.46, 0.03), (-0.22, 0.92, 0.3, 0.025)], 4, joints=False)
    tube(m, B, (-0.22, 1.72, 0.3), (0.14, 1.3, 0.3), 0.01, 0.01, 3)
    tube(m, B, (0.14, 1.3, 0.3), (-0.22, 0.92, 0.3), 0.01, 0.01, 3)
    # head and visible face
    m.sphere(A, (0, 1.68, 0.02), 0.14, 3, 8)
    m.box(A, (0, 1.64, 0.15), (0.04, 0.07, 0.05))  # nose
    for x in (-1, 1):
        m.box(B, (x * 0.055, 1.69, 0.13), (0.045, 0.025, 0.03), y0=False)  # glowing eyes
    # snake hair: curved strands of angled tubes ending in small heads
    n = 6
    for i in range(n):
        a = 2 * PI * i / n
        ca, sa = math.cos(a), math.sin(a)
        w = 1 if i % 2 else -1
        pa, pb = (-sa * w, ca * w)  # sideways wiggle direction
        p0 = (0.1 * ca, 1.78, 0.02 + 0.1 * sa)
        p1 = (p0[0] + 0.1 * ca, p0[1] + 0.14, p0[2] + 0.1 * sa)
        p2 = (p1[0] + 0.09 * ca + 0.07 * pa, p1[1] + 0.06, p1[2] + 0.09 * sa + 0.07 * pb)
        p3 = (p2[0] + 0.07 * ca - 0.03 * pa, p2[1] - 0.12, p2[2] + 0.07 * sa - 0.03 * pb)
        tube(m, B, p0, p1, 0.04, 0.035, 4)
        tube(m, B, p1, p2, 0.035, 0.03, 4)
        tube(m, B, p2, p3, 0.03, 0.025, 4)
        m.sphere(B, p3, 0.04, 2, 4)
