extends VBoxContainer
## What to sow, chosen in two steps: a group of crops (leafy greens, roots and tubers, fruit and vegetables, grains and seeds, beans, peas
## and lentils), then a crop from that group. Twenty-nine crops in one list are too many to scan; a group is five to seven. The game's right
## panel holds one; it reads `key()` or listens for `crop_selected`, and the training picks its crop with `select_key()`.
##
## The crops and the groups come from the C++ rules (FarmBay.get_species_list() and FarmBay.get_group_list()), so a crop added to the table
## appears here with nothing else to change.

signal crop_selected(key: String)

# Turns both lists off (nothing selected, so nothing to sow into) and on again.
var disabled := false:
	set(value):
		disabled = value
		if _group_button != null:
			_group_button.disabled = value
			_crop_button.disabled = value

var _species: Array = []
var _groups: Array = []
var _group_button: OptionButton
var _crop_button: OptionButton
var _crop_keys: Array = []         # the species key of each entry in the crop list now showing

func setup(species: Array, groups: Array, initial_key: String) -> void:
	_species = species
	_groups = groups
	add_theme_constant_override("separation", 4)
	_group_button = OptionButton.new()
	_group_button.tooltip_text = "The kind of crop"
	for g in _groups:
		_group_button.add_item(g["name"])
	_group_button.item_selected.connect(_on_group_selected)
	add_child(_group_button)
	_crop_button = OptionButton.new()
	_crop_button.tooltip_text = "The crop to sow, with the days it takes to ripen"
	_crop_button.item_selected.connect(_on_crop_selected)
	add_child(_crop_button)
	select_key(initial_key)

# The species key of the crop now chosen.
func key() -> String:
	var i := _crop_button.selected
	return _crop_keys[i] if i >= 0 and i < _crop_keys.size() else ""

# Shows the crop `crop_key` (its group, then the crop in it). Does not emit `crop_selected`: the caller already knows.
func select_key(crop_key: String) -> void:
	var group_key := ""
	for sp in _species:
		if sp["key"] == crop_key:
			group_key = sp["group"]
	var group_index := 0
	for i in _groups.size():
		if _groups[i]["key"] == group_key:
			group_index = i
	_group_button.select(group_index)
	_fill(group_index, crop_key)

# The crops of one group as the second list; `crop_key` is the one to show (the first if it is not in the group).
func _fill(group_index: int, crop_key: String) -> void:
	_crop_button.clear()
	_crop_keys.clear()
	var group_key: String = _groups[group_index]["key"]
	var chosen := 0
	for sp in _species:
		if sp["group"] == group_key:
			if sp["key"] == crop_key:
				chosen = _crop_keys.size()
			_crop_button.add_item("%s (%d days)" % [sp["name"], int(sp["days_to_mature"])])
			_crop_keys.append(sp["key"])
	_crop_button.select(chosen)

func _on_group_selected(index: int) -> void:
	_fill(index, "")
	crop_selected.emit(key())

func _on_crop_selected(_index: int) -> void:
	crop_selected.emit(key())
