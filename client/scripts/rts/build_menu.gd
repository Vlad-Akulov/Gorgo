extends PanelContainer
## The builder's menu: click a Worker and this pops up in the bottom right corner with everything your city can raise, its price and
## what it is for. Picking one starts placement; the same letter keys work as before. It is only a view: the server
## still decides whether a building may go up.

const SPECS_THEBES := [
	{"kind": 2, "key": "B", "name": "Tooth field", "what": "Runners, Workers, Traders"},
	{"kind": 4, "key": "V", "name": "Sawmill", "what": "Send Workers to cut wood"},
	{"kind": 5, "key": "N", "name": "Barracks", "what": "Spearmen (Shieldwall) and archers (Slinger)"},
	{"kind": 6, "key": "M", "name": "Pit", "what": "Brutes, Drummers and Ballistas"},
	{"kind": 9, "key": "K", "name": "Tannery", "what": "Works pelts into gear for spearmen"},
	{"kind": 3, "key": "U", "name": "Tower", "what": "Shoots your enemies; 90 s of a Worker's work"},
]
const SPECS_ATHENS := [
	{"kind": 2, "key": "B", "name": "Agora", "what": "Workers, Traders, Slingers"},
	{"kind": 7, "key": "V", "name": "Farm", "what": "Send Workers to grow Grain"},
	{"kind": 8, "key": "N", "name": "Workshop", "what": "Turns Grain into Arms; raises Hoplites"},
	{"kind": 9, "key": "K", "name": "Tannery", "what": "Works pelts into gear for Hoplites"},
	{"kind": 10, "key": "M", "name": "Craftsman", "what": "Workers refine raw adamantium"},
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
	dock(self, view)


## Both pop-up menus stand in one place: the bottom right corner, above whatever is already there (the Relations button,
## the order panel where the window is too narrow for both) and left of the Gods' and Merchants' panel.
static func dock(menu: Control, rts) -> void:
	menu.add_to_group("corner_menu")  # (the pact offer steps aside for these)
	var room := menu.get_viewport_rect().size
	var right := room.x - 8.0
	var bottom := room.y - 40.0  # (the Relations button)
	var side: Control = rts.side_panel.get_node_or_null("SidePanel") if rts.side_panel != null else null
	if side != null and side.visible:
		right = side.position.x - 8.0
	var x := maxf(8.0, right - menu.size.x)
	var orders: Control = rts.hud.bottom_panel
	if orders != null and orders.visible and orders.position.x + orders.size.x > x:
		bottom = minf(bottom, orders.position.y - 6.0)
	menu.position = Vector2(x, maxf(48.0, bottom - menu.size.y))  # (never over the top bar)
