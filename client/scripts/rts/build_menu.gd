extends PanelContainer
## The builder's menu: click a Worker and this pops up beside them with everything your city can raise, its price and
## what it is for. Picking one starts placement; the same letter keys work as before. It is only a view: the server
## still decides whether a building may go up.

const SPECS_THEBES := [
	{"kind": 2, "key": "B", "name": "Tooth field", "what": "Runners, Workers, Traders"},
	{"kind": 4, "key": "V", "name": "Sawmill", "what": "Workers beside it cut wood"},
	{"kind": 5, "key": "N", "name": "Barracks", "what": "Spearmen (Shieldwall) and archers (Slinger)"},
	{"kind": 6, "key": "M", "name": "Pit", "what": "Brutes and Drummers"},
	{"kind": 9, "key": "K", "name": "Tannery", "what": "Works pelts into gear for spearmen"},
]
const SPECS_ATHENS := [
	{"kind": 2, "key": "B", "name": "Agora", "what": "Workers, Traders, Slingers"},
	{"kind": 7, "key": "V", "name": "Farm", "what": "Workers beside it grow Grain"},
	{"kind": 8, "key": "N", "name": "Workshop", "what": "Turns Grain into Arms; raises Hoplites"},
	{"kind": 9, "key": "K", "name": "Tannery", "what": "Works pelts into gear for Hoplites"},
]

var view                      # the RTS view (rts_view.gd)
var _buttons := {}            # building kind -> Button
var _title: Label


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	add_theme_stylebox_override("panel", UiKit.panel_style())
	var col := VBoxContainer.new()
	add_child(col)
	_title = UiKit.label("Build", UiKit.FONT_BODY, UiKit.accent_text())
	col.add_child(_title)
	for spec in (SPECS_ATHENS if view.athens else SPECS_THEBES):
		var b := Button.new()
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.custom_minimum_size = Vector2(330, 44)
		b.focus_mode = Control.FOCUS_NONE
		var kind: int = spec.kind
		b.pressed.connect(func(): view.start_build(kind))
		col.add_child(b)
		_buttons[kind] = b
	visible = false


func _process(_dt: float) -> void:
	var builder: Node3D = view.selected_builder()
	visible = builder != null and not view.build_mode and view.cam != null
	if not visible:
		return
	for spec in (SPECS_ATHENS if view.athens else SPECS_THEBES):
		var b: Button = _buttons[spec.kind]
		b.visible = spec.kind == 2 or view.is_scarce()
		var why: String = view.build_blocked(spec.kind)
		b.disabled = why != ""
		b.tooltip_text = why
		b.text = "%s  %s   %s\n     %s" % [spec.key, spec.name, view.price_text(view.build_price(spec.kind)), spec.what]
	reset_size()
	# Beside the builder, kept on screen and clear of the bars.
	var at: Vector2 = view.cam.unproject_position(builder.global_position) + Vector2(40, -size.y * 0.5)
	var room := get_viewport_rect().size
	position = Vector2(clampf(at.x, 8.0, room.x - size.x - 8.0), clampf(at.y, 206.0, maxf(206.0, room.y - size.y - 230.0)))  # (below the event box and messages)
