extends Node2D
## Kartvisning for kontinentgeneratoren (milepæl M1).
## Panorer med høyre/midtre museknapp eller WASD, zoom med musehjulet.
## Venstreklikk på land åpner dalkartet (M2) for ruta.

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

var world: SotsWorld
var _dragging := false
var _valley_view: Node = null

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
	_generate()


func _generate() -> void:
	var opts := {}
	if shape_pick.selected > 0:
		opts["shape"] = shape_pick.get_item_text(shape_pick.selected)
	if lofoten_pick.selected > 0:
		opts["lofoten"] = lofoten_pick.selected == 1
	var t0 := Time.get_ticks_msec()
	world.generate(int(seed_box.value), opts)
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
	markers.queue_redraw()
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
		var p := Vector2(s["x"] + 0.5, s["y"] + 0.5) * TILE_PX
		markers.draw_circle(p, 9, Color(1, 0.85, 0.1))
		markers.draw_string(font, p + Vector2(10, -6), "%d %s" % [n, s["region"]], HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(1, 0.9, 0.3))
		n += 1


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP and event.pressed:
			_zoom(1.15, event.position)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN and event.pressed:
			_zoom(1.0 / 1.15, event.position)
		elif event.button_index in [MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			_dragging = event.pressed
		elif event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
			_open_valley()
	elif event is InputEventMouseMotion:
		if _dragging:
			camera.position -= event.relative / camera.zoom
		_show_hover()


func _open_valley() -> void:
	if _valley_view != null or not world.is_generated():
		return
	var p := get_global_mouse_position() / TILE_PX
	var x := int(p.x)
	var y := int(p.y)
	if x < 0 or y < 0 or x >= world.get_width() or y >= world.get_height():
		return
	if world.get_value("land", x, y) < 0.5:
		return
	hover.text = "Lager dalkart for (%d, %d) …" % [x, y]
	var t0 := Time.get_ticks_msec()
	var v: SotsValley = world.generate_valley(x, y)
	print("Dalkart (%d, %d) laget på %d ms" % [x, y, Time.get_ticks_msec() - t0])
	_valley_view = VALLEY_SCENE.instantiate()
	_valley_view.setup(v)
	_valley_view.closed.connect(_close_valley)
	_set_map_visible(false)
	add_child(_valley_view)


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
