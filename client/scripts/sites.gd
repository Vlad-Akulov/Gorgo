extends RefCounted
## The places the Spartan is sent to by a pact, a great work or an event. He has no map and gets no marker: Apollo's
## golden arrow turns toward them in his hand (fps/golden_arrow.gd), and words name each by what lies near it.

const WORK_KIND := 29  # its row's owner is in o[6], below 64 (the bits above are schema.h kWorkDropped, kWorkBearer)
const EVENT_KIND := 12
const STAR_EVENT := 2
const BEACON_KIND := 6
const GOLD_KIND := 38  # a heap of Midas' gold
## Events that are over soon and have somewhere to go: the arrow turns to them before anything else.
const CHASES := {27: "the golden deer", 28: "Pandora's jar", 29: "the bronze bull", 30: "the Golden Fleece", 31: "Zeus' thunderbolt", 32: "Eris' apple"}
const PACT_KIND := 9
const DOUSE_TASK := 2  # PactTask::Douse
const WOLF_EVENT := 1
const FAIR_EVENT := 8
const BANNER_KIND := 33  # o[5] 2 waiting at the dock, 3 on his back, 4 fallen; o[6] the seat
const RELIC_KIND := 2  # o[5] its state (1 the Spartan has it); at (0, 0) while carried unseen
const STONE_KIND := 3  # o[4] its number, o[5] 1 lit, o[6] bit 0 the riddle rests
const SCENERY_KIND := 34  # o[5] the SiteKind (1 watch-tower, 2 fallen temple), o[6] rest left
const RELIC_TASK := 10  # PactTask::Relic, Riddle, Visit, Apollo, MineStandard
const RIDDLE_TASK := 11
const VISIT_TASK := 12
const APOLLO_TASK := 13
const MINE_TASK := 14
const ARROW_TASKS := [DOUSE_TASK, RELIC_TASK, RIDDLE_TASK, VISIT_TASK, APOLLO_TASK, MINE_TASK]
const APOLLO := 2  # Favour::Apollo
const MINE_M := 14.0  # tuning::kStandardMineM


## A quest's great animal stands this much bigger than its kind (WorldEventConfig.quarry_size): it is the one its
## task's row follows.
static func quarry_size(w: Dictionary, at: Vector2) -> float:
	for o in w.get("objectives", []):
		if int(o[1]) == WORK_KIND and int(o[5]) in [24, 29] and at.distance_to(Vector2(float(o[2]), float(o[3]))) < 1.5:
			return 1.6
	return 1.0


## [{key, at, name}] for what `player`, a Spartan, is being sent to now. Watch-fires count only while he has cause to
## go to one: a pact to put one out, or all of them burning at once.
static func spartan(w: Dictionary, player: int) -> Array:
	var out := []
	var lit := []
	var beacons := 0
	var douse := false
	var tasks := {}  # his pacts under way
	var carrying := false
	for o in w.get("objectives", []):
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		if kind == EVENT_KIND and CHASES.has(int(o[5])):
			out.append({"key": "chase%d" % int(o[0]), "at": at, "name": CHASES[int(o[5])]})
		elif kind == WayHome.CAMP_KIND:
			out.append({"key": "home%d" % int(o[0]), "at": at, "name": "your camp"})
		elif kind == GOLD_KIND:
			out.append({"key": "chase%d" % int(o[0]), "at": at, "name": "a heap of gold"})
		elif kind == WORK_KIND and int(o[6]) & 63 == player:
			out.append({"key": "work%d" % int(o[0]), "at": at, "name": "where your task sends you"})
		elif kind == BANNER_KIND and int(o[6]) == player and int(o[5]) in [2, 4]:
			out.append({"key": "banner%d" % int(o[0]), "at": at, "name": "your Standard at the dock" if int(o[5]) == 2 else "your fallen Standard"})
		elif kind == EVENT_KIND and int(o[5]) == STAR_EVENT:
			out.append({"key": "star%d" % int(o[0]), "at": at, "name": "the moonstone"})
		elif kind == BEACON_KIND:
			beacons += 1
			if int(o[5]) == 1:
				lit.append({"key": "fire%d" % int(o[0]), "at": at, "name": "a lit watch-fire"})
		elif kind == PACT_KIND and int(o[2]) == player and int(o[5]) & 3 == 1:  # (a pact row: o[2] the player, o[3] the packed terms)
			tasks[int(round(float(o[3]) * 100.0)) & 31] = true
			douse = tasks.has(DOUSE_TASK)
		if kind == BANNER_KIND and int(o[6]) == player and int(o[5]) == 3:
			carrying = true
	if douse or (beacons > 0 and lit.size() == beacons):
		out.append_array(lit)
	out.append_array(_pact_places(w, tasks, carrying))
	return out


## Where his pacts send him: the Palladium, the next riddle stone, a tower or temple with something left, Apollo's
## shrine, and, with a Standard on his back, a mine that has none.
static func _pact_places(w: Dictionary, tasks: Dictionary, carrying: bool) -> Array:
	var out := []
	var lit := 0
	var planted: Array[Vector2] = []
	for o in w.get("objectives", []):
		lit += 1 if int(o[1]) == STONE_KIND and int(o[5]) == 1 else 0
		if int(o[1]) == BANNER_KIND and int(o[5]) == 1:  # (planted rows: o[5] is 1, as a Standard still coming has no row)
			planted.append(Vector2(float(o[2]), float(o[3])))
	for o in w.get("objectives", []):
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		var name := ""
		if kind == RELIC_KIND and tasks.has(RELIC_TASK) and int(o[5]) != 1 and at != Vector2.ZERO:
			name = "the Palladium"
		elif kind == STONE_KIND and tasks.has(RIDDLE_TASK) and int(o[4]) == lit + 1 and int(o[6]) & 1 == 0:
			name = "the next riddle stone"
		elif kind == SCENERY_KIND and tasks.has(VISIT_TASK) and int(o[5]) in [1, 2] and int(o[6]) == 0:
			name = "an old tower or temple"
		if name != "":
			out.append({"key": "pact%d" % int(o[0]), "at": at, "name": name})
	if tasks.has(APOLLO_TASK):
		for r in w.get("shrines", []):
			if int(r[5]) == APOLLO:
				out.append({"key": "pact%d" % int(r[0]), "at": Vector2(float(r[1]), float(r[2])), "name": "Apollo's shrine"})
	if tasks.has(MINE_TASK) and carrying:
		for n in w.get("nodes", []):
			var at := Vector2(float(n[1]), float(n[2]))
			if not planted.any(func(p: Vector2) -> bool: return p.distance_to(at) <= MINE_M):
				out.append({"key": "pact%d" % int(n[0]), "at": at, "name": "a mine"})
	return out


## What the arrow points at for one standing at `from`: {at, name}, or nothing. A passing chase before all (the
## golden deer, a treasure), then his great work,
## his Standard, a fallen star, a fire to put out, what a pact asks, the wolves or a fair, then the Palladium in a
## city's or Corinth's hands. With nowhere to be, it spins.
static func sought(w: Dictionary, player: int, from: Vector2) -> Dictionary:
	var named := spartan(w, player)
	var passing := {}
	var relic := {}  # the Palladium, while a city or Corinth has it and it can be seen
	for o in w.get("objectives", []):
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		if kind == EVENT_KIND and int(o[5]) == WOLF_EVENT:
			passing = {"at": at, "name": "the wolf pack"}
		elif kind == EVENT_KIND and int(o[5]) == FAIR_EVENT:
			passing = {"at": at, "name": "the fair at the port"}
		elif kind == RELIC_KIND and int(o[5]) in [2, 3] and int(o[6]) in [2, 5, 8] and at != Vector2.ZERO:
			relic = {"at": at, "name": "the Palladium"}
	for first: String in ["home", "chase", "work", "banner", "star", "fire", "pact"]:
		var best := {}
		for s: Dictionary in named:
			if str(s.key).begins_with("chase") and from.distance_to(s.at) < 3.0:
				continue  # he is there, or has it in his arms
			if str(s.key).begins_with(first) and (best.is_empty() or from.distance_to(s.at) < from.distance_to(best.at)):
				best = s
		if not best.is_empty():
			return best
	for found: Dictionary in [passing, relic]:
		if not found.is_empty():
			return found
	return {}


## "near the Exchange": the landmark closest to `at`. `map` is the map file's contents, for where the sides start.
static func near(at: Vector2, w: Dictionary, map: Dictionary) -> String:
	var marks := {}
	var tile := float(map.get("tile_size_m", 8.0))
	var starts: Dictionary = map.get("starts", {})
	for side: String in starts:
		marks[{"sparta": "your camp", "thebes": "Thebes", "athens": "Athens"}.get(side, side)] = (Vector2(float(starts[side][0]), float(starts[side][1])) + Vector2(0.5, 0.5)) * tile
	for key: String in ["shop", "port"]:
		var d = w.get(key, null)
		if d is Dictionary:
			marks["the Exchange" if key == "shop" else "the port"] = Vector2(float(d.get("x", 0)), float(d.get("y", 0)))
	var best := ""
	for name: String in marks:
		if best == "" or at.distance_to(marks[name]) < at.distance_to(marks[best]):
			best = name
	return "near " + best if best != "" else ""
