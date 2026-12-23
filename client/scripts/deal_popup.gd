class_name DealPopup
extends CanvasLayer
## The Gods' deals, as the other seats see them (game/include/gorgo/game/gods.h, "Deals"). An offer pops up with what you
## get, what the vow is and what breaking it costs; Y accepts, N refuses (buttons work too). Once accepted, a small tracker
## shows the vow. Rows: objective kind 9 = [id, 9, target_player, deal_id, time_left_pct, vow_running, kleos_earned].

const DEALS := {
	101: {"name": "Athena's Aegis", "get": "You cannot be hurt for 8 seconds and you are healed to full."},
	102: {"name": "Hermes' Purse", "get": "You receive 80 Drachma at once."},
	103: {"name": "Demeter's Harvest", "get": "You receive 15 silver and 7 wood at once."},
	104: {"name": "Ares' Banner", "get": "Every one of your units is healed to full health."},
	105: {"name": "Poseidon's Tide", "get": "You receive 100 Silver at once."},
	106: {"name": "Minos' Descent", "get": "You are dropped into the Labyrinth, healed, and keep 30% more health for the rest of the match."},
	107: {"name": "Hephaestus' Forge", "get": "You receive 30 silver, and every Farm is filled with Grain."},
}
const WRATH := {1: "Lame foot: you are slowed for 8 seconds.", 2: "Bad harvest: your income is halved for 30 seconds.", 5: "Market fever: prices rise for 45 seconds."}
const VOW_KLEOS := 8   # GodConfig.deal_vow_kleos
const VOW_S := 120.0   # GodConfig.deal_vow_s
const OFFER_S := 25.0  # GodConfig.deal_offer_s

var _panel: PanelContainer
var _title: Label
var _body: Label
var _tracker: Label
var _tracker_box: PanelContainer
var _shown_id := -1


func _ready() -> void:
	layer = 70
	_panel = PanelContainer.new()
	_panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.95))
	_panel.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_panel.offset_top = 90
	_panel.visible = false
	add_child(_panel)
	var col := VBoxContainer.new()
	_panel.add_child(col)
	_title = UiKit.label("", UiKit.FONT_HEAD, UiKit.accent_text())
	col.add_child(_title)
	_body = UiKit.label("", UiKit.FONT_SMALL, Color.WHITE)
	_body.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_body.custom_minimum_size = Vector2(520, 0)
	col.add_child(_body)
	var row := HBoxContainer.new()
	col.add_child(row)
	var yes := Button.new()
	yes.text = "Y  Accept the deal"
	yes.pressed.connect(_reply.bind(true))
	row.add_child(yes)
	var no := Button.new()
	no.text = "N  Refuse"
	no.pressed.connect(_reply.bind(false))
	row.add_child(no)
	_tracker_box = PanelContainer.new()
	_tracker_box.add_theme_stylebox_override("panel", UiKit.panel_style(0.9))
	_tracker_box.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_tracker_box.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_tracker_box.offset_top = 56
	_tracker_box.offset_bottom = 56
	_tracker_box.offset_left = -8
	_tracker_box.offset_right = -8
	_tracker_box.visible = false
	add_child(_tracker_box)
	_tracker = UiKit.label("", UiKit.FONT_BODY, Color.WHITE)
	_tracker_box.add_child(_tracker)


func _my_row() -> Array:
	for o in Net.world.get("objectives", []):
		if int(o[1]) == 9 and int(o[2]) == Net.me_player:
			return o
	return []


func _wrath_text() -> String:
	var f: int = int(Net.me_faction)
	return WRATH.get(1 if f == Net.FACTION_SPARTA else (2 if f == Net.FACTION_THEBES or f == Net.FACTION_ATHENS else 5), WRATH[5])


func _process(_dt: float) -> void:
	var row := _my_row()
	_panel.visible = false
	_tracker_box.visible = false
	if row.is_empty():
		_shown_id = -1
		return
	var info: Dictionary = DEALS.get(int(row[3]), {"name": "A deal", "get": "The Gods offer a boon."})
	var left_pct := float(row[4]) / 100.0
	if int(row[5]) == 0:  # an offer stands
		_panel.visible = true
		_title.text = "THE GODS OFFER YOU A DEAL: %s" % info.name
		_body.text = "%s\nThe vow: earn %d Kleos within %d minutes. Keep it and you earn 2 bonus Kleos (and the Gods are pleased). Break it and you suffer: %s\nIgnore it or refuse and nothing happens.  (%d s to decide)" % [info.get, VOW_KLEOS, int(VOW_S / 60.0), _wrath_text(), int(ceil(left_pct * OFFER_S))]
	else:  # the vow is running
		_tracker_box.visible = true
		_tracker.text = "Your vow to the Gods (%s)\nEarn Kleos: %d / %d, %d s left" % [info.name, int(row[6]), VOW_KLEOS, int(ceil(left_pct * VOW_S))]


## While an offer stands, Y and N answer it and go no further (N is also the Barracks).
func _input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if k == null or not _panel.visible or not (k.keycode in [KEY_Y, KEY_N]):
		return
	if k.pressed and not k.echo:
		_reply(k.keycode == KEY_Y)
	get_viewport().set_input_as_handled()


func _reply(accept: bool) -> void:
	Net.send_command({"type": "power", "id": 200 if accept else 201})
