"""Ground cover: grass clumps, reeds, flowers, weeds. Each under ~150 tris so it can be scattered thousands of times."""
import math
import random

from registry import *  # noqa: F401,F403
from registry import asset
from packs.nature_util import blade

GREEN = (0.36, 0.55, 0.22)
DRY = (0.70, 0.62, 0.32)
REED = (0.42, 0.55, 0.28)
SEED = (0.48, 0.32, 0.18)


def tuft(m, mat, seed, n, h, spread, width=0.06, hvar=0.35, lean=0.12, cx=0.0, cz=0.0):
    """n blades scattered in a disc of radius `spread`, leaning outward a little."""
    r = random.Random(seed)
    for _ in range(n):
        a = r.uniform(0, 2 * math.pi)
        d = spread * math.sqrt(r.random())
        x, z = cx + d * math.cos(a), cz + d * math.sin(a)
        hh = h * (1 + r.uniform(-hvar, hvar))
        l = lean * hh
        blade(m, mat, (x, 0, z), hh, width, (l * math.cos(a) * r.uniform(0.3, 1.2), l * math.sin(a) * r.uniform(0.3, 1.2)), r.uniform(0, 6.28))


def head(m, mat, pos, r, rot=(0, 0, 0)):
    m.sphere(mat, pos, r, rings=2, seg=5, rot=rot)


@asset("grass_clump_a", "neutral", "Short grass clump, scatter filler", GREEN, DRY, 0.3)
def grass_clump_a(m, A, B):
    tuft(m, A, 1, 18, 0.22, 0.2, 0.05)
    tuft(m, B, 2, 4, 0.18, 0.15, 0.04)


@asset("grass_clump_b", "neutral", "Medium grass clump", GREEN, DRY, 0.35)
def grass_clump_b(m, A, B):
    tuft(m, A, 3, 22, 0.4, 0.25, 0.06)
    tuft(m, B, 4, 5, 0.3, 0.2, 0.05)


@asset("grass_clump_c", "neutral", "Tall grass clump", GREEN, DRY, 0.4)
def grass_clump_c(m, A, B):
    tuft(m, A, 5, 24, 0.7, 0.3, 0.07, lean=0.2)
    tuft(m, B, 6, 6, 0.55, 0.25, 0.06, lean=0.2)


@asset("grass_clump_d", "neutral", "Dry summer grass clump; straw colour dominant", DRY, GREEN, 0.35)
def grass_clump_d(m, A, B):
    tuft(m, A, 7, 22, 0.45, 0.28, 0.055, lean=0.25)
    tuft(m, B, 8, 5, 0.3, 0.2, 0.05)


@asset("grass_tall", "neutral", "Waist-high meadow grass with seed heads", GREEN, SEED, 0.5)
def grass_tall(m, A, B):
    tuft(m, A, 9, 14, 1.1, 0.4, 0.08, lean=0.25)
    r = random.Random(10)
    for i in range(4):
        a = r.uniform(0, 6.28)
        d = r.uniform(0.05, 0.3)
        h = r.uniform(1.0, 1.3)
        x, z = d * math.cos(a), d * math.sin(a)
        blade(m, B, (x, 0, z), h, 0.03, (0.12 * math.cos(a), 0.12 * math.sin(a)), 0)
        m.cyl(B, (x + 0.12 * math.cos(a), h - 0.05, z + 0.12 * math.sin(a)), 0.025, 0.12, 4, r_top=0.01)


def reeds(m, A, B, seed, n, h):
    tuft(m, A, seed, n, h, 0.3, 0.07, hvar=0.25, lean=0.1)
    r = random.Random(seed + 100)
    for _ in range(4):
        a = r.uniform(0, 6.28)
        d = r.uniform(0.05, 0.25)
        hh = h * r.uniform(1.0, 1.2)
        x, z = d * math.cos(a), d * math.sin(a)
        blade(m, A, (x, 0, z), hh, 0.04, (0.05 * math.cos(a), 0.05 * math.sin(a)), 0)
        m.cyl(B, (x + 0.05 * math.cos(a), hh - 0.12, z + 0.05 * math.sin(a)), 0.03, 0.2, 4, r_top=0.015)


@asset("reeds_a", "neutral", "Water-edge reeds with seed heads", REED, SEED, 0.4)
def reeds_a(m, A, B):
    reeds(m, A, B, 11, 14, 1.4)


@asset("reeds_b", "neutral", "Taller, denser water-edge reeds", REED, SEED, 0.45)
def reeds_b(m, A, B):
    reeds(m, A, B, 12, 14, 1.9)


@asset("reeds_cattail", "neutral", "Cattails: brown sausage heads on tall stalks", REED, SEED, 0.35)
def reeds_cattail(m, A, B):
    tuft(m, A, 13, 6, 1.0, 0.25, 0.06, hvar=0.2, lean=0.08)
    r = random.Random(14)
    for i in range(5):
        a = i * 2 * math.pi / 5 + r.uniform(-0.3, 0.3)
        d = r.uniform(0.05, 0.22)
        h = r.uniform(1.3, 1.7)
        x, z = d * math.cos(a), d * math.sin(a)
        blade(m, A, (x, 0, z), h, 0.03, (0.06 * math.cos(a), 0.06 * math.sin(a)), 0)
        m.cyl(B, (x + 0.05 * math.cos(a), h - 0.38, z + 0.05 * math.sin(a)), 0.045, 0.28, 5)


@asset("weed_fern", "neutral", "Fern / asphodel: arching fronds from a centre", (0.25, 0.48, 0.20), (0.90, 0.88, 0.80), 0.45)
def weed_fern(m, A, B):
    r = random.Random(15)
    for i in range(9):
        a = i * 2 * math.pi / 9 + r.uniform(-0.2, 0.2)
        h = r.uniform(0.35, 0.55)
        reach = h * 0.8
        blade(m, A, (0.03 * math.cos(a), 0, 0.03 * math.sin(a)), h, 0.14, (reach * math.cos(a), reach * math.sin(a)), a)
        blade(m, A, (0.03 * math.cos(a), 0, 0.03 * math.sin(a)), h * 0.6, 0.1, (reach * 0.6 * math.cos(a + 0.5), reach * 0.6 * math.sin(a + 0.5)), a)
    for i in range(3):  # pale asphodel spike
        a = i * 2.1
        blade(m, B, (0.05 * math.cos(a), 0, 0.05 * math.sin(a)), r.uniform(0.7, 0.9), 0.04, (0.04 * math.cos(a), 0.04 * math.sin(a)), 0)


def flowers(m, A, B, seed, n, stem_h, rad, spread=0.28):
    tuft(m, A, seed, 8, 0.25, spread, 0.05)
    r = random.Random(seed + 50)
    for _ in range(n):
        a = r.uniform(0, 6.28)
        d = spread * math.sqrt(r.random())
        x, z = d * math.cos(a), d * math.sin(a)
        h = stem_h * r.uniform(0.7, 1.2)
        blade(m, A, (x, 0, z), h, 0.025, (0, 0), 0)
        head(m, B, (x, h, z), rad * r.uniform(0.8, 1.2))


@asset("flower_wildflower_patch", "neutral", "Meadow flowers: yellow blossoms in grass", GREEN, (0.95, 0.80, 0.15), 0.35)
def flower_wildflower_patch(m, A, B):
    flowers(m, A, B, 16, 8, 0.35, 0.05)


@asset("flower_poppy_patch", "neutral", "Poppy patch: red blooms", GREEN, (0.80, 0.12, 0.10), 0.35)
def flower_poppy_patch(m, A, B):
    flowers(m, A, B, 17, 8, 0.4, 0.06)


@asset("flower_thistle", "neutral", "Thistle: spiky stalk with purple heads", (0.40, 0.52, 0.30), (0.60, 0.28, 0.62), 0.3)
def flower_thistle(m, A, B):
    r = random.Random(18)
    for i in range(4):
        a = i * 1.57 + 0.3
        blade(m, A, (0, 0, 0), 0.25, 0.1, (0.22 * math.cos(a), 0.22 * math.sin(a)), a)
    for i in range(3):
        a = i * 2.1
        x, z = 0.05 * math.cos(a), 0.05 * math.sin(a)
        h = r.uniform(0.5, 0.75)
        blade(m, A, (x, 0, z), h, 0.03, (0.08 * math.cos(a), 0.08 * math.sin(a)), 0)
        head(m, B, (x + 0.08 * math.cos(a), h + 0.02, z + 0.08 * math.sin(a)), 0.055)
        m.cyl(A, (x + 0.08 * math.cos(a), h - 0.06, z + 0.08 * math.sin(a)), 0.035, 0.05, 5, r_top=0.055)


@asset("weed_dry_tuft", "neutral", "Dry weed tuft: sparse brittle stalks", DRY, SEED, 0.3)
def weed_dry_tuft(m, A, B):
    tuft(m, A, 19, 14, 0.35, 0.22, 0.04, hvar=0.5, lean=0.5)
    tuft(m, B, 20, 6, 0.28, 0.18, 0.03, hvar=0.5, lean=0.6)
