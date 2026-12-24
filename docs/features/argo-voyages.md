# The Argo's voyages

The Argo seat ([pocket.md](../pocket.md)) used to play one mission, which a straight walk won in about a minute, and
then had nothing to do. Now it sails from star to star for another seat.

- **One star after another.** 40 s after a star is won, lost or has run its three minutes, another rises with a full
  crew. The first is just east of the middle of the map; the later ones are at the trade posts, where others pass.
- **Guardians.** Each star has two, one more for every star the Argo has won (six at most). They stay by the star until
  the crew comes within 26 m, then walk round the walls and strike at its side (40 damage every 1.5 s, 100 health). They
  live only in the pocket and are drawn as squares. Like anyone else near the star, they keep it from being held.
- **A patron.** The Argo sails for Athens, Thebes, Sparta or the Merchants; **Q** picks whom the *next* star is for.
  Winning it is 12 Kleos to that seat. The patron's own people are not the Argo's targets and do not block the star.
- **A computer captain.** While nobody sits in the seat it plays itself (`game/src/argo_bot.cpp`): it sails for whoever
  has the least Kleos, sends one of the crew to the star, has the rest shoot what they see or close on it, and plans a
  second before each turn, so players who keep moving dodge it. A person takes the seat over by joining and it takes it
  back when they leave.
- **The others can see it.** Every seat is told when a star rises and whom it is for, sees a gold shaft over it (and a
  cross on the minimap), and can stand on it to keep the Argo off. Athenian Grain still feeds the crew
  ([athens.md](athens.md)).

All numbers are guesses and nobody has played them. City bots do not go to stop a star.

Code: `game/src/pocket_server.cpp`; settings `GameServerConfig::pocket_guards`, `pocket_rest_s`, `pocket_prize_kleos`
(the server sets them with `--pocket-demo`; tests start with none). Wire: `PocketArenaMsg::patron`, an orders message for
unit 4 names the next patron, objective kind 26 is the star, `Event::Type::Voyage`; protocol GORF, bridge 22 (at the time).
