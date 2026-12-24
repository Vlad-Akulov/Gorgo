# Icon menus with pop-ups

Menus show pictures instead of words. Hovering one opens a card with its name, key, price, use and, if it is greyed
out, why. Once a player knows the pictures there is nothing to read.

## Built so far

- **Troops (Thebes, Athens).** Click a tooth field, Agora, Barracks, Pit or Workshop: its troops stand in a row at the
  bottom. While a building is picked the city's other orders (doctrines, market, Exchange) are put away, so the panel
  stays small; click the ground to bring them back. The number keys work as before, picked or not.

## The pieces

- `client/scripts/ui/icon_button.gd` – the square button with its key in the corner.
- `client/scripts/ui/hover_card.gd` – the pop-up. Red numbers are what you are short of.
- `client/scripts/ui/portraits.gd` – pictures rendered at run time from the battlefield models.

## Not yet

Buildings and city orders, pacts and world events, the other seats. The Spartan's mouse is locked, so that seat
needs something other than hovering.
