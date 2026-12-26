# Icon menus with pop-ups

Menus show pictures instead of words. Hovering one opens a card with its name, key, price, use and, if it is greyed
out, why. Once a player knows the pictures there is nothing to read.

## Troops

- **Troops (Thebes, Athens).** Click a tooth field, Agora, Barracks, Pit or Workshop: its troops stand in a row at the
  bottom. While a building is picked the city's other orders (doctrines, market, Exchange) are put away, so the panel
  stays small; click the ground to bring them back. The number keys work as before, picked or not.

## The pieces

- `client/scripts/ui/icon_button.gd` – the square button with its key in the corner.
- `client/scripts/ui/hover_card.gd` – the pop-up. Red numbers are what you are short of.
- `client/scripts/ui/portraits.gd` – unit pictures are ready-made PNGs in `client/assets/icons_units`, made from the
  battlefield models by `client/tools/make_unit_icons.gd` (run it when a model or colour changes, and look at the
  result). They are not rendered on the player's machine, where one once came out as scraps of each soldier.
- `tools/make_building_icons.py` – draws the building icons into `client/assets/icons_buildings/`, one per model name
  from `Models.building_model()`. A new building adds a drawing there; `client/tests/test_portraits.gd` fails without it.

## Built next

- **Buildings.** The builder's menu is a grid of drawn icons, one style: fangs (tooth field), saw and log, shield and
  spears (Barracks), serpent (Pit), stretched hide (Tannery), tower, temple (Agora), sheaf, anvil (Workshop), kiln.
- **City orders.** Doctrines, arms, rations, hire, shop and pact are one row of symbols; amounts and seconds left sit in the corner. The scouts' advice glows gold, the doctrine in force green.

## Pacts and world events

- A world event is one symbol under the top bar with the seconds left, and who holds it. Hover for what it is and what to do.
- A Gods' pact is a row of symbols: the task with its count, the boon with its amount, take and pass. Running tasks and won
  boons stay as small symbols down the right side.
- The Spartan's mouse is locked: **hold Alt** to read them.
- Short news lines (sales, warnings) are still words: they carry amounts and fade by themselves.

## Clicked buildings and Traders

- Clicking a building shows its choices as symbols, after a tile that says what was clicked (its number: hands at work).
- A picked Trader or caravan shows each run as two place symbols; hovering says what it pays.

## The score boxes, the shop and Corinth's counter

- Top left, Thebes' standing Kleos and the cities' pact are two symbols; hovering reads them.
- The Spartan's shop sells squares with a drawing, level and price; what each does is in the pop-up.
- The Standard order and the three Palladium gifts are squares too (cost or pay in the corner, effect in the pop-up).
- A clicked shrine shows its god's symbol and what the offering costs; old buildings have their own symbol. The Delphi
  offering and Corinth's loans show their price in the pop-up.
- Corinth's counter is symbols in named groups (Prices, Order by ship, Hire, Loans, Sell to cities, Other); each price is a
  symbol with its percent and - / +.

## Layout

The line of keys runs along the very bottom, outside the order panel and between the minimap and Relations, so the
panel is only as wide as its buttons. The builder's menu is four wide. The spectator's camera jumps are icons.

## Still in words

Selling rows in the shop (they are amounts), short news lines, the Spartan's HUD, the
Trader-route and help pop-ups themselves.
