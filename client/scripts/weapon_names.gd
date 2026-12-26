class_name WeaponNames
extends RefCounted
## Names and flight constants for the Spartan's weapons. The server (game/src/weapons.cpp) decides which three the shop sells
## each match and sends them as codes in the welcome message: code = base * 8 + effect.

const BASES := ["Javelin", "Bow", "Axe", "Maul", "Sword", "Spear"]
const EFFECTS := ["", "Spinning", "Piercing", "Burning", "Chilling", "Heavy", "Arcing", "Thirsting"]
const GRAVITY := [9.0, 5.0, 17.0, 0.0, 0.0, 0.0]   # must match WeaponStats::gravity
const MELEE := [false, false, false, true, true, true]
const ARC_DEG := [0.0, 0.0, 0.0, 110.0, 130.0, 28.0]   # must match WeaponStats::arc_deg
const BLURB := {
	"Spinning": "bursts where it lands",
	"Piercing": "passes through three targets",
	"Burning": "sets units alight",
	"Chilling": "halves their speed",
	"Heavy": "hurls them back and stuns",
	"Arcing": "the blow jumps to a second unit nearby",
	"Thirsting": "each kill heals you",
}
## The two effects that do something else in a melee weapon.
const MELEE_BLURB := {"Spinning": "sweeps all around", "Piercing": "longer reach"}
const TRICK := {1: "above ground hold to draw, let go to loose", 2: "the hardest throw, knocks men back", 3: "jump and swing to slam all round",
	4: "every third cut sweeps all round", 5: "bash, then thrust for a lance blow"}
const PRICES := [70, 110, 150]   # Drachma, shop slots 1..3

static func base_of(code: int) -> int:
	return clampi(code / 8, 0, BASES.size() - 1)

static func effect_of(code: int) -> int:
	return clampi(code % 8, 0, EFFECTS.size() - 1)

static func weapon_name(code: int) -> String:
	var e: String = EFFECTS[effect_of(code)]
	return ((e + " ") if e != "" else "") + BASES[base_of(code)]

static func describe(code: int) -> String:
	var e: String = EFFECTS[effect_of(code)]
	var kind := "melee" if MELEE[base_of(code)] else "thrown"
	var trick: String = TRICK.get(base_of(code), "")
	return "%s (%s%s)%s" % [weapon_name(code), kind, (", " + trick) if trick != "" else "", (": " + (MELEE_BLURB.get(e, BLURB[e]) if MELEE[base_of(code)] else BLURB[e])) if e != "" else ""]

static func is_melee(code: int) -> bool:
	return MELEE[base_of(code)]
