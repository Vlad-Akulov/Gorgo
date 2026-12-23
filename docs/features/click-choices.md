# Click a thing to see its trade choices

Every trade choice can be made by clicking the thing it belongs to. A small panel opens in the bottom right corner (where the builder's menu opens too); each row does what
its key does, and the keys still work. Esc or a click elsewhere closes it.

| Click | Thebes | Athens | Merchants |
|---|---|---|---|
| Sawmill | Relations | (Theban one: Relations) | |
| Farm | Athenian one: where Grain goes (J) | Relations, forge or market (Y) | |
| Workshop | Athenian one: send a unit for Arms (H) | price of Arms (Z X), forge or market (Y) | |
| Tooth field / Agora | hire a guard (I), offering (P) | hire a guard (I), offering (P) | |
| Trader / caravan | army or port (J) | forge or market (Y) | raise a caravan (C) |
| Port | army or port (J) | forge or market (Y) | ship (S), supply ships (Z X), festival (V), harbour fee (5) |
| Guard | hire another (I) | hire another (I) | hire another (G) |
| Exchange | send a unit (G) | | caravan, guard, festival |
| The Spartan | Relations | Relations | |

A pact on offer (O) also shows on the panels of the goods it is about. Code: `client/scripts/rts/context_menu.gd`;
what a click picks is `_pick_place` in `rts_view.gd`.

An order given onto a building makes it blink with a ring round it (green: work, build, trade or a visit; red: attack). Only an order that applies blinks (`client/scripts/rts/order_flash.gd`).
