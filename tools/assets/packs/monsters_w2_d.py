"""Monsters W2 D: Typhon (hundred-headed world-boss) and Ladon (garden dragon). Neutral."""
import math

from registry import asset
from packs.monsters_b import W, _bez, _ground, _jit, _norm

NEUTRAL = "neutral"


def serpent_head(w, A, B, pos, d, sc=1.0, jaw=0.0, swap=False):
    """Small snake/dragon head at pos looking along d. Eyes + fangs in accent B."""
    if swap:
        A, B = B, A  # head in accent, eyes/fangs in primary
    d = _norm(d)
    yaw = math.atan2(d[0], d[2])
    pitch = -math.asin(max(-1, min(1, d[1])))
    h = W(w.m, w.p(pos), w.yaw + yaw, w.sc * sc, pitch)
    h.ell(A, (0, 0, 0.1), (0.3, 0.24, 0.42), rings=3, seg=6)
    h.obox(A, (0, -0.02, 0.4), (0, -0.04, 0.95), 0.4, 0.28, 0.2, 0.16)
    h.obox(A, (0, -0.16, 0.3), (0, -0.18 - 0.3 * jaw, 0.85), 0.28, 0.08, 0.14, 0.06)
    for s in (-1, 1):
        h.cone(B, (s * 0.2, 0.14, 0.3), (s * 0.34, 0.1, 0.42), 0.08, 3)  # eye
        h.cone(B, (s * 0.08, -0.1, 0.85), (s * 0.08, -0.5, 0.88), 0.045, 3)  # fang
        h.cone(B, (s * 0.15, 0.18, -0.05), (s * 0.2, 0.3, -0.5), 0.07, 3)  # frill spike


def neck(w, A, B, base, tip, bend, r0, r1, d_end, sc=1.0, seg=5, jaw=0.0, swap=False):
    c = (base[0] + (tip[0] - base[0]) / 2 + bend[0], base[1] + (tip[1] - base[1]) / 2 + bend[1],
         base[2] + (tip[2] - base[2]) / 2 + bend[2])
    pts = [_bez(base, c, tip, t / 3) for t in range(4)]
    w.chain(B if swap else A, pts, r0, r1, seg)
    serpent_head(w, A, B, tip, d_end, sc, jaw, swap)


def coil(w, A, pts, r0, r1, seg=6):
    w.chain(A, pts, r0, r1, seg, ball=True)


@asset("typhon", NEUTRAL, "World-boss: colossal man-torso with a hundred serpent heads, great wings, coiled snake body",
       (0.17, 0.15, 0.24), (0.98, 0.85, 0.25), 8.0)
def typhon(m, A, B):
    w = W(m)
    # coiled lower body: spiral up from a wide base
    pts = []
    N = 14
    for i in range(N + 1):
        t = i / N
        a = -0.6 + t * 2 * math.pi * 1.55
        r = 6.2 - 4.0 * t
        pts.append((r * math.cos(a), 0.9 + 2.9 * t + 0.35 * math.sin(i * 1.7), r * math.sin(a)))
    w.chain(A, pts, 1.35, 1.9, 5, ball=True)
    # tail tip trailing out front-left
    w.chain(A, [pts[0], (5.0, 0.6, 3.9), (7.0, 0.35, 2.6), (7.4, 0.25, 0.6)], 1.2, 0.12, 6)
    # back coils into the torso hip
    w.chain(A, [pts[-1], (0.8, 4.8, 0.6), (0, 6.2, 0.2), (0, 7.2, 0)], 1.9, 1.6, 7)
    # belly scale band
    w.ell(B, (0, 5.6, 1.35), (1.4, 0.2, 0.3), rings=2, seg=6)
    # torso
    w.ell(A, (0, 8.2, 0), (2.6, 1.8, 1.8), rings=3, seg=8)
    w.ell(A, (0, 10.2, 0.05), (3.4, 1.7, 2.0), rings=3, seg=8)
    w.ell(B, (0, 10.3, 1.5), (1.2, 0.35, 0.3), rings=2, seg=6)  # chest plate
    # human head
    w.limb(A, (0, 11.4, 0), (0, 12.0, 0.1), 0.6, 0.5, 6)
    w.ell(A, (0, 12.7, 0.15), (0.95, 1.05, 0.95), rings=3, seg=8)
    for s in (-1, 1):
        w.ell(B, (s * 0.36, 12.85, 1.0), (0.22, 0.12, 0.1), rings=2, seg=5)
    w.cone(B, (0, 13.6, 0.1), (0, 15.3, -0.2), 0.45, 5)  # crown flame
    for s in (-1, 1):
        w.cone(B, (s * 0.6, 13.4, 0.1), (s * 1.1, 14.9, -0.1), 0.3, 4)
    w.ell(A, (0, 11.9, 0.9), (0.7, 0.55, 0.5), rings=2, seg=6)  # beard
    # arms outstretched
    for s in (-1, 1):
        w.ell(A, (s * 3.4, 10.9, 0), (1.2, 1.0, 1.0), rings=2, seg=6)
        w.chain(A, [(s * 3.8, 10.6, 0.1), (s * 5.2, 9.4, 0.8), (s * 6.8, 9.8, 2.0)], 0.9, 0.6, 6, ball=True)
        w.ell(A, (s * 7.0, 9.8, 2.3), (0.7, 0.6, 0.7), rings=2, seg=6)
        # huge wings
        base = (s * 1.8, 10.8, -1.3)
        w.chain(A, [base, (s * 5.5, 14.5, -2.0), (s * 9.0, 15.8, -2.3)], 0.5, 0.3, 5)
        tips = [(s * 9.2, 15.4, -2.4), (s * 9.6, 11.6, -2.6), (s * 7.6, 8.0, -2.6), (s * 4.6, 6.2, -2.2)]
        mem = []
        for a_, b_ in zip(tips, tips[1:]):
            mem.append((base, a_, b_))
            mem.append((base, b_, a_))
        w.put(A, mem)
        for t_ in tips[1:]:
            w.limb(B, base, t_, 0.14, 0.05, 3, caps=False)
        w.cone(B, (s * 9.0, 15.8, -2.3), (s * 9.8, 17.0, -2.0), 0.3, 4)
    # serpent heads on long arched necks, fanned in a wide arc (two rows)
    n = 20
    for i in range(n):
        row = i % 2
        k = i // 2
        f = (k + 0.5) / (n / 2)  # 0..1 across the arc
        ang = (-1.0 + 2.0 * f) * 1.35  # sweep from left to right, off vertical
        s_ = 1 if ang >= 0 else -1
        R = 7.0 + 2.2 * row + 0.6 * _jit(i, 3)
        base = (math.sin(ang) * 1.4, 11.4, -0.3)
        tip = (math.sin(ang) * R, 11.6 + math.cos(ang) * R * 0.95 + 1.2 * row - 1.5 * abs(math.sin(ang)),
               1.0 + 2.6 * row + 2.4 * (1 - abs(f - 0.5) * 2) + 0.5 * _jit(i, 5))
        d = (math.sin(ang) * 0.35, -0.35, 1.0)
        bend = (math.sin(ang) * 1.0, 3.5 + 0.8 * row, -1.0)
        neck(w, A, B, base, tip, bend, 0.5, 0.32, d, 2.0 + 0.3 * row, 5, jaw=0.5 * (i % 3), swap=True)
    _ground(m)


@asset("ladon", NEUTRAL, "Hundred-headed dragon coiled around the Hesperides apple tree, golden apples in its branches",
       (0.10, 0.28, 0.10), (1.0, 0.78, 0.12), 3.2)
def ladon(m, A, B):
    w = W(m)
    # tree trunk
    w.limb(A, (0, 0, 0), (0, 4.6, 0), 0.62, 0.38, 8)
    for s in (-1, 1):
        w.limb(A, (0, 0, 0), (s * 0.9, 0.0, 0.3), 0.5, 0.2, 5)
    # thin canopy high above so the dragon shows
    for i in range(5):
        a = i * 1.26 + 0.3
        tip = (2.0 * math.cos(a), 6.3 + 0.3 * _jit(i), 2.0 * math.sin(a))
        w.chain(A, [(0, 4.6, 0), (tip[0] * 0.5, 5.6, tip[2] * 0.5), tip], 0.14, 0.07, 4)
        w.ell(A, (tip[0] * 1.05, tip[1] + 0.15, tip[2] * 1.05), (0.7, 0.18, 0.7), rings=2, seg=6)
    w.ell(A, (0, 6.7, 0), (0.9, 0.25, 0.9), rings=2, seg=6)
    # dragon body (accent gold): wide coil round the trunk
    pts = []
    N = 14
    for i in range(N + 1):
        t = i / N
        ang = 0.5 + t * 2 * math.pi * 2.0
        r = 1.35 - 0.2 * t
        pts.append((r * math.cos(ang), 0.55 + 2.9 * t, r * math.sin(ang)))
    w.chain(B, pts, 0.62, 0.45, 6, ball=True)
    w.chain(B, [pts[0], (2.2, 0.45, 1.0), (3.2, 0.3, -0.3), (2.7, 0.12, -1.8)], 0.62, 0.07, 6)
    for i in range(1, N, 2):  # dark dorsal spikes
        p = pts[i]
        w.cone(A, (p[0] * 1.0, p[1] + 0.45, p[2] * 1.0), (p[0] * 1.3, p[1] + 0.95, p[2] * 1.3), 0.12, 3)
    # heads fanned outward from the top of the coil
    top = pts[-1]
    n = 10
    for i in range(n):
        a = i * 2 * math.pi / n + 0.2
        if i == 0:
            a = math.pi / 2
            tip = (0.0, 3.4, 3.4)
            sc = 2.6
        else:
            rr = 2.6 + 0.6 * _jit(i, 2)
            tip = (rr * math.cos(a), 3.6 + 1.0 * _jit(i, 6), rr * math.sin(a))
            sc = 1.8
        base = (top[0], top[1] - 0.1, top[2])
        out = (math.cos(a), 0, math.sin(a))
        bend = (out[0] * 0.3, 1.3, out[2] * 0.3)
        d = (out[0], -0.15, out[2]) if i else (0, -0.1, 1)
        neck(w, A, B, base, tip, bend, 0.4 if i else 0.55, 0.28 if i else 0.4, d, sc, 5,
             jaw=0.6 if i == 0 else 0.2 * (i % 3), swap=True)
    _ground(m)
