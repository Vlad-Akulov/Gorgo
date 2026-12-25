extends RefCounted
## The "Trading" page of the Esc help, the same for every seat (docs/features/trade-info.md). Each row is
## [what goes where, who does it, what changes hands]. The numbers are those of the server's default (scarce) economy:
## change them here when they change in game/src/economy.cpp, trade.h, athens.h, tannery.h or merchants.h.

const ROUTES_TITLE := "Trader routes: right click the first place, Shift + right click the second. A load is up to 8. Free road silver: 3 Traders a city."
const ROUTES := [
	["Trade post → Port", "Thebes, Athens", "Pay 1 silver a good at the post, the port pays 2. One click on a post sets this."],
	["Trade post ↔ Trade post", "Thebes, Athens", "Free silver on each arrival: 1 per 150 m between them (neighbours pay none). Goods still go: buy 1, sell 1 or 2."],
	["Trade post ↔ Exchange", "Thebes, Athens", "Free silver on each arrival, more: 1 per 60 m. Exchange goods ride along to the post. The Spartan crosses this road."],
	["Exchange → Port", "Thebes, Athens", "Only goods the Spartan has sold there. Pay 1 silver a good (Corinth may ask 2), the port pays 2."],
	["Athenian Farm → Port", "Thebes", "Pay Athens 1 silver a Grain (Athens get 5 Kleos per 4), the port pays you 2."],
	["Athenian Farm → your tooth field", "Thebes", "Pay 1 silver a Grain. Eaten: your units heal 2 health a second, 12 s for each Grain."],
	["Your Farm → Port", "Athens", "Free Grain, the port pays 2.5 each, and 5 Kleos per 4."],
	["Your Farm → Workshop", "Athens", "Free Grain. The Workshop turns 2 Grain into 1 Arm (2 Arms if it has timber)."],
	["Theban Sawmill → Workshop", "Athens", "Pay Thebes 1 silver a wood, 3 a load. Thebes always keep 2."],
]
const OTHER_TITLE := "Other trades"
const OTHER := [
	["Athenian Workshop → Theban unit (H)", "Thebes, Athens", "Thebes pay 4 silver an Arm (6 if Athens ask dear). Athens get 4 Kleos. Enemies: 8 at the Exchange, to Corinth."],
	["Goods → Exchange / post / port", "Spartan (T)", "4 / 5 / 6 Drachma a good. At the Exchange Corinth pays 3 silver and stocks it."],
	["Goods → a city's Trader (T)", "Spartan", "7 Drachma a good, and the city pays 1 silver."],
	["Pelts → a city, at the Exchange", "Spartan (T)", "15 Drachma, the city pays 2 silver and its Tannery arms spearmen. A city friendly to Sparta pays 4, you get 22."],
	["Adamantium → a city, at the Exchange", "Spartan (T)", "40 Drachma, the city pays 3 silver: it can raise its heaviest troops. Friendly city: 6 and 60."],
	["Raw adamantium: mine → Craftsman", "Thebes, then Athens", "Miners dig one up now and then; a Trader carries it at half speed. 30 Worker-seconds there: a bar for each city."],
	["Raw adamantium: dock → Craftsman", "Corinth (O), then Athens", "4 silver, lands in 30 s; a caravan carries it at half speed. A bar for Corinth and one for Athens."],
	["Sacred fire: dock → Theban forge", "Thebes ask (Q), Corinth (L)", "4 silver, lands in 30 s and burns 3 min in the forge. 30 Worker-seconds per stored Theban ore: a bar each; Corinth's ride home at half speed."],
	["Corinth's bar → a city (N, M)", "Corinth", "The city pays 10 silver. One holding 2 bars takes no more."],
	["Cargo ship → abroad", "Corinth (S)", "80 silver out, 110 back, +10 per warehouse good aboard (8 at most), +2 per good reaching the port meanwhile (40 at most)."],
	["Supply ship → a city", "Corinth (Z X)", "100 silver: 4 Arms to Thebes or 6 timber to Athens, and 8 Kleos."],
	["Caravan: Farm, Sawmill or post → Port", "Corinth (C, then right click)", "Buys at 1 silver, the port pays 3: no fee, double profit. A quarter slower than a Trader."],
	["Hired blade → a city (I, Shift+I)", "Thebes, Athens", "The city pays Corinth 12 silver for a mercenary, 7 for a cutthroat. 4 more takes one of theirs (click it)."],
	["Loan", "Corinth → Thebes, Athens", "10 silver, 13 back within 4 minutes out of sales. Miss it or attack a Corinthian caravan: half again, and all silver goes to Corinth until paid."],
	["Offering → Delphi (P)", "Thebes, Athens", "25 silver and 4 Arms (Thebes) or 3 timber (Athens) for 10 Kleos, once every 2 minutes."],
]
const NOTES := [
	"Corinth keeps 15% of every sale a city makes at the port or a post (it can set 7 to 30%), and 40% of what is paid at their counter (the Spartan's share is silver only: it earns them no Kleos).",
	"The Spartan takes a post's goods free by walking up, and a Trader's load by killing it. An enemy city that kills one keeps the load: 2 silver a good, timber as wood.",
]
