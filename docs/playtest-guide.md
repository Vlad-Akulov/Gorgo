# Playtest guide: the slow economy

For a person at the keyboard (for the bot harness see [playtest.md](playtest.md)). Nobody has played these numbers, so
note whatever feels wrong.

## Start

```
tools/play.sh --pace standard      # 360 Kleos or 20 minutes; bots fill the empty seats
```

Set `GODOT` if Godot 4.5 is not on your path. Pick a seat in the menu. **Esc** shows that seat's keys.

## First: Thebes (10 minutes)

You start with two Workers, a Runner, 4 silver and 4 wood.

1. Click a Worker: a menu pops up. Build a Sawmill, then a Barracks.
2. Sow a few Workers, then spearmen (1 silver 2 wood) and archers (3 silver 1 wood).
3. Build a Tannery once the Spartan starts selling pelts.
4. Press **U** (safe passage) when you would rather the Spartan reached you alive.

Look for:

- Is the opening slow enough, or just dull? Where did you wait with nothing to do?
- Did you notice who got the Spartan's pelts, and did it change how you played?
- Does 30 people feel like a city? Silver tends to pile up once it is full (bot matches reach 400+).
- Did safe passage ever seem worth it?

## Second: Sparta (10 minutes)

Hunt a beast, carry the pelts to the Exchange (the striped stalls) and read the two offers before pressing **F4** (Athens) or **F5**
(Thebes). Adamantium is in the Labyrinth: **F6** / **F7** sell it.

Look for:

- Was choosing a buyer a real choice? Did the city you armed feel stronger afterwards?
- Did losing half your load on death make the walk tense, or only annoying?
- You now heal 2 a second out of a fight. Too generous?

## Third: Athens

Farm, Workshop, Traders: your Arms feed the Theban doctrines. Check that you understand what to do without reading
[features/athens.md](features/athens.md) first.

## Known gaps

- Bots cannot walk the Labyrinth: a bot Spartan waits at one of its mouths for a bar instead.
- Once a city's spearmen have all four upgrades it stops buying pelts, so late trade is mostly adamantium.
- A sale refused because the city is out of silver says so only after you press the key.
