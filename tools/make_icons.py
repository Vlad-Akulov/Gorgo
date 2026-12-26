#!/usr/bin/env python3
"""Builds client/assets/icons.ttf, the resource icons (docs/features/resource-icons.md). Needs `pip install fonttools`.

A colour font (COLR) so that an icon is one character inside any piece of text and scales with it. The same font holds
coloured copies of the text font's letters (tools/letters.ttf: A-Z and a-z of Godot's Open Sans SemiBold, Apache 2.0),
so that a resource's or place's name can be written in its own colour wherever text appears."""
import math
import pathlib

from fontTools.colorLib.builder import buildCOLR, buildCPAL
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont

CX, CY = 500, 330  # the middle of an icon: level with the middle of a capital letter


def circle(x, y, r, n=24):
    return [(x + r * math.cos(2 * math.pi * i / n), y + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def oval(x, y, rx, ry, turn=0.0, n=16):
    c, s = math.cos(turn), math.sin(turn)
    pts = [(rx * math.cos(2 * math.pi * i / n), ry * math.sin(2 * math.pi * i / n)) for i in range(n)]
    return [(x + px * c - py * s, y + px * s + py * c) for px, py in pts]


def star(x, y, r, inner):
    return [(x + (r if i % 2 == 0 else inner) * math.cos(math.pi / 2 + math.pi * i / 5),
             y + (r if i % 2 == 0 else inner) * math.sin(math.pi / 2 + math.pi * i / 5)) for i in range(10)]


def bar(a, b, w):
    dx, dy = b[0] - a[0], b[1] - a[1]
    d = math.hypot(dx, dy)
    nx, ny = -dy / d * w / 2, dx / d * w / 2
    return [(a[0] + nx, a[1] + ny), (b[0] + nx, b[1] + ny), (b[0] - nx, b[1] - ny), (a[0] - nx, a[1] - ny)]


DARK = "#141018"
# name: (code point, [(colour, [outline, ...]), ...]) painted in order, the first being the dark rim behind it all.
ICONS = {
    "silver": (0xE000, [(DARK, [circle(CX, CY, 440)]), ("#aab4c4", [circle(CX, CY, 390)]), ("#e8eef8", [circle(CX, CY, 290)]),
                        ("#8c98ac", [circle(CX, CY, 170)]), ("#e8eef8", [circle(CX, CY, 95)])]),
    "drachma": (0xE001, [(DARK, [circle(CX, CY, 440)]), ("#c8901c", [circle(CX, CY, 390)]), ("#ffd352", [circle(CX, CY, 300)]),
                         ("#8a5a08", [[(CX, CY + 210), (CX + 200, CY - 140), (CX - 200, CY - 140)]]), ("#ffd352", [[(CX, CY + 60), (CX + 75, CY - 70), (CX - 75, CY - 70)]])]),
    "wood": (0xE002, [(DARK, [bar((270, 180), (740, 500), 450), circle(270, 180, 225), circle(740, 500, 225)]),
                      ("#8a5328", [bar((270, 180), (740, 500), 360), circle(740, 500, 180)]), ("#e0ac6c", [circle(270, 180, 180)]),
                      ("#a96e3a", [circle(270, 180, 105)]), ("#e0ac6c", [circle(270, 180, 50)])]),
    "grain": (0xE003, [(DARK, [bar((500, -110), (500, 500), 150), oval(500, 650, 120, 175)] +
                        [oval(500 + s * 150, y, 120, 180, -s * 0.7) for s in (-1, 1) for y in (140, 330, 500)]),
                       ("#b8901c", [bar((500, -80), (500, 500), 70)]),
                       ("#ffd94a", [oval(500, 650, 80, 135)] + [oval(500 + s * 150, y, 75, 135, -s * 0.7) for s in (-1, 1) for y in (140, 330, 500)])]),
    "arms": (0xE004, [(DARK, [bar((120, -60), (880, 720), 150), circle(500, 300, 360)]), ("#dfe6ee", [bar((150, -30), (790, 627), 60), [(930, 770), (730, 690), (850, 570)]]),
                      ("#b86a26", [circle(500, 300, 310)]), ("#e69c48", [circle(500, 300, 220)]), ("#7c4214", [circle(500, 300, 80)])]),
    "goods": (0xE005, [(DARK, [oval(500, 230, 400, 370), [(290, 800), (710, 800), (590, 520), (410, 520)]]),
                       ("#c08c56", [oval(500, 230, 345, 315), [(350, 750), (650, 750), (560, 510), (440, 510)]]),
                       ("#7a3f22", [bar((370, 540), (630, 540), 80)]), ("#e3bc84", [oval(380, 270, 70, 150, -0.3)])]),
    "pelts": (0xE006, [(DARK, [[(100, 740), (360, 640), (500, 790), (640, 640), (900, 740), (770, 440), (930, -20), (660, 60), (500, -130), (340, 60), (70, -20), (230, 440)]]),
                       ("#d8a066", [[(180, 660), (375, 575), (500, 700), (625, 575), (820, 660), (695, 440), (840, 60), (640, 130), (500, -40), (360, 130), (160, 60), (305, 440)]]),
                       ("#8c5a30", [oval(500, 330, 90, 210)])]),
    "adamant": (0xE007, [(DARK, [[(500, -130), (50, 450), (260, 770), (740, 770), (950, 450)]]), ("#4a63e0", [[(500, -50), (120, 440), (290, 705), (710, 705), (880, 440)]]),
                         ("#8fb0ff", [[(120, 440), (880, 440), (710, 705), (290, 705)]]), ("#d6e4ff", [[(350, 440), (500, 705), (650, 440)]]),
                         ("#6f8cf4", [[(350, 440), (650, 440), (500, -50)]])]),
    "devotion": (0xE008, [(DARK, [[(500, 820), (780, 450), (850, 190), (720, -40), (500, -130), (280, -40), (150, 190), (220, 450), (350, 340)]]),
                          ("#9a4fe0", [[(500, 720), (720, 420), (780, 190), (675, 10), (500, -60), (325, 10), (220, 190), (270, 390), (375, 270)]]),
                          ("#e7b8ff", [[(500, 420), (630, 160), (590, 30), (500, -10), (410, 30), (370, 160)]])]),
    "kleos": (0xE009, [(DARK, [star(500, 300, 520, 250)]), ("#ffcc33", [star(500, 310, 430, 190)]), ("#fff0a8", [star(500, 310, 200, 95)])]),
    "pop": (0xE00A, [(DARK, [circle(500, 560, 240), [(90, -120), (140, 190), (330, 320), (670, 320), (860, 190), (910, -120)]]),
                     ("#e8d2b4", [circle(500, 560, 180)]), ("#7fb2e8", [[(155, -60), (195, 155), (355, 260), (645, 260), (805, 155), (845, -60)]])]),
    # The Palladium: the wooden Athena, crested, with her spear and round shield, on a plinth.
    "palladium": (0xE00D, [(DARK, [circle(470, 600, 175), oval(470, 770, 250, 90), [(230, -140), (710, -140), (710, 10), (640, 10), (590, 500), (350, 500), (300, 10), (230, 10)],
                                  bar((790, -60), (790, 830), 130), circle(280, 250, 235)]),
                           ("#c8452c", [oval(470, 770, 200, 50)]), ("#d9955a", [circle(470, 590, 120), [(355, 10), (400, 450), (540, 450), (585, 10)]]),
                           ("#e8d2b4", [bar((290, -80), (650, -80), 70), bar((790, -20), (790, 700), 50), [(790, 800), (850, 670), (730, 670)]]),
                           ("#6fdcf2", [circle(280, 250, 175)]), ("#141018", [circle(280, 250, 65)])]),
    # Troops waiting at a building, and its health.
    "queue": (0xE00B, [(DARK, [[(130, -130), (870, -130), (870, 10), (620, 300), (870, 590), (870, 730), (130, 730), (130, 590), (380, 300), (130, 10)]]),
                       ("#e8d2b4", [[(200, 660), (800, 660), (800, 600), (500, 320), (200, 600)], [(200, -60), (800, -60), (800, 0), (500, 280), (200, 0)]]),
                       ("#e0ac3c", [[(360, 540), (640, 540), (500, 400)], [(260, -20), (740, -20), (500, 180)]])]),
    "health": (0xE00C, [(DARK, [circle(300, 450, 270), circle(700, 450, 270), [(50, 350), (500, -150), (950, 350), (500, 500)]]),
                        ("#e0524a", [circle(300, 450, 200), circle(700, 450, 200), [(130, 340), (500, -60), (870, 340), (500, 480)]])]),
    # The city's orders (the icon menus).
    "phalanx": (0xE020, [(DARK, [circle(330, 300, 340), circle(670, 300, 340)]), ("#c8901c", [circle(330, 300, 285)]), ("#8a5a08", [circle(330, 300, 110)]),
                         (DARK, [circle(670, 300, 300)]), ("#ffd352", [circle(670, 300, 260)]), ("#8a5a08", [circle(670, 300, 100)])]),
    "sappers": (0xE021, [(DARK, [bar((170, -80), (720, 600), 220), [(430, 820), (960, 520), (880, 300), (700, 560), (360, 620)]]),
                         ("#a96e3a", [bar((200, -50), (700, 560), 110)]), ("#c8d0dc", [[(470, 760), (890, 530), (850, 420), (690, 620), (440, 660)]])]),
    "hounds": (0xE022, [(DARK, [oval(500, 130, 320, 260), oval(180, 430, 150, 190), oval(390, 650, 150, 200), oval(610, 650, 150, 200), oval(820, 430, 150, 190)]),
                        ("#e0ac6c", [oval(500, 130, 250, 195), oval(180, 430, 90, 130), oval(390, 650, 90, 140), oval(610, 650, 90, 140), oval(820, 430, 90, 130)])]),
    "hecatomb": (0xE023, [(DARK, [[(10, 830), (330, 640), (670, 640), (990, 830), (870, 450), (720, 370), (610, -130), (390, -130), (280, 370), (130, 450)]]),
                          ("#e8e0c8", [[(80, 750), (340, 570), (250, 450), (180, 500)], [(920, 750), (660, 570), (750, 450), (820, 500)]]),
                          ("#b9633a", [[(330, 560), (670, 560), (660, 370), (570, -60), (430, -60), (340, 370)]]), (DARK, [circle(420, 350, 45), circle(580, 350, 45)])]),
    "smugglers": (0xE024, [(DARK, [[(40, 560), (500, 690), (960, 560), (880, 130), (610, 60), (500, 220), (390, 60), (120, 130)]]),
                           ("#8c98ac", [[(110, 500), (500, 610), (890, 500), (830, 190), (640, 140), (500, 330), (360, 140), (170, 190)]]),
                           (DARK, [oval(300, 390, 110, 65, 0.2), oval(700, 390, 110, 65, -0.2)])]),
    "pact": (0xE025, [(DARK, [[(130, -130), (130, 780), (870, 780), (870, -130)]]), ("#eadbb0", [[(200, -60), (200, 710), (800, 710), (800, -60)]]),
                      ("#5a4a2a", [bar((290, 560), (710, 560), 60), bar((290, 420), (710, 420), 60), bar((290, 280), (560, 280), 60)]), ("#c8362c", [circle(640, 80, 130)])]),
    "offering": (0xE026, [(DARK, [[(500, 860), (720, 580), (700, 390), (930, 390), (850, 200), (640, 140), (760, -130), (240, -130), (360, 140), (150, 200), (70, 390), (300, 390), (330, 620)]]),
                          ("#ff9d3c", [[(500, 760), (660, 530), (620, 400), (380, 400), (390, 560)]]), ("#ffe14a", [[(500, 600), (580, 440), (440, 440)]]),
                          ("#c8901c", [[(140, 330), (860, 330), (800, 250), (200, 250)], bar((440, 270), (300, -70), 80), bar((560, 270), (700, -70), 80)])]),
    "guard": (0xE027, [(DARK, [[(130, -130), (130, 500), (260, 740), (500, 850), (740, 740), (870, 500), (870, -130), (590, -130), (590, 220), (410, 220), (410, -130)]]),
                       ("#c8901c", [[(200, -60), (200, 480), (310, 690), (500, 780), (690, 690), (800, 480), (800, -60), (660, -60), (660, 290), (340, 290), (340, -60)]]),
                       (DARK, [[(250, 450), (750, 450), (750, 370), (540, 370), (540, 200), (460, 200), (460, 370), (250, 370)]]), ("#c8362c", [bar((500, 700), (500, 880), 130)])]),
    "plates": (0xE028, [(DARK, [[(60, 640), (330, 800), (500, 660), (670, 800), (940, 640), (840, 420), (770, 450), (770, -130), (230, -130), (230, 450), (160, 420)]]),
                        ("#c8862c", [[(150, 620), (320, 720), (500, 570), (680, 720), (850, 620), (800, 510), (700, 550), (700, -60), (300, -60), (300, 550), (200, 510)]]),
                        ("#7c4214", [bar((500, 500), (500, 20), 60), bar((330, 180), (670, 180), 60)])]),
    "march": (0xE029, [(DARK, [[(200, 820), (620, 820), (620, 340), (940, 170), (940, -130), (200, -130)]]),
                       ("#a96e3a", [[(270, 750), (550, 750), (550, 300), (870, 130), (870, -60), (270, -60)]]), ("#e0ac6c", [bar((270, 600), (550, 600), 70), bar((270, 430), (550, 430), 70), bar((270, 10), (870, 10), 80)])]),
    # World events and the Gods' pacts.
    "comet": (0xE030, [(DARK, [[(30, 820), (520, 640), (900, 440), (890, 40), (500, -70), (240, 210)], circle(630, 240, 320)]),
                       ("#7fd0ff", [[(100, 760), (560, 520), (400, 290)]]), ("#d8f4ff", [circle(630, 240, 240)]), ("#4aa8e0", [circle(630, 240, 130)])]),
    "storm": (0xE031, [(DARK, [circle(300, 560, 260), circle(560, 640, 260), circle(760, 520, 220), bar((300, 450), (760, 450), 200), [(330, 450), (720, 450), (560, 180), (680, 180), (320, -140), (420, 130), (290, 130)]]),
                       ("#8c98ac", [circle(300, 560, 200), circle(560, 640, 200), circle(760, 520, 160), bar((300, 460), (760, 460), 140)]),
                       ("#ffe14a", [[(420, 430), (640, 430), (480, 170), (590, 170), (380, -50), (460, 190), (340, 190)]])]),
    "rain": (0xE032, [(DARK, [circle(300, 600, 260), circle(560, 660, 260), circle(760, 540, 220), bar((300, 480), (760, 480), 200), bar((330, 330), (220, -90), 170), bar((560, 330), (450, -90), 170), bar((800, 330), (690, -90), 170)]),
                      ("#8c98ac", [circle(300, 600, 200), circle(560, 660, 200), circle(760, 540, 160), bar((300, 500), (760, 500), 150)]),
                      ("#7fb2e8", [bar((320, 300), (240, -60), 70), bar((550, 300), (470, -60), 70), bar((790, 300), (710, -60), 70)])]),
    "spring": (0xE033, [(DARK, [[(500, 860), (840, 350), (870, 140), (700, -70), (500, -130), (300, -70), (130, 140), (160, 350)]]),
                        ("#4fd28c", [[(500, 750), (770, 320), (800, 160), (660, -20), (500, -60), (340, -20), (200, 160), (230, 320)]]),
                        ("#ffffff", [bar((500, 40), (500, 380), 110), bar((330, 210), (670, 210), 110)])]),
    "moon": (0xE034, [(DARK, [circle(500, 340, 450)]), ("#e0524a", [circle(500, 340, 390)]), (DARK, [circle(690, 450, 300)])]),
    "swords": (0xE035, [(DARK, [bar((110, -80), (890, 700), 180), bar((890, -80), (110, 700), 180), bar((110, 200), (400, -90), 150), bar((890, 200), (600, -90), 150)]),
                        ("#dfe6ee", [bar((280, 90), (870, 680), 80), bar((720, 90), (130, 680), 80)]),
                        ("#c8901c", [bar((140, -50), (290, 100), 80), bar((860, -50), (710, 100), 80), bar((140, 170), (370, -60), 70), bar((860, 170), (630, -60), 70)])]),
    "temple": (0xE036, [(DARK, [[(20, 500), (500, 850), (980, 500)], [(80, -130), (80, 540), (920, 540), (920, -130)]]),
                        ("#d6c4ff", [[(150, 530), (500, 780), (850, 530)], [(140, 400), (140, 480), (860, 480), (860, 400)], [(140, -70), (140, 10), (860, 10), (860, -70)], bar((260, 0), (260, 410), 110), bar((500, 0), (500, 410), 110), bar((740, 0), (740, 410), 110)])]),
    "quake": (0xE037, [(DARK, [[(20, -130), (20, 520), (980, 520), (980, -130)]]), ("#a98660", [[(80, -70), (80, 450), (920, 450), (920, -70)]]),
                       (DARK, [[(430, 460), (640, 460), (500, 250), (660, 220), (440, -80), (500, 140), (340, 170)]]), ("#e8d2b4", [bar((140, 660), (320, 760), 60), bar((860, 660), (680, 760), 60), bar((500, 640), (500, 800), 60)])]),
    "bow": (0xE038, [(DARK, [bar((300, 800), (640, 620), 170), bar((640, 620), (720, 340), 170), bar((720, 340), (640, 60), 170), bar((640, 60), (300, -110), 170), bar((60, 340), (960, 340), 160)]),
                     ("#cf8e55", [bar((320, 770), (620, 610), 80), bar((620, 610), (700, 340), 80), bar((700, 340), (620, 70), 80), bar((620, 70), (320, -80), 80)]),
                     ("#e8eef8", [bar((100, 340), (860, 340), 50), [(960, 340), (790, 430), (790, 250)]])]),
    "flag": (0xE039, [(DARK, [bar((230, -130), (230, 830), 170), [(230, 830), (960, 640), (230, 260)]]), ("#a96e3a", [bar((230, -80), (230, 780), 70)]),
                      ("#e0524a", [[(280, 750), (840, 610), (280, 340)]])]),
    "trident": (0xE03A, [(DARK, [bar((500, -140), (500, 800), 170), bar((180, 440), (820, 440), 170), bar((190, 440), (190, 780), 170), bar((810, 440), (810, 780), 170), [(500, 920), (640, 700), (360, 700)]]),
                         ("#4ac8d8", [bar((500, -90), (500, 740), 70), bar((200, 440), (800, 440), 70), bar((190, 440), (190, 760), 70), bar((810, 440), (810, 760), 70), [(500, 850), (580, 720), (420, 720)]])]),
    "maze": (0xE03B, [(DARK, [[(40, -130), (40, 820), (960, 820), (960, -130)]]), ("#c8a860", [[(100, -70), (100, 760), (900, 760), (900, -70)]]),
                      (DARK, [bar((240, 620), (770, 620), 80), bar((770, 620), (770, 80), 80), bar((770, 80), (240, 80), 80), bar((240, 80), (240, 460), 80), bar((240, 460), (600, 460), 80), bar((600, 460), (600, 260), 80), bar((600, 260), (420, 260), 80)])]),
    "yes": (0xE03C, [(DARK, [bar((110, 340), (390, 60), 260), bar((390, 60), (900, 640), 260)]), ("#6fe07a", [bar((150, 340), (390, 100), 140), bar((390, 100), (860, 630), 140)])]),
    "no": (0xE03D, [(DARK, [bar((150, -20), (850, 680), 260), bar((850, -20), (150, 680), 260)]), ("#e0524a", [bar((190, 20), (810, 640), 140), bar((810, 20), (190, 640), 140)])]),
    # Places a Trader goes (the route panel).
    "post": (0xE010, [(DARK, [[(60, 450), (500, 830), (940, 450)], [(150, -120), (150, 500), (850, 500), (850, -120)]]),
                      ("#e9d27c", [[(150, 470), (500, 760), (850, 470)]]), ("#c8a860", [[(220, -60), (220, 420), (780, 420), (780, -60)]]),
                      ("#4a3418", [[(390, -60), (390, 230), (610, 230), (610, -60)]])]),
    "port": (0xE011, [(DARK, [circle(500, 660, 170), bar((500, 600), (500, -60), 200), bar((230, 450), (770, 450), 190), bar((130, 230), (500, -50), 210), bar((500, -50), (870, 230), 210)]),
                      ("#ffc78a", [circle(500, 660, 110), bar((500, 600), (500, -40), 90), bar((270, 450), (730, 450), 80), bar((160, 230), (500, -40), 100), bar((500, -40), (840, 230), 100)]),
                      (DARK, [circle(500, 660, 45)])]),
    "exchange": (0xE012, [(DARK, [[(40, 520), (500, 840), (960, 520)], [(70, -130), (70, 90), (930, 90), (930, -130)], bar((220, 40), (220, 540), 190), bar((500, 40), (500, 540), 190), bar((780, 40), (780, 540), 190)]),
                          ("#ff9d3c", [[(150, 550), (500, 780), (850, 550)], [(130, -70), (130, 30), (870, 30), (870, -70)], bar((220, 60), (220, 500), 100), bar((500, 60), (500, 500), 100), bar((780, 60), (780, 500), 100)])]),
    "farm": (0xE013, [(DARK, [[(50, -130), (50, 430), (280, 740), (720, 740), (950, 430), (950, -130)]]), ("#b9d65a", [[(120, -60), (120, 400), (315, 670), (685, 670), (880, 400), (880, -60)]]),
                      ("#3c4a14", [[(350, -60), (350, 300), (650, 300), (650, -60)]]), ("#eef8b0", [bar((380, -30), (620, 270), 45), bar((380, 270), (620, -30), 45)])]),
    "workshop": (0xE014, [(DARK, [bar((180, -90), (640, 480), 210), bar((430, 750), (890, 390), 360)]), ("#a96e3a", [bar((210, -60), (640, 470), 100)]), ("#ff9077", [bar((470, 720), (850, 420), 240)])]),
    "sawmill": (0xE015, [(DARK, [star(500, 300, 520, 390), circle(500, 300, 420)]), ("#cf8e55", [star(500, 300, 450, 350), circle(500, 300, 355)]), ("#f0d0a0", [circle(500, 300, 190)]), (DARK, [circle(500, 300, 80)])]),
    "home": (0xE016, [(DARK, [[(30, 330), (500, 830), (970, 330), (850, 330), (850, -130), (150, -130), (150, 330)]]),
                      ("#c79cf0", [[(160, 370), (500, 740), (840, 370), (780, 370), (780, -60), (220, -60), (220, 370)]]), ("#3a2050", [[(400, -60), (400, 260), (600, 260), (600, -60)]])]),
}

# Names written in their own colour; scripts/icon_text.gd lists them in the same order. Light enough for the dark panels.
NAME_COLOURS = [
    ("silver", "#cfd9ea"), ("wood", "#d9955a"), ("grain", "#b9d65a"), ("arms", "#ff9077"), ("goods", "#d9b08c"), ("pelts", "#ffe14a"),
    ("adamant", "#8fb0ff"), ("devotion", "#d59cff"), ("drachma", "#f2b632"), ("kleos", "#ff9ecb"), ("bronze", "#e0a868"),
    ("post", "#e9d27c"), ("exchange", "#ff9d3c"), ("port", "#ffc78a"),
]
LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
NAMES_AT = 0xE100  # + colour * 64 + place in LETTERS


def draw(outlines):
    pen = TTGlyphPen(None)
    for pts in outlines:
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(pts, pts[1:] + pts[:1]))
        pts = pts if area < 0 else pts[::-1]  # all clockwise, so overlapping parts of a layer stay filled
        pen.moveTo((round(pts[0][0]), round(pts[0][1])))
        for x, y in pts[1:]:
            pen.lineTo((round(x), round(y)))
        pen.closePath()
    return pen.glyph()


def main():
    order, glyphs, cmap, layers, palette = [".notdef", "space"], {".notdef": draw([]), "space": draw([])}, {32: "space"}, {}, []
    for name, (code, parts) in ICONS.items():
        base = "icon_" + name
        order.append(base)
        glyphs[base] = draw([o for _, outs in parts for o in outs])  # what a renderer without colour would show
        cmap[code] = base
        layers[base] = []
        for i, (colour, outs) in enumerate(parts):
            if colour not in palette:
                palette.append(colour)
            layer = f"{base}.{i}"
            order.append(layer)
            glyphs[layer] = draw(outs)
            layers[base].append((layer, palette.index(colour)))
    widths = {}
    text = TTFont(pathlib.Path(__file__).resolve().parent / "letters.ttf")
    shapes, text_map, scale = text.getGlyphSet(), text.getBestCmap(), 1000 / text["head"].unitsPerEm
    for letter in LETTERS:
        source = text_map[ord(letter)]
        pen = TTGlyphPen(None)
        shapes[source].draw(TransformPen(pen, (scale, 0, 0, scale, 0, 0)))
        order.append("ink_" + letter)
        glyphs["ink_" + letter] = pen.glyph()
        widths["ink_" + letter] = round(shapes[source].width * scale)
    for n, (_, colour) in enumerate(NAME_COLOURS):
        if colour not in palette:
            palette.append(colour)
        for i, letter in enumerate(LETTERS):
            base = f"name{n}_{letter}"
            pen = TTGlyphPen(glyphs)
            pen.addComponent("ink_" + letter, (1, 0, 0, 1, 0, 0))
            order.append(base)
            glyphs[base] = pen.glyph()
            cmap[NAMES_AT + n * 64 + i] = base
            widths[base] = widths["ink_" + letter]
            layers[base] = [("ink_" + letter, palette.index(colour))]
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    glyf = fb.font["glyf"]
    fb.setupHorizontalMetrics({g: (widths.get(g, 1060), getattr(glyf[g], "xMin", 0)) for g in order})
    fb.setupHorizontalHeader(ascent=850, descent=-150)  # inside the text font's own, so lines do not grow
    fb.setupNameTable({"familyName": "Gorgo Icons", "styleName": "Regular"})
    fb.setupOS2(sTypoAscender=850, sTypoDescender=-150, usWinAscent=850, usWinDescent=150)
    fb.setupPost()
    fb.font["COLR"] = buildCOLR(layers, version=0)
    fb.font["CPAL"] = buildCPAL([[tuple(int(c[i:i + 2], 16) / 255 for i in (1, 3, 5)) + (1.0,) for c in palette]])
    fb.font["head"].created = fb.font["head"].modified = 0  # the same input gives the same file
    fb.font.recalcTimestamp = False
    out = pathlib.Path(__file__).resolve().parent.parent / "client" / "assets" / "icons.ttf"
    fb.save(out)
    print(out, out.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
