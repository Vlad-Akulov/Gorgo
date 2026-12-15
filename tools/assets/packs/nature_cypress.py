"""Mediterranean cypresses: columnar, slim, flame, cluster, hedge, dead."""
import math

from registry import asset, WOOD
from packs.nature_util import blob

FOLIAGE = (0.13, 0.27, 0.15)
DEAD = (0.55, 0.50, 0.42)


def _cypress(m, A, B, x, z, h, r, seed, trunk=0.35):
    """One cypress at (x, z): short trunk, tapered body (frustum stack) plus lumpy bulge."""
    m.cyl(B, (x, 0, z), 0.12 * r / 0.5 + 0.04, trunk, 6)
    base = trunk * 0.6
    body = h - base
    m.cyl(A, (x, base, z), r * 0.85, body * 0.45, 8, r_top=r)
    m.cyl(A, (x, base + body * 0.45, z), r, body * 0.35, 8, r_top=r * 0.6)
    m.cyl(A, (x, base + body * 0.80, z), r * 0.6, body * 0.20, 8, r_top=0.0)
    blob(m, A, (x, base + body * 0.35, z), (r * 1.05, body * 0.28, r * 1.05), seed, 3, 7, 0.12)


@asset("cypress_columnar", "neutral", "Tall columnar Mediterranean cypress, map dressing",
       FOLIAGE, WOOD, 0.8)
def cypress_columnar(m, A, B):
    _cypress(m, A, B, 0, 0, 9.0, 0.75, 11)


@asset("cypress_slim", "neutral", "Slim pencil cypress, tight silhouette for lanes and graves",
       (0.11, 0.24, 0.14), WOOD, 0.45)
def cypress_slim(m, A, B):
    _cypress(m, A, B, 0, 0, 7.0, 0.42, 12, trunk=0.3)


@asset("cypress_flame", "neutral", "Fat flame-shaped cypress, wide belly tapering to a tip",
       (0.16, 0.31, 0.16), WOOD, 1.3)
def cypress_flame(m, A, B):
    m.cyl(B, (0, 0, 0), 0.22, 0.5, 6)
    m.cyl(A, (0, 0.3, 0), 1.0, 1.2, 9, r_top=1.35)
    m.cyl(A, (0, 1.5, 0), 1.35, 1.8, 9, r_top=1.1)
    m.cyl(A, (0, 3.3, 0), 1.1, 1.8, 9, r_top=0.6)
    m.cyl(A, (0, 5.1, 0), 0.6, 1.9, 8, r_top=0.0)
    blob(m, A, (0.1, 2.2, 0.05), (1.45, 1.1, 1.4), 13, 3, 8, 0.1)


@asset("cypress_cluster", "neutral", "Cluster of three cypresses of different heights",
       FOLIAGE, WOOD, 1.8)
def cypress_cluster(m, A, B):
    _cypress(m, A, B, 0.0, 0.0, 9.0, 0.7, 21)
    _cypress(m, A, B, 1.15, 0.5, 7.0, 0.55, 22)
    _cypress(m, A, B, -0.9, 0.7, 5.5, 0.5, 23, trunk=0.25)


@asset("cypress_hedge", "neutral", "Short cypress windbreak hedge segment, 4 m long, snaps end to end",
       (0.15, 0.30, 0.16), WOOD, 2.0)
def cypress_hedge(m, A, B):
    for z in (-1.5, -0.5, 0.5, 1.5):
        m.cyl(B, (0, 0, z), 0.1, 0.3, 5)
    m.box(A, (0, 0.2, 0), (1.1, 2.2, 4.0))
    m.box(A, (0, 2.4, 0), (0.8, 0.4, 3.8))
    for i, z in enumerate((-1.5, -0.5, 0.5, 1.5)):
        blob(m, A, (0, 1.7, z), (0.65, 0.75, 0.62), 31 + i, 3, 6, 0.1)


@asset("cypress_dead", "neutral", "Dead cypress: grey bare trunk with broken branch stubs",
       DEAD, (0.38, 0.33, 0.27), 0.9)
def cypress_dead(m, A, B):
    m.cyl(A, (0, 0, 0), 0.38, 3.0, 7, r_top=0.26)
    m.cyl(A, (0, 3.0, 0), 0.26, 3.2, 7, r_top=0.06)
    for i, (y, yaw, tilt, ln) in enumerate([(2.2, 0.3, 1.0, 1.3), (3.4, 2.4, 0.9, 1.1),
                                           (4.4, 4.4, 0.8, 0.8), (1.5, 3.6, 1.1, 0.7)]):
        m.cyl(B, (0.2 * math.sin(yaw), y, 0.2 * math.cos(yaw)), 0.07, ln, 5, r_top=0.03,
              rot=(tilt, yaw, 0))
    m.cyl(B, (0, 0, 0), 0.5, 0.15, 7, r_top=0.4)
