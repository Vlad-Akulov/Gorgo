# Corinth's loans

Corinth earn about six times what a city does, so they can lend. From the third minute Corinth may offer a city 10 silver
(a button on their counter, one per city); the city takes it with the coin button by its orders, or lets the offer lapse
in 40 s.

- The city pays back 13 within 4 minutes: half of every sale it makes goes to the debt, it can pay the rest off at any
  time, and whatever it holds is taken when the time is up.
- **Default:** the time runs out with something still owed, or the city attacks a Corinthian caravan while in debt (not
  if Corinth declared war first). The debt grows by half and every whole silver the city comes by goes to Corinth until
  it is paid.
- **The Spartan:** while a city is in default, Corinth pay them 3 drachma for each of its people they kill, up to 5 (our pick, easy to drop).
- Corinth earn 3 Kleos for a loan paid back. One loan per city at a time, and a minute's rest between.

The bots lend to a city holding under 6 silver, and take a loan when short of silver with a Trader out. Numbers are
unplayed guesses: `LoanConfig` in `game/include/gorgo/game/athens.h`. Code: `game/src/loans.cpp`.
