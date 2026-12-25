# Raw adamantium

A second way to a bar, which two seats have to make between them (the Spartan's Labyrinth bars are in
[adamantium.md](adamantium.md)). Scarce economy only, and only with Athens in the match. All numbers are unplayed guesses
(`AdamantConfig` in `game/include/gorgo/game/tannery.h`).

## Athens' Craftsman

Athens build it (M, or the Worker's menu; 6 silver, one of them). Up to three Workers sent to it refine the raw ore
waiting there: 30 Worker-seconds each, so three Workers take 10 s. Click it to see what it holds and who it waits on.

## With Thebes

While Theban Workers are in a mine, a raw ore turns up about once every 1500 Worker-seconds (1000 to 2000). At most two lie
at the mines at once. Right click Athens' Craftsman with a Theban Trader: they fetch each ore to the Craftsman, and wait when there is none.
When it is refined, Athens and Thebes get a bar each. (Right click the Theban forge to store ore there instead. A right click on a mine that holds ore goes to the
forge if Thebes have one, and to the Craftsman if not.)

## With Corinth

Corinth pays 4 silver (O; only while Athens have a finished Craftsman) and the ore lands at the dock 30 s later. A caravan right clicked onto the Craftsman fetches
it. Refined, Athens and Corinth get a bar each. Corinth can sell a bar to either city for 10 of that city's silver
(N Thebes, M Athens), and the city is told what it bought. A city already holding two bars is not sold another. The sale's margin counts double towards Corinth's Deed.

## Carrying

Whoever carries an ore walks at half speed. If they die, or are disbanded, the ore is lost. A Craftsman pulled down loses
the ore inside it.

## Seeing a carrier

A Trader or caravan with adamantium on it is lit by its load, and a bloom of the load's colour grows with distance so the
Spartan can pick it out across the map: blue for raw ore. The looks for a refined bar (white-cyan) and the sacred fire
(orange) are in `client/scripts/models.gd` (`_set_precious`) for the routes that will carry them.

Corinth has a second route, over a fire shipped to the Theban forge: [sacred-fire.md](sacred-fire.md).
