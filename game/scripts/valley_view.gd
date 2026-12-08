extends Node2D
## Dalkart (M2): 3×3 km rundt valgt kontinentrute, 1000×1000 ruter à 3 m.
## Åpnes fra kartvisningen med venstreklikk. Panorer med høyre/midtre museknapp eller WASD,
## zoom med musehjulet.
## M3: «Bosett» og et venstreklikk starter en bosetting. Klokka drives herfra (advance), simuleringen
## ligger i C++ (SotsSettlement). Venstreklikk på en nybygger viser infopanelet. Mellomrom = pause,
## F1 = feilsøkingsvisning (sti og mål), G i feilsøkingsvisning = alle går til ruta under musa.

signal closed

const OVERLAYS := [
	["Ingen", "", 0.0, 1.0],
	["Høyde (moh)", "height_m", 0.0, 1500.0],
	["Helning", "slope", 0.0, 1.0],
	["Fruktbarhet", "fertility", 0.0, 1.0],
	["Jorddybde", "soil_depth", 0.0, 1.0],
	["Skogtetthet", "tree_density", 0.0, 1.0],
	["Vekstsesong (dager)", "grow_days", 0.0, 200.0],
	["Snømengde", "snow", 0.0, 1.0],
	["Vannføring", "flow", 0.0, 50.0],
	["Stein", "stone", 0.0, 1.0],
	["Torv", "peat", 0.0, 1.0],
	["Forekomster (rikhet)", "deposit_richness", 0.0, 1.0],
	["Fisk", "fish", 0.0, 1.0],
	["Rein", "reindeer", 0.0, 1.0],
	["Elg", "elk", 0.0, 1.0],
]

const TICKS_PER_SECOND := 20      # samme som sots::kTicksPerSecond
const MAX_TICKS_PER_FRAME := 40
const MAX_BACKLOG_SECONDS := 0.25  # mer etterslep enn dette tas ikke igjen
const COLOR_MAN := Color(0.35, 0.45, 0.65)
const COLOR_WOMAN := Color(0.65, 0.33, 0.28)

var valley: SotsValley
var settlement: SotsSettlement = null
var selected := -1
var speed := 1
var _last_speed := 1
var _acc := 0.0
var _settle_mode := false
var _debug := false
var _info_timer := 0.0
var _dragging := false

@onready var terrain: Sprite2D = $Terrain
@onready var objects: Sprite2D = $Objects
@onready var overlay: Sprite2D = $Overlay
@onready var markers: Node2D = $Markers
@onready var camera: Camera2D = $Camera
@onready var overlay_pick: OptionButton = $UI/Panel/VBox/OverlayPick
@onready var info: Label = $UI/Panel/VBox/Info
@onready var hover: Label = $UI/Hover
@onready var settlers: MultiMeshInstance2D = $Settlers
@onready var settle_button: Button = $UI/Panel/VBox/Settle
@onready var status: Label = $UI/Panel/VBox/Status
@onready var clock: Label = $UI/Panel/VBox/Clock
@onready var speed_row: HBoxContainer = $UI/Panel/VBox/Speed
@onready var person_panel: PanelContainer = $UI/Person
@onready var person_text: Label = $UI/Person/VBox/Text
@onready var family_box: VBoxContainer = $UI/Person/VBox/Family


## Kalles før scenen legges inn i treet
func setup(v: SotsValley) -> void:
	valley = v


func _ready() -> void:
	for o in OVERLAYS:
		overlay_pick.add_item(o[0])
	overlay_pick.item_selected.connect(func(_i): _update_overlay())
	$UI/Panel/VBox/Back.pressed.connect(func(): closed.emit())
	markers.draw.connect(_draw_markers)
	settle_button.pressed.connect(func():
		_settle_mode = true
		status.text = "Venstreklikk der bygda skal ligge.")
	$UI/Panel/VBox/Speed/Pause.pressed.connect(func(): set_speed(0))
	$UI/Panel/VBox/Speed/X1.pressed.connect(func(): set_speed(1))
	$UI/Panel/VBox/Speed/X3.pressed.connect(func(): set_speed(3))
	$UI/Panel/VBox/Speed/X10.pressed.connect(func(): set_speed(10))
	# Knappene skal ikke ta tastaturfokus: ellers spiser de mellomrom (pause) og Esc
	for b in find_children("*", "BaseButton", true, false):
		(b as BaseButton).focus_mode = Control.FOCUS_NONE
	camera.make_current()
	terrain.texture = ImageTexture.create_from_image(valley.get_terrain_image())
	set_object_image(valley.get_object_image())
	camera.position = Vector2(valley.get_width(), valley.get_height()) * 0.5
	camera.zoom = Vector2(0.8, 0.8)
	_update_object_detail()
	var i := valley.get_info()
	var deps := valley.get_deposits()
	var dep_text := ""
	for d in deps:
		dep_text += "\n  %s (rikhet %.0f %%)" % [d["type"], d["richness"] * 100.0]
	info.text = "Kontinentrute (%d, %d), %s\n%d × %d ruter à %.0f m\nForekomster:%s" % [
		i["cx"], i["cy"], i["region"], i["width"], i["height"], i["tile_m"],
		dep_text if dep_text != "" else " ingen"]
	markers.queue_redraw()


## Trær og steinblokker. Bildet kommer fra dalen før bosetting, og fra bosettingen etterpå.
func set_object_image(img: Image) -> void:
	objects.texture = ImageTexture.create_from_image(img)
	(objects.material as ShaderMaterial).set_shader_parameter("object_map", objects.texture)


## Sprites når én rute er minst 4 piksler, ellers flat farge
func _update_object_detail() -> void:
	(objects.material as ShaderMaterial).set_shader_parameter("detail", 1.0 if camera.zoom.x >= 4.0 else 0.0)


## Starter en bosetting ved ruta (eller nærmeste egnede rute). false om det ikke går.
func settle_at(tile: Vector2i) -> bool:
	var s := SotsSettlement.new()
	if not s.start(valley, tile.x, tile.y, PeopleData.load_all(), int(valley.get_info()["seed"])):
		status.text = "Kan ikke bosette her: for lite sammenhengende land i nærheten."
		return false
	settlement = s
	_settle_mode = false
	settle_button.visible = false
	status.text = "Bygda er grunnlagt ved (%d, %d)." % [s.get_origin().x, s.get_origin().y]
	clock.visible = true
	speed_row.visible = true
	set_object_image(s.get_object_image())
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_2D
	mm.use_colors = true
	var quad := QuadMesh.new()
	quad.size = Vector2(1.2, 1.2)
	mm.mesh = quad
	mm.instance_count = s.get_person_count()
	settlers.multimesh = mm
	_acc = 0.0
	_update_settlers()
	return true


## 0 = pause, ellers 1, 3 eller 10
func set_speed(mult: int) -> void:
	if mult > 0:
		_last_speed = mult
	speed = mult
	_update_clock()


## Klokka: legger opp tid × hastighet og kjører hele tick, med tak på etterslep og tick per frame
func advance(delta: float) -> void:
	if settlement == null:
		return
	_acc = minf(_acc + delta * speed * TICKS_PER_SECOND, MAX_BACKLOG_SECONDS * TICKS_PER_SECOND * speed)
	var n := mini(int(_acc), MAX_TICKS_PER_FRAME)
	if n > 0:
		settlement.step(n)
		_acc -= n


func select_person(id: int) -> void:
	selected = id
	person_panel.visible = id >= 0
	_update_person_panel()
	_rebuild_family_buttons()
	markers.queue_redraw()


func _update_settlers() -> void:
	var mm := settlers.multimesh
	var pos := settlement.get_positions()
	var sexes := settlement.get_sexes()
	var ages := settlement.get_ages()
	for i in pos.size():
		mm.set_instance_transform_2d(i, Transform2D(0.0, pos[i]))
		var c := COLOR_MAN if sexes[i] == 0 else COLOR_WOMAN
		if ages[i] < 15.0:
			c = c.lightened(0.35)
		if i == selected:
			c = Color(1.0, 0.9, 0.3)
		mm.set_instance_color(i, c)


func _update_clock() -> void:
	if settlement == null:
		return
	var cal := settlement.get_calendar()
	var fart := "pause" if speed == 0 else "%d×" % speed
	clock.text = "Dag %d, år %d   (%s)" % [cal["day"] + 1, cal["year"] + 1, fart]


## Teksten oppdateres jevnlig; familieknappene bare når en ny person velges
func _update_person_panel() -> void:
	if settlement == null or selected < 0:
		return
	var p := settlement.get_person(selected)
	var t: Vector2i = p["target"]
	person_text.text = "%s\n%s, %d år\nEgenskaper: %s\nHusholdning %d\nTilstand: %s%s" % [
		p["name"], p["sex"], p["age"], ", ".join(p["traits"]), p["household"], p["state"],
		"  → (%d, %d)" % [t.x, t.y] if p["state"] != "ledig" else ""]


func _rebuild_family_buttons() -> void:
	for c in family_box.get_children():
		c.queue_free()
	if settlement == null or selected < 0:
		return
	var p := settlement.get_person(selected)
	var relations := [["Partner", p["partner"]], ["Far", p["father"]], ["Mor", p["mother"]]]
	for c in p["children"]:
		relations.append(["Barn", c])
	for r in relations:
		if r[1] == null:
			continue
		var b := Button.new()
		b.text = "%s: %s" % [r[0], r[1]["name"]]
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.focus_mode = Control.FOCUS_NONE
		var id: int = r[1]["id"]
		b.pressed.connect(func(): select_person(id))
		family_box.add_child(b)


func _update_overlay() -> void:
	var o: Array = OVERLAYS[overlay_pick.selected]
	if o[1] == "":
		overlay.visible = false
		return
	overlay.texture = ImageTexture.create_from_image(valley.get_layer_preview(o[1], o[2], o[3]))
	overlay.visible = true


func _draw_markers() -> void:
	var font := ThemeDB.fallback_font
	for d in valley.get_deposits():
		var p := Vector2(d["x"] + 0.5, d["y"] + 0.5)
		markers.draw_arc(p, d["radius"], 0, TAU, 32, Color(1, 0.6, 0.2, 0.9), 2.0)
		markers.draw_string(font, p + Vector2(d["radius"] + 3, 4), d["type"], HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1, 0.75, 0.4))
	for e in valley.get_river_entries():
		var p := Vector2(e["x"] + 0.5, e["y"] + 0.5)
		markers.draw_circle(p, 6, Color(0.3, 0.6, 1.0))
	if _debug and settlement != null and selected >= 0:
		var path := settlement.get_path(selected)
		if path.size() >= 2:
			markers.draw_polyline(path, Color(1, 0.9, 0.3, 0.9), 0.3)
		var t: Vector2i = settlement.get_person(selected)["target"]
		if t.x >= 0:
			markers.draw_arc(Vector2(t) + Vector2(0.5, 0.5), 1.5, 0, TAU, 16, Color(1, 0.4, 0.2), 0.3)


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP and event.pressed:
			_zoom(1.15)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN and event.pressed:
			_zoom(1.0 / 1.15)
		elif event.button_index in [MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			_dragging = event.pressed
		elif event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
			_left_click(get_global_mouse_position())
	elif event is InputEventMouseMotion:
		if _dragging:
			camera.position -= event.relative / camera.zoom
		_show_hover()
	elif event is InputEventKey and event.pressed and not event.echo:
		match event.keycode:
			KEY_ESCAPE:
				closed.emit()
			KEY_SPACE:
				set_speed(_last_speed if speed == 0 else 0)
			KEY_F1:
				_debug = not _debug
				markers.queue_redraw()
			KEY_G:
				if _debug and settlement != null:
					var p := get_global_mouse_position()
					settlement.command_all_go(int(p.x), int(p.y))


func _left_click(p: Vector2) -> void:
	if _settle_mode:
		settle_at(Vector2i(int(p.x), int(p.y)))
	elif settlement != null:
		# Klikkradius i ruter: minst 1,5 rute, og minst ca. 6 piksler på skjermen
		select_person(settlement.get_person_at(p.x, p.y, maxf(1.5, 6.0 / camera.zoom.x)))


func _process(delta: float) -> void:
	var dir := Vector2(
		float(Input.is_key_pressed(KEY_D)) - float(Input.is_key_pressed(KEY_A)),
		float(Input.is_key_pressed(KEY_S)) - float(Input.is_key_pressed(KEY_W)))
	if dir != Vector2.ZERO:
		camera.position += dir.normalized() * 800.0 * delta / camera.zoom.x
	if settlement != null:
		advance(delta)
		_update_settlers()
		_update_clock()
		_info_timer += delta
		if _info_timer > 0.25:
			_info_timer = 0.0
			if selected >= 0:
				_update_person_panel()
			if _debug:
				markers.queue_redraw()


func _zoom(factor: float) -> void:
	var before := get_global_mouse_position()
	camera.zoom = (camera.zoom * factor).clamp(Vector2(0.3, 0.3), Vector2(24, 24))
	camera.position += before - get_global_mouse_position()
	_update_object_detail()


func _show_hover() -> void:
	var p := get_global_mouse_position()
	var x := int(p.x)
	var y := int(p.y)
	if x < 0 or y < 0 or x >= valley.get_width() or y >= valley.get_height():
		hover.text = ""
		return
	var ground: String = valley.get_ground_names()[int(valley.get_value("ground", x, y))]
	var veg: String = valley.get_vegetation_names()[int(valley.get_value("vegetation", x, y))]
	var dep := int(valley.get_value("deposit", x, y))
	hover.text = "(%d, %d)  %s, %s   %.0f moh   helning %.2f   fruktbarhet %.2f   skog %.2f   vekstsesong %.0f d%s" % [
		x, y, ground, veg, valley.get_value("height_m", x, y), valley.get_value("slope", x, y),
		valley.get_value("fertility", x, y), valley.get_value("tree_density", x, y),
		valley.get_value("grow_days", x, y),
		"   %s %.0f %%" % [valley.get_deposit_names()[dep], valley.get_value("deposit_richness", x, y) * 100.0] if dep > 0 else ""]
