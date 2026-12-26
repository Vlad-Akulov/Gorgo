extends PanelContainer
## The builder's menu: click a Worker and this pops up in the bottom right corner with a picture of everything your city can
## raise; hovering one shows its price and what it is for. Picking one starts placement; the same letter keys work as before. It is only a view: the server
## still decides whether a building may go up.

const SPECS_THEBES := [
	{"kind": 2, "key": "B", "name": "Tooth field", "what": "Click it to raise Runners, Workers, Traders"},
	{"kind": 4, "key": "V", "name": "Sawmill", "what": "Right click it with Workers: they cut wood"},
	{"kind": 5, "key": "N", "name": "Barracks", "what": "Click it to raise Shieldwalls and Slingers"},
	{"kind": 6, "key": "M", "name": "Pit", "what": "Click it to raise Brutes, Drummers, Ballistas"},
	{"kind": 9, "key": "K", "name": "Tannery", "what": "Turns the Spartan's pelts into gear for spearmen"},
	{"kind": 3, "key": "U", "name": "Tower", "what": "Shoots your enemies; 90 s of a Worker's work"},
	{"kind": 11, "key": "Y", "name": "Cracked forge", "what": "Traders bring raw ore; ask Corinth for fire (Q); Workers smelt"},
	{"kind": 12, "key": "L", "name": "Library", "what": "Click it for doctrines, 2 Arms each"},
	{"kind": 13, "key": "W", "name": "House", "what": "Room for 5 more people (12 houses at most)"},
]
const SPECS_ATHENS := [
	{"kind": 2, "key": "B", "name": "Agora", "what": "Click it to raise Workers, Traders, Slingers"},
	{"kind": 7, "key": "V", "name": "Farm", "what": "Right click it with Workers: they grow Grain"},
	{"kind": 8, "key": "N", "name": "Workshop", "what": "Traders bring Grain, 2 make an Arm; raises Pikemen"},
	{"kind": 9, "key": "K", "name": "Tannery", "what": "Turns the Spartan's pelts into gear for Pikemen"},
	{"kind": 10, "key": "M", "name": "Craftsman", "what": "Send Workers: they refine raw ore that is brought here"},
	{"kind": 12, "key": "L", "name": "Library", "what": "Click it for stratagems"},
	{"kind": 13, "key": "W", "name": "House", "what": "Room for 5 more people (12 houses at most)"},
]

const IconButton := preload("res://scripts/ui/icon_button.gd")
const Portraits := preload("res://scripts/ui/portraits.gd")

var view                      # the RTS view (rts_view.gd)
var buttons := {}             # building kind -> IconButton


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	add_theme_stylebox_override("panel", UiKit.panel_style())
	var col := VBoxContainer.new()
	add_child(col)
	col.add_child(UiKit.label("Build", UiKit.FONT_SMALL, UiKit.accent_text()))  # (headed like Corinth's groups)
	var grid := GridContainer.new()
	grid.columns = maxi(4, ceili(_specs().size() / 2.0))  # two rows at most, so it stays low
	col.add_child(grid)
	for spec in _specs():
		var kind: int = spec.kind
		var b := IconButton.new(spec.key, card.bind(kind))
		b.set_picture(Portraits.building(kind, Models.ATHENS_PLAYER if view.athens else 0))
		b.pressed.connect(func(): view.start_build(kind))
		grid.add_child(b)
		buttons[kind] = b
	visible = false


func _specs() -> Array:
	return SPECS_ATHENS if view.athens else SPECS_THEBES


## A building's pop-up: name, key, price, use and why not now.
func card(kind: int) -> Dictionary:
	var me: Dictionary = view.me()
	var price: Array = view.build_price(kind)
	var cost := [[view.coin(), price[0], int(me.get("bronze", 0)) < price[0]]]
	if int(price[1]) > 0:
		cost.append(["wood", price[1], int(me.get("wood", 0)) < price[1]])
	if price.size() > 2:
		cost.append(["adamant", price[2], int(me.get("adamant", 0)) < price[2]])
	for spec in _specs():
		if spec.kind == kind:
			return {"title": spec.name, "key": spec.key, "cost": cost, "body": spec.what, "why": view.build_blocked(kind)}
	return {}


func _process(_dt: float) -> void:
	var builder: Node3D = view.selected_builder()
	visible = builder != null and not view.build_mode and view.cam != null
	if not visible:
		return
	for spec in _specs():
		var b = buttons[spec.kind]
		b.visible = spec.kind == 2 or view.is_scarce()
		b.set_blocked(view.build_blocked(spec.kind) != "")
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
