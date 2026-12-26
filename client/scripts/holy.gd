## Words for the holy places (docs/features/holy-places.md): whose shrine, what the god gives, what the stones answer.
## The order matches Favour and RiddleAnswer on the server.

const GODS := ["Ares", "Athena", "Apollo", "Hermes", "Artemis"]
const GIFTS := ["your blows on soldiers and the Spartan land a quarter harder", "you take a fifth less harm",
	"your people mend", "what you sell or win pays a quarter more", "monsters leave you alone"]
# The same, said to the lone Spartan.
const GIFTS_SPARTA := ["your blows on soldiers land a quarter harder", "you take a fifth less harm (not from bolts, gods or disasters)",
	"you mend", "what you sell or win pays a quarter more", "beasts and monsters leave you alone (the Minotaur will not)"]
const ANSWERS := ["the Sphinx's hoard", "the Gorgon's stare: every rival turns to stone", "every god's blessing at once"]
## What a side carries to a shrine, by faction (the Spartan claims it on foot).
const OFFERINGS := {2: "3 wood from your Sawmill", 3: "4 Grain from your Farm", 4: "6 Silver"}
const HOARDS := {1: "80 Drachma", 2: "four Runners", 3: "15 Silver", 4: "20 Silver"}


static func god(i: int) -> String:
	return GODS[clampi(i, 0, GODS.size() - 1)]


static func gift(i: int, spartan := false) -> String:
	return (GIFTS_SPARTA if spartan else GIFTS)[clampi(i, 0, GIFTS.size() - 1)]


static func answer(i: int) -> String:
	return ANSWERS[clampi(i, 0, ANSWERS.size() - 1)]
