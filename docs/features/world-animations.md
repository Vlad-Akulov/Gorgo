# World idle animations

`Landmarks.make` starts looping tweens when a landmark enters the tree (`Landmarks._animate`): beacon flames spin and bob, trade-post flags flutter, dock sails sway and its lantern breathes, beast-lair rings pulse. Units and monsters already animate through UnitMotion/MonsterAnim.

Fires are seen at work (`client/scripts/fire_fx.gd`, every view): whoever lights a watch-fire throws torch sparks into
it and whoever puts it out throws sand (the Spartan scoops with his shield), the flame grows, sinks and smokes, and
the forge's sacred fire catches and dies the same way. All of it is read from the ring's progress in the snapshot.
