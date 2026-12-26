extends Translation
## A small picture in front of every resource's name, in every seat (docs/features/resource-icons.md).
##
## The icons are characters of a colour font (assets/icons.ttf, built by tools/make_icons.py) hung behind the game's text
## font. This is registered as the game's translation, so every Label, Button and tooltip gets them without being asked,
## and `text` itself stays as written. Text drawn by hand (`draw_string`, Label3D) goes through `mark`.

const FONT := preload("res://assets/icons.ttf")
## Where each name's coloured letters start: NAMES_AT + 64 x its place in tools/make_icons.py NAME_COLOURS.
const NAMES_AT := 0xE100
const COLOURS := {
	"silver": 0, "wood": 1, "timber": 1, "sawmill": 1, "sawmills": 1, "grain": 2, "farm": 2, "farms": 2, "arm": 3, "arms": 3,
	"workshop": 3, "workshops": 3, "goods": 4, "pelt": 5, "pelts": 5, "adamant": 6, "adamantium": 6, "devotion": 7, "drachma": 8,
	"kleos": 9, "bronze": 10, "post": 11, "posts": 11, "trade": 11, "exchange": 12, "market": 12, "port": 13,
}
const ICONS := {
	"silver": 0xE000, "bronze": 0xE000, "drachma": 0xE001, "wood": 0xE002, "timber": 0xE002, "grain": 0xE003,
	"arm": 0xE004, "arms": 0xE004, "goods": 0xE005, "pelt": 0xE006, "pelts": 0xE006, "adamant": 0xE007,
	"adamantium": 0xE007, "devotion": 0xE008, "kleos": 0xE009, "pop": 0xE00A, "queue": 0xE00B, "health": 0xE00C,
	"palladium": 0xE00D,
	"phalanx": 0xE020, "sappers": 0xE021, "hounds": 0xE022, "first fruits": 0xE023, "smugglers": 0xE024, "pact": 0xE025,
	"offering": 0xE026, "guard": 0xE027, "plates": 0xE028, "march": 0xE029,
	"comet": 0xE030, "storm": 0xE031, "rain": 0xE032, "spring": 0xE033, "moon": 0xE034, "swords": 0xE035, "temple": 0xE036,
	"quake": 0xE037, "bow": 0xE038, "flag": 0xE039, "trident": 0xE03A, "maze": 0xE03B, "yes": 0xE03C, "no": 0xE03D,
	# (places: shown only where asked for by name, as on the Trader's route panel)
	"post": 0xE010, "port": 0xE011, "exchange": 0xE012, "farm": 0xE013, "workshop": 0xE014, "sawmill": 0xE015, "home": 0xE016,
}
const PLACES := ["post", "port", "exchange", "farm", "workshop", "sawmill", "home"]

static var _words: RegEx
static var _installed: Translation


## Taken out before the game quits: Godot crashes on exit if a scripted translation outlives its script.
static func uninstall() -> void:
	if _installed != null:
		TranslationServer.remove_translation(_installed)
		_installed = null


static func icon(word: String) -> String:
	return char(ICONS[word.to_lower()])


## The word in the colour of the thing it names (itself if it has none).
static func paint(word: String) -> String:
	var n: int = COLOURS.get(word.to_lower(), -1)
	if n < 0:
		return word
	var out := ""
	for i in word.length():
		var c := word.unicode_at(i)
		if c >= 65 and c <= 90:
			out += char(NAMES_AT + n * 64 + c - 65)
		elif c >= 97 and c <= 122:
			out += char(NAMES_AT + n * 64 + c - 97 + 26)
		else:
			out += word[i]
	return out


static func mark(text: String) -> String:
	if _words == null:
		_words = RegEx.new()
		# Arms only as the thing made and spent (capitalised, or counted), and Bronze only as money, not "Bronze greaves".
		# Places are only coloured; "trade" only in "trade post".
		_words.compile("\\b((?i:silver|drachma|wood|timber|grain|goods|pelts?|adamantium|adamant|devotion|kleos|posts?|port|farms?|sawmills?|workshops?)|(?i:trade)(?= (?i:posts?)\\b)|Exchange|(?i:market)(?! (?i:day))|Arms?|(?<=\\d )arms?|Bronze(?! greaves| plates)|Pop(?= \\d))\\b")
	var out := ""
	var end := 0
	for m in _words.search_all(text):
		var word := m.get_string()
		var key := word.to_lower()
		var badge := "" if key in PLACES or key in ["posts", "farms", "sawmills", "workshops", "trade", "market"] else icon(word) + "\u00a0"
		out += text.substr(end, m.get_start() - end) + badge + paint(word)
		end = m.get_end()
	return out + text.substr(end) if end > 0 else text


static func install() -> void:
	for font: Font in [ThemeDB.fallback_font, ThemeDB.get_default_theme().default_font]:
		if font != null and not font.fallbacks.has(FONT):
			font.fallbacks = font.fallbacks + [FONT]
	var t: Translation = load("res://scripts/icon_text.gd").new()
	_installed = t
	t.locale = "en"
	TranslationServer.add_translation(t)
	TranslationServer.set_locale("en")


func _get_message(src: StringName, _context: StringName) -> StringName:
	var marked := mark(src)
	return StringName(marked) if marked != String(src) else &""
