"""Monsters C: neutral wandering monsters (harpy flock member, Nemean lion)."""
import math

from registry import *  # noqa: F401,F403
from registry import asset


@asset("harpy", "neutral", "Neutral flock monster: woman-bird hybrid, wings spread, talons grounded",
       (0.30, 0.24, 0.20), (0.82, 0.64, 0.52), 1.5)
def harpy(m, A, B):
    for s in (-1, 1):
        m.cyl(A, (0.1 * s, 0.05, 0.0), 0.06, 0.75, 4, r_top=0.03, cap=False)  # bird leg
        for tx in (-0.05, 0.0, 0.05):  # talons forward
            m.cyl(B, (0.1 * s + tx, 0.03 * math.sin(math.pi / 3), 0.02), 0.03, 0.28, 3, r_top=0.0, rot=(math.pi / 2, 0, 0))
    m.sphere(A, (0, 0.95, -0.02), 0.2, 3, 6, squash=1.0)  # feathered thighs
    m.sphere(B, (0, 1.2, 0.0), 0.2, 3, 6, squash=1.4)  # torso
    m.sphere(B, (0, 1.52, 0.04), 0.11, 3, 6)  # head
    m.box(A, (0, 1.5, -0.08), (0.2, 0.14, 0.12), rot=(0.3, 0, 0))  # wild hair
    m.box(A, (0, 0.85, -0.3), (0.1, 0.05, 0.4), rot=(-0.3, 0, 0))  # tail feathers
    for s in (-1, 1):  # swept-back wings, three segments each
        x, z, y = 0.18 * s, -0.05, 1.3
        for ln, wd, sw in ((0.55, 0.4, 0.25), (0.5, 0.3, 0.5), (0.45, 0.2, 0.8)):
            tilt = 0.28 * s
            dx, dz, dy = ln * math.cos(sw), -ln * math.sin(sw), ln * 0.28
            m.box(A, (x + dx * s / 2, y + dy / 2 - 0.02, z + dz / 2), (ln, 0.04, wd), rot=(0, -sw * s, tilt), y0=False)
            x, y, z = x + dx * s, y + dy, z + dz


@asset("nemean_lion", "neutral", "Neutral boss-like beast: huge golden lion with a thick mane",
       (0.82, 0.62, 0.22), (0.42, 0.24, 0.10), 2.0)
def nemean_lion(m, A, B):
    m.box(A, (0, 1.1, -0.2), (1.1, 1.1, 2.2))  # torso
    m.sphere(A, (0, 1.65, 0.65), 0.75, 3, 8)  # shoulders
    m.sphere(A, (0, 1.6, -1.1), 0.7, 3, 8)  # haunch
    for x, z in ((-0.4, 0.75), (0.4, 0.75), (-0.4, -1.15), (0.4, -1.15)):
        m.box(A, (x, 0.2, z), (0.36, 0.95, 0.4))  # leg
        m.box(A, (x, 0.0, z + 0.1), (0.46, 0.22, 0.65))  # heavy paw
    m.sphere(B, (0, 2.1, 1.0), 0.85, 4, 8)  # mane core
    for i in range(7):  # mane ring
        a = 2 * math.pi * i / 7
        m.sphere(B, (0.7 * math.cos(a), 2.1 + 0.7 * math.sin(a), 0.95), 0.38, 3, 6)
    m.sphere(A, (0, 1.95, 1.65), 0.42, 3, 8)  # head
    m.box(A, (0, 1.7, 1.85), (0.42, 0.3, 0.6))  # muzzle
    m.box(B, (0, 1.95, 2.17), (0.18, 0.1, 0.06))  # nose
    for s in (-1, 1):
        m.box(A, (0.3 * s, 2.28, 1.6), (0.14, 0.2, 0.08))  # ears
    t = -(math.pi / 2 - 0.5)
    m.cyl(A, (0, 1.9, -1.7), 0.09, 1.3, 5, rot=(t, 0, 0))  # tail
    m.sphere(B, (0, 1.9 + 1.3 * math.cos(t), -1.7 + 1.3 * math.sin(t)), 0.2, 3, 6)  # tuft
