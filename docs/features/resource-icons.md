# Resource icons

Every resource has one picture, shown in front of its name in every seat: silver (Bronze in the classic economy),
Drachma, wood and timber, Grain, Arms, goods, pelts, adamantium, Devotion, Kleos and population.

Resource and trade place names are also written in their own colour (silver pale, wood brown, pelts yellow, trade post
sand, Exchange amber, port peach and so on): the same font holds coloured copies of the letters, and `IconText.mark`
swaps them in. The palette is `NAME_COLOURS` in `tools/make_icons.py`.

The icons are characters of a colour font, `client/assets/icons.ttf`, built by `tools/make_icons.py` (edit the shapes
there and run it). `client/scripts/icon_text.gd` hangs the font behind the game's text font and is registered as the
game's translation, so any Label, Button or tooltip that names a resource gets the icon by itself, and `text` stays as
written. Text drawn by hand (`draw_string`, `Label3D`) has to call `IconText.mark`.
