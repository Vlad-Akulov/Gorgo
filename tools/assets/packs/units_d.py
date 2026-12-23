"""Units D (Thebes, the Sown Men): sprout, skeleton warrior, slinger, small shieldbearer,
bone war beast, dragon-tooth giant, Cadmus, bone ballista, bone ram, drum carrier, corpse pile."""
import math

from registry import asset

PI = math.pi
TH = ((0.40, 0.50, 0.26), (0.84, 0.81, 0.68))  # sickly green, bone


# ---- local helpers (builders face +Z, y up) -----------------------------------

def hexa(m, mat, p):
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    tris = []
    for a, b, c, d in faces:
        tris += [(p[a], p[b], p[c]), (p[a], p[c], p[d])]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def tbox(m, mat, y0, y1, w0, d0, w1, d1, cx=0.0, cz0=0.0, cz1=0.0):
    p = []
    for xi in (-1, 1):
        for yi in (0, 1):
            for zi in (-1, 1):
                w, d, y, cz = (w0, d0, y0, cz0) if yi == 0 else (w1, d1, y1, cz1)
                p.append((cx + xi * w, y, cz + zi * d))
    hexa(m, mat, p)


def tube(m, mat, p0, p1, r0, r1=None, seg=6):
    r1 = r0 if r1 is None else r1
    d = [p1[i] - p0[i] for i in range(3)]
    L = math.sqrt(sum(x * x for x in d)) or 1e-6
    d = [x / L for x in d]
    ref = (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0)
    u = [d[1] * ref[2] - d[2] * ref[1], d[2] * ref[0] - d[0] * ref[2], d[0] * ref[1] - d[1] * ref[0]]
    ul = math.sqrt(sum(x * x for x in u))
    u = [x / ul for x in u]
    v = [d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0]]
    ring = lambda c, r: [tuple(c[k] + r * (math.cos(2 * PI * i / seg) * u[k] + math.sin(2 * PI * i / seg) * v[k]) for k in range(3)) for i in range(seg)]
    b, t = ring(p0, r0), ring(p1, r1)
    tris = []
    for i in range(seg):
        j = (i + 1) % seg
        tris.append((b[i], t[i], b[j]))
        if r1 > 1e-6:
            tris.append((b[j], t[i], t[j]))
            tris.append((tuple(p1), t[j], t[i]))
        tris.append((tuple(p0), b[i], b[j]))
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def spike(m, mat, base, tip, r, seg=4):
    tube(m, mat, base, tip, r, 0.0, seg)


def scale(m, k):
    for mat, ts in m.tris.items():
        m.tris[mat] = [tuple((v[0] * k, v[1] * k, v[2] * k) for v in t) for t in ts]


def place(m, fn, dx=0.0, dz=0.0, ry=0.0, dy=0.0):
    """Run fn() then move/turn the triangles it added (reuse a figure helper several times)."""
    before = {k: len(v) for k, v in m.tris.items()}
    fn()
    c, s = math.cos(ry), math.sin(ry)
    mv = lambda v: (v[0] * c + v[2] * s + dx, v[1] + dy, -v[0] * s + v[2] * c + dz)
    for k, ts in m.tris.items():
        n = before.get(k, 0)
        m.tris[k] = ts[:n] + [tuple(mv(v) for v in t) for t in ts[n:]]


def skull(m, A, B, pos, s=1.0, tusks=False, horns=False):
    x, y, z = pos
    m.sphere(B, (x, y, z), 0.12 * s, 3, 7, squash=0.95)
    tbox(m, B, y - 0.13 * s, y - 0.05 * s, 0.06 * s, 0.05 * s, 0.085 * s, 0.09 * s, x, z + 0.07 * s, z + 0.06 * s)  # jaw
    for sx in (-1, 1):  # dark sockets
        m.box(A, (x + 0.052 * s * sx, y - 0.01 * s, z + 0.11 * s), (0.06 * s, 0.06 * s, 0.035 * s), y0=False)
        if horns:
            spike(m, B, (x + 0.1 * s * sx, y + 0.06 * s, z), (x + 0.2 * s * sx, y + 0.22 * s, z - 0.03 * s), 0.035 * s)
    m.box(A, (x, y - 0.1 * s, z + 0.11 * s), (0.06 * s, 0.02 * s, 0.03 * s), y0=False)
    if tusks:
        for sx in (-1, 1):
            spike(m, B, (x + 0.05 * s * sx, y - 0.12 * s, z + 0.1 * s), (x + 0.07 * s * sx, y - 0.02 * s, z + 0.2 * s), 0.02 * s)


def ribcage(m, A, B, y0=1.0, y1=1.5, w=0.2, n=4, d=0.12):
    tube(m, B, (0, y0 - 0.05, -0.02), (0, y1 + 0.05, -0.04), 0.035, 0.03)  # spine
    for i in range(n):
        y = y0 + (y1 - y0) * (i + 0.5) / n
        k = 1 - 0.18 * abs(i - (n - 1) * 0.4) / n
        tbox(m, B, y - 0.02, y + 0.02, w * k, d, w * k, d, 0, 0.0, 0.0)
    m.box(B, (0, y0 + 0.02, d), (0.05, y1 - y0 - 0.04, 0.03))  # sternum
    tbox(m, A, y0 - 0.02, y0 + 0.1, w * 0.9, d * 0.9, w * 0.9, d * 0.9)  # dark gut / rag band


def limbs(m, mat, sh, hand, ys=1.45, r=0.052, bend=(0, -0.08, -0.05)):
    for s, h in zip((-1, 1), hand):
        if h is None:
            continue
        S = (sh * s, ys, 0)
        E = tuple((S[i] + h[i]) / 2 + bend[i] for i in range(3))
        tube(m, mat, S, E, r * 1.15, r, 5)
        tube(m, mat, E, h, r, r * 0.8, 5)
        m.sphere(mat, E, r * 1.2, 2, 5)
        m.sphere(mat, h, r * 1.4, 2, 5)


def skeleton(m, A, B, hands=((-0.3, 0.95, 0.15), (0.3, 0.95, 0.15)), stride=0.0, rag=True,
             helm=False, sk_s=1.0, hunch=0.0):
    """Eerie bone figure ~1.8 m. A green rags, B bone. stride shifts the legs fore/aft."""
    for s in (-1, 1):
        z = stride * s
        hip, knee, ank = (0.1 * s, 0.92, 0), (0.11 * s, 0.5, 0.05 + z * 0.5), (0.1 * s, 0.07, z)
        tube(m, B, hip, knee, 0.08, 0.065, 5)  # thick bones: thin ones vanish at throwing range
        tube(m, B, knee, ank, 0.065, 0.05, 5)
        m.sphere(B, knee, 0.085, 2, 5)
        m.box(B, (0.1 * s, 0, z + 0.05), (0.14, 0.1, 0.28))
    tbox(m, B, 0.84, 1.0, 0.16, 0.09, 0.14, 0.08)  # pelvis
    ribcage(m, A, B, 1.0, 1.5)
    tbox(m, B, 1.46, 1.52, 0.27, 0.05, 0.27, 0.05, 0, hunch, hunch)  # shoulder bar
    for s in (-1, 1):
        m.sphere(B, (0.27 * s, 1.49, hunch), 0.05, 2, 5)
    tube(m, B, (0, 1.5, 0), (0, 1.6, 0.03 + hunch), 0.03, 0.03, 5)
    skull(m, A, B, (0, 1.73, 0.04 + hunch), sk_s * 1.4)  # a head big enough to read, and to aim at
    if rag:
        tbox(m, A, 0.66, 0.98, 0.2, 0.12, 0.17, 0.1)  # ragged loincloth
        tbox(m, A, 0.62, 0.74, 0.04, 0.14, 0.1, 0.13, 0, 0.0, 0.0)
    if helm:
        m.sphere(A, (0, 1.82, 0.04 + hunch), 0.185 * sk_s, 3, 8, squash=0.75)
    limbs(m, B, 0.27, hands)


def round_shield(m, A, B, pos, r=0.34, rot=(PI / 2, 0, 0)):
    m.cyl(B, pos, r, 0.04, 12, rot=rot)
    x, y, z = pos
    m.cyl(A, (x, y, z + 0.035), r * 0.85, 0.03, 12, rot=rot)
    m.sphere(B, (x, y, z + 0.08), 0.07, 2, 6)


def teeth_ring(m, B, cx, cz, y, r, n, h=0.18, rr=0.04, jit=0.0):
    for i in range(n):
        a = 2 * PI * i / n
        j = 1 + jit * math.sin(i * 2.3)
        spike(m, B, (cx + r * math.cos(a), y, cz + r * math.sin(a)),
              (cx + r * 0.9 * math.cos(a) * j, y + h * j, cz + r * 0.9 * math.sin(a) * j), rr)


# ---- units ---------------------------------------------------------------------

@asset("theban_sprout", "thebes", "Half-risen Sown Man: torso and reaching arm out of a soil mound; spawn stand-in",
       TH[0], TH[1], 0.8)
def theban_sprout(m, A, B):
    m.cyl(A, (0, 0, 0), 0.75, 0.3, 10, r_top=0.4)  # mound
    for i, (x, z, h) in enumerate(((0.5, 0.2, 0.3), (-0.45, 0.35, 0.22), (-0.2, -0.55, 0.28), (0.4, -0.45, 0.2), (0.0, 0.62, 0.25))):
        m.cyl(A, (x, 0.0, z), 0.2, h, 6, r_top=0.08)  # clods
    teeth_ring(m, B, 0, 0, 0.25, 0.6, 7, 0.28, 0.05, 0.4)  # dragon teeth sticking up
    # torso leans forward out of the soil
    tbox(m, B, 0.25, 0.8, 0.2, 0.12, 0.24, 0.13, 0, -0.04, 0.12)
    for i in range(3):
        y = 0.45 + 0.12 * i
        tbox(m, B, y, y + 0.03, 0.22, 0.05, 0.22, 0.05, 0, 0.14 + 0.02 * i, 0.14 + 0.02 * i)
    tbox(m, A, 0.25, 0.5, 0.21, 0.13, 0.2, 0.12, 0, 0.0, 0.0)  # soil caking the ribs
    skull(m, A, B, (0.03, 0.95, 0.3), 1.0)
    tube(m, B, (0, 0.8, 0.14), (0.02, 0.88, 0.26), 0.04, 0.035, 5)
    # right arm reaching skyward, left claws the ground
    tube(m, B, (0.25, 0.75, 0.1), (0.4, 1.0, 0.3), 0.04, 0.034, 5)
    tube(m, B, (0.4, 1.0, 0.3), (0.38, 1.4, 0.55), 0.034, 0.026, 5)
    for k in (-1, 0, 1):
        spike(m, B, (0.38, 1.4, 0.55), (0.38 + 0.05 * k, 1.58, 0.65), 0.012, 4)
    tube(m, B, (-0.25, 0.7, 0.1), (-0.45, 0.45, 0.4), 0.04, 0.034, 5)
    tube(m, B, (-0.45, 0.45, 0.4), (-0.5, 0.28, 0.65), 0.034, 0.028, 5)
    m.sphere(A, (-0.5, 0.3, 0.7), 0.1, 2, 6)


@asset("theban_skeleton_warrior", "thebes", "Sown skeleton warrior with notched sword and cracked round shield",
       TH[0], TH[1], 0.5)
def theban_skeleton_warrior(m, A, B):
    skeleton(m, A, B, hands=((-0.35, 1.05, 0.25), (0.33, 1.4, 0.3)), stride=0.1, helm=True)
    tube(m, B, (0.33, 1.4, 0.3), (0.33, 1.1, 0.3), 0.02, 0.02, 4)
    m.box(B, (0.33, 1.38, 0.3), (0.2, 0.035, 0.05), y0=False)  # guard
    tbox(m, B, 1.4, 2.15, 0.035, 0.012, 0.012, 0.01, 0.33, 0.3, 0.3)  # notched blade
    tbox(m, A, 1.7, 1.8, 0.005, 0.02, 0.03, 0.02, 0.33, 0.3, 0.3)
    round_shield(m, A, B, (-0.38, 1.05, 0.3), 0.36)
    for i in range(3):
        spike(m, B, (-0.2 - i * 0.08, 1.3 - i * 0.12, 0.34), (-0.1 - i * 0.08, 1.3 - i * 0.12, 0.44), 0.02)
    tbox(m, A, 1.45, 1.6, 0.27, 0.08, 0.2, 0.08, 0, -0.1, -0.12)  # ragged cape
    tbox(m, A, 0.7, 1.45, 0.17, 0.02, 0.27, 0.02, 0, -0.14, -0.1)


@asset("theban_bone_slinger", "thebes", "Sown slinger whirling a sling, pouch of dragon teeth at the hip",
       TH[0], TH[1], 0.45)
def theban_bone_slinger(m, A, B):
    skeleton(m, A, B, hands=((-0.3, 0.95, 0.3), (0.45, 2.0, 0.1)), stride=0.14, hunch=0.04)
    # sling: cord up to a whirling pouch
    tube(m, A, (0.45, 2.0, 0.1), (0.42, 2.45, 0.4), 0.012, 0.012, 4)
    tube(m, A, (0.42, 2.45, 0.4), (0.15, 2.55, 0.5), 0.012, 0.012, 4)
    m.box(A, (0.42, 2.45, 0.4), (0.12, 0.05, 0.1), y0=False)
    m.sphere(B, (0.42, 2.5, 0.4), 0.05, 2, 5)
    # pouch of teeth on a strap
    tbox(m, A, 0.58, 0.9, 0.09, 0.06, 0.11, 0.07, -0.26, 0.04, 0.04)
    for i in range(3):
        spike(m, B, (-0.3 + 0.06 * (i - 1), 0.88, 0.06), (-0.3 + 0.08 * (i - 1), 1.02, 0.06), 0.025)
    tbox(m, A, 0.95, 1.5, 0.02, 0.13, 0.025, 0.13, 0.0, 0.0, 0.0)  # bandolier strap
    m.cyl(A, (0, 1.84, 0.04), 0.19, 0.07, 8, r_top=0.13)  # headband cap


@asset("theban_hoplite_shieldbearer_small", "thebes", "Cheap shieldbearer: big bone-rimmed shield held forward, short spear",
       TH[0], TH[1], 0.55)
def theban_hoplite_shieldbearer_small(m, A, B):
    skeleton(m, A, B, hands=((-0.35, 1.2, 0.5), (0.32, 1.25, 0.3)), stride=0.1, helm=True, sk_s=1.0)
    # tower shield: tapered slab in front
    tbox(m, B, 0.2, 1.55, 0.36, 0.04, 0.4, 0.04, -0.15, 0.55, 0.55)
    tbox(m, A, 0.28, 1.47, 0.3, 0.06, 0.34, 0.06, -0.15, 0.55, 0.55)
    m.box(B, (-0.15, 0.2, 0.61), (0.07, 1.3, 0.04))  # central rib
    m.sphere(B, (-0.15, 0.9, 0.64), 0.08, 2, 6)
    for s in (-1, 1):
        spike(m, B, (-0.15 + 0.34 * s, 1.5, 0.58), (-0.15 + 0.4 * s, 1.68, 0.58), 0.03)
    tube(m, B, (0.32, 1.0, -0.3), (0.32, 1.25, 1.1), 0.022, 0.02, 5)
    spike(m, B, (0.32, 1.25, 1.1), (0.32, 1.28, 1.45), 0.05)


@asset("theban_bone_war_beast", "thebes", "Four-legged boar-hound of bone, tusked skull, spined back",
       TH[0], TH[1], 0.9)
def theban_bone_war_beast(m, A, B):
    # legs
    for sx in (-1, 1):
        for z, fw in ((0.5, 1), (-0.45, -1)):
            hip = (0.17 * sx, 0.8, z)
            knee = (0.19 * sx, 0.45, z - 0.1 * fw)
            paw = (0.18 * sx, 0.0, z + 0.04 * fw)
            tube(m, B, hip, knee, 0.06, 0.04, 5)
            tube(m, B, knee, (paw[0], 0.07, paw[2]), 0.04, 0.03, 5)
            m.box(B, (paw[0], 0, paw[2] + 0.06), (0.1, 0.06, 0.2))
    # barrel body: spine + ribs
    tube(m, B, (0, 0.95, -0.7), (0, 1.0, 0.6), 0.05, 0.05, 5)
    for i in range(6):
        z = -0.4 + 0.18 * i
        k = 1 - 0.12 * abs(i - 2.5)
        tbox(m, B, 0.55, 1.0, 0.2 * k, 0.03, 0.04, 0.03, 0, z, z)
    tbox(m, A, 0.62, 0.9, 0.2, 0.55, 0.16, 0.5, 0, 0.0, 0.0)  # sinew / hide wrap
    tbox(m, B, 0.65, 0.95, 0.19, 0.12, 0.17, 0.1, 0, -0.65, -0.65)
    # ridge spines
    for i in range(7):
        z = -0.6 + 0.19 * i
        spike(m, B, (0, 1.0, z), (0, 1.22 - 0.02 * abs(i - 3), z - 0.05), 0.045)
    # tail
    tube(m, B, (0, 0.9, -0.75), (0, 0.85, -1.05), 0.04, 0.02, 5)
    spike(m, B, (0, 0.85, -1.05), (0, 0.65, -1.25), 0.03)
    # neck + big boar skull
    tbox(m, B, 0.8, 1.15, 0.1, 0.1, 0.1, 0.1, 0, 0.6, 0.78)
    skull(m, A, B, (0, 1.0, 0.95), 1.8)
    tbox(m, B, 0.8, 0.95, 0.09, 0.2, 0.07, 0.24, 0, 1.15, 1.2)  # snout
    for sx in (-1, 1):
        tube(m, B, (0.1 * sx, 0.85, 1.3), (0.16 * sx, 1.1, 1.45), 0.035, 0.0, 4)  # tusks
        spike(m, B, (0.14 * sx, 1.12, 0.88), (0.22 * sx, 1.4, 0.8), 0.04)  # horns


@asset("theban_dragon_tooth_giant", "thebes", "Rare 5 m giant of root and bone: root legs, dragon-tooth tusks and back spikes",
       TH[0], TH[1], 1.7)
def theban_dragon_tooth_giant(m, A, B):
    # root legs: thick tapered roots splaying into the ground
    for i, a in enumerate((0.3, 1.5, 2.6, 3.7, 4.9, 5.7)):
        r = 1.0 + 0.2 * (i % 2)
        top = (0.45 * math.cos(a), 2.3, 0.4 * math.sin(a))
        mid = (r * 0.7 * math.cos(a + 0.2), 1.1, r * 0.7 * math.sin(a + 0.2))
        foot = (r * 1.15 * math.cos(a + 0.1), 0.0, r * 1.15 * math.sin(a + 0.1))
        tube(m, A, top, mid, 0.34, 0.26, 6)
        tube(m, A, mid, (foot[0], 0.14, foot[2]), 0.26, 0.12, 6)
    m.cyl(A, (0, 0, 0), 1.25, 0.35, 10, r_top=0.7)  # root-tangle base
    for i in range(5):
        a = 0.8 + i * 1.3
        tube(m, A, (0.9 * math.cos(a), 0.2, 0.9 * math.sin(a)), (1.7 * math.cos(a), 0.1, 1.7 * math.sin(a)), 0.14, 0.05, 5)
    # hip/trunk
    tbox(m, A, 2.1, 3.0, 0.8, 0.6, 0.95, 0.65)
    tbox(m, A, 2.9, 3.9, 0.95, 0.65, 1.2, 0.7, 0, 0.0, 0.05)  # chest
    ribs_y = (3.1, 3.4, 3.7)
    for y in ribs_y:  # bone ribs over chest
        tbox(m, B, y, y + 0.12, 1.22, 0.1, 1.22, 0.1, 0, 0.72, 0.72)
    m.box(B, (0, 2.95, 0.7), (0.2, 1.0, 0.1))
    # shoulders and arms of bound root
    for s in (-1, 1):
        m.sphere(A, (1.3 * s, 3.75, 0), 0.5, 3, 7)
        tube(m, A, (1.3 * s, 3.75, 0), (1.6 * s, 2.6, 0.5), 0.4, 0.34, 6)
        tube(m, A, (1.6 * s, 2.6, 0.5), (1.5 * s, 1.5, 1.1), 0.34, 0.3, 6)
        m.sphere(B, (1.5 * s, 1.4, 1.15), 0.38, 3, 7)  # knuckle mass
        for k in (-1, 0, 1):
            spike(m, B, (1.5 * s + 0.15 * k, 1.2, 1.4), (1.5 * s + 0.2 * k, 0.75, 1.65), 0.09)
        for k in range(3):  # shoulder dragon teeth
            spike(m, B, (1.3 * s + 0.2 * (k - 1), 4.1, 0), (1.4 * s + 0.3 * (k - 1), 4.8 + 0.1 * k, -0.1), 0.12)
    # back spikes
    for k in range(5):
        spike(m, B, (0.5 * (k - 2), 3.9 - 0.15 * abs(k - 2), -0.6), (0.6 * (k - 2), 4.7 - 0.1 * abs(k - 2), -1.1), 0.12)
    # head: huge skull with tusks and horns
    tbox(m, A, 3.9, 4.15, 0.35, 0.3, 0.3, 0.3, 0, 0.1, 0.15)
    skull(m, A, B, (0, 4.5, 0.3), 3.8, tusks=True, horns=True)
    for sx in (-1, 1):
        spike(m, B, (0.35 * sx, 4.3, 0.9), (0.45 * sx, 3.7, 1.2), 0.07)
    tbox(m, A, 3.95, 4.05, 0.32, 0.26, 0.38, 0.3, 0, 0.55, 0.6)  # mouth shadow


@asset("theban_cadmus_hero", "thebes", "Cadmus, the dragon-slayer king: cloak, serpent-staff, cracked bone crown",
       TH[0], TH[1], 0.65)
def theban_cadmus_hero(m, A, B):
    skeleton(m, A, B, hands=((-0.34, 1.05, 0.25), (0.36, 1.1, 0.3)), stride=0.06, rag=False)
    # kingly armour: green cuirass and kilt over the bones
    tbox(m, A, 0.62, 1.05, 0.22, 0.14, 0.2, 0.13)
    tbox(m, A, 1.0, 1.5, 0.2, 0.13, 0.28, 0.16)
    for x in (-0.15, -0.05, 0.05, 0.15):
        m.box(B, (x, 0.72, 0.15), (0.07, 0.22, 0.02))
    for s in (-1, 1):
        m.sphere(A, (0.3 * s, 1.5, 0), 0.1, 2, 6)
    m.box(B, (0, 1.2, 0.17), (0.12, 0.12, 0.03), y0=False)  # chest medallion
    # long cloak and collar of dragon teeth
    tbox(m, A, 0.2, 1.52, 0.2, 0.03, 0.36, 0.03, 0, -0.3, -0.18)
    tbox(m, B, 1.45, 1.55, 0.36, 0.07, 0.36, 0.07, 0, -0.17, -0.17)
    for k in range(5):
        spike(m, B, (0.2 * (k - 2), 1.5, 0.12), (0.22 * (k - 2), 1.38, 0.2), 0.03)
    # cracked crown: ring with spikes, one broken gap and a crack
    ring = [(0.13 * math.cos(2 * PI * i / 8), 0.13 * math.sin(2 * PI * i / 8)) for i in range(8)]
    for i, (x, z) in enumerate(ring):
        if i == 5:
            spike(m, B, (x, 1.8, z + 0.04), (x * 0.9, 1.87, z + 0.04), 0.03)  # snapped stub
            continue
        spike(m, B, (x, 1.8, z + 0.04), (x * 1.1, 1.8 + 0.14 + 0.04 * (i % 2), z * 1.1 + 0.04), 0.035)
    m.cyl(B, (0, 1.77, 0.04), 0.14, 0.06, 8)
    m.box(A, (0.09, 1.8, 0.17), (0.015, 0.07, 0.015), y0=False)  # crack
    # serpent staff: staff with a coiled snake
    tube(m, B, (0.36, 0, 0.3), (0.36, 2.35, 0.3), 0.03, 0.026, 5)
    for i in range(5):
        a0, a1 = i * PI * 0.9, (i + 1) * PI * 0.9
        y0, y1 = 1.2 + 0.2 * i, 1.4 + 0.2 * i
        tube(m, A, (0.36 + 0.08 * math.cos(a0), y0, 0.3 + 0.08 * math.sin(a0)),
             (0.36 + 0.08 * math.cos(a1), y1, 0.3 + 0.08 * math.sin(a1)), 0.032, 0.032, 5)
    tube(m, A, (0.36, 2.2, 0.3), (0.36, 2.5, 0.3), 0.04, 0.03, 5)
    m.sphere(A, (0.36, 2.56, 0.33), 0.065, 2, 6)  # serpent head
    spike(m, B, (0.34, 2.54, 0.38), (0.34, 2.5, 0.47), 0.015)
    spike(m, B, (0.38, 2.54, 0.38), (0.38, 2.5, 0.47), 0.015)
    # sword at hip and shield-less bearing
    tbox(m, B, 0.35, 0.95, 0.025, 0.01, 0.03, 0.01, -0.3, 0.02, 0.02)


@asset("theban_bone_ballista", "thebes", "Bone siege ballista on a wheeled bone frame, rope-and-sinew string",
       TH[0], TH[1], 1.5)
def theban_bone_ballista(m, A, B):
    # wheels
    for s in (-1, 1):
        m.cyl(B, (1.06 * s, 0.55, -0.1), 0.55, 0.12, 10, rot=(0, 0, PI / 2 * s))
        m.cyl(A, (0.99 * s, 0.55, -0.1), 0.4, 0.1, 10, rot=(0, 0, PI / 2 * s))
        tube(m, B, (-1.0, 0.55, -0.1), (1.0, 0.55, -0.1), 0.07, 0.07, 6)  # axle
    # base beam and stand
    tbox(m, B, 0.55, 0.75, 0.3, 1.5, 0.28, 1.5, 0, -0.1, -0.1)
    tbox(m, B, 0.75, 1.0, 0.4, 0.5, 0.4, 0.5, 0, -0.2, -0.2)
    # slider rail with a skull-like bone bow mount
    tbox(m, B, 1.0, 1.15, 0.1, 1.45, 0.1, 1.45, 0, 0.1, 0.1)
    # twin torsion bow arms (ribs) in green
    for s in (-1, 1):
        tube(m, B, (0.2 * s, 1.1, 0.7), (1.2 * s, 1.3, 0.55), 0.08, 0.05, 6)
        tube(m, B, (1.2 * s, 1.3, 0.55), (1.4 * s, 1.45, 0.3), 0.05, 0.03, 5)
        m.cyl(A, (0.35 * s, 1.0, 0.75), 0.2, 0.3, 7)  # sinew coil
        tube(m, A, (1.4 * s, 1.45, 0.3), (0.0, 1.15, -0.55), 0.02, 0.02, 4)  # string
    # bolt: a bone spear-length
    tube(m, B, (0, 1.2, -0.55), (0, 1.25, 1.5), 0.04, 0.035, 5)
    spike(m, B, (0, 1.25, 1.5), (0, 1.27, 2.0), 0.1, 5)
    # crank and cradle
    m.cyl(A, (0, 1.15, -1.0), 0.12, 0.2, 6, rot=(0, 0, PI / 2))
    tube(m, B, (0.1, 1.15, -1.0), (0.1, 1.45, -1.0), 0.03, 0.03, 4)
    # skull ornament on the front, tooth fence
    skull(m, A, B, (0, 1.45, 1.45), 1.6, tusks=True)
    teeth_ring(m, B, 0, -0.1, 1.0, 0.22, 4, 0.25, 0.04)
    for s in (-1, 1):
        spike(m, B, (0.35 * s, 0.75, -1.5), (0.45 * s, 0.35, -1.9), 0.05)  # trail legs
        tube(m, B, (0.35 * s, 0.95, -1.4), (0.35 * s, 1.5, -1.3), 0.05, 0.04, 5)  # handle posts
    tube(m, B, (-0.35, 1.5, -1.3), (0.35, 1.5, -1.3), 0.04, 0.04, 5)


@asset("theban_bone_ram_siege", "thebes", "Battering ram of a bone-capped log carried on ropes by two sown bearers",
       TH[0], TH[1], 1.6)
def theban_bone_ram_siege(m, A, B):
    Y = 1.15
    tube(m, A, (0, Y, -1.8), (0, Y, 1.4), 0.26, 0.26, 8)
    for z in (-1.4, -0.4, 0.3, 1.0):
        tube(m, B, (0, Y, z - 0.04), (0, Y, z + 0.04), 0.3, 0.3, 8)  # bone bands
    tube(m, B, (0, Y, 1.4), (0, Y, 1.75), 0.3, 0.34, 8)
    skull(m, A, B, (0, Y + 0.03, 1.95), 3.0, horns=True)
    for sx in (-1, 1):
        spike(m, B, (0.2 * sx, Y - 0.2, 1.9), (0.45 * sx, Y - 0.45, 2.4), 0.05)
    # slings and hand bars under the log, two bearers flanking it
    for z, sx in ((-0.9, -1), (0.7, 1)):
        tbox(m, B, Y - 0.38, Y - 0.34, 0.2, 0.04, 0.2, 0.04, 0.0, z, z)
        for s in (-1, 1):
            tube(m, A, (0.0, Y + 0.25, z), (0.18 * s, Y - 0.34, z), 0.02, 0.02, 4)
        h_in = (0.42 * sx * -1 * -1, 1.2, 0.1)
        hands = ((-0.42, 1.2, 0.1), (-0.3, 1.1, 0.1)) if sx == 1 else ((0.3, 1.1, 0.1), (0.42, 1.2, 0.1))
        place(m, lambda hands=hands, sx=sx: skeleton(m, A, B, hands=hands, stride=0.15 * sx, hunch=0.05), 0.78 * sx, z)
    tbox(m, A, 0.0, 0.05, 0.6, 1.8, 0.5, 1.8, 0, 0.1, 0.1)  # muddy skid plate


@asset("theban_war_drum_carrier", "thebes", "Support unit: skeleton with a big war drum on its belly and a tooth-and-skull standard",
       TH[0], TH[1], 0.6)
def theban_war_drum_carrier(m, A, B):
    skeleton(m, A, B, hands=((-0.3, 1.25, 0.55), (0.32, 1.35, 0.55)), stride=0.08, rag=True, helm=True)
    # drum: barrel on the front, bone rims, skin face in A
    m.cyl(A, (0, 0.95, 0.34), 0.34, 0.5, 10, rot=(PI / 2, 0, 0))
    m.cyl(B, (0, 0.95, 0.31), 0.37, 0.06, 10, rot=(PI / 2, 0, 0))
    m.cyl(B, (0, 0.95, 0.8), 0.37, 0.06, 10, rot=(PI / 2, 0, 0))
    m.cyl(A, (0, 0.95, 0.84), 0.3, 0.03, 10, rot=(PI / 2, 0, 0))
    for i in range(6):  # lacing teeth around the barrel
        a = 2 * PI * (i + 0.5) / 6
        spike(m, B, (0.35 * math.cos(a), 0.95 + 0.35 * math.sin(a), 0.55), (0.45 * math.cos(a), 0.95 + 0.45 * math.sin(a), 0.55), 0.03)
    tbox(m, B, 1.45, 1.52, 0.2, 0.03, 0.2, 0.03, 0, 0.1, 0.35)  # strap
    # drumsticks (thigh bones)
    for x, y in ((-0.3, 1.25), (0.32, 1.35)):
        tube(m, B, (x, y, 0.55), (x * 0.5, y + 0.25, 0.85), 0.025, 0.02, 4)
        m.sphere(B, (x * 0.5, y + 0.27, 0.87), 0.05, 2, 5)
    # standard: pole on back with skull and green pennant
    tube(m, B, (0.0, 0.9, -0.2), (0.0, 2.0, -0.28), 0.03, 0.025, 5)
    skull(m, A, B, (0, 2.15, -0.28), 1.3)
    tbox(m, A, 1.6, 2.0, 0.015, 0.005, 0.32, 0.005, 0.0, -0.28, -0.28)
    spike(m, B, (0, 2.3, -0.28), (0, 2.5, -0.28), 0.03)
    for s in (-1, 1):
        spike(m, B, (0.1 * s, 2.2, -0.28), (0.3 * s, 2.45, -0.28), 0.03)


@asset("theban_corpse_pile_death_marker", "thebes", "Death-state prop: low mound of bones, skulls, rags and a snapped spear",
       TH[0], TH[1], 0.8)
def theban_corpse_pile_death_marker(m, A, B):
    m.cyl(A, (0, 0, 0), 0.8, 0.18, 9, r_top=0.5)  # rag-and-earth bed
    tbox(m, A, 0.0, 0.1, 0.7, 0.3, 0.55, 0.22, 0.05, 0.1, 0.1)
    tbox(m, A, 0.14, 0.3, 0.45, 0.25, 0.3, 0.18, -0.1, -0.05, -0.05)
    # skulls
    for i, (x, z, y) in enumerate(((0.35, 0.2, 0.18), (-0.3, 0.3, 0.2), (0.0, -0.4, 0.2), (-0.1, 0.0, 0.3))):
        skull(m, A, B, (x, y + 0.1, z), 0.8)
    # long bones criss-crossed
    for i in range(8):
        a = i * 2.4 + 0.5
        x, z = 0.4 * math.cos(a) * (0.4 + 0.1 * (i % 3)), 0.4 * math.sin(a)
        L = 0.35
        d = (math.cos(a + 1.2), 0.2, math.sin(a + 1.2))
        tube(m, B, (x - d[0] * L, 0.14 + 0.03 * i % 0.2, z - d[2] * L), (x + d[0] * L, 0.2 + 0.03 * (i % 3), z + d[2] * L), 0.025, 0.025, 4)
        m.sphere(B, (x + d[0] * L, 0.2 + 0.03 * (i % 3), z + d[2] * L), 0.04, 2, 5)
    # rib arch and a snapped spear
    for k in range(3):
        tube(m, B, (-0.2 + 0.12 * k, 0.15, 0.5), (-0.2 + 0.12 * k, 0.4 - 0.03 * k, 0.1), 0.02, 0.02, 4)
    tube(m, B, (0.45, 0.2, -0.3), (0.2, 0.45, 0.1), 0.02, 0.02, 4)
    spike(m, B, (0.2, 0.45, 0.1), (0.1, 0.5, 0.25), 0.04)
    teeth_ring(m, B, 0, 0, 0.1, 0.65, 6, 0.12, 0.035, 0.5)
