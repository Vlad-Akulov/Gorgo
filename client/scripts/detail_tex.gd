class_name DetailTex
extends RefCounted
## Procedural surface detail for the flat-coloured glb placeholders, so nothing renders as a bare
## plastic colour. `apply(node, entity)` gives every StandardMaterial3D a tiling greyscale albedo
## texture (it multiplies the colour already there) with triplanar mapping, so the glbs need no UVs.
## The look is picked from the entity name: stone, fur, cloth, wood or a plain grain.

static var _cache: Dictionary = {}

const STONE := ["shrine", "altar", "temple", "tower", "wall", "stone", "port", "statue", "pillar", "column", "gate", "dock", "ruin", "labyrinth", "mine", "barracks", "forge", "keep", "fort", "hall", "house"]
const FUR := ["boar", "lion", "wolf", "lycaon", "beast", "harpy", "satyr", "bull", "minotaur", "hound", "monster", "cetus", "hydra", "chimera", "sphinx"]
const WOOD := ["ship", "argo", "boat", "cart", "crate", "stall", "tree", "market", "shop", "hut", "palisade"]


static func style_of(entity: String) -> String:
	var e := entity.to_lower()
	for k in FUR:
		if e.contains(k):
			return "fur"
	if e.contains("harbour"):
		return "mottle"  # its blocks are modelled: painted mortar would run over its columns and jars too
	for k in STONE:
		if e.contains(k):
			return "stone"
	for k in WOOD:
		if e.contains(k):
			return "wood"
	return "cloth"


static func apply(node: Node, entity: String) -> void:
	var tex := texture(style_of(entity))
	var done: Dictionary = {}
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mesh := (m as MeshInstance3D).mesh
		if mesh == null or done.has(mesh):
			continue
		done[mesh] = true
		for i in mesh.get_surface_count():
			var mat := mesh.surface_get_material(i)
			if mat is StandardMaterial3D and (mat as StandardMaterial3D).albedo_texture == null:
				var sm := mat as StandardMaterial3D
				sm.albedo_texture = tex
				sm.uv1_triplanar = true
				sm.uv1_scale = Vector3.ONE * (0.7 if tex == _cache.get("stone") or tex == _cache.get("mottle") else 1.4)
				sm.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS


static func texture(style: String) -> ImageTexture:
	if _cache.has(style):
		return _cache[style]
	const N := 128
	var base := FastNoiseLite.new()
	base.seed = 7
	base.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	var fine := FastNoiseLite.new()
	fine.seed = 21
	fine.noise_type = FastNoiseLite.TYPE_CELLULAR
	var img := Image.create(N, N, false, Image.FORMAT_RGB8)
	base.frequency = 0.03
	fine.frequency = 0.07
	var ia := base.get_seamless_image(N, N)
	var ib := fine.get_seamless_image(N, N)
	for y in N:
		for x in N:
			var a: float = ia.get_pixel(x, y).r
			var b: float = ib.get_pixel(x, y).r
			var v := 0.8
			match style:
				"mottle":  # stone's mottling without the mortar lines
					v = 0.82 + a * 0.3 - b * 0.1
				"stone":  # blocky mortar lines plus mottling
					var row := int(y / 32)
					var bx := (x + (16 if row % 2 else 0)) % 32
					var mortar := 1.0 if (y % 32 < 2 or bx < 2) else 0.0
					v = 0.82 + a * 0.3 - mortar * 0.32 - b * 0.1
				"fur":  # streaky, darker patches
					v = 0.7 + a * 0.35 + (sin(float(x) * 0.9 + a * 6.0) * 0.5 + 0.5) * 0.18
				"wood":  # long grain
					v = 0.75 + (sin(float(y) * 0.35 + a * 5.0) * 0.5 + 0.5) * 0.3
				_:  # cloth weave
					var weave := (0.5 if (x / 3 + y / 3) % 2 == 0 else 0.0)
					v = 0.8 + a * 0.2 + weave * 0.16
			v = clampf(v, 0.2, 1.0)
			img.set_pixel(x, y, Color(v, v, v))
	img.generate_mipmaps()
	var t := ImageTexture.create_from_image(img)
	_cache[style] = t
	return t
