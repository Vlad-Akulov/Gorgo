"""Neutral wandering monsters, set B: scylla and charybdis."""
import math

from registry import *  # noqa: F401,F403
from registry import asset


def _dir(tilt, az):
    return (math.sin(tilt) * math.sin(az), math.cos(tilt), math.sin(tilt) * math.cos(az))


@asset("scylla", "neutral", "Sea-cliff monster: six snarling dog-headed necks on a rocky serpentine body",
       (0.40, 0.38, 0.36), (0.30, 0.45, 0.42), 3.0)
def scylla(m, A, B):
    # rocky cliff body: chunky stacked slabs, uneven
    m.cyl(A, (0, 0, 0), 3.0, 1.3, 6, r_top=2.4)
    m.cyl(A, (0.2, 1.2, -0.1), 2.3, 1.2, 5, r_top=1.4, rot=(0, 0.3, 0))
    m.box(A, (-1.9, 0, 0.9), (1.4, 2.2, 1.2), rot=(0, 0.5, 0))
    m.box(A, (1.8, 0, -1.2), (1.3, 1.7, 1.5), rot=(0, -0.4, 0))
    m.box(A, (0.8, 0, 2.4), (1.0, 1.0, 1.0), rot=(0, 0.8, 0))
    # serpentine tail coiling at the back (accent scales)
    m.sphere(B, (0, 0.8, -2.6), 0.9, squash=0.8)
    m.sphere(B, (1.1, 0.7, -3.3), 0.65, squash=0.8)
    m.cyl(B, (-1.3, 0.8, -3.0), 0.5, 1.4, 5, r_top=0.0, rot=(1.3, 0.9, 0))
    # six necks
    base_y = 2.6
    for i in range(6):
        az = 2 * math.pi * i / 6 + 0.25 * (i % 2)
        r0 = 0.9 + 0.2 * (i % 3)
        px, pz = r0 * math.sin(az), r0 * math.cos(az)
        t1 = 0.25 + 0.1 * (i % 3)
        L1 = 2.6 + 0.4 * (i % 2)
        d1 = _dir(t1, az)
        m.cyl(B, (px, base_y - 0.2, pz), 0.5, L1, 4, r_top=0.36, rot=(t1, az, 0))
        jx, jy, jz = px + d1[0] * L1, base_y - 0.2 + d1[1] * L1, pz + d1[2] * L1
        m.sphere(B, (jx, jy, jz), 0.38, rings=2, seg=5)
        t2 = 0.9 + 0.35 * ((i + 1) % 3)
        az2 = az + (0.35 if i % 2 else -0.35)
        L2 = 1.7 + 0.2 * (i % 3)
        d2 = _dir(t2, az2)
        m.cyl(B, (jx, jy, jz), 0.36, L2, 4, r_top=0.3, rot=(t2, az2, 0))
        hx, hy, hz = jx + d2[0] * L2, jy + d2[1] * L2, jz + d2[2] * L2
        # head: skull, snout, jaw, teeth, ears
        m.sphere(B, (hx, hy, hz), 0.42, rings=2, seg=5)
        ts = 1.75  # snout points outward and slightly down
        m.box(B, (hx, hy - 0.1, hz), (0.34, 0.7, 0.3), rot=(ts, az2, 0), y0=True)
        sd = _dir(ts, az2)
        sx, sy, sz = hx + sd[0] * 0.7, hy - 0.1 + sd[1] * 0.7, hz + sd[2] * 0.7
        m.box(A, (hx, hy - 0.3, hz), (0.28, 0.6, 0.22), rot=(ts + 0.5, az2, 0))  # open lower jaw
        for s in (-1, 1):
            ox, oz = math.cos(az2) * 0.1 * s, -math.sin(az2) * 0.1 * s
            m.cyl(A, (sx + ox, sy - 0.05, sz + oz), 0.05, 0.2, 3, r_top=0.0, rot=(math.pi, 0, 0))
            m.cyl(B, (hx + ox * 3, hy + 0.3, hz + oz * 3), 0.1, 0.35, 3, r_top=0.0, rot=(-0.4, az2, 0))
    # crowning rock spikes
    for k in range(4):
        a = k * 1.57 + 0.4
        m.cyl(A, (1.9 * math.sin(a), 1.0, 1.9 * math.cos(a)), 0.4, 1.4, 4, r_top=0.0)


@asset("charybdis", "neutral", "Whirlpool maw: ring of jagged teeth around a sunken dark vortex",
       (0.12, 0.22, 0.30), (0.78, 0.80, 0.74), 6.0)
def charybdis(m, A, B):
    # stepped concentric discs, outer high, inner sunk; offset and rotated for a spiral feel
    steps = [(6.0, 0.55), (5.0, 0.45), (4.0, 0.35), (3.0, 0.25), (2.0, 0.15), (1.0, 0.08)]
    for i, (r, h) in enumerate(steps):
        mat = A if i % 2 == 0 else B
        m.cyl(mat, (0.12 * math.cos(i * 1.1), 0, 0.12 * math.sin(i * 1.1)), r, h, 10, rot=(0, i * 0.35, 0))
    # dark vortex centre
    m.cyl(A, (0, 0, 0), 0.9, 0.12, 8)
    # spiral arms: boxes sweeping around the rim of each step
    for i, (r, h) in enumerate(steps[1:5]):
        rr = r - 0.4
        for k in range(3):
            a = i * 0.9 + k * 0.7
            m.box(B if i % 2 == 0 else A, (rr * math.cos(a), h, rr * math.sin(a)),
                  (1.0, 0.1, 0.25), rot=(0, -a - 0.5, 0))
    # ring of jagged teeth leaning inward
    n = 16
    for k in range(n):
        a = 2 * math.pi * k / n
        r = 5.2 + 0.3 * (k % 2)
        h = 0.95 + 0.25 * (k % 3)
        # lean inward: tilt about the tangent axis toward centre
        tilt = 0.35 + 0.1 * (k % 2)
        az = math.atan2(-math.cos(a), -math.sin(a))
        m.cyl(B, (r * math.cos(a), 0.3, r * math.sin(a)), 0.38, h, 5, r_top=0.0, rot=(tilt, az, 0))
    # small outer fangs between the big ones
    for k in range(n):
        a = 2 * math.pi * (k + 0.5) / n
        m.cyl(A, (5.7 * math.cos(a), 0.2, 5.7 * math.sin(a)), 0.22, 0.7, 4, r_top=0.0)
