# Ground cover

`PropPlacer._ground_cover` fills grass and hill tiles (not next to water) with tufts and flowers, drifts of bushes (a 4x4-tile hash field makes them cluster) and the odd lone tree, so open ground isn't bare. Pure function of the map and seed, so every client sees the same layout. Cover is scaled up (about 2x) so it reads from the strategy camera.
