# The trading screen

The Spartan presses **T** beside a buyer. The mouse comes free, he stands still, and T or Esc closes it. The match runs
on, so it also closes when he is hurt.

- **At the Exchange:** one button sells everything he carries (pelts and adamantium go to the city that pays most; on a
  tie, the city that is behind). Each thing also has its own button. Upgrades and weapons are cards; the reroll and,
  from season 4, the loot sit below them.
- **At a post, the dock or a Theban Trader:** it only buys goods.
- **The amounts are what you get.** A buyer short of silver or room takes only some (the button says "2 of 6"), and the
  Gods' bad harvest and the fair at the port are counted in. The server sends the counts (`Sim::sale_room`).

## Trading in safety

The Merchants' guards leave a Spartan alone while he is at the counter, even if Corinth is at war with him, unless he
has struck something of theirs (or robbed the till) in the last 30 s. Planting a Standard no longer makes the Merchants
his enemy. It still angers the cities.

Code: `client/scripts/fps/shop_screen.gd`, `Sim::counter_peace`.
