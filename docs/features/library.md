# The Library

Scarce economy only. Each city builds one Library (**L**, or the Worker's menu): Thebes for 5 silver and 3 wood, Athens
for 8 silver.

What only the city as a whole can order is done there, and nowhere else. Click the Library for its icons, with the cost
and what each does on hover, and click one or press its key while the Library is picked.

- **Thebes:** the five doctrines (Z X C T R). The one the Scouts advise glows gold.
- **Athens:** three stratagems, one at a time, then 25 s of rest. All numbers are guesses (`StratagemConfig`, `athens.h`).

| Key | Stratagem | Cost | What it does |
| --- | --- | --- | --- |
| Z | Megarian Decree | 8 silver | 60 s: Corinth's caravans and ships cannot use the port; Athens' sales there pay no fee. |
| X | Public Porters | 5 silver | 60 s: a Grain leaves each Farm every 2 s by itself, to a Workshop with room, or to market. |
| C | Arms Convoy | the Arms | At once: Thebes get the Arms they lack for a doctrine (up to 2) from your Workshops and pay your price. |

The price of Arms (Z fair, X dear) is set with a Workshop picked, and needs no Library.

Trade (the Grain choices J and Y, routes, pacts), hiring and relations are where they were. A doctrine already in force
and a price already set stay if the Library falls; new orders wait for another one. Bot cities build a Library and use it.
