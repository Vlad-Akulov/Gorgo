# Per-seat UI themes

`UiKit.PALETTES` gives each seat its own panel fill, frame colour, heading colour, button colour and frame shape: Sparta crimson with square corners, Thebes violet, Argo sailcloth cream on sea blue (round), the Gods night-indigo with gold-white frames (roundest), the Merchants olive green, the spectator slate, Odysseus sea-glass, Daedalus bronze with square corners. `UiKit.set_seat(root, faction)` selects one; `Net.start_real` / `use_fake_world` call it, and the pocket view sets seat 3. `panel_style()`, `top_bar()` (heavier accent line under the bar), the window theme (buttons) and the minimap frame read it. Currency colours (Bronze, Drachma, Devotion) stay gold on purpose.

To theme a new seat, add one row to `PALETTES` (and `HINTS`). Do not colour panels by hand.
