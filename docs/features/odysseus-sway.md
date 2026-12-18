# Odysseus: the Sway

Hold Use among Theban soldiers (nothing else in reach: no building, loaded Trader, till or shrine) for 2.5 s. A share of the soldiers within 6 m (35%, at least one, at most 4 per Sway, 8 held at once) turn: they become his units for 75 s, follow him, and cut down Theban units first and Theban buildings after. Then the spell fades and they walk back to Thebes. 25 s cooldown. Each one turned is +1 Kleos for him; their kills pay him like his own.

Workers, Traders, Drummers and the Merchants' Guards cannot be swayed. Thebes' units do not fight them back (units only ever target heroes and Standards), so they are a screen, not a target. Best used with the Veil, so the soldiers never see him.

Code: `Sim::tick_infiltrator` (the Sway branch), `Sim::tick_turncoat`, `InfiltratorConfig::sway_*` / `turncoat_*` (all guesses), prompt in `infiltrator_hints.gd`.
