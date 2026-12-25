# Spartan combat and beasts

- **Shield aura:** a Shieldwall (60 health) stops every javelin, arrow and thrown axe within 5 m of it, its own side's Traders included, from any direction. Blades and the bash still land. A bash (or a maul) knocks the shield aside and drops the aura for a few seconds. Nothing is drawn on the ground: the throw rings off the unit it would have hit.
- **Ballista:** a Theban engine raised at the Pit for a bar of adamantium (with 2 silver, 4 wood). 200 health, walks at 3 m/s, and shoots a bolt 55 m for 35 damage every 3.5 s; the Spartan throws 45 m. The bolt takes about 1.5 s to arrive at full range, so it can be stepped out of or caught on the shield. Its crew sees as far as it shoots.
- **Tower fire:** a tower that keeps seeing the hero shoots faster with every bolt (from one in 0.9 s to one in 0.35 s), at uneven times. Break its line of sight or leave its reach and it cools off in under 2 s.
- **Tower damage:** a bolt takes 40, or 60 of his 100 health in the first 4 minutes, so one never kills him from full health, and two towers open fire one after the other. Units still die to a single early bolt.
- **Tower aim:** two bolts in three fly to where the hero will be if he holds his course; the third falls short of that. A turn, a stop or a bash makes a bolt miss.
- **Ranged armour:** every building turns aside half of what the hero throws or shoots at it (javelin, bow, thrown axe). Blades, the maul and the spear hit it in full.
- **Raised towers:** Thebes can raise more watch towers (U in the Worker's build menu) for a bar of adamantium with 8 silver and 8 wood. A tower takes 90 s of a Worker's work, does not shoot until it is finished, and can be brought down while it goes up. Once up it has the same 600 health and 42 m reach as the village towers. The Spartan can still go round one through the Labyrinth.
- **Drummers:** a unit near friendly Drummers gets the drum bonus (20% speed, 25% damage) times 0.6 for one Drummer, and times 1 + ln(n/2) for n of them: 1.0 for two, 1.4 for three, 1.7 for four, 1.9 for five, with no ceiling. Runners near many Drummers can outrun the Spartan; once out of earshot they are slower again.
- **Shield bash:** a Shieldwall that is rammed is stunned for 3 s and spun round, so its back (double damage) faces the hero.
- **Where a shot counts:** anywhere a unit or beast has been in roughly the last 0.15 s, because the player aims at a
  slightly old picture. Forest tiles no longer stop shots as a block; only the drawn trunks and walls do.
- **One javelin:** the surface throw is drawn from `proj_launch`. The `fire` event is only drawn in the Labyrinth.
- **How they move:** beasts on four legs walk with a full stride and break into a bounding run when they hurry; the cyclops heaves from foot to foot; griffins and harpies are thrown up by each wingbeat, pitch and sway with it, lean forward and bank into turns. Only the animation changed, not the models.
- **Beasts:** no lairs. Each match they start at random spots and walk to random places across the whole map; a slain
  one comes back somewhere new, at least 60 m from any hero or building and 40 m from any unit. They walk in legs of 40 to 140 m,
  and pick another way if snagged on the land. A spot is never within 70 m of a side's start, and they
  attack the nearest hero or unit they notice. They leave alone units within 30 m of a building or 15 m of a mine, and
  every unit for the first 90 s. A bitten soldier who is not under a march order fights back; no bounty is paid for a
  beast a city kills. (Beasts the Gods or a Wolf Pack call still keep near where they appeared.)
- **Top-down views:** no floating names.

In first person a slain beast rolls over and sinks into the ground instead of vanishing.

**Blows and bodies:** a soldier's swing starts 0.3 s before the hit, so it lands when the damage does. A beast turns to
its prey and lunges as it bites. Legs step at the speed the body moves. Each beast stops at its own nose length (`body`
in `objectives.h`) and gives ground if the Spartan walks into it, so the camera never ends up inside one.
