# Merchant guards and the shop heist

**Guards are units.** The 600 hp automaton guards are gone: the Merchants hire mercenaries and cutthroats instead ([hired-guards.md](hired-guards.md)), steer them like any unit, and each one still standing cuts a Spartan loot (four at most count against it).
The Merchants may hire as many as their Silver pays for (`max_guards`, 200, is only the ceiling that keeps a snapshot
within one datagram to the client). A city still keeps two.

**Robbing the shop.** The Spartan's Loot takes the till (`Sim::loot_shop`: needs the loot season, a full till and an open shop); each living guard cuts the take.
