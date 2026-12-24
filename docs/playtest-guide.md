# Playtest guide: the slow economy

For a person at the keyboard (for the bot harness see [playtest.md](playtest.md)). Nobody has played these numbers, so
note whatever feels wrong.

## New since you last played

- **Relations** (the key left of 1, or the button bottom right) replaces the old per-faction switches: set every other
  faction to friendly, neutral or enemy ([how it works](features/relations.md)). Is one menu enough?
- **Nobody works by themselves.** Workers and Traders wait for orders. A group sent to a mine, Sawmill or Farm sends only
  as many as it uses, so you can pick them all and click each job in turn.
- **Pacts met in a row** are worth 4, 7, 10, then 13 Kleos to each city. Did the row make you sign one you would have
  passed, or keep the other city alive?
- **Monsters** are new: chimera, manticore, cyclops, harpy, griffin and the rest, remade, roaming anywhere
  ([list](features/monsters.md)). Do you like the style? Nothing else gets remade until you say.
- **Soldiers:** the Theban spearman and Athenian hoplite are remade too. Same question.
- **Labyrinth:** treasure is carried until you get out, so decide when to leave. Trap rooms, new rewards each visit, and a
  90 s wait before going back in.
- **Spartan:** pick where you stand up again (**1-4**), pay **X** for three other weapons in the shop.
- **The Gods** have no seat now: the game plays them. When time runs out the most Kleos wins.
- **God pacts:** every seat is offered a task for a lasting boon (**Enter** takes it, **\\** passes).
- **Fighting:** a Shieldwall's aura stops everything thrown within 5 m of it until you bash it. A bash in mid-air dashes
  you forward. Thebes have a long-range Ballista, can raise more towers (**U**), and Drummers now stack
  ([details](features/spartan-combat-and-beasts.md)). Is the Shieldwall fair to get at?
- **Right click an enemy** as Thebes or Athens and your fighters go after it for as long as your city can see it.
- **Traders:** select only Traders for a panel of every run they could make ([routes](features/trade-routes.md)).
- **Hades** is still off. To try it: `tools\play.bat -Hades` (Windows) or `tools/play.sh --hades` ([what it does](features/hades.md)).

## Start

```
tools/play.sh --pace standard      # 360 Kleos or 25 minutes; bots fill the empty seats
```

To join someone else's game instead: `tools/play.sh --join THEIR_IP` (see [features/joining.md](features/joining.md)).
Set `GODOT` if Godot 4.5 is not on your path. Pick a seat in the menu. **Esc** shows that seat's keys.

## First: Thebes (10 minutes)

Every trade choice has a key, and also opens when you click the thing it belongs to: a yard, a Trader, the port, a guard
([table](features/click-choices.md)). Did you find them that way, or did you still hunt for keys?

You start with a Sawmill, two Workers, a Runner, 4 silver and 4 wood.

1. Your Workers wait for orders. Right click them onto a silver mine. Click a Worker to build a Sawmill, then a Barracks:
   the picked Workers raise it, and when it is done right click them onto the Sawmill.
2. Sow a Trader and right click an Athenian Farm or a trade post with it; Shift + right click sets the route's other end.
   For free silver, make the other end a second trade post, or better the Exchange. Is the Exchange road worth the
   raids, and does three paid Traders feel like the right limit?
   **.** (or the Idle button) finds Workers and Traders with nothing to do; Shift gives a builder its next site.
   Sow a few Workers and send them to work, then spearmen (1 silver 2 wood) and archers (3 silver 1 wood).
3. Build a Tannery once the Spartan starts selling pelts.
4. Set Sparta to friendly in Relations when you would rather the Spartan reached you alive (it costs the safe-passage price).

Look for:

- Do the points for building, training and holding (panel, top left) feel worth chasing? Too much, too little?

- Is the opening slow enough, or just dull? Where did you wait with nothing to do?
- Did you notice who got the Spartan's pelts, and did it change how you played?
- Does 40 people feel like a city? Silver tends to pile up once it is full (bot matches reach 400+).
- Was making the Spartan a friend ever worth the price?

When the hero slips out of sight a red ring stays where he was last seen (also a **?** on the minimap) for a minute.
Did it help you hunt, or was it noise?

## Second: Sparta (10 minutes)

Hunt a beast, carry the pelts to the Exchange (the striped stalls) and press **T** to read the two offers and
click a city. Adamantium is in the Labyrinth and sells the same way.

Look for:

- Was choosing a buyer a real choice? Did the city you armed feel stronger afterwards?
- Did losing half your load on death make the walk tense, or only annoying?
- You now heal 2 a second out of a fight. Too generous?
- When Thebes hold up a doctrine (named top right), press **Q** among 3 of their units to break it. Worth saving the
  cry for? As Thebes: did losing one to a cry feel fair?

## Third: Athens

When a pact is offered (panel, top left; top right for Thebes), did you want to sign it? Did missing one feel like your own fault?

Right-click a loaded Trader with a few fighters selected. Did the escort arrive in time, and did it feel needed?

As Thebes, try **J** (bring Grain home) with a few fighters hurt: was healing worth the silver you did not get?

Send a Trader onto the Theban Sawmill and watch it fetch timber: did the doubled Arms matter? As Thebes, was Athens ever worth making an enemy to keep your wood?

Thebes are now across the map from you, with the port between. Did you ever send anything to guard that road? Was the walk
long enough to matter, or only slow?

Farm, Workshop, Traders: your Arms feed the Theban doctrines. Check that you understand what to do without reading
[features/athens.md](features/athens.md) first.

As Athens, try **X** (dear Arms) when Thebes pull ahead, or make them an enemy. As Thebes, was that fair when you could
still smuggle Arms at the Exchange for twice the price?

As Athens, try **Y** (send Grain to the market, not the forge) during a festival. While you and Thebes are enemies, their
fighters can seize your loaded carts: did you escort them?

Once your city is full and Silver piles up, press **I** to [hire a Corinthian guard](features/hired-guards.md). Was 120
silver the right price, and did you send him with a Trader or keep him at home?

With Silver to spare and the other city's goods, press **P** for an [offering at Delphi](features/offering.md). Thebes:
did you pick an offering or two doctrines? Athens: did you have the timber when you wanted it?

Loaded carts, sacks on porters' backs, spears and logs at a Workshop: could you read the trade from the camera alone?

## Then: the other seats (5 minutes each)

- **Corinth.** A ship now pays more when the port was busy while it was out, and one sails on credit if you are broke
  ([charters](features/charters.md)): did you watch the port, and were you ever stuck?
  Keys 1-5 raise a price (Shift lowers), S ship (stop, with units selected), C caravan, G guard, B boycott, V festival. Key 5 is the
  cut you take when either city sells at the port ([features/harbour-fee.md](features/harbour-fee.md)); a
  [festival](features/festival.md) costs more each time. Does Silver still pile up, and did either city notice your fee?
  When Silver piles up, **Z** ships Arms to Thebes and **X** timber to Athens ([imports](features/imports.md)): 8 Kleos, no
  Silver back. Did you care which city you strengthened?
- **Argo** (not on the menu): `tools/play.sh --argo`, or `tools\\play.bat -Argo` on Windows. Order your crew in turns and
  hold the star. You now sail from star to star for another seat ([voyages](features/argo-voyages.md)): **Q** picks whom
  the next one is for. Were the guardians a fight or a chore? Did anyone come to stop you? Is it worth keeping as a seat?

## Also new since the first version

- A result card says who won, and a rematch starts clean.
- **Space** looks where you are being attacked; double-click selects every unit of a kind.
- The Spartan's death screen says what you dropped, and a Standard being torn down says so.

## Random events

Each match draws 3 to 10 of the 13 events ([the list](features/world-events.md)); the first comes after about a minute.
A banner under the top bar says which is running and what your seat can do about it.

- The **vein, golden field, spring and arena** pay only whoever is alone inside the thin ring. Is it worth leaving home for?
- **Tremors** mark the ground 6 s before each quake. Is that enough time to move?
- Does the weather or tint ever make something hard to see?

## The start and end of a match

Each seat's opening card says what winning takes this match (the Kleos goal and the clock). A line warns when a side is 80% of
the way there and when two minutes are left. The result card shows where each side's Kleos came from: deeds, holdings, trade,
pacts and world events.

## Only a person can judge these

1. Do the walking, fighting and working animations look right while they move? They were checked as still frames.
2. Are any sounds too loud, too frequent or annoying over ten minutes? They were measured, never heard.
3. Is a full town smooth on your machine?
4. Do the mountains and grass look right on your graphics card? The lighting was darkened to stop them washing out.
5. Can you tell units apart at a glance from the strategy camera?

## Known gaps

- A bot Spartan goes into the Labyrinth for treasure and vaults, but never for the heart.
- Once a city's spearmen have all four upgrades it buys only three more pelts, each made into an Arm.
