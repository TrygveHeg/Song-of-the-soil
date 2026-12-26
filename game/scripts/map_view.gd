extends Node2D
## Kartvisning for kontinentgeneratoren (milepæl M1).
## Panorer med høyre/midtre museknapp eller WASD, zoom med musehjulet.
## Venstreklikk på land åpner dalkartet (M2) for ruta.
## M7: åpnes fra hovedmenyen; open_saved laster en lagret bygd (kontinentet lages på nytt fra seed og valg).
## Esc går tilbake til hovedmenyen.
## Kartet lages i hovedmenyen («Nytt spill»): world_seed/world_options og eventuelt et ferdig kart (given_world)
## settes før scenen legges inn. Uten dem lages seed 42 (testene). Kartet kan ikke endres herfra.
## Bygda på kartet: går man fra dalen til kartet, holdes bygda i live (skjult og stoppet). Den og lagrede bygder
## for samme kontinent vises med markør, og et klikk nær markøren (eller knappen «Tilbake til bygda») åpner dem.
## M20: fra kanten av en dal åpnes nabodalen (3 kontinentruter bort); en levende bygd venter imens.

const TILE_PX := 4  # skjermpiksler per rute ved zoom 1

# Overlegg: [visningsnavn, lag, lo, hi, stil] – stilen er en fargeskala eller «kat:…» for kodelag (overlay_style.gd)
const OVERLAYS := [
	["None", "", 0.0, 1.0, ""],
	["Biomes", "biome", 0.0, 10.0, "kat:biome"],
	["Regions", "region", 0.0, 4.0, "kat:region"],
	["Bedrock", "geology", 0.0, 5.0, "kat:rock"],
	["Elevation (m)", "elev_m", 0.0, 2000.0, "hoyde"],
	["Slope", "slope", 0.0, 0.8, "helning"],
	["Precipitation", "precip", 0.0, 1.0, "vann"],
	["Winter temperature (°C)", "t_winter", -20.0, 5.0, "temperatur"],
	["Summer temperature (°C)", "t_summer", 0.0, 18.0, "temperatur"],
	["Growing season (days)", "grow_days", 0.0, 200.0, "gronn"],
	["Snow", "snow", 0.0, 1.0, "vann"],
	["Coastal climate", "maritime", 0.0, 1.0, "mengde"],
	["River flow", "flow", 0.0, 2000.0, "vann"],
	["Fertility", "fertility", 0.0, 1.0, "gronn"],
	["Arable land", "farmable", 0.0, 1.0, "gronn"],
	["Forest density", "forest_density", 0.0, 1.0, "gronn"],
	["Water power", "hydro", 0.0, 1.0, "mengde"],
	["Fjord carving", "fjord_carve", 0.0, 0.5, "mengde"],
	["Playable area", "playable", 0.0, 1.0, "ja_nei"],
]
const OverlayStyle := preload("res://scripts/overlay_style.gd")
var legend: VBoxContainer   # tegnforklaringen under overleggsvalget

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const UiDrag := preload("res://scripts/ui_drag.gd")
const BG_TASK := preload("res://scripts/bg_task.gd")
const MAIN_MENU := "res://scenes/main_menu.tscn"

var world: SotsWorld
var world_seed := 42               # seed og valg for kartet (settes av hovedmenyen, lagres med bygda)
var world_options := {}
var pending_load := {}             # settes av hovedmenyen før scenen legges inn: lagring som åpnes straks
var given_world: SotsWorld = null  # ferdig generert kart fra hovedmenyen (ellers lages det her)
var scenario := {}                 # M46: scenariet fra hovedmenyen ({} = fri bygd); gjelder den første bygda
var ending := ""                   # M59: slutten fra hovedmenyen (gjelder den første bygda)
var scenario_site := Vector2i(-1, -1)   # M46: startstedet scenariet valgte
var load_ok := false               # om pending_load ble åpnet (hovedmenyen sjekker etter add_child)
var load_error := ""
var _dragging := false
var _valley_view: Node = null
var _home_view: Node = null        # bygda som venter mens kartet vises (skjult), eller null
var _saved_sites: Array[Dictionary] = []   # lagrede bygder for dette kontinentet: {cell, info}, nyeste først
var _home_button: Button
var _town_list: Array = []         # M62: tettstedene (world.get_towns())
var _town_roads: Array = []
var _town_lanes: Array = []
var ask_button: Button              # M72: «Ask for help»
var town_panel: PanelContainer     # opplysninger om tettstedet som er klikket
var town_label: Label
var _towns: Node2D                 # bygdemarkørene (alltid synlige på kartet, uavhengig av «Vis markører»)
var _leave_dialog: ConfirmationDialog
var _pending_cell := Vector2i(-1, -1)
var _pending_saved := {}
var _pending_action := Callable()   # M20: handling som venter på svar i _leave_dialog
var _villages: Array[Node] = []     # M38: alle bygdene i live (også den som vises)
var others := OtherVillages.new()   # M63: de PC-styrte bygdene
var family := FamilyStory.new()     # M77: slektsboka og hovedbygda
var family_leaving := ""            # M77: slekta leter etter en ny dal (grunnen til at de bryter opp), "" = nei
var family_hint: Label
var visit_button: Button            # M63: i tettstedspanelet
var _shown_town := -1
var _daughter_dialog: ConfirmationDialog
var _daughter_action := Callable()
var _road_day := -1                 # M73: dagen veiene på kontinentet sist ble sett over
var _gap := {}                      # M73: veien som mangler til stedet i panelet (world.road_gap)
var road_box: VBoxContainer         # M73: «Build the road» i panelet
var road_label: Label
var road_crew: SpinBox
var road_button: Button
var _ship_planned := -1             # M73: perioden lasten sist ble bestemt for
var _ship_period := -1              # M38: skipsperioden sist (tick / tick per skipstur)
const LEAVE_TEXT := "The settlement is saved (autosave) and closed before the new valley opens."
const SETTLE_TEXT := "The settlement is saved (autosave) and left before the new settlement is founded."
const DAUGHTER_TEXT := "Found a daughter settlement here? Whole households (at least 6 people) move from the settlement to the %s and take food, firewood and timber with them: by ship from a boathouse, or over land as much as people, horses and carts can carry. The settlements live on side by side."
var autosave_path := SaveGame.dir() + SaveGame.AUTOSAVE   # testene bruker en egen fil
const FAMILY_HINT := "Choose a valley for the family: over land up to 40 km away, or by the sea if the settlement has a boathouse or a quay.\nGo back to the settlement to stay."
const FAMILY_TEXT := "Shall the family settle here? %d people leave the old settlement for good and take food, firewood and timber with them: by ship, or over land as much as people, horses and carts can carry. A headman takes over the old settlement. You can visit it and trade with it, but not give orders there."
const FAMILY_REACH := 40            # M77: så mange ruter (km) kan slekta gå over land
const MARKER_PX := 14.0            # markørens radius på skjermen; klikk innenfor 1,5 × treffer

@onready var terrain: Sprite2D = $Terrain
@onready var overlay: Sprite2D = $Overlay
@onready var camera: Camera2D = $Camera
@onready var overlay_pick: OptionButton = $UI/Panel/VBox/OverlayPick
@onready var info: Label = $UI/Panel/VBox/Info
@onready var hover: Label = $UI/Hover
@onready var markers: Node2D = $Markers
@onready var show_markers: CheckBox = $UI/Panel/VBox/ShowMarkers


func _ready() -> void:
	world = given_world if given_world != null else SotsWorld.new()
	for o in OVERLAYS:
		overlay_pick.add_item(o[0])
	UiDrag.make_draggable($UI/Panel)
	overlay_pick.item_selected.connect(func(_i):
		_update_overlay()
		save_map_view())
	legend = VBoxContainer.new()
	legend.visible = false
	overlay_pick.get_parent().add_child(legend)
	overlay_pick.get_parent().move_child(legend, overlay_pick.get_index() + 1)
	show_markers.toggled.connect(func(on): markers.visible = on)
	markers.draw.connect(_draw_markers)
	terrain.scale = Vector2(TILE_PX, TILE_PX)
	overlay.scale = terrain.scale
	_towns = Node2D.new()
	_towns.z_index = 10
	add_child(_towns)
	_towns.draw.connect(func():
		_draw_towns(ThemeDB.fallback_font)   # M62
		_draw_settlement_markers(ThemeDB.fallback_font))
	_make_town_panel()
	family_hint = Label.new()   # M77
	family_hint.visible = false
	family_hint.set_anchors_preset(Control.PRESET_TOP_WIDE)
	family_hint.offset_top = 12.0
	family_hint.offset_left = 380.0   # mellom panelene
	family_hint.offset_right = -380.0
	family_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	family_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	family_hint.mouse_filter = Control.MOUSE_FILTER_IGNORE
	family_hint.add_theme_font_size_override("font_size", 20)
	family_hint.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85))
	family_hint.add_theme_constant_override("outline_size", 6)
	family_hint.text = FAMILY_HINT
	$UI.add_child(family_hint)
	_home_button = Button.new()
	_home_button.text = "Back to the settlement"
	_home_button.visible = false
	_home_button.pressed.connect(return_home)
	$UI/Panel/VBox.add_child(_home_button)
	$UI/Panel/VBox.move_child(_home_button, 0)
	_leave_dialog = ConfirmationDialog.new()
	_leave_dialog.title = "Leave the settlement?"
	_leave_dialog.dialog_text = LEAVE_TEXT
	_leave_dialog.ok_button_text = "Save and open"
	_leave_dialog.cancel_button_text = "Cancel"
	_leave_dialog.confirmed.connect(_on_leave_confirmed)
	add_child(_leave_dialog)   # ikke under $UI: spørsmålet må vises også når en dal er åpen (M20)
	_daughter_dialog = ConfirmationDialog.new()   # M38
	_daughter_dialog.title = "Daughter settlement"
	_daughter_dialog.ok_button_text = "Found"
	_daughter_dialog.cancel_button_text = "Cancel"
	_daughter_dialog.confirmed.connect(func():
		var action := _daughter_action
		_daughter_action = Callable()
		if action.is_valid():
			action.call())
	add_child(_daughter_dialog)
	if not pending_load.is_empty():
		load_ok = open_saved(pending_load)
		if not load_ok:
			return  # hovedmenyen fjerner kartet og viser feilen
		return
	if given_world != null and world.is_generated():
		_show_world(0)
	else:
		generate_world(world_seed, world_options)
	_start_scenario()


## M46: et scenario som velger startstedet selv, åpner den dalen straks
func _start_scenario() -> void:
	if scenario.is_empty() or not Scenarios.picks_site(scenario):
		return
	scenario_site = Scenarios.find_site(world, scenario)
	if scenario_site.x < 0:
		hover.text = "No valley on this map fits «%s». Choose a valley yourself." % scenario["name"]
		return
	camera.position = cell_center(scenario_site)
	open_cell_bg.call_deferred(scenario_site)


## Lager kontinentet (bare ved start og når en lagring fra et annet kart lastes)
## Dalkart som er laget i bakgrunnen (kontinentrute → SotsValley); brukes av _valley og tømmes med nytt kart
var _valley_cache := {}
var _loading := 0   # M63: en lagring åpnes: bygdene i den lastes, nye grunnlegges ikke
var busy := false   # noe lages i bakgrunnen: klikk på kartet og kantknapper venter


## Dalen for kontinentruta: fra bakgrunnen om den er laget der, ellers nå (testene og lasting)
func _valley(x: int, y: int) -> SotsValley:
	var c := Vector2i(x, y)
	if _valley_cache.has(c):
		var v: SotsValley = _valley_cache[c]
		_valley_cache.erase(c)
		return v
	return world.generate_valley(x, y)


## Lager dalkartene for rutene i bakgrunnen (med ventevindu), så _valley finner dem ferdige
func prepare_valleys(cells: Array) -> void:
	var missing: Array[Vector2i] = []
	for c in cells:
		if not _valley_cache.has(c) and not missing.has(c):
			missing.append(c)
	if missing.is_empty():
		return
	busy = true
	var w := world
	var made: Dictionary = await BG_TASK.run(self, func():
		var out := {}
		var list: Array = []   # M63: i flere tråder
		list.resize(missing.size())
		OtherVillages.parallel(missing.size(), func(i: int): list[i] = w.generate_valley(missing[i].x, missing[i].y))
		for i in missing.size():
			out[missing[i]] = list[i]
		return out, "Making valley map" if missing.size() == 1 else "Making %d valley maps" % missing.size())
	if w == world:
		_valley_cache.merge(made)
	busy = false


## Som open_cell, men dalen lages i bakgrunnen først
func open_cell_bg(cell: Vector2i) -> void:
	if busy:
		return
	await prepare_valleys([cell])
	open_cell(cell)


## Som open_saved, men dalene lages i bakgrunnen først (når lagringen hører til dette kartet)
func open_saved_bg(info: Dictionary) -> void:
	if busy:
		return
	var data := SaveGame.read(info.get("path", "")) if info.has("path") and not info.has("settlement") else info
	if world.is_generated() and not data.is_empty() and int(data.get("seed", -1)) == world_seed and data.get("options", {}) == world_options:
		var cells: Array = [Vector2i(int(data["valley_x"]), int(data["valley_y"]))]
		for e in data.get("villages", []):
			if e.has("town") and not others.at_town(int(e["town"])).is_empty():
				continue   # M63: dalen er alt i minnet
			cells.append(Vector2i(int(e["valley_x"]), int(e["valley_y"])))
		await prepare_valleys(cells)
	open_saved(data if not data.is_empty() else info)


## Som open_neighbour, men nabodalen lages i bakgrunnen først
func open_neighbour_bg(dir: Vector2i, cam: Vector2) -> void:
	if busy or _valley_view == null:
		return
	var cell: Vector2i = _valley_view.cell() + dir * 3
	if neighbour_ok(cell) and village_at(cell) == null:
		await prepare_valleys([cell])
	open_neighbour(dir, cam)


func generate_world(seed: int, opts: Dictionary) -> void:
	var t0 := Time.get_ticks_msec()
	_valley_cache.clear()
	world_seed = seed
	world_options = opts
	world.generate(world_seed, opts)
	_show_world(Time.get_ticks_msec() - t0)


## M73: spillerens bygder og de andre, med dalens rute, til veiene på kontinentet
func _road_sites() -> Array:
	var out: Array = live_villages().map(func(v): return {"settlement": v.settlement, "cell": v.cell()})
	out.append_array(others.villages)
	return out


## M73: nye kilometer på kartet, og lag til dem som vil bygge videre
func _update_roads() -> void:
	if RoadsOut.update(world, _road_sites()):
		_town_roads = world.get_roads()
		_towns.queue_redraw()


func _show_world(ms: int) -> void:
	terrain.texture = ImageTexture.create_from_image(world.get_terrain_image())
	_update_overlay()
	var i := world.get_info()
	var extra: Array = []
	if i["lofoten"]:
		extra.append("island chain")
	extra.append_array(Words.features(Array(i["features"])))
	var st := world.get_stats()
	var regions := ""
	for r in ["Fjordland", "Lowlands", "North Coast"]:
		regions += "\n  %s: %.0f %% of the land, arable %.2f" % [r, st["region_share"][r] * 100.0, st["region_farmable"][r]]
	info.text = "Seed %d\nCoastline: %s\nSpecial features: %s\n%d × %d tiles%s\nHighest peak %.0f m%s" % [
		world_seed, Words.shape(i["shape"]), ", ".join(extra) if extra.size() > 0 else "none", i["width"], i["height"],
		", %d ms" % ms if ms > 0 else "", st["top_m"], regions]
	_town_list = world.get_towns()   # M62
	_town_roads = world.get_roads()
	_town_lanes = world.get_sea_lanes()
	others = OtherVillages.new()   # M63: bygdene hører til kartet
	_refresh_saved_sites()
	markers.queue_redraw()
	_towns.queue_redraw()
	camera.position = Vector2(world.get_width(), world.get_height()) * TILE_PX * 0.5
	restore_map_view()


## Kontinentkartets visning (kamera, zoom og overlegg) huskes per kart (seed og valg) mellom øktene
func _view_file() -> String:
	return "user://test_kartvisning.cfg" if SaveGame.testing() else "user://kartvisning.cfg"


func _view_key() -> String:
	return "%d %s" % [world_seed, JSON.stringify(world_options, "", true)]


func save_map_view() -> void:
	if world == null or not world.is_generated():
		return
	var cfg := ConfigFile.new()
	cfg.load(_view_file())
	var k := _view_key()
	cfg.set_value(k, "position", camera.position)
	cfg.set_value(k, "zoom", camera.zoom.x)
	cfg.set_value(k, "overlay", OVERLAYS[overlay_pick.selected][0])
	cfg.save(_view_file())


func restore_map_view() -> void:
	var cfg := ConfigFile.new()
	if cfg.load(_view_file()) != OK or not cfg.has_section(_view_key()):
		return
	var k := _view_key()
	var size := Vector2(world.get_width(), world.get_height()) * TILE_PX
	camera.position = (cfg.get_value(k, "position", camera.position) as Vector2).clamp(Vector2.ZERO, size)
	var z: float = clampf(float(cfg.get_value(k, "zoom", camera.zoom.x)), 0.2, 12.0)
	camera.zoom = Vector2(z, z)
	var name: String = cfg.get_value(k, "overlay", "None")
	for i in OVERLAYS.size():
		if OVERLAYS[i][0] == name and i != overlay_pick.selected:
			overlay_pick.select(i)
			_update_overlay()


func _exit_tree() -> void:
	save_map_view()


func _update_overlay() -> void:
	var o: Array = OVERLAYS[overlay_pick.selected]
	var names := overlay_names(o)
	OverlayStyle.fill_legend(legend, o, names)
	if o[1] == "":
		overlay.visible = false
		return
	overlay.texture = ImageTexture.create_from_image(world.get_layer_preview(o[1], o[2], o[3]))
	overlay.material = OverlayStyle.material(o, names)
	overlay.visible = true


## Navnene på kategoriene i et kodelag (tom for fargeskalaer)
func overlay_names(o: Array) -> PackedStringArray:
	match o[4]:
		"kat:biome": return world.get_biome_names()
		"kat:region": return world.get_region_names()
		"kat:rock": return world.get_rock_names()
	return PackedStringArray()


func _draw_markers() -> void:
	## Startsteder (gule stjerner). M22: ressursene (malm, stein, fiske, vilt) er ukjente til bygda har utforsket.
	var font := ThemeDB.fallback_font
	var n := 1
	for s in world.get_start_sites():
		if village_at(Vector2i(s["x"], s["y"])) != null or world.town_at(s["x"], s["y"], 0) >= 0:   # bygda står der: dens markør vises i stedet
			n += 1
			continue
		var p := Vector2(s["x"] + 0.5, s["y"] + 0.5) * TILE_PX
		markers.draw_circle(p, 9, Color(1, 0.85, 0.1))
		markers.draw_string(font, p + Vector2(10, -6), "%d %s" % [n, s["region"]], HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(1, 0.9, 0.3))
		n += 1


const COL_ROAD := Color(0.80, 0.52, 0.25)
const COL_LANE := Color(0.92, 0.95, 1.0, 0.55)
const TOWN_COLORS := {"harbour town": Color(0.45, 0.70, 1.0), "market village": Color(0.93, 0.86, 0.68), "administrative centre": Color(1.0, 0.45, 0.38), "settlement": Color(0.62, 0.90, 0.50)}


## M62: landeveiene, dampskipsledene (stiplet) og tettstedene med navn
func _draw_towns(font: Font) -> void:
	var k := 1.0 / camera.zoom.x
	for line in _town_lanes:
		for i in range(0, line.size() - 1, 2):
			_towns.draw_line(line[i] * TILE_PX, line[i + 1] * TILE_PX, COL_LANE, 1.5 * k)
	for line in _town_roads:
		var pts := PackedVector2Array()
		for p in line:
			pts.append(p * TILE_PX)
		if pts.size() > 1:
			_towns.draw_polyline(pts, Color(0.15, 0.10, 0.05, 0.6), 4.0 * k)
			_towns.draw_polyline(pts, COL_ROAD, 2.2 * k)
	if not _gap.is_empty() and town_panel.visible:   # M73: traseen som mangler, stiplet
		var line: PackedVector2Array = _gap["route"]
		for i in range(0, line.size() - 1):
			var a := line[i] * TILE_PX
			var b := line[i + 1] * TILE_PX
			for d in 3:
				_towns.draw_line(a.lerp(b, d / 3.0), a.lerp(b, (d + 0.55) / 3.0), Color(1.0, 0.85, 0.35), 3.0 * k)
	for t in _town_list:
		if village_at(Vector2i(t["x"], t["y"])) != null:   # M77: bygda er spillerens
			continue
		var col: Color = TOWN_COLORS.get(t["kind"], Color.WHITE)
		_towns.draw_set_transform(cell_center(Vector2i(t["x"], t["y"])), 0.0, Vector2(k, k))
		var r := 7.0 if t["admin"] else 5.0
		_towns.draw_rect(Rect2(-r - 1.5, -r - 1.5, 2 * r + 3, 2 * r + 3), Color(0, 0, 0, 0.75))
		_towns.draw_rect(Rect2(-r, -r, 2 * r, 2 * r), col)
		var label: String = t["name"]
		var v := others.at_town(int(t["index"]))   # M63: folketallet i de andre bygdene
		if not v.is_empty():
			label += " (%d)" % v["settlement"].get_alive_count() if not v["settlement"].is_game_over() else " (abandoned)"
		if camera.zoom.x >= 0.9:
			_label(font, Vector2(r + 5, 5), label, 13, col.lightened(0.35))
	_towns.draw_set_transform(Vector2.ZERO)


func _make_town_panel() -> void:
	town_panel = PanelContainer.new()
	town_panel.visible = false
	town_panel.custom_minimum_size = Vector2(340, 0)
	town_panel.anchor_left = 1.0
	town_panel.anchor_right = 1.0
	town_panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN   # M73: raden med knapp og antall er bredere enn panelet
	town_panel.offset_left = -348.0
	town_panel.offset_right = -8.0
	town_panel.offset_top = 8.0
	var box := VBoxContainer.new()
	town_panel.add_child(box)
	town_label = Label.new()
	town_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(town_label)
	visit_button = Button.new()   # M63
	visit_button.text = "Visit"
	visit_button.focus_mode = Control.FOCUS_NONE
	visit_button.pressed.connect(func(): visit_village(_shown_town))
	box.add_child(visit_button)
	ask_button = Button.new()   # M72
	ask_button.text = "Ask for help"
	ask_button.focus_mode = Control.FOCUS_NONE
	ask_button.pressed.connect(ask_for_help)
	box.add_child(ask_button)
	road_box = VBoxContainer.new()   # M73
	box.add_child(road_box)
	road_label = Label.new()
	road_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	road_box.add_child(road_label)
	var row := HBoxContainer.new()
	road_box.add_child(row)
	road_button = Button.new()
	road_button.focus_mode = Control.FOCUS_NONE
	road_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	road_button.pressed.connect(toggle_road)
	row.add_child(road_button)
	var people := Label.new()
	people.text = "People:"
	row.add_child(people)
	road_crew = SpinBox.new()
	road_crew.min_value = 2
	road_crew.max_value = 6
	road_crew.value = 4
	road_crew.value_changed.connect(func(_v): _refresh_road())
	row.add_child(road_crew)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(hide_town)
	box.add_child(close)
	$UI.add_child(town_panel)


## M62: hva stedet er, hva det betaler godt for og har mye av
static func town_text(t: Dictionary) -> String:
	if t["kind"] == "settlement":   # M63: grunnlegges sammen med spillerens første bygd
		return "%s – a settlement in %s\nPeople are on their way to this valley and will be here when you have founded your own settlement. You cannot settle here." % [t["name"], t["region"]]
	var lines: Array[String] = ["%s – %s in %s" % [t["name"], t["kind"], t["region"]]]
	lines.append("Pays well for: %s" % ", ".join(t["wants"]).to_lower())
	lines.append("Sells cheaply: %s" % ", ".join(t["makes"]).to_lower())
	lines.append("Services: %s" % ", ".join(t["services"]))
	lines.append("The steamship calls here." if t["port"] else "Reached by road.")
	lines.append("People already live here, so you cannot settle in this valley. Settle nearby and trade with them: build a trading post by the sea, or beside a road inland.")
	return "\n".join(lines)


func show_town(i: int) -> void:
	var v := others.at_town(i)
	town_label.text = town_text(_town_list[i]) if v.is_empty() else OtherVillages.text(v, _home_view.settlement if is_village(_home_view) else null)
	_shown_town = i
	_refresh_ask()
	visit_button.visible = not v.is_empty()
	_gap = {}
	var link := _road_link(i)
	if not link.is_empty() and not link["road"]:
		_gap = world.road_gap(_home_view.cell().x, _home_view.cell().y, i)
	town_panel.visible = true
	_refresh_road()


func hide_town() -> void:
	town_panel.visible = false
	_gap = {}
	_towns.queue_redraw()


## M72: nabobygda i panelet slik bygda som venter kjenner den, {} når de ikke er naboer
func _neighbour() -> Dictionary:
	var v := others.at_town(_shown_town)
	if v.is_empty() or not is_village(_home_view):
		return {}
	for n in _home_view.settlement.get_neighbours():
		if int(n["place"]) == v["settlement"].get_place():
			return n
	return {}


func _refresh_ask() -> void:
	var n := _neighbour()
	ask_button.visible = not n.is_empty()
	if ask_button.visible:
		ask_button.disabled = n["reason"] != ""
		ask_button.tooltip_text = n["reason"] if n["reason"] != "" else "Ask %s for food or firewood. The better they think of you, the more they give. They are %d days away." % [n["name"], n["days"]]


## M72: bygda som venter, ber stedet i panelet om hjelp; svaret kommer ved neste møte
func ask_for_help() -> void:
	var n := _neighbour()
	if n.is_empty() or n["reason"] != "":
		return
	_home_view.settlement.ask_help(int(n["place"]))
	_home_view.settlement.step(1)   # kommandoen gjelder med en gang, så panelet viser det
	_refresh_ask()


## M73: landveien fra bygda som venter til stedet, {} når den ikke finnes
func _road_link(town: int) -> Dictionary:
	if not is_village(_home_view):
		return {}
	for p in _home_view.settlement.get_trade().get("partners", []):
		if int(p["town"]) == town and not p["sea"]:
			return p
	return {}


func _refresh_road() -> void:
	road_box.visible = not _gap.is_empty() and int(_gap["km"]) > 0
	_towns.queue_redraw()
	if not road_box.visible:
		return
	var o: Dictionary = _home_view.settlement.get_road_out()
	var mine: bool = int(o.get("town", -1)) == _shown_town
	var working: bool = mine and int(o["crew"]) > 0
	road_label.text = RoadsOut.status_text(o) if mine else RoadsOut.gap_text(_gap, int(road_crew.value))
	if not o.is_empty() and not mine:
		road_label.text += " The people building the road to %s would stop." % o["name"]
	road_button.text = "Stop the road work" if working else ("Take up the work again" if mine else "Build the road to %s" % _town_list[_shown_town]["name"])
	road_crew.editable = not working


## M73: bestiller veien til stedet i panelet, eller stanser arbeidet
func toggle_road() -> void:
	if _gap.is_empty() or not is_village(_home_view):
		return
	var s: SotsSettlement = _home_view.settlement
	var o: Dictionary = s.get_road_out()
	if int(o.get("town", -1)) == _shown_town and int(o["crew"]) > 0:
		s.stop_road_out()
	else:
		s.order_road_out(world, _home_view.cell().x, _home_view.cell().y, _shown_town, int(road_crew.value))
	s.step(1)   # kommandoen gjelder med en gang, så panelet viser det
	_refresh_road()


## M63: på besøk i en av de andre bygdene. Spillerens bygd venter (men tiden går der også)
func visit_village(town: int) -> void:
	var v := others.at_town(town)
	if v.is_empty() or busy or _valley_view != null:
		return
	town_panel.visible = false
	var view := _make_valley_view(v["valley"], v["name"])
	_valley_view = view
	add_child(view)
	view.visit(v["settlement"], v["name"])
	_set_map_visible(false)


## M63: de andre bygdene grunnlegges når spilleren har grunnlagt sin første; klokka står imens
func _found_others(view: Node) -> void:
	if busy or not others.villages.is_empty() or not others_wanted():
		return
	busy = true
	view.process_mode = Node.PROCESS_MODE_DISABLED
	var o := OtherVillages.new()
	var w := world
	var seed := world_seed
	await BG_TASK.run(self, func(): o.found(w, seed), "The other settlements are being founded")
	busy = false
	if not is_instance_valid(view) or w != world:
		return
	others = o
	others.exchange(_player_settlements())
	if view == _valley_view:
		view.process_mode = Node.PROCESS_MODE_INHERIT
	_towns.queue_redraw()


## M63: kartet har plasser til andre bygder
func others_wanted() -> bool:
	return int(world_options.get("villages", 0)) > 0


func _player_settlements() -> Array:
	return live_villages().map(func(v): return v.settlement)


## M72: spillerens bygder med navn til naboene: den eldste er hjembygda, resten er datterbygder
func _homes() -> Array:
	var list := live_villages()
	var main := main_village()   # M77
	list.sort_custom(func(a, b): return a == main or (b != main and a.settlement.get_tick() > b.settlement.get_tick()))
	var out: Array = []
	for i in list.size():
		var name := "your home settlement" if i == 0 else ("your daughter settlement" if list.size() == 2 else "your daughter settlement no. %d" % i)
		out.append({"settlement": list[i].settlement, "cell": list[i].cell(), "name": name})
	return out


## M62: tettstedet ved punktet (markøren på skjermen, eller dalen rundt), -1 = ingen
func town_at_point(world_pos: Vector2, cell: Vector2i) -> int:
	for t in _town_list:
		if world_pos.distance_to(cell_center(Vector2i(t["x"], t["y"]))) <= 9.0 / camera.zoom.x:
			return int(t["index"])
	return world.town_at(cell.x, cell.y, 1)


## Bygdene: lagrede (grå ring) og den som venter (oransje hus med ring). Fast størrelse på skjermen: hver markør
## tegnes i skjermpiksler med en skalert transform rundt rutas midte.
func _draw_settlement_markers(font: Font) -> void:
	var k := 1.0 / camera.zoom.x
	var home := home_cell()
	for site in _saved_sites:
		if village_at(site["cell"]) != null:
			continue
		_towns.draw_set_transform(cell_center(site["cell"]), 0.0, Vector2(k, k))
		_towns.draw_arc(Vector2.ZERO, MARKER_PX, 0, TAU, 24, Color(0.85, 0.85, 0.85), 3.0)
		_label(font, Vector2(MARKER_PX + 4, 5), "Saved: %s" % site["info"]["name"], 16, Color(0.9, 0.9, 0.9))
	for v in live_villages():   # M38: alle bygdene; den du kom fra, heter «Din bygd»
		var r := MARKER_PX
		_towns.draw_set_transform(cell_center(v.cell()), 0.0, Vector2(k, k))
		_towns.draw_circle(Vector2.ZERO, r * 1.3, Color(0, 0, 0, 0.5))
		_towns.draw_colored_polygon(PackedVector2Array([Vector2(-0.7, 0.6) * r, Vector2(0.7, 0.6) * r,
			Vector2(0.7, -0.1) * r, Vector2(0, -0.8) * r, Vector2(-0.7, -0.1) * r]), Color(1.0, 0.55, 0.15))
		_towns.draw_arc(Vector2.ZERO, r * 1.3, 0, TAU, 32, Color(1.0, 0.75, 0.3), 3.0)
		var name := "Your settlement" if v.cell() == home else "Settlement"
		var at := Vector2(r * 1.5, 7) if v.cell() == home else Vector2(-r, r * 1.3 + 22)   # de andre under markøren
		_label(font, at, "%s (%d)" % [name, v.settlement.get_alive_count()], 20, Color(1.0, 0.8, 0.4))
	_towns.draw_set_transform(Vector2.ZERO)


## Tekst med mørk kant, så den kan leses på alle bakgrunner
func _label(font: Font, pos: Vector2, text: String, size: int, color: Color) -> void:
	_towns.draw_string_outline(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, size, 4, Color(0, 0, 0, 0.85))
	_towns.draw_string(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, size, color)


func cell_center(cell: Vector2i) -> Vector2:
	return (Vector2(cell) + Vector2(0.5, 0.5)) * TILE_PX


## Bygda som venter, eller (-1, -1)
func home_cell() -> Vector2i:
	return _home_view.cell() if _home_view != null else Vector2i(-1, -1)


## M38: dalvisning med en bygd i live
func is_village(v: Node) -> bool:
	return v != null and is_instance_valid(v) and v.settlement != null and v.foreign == ""


## M38: alle bygdene i live
func live_villages() -> Array[Node]:
	var out: Array[Node] = []
	for v in _villages:
		if is_village(v) and not v.is_queued_for_deletion():
			out.append(v)
	return out


## M38: bygda i dalen med midtrute cell, eller null
func village_at(cell: Vector2i) -> Node:
	for v in live_villages():
		if v.cell() == cell:
			return v
	return null


func _register_village(v: Node) -> void:
	if not v in _villages:
		_villages.append(v)
	if not v.has_meta("village"):
		v.set_meta("village", true)
		v.ticked.connect(_on_ticked.bind(v))
	v.save_extras = _village_saves
	_towns.queue_redraw()
	if live_villages().size() <= 1 and _loading == 0 and others.villages.is_empty() and others_wanted():
		_found_others.call_deferred(v)   # M63


## M38: de andre bygdene går i takt med den som vises; skipet seiler hver ship_every_days-te dag
func _on_ticked(n: int, src: Node) -> void:
	for v in live_villages():
		if v != src:
			v.background_step(n)
	others.step(n, src.settlement if src.foreign != "" else null)   # M63
	if not is_village(src):
		src = _home_view   # på besøk i en annen bygd: bygda som venter, bestemmer takten
	if not is_village(src):
		return
	var day: int = src.settlement.get_tick() / RoadsOut.DAY_TICKS
	if day != _road_day:   # M73
		_road_day = day
		_update_roads()
	others.tick(src.settlement.get_tick(), _player_settlements(), _valley_view.settlement if _valley_view != null else null, _homes())
	while not others.news.is_empty():
		src.add_news(others.news.pop_front())
	var per := maxi(1, int(src.settlement.get_ship_every_days() * 24000.0 / 365.0))
	var period: int = src.settlement.get_tick() / per
	if period != _ship_period:
		if _ship_period >= 0:
			sail()
		_ship_period = period
	# M73: lasten til neste skip bestemmes åtte dager før det går, så folk rekker å bære den til naustet
	var ahead := int(src.settlement.get_ship_plan_days() * 24000.0 / 365.0)
	if period != _ship_planned and src.settlement.get_tick() % per >= per - ahead:
		_ship_planned = period
		plan_ships()


## M38: skipet går mellom hvert par bygder med naust (begge veier)
func sail() -> int:
	var moved := 0
	var ports := _ports()
	for i in ports.size():
		for j in range(i + 1, ports.size()):
			moved += ports[i].settlement.ship_to(ports[j].settlement)
			moved += ports[j].settlement.ship_to(ports[i].settlement)
	return moved


func _ports() -> Array[Node]:
	var out: Array[Node] = []
	for v in live_villages():
		if v.settlement.has_harbour() and not v.settlement.is_game_over():
			out.append(v)
	return out


func plan_ships() -> void:
	var ports := _ports()
	for a in ports:
		for b in ports:
			if a != b:
				a.settlement.plan_ship(b.settlement)


## M38: lagringen tar med de andre bygdene
func _village_saves(except: Node) -> Array:
	var out := []
	for v in live_villages():
		if v == except:
			continue
		var i: Dictionary = v.valley.get_info()
		out.append({"valley_x": i["cx"], "valley_y": i["cy"], "settlement": v.settlement.save_state(), "log": v.saved_log()})
	out.append_array(others.saves())   # M63
	return out


## M38: viser dalvisningen v; prev (den som vistes) parkeres om den er en bygd, ellers lukkes den
func _activate(v: Node, prev: Node = null) -> void:
	if v == main_village():
		_set_family_leaving("")   # M77: de ble likevel
	if prev != null and prev != v:
		if is_village(prev):
			prev.set_active(false)
			_home_view = prev
		else:
			prev.queue_free()
	if _home_view == v:
		_home_view = null
	_valley_view = v
	_home_button.visible = _home_view != null
	_set_map_visible(false)
	v.set_active(true)
	v.set_home_dir(dir_text(v.cell(), _home_view.cell()) if _home_view != null else "")
	markers.queue_redraw()


## M37: dalen ved siden av bygda som utforskeren har vært i
func neighbour_explored(cell: Vector2i) -> bool:
	if _home_view == null or _home_view.settlement == null:
		return false
	var d: Vector2i = cell - _home_view.cell()
	if d.x % 3 != 0 or d.y % 3 != 0:
		return false
	var k: int = _home_view.NEIGHBOUR_DIRS.find(d / 3)
	return k >= 0 and (int(_home_view.settlement.get_neighbours_explored()) >> k) & 1 == 1


## Treffer verdenspunktet en markør? Radius 1,5 × markøren på skjermen, men minst ruta selv.
func _near(world_pos: Vector2, cell: Vector2i) -> bool:
	var r := maxf(MARKER_PX * 1.5 / camera.zoom.x, TILE_PX * 0.75)
	return world_pos.distance_to(cell_center(cell)) <= r


## Lagringer for kontinentet som vises nå (samme seed og valg), én per rute (nyeste)
func _refresh_saved_sites() -> void:
	_saved_sites.clear()
	var seen := {}
	for e in SaveGame.list():
		if int(e.get("seed", -1)) != world_seed or e.get("options", {}) != world_options:
			continue
		var cell := Vector2i(int(e["valley_x"]), int(e["valley_y"]))
		if seen.has(cell):
			continue
		seen[cell] = true
		_saved_sites.append({"cell": cell, "info": e})


## Åpner bygda som venter
func return_home() -> void:
	if _home_view == null:
		return
	_activate(_home_view)


## Fra dalen til kartet med bygda i live: kartet sentreres på bygda
func _park_valley() -> void:
	if _valley_view == null:
		return
	if _home_view != null and _home_view != _valley_view and not is_village(_home_view):
		_home_view.queue_free()
	_home_view = _valley_view
	_valley_view = null
	_home_view.set_active(false)
	_home_button.visible = true
	_refresh_saved_sites()
	_set_map_visible(true)
	camera.make_current()
	camera.position = cell_center(_home_view.cell())
	hover.text = ""
	markers.queue_redraw()
	_towns.queue_redraw()


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP and event.pressed:
			_zoom(1.15, event.position)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN and event.pressed:
			_zoom(1.0 / 1.15, event.position)
		elif event.button_index in [MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			_dragging = event.pressed
		elif event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
			click_map(get_global_mouse_position())
	elif event is InputEventMouseMotion:
		if _dragging:
			camera.position -= event.relative / camera.zoom
		_show_hover()
	elif event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_ESCAPE:
		if _home_view != null:   # bygda som venter, lagres før hovedmenyen
			_home_view.save_now(autosave_path)
		get_tree().change_scene_to_file(MAIN_MENU)


## Velger grunnform og øygruppe i menyene etter lagrede valg
## Åpner en lagret bygd: info er en rad fra SaveGame.list() eller SaveGame.read(). Lager kontinentet på nytt
## om seed eller valg er andre enn nå. Den nye bygda lastes før den gamle lukkes: går det galt, fortsetter
## den gamle (eller kartet) og feilen vises der. false om lagringen ikke kan leses eller lastes.
func open_saved(info: Dictionary) -> bool:
	var data := info if info.has("settlement") else SaveGame.read(info.get("path", ""))
	if data.is_empty():
		_report_load_error("the save cannot be read")
		return false
	var old_seed := world_seed
	var old_options := world_options
	var had_world := world.is_generated()
	var regenerated := false
	var old_others := others   # M63
	if not world.is_generated() or world_seed != int(data["seed"]) or world_options != data["options"]:
		generate_world(int(data["seed"]), data["options"])
		regenerated = true
	var old_extra: Array = world.get_extra_towns()   # M77: bygdene spilleren hadde forlatt
	world.set_extra_towns(data.get("extra_towns", []))
	var old_built: PackedInt32Array = world.get_built_roads()   # M73: veiene bygdene hadde bygd
	world.set_built_roads(data.get("built_roads", PackedInt32Array()))
	_town_roads = world.get_roads()
	var view := _make_valley_view(_valley(int(data["valley_x"]), int(data["valley_y"])))
	add_child(view)
	_loading += 1
	var ok: bool = view.load_settlement(data["settlement"])
	_loading -= 1
	if not ok:
		var err: String = view.last_load_error
		remove_child(view)
		view.queue_free()
		if regenerated and had_world:
			generate_world(old_seed, old_options)
			others = old_others
		if not regenerated or not had_world:
			world.set_built_roads(old_built)
			world.set_extra_towns(old_extra)
		_town_roads = world.get_roads()
		if _valley_view != null:
			_valley_view.camera.make_current()
		else:
			camera.make_current()
		_report_load_error(err)
		return false
	if data.has("log"):   # v1.15
		view.restore_log(data["log"])
	for v in _villages:   # M38: bygdene som gikk, lukkes
		if v != view and is_instance_valid(v):
			v.queue_free()
	_villages.clear()
	_villages.append(view)
	family = FamilyStory.from_dict(data.get("family", {}))   # M77
	_set_family_leaving("")
	_town_list = world.get_towns()
	if _valley_view != null and is_instance_valid(_valley_view) and _valley_view != view:
		_valley_view.queue_free()
	if _home_view != null and is_instance_valid(_home_view):
		_home_view.queue_free()
	_home_view = null
	_home_button.visible = false
	_valley_view = view
	view.set_home_dir("")   # bygda som ventet, er lukket
	var valleys := _valley_cache.duplicate()   # M63: dalene gjenbrukes, og de gamle bygdene slippes før de nye lastes (minnet)
	if not regenerated:
		for q in others.villages:
			valleys[q["cell"]] = q["valley"]
	old_others = null
	others = OtherVillages.new()
	var lost := others.load_saves(world, data.get("villages", []), valleys)
	valleys.clear()
	if lost > 0:
		view.status.text = "%d of the other settlements could not be loaded." % lost
	for e in data.get("villages", []):   # M38: de andre bygdene, parkert
		if e.has("town"):
			continue
		var w := _make_valley_view(_valley(int(e["valley_x"]), int(e["valley_y"])))
		add_child(w)
		if w.load_settlement(e["settlement"]):
			if e.has("log"):   # v1.15
				w.restore_log(e["log"])
			w.set_active(false)
		else:
			w.queue_free()
	_valley_cache.clear()
	_road_day = -1
	RoadsOut.refresh(world, _road_sites())   # M73
	others.exchange(_player_settlements())
	view.camera.make_current()
	_set_map_visible(false)
	return true


## Feilen vises i bygda som går, ellers nederst i kartet
func _report_load_error(err: String) -> void:
	load_error = err
	var text := "Could not load the settlement: %s." % err
	if _valley_view != null:
		_valley_view.status.text = text
		_valley_view.pause_note.text = text
	else:
		hover.text = text


## Venstreklikk på kartet: bygda som venter, en lagret bygd, eller en ny dal (spør først om en bygd venter)
func click_map(world_pos: Vector2) -> void:
	if _valley_view != null or not world.is_generated():
		return
	for v in live_villages():   # M38: alle bygdene
		if _near(world_pos, v.cell()):
			_activate(v)
			return
	for site in _saved_sites:
		if _near(world_pos, site["cell"]):
			_ask_or_do(Vector2i(-1, -1), site["info"])
			return
	var p := world_pos / TILE_PX
	var cell := Vector2i(int(p.x), int(p.y))
	if cell.x < 0 or cell.y < 0 or cell.x >= world.get_width() or cell.y >= world.get_height():
		return
	var town := town_at_point(world_pos, cell)   # M62: der bor det folk fra før
	if town >= 0:
		show_town(town)
		return
	if world.get_value("land", cell.x, cell.y) < 0.5:
		return
	town_panel.visible = false
	_ask_or_do(cell, {})


## Åpner en ny dal (cell) eller en lagring (saved); venter en bygd, spørres det først
func _ask_or_do(cell: Vector2i, saved: Dictionary) -> void:
	if busy:
		return
	_pending_cell = cell
	_pending_saved = saved
	_pending_action = Callable()
	if saved.is_empty() and cell.x >= 0:   # M38: en ny dal – bygdene venter (sjøveien til en datterbygd)
		open_cell_bg(cell)
		return
	if _home_view != null:
		_leave_dialog.dialog_text = LEAVE_TEXT
		_leave_dialog.popup_centered()
	else:
		_on_leave_confirmed()


func _on_leave_confirmed() -> void:
	_abandon_home()
	if _pending_action.is_valid():
		var action := _pending_action
		_pending_action = Callable()
		action.call()
		return
	var cell := _pending_cell
	var saved := _pending_saved
	_pending_cell = Vector2i(-1, -1)
	_pending_saved = {}
	if not saved.is_empty():
		open_saved_bg(saved)
	elif cell.x >= 0:
		open_cell_bg(cell)


## Bygda som venter, lagres (autolagring) og lukkes
func _abandon_home() -> void:
	if _home_view == null:
		return
	_home_view.save_now(autosave_path)   # M38: med de andre bygdene
	for v in live_villages():
		if v != _valley_view:
			v.queue_free()
	_villages.clear()
	family = FamilyStory.new()   # M77: en ny bygd er en ny slekt
	_set_family_leaving("")
	if _home_view != null and is_instance_valid(_home_view):
		_home_view.queue_free()
	_home_view = null
	_home_button.visible = false


## M20: om dalen med midtrute cell finnes (innenfor kartet og minst én landrute i 3×3)
func neighbour_ok(cell: Vector2i) -> bool:
	if world.town_at(cell.x, cell.y, 1) >= 0:   # M62: tettstedets dal
		return false
	for dy in range(-1, 2):
		for dx in range(-1, 2):
			var x := cell.x + dx
			var y := cell.y + dy
			if x < 0 or y < 0 or x >= world.get_width() or y >= world.get_height():
				continue
			if world.get_value("land", x, y) >= 0.5:
				return true
	return false


## M20: «vest», «nordøst» … fra kontinentruta from til to
static func dir_text(from: Vector2i, to: Vector2i) -> String:
	var d := to - from
	var ns := "north" if d.y < 0 else ("south" if d.y > 0 else "")
	var ew := "west" if d.x < 0 else ("east" if d.x > 0 else "")
	return ns + ew if ns + ew != "" else "here"


## M20: åpner nabodalen i retning dir fra dalen som vises. cam er kameraets posisjon der; i nabodalen
## fortsetter kameraet fra samme sted over kanten. En levende bygd venter; en dal uten bygd lukkes.
func open_neighbour(dir: Vector2i, cam: Vector2) -> void:
	var from: Node = _valley_view
	if from == null:
		return
	var cell: Vector2i = from.cell() + dir * 3
	if not neighbour_ok(cell):
		return
	var size := Vector2(from.valley.get_width(), from.valley.get_height())
	var start := (cam - Vector2(dir) * size).clamp(Vector2.ZERO, size)
	var zoom: Vector2 = from.camera.zoom
	if is_village(from) and not from.settlement.is_game_over():
		_home_view = from
		from.set_active(false)
		_home_button.visible = true
	else:
		from.queue_free()
	_valley_view = null
	var target := village_at(cell)   # M38: bygd i dalen
	if target != null:
		_activate(target)
		_valley_view.camera.position = start
		_valley_view.camera.zoom = zoom
		_valley_view._update_object_detail()
		return
	var view := _make_valley_view(_valley(cell.x, cell.y))
	view.start_camera = start
	view.start_zoom = zoom
	view.neighbour_known = neighbour_explored(cell)   # M37
	_valley_view = view
	add_child(view)


## M20: fra en nabodal tilbake til bygda som venter
func _visit_home() -> void:
	if _home_view == null:
		return
	_activate(_home_view, _valley_view)   # M38: en bygd parkeres, en tom dal lukkes


## M20: «Bosett» i en nabodal mens bygda venter: spør, lagre og forlat bygda, og grunnlegg den nye
func _ask_settle(tile: Vector2i) -> void:
	var view: Node = _valley_view
	var mother: Node = _home_view
	var reason := ""
	if family_leaving != "" and is_village(mother) and mother == main_village():   # M77
		reason = _family_reach(mother, view)
		if reason != "":
			view.status.text = "The family cannot settle here: %s." % reason
			return
		_daughter_action = func(): _settle_family(tile, mother, view)
		_daughter_dialog.title = "The family moves on"
		_daughter_dialog.dialog_text = FAMILY_TEXT % mother.settlement.get_family_movers(family_line())
		_daughter_dialog.popup_centered()
		return
	if is_village(mother):   # M38: datterbygd
		reason = mother.settlement.get_daughter_reason(neighbour_explored(view.cell()), view.has_sea())
		if reason == "":
			_daughter_action = func():
				if view.found_daughter_at(tile, mother.settlement):
					view.set_home_dir(dir_text(view.cell(), mother.cell()))
			_daughter_dialog.title = "Daughter settlement"
			_daughter_dialog.dialog_text = DAUGHTER_TEXT % dir_text(view.cell(), mother.cell())
			_daughter_dialog.popup_centered()
			return
	_pending_action = func():
		view.set_home_dir("")
		view.settle_at(tile)
	_leave_dialog.dialog_text = SETTLE_TEXT + ("\n\nA daughter settlement is not possible: %s." % reason if reason != "" else "")
	_leave_dialog.popup_centered()


func open_cell(cell: Vector2i) -> void:
	var x := cell.x
	var y := cell.y
	hover.text = "Making the valley map for (%d, %d) …" % [x, y]
	var t0 := Time.get_ticks_msec()
	var v: SotsValley = _valley(x, y)
	print("Valley map (%d, %d) made in %d ms" % [x, y, Time.get_ticks_msec() - t0])
	_show_valley(v)


func _show_valley(v: SotsValley) -> void:
	_valley_view = _make_valley_view(v)
	_set_map_visible(false)
	add_child(_valley_view)


func _make_valley_view(v: SotsValley, foreign := "") -> Node:
	var view := VALLEY_SCENE.instantiate()
	view.setup(v)
	view.foreign = foreign   # M63
	view.family_host = self   # M77
	view.world_meta = {"seed": world_seed, "options": world_options, "world": world}
	view.road_gap = func(town: int) -> Dictionary: return world.road_gap(view.cell().x, view.cell().y, town)   # M73
	if live_villages().is_empty() and _home_view == null:   # M46: scenariet gjelder bare den første bygda
		view.scenario = scenario
		view.ending = ending
	view.closed.connect(_close_valley)
	view.to_map.connect(_park_valley)
	view.town_requested.connect(func(town: int):   # M73: «Build the road to …» i handelsvinduet
		view.leave_to_map()
		if _valley_view == null and _home_view == view:
			show_town(town)
			camera.position = cell_center(Vector2i(_town_list[town]["x"], _town_list[town]["y"])))
	view.to_main_menu.connect(func(): get_tree().change_scene_to_file(MAIN_MENU))
	view.load_requested.connect(func(info): open_saved_bg.call_deferred(info))
	var c: Vector2i = Vector2i(v.get_info()["cx"], v.get_info()["cy"])   # M20: nabodaler og veien hjem
	view.place = c.y * world.get_width() + c.x
	for d in [Vector2i(0, -1), Vector2i(0, 1), Vector2i(-1, 0), Vector2i(1, 0)]:
		if neighbour_ok(c + d * 3):
			view.neighbours.append(d)
	view.home_dir = dir_text(c, home_cell()) if _home_view != null else ""
	view.to_neighbour.connect(open_neighbour_bg)
	view.home_requested.connect(_visit_home)
	view.settle_requested.connect(_ask_settle)
	if foreign == "":
		view.settled.connect(_register_village.bind(view))   # M38
	else:   # M63: tiden går i alle bygdene, og lagringen gjelder spillerens egne
		view.ticked.connect(_on_ticked.bind(view))
		view.foreign_save = func(path: String) -> String: return _home_view.save_now(path) if is_village(_home_view) else ""
	return view


# ---- M77: slektens vei videre ---------------------------------------------------------------------------------

## Hovedbygda: der slekta bor nå (den eldste før slekta har flyttet)
func main_village() -> Node:
	var best: Node = null
	for v in live_villages():
		if family.home >= 0 and v.settlement.get_place() == family.home:
			return v
		if best == null or v.settlement.get_tick() > best.settlement.get_tick():
			best = v
	return best


## Stedet slekta kjennes på
func family_line() -> int:
	if family.line >= 0:
		return family.line
	var main := main_village()
	return main.settlement.get_place() if main != null else -1


## Levende av slekta på hele kontinentet
func family_living() -> int:
	var line := family_line()
	var n := 0
	for s in _player_settlements() + others.villages.map(func(v): return v["settlement"]):
		n += int(s.get_family(line)["alive"])
	return n


## Hvor slekta kan fortsette, sett fra hovedbygda: [{kind, text, view / town}]
func family_options(from: Node) -> Array:
	var out: Array = []
	if not is_village(from) or from != main_village():
		return out
	var line := family_line()
	for v in live_villages():
		var f: Dictionary = v.settlement.get_family(line)
		if v != from and int(f["alive"]) > 0:
			out.append({"kind": "daughter", "view": v, "text": "To the daughter settlement in the %s (%d people, %d of the family)" % [dir_text(from.cell(), v.cell()), v.settlement.get_alive_count(), f["alive"]]})
	for v in others.villages:
		var f: Dictionary = v["settlement"].get_family(line)
		if int(f["alive"]) > 0:
			out.append({"kind": "neighbour", "town": v["town"], "text": "Take charge of %s (%d people, %d of the family)" % [v["name"], v["settlement"].get_alive_count(), f["alive"]]})
	var movers: int = from.settlement.get_family_movers(line)
	if movers > 0:
		out.append({"kind": "valley", "text": "To a new valley (%d people set out)" % movers})
	return out


## Spilleren har valgt. reason: slutten som kom, eller «leaving»
func carry_on(from: Node, option: Dictionary, reason: String) -> bool:
	if busy or not is_village(from) or from != main_village():
		return false
	match option["kind"]:
		"daughter":
			var to: Node = option["view"]
			if not is_village(to):
				return false
			_new_chapter(from, to, "daughter", reason)
		"neighbour":
			var v := others.at_town(option["town"])
			if v.is_empty():
				return false
			others.exchange(_player_settlements())   # handelen som ikke er gjort opp ennå
			others.villages.erase(v)
			var view := _make_valley_view(v["valley"])
			add_child(view)
			_loading += 1
			view.take_over(v["settlement"])
			_loading -= 1
			_new_chapter(from, view, "neighbour", reason, v["name"])
		"valley":
			if from != _valley_view:
				return false
			_park_valley()
			_set_family_leaving(reason)
	return true


func _set_family_leaving(reason: String) -> void:
	family_leaving = reason
	if family_hint != null:
		family_hint.visible = reason != ""


## Kan slekta komme fram til dalen? "" = ja
func _family_reach(from: Node, to: Node) -> String:
	if from.settlement.has_harbour() and to.has_sea():
		return ""
	if land_way(from.cell(), to.cell(), FAMILY_REACH):
		return ""
	return "it is too far over land, and the sea route needs a boathouse or a quay in the settlement and a valley by the sea"


## Er det land hele veien mellom dalene, uten å gå lenger enn reach ruter?
func land_way(a: Vector2i, b: Vector2i, reach: int) -> bool:
	var dist := {}
	var queue: Array[Vector2i] = []
	for dy in range(-1, 2):
		for dx in range(-1, 2):
			var c := a + Vector2i(dx, dy)
			if _is_land(c):
				dist[c] = 0
				queue.append(c)
	var at := 0
	while at < queue.size():
		var c := queue[at]
		at += 1
		if maxi(absi(c.x - b.x), absi(c.y - b.y)) <= 1:
			return true
		if dist[c] >= reach:
			continue
		for d in [Vector2i.UP, Vector2i.DOWN, Vector2i.LEFT, Vector2i.RIGHT]:
			if not dist.has(c + d) and _is_land(c + d):
				dist[c + d] = dist[c] + 1
				queue.append(c + d)
	return false


func _is_land(c: Vector2i) -> bool:
	return c.x >= 0 and c.y >= 0 and c.x < world.get_width() and c.y < world.get_height() and world.get_value("land", c.x, c.y) >= 0.5


## Husstanden som brøt opp, slår seg ned
func _settle_family(tile: Vector2i, mother: Node, view: Node) -> bool:
	var reason := family_leaving
	if reason == "" or not view.found_daughter_at(tile, mother.settlement, family_line()):
		return false
	_new_chapter(mother, view, "valley", reason)
	return true


## Bygda from overlates til en styrer, og to blir hovedbygda. Tiden går videre i begge
func _new_chapter(from: Node, to: Node, how: String, reason: String, to_name := "") -> void:
	var line := family_line()
	var mode: String = from.settlement.get_ending()["mode"]
	var cell: Vector2i = from.cell()
	var place: int = from.settlement.get_place()
	var chapter := FamilyStory.record(from.settlement, from.valley.get_info().get("region", ""), reason)
	var town := world.add_village(cell.x, cell.y, family.home_name)
	_town_list = world.get_towns()
	chapter["name"] = _town_list[town]["name"]
	chapter["how"] = how
	chapter["to"] = to_name
	chapter["head"] = to.settlement.get_family(line)["head"]
	from.settlement.hand_over(to.settlement.get_place(), to_name if to_name != "" else "a new valley" if how == "valley" else "the daughter settlement")
	others.adopt(_town_list[town], from.valley, from.settlement)
	_villages.erase(from)
	if _home_view == from:
		_home_view = null
	if _valley_view == from:
		_valley_view = null
	from.set_active(false)
	from.queue_free()
	family.chapters.append(chapter)
	family.line = line
	family.home = to.settlement.get_place()
	family.home_name = to_name
	to.settlement.begin_chapter(PeopleData.load_all(), line, mode, place, chapter["name"])
	_set_family_leaving("")
	RoadsOut.refresh(world, _road_sites())
	for t in _town_list:   # en bygd spilleren har, er ikke lenger et handelssted for de andre
		if t["kind"] == "settlement" and others.at_town(int(t["index"])).is_empty():
			for e in _road_sites():
				e["settlement"].set_village_market(int(t["index"]), null)
	others.exchange(_player_settlements())
	_activate(to)
	to.chapter_begun()
	_towns.queue_redraw()


## Til hodet på lagringsfila
func save_head() -> Dictionary:
	return {"family": family.to_dict(), "extra_towns": world.get_extra_towns()}


func _close_valley() -> void:
	if _valley_view == null:
		return
	_valley_view.queue_free()
	_valley_view = null
	_set_map_visible(true)
	camera.make_current()


func _set_map_visible(on: bool) -> void:
	if not on:
		save_map_view()
	terrain.visible = on
	overlay.visible = on and overlay_pick.selected > 0
	markers.visible = on and show_markers.button_pressed
	_towns.visible = on
	_towns.queue_redraw()
	$UI.visible = on
	set_process_unhandled_input(on)
	set_process(on)


func _process(delta: float) -> void:
	var dir := Vector2(
		Input.get_axis("ui_left", "ui_right") + float(Input.is_key_pressed(KEY_D)) - float(Input.is_key_pressed(KEY_A)),
		Input.get_axis("ui_up", "ui_down") + float(Input.is_key_pressed(KEY_S)) - float(Input.is_key_pressed(KEY_W)))
	if dir != Vector2.ZERO:
		camera.position += dir.normalized() * 800.0 * delta / camera.zoom.x


func _zoom(factor: float, screen_pos: Vector2) -> void:
	var before := get_global_mouse_position()
	camera.zoom = (camera.zoom * factor).clamp(Vector2(0.2, 0.2), Vector2(12, 12))
	var after := get_global_mouse_position()
	camera.position += before - after
	_towns.queue_redraw()   # bygdemarkørene har fast størrelse på skjermen


func _show_hover() -> void:
	if not world or not world.is_generated():
		return
	var p := get_global_mouse_position() / TILE_PX
	var x := int(p.x)
	var y := int(p.y)
	if x < 0 or y < 0 or x >= world.get_width() or y >= world.get_height():
		hover.text = ""
		return
	var town := town_at_point(get_global_mouse_position(), Vector2i(x, y))   # M62
	if town >= 0:
		hover.text = "%s – %s. Click to see more." % [_town_list[town]["name"], _town_list[town]["kind"]]
		return
	if world.get_value("ocean", x, y) > 0.5:
		hover.text = "(%d, %d)  sea, depth %.0f m" % [x, y, world.get_value("depth", x, y) * 2000.0]
		return
	var biome: String = world.get_biome_names()[int(world.get_value("biome", x, y))]
	var region: String = world.get_region_names()[int(world.get_value("region", x, y))]
	var rock: String = world.get_rock_names()[int(world.get_value("geology", x, y))]
	hover.text = "(%d, %d)  %s, %s, %s   %.0f m   fertility %.2f   forest %.2f   precipitation %.2f   winter %.1f °C   summer %.1f °C   growing season %.0f d   snow %.2f%s%s" % [
		x, y, region, biome, rock, world.get_value("elev_m", x, y), world.get_value("fertility", x, y),
		world.get_value("forest_density", x, y), world.get_value("precip", x, y),
		world.get_value("t_winter", x, y), world.get_value("t_summer", x, y),
		world.get_value("grow_days", x, y), world.get_value("snow", x, y),
		"   lake" if world.get_value("lakes", x, y) > 0.5 else "",
		"   beyond the border" if world.get_value("playable", x, y) < 0.5 else ""]
