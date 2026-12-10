extends Node2D
## Kartvisning for kontinentgeneratoren (milepæl M1).
## Panorer med høyre/midtre museknapp eller WASD, zoom med musehjulet.
## Venstreklikk på land åpner dalkartet (M2) for ruta.
## M7: åpnes fra hovedmenyen; open_saved laster en lagret bygd (kontinentet lages på nytt fra seed og valg).
## Esc går tilbake til hovedmenyen.
## Bygda på kartet: går man fra dalen til kartet, holdes bygda i live (skjult og stoppet). Den og lagrede bygder
## for samme kontinent vises med markør, og et klikk nær markøren (eller knappen «Tilbake til bygda») åpner dem.
## M20: fra kanten av en dal åpnes nabodalen (3 kontinentruter bort); en levende bygd venter imens.

const TILE_PX := 4  # skjermpiksler per rute ved zoom 1

# Overlegg: [visningsnavn, lag, lo, hi]
const OVERLAYS := [
	["Ingen", "", 0.0, 1.0],
	["Høyde (moh)", "elev_m", 0.0, 2000.0],
	["Helning", "slope", 0.0, 0.8],
	["Nedbør", "precip", 0.0, 1.0],
	["Vintertemperatur", "t_winter", -20.0, 5.0],
	["Sommertemperatur", "t_summer", 0.0, 18.0],
	["Vekstsesong (dager)", "grow_days", 0.0, 200.0],
	["Snømengde", "snow", 0.0, 1.0],
	["Kystklima", "maritime", 0.0, 1.0],
	["Vannføring", "flow", 0.0, 2000.0],
	["Fruktbarhet", "fertility", 0.0, 1.0],
	["Dyrkbarhet", "farmable", 0.0, 1.0],
	["Skogtetthet", "forest_density", 0.0, 1.0],
	["Stein", "stone", 0.0, 1.0],
	["Myrmalm (jern)", "ore_iron", 0.0, 1.0],
	["Kobber", "ore_copper", 0.0, 1.0],
	["Kleberstein", "ore_soapstone", 0.0, 1.0],
	["Skifer", "ore_slate", 0.0, 1.0],
	["Kalk", "ore_lime", 0.0, 1.0],
	["Fiske (alt)", "fish", 0.0, 1.0],
	["Skrei", "fish_skrei", 0.0, 1.0],
	["Laks", "salmon", 0.0, 0.5],
	["Rein", "reindeer", 0.0, 1.0],
	["Elg", "elk", 0.0, 1.0],
	["Vannkraft", "hydro", 0.0, 1.0],
	["Regioner", "region", 0.0, 4.0],
	["Bergart", "geology", 0.0, 5.0],
	["Fjordgraving", "fjord_carve", 0.0, 0.5],
	["Spillbart område", "playable", 0.0, 1.0],
]

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const MAIN_MENU := "res://scenes/main_menu.tscn"

var world: SotsWorld
var world_seed := -1               # seed og valg fra siste generering (lagres med bygda)
var world_options := {}
var pending_load := {}             # settes av hovedmenyen før scenen legges inn: lagring som åpnes straks
var load_ok := false               # om pending_load ble åpnet (hovedmenyen sjekker etter add_child)
var load_error := ""
var _dragging := false
var _valley_view: Node = null
var _home_view: Node = null        # bygda som venter mens kartet vises (skjult), eller null
var _saved_sites: Array[Dictionary] = []   # lagrede bygder for dette kontinentet: {cell, info}, nyeste først
var _home_button: Button
var _towns: Node2D                 # bygdemarkørene (alltid synlige på kartet, uavhengig av «Vis markører»)
var _leave_dialog: ConfirmationDialog
var _pending_cell := Vector2i(-1, -1)
var _pending_saved := {}
var _pending_action := Callable()   # M20: handling som venter på svar i _leave_dialog
const LEAVE_TEXT := "Bygda lagres (autolagring) og lukkes før den nye dalen åpnes."
const SETTLE_TEXT := "Bygda lagres (autolagring) og forlates før den nye bygda grunnlegges."
var autosave_path := SaveGame.DIR + SaveGame.AUTOSAVE   # testene bruker en egen fil
const MARKER_PX := 14.0            # markørens radius på skjermen; klikk innenfor 1,5 × treffer

@onready var terrain: Sprite2D = $Terrain
@onready var overlay: Sprite2D = $Overlay
@onready var camera: Camera2D = $Camera
@onready var seed_box: SpinBox = $UI/Panel/VBox/SeedRow/Seed
@onready var shape_pick: OptionButton = $UI/Panel/VBox/Shape
@onready var lofoten_pick: OptionButton = $UI/Panel/VBox/Lofoten
@onready var overlay_pick: OptionButton = $UI/Panel/VBox/OverlayPick
@onready var info: Label = $UI/Panel/VBox/Info
@onready var hover: Label = $UI/Hover
@onready var markers: Node2D = $Markers
@onready var show_markers: CheckBox = $UI/Panel/VBox/ShowMarkers


func _ready() -> void:
	world = SotsWorld.new()
	shape_pick.add_item("Grunnform: fra seed")
	for s in world.get_shape_names():
		shape_pick.add_item(s)
	lofoten_pick.add_item("Øygruppe: fra seed")
	lofoten_pick.add_item("Øygruppe: ja")
	lofoten_pick.add_item("Øygruppe: nei")
	for o in OVERLAYS:
		overlay_pick.add_item(o[0])
	$UI/Panel/VBox/Generate.pressed.connect(_generate)
	$UI/Panel/VBox/SeedRow/Random.pressed.connect(func():
		seed_box.value = randi() % 1000000
		_generate())
	overlay_pick.item_selected.connect(func(_i): _update_overlay())
	show_markers.toggled.connect(func(on): markers.visible = on)
	markers.draw.connect(_draw_markers)
	terrain.scale = Vector2(TILE_PX, TILE_PX)
	overlay.scale = terrain.scale
	_towns = Node2D.new()
	_towns.z_index = 10
	add_child(_towns)
	_towns.draw.connect(func(): _draw_settlement_markers(ThemeDB.fallback_font))
	_home_button = Button.new()
	_home_button.text = "Tilbake til bygda"
	_home_button.visible = false
	_home_button.pressed.connect(return_home)
	$UI/Panel/VBox.add_child(_home_button)
	$UI/Panel/VBox.move_child(_home_button, 0)
	_leave_dialog = ConfirmationDialog.new()
	_leave_dialog.title = "Forlate bygda?"
	_leave_dialog.dialog_text = LEAVE_TEXT
	_leave_dialog.ok_button_text = "Lagre og åpne"
	_leave_dialog.cancel_button_text = "Avbryt"
	_leave_dialog.confirmed.connect(_on_leave_confirmed)
	add_child(_leave_dialog)   # ikke under $UI: spørsmålet må vises også når en dal er åpen (M20)
	if not pending_load.is_empty():
		load_ok = open_saved(pending_load)
		if not load_ok:
			return  # hovedmenyen fjerner kartet og viser feilen
	_generate()


func _generate() -> void:
	var opts := {}
	if shape_pick.selected > 0:
		opts["shape"] = shape_pick.get_item_text(shape_pick.selected)
	if lofoten_pick.selected > 0:
		opts["lofoten"] = lofoten_pick.selected == 1
	var t0 := Time.get_ticks_msec()
	world_seed = int(seed_box.value)
	world_options = opts
	world.generate(world_seed, opts)
	var ms := Time.get_ticks_msec() - t0
	terrain.texture = ImageTexture.create_from_image(world.get_terrain_image())
	_update_overlay()
	var i := world.get_info()
	var extra: Array = []
	if i["lofoten"]:
		extra.append("øygruppe")
	extra.append_array(Array(i["features"]))
	var st := world.get_stats()
	var regions := ""
	for r in ["Fjordlandet", "Flatbygdene", "Nordkysten"]:
		regions += "\n  %s: %.0f %% av landet, dyrkbarhet %.2f" % [r, st["region_share"][r] * 100.0, st["region_farmable"][r]]
	info.text = "Grunnform: %s\nSpesialformer: %s\n%d × %d ruter, %d ms\nHøyeste topp %.0f moh%s" % [
		i["shape"], ", ".join(extra) if extra.size() > 0 else "ingen", i["width"], i["height"], ms,
		st["top_m"], regions]
	_refresh_saved_sites()
	markers.queue_redraw()
	_towns.queue_redraw()
	camera.position = Vector2(world.get_width(), world.get_height()) * TILE_PX * 0.5


func _update_overlay() -> void:
	var o: Array = OVERLAYS[overlay_pick.selected]
	if o[1] == "":
		overlay.visible = false
		return
	overlay.texture = ImageTexture.create_from_image(world.get_layer_preview(o[1], o[2], o[3]))
	overlay.visible = true


func _draw_markers() -> void:
	## Startsteder (gule stjerner), fiskebanker (hvite ringer) og gyteplasser for skrei (røde ruter)
	var font := ThemeDB.fallback_font
	for f in world.get_fish_features():
		var p := Vector2(f["x"] + 0.5, f["y"] + 0.5) * TILE_PX
		if f["type"] == "fiskebank":
			markers.draw_arc(p, f["radius"] * TILE_PX, 0, TAU, 32, Color(1, 1, 1, 0.8), 2.0)
			markers.draw_string(font, p + Vector2(-8, 5), str(int(f["quality"] * 100)), HORIZONTAL_ALIGNMENT_LEFT, -1, 14)
		else:
			markers.draw_colored_polygon(PackedVector2Array([p + Vector2(0, -8), p + Vector2(8, 0), p + Vector2(0, 8), p + Vector2(-8, 0)]), Color(0.9, 0.3, 0.25))
	var n := 1
	for s in world.get_start_sites():
		if Vector2i(s["x"], s["y"]) == home_cell():   # bygda står der: dens markør vises i stedet
			n += 1
			continue
		var p := Vector2(s["x"] + 0.5, s["y"] + 0.5) * TILE_PX
		markers.draw_circle(p, 9, Color(1, 0.85, 0.1))
		markers.draw_string(font, p + Vector2(10, -6), "%d %s" % [n, s["region"]], HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(1, 0.9, 0.3))
		n += 1


## Bygdene: lagrede (grå ring) og den som venter (oransje hus med ring). Fast størrelse på skjermen: hver markør
## tegnes i skjermpiksler med en skalert transform rundt rutas midte.
func _draw_settlement_markers(font: Font) -> void:
	var k := 1.0 / camera.zoom.x
	var home := home_cell()
	for site in _saved_sites:
		if site["cell"] == home:
			continue
		_towns.draw_set_transform(cell_center(site["cell"]), 0.0, Vector2(k, k))
		_towns.draw_arc(Vector2.ZERO, MARKER_PX, 0, TAU, 24, Color(0.85, 0.85, 0.85), 3.0)
		_label(font, Vector2(MARKER_PX + 4, 5), "Lagret: %s" % site["info"]["name"], 16, Color(0.9, 0.9, 0.9))
	if home.x >= 0:
		var r := MARKER_PX
		_towns.draw_set_transform(cell_center(home), 0.0, Vector2(k, k))
		_towns.draw_circle(Vector2.ZERO, r * 1.3, Color(0, 0, 0, 0.5))
		_towns.draw_colored_polygon(PackedVector2Array([Vector2(-0.7, 0.6) * r, Vector2(0.7, 0.6) * r,
			Vector2(0.7, -0.1) * r, Vector2(0, -0.8) * r, Vector2(-0.7, -0.1) * r]), Color(1.0, 0.55, 0.15))
		_towns.draw_arc(Vector2.ZERO, r * 1.3, 0, TAU, 32, Color(1.0, 0.75, 0.3), 3.0)
		_label(font, Vector2(r * 1.5, 7), "Din bygd", 20, Color(1.0, 0.8, 0.4))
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
	_valley_view = _home_view
	_home_view = null
	_home_button.visible = false
	_set_map_visible(false)
	_valley_view.set_active(true)
	markers.queue_redraw()


## Fra dalen til kartet med bygda i live: kartet sentreres på bygda
func _park_valley() -> void:
	if _valley_view == null:
		return
	if _home_view != null and _home_view != _valley_view:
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
		get_tree().change_scene_to_file(MAIN_MENU)


## Velger grunnform og øygruppe i menyene etter lagrede valg
func _apply_options(opts: Dictionary) -> void:
	shape_pick.selected = 0
	for i in range(1, shape_pick.item_count):
		if shape_pick.get_item_text(i) == opts.get("shape", ""):
			shape_pick.selected = i
	lofoten_pick.selected = 0 if not opts.has("lofoten") else (1 if opts["lofoten"] else 2)


## Åpner en lagret bygd: info er en rad fra SaveGame.list() eller SaveGame.read(). Lager kontinentet på nytt
## om seed eller valg er andre enn nå. Den nye bygda lastes før den gamle lukkes: går det galt, fortsetter
## den gamle (eller kartet) og feilen vises der. false om lagringen ikke kan leses eller lastes.
func open_saved(info: Dictionary) -> bool:
	var data := info if info.has("settlement") else SaveGame.read(info.get("path", ""))
	if data.is_empty():
		_report_load_error("lagringen kan ikke leses")
		return false
	var old_seed := world_seed
	var old_options := world_options
	var regenerated := false
	if not world.is_generated() or world_seed != int(data["seed"]) or world_options != data["options"]:
		seed_box.value = data["seed"]
		_apply_options(data["options"])
		_generate()
		regenerated = true
	var view := _make_valley_view(world.generate_valley(data["valley_x"], data["valley_y"]))
	add_child(view)
	if not view.load_settlement(data["settlement"]):
		var err: String = view.last_load_error
		remove_child(view)
		view.queue_free()
		if regenerated and old_seed >= 0:
			seed_box.value = old_seed
			_apply_options(old_options)
			_generate()
		if _valley_view != null:
			_valley_view.camera.make_current()
		else:
			camera.make_current()
		_report_load_error(err)
		return false
	if _valley_view != null:
		_valley_view.queue_free()
	if _home_view != null:
		_home_view.queue_free()
		_home_view = null
		_home_button.visible = false
	_valley_view = view
	view.set_home_dir("")   # bygda som ventet, er lukket
	_set_map_visible(false)
	return true


## Feilen vises i bygda som går, ellers nederst i kartet
func _report_load_error(err: String) -> void:
	load_error = err
	var text := "Kunne ikke laste bygda: %s." % err
	if _valley_view != null:
		_valley_view.status.text = text
		_valley_view.pause_note.text = text
	else:
		hover.text = text


## Venstreklikk på kartet: bygda som venter, en lagret bygd, eller en ny dal (spør først om en bygd venter)
func click_map(world_pos: Vector2) -> void:
	if _valley_view != null or not world.is_generated():
		return
	if _home_view != null and _near(world_pos, home_cell()):
		return_home()
		return
	for site in _saved_sites:
		if _near(world_pos, site["cell"]):
			_ask_or_do(Vector2i(-1, -1), site["info"])
			return
	var p := world_pos / TILE_PX
	var cell := Vector2i(int(p.x), int(p.y))
	if cell.x < 0 or cell.y < 0 or cell.x >= world.get_width() or cell.y >= world.get_height():
		return
	if world.get_value("land", cell.x, cell.y) < 0.5:
		return
	_ask_or_do(cell, {})


## Åpner en ny dal (cell) eller en lagring (saved); venter en bygd, spørres det først
func _ask_or_do(cell: Vector2i, saved: Dictionary) -> void:
	_pending_cell = cell
	_pending_saved = saved
	_pending_action = Callable()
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
		open_saved(saved)
	elif cell.x >= 0:
		open_cell(cell)


## Bygda som venter, lagres (autolagring) og lukkes
func _abandon_home() -> void:
	if _home_view == null:
		return
	_home_view.save_now(autosave_path)
	_home_view.queue_free()
	_home_view = null
	_home_button.visible = false


## M20: om dalen med midtrute cell finnes (innenfor kartet og minst én landrute i 3×3)
func neighbour_ok(cell: Vector2i) -> bool:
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
	var ns := "nord" if d.y < 0 else ("sør" if d.y > 0 else "")
	var ew := "vest" if d.x < 0 else ("øst" if d.x > 0 else "")
	return ns + ew if ns + ew != "" else "her"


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
	if from.settlement != null and not from.settlement.is_game_over():
		_home_view = from
		from.set_active(false)
		_home_button.visible = true
	else:
		from.queue_free()
	_valley_view = null
	if _home_view != null and _home_view.cell() == cell:
		return_home()
		_valley_view.camera.position = start
		_valley_view.camera.zoom = zoom
		return
	var view := _make_valley_view(world.generate_valley(cell.x, cell.y))
	view.start_camera = start
	view.start_zoom = zoom
	_valley_view = view
	add_child(view)


## M20: fra en nabodal tilbake til bygda som venter
func _visit_home() -> void:
	if _home_view == null:
		return
	if _valley_view != null and _valley_view != _home_view:
		_valley_view.queue_free()
		_valley_view = null
	return_home()


## M20: «Bosett» i en nabodal mens bygda venter: spør, lagre og forlat bygda, og grunnlegg den nye
func _ask_settle(tile: Vector2i) -> void:
	var view: Node = _valley_view
	_pending_action = func():
		view.set_home_dir("")
		view.settle_at(tile)
	_leave_dialog.dialog_text = SETTLE_TEXT
	_leave_dialog.popup_centered()


func open_cell(cell: Vector2i) -> void:
	var x := cell.x
	var y := cell.y
	hover.text = "Lager dalkart for (%d, %d) …" % [x, y]
	var t0 := Time.get_ticks_msec()
	var v: SotsValley = world.generate_valley(x, y)
	print("Dalkart (%d, %d) laget på %d ms" % [x, y, Time.get_ticks_msec() - t0])
	_show_valley(v)


func _show_valley(v: SotsValley) -> void:
	_valley_view = _make_valley_view(v)
	_set_map_visible(false)
	add_child(_valley_view)


func _make_valley_view(v: SotsValley) -> Node:
	var view := VALLEY_SCENE.instantiate()
	view.setup(v)
	view.world_meta = {"seed": world_seed, "options": world_options}
	view.closed.connect(_close_valley)
	view.to_map.connect(_park_valley)
	view.to_main_menu.connect(func(): get_tree().change_scene_to_file(MAIN_MENU))
	view.load_requested.connect(func(info): open_saved.call_deferred(info))
	var c: Vector2i = Vector2i(v.get_info()["cx"], v.get_info()["cy"])   # M20: nabodaler og veien hjem
	for d in [Vector2i(0, -1), Vector2i(0, 1), Vector2i(-1, 0), Vector2i(1, 0)]:
		if neighbour_ok(c + d * 3):
			view.neighbours.append(d)
	view.home_dir = dir_text(c, home_cell()) if _home_view != null else ""
	view.to_neighbour.connect(open_neighbour)
	view.home_requested.connect(_visit_home)
	view.settle_requested.connect(_ask_settle)
	return view


func _close_valley() -> void:
	if _valley_view == null:
		return
	_valley_view.queue_free()
	_valley_view = null
	_set_map_visible(true)
	camera.make_current()


func _set_map_visible(on: bool) -> void:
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
	if world.get_value("ocean", x, y) > 0.5:
		hover.text = "(%d, %d)  hav, dybde %.0f m" % [x, y, world.get_value("depth", x, y) * 2000.0]
		return
	var biome: String = world.get_biome_names()[int(world.get_value("biome", x, y))]
	var region: String = world.get_region_names()[int(world.get_value("region", x, y))]
	var rock: String = world.get_rock_names()[int(world.get_value("geology", x, y))]
	hover.text = "(%d, %d)  %s, %s, %s   %.0f moh   fruktbarhet %.2f   skog %.2f   nedbør %.2f   vinter %.1f °C   sommer %.1f °C   vekstsesong %.0f d   snø %.2f%s%s" % [
		x, y, region, biome, rock, world.get_value("elev_m", x, y), world.get_value("fertility", x, y),
		world.get_value("forest_density", x, y), world.get_value("precip", x, y),
		world.get_value("t_winter", x, y), world.get_value("t_summer", x, y),
		world.get_value("grow_days", x, y), world.get_value("snow", x, y),
		"   innsjø" if world.get_value("lakes", x, y) > 0.5 else "",
		"   utenfor grensen" if world.get_value("playable", x, y) < 0.5 else ""]
