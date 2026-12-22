# Merchant guards and the shop heist

**Guards are units now.** The Merchants' Guard action (key G, 70 Silver, at most 3 alive) raises a `UnitKind::Guard` at the shop: 600 hp, 35 damage every 0.8 s, 9 m/s (heroes run 12), not slowed by the caravan rule. Like any unit it attacks heroes and Standards it sees. The Merchants steer them with the same Move, AttackMove and Stop commands Thebes use (server: `Sim::command` lets the Merchants seat send those three and nothing else); in the strategy view click a guard and right-click to move it. Each living guard still cuts a Spartan loot (`merchant_.guards` is now the live count).

**Robbing the shop.** The Spartan's Loot takes the till (`Sim::loot_shop`: needs the loot season, a full till and an open shop); each living guard cuts the take.
