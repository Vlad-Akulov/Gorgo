class_name ShopItems
extends RefCounted
## The merchants' catalogue as the client shows it. Ids, level counts, prices and the season each tier goes on sale
## mirror game/src/trade.cpp (kItems); the server is the authority and refuses what does not match.

const MERCHANTS := "Corinthian Exchange"

## Spartan items (Drachma). `key` is the number key near the shop.
const SPARTAN := [
	{"id": 1, "key": KEY_1, "name": "Linothorax", "what": "+20 hp", "cost": [40, 70, 110, 170, 250], "season": [1, 1, 2, 3, 4]},
	{"id": 2, "key": KEY_2, "name": "Whetted bronze", "what": "harder hits, every weapon", "cost": [50, 80, 120, 180, 260], "season": [1, 1, 2, 3, 4]},
	{"id": 3, "key": KEY_3, "name": "Leather grip", "what": "attack 8% sooner, every weapon", "cost": [40, 70, 110, 170, 250], "season": [1, 1, 2, 3, 4]},
	{"id": 4, "key": KEY_4, "name": "Bronze greaves", "what": "-6% damage (not bolts, gods or disasters)", "cost": [60, 100, 160, 240], "season": [1, 2, 3, 4]},
	{"id": 5, "key": KEY_5, "name": "Healing salve", "what": "+1 hp/s after 4 s unhurt", "cost": [70, 120, 190], "season": [1, 2, 3]},
	{"id": 6, "key": KEY_6, "name": "Ram shield", "what": "+25% bash damage", "cost": [50, 90, 150], "season": [1, 2, 3]},
	{"id": 7, "key": KEY_7, "name": "Merchant's eye", "what": "+10% Drachma from kills, sales and prizes", "cost": [60, 110, 180], "season": [2, 3, 4]},
	{"id": 8, "key": KEY_8, "name": "Hearth vow", "what": "-15% respawn time", "cost": [50, 90, 150], "season": [1, 2, 3]},
	{"id": 9, "key": KEY_9, "name": "Long cord", "what": "+6 m range for throws and arrows", "cost": [50, 90, 150], "season": [1, 2, 3]},
]

## Theban items (Bronze), `lvl` is the key in the world JSON's "me".
const THEBES := [
	{"id": 11, "name": "Shield drill", "lvl": "shield_drill", "cost": [150], "season": [1]},
	{"id": 12, "name": "Brute drill", "lvl": "brute_drill", "cost": [250], "season": [1]},
	{"id": 13, "name": "Forced march", "lvl": "march_lvl", "cost": [120, 180, 260], "season": [1, 1, 2]},
	{"id": 14, "name": "Bronze plates", "lvl": "plates_lvl", "cost": [150, 220, 300], "season": [1, 1, 2]},
]


## What the counter will charge (Sim::item_price): the discount the buyer has earned, then `markup`, the percent the
## world's "shop" row gives for this buyer (the Merchants' price setting and Market fever).
static func price(item: Dictionary, level: int, standing: int, markup: int = 100) -> int:
	return charged(int(item.cost[level]), standing, markup)


static func charged(cost: int, standing: int, markup: int) -> int:
	return maxi(1, cost * (100 - standing) * markup / 10000)


## The percent for buyer 0 (Spartan upgrades), 1 (Theban upgrades) or 2 (weapons).
static func markup(shop: Dictionary, buyer: int) -> int:
	var m: Array = shop.get("markup", [])
	return int(m[buyer]) if m.size() > buyer else 100


## One text line for a Spartan item: "1 Linothorax +20 hp  [L2/5]  70" or MAX or "from season 3".
static func spartan_line(item: Dictionary, level: int, standing: int, season: int, drachma: int, pct: int = 100) -> String:
	var n: int = item.cost.size()
	var head := "%s  %s" % [OS.get_keycode_string(item.key), item.name]
	if level >= n:
		return "%s   MAX" % head
	if season < int(item.season[level]):
		return "%s   [%d/%d] on sale from season %d" % [head, level, n, int(item.season[level])]
	var p := price(item, level, standing, pct)
	return "%s   %s   [%d/%d]   %d%s" % [head, item.what, level, n, p, "" if drachma >= p else "  (too dear)"]
