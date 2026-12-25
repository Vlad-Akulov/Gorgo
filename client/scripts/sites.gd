extends RefCounted
## The places the Spartan is sent to by a pact, a great work or an event. He has no map and gets no marker: Apollo's
## golden arrow turns toward them in his hand (fps/golden_arrow.gd), and words name each by what lies near it.

const WORK_KIND := 29  # its row's owner is in o[6]
const EVENT_KIND := 12
const STAR_EVENT := 2
const BEACON_KIND := 6
const PACT_KIND := 9
const DOUSE_TASK := 2  # PactTask::Douse
const WOLF_EVENT := 1
const FAIR_EVENT := 8
const RELIC_KIND := 2  # o[4] is 1 while he carries it
const POST_KIND := 4
const BANNER_KIND := 33  # o[5] 2 waiting at the dock, 4 fallen; o[6] the seat


## [{key, at, name}] for what `player`, a Spartan, is being sent to now. Watch-fires count only while he has cause to
## go to one: a pact to put one out, or all of them burning at once.
static func spartan(w: Dictionary, player: int) -> Array:
	var out := []
	var lit := []
	var beacons := 0
	var douse := false
	for o in w.get("objectives", []):
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		if kind == WORK_KIND and int(o[6]) == player:
			out.append({"key": "work%d" % int(o[0]), "at": at, "name": "your great work's shrine"})
		elif kind == BANNER_KIND and int(o[6]) == player and int(o[5]) in [2, 4]:
			out.append({"key": "banner%d" % int(o[0]), "at": at, "name": "your Standard at the dock" if int(o[5]) == 2 else "your fallen Standard"})
		elif kind == EVENT_KIND and int(o[5]) == STAR_EVENT:
			out.append({"key": "star%d" % int(o[0]), "at": at, "name": "the moonstone"})
		elif kind == BEACON_KIND:
			beacons += 1
			if int(o[5]) == 1:
				lit.append({"key": "fire%d" % int(o[0]), "at": at, "name": "a lit watch-fire"})
		elif kind == PACT_KIND and int(o[2]) == player and int(o[5]) & 3 == 1:  # (a pact row: o[2] the player, o[3] the packed terms)
			douse = douse or int(round(float(o[3]) * 100.0)) & 31 == DOUSE_TASK
	if douse or (beacons > 0 and lit.size() == beacons):
		out.append_array(lit)
	return out


## What the arrow points at for one standing at `from`: {at, name}, or nothing. His great work before all, then the
## relic he carries, a fallen star, a fire to put out, the wolves or a fair; with nowhere to be, the nearest trade post.
static func sought(w: Dictionary, player: int, from: Vector2) -> Dictionary:
	var named := spartan(w, player)
	var shop = w.get("shop", null)
	var post := {}
	var passing := {}
	for o in w.get("objectives", []):
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		if kind == RELIC_KIND and int(o[4]) == 1 and shop is Dictionary:
			named.append({"key": "relic", "at": Vector2(float(shop.get("x", 0)), float(shop.get("y", 0))), "name": "the Exchange, for your relic"})
		elif kind == EVENT_KIND and int(o[5]) == WOLF_EVENT:
			passing = {"at": at, "name": "the wolf pack"}
		elif kind == EVENT_KIND and int(o[5]) == FAIR_EVENT:
			passing = {"at": at, "name": "the fair at the port"}
		elif kind == POST_KIND and (post.is_empty() or from.distance_to(at) < from.distance_to(post.at)):
			post = {"at": at, "name": "the nearest trade post"}
	for first: String in ["work", "relic", "banner", "star", "fire"]:
		var best := {}
		for s: Dictionary in named:
			if str(s.key).begins_with(first) and (best.is_empty() or from.distance_to(s.at) < from.distance_to(best.at)):
				best = s
		if not best.is_empty():
			return best
	return passing if not passing.is_empty() else post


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
