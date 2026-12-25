extends Node
## The player's settings, saved between runs in user://settings.cfg. Autoload name: Settings.
## Sound goes straight into Sfx; the views read the rest each time they use it, so a change shows at once.

const IconText := preload("res://scripts/icon_text.gd")
const PATH := "user://settings.cfg"
const WINDOW_SIZES := ["1280x720", "1600x900", "1920x1080", "2560x1440"]
const MENU_SIZES := [1.0, 1.25, 1.5, 2.0]

var path := PATH  # tests point this elsewhere
const DEFAULT_VOLUME_DB := -4.0
var volume_db := DEFAULT_VOLUME_DB
var sound_on := true
var mouse_sens := 1.0   # multiplies the Spartan's look speed
var cursor_look := CursorLook.needed_here()  # steer with a free cursor instead of locking the mouse
var pan_speed := 1.0    # multiplies the strategy camera's scroll speed
var edge_scroll := true
var fullscreen := false
var window_size := ""   # "" = leave the window as it was started
var menu_size := 1.0    # multiplies every menu and line of text, as far as the window has room (net.gd ui_scale)


func _ready() -> void:
	IconText.install()
	read()
	apply_window()
	Net.fit_window()


func _exit_tree() -> void:
	IconText.uninstall()


func read() -> void:
	var f := ConfigFile.new()
	if f.load(path) != OK:
		return
	volume_db = clampf(float(f.get_value("sound", "volume_db", volume_db)), -30.0, 6.0)
	sound_on = bool(f.get_value("sound", "on", sound_on))
	mouse_sens = clampf(float(f.get_value("controls", "mouse_sens", mouse_sens)), 0.2, 3.0)
	cursor_look = bool(f.get_value("controls", "cursor_look", cursor_look))
	pan_speed = clampf(float(f.get_value("controls", "pan_speed", pan_speed)), 0.3, 3.0)
	edge_scroll = bool(f.get_value("controls", "edge_scroll", edge_scroll))
	fullscreen = bool(f.get_value("window", "fullscreen", fullscreen))
	window_size = str(f.get_value("window", "size", window_size))
	var asked := float(f.get_value("window", "menu_size", menu_size))
	menu_size = asked if asked in MENU_SIZES else 1.0


func save() -> void:
	var f := ConfigFile.new()
	f.set_value("sound", "volume_db", volume_db)
	f.set_value("sound", "on", sound_on)
	f.set_value("controls", "mouse_sens", mouse_sens)
	f.set_value("controls", "cursor_look", cursor_look)
	f.set_value("controls", "pan_speed", pan_speed)
	f.set_value("controls", "edge_scroll", edge_scroll)
	f.set_value("window", "fullscreen", fullscreen)
	f.set_value("window", "size", window_size)
	f.set_value("window", "menu_size", menu_size)
	if f.save(path) != OK:
		push_warning("Settings: cannot write %s" % path)


func apply_window() -> void:
	if DisplayServer.get_name() == "headless":
		return
	var full := DisplayServer.window_get_mode() == DisplayServer.WINDOW_MODE_FULLSCREEN
	if fullscreen != full:
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN if fullscreen else DisplayServer.WINDOW_MODE_WINDOWED)
	var wh := window_size.split("x")
	if not fullscreen and wh.size() == 2:
		var size := Vector2i(int(wh[0]), int(wh[1]))
		if size.x >= 640 and size.y >= 360 and size != DisplayServer.window_get_size():
			DisplayServer.window_set_size(size)
			var screen := DisplayServer.window_get_current_screen()
			DisplayServer.window_set_position(DisplayServer.screen_get_position(screen) + (DisplayServer.screen_get_size(screen) - size).max(Vector2i.ZERO) / 2)
