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
- `client/scripts/ui/portraits.gd` – pictures rendered at run time from the battlefield models.

## Built next

- **Buildings.** The builder's menu is a grid of building pictures.
- **City orders.** Doctrines, arms, rations, hire, shop and pact are one row of symbols; amounts and seconds left sit in the corner. The scouts' advice glows gold, the doctrine in force green.

## Not yet

Pacts and world events, the clicked-building choices, the other seats. The Spartan's mouse is locked, so that seat
needs something other than hovering.
