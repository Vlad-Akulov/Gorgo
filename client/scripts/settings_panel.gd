class_name SettingsPanel
extends CanvasLayer
## The settings screen, over the menu or a running match (from the menu or the Esc help). Every change applies at once;
## closing saves. Usage: SettingsPanel.open(get_tree())

const W := 560


static func open(tree: SceneTree) -> SettingsPanel:
	var p := SettingsPanel.new()
	tree.root.add_child(p)
	return p


func _ready() -> void:
	layer = 70
	process_mode = Node.PROCESS_MODE_ALWAYS
	add_to_group(UiKit.COVER)
	var dim := ColorRect.new()
	dim.color = Color(0.03, 0.02, 0.06, 0.85)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(dim)
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(center)
	var panel := PanelContainer.new()
	var sb := UiKit.panel_style(0.98)
	sb.set_content_margin_all(18)
	panel.add_theme_stylebox_override("panel", sb)
	center.add_child(panel)
	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(W, 0)
	col.add_theme_constant_override("separation", 8)
	panel.add_child(col)
	col.add_child(UiKit.label("Settings", 30, UiKit.accent_text()))

	_head(col, "Sound")
	_toggle(col, "Sound (F8)", Settings.sound_on, func(on: bool) -> void:
		Settings.sound_on = on
		Sfx.set_enabled(on))
	_slider(col, "Volume (F9 / F10)", -30.0, 6.0, 1.0, Settings.volume_db,
		func(v: float) -> String: return "%d%%" % roundi((v + 30.0) / 36.0 * 100.0),
		func(v: float) -> void:
			Settings.volume_db = v
			Sfx.master_db = v)
	_head(col, "Controls")
	_slider(col, "Mouse look speed", 0.2, 3.0, 0.05, Settings.mouse_sens, _times,
		func(v: float) -> void: Settings.mouse_sens = v)
	_toggle(col, "Mouse won't lock: steer with cursor", Settings.cursor_look, func(on: bool) -> void: Settings.cursor_look = on)
	_slider(col, "Camera scroll speed", 0.3, 3.0, 0.1, Settings.pan_speed, _times,
		func(v: float) -> void: Settings.pan_speed = v)
	_toggle(col, "Scroll at the screen edge", Settings.edge_scroll, func(on: bool) -> void: Settings.edge_scroll = on)
	_head(col, "Window")
	_toggle(col, "Fullscreen", Settings.fullscreen, func(on: bool) -> void:
		Settings.fullscreen = on
		Settings.apply_window())
	var sizes := OptionButton.new()
	sizes.add_item("As started")
	for s in Settings.WINDOW_SIZES:
		sizes.add_item(s)
	sizes.selected = Settings.WINDOW_SIZES.find(Settings.window_size) + 1
	sizes.item_selected.connect(func(i: int) -> void:
		Settings.window_size = "" if i == 0 else Settings.WINDOW_SIZES[i - 1]
		Settings.apply_window())
	_row(col, "Window size", sizes)
	var menus := OptionButton.new()
	menus.name = "MenuSize"
	for s in Settings.MENU_SIZES:
		menus.add_item("%d%%" % roundi(s * 100.0))
	menus.selected = Settings.MENU_SIZES.find(Settings.menu_size)
	var row := _row(col, "Menu size", menus)
	var fits := UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED)
	row.add_child(fits)
	var say := func() -> void:
		var room := Net.ui_scale(Vector2(get_tree().root.size), Settings.menu_size)
		fits.text = "" if is_equal_approx(room, Settings.menu_size) else "this window fits %d%%" % floori(room * 100.0)
	menus.item_selected.connect(func(i: int) -> void:
		Settings.menu_size = Settings.MENU_SIZES[i]
		Net.fit_window()
		say.call())
	get_tree().root.size_changed.connect(say)
	tree_exiting.connect(func() -> void: get_tree().root.size_changed.disconnect(say))
	say.call()

	var done := Button.new()
	done.text = "Done (Esc)"
	done.custom_minimum_size = Vector2(200, 40)
	done.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	done.pressed.connect(close)
	col.add_child(done)


## While this is up, keys go nowhere else (Esc would also toggle the help underneath).
func _input(event: InputEvent) -> void:
	if event is InputEventKey:
		if event.pressed and not event.echo and event.keycode == KEY_ESCAPE:
			close()
		get_viewport().set_input_as_handled()


func is_open() -> bool:
	return not is_queued_for_deletion()


func close() -> void:
	Settings.save()
	queue_free()


static func _times(v: float) -> String:
	return "x%.2f" % v


func _head(col: VBoxContainer, text: String) -> void:
	col.add_child(UiKit.label(text, UiKit.FONT_HEAD, UiKit.accent_text()))


func _row(col: VBoxContainer, name: String, control: Control) -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	var l := UiKit.label(name, UiKit.FONT_BODY, UiKit.TEXT)
	l.custom_minimum_size = Vector2(230, 0)
	row.add_child(l)
	control.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(control)
	col.add_child(row)
	return row


func _toggle(col: VBoxContainer, name: String, on: bool, changed: Callable) -> void:
	var b := CheckButton.new()
	b.button_pressed = on
	b.toggled.connect(changed)
	_row(col, name, b)


func _slider(col: VBoxContainer, name: String, lo: float, hi: float, step: float, value: float, text: Callable, changed: Callable) -> void:
	var s := HSlider.new()
	s.min_value = lo
	s.max_value = hi
	s.step = step
	s.value = value
	s.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	var row := _row(col, name, s)
	var shown := UiKit.label(text.call(value), UiKit.FONT_BODY, UiKit.MUTED)
	shown.custom_minimum_size = Vector2(60, 0)
	row.add_child(shown)
	s.value_changed.connect(func(v: float) -> void:
		shown.text = text.call(v)
		changed.call(v))
