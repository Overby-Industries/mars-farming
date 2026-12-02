extends SceneTree
# The choice of crop in the dome's right panel (scripts/crop_picker.gd), and every crop of the table sown, grown and drawn in the real
# scene: a group list and a crop list filled from the C++ rules, the selection reaching the scene's crop_key, and each of the crops growing
# into its own plant.
#
#   Godot --headless --path godot -s res://tests/crop_picker_test.gd

var checks := 0
var failures := 0

func check(cond: bool, what: String) -> void:
	checks += 1
	if not cond:
		failures += 1
		print("FAIL  ", what)

func _initialize() -> void:
	_run()

func _run() -> void:
	await process_frame
	root.size = Vector2i(1600, 900)
	var scene: Node3D = (load("res://scenes/dome.tscn") as PackedScene).instantiate()
	root.add_child(scene)
	await process_frame
	scene.set_speed(0.0)
	var bay: FarmBay = scene.bay
	var species: Array = bay.get_species_list()
	var groups: Array = FarmBay.get_group_list()

	# ---- the picker: a group list and a crop list ----
	var picker: Control = scene._crop_picker
	check(picker != null and picker.has_method("select_key") and picker.has_method("key"), "the right panel has a crop picker")
	var group_button := picker.get_child(0) as OptionButton
	var crop_button := picker.get_child(1) as OptionButton
	check(group_button != null and crop_button != null, "it is a group list over a crop list")
	check(group_button.item_count == groups.size() and groups.size() == 5, "one entry per group: %d" % group_button.item_count)
	check(picker.key() == "potato" and scene.crop_key == "potato", "the dome starts on its staple, potato")
	check(group_button.get_item_text(group_button.selected) == "Roots and tubers", "in the roots and tubers: %s" % group_button.get_item_text(group_button.selected))

	# every crop can be chosen, shows its group and its name with the days it takes, and comes back as the key
	var in_group := {}
	for sp in species:
		picker.select_key(sp["key"])
		check(picker.key() == sp["key"], "%s can be chosen (%s)" % [sp["key"], picker.key()])
		var shown := crop_button.get_item_text(crop_button.selected)
		check(shown == "%s (%d days)" % [sp["name"], int(sp["days_to_mature"])], "%s is listed as '%s'" % [sp["key"], shown])
		var group_name := ""
		for g in groups:
			if g["key"] == sp["group"]:
				group_name = g["name"]
		check(group_button.get_item_text(group_button.selected) == group_name, "%s sits in %s" % [sp["key"], group_name])
		in_group[sp["group"]] = int(in_group.get(sp["group"], 0)) + 1
		check(crop_button.item_count == int(species.filter(func(o): return o["group"] == sp["group"]).size()), "the %s list has all of its crops" % sp["group"])
	check(in_group.size() == 5, "all five groups hold crops")

	# choosing in the lists changes what the scene sows: a group first, then a crop in it
	group_button.select(3)
	group_button.item_selected.emit(3)
	check(group_button.get_item_text(3) == "Grains and seeds" and scene.crop_key == picker.key(),
			"choosing a group picks its first crop: %s" % scene.crop_key)
	var grains: Array = species.filter(func(o): return o["group"] == "grains")
	check(scene.crop_key == grains[0]["key"], "which is the first of the grains: %s" % scene.crop_key)
	crop_button.select(2)
	crop_button.item_selected.emit(2)
	check(scene.crop_key == grains[2]["key"], "choosing a crop in the list sets the crop to sow: %s" % scene.crop_key)
	scene.select_slot(0, 0)
	check(scene.action_plant() and bay.get_plant(0, 0)["species"] == grains[2]["key"], "sowing sows it: %s" % bay.get_plant(0, 0)["species"])

	# nothing selected, nothing to sow into: the lists are off; with a slot chosen they are on
	scene.selected = Vector2i(-1, -1)
	scene._refresh_hud()
	check(group_button.disabled and crop_button.disabled and picker.disabled, "the lists are off while no slot is chosen")
	scene.select_slot(0, 1)
	scene._refresh_hud()
	check(not group_button.disabled and not crop_button.disabled, "and on once a slot is chosen")
	picker.select_key("lettuce")
	scene.crop_key = "lettuce"

	# ---- every crop of the table sown, grown for a while and drawn ----
	# 29 crops, 32 slots: one each, at the beds' automatic irrigation and nutrients, then 20 days with the clock stopped
	bay.remove(0, 0)
	bay.set_setting("auto_irrigate", true)
	bay.set_setting("nutrient_stock", 60.0)
	var where := {}
	for i in species.size():
		var bed := i / 8
		var slot := i % 8
		check(bay.plant(bed, slot, species[i]["key"]), "%s is sown in bed %d, slot %d" % [species[i]["key"], bed + 1, slot + 1])
		where[species[i]["key"]] = Vector2i(bed, slot)
	for b in 4:
		bay.feed(b, 3.0)
	bay.advance_hours(24.0 * 20.0)
	scene._refresh_all()
	var drawn := 0
	for sp in species:
		var at: Vector2i = where[sp["key"]]
		var p: Dictionary = bay.get_plant(at.x, at.y)
		check(not p["empty"] and p["species"] == sp["key"] and p["health"] > 0.5, "%s is growing after 20 days (health %.2f)" % [sp["key"], p["health"]])
		check(scene._plants.has(at), "%s has a plant standing in its slot" % sp["key"])
		if scene._plants.has(at):
			var node: Node3D = scene._plants[at]
			check(int(node.get_meta("triangles", 0)) > 0, "and it has a body (%d triangles)" % int(node.get_meta("triangles", 0)))
			drawn += 1
	check(drawn == species.size(), "all %d crops are drawn" % drawn)

	scene.queue_free()
	await process_frame
	await process_frame
	print("\n%d checks, %d failures" % [checks, failures])
	quit(0 if failures == 0 else 1)
