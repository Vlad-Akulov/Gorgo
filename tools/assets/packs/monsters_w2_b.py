"""Monsters W2 B: centaurs (archer, brute, elder Chiron). Neutral faction.

Builders face +Z. Material A = coat/skin, B = accent (bow/club/robe, hooves, eyes).
"""
import math

from packs.monsters_b import W, _ground, _bez, _jit
from registry import asset

NEUTRAL = "neutral"


def _horse(w, A, B, k=1.0, lean=1.0, mane=True):
    """Horse lower body. k scales girth, lean scales leg thickness."""
    w.ell(A, (0, 1.35, -0.15), (0.42 * k, 0.46 * k, 0.9), rings=4, seg=10)
    w.ell(A, (0, 1.42, 0.6), (0.38 * k, 0.46 * k, 0.4), rings=3, seg=8)       # chest
    w.ell(A, (0, 1.4, -0.85), (0.4 * k, 0.45 * k, 0.42), rings=3, seg=8)      # rump
    # legs: front straight, hind with hock
    for s in (-1, 1):
        x = s * 0.2 * k
        w.chain(A, [(x, 1.2, 0.62), (x, 0.65, 0.7), (x, 0.3, 0.64), (x, 0.1, 0.66)], 0.16 * lean, 0.07, 6)
        w.limb(B, (x, 0.12, 0.66), (x, 0.0, 0.7), 0.075, 0.1, 6)
        w.ell(A, (x, 0.72, 0.7), 0.1 * lean, rings=2, seg=6)
        hx = s * 0.22 * k
        w.chain(A, [(hx, 1.3, -0.85), (hx, 0.9, -0.55), (hx, 0.5, -1.0), (hx, 0.12, -0.95)], 0.2 * lean, 0.065, 6)
        w.limb(B, (hx, 0.12, -0.95), (hx, 0.0, -0.9), 0.07, 0.1, 6)
        w.ell(A, (hx, 0.55, -1.02), 0.1 * lean, rings=2, seg=6)
    # tail
    w.chain(A, [(0, 1.55, -1.25), (0, 1.2, -1.75), (0, 0.55, -1.8), (0, 0.15, -1.7)], 0.1, 0.03, 5)
    w.ell(A, (0, 0.55, -1.8), (0.1, 0.4, 0.12), rings=3, seg=6)
    if mane:
        w.chain(A, [(0, 1.85, 0.6), (0, 1.75, 0.2), (0, 1.8, -0.2)], 0.07, 0.04, 5)


def _torso(w, A, k=1.0, y0=1.55, sh=0.38, lean=0.0):
    """Human upper body rising from horse withers; returns shoulder y."""
    w.limb(A, (0, y0 - 0.1, 0.62), (0, y0 + 0.4, 0.78 + lean), 0.3 * k, 0.28 * k, 7)
    w.ell(A, (0, y0 + 0.62, 0.8 + lean), (sh * k, 0.38 * k, 0.24 * k), rings=3, seg=8)
    w.limb(A, (0, y0 + 0.85, 0.8 + lean), (0, y0 + 0.97, 0.84 + lean), 0.1 * k, 0.09 * k, 6)
    return y0 + 0.7


def _head(w, A, B, pos, r=0.15, beard=0.0, hair=True):
    x, y, z = pos
    w.ell(A, (x, y, z), (r * 0.9, r * 1.1, r), rings=3, seg=8)
    w.ell(A, (x, y - r * 0.4, z + r * 0.55), (r * 0.6, r * 0.6, r * 0.45), rings=2, seg=6)  # jaw/nose
    for s in (-1, 1):
        w.ell(B, (x + s * r * 0.4, y + r * 0.2, z + r * 0.85), (r * 0.15, r * 0.1, r * 0.08), rings=2, seg=5)
        w.cone(A, (x + s * r * 0.85, y + r * 0.2, z), (x + s * r * 1.5, y + r * 0.8, z - r * 0.4), r * 0.28, 4)
    if hair:
        w.ell(A, (x, y + r * 0.35, z - r * 0.2), (r * 1.0, r * 0.8, r * 1.1), rings=3, seg=8)
        w.chain(A, [(x, y + r * 0.6, z - r * 0.7), (x, y - r * 0.3, z - r * 1.5), (x, y - r * 1.8, z - r * 1.7)], r * 0.5, r * 0.18, 5)
    if beard:
        w.chain(A, [(x, y - r * 0.8, z + r * 0.7), (x, y - r * 1.6 - beard * 0.5, z + r * 0.8), (x, y - r * 2.4 - beard, z + r * 0.6)], r * 0.55, r * 0.1, 6)


# ---------------- archer ----------------

@asset("centaur_archer", NEUTRAL, "Centaur archer: drawn bow, quiver, lean horse body",
       (0.50, 0.30, 0.18), (0.88, 0.72, 0.30), 1.3)
def centaur_archer(m, A, B):
    w = W(m, sc=0.9)
    _horse(w, A, B, 1.0, 1.0)
    sy = _torso(w, A, 1.0, 1.55, 0.36)
    _head(w, A, B, (0, 2.5, 0.9), 0.15)
    # bow in left hand, string, arrow
    bow = [(-0.5, 1.45, 1.45), (-0.5, 1.8, 1.7), (-0.5, 2.2, 1.78), (-0.5, 2.6, 1.7), (-0.5, 2.95, 1.45)]
    w.chain(B, bow, 0.04, 0.04, 5, ball=True)
    w.chain(B, [(-0.5, 1.45, 1.45), (-0.3, 2.2, 1.02), (-0.5, 2.95, 1.45)], 0.012, 0.012, 3, caps_ends=False)
    w.chain(A, [(-0.34, 2.2, 0.85), (-0.5, 2.22, 1.3), (-0.5, 2.2, 1.75)], 0.07, 0.055, 6)
    w.chain(A, [(0.34, 2.25, 0.85), (0.55, 2.3, 0.75), (0.1, 2.3, 1.02)], 0.07, 0.055, 6)
    w.limb(B, (-0.28, 2.22, 1.0), (-0.5, 2.2, 1.95), 0.012, 0.012, 3)
    w.cone(B, (-0.5, 2.2, 1.95), (-0.5, 2.2, 2.12), 0.04, 4)
    # quiver on the back with arrow tails
    w.limb(B, (0.12, 1.95, 0.62), (0.28, 2.55, 0.48), 0.1, 0.12, 7)
    for i in range(4):
        a = i * 1.6
        w.limb(A, (0.28 + 0.04 * math.cos(a), 2.55, 0.48 + 0.04 * math.sin(a)), (0.31 + 0.05 * math.cos(a), 2.78, 0.46 + 0.05 * math.sin(a)), 0.02, 0.04, 4)
    w.limb(B, (-0.3, 2.45, 0.9), (0.3, 1.95, 0.7), 0.03, 0.03, 4)  # sash strap
    w.limb(B, (0, 1.45, 0.55), (0, 1.45, 0.75), 0.46, 0.47, 8)     # girth band
    _ground(m)


# ---------------- brute ----------------

@asset("centaur_brute", NEUTRAL, "Centaur brute: bearded, barrel-bodied, huge studded club",
       (0.36, 0.28, 0.23), (0.78, 0.26, 0.14), 1.5)
def centaur_brute(m, A, B):
    w = W(m, sc=0.88)
    _horse(w, A, B, 1.28, 1.35)
    sy = _torso(w, A, 1.3, 1.62, 0.44, lean=0.05)
    _head(w, A, B, (0, 2.62, 0.98), 0.18, beard=0.3)
    # brow ridge + horn-like hair tufts
    w.ell(A, (0, 2.7, 1.1), (0.2, 0.05, 0.08), rings=2, seg=6)
    # shoulders
    for s in (-1, 1):
        w.ell(A, (s * 0.52, 2.28, 0.86), (0.2, 0.18, 0.2), rings=3, seg=6)
    # right arm with raised club
    w.chain(A, [(0.55, 2.25, 0.86), (0.78, 2.0, 1.0), (0.78, 2.15, 1.35)], 0.15, 0.1, 6, ball=True)
    # club: thick tapered haft, big head, studs
    base, tip = (0.78, 2.0, 1.35), (0.78, 3.0, 1.9)
    w.limb(B, base, tip, 0.07, 0.17, 7)
    w.ell(B, (0.78, 3.0, 1.9), (0.3, 0.38, 0.3), rot=(0.5, 0, 0), rings=3, seg=8)
    for i in range(6):
        a = i * math.pi / 3
        w.cone(A, (0.78 + 0.26 * math.cos(a), 3.0 + 0.1, 1.9 + 0.26 * math.sin(a)),
               (0.78 + 0.45 * math.cos(a), 3.12, 1.9 + 0.45 * math.sin(a)), 0.07, 4)
    w.cone(A, (0.78, 3.3, 1.97), (0.78, 3.5, 2.02), 0.08, 4)
    # left arm: fist at chest
    w.chain(A, [(-0.55, 2.25, 0.86), (-0.8, 2.0, 1.0), (-0.55, 1.95, 1.3)], 0.15, 0.11, 6, ball=True)
    w.ell(A, (-0.55, 1.95, 1.35), 0.12, rings=2, seg=6)
    # fur loincloth / chest strap and belt in accent
    w.limb(B, (-0.4, 2.55, 0.9), (0.45, 1.85, 0.8), 0.05, 0.05, 4)
    w.limb(B, (0, 1.55, 0.52), (0, 1.55, 0.78), 0.57, 0.58, 8)
    # spiked back plates along spine
    for i in range(5):
        z = 0.6 - i * 0.38
        w.cone(B, (0, 1.78 + 0.0 * i, z), (0, 2.0, z - 0.05), 0.08, 4)
    _ground(m)


# ---------------- elder Chiron ----------------

@asset("centaur_elder_chiron", NEUTRAL, "Elder centaur Chiron: staff and lyre, long robe over his back",
       (0.78, 0.76, 0.70), (0.30, 0.32, 0.72), 1.35)
def centaur_elder_chiron(m, A, B):
    w = W(m, sc=0.96)
    _horse(w, A, B, 1.0, 0.9)
    _torso(w, A, 0.95, 1.55, 0.34, lean=0.04)
    _head(w, A, B, (0, 2.52, 0.95), 0.15, beard=0.5)
    # robe: blanket over back of horse and hanging cloth from shoulders
    w.ell(B, (0, 1.75, -0.1), (0.5, 0.2, 0.75), rings=3, seg=10)
    w.ell(B, (0, 1.6, -0.1), (0.52, 0.12, 0.7), rings=2, seg=10)
    w.obox(B, (0, 2.3, 0.62), (0, 1.5, 0.15), 0.62, 0.12, 0.8, 0.14)   # cloak down the back
    w.limb(B, (-0.34, 2.28, 0.82), (0.34, 2.28, 0.82), 0.1, 0.1, 6)    # mantle across shoulders
    w.limb(B, (0, 2.02, 0.74), (0, 1.92, 0.74), 0.34, 0.33, 8)         # chest sash
    # staff in right hand with crook
    w.limb(B, (0.5, 0.0, 1.0), (0.5, 2.75, 1.0), 0.045, 0.04, 5)
    w.chain(B, [(0.5, 2.7, 1.0), (0.5, 2.9, 1.0), (0.5, 3.0, 0.85), (0.5, 2.88, 0.75)], 0.04, 0.035, 5)
    w.chain(A, [(0.34, 2.2, 0.85), (0.58, 2.1, 0.95), (0.5, 2.05, 1.0)], 0.065, 0.05, 6)
    # lyre in left hand
    w.chain(A, [(-0.34, 2.2, 0.85), (-0.5, 2.05, 1.05), (-0.45, 1.92, 1.2)], 0.065, 0.05, 6)
    for s in (-1, 1):
        w.limb(B, (-0.45 + s * 0.17, 1.65, 1.2), (-0.45 + s * 0.2, 2.2, 1.2), 0.03, 0.03, 4)
    w.limb(B, (-0.45, 1.6, 1.2), (-0.45, 1.75, 1.2), 0.2, 0.2, 8)
    w.ell(B, (-0.45, 1.95, 1.2), (0.2, 0.3, 0.05), rings=3, seg=8)
    w.limb(B, (-0.65, 2.2, 1.2), (-0.25, 2.2, 1.2), 0.025, 0.025, 4)
    for i in range(3):
        w.limb(A, (-0.55 + 0.1 * i, 1.7, 1.2), (-0.55 + 0.1 * i, 2.2, 1.2), 0.01, 0.01, 3)
    # laurel crown
    w.chain(B, [(-0.17, 2.6, 0.82), (0, 2.68, 0.78), (0.17, 2.6, 0.82)], 0.025, 0.025, 4, ball=True)
    # greyer long mane and tail already via helpers; extra mane tuft
    _ground(m)
