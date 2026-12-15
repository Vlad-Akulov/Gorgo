extends SceneTree
## godot --headless --path client --script res://godot_map/tests/run_monsters_tests.gd
## Vectors below were printed by a throwaway C++ driver (g++ -std=c++20) linking
## world/wander/wander.cpp, using the crete_proto routes (metres -> cm via llround,
## 400 cm/s, 20 Hz, 400 pause ticks). Seeds are the signed view of the u64 seed.
## VEC rows: [route, seed, tick, x_cm, y_cm, heading, moving, segment, next_wp, eta, pause_left]
var failures := 0


func check(c: bool, msg: String) -> void:
	if not c:
		failures += 1
	print("  ok   " if c else "  FAIL ", msg)


# generated from C++ driver
const VEC := [
	["cretan_bull", 0, 0, 112800, 122400, 49985, 1, 3, 0, 2007, 0],
	["cretan_bull", 0, 1, 112801, 122381, 49985, 1, 3, 0, 2006, 0],
	["cretan_bull", 0, 2, 112803, 122361, 49985, 1, 3, 0, 2005, 0],
	["cretan_bull", 0, 19, 112830, 122022, 49985, 1, 3, 0, 1988, 0],
	["cretan_bull", 0, 20, 112831, 122002, 49985, 1, 3, 0, 1987, 0],
	["cretan_bull", 0, 399, 113436, 114448, 49985, 1, 3, 0, 1608, 0],
	["cretan_bull", 0, 400, 113437, 114428, 49985, 1, 3, 0, 1607, 0],
	["cretan_bull", 0, 1000, 114394, 102470, 49985, 1, 3, 0, 1007, 0],
	["cretan_bull", 0, 5000, 167846, 81320, 65319, 1, 0, 1, 1248, 0],
	["cretan_bull", 0, 12345, 125317, 122144, 32555, 1, 2, 3, 626, 0],
	["cretan_bull", 0, 4457, 156989, 81547, 65319, 1, 0, 1, 1791, 0],
	["cretan_bull", 0, 6685, 192771, 81539, 16801, 1, 1, 2, 1965, 0],
	["cretan_bull", 0, 13370, 112800, 122400, 32555, 0, 2, 0, 2008, 1],
	["cretan_bull", 0, 13371, 112800, 122400, 49985, 1, 3, 0, 2007, 0],
	["cretan_bull", 0, 13372, 112801, 122381, 49985, 1, 3, 0, 2006, 0],
	["cretan_bull", 0, 93930, 113330, 115764, 49985, 1, 3, 0, 1674, 0],
	["cretan_bull", 0, 100000, 192800, 80800, 65319, 0, 0, 2, 2247, 245],
	["cretan_bull", 0, 1099511627781, 151490, 81661, 65319, 1, 0, 1, 2066, 0],
	["cretan_bull", 0, 1125899907842607, 191061, 120802, 32555, 1, 2, 3, 3914, 0],
	["cretan_bull", 0, 9223372036854775807, 116000, 82400, 49985, 0, 3, 1, 4231, 390],
	["cretan_bull", 7, 0, 112800, 122400, 49985, 1, 3, 0, 2007, 0],
	["cretan_bull", 7, 1, 112801, 122381, 49985, 1, 3, 0, 2006, 0],
	["cretan_bull", 7, 2, 112803, 122361, 49985, 1, 3, 0, 2005, 0],
	["cretan_bull", 7, 19, 112830, 122022, 49985, 1, 3, 0, 1988, 0],
	["cretan_bull", 7, 20, 112831, 122002, 49985, 1, 3, 0, 1987, 0],
	["cretan_bull", 7, 399, 113436, 114448, 49985, 1, 3, 0, 1608, 0],
	["cretan_bull", 7, 400, 113437, 114428, 49985, 1, 3, 0, 1607, 0],
	["cretan_bull", 7, 1000, 114394, 102470, 49985, 1, 3, 0, 1007, 0],
	["cretan_bull", 7, 5000, 167846, 81320, 65319, 1, 0, 1, 1248, 0],
	["cretan_bull", 7, 12345, 125317, 122144, 32555, 1, 2, 3, 626, 0],
	["cretan_bull", 7, 4457, 156989, 81547, 65319, 1, 0, 1, 1791, 0],
	["cretan_bull", 7, 6685, 192771, 81539, 16801, 1, 1, 2, 1965, 0],
	["cretan_bull", 7, 13370, 112800, 122400, 32555, 0, 2, 0, 2008, 1],
	["cretan_bull", 7, 13371, 112800, 122400, 49985, 1, 3, 0, 2007, 0],
	["cretan_bull", 7, 13372, 112801, 122381, 49985, 1, 3, 0, 2006, 0],
	["cretan_bull", 7, 93930, 113330, 115764, 49985, 1, 3, 0, 1674, 0],
	["cretan_bull", 7, 100000, 192800, 80800, 65319, 0, 0, 2, 2247, 245],
	["cretan_bull", 7, 1099511627781, 151490, 81661, 65319, 1, 0, 1, 2066, 0],
	["cretan_bull", 7, 1125899907842607, 191061, 120802, 32555, 1, 2, 3, 3914, 0],
	["cretan_bull", 7, 9223372036854775807, 116000, 82400, 49985, 0, 3, 1, 4231, 390],
	["cretan_bull", 7, 0, 112800, 122400, 49985, 1, 3, 0, 2007, 0],
	["cretan_bull", 7, 362, 113377, 115186, 49985, 1, 3, 0, 1645, 0],
	["cretan_bull", 7, 724, 113954, 107971, 49985, 1, 3, 0, 1283, 0],
	["cretan_bull", 7, 1086, 114531, 100756, 49985, 1, 3, 0, 921, 0],
	["cretan_bull", 7, 1448, 115108, 93542, 49985, 1, 3, 0, 559, 0],
	["cretan_bull", 7, 1810, 115685, 86327, 49985, 1, 3, 0, 197, 0],
	["cretan_bull", 7, 2172, 116000, 82400, 49985, 0, 3, 1, 4076, 235],
	["cretan_bull", 7, 2534, 118539, 82348, 65319, 1, 0, 1, 3714, 0],
	["cretan_bull", 7, 2896, 125777, 82197, 65319, 1, 0, 1, 3352, 0],
	["cretan_bull", 7, 3258, 133015, 82046, 65319, 1, 0, 1, 2990, 0],
	["cretan_bull", 7, 3620, 140253, 81895, 65319, 1, 0, 1, 2628, 0],
	["cretan_bull", 7, 3982, 147491, 81744, 65319, 1, 0, 1, 2266, 0],
	["cretan_bull", 7, 4344, 154729, 81594, 65319, 1, 0, 1, 1904, 0],
	["cretan_bull", 7, 4706, 161968, 81443, 65319, 1, 0, 1, 1542, 0],
	["cretan_bull", 7, 5068, 169206, 81292, 65319, 1, 0, 1, 1180, 0],
	["cretan_bull", 7, 5430, 176444, 81141, 65319, 1, 0, 1, 818, 0],
	["cretan_bull", 7, 5792, 183682, 80990, 65319, 1, 0, 1, 456, 0],
	["cretan_bull", 7, 6154, 190920, 80840, 65319, 1, 0, 1, 94, 0],
	["cretan_bull", 7, 6516, 192800, 80800, 65319, 0, 0, 2, 2134, 132],
	["cretan_bull", 7, 6878, 192617, 85395, 16801, 1, 1, 2, 1772, 0],
	["cretan_bull", 7, 7240, 192327, 92628, 16801, 1, 1, 2, 1410, 0],
	["cretan_bull", 7, 7602, 192038, 99860, 16801, 1, 1, 2, 1048, 0],
	["cretan_bull", 7, 7964, 191749, 107093, 16801, 1, 1, 2, 686, 0],
	["cretan_bull", 7, 8326, 191459, 114326, 16801, 1, 1, 2, 324, 0],
	["cretan_bull", 7, 8688, 191200, 120800, 16801, 0, 1, 3, 4283, 362],
	["cretan_bull", 7, 9050, 191200, 120800, 32555, 1, 2, 3, 3921, 0],
	["cretan_bull", 7, 9412, 183962, 120947, 32555, 1, 2, 3, 3559, 0],
	["cretan_bull", 7, 9774, 176724, 121095, 32555, 1, 2, 3, 3197, 0],
	["cretan_bull", 7, 10136, 169486, 121243, 32555, 1, 2, 3, 2835, 0],
	["cretan_bull", 7, 10498, 162248, 121390, 32555, 1, 2, 3, 2473, 0],
	["cretan_bull", 7, 10860, 155010, 121538, 32555, 1, 2, 3, 2111, 0],
	["cretan_bull", 7, 11222, 147772, 121686, 32555, 1, 2, 3, 1749, 0],
	["cretan_bull", 7, 11584, 140533, 121834, 32555, 1, 2, 3, 1387, 0],
	["cretan_bull", 7, 11946, 133295, 121981, 32555, 1, 2, 3, 1025, 0],
	["cretan_bull", 7, 12308, 126057, 122129, 32555, 1, 2, 3, 663, 0],
	["cretan_bull", 7, 12670, 118819, 122277, 32555, 1, 2, 3, 301, 0],
	["cretan_bull", 7, 13032, 112800, 122400, 32555, 0, 2, 0, 2346, 339],
	["cretan_bull", 42, 0, 192800, 80800, 16801, 1, 1, 2, 2002, 0],
	["cretan_bull", 42, 1, 192800, 80819, 16801, 1, 1, 2, 2001, 0],
	["cretan_bull", 42, 2, 192799, 80839, 16801, 1, 1, 2, 2000, 0],
	["cretan_bull", 42, 19, 192785, 81179, 16801, 1, 1, 2, 1983, 0],
	["cretan_bull", 42, 20, 192785, 81199, 16801, 1, 1, 2, 1982, 0],
	["cretan_bull", 42, 399, 192482, 88772, 16801, 1, 1, 2, 1603, 0],
	["cretan_bull", 42, 400, 192481, 88792, 16801, 1, 1, 2, 1602, 0],
	["cretan_bull", 42, 1000, 192001, 100780, 16801, 1, 1, 2, 1002, 0],
	["cretan_bull", 42, 5000, 139254, 121860, 32555, 1, 2, 3, 1323, 0],
	["cretan_bull", 42, 12345, 180283, 81061, 65319, 1, 0, 1, 626, 0],
	["cretan_bull", 42, 4457, 150111, 121638, 32555, 1, 2, 3, 1866, 0],
	["cretan_bull", 42, 6685, 112800, 122400, 32555, 0, 2, 0, 2045, 38],
	["cretan_bull", 42, 13370, 192800, 80800, 65319, 0, 0, 2, 2003, 1],
	["cretan_bull", 42, 13371, 192800, 80800, 16801, 1, 1, 2, 2002, 0],
	["cretan_bull", 42, 13372, 192800, 80819, 16801, 1, 1, 2, 2001, 0],
	["cretan_bull", 42, 93930, 192534, 87453, 16801, 1, 1, 2, 1669, 0],
	["cretan_bull", 42, 100000, 112800, 122400, 32555, 0, 2, 0, 2327, 320],
	["cretan_bull", 42, 1099511627781, 155610, 121526, 32555, 1, 2, 3, 2141, 0],
	["cretan_bull", 42, 1125899907842607, 116000, 82400, 49985, 0, 3, 1, 3914, 73],
	["cretan_bull", 42, 9223372036854775807, 191200, 120800, 16801, 0, 1, 3, 4306, 385],
	["cretan_bull", 12345, 0, 116000, 82400, 65319, 1, 0, 1, 3841, 0],
	["cretan_bull", 12345, 1, 116019, 82400, 65319, 1, 0, 1, 3840, 0],
	["cretan_bull", 12345, 2, 116039, 82400, 65319, 1, 0, 1, 3839, 0],
	["cretan_bull", 12345, 19, 116379, 82393, 65319, 1, 0, 1, 3822, 0],
	["cretan_bull", 12345, 20, 116399, 82392, 65319, 1, 0, 1, 3821, 0],
	["cretan_bull", 12345, 399, 123977, 82234, 65319, 1, 0, 1, 3442, 0],
	["cretan_bull", 12345, 400, 123997, 82234, 65319, 1, 0, 1, 3441, 0],
	["cretan_bull", 12345, 1000, 135994, 81984, 65319, 1, 0, 1, 2841, 0],
	["cretan_bull", 12345, 5000, 192194, 95964, 16801, 1, 1, 2, 1243, 0],
	["cretan_bull", 12345, 12345, 115001, 94877, 49985, 1, 3, 0, 626, 0],
	["cretan_bull", 12345, 4457, 192628, 85115, 16801, 1, 1, 2, 1786, 0],
	["cretan_bull", 12345, 6685, 190361, 120817, 32555, 1, 2, 3, 3879, 0],
	["cretan_bull", 12345, 13370, 116000, 82400, 49985, 0, 3, 1, 3842, 1],
	["cretan_bull", 12345, 13371, 116000, 82400, 65319, 1, 0, 1, 3841, 0],
	["cretan_bull", 12345, 13372, 116019, 82400, 65319, 1, 0, 1, 3840, 0],
	["cretan_bull", 12345, 93930, 122658, 82262, 65319, 1, 0, 1, 3508, 0],
	["cretan_bull", 12345, 100000, 191200, 120800, 16801, 0, 1, 3, 4161, 240],
	["cretan_bull", 12345, 1099511627781, 192800, 80800, 65319, 0, 0, 2, 2061, 59],
	["cretan_bull", 12345, 1125899907842607, 142933, 121785, 32555, 1, 2, 3, 1507, 0],
	["cretan_bull", 12345, 9223372036854775807, 156329, 81560, 65319, 1, 0, 1, 1824, 0],
	["cretan_bull", -1, 0, 116000, 82400, 65319, 1, 0, 1, 3841, 0],
	["cretan_bull", -1, 1, 116019, 82400, 65319, 1, 0, 1, 3840, 0],
	["cretan_bull", -1, 2, 116039, 82400, 65319, 1, 0, 1, 3839, 0],
	["cretan_bull", -1, 19, 116379, 82393, 65319, 1, 0, 1, 3822, 0],
	["cretan_bull", -1, 20, 116399, 82392, 65319, 1, 0, 1, 3821, 0],
	["cretan_bull", -1, 399, 123977, 82234, 65319, 1, 0, 1, 3442, 0],
	["cretan_bull", -1, 400, 123997, 82234, 65319, 1, 0, 1, 3441, 0],
	["cretan_bull", -1, 1000, 135994, 81984, 65319, 1, 0, 1, 2841, 0],
	["cretan_bull", -1, 5000, 192194, 95964, 16801, 1, 1, 2, 1243, 0],
	["cretan_bull", -1, 12345, 115001, 94877, 49985, 1, 3, 0, 626, 0],
	["cretan_bull", -1, 4457, 192628, 85115, 16801, 1, 1, 2, 1786, 0],
	["cretan_bull", -1, 6685, 190361, 120817, 32555, 1, 2, 3, 3879, 0],
	["cretan_bull", -1, 13370, 116000, 82400, 49985, 0, 3, 1, 3842, 1],
	["cretan_bull", -1, 13371, 116000, 82400, 65319, 1, 0, 1, 3841, 0],
	["cretan_bull", -1, 13372, 116019, 82400, 65319, 1, 0, 1, 3840, 0],
	["cretan_bull", -1, 93930, 122658, 82262, 65319, 1, 0, 1, 3508, 0],
	["cretan_bull", -1, 100000, 191200, 120800, 16801, 0, 1, 3, 4161, 240],
	["cretan_bull", -1, 1099511627781, 192800, 80800, 65319, 0, 0, 2, 2061, 59],
	["cretan_bull", -1, 1125899907842607, 142933, 121785, 32555, 1, 2, 3, 1507, 0],
	["cretan_bull", -1, 9223372036854775807, 156329, 81560, 65319, 1, 0, 1, 1824, 0],
	["cretan_bull", -9223372036854775807, 0, 191200, 120800, 32555, 1, 2, 3, 3921, 0],
	["cretan_bull", -9223372036854775807, 1, 191181, 120800, 32555, 1, 2, 3, 3920, 0],
	["cretan_bull", -9223372036854775807, 2, 191161, 120800, 32555, 1, 2, 3, 3919, 0],
	["cretan_bull", -9223372036854775807, 19, 190821, 120807, 32555, 1, 2, 3, 3902, 0],
	["cretan_bull", -9223372036854775807, 20, 190801, 120808, 32555, 1, 2, 3, 3901, 0],
	["cretan_bull", -9223372036854775807, 399, 183223, 120962, 32555, 1, 2, 3, 3522, 0],
	["cretan_bull", -9223372036854775807, 400, 183203, 120963, 32555, 1, 2, 3, 3521, 0],
	["cretan_bull", -9223372036854775807, 1000, 171206, 121208, 32555, 1, 2, 3, 2921, 0],
	["cretan_bull", -9223372036854775807, 5000, 113882, 108868, 49985, 1, 3, 0, 1328, 0],
	["cretan_bull", -9223372036854775807, 12345, 191701, 108292, 16801, 1, 1, 2, 626, 0],
	["cretan_bull", -9223372036854775807, 4457, 113016, 119690, 49985, 1, 3, 0, 1871, 0],
	["cretan_bull", -9223372036854775807, 6685, 116000, 82400, 49985, 0, 3, 1, 3884, 43],
	["cretan_bull", -9223372036854775807, 13370, 191200, 120800, 16801, 0, 1, 3, 3922, 1],
	["cretan_bull", -9223372036854775807, 13371, 191200, 120800, 32555, 1, 2, 3, 3921, 0],
	["cretan_bull", -9223372036854775807, 13372, 191181, 120800, 32555, 1, 2, 3, 3920, 0],
	["cretan_bull", -9223372036854775807, 93930, 184542, 120935, 32555, 1, 2, 3, 3588, 0],
	["cretan_bull", -9223372036854775807, 100000, 116000, 82400, 49985, 0, 3, 1, 4166, 325],
	["cretan_bull", -9223372036854775807, 1099511627781, 112800, 122400, 32555, 0, 2, 0, 2146, 139],
	["cretan_bull", -9223372036854775807, 1125899907842607, 162567, 81430, 65319, 1, 0, 1, 1512, 0],
	["cretan_bull", -9223372036854775807, 9223372036854775807, 150871, 121623, 32555, 1, 2, 3, 1904, 0],
	["talos", 0, 0, 271060, 90260, 17810, 1, 15, 0, 1237, 0],
	["talos", 0, 1, 271058, 90279, 17810, 1, 15, 0, 1236, 0],
	["talos", 0, 2, 271055, 90299, 17810, 1, 15, 0, 1235, 0],
	["talos", 0, 19, 271009, 90636, 17810, 1, 15, 0, 1218, 0],
	["talos", 0, 20, 271006, 90656, 17810, 1, 15, 0, 1217, 0],
	["talos", 0, 399, 269973, 98162, 17810, 1, 15, 0, 838, 0],
	["talos", 0, 400, 269971, 98182, 17810, 1, 15, 0, 837, 0],
	["talos", 0, 1000, 268336, 110065, 17810, 1, 15, 0, 237, 0],
	["talos", 0, 5000, 217113, 141054, 30712, 1, 1, 2, 637, 0],
	["talos", 0, 12345, 98922, 154615, 35818, 1, 4, 5, 431, 0],
	["talos", 0, 11336, 118238, 160430, 35818, 1, 4, 5, 1440, 0],
	["talos", 0, 17004, 49660, 113580, 46452, 0, 6, 8, 1172, 83],
	["talos", 0, 34008, 271060, 90260, 8790, 0, 14, 0, 1238, 1],
	["talos", 0, 34009, 271060, 90260, 17810, 1, 15, 0, 1237, 0],
	["talos", 0, 34010, 271058, 90279, 17810, 1, 15, 0, 1236, 0],
	["talos", 0, 238396, 270153, 96855, 17810, 1, 15, 0, 904, 0],
	["talos", 0, 100000, 251190, 67970, 4072, 0, 13, 15, 1627, 133],
	["talos", 0, 1099511627781, 112992, 158851, 35818, 1, 4, 5, 1166, 0],
	["talos", 0, 1125899907842607, 190194, 48904, 1782, 1, 12, 13, 1281, 0],
	["talos", 0, 9223372036854775807, 59020, 72398, 51653, 1, 8, 9, 141, 0],
	["talos", 7, 0, 49660, 113580, 51324, 1, 7, 8, 1089, 0],
	["talos", 7, 1, 49664, 113561, 51324, 1, 7, 8, 1088, 0],
	["talos", 7, 2, 49668, 113541, 51324, 1, 7, 8, 1087, 0],
	["talos", 7, 19, 49738, 113209, 51324, 1, 7, 8, 1070, 0],
	["talos", 7, 20, 49742, 113189, 51324, 1, 7, 8, 1069, 0],
	["talos", 7, 399, 51308, 105776, 51324, 1, 7, 8, 690, 0],
	["talos", 7, 400, 51312, 105757, 51324, 1, 7, 8, 689, 0],
	["talos", 7, 1000, 53792, 94021, 51324, 1, 7, 8, 89, 0],
	["talos", 7, 5000, 90670, 53260, 60458, 0, 9, 11, 2315, 207],
	["talos", 7, 12345, 215440, 53260, 1782, 0, 12, 14, 2283, 350],
	["talos", 7, 11336, 196540, 49999, 1782, 1, 12, 13, 959, 0],
	["talos", 7, 17004, 270837, 91884, 17810, 1, 15, 0, 1155, 0],
	["talos", 7, 34008, 49660, 113580, 46452, 0, 6, 8, 1090, 1],
	["talos", 7, 34009, 49660, 113580, 51324, 1, 7, 8, 1089, 0],
	["talos", 7, 34010, 49664, 113561, 51324, 1, 7, 8, 1088, 0],
	["talos", 7, 238396, 51036, 107067, 51324, 1, 7, 8, 756, 0],
	["talos", 7, 100000, 56101, 137166, 37029, 1, 5, 6, 12, 0],
	["talos", 7, 1099511627781, 201940, 50930, 1782, 1, 12, 13, 685, 0],
	["talos", 7, 1125899907842607, 121243, 161335, 35818, 1, 4, 5, 1597, 0],
	["talos", 7, 9223372036854775807, 252443, 128916, 24963, 1, 0, 1, 476, 0],
	["talos", 7, 0, 49660, 113580, 51324, 1, 7, 8, 1089, 0],
	["talos", 7, 920, 53461, 95586, 51324, 1, 7, 8, 169, 0],
	["talos", 7, 1840, 55826, 85465, 51653, 1, 8, 9, 814, 0],
	["talos", 7, 2760, 59690, 69660, 51653, 0, 8, 10, 2047, 294],
	["talos", 7, 3680, 70753, 63804, 60458, 1, 9, 10, 1127, 0],
	["talos", 7, 4600, 87011, 55197, 60458, 1, 9, 10, 207, 0],
	["talos", 7, 5520, 96879, 52472, 64219, 1, 10, 11, 1795, 0],
	["talos", 7, 6440, 115131, 50155, 64219, 1, 10, 11, 875, 0],
	["talos", 7, 7360, 132490, 47950, 64219, 0, 10, 12, 2447, 355],
	["talos", 7, 8280, 143779, 47467, 65090, 1, 11, 12, 1527, 0],
	["talos", 7, 9200, 162161, 46680, 65090, 1, 11, 12, 607, 0],
	["talos", 7, 10120, 174290, 46160, 65090, 0, 11, 13, 2175, 87],
	["talos", 7, 11040, 190706, 48992, 1782, 1, 12, 13, 1255, 0],
	["talos", 7, 11960, 208837, 52120, 1782, 1, 12, 13, 335, 0],
	["talos", 7, 12880, 218861, 54667, 4072, 1, 13, 14, 1748, 0],
	["talos", 7, 13800, 235876, 61668, 4072, 1, 13, 14, 828, 0],
	["talos", 7, 14720, 251190, 67970, 4072, 0, 13, 15, 1802, 308],
	["talos", 7, 15640, 259329, 77100, 8790, 1, 14, 15, 882, 0],
	["talos", 7, 16560, 271060, 90260, 8790, 0, 14, 0, 1599, 362],
	["talos", 7, 17480, 269540, 101311, 17810, 1, 15, 0, 679, 0],
	["talos", 7, 18400, 267690, 114760, 17810, 0, 15, 1, 1676, 159],
	["talos", 7, 19320, 256544, 125108, 24963, 1, 0, 1, 756, 0],
	["talos", 7, 20240, 245470, 135390, 24963, 0, 0, 2, 2319, 236],
	["talos", 7, 21160, 232056, 138069, 30712, 1, 1, 2, 1399, 0],
	["talos", 7, 22080, 214014, 141673, 30712, 1, 1, 2, 479, 0],
	["talos", 7, 23000, 203855, 143842, 28961, 1, 2, 3, 1655, 0],
	["talos", 7, 23920, 186675, 150406, 28961, 1, 2, 3, 735, 0],
	["talos", 7, 24840, 172950, 155650, 28961, 0, 2, 4, 2402, 215],
	["talos", 7, 25760, 159115, 158335, 30768, 1, 3, 4, 1482, 0],
	["talos", 7, 26680, 141060, 161839, 30768, 1, 3, 4, 562, 0],
	["talos", 7, 27600, 130030, 163980, 30768, 0, 3, 5, 2098, 42],
	["talos", 7, 28520, 113222, 158920, 35818, 1, 4, 5, 1178, 0],
	["talos", 7, 29440, 95610, 153618, 35818, 1, 4, 5, 258, 0],
	["talos", 7, 30360, 85863, 150049, 37029, 1, 5, 6, 1634, 0],
	["talos", 7, 31280, 68982, 142742, 37029, 1, 5, 6, 714, 0],
	["talos", 7, 32200, 55880, 137070, 37029, 0, 5, 7, 1409, 194],
	["talos", 7, 33120, 52164, 123034, 46452, 1, 6, 7, 489, 0],
	["talos", 42, 0, 90670, 152130, 37029, 1, 5, 6, 1896, 0],
	["talos", 42, 1, 90652, 152123, 37029, 1, 5, 6, 1895, 0],
	["talos", 42, 2, 90634, 152115, 37029, 1, 5, 6, 1894, 0],
	["talos", 42, 19, 90322, 151980, 37029, 1, 5, 6, 1877, 0],
	["talos", 42, 20, 90304, 151972, 37029, 1, 5, 6, 1876, 0],
	["talos", 42, 399, 83349, 148961, 37029, 1, 5, 6, 1497, 0],
	["talos", 42, 400, 83331, 148953, 37029, 1, 5, 6, 1496, 0],
	["talos", 42, 1000, 72321, 144187, 37029, 1, 5, 6, 896, 0],
	["talos", 42, 5000, 54160, 92280, 51324, 0, 7, 9, 1565, 400],
	["talos", 42, 12345, 146856, 47335, 65090, 1, 11, 12, 1373, 0],
	["talos", 42, 11336, 132490, 47950, 64219, 0, 10, 12, 2382, 290],
	["talos", 42, 17004, 222800, 56288, 4072, 1, 13, 14, 1535, 0],
	["talos", 42, 34008, 90670, 152130, 35818, 0, 4, 6, 1897, 1],
	["talos", 42, 34009, 90670, 152130, 37029, 1, 5, 6, 1896, 0],
	["talos", 42, 34010, 90652, 152123, 37029, 1, 5, 6, 1895, 0],
	["talos", 42, 238396, 84560, 149485, 37029, 1, 5, 6, 1563, 0],
	["talos", 42, 100000, 121818, 161508, 35818, 1, 4, 5, 1627, 0],
	["talos", 42, 1099511627781, 132490, 47950, 64219, 0, 10, 12, 2108, 16],
	["talos", 42, 1125899907842607, 181634, 152332, 28961, 1, 2, 3, 465, 0],
	["talos", 42, 9223372036854775807, 259981, 77831, 8790, 1, 14, 15, 833, 0],
	["talos", 12345, 0, 267690, 114760, 24963, 1, 0, 1, 1517, 0],
	["talos", 12345, 1, 267676, 114773, 24963, 1, 0, 1, 1516, 0],
	["talos", 12345, 2, 267661, 114787, 24963, 1, 0, 1, 1515, 0],
	["talos", 12345, 19, 267412, 115018, 24963, 1, 0, 1, 1498, 0],
	["talos", 12345, 20, 267398, 115031, 24963, 1, 0, 1, 1497, 0],
	["talos", 12345, 399, 261846, 120186, 24963, 1, 0, 1, 1118, 0],
	["talos", 12345, 400, 261832, 120199, 24963, 1, 0, 1, 1117, 0],
	["talos", 12345, 1000, 253043, 128359, 24963, 1, 0, 1, 517, 0],
	["talos", 12345, 5000, 193416, 147830, 28961, 1, 2, 3, 1096, 0],
	["talos", 12345, 12345, 75881, 145728, 37029, 1, 5, 6, 1090, 0],
	["talos", 12345, 11336, 90670, 152130, 35818, 0, 4, 6, 2099, 203],
	["talos", 12345, 17004, 54468, 91018, 51653, 1, 8, 9, 1100, 0],
	["talos", 12345, 34008, 267690, 114760, 17810, 0, 15, 1, 1518, 1],
	["talos", 12345, 34009, 267690, 114760, 24963, 1, 0, 1, 1517, 0],
	["talos", 12345, 34010, 267676, 114773, 24963, 1, 0, 1, 1516, 0],
	["talos", 12345, 238396, 262813, 119288, 24963, 1, 0, 1, 1184, 0],
	["talos", 12345, 100000, 271060, 90260, 8790, 0, 14, 0, 1627, 390],
	["talos", 12345, 1099511627781, 89368, 151567, 37029, 1, 5, 6, 1825, 0],
	["talos", 12345, 1125899907842607, 215440, 53260, 1782, 0, 12, 14, 1977, 44],
	["talos", 12345, 9223372036854775807, 79059, 59407, 60458, 1, 9, 10, 657, 0],
	["talos", -1, 0, 267690, 114760, 24963, 1, 0, 1, 1517, 0],
	["talos", -1, 1, 267676, 114773, 24963, 1, 0, 1, 1516, 0],
	["talos", -1, 2, 267661, 114787, 24963, 1, 0, 1, 1515, 0],
	["talos", -1, 19, 267412, 115018, 24963, 1, 0, 1, 1498, 0],
	["talos", -1, 20, 267398, 115031, 24963, 1, 0, 1, 1497, 0],
	["talos", -1, 399, 261846, 120186, 24963, 1, 0, 1, 1118, 0],
	["talos", -1, 400, 261832, 120199, 24963, 1, 0, 1, 1117, 0],
	["talos", -1, 1000, 253043, 128359, 24963, 1, 0, 1, 517, 0],
	["talos", -1, 5000, 193416, 147830, 28961, 1, 2, 3, 1096, 0],
	["talos", -1, 12345, 75881, 145728, 37029, 1, 5, 6, 1090, 0],
	["talos", -1, 11336, 90670, 152130, 35818, 0, 4, 6, 2099, 203],
	["talos", -1, 17004, 54468, 91018, 51653, 1, 8, 9, 1100, 0],
	["talos", -1, 34008, 267690, 114760, 17810, 0, 15, 1, 1518, 1],
	["talos", -1, 34009, 267690, 114760, 24963, 1, 0, 1, 1517, 0],
	["talos", -1, 34010, 267676, 114773, 24963, 1, 0, 1, 1516, 0],
	["talos", -1, 238396, 262813, 119288, 24963, 1, 0, 1, 1184, 0],
	["talos", -1, 100000, 271060, 90260, 8790, 0, 14, 0, 1627, 390],
	["talos", -1, 1099511627781, 89368, 151567, 37029, 1, 5, 6, 1825, 0],
	["talos", -1, 1125899907842607, 215440, 53260, 1782, 0, 12, 14, 1977, 44],
	["talos", -1, 9223372036854775807, 79059, 59407, 60458, 1, 9, 10, 657, 0],
	["talos", -9223372036854775807, 0, 90670, 53260, 64219, 1, 10, 11, 2108, 0],
	["talos", -9223372036854775807, 1, 90689, 53258, 64219, 1, 10, 11, 2107, 0],
	["talos", -9223372036854775807, 2, 90709, 53255, 64219, 1, 10, 11, 2106, 0],
	["talos", -9223372036854775807, 19, 91046, 53213, 64219, 1, 10, 11, 2089, 0],
	["talos", -9223372036854775807, 20, 91066, 53210, 64219, 1, 10, 11, 2088, 0],
	["talos", -9223372036854775807, 399, 98585, 52255, 64219, 1, 10, 11, 1709, 0],
	["talos", -9223372036854775807, 400, 98605, 52253, 64219, 1, 10, 11, 1708, 0],
	["talos", -9223372036854775807, 1000, 110508, 50742, 64219, 1, 10, 11, 1108, 0],
	["talos", -9223372036854775807, 5000, 174290, 46160, 1782, 1, 12, 13, 2088, 0],
	["talos", -9223372036854775807, 12345, 269344, 102737, 17810, 1, 15, 0, 607, 0],
	["talos", -9223372036854775807, 11336, 271060, 90260, 8790, 0, 14, 0, 1616, 379],
	["talos", -9223372036854775807, 17004, 211445, 142186, 30712, 1, 1, 2, 348, 0],
	["talos", -9223372036854775807, 34008, 90670, 53260, 60458, 0, 9, 11, 2109, 1],
	["talos", -9223372036854775807, 34009, 90670, 53260, 64219, 1, 10, 11, 2108, 0],
	["talos", -9223372036854775807, 34010, 90689, 53258, 64219, 1, 10, 11, 2107, 0],
	["talos", -9223372036854775807, 238396, 97276, 52422, 64219, 1, 10, 11, 1775, 0],
	["talos", -9223372036854775807, 100000, 61916, 68482, 60458, 1, 9, 10, 1627, 0],
	["talos", -9223372036854775807, 1099511627781, 271060, 90260, 8790, 0, 14, 0, 1342, 105],
	["talos", -9223372036854775807, 1125899907842607, 51201, 119400, 46452, 1, 6, 7, 301, 0],
	["talos", -9223372036854775807, 9223372036854775807, 172950, 155650, 28961, 0, 2, 4, 2435, 248]
]
const STARTS := [
	["cretan_bull", 0, 3],
	["cretan_bull", 7, 3],
	["cretan_bull", 42, 1],
	["cretan_bull", 12345, 0],
	["cretan_bull", -1, 0],
	["cretan_bull", -9223372036854775807, 2],
	["talos", 0, 15],
	["talos", 7, 7],
	["talos", 42, 5],
	["talos", 12345, 0],
	["talos", -1, 0],
	["talos", -9223372036854775807, 10]
]
const ATAN := [
	[0, 1, 0],
	[1, 0, 16384],
	[-1, 0, 49152],
	[0, -1, 32768],
	[5, -7, 26299],
	[-12345, 6789, 54396],
	[1000000, -3, 16384],
	[-4194304, 4194304, 57344],
	[3, 3, 8192],
	[-3, -3, 40960],
	[0, 0, 0],
	[1, -100000, 32768]
]
const ISQRT := [
	[0, 0],
	[1, 1],
	[2, 1],
	[3, 1],
	[99, 9],
	[4611686018427387904, 2147483648],
	[4611686018427387903, 2147483647],
	[9223372036854775807, 3037000499],
	[123456789012345, 11111111]
]
const SPLIT := [
	[0, -2152535657050944081],
	[1, -7995527694508729151],
	[7, 7191089600892374487],
	[42, -4767286540954276203],
	[-1, -1956407806741107680],
	[-9223372036854775808, 5196802822362493915]
]


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var map := MapData.load_file(repo.path_join("maps/crete_proto/map.json"))
	check(map.ok(), "crete_proto loads")
	print("integer helpers vs C++")
	var bad := 0
	for r in ATAN:
		if WanderRoute.atan2_turns(r[0], r[1]) != r[2]: bad += 1
	check(bad == 0, "atan2_turns: %d vectors" % ATAN.size())
	bad = 0
	for r in ISQRT:
		if WanderRoute.isqrt(r[0]) != r[1]: bad += 1
	check(bad == 0, "isqrt: %d vectors" % ISQRT.size())
	bad = 0
	for r in SPLIT:
		if WanderRoute.splitmix64(r[0]) != r[1]: bad += 1
	check(bad == 0, "splitmix64 (u64 wrap): %d vectors" % SPLIT.size())

	print("per-monster seeds (known answers computed in Python, tools/map/seedutil.py)")
	var P := WanderRoute.parse_seed
	check(P.call("18446744073709551615") == -1, "parse max u64 -> -1 (wraps)")
	check(P.call("0") == 0 and P.call("9223372036854775808") == -9223372036854775808, "parse 0 and 2^63")
	check(P.call("10068515067245865239") == -8378229006463686377, "parse bull seed wraps")
	for bs in ["18446744073709551616", "99999999999999999999", "184467440737095516150", "", "+1", "-1", "01", " 1", "1 ", "1a"]:
		check(P.call(bs) == null, "parse rejects %s" % bs)
	var BULL: int = P.call("10068515067245865239")
	var TAL: int = P.call("12312590129566531529")
	var MS := [0, 1, -2401053089206439923]  # 0xDEADBEEFCAFEF00D
	var EB := ["9768554983242368267", "17468528862071450936", "14349321108921733384"]
	var ET := ["4047119577194751077", "13859456100931161585", "14364048470981542494"]
	for k in 3:
		check(WanderRoute.effective_route_seed(BULL, MS[k]) == P.call(EB[k]), "bull effective seed match %d" % k)
		check(WanderRoute.effective_route_seed(TAL, MS[k]) == P.call(ET[k]), "talos effective seed match %d" % k)
	var mb0 := MonstersBuilder.new()
	var nd0 := mb0.build(map, repo.path_join("assets"), 0)
	check(mb0.entries["cretan_bull"]["seed"] == P.call(EB[0]), "builder uses map seed field (match_seed 0)")
	mb0.set_match_seed(MS[2])
	check(mb0.entries["talos"]["seed"] == P.call(ET[2]), "set_match_seed re-mixes")
	nd0.free()

	var routes := {}
	for mon in map.monsters:
		if mon["id"] in ["cretan_bull", "talos"]:
			routes[mon["id"]] = WanderRoute.from_metres(mon["route"])
	check(routes["cretan_bull"].cycle_ticks() == 13371 and routes["talos"].cycle_ticks() == 34009, "cycle ticks match C++ (13371, 34009)")
	print("route samples vs C++")
	bad = 0
	for r in STARTS:
		if routes[r[0]].start_index(r[1]) != r[2]: bad += 1
	check(bad == 0, "start_index: %d vectors" % STARTS.size())
	bad = 0
	for r in VEC:
		var s: Dictionary = routes[r[0]].sample(r[1], r[2])
		var p: Vector2i = s["pos"]
		var got := [p.x, p.y, s["heading"], 1 if s["moving"] else 0, s["segment"], s["next_waypoint"], s["eta_ticks"], s["pause_left"]]
		if got != r.slice(3):
			bad += 1
			print("    mismatch ", r, " got ", got)
	check(bad == 0, "sample(): %d vectors identical (pos, heading, moving, segment, next, eta, pause)" % VEC.size())

	print("determinism / wraparound")
	var rt: WanderRoute = routes["talos"]
	var cyc := rt.cycle_ticks()
	var same := true
	var wrap := true
	for t in [0, 1, 777, 5000, cyc - 1, cyc, cyc + 1, 123456789]:
		same = same and rt.sample(7, t) == rt.sample(7, t)
		wrap = wrap and rt.sample(7, t) == rt.sample(7, t + cyc) and rt.sample(7, t) == rt.sample(7, t + 5 * cyc)
	check(same, "same inputs, same sample")
	check(wrap, "closed route wraps exactly at cycle_ticks")
	var a: Dictionary = rt.sample(7, cyc - 1)
	var b: Dictionary = rt.sample(7, cyc)
	check((Vector2(a["pos"]) - Vector2(b["pos"])).length() <= 2.0 or not a["moving"], "no teleport across the wrap")
	var rb: WanderRoute = routes["cretan_bull"]
	var maxstep := 0.0
	var prev: Vector2 = Vector2(rb.sample(42, 0)["pos"])
	for t in range(1, rb.cycle_ticks() * 2):
		var q := Vector2(rb.sample(42, t)["pos"])
		maxstep = maxf(maxstep, q.distance_to(prev))
		prev = q
	check(maxstep <= 400.0 / 20.0 + 1.0, "bull moves <= speed/hz (+1cm) per tick over 2 loops (max %.2f cm)" % maxstep)

	print("yaw / heading")
	var ok := true
	for h in [0, 16384, 32768, 49152, 5000, 60000]:
		var th := WanderRoute.heading_rad(h)
		var want := Vector3(cos(th), 0, sin(th))  # sim dir: x -> Godot X, y -> Godot Z
		var fwd := Basis(Vector3.UP, WanderRoute.yaw_for_heading(h)) * Vector3(0, 0, -1)
		if fwd.distance_to(want) > 1e-5: ok = false
	check(ok, "model -Z points along sim heading (+x, +y(south), -x, -y)")
	var e := Basis(Vector3.UP, WanderRoute.yaw_for_heading(0)) * Vector3(0, 0, -1)
	check(e.distance_to(Vector3(1, 0, 0)) < 1e-5, "heading 0 faces +X")
	# moving sample: displacement direction agrees with the heading-derived facing
	var s0: Dictionary = rt.sample(7, 0)
	var s1: Dictionary = rt.sample(7, 20)
	var d := Vector2(s1["pos"]) - Vector2(s0["pos"])
	var f3 := Basis(Vector3.UP, WanderRoute.yaw_for_heading(s0["heading"])) * Vector3(0, 0, -1)
	check(d.normalized().distance_to(Vector2(f3.x, f3.z)) < 0.01, "travel direction == model forward")

	print("builder")
	var mb := MonstersBuilder.new()
	var node := mb.build(map, repo.path_join("assets"), 0)
	var drawable := 0
	for mon in map.monsters:
		if mon["layer"] != "labyrinth":
			drawable += 1
	check(drawable == 8 and node.get_child_count() == drawable, "one node per drawable monster (%d)" % node.get_child_count())
	check(mb.missing.is_empty(), "no missing models %s" % str(mb.missing))
	check(node.get_node_or_null("minotaur") == null, "minotaur skipped")
	var ids := []
	for c in node.get_children():
		ids.append(c.name)
		check(c.get_child_count() > 0 and c.get_child(0) is MeshInstance3D, "%s has meshes" % c.name)
	check(mb.stats["roamers"] == 2, "2 roamers")
	var bull: Node3D = node.get_node("cretan_bull")
	var p0 := bull.position
	var seed_bull: int = mb.entries["cretan_bull"]["seed"]
	mb.update(1000)
	var p1 := bull.position
	check(p0.distance_to(p1) > 1.0, "update(tick) moves the roamer (%.1f m)" % p0.distance_to(p1))
	var smp: Dictionary = (mb.entries["cretan_bull"]["route"] as WanderRoute).sample(seed_bull, 1000)
	var exp_xz := Vector2(smp["pos"]) / 100.0
	check(Vector2(p1.x, p1.z).distance_to(exp_xz) < 1e-4, "node sits on route sample at tick")
	check(absf(bull.position.y - maxf(map.height_at(exp_xz), map.sea_level_m)) < 1e-4, "on terrain")
	var on_route := true
	for t in range(0, 4000, 37):
		mb.update(t)
		var q := Vector2(bull.position.x, bull.position.z)
		var sm: Dictionary = (mb.entries["cretan_bull"]["route"] as WanderRoute).sample(seed_bull, t)
		var seg: int = sm["segment"]
		var A := Vector2(rb.points[seg]) / 100.0
		var B := Vector2(rb.points[(seg + 1) % rb.points.size()]) / 100.0
		var cp := Geometry2D.get_closest_point_to_segment(q, A, B)
		if q.distance_to(cp) > 0.02: on_route = false
	check(on_route, "roamer stays on its route polyline")
	var fwd := Basis(Vector3.UP, bull.rotation.y) * Vector3(0, 0, -1)
	var sm2: Dictionary = (mb.entries["cretan_bull"]["route"] as WanderRoute).sample(seed_bull, 3000)
	mb.update(3000)
	var hh := WanderRoute.heading_rad(sm2["heading"])
	check((Basis(Vector3.UP, bull.rotation.y) * Vector3(0, 0, -1)).distance_to(Vector3(cos(hh), 0, sin(hh))) < 1e-4, "node faces route heading")
	check(absf(node.get_node("scylla").position.y - map.sea_level_m) < 1e-4, "scylla at sea level")
	node.free()
	# animated mode: MonsterActors driven by the same route samples
	var am := MonstersBuilder.new()
	am.animated = true
	am.manual_step = true
	var anode := am.build(map, repo.path_join("assets"), 0)
	var abull: MonsterActor = am.entries["cretan_bull"]["actor"]
	check(abull != null and abull == am.entries["cretan_bull"]["node"], "animated: bull is a MonsterActor")
	check(abull.behavior.get("gait", "") == "quadruped", "animated: gait comes from the behaviour data")
	check(am.entries["scylla"]["actor"] != null, "animated: anchored monsters get an actor too")
	for t in range(1, 41):
		am.update(t)
		am.advance(0.05)
	check(abull.anim.state == MonsterAnim.State.WALK, "animated: a moving roamer walks")
	var exp2 := Vector2((am.entries["cretan_bull"]["route"] as WanderRoute).sample(am.entries["cretan_bull"]["seed"], 40)["pos"]) / 100.0
	check(Vector2(abull.position.x, abull.position.z).distance_to(exp2) < 1.0, "animated: actor follows the route sample (smoothing lag < 1 m)")
	var sc2: MonsterActor = am.entries["scylla"]["actor"]
	check(sc2.anim.state == MonsterAnim.State.IDLE, "animated: an anchored monster idles")
	anode.free()
	# lair wander: bit-exact against world/wander/lair.cpp (vectors printed by `lair_tests --vectors`)
	var sg := _synthetic_ground()
	var cases := {
		"open_r30m": [false, Vector2i(51200, 51200), 3000, 150, 100],
		"open_big_seed": [false, Vector2i(51200, 51200), 21000, 100, 400],
		"ground_r30m": [true, Vector2i(50400, 52000), 3000, 150, 100],
		"ground_r100m": [true, Vector2i(50400, 52000), 10000, 200, 60],
		"ground_fast": [true, Vector2i(52000, 49500), 5000, 900, 0],
	}
	var vec_ok := 0
	for v in LAIR_VEC:
		var c: Array = cases[v[0]]
		var lw := LairWander.make(c[1], c[2], c[3], 20, c[4], v[1], sg if c[0] else null)
		var ls: Dictionary = lw.sample(v[2])
		var good: bool = ls["pos"] == Vector2i(v[3], v[4]) and ls["heading"] == v[5] and ls["moving"] == (v[6] == 1)
		if not good:
			print("  vector %s seed=%d tick=%d: got %s h=%d m=%s" % [v[0], v[1], v[2], str(ls["pos"]), ls["heading"], str(ls["moving"])])
		else:
			vec_ok += 1
	check(vec_ok == LAIR_VEC.size() and LAIR_VEC.size() == 70, "lair: all %d C++ vectors match" % LAIR_VEC.size())
	check(LairWander.make(Vector2i.ZERO, 0, 100, 20, 0, 1) == null and LairWander.make(Vector2i.ZERO, 100, 0, 20, 0, 1) == null, "lair: bad config refused")
	var stuck := LairWander.make(Vector2i(48000, 48000), 3000, 150, 20, 100, 3, sg)
	check(stuck.sample(777)["pos"] == Vector2i(48000, 48000) and not stuck.sample(777)["moving"], "lair: centre on bad ground stays put")
	# following the server: fresh PackedState wins, the local route / lair is only a stand-in
	var fb := MonstersBuilder.new()
	fb.animated = true
	fb.manual_step = true
	var fnode := fb.build(map, repo.path_join("assets"), 0)
	var fe: Dictionary = fb.entries["cretan_bull"]
	var froute: WanderRoute = fe["route"]
	var fs500: Dictionary = froute.sample(fe["seed"], 500)
	var pkt := {"tick": 500, "x": fs500["pos"].x, "y": fs500["pos"].y, "heading": fs500["heading"], "mode": 0, "flags": 1}
	check(fb.source_of("cretan_bull", 520) == "local", "follow: offline (no packet) uses the local stand-in")
	fb.apply_server_state("cretan_bull", pkt)
	check(fb.source_of("cretan_bull", 520) == "server" and fb.source_of("cretan_bull", 500 + MonstersBuilder.SERVER_STALE_TICKS + 1) == "local", "follow: a fresh packet is followed, a stale one is not")
	var fs520: Dictionary = froute.sample(fe["seed"], 520)
	check(fb.state_at("cretan_bull", 520)["pos"] == Vector2(fs520["pos"]) / 100.0, "follow: an agreeing patrol packet extrapolates exactly along the shared path")
	fb.apply_server_state("cretan_bull", {"tick": 500, "x": fs500["pos"].x + 5000, "y": fs500["pos"].y, "heading": 0, "mode": 0, "flags": 0})
	check((fb.state_at("cretan_bull", 520)["pos"] as Vector2).distance_to(Vector2(fs500["pos"].x + 5000, fs500["pos"].y) / 100.0) < 1e-4, "follow: a disagreeing patrol packet is trusted (holds the server position)")
	fb.apply_server_state("cretan_bull", {"tick": 500, "x": 100000, "y": 100000, "heading": 0, "mode": 1, "flags": 1})
	var ch: Dictionary = fb.state_at("cretan_bull", 540)
	var chase_mps := float(fe["behavior"]["speed_mps"]["chase"])
	check(absf((ch["pos"] as Vector2).x - (1000.0 + chase_mps * 2.0)) < 0.01 and absf((ch["pos"] as Vector2).y - 1000.0) < 0.01, "follow: a chase packet moves along its heading at the chase speed")
	fb.update(540)
	fb.advance(0.05)
	check(fe["actor"].anim.state == MonsterAnim.State.CHASE, "follow: the actor plays the chase animation from the server mode")
	fb.update(500 + MonstersBuilder.SERVER_STALE_TICKS + 20)
	check(fb.source_of("cretan_bull", 500 + MonstersBuilder.SERVER_STALE_TICKS + 20) == "local", "follow: silence falls back to the local stand-in")
	# the bridge's world message: rows [agent_id, x_cm, y_cm, heading, mode, flags, kind], sim tick at 60 Hz
	var bull_agent: int = fe["agent_id"]
	var t_world := 600  # sim tick -> wander tick 200
	var s200: Dictionary = froute.sample(fe["seed"], 200)
	var wmsg := {"t": "world", "tick": t_world, "monsters": [[bull_agent, s200["pos"].x, s200["pos"].y, s200["heading"], 0, 1, 0], [9999, 1, 2, 3, 0, 0, 2]]}
	var wt := fb.apply_world_message(wmsg, 60)
	check(wt == 200 and fb.source_of("cretan_bull", 210) == "server", "bridge: a world message becomes server states at the 20 Hz tick (unknown agents ignored)")
	check(fb.state_at("cretan_bull", 210)["pos"] == Vector2(froute.sample(fe["seed"], 210)["pos"]) / 100.0, "bridge: following that packet reproduces the shared path")

	# special attack effects from the bridge's `fx` fx_rows: [entity_id, shape, x_cm, y_cm, heading, owner, size_cm, age]
	var fxl := AttackFx.new().setup(map)
	get_root().add_child(fxl)
	var fx_cx := 5000
	var fx_rows := [[501, 0, fx_cx, fx_cx, 0, 2, 2400, 0], [502, 1, fx_cx, fx_cx, 16384, 4, 1000, 2], [503, 2, fx_cx, fx_cx, 0, 3, 350, 1], [504, 3, fx_cx, fx_cx, 32768, 2, 1000, 0]]
	check(fxl.apply_world_message({"fx": fx_rows}) == 4, "fx: projectile, cone, ring and streak each get a node")
	var fx_proj: Node3D = fxl.nodes[501]["node"]
	var fx_p0 := fx_proj.position
	fxl.advance(0.5)
	check((fx_proj.position - fx_p0).length() > 11.0 and (fx_proj.position - fx_p0).length() < 13.0, "fx: a projectile flies 24 m/s along its heading between packets (%s)" % str((fx_proj.position - fx_p0).length()))
	check(absf((fx_proj.position - fx_p0).normalized().dot(Vector3(1, 0, 0))) > 0.99, "fx: heading 0 flies along sim +x (Godot +x)")
	var fx_cone: MeshInstance3D = fxl.nodes[502]["node"]
	var fx_aabb := fx_cone.mesh.get_aabb()
	check(absf(fx_aabb.size.z - 10.0) < 0.1 and fx_aabb.size.x > 9.0 and fx_aabb.size.x < 11.0, "fx: the cone is 10 m long and about 10 m wide (30 deg each side)")
	fxl.apply_world_message({"fx": [fx_rows[1]]})  # age 2 again
	var fx_a0 := (fx_cone.material_override as StandardMaterial3D).albedo_color.a
	fxl.advance(0.1)
	check((fx_cone.material_override as StandardMaterial3D).albedo_color.a < fx_a0, "fx: a cone fades as it ages")
	check(fxl.apply_world_message({"fx": [fx_rows[1]]}) == 1 and not fxl.nodes.has(501), "fx: effects missing from the next message are dropped")
	check(fxl.apply_world_message({}) == 0, "fx: an empty message clears everything")
	fxl.queue_free()
	fnode.free()
	for mp in ["troy_proto", "arcadia_proto", "archipelago_proto", "crete_proto"]:
		var mm := MapData.load_file(repo.path_join("maps/%s/map.json" % mp))
		check(mm.ok(), "%s loads" % mp)
		var tb := MonstersBuilder.new()
		tb.animated = true
		tb.manual_step = true
		var tn := tb.build(mm, repo.path_join("assets"), 0)
		check(tb.missing.is_empty(), "%s: every monster has a model (%s)" % [mp, str(tb.missing)])
		var roam := 0
		var lairs := 0
		for id in tb.entries:
			var en: Dictionary = tb.entries[id]
			if en["route"] != null: roam += 1
			if en["lair"] != null: lairs += 1
		check(roam + lairs > 0, "%s: %d routed and %d lair roamers" % [mp, roam, lairs])
		for t in range(1, 201):
			tb.update(t)
			tb.advance(0.05)
		for id in tb.entries:
			var en2: Dictionary = tb.entries[id]
			if en2["lair"] == null:
				continue
			var l: LairWander = en2["lair"]
			var g := l.ground
			var worst := 0
			var away := 0
			var grounded := true
			for t in range(0, 60000, 3):
				var q: Vector2i = l.sample(t)["pos"]
				worst = maxi(worst, roundi(Vector2(q - l.center).length()))
				if q != l.center: away += 1
				if not (g.at(q) or g.at(q + Vector2i(100, 0)) or g.at(q + Vector2i(-100, 0)) or g.at(q + Vector2i(0, 100)) or g.at(q + Vector2i(0, -100))):
					grounded = false
			check(worst <= l.radius_cm + 1, "%s/%s: lair roam stays within %d cm of its lair" % [mp, id, l.radius_cm])
			check(grounded, "%s/%s: stays on its ground (within 1 m)" % [mp, id])
			if g.at(l.center):
				check(away > 1000, "%s/%s: a lair on valid ground roams" % [mp, id])
		tn.free()
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)


## 60x60 tiles of 1600 cm with a hole every few tiles; identical to synthetic_mask() in lair_tests.cpp.
func _synthetic_ground() -> LairGround:
	var g := LairGround.new()
	g.width = 60
	g.height = 60
	g.tile_cm = 1600
	g.ok.resize(3600)
	for ty in 60:
		for tx in 60:
			g.ok[ty * 60 + tx] = 1 if (tx * 7 + ty * 13) % 5 != 0 else 0
	return g


const LAIR_VEC := [
	["open_r30m", 1, 0, 51200, 51200, 25701, 0],
	["open_r30m", 1, 1, 51200, 51200, 25701, 0],
	["open_r30m", 1, 2, 51200, 51200, 25701, 0],
	["open_r30m", 1, 19, 51200, 51200, 25701, 0],
	["open_r30m", 1, 20, 51200, 51200, 25701, 0],
	["open_r30m", 1, 100, 51200, 51200, 25701, 0],
	["open_r30m", 1, 399, 49987, 50787, 36191, 1],
	["open_r30m", 1, 400, 49980, 50785, 36191, 1],
	["open_r30m", 1, 1000, 51200, 51200, 3423, 0],
	["open_r30m", 1, 4567, 51383, 48668, 49908, 1],
	["open_r30m", 1, 12345, 51275, 52072, 15488, 1],
	["open_r30m", 1, 99999, 51200, 51200, 27743, 0],
	["open_r30m", 1, 1000003, 51197, 51177, 15076, 1],
	["open_r30m", 1, 987654321, 50875, 51792, 21621, 0],
	["open_big_seed", -1, 0, 64065, 49331, 31264, 1],
	["open_big_seed", -1, 1, 64060, 49332, 31264, 1],
	["open_big_seed", -1, 2, 64055, 49333, 31264, 1],
	["open_big_seed", -1, 19, 63971, 49345, 31264, 1],
	["open_big_seed", -1, 20, 63966, 49346, 31264, 1],
	["open_big_seed", -1, 100, 63571, 49403, 31264, 1],
	["open_big_seed", -1, 399, 62091, 49618, 31264, 1],
	["open_big_seed", -1, 400, 62086, 49619, 31264, 1],
	["open_big_seed", -1, 1000, 59117, 50050, 31264, 1],
	["open_big_seed", -1, 4567, 48872, 48853, 41002, 0],
	["open_big_seed", -1, 12345, 51200, 51200, 8234, 0],
	["open_big_seed", -1, 99999, 46628, 49477, 3759, 1],
	["open_big_seed", -1, 1000003, 51200, 51200, 6250, 0],
	["open_big_seed", -1, 987654321, 57184, 61305, 43576, 1],
	["ground_r30m", 7, 0, 49004, 52012, 32675, 1],
	["ground_r30m", 7, 1, 48996, 52012, 32675, 1],
	["ground_r30m", 7, 2, 48989, 52012, 32675, 1],
	["ground_r30m", 7, 19, 48862, 52013, 32675, 1],
	["ground_r30m", 7, 20, 48854, 52013, 32675, 1],
	["ground_r30m", 7, 100, 48600, 52016, 32675, 0],
	["ground_r30m", 7, 399, 50400, 52000, 65443, 0],
	["ground_r30m", 7, 400, 50400, 52000, 65443, 0],
	["ground_r30m", 7, 1000, 49585, 52160, 30746, 0],
	["ground_r30m", 7, 4567, 50400, 52000, 63879, 0],
	["ground_r30m", 7, 12345, 48919, 51762, 1658, 1],
	["ground_r30m", 7, 99999, 50358, 53391, 16704, 1],
	["ground_r30m", 7, 1000003, 50745, 53382, 13830, 1],
	["ground_r30m", 7, 987654321, 49597, 52928, 56595, 1],
	["ground_r100m", 123456789, 0, 50590, 54108, 48218, 1],
	["ground_r100m", 123456789, 1, 50589, 54098, 48218, 1],
	["ground_r100m", 123456789, 2, 50588, 54088, 48218, 1],
	["ground_r100m", 123456789, 19, 50573, 53919, 48218, 1],
	["ground_r100m", 123456789, 20, 50572, 53909, 48218, 1],
	["ground_r100m", 123456789, 100, 50501, 53114, 48218, 1],
	["ground_r100m", 123456789, 399, 50400, 52000, 48218, 0],
	["ground_r100m", 123456789, 400, 50400, 52000, 48218, 0],
	["ground_r100m", 123456789, 1000, 50400, 52000, 48218, 0],
	["ground_r100m", 123456789, 4567, 52910, 56194, 43528, 1],
	["ground_r100m", 123456789, 12345, 49725, 52279, 61450, 1],
	["ground_r100m", 123456789, 99999, 50400, 52000, 47887, 0],
	["ground_r100m", 123456789, 1000003, 51163, 53662, 11892, 1],
	["ground_r100m", 123456789, 987654321, 49127, 52602, 28159, 1],
	["ground_fast", 42, 0, 52804, 50410, 41606, 1],
	["ground_fast", 42, 1, 52774, 50376, 41606, 1],
	["ground_fast", 42, 2, 52744, 50342, 41606, 1],
	["ground_fast", 42, 19, 52238, 49770, 41606, 1],
	["ground_fast", 42, 20, 52209, 49736, 41606, 1],
	["ground_fast", 42, 100, 52000, 49500, 50054, 0],
	["ground_fast", 42, 399, 52000, 49500, 20591, 0],
	["ground_fast", 42, 400, 52000, 49500, 20591, 0],
	["ground_fast", 42, 1000, 50625, 49344, 1176, 1],
	["ground_fast", 42, 4567, 50620, 48393, 39819, 1],
	["ground_fast", 42, 12345, 52000, 49500, 39416, 0],
	["ground_fast", 42, 99999, 51195, 47508, 45145, 1],
	["ground_fast", 42, 1000003, 51696, 49656, 60606, 1],
	["ground_fast", 42, 987654321, 52000, 49500, 49645, 0],
]
