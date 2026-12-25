# Trade routes

A Trader of Thebes or Athens waits until it is sent somewhere. Right click a place with it and it works that route until
ordered otherwise; Shift + right click a second place makes that the route's other end. A plain order elsewhere, or
Stop, ends the route.

## Merchants' caravans

Sent the same way, and a quarter slower than a city's Trader. They can fetch Athenian Grain from a Farm or Theban timber
from a Sawmill (the city is paid the usual 1 silver, and Athens earn their Grain Kleos), buy at a trade post, or load
the warehouse at the Exchange for free. At the port they pay no fee and get double the margin (3 silver a load unit in
the scarce economy, against a Trader's 2), and the margin counts toward the Merchants' Kleos. A city at war with them
is closed to them. Right clicking the port sends a caravan to a Farm if it can, else a Sawmill, else a post.

| Clicked | Thebes | Athens |
| --- | --- | --- |
| Trade post | buy there, sell at the port | the same |
| Exchange | buy the warehouse's goods, sell at the port | the same |
| Port | sell, fetch from the nearest post | sell, fetch from your Farm |
| Athenian Farm / your Farm | buy Grain, sell at the port (home while J says so) | load Grain, to the Workshop while it has room, else the port |
| Workshop | | fed from the nearest Farm |
| Theban Sawmill | carry your spare wood to an Athenian Workshop | buy timber for the nearest Workshop |
| Athenian Workshop | the same run, from your nearest Sawmill | |
| Your tooth field | Grain to eat, bought at the nearest Athenian Farm | |

## Spare wood

A Theban Trader on the Sawmill run loads 3 wood (Thebes keep 2) and Athens pay 1 silver a wood when it arrives, up to 6
stacked at a Workshop and never taking Athens' last silver. Past that it waits there with the load. Athens can refuse
by making Thebes an enemy. The Theban bot sends its first Trader on this run once it has wood to spare (4 or more).

## The route panel

Select one or more Traders (and nothing else) and a panel docks in the bottom right with every run they could make on
this map: place to place, with what it costs and earns. Clicking a row sets that route. Runs through the other city are
greyed out while the two are at war. Code: `client/scripts/rts/route_panel.gd`.

## Road silver

A route between two trade posts, or a post and the Exchange, also pays free silver each time the Trader arrives from the
other end, so a Trader killed on the way earns nothing and a broke city can still run one.

| Road | Silver per arrival |
| --- | --- |
| Post ↔ post | 1 for each 150 m between them; closer posts pay nothing |
| Post ↔ Exchange | 1 for each 60 m (2 on the standard map): the Spartan crosses this road |

Only three of a city's road Traders are paid (the longest-standing), as with three Workers at a mine. A road never
waits at an end for goods. Goods trade as before, except that on the Exchange road nothing is bought at the post, since
a post does not buy back its own goods. Amounts: `road_*` in `game/include/gorgo/game/trade.h`. Unplayed guesses.

At each end the Trader sells what it carries and buys what is there. A post pays for goods brought from elsewhere: the
further they came, measured against the run to the port, the nearer to the port's price.

A route waits out an empty stall, an empty purse or a storm. If an end is destroyed, closed to the Trader (Farms shut,
timber kept at home) or cut off (four walks with no headway), the Trader takes the nearest other place of the same kind,
failing that a market that will do (the port for a lost forge, a post for a lost Farm or port); with none, it stops and
waits for orders.

Code: `game/src/routes.cpp`. The order is a Move onto the place (`building` = 1 for the second end); bots use the same
(`Bot::route_traders`).
