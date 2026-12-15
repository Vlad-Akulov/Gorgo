"""Monsters W2 C: giants. Gigante (serpent legged), Laestrygonian, Hecatoncheir. Neutral."""
import math

from registry import asset
from packs.monsters_b import W, _ground, _jit, _lerp, _bez

NEUTRAL = "neutral"


def head(w, A, B, c, r, yaw_brow=True, jaw=1.0):
    """Brutish head facing +Z: skull, heavy brow, jaw, glowing eyes."""
    x, y, z = c
    w.ell(A, (x, y, z), (r, r * 1.05, r), rings=3, seg=8)
    w.ell(A, (x, y - r * 0.55, z + r * 0.3), (r * 0.8 * jaw, r * 0.5, r * 0.8), rings=2, seg=8)  # jaw
    w.obox(A, (x, y + r * 0.2, z + r * 0.75), (x, y + r * 0.2, z + r * 1.0), r * 1.7, r * 0.3)  # brow
    for s in (-1, 1):
        w.ell(B, (x + s * r * 0.38, y + r * 0.05, z + r * 0.95), r * 0.17, rings=2, seg=5)


def arm(w, A, sh, el, hd, r0, r1, r2):
    w.ell(A, sh, r0 * 1.25, rings=2, seg=6)
    w.limb(A, sh, el, r0, r1, 6, caps=False)
    w.limb(A, el, hd, r1, r2, 6)
    w.ell(A, hd, r2 * 1.35, rings=2, seg=6)


def boulder(w, B, c, r, k=0):
    w.ell(B, c, (r, r * 0.85, r * 0.95), rot=(0.4, 0.7 + k, 0.2), rings=3, seg=7)
    w.ell(B, (c[0] + r * 0.4, c[1] + r * 0.3, c[2] + r * 0.2), r * 0.55, rings=2, seg=5)


@asset("gigante_serpent_legged", NEUTRAL,
       "Earth-born giant: huge muscular torso (7 m) rising from two serpent-coil legs, boulder raised",
       (0.52, 0.42, 0.30), (0.88, 0.62, 0.15), 3.6)
def gigante(m, A, B):
    w = W(m)
    # two serpent legs: spiralling coils out of the pelvis, tails curling on the ground
    for s in (-1, 1):
        pts = []
        for i in range(11):
            t = i / 10
            if t < 0.4:
                u = t / 0.4
                p = (s * (0.7 + 1.8 * u), 2.3 - 1.7 * u, 0.2 + 0.6 * u)
                r = 0.85 - 0.15 * u
            else:
                u = (t - 0.4) / 0.6
                a = s * (0.3 + 3.2 * u)
                R = 2.6 - 0.8 * u
                p = (s * 0.1 + s * R * math.cos(a) * 1.0, 0.6 + 0.2 * math.sin(u * 3) , 0.8 + R * math.sin(a) * 0.9 * s - 0.0)
                p = (s * R * math.cos(a), 0.55 - 0.1 * u, 0.4 + 1.2 * math.sin(a) * (1 if s > 0 else 1))
                r = 0.7 - 0.45 * u
            pts.append(p)
        rads = [0.9 - 0.6 * (i / 10) for i in range(11)]
        for i in range(10):
            w.limb(A, pts[i], pts[i + 1], rads[i], rads[i + 1], 6, caps=(i == 9))
            if i % 2 == 0 and i > 1:
                w.ell(B, (pts[i][0], pts[i][1] + rads[i] * 0.7, pts[i][2]), (rads[i] * 0.5, rads[i] * 0.3, rads[i] * 0.5), rings=2, seg=5)
    # pelvis + torso
    w.ell(A, (0, 2.4, 0), (1.3, 0.8, 0.9), rings=3, seg=8)
    w.obox(A, (0, 2.5, 0), (0, 4.9, 0.1), 1.1, 2.0, 1.6, 3.0)
    w.ell(A, (0, 4.1, 0.5), (1.3, 0.8, 0.5), rings=2, seg=8)  # chest
    w.obox(B, (0, 2.9, 0.7), (0, 3.3, 0.75), 0.3, 1.0, 0.3, 1.2)  # belt plate
    # head
    head(w, A, B, (0, 6.1, 0.25), 0.75)
    for i in range(7):  # wild mane / spikes
        a = -1.2 + i * 0.4
        w.cone(B, (0.7 * math.sin(a), 6.7, -0.1 + 0.2 * math.cos(a)), (1.2 * math.sin(a), 7.2 + 0.1 * _jit(i), -0.5), 0.2, 4)
    # left arm down-forward, right arm raised with boulder
    arm(w, A, (-1.7, 4.7, 0), (-2.3, 3.5, 0.6), (-2.2, 2.5, 1.4), 0.6, 0.5, 0.4)
    arm(w, A, (1.7, 4.7, 0), (2.5, 5.7, 0.3), (2.2, 6.4, 0.5), 0.6, 0.5, 0.4)
    boulder(w, B, (2.0, 7.0, 0.4), 0.95)
    _ground(m)


@asset("laestrygonian_giant", NEUTRAL,
       "Cannibal giant (6 m): hunched, hurling a huge rock, crude plank and bone armour",
       (0.56, 0.40, 0.33), (0.80, 0.78, 0.66), 1.8)
def laestrygonian(m, A, B):
    w = W(m)
    # legs, bent
    for s in (-1, 1):
        w.limb(A, (s * 0.6, 3.0, -0.1), (s * 0.7, 1.6, 0.5), 0.55, 0.45, 6, caps=False)
        w.limb(A, (s * 0.7, 1.6, 0.5), (s * 0.7, 0.2, 0.3), 0.45, 0.35, 6)
        w.obox(A, (s * 0.7, 0.0, 0.1), (s * 0.7, 0.0, 1.2), 0.7, 0.4, 0.8, 0.3, up=(0, 1, 0))
        w.obox(A, (s * 0.7, 0.0, 1.0), (s * 0.7, 0.05, 1.2), 0.7, 0.3, 0.7, 0.3)
    # hunched torso leaning forward
    w.ell(A, (0, 3.2, 0), (1.0, 0.7, 0.8), rings=3, seg=8)
    w.obox(A, (0, 3.2, -0.2), (0, 4.5, 0.7), 1.7, 1.0, 2.2, 1.3)
    w.ell(A, (0, 4.4, -0.35), (1.0, 0.7, 0.8), rings=2, seg=7)  # hump
    # armour: plank breastplate, shoulder bones
    w.obox(B, (0, 3.5, 0.55), (0, 4.5, 0.85), 1.4, 0.2, 1.7, 0.2)
    for i in range(3):
        w.obox(B, (-0.6 + 0.6 * i, 3.3, 0.9), (-0.6 + 0.6 * i, 4.4, 0.95), 0.12, 0.1)
    w.obox(B, (0, 2.9, 0.5), (0, 3.3, 0.55), 1.7, 0.3, 1.7, 0.3)  # belt
    for s in (-1, 1):
        w.cone(B, (s * 1.3, 4.7, 0.1), (s * 1.6, 5.5, 0.0), 0.22, 5)  # spiked pauldron
    # head thrust forward
    head(w, A, B, (0, 5.0, 1.15), 0.6)
    w.cone(B, (0.2, 4.7, 1.6), (0.25, 4.5, 1.75), 0.08, 4)
    w.cone(B, (-0.2, 4.7, 1.6), (-0.25, 4.5, 1.75), 0.08, 4)  # tusks
    w.obox(A, (0, 5.5, 0.9), (0, 5.8, 0.6), 0.9, 0.2)  # tangled hair
    # throwing arm cocked back, rock overhead; other arm pointing
    arm(w, A, (1.3, 4.5, 0.1), (2.0, 5.2, -0.6), (1.5, 6.1, -0.5), 0.5, 0.42, 0.34)
    boulder(w, B, (1.5, 6.9, -0.4), 0.85, 1)
    arm(w, A, (-1.3, 4.4, 0.2), (-1.7, 3.6, 1.1), (-1.5, 3.4, 2.1), 0.5, 0.42, 0.34)
    w.ell(B, (-1.5, 3.4, 2.3), 0.3, rings=2, seg=5)  # bone club knob
    _ground(m)


@asset("hecatoncheir_arm_wall", NEUTRAL,
       "Hundred-handed giant (8 m): broad torso, three rows of reaching arms, cluster of heads",
       (0.36, 0.44, 0.58), (0.95, 0.80, 0.30), 3.5)
def hecatoncheir(m, A, B):
    w = W(m)
    # kneeling base: knees, shins, hips
    for s in (-1, 1):
        w.ell(A, (s * 2.1, 1.1, 0.9), (1.3, 1.1, 1.9), rings=3, seg=8)
        w.ell(A, (s * 2.3, 0.8, 2.3), (0.9, 0.8, 0.9), rings=2, seg=7)
    w.ell(A, (0, 2.0, -0.4), (3.0, 1.7, 2.3), rings=4, seg=10)
    # waist, belly, belt
    w.ell(A, (0, 3.3, -0.1), (2.0, 1.5, 1.6), rings=3, seg=10)
    w.obox(B, (0, 2.9, -0.1), (0, 2.9, 0.1), 4.2, 0.5, 3.4, 0.6)
    w.ell(B, (0, 2.85, 1.4), (0.5, 0.45, 0.2), rings=2, seg=6)
    # barrel chest with pec masses and back
    w.ell(A, (0, 5.2, -0.1), (2.7, 2.1, 1.9), rings=4, seg=12)
    for s in (-1, 1):
        w.ell(A, (s * 1.25, 5.5, 1.0), (1.3, 1.0, 1.0), rings=3, seg=8)
        w.ell(B, (s * 1.2, 5.55, 1.95), (0.18, 0.18, 0.1), rings=2, seg=5)
    w.ell(A, (0, 4.2, 1.2), (1.2, 1.0, 0.7), rings=2, seg=8)
    # shoulder yoke, trapezius, pauldrons
    w.ell(A, (0, 6.9, -0.2), (3.7, 0.95, 1.5), rings=3, seg=12)
    w.limb(A, (0, 6.4, -0.1), (0, 7.5, 0.0), 1.5, 0.9, 8, caps=False)
    for s in (-1, 1):
        w.ell(A, (s * 3.2, 6.6, 0.0), (1.2, 0.95, 1.2), rings=3, seg=8)
        w.obox(B, (s * 2.6, 7.35, 0.0), (s * 3.9, 6.75, 0.0), 1.1, 0.22, 1.5, 0.22)
        for k in range(3):
            w.cone(B, (s * (2.9 + 0.45 * k), 7.1 - 0.2 * k, 0.0), (s * (3.0 + 0.5 * k), 7.9 - 0.25 * k, -0.1), 0.18, 4)
    # staggered rows of arms: (elbow offset, hand offset from elbow) per pose, x mirrored
    poses = (
        ((0.9, 0.0, 1.5), (0.3, 0.3, 1.5)),     # reach forward
        ((1.2, -0.7, 0.8), (0.3, -1.4, 0.9)),   # slammed down
        ((1.9, 0.3, 0.2), (1.7, 0.0, 0.6)),     # flung wide
        ((1.0, 0.2, 1.0), (-0.9, 0.5, 1.1)),    # guard across
        ((1.3, 1.0, 0.5), (0.5, 1.6, 0.3)),     # raised
    )
    rows = ((3.9, (1, 3, 2)), (5.2, (4, 0, 3)), (6.3, (2, 4, 0)))
    n = 0
    for r, (y, ps) in enumerate(rows):
        for s in (-1, 1):
            for k in range(3):
                pe, ph = poses[ps[(k + (r if s > 0 else 2 * r + 1)) % 3]]
                sh = (s * (2.3 + 0.25 * k + 0.2 * r), y + 0.3 * k, -0.4 + 0.7 * k)
                el = (sh[0] + s * pe[0] + 0.12 * _jit(n), sh[1] + pe[1], sh[2] + pe[2])
                hd = (el[0] + s * ph[0], el[1] + ph[1] + 0.1 * _jit(n, 3), el[2] + ph[2])
                w.ell(A, sh, 0.62, rings=2, seg=6)
                w.limb(A, sh, el, 0.62, 0.5, 6, caps=False)
                w.ell(A, el, 0.56, rings=2, seg=6)
                w.limb(A, el, hd, 0.5, 0.4, 6)
                w.ell(A, hd, (0.66, 0.55, 0.66), rings=2, seg=6)  # fist
                d = (hd[0] - el[0], hd[1] - el[1], hd[2] - el[2])
                L = math.sqrt(sum(c * c for c in d)) or 1.0
                kn = (hd[0] + d[0] / L * 0.4, hd[1] + d[1] / L * 0.4, hd[2] + d[2] / L * 0.4)
                w.ell(B, kn, (0.44, 0.26, 0.44), rings=2, seg=5)  # knuckle plate
                n += 1
    # central head, much larger, with golden crown
    head(w, A, B, (0, 8.7, 0.7), 1.45)
    w.obox(B, (0, 9.95, 0.3), (0, 10.0, 0.9), 2.0, 0.2, 1.5, 0.2)
    for k in (-1, 0, 1):
        w.cone(B, (k * 0.6, 10.0, 0.6), (k * 0.7, 10.9 - 0.2 * abs(k), 0.6), 0.2, 4)
    # head cluster: two rows of lesser heads fanned behind and beside
    cl = ((-1.9, 8.1, 0.1, 0.8), (1.9, 8.1, 0.1, 0.8), (-3.1, 7.9, -0.3, 0.7), (3.1, 7.9, -0.3, 0.7),
          (-1.1, 9.5, -0.6, 0.7), (1.1, 9.5, -0.6, 0.7), (-2.4, 9.2, -0.8, 0.6), (2.4, 9.2, -0.8, 0.6))
    for c in cl:
        head(w, A, B, (c[0], c[1], c[2]), c[3])
        w.limb(A, (c[0] * 0.6, 7.0, -0.2), (c[0], c[1] - c[3] * 0.7, c[2]), 0.55, 0.4, 5, caps=False)
    _ground(m)
