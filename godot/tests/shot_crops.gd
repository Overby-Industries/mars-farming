extends SceneTree
# A contact sheet of the crops' procedural art: one row per crop, one column per stage of its life, drawn by the real renderer
# off-screen. Used to look at the plants and to make the documentation's pictures.
#
#   Godot --path godot --resolution 1600x900 --position -3000,-3000 -s res://tests/shot_crops.gd -- <name> [which] [pitch] [seed] [rows] [full]
#
#   which: "all" (the default), a group key ("grains", "legumes", "greens", "roots", "fruit"), or species keys separated by commas.
#   pitch: the camera's angle down, in degrees (default -32).   seed: the plants' random seed (default 100).
#   rows:  crops per picture (default 3); more crops than that make several pictures, <name>_1.png, <name>_2.png ...
#   full:  "full" shows all seven stages (sprout to dead); the default shows the five between (growing, flowering, fruiting, ready,
#          overripe), larger.
#
# Saves godot/shots/<name>.png (that folder is git-ignored).
const SPACING_X := 0.36      # between the stages of one crop
const SPACING_Z := 0.46      # between crops: tall plants must not hide the row behind

var _builder := FarmShapeBuilder.new()
var _kept: Array = []        # what one picture added to the tree, freed before the next

func _initialize() -> void:
	_run()

func _run() -> void:
	await process_frame
	var args := OS.get_cmdline_user_args()
	var shot_name: String = args[0] if args.size() > 0 else "crops"
	var which: String = args[1] if args.size() > 1 else "all"
	var pitch := float(args[2]) if args.size() > 2 else -32.0
	var base_seed := int(args[3]) if args.size() > 3 else 100
	var per_sheet := int(args[4]) if args.size() > 4 else 3
	var full := args.size() > 5 and args[5] == "full"
	var wanted := which.split(",")
	var picked: Array = []
	for sp in FarmBay.new().get_species_list():
		if which == "all" or sp["group"] == which or wanted.has(sp["key"]):
			picked.append(sp)
	if picked.is_empty():
		print("no crop matches ", which)
		quit(1)
		return
	var sheets := int(ceil(picked.size() / float(per_sheet)))
	for s in sheets:
		var chunk := picked.slice(s * per_sheet, (s + 1) * per_sheet)
		await _sheet(shot_name if sheets == 1 else "%s_%d" % [shot_name, s + 1], chunk, pitch, base_seed, full)
	quit(0)

# The seven pictures of a crop's life: the stage, the progress, the health and a caption. A crop that never flowers (the roots, the
# bulbs) grows through the middle two.
func _stages(sp: Dictionary) -> Array:
	var f: float = sp["flower_start"]
	var u: float = sp["fruit_start"]
	var out := [[FarmBay.STAGE_SPROUT, 0.15, 1.0, "sprout"], [FarmBay.STAGE_VEGETATIVE, (0.25 + minf(f, 0.9)) * 0.5, 1.0, "growing"]]
	if f < 1.0:
		out.append([FarmBay.STAGE_FLOWERING, (f + u) * 0.5, 1.0, "flowering"])
		out.append([FarmBay.STAGE_FRUITING, (u + 1.0) * 0.5, 1.0, "fruiting"])
	else:
		out.append([FarmBay.STAGE_VEGETATIVE, 0.7, 1.0, "growing"])
		out.append([FarmBay.STAGE_VEGETATIVE, 0.92, 1.0, "nearly ready"])
	out.append([FarmBay.STAGE_READY, 1.0, 1.0, "ready"])
	out.append([FarmBay.STAGE_OVERRIPE, 1.0, 0.8, "overripe"])
	out.append([FarmBay.STAGE_DEAD, 0.6, 0.0, "dead"])
	return out

func _sheet(shot_name: String, chunk: Array, pitch: float, base_seed: int, full: bool) -> void:
	for n in _kept:
		n.queue_free()
	_kept.clear()
	await process_frame
	_environment()
	var first := 0 if full else 1
	var cols := 7 if full else 5
	var width := (cols - 1) * SPACING_X
	var depth := (chunk.size() - 1) * SPACING_Z
	var centre := Vector3(width * 0.5, 0.10, depth * 0.5)
	var table: Node3D = _builder.build_node({"shape": "box", "name": "Table", "size": Vector3(width + 3.0, 0.04, depth + 2.4),
			"albedo_color": Color("3a3d42"), "roughness": 0.45, "metallic": 0.7})
	table.position = Vector3(centre.x, -0.02, centre.z)
	_add(table)
	for r in chunk.size():
		var stages := _stages(chunk[r])
		for c in cols:
			var st: Array = stages[first + c]
			var node: Node3D = _builder.build_node({"shape": "plant", "species": chunk[r]["key"], "stage": st[0],
					"progress": st[1], "health": st[2], "seed": base_seed + r * 10 + c})
			node.position = Vector3(c * SPACING_X, 0.0, r * SPACING_Z)
			_add(node)
	var cam := Camera3D.new()
	cam.fov = 40.0
	_add(cam)
	var pitch_r := deg_to_rad(pitch)
	var dist := maxf((width * 0.5 + 0.30) / 0.647 * 1.22, ((depth * 0.5 + 0.30) * absf(sin(pitch_r)) + 0.36) / 0.364)
	cam.position = centre + Vector3(0.0, -sin(pitch_r) * dist, cos(pitch_r) * dist)
	cam.look_at(centre)
	cam.make_current()
	# the captions: the crop's name down the left, the stage across the top
	var layer := CanvasLayer.new()
	_add(layer)
	await process_frame
	for r in chunk.size():
		var at := cam.unproject_position(Vector3(0.0, 0.1, r * SPACING_Z))
		_caption(layer, "%s\n%d days" % [chunk[r]["name"], int(chunk[r]["days_to_mature"])], Vector2(18, at.y - 20), 200, HORIZONTAL_ALIGNMENT_LEFT)
	var heads := _stages(chunk[0])
	for c in cols:
		var top := cam.unproject_position(Vector3(c * SPACING_X, 0.0, -0.22))
		_caption(layer, heads[first + c][3], top + Vector2(-60, -26), 120, HORIZONTAL_ALIGNMENT_CENTER)
	for i in 6:
		await process_frame
	await RenderingServer.frame_post_draw
	var img: Image = root.get_viewport().get_texture().get_image()
	var path := ProjectSettings.globalize_path("res://shots/%s.png" % shot_name)
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	print("saved ", path, " err=", img.save_png(path))

func _add(n: Node) -> void:
	root.add_child(n)
	_kept.append(n)

func _caption(layer: CanvasLayer, text: String, at: Vector2, width: float, align: HorizontalAlignment) -> void:
	var l := Label.new()
	l.text = text
	l.position = at
	l.custom_minimum_size = Vector2(width, 0)
	l.horizontal_alignment = align
	l.add_theme_font_size_override("font_size", 15)
	l.add_theme_color_override("font_color", Color(0.92, 0.90, 0.84))
	l.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.9))
	layer.add_child(l)

# The same room light as the showcase: a sky nobody sees for the metal to reflect, and one sun.
func _environment() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color("0a0a0b")
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.80, 0.77, 0.72)
	sky_mat.sky_horizon_color = Color(0.62, 0.60, 0.57)
	sky_mat.ground_horizon_color = Color(0.30, 0.30, 0.31)
	sky_mat.ground_bottom_color = Color(0.08, 0.08, 0.09)
	var sky := Sky.new()
	sky.sky_material = sky_mat
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.ambient_light_energy = 0.8
	var we := WorldEnvironment.new()
	we.environment = env
	_add(we)
	var sun := DirectionalLight3D.new()
	sun.light_color = Color("fff1d6")
	sun.light_energy = 1.1
	sun.rotation_degrees = Vector3(-52, -28, 0)
	sun.shadow_enabled = true
	_add(sun)
