## Makes the unit button pictures in assets/icons_units from the battlefield's models. Run it again when a unit's model
## or colours change, on a machine with a display, then look at the pictures:
##   godot --path client --rendering-driver opengl3 -s res://tools/make_unit_icons.gd
extends SceneTree


func _initialize() -> void:
	_run.call_deferred()  # the scripts name the Net autoload, which is only known once the tree runs


func _run() -> void:
	var portraits: Variant = load("res://scripts/ui/portraits.gd")
	var models: Variant = load("res://scripts/models.gd")
	var hud: Variant = load("res://scripts/rts/rts_hud.gd")
	var pictures := {}  # path -> the texture its studio fills
	for city in [["SOW", 0], ["SOW_ATHENS", models.ATHENS_PLAYER]]:
		for spec in hud.get_script_constant_map()[city[0]]:
			pictures[portraits.unit_path(spec.kind, city[1])] = portraits.render_unit(spec.kind, city[1])
	for i in 10:
		await process_frame
	await RenderingServer.frame_post_draw
	for path in pictures:
		pictures[path].get_image().save_png(ProjectSettings.globalize_path(path))
	print("%d unit pictures written" % pictures.size())
	quit()
