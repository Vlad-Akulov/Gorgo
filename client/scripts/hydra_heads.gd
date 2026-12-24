extends RefCounted
## What the views make of the Hydra's five heads (schema.h kObjHydraHead): their state from the world message and a
## small health bar over each one, where that head hangs.

const KIND := 27
# as skinned_monster.gd NECKS and objectives.h kHydraNecks: degrees right of dead ahead, height, metres out
const NECKS := [[0.0, 3.1, 1.25], [-48.0, 2.45, 1.55], [48.0, 2.6, 1.5], [-105.0, 1.95, 1.6], [105.0, 2.1, 1.55]]
const WINDING := 1
const STRUCK := 2


## The five heads by number: {hp (percent, 0 = cut off), phase, aim}. Empty when the message carries none.
static func read(objectives: Array) -> Array:
	var out: Array = []
	for o in objectives:
		if int(o[1]) != KIND:
			continue
		if out.is_empty():
			for i in NECKS.size():
				out.append({"hp": 0, "phase": 0, "aim": Vector2(float(o[2]), float(o[3]))})
		out[(int(o[5]) & 7) % NECKS.size()] = {"hp": int(o[4]), "phase": int(o[6]), "aim": Vector2(float(o[2]), float(o[3]))}
	return out


## Hands the heads to the model (which poses its necks by them) and keeps their bars, `width` metres wide.
static func apply(body: Node3D, holder: Node3D, heads: Array, width: float) -> void:
	body.set_meta("heads", heads)
	var bars := holder.get_node_or_null("HeadBars") as Node3D
	if bars == null:
		bars = Node3D.new()
		bars.name = "HeadBars"
		for i in NECKS.size():
			var bearing := deg_to_rad(float(NECKS[i][0]))
			var at := Vector3(sin(bearing), 0, -cos(bearing)) * float(NECKS[i][2]) + Vector3(0, float(NECKS[i][1]) + 0.6, 0)
			for part: Array in [["Back%d" % i, Color(0.08, 0.05, 0.05), 10], ["Fill%d" % i, Color(1.0, 0.55, 0.1) if i >= 3 else Color(0.9, 0.15, 0.1), 11]]:
				var bar := _quad(part[1], part[2])
				bar.name = part[0]
				bar.position = at
				(bar.mesh as QuadMesh).size = Vector2(width, width * 0.16)
				bars.add_child(bar)
		holder.add_child(bars)
	for i in heads.size():
		var frac := float(heads[i]["hp"]) / 100.0
		(bars.get_node("Back%d" % i) as Node3D).visible = frac > 0.0
		var fill := bars.get_node("Fill%d" % i) as MeshInstance3D
		fill.visible = frac > 0.0
		(fill.mesh as QuadMesh).size.x = width * maxf(frac, 0.02)
		(fill.mesh as QuadMesh).center_offset.x = -width * (1.0 - frac) / 2.0


static func _quad(color: Color, priority: int) -> MeshInstance3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.albedo_color = color
	m.no_depth_test = true
	m.render_priority = priority
	var bar := MeshInstance3D.new()
	bar.mesh = QuadMesh.new()
	bar.material_override = m
	bar.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return bar
