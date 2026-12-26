# The Labyrinth: rooms, hallways that move, and a way out

The Labyrinth is no longer a tight maze of corridors. It is 49 rooms joined by hallways (`world/labyrinth/rooms.h`), in
the same 41 x 41 cell grid as before, so the tile map and the Minotaur read it unchanged.

- **Rooms** are 11 m across (the middle one is the 19 m chamber where the Heart is), big enough for a shrine or a pack of
  monsters later. Each is clear floor, a pillared hall, or has short walls inside (a pinwheel, or two galleries); the walls are cover in a fight and stay put when the hallways move. Hallways are 3 m wide. Everything else is rock.
- **It shifts.** Each time a hero walks into another room, the server redraws every hallway more than 28 m from every
  hero. Every room can always be reached. The Minotaur is never walled into the rock.
- **The way out.** One room on the outer ring holds a ring of light and a hoard. The first hero to reach it gets
  250 silver, 35 Kleos, 8 goods and adamantium, and is put back on the surface by one of the gates. The way out opens
  again 3 minutes later in a different room. The rewards are guesses (`GameServerConfig::maze_exit_*`).
- The four Thread shard vaults sit in rooms near the corners; the gates and the Heart are as before.

## A new one on every visit

As a hero walks in, the whole Labyrinth is built again (`MazeHost::regenerate`): rooms, hallways, which room holds what,
the traps, the way out's room, and every den beast back whole in a new den. The Minotaur keeps the strength it had and
starts from its post. While another hero is below nothing is rebuilt round them. Units the Gods cast down are set on the
nearest open floor. What does not change: the gates, which of the four shard vaults have already been emptied (or a hero
could collect adamantium again every visit). Everything else starts over: the way out is open and the chamber pays again. There are 16
buildings per match, taken in turn; the number travels with the hallway bits.

## What is in the rooms

Which rooms are which is dealt out from the match seed and the visit; the rest are quiet.

- **6 dens.** A Spartos (docs/features/spartoi.md) that rises when you walk in. Javelins kill it and it pays as outside (silver,
  Kleos, pelts, goods).
- **3 shrines.** Stand by the altar for 3 s: full health and 3 Kleos, then it rests for 60 s.
- **5 treasure rooms.** Silver, goods, both or Kleos. No adamantium. What they give is carried (below).

Adamantium still comes from the four vaults, the Minotaur and the way out. After an exit the way out rests 3 minutes, or until
someone walks into a new Labyrinth. All numbers are guesses.

## Two rooms where you choose the risk

Each visit has one of each, dealt at random like the rest. Neither is on any map. A line in the Spartan's view says what
standing there does.

- **The king's gold.** Stand by the chest for 2 s to take it. The Minotaur then knows where you are for the rest of the
  visit, smashes through walls twice as often, and wakes if you had killed him. Only the way out pays for the gold (150
  silver and 25 Kleos), and it then pays everything else you carry twice over instead of half again. A gate leaves
  the gold behind. Dying loses everything.
- **The sown field.** Stand in the middle for 1.5 s. The doors shut and a Spartos rises. Beat it and the doors open. Stand
  again for two, then three. The waves add 60, 120 and 240 silver (with 2, 4, 8 goods and 3, 6, 12 Kleos) to what you
  carry, on top of each skeleton's usual bounty. A wave you leave unbeaten for 60 s, or die in, pays nothing.

All numbers are untested guesses.

## Ares' altar and Hermes' race

Each visit also has one of each, dealt at random and on no map. Coordinator-picked, not asked for by the person.

- **Ares' altar.** Stand on the bowl for 1.5 s: it takes a third of your full health and adds 40 silver, 1 goods and
  3 Kleos to what you carry. Step off and back for a second gift (twice that) and a third (three times). It refuses
  anyone who would not live through it.
- **Hermes' race.** Stand in the middle for 1 s. Stones light one at a time around you; touch each before it goes dark.
  The time for each grows with the walk there round the room's walls (1.1 s plus 0.4 s a cell, so a player half a second late to each stone still wins and a slow one mostly does not). Eight in a row adds 100
  silver, 4 goods and 6 Kleos to what you carry, once a visit. Miss one and you step off the middle and start again.

All numbers are untested guesses.

## Leave now or go deeper

Treasure is not paid where it is found: the hero carries it. The second room on a visit is worth two shares and the
third and later ones three. Leaving by a gate (F) banks what is carried; finding the way out banks it and half again;
being gored by the Minotaur spills half; dying loses it all, and costs 80% of what he already
holds and 40 Kleos (60% and 20 above ground). The Labyrinth's panel says what is carried. Shard vaults,
the Heart, den beasts and adamantium pay at once, as before. All numbers are guesses.

## The doors close

A den stands empty until you are well inside it. Then its Spartos rises and every hallway into the room shuts, so there
is nothing to shoot from a doorway. The doors open when the beast is slain (the den stays empty for the rest of the
visit) or when the hero dies; after 90 s they open anyway and the beast lies down again. The den then lets heroes pass
for 90 s. Emptying a treasure room redraws every hallway except the ones at the hero's own room. The way out pays 30
silver and 5 Kleos more for each den beast slain, treasure room and vault emptied on that visit. All numbers are guesses.

One of the quiet looks is worth finding: resting in a garden room heals 2 health a second.

## The Minotaur's hall

Walk into the central chamber while the Minotaur stands in it and its doors shut on you both, until one of you falls or
20 s pass. Killing it there counts as a deed at the way out. Its pillars are your cover. If it gores you while any doors are
shut, the blow bursts them: you are never caught twice behind closed walls.

## The Gods can turn it

"Turn the Labyrinth" (70 Devotion, 45 s) warns for 2.5 s like other powers. Then a hero well inside a room is shut in for
10 s and comes out to different hallways; a hero caught between rooms sees every hallway but the nearest move.

## How rooms look

`maze_room_plan` (maze_host.h) says what every room is, from the match seed. The bridge sends it with the "maze" message
and `maze_rooms.gd` dresses each room: vault, den, shrine and treasure each have their own floor and wall paintings, and
the quiet rooms take six looks (flooded, garden, ossuary, bull hall, starlit, lamp hall). The looks do not move when the
hallways do, so they are how a player tells where they are. Everything is flat, painted on a wall or overhead: no hitbox.
Hallways are roofed with timber beams, with a studded lintel over every mouth into a room.

## How clients stay in step

The layout is a pure function of the match seed, the building's number and the 84 open-hallway bits. The bits travel in one objective row
(`kObjShift`); the C++ client rebuilds its prediction map from them and the bridge sends Godot a new `maze` message.
The exit is objective row `kObjExit`. `fair_labyrinth` still supplies which corner shafts are open.

## Not done

The room rewards and exit prize are untested in real play.

A misleading whisper is no longer only a trick: for 8 s the Minotaur hears the runner as if they were fighting, from twice as
far, and comes looking.
- **Rewards change every visit.** Each time a hero walks in, what the way out holds is drawn again (the even share, a
  silver chest, Kleos, or a merchant's goods; always with adamantium), and the Labyrinth's panel says which. When nobody
  else is below, the treasure rooms fill again with something new.
- **A barred door.** A hero who has come up, by any way, cannot go down through a gate for 90 s (`SimConfig::maze_rest_s`);
  the prompt at the gate counts it down. The Gods can still cast anyone below.
- **Trap rooms.** Four rooms have a trap under a bronze-framed plate. In two, the plate glows for 1.5 s, then spikes strike
  everyone on it (35% of a hero's health), every 5 s. The rim of the room, where the hallways open, is always safe. Units
  are not hurt: they cannot time it. The other two rooms breathe fire instead: one half of the plate glows and burns,
  then the other, so there is always a half to stand on. The floor is heard grinding as it arms, before it strikes.
- **The city map** (for units cast down) leaves out the short walls of rooms where they wind round the middle: drawn as lines they read as a
  swastika. The rooms themselves are unchanged.

## The Minotaur comes through the wall

A hero in the room next to the Minotaur's, with no hallway between the two, is not safe from him. He walks to the middle
of his room, faces the wall and paws at it for two seconds (`MazeHost::kRamTicks`), bellowing. On the hero's side the wall
cracks and sheds dust. Then it bursts and he charges straight down the new way, so stepping out of the middle dodges him.
The hole stays for the rest of that visit, for both of them, and he does it at most once every 20 seconds.

The hole is an ordinary hallway bit (`rooms::Links`), so the server's map, the client's prediction and the drawing agree
without anything new on the wire but his wind-up (`nav.h Mode::kRam`). `MazeHost::broken()` keeps the hallway shuffle
from building it up again. It only ever opens a way, never closes one.
