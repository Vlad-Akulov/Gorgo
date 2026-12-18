# Per-feature notes

Every new feature or balance round documents itself in its **own file here**: `docs/features/<short-name>.md`
(for example `docs/features/merchant-guards.md`). Do not append a section to `docs/prototype.md`: every open PR
appended at the same spot, and each merge turned the others into a docs conflict. Separate files never conflict.

Rules of thumb:
- One file per feature, named for the feature, not the PR.
- Start with the rule in a sentence or two, then the numbers (config struct names), then known gaps.
- Add a one-line pointer to your file below only if it helps; to avoid a shared edit, you may skip it.

Older sections still live in `docs/prototype.md`; they can be moved out here one at a time.

Example: the Merchant guards would be `docs/features/merchant-guards.md`.
