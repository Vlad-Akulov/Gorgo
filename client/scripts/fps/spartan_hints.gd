class_name SpartanHints
extends Control
# Onboarding layer for the Spartan: an always-visible objective box, contextual
# prompts (stripping a mine, plant a Standard, respawn), and markers / edge
# arrows pointing at the nearest Theban mine and the player's own Standards.
# Numbers match docs/prototype.md: mine strip 4 s alone within 8 m (+3 Kleos),
# a held Standard +1 Kleos per 4 s, max 2 Standards.

const Scenery := preload("res://scripts/scenery.gd")
const IconText := preload("res://scripts/icon_text.gd")
const MINE_RADIUS := 8.0
const RAID_TIME := 4.0
const GOLD := Color(1.0, 0.82, 0.35)
const STANDARD_COL := Color(0.45, 0.8, 1.0)
const ALARM_COL := Color(1.0, 0.3, 0.2)

var camera: Camera3D
var _objective: Label
var _prompt: Label
const SPAWN_PLACES := ["Home", "The port", "The Exchange", "The edge of the map"]  # weapons.h kSpawnItemBase + index
var _spawn_pick := 0  # the place asked for while fallen, 1..4; 0 = none yet
var _hint_at: Dictionary = {}  # idle reminder -> when it was last brought up (ms)
const HINT_SHOWN_MS := 10000   # an idle reminder says its piece and leaves the view clear
const HINT_AGAIN_MS := 90000
var _mine_t: Vector3 = Vector3.ZERO
var _mine_valid := false
var _mine_dist := 0.0
var _standards: Array = []
var _standard_hp := {}    # building id -> hp last seen
var _standard_hit := {}   # building id -> when it last lost hp (ms)
const STANDARD_ALARM_MS := 4000
var _shrines: Array = []   # [Vector3 pos, capture_pct, cooldown_s]
var _objs: Array = []      # [Vector3 pos, color, label]
var _maze_goal: Label      # what to do in the Labyrinth, empty on the surface
const THREAD_COL := Color(1.0, 0.85, 0.3)
const HEART_COL := Color(1.0, 0.35, 0.3)
var _carrying := false
var _taking := 0  # percent of the way to taking the Palladium from a shrine he stands at
const WAY_OUT := ["Drachma and goods", "a chest of Drachma", "the glory of the bull (Kleos)", "a merchant's bales of goods"]  # maze_server.cpp kShares
var _prize := 0  # which of them this visit's way out holds
var _carried := []  # treasure not yet got out: silver, goods, Kleos
var _shop_valid := false
var _shop_t := Vector3.ZERO
var _shop_dist := 1e9
var _money: Label
var _weapon: Label
var _abilities: Label

const CRY_COOLDOWN := 25.0     # seconds, game/include/gorgo/game/sim.h AbilityConfig
var _sale_at := -10000  # when the passing note below was set (ms)
var _sale_note := ""
var _bars := 0  # adamantium in hand, to notice the moment one is won
const SHOP_REACH := 8.0
const SHRINE_RADIUS := 5.0
const Holy := preload("res://scripts/holy.gd")
const BEAST_COL := Color(1.0, 0.45, 0.35)
const RELIC_COL := Color(0.45, 0.95, 1.0)
const STONE_COL := Color(1.0, 0.95, 0.5)
const SHRINE_COL := Color(0.6, 1.0, 0.6)
const SHOP_COL := Color(1.0, 0.6, 0.9)

const TRADER_REACH := 6.0
var money_label: Label  # set by the view before this node is added
var _trader_id := 0   # a Theban Trader within reach (0 = none)
var _goods := 0
var _market_name := ""   # "post" or "dock" while the hero stands within sell reach of one (server: spartan_market_reach 8 m)

func _unhandled_key_input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if k == null or not k.pressed or k.echo or UiKit.covered(get_tree()):
		return
	# Fallen: the number keys choose where to stand up.
	if int((Net.world.get("me", {}) as Dictionary).get("hero_alive", 1)) == 0 and k.keycode >= KEY_1 and k.keycode < KEY_1 + SPAWN_PLACES.size():
		_spawn_pick = k.keycode - KEY_1 + 1
		Net.send_command({"t": "cmd", "type": "buy", "item": 30 + _spawn_pick})
		return
func _spawn_menu(danger: int) -> String:
	var lines := ["Where will you stand up?  (keys 1-4; left alone, the safest)"]
	for i in SPAWN_PLACES.size():
		lines.append("%s %d  %s%s" % [">" if _spawn_pick == i + 1 else " ", i + 1, SPAWN_PLACES[i], "   - enemies close by" if danger >> i & 1 else ""])
	return "\n".join(lines)


## Advice nobody asked for is shown for a while, then stays away until it is worth saying again.
func _idle_hint(key: String, text: String) -> String:
	var now := Time.get_ticks_msec()
	if not _hint_at.has(key) or now - int(_hint_at[key]) > HINT_AGAIN_MS:
		_hint_at[key] = now
	return text if now - int(_hint_at[key]) < HINT_SHOWN_MS else ""


func _ready() -> void:
	Net.new_match.connect(func() -> void:
		_standard_hp.clear()
		_standard_hit.clear()
		_hint_at.clear())
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.72))
	panel.position = Vector2(14, 64)  # under the standard top bar
	panel.add_to_group("top_left")  # the status icons stack below it (status_icons.gd)
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(panel)
	_objective = Label.new()
	_objective.add_theme_font_size_override("font_size", 14)
	_objective.add_theme_color_override("font_color", Color(0.95, 0.95, 1))
	_objective.text = "Shrines: stand 6 s\nStrip Theban mines: 4 s\nStandards: order, fetch, E\nLost? Hold R for the golden arrow\nTrade at the striped stalls: T\nLit Theban fire: stand alone in the ring\nEsc: help"
	panel.add_child(_objective)
	_abilities = Label.new()
	_abilities.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)  # with the health and Standards below them, at any height
	_abilities.offset_left = 24
	_abilities.offset_top = -160
	_abilities.add_theme_font_size_override("font_size", 17)
	_abilities.add_theme_color_override("font_color", Color(0.95, 0.95, 1.0))
	_abilities.add_theme_color_override("font_outline_color", Color.BLACK)
	_abilities.add_theme_constant_override("outline_size", 5)
	_abilities.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_abilities)
	_money = money_label  # the standard top bar's purse (made by the view)

	_weapon = Label.new()
	_weapon.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	_weapon.offset_left = 24
	_weapon.offset_top = -124
	_weapon.add_theme_font_size_override("font_size", 18)
	_weapon.add_theme_color_override("font_color", Color(0.85, 1.0, 0.85))
	_weapon.add_theme_color_override("font_outline_color", Color.BLACK)
	_weapon.add_theme_constant_override("outline_size", 5)
	_weapon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_weapon)

	_prompt = Label.new()
	_prompt.set_anchors_preset(Control.PRESET_CENTER)
	_prompt.position = Vector2(-370, 90)
	_prompt.custom_minimum_size = Vector2(740, 0)
	_prompt.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART  # the long reminders ran off the right of the screen
	_prompt.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_prompt.add_theme_font_size_override("font_size", 24)
	_prompt.add_theme_color_override("font_color", GOLD)
	_prompt.add_theme_color_override("font_outline_color", Color.BLACK)
	_prompt.add_theme_constant_override("outline_size", 7)
	_prompt.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_prompt)

	_maze_goal = Label.new()
	_maze_goal.position = Vector2(20, 72)  # the surface reminder's place, which is hidden down here
	_maze_goal.size = Vector2(420, 0)
	_maze_goal.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_maze_goal.add_theme_font_size_override("font_size", 17)
	_maze_goal.add_theme_color_override("font_color", Color(1, 0.92, 0.6))
	_maze_goal.add_theme_color_override("font_outline_color", Color.BLACK)
	_maze_goal.add_theme_constant_override("outline_size", 6)
	_maze_goal.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_maze_goal)

var _age := 0.0
var intro: IntroBanner  # while the first-run card is up it says all this, and the two overlapped

func _process(dt: float) -> void:
	_age += dt
	var hero: Array = Net.local_hero()
	var below := hero.size() > 2 and MazeView.inside(float(hero[1]))
	_objective.get_parent().visible = _age < 45.0 and not below and not is_instance_valid(intro)  # the reminder fades; Esc has the full list
	var w: Dictionary = Net.world
	var me: Dictionary = w.get("me", {})
	_mine_valid = false
	_standards.clear()
	_shrines.clear()
	_objs.clear()
	_maze_goal.text = ""
	_maze_goal.visible = not is_instance_valid(intro)  # the first-run card stands in the same place
	_carrying = false
	_taking = 0
	_shop_valid = false
	var shop = w.get("shop", null)
	var season := 1
	if shop is Dictionary:
		season = int(shop.get("season", 1))
	var wcur := int(me.get("weapon", 0))
	var held := "Javelin" if wcur == 0 else WeaponNames.weapon_name(wcur)
	_weapon.text = "Weapon: %s%s" % [held, "     [Tab] next weapon" if not (me.get("arsenal", []) as Array).is_empty() else "     (buy more at the shop)"]
	_goods = int(me.get("goods", 0))
	var rare := ""  # what only you can bring to the cities: named up here as well as at the shop
	if int(me.get("pelts", 0)) > 0: rare += "     Pelts %d" % int(me.get("pelts", 0))
	if int(me.get("adamant", 0)) > 0: rare += "     Adamantium %d" % int(me.get("adamant", 0))
	_money.text = "Drachma %d     Goods %d%s     Season %d%s" % [int(me.get("drachma", 0)), _goods, rare, season, "  (build-up)" if season <= 2 else ""]
	if hero.size() < 8:
		_prompt.text = ""
		queue_redraw()
		return
	var hp := Vector2(float(hero[1]), float(hero[2]))
	if hero.size() > 12:  # [..., reserved]: the war cry's cooldown in the high nibble (15 = just used)
		var cry := (int(hero[12]) >> 4) & 15
		_abilities.text = "Q  War cry  %s" % ("ready" if cry == 0 else "%d s" % ceili(cry / 15.0 * CRY_COOLDOWN))
	var dead := (int(hero[7]) & 8) != 0 or int(hero[6]) <= 0
	if dead:
		_prompt.text = _spawn_menu(int(me.get("spawn_danger", 0)))  # under the large countdown
		queue_redraw()
		return
	_spawn_pick = 0

	# nearest Theban-owned mine
	var best = null
	var best_d := 1e9
	for n in w.get("nodes", []):
		if int(n[3]) != 2:
			continue
		var d := hp.distance_to(Vector2(float(n[1]), float(n[2])))
		if d < best_d:
			best_d = d
			best = n
	if best != null:
		_mine_valid = true
		_mine_dist = best_d
		_mine_t = Vector3(float(best[1]), 2.5, float(best[2]))

	# own Standards (building kind 1 owned by me)
	for b in w.get("buildings", []):
		if int(b[4]) == 1 and int(b[8]) == Net.me_player:
			var id := int(b[0])
			if int(b[3]) < int(_standard_hp.get(id, 0)):
				if Time.get_ticks_msec() - int(_standard_hit.get(id, -STANDARD_ALARM_MS)) >= STANDARD_ALARM_MS:
					Sfx.play("alarm")
				_standard_hit[id] = Time.get_ticks_msec()
			_standard_hp[id] = int(b[3])
			var alarm: bool = Time.get_ticks_msec() - int(_standard_hit.get(id, -STANDARD_ALARM_MS)) < STANDARD_ALARM_MS
			_standards.append([Vector3(float(b[1]), 3.0, float(b[2])), alarm])

	for r in w.get("shrines", []):
		if hp.distance_to(Vector2(float(r[1]), float(r[2]))) > 90.0 and int(r[4]) > 0:
			continue
		_shrines.append([Vector3(float(r[1]), 2.5, float(r[2])), int(r[3]), int(r[4]), int(r[5])])
	var stone_next := 1
	var maze_rows := 0
	var shards_total := 0
	var shards_taken := 0
	var riddle_rest := false
	for o in w.get("objectives", []):
		var kind := int(o[1])
		var p3 := Vector3(float(o[2]), 2.5, float(o[3]))
		var d := hp.distance_to(Vector2(p3.x, p3.z))
		if kind == 15:
			_prize = int(o[6])
		if kind == 3:
			riddle_rest = (int(o[6]) & 1) == 1
			if int(o[5]) == 1:
				stone_next = maxi(stone_next, int(o[4]) + 1)
			if not riddle_rest and d < 70.0:
				_objs.append([p3, STONE_COL if int(o[5]) == 0 else Color(0.6, 0.6, 0.6), "STONE %d%s" % [int(o[4]), " (done)" if int(o[5]) == 1 else ""]])
		elif kind == 12 and [1, 4, 5, 7, 8, 9, 11].has(int(o[5])) and not MazeView.inside(hp.x):  # a world event with a place, up in the light
			var names := {1: "ARES' WOLF PACK", 4: "ADAMANT VEIN", 5: "THE PORT (shut)", 7: "SPRING", 8: "THE PORT (fair)", 9: "GOLDEN FIELD", 11: "ARENA"}
			_objs.append([Vector3(p3.x, 2.5, p3.z), Color(1.0, 0.8, 0.4), "%s  %dm  %d s" % [names[int(o[5])], int(d), int(o[6])], true])
		elif (kind == 7 or kind == 8) and d < 400.0 and not HadesView.inside(hp.x):  # Labyrinth goals: shards (4) and the heart of the maze
			maze_rows += 1
			if kind == 8:
				_carried = [int(o[4]) * 5, int(o[6]), int(o[5]) >> 1]
			if kind == 7:
				shards_total += 1
				if int(o[5]) == 0:
					_objs.append([Vector3(p3.x, 1.6, p3.z), THREAD_COL, "THREAD SHARD  %dm" % int(d)])
				else:
					shards_taken += 1
			elif (int(o[5]) & 1) == 0:  # the higher bits are the Kleos he carries
				_objs.append([Vector3(p3.x, 1.6, p3.z), HEART_COL, "THE HEART  %dm  (the Minotaur lairs here)" % int(d)])
		elif (kind == 17 or kind == 18) and int(o[5]) == 0 and d < 40.0:  # filled Labyrinth rooms, once near
			_objs.append([Vector3(p3.x, 1.6, p3.z), Color(0.5, 0.75, 1.0) if kind == 17 else Color(1.0, 0.75, 0.3), "%s  %dm" % ["SHRINE (stand to heal)" if kind == 17 else "TREASURE", int(d)]])
		elif kind == 15 and int(o[5]) == 0 and d < 400.0 and not HadesView.inside(hp.x):
			_objs.append([Vector3(p3.x, 1.6, p3.z), Color(0.4, 1.0, 0.7), "THE WAY OUT  %dm  (prize)" % int(d)])
		elif kind == 1 and (int(o[5]) & 1) == 0 and d < 60.0:
			if FpsModels.beast_kind(o) >= 8:  # a flier: the marker rides with it
				p3.y += FpsModels.FLIGHT_HEIGHT[(int(o[5]) >> 2) & 3]
			_objs.append([p3, BEAST_COL, "%s %d%%" % ["CERBERUS" if HadesView.inside(p3.x) else ("HYDRA" if (int(o[6]) & 128) != 0 else "BEAST"), int(o[4])]])
		elif kind == 24 and int(o[4]) == 0 and not HadesView.inside(hp.x):
			_objs.append([Vector3(p3.x, 4.5, p3.z), Color(0.75, 0.5, 1.0), "HADES  %dm" % int(d)])
		elif kind == 2:
			_carrying = int(o[5]) == 1
			if d <= 4.0 and int(o[5]) == 3 and int(o[6]) != 1:
				_taking = int(o[4])
			if (int(o[5]) == 0 or (int(o[5]) == 3 and int(o[6]) != 1)) and not MazeView.inside(hp.x):
				_objs.append([p3, RELIC_COL, "PALLADIUM  %dm" % int(d)])
	if maze_rows > 0:
		_maze_goal.text = "LABYRINTH: open the shards (%d / %d) for loot and Kleos, reach THE HEART for Kleos. Find THE WAY OUT: this visit it holds %s and adamantium. Treasure grows room by room and is yours once you get out: gate (F) keeps it, the way out adds half. Death loses it, a goring spills half. Beware beasts and glowing floors; hallways move behind you." % [shards_taken, shards_total, WAY_OUT[_prize % WAY_OUT.size()]]
		var sack := []
		for k in _carried.size():
			if int(_carried[k]) > 0:
				sack.append("%d %s" % [_carried[k], ["Drachma", "goods", "Kleos"][k]])
		if not sack.is_empty():
			_maze_goal.text = "CARRYING %s\n%s" % [", ".join(sack), _maze_goal.text]
	if shop is Dictionary:
		_shop_valid = true
		_shop_t = Vector3(float(shop.get("x", 0)), 3.0, float(shop.get("y", 0)))
		_shop_dist = hp.distance_to(Vector2(_shop_t.x, _shop_t.z))
	var prompt := ""
	_trader_id = 0
	for u in w.get("units", []):
		if int(u[5]) == 7 and hp.distance_to(Vector2(float(u[1]), float(u[2]))) <= TRADER_REACH:
			_trader_id = int(u[0])
	var near_shrine = null
	for r in _shrines:
		if hp.distance_to(Vector2(r[0].x, r[0].z)) <= SHRINE_RADIUS:
			near_shrine = r
	_market_name = ""
	var market_d := 8.0
	for o in w.get("objectives", []):
		if int(o[1]) == 4:
			var dd := hp.distance_to(Vector2(float(o[2]), float(o[3])))
			if dd <= market_d:
				market_d = dd
				_market_name = "post"
	var port = w.get("port", null)
	if port is Dictionary and hp.distance_to(Vector2(float(port.get("x", 0)), float(port.get("y", 0)))) <= market_d:
		_market_name = "dock"
	var at_shop := _shop_valid and _shop_dist <= SHOP_REACH
	var near_stone = null
	for o in w.get("objectives", []):
		if int(o[1]) == 3 and (int(o[6]) & 1) == 0 and hp.distance_to(Vector2(float(o[2]), float(o[3]))) <= 8.0:
			near_stone = o
	var scenery := "" if below else _scenery_line(w, hp)
	if at_shop:
		prompt = "T: trade at the Exchange" if bool(shop.get("open", true)) else "The shop is closed (looted)"
	elif _trader_id != 0 and _goods > 0:
		prompt = "T: trade with the Trader"
	elif _market_name != "" and _goods > 0:
		prompt = "T: trade at the %s" % _market_name
	elif _taking > 0:
		prompt = "Taking the Palladium: %d%%" % _taking
	elif not below and best != null and best_d <= MINE_RADIUS:  # (before anything else near by: this is what standing here does)
		prompt = mine_line(best, w.get("units", []), float(best[4]))
	elif scenery != "" and near_stone == null and near_shrine == null:
		prompt = scenery
	elif near_stone != null:
		prompt = "Stone %d. Light 1, 2, 3 for %s. Anyone may take the next" % [int(near_stone[4]), Holy.answer(int(near_stone[6]) >> 1)]
	elif near_shrine != null:
		prompt = "%s's shrine rests: %d s" % [Holy.god(near_shrine[3]), near_shrine[2]] if near_shrine[2] > 0 else "%s's shrine: %d%%  (%s)" % [Holy.god(near_shrine[3]), near_shrine[1], Holy.gift(near_shrine[3], true)]
	elif below:
		pass  # shops, Standards and mines are all up on the surface
	elif _shop_valid and int(me.get("drachma", 0)) >= 40 and bool(shop.get("open", true)):
		prompt = _idle_hint("shop", "You have %d Drachma: spend it at the SHOP (the Corinthian Exchange, %s)" % [int(me.get("drachma", 0)), _way(_shop_t)])
	elif (int(me.get("standards", 0)) >> 2) & 7 == 3:  # one in hand
		prompt = _idle_hint("standard", "Press E to plant your Standard" + ("   |   mines sit where Theban guards gather" if best != null else ""))
	elif not below and _near_a_mine(w, hp):
		prompt = "Thebes do not hold this mine: nothing to strip"
	elif best != null:
		prompt = _idle_hint("mine", "Explore for a Theban mine: guards gather around them")
	var haul := []  # what is waiting to be sold: say which way the buyers are
	if int(me.get("pelts", 0)) > 0: haul.append("pelts")
	if int(me.get("adamant", 0)) > 0: haul.append("adamantium")
	if not haul.is_empty() and _shop_valid and _shop_dist > SHOP_REACH and not below and _trader_id == 0:
		if prompt.begins_with("You have"):
			prompt = ""  # the haul matters more than spare Drachma, and it goes to the same place
		var sell := _idle_hint("sell " + ",".join(haul), "Sell your %s at the Exchange (%s) or to a Theban Trader" % [" and ".join(haul), _way(_shop_t)])
		if sell != "":
			prompt += ("\n" if prompt != "" else "") + sell
	var bars := int(me.get("adamant", 0))
	if bars > _bars and below:
		_sale_note = "Adamantium in hand: carry it out by a gate and sell it"
		_sale_at = Time.get_ticks_msec()
	_bars = bars
	if below and bars > 0 and not HadesView.inside(hp.x):  # the nearest way out, as the crow flies
		var out = null
		for p in Net.maze.get("portals", []):
			var at := Vector2(float(p[2]), float(p[3]))
			if out == null or hp.distance_to(at) < hp.distance_to(out):
				out = at
		if out != null:
			_objs.append([Vector3(out.x, 2.0, out.y), Color(0.5, 0.9, 1.0), "WAY OUT  %dm" % int(hp.distance_to(out))])
	if not below:
		for p in Net.maze.get("portals", []):
			_objs.append([Vector3(float(p[0]), 4.5, float(p[1])), Color(0.95, 0.7, 0.35), "LABYRINTH (adamantium)  %dm" % int(hp.distance_to(Vector2(float(p[0]), float(p[1]))))])
	if int(me.get("pelts", 0)) + int(me.get("adamant", 0)) > 0:  # who would rather see him arrive than dead
		var safe_from: Array = me.get("city_safe", [0, 0])
		var who: Array[String] = []
		for i in 2:
			if int(safe_from[i]) == 1:
				who.append(["Thebes", "Athens"][i])
		if not who.is_empty():
			prompt += "\nSafe passage from %s: their fighters let you by, and they pay half again" % " and ".join(who)
	if Time.get_ticks_msec() - _sale_at < 3000 and _sale_note != "":
		prompt += "\n" + _sale_note
	elif Time.get_ticks_msec() - _sale_at >= 3000:
		_sale_note = ""
	_prompt.text = "" if int(w.get("match", {}).get("phase", 1)) == 2 else prompt  # the result card has the middle of the screen
	queue_redraw()

## What stands between him and stripping this mine. Every Theban or other unit within its ring counts, as the server
## counts them, also one out of sight behind the rock: so say which way the nearest one is.
func mine_line(mine: Array, units: Array, percent: float) -> String:
	var at := Vector2(float(mine[1]), float(mine[2]))
	var guards := 0
	var nearest := Vector2.ZERO
	var near_d := 1e9
	var hero: Array = Net.local_hero()
	var me := at if hero.size() < 3 else Vector2(float(hero[1]), float(hero[2]))
	for u in units:
		var p := Vector2(float(u[1]), float(u[2]))
		if p.distance_to(at) > MINE_RADIUS:
			continue
		guards += 1
		if me.distance_to(p) < near_d:
			near_d = me.distance_to(p)
			nearest = p
	if guards == 0:
		return "Stripping the mine: %.1f / %.0f s" % [percent * RAID_TIME / 100.0, RAID_TIME]
	var where := "" if camera == null else ": " + _way(Vector3(nearest.x, 0, nearest.y))
	return "Clear the %d %s still at this mine to strip it (nearest%s)" % [guards, "guard" if guards == 1 else "guards", where]


func _near_a_mine(w: Dictionary, hp: Vector2) -> bool:
	return w.get("nodes", []).any(func(n: Array) -> bool: return hp.distance_to(Vector2(float(n[1]), float(n[2]))) <= MINE_RADIUS)


## How far and which way, in words: "about 80 m, to your left".
func _way(at: Vector3) -> String:
	if camera == null:
		return ""
	var flat := Vector2(at.x, at.z)
	var a := CombatFx.bearing(camera, flat)
	var side := "ahead" if absf(a) < PI * 0.25 else ("behind you" if absf(a) > PI * 0.75 else ("to your right" if a > 0.0 else "to your left"))
	return "about %d m, %s" % [int(flat.distance_to(Vector2(camera.global_position.x, camera.global_position.z))), side]


func _draw() -> void:
	if camera == null:
		return
	var hero: Array = Net.local_hero()
	if hero.size() > 2 and MazeView.inside(float(hero[1])):
		return  # no waypoints in the Labyrinth: what is down there is found by looking
	for r in _shrines:
		_marker(r[0], SHRINE_COL if r[2] == 0 else Color(0.5, 0.5, 0.5), "SHRINE %s" % ("" if r[2] == 0 else "(rests)"))
	for ob in _objs:
		_marker(ob[0], ob[1], ob[2], ob.size() > 3 and bool(ob[3]))
	if _shop_valid:
		_marker(_shop_t, SHOP_COL, "SHOP  %dm" % int(_shop_dist))
	if _mine_valid and _mine_dist > MINE_RADIUS:
		_marker(_mine_t, GOLD, "MINE  %dm" % int(_mine_dist))
	for st in _standards:
		var at: Vector3 = st[0]
		var d := 0.0
		if hero.size() > 2:
			d = Vector2(float(hero[1]), float(hero[2])).distance_to(Vector2(at.x, at.z))
		var alarm: bool = st[1]  # it pays Kleos while it stands: say when it is being torn down
		_marker(at, ALARM_COL if alarm else STANDARD_COL, "%s  %dm" % ["STANDARD UNDER ATTACK" if alarm else "STANDARD", int(d)], true)

## Things in the world are found by looking, not by following arrows: a marker only appears once the thing
## is within `sight` metres and on screen. Only the player's own Standards still get an edge arrow.
const SIGHT := 90.0

## A point exactly level with the camera has no place on screen (the engine logs an error every frame for it): take it
## a hand's breadth further ahead, which keeps it far off to the same side.
static func off_camera_plane(cam: Camera3D, p: Vector3) -> Vector3:
	var ahead := -cam.global_basis.z
	return p + ahead * 0.1 if absf((p - cam.global_position).dot(ahead)) < 0.05 else p

func _marker(p: Vector3, col: Color, text: String, edge_arrow := false) -> void:
	text = IconText.mark(text)
	if not edge_arrow and camera.global_position.distance_to(p) > SIGHT:
		return
	var sz := get_viewport_rect().size
	p = off_camera_plane(camera, p)
	var behind := camera.is_position_behind(p)
	var sp := camera.unproject_position(p)
	var margin := 48.0
	var on_screen := not behind and sp.x > margin and sp.x < sz.x - margin and sp.y > margin and sp.y < sz.y - margin
	var font := ThemeDB.fallback_font
	if on_screen:
		# diamond over the target plus a label
		var pts := PackedVector2Array([sp + Vector2(0, -14), sp + Vector2(10, 0), sp + Vector2(0, 14), sp + Vector2(-10, 0)])
		draw_colored_polygon(pts, col)
		draw_polyline(PackedVector2Array([pts[0], pts[1], pts[2], pts[3], pts[0]]), Color.BLACK, 2.0)
		draw_string_outline(font, sp + Vector2(-200, -22), text, HORIZONTAL_ALIGNMENT_CENTER, 400, 14, 5, Color.BLACK)  # wide: long names were cut off
		draw_string(font, sp + Vector2(-200, -22), text, HORIZONTAL_ALIGNMENT_CENTER, 400, 14, col)
		return
	if not edge_arrow:
		return
	# off screen: arrow on the screen edge toward the target
	var dir := sp - sz * 0.5
	if behind:
		dir = -dir
	if dir.length() < 1.0:
		dir = Vector2(0, 1)
	dir = dir.normalized()
	var half := sz * 0.5 - Vector2(margin, margin)
	var k := minf(half.x / maxf(absf(dir.x), 0.001), half.y / maxf(absf(dir.y), 0.001))
	var pos := sz * 0.5 + dir * k
	var side := Vector2(-dir.y, dir.x)
	var tri := PackedVector2Array([pos + dir * 18, pos - dir * 10 + side * 14, pos - dir * 10 - side * 14])
	draw_colored_polygon(tri, col)
	draw_polyline(PackedVector2Array([tri[0], tri[1], tri[2], tri[0]]), Color.BLACK, 2.0)
	var tp := pos - dir * 34 - Vector2(130, -5)
	tp.x = clampf(tp.x, 4.0, sz.x - 264.0)  # wide: "THE PORT (shut)  90m" was cut off
	draw_string_outline(font, tp, text, HORIZONTAL_ALIGNMENT_CENTER, 260, 14, 5, Color.BLACK)
	draw_string(font, tp, text, HORIZONTAL_ALIGNMENT_CENTER, 260, 14, col)


## The old building he is standing by, and what it does for him; "" away from them all.
func _scenery_line(w: Dictionary, hp: Vector2) -> String:
	for o in w.get("objectives", []):
		if int(o[1]) != Scenery.KIND:
			continue
		var kind := int(o[5])
		if kind > Scenery.RUIN:  # (a Labyrinth mouth: he knows what it is for)
			continue
		var d := hp.distance_to(Vector2(float(o[2]), float(o[3])))
		var reach: float = [Scenery.VILLAGE_M, Scenery.TOWER_M + 4.0, Scenery.RUIN_M + 3.0][kind]
		if d > reach or (kind == Scenery.VILLAGE and d <= Scenery.TOWER_M + 4.0):
			continue
		var rest := int(o[6]) * 2
		var line: String = "%s: %s" % [Scenery.TITLES[kind], Scenery.what(kind, Net.FACTION_SPARTA)]
		return "%s: nothing more for %d s" % [Scenery.TITLES[kind], rest] if rest > 0 else line
	return ""
