# Trade routes

A Trader of Thebes or Athens waits until it is sent somewhere. Right click a place with it and it works that route until
ordered otherwise; Shift + right click a second place makes that the route's other end. A plain order elsewhere, or
Stop, ends the route. Merchants' caravans still run themselves.

| Clicked | Thebes | Athens |
| --- | --- | --- |
| Trade post | buy there, sell at the port | the same |
| Exchange | buy the warehouse's goods, sell at the port | the same |
| Port | sell, fetch from the nearest post | sell, fetch from your Farm |
| Athenian Farm / your Farm | buy Grain, sell at the port (home while J says so) | load Grain, to the Workshop while it has room, else the port |
| Workshop | | fed from the nearest Farm |
| Theban Sawmill | | buy timber for the nearest Workshop |
| Your tooth field | Grain to eat, bought at the nearest Athenian Farm | |

At each end the Trader sells what it carries and buys what is there. A post pays for goods brought from elsewhere: the
further they came, measured against the run to the port, the nearer to the port's price.

A route waits out an empty stall, an empty purse or a storm. If an end is destroyed, closed to the Trader (Farms shut,
timber kept at home) or cut off (four walks with no headway), the Trader takes the nearest other place of the same kind,
failing that a market that will do (the port for a lost forge, a post for a lost Farm or port); with none, it stops and
waits for orders.

Code: `game/src/routes.cpp`. The order is a Move onto the place (`building` = 1 for the second end); bots use the same
(`Bot::route_traders`).
