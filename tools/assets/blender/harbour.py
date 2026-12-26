"""The port: a stone quay, one long crooked timber dock on piles with ships moored along it, a stoa for the goods, a
crane, cargo and nets, a handful of shacks and a lighthouse at the harbour mouth.
    python tools/assets/blender/harbour.py            # writes assets/models/harbour_port.glb

Everything is laid out in the game's own axes, about the point where the shore meets the port: x along the coast,
y up, z out to sea (negative z is land). What stands on the land and blocks walking is listed again, as boxes, in
GameMap::add_port_blocks (game/src/map.cpp), and the dock's line in GameMap::on_dock there and Landmarks.DOCK_PATH
(client/scripts/landmarks.gd), which is what a click on it goes by: move one, move the other.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403

R = random.Random(11)

STONE, STONE_D, STONE_L = (0.72, 0.68, 0.60), (0.55, 0.52, 0.47), (0.83, 0.79, 0.69)
MARBLE = (0.90, 0.87, 0.80)
WOOD, WOOD_D, WOOD_L = (0.55, 0.37, 0.21), (0.34, 0.22, 0.13), (0.69, 0.50, 0.29)
TILE, TILE_D = (0.74, 0.33, 0.20), (0.58, 0.24, 0.15)
PLASTER, OCHRE, BLUE = (0.90, 0.82, 0.66), (0.72, 0.28, 0.17), (0.18, 0.36, 0.55)
CLAY, CLAY_D, BLACK = (0.76, 0.43, 0.24), (0.55, 0.28, 0.16), (0.14, 0.10, 0.09)
ROPE, SACK, NET = (0.72, 0.60, 0.38), (0.78, 0.66, 0.44), (0.42, 0.36, 0.28)
SAIL, SAIL_R = (0.93, 0.88, 0.74), (0.66, 0.20, 0.16)
BRONZE, ROCK = (0.62, 0.45, 0.20), (0.45, 0.43, 0.40)

verts, faces, cols = [], [], []  # the one mesh everything but the flames goes into


def at(x, y, z):
    """Game axes to Blender's (Z up, Y forward); the exporter turns them back."""
    return V((x, -z, y))


def shade(c, amount=0.06):
    k = 1.0 + R.uniform(-amount, amount)
    return tuple(min(1.0, max(0.0, v * k)) for v in c)


def add(points, polys, color):
    base = len(verts)
    verts.extend(points)
    cols.extend([color] * len(points))
    seen = set()
    for f in polys:
        face = [base + i for i in f]
        if frozenset(f) in seen:  # the back of a flat sheet needs its own points, or export() drops it as a double
            face = list(range(len(verts), len(verts) + len(f)))
            verts.extend(points[i] for i in f)
            cols.extend([color] * len(f))
        seen.add(frozenset(f))
        faces.append(face)


def block(x, y, z, sx, sy, sz, color, yaw=0.0, bevel=0.06, tilt=0.0, jitter=0.012):
    """A dressed block with its edges knocked off, centred at (x, y, z)."""
    bm = bmesh.new()
    b = min(bevel, sx * 0.3, sy * 0.3, sz * 0.3)
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    for ix in (-1, 1):
        for iy in (-1, 1):
            for iz in (-1, 1):
                for axis in range(3):
                    p = [ix * (hx - b), iy * (hy - b), iz * (hz - b)]
                    p[axis] = (ix, iy, iz)[axis] * (hx, hy, hz)[axis]
                    bm.verts.new([p[i] + R.uniform(-jitter, jitter) for i in range(3)])
    bmesh.ops.convex_hull(bm, input=bm.verts)
    bm.verts.index_update()
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    rot = Matrix.Rotation(yaw, 3, "Y") @ Matrix.Rotation(tilt, 3, "Z")
    pts = []
    for v in bm.verts:
        p = rot @ v.co
        pts.append(at(x + p.x, y + p.y, z + p.z))
    # game -> Blender is a proper rotation, so the winding holds
    add(pts, [[v.index for v in f.verts] for f in bm.faces], color)
    bm.free()


def tube(path, radii, color, sides=8, caps=True, flat=1.0, wide=None):
    """A round bar along `path` (game axes), its radius running through `radii`. `flat` squashes it; `wide` is the way it
    stays full width."""
    path = [V(p) for p in path]
    n = len(path)
    pts = []
    side = None if wide is None else V(wide)
    for i, p in enumerate(path):
        d = (path[min(i + 1, n - 1)] - path[max(i - 1, 0)]).normalized()
        if side is None:
            side = d.orthogonal().normalized()
        side = (side - d * side.dot(d)).normalized()
        up = d.cross(side)
        r = radii[0] if len(radii) == 1 else radii[min(i, len(radii) - 1)]
        for k in range(sides):
            a = 2 * math.pi * k / sides
            q = p + side * (math.cos(a) * r) + up * (math.sin(a) * r * flat)
            pts.append(at(*q))
    polys = []
    for i in range(n - 1):
        for k in range(sides):
            a, b = i * sides + k, i * sides + (k + 1) % sides
            polys.append([a, b, b + sides, a + sides])
    if caps:
        polys.append([k for k in range(sides)][::-1])
        polys.append([(n - 1) * sides + k for k in range(sides)])
    add(pts, polys, color)


def lathe(x, y, z, profile, color, sides=14, tilt=0.0, yaw=0.0, bands=None):
    """A turned shape: `profile` is [(radius, height)] from the foot up. `bands` colours single rings."""
    rot = Matrix.Rotation(yaw, 3, "Y") @ Matrix.Rotation(tilt, 3, "Z")
    for i in range(len(profile) - 1):
        pts = []
        for r, h in (profile[i], profile[i + 1]):
            for k in range(sides):
                a = 2 * math.pi * k / sides
                p = rot @ V((math.cos(a) * r, h, -math.sin(a) * r))
                pts.append(at(x + p.x, y + p.y, z + p.z))
        c = (bands or {}).get(i, color)
        add(pts, [[k, (k + 1) % sides, sides + (k + 1) % sides, sides + k] for k in range(sides)], c)


def lump(x, y, z, sx, sy, sz, color, rough=0.25, sub=3, seed=0):
    """A rock or a filled sack: a ball pushed about by noise."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    bm.verts.index_update()
    pts = []
    for v in bm.verts:
        k = 1.0 + rough * noise.noise(v.co * 1.7 + V((seed * 3.1, 0, 0)))
        pts.append(at(x + v.co.x * sx * k, y + v.co.z * sy * k, z - v.co.y * sz * k))
    add(pts, [[v.index for v in f.verts] for f in bm.faces], color)
    bm.free()


def rope(a, b, sag, color=ROPE, r=0.035, steps=9):
    a, b = V(a), V(b)
    path = [a.lerp(b, i / steps) - V((0, sag * 4 * (i / steps) * (1 - i / steps), 0)) for i in range(steps + 1)]
    tube(path, [r], color, sides=5, caps=False)


def coil(x, y, z, r=0.42):
    path = []
    for i in range(70):
        t = i / 70
        a = t * 2 * math.pi * 4
        path.append((x + math.cos(a) * r * (1 - 0.35 * t), y + 0.04 + 0.12 * t, z + math.sin(a) * r * (1 - 0.35 * t)))
    tube(path, [0.045], shade(ROPE), sides=5)


# ---- the quay ----------------------------------------------------------------------------------------------------

def quay():
    # three courses of ashlar dropping into the water, their joints staggered
    for row, (y, z) in enumerate(((-1.25, 0.55), (-0.65, 0.45), (-0.08, 0.35))):
        x = -18.0 - (row % 2) * 0.5
        while x < 18.0:
            w = R.uniform(1.1, 2.0)
            w = min(w, 18.4 - x)
            block(x + w / 2, y, z, w - 0.05, 0.58, 1.15, shade(STONE if row else STONE_D, 0.1), bevel=0.09)
            x += w
    # the coping the ships tie to
    x = -18.2
    while x < 18.0:
        w = R.uniform(1.3, 2.2)
        block(x + w / 2, 0.26 + R.uniform(-0.02, 0.02), 0.45 + R.uniform(-0.22, 0.22), w - 0.06, 0.16, 1.5,
              shade(STONE_L, 0.09), yaw=R.uniform(-0.06, 0.06), bevel=0.05)
        x += w
    # paving of the landing, laid flush enough to walk on
    for iz, z in enumerate((-0.85, -1.85, -2.75)):
        x = -9.0 + (iz % 2) * 0.45
        while x < 8.6:
            w = R.uniform(0.8, 1.35)
            block(x + w / 2, 0.02 + R.uniform(-0.008, 0.008), z, w - 0.08, 0.1, 0.9 if iz == 2 else 0.98,
                  shade(STONE if R.random() < 0.6 else STONE_L, 0.08), bevel=0.035)
            x += w
    for x in (-15.5, -13.0, -8.0, -3.6, 3.6, 8.6, 13.0, 16.0):  # mooring stones
        lathe(x, 0.33, 0.6, [(0.0, 0), (0.24, 0.0), (0.16, 0.14), (0.15, 0.42), (0.26, 0.5), (0.2, 0.62), (0.0, 0.66)],
              shade(STONE_D), sides=10)


# ---- the dock ----------------------------------------------------------------------------------------------------

DOCK = ((2.0, 0.6), (1.0, 7.0), (-3.0, 12.5), (-9.0, 15.5))  # (x, z), from the quay out to the head
DOCK_W = 2.7


def dock_at(d):
    """The point `d` metres along the dock and its heading (a yaw: 0 is straight out to sea), bends rounded off."""
    p = [V((x, 0, z)) for x, z in DOCK]
    p = [p[0] * 2 - p[1]] + p + [p[-1] * 2 - p[-2]]
    line = []
    for i in range(1, len(p) - 2):
        for k in range(24):
            t = k / 24
            line.append(0.5 * (2 * p[i] + (p[i + 1] - p[i - 1]) * t + (2 * p[i - 1] - 5 * p[i] + 4 * p[i + 1] - p[i + 2]) * t * t
                               + (3 * p[i] - p[i - 1] - 3 * p[i + 1] + p[i + 2]) * t ** 3))
    line.append(p[-2])
    gone = 0.0
    for a, b in zip(line, line[1:]):
        step = (b - a).length
        if gone + step >= d or b is line[-1]:
            q = a.lerp(b, max(0.0, min(1.0, (d - gone) / step)))
            return q.x, q.z, math.atan2(b.x - a.x, b.z - a.z)
        gone += step


def dock_length():
    return sum((V((b[0], 0, b[1])) - V((a[0], 0, a[1]))).length for a, b in zip(DOCK, DOCK[1:]))


def beside(d, off):
    """A spot `off` metres to one side of the dock, `d` metres along it (positive: toward +x at the root)."""
    x, z, yaw = dock_at(d)
    return x + math.cos(yaw) * off, z - math.sin(yaw) * off, yaw


def dock():
    length = dock_length()
    d = 0.1
    while d < length:  # deck planks, none quite square
        w = R.uniform(0.36, 0.46)
        x, z, yaw = beside(d + w / 2, R.uniform(-0.09, 0.09))
        block(x, 0.3 + R.uniform(-0.012, 0.012), z, DOCK_W + R.uniform(-0.2, 0.22), 0.1, w - 0.04,
              shade(WOOD if R.random() < 0.7 else WOOD_L, 0.14), yaw=yaw + R.uniform(-0.035, 0.035), bevel=0.025)
        d += w
    for side in (-1, 1):
        rail = []
        for i in range(25):
            x, z, _ = beside(0.1 + (length - 0.1) * i / 24, side * DOCK_W * 0.42)
            rail.append((x, 0.17, z))
        tube(rail, [0.11], WOOD_D, sides=8)
        k = 0
        d = 0.9
        while d <= length:
            top = (0.85 if k % 2 == 0 else 0.45) + R.uniform(-0.07, 0.1)
            x, z, _ = beside(d, side * DOCK_W * 0.52)
            tube([(x + R.uniform(-0.14, 0.14), -1.8, z + R.uniform(-0.14, 0.14)), (x, top, z)], [0.18, 0.14], shade(WOOD_D, 0.15), sides=9)
            lathe(x, top, z, [(0.14, 0), (0.12, 0.06), (0.0, 0.09)], WOOD_L, sides=9)
            if k % 2 == 0:  # lashed round the head
                for h in (0.58, 0.66):
                    lathe(x, h, z, [(0.16, 0), (0.19, 0.035), (0.16, 0.07)], shade(ROPE), sides=9)
            k += 1
            d += R.uniform(1.6, 2.1)
    # the head: a few planks wider, for the lamp post
    x, z, yaw = dock_at(length)
    for i in range(5):
        px, pz = x + math.sin(yaw) * (i * 0.42), z + math.cos(yaw) * (i * 0.42)
        block(px, 0.3, pz, 4.0 + R.uniform(-0.2, 0.2), 0.1, 0.39, shade(WOOD, 0.14), yaw=yaw + R.uniform(-0.03, 0.03), bevel=0.025)
    for off in (-1.8, 1.8):
        px, pz = x + math.cos(yaw) * off + math.sin(yaw) * 1.6, z - math.sin(yaw) * off + math.cos(yaw) * 1.6
        tube([(px, -1.8, pz), (px, 1.0, pz)], [0.19, 0.15], shade(WOOD_D, 0.15), sides=9)
    px, pz = x + math.sin(yaw) * 1.5, z + math.cos(yaw) * 1.5
    tube([(px, 0.3, pz), (px, 2.3, pz)], [0.09, 0.07], WOOD_D, sides=7)
    lathe(px, 2.3, pz, [(0.0, 0), (0.22, 0.04), (0.18, 0.34), (0.3, 0.38), (0.0, 0.56)], BRONZE, sides=8)


# ---- ships -------------------------------------------------------------------------------------------------------

def hull(cx, cz, length, beam, depth, main, stripe, yaw=0.0, eye=True):
    """A round-bellied Greek ship, bow toward +z. Returns a function from ship coordinates to the harbour's."""
    rot = Matrix.Rotation(yaw, 3, "Y")

    def place(x, y, z):
        p = rot @ V((x, y, z))
        return V((cx + p.x, -0.45 + p.y, cz + p.z))

    def section(t):  # t from -1 (stern) to 1 (bow): half width, keel depth, sheer height
        k = max(0.0, 1.0 - abs(t) ** 2.6)
        return beam / 2 * k ** 0.6 + 0.03, -depth * 0.55 * k + 0.12 * (1 - k), depth * 0.45 + 0.75 * abs(t) ** 3 + (0.25 if t < 0 else 0) * abs(t) ** 2

    n, m = 22, 7
    colours = [WOOD_D, WOOD_D, main, shade(main, 0.08), main, stripe, WOOD_L]
    for side in (-1, 1):
        for j in range(m):  # one strake at a time, so each keeps its own colour
            pts = []
            for i in range(n + 1):
                t = -1 + 2 * i / n
                w, keel, sheer = section(t)
                for jj in (j, j + 1):
                    u = jj / m
                    y = keel + (sheer - keel) * u ** 1.35
                    x = side * w * math.sin(min(1.0, u * 1.15) * math.pi / 2) ** 0.75
                    pts.append(at(*place(x, y, t * length / 2)))
            polys = []
            for i in range(n):
                q = [2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2]
                polys.append(q if side < 0 else q[::-1])
                polys.append(q[::-1] if side < 0 else q)  # seen from inside too
            add(pts, polys, shade(colours[j], 0.04))
        rail = []
        for i in range(n + 1):
            t = -1 + 2 * i / n
            w, keel, sheer = section(t)
            rail.append(place(side * w, sheer + 0.03, t * length / 2))
        tube(rail, [0.07], WOOD_D, sides=7)
    for i in range(3, n - 2, 2):  # deck boards, set below the rail
        t = -1 + 2 * i / n
        w, keel, sheer = section(t)
        c = place(0, depth * 0.22, t * length / 2)
        block(c.x, c.y, c.z, w * 1.7, 0.07, length / n * 1.85, shade(WOOD_L, 0.15), yaw=yaw, bevel=0.02)
    # stem and stern posts curling up and back
    w, keel, sheer = section(1)
    tube([place(0, keel - 0.1, length / 2 - 0.5), place(0, 0.4, length / 2 + 0.05), place(0, sheer + 0.45, length / 2 + 0.12),
          place(0, sheer + 0.85, length / 2 - 0.15), place(0, sheer + 0.8, length / 2 - 0.45)], [0.16, 0.14, 0.11, 0.08, 0.04], WOOD_D)
    w, keel, sheer = section(-1)
    for dx in (-0.14, 0.0, 0.14):  # the fan at the stern
        tube([place(0, keel, -length / 2 + 0.4), place(dx * 0.5, sheer, -length / 2), place(dx * 2, sheer + 0.85, -length / 2 + 0.05),
              place(dx * 3, sheer + 1.05, -length / 2 + 0.55)], [0.12, 0.09, 0.06, 0.02], stripe if dx else WOOD_D, sides=7)
    tube([place(beam * 0.4, 0.9, -length / 2 + 1.0), place(beam * 0.62, -0.5, -length / 2 + 0.4)], [0.05, 0.05], WOOD_L, sides=6)
    lathe(*place(beam * 0.64, -0.75, -length / 2 + 0.32), [(0.02, 0), (0.2, 0.15), (0.04, 0.55)], WOOD_L, sides=6, yaw=yaw)
    if eye:
        for side in (-1, 1):
            w, keel, sheer = section(0.66)
            for r, c, out in ((0.24, MARBLE, 0.02), (0.11, BLACK, 0.05)):
                p = place(side * (w * 0.99 + out), sheer - 0.3, 0.66 * length / 2)
                lump(p.x, p.y, p.z, 0.04, r * 0.75, r * 1.2, c, rough=0.0, sub=2)
    return place


def mast_and_sail(place, height, spread, furled, color, stripe):
    foot, head = place(0, 0.1, 0.3), place(0, height, 0.3)
    tube([foot, head], [0.13, 0.08], WOOD_D)
    yl, yr = place(-spread / 2, height - 0.35, 0.3), place(spread / 2, height - 0.35, 0.3)
    tube([yl, yr], [0.07], WOOD, sides=7)
    for end in (place(0, 0.9, 2.6), place(0, 0.9, -2.4)):
        rope(head, end, 0.1, r=0.022)
    for end in (yl, yr):
        rope(head, end, 0.05, r=0.018)
    if furled:  # gathered up under the yard in bunches
        for i in range(9):
            t = (i + 0.5) / 9
            p = yl.lerp(yr, t)
            lump(p.x, p.y - 0.2, p.z, spread / 17, 0.2, 0.18, shade(color, 0.05), rough=0.2, sub=2, seed=i)
            if i:
                q = yl.lerp(yr, i / 9)
                lathe(q.x, q.y - 0.3, q.z, [(0.1, 0), (0.12, 0.06), (0.09, 0.3)], ROPE, sides=7)
        return
    nx, ny = 10, 7
    drop = height - 1.5
    for i in range(nx):  # a bellied sail, in stripes
        pts = []
        for j in range(ny + 1):
            v = j / ny
            for ii in (i, i + 1):
                u = ii / nx
                top = yl.lerp(yr, u)
                belly = math.sin(u * math.pi) * math.sin(v * math.pi * 0.85) * 0.7
                pts.append(at(top.x, top.y - drop * v + 0.18 * math.sin(u * math.pi) * v, top.z + belly))
        polys = []
        for j in range(ny):
            q = [2 * j, 2 * j + 1, 2 * j + 3, 2 * j + 2]
            polys += [q, q[::-1]]
        add(pts, polys, stripe if i in (2, 7) else shade(color, 0.03))
    for u in (0.0, 1.0):
        rope(yl.lerp(yr, u) - V((0, drop, 0)), place((u - 0.5) * 1.2, 0.8, -1.2), 0.05, r=0.02)


def ships():
    big = hull(5.0, 7.3, 9.0, 3.0, 1.9, WOOD, OCHRE, yaw=-0.34)
    mast_and_sail(big, 5.6, 4.6, True, SAIL, SAIL_R)
    for i in range(4):
        p = big(R.uniform(-0.5, 0.5), 0.45, -2.2 + i * 0.55)
        amphora(p.x, p.y, p.z, 0.8)
    other = hull(-6.3, 9.3, 7.6, 2.6, 1.7, (0.45, 0.30, 0.19), BLUE, yaw=1.88)
    mast_and_sail(other, 4.8, 3.8, False, SAIL, BLUE)
    for i in range(3):
        p = other(R.uniform(-0.4, 0.4), 0.55, 1.2 + i * 0.6)
        sack(p.x, p.y, p.z, 0.8)
    skiffs = []
    for x, z, yaw, col, trim in ((-2.6, 4.6, 0.55, WOOD_L, BLUE), (13.6, 3.3, -0.7, (0.5, 0.36, 0.24), OCHRE)):
        skiff = hull(x, z, 4.2, 1.5, 0.9, col, trim, yaw=yaw, eye=False)
        for side in (-1, 1):
            a = skiff(side * 0.2, 0.55, 0.2)
            tube([a, skiff(side * 1.7, -0.05, -0.5)], [0.04], WOOD_D, sides=6)
            b = skiff(side * 1.75, -0.07, -0.52)
            block(b.x, b.y, b.z, 0.5, 0.05, 0.18, WOOD, yaw=side * 0.6 + yaw, bevel=0.015)
        skiffs.append(skiff)

    def post(d, off):
        x, z, _ = beside(d, off)
        return (x, 0.75, z)

    rope(post(4.0, 1.35), big(-0.8, 0.9, -3.0), 0.3)
    rope(post(9.5, 1.35), big(-0.6, 1.0, 3.2), 0.25)
    near = beside(14.0, -1.35)
    rope((near[0], 0.75, near[1]), other(0.7, 0.9, 2.8), 0.3)
    near = beside(17.5, -1.35)
    rope((near[0], 0.75, near[1]), other(0.7, 0.9, -2.8), 0.25)
    rope(post(2.6, -1.35), skiffs[0](0.0, 0.7, -1.7), 0.25)
    rope((13.0, 0.75, 0.6), skiffs[1](0.0, 0.7, -1.7), 0.25)


# ---- cargo -------------------------------------------------------------------------------------------------------

def amphora(x, y, z, s=1.0, tilt=0.0, yaw=0.0):
    prof = [(0.04, 0), (0.1, 0.06), (0.26, 0.34), (0.33, 0.62), (0.3, 0.82), (0.16, 0.98), (0.1, 1.08), (0.1, 1.2), (0.16, 1.26), (0.0, 1.25)]
    c = shade(CLAY, 0.14)
    lathe(x, y, z, [(r * s, h * s) for r, h in prof], c, sides=12, tilt=tilt, yaw=yaw, bands={3: BLACK} if R.random() < 0.5 else {4: CLAY_D})
    rot = Matrix.Rotation(yaw, 3, "Y") @ Matrix.Rotation(tilt, 3, "Z")
    for side in (-1, 1):
        path = [V((x, y, z)) + rot @ V((side * px * s, py * s, 0)) for px, py in ((0.1, 1.18), (0.27, 1.14), (0.31, 0.98), (0.26, 0.84))]
        tube(path, [0.035 * s], c, sides=6)
    if tilt == 0.0:  # a ring stand: on its pointed foot alone it looks to hover
        lathe(x, y, z, [(0.24 * s, 0), (0.27 * s, 0.04 * s), (0.21 * s, 0.2 * s), (0.12 * s, 0.2 * s)], WOOD_D, sides=12)


def sack(x, y, z, s=1.0):
    c = shade(SACK, 0.1)
    lump(x, y + 0.34 * s, z, 0.34 * s, 0.4 * s, 0.32 * s, c, rough=0.18, sub=3, seed=R.randrange(50))
    lathe(x, y + 0.68 * s, z, [(0.14 * s, 0), (0.07 * s, 0.08 * s), (0.13 * s, 0.2 * s), (0.0, 0.17 * s)], c, sides=8)
    lathe(x, y + 0.73 * s, z, [(0.09 * s, 0), (0.1 * s, 0.03 * s), (0.08 * s, 0.06 * s)], ROPE, sides=8)


def crate(x, y, z, s, yaw):
    rot = Matrix.Rotation(yaw, 3, "Y")

    def put(dx, dy, dz, sx, sy, sz, c, tilt=0.0):
        p = rot @ V((dx * s, 0, dz * s))
        block(x + p.x, y + dy * s, z + p.z, sx * s, sy * s, sz * s, c, yaw=yaw, bevel=0.025, tilt=tilt)

    put(0, 0.5, 0, 0.9, 0.9, 0.9, shade(WOOD_D, 0.1))
    for face in (-1, 1):
        for k in range(4):
            put((k - 1.5) * 0.23, 0.5, face * 0.47, 0.21, 0.84, 0.06, shade(WOOD_L, 0.12))
            put(face * 0.47, 0.5, (k - 1.5) * 0.23, 0.06, 0.84, 0.21, shade(WOOD_L, 0.12))
        for dy in (0.08, 0.92):
            put(0, dy, face * 0.5, 1.02, 0.14, 0.07, shade(WOOD))
            put(face * 0.5, dy, 0, 0.07, 0.14, 1.02, shade(WOOD))
    for k in range(4):
        put((k - 1.5) * 0.23, 0.97, 0, 0.21, 0.06, 0.92, shade(WOOD_L, 0.12))


def cargo():
    for dx, dz in ((0, 0), (0.75, 0.15), (-0.7, 0.2), (0.35, 0.75), (-0.35, 0.8), (0.05, -0.7), (0.8, -0.6)):
        amphora(12.3 + dx, 0.0, -9.3 + dz, R.uniform(0.9, 1.1))
    amphora(11.3, 0.3, -8.4, 0.95, tilt=math.pi / 2 - 0.1, yaw=0.5)
    crate(10.3, 0, -10.5, 1.1, 0.15)
    crate(11.5, 0, -10.9, 0.95, -0.3)
    crate(10.6, 1.08, -10.6, 0.8, 0.5)
    for dx, dz in ((0, 0), (0.55, 0.3), (0.25, -0.35)):
        sack(10.1 + dx, 0, -9.4 + dz)
    coil(9.3, 0, -0.9)
    coil(-9.4, 0.3, 0.0, 0.34)
    amphora(-2.0 - 6.2, 0.34, 0.0, 0.8)
    for d, off in ((3.2, -0.7), (3.9, -0.85), (12.6, 0.75)):
        x, z, _ = beside(d, off)
        sack(x, 0.35, z, 0.75)
    for d, off, size in ((8.3, -0.75, 0.8), (16.6, 0.65, 0.9)):
        x, z, yaw = beside(d, off)
        crate(x, 0.35, z, size, yaw + 0.3)
    for d, off in ((15.0, -0.8), (15.6, -0.55), (10.4, -0.85)):
        x, z, _ = beside(d, off)
        amphora(x, 0.35, z, 0.75)


def net_frame():
    for z in (-9.9, -8.1):
        tube([(17.8, 0, z), (17.8, 2.0, z)], [0.1, 0.07], WOOD_D, sides=7)
    tube([(17.8, 1.95, -10.1), (17.8, 1.95, -7.9)], [0.06], WOOD, sides=7)
    n = 9
    for i in range(n + 1):
        z = -9.95 + 1.9 * i / n
        sway = math.sin(i * 1.7) * 0.06
        tube([(17.8, 1.95, z), (17.92 + sway, 1.2, z), (18.1 + sway, 0.45, z), (18.35, 0.05, z + sway)], [0.016], NET, sides=4, caps=False)
    for x, y in ((17.85, 1.6), (17.93, 1.2), (18.03, 0.8), (18.12, 0.45), (18.25, 0.2)):
        rope((x, y, -9.95), (x, y, -8.05), 0.07, NET, 0.016)
    for i in range(6):
        lump(18.13, 0.42 + R.uniform(-0.04, 0.04), -9.8 + i * 0.33, 0.07, 0.07, 0.07, CLAY_D, rough=0.0, sub=1)


def crane():
    base = V((8.0, 0.0, -1.8))
    tip = V((8.0, 4.9, 2.1))
    for x in (-0.7, 0.7):
        tube([base + V((x, 0, -0.3)), tip + V((x * 0.12, 0, 0))], [0.15, 0.1], WOOD)
    for t in (0.25, 0.5, 0.72):
        a = (base + V((-0.7, 0, -0.3))).lerp(tip, t)
        b = (base + V((0.7, 0, -0.3))).lerp(tip, t)
        tube([a, b], [0.06], WOOD_D, sides=6)
    block(8.0, 0.12, -2.1, 2.0, 0.24, 0.9, WOOD_D)
    post = V((8.0, 2.7, -2.7))
    tube([(8.0, 0.0, -2.7), post], [0.14, 0.1], WOOD_D)
    rope(tip, post, 0.08, r=0.04)
    lathe(8.0, tip.y - 0.3, tip.z + 0.05, [(0.0, 0), (0.22, 0.05), (0.14, 0.14), (0.22, 0.23), (0.0, 0.28)], WOOD_D, sides=10, tilt=math.pi / 2)
    hang = V((8.0, 1.9, 2.15))
    rope(tip, hang, 0.0, r=0.03)
    for d in ((-0.35, -0.6, 0), (0.35, -0.6, 0), (0, -0.6, 0.35), (0, -0.6, -0.35)):
        rope(hang, hang + V(d), 0.0, r=0.022, steps=2)
    block(8.0, 1.05, 2.15, 0.85, 0.55, 0.85, shade(STONE_L), bevel=0.08)
    # the windlass
    tube([(7.35, 0.8, -2.45), (8.65, 0.8, -2.45)], [0.2], WOOD, sides=10)
    for x in (7.3, 8.7):
        for k in range(4):
            a = k * math.pi / 4
            tube([(x, 0.8 + math.cos(a) * 0.5, -2.45 + math.sin(a) * 0.5), (x, 0.8 - math.cos(a) * 0.5, -2.45 - math.sin(a) * 0.5)], [0.035], WOOD_D, sides=5)


# ---- the stoa ----------------------------------------------------------------------------------------------------

def under_roof(corners, color):
    """A solid sheet under a slope's slats, so no roof is looked through from above."""
    add([at(*c) for c in corners], [[0, 1, 2, 3], [3, 2, 1, 0]], color)


def column(x, z, h):
    block(x, 0.33, z, 0.62, 0.14, 0.62, MARBLE, bevel=0.04)
    sides = 20
    rings = 6
    pts = []
    for j in range(rings + 1):
        t = j / rings
        r = 0.25 - 0.07 * t + 0.015 * math.sin(t * math.pi)
        for k in range(sides):
            a = 2 * math.pi * k / sides
            rr = r * (1.0 if k % 2 == 0 else 0.86)  # fluting
            pts.append(at(x + math.cos(a) * rr, 0.4 + h * t, z - math.sin(a) * rr))
    polys = []
    for j in range(rings):
        for k in range(sides):
            a, b = j * sides + k, j * sides + (k + 1) % sides
            polys.append([a, b, b + sides, a + sides])
    add(pts, polys, shade(MARBLE, 0.03))
    lathe(x, 0.4 + h, z, [(0.18, 0), (0.3, 0.12), (0.3, 0.14), (0.0, 0.14)], MARBLE, sides=14)
    block(x, 0.4 + h + 0.2, z, 0.66, 0.12, 0.66, MARBLE, bevel=0.03)


def stoa():
    x0, x1, zf, zb = -17.0, -9.0, -12.0, -8.0  # the open front faces the land (and the strategy camera)
    mid = (x0 + x1) / 2
    for i in range(8):  # two steps
        for k in range(4):
            block(x0 + 0.5 + i, 0.07, zf + 0.5 + k, 0.97, 0.14, 0.97, shade(STONE_L, 0.07), bevel=0.04)
    for i in range(7):  # the floor runs on past the columns' feet on every side
        block(x0 + 0.76 + i * 1.08, 0.2, (zf + zb) / 2 + 0.05, 1.05, 0.14, 3.8, shade(STONE, 0.07), bevel=0.04)
    h = 2.6
    for i in range(5):
        column(x0 + 0.65 + i * 1.675, zf + 0.65, h)
    y = 0.28
    row = 0
    while y < 0.4 + h:  # the back and end walls, plastered above a red dado
        c = OCHRE if y < 1.1 else PLASTER
        x = x0 + 0.3 - (row % 2) * 0.35
        while x < x1 - 0.3:
            w = min(R.uniform(0.7, 1.1), x1 - 0.3 - x)
            a = max(x, x0 + 0.3)
            if x + w - a > 0.15:
                block((a + x + w) / 2, y + 0.19, zb - 0.45, x + w - a - 0.02, 0.37, 0.4, shade(c, 0.05), bevel=0.04)
            x += w
        for sx in (x0 + 0.5, x1 - 0.5):
            z = zf + 1.6  # every course ends flush, the joints staggered behind
            step = 0.5 if row % 2 else 0.8
            while z < zb - 0.7:
                w = min(step, zb - 0.65 - z)
                block(sx, y + 0.19, z + w / 2, 0.4, 0.37, w - 0.02, shade(c, 0.05), bevel=0.04)
                z += w
                step = 0.8
        y += 0.38
        row += 1
    top = y + 0.1
    # a solid core inside the blocks, so the sky doesn't show through their joints or over the top course
    for lo, hi, c in ((0.27, 1.42, OCHRE), (1.42, top + 0.03, PLASTER)):
        dark = tuple(v * 0.7 for v in c)
        block(mid, (lo + hi) / 2, zb - 0.45, x1 - x0 - 0.68, hi - lo, 0.2, dark, bevel=0.0, jitter=0.0)
        for sx in (x0 + 0.5, x1 - 0.5):
            block(sx, (lo + hi) / 2, (zf + 1.66 + zb - 0.45) / 2, 0.2, hi - lo, zb - zf - 2.11, dark, bevel=0.0, jitter=0.0)
    for z in (zf + 0.65, zb - 0.45):  # architrave and its painted frieze
        block(mid, top + 0.14, z, x1 - x0 - 0.4, 0.3, 0.6, MARBLE, bevel=0.04)
        block(mid, top + 0.42, z, x1 - x0 - 0.45, 0.26, 0.55, MARBLE, bevel=0.02)
        for i in range(14):
            face = -0.29 if z < (zf + zb) / 2 else 0.29
            block(x0 + 0.55 + i * 0.53, top + 0.42, z + face, 0.2, 0.22, 0.05, BLUE, bevel=0.01)
    for sx in (x0 + 0.5, x1 - 0.5):
        block(sx, top + 0.3, (zf + zb) / 2 + 0.05, 0.5, 0.56, zb - zf - 1.2, MARBLE, bevel=0.04)  # up to the gable
    eave, ridge = top + 0.62, top + 1.75
    zm = (zf + zb) / 2 + 0.1
    for edge in (zf + 0.1, zb - 0.05):  # two slopes of overlapping tiles
        under_roof([(x0 + 0.12, eave, edge), (x1 - 0.12, eave, edge), (x1 - 0.12, ridge, zm), (x0 + 0.12, ridge, zm)], TILE_D)
        rows, across = 6, 26
        for i in range(across):
            x = x0 + 0.1 + (i + 0.5) * (x1 - x0 - 0.2) / across
            for j in range(rows):
                t0, t1 = j / rows, (j + 1.12) / rows
                a = V((x, eave + (ridge - eave) * t0 + 0.05, edge + (zm - edge) * t0))
                b = V((x, eave + (ridge - eave) * min(1.0, t1), edge + (zm - edge) * min(1.0, t1)))
                tube([a, b], [0.175, 0.16], shade(TILE if (i + j) % 7 else TILE_D, 0.1), sides=6, flat=0.55, wide=(1, 0, 0))
    tube([(x0, ridge + 0.08, zm), (x1, ridge + 0.08, zm)], [0.14], TILE_D, sides=8)
    for sx, out in ((x0 + 0.3, -1), (x1 - 0.3, 1)):  # the gables
        pts = [at(sx, eave - 0.05, zf + 0.25), at(sx, eave - 0.05, zb - 0.2), at(sx, ridge - 0.02, zm)]
        add(pts, [[0, 1, 2], [2, 1, 0]], PLASTER)
        lathe(sx + out * 0.06, eave + 0.45, zm, [(0.0, 0), (0.3, 0.0), (0.24, 0.06), (0.0, 0.1)], BRONZE, sides=14, tilt=-out * math.pi / 2)
        verge = sx + out * 0.27  # past the sheet's edge, so it doesn't break through the underside
        for end in (zf + 0.1, zb - 0.05):
            tube([(verge, eave, end), (verge, ridge + 0.08, zm)], [0.09], MARBLE, sides=6)
        lathe(sx, ridge + 0.1, zm, [(0.12, 0), (0.05, 0.12), (0.2, 0.3), (0.04, 0.55), (0.0, 0.56)], BRONZE, sides=8)
    for i, x in enumerate((-15.6, -14.7, -13.9, -11.6, -10.8)):  # stock under the roof
        if i < 3:
            amphora(x, 0.28, zb - 1.0, 0.95)
        else:
            sack(x, 0.28, zb - 1.05, 0.95)


# ---- the shacks ---------------------------------------------------------------------------------------------------

THATCH, THATCH_D, GREY = (0.78, 0.64, 0.32), (0.60, 0.47, 0.24), (0.50, 0.46, 0.40)


def shack(x, z, w, d, h, yaw, wall, roof, door):
    """A fisher's hut w wide (along the coast) and d deep. roof: "thatch", "tile" or "boards"."""
    def place(dx, y, dz):
        return V((x + dx * math.cos(yaw) + dz * math.sin(yaw), y, z - dx * math.sin(yaw) + dz * math.cos(yaw)))

    def put(dx, y, dz, sx, sy, sz, c, turn=0.0, tilt=0.0):
        p = place(dx, y, dz)
        block(p.x, p.y, p.z, sx, sy, sz, c, yaw=yaw + turn, bevel=0.025, tilt=tilt)

    for face in (-1, 1):  # upright boards, their tops ragged
        for axis, span, depth in ((0, w, d), (1, d, w)):
            n = int(span / 0.3)
            for i in range(n):
                u = -span / 2 + (i + 0.5) * span / n
                tall = h + R.uniform(-0.06, 0.05)
                dx, dz = (u, face * (depth / 2 - 0.06)) if axis == 0 else (face * (depth / 2 - 0.06), u)
                put(dx, tall / 2, dz, span / n - 0.02 if axis == 0 else 0.12, tall, 0.12 if axis == 0 else span / n - 0.02, shade(wall, 0.14))
    for dx in (-w / 2, w / 2):  # corner posts
        for dz in (-d / 2, d / 2):
            tube([place(dx, 0, dz), place(dx, h + 0.1, dz)], [0.1, 0.08], WOOD_D, sides=7)
    for face in (-1, 1):  # a door on both long sides, a shuttered window beside it
        put(-w * 0.18, 0.66, face * d / 2, 0.66, 1.32, 0.08, shade(door))
        put(-w * 0.18, 1.38, face * d / 2, 0.82, 0.12, 0.12, WOOD_D)
        put(w * 0.24, 1.05, face * d / 2, 0.48, 0.42, 0.08, BLACK)
        put(w * 0.24 + 0.36, 1.05, face * (d / 2 + 0.03), 0.22, 0.46, 0.05, shade(door), turn=face * 0.35)
    rise = 0.85
    eave, ridge = h - 0.02, h + rise
    for face in (-1, 1):
        edge = face * (d / 2 + 0.3)
        wide = place(1, 0, 0) - place(0, 0, 0)  # along the ridge: the slats lie flat on the slope
        hw = w / 2 + 0.12
        under_roof([place(-hw, eave, edge * 0.96), place(hw, eave, edge * 0.96), place(hw, ridge - 0.03, 0), place(-hw, ridge - 0.03, 0)],
                   THATCH_D if roof == "thatch" else TILE_D if roof == "tile" else WOOD_D)
        if roof == "boards":
            n = int((w + 0.4) / 0.34)
            for i in range(n):
                u = -(w + 0.4) / 2 + (i + 0.5) * (w + 0.4) / n
                a, b = place(u, eave + R.uniform(-0.03, 0.05), edge + R.uniform(-0.08, 0.08)), place(u, ridge + 0.04, 0)
                tube([a, b], [0.185, 0.185], shade(GREY if i % 3 else WOOD, 0.14), sides=6, flat=0.3, wide=wide)
        else:
            across = int((w + 0.4) / (0.2 if roof == "thatch" else 0.3))
            for i in range(across):
                u = -(w + 0.4) / 2 + (i + 0.5) * (w + 0.4) / across
                for j in range(3):
                    t0, t1 = j / 3, min(1.0, (j + 1.3) / 3)
                    a = place(u + R.uniform(-0.03, 0.03), eave + rise * t0 + R.uniform(0.02, 0.09), edge * (1 - t0))
                    b = place(u, eave + rise * t1, edge * (1 - t1))
                    if roof == "thatch":
                        tube([a, b], [0.14, 0.12], shade(THATCH if (i + j) % 5 else THATCH_D, 0.12), sides=6, flat=0.6, wide=wide)
                    else:
                        tube([a, b], [0.175, 0.16], shade(TILE if (i * 3 + j) % 5 else TILE_D, 0.14), sides=6, flat=0.55, wide=wide)
    tube([place(-w / 2 - 0.3, ridge + 0.07, 0), place(w / 2 + 0.3, ridge + 0.04, 0)], [0.13 if roof == "thatch" else 0.1],
         THATCH_D if roof == "thatch" else WOOD_D, sides=8)
    for sx in (-w / 2 + 0.04, w / 2 - 0.04):  # gables
        pts = [at(*place(sx, h - 0.1, -d / 2)), at(*place(sx, h - 0.1, d / 2)), at(*place(sx, ridge - 0.05, 0))]
        add(pts, [[0, 1, 2], [2, 1, 0]], shade(wall, 0.08))


def shacks():
    # where each stands is repeated as a box in GameMap::add_port_blocks
    shack(-14.6, -3.6, 3.0, 2.2, 1.7, 0.14, WOOD, "thatch", BLUE)
    shack(-22.5, -7.4, 2.6, 2.6, 1.9, -0.12, PLASTER, "tile", WOOD_D)
    shack(15.6, -3.9, 3.2, 2.2, 1.6, -0.10, GREY, "boards", OCHRE)
    shack(22.6, -9.2, 2.6, 2.8, 1.8, 0.13, WOOD_L, "thatch", WOOD_D)
    shack(15.0, -15.2, 3.4, 2.4, 1.75, 0.06, OCHRE, "boards", BLUE)
    for x, z in ((-12.6, -3.1), (20.6, -10.2), (13.1, -14.8), (-20.6, -6.4)):
        amphora(x, 0, z, R.uniform(0.75, 0.9))
    coil(17.8, 0, -3.4)


# ---- at the harbour mouth ----------------------------------------------------------------------------------------

def rock_base(x, z, r, seed):
    lump(x, -0.9, z, r, 1.5, r, shade(ROCK), rough=0.45, sub=4, seed=seed)
    for i in range(7):
        a = i * 0.9 + seed
        lump(x + math.cos(a) * r * 0.95, -0.55, z + math.sin(a) * r * 0.95, 0.7, 0.6, 0.65, shade(ROCK, 0.15), rough=0.5, sub=2, seed=seed + i)


def course(x, y, z, r, h, color, n):
    for k in range(n):
        a = 2 * math.pi * (k + (0.5 if int(y / h) % 2 else 0)) / n
        block(x + math.cos(a) * (r - 0.2), y, z + math.sin(a) * (r - 0.2), 0.42, h - 0.03,
              2 * math.pi * r / n - 0.03, shade(color, 0.08), yaw=-a, bevel=0.05)


def lighthouse(x, z):
    rock_base(x, z, 2.7, 2)
    for k, (y, r) in enumerate(((0.55, 2.2), (0.95, 2.0))):
        course(x, y, z, r, 0.4, STONE, 18)
        lathe(x, y - 0.2, z, [(r - 0.25, 0), (r - 0.25, 0.4), (0.0, 0.4)], STONE_D, sides=18)
    y = 1.35
    i = 0
    while y < 6.4:
        r = 1.45 - 0.45 * (y - 1.35) / 5.0
        course(x, y, z, r, 0.4, OCHRE if i in (5, 10) else MARBLE, 13)
        lathe(x, y - 0.2, z, [(r - 0.3, 0), (r - 0.3, 0.4)], STONE_D, sides=13)
        y += 0.4
        i += 1
    for wy, wr in ((2.6, 1.34), (4.6, 1.15)):  # slit windows, toward the port
        block(x, wy, z - wr, 0.22, 0.6, 0.12, BLACK, bevel=0.02)
    lathe(x, y - 0.2, z, [(1.05, 0), (1.45, 0.15), (1.45, 0.3), (0.0, 0.3)], STONE_L, sides=18)
    top = y + 0.1
    for k in range(10):
        a = 2 * math.pi * k / 10
        block(x + math.cos(a) * 1.3, top + 0.22, z + math.sin(a) * 1.3, 0.14, 0.45, 0.14, MARBLE, bevel=0.03)
    for k in range(6):
        a = 2 * math.pi * k / 6
        tube([(x + math.cos(a) * 0.8, top, z + math.sin(a) * 0.8), (x + math.cos(a) * 0.8, top + 1.3, z + math.sin(a) * 0.8)], [0.09, 0.07], MARBLE, sides=8)
    lathe(x, top + 1.3, z, [(1.1, 0), (1.15, 0.12), (0.75, 0.45), (0.2, 0.7), (0.0, 0.72)], TILE, sides=18, bands={0: MARBLE})
    lathe(x, top + 2.0, z, [(0.1, 0), (0.18, 0.2), (0.02, 0.6)], BRONZE, sides=8)
    lathe(x, top, z, [(0.1, 0), (0.18, 0.3), (0.55, 0.55), (0.45, 0.62), (0.0, 0.55)], BRONZE, sides=14)
    return (x, top + 0.6, z)


def flames(x, y, z):
    pts, polys, colors = [], [], []
    for i, (r, h, c) in enumerate(((0.42, 0.95, (1.0, 0.45, 0.08)), (0.26, 0.75, (1.0, 0.72, 0.12)), (0.14, 0.5, (1.0, 0.93, 0.5)))):
        for k in range(3):
            a = k * 2.1 + i
            ox, oz = math.cos(a) * r * 0.45, math.sin(a) * r * 0.45
            base = len(pts)
            for q in range(6):
                b = q * math.pi / 3
                pts.append(at(x + ox + math.cos(b) * r * 0.6, y + 0.1, z + oz + math.sin(b) * r * 0.6))
            pts.append(at(x + ox * 1.6, y + h * (1.0 + 0.2 * k), z + oz * 1.6))
            polys += [[base + q, base + 6, base + (q + 1) % 6] for q in range(6)]
            colors += [c] * 7
    return pts, polys, colors


def mesh_object(name, points, polys, colors, mat):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(p) for p in points], [], polys)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(mat)
    set_colors(ob, colors)
    return ob


def build():
    reset()
    verts.clear(), faces.clear(), cols.clear()
    R.seed(11)
    quay()
    dock()
    ships()
    cargo()
    net_frame()
    crane()
    stoa()
    shacks()
    fire = lighthouse(-23.0, 11.0)
    port = mesh_object("harbour_port", verts, faces, cols, material("harbour"))
    bake_occlusion([port], rays=14, reach=0.7, strength=0.5)
    glow = material("fire", 0.6, emit=(1.0, 0.55, 0.1))
    mesh_object("flames", *flames(*fire), glow)
    return port


if __name__ == "__main__":
    build()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "harbour_port.glb")
    export(os.path.abspath(out))
    print("triangles", sum(len(f) - 2 for f in faces), "->", os.path.abspath(out))
