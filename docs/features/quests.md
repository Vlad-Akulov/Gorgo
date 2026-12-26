# Quests

Two more great tasks for each nation, drawn on its turns beside its three great works ([great-works.md](great-works.md)).
Each is offered once, so a match shows a different handful. They have 10 minutes, and missing one costs nothing.

| Seat | Quest | God | To do | Reward for the match |
| --- | --- | --- | --- | --- |
| Sparta | Night raid | Athena | in one life, walk into the middle of Thebes, then Athens, then back to camp | dying costs him no drachma, goods, pelts or adamantium (Kleos still) |
| Sparta | Calydonian Boar | Artemis | slay a giant boar at the shrine farthest from camp, striking the last blow | every kill heals him 15 |
| Thebes | Harmonia's Necklace | Hephaestus | one unit takes it at the farthest shrine and walks it home (one trip); if it falls, fetch it from that shrine again | a bar of adamantium every 90 s |
| Thebes | Amphion's Lyre | Apollo | 3 Drummers together at the farthest shrine (needs a Pit) | buildings take half damage |
| Athens | Torch race | Prometheus | a unit runs the torch from Athens to two shrines and home; if it falls, it lies there alight until another picks it up | soldiers' melee blows set soldiers alight |
| Athens | Delian League | Apollo | someone at the Exchange, in Thebes and at the Spartan's camp at once | 10 silver every 10 s |
| Corinth | Chimera hunt | Athena | slay a great Chimera at the farthest shrine, striking the last blow | hired blades 50% faster |
| Corinth | Isthmian Games | Poseidon | one cart drives to two shrines and back; if lost, start again | carts take a third of the harm |

Others can get in the way: cut down the carrier or the Spartan, stand in a League place, or land the last blow on the
animal, which ends that hunt. The place a quest goes to next is marked like a great work's shrine, and a flame rides
over whoever carries a necklace, a torch or the Games' cart. The necklace itself is drawn too: over the temple while it
lies there, then over its carrier, and no fire burns at home while it is on its way. Code: `game/src/quests.cpp`; numbers in `WorldEventConfig`,
all unplayed guesses.
