"""Maquis shrubs: bushes, lentisk, oleander, thorn, thyme, broom, dead bush, hedge."""
import math
import random

from packs.nature_util import blob
from registry import asset, WOOD

GREEN = (0.30, 0.42, 0.22)
DARK = (0.22, 0.34, 0.20)
GREY = (0.52, 0.50, 0.40)
DEAD = (0.45, 0.38, 0.27)


def _ground(m):
    """Clamp tiny below-ground vertices (tilted stem bases) to y=0."""
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], max(v[1], 0.0), v[2]) for v in t) for t in ts]


def _stems(m, mat, n, h, r, seed, lean=0.3, w=0.03):
    rnd = random.Random(seed)
    for i in range(n):
        a = 2 * math.pi * i / n + rnd.uniform(-0.3, 0.3)
        m.cyl(mat, (r * math.cos(a), 0, r * math.sin(a)), w, h * rnd.uniform(0.7, 1.0), 4,
              r_top=w * 0.4, rot=(lean * math.sin(a), 0, -lean * math.cos(a)), cap=False)


@asset("shrub_bush_low", "neutral", "Low round maquis bush", GREEN, WOOD, 0.6)
def shrub_bush_low(m, A, B):
    blob(m, A, (0, 0, 0), (0.6, 0.45, 0.6), 1, rings=3, seg=8, jitter=0.15, flat_base=True)
    blob(m, A, (0.3, 0, 0.15), (0.35, 0.3, 0.35), 2, rings=3, seg=6, jitter=0.15, flat_base=True)
    m.cyl(B, (0, 0, 0), 0.05, 0.2, 4, r_top=0.04)


@asset("shrub_lentisk", "neutral", "Tall lentisk/myrtle shrub, dense dark foliage", DARK, WOOD, 0.7)
def shrub_lentisk(m, A, B):
    _stems(m, B, 4, 1.0, 0.1, 3, lean=0.15, w=0.05)
    blob(m, A, (0, 0.8, 0), (0.7, 0.6, 0.7), 4, rings=3, seg=8, jitter=0.15)
    blob(m, A, (0.15, 1.5, -0.1), (0.5, 0.5, 0.5), 5, rings=3, seg=7, jitter=0.15)
    blob(m, A, (-0.3, 0.6, 0.2), (0.4, 0.35, 0.4), 6, rings=3, seg=6, jitter=0.15)
    _ground(m)


@asset("shrub_oleander", "neutral", "Oleander with pink flowers, accent-colour blooms", (0.28, 0.45, 0.25), (0.90, 0.35, 0.50), 0.7)
def shrub_oleander(m, A, B):
    blob(m, A, (0, 0, 0), (0.7, 0.6, 0.7), 7, rings=3, seg=8, jitter=0.15, flat_base=True)
    blob(m, A, (0, 1.0, 0), (0.5, 0.5, 0.5), 8, rings=3, seg=7, jitter=0.15)
    rnd = random.Random(9)
    for _ in range(8):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(0.3, 0.55)
        blob(m, B, (r * math.cos(a), rnd.uniform(0.7, 1.3), r * math.sin(a)), (0.13, 0.1, 0.13), rnd.randint(0, 99),
             rings=2, seg=5, jitter=0.1)


@asset("shrub_thorn", "neutral", "Thorny spiky bush; reads as hostile cover", (0.40, 0.38, 0.22), (0.62, 0.58, 0.45), 0.9)
def shrub_thorn(m, A, B):
    blob(m, A, (0, 0, 0), (0.55, 0.4, 0.55), 10, rings=3, seg=7, jitter=0.2, flat_base=True)
    rnd = random.Random(11)
    for i in range(12):
        a = 2 * math.pi * i / 12 + rnd.uniform(-0.2, 0.2)
        t = rnd.uniform(0.3, 1.0)
        m.cyl(B, (0.2 * math.cos(a), 0.2, 0.2 * math.sin(a)), 0.035, 0.75 * t + 0.25, 4, r_top=0.0,
              rot=(0.9 * math.sin(a), 0, -0.9 * math.cos(a)), cap=False)
    _ground(m)


@asset("shrub_thyme_mound", "neutral", "Rosemary/thyme low mound with pale flowers", (0.38, 0.48, 0.34), (0.70, 0.62, 0.85), 0.5)
def shrub_thyme_mound(m, A, B):
    blob(m, A, (0, 0, 0), (0.5, 0.22, 0.5), 12, rings=3, seg=8, jitter=0.12, flat_base=True)
    rnd = random.Random(13)
    for _ in range(6):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(0.1, 0.38)
        blob(m, B, (r * math.cos(a), 0.17, r * math.sin(a)), (0.06, 0.04, 0.06), rnd.randint(0, 99), rings=2, seg=5, jitter=0.1)


@asset("shrub_broom", "neutral", "Broom with yellow blossoms on green switches", (0.35, 0.50, 0.25), (0.95, 0.82, 0.15), 0.7)
def shrub_broom(m, A, B):
    rnd = random.Random(14)
    for i in range(9):
        a = 2 * math.pi * i / 9 + rnd.uniform(-0.2, 0.2)
        m.cyl(A, (0.1 * math.cos(a), 0, 0.1 * math.sin(a)), 0.04, rnd.uniform(1.2, 1.6), 4, r_top=0.015,
              rot=(0.35 * math.sin(a), 0, -0.35 * math.cos(a)), cap=False)
    for i in range(10):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(0.15, 0.5)
        blob(m, B, (r * math.cos(a), rnd.uniform(0.9, 1.5), r * math.sin(a)), (0.1, 0.08, 0.1), rnd.randint(0, 99),
             rings=2, seg=5, jitter=0.1)
    blob(m, A, (0, 0, 0), (0.35, 0.3, 0.35), 15, rings=3, seg=6, jitter=0.15, flat_base=True)
    _ground(m)


@asset("shrub_dead", "neutral", "Dead bush, bare grey twigs", DEAD, GREY, 0.6)
def shrub_dead(m, A, B):
    rnd = random.Random(16)
    for i in range(7):
        a = 2 * math.pi * i / 7 + rnd.uniform(-0.3, 0.3)
        h = rnd.uniform(0.7, 1.2)
        m.cyl(A if i % 2 else B, (0.05 * math.cos(a), 0, 0.05 * math.sin(a)), 0.04, h, 4, r_top=0.008,
              rot=(0.6 * math.sin(a), 0, -0.6 * math.cos(a)), cap=False)
    m.cyl(A, (0, 0, 0), 0.07, 0.3, 5, r_top=0.05)
    _ground(m)


@asset("shrub_hedge", "neutral", "Hedge segment, 1 m wide tile; place in rows", GREEN, DARK, 0.5)
def shrub_hedge(m, A, B):
    m.box(B, (0, 0, 0), (0.9, 0.2, 0.5))
    m.box(A, (0, 0.2, 0), (1.0, 0.8, 0.6))
    m.box(A, (0, 1.0, 0), (0.8, 0.2, 0.5))


@asset("shrub_myrtle_flowering", "neutral", "Myrtle with white blossoms", (0.25, 0.40, 0.25), (0.95, 0.94, 0.88), 0.7)
def shrub_myrtle_flowering(m, A, B):
    blob(m, A, (0, 0, 0), (0.65, 0.5, 0.65), 17, rings=3, seg=8, jitter=0.15, flat_base=True)
    blob(m, A, (0, 0.5, 0), (0.45, 0.45, 0.45), 18, rings=3, seg=7, jitter=0.15)
    rnd = random.Random(19)
    for _ in range(9):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(0.25, 0.55)
        blob(m, B, (r * math.cos(a), rnd.uniform(0.3, 0.9), r * math.sin(a)), (0.07, 0.07, 0.07), rnd.randint(0, 99), rings=2, seg=5, jitter=0.1)
    _ground(m)


@asset("shrub_cistus", "neutral", "Rock-rose cistus, low shrub with magenta flowers", (0.36, 0.44, 0.28), (0.80, 0.30, 0.60), 0.6)
def shrub_cistus(m, A, B):
    blob(m, A, (0, 0, 0), (0.55, 0.38, 0.55), 20, rings=3, seg=8, jitter=0.15, flat_base=True)
    rnd = random.Random(21)
    for _ in range(6):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(0.15, 0.4)
        blob(m, B, (r * math.cos(a), rnd.uniform(0.28, 0.4), r * math.sin(a)), (0.1, 0.05, 0.1), rnd.randint(0, 99), rings=2, seg=5, jitter=0.1)
