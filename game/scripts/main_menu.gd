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
var preview: TextureRect
var preview_info: Label
var _world: SotsWorld = null        # kartet i forhåndsvisningen
var _world_key := ""                # seed og valg kartet ble laget med
var _busy := false                  # kartet lages i bakgrunnen


func _ready() -> void:
	$Center/VBox/New.pressed.connect(func(): show_new_page(true))
	_make_new_page()
	continue_button.pressed.connect(continue_latest)
	load_button.pressed.connect(show_load_list)
	$Center/VBox/Quit.pressed.connect(func(): get_tree().quit())
	var none := SaveGame.list().is_empty()
	continue_button.disabled = none
	load_button.disabled = none
	var version := str(ProjectSettings.get_setting("application/config/version", ""))
	$Version.text = "Versjon " + version if version != "" else ""
	_fade_in()


## Bildet toner fram fra mørkt, og menyen glir inn fra venstre
func _fade_in() -> void:
	var art: Control = $TitleArt
	var menu: Control = $Center
	art.modulate.a = 0.0
	menu.modulate.a = 0.0
	var tw := create_tween().set_parallel(true)
	tw.tween_property(art, "modulate:a", 1.0, 1.6).set_trans(Tween.TRANS_SINE)
	tw.tween_property(menu, "modulate:a", 1.0, 0.9).set_delay(0.7)


func show_new_page(on: bool) -> void:
	new_page.visible = on
	$Center.visible = not on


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
	left.custom_minimum_size = Vector2(320, 0)
	left.add_theme_constant_override("separation", 8)
	row.add_child(left)
	var title := Label.new()
	title.text = "Nytt kart"
	title.add_theme_font_size_override("font_size", 28)
	left.add_child(title)
	var seed_row := HBoxContainer.new()
	left.add_child(seed_row)
	var seed_label := Label.new()
	seed_label.text = "Seed"
	seed_row.add_child(seed_label)
	seed_box = SpinBox.new()
	seed_box.max_value = 1000000
	seed_box.value = 42
	seed_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	seed_row.add_child(seed_box)
	var random := Button.new()
	random.text = "Tilfeldig"
	random.pressed.connect(func():
		seed_box.value = randi() % 1000000
		make_preview_bg())
	seed_row.add_child(random)
	var names := SotsWorld.new().get_shape_names()
	shape_pick = OptionButton.new()
	shape_pick.add_item("Grunnform: fra seed")
	for n in names:
		shape_pick.add_item(n)
	left.add_child(shape_pick)
	lofoten_pick = OptionButton.new()
	lofoten_pick.add_item("Øygruppe: fra seed")
	lofoten_pick.add_item("Øygruppe: ja")
	lofoten_pick.add_item("Øygruppe: nei")
	left.add_child(lofoten_pick)
	var make := Button.new()
	make.text = "Lag kart (forhåndsvisning)"
	make.pressed.connect(make_preview_bg)
	left.add_child(make)
	preview_info = Label.new()
	preview_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	preview_info.text = "Kartet kan ikke endres etter at spillet er startet."
	left.add_child(preview_info)
	var start := Button.new()
	start.name = "Start"
	start.text = "Start spillet"
	start.pressed.connect(func():
		if _busy:
			return
		await make_preview_bg()
		start_new())
	left.add_child(start)
	var back := Button.new()
	back.text = "Tilbake"
	back.pressed.connect(func(): show_new_page(false))
	left.add_child(back)
	preview = TextureRect.new()
	preview.custom_minimum_size = Vector2(320, 448)
	preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	row.add_child(preview)


## Valgene på siden: {seed, options} slik kontinentkartet og lagringen bruker dem
func chosen() -> Dictionary:
	var opts := {}
	if shape_pick.selected > 0:
		opts["shape"] = shape_pick.get_item_text(shape_pick.selected)
	if lofoten_pick.selected > 0:
		opts["lofoten"] = lofoten_pick.selected == 1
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
		return nw, "Lager kontinentkartet")
	_busy = false
	_show_preview(w, key)


func _show_preview(w: SotsWorld, key: String) -> void:
	_world = w
	_world_key = key
	preview.texture = ImageTexture.create_from_image(_world.get_terrain_image())
	var i := _world.get_info()
	var extra: Array = []
	if i["lofoten"]:
		extra.append("øygruppe")
	extra.append_array(Array(i["features"]))
	preview_info.text = "Grunnform: %s\nSpesialformer: %s\nStartsteder: %d\n\nKartet kan ikke endres etter at spillet er startet." % [
		i["shape"], ", ".join(extra) if extra.size() > 0 else "ingen", _world.get_start_sites().size()]


## Starter spillet på kartet (lager det først om forhåndsvisningen mangler eller er utdatert)
func start_new() -> void:
	make_preview()
	var c := chosen()
	var map := MAP_SCENE.instantiate()
	map.given_world = _world
	map.world_seed = c["seed"]
	map.world_options = c["options"]
	var tree := get_tree()
	tree.root.add_child(map)
	tree.current_scene = map
	queue_free()


func continue_latest() -> void:
	var latest := SaveGame.latest()
	if latest.is_empty():
		note.text = "Ingen lagringer ennå."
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
	note.text = "" if load_list.visible else "Ingen lagringer ennå."


## Kartvisningen tar over som aktiv scene og åpner lagringen i _ready; går det galt, blir menyen stående
func _open(info: Dictionary) -> void:
	var map := MAP_SCENE.instantiate()
	map.pending_load = info
	var tree := get_tree()
	tree.root.add_child(map)
	if not map.load_ok:
		note.text = "Kunne ikke laste: %s." % map.load_error
		tree.root.remove_child(map)
		map.queue_free()
		return
	tree.current_scene = map
	queue_free()
