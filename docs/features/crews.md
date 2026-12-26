# More hands work faster

## Building

One Worker raises a building in the usual time. More Workers on the same site are quicker, by the square root of their
number: 2 are about 1.4 times as fast, 4 twice as fast, and 9 or more three times as fast, which is the limit. Only
Workers close enough to work on the site count.

## Watch-fires

Four fighters still light a watch-fire in 8 s, and it still takes 5 s to put one out, even alone. Each fighter past the
fourth adds a quarter to the speed, so 6 are one and a half times as fast and 8 or more twice as fast. This goes for
Thebes lighting and for anyone putting one out; the Spartan counts as one of the crew.

The numbers are guesses (`kBuildCrewMax` in `sim_tuning.h`, `BeaconConfig::crew_bonus` and `crew_max` in `trade.h`).
