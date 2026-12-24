extends Control
## Hovedmeny (M7): Nytt spill (kontinentkartet), Fortsett (nyeste lagring), Last inn (liste), Avslutt.
## Bak menyen ligger tittelbildet (title_art.gd, bildene fra tools/blender/build_title.py).
## «Nytt spill» åpner siden for nytt kart: seed, grunnform og øygruppe, forhåndsvisning, og «Start spillet»
## sender det ferdige kartet til kontinentkartet (der kan kartet ikke endres).

const MAP_SCENE := preload("res://scenes/map_view.tscn")
const BG_TASK := preload("res://scripts/bg_task.gd")

@onready var continue_button: Button = $Center/VBox/Continue
@onready var load_button: Button = $Center/VBox/Load
@onready var load_list: VBoxContainer = $Center/VBox/LoadList
@onready var note: Label = $Center/VBox/Note
var new_page: PanelContainer        # siden for nytt kart (bygges i kode)
var seed_box: SpinBox
var shape_pick: OptionButton
var lofoten_pick: OptionButton
var scenario_pick: OptionButton     # M46: startscenario
var scenario_info: Label
var ending_pick: OptionButton      # M59: hvordan spillet slutter
var ending_info: Label
const ENDINGS := [
	["endless", "Ending: Endless", "Play as long as you like. It only ends if no one is left in the valley."],
	["goals", "Ending: When the goals are reached", "The story ends when all the goals of the scenario are reached."],
	["line", "Ending: The founders' line", "The story follows the founders' blood. It ends when none of their descendants live in the valley."],
	["years", "Ending: Fifty years", "The story ends after fifty years."],
]
var preview: TextureRect
var preview_info: Label
var another_button: Button          # nytt tilfeldig kart
var advanced_button: Button
var guide_check: CheckBox          # M64: innføringen av og på
var villages_pick: OptionButton     # M63: andre bygder, styrt av PC-en
const VILLAGE_COUNTS := [0, 4, 8, 12, 16]
var advanced: VBoxContainer        # seed, kystlinje og øygruppe (lukket til spilleren åpner)
var _world: SotsWorld = null        # kartet i forhåndsvisningen
var _world_key := ""                # seed og valg kartet ble laget med
var _busy := false                  # kartet lages i bakgrunnen


func _ready() -> void:
	$Center/VBox/New.pressed.connect(func(): show_new_page(true))
	_make_new_page()
	continue_button.pressed.connect(continue_latest)
	load_button.pressed.connect(show_load_list)
	var report: Button = $Center/VBox/Quit.duplicate()   # rapportvinduet (bug_report.gd); samme stil som de andre
	report.name = "Report"
	report.text = "Report a bug or idea"
	report.tooltip_text = "Ctrl+B, anywhere in the game"
	report.pressed.connect(func(): get_node("/root/BugReport").open())
	$Center/VBox.add_child(report)
	$Center/VBox.move_child(report, $Center/VBox/Quit.get_index())
	$Center/VBox/Quit.pressed.connect(func(): get_tree().quit())
	var none := SaveGame.list().is_empty()
	continue_button.disabled = none
	load_button.disabled = none
	var version := str(ProjectSettings.get_setting("application/config/version", ""))
	$Version.text = "Version " + version if version != "" else ""
	_fade_in()


## Bildet toner fram fra mørkt, og menyen glir inn fra venstre
func _fade_in() -> void:
	var art: Control = $TitleArt
	var menu: Control = $Center
	art.veil.color.a = 1.0
	menu.modulate.a = 0.0
	var tw := create_tween().set_parallel(true)
	tw.tween_property(art, "veil:color:a", 0.0, 1.6).set_trans(Tween.TRANS_SINE)
	tw.tween_property(menu, "modulate:a", 1.0, 0.9).set_delay(0.7)


func show_new_page(on: bool) -> void:
	new_page.visible = on
	$Center.visible = not on
	if on and _world == null and not get_tree().process_frame.is_connected(make_preview_bg):
		get_tree().process_frame.connect(make_preview_bg, CONNECT_ONE_SHOT)   # kartet for den tilfeldige seeden vises straks


## Nytt spill: scenario og kart. Valgene for kartet (seed, kystlinje, øygruppe) ligger under
## «Advanced map settings», som er lukket til spilleren åpner det.
func _make_new_page() -> void:
	new_page = PanelContainer.new()
	new_page.visible = false
	new_page.set_anchors_preset(Control.PRESET_CENTER)
	new_page.grow_horizontal = Control.GROW_DIRECTION_BOTH
	new_page.grow_vertical = Control.GROW_DIRECTION_BOTH
	add_child(new_page)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 16)
	new_page.add_child(row)
	var left := VBoxContainer.new()
	left.custom_minimum_size = Vector2(340, 0)
	left.add_theme_constant_override("separation", 8)
	row.add_child(left)
	var title := Label.new()
	title.text = "New game"
	title.add_theme_font_size_override("font_size", 28)
	left.add_child(title)
	scenario_pick = OptionButton.new()   # M46
	for sc in Scenarios.scenarios():
		scenario_pick.add_item("Scenario: " + String(sc["name"]))
		scenario_pick.set_item_metadata(scenario_pick.item_count - 1, sc["id"])
	scenario_pick.item_selected.connect(func(_i): _show_scenario())
	left.add_child(scenario_pick)
	scenario_info = Label.new()
	scenario_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	scenario_info.add_theme_font_size_override("font_size", 13)
	left.add_child(scenario_info)
	_show_scenario()
	ending_pick = OptionButton.new()   # M59
	for e in ENDINGS:
		ending_pick.add_item(e[1])
	ending_pick.item_selected.connect(func(_i): _show_ending())
	left.add_child(ending_pick)
	ending_info = Label.new()
	ending_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ending_info.add_theme_font_size_override("font_size", 13)
	left.add_child(ending_info)
	_show_ending()
	guide_check = CheckBox.new()   # M64
	guide_check.text = "Tips for new players"
	guide_check.tooltip_text = "Advice on what to build and think of in the first years. Can be turned off at any time."
	guide_check.button_pressed = Guide.enabled()
	guide_check.toggled.connect(func(on: bool): Guide.set_enabled(on))
	left.add_child(guide_check)
	left.add_child(HSeparator.new())
	preview_info = Label.new()
	preview_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	preview_info.add_theme_font_size_override("font_size", 13)
	preview_info.text = "Making the map …"
	left.add_child(preview_info)
	another_button = Button.new()
	another_button.text = "Another map"
	another_button.tooltip_text = "Make a new map from a random seed"
	another_button.pressed.connect(func():
		if _busy:
			return
		seed_box.value = randi() % 1000000
		make_preview_bg())
	left.add_child(another_button)
	advanced_button = Button.new()
	advanced_button.text = "Advanced map settings  ▸"
	advanced_button.flat = true
	advanced_button.alignment = HORIZONTAL_ALIGNMENT_LEFT
	advanced_button.pressed.connect(func(): show_advanced(not advanced.visible))
	left.add_child(advanced_button)
	advanced = VBoxContainer.new()
	advanced.visible = false
	advanced.add_theme_constant_override("separation", 6)
	left.add_child(advanced)
	var seed_row := HBoxContainer.new()
	advanced.add_child(seed_row)
	var seed_label := Label.new()
	seed_label.text = "Seed"
	seed_row.add_child(seed_label)
	seed_box = SpinBox.new()
	seed_box.max_value = 1000000
	seed_box.value = randi() % 1000000   # et nytt kart hver gang; seeden står her for den som vil ha det samme igjen
	seed_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	seed_row.add_child(seed_box)
	var names := SotsWorld.new().get_shape_names()
	shape_pick = OptionButton.new()
	shape_pick.add_item("Coastline: from seed")
	for n in names:
		shape_pick.add_item(Words.shape(n))
		shape_pick.set_item_metadata(shape_pick.item_count - 1, n)
	advanced.add_child(shape_pick)
	lofoten_pick = OptionButton.new()
	lofoten_pick.add_item("Island chain: from seed")
	lofoten_pick.add_item("Island chain: yes")
	lofoten_pick.add_item("Island chain: no")
	advanced.add_child(lofoten_pick)
	villages_pick = OptionButton.new()   # M63: hver bygd regnes ut på ordentlig og bruker omtrent 130 MB
	for n in VILLAGE_COUNTS:
		villages_pick.add_item("Other settlements: %s" % ("none" if n == 0 else str(n)))
	villages_pick.select(2)
	villages_pick.tooltip_text = "Settlements run by the computer. Each one is fully simulated and uses about 130 MB of memory (16 use about 2 GB)."
	advanced.add_child(villages_pick)
	var make := Button.new()
	make.text = "Make map"
	make.pressed.connect(make_preview_bg)
	advanced.add_child(make)
	left.add_child(HSeparator.new())
	var start := Button.new()
	start.name = "Start"
	start.text = "Start game"
	start.pressed.connect(func():
		if _busy:
			return
		await make_preview_bg()
		start_new())
	left.add_child(start)
	var back := Button.new()
	back.text = "Back"
	back.pressed.connect(func(): show_new_page(false))
	left.add_child(back)
	preview = TextureRect.new()
	preview.custom_minimum_size = Vector2(320, 448)
	preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	row.add_child(preview)


## Viser eller skjuler de avanserte kartvalgene
func show_advanced(on: bool) -> void:
	advanced.visible = on
	advanced_button.text = "Advanced map settings  " + ("▾" if on else "▸")


## M46: scenariet som er valgt ({} = fri bygd)
func chosen_scenario() -> Dictionary:
	if scenario_pick == null or scenario_pick.item_count == 0:
		return {}
	var id := String(scenario_pick.get_item_metadata(scenario_pick.selected))
	return {} if id == "fri" else Scenarios.scenario(id)


func _show_scenario() -> void:
	var id := String(scenario_pick.get_item_metadata(scenario_pick.selected)) if scenario_pick.item_count > 0 else ""
	var sc := Scenarios.scenario(id)
	var names: Array[String] = []
	for g in Scenarios.goals_for(sc):
		names.append(String(g["name"]))
	scenario_info.text = "%s
Goals: %s" % [sc.get("text", ""), ", ".join(names)]


## M59: slutten som er valgt ("endless", "goals", "line", "years")
func chosen_ending() -> String:
	return String(ENDINGS[ending_pick.selected][0]) if ending_pick != null else "endless"


func _show_ending() -> void:
	ending_info.text = String(ENDINGS[ending_pick.selected][2])


## Valgene på siden: {seed, options} slik kontinentkartet og lagringen bruker dem
func chosen() -> Dictionary:
	var opts := {}
	if shape_pick.selected > 0:
		opts["shape"] = String(shape_pick.get_item_metadata(shape_pick.selected))
	if lofoten_pick.selected > 0:
		opts["lofoten"] = lofoten_pick.selected == 1
	if villages_pick.selected > 0:   # M63
		opts["villages"] = int(VILLAGE_COUNTS[villages_pick.selected])
	return {"seed": int(seed_box.value), "options": opts}


## Lager kartet for valgene (om det ikke allerede er laget) og viser det
func make_preview() -> void:
	var c := chosen()
	var key := str(c)
	if _world != null and key == _world_key:
		return
	var w := SotsWorld.new()
	w.generate(c["seed"], c["options"])
	_show_preview(w, key)


## Som make_preview, men kartet lages i en egen tråd mens et vindu viser at det lages (spillet fryser ikke)
func make_preview_bg() -> void:
	var c := chosen()
	var key := str(c)
	if _busy or (_world != null and key == _world_key):
		return
	_busy = true
	var w: SotsWorld = await BG_TASK.run(self, func():
		var nw := SotsWorld.new()
		nw.generate(c["seed"], c["options"])
		return nw, "Making the continent map")
	_busy = false
	if _world_key != key and str(chosen()) == key:
		_show_preview(w, key)
	elif str(chosen()) != _world_key:
		await make_preview_bg()   # valgene ble endret mens kartet ble laget


func _show_preview(w: SotsWorld, key: String) -> void:
	_world = w
	_world_key = key
	preview.texture = ImageTexture.create_from_image(_world.get_terrain_image())
	var i := _world.get_info()
	var extra: Array = []
	if i["lofoten"]:
		extra.append("island chain")
	extra.append_array(Words.features(Array(i["features"])))
	preview_info.text = "Map (seed %d)\nCoastline: %s\nSpecial features: %s\nStarting sites: %d\n\nThe map cannot be changed once the game has started." % [
		int(i["seed"]), Words.shape(i["shape"]), ", ".join(extra) if extra.size() > 0 else "none", _world.get_start_sites().size()]


## Starter spillet på kartet (lager det først om forhåndsvisningen mangler eller er utdatert)
func start_new() -> void:
	make_preview()
	var c := chosen()
	var map := MAP_SCENE.instantiate()
	map.given_world = _world
	map.world_seed = c["seed"]
	map.world_options = c["options"]
	map.scenario = chosen_scenario()   # M46
	map.ending = chosen_ending()   # M59
	var tree := get_tree()
	tree.root.add_child(map)
	tree.current_scene = map
	queue_free()


func continue_latest() -> void:
	var latest := SaveGame.latest()
	if latest.is_empty():
		note.text = "No saves yet."
		return
	_open(latest)


func show_load_list() -> void:
	for c in load_list.get_children():
		load_list.remove_child(c)
		c.queue_free()
	for e in SaveGame.list():
		var b := Button.new()
		b.text = SaveGame.describe(e)
		b.pressed.connect(func(): _open(e))
		load_list.add_child(b)
	load_list.visible = load_list.get_child_count() > 0
	note.text = "" if load_list.visible else "No saves yet."


## Kartvisningen tar over som aktiv scene og åpner lagringen i _ready; går det galt, blir menyen stående
func _open(info: Dictionary) -> void:
	var map := MAP_SCENE.instantiate()
	map.pending_load = info
	var tree := get_tree()
	tree.root.add_child(map)
	if not map.load_ok:
		note.text = "Could not load: %s." % map.load_error
		tree.root.remove_child(map)
		map.queue_free()
		return
	tree.current_scene = map
	queue_free()
