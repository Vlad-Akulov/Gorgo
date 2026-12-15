"""Neutral wandering monsters, set A: the Cretan Bull and Talos."""
import math

from registry import *  # noqa: F401,F403
from registry import asset


def limb(m, mat, p0, p1, r0, r1, seg=6, cap=False):
    """Tapered cylinder between two points (builders face +Z, y up)."""
    d = [p1[i] - p0[i] for i in range(3)]
    ln = math.sqrt(sum(x * x for x in d))
    dx, dy, dz = (x / ln for x in d)
    a = math.asin(max(-1.0, min(1.0, dz)))
    b = math.atan2(-dx, dy)
    m.cyl(mat, p0, r0, ln, seg, r_top=r1, rot=(a, 0, b), cap=cap)


@asset("cretan_bull", "neutral", "Huge mythic bull; wide horns, heavy hump, charges when provoked",
       (0.36, 0.20, 0.12), (0.90, 0.85, 0.70), 1.5)
def cretan_bull(m, A, B):
    # torso: barrel, chest and rump masses, big shoulder hump
    limb(m, A, (0, 1.45, -1.05), (0, 1.5, 0.8), 0.66, 0.72, 8, cap=True)
    m.sphere(A, (0, 1.5, 0.8), 0.74, 4, 8, squash=0.95)
    m.sphere(A, (0, 1.5, -1.05), 0.68, 4, 8, squash=0.95)
    m.sphere(A, (0.0, 1.95, 0.55), 0.62, 4, 8, squash=0.85)  # hump
    m.sphere(A, (0, 1.0, 1.3), 0.38, 3, 6, squash=1.3)  # dewlap
    # neck and lowered head
    limb(m, A, (0, 1.85, 0.9), (0, 1.5, 1.75), 0.52, 0.42, 8)
    m.sphere(A, (0, 1.35, 1.95), 0.4, 4, 8, squash=1.05)
    limb(m, B, (0, 1.28, 2.1), (0, 1.0, 2.55), 0.3, 0.26, 6, cap=True)  # pale muzzle
    for s in (-1, 1):
        # ears
        m.box(A, (0.5 * s, 1.5, 1.85), (0.38, 0.07, 0.2), rot=(0, 0, -0.35 * s), y0=False)
        # horns: out, up, then forward-in to a point
        p0 = (0.3 * s, 1.55, 1.95)
        p1 = (1.0 * s, 1.55, 1.9)
        p2 = (1.4 * s, 2.15, 2.15)
        p3 = (1.2 * s, 2.55, 2.65)
        limb(m, B, p0, p1, 0.13, 0.1)
        limb(m, B, p1, p2, 0.1, 0.07)
        limb(m, B, p2, p3, 0.07, 0.0)
        # front legs: thick, upright
        limb(m, A, (0.45 * s, 1.3, 0.8), (0.4 * s, 0.35, 0.9), 0.27, 0.16)
        m.cyl(B, (0.4 * s, 0, 0.9), 0.2, 0.35, 6, r_top=0.17)
        # hind legs: bent hock
        limb(m, A, (0.45 * s, 1.4, -1.05), (0.45 * s, 0.7, -1.3), 0.32, 0.2)
        limb(m, A, (0.45 * s, 0.7, -1.3), (0.42 * s, 0.3, -1.12), 0.18, 0.14)
        m.cyl(B, (0.42 * s, 0, -1.12), 0.19, 0.32, 6, r_top=0.16)
    # tail with tuft
    limb(m, A, (0, 1.95, -1.65), (0.1, 1.0, -1.95), 0.07, 0.05, 4)
    m.sphere(B, (0.1, 0.85, -1.97), 0.16, 3, 5, squash=1.6)


@asset("talos", "neutral", "Giant bronze automaton; stomps the plains, ichor leaks from one ankle plug",
       (0.62, 0.44, 0.22), (1.00, 0.75, 0.25), 1.9)
def talos(m, A, B):
    for s in (-1, 1):
        # feet, ankles, shins, knees, thighs
        m.box(A, (1.0 * s, 0, 0.25), (1.2, 0.5, 2.0))
        m.box(A, (1.0 * s, 0.5, 0.75), (0.9, 0.3, 0.6), rot=(0.25, 0, 0))  # toe plate
        limb(m, A, (1.0 * s, 0.5, -0.05), (1.0 * s, 2.0, 0.05), 0.55, 0.7, 8)
        m.sphere(A, (1.0 * s, 2.15, 0.2), 0.62, 3, 8)  # knee
        m.box(A, (1.0 * s, 2.0, 0.55), (0.9, 0.5, 0.25), rot=(0.2, 0, 0))  # kneecap plate
        limb(m, A, (1.0 * s, 2.15, 0.1), (1.0 * s, 3.4, 0), 0.7, 0.8, 6)
        # shoulders with spikes
        m.sphere(A, (1.95 * s, 5.0, 0), 0.72, 3, 6, squash=0.8)
        m.cyl(A, (2.1 * s, 5.4, 0), 0.28, 0.9, 5, r_top=0.0, rot=(0, 0, -0.35 * s))
    # asymmetric arms: left hangs, right swings forward
    limb(m, A, (-1.95, 4.9, 0), (-2.4, 3.4, 0.4), 0.5, 0.42, 8)
    limb(m, A, (-2.4, 3.4, 0.4), (-2.3, 2.3, 1.0), 0.45, 0.5, 8)
    m.box(A, (-2.3, 1.45, 1.1), (1.0, 0.95, 1.0), rot=(0, 0.15, 0), y0=True)
    limb(m, A, (1.95, 4.9, 0), (2.5, 3.9, 0.7), 0.5, 0.42, 8)
    limb(m, A, (2.5, 3.9, 0.7), (2.4, 3.3, 1.9), 0.45, 0.5, 8)
    m.box(A, (2.4, 2.8, 2.0), (1.0, 0.95, 1.0), rot=(0.3, -0.15, 0), y0=True)
    # pelvis, belt and torso (hex barrel, flat front plate)
    m.box(A, (0, 3.3, 0), (3.0, 0.8, 1.7))
    m.box(A, (0, 3.9, 0.1), (3.2, 0.25, 1.9))  # belt plate
    m.cyl(A, (0, 4.1, 0), 1.2, 1.4, 6, r_top=1.65, rot=(0, 0, 0))
    m.box(A, (0, 4.3, 1.1), (1.5, 0.9, 0.25))  # chest plate
    m.box(A, (0, 4.6, -1.0), (1.9, 1.1, 0.4))  # back plate
    # head: heavy brow, nose ridge, crest
    m.cyl(A, (0, 5.4, 0), 0.5, 0.2, 6, r_top=0.4)  # neck
    m.box(A, (0, 5.5, 0.05), (1.0, 0.7, 1.0))
    m.box(A, (0, 5.95, 0.5), (1.2, 0.18, 0.4))  # brow
    m.box(A, (0, 5.5, 0.6), (0.2, 0.45, 0.2))  # nose
    m.box(A, (0, 6.0, -0.1), (0.2, 0.25, 0.9))  # crest
    # rivets on chest and belt
    for i in range(4):
        x = -0.45 + 0.3 * i
        m.sphere(A, (x, 4.3, 1.25), 0.07, 2, 5)
    for x in (-1.4, -0.7, 0.7, 1.4):
        m.sphere(A, (x, 4.0, 0.98), 0.09, 2, 5)
    for s in (-1, 1):
        m.sphere(A, (1.0 * s, 1.0, 0.45), 0.08, 2, 5)
    # glowing ichor: ankle plug on the right leg plus a vein running up its shin
    m.sphere(B, (1.5, 0.85, 0.05), 0.24, 3, 6, squash=0.8)
    m.box(B, (1.0, 0.85, -0.65), (0.12, 1.4, 0.06), rot=(0.05, 0, 0))
