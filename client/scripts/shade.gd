extends Object
## Soldiers risen as shades (Dragon's Teeth) keep their own body, so a side can tell what each is, and are painted as
## the restless dead are (monster_shade, tools/assets/blender/shade.py): dark as night, burning magenta at the edges,
## the feet gone to mist, swaying where it stands. The Labyrinth's and the dens' Spartoi are bone and stay as they are.

const CODE := """
shader_type spatial;
render_mode blend_mix, unshaded, depth_draw_never, cull_back;
varying float high;
void vertex() {
	vec3 at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	high = at.y - NODE_POSITION_WORLD.y;
	vec3 sway = vec3(sin(TIME * 1.7 + at.y * 2.3), 0.6 + 0.5 * sin(TIME * 1.1), cos(TIME * 1.4 + at.y * 2.9)) * 0.11;
	VERTEX += inverse(mat3(MODEL_MATRIX)) * sway;
}
void fragment() {
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 1.5);
	ALBEDO = mix(vec3(0.16, 0.02, 0.22), vec3(1.0, 0.12, 0.6), rim);
	ALPHA = mix(0.80, 1.0, rim) * mix(0.15, 1.0, smoothstep(0.0, 0.9, high));
}
"""

static var _paint: ShaderMaterial


## Every frame is fine: it only touches what has not been painted yet (parts can be made after the model).
static func dress(model: Node, on: bool) -> void:
	if model == null or not on:
		return
	if _paint == null:
		var code := Shader.new()
		code.code = CODE
		_paint = ShaderMaterial.new()
		_paint.shader = code
	var meshes: Array = model.find_children("*", "GeometryInstance3D", true, false)
	if model is GeometryInstance3D:
		meshes.append(model)
	for m: GeometryInstance3D in meshes:
		if m.material_override == null:
			m.material_override = _paint
			m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
