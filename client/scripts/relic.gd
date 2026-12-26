## The Palladium (docs/features/relic.md): what the relic's row says, and what it does for each side.
## Its objective row: o[4] = how far a foe is through taking it (lying free: half the seconds until it can first be taken), o[5] = where it is, o[6] = whose (a faction; 0 free).
extends RefCounted

const KIND := 2
const DROP_KIND := 40  # where a carrying soldier has to take it: o[6] = the faction carrying (schema.h kObjRelicDrop)
const DROP_COLOR := Color(0.4, 0.9, 1.0)
const LOOSE := 0
const HERO := 1    # on the Spartan's back
const BEARER := 2  # on a city soldier's, on its way home
const HOME := 3    # enshrined: a foe can stand there and take it

const SPARTA := 1
const THEBES := 2
const CORINTH := 5
const ATHENS := 8
const SIDES := {SPARTA: "Sparta", THEBES: "Thebes", CORINTH: "Corinth", ATHENS: "Athens"}


## Its hover text on the minimap, for one of side `me`.
static func line(state: int, side: int, me: int) -> String:
	var who: String = "you" if side == me else str(SIDES.get(side, "somebody"))
	match state:
		HOME:
			return "The Palladium: held by %s" % who
		HERO, BEARER:
			return "The Palladium: carried by %s" % who
	return "The Palladium: lying free"
## What it does for whoever has it (the numbers are objectives.h's).
const BOONS := {
	SPARTA: "its bearer slowly heals out of a fight",
	THEBES: "every soldier Thebes raise comes as two",
	CORINTH: "everything Corinth earn by trade is doubled",
	ATHENS: "no Athenian building or cart can be harmed",
}
