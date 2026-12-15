class_name WeaponNames
extends RefCounted
## Names and flight constants for the Spartan's weapons. The server (game/src/weapons.cpp) decides which three the shop sells
## each match and sends them as codes in the welcome message: code = base * 8 + effect.

const BASES := ["Javelin", "Bow", "Axe", "Maul", "Sword", "Spear"]
const EFFECTS := ["", "Spinning", "Piercing", "Burning", "Chilling", "Heavy"]
const GRAVITY := [9.0, 5.0, 17.0, 0.0, 0.0, 0.0]   # must match WeaponStats::gravity
const MELEE := [false, false, false, true, true, true]
const BLURB := {
	"Spinning": "ranged: bursts where it lands; melee: sweeps all around",
	"Piercing": "ranged: passes through three targets; melee: longer reach",
	"Burning": "sets units alight",
	"Chilling": "halves their speed",
	"Heavy": "hurls them back and stuns",
}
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
	return "%s (%s)%s" % [weapon_name(code), kind, (": " + BLURB[e]) if e != "" else ""]

static func is_melee(code: int) -> bool:
	return MELEE[base_of(code)]
