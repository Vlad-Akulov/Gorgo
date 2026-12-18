# Odysseus: his own Kleos track, and a way to survive a runner

- Odysseus keeps his own Kleos (`Faction::Odysseus`, like the Merchants' profit). Sabotage, stealing from Traders, the shop heist, shrine prayers, beast and Labyrinth deeds all pay him, not the Spartan. `Sim::kleos_faction(player)` picks the track.
- His Deed is the same race as the others: reach the goal ahead of both Sparta and Thebes and `Faction::Odysseus` wins. His Kleos shows on his HUD purse line.
- Survival: health is 75% of the Spartan's (was 45%), and each Theban unit within 3 m slows him 8% (was 25%). One runner (10.5 m/s) can no longer catch him (12 m/s); a crowd still can.
- All numbers are guesses (`InfiltratorConfig` in `sim.h`).
