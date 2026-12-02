extends SceneTree
# The colony on screen, in the game the project starts with: the difficulty picker, the bar along the top, what the crew says as the food
# runs low and out, the four endings, the score (and the diet it rewards) and the leaderboard, and the choice of a male or a female crew
# voice. The core's rules and score are tested in tests/test_colony.cpp; this checks what the player sees and does. The same file is used
# by both farming games.
#
#   Godot --headless --path godot -s res://tests/colony_ui_test.gd
#
# It points the leaderboard and the saved preferences at scratch files, so the player's own are never touched.

const Leaderboard = preload("res://scripts/leaderboard.gd")
const Prefs = preload("res://scripts/prefs.gd")
const CrewVoice = preload("res://scripts/crew_voice.gd")
const Driver = preload("res://scripts/training_driver.gd")

var checks := 0
var failures := 0

func check(cond: bool, what: String) -> void:
	checks += 1
	if not cond:
		failures += 1
		print("FAIL  ", what)

# `ask` opens the difficulty picker with the scene, as the real game does (headless runs do not ask by themselves).
func make_scene(ask := false) -> Node3D:
	var packed := load(ProjectSettings.get_setting("application/run/main_scene")) as PackedScene
	var scene: Node3D = packed.instantiate()
	scene.astronaut_recipe = {"skins": false}
	scene.ask_difficulty = ask
	root.add_child(scene)
	scene.set_speed(0.0)
	if scene.get("_next_storm_sol") != null:
		scene._next_storm_sol = 1000000
	await process_frame
	await process_frame
	return scene

func discard(scene: Node) -> void:
	scene.queue_free()
	await process_frame
	await process_frame

# every word on the labels and buttons under a node
func texts_of(node: Node) -> String:
	var out := ""
	if node is Label:
		out += (node as Label).text + "\n"
	elif node is Button:
		out += (node as Button).text + "\n"
	for c in node.get_children():
		out += texts_of(c)
	return out

# One day on a farm that is looked after: feed a bed that runs short, harvest what is ripe and (with `resow`) sow it again; bed b takes
# crops[b].
func farm_day(scene: Node3D, crops: Array, resow := true) -> void:
	var bay: FarmBay = scene.bay
	for b in bay.get_bed_count():
		if float(bay.get_bed_info(b)["nutrient"]) < 0.5:
			bay.feed(b, 1.0)
		for s in int(bay.get_bed_info(b)["slots"]):
			var p: Dictionary = bay.get_plant(b, s)
			if not p["empty"] and p["ready"]:
				bay.harvest(b, s)
			if resow and (bay.get_plant(b, s)["empty"] or bay.get_plant(b, s)["stage"] == FarmBay.STAGE_DEAD):
				bay.remove(b, s)
				bay.plant(b, s, crops[b % crops.size()])
	Driver.advance(scene, 24.0, false)

# Let days pass until the colony is decided (or `limit` days), a day at a time. Returns the days it took.
func run_to_the_end(scene: Node3D, limit := 500) -> int:
	var days := 0
	while scene.colony_ui.phase != "ending" and days < limit:
		Driver.advance(scene, 24.0, false)
		days += 1
	scene._refresh_all()
	return days

func _initialize() -> void:
	_run()

func _run() -> void:
	await process_frame
	root.size = Vector2i(1600, 900)
	Leaderboard.path = "user://test_leaderboard.json"
	Prefs.path = "user://test_prefs.cfg"
	Leaderboard.clear()
	Prefs.erase()
	if Engine.has_meta("colony_start"):
		Engine.remove_meta("colony_start")

	# ---- the scores table, on its own ----
	check(Leaderboard.clean_name("  Ada \t Lovelace  ") == "Ada Lovelace", "a name loses its stray white space and tabs")
	check(Leaderboard.clean_name("") == Leaderboard.DEFAULT_NAME and Leaderboard.clean_name("   ") == Leaderboard.DEFAULT_NAME, "an empty name is the default")
	check(Leaderboard.clean_name("A".repeat(40)).length() == Leaderboard.NAME_MAX, "a long name is cut to %d characters" % Leaderboard.NAME_MAX)
	check(Leaderboard.entries(0).is_empty() and Leaderboard.qualifies(0, 1) and not Leaderboard.qualifies(0, 0), "an empty table takes any score above zero")
	check(Leaderboard.submit({"name": "A", "score": 500, "difficulty": 0, "outcome": "success", "day": 120.0, "date": "2026-01-01T10:00:00"}) == 1, "the first run is number 1")
	check(Leaderboard.submit({"name": "B", "score": 900, "difficulty": 0, "outcome": "success", "day": 120.0, "date": "2026-01-02T10:00:00"}) == 1, "a better one takes number 1")
	check(Leaderboard.submit({"name": "C", "score": 700, "difficulty": 0, "outcome": "evacuated", "day": 90.0, "date": "2026-01-03T10:00:00"}) == 2, "and one between them is number 2")
	check(Leaderboard.entries(0).map(func(e): return e["name"]) == ["B", "C", "A"], "the table runs best first")
	check(Leaderboard.submit({"name": "D", "score": 700, "difficulty": 0, "outcome": "evacuated", "day": 90.0, "date": "2026-01-04T10:00:00"}) == 3, "a tie goes to the run that was set first")
	check(Leaderboard.entries(1).is_empty() and Leaderboard.entries(2).is_empty(), "each difficulty has its own table")
	check(Leaderboard.submit({"name": "E", "score": 100, "difficulty": 2, "outcome": "extinct", "day": 100.0}) == 1 and Leaderboard.entries(0).size() == 4, "a run on another difficulty leaves the first table alone")
	for i in 10:
		Leaderboard.submit({"name": "N%d" % i, "score": 1000 + i, "difficulty": 1})
	check(Leaderboard.entries(1).size() == Leaderboard.KEEP, "a table keeps %d runs" % Leaderboard.KEEP)
	check(not Leaderboard.qualifies(1, 900) and Leaderboard.submit({"name": "Low", "score": 900, "difficulty": 1}) == 0, "a score below the tenth does not make it")
	check(Leaderboard.qualifies(1, 1005) and Leaderboard.submit({"name": "High", "score": 5000, "difficulty": 1}) == 1 and Leaderboard.entries(1).size() == Leaderboard.KEEP, "a better one pushes the tenth off")
	check(Leaderboard.entries(1)[Leaderboard.KEEP - 1]["score"] == 1001, "the lowest left is the right one")
	var f := FileAccess.open(Leaderboard.path, FileAccess.WRITE)
	f.store_string("{ this is not json")
	f.close()
	check(Leaderboard.entries(0).is_empty() and Leaderboard.submit({"name": "After", "score": 5, "difficulty": 0}) == 1, "a damaged file is an empty table, and scores can be saved again")
	Leaderboard.clear()
	check(not FileAccess.file_exists(Leaderboard.path), "the table can be cleared")

	# ---- what is remembered ----
	check(Prefs.read("voice", "gender", "male") == "male", "with nothing saved, the default comes back")
	Prefs.write("voice", "gender", "female")
	Prefs.write("player", "name", "Ada")
	check(Prefs.read("voice", "gender", "male") == "female" and Prefs.read("player", "name", "") == "Ada", "a saved choice comes back, next to others")
	Prefs.erase()

	# ---- the names of voices ----
	var names := {
		"Microsoft David - English (United States)": "male", "Microsoft Zira - English (United States)": "female",
		"Microsoft Mark - English (United States)": "male", "Microsoft Hazel - English (Great Britain)": "female",
		"Alex": "male", "Samantha": "female", "Daniel (English (United Kingdom))": "male", "Karen": "female",
		"english-us+f3": "female", "en+m2": "male", "Female Voice 1": "female", "Male Voice 1": "male",
		"Some Unknown Voice": "", "": "",
	}
	var wrong := 0
	for n in names:
		if CrewVoice.classify_voice(n) != names[n]:
			wrong += 1
			print("   voice name '%s' is %s, expected %s" % [n, CrewVoice.classify_voice(n), names[n]])
	check(wrong == 0, "the gender of a voice is read from its name (%d wrong)" % wrong)

	# ---- the species carry food energy, and the rules reach Godot ----
	var scene := await make_scene()
	var kcal := {}
	for sp in scene.bay.get_species_list():
		kcal[sp["key"]] = sp["kcal_per_kg"]
	check(kcal.get("lettuce") == 150.0 and kcal.get("potato") == 770.0, "every crop has food energy (%s)" % str(kcal))
	check(FarmBay.get_difficulty_rules(0)["name"] == "Easy" and FarmBay.get_difficulty_rules(2)["evacuation_share"] == 0.0 and FarmBay.get_difficulty_rules(1)["crew"] == 8, "the three rules can be read")
	var protein := {}
	for sp in scene.bay.get_species_list():
		protein[sp["key"]] = sp["protein_g_per_kg"]
	check(protein.get("lettuce") == 13.6 and protein.get("potato") == 20.5 and protein.get("soybean") == 364.9 and protein.size() == scene.bay.get_species_list().size(), "every crop has protein too (soybean %s g a kilo)" % str(protein.get("soybean")))
	var diet_rules: Dictionary = FarmBay.get_diet_rules()
	var asked := 0.0
	for g in FarmBay.get_group_list():
		asked += float(diet_rules["group_share"][g["key"]])
	check(is_equal_approx(diet_rules["balance_bonus"], 0.3) and is_equal_approx(diet_rules["protein_bonus"], 0.1) and diet_rules["protein_floor"] == 15.0 and diet_rules["protein_target"] == 30.0, "the diet's rules can be read")
	check(diet_rules["variety_max_crops"] == 8 and diet_rules["points_per_crop"] == 150.0 and diet_rules["protein_min_kcal_per_kg"] == 600.0, "with how many crops count for variety (%d), and which are too watery to count for protein" % int(diet_rules["variety_max_crops"]))
	check(diet_rules["group_share"].size() == 5 and is_equal_approx(asked, 0.5) and is_equal_approx(diet_rules["group_share"]["grains"], 0.2), "the five food groups are asked for half the energy between them (%.2f)" % asked)

	# ---- a sandbox until a colony is started ----
	var ui = scene.colony_ui
	check(ui != null and ui.is_inside_tree(), "the game has a colony UI")
	check(not scene.ask_difficulty and ui.phase == "sandbox" and not scene.bay.get_colony()["started"], "headless runs do not ask for a difficulty: a sandbox")
	check(ui._mode_label.text.begins_with("SANDBOX") and ui._btn_new.visible and not ui._food_box.visible and not ui._score_label.visible, "the bar says so, and offers a new colony")
	check(scene.bay.get_colony().get("outcome") == FarmBay.OUTCOME_RUNNING and scene.bay.get_colony().get("score", 0) == 0, "no colony, no score")
	await discard(scene)

	# ---- the picker, at the start ----
	scene = await make_scene(true)
	ui = scene.colony_ui
	check(ui.phase == "picker" and ui._picker.visible, "a game that asks opens the picker")
	check(scene.bay.time_scale == 0.0, "the clock waits for the choice")
	for button_name in ["PlayEasy", "PlayIntermediate", "PlayDifficult"]:
		check(ui._picker.find_child(button_name, true, false) != null, "the picker offers %s" % button_name)
	var picker_text := texts_of(ui._picker)
	check(picker_text.contains("Earth is safe") and picker_text.contains("Earth is damaged") and picker_text.contains("Earth cannot be lived on"), "each card says what failing means")
	check(picker_text.contains("Crew of 4") and picker_text.contains("Crew of 8") and picker_text.contains("Crew of 12"), "and how big the crew is")
	check(picker_text.contains("No speech voice was found"), "with no speech voice on the PC the picker says the crew will use captions")
	check(not ui._btn_voice.visible, "and there is no voice button on the bar")

	# ---- starting a colony ----
	ui.choose(1)
	var c: Dictionary = scene.bay.get_colony()
	check(c["started"] and c["running"] and c["difficulty"] == 1 and c["crew"] == 8 and not ui._picker.visible and ui.phase == "playing", "choosing Intermediate starts an Intermediate colony")
	check(scene.bay.time_scale == ui.START_SPEED, "and starts the clock")
	var tuning: Dictionary = scene.colony_tuning
	var demand: float = (tuning.get("demand", [1.0, 1.0, 1.0]) as Array)[1]
	check(is_equal_approx(c["need_kcal_day"], 50.0 * demand), "its need is the rule scaled for this game (%.1f kcal a day)" % c["need_kcal_day"])
	check(scene.voice.lines.size() > 0 and scene.voice.lines[scene.voice.lines.size() - 1]["key"] == "colony_start", "the crew says the colony has begun")
	check(str(scene.voice.lines[scene.voice.lines.size() - 1]["text"]).contains("We are 8"), "and how many of them there are: %s" % scene.voice.lines[scene.voice.lines.size() - 1]["text"])
	check(Prefs.read("colony", "difficulty", -1) == 1, "the difficulty is remembered for next time")
	scene.set_speed(0.0)
	await process_frame
	await process_frame
	ui._refresh_bar()
	check(ui._mode_label.text.begins_with("INTERMEDIATE") and ui._mode_label.text.contains("Pop 8/12") and ui._mode_label.text.contains("Day 1 / 200"), "the bar shows the mode, the people and the day: %s" % ui._mode_label.text)
	check(ui._food_box.visible and ui._score_label.visible and not ui._btn_new.visible, "and the food and the score")

	# ---- the bar fits: on the screen, clear of the other panels and of every slot button ----
	var bar: Rect2 = (ui._bar as Control).get_global_rect()
	var view := Rect2(Vector2.ZERO, Vector2(1600, 900))
	check(view.encloses(bar) and bar.size.y < 110.0, "the bar is on the screen and slim: %s" % str(bar))
	var overlapped := 0
	for pc in scene.find_children("*", "PanelContainer", true, false):
		var holder: Node = pc.get_parent()
		if holder is MarginContainer and holder.name != "CrewCaption" and holder != ui._bar and (pc as Control).is_visible_in_tree():
			if (pc as Control).get_global_rect().intersects(bar):
				overlapped += 1
	check(overlapped == 0, "it covers none of the HUD's panels (%d)" % overlapped)
	var under := 0
	for key in scene.slot_buttons.buttons:
		var btn: Button = scene.slot_buttons.buttons[key]
		if btn.visible and bar.intersects(btn.get_global_rect()):
			under += 1
	check(under == 0, "and none of the slot buttons (%d)" % under)

	# ---- time passes: the day, the food, the score ----
	Driver.advance(scene, 24.0 * 3.0, false)
	ui._refresh_bar()
	c = scene.bay.get_colony()
	check(ui._mode_label.text.contains("Day 4 / 200"), "three days on it is day 4: %s" % ui._mode_label.text)
	check(ui._food_value.text == "%d days" % int(ceilf(c["reserve_days"])), "the food in store is in days: %s" % ui._food_value.text)
	check(ui._score_label.text.begins_with("Score ") and c["score"] > 0, "the score is shown: %s" % ui._score_label.text)
	check(ui._score_label.mouse_filter == Control.MOUSE_FILTER_PASS and ui._score_label.tooltip_text.begins_with("Nothing harvested yet"), "hovering over it says what the diet is worth, before anything is harvested")
	check(c["groups_met"] == 0 and c["plate_credit"] == 0.0 and c["protein_credit"] == 0.0 and c["score_parts"]["balance"] == 0.0 and c["score_parts"]["protein"] == 0.0, "and it is worth nothing yet")
	check(ui.diet_tip(c) == "" and ui._diet_note(c).is_empty(), "so there is no tip and the crew has nothing to say about it")
	check(ui._food_fill.bg_color == Color("7bd35a"), "the food bar is green while there is plenty")

	# ---- the food runs low, then out: the crew says so ----
	ui.choose(0, false)                      # Easy: 100 days of food
	scene.set_speed(0.0)
	Driver.advance(scene, 24.0 * 85.0, false)
	ui._refresh_bar()
	c = scene.bay.get_colony()
	check(c["reserve_days"] > 14.0 and c["reserve_days"] < 16.0 and ui._food_fill.bg_color == Color("e8a33d"), "at about 15 days of food the bar turns amber (%.1f days)" % c["reserve_days"])
	check(ui.urgent_notes().is_empty() and ui.voice_notes().size() == 1 and ui.voice_notes()[0]["key"] == "colony_low", "and the crew has a low-food note")
	var low_note: Dictionary = scene.voice_notes().filter(func(n): return n["key"] == "colony_low")[0]
	check(str(low_note["text"]).contains("15 days") or str(low_note["text"]).contains("16 days"), "which says how many days are left: %s" % low_note["text"])
	Driver.advance(scene, 24.0 * 16.0, false)
	ui._refresh_bar()
	c = scene.bay.get_colony()
	check(c["running"] and c["starving"] and ui._food_value.text.begins_with("EMPTY") and ui._food_fill.bg_color == Color("c4472f"), "with the store empty the bar says EMPTY, in red: %s" % ui._food_value.text)
	var urgent: Array = ui.urgent_notes()
	check(urgent.size() == 1 and urgent[0]["key"] == "colony_hunger" and str(urgent[0]["text"]).contains("out of food"), "and the crew's note cannot wait: %s" % str(urgent))
	var adv: Dictionary = scene.voice.advice(true)
	check(adv.get("key", "") == "colony_hunger", "it comes before everything else the crew might say (%s)" % adv.get("key", ""))

	# ---- an Easy failure: evacuated home ----
	var days := run_to_the_end(scene)
	check(ui.phase == "ending" and ui._ending.visible and scene.bay.time_scale == 0.0, "when the colony fails the ending opens and the clock stops (after %d more days)" % days)
	check(ui.result["outcome"] == FarmBay.OUTCOME_EVACUATED and ui.result["survivors"] == 4 and ui.result["crew"] == 4, "Easy: everyone evacuated")
	var ending_text := texts_of(ui._ending)
	check(ending_text.contains("EVACUATED: THE COLONY HAS FAILED") and ending_text.contains("brought home") and ending_text.contains(scene.colony_place), "the ending says what happened, in this game's place (%s)" % scene.colony_place)
	check(scene.voice.lines[scene.voice.lines.size() - 1]["key"] == "colony_end" and str(scene.voice.lines[scene.voice.lines.size() - 1]["text"]).contains("evacuated"), "and the crew says it too")
	check(ui._ending_box.find_child("Total", true, false) != null and (ui._ending_box.find_child("Total", true, false) as Label).text.begins_with("SCORE"), "with the score")
	check(ending_text.contains("Hungry days") and ending_text.contains("Days lasted"), "and what it is made of")
	check(ending_text.contains("Balanced menu (0 of 5 food groups)") and ending_text.contains("Protein (0 g per 1,000 kcal)") and ui._ending_box.find_child("DietTip", true, false) == null, "the diet is listed even when it earned nothing, with no tip when nothing was grown")
	await discard(scene)

	# ---- an Intermediate failure: part of the crew lost ----
	scene = await make_scene()
	ui = scene.colony_ui
	ui.choose(1, false)
	scene.set_speed(0.0)
	run_to_the_end(scene)
	check(ui.result["outcome"] == FarmBay.OUTCOME_EVACUATED_WITH_LOSSES and ui.result["survivors"] == 4 and ui.result["crew"] == 8, "Intermediate: half the crew brought home")
	ending_text = texts_of(ui._ending)
	check(ending_text.contains("PARTIAL EVACUATION") and ending_text.contains("only 4 of the 8") and ending_text.contains("The other 4"), "the ending counts them")

	# play again and the other buttons, from here
	var reloads := [0]
	ui.restart = func(): reloads[0] += 1
	ui.play_again()
	check(reloads[0] == 1 and Engine.has_meta("colony_start") and int(Engine.get_meta("colony_start")) == 1, "Play again reloads, remembering the difficulty")
	ui.change_difficulty()
	check(reloads[0] == 2 and not Engine.has_meta("colony_start"), "Change difficulty reloads and forgets it")
	ui.keep_playing()
	check(not ui._ending.visible and ui.phase == "sandbox" and scene.bay.time_scale > 0.0 and scene.bay.get_colony()["outcome"] == FarmBay.OUTCOME_EVACUATED_WITH_LOSSES, "Keep playing carries on in the same bay, the colony still over")
	await discard(scene)

	# the reloaded game starts the same difficulty without asking
	Engine.set_meta("colony_start", 1)
	scene = await make_scene(true)
	ui = scene.colony_ui
	check(ui.phase == "playing" and scene.bay.get_colony()["running"] and scene.bay.get_colony()["difficulty"] == 1 and (ui._picker == null or not ui._picker.visible), "a game reloaded by Play again starts at once, with no picker")
	check(not Engine.has_meta("colony_start"), "and uses the request up")
	await discard(scene)

	# ---- a Difficult failure: extinction, and the leaderboard ----
	scene = await make_scene()
	ui = scene.colony_ui
	ui.choose(2, false)
	scene.set_speed(0.0)
	run_to_the_end(scene)
	check(ui.result["outcome"] == FarmBay.OUTCOME_EXTINCT and ui.result["survivors"] == 0, "Difficult: nobody survives")
	ending_text = texts_of(ui._ending)
	check(ending_text.contains("EXTINCTION") and ending_text.contains("nowhere to go") and ending_text.contains("None of the 12"), "the ending says so")
	check(ui.result["score"] > 0 and ui._name_edit != null and ui._ending_box.get_node_or_null("Entry") != null, "there is a score to save, and a place for a name")
	check(Leaderboard.entries(2).is_empty() and ui.rank == 0 and not ui.saved, "nothing is on the table yet")
	ui._name_edit.text = "  Ada \t Lovelace  "
	var rank: int = ui.submit_score(ui._name_edit.text)
	check(rank == 1 and ui.saved and ui.rank == 1, "saving puts the run at number 1")
	check(Leaderboard.entries(2).size() == 1 and Leaderboard.entries(2)[0]["name"] == "Ada Lovelace" and Leaderboard.entries(2)[0]["score"] == ui.result["score"], "under a clean name, with the score")
	check(Leaderboard.entries(2)[0]["outcome"] == "extinct" and Prefs.read("player", "name", "") == "Ada Lovelace", "and the name is remembered for next time")
	check(ui._board.visible and not ui._ending.visible and texts_of(ui._board).contains("Ada Lovelace") and texts_of(ui._board).contains("Extinct"), "the leaderboard opens at the new entry")
	check(ui.submit_score("Someone Else") == 1 and Leaderboard.entries(2).size() == 1, "a score is saved once")
	ui.show_board(0, 0, "ending")
	check(texts_of(ui._board).contains("No runs yet"), "another difficulty's table is empty: it says so")
	ui.close_board()
	check(not ui._board.visible and ui._ending.visible, "closing the board returns to the ending")
	await discard(scene)

	# ---- the crew keeps quiet behind the picker, and speaks up once the game is on ----
	scene = await make_scene(true)
	ui = scene.colony_ui
	scene.voice.tick(0.4)
	scene.voice.tick(6.0)
	check(ui.phase == "picker" and scene.voice_held() and scene.voice.lines.is_empty(), "behind the picker the crew does not chat")
	ui.choose(0, false)
	scene.set_speed(0.0)
	check(not scene.voice_held(), "and it is let go when the game starts")
	scene.voice.tick(1.6)
	check(scene.voice.lines.size() == 1 and scene.voice.lines[0]["key"] == "intro", "so it gives its welcome then")
	await discard(scene)

	# ---- all four endings read well ----
	scene = await make_scene()
	ui = scene.colony_ui
	var samples := [
		{"outcome": FarmBay.OUTCOME_SUCCESS, "title": "COLONY ESTABLISHED", "story": "fed for 120 days", "voice": "The colony is established"},
		{"outcome": FarmBay.OUTCOME_EVACUATED, "title": "EVACUATED", "story": "brought home", "voice": "evacuated"},
		{"outcome": FarmBay.OUTCOME_EVACUATED_WITH_LOSSES, "title": "PARTIAL EVACUATION", "story": "only 4 of the 8", "voice": "only 4 of us"},
		{"outcome": FarmBay.OUTCOME_EXTINCT, "title": "EXTINCTION", "story": "extinct", "voice": "nowhere to go"},
	]
	for s in samples:
		ui.result = {"outcome": s["outcome"], "crew": 8, "survivors": 4, "goal_days": 120.0, "day": 87.0, "difficulty": 1, "difficulty_name": "Intermediate",
				"score": 4321, "score_parts": {"days": 261.0, "food": 800.0, "variety": 300.0, "reserve": 0.0, "lost": 80.0, "hunger": 100.0, "bonus": 0.0, "multiplier": 1.5},
				"harvested_kcal": 1600.0, "crops_grown": 2, "reserve_days": 0.0, "plants_lost": 2, "hungry_days_total": 4.0, "outcome_name": "x"}
		check(ui._title_text().contains(s["title"]) and ui._story_text().contains(s["story"]) and ui._voice_line().contains(s["voice"]), "ending %d: %s | %s" % [s["outcome"], ui._title_text(), ui._story_text()])

	# ---- what the diet earned, on the ending: its rows, and a tip on what would have scored more ----
	ui.result = {"outcome": FarmBay.OUTCOME_SUCCESS, "crew": 8, "survivors": 8, "population": 8, "goal_days": 120.0, "day": 120.0, "difficulty": 1, "difficulty_name": "Intermediate",
			"score": 9000, "score_parts": {"days": 360.0, "food": 3000.0, "variety": 600.0, "balance": 788.0, "protein": 164.0, "reserve": 0.0, "lost": 0.0, "hunger": 0.0, "bonus": 0.0, "multiplier": 1.5},
			"harvested_kcal": 6000.0, "crops_grown": 4, "reserve_days": 0.0, "plants_lost": 0, "hungry_days_total": 0.0, "outcome_name": "success",
			"groups_met": 3, "diet_credits": {"greens": 0.4, "roots": 1.0, "fruit": 1.0, "grains": 1.0, "legumes": 0.0}, "plate_credit": 0.68,
			"protein_per_1000_kcal": 22.4, "protein_credit": 0.49}
	ui._show_ending()
	var shown := texts_of(ui._ending)
	check(shown.contains("Crops grown (4 of 8)") and shown.contains("+600"), "the ending counts the crops out of the eight that score")
	check(shown.contains("Balanced menu (3 of 5 food groups)") and shown.contains("+788") and shown.contains("Protein (22 g per 1,000 kcal)") and shown.contains("+164"), "and lists what the balance and the protein earned")
	var tip_label := ui._ending_box.find_child("DietTip", true, false) as Label
	check(tip_label != null and tip_label.text == "More greens and legumes would have scored more. So would more protein: beans, peas, lentils, grains and potatoes carry it.", "with a tip on what would have scored more: %s" % (tip_label.text if tip_label != null else "(none)"))
	ui.result["diet_credits"] = {"greens": 1.0, "roots": 1.0, "fruit": 0.6, "grains": 1.0, "legumes": 1.0}
	ui.result["protein_credit"] = 1.0
	check(ui.diet_tip(ui.result) == "More fruit would have scored more.", "one group short: %s" % ui.diet_tip(ui.result))
	ui.result["diet_credits"] = {"greens": 1.0, "roots": 0.9, "fruit": 0.0, "grains": 0.1, "legumes": 1.0}
	check(ui.diet_tip(ui.result) == "More roots, fruit and grains would have scored more.", "three short are listed in the order of the pickers: %s" % ui.diet_tip(ui.result))
	ui.result["diet_credits"] = {"greens": 1.0, "roots": 1.0, "fruit": 1.0, "grains": 1.0, "legumes": 1.0}
	check(ui.diet_tip(ui.result) == "The menu was complete: every food group in proportion, and enough protein.", "a complete menu is said to be complete")
	ui.result["protein_credit"] = 0.2
	check(ui.diet_tip(ui.result) == "More protein would have scored more: beans, peas, lentils, grains and potatoes carry it.", "short only of protein: %s" % ui.diet_tip(ui.result))
	ui.result["harvested_kcal"] = 0.0
	check(ui.diet_tip(ui.result) == "", "and no tip when nothing was grown")

	# ---- the crew's remark on a lopsided menu: once there is a menu to judge, only when a group or the protein is mostly missing ----
	var fake := {"running": true, "harvested_kcal": 600.0, "need_kcal_day": 50.0, "protein_credit": 1.0,
			"diet_credits": {"greens": 1.0, "roots": 1.0, "fruit": 0.0, "grains": 0.2, "legumes": 1.0}}
	var remark: Dictionary = ui._diet_note(fake)
	check(remark.get("key", "") == "colony_diet" and remark.get("every", 0.0) == ui.DIET_NOTE_EVERY_S and str(remark.get("text", "")).contains("little or no fruit and grains. Every food group"), "the crew names the groups that are mostly missing: %s" % str(remark.get("text", "")))
	fake["diet_credits"]["grains"] = 0.7
	check(str(ui._diet_note(fake).get("text", "")).contains("little or no fruit. Every food group"), "a group that is more than half there is let be")
	fake["diet_credits"]["fruit"] = 0.5
	check(ui._diet_note(fake).is_empty(), "and with nothing mostly missing the crew says nothing")
	fake["protein_credit"] = 0.3
	check(str(ui._diet_note(fake).get("text", "")).contains("short on protein"), "except that the protein is short")
	fake["harvested_kcal"] = 400.0
	check(ui._diet_note(fake).is_empty(), "nothing before the farm has grown ten days of the crew's food: it is too soon to judge")
	fake["harvested_kcal"] = 600.0
	fake["running"] = false
	check(ui._diet_note(fake).is_empty(), "and nothing once the colony is over")
	await discard(scene)

	# ---- the diet on a real farm: a bed each of lettuce and radishes and two of peas (each harvested once), so no fruit and no grains ----
	scene = await make_scene()
	ui = scene.colony_ui
	ui.choose(0, false)
	scene.set_speed(0.0)
	var menu := ["lettuce", "radish", "pea", "pea"]
	for b in 4:
		Driver.sow_bed(scene, b, menu[b])
	scene.bay.set_setting("auto_irrigate", true)
	c = scene.bay.get_colony()
	var farm_days := 0
	while farm_days < 110 and c["running"] and not (c["diet_shares"]["greens"] > 0.0 and c["diet_shares"]["roots"] > 0.0 and c["diet_shares"]["legumes"] >= 0.5):
		farm_day(scene, menu, false)
		farm_days += 1
		c = scene.bay.get_colony()
	scene._refresh_all()
	ui._refresh_bar()
	var shares: Dictionary = c["diet_shares"]
	var credits: Dictionary = c["diet_credits"]
	check(c["running"] and shares["greens"] > 0.0 and shares["roots"] > 0.0 and shares["legumes"] >= 0.5, "three of the five food groups have been harvested, the peas making up half of the energy (by day %d: %s)" % [farm_days, str(shares)])
	var total_share := 0.0
	var mean_credit := 0.0
	for k in shares:
		total_share += float(shares[k])
		mean_credit += float(credits[k]) / 5.0
	check(shares["fruit"] == 0.0 and shares["grains"] == 0.0 and credits["fruit"] == 0.0 and credits["grains"] == 0.0 and absf(total_share - 1.0) < 1e-6, "no fruit or grains were grown, and the shares of what was grown add up to the whole (%.4f)" % total_share)
	check(absf(float(c["plate_credit"]) - mean_credit) < 1e-9 and c["plate_credit"] <= 0.6 + 1e-9 and c["groups_met"] <= 3, "the plate is judged by the average of the groups (%.2f), and cannot be complete without them" % c["plate_credit"])
	var parts: Dictionary = c["score_parts"]
	check(absf(float(parts["balance"]) - float(diet_rules["balance_bonus"]) * float(parts["food"]) * float(c["plate_credit"])) < 1e-6 and parts["balance"] > 0.0, "the balance bonus is a share of the food points, in proportion to the plate (+%d)" % int(parts["balance"]))
	var floor_g := float(diet_rules["protein_floor"])
	var expected_credit := clampf((float(c["protein_per_1000_kcal"]) - floor_g) / (float(diet_rules["protein_target"]) - floor_g), 0.0, 1.0)
	check(c["protein_per_1000_kcal"] > 0.0 and absf(float(c["protein_credit"]) - expected_credit) < 1e-9, "the protein is judged between the floor and the target (%.1f g per 1,000 kcal: %.2f)" % [float(c["protein_per_1000_kcal"]), float(c["protein_credit"])])
	check(absf(float(parts["protein"]) - float(diet_rules["protein_bonus"]) * float(parts["food"]) * float(c["protein_credit"])) < 1e-6, "and the protein bonus is a share of the food points by that (+%d)" % int(parts["protein"]))
	var sum := 0.0
	for k in ["days", "food", "variety", "balance", "protein", "reserve", "growth", "expansion", "bonus"]:
		sum += float(parts[k])
	sum -= float(parts["lost"]) + float(parts["hunger"])
	check(absi(int(c["score"]) - int(roundf(sum * float(parts["multiplier"])))) <= 1, "every part is there: they add up to the score (%d)" % int(c["score"]))
	var tooltip: String = ui._score_label.tooltip_text
	check(tooltip.contains("Leafy greens: ") and tooltip.contains("Fruit and vegetables: 0% (asked 5%)") and tooltip.contains("Grains and seeds: 0% (asked 20%)") and tooltip.contains("Protein: "), "hovering over the score shows the menu: %s" % tooltip.replace("\n", " | "))
	check(ui.diet_tip(c).begins_with("More ") and ui.diet_tip(c).contains("fruit and grains"), "the tip names what is missing: %s" % ui.diet_tip(c))
	var remarks: Array = scene.voice_notes().filter(func(n): return n["key"] == "colony_diet")
	check(remarks.size() == 1 and str(remarks[0]["text"]).contains("little or no") and str(remarks[0]["text"]).contains("fruit and grains") and remarks[0]["every"] == ui.DIET_NOTE_EVERY_S, "and the crew remarks on it, not more than every few minutes: %s" % (str(remarks[0]["text"]) if remarks.size() > 0 else "(nothing)"))
	ui._on_outcome(FarmBay.OUTCOME_SUCCESS)             # (the ending as the game shows it, from this colony as it stands)
	check(ui.phase == "ending" and ui.result["score_parts"]["balance"] > 0.0 and ui.result["score_parts"]["protein"] > 0.0, "an ending of this run has the diet in its score (day %d)" % int(ui.result.get("day", 0)))
	var real_text := texts_of(ui._ending)
	check(real_text.contains("Balanced menu (%d of 5 food groups)" % int(ui.result["groups_met"])) and real_text.contains("+%s" % ui._n(float(ui.result["score_parts"]["balance"]))) and real_text.contains("+%s" % ui._n(float(ui.result["score_parts"]["protein"]))), "and the ending lists what it earned")
	var real_tip := ui._ending_box.find_child("DietTip", true, false) as Label
	check(real_tip != null and real_tip.text.contains("fruit and grains"), "with the tip: %s" % (real_tip.text if real_tip != null else "(none)"))
	await discard(scene)

	# ---- the crew's voice: male or female ----
	scene = await make_scene(true)
	ui = scene.colony_ui
	var voice: Node = scene.voice
	check(voice.available_genders().is_empty() and not voice.set_gender("female") and not ui.choose_voice("female"), "with no voices, no gender can be chosen")
	voice._voices = {"male": {"id": "m1", "name": "Test David - English (United States)", "language": "en_US"},
			"female": {"id": "f1", "name": "Test Zira - English (United States)", "language": "en_US"}}
	check(voice.available_genders() == ["male", "female"] and voice.voice_name("female").contains("Zira"), "a PC with both voices offers both")
	ui._refresh_picker_voice()
	var male_btn: Button = ui._picker_voice_row.find_child("VoiceMale", true, false)
	var female_btn: Button = ui._picker_voice_row.find_child("VoiceFemale", true, false)
	check(male_btn != null and female_btn != null and not male_btn.disabled and not female_btn.disabled and male_btn.button_pressed and not female_btn.button_pressed, "the picker offers a male and a female voice, the male one chosen")
	check(female_btn.tooltip_text.contains("Zira"), "and each says which voice it is")
	female_btn.pressed.emit()
	check(voice.gender == "female" and voice._voice_id == "f1" and Prefs.read("voice", "gender", "") == "female", "choosing the female voice switches it and remembers it")
	check(scene.voice.lines[scene.voice.lines.size() - 1]["key"] == "voice_preview", "and the crew says a line in it")
	ui._refresh_bar()
	check(ui._btn_voice.visible and ui._btn_voice.text == "Voice: Female", "the bar has a button for it: %s" % ui._btn_voice.text)
	ui.toggle_voice()
	check(voice.gender == "male" and voice._voice_id == "m1" and ui._btn_voice.text == "Voice: Male", "which swaps it back")
	voice._voices.erase("female")
	ui._refresh_picker_voice()
	check(texts_of(ui._picker_voice_row).contains("only a male voice") and ui._picker_voice_row.find_child("VoiceFemale", true, false).disabled, "a PC with only a male voice says so, and the female button is off")
	ui._refresh_bar()
	check(not ui._btn_voice.visible, "and the bar has no voice button")
	await discard(scene)

	Leaderboard.clear()
	Prefs.erase()
	print("\n%d checks, %d failures" % [checks, failures])
	quit(0 if failures == 0 else 1)
