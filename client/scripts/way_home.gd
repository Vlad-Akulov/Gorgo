class_name WayHome
extends RefCounted
## The one way up out of the Labyrinth (docs/features/labyrinth-prizes.md). In the world: a paved ring set in the ground,
## flat so that nothing can be walked through, with a victory wreath laid in it. The wreath burns gold while the Spartan
## has prizes to get home, and every side sees that. The same wreath marks it on the minimaps.

const KIND := 42  # schema.h kObjWayHome: o[4] what became of the last prizes (1 home, 2 lost), o[5] Kleos carried
const CAMP_KIND := 43
const GOLD := Color(1.0, 0.8, 0.25)
const DULL := Color(0.62, 0.52, 0.3)


static func _mat(c: Color, glow: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.8
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = c
		m.emission_energy_multiplier = glow
	return m


static func _disc(r: float, y: float, m: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := CylinderMesh.new()
	mesh.top_radius = r
	mesh.bottom_radius = r + 0.12
	mesh.height = 0.08
	mesh.radial_segments = 20
	mi.mesh = mesh
	mi.position.y = y
	mi.material_override = m
	return mi


## `over_fog`: the strategy views draw their fog on a sheet just above the ground, and this mark is for every side.
static func make(over_fog := false) -> Node3D:
	var root := Node3D.new()
	root.add_child(_disc(3.4, 0.03, _mat(Color(0.55, 0.52, 0.46), 0.0)))
	root.add_child(_disc(2.7, 0.07, _mat(Color(0.16, 0.14, 0.13), 0.0)))
	var wreath := _mat(DULL, 0.0)
	var leaf := SphereMesh.new()
	leaf.radius = 0.5
	leaf.height = 1.0
	leaf.radial_segments = 8
	leaf.rings = 4
	for side in [-1.0, 1.0]:
		for i in 9:  # two sprigs from the foot of the ring up to an open top
			var a: float = side * (0.2 + i * 0.3)
			for out in [-1.0, 1.0]:
				var l := MeshInstance3D.new()
				l.mesh = leaf
				l.material_override = wreath
				l.scale = Vector3(0.34, 0.12, 0.82 - i * 0.03)
				l.position = Vector3(sin(a), 0.0, cos(a)) * (1.75 + out * 0.22) + Vector3(0, 0.14, 0)
				l.rotation.y = a + side * (PI * 0.5 - out * 0.5)
				root.add_child(l)
	var light := OmniLight3D.new()
	light.position.y = 1.6
	light.omni_range = 8.0
	light.light_color = GOLD
	light.light_energy = 0.0
	root.add_child(light)
	if over_fog:
		wreath.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		wreath.render_priority = 11  # after the fog (rts_view.gd)
		wreath.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	root.set_meta("wreath", wreath)
	root.set_meta("light", light)
	return root


## `carried` Kleos on the way: the wreath and its light beat.
static func update(node: Node3D, carried: int) -> void:
	var wreath: StandardMaterial3D = node.get_meta("wreath")
	var beat := 0.5 + 0.5 * sin(Time.get_ticks_msec() / 220.0)
	wreath.albedo_color = GOLD if carried > 0 else DULL
	wreath.emission_enabled = carried > 0
	wreath.emission = GOLD
	wreath.emission_energy_multiplier = 0.6 + 1.6 * beat
	if wreath.shading_mode == BaseMaterial3D.SHADING_MODE_UNSHADED:
		wreath.albedo_color = DULL.lerp(Color.WHITE, 0.15) if carried <= 0 else GOLD.lerp(Color.WHITE, 0.5 * beat)
	(node.get_meta("light") as OmniLight3D).light_energy = 1.0 + 2.0 * beat if carried > 0 else 0.0


## The same wreath, flat, for a minimap or the HUD: centre `c`, radius `r`.
static func draw_icon(on: CanvasItem, c: Vector2, r: float, carried: int) -> void:
	var colour := GOLD if carried > 0 else DULL
	on.draw_circle(c, r + 2.0, Color(0.05, 0.05, 0.08, 0.85))
	for side in [-1.0, 1.0]:
		for i in 5:
			var a: float = PI * 0.5 + side * (0.3 + i * 0.52)
			var at := c + Vector2.from_angle(a) * r * 0.72
			var along := Vector2.from_angle(a + side * PI * 0.5)
			var across := Vector2.from_angle(a)
			on.draw_colored_polygon(PackedVector2Array([at - along * r * 0.3, at + across * r * 0.2, at + along * r * 0.3, at - across * r * 0.2]), colour)
	if carried > 0:
		var beat := fmod(Time.get_ticks_msec() / 800.0, 1.0)
		on.draw_arc(c, r + 2.0 + r * beat, 0.0, TAU, 24, Color(GOLD, 1.0 - beat), 2.0)
