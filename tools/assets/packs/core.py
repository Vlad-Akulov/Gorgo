"""Core assets: the prototype 0 entities and first extras."""
import math

from registry import *  # noqa: F401,F403
from registry import asset, humanoid


def _as(fn, m, A, B, height, wide=1.0):
    """Build a later pack's (better) figure under an older entity name, scaled to stand `height` tall."""
    fn(m, A, B)
    k = height / m.bounds()[1][1]
    for mat, tris in m.tris.items():
        m.tris[mat] = [tuple((v[0] * k * wide, v[1] * k, v[2] * k) for v in t) for t in tris]


def _face_camera(m):
    """Buildings stand turned a quarter in the game: move a front built at +z to -x, where the camera sees it."""
    for mat, tris in m.tris.items():
        m.tris[mat] = [tuple((-v[2], v[1], v[0]) for v in t) for t in tris]


# ---- Prototype 0 entities (names fixed by docs/prototype.md) -----------------

@asset("spartan_hero", "sparta", "Sparta FPS player body, seen by the RTS player and other Spartans",
       (0.62, 0.10, 0.10), (0.72, 0.52, 0.22), 0.5, True)
def spartan_hero(m, A, B):
    from packs.units_c import spartan_leonidas_hero  # (imported here so the packs still register in order)
    _as(spartan_leonidas_hero, m, A, B, 2.45)


@asset("theban_runner", "thebes", "Cheap fast unit, dies in one hit; slim so it reads as fragile",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 0.4, True)
def theban_runner(m, A, B):
    from packs.units_d import skeleton, spike
    skeleton(m, A, B, hands=((-0.42, 1.0, 0.42), (0.42, 1.12, -0.22)), stride=0.34, hunch=0.16)
    for x, y, z in ((-0.42, 1.0, 0.42), (0.42, 1.12, -0.22)):  # a bone blade in each hand
        spike(m, B, (x, y, z), (x * 1.15, y + 0.12, z + 0.55), 0.05)


@asset("theban_shieldwall", "thebes", "Holds ground; the big front shield says 'flank me'",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 0.6, True)
def theban_shieldwall(m, A, B):
    from packs.units_d import theban_hoplite_shieldbearer_small
    _as(theban_hoplite_shieldbearer_small, m, A, B, 1.85, wide=1.3)


@asset("theban_brute", "thebes", "Slow armoured unit; bright back plate marks the weak spot",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 0.9, True)
def theban_brute(m, A, B):
    humanoid(m, A, B, 2.7, 1.8, helmet=False)
    m.box(B, (0, 2.3, 0), (0.9, 0.35, 0.55))  # shoulder plates
    m.box(B, (0, 1.3, -0.25), (0.7, 0.9, 0.08))  # weak-spot plate on the back (+Z is front in builder; main flips)
    m.box(A, (0, 1.3, -0.2), (0.3, 0.4, 0.05))


@asset("lambda_standard", "sparta", "Building: plants on a region, holds it for Sparta",
       (0.62, 0.10, 0.10), (0.72, 0.52, 0.22), 1.2, True)
def lambda_standard(m, A, B):
    """A war banner on a stone footing, the lambda on both faces, a shield and two spears left beside it."""
    m.cyl(B, (0, 0, 0), 1.2, 0.35, 8, r_top=1.0)
    m.cyl(B, (0, 0.35, 0), 0.75, 0.3, 8, r_top=0.55)
    m.cyl(B, (0, 0.6, 0), 0.09, 4.1, 6)  # pole
    m.box(B, (0, 4.3, 0), (1.9, 0.11, 0.11))  # crossbar
    m.cyl(B, (0, 4.7, 0), 0.18, 0.4, 6, r_top=0.0)  # spear tip
    m.box(A, (0, 2.5, 0), (1.6, 1.8, 0.07))  # banner
    for x in (-0.55, 0.55):
        m.box(A, (x, 2.05, 0), (0.5, 0.45, 0.07))  # its two tails
    for z in (0.06, -0.06):
        m.box(B, (-0.48, 2.85, z), (0.18, 1.2, 0.04), rot=(0, 0, -0.42))  # the lambda
        m.box(B, (0.48, 2.85, z), (0.18, 1.2, 0.04), rot=(0, 0, 0.42))
    m.cyl(A, (0, 0.95, 0.85), 0.65, 0.14, 12, rot=(math.pi / 2 - 0.3, 0, 0))  # shield leaning on the footing
    m.cyl(B, (0, 1.0, 1.0), 0.2, 0.12, 8, rot=(math.pi / 2 - 0.3, 0, 0))
    for side in (-1, 1):  # spears planted crosswise behind
        m.box(B, (0.9 * side, 0.1, -0.5), (0.08, 3.0, 0.08), rot=(0, 0, 0.3 * side))


@asset("tooth_field", "thebes", "Building: sown teeth that raise Theban units",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 2.0, True)
def tooth_field(m, A, B):
    m.cyl(A, (0, 0, 0), 2.4, 0.2, 10)
    for i, (x, z) in enumerate([(-1.2, -0.8), (0.0, 1.3), (1.2, -0.6), (-0.4, -0.1), (0.7, 0.5), (-1.4, 0.9)]):
        m.cyl(B, (x, 0.2, z), 0.4, 1.6 + 0.3 * (i % 3), 5, r_top=0.0)


@asset("bronze_mine", "neutral", "Neutral resource node; contested by both players",
       (0.45, 0.42, 0.38), (0.80, 0.50, 0.22), 2.2, True)
def bronze_mine(m, A, B):
    """The silver mine (the name is the sim's): a rock hill with crystal seams, a timbered-stone adit and a loaded cart."""
    m.cyl(A, (0, 0, -0.3), 2.2, 1.4, 7, r_top=1.6)
    m.cyl(A, (-0.3, 1.3, -0.6), 1.5, 1.2, 6, r_top=0.6, rot=(0, 0.4, 0))
    for x, z, s in ((1.8, -0.9, 1.0), (-1.9, -0.2, 0.8), (-1.2, -1.8, 0.9)):  # boulders
        m.box(A, (x, 0, z), (s, s * 0.8, s), rot=(0, x, 0))
    for x in (-0.7, 0.7):  # the adit's frame, standing proud of the hill
        m.box(A, (x, 0, 1.8), (0.35, 1.5, 0.6))
    m.box(A, (0, 1.5, 1.8), (2.1, 0.4, 0.75))
    for cx, cy, cz in ((0.9, 1.3, 0.2), (-0.8, 2.3, -0.5), (0.2, 2.45, -1.0), (-1.6, 1.0, 0.7)):  # silver seams
        for dx, tilt, h in ((0.0, 0.0, 1.0), (0.28, -0.55, 0.65), (-0.26, 0.6, 0.55)):
            m.cyl(B, (cx + dx, cy, cz), 0.2, h, 5, r_top=0.0, rot=(0.15, 0, tilt))
    for x in (-0.3, 0.3):  # rails out of the adit
        m.box(B, (x, 0, 2.5), (0.08, 0.08, 1.4))
    m.box(A, (0, 0.25, 2.75), (0.9, 0.5, 0.8))  # the cart and its load
    for x, z in ((-0.2, 2.65), (0.18, 2.85), (0.05, 2.55)):
        m.box(B, (x, 0.72, z), (0.3, 0.28, 0.3), rot=(0.4, x * 3, 0.3))
    _face_camera(m)


# ---- Extras for later factions and maps (not replicated yet) -----------------

@asset("spartan_spear_fp", "sparta", "First-person viewmodel: spear at origin pointing -Z",
       (0.45, 0.30, 0.17), (0.72, 0.52, 0.22), 0.1, floating=True)
def spartan_spear_fp(m, A, B):
    m.cyl(A, (0, 0, -0.6), 0.025, 2.2, 6, rot=(math.pi / 2, 0, 0))
    m.cyl(B, (0, 0, 1.6), 0.045, 0.3, 6, r_top=0.0, rot=(math.pi / 2, 0, 0))


@asset("athenian_house", "athens", "Housing, 2x2 tiles", (0.93, 0.92, 0.86), TERRA, 2.0)
def athenian_house(m, A, B):
    m.box(A, (0, 0, 0), (4, 2.4, 4))
    m.cyl(B, (0, 2.4, 0), 3.2, 1.1, 4, r_top=0.0, rot=(0, math.pi / 4, 0))


@asset("granary", "athens", "Stores Grain, 3x3 tiles", (0.78, 0.68, 0.45), TERRA, 3.0)
def granary(m, A, B):
    m.cyl(A, (0, 0, 0), 2.6, 3.0, 10)
    m.cyl(B, (0, 3.0, 0), 3.0, 1.8, 10, r_top=0.0)


@asset("agora_market", "athens", "Trade hub for Silver/Favor, 4x4 tiles", (0.93, 0.92, 0.86), (0.22, 0.38, 0.65), 4.0)
def agora_market(m, A, B):
    """A stoa (colonnade under a pitched blue roof) at the back, an open market court in front."""
    m.box(A, (0, 0, 0), (8, 0.25, 8))  # two steps
    m.box(A, (0, 0.25, 0), (7.4, 0.25, 7.4))
    m.box(A, (0, 0.5, -3.3), (7.0, 2.8, 0.4))  # back wall
    for i in range(6):
        x = -3.2 + 1.28 * i
        m.cyl(A, (x, 0.5, -0.8), 0.22, 2.6, 8, r_top=0.18)
        m.box(A, (x, 3.1, -0.8), (0.55, 0.2, 0.55))  # capital
    m.box(A, (0, 3.3, -2.05), (7.2, 0.35, 3.0))  # entablature
    for side in (1, -1):  # the two slopes of the roof
        m.box(B, (0, 4.04, -2.05 + 0.8 * side), (7.5, 0.18, 1.8), rot=(0.44 * side, 0, 0), y0=False)
    for x in (-3.45, 3.45):  # stepped gable ends
        for k, depth in enumerate((2.4, 1.6, 0.8)):
            m.box(A, (x, 3.65 + 0.22 * k, -2.05), (0.2, 0.22, depth))
    for x in (-2.4, 2.4):  # market stalls
        m.box(A, (x, 0.5, 1.9), (1.5, 0.8, 0.8))
        for dx in (-0.7, 0.7):
            m.box(A, (x + dx, 0.5, 1.4), (0.12, 1.9, 0.12))
        m.box(B, (x, 2.4, 1.8), (1.8, 0.12, 1.3))  # awning
    m.cyl(A, (0, 0.5, 1.2), 0.6, 0.8, 8, r_top=0.5)  # altar and its flame
    m.cyl(B, (0, 1.3, 1.2), 0.3, 0.8, 6, r_top=0.0)
    for x, z in ((-0.9, 3.0), (-0.4, 3.2), (3.1, 0.4)):  # amphorae
        m.cyl(B, (x, 0.5, z), 0.18, 0.35, 6, r_top=0.3)
        m.cyl(B, (x, 0.85, z), 0.3, 0.3, 6, r_top=0.12)
    _face_camera(m)


@asset("sawmill", "thebes", "Building: workers bring wood here", (0.42, 0.27, 0.15), (0.82, 0.70, 0.50), 2.0)
def sawmill(m, A, B):
    """An open shed over the saw bench, logs waiting on one side and sawn planks stacked on the other."""
    for x in (-1.3, 1.3):
        for z in (-1.6, -0.2):
            m.box(A, (x, 0, z), (0.18, 2.1, 0.18))
    for side in (1, -1):
        m.box(A, (0, 2.4, -0.9 + 0.55 * side), (3.2, 0.14, 1.3), rot=(0.5 * side, 0, 0), y0=False)
    for x in (-0.9, 0.9):  # saw bench
        m.box(A, (x, 0, 0.6), (0.2, 0.7, 0.8))
    m.box(A, (0, 0.7, 0.6), (2.3, 0.12, 0.9))
    m.cyl(A, (1.3, 1.1, 0.75), 0.3, 2.6, 8, rot=(0, 0, math.pi / 2))  # the log on the bench
    m.cyl(B, (1.34, 1.1, 0.75), 0.22, 2.68, 8, rot=(0, 0, math.pi / 2))  # pale cut ends
    m.cyl(B, (0, 1.2, 0.3), 0.75, 0.07, 14, rot=(math.pi / 2, 0, 0))  # the blade
    for x, y in ((-2.0, 0.28), (-2.55, 0.28), (-2.28, 0.72)):  # log pile
        m.cyl(A, (x, y, 1.2), 0.27, 2.4, 8, rot=(-math.pi / 2, 0, 0))
        m.cyl(B, (x, y, 1.24), 0.19, 2.48, 8, rot=(-math.pi / 2, 0, 0))
    for k in range(4):  # planks
        m.box(B, (2.3, 0.14 * k, 0.1 + 0.08 * (k % 2)), (0.9, 0.14, 2.0))  # stacked, plank on plank
    _face_camera(m)


@asset("tannery", "athens", "Building: works the Spartan's pelts into gear", (0.45, 0.29, 0.18), (0.82, 0.66, 0.43), 2.2)
def tannery(m, A, B):
    """A tanner's shed with hides laced to frames in front of it and two soaking vats."""
    m.box(A, (0, 0, -0.9), (3.4, 1.7, 1.9))
    for side in (1, -1):
        m.box(A, (0, 2.15, -0.9 + 0.6 * side), (3.9, 0.16, 1.5), rot=(0.55 * side, 0, 0), y0=False)
    m.box(A, (0, 2.45, -0.9), (3.9, 0.2, 0.25))  # ridge
    m.box(B, (-0.9, 0, 0.08), (0.7, 1.25, 0.08))  # door curtain
    for x in (-1.0, 0.5, 2.0):  # hides laced to frames
        for dx in (-0.55, 0.55):
            m.box(A, (x + dx, 0, 1.2), (0.1, 1.75, 0.1))
        m.box(A, (x, 1.65, 1.2), (1.2, 0.09, 0.09))
        m.box(B, (x, 0.55, 1.2), (0.7, 0.85, 0.05))
        for dx in (-0.4, 0.4):
            for y in (0.5, 1.3):
                m.box(B, (x + dx, y, 1.2), (0.22, 0.16, 0.05))  # the stretched legs
    for z in (-0.6, 0.55):  # vats
        m.cyl(A, (-2.45, 0, z), 0.5, 0.65, 10)
        m.cyl(B, (-2.45, 0.66, z), 0.38, 0.03, 10)
    _face_camera(m)


@asset("city_wall", "athens", "Wall segment, one tile long, snaps end to end", (0.93, 0.92, 0.86), STONE, 2.0)
def city_wall(m, A, B):
    m.box(A, (0, 0, 0), (4, 3.5, 1))
    for x in (-1.5, -0.5, 0.5, 1.5):
        m.box(A, (x, 3.5, 0), (0.7, 0.5, 1))


@asset("watch_tower", "athens", "Tower with archers, 2x2 tiles", (0.93, 0.92, 0.86), (0.22, 0.38, 0.65), 1.4)
def watch_tower(m, A, B):
    turn = (0, math.pi / 4, 0)  # a four-sided cylinder turned square
    m.box(A, (0, 0, 0), (2.6, 0.8, 2.6))  # plinth
    m.cyl(A, (0, 0.8, 0), 1.56, 4.0, 4, r_top=1.3, rot=turn)  # battered shaft
    m.box(B, (0, 0, 1.3), (0.75, 1.5, 0.16))  # door
    for x, z, w, d in ((0, 1.02, 0.18, 0.12), (0, -1.02, 0.18, 0.12), (1.02, 0, 0.12, 0.18), (-1.02, 0, 0.12, 0.18)):
        m.box(B, (x, 2.9, z), (w, 0.8, d))  # arrow slits
    m.box(B, (0, 4.8, 0), (2.5, 0.3, 2.5))  # painted band
    m.box(A, (0, 5.1, 0), (3.0, 0.5, 3.0))  # fighting deck
    for x in (-1.25, 0, 1.25):
        for z in (-1.25, 0, 1.25):
            if x or z:
                m.box(A, (x, 5.6, z), (0.5, 0.55, 0.5))  # merlons
    for x in (-0.75, 0.75):
        for z in (-0.75, 0.75):
            m.box(A, (x, 5.6, z), (0.22, 1.2, 0.22))  # roof posts
    m.cyl(B, (0, 6.8, 0), 1.5, 1.2, 4, r_top=0.0, rot=turn)


@asset("olive_tree", "athens", "Resource node, Oil and Favor", (0.40, 0.50, 0.30), WOOD, 1.4)
def olive_tree(m, A, B):
    m.cyl(B, (0, 0, 0), 0.25, 1.8, 6, r_top=0.15)
    m.sphere(A, (0, 2.6, 0), 1.4, 3, 7, squash=0.7)


@asset("argonaut", "argo", "Tactics unit, one grid tile", (0.12, 0.50, 0.52), GOLD, 0.4)
def argonaut(m, A, B):
    humanoid(m, A, B, 1.8, 1.0)
    m.box(B, (0.4, 0.8, 0.2), (0.07, 0.07, 0.9))


@asset("argo_ship", "argo", "The Argo vessel: mission hub and sea-map piece", (0.45, 0.30, 0.17), (0.12, 0.50, 0.52), 3.0)
def argo_ship(m, A, B):
    m.box(A, (0, 0, 0), (4, 1.6, 14))
    m.cyl(A, (0, 0.8, 7.0), 0.8, 2.0, 4, r_top=0.3, rot=(math.pi / 2, math.pi / 4, 0))  # prow
    m.cyl(A, (0, 0.8, -7.0), 0.8, 1.4, 4, r_top=0.3, rot=(-math.pi / 2, math.pi / 4, 0))  # stern
    m.cyl(A, (0, 1.6, -1), 0.15, 7, 6)
    m.box(B, (0, 4.0, 0.2), (0.15, 3.8, 5), y0=False)


@asset("cover_low", "argo", "Half cover, one tile; same shape for any faction", STONE, STONE, 0.8)
def cover_low(m, A, B):
    m.box(A, (0, 0, 0), (1.6, 0.9, 0.8))


@asset("cover_full", "argo", "Full cover pillar, one tile", STONE, STONE, 0.6)
def cover_full(m, A, B):
    m.cyl(A, (0, 0, 0), 0.6, 2.4, 8)


@asset("minotaur", "neutral", "Legendary monster, Labyrinth boss; bigger than any faction unit",
       (0.24, 0.13, 0.10), (0.80, 0.55, 0.22), 1.2)
def minotaur(m, A, B):
    from packs.monsters_w3_a import minotaur_champion  # the armoured bull, at the boss's old height
    _as(minotaur_champion, m, A, B, 3.9)


@asset("labyrinth_wall", "neutral", "Labyrinth wall segment, one tile, blocks sight and movement",
       (0.50, 0.46, 0.40), (0.50, 0.46, 0.40), 2.0)
def labyrinth_wall(m, A, B):
    m.box(A, (0, 0, 0), (4, 5, 1))


@asset("relic_pedestal", "neutral", "Relic pickup for Deed win conditions; glowing gold", STONE, (1.0, 0.82, 0.25), 0.5)
def relic_pedestal(m, A, B):
    m.cyl(A, (0, 0, 0), 0.5, 1.0, 6, r_top=0.4)
    m.sphere(B, (0, 1.3, 0), 0.28, 3, 6)


@asset("greek_temple", "neutral", "Landmark and capture point", (0.93, 0.92, 0.86), TERRA, 9.0)
def greek_temple(m, A, B):
    m.box(A, (0, 0, 0), (10, 0.6, 18))
    for x in (-4, 4):
        for i in range(6):
            m.cyl(A, (x, 0.6, -7.5 + i * 3), 0.45, 4.4, 8)
    m.box(A, (0, 5.0, 0), (9.6, 0.6, 17.6))
    m.cyl(B, (0, 5.6, 0), 5.4, 1.4, 4, r_top=0.0, rot=(0, math.pi / 4, 0))


@asset("column_ruin", "neutral", "Cover/dressing prop for any map", STONE, STONE, 0.5)
def column_ruin(m, A, B):
    m.cyl(A, (0, 0, 0), 0.5, 3.0, 8, r_top=0.42)


