## The old buildings strewn about the map (docs/features/scenery.md): what the client says about them and the little it
## adds to their look. The buildings themselves are placed by godot_map/props/prop_placer.gd.

const KIND := 34  # schema.h kObjScenery: o[4] the watcher plus one, o[5] the SiteKind, o[6] rest left in half seconds
const VILLAGE := 0
const TOWER := 1
const RUIN := 2
const GATE := 3  # not a row: the server cuts harm there, and the client only says so
const MOUTH := 4  # a Labyrinth mouth (the gate itself is drawn by the landmarks)
const HIDE := 5   # not a place: a monster's hide, sold
const TRIPOD := 6  # a city's offering tripod, while its silver is there
const FENCE := 7  # not places: the raw ore off a carrier, sold;
const BROKER := 9 # the cut on pelts
const MOUTH_M := 4.0
const VIEW_M := 110.0  # SceneryConfig::view_m
const DOOR_M := 5.0
const GATE_M := 10.0
const RUIN_M := 6.0
const TOWER_M := 4.5
const VILLAGE_M := 30.0
const TITLES := ["Old village", "Old watch-tower", "Fallen temple", "The broken gate", "Labyrinth mouth", "Hide", "Offering tripod"]


## What it does, to one of `faction` (Net.FACTION_*).
static func what(kind: int, faction: int) -> String:
	var city := faction == Net.FACTION_THEBES or faction == Net.FACTION_ATHENS
	match kind:
		VILLAGE:
			if city:
				return "Step to a door and a villager joins you as a Worker."
			return "Step to a door and the villagers buy 10 Silver of wares." if faction == Net.FACTION_MERCHANTS else "Step to a door for bread and bound wounds: full health."
		TOWER:
			if faction == Net.FACTION_MERCHANTS:
				return "Stand at its foot for 3 s: word from the top sells for 8 Silver."
			return "Stand at its foot for 3 s: you see far round it for 45 s."
		RUIN:
			var prize: String = {Net.FACTION_SPARTA: "40 Drachma", Net.FACTION_THEBES: "10 wood"}.get(faction, "12 Silver")
			return "An offering lies on the altar: %s to the first who comes." % prize
		MOUTH:
			if faction == Net.FACTION_SPARTA:
				return "Your way down. While you are below, nobody else can scavenge at a mouth."
			var find: String = {Net.FACTION_THEBES: "8 wood", Net.FACTION_ATHENS: "6 Silver"}.get(faction, "10 Silver")
			return "Keep a unit here 6 s to bring up %s, unless the Spartan is below. Once every 3 minutes." % find
		TRIPOD:
			if city:
				return "A city's offering. Its silver is there for the Spartan or a Corinthian to take."
			return "Stand here to take the silver off it: %s. Once." % ("15 Drachma" if faction == Net.FACTION_SPARTA else "5 Silver")
	return "Anyone standing between the columns takes a quarter less harm."


## The line said to the side that got something. `value` is the event's: the kind, and what was got above it.
static func got(value: int, faction: int) -> String:
	var n := value >> 4
	match value & 15:
		VILLAGE:
			if faction == Net.FACTION_SPARTA:
				return "The villagers feed you and bind your wounds"
			return "The villagers buy your wares: +%d Silver" % n if faction == Net.FACTION_MERCHANTS else "A villager joins you as a Worker"
		TOWER:
			return "Word from the tower sells: +%d Silver" % n if faction == Net.FACTION_MERCHANTS else "From the tower you see far around for %d s" % n
	if value & 15 == MOUTH:
		return "Brought up from the Labyrinth: +%d %s" % [n, "wood" if faction == Net.FACTION_THEBES else "Silver"]
	if value & 15 == TRIPOD:
		return "Silver off the offering tripod: +%d %s" % [n, "Drachma" if faction == Net.FACTION_SPARTA else "Silver"]
	if value & 15 == FENCE:
		return "A fence buys the raw ore off the carrier: +%d Drachma" % n
	if value & 15 == 8:
		return "Corinth pay you for making an example of a debtor: +%d Drachma" % n
	if value & 15 == BROKER:
		return "Your cut on the pelts sold at your counter: +%d Silver" % n
	if value & 15 == HIDE:
		return "The monster's hide sells: +%d Silver" % n
	var coin := "Drachma" if faction == Net.FACTION_SPARTA else "wood" if faction == Net.FACTION_THEBES else "Silver"
	return "An offering left in the temple: +%d %s" % [n, coin]


static func houses(map_view: Node) -> Array[Vector2]:
	var out: Array[Vector2] = []
	if map_view != null:
		for p: Dictionary in map_view.get("_placements"):
			if p["entity"] == "athenian_house":
				out.append(Vector2(p["pos"].x, p["pos"].z))
	return out


## What shows that a place has something to give: a cook-fire smoking in the village, a bowl of gold on the altar, a
## pennant on a tower someone is watching from. Set `position` to the row's, on the ground, and call update each time.
static func make(kind: int) -> Node3D:
	var root := Node3D.new()
	var sign := Node3D.new()
	sign.name = "Sign"
	root.add_child(sign)
	match kind:
		VILLAGE:
			var smoke := CPUParticles3D.new()
			smoke.position = Vector3(7.0, 0.6, 3.0)
			smoke.amount = 14
			smoke.lifetime = 4.0
			smoke.preprocess = 4.0
			smoke.direction = Vector3.UP
			smoke.spread = 12.0
			smoke.gravity = Vector3(0.15, 0.25, 0.0)
			smoke.initial_velocity_min = 0.8
			smoke.initial_velocity_max = 1.2
			smoke.scale_amount_min = 0.6
			smoke.scale_amount_max = 1.4
			var puff := SphereMesh.new()
			puff.radius = 0.35
			puff.height = 0.7
			puff.radial_segments = 8
			puff.rings = 4
			puff.material = _mat(Color(0.75, 0.74, 0.72, 0.35))
			smoke.mesh = puff
			sign.add_child(smoke)
			var pot := CylinderMesh.new()
			pot.top_radius = 0.55
			pot.bottom_radius = 0.7
			pot.height = 0.5
			_part(sign, pot, Color(0.45, 0.25, 0.15), Vector3(7.0, 0.25, 3.0))
		RUIN:
			var bowl := CylinderMesh.new()
			bowl.top_radius = 0.6
			bowl.bottom_radius = 0.3
			bowl.height = 0.4
			_part(sign, bowl, Color(0.95, 0.76, 0.25), Vector3(0.0, 1.5, 0.0), 0.5)
		TOWER:
			var pole := CylinderMesh.new()
			pole.top_radius = 0.07
			pole.bottom_radius = 0.07
			pole.height = 3.0
			_part(sign, pole, Color(0.4, 0.28, 0.16), Vector3(0.0, 9.0, 0.0))
			var cloth := BoxMesh.new()
			cloth.size = Vector3(1.8, 0.9, 0.06)
			_part(sign, cloth, Color(0.95, 0.85, 0.4), Vector3(0.95, 10.0, 0.0), 0.3)
	return root


static func update(node: Node3D, o: Array) -> void:
	var sign := node.get_node("Sign") as Node3D
	sign.visible = int(o[4]) > 0 if int(o[5]) == TOWER else int(o[6]) == 0 and int(o[5]) != MOUTH


static func _mat(c: Color, glow := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.9
	if c.a < 1.0:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = c
		m.emission_energy_multiplier = glow
	return m


static func _part(root: Node3D, mesh: Mesh, c: Color, pos: Vector3, glow := 0.0) -> void:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = _mat(c, glow)
	mi.position = pos
	root.add_child(mi)
