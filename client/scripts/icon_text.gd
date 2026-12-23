extends Translation
## A small picture in front of every resource's name, in every seat (docs/features/resource-icons.md).
##
## The icons are characters of a colour font (assets/icons.ttf, built by tools/make_icons.py) hung behind the game's text
## font. This is registered as the game's translation, so every Label, Button and tooltip gets them without being asked,
## and `text` itself stays as written. Text drawn by hand (`draw_string`, Label3D) goes through `mark`.

const FONT := preload("res://assets/icons.ttf")
const ICONS := {
	"silver": 0xE000, "bronze": 0xE000, "drachma": 0xE001, "wood": 0xE002, "timber": 0xE002, "grain": 0xE003,
	"arm": 0xE004, "arms": 0xE004, "goods": 0xE005, "pelt": 0xE006, "pelts": 0xE006, "adamant": 0xE007,
	"adamantium": 0xE007, "devotion": 0xE008, "kleos": 0xE009, "pop": 0xE00A,
}

static var _words: RegEx
static var _installed: Translation


## Taken out before the game quits: Godot crashes on exit if a scripted translation outlives its script.
static func uninstall() -> void:
	if _installed != null:
		TranslationServer.remove_translation(_installed)
		_installed = null


static func icon(word: String) -> String:
	return char(ICONS[word.to_lower()])


static func mark(text: String) -> String:
	if _words == null:
		_words = RegEx.new()
		# Arms only as the thing made and spent (capitalised, or counted), and Bronze only as money, not "Bronze greaves".
		_words.compile("\\b((?i:silver|drachma|wood|timber|grain|goods|pelts?|adamantium|adamant|devotion|kleos)|Arms?|(?<=\\d )arms?|Bronze(?! greaves| plates)|Pop(?= \\d))\\b")
	var out := ""
	var end := 0
	for m in _words.search_all(text):
		out += text.substr(end, m.get_start() - end) + icon(m.get_string()) + "\u00a0" + m.get_string()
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
