class_name AttackFx
extends Node3D
## Placeholder visuals for the monsters' special attacks, fed by the client bridge's `fx` rows (docs/bridge.md):
## [entity_id, shape, x_cm, y_cm, heading, owner_agent, size_cm, age]. The server does the damage; this only draws it.
##   0 projectile: a glowing ball that flies along `heading` at `size_cm` cm/s (it is moved between packets)
##   1 cone (breath): a flat fan, `size_cm` long, ±30 degrees, that fades in half a second
##   2 ring (stomp): a flat disc of radius `size_cm` that grows and fades
##   3 streak (charge): a flat strip `size_cm` long along the charge line
## All are unshaded and translucent so they read on any terrain; real effects replace the materials later.
## A world message is the complete picture: any effect not in it is freed.

const SHAPE_PROJECTILE := 0
const SHAPE_CONE := 1
const SHAPE_RING := 2
const SHAPE_STREAK := 3
const LIFE_TICKS := 10.0  # the server keeps cones, rings and streaks for 10 ticks at 20 Hz
const CONE_HALF := TAU / 12.0  # 30 degrees, the server's cone

var nodes := {}  # entity id -> {node, shape, velocity (m/s, Godot XZ), age}
var _map: MapData


func setup(map: MapData) -> AttackFx:
	_map = map
	return self


## Feed a "world" message. Returns how many effects are alive.
func apply_world_message(world: Dictionary) -> int:
	var seen := {}
	for row in world.get("fx", []):
		var id := int(row[0])
		seen[id] = true
		_apply(id, int(row[1]), Vector2(int(row[2]), int(row[3])) / 100.0, int(row[4]), float(int(row[6])) / 100.0, int(row[7]))
	for id in nodes.keys():
		if not seen.has(id):
			_free(id)
	return nodes.size()


func _apply(id: int, shape: int, pos_m: Vector2, heading: int, size_m: float, age: int) -> void:
	var lift := 1.3 if shape == SHAPE_PROJECTILE else 0.12
	var ground := maxf(_map.height_at(pos_m), _map.sea_level_m)
	var gpos := _map.to_godot(pos_m, ground + lift)
	var yaw := WanderRoute.yaw_for_heading(heading)
	if not nodes.has(id):
		var node := _make_node(shape, size_m)
		add_child(node)
		var rad := WanderRoute.heading_rad(heading)
		nodes[id] = {"node": node, "shape": shape, "velocity": Vector3(cos(rad), 0.0, sin(rad)) * size_m if shape == SHAPE_PROJECTILE else Vector3.ZERO, "age": float(age), "size": size_m}
	var e: Dictionary = nodes[id]
	var n: Node3D = e["node"]
	n.rotation = Vector3(0.0, yaw, 0.0)
	n.position = gpos
	if shape == SHAPE_STREAK:
		n.position += -n.transform.basis.z * (size_m * 0.5)  # the box is centred: start it at the monster
	e["age"] = float(age)
	_style(e)


## Between packets: projectiles keep flying, the rest age so they fade smoothly.
func advance(dt: float) -> void:
	for id in nodes:
		var e: Dictionary = nodes[id]
		var n: Node3D = e["node"]
		e["age"] = float(e["age"]) + dt * 20.0
		if e["shape"] == SHAPE_PROJECTILE:
			n.position += (e["velocity"] as Vector3) * dt
		else:
			_style(e)


func _style(e: Dictionary) -> void:
	var shape: int = e["shape"]
	if shape == SHAPE_PROJECTILE:
		return
	var t := clampf(float(e["age"]) / LIFE_TICKS, 0.0, 1.0)
	var n: MeshInstance3D = e["node"]
	var m := n.material_override as StandardMaterial3D
	m.albedo_color.a = 0.65 * (1.0 - t)
	if shape == SHAPE_RING:
		var s := lerpf(0.35, 1.0, minf(t * 2.5, 1.0))
		n.scale = Vector3(s, 1.0, s)


func _free(id: int) -> void:
	(nodes[id]["node"] as Node).queue_free()
	nodes.erase(id)


func _material(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.albedo_color = c
	return m


func _make_node(shape: int, size_m: float) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	match shape:
		SHAPE_PROJECTILE:
			var s := SphereMesh.new()
			s.radius = 0.3
			s.height = 0.6
			mi.mesh = s
			mi.material_override = _material(Color(1.0, 0.55, 0.15, 1.0))
		SHAPE_CONE:
			mi.mesh = cone_mesh(size_m, CONE_HALF)
			mi.material_override = _material(Color(1.0, 0.4, 0.1, 0.65))
		SHAPE_RING:
			var c := CylinderMesh.new()
			c.top_radius = size_m
			c.bottom_radius = size_m
			c.height = 0.08
			mi.mesh = c
			mi.material_override = _material(Color(0.85, 0.7, 0.35, 0.65))
		_:
			var b := BoxMesh.new()
			b.size = Vector3(2.0, 0.08, size_m)
			mi.mesh = b
			mi.material_override = _material(Color(0.9, 0.2, 0.2, 0.65))
	return mi


## A flat fan with its apex at the origin pointing along local -Z.
static func cone_mesh(length_m: float, half_angle: float, segments: int = 10) -> ArrayMesh:
	var verts := PackedVector3Array()
	var idx := PackedInt32Array()
	verts.append(Vector3.ZERO)
	for i in range(segments + 1):
		var a := lerpf(-half_angle, half_angle, float(i) / float(segments))
		verts.append(Vector3(sin(a) * length_m, 0.0, -cos(a) * length_m))
	for i in range(segments):
		idx.append_array([0, i + 1, i + 2])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh
