extends Node2D
## Dalkart (M2): 3×3 km rundt valgt kontinentrute, 1000×1000 ruter à 3 m.
## Åpnes fra kartvisningen med venstreklikk. Panorer med høyre/midtre museknapp eller WASD,
## zoom med musehjulet.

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

var valley: SotsValley
var _dragging := false

@onready var terrain: Sprite2D = $Terrain
@onready var objects: Sprite2D = $Objects
@onready var overlay: Sprite2D = $Overlay
@onready var markers: Node2D = $Markers
@onready var camera: Camera2D = $Camera
@onready var overlay_pick: OptionButton = $UI/Panel/VBox/OverlayPick
@onready var info: Label = $UI/Panel/VBox/Info
@onready var hover: Label = $UI/Hover


## Kalles før scenen legges inn i treet
func setup(v: SotsValley) -> void:
	valley = v


func _ready() -> void:
	for o in OVERLAYS:
		overlay_pick.add_item(o[0])
	overlay_pick.item_selected.connect(func(_i): _update_overlay())
	$UI/Panel/VBox/Back.pressed.connect(func(): closed.emit())
	markers.draw.connect(_draw_markers)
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


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP and event.pressed:
			_zoom(1.15)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN and event.pressed:
			_zoom(1.0 / 1.15)
		elif event.button_index in [MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			_dragging = event.pressed
	elif event is InputEventMouseMotion:
		if _dragging:
			camera.position -= event.relative / camera.zoom
		_show_hover()
	elif event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE:
		closed.emit()


func _process(delta: float) -> void:
	var dir := Vector2(
		float(Input.is_key_pressed(KEY_D)) - float(Input.is_key_pressed(KEY_A)),
		float(Input.is_key_pressed(KEY_S)) - float(Input.is_key_pressed(KEY_W)))
	if dir != Vector2.ZERO:
		camera.position += dir.normalized() * 800.0 * delta / camera.zoom.x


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
