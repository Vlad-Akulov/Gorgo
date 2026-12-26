#!/usr/bin/env python3
"""Draws the building icons (client/assets/icons_buildings/<model name>.svg), all in one style: flat colours, a thick
dark outline, one big shape that still reads at button size. A new building: add its drawing under the name
Models.building_model() gives it, run this, done. Without a drawing a button shows a render of the model."""
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "client" / "assets" / "icons_buildings"

INK = "#17141d"
BONE, BONE_DARK = "#f1e8cf", "#c9bd97"
GREEN, SOIL = "#7ea24f", "#6b4a30"
MARBLE, MARBLE_DARK = "#f4f1ea", "#c4c0b4"
CLAY, CLAY_DARK = "#d9713c", "#a5502a"
GOLD, GOLD_DARK = "#f2c14e", "#c08a24"
WOOD, WOOD_DARK = "#b07a45", "#7d5230"
STEEL, STEEL_DARK = "#cfd6df", "#8b95a5"
BLUE, PURPLE, FIRE = "#4f86e0", "#8c55d6", "#ff9d2e"


def shape(d, fill, width=5):
    return f'<path d="{d}" fill="{fill}" stroke="{INK}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"/>'


def rod(d, colour, width):
    """A thick outlined stroke: a spear shaft, a snake's body."""
    line = lambda c, w: f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round"/>'
    return line(INK, width + 9) + line(colour, width)


def disc(x, y, r, fill, width=5):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{fill}" stroke="{INK}" stroke-width="{width}"/>'


def oval(x, y, rx, ry, fill):
    return f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry}" fill="{fill}" stroke="{INK}" stroke-width="5"/>'


def tooth_field():  # fangs coming up out of turned earth
    fang = lambda x, top, w: shape(f"M{x-w} 100 C{x-w} 70 {x-4} {top+22} {x+6} {top} C{x+w} {top+28} {x+w} 70 {x+w} 100 Z", BONE)
    return [fang(28, 44, 15), fang(100, 40, 15), fang(64, 10, 21),
            shape("M6 118 C14 94 36 88 64 92 C92 88 114 94 122 118 Z", SOIL)]


def sawmill():  # a saw blade over a log
    import math
    pts = []
    for i in range(12):
        for r, a in ((46, i * 30), (34, i * 30 + 8)):
            pts.append(f"{64 + r * math.cos(math.radians(a)):.1f} {52 + r * math.sin(math.radians(a)):.1f}")
    return [shape("M" + " L".join(pts) + " Z", STEEL), disc(64, 52, 11, STEEL_DARK),
            shape("M18 84 H106 C118 84 118 118 106 118 H18 Z", WOOD),
            oval(20, 101, 11, 17, BONE_DARK), oval(20, 101, 4, 7, WOOD_DARK)]


def barracks():  # a shield before two crossed spears
    head = lambda d: shape(d, STEEL)
    return [rod("M22 112 L102 20", WOOD, 8), rod("M106 112 L26 20", WOOD, 8),
            head("M116 6 L111 32 L90 14 Z"), head("M12 6 L38 14 L17 32 Z"),
            disc(64, 70, 40, GREEN), disc(64, 70, 26, BONE), disc(64, 70, 9, GREEN)]


def pit():  # a serpent rearing out of a hole
    return [oval(64, 100, 56, 22, SOIL), oval(64, 99, 40, 13, INK),
            rod("M58 100 C20 84 38 60 62 58 C92 54 92 30 66 28", GREEN, 19),
            shape("M76 14 C56 10 34 18 26 32 C34 44 56 46 76 40 C86 34 86 20 76 14 Z", GREEN),
            disc(54, 24, 4.5, GOLD, 3), rod("M27 33 L12 38", "#e5484d", 3)]


def tannery():  # a hide stretched on a frame
    ties = [rod(f"M{a} L{b}", BONE, 3) for a, b in (("22 22", "38 34"), ("106 22", "90 34"), ("22 104", "40 90"), ("106 104", "88 90"))]
    return [rod("M18 122 V14", WOOD, 9), rod("M110 122 V14", WOOD, 9), rod("M10 18 H118", WOOD, 9), rod("M10 108 H118", WOOD, 9),
            *ties,
            shape("M34 30 C48 40 56 34 64 30 C72 34 80 40 94 30 C96 46 82 50 86 62 C90 76 100 82 92 96 C80 90 72 90 64 100 "
                  "C56 90 48 90 36 96 C28 82 38 76 42 62 C46 50 32 46 34 30 Z", CLAY)]


def watch_tower():  # battlements on a tall shaft
    return [shape("M36 118 L42 48 H86 L92 118 Z", MARBLE),
            shape("M28 48 V12 H44 V24 H56 V12 H72 V24 H84 V12 H100 V48 Z", MARBLE_DARK),
            shape("M54 118 V94 C54 80 74 80 74 94 V118 Z", PURPLE), shape("M58 60 H70 V76 H58 Z", INK, 3)]


def agora_market():  # a temple front
    cols = [shape(f"M{x} 50 H{x+14} V102 H{x} Z", MARBLE) for x in (20, 46, 70, 96 - 2)]
    return [*cols, shape("M8 48 L64 10 L120 48 Z", MARBLE), shape("M40 40 L64 24 L88 40 Z", BLUE, 3),
            shape("M12 100 H116 V110 H12 Z", MARBLE_DARK), shape("M6 110 H122 V120 H6 Z", MARBLE_DARK)]


def wheat_field_patch():  # a tied sheaf
    out = []
    for tip_x, tip_y, lean in ((24, 40, -34), (42, 22, -16), (64, 14, 0), (86, 22, 16), (104, 40, 34)):
        out.append(rod(f"M{64 + lean * 0.45:.0f} 118 L64 84 L{tip_x} {tip_y + 14}", GOLD_DARK, 5))
        out.append(f'<g transform="rotate({lean} {tip_x} {tip_y + 6})">' + oval(tip_x, tip_y + 6, 11, 21, GOLD) + "</g>")
    out.append(shape("M46 80 H82 V94 H46 Z", CLAY))
    return out


def athenian_workshop_forge():  # anvil and hammer
    return [shape("M8 62 C24 62 30 56 40 56 H112 V76 C96 76 84 82 82 94 L96 108 V120 H36 V108 L50 94 C48 82 32 80 8 62 Z", STEEL_DARK),
            rod("M58 46 L100 12", WOOD, 10),
            f'<g transform="rotate(-39 56 44)">' + shape("M38 32 H76 V56 H38 Z", STEEL) + "</g>"]


def athenian_pottery_kiln():  # a domed furnace with its mouth alight
    return [shape("M50 36 V8 H78 V36 Z", CLAY_DARK), shape("M14 118 V82 C14 46 36 28 64 28 C92 28 114 46 114 82 V118 Z", CLAY),
            shape("M38 118 V92 C38 58 90 58 90 92 V118 Z", INK),
            shape("M46 116 C40 98 54 96 56 80 C64 90 66 94 68 96 C70 90 72 88 76 84 C76 98 90 100 82 116 Z", FIRE, 3),
            shape("M56 116 C56 106 64 104 66 96 C70 104 76 108 72 116 Z", GOLD, 0)]


def theban_cracked_forge():  # a split stone hearth with its fire up
    return [shape("M30 52 C18 36 40 32 40 14 C52 24 54 30 58 36 C62 22 74 18 74 4 C92 20 86 34 92 38 C96 34 98 30 98 24 C112 38 104 50 98 52 Z", FIRE, 4),
            shape("M54 50 C52 40 66 38 66 26 C78 36 80 44 74 50 Z", GOLD, 0),
            shape("M10 50 H118 V66 H10 Z", PURPLE), shape("M18 66 H110 V118 H18 Z", "#a7a09a"),
            shape("M30 118 V94 C30 76 62 76 62 94 V118 Z", INK),
            shape("M86 66 L76 82 L88 92 L74 118 L86 118 L98 92 L86 82 L96 66 Z", INK, 2)]


def library(trim):  # a columned hall with a scroll before it
    return [shape("M6 46 L64 8 L122 46 Z", trim), shape("M10 46 H118 V60 H10 Z", "#e6dfcc"),
            shape("M18 60 H34 V108 H18 Z", "#e6dfcc", 4), shape("M94 60 H110 V108 H94 Z", "#e6dfcc", 4),
            shape("M8 108 H120 V122 H8 Z", "#a7a09a"),
            shape("M44 70 H84 V100 H44 Z", "#f2dc9c"), oval(44, 85, 7, 17, "#d9b96a"), oval(84, 85, 7, 17, "#d9b96a"),
            shape("M52 78 H76 V81 H52 Z M52 87 H76 V90 H52 Z", INK, 0)]


def house():  # a house with a pitched roof and its door
    return [shape("M14 62 L64 18 L114 62 Z", "#c0563a"), shape("M24 62 H104 V116 H24 Z", "#e6dfcc"),
            shape("M54 116 V86 H74 V116 Z", INK, 2), shape("M32 74 H46 V88 H32 Z", "#f2dc9c", 3), shape("M82 74 H96 V88 H82 Z", "#f2dc9c", 3)]


def theban_library():
    return library(PURPLE)


def athenian_library():
    return library("#2f62c0")


DRAWINGS = {
    "tooth_field": tooth_field, "sawmill": sawmill, "theban_bone_forge": barracks, "theban_serpent_pit_barracks": pit,
    "tannery": tannery, "watch_tower": watch_tower, "agora_market": agora_market, "wheat_field_patch": wheat_field_patch,
    "athenian_workshop_forge": athenian_workshop_forge, "athenian_pottery_kiln": athenian_pottery_kiln,
    "theban_cracked_forge": theban_cracked_forge,
    "theban_library": theban_library, "athenian_library": athenian_library, "athenian_house": house,
}

if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for name, draw in DRAWINGS.items():
        body = "\n  ".join(draw())
        (OUT / f"{name}.svg").write_text(
            f'<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128">\n  {body}\n</svg>\n')
    print(f"{len(DRAWINGS)} icons in {OUT}")
