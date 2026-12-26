extends Button
## A square picture with its key in the corner; hovering shows the HoverCard. The one button of every icon menu
## (docs/features/icon-menus.md). `about` returns what the card says, asked again while it is open, so prices and the
## reason for greying out stay true.

const HoverCard := preload("res://scripts/ui/hover_card.gd")
const IconText := preload("res://scripts/icon_text.gd")
const SIDE := 68
const TILE := Color(0.62, 0.64, 0.7, 0.3)  # a lighter tile behind the picture, so dark models stand out

var about := Callable()
var _card: PanelContainer
var _picture: TextureRect
var _key: Label
var _symbol: Label
var _badge: Label
var _level: Label
var _held := false  # the card is held open by a key, for a seat whose mouse is locked


func _init(key := "", describe := Callable()) -> void:
	about = describe
	custom_minimum_size = Vector2(SIDE, SIDE)
	focus_mode = Control.FOCUS_NONE
	var tile := ColorRect.new()
	tile.color = TILE
	tile.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 3)
	tile.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(tile)
	_picture = TextureRect.new()
	_picture.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 3)
	_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_picture)
	_key = UiKit.outlined(UiKit.label(key, UiKit.FONT_SMALL, UiKit.GOLD_TEXT), 5)
	_key.position = Vector2(5, 1)
	add_child(_key)
	mouse_entered.connect(_open)
	mouse_exited.connect(_close)
	visibility_changed.connect(_close)


func _ready() -> void:
	set_process(false)  # (only while the card is open)


func set_picture(texture: Texture2D) -> void:
	_picture.texture = texture


func key_text() -> String:
	return _key.text


## The key shown in the corner.
func set_key(text: String) -> void:
	_key.text = text


## One of the game's symbols (icon_text.gd) instead of a picture.
func set_symbol(word: String) -> void:
	if _symbol == null:
		_symbol = UiKit.label("", 38)
		_symbol.set_anchors_preset(Control.PRESET_FULL_RECT)
		_symbol.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		_symbol.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		add_child(_symbol)
		move_child(_symbol, _key.get_index())
	_symbol.text = IconText.icon(word)


## Two symbols side by side, for a run from one place to another (`there` starts with its arrow).
func set_symbols(here: String, there: String) -> void:
	set_symbol("silver")
	_symbol.add_theme_font_size_override("font_size", 28)
	_symbol.text = here + " " + there


## A small number or mark in the bottom right corner: an amount, seconds left, where something goes.
func set_badge(text: String) -> void:
	if _badge == null:
		if text == "":
			return
		_badge = UiKit.outlined(UiKit.label("", UiKit.FONT_SMALL), 5)
		_badge.name = "Badge"
		_badge.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
		_badge.grow_horizontal = Control.GROW_DIRECTION_BEGIN
		_badge.grow_vertical = Control.GROW_DIRECTION_BEGIN
		_badge.offset_right = -4
		_badge.offset_bottom = -2
		add_child(_badge)
	_badge.text = text


## A second small mark, in the top right corner (a level: 2/5).
func set_level(text: String) -> void:
	if _level == null:
		_level = UiKit.outlined(UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED), 5)
		_level.set_anchors_preset(Control.PRESET_TOP_RIGHT)
		_level.grow_horizontal = Control.GROW_DIRECTION_BEGIN
		_level.offset_right = -4
		_level.offset_top = 1
		add_child(_level)
	_level.text = text


## Greyed buttons stay hoverable: the card is where the reason is.
func set_blocked(blocked: bool) -> void:
	disabled = blocked
	for part in [_picture, _symbol]:
		if part != null:
			part.modulate = Color(0.6, 0.6, 0.64) if blocked else Color.WHITE


## Shows the card without the mouse (the Spartan's is locked), or lets it go again.
func hold_open(held: bool) -> void:
	if held:
		_held = true
		if _card == null or not _card.visible:  # (hiding and showing the button closes it)
			_open()
	elif _held:
		_held = false
		_close()


func card() -> PanelContainer:
	return _card


func _open() -> void:
	if not about.is_valid() or not is_visible_in_tree():
		return
	if _card == null:
		_card = HoverCard.new()
		_card.theme = get_tree().root.theme  # (a CanvasLayer between stops it being inherited)
		var front := CanvasLayer.new()  # its own, or a HUD on a higher layer (the status icons) draws over the card
		front.layer = _card_layer()
		add_child(front)
		front.add_child(_card)
	_card.visible = true
	_refresh()
	set_process(true)


## Over every HUD, the pacts and the banners (but under Relations, the Esc help and Settings), and always over the
## layer the button itself is on.
func _card_layer() -> int:
	var at: Node = get_parent()
	while at != null and not at is CanvasLayer:
		at = at.get_parent()
	return maxi(51, (at as CanvasLayer).layer + 1 if at != null else 0)


func _close() -> void:
	if _card != null:
		_card.visible = false
	set_process(false)


func _process(_dt: float) -> void:
	if not is_visible_in_tree():  # (the card's own layer does not hide with the HUD)
		_close()
		return
	_refresh()


func _refresh() -> void:
	_card.fill(about.call())
	_card.place_over(self)
