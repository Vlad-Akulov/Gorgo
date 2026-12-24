extends RefCounted
## Lets go of everything the scripts keep between scenes, when the game quits. The cached models are nodes that are never
## in the tree, so nothing else frees them, and Godot lists their meshes and materials as leaked.

const Soldiers := preload("res://scripts/soldier_rig.gd")
const Skinned := preload("res://scripts/skinned_monster.gd")
const Monsters := preload("res://scripts/monster_rig.gd")
const Hydra := preload("res://scripts/hydra_rig.gd")
const MazeRooms := preload("res://scripts/fps/maze_rooms.gd")
const Words := preload("res://scripts/icon_text.gd")
const Portraits := preload("res://scripts/ui/portraits.gd")


static func all() -> void:
	for cache in [Models._templates, FpsModels._templates, Soldiers._templates, Skinned._templates]:
		for node in cache.values():
			if is_instance_valid(node):
				(node as Node).free()
		cache.clear()
	for cache in [Models._meshes, LegRig._cuts, LegRig._beast_cuts, Monsters._mats, Hydra._mats, DetailTex._cache, Landmarks._tex_cache, MazeRooms._textures]:
		cache.clear()
	Skinned._soft = null
	WhisperCue._wav = null
	Portraits.release()
	Words.uninstall()
	for font: Font in [ThemeDB.fallback_font, ThemeDB.get_default_theme().default_font]:
		if font != null and font.fallbacks.has(Words.FONT):
			var rest := font.fallbacks
			rest.erase(Words.FONT)
			font.fallbacks = rest
