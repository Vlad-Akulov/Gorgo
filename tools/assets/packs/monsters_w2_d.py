"""Monsters W2 D: Typhon (hundred-headed world-boss) and Ladon (garden dragon). Neutral."""
import math

from registry import asset
from packs.monsters_b import W, _bez, _ground, _jit, _norm

NEUTRAL = "neutral"


def serpent_head(w, A, B, pos, d, sc=1.0, jaw=0.0):
    """Small snake/dragon head at pos looking along d. Eyes + fangs in accent B."""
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


def neck(w, A, B, base, tip, bend, r0, r1, d_end, sc=1.0, seg=5, jaw=0.0):
    c = (base[0] + (tip[0] - base[0]) / 2 + bend[0], base[1] + (tip[1] - base[1]) / 2 + bend[1],
         base[2] + (tip[2] - base[2]) / 2 + bend[2])
    pts = [_bez(base, c, tip, t / 3) for t in range(4)]
    w.chain(A, pts, r0, r1, seg)
    serpent_head(w, A, B, tip, d_end, sc, jaw)


def coil(w, A, pts, r0, r1, seg=6):
    w.chain(A, pts, r0, r1, seg, ball=True)


@asset("typhon", NEUTRAL, "World-boss: colossal man-torso with a hundred serpent heads, great wings, coiled snake body",
       (0.30, 0.34, 0.24), (0.95, 0.55, 0.10), 8.0)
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
    # serpent heads fanning from the shoulders
    n = 14
    for i in range(n):
        s = -1 if i % 2 == 0 else 1
        k = i // 2
        fan = (k + 0.5) / (n / 2)  # 0..1
        a = 0.35 + fan * 1.25  # angle off vertical
        L = 4.0 + 2.4 * _jit(i, 3) + 1.0 * fan
        base = (s * (1.3 + 1.2 * fan), 11.3 + 0.3 * math.cos(i), -0.2 + 0.3 * _jit(i, 1))
        tip = (base[0] + s * L * math.sin(a), base[1] + L * math.cos(a) * 0.9 - 0.3, 0.6 + 2.2 * _jit(i, 5) + 0.8 * fan)
        d = (s * 0.5, -0.1 + 0.2 * _jit(i, 7), 1.0)
        bend = (s * 0.5, 1.6 + 0.5 * _jit(i, 9), 0.4)
        neck(w, A, B, base, tip, bend, 0.55, 0.38, d, 1.9 + 0.3 * _jit(i, 2), 5, jaw=0.5 * (i % 3))
    _ground(m)


@asset("ladon", NEUTRAL, "Hundred-headed dragon coiled around the Hesperides apple tree, golden apples in its branches",
       (0.26, 0.40, 0.22), (0.92, 0.72, 0.15), 3.2)
def ladon(m, A, B):
    w = W(m)
    # tree trunk
    w.limb(A, (0, 0, 0), (0, 4.6, 0), 0.62, 0.38, 8)
    for s in (-1, 1):
        w.limb(A, (0, 0, 0), (s * 0.9, 0.0, 0.3), 0.5, 0.2, 5)
    # branches and leaf clumps
    for i in range(5):
        a = i * 1.26 + 0.3
        tip = (1.7 * math.cos(a), 5.0 + 0.3 * _jit(i), 1.7 * math.sin(a))
        w.chain(A, [(0, 4.4, 0), (tip[0] * 0.5, 4.8, tip[2] * 0.5), tip], 0.17, 0.08, 4)
        w.ell(A, (tip[0] * 1.05, tip[1] + 0.2, tip[2] * 1.05), (0.8, 0.3, 0.8), rings=2, seg=6)
    w.ell(A, (0, 5.5, 0), (1.0, 0.5, 1.0), rings=2, seg=7)
    # golden apples
    for i in range(7):
        a = i * 0.9 + 0.6
        r = 1.9 + 0.3 * _jit(i, 4)
        w.ell(B, (r * math.cos(a), 4.3 + 0.3 * (i % 3), r * math.sin(a)), 0.3, rings=2, seg=5)
    # body spiral up the trunk
    pts = []
    N = 12
    for i in range(N + 1):
        t = i / N
        ang = 0.5 + t * 2 * math.pi * 2.0
        r = 1.15 - 0.15 * t + 0.0
        pts.append((r * math.cos(ang), 0.45 + 2.6 * t, r * math.sin(ang)))
    w.chain(A, pts, 0.5, 0.36, 6, ball=True)
    # tail on the ground curling out
    w.chain(A, [pts[0], (2.0, 0.35, 1.0), (2.9, 0.25, -0.3), (2.4, 0.12, -1.6)], 0.5, 0.06, 6)
    # belly ridge spikes along coil
    for i in range(1, N, 2):
        p = pts[i]
        w.cone(B, (p[0] * 1.0, p[1] + 0.35, p[2] * 1.0), (p[0] * 1.25, p[1] + 0.75, p[2] * 1.25), 0.1, 3)
    # heads: main one forward, rest radiating around the crown
    top = pts[-1]
    n = 12
    for i in range(n):
        a = i * 2 * math.pi / n + 0.2
        if i == 0:
            a = math.pi / 2  # faces +Z
            tip = (0.0, 3.0, 2.6)
            sc = 2.3
        else:
            rr = 1.7 + 0.5 * _jit(i, 2)
            tip = (rr * math.cos(a), 3.0 + 0.8 * _jit(i, 6), rr * math.sin(a))
            sc = 1.5
        base = (top[0], top[1] - 0.1, top[2])
        out = (math.cos(a), 0, math.sin(a))
        bend = (out[0] * 0.2, 0.9, out[2] * 0.2)
        d = (out[0], -0.15, out[2]) if i else (0, -0.1, 1)
        neck(w, A, B, base, tip, bend, 0.34 if i else 0.5, 0.24 if i else 0.36, d, sc, 5, jaw=0.6 if i == 0 else 0.2 * (i % 3))
    _ground(m)
