extends SceneTree
## xvfb-run godot --path client --rendering-driver opengl3 -s res://tests/shot_pocket.gd -- <out.png> [mode] [hover_x,hover_y] [select] [near]
var feed: PocketFeed

func feed_first_intruder() -> Vector2i:
	return feed.snapshot()["intruders"][0]["cell"]

func _init() -> void:
	var args := OS.get_cmdline_user_args()
	var out: String = args[0] if args.size() > 0 else "/tmp/pocket.png"
	var mode: String = args[1] if args.size() > 1 else "move"
	feed = PocketFeed.fake()
	feed.advance(40)
	var hover: Vector2i = Vector2i(34, 33)
	if args.size() > 2:
		var p := (args[2] as String).split(",")
		hover = Vector2i(int(p[0]), int(p[1]))
	if args.size() > 4 and args[4] == "near":
		feed.snapshot()["intruders"][0]["cell"] = Vector2i(29, 33)   # a cover cell, in sight of unit 1
	if mode == "attack" and args.size() <= 2:
		hover = feed_first_intruder()
	var sel: int = int(args[3]) if args.size() > 3 else 0
	root.size = Vector2i(1280, 720)
	var v := PocketView.new()
	v.feed = feed
	v.mode = mode
	v.selected = sel
	v.hover = hover
	v.size = Vector2(1280, 720)
	root.add_child(v)
	for i in 4:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out)
	quit()
