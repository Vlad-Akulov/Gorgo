# Pacts between Thebes and Athens

A standing contract that only works if both cities do their part. From 90 s in, one is put on offer for 45 s, and both
must sign (**O**). Offers take turns (Arms, timber, Grain):

| Pact | Delivery, within 3 minutes | What Athens do | What Thebes do |
|---|---|---|---|
| Arms | Thebes fetch 3 Arms from an Athenian Workshop | Grow and haul Grain so the Arms exist | Send a unit (**H**), with silver |
| Timber | Athenian Traders buy 6 wood at a Sawmill | Keep a Trader alive and silver for it | Keep selling (**Y**) and hold wood |
| Grain | Theban Traders buy 6 Grain at Athenian Farms | Keep the Farms open (**J**) and stocked | Keep a Trader alive and silver for it |

- **Met:** 4 Kleos to each city, and 3 more for every pact met in a row before it (4, 7, 10, then 13 each). An offer
  that lapses because either city would not sign, or a pact that is missed or broken, starts the row again from 4.
- **Missed:** the city that held it up pays the other 5 silver (60 in the classic economy). Arms: Thebes are to blame if
  the Arms stood waiting in the Workshops, else Athens. Timber: Thebes are to blame if they refused or had no wood to
  spare, else Athens. Grain: Thebes are to blame if it stood on the Farms, else Athens.
- **Shutting your side** of a signed pact (Athens refusing Arms or closing their Farms, Thebes keeping their timber) breaks it at once and you pay.
  You cannot sign with your side shut.
- The next offer comes 60 s later.

The Spartan can sink a pact by killing the Trader, razing the Workshop or Sawmill, or catching the runner. The panel at
the top left shows the offer or the count, the time left, and each city's loaded carts. Bots sign what they can meet.
Numbers are guesses (`PactConfig`, `athens.h`); code `game/src/pact.cpp`.
