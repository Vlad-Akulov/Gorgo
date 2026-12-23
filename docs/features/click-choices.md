# Click a thing to see its trade choices

Every trade choice can be made by clicking the thing it belongs to. A small panel opens beside it; each row does what
its key does, and the keys still work. Esc or a click elsewhere closes it.

| Click | Thebes | Athens | Merchants |
|---|---|---|---|
| Sawmill | timber for sale (Y) | (Theban one: what it is for) | |
| Farm | Athenian one: where Grain goes (J) | Thebes may buy (J), forge or market (Y) | |
| Workshop | Athenian one: send a unit for Arms (H) | price of Arms (Z X C), forge or market (Y) | |
| Tooth field / Agora | hire a guard (I) | hire a guard (I) | |
| Trader / caravan | army or port (J) | forge or market (Y) | raise a caravan (C) |
| Port | army or port (J) | forge or market (Y) | ship (S), festival (V), harbour fee (5) |
| Guard | hire another (I) | hire another (I) | hire another (G) |
| Exchange | send a unit (G) | | caravan, guard, festival |
| The Spartan | safe passage (U) | safe passage (U) | |

A pact on offer (O) also shows on the panels of the goods it is about. Code: `client/scripts/rts/context_menu.gd`;
what a click picks is `_pick_place` in `rts_view.gd`.
