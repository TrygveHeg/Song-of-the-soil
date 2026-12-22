extends Control
## Løvfallet i tittelbildet: hvert blad slipper fra et bladknippe som faktisk forsvinner fra treet i samme øyeblikk
## (blad.json fra tools/blender/build_title.py: knippene i den rekkefølgen de faller). Bare visning.

const IMAGE_W := 2240.0            # målene under er i bildets piksler
const MAX_LEAVES := 90
const PER_SECOND := 1.5            # omtrent så mange synlige blad slipper i snitt; resten av knippene bare tynnes ut

var count := 0                     # bladknipper i alt
var _data := PackedByteArray()     # 8 byte per knippe: x, y (0–65535), r, g, b, 0
var _next := 0                     # neste knippe som skal falle
var _tex: Texture2D
var _leaves: Array[Dictionary] = []
var _rng := RandomNumberGenerator.new()


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_tex = _leaf(24)
	_rng.seed = 5


func read(path: String) -> void:
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		return
	var d = JSON.parse_string(f.get_as_text())
	if d is Dictionary:
		_data = Marshalls.base64_to_raw(String(d["data"]))
		count = _data.size() / 8


## Uten falne blad i lufta: brukes når klokka stilles fram
func skip_to(dropped: float) -> void:
	_next = int(dropped * count)


## dropped: andelen av løvet som har falt; keep: andelen av knippene som gir et synlig fallende blad
func advance(delta: float, dropped: float, wind: float, keep: float) -> void:
	var until := mini(int(dropped * count), count)
	while _next < until:
		if _leaves.size() < MAX_LEAVES and _rng.randf() < keep:
			_let_go(_next)
		_next += 1
	var k := size.x / IMAGE_W
	var bottom := size.y + 40.0
	for i in range(_leaves.size() - 1, -1, -1):
		var l := _leaves[i]
		l["age"] += delta
		var age: float = l["age"]
		# slipper langsomt, tar igjen vinden og daler i sikksakk
		var grip := clampf(age / 1.2, 0.0, 1.0)
		var vx: float = (-(18.0 + 95.0 * wind) * l["light"] + cos(age * l["zig"] + l["phase"]) * 34.0) * grip
		var vy: float = (l["fall"] + sin(age * l["zig"] * 2.0 + l["phase"]) * 14.0) * grip
		l["pos"] += Vector2(vx, vy) * delta * k
		l["angle"] += (l["spin"] + cos(age * l["zig"] + l["phase"]) * 1.1) * grip * delta
		if l["pos"].y > bottom or l["pos"].x < -40.0:
			_leaves.remove_at(i)
	queue_redraw()


func _let_go(i: int) -> void:
	var o := i * 8
	var p := Vector2(_data.decode_u16(o), _data.decode_u16(o + 2)) / 65535.0
	_leaves.append({
		"pos": p * size, "age": 0.0, "angle": _rng.randf() * TAU,
		"spin": _rng.randf_range(-1.2, 1.2), "zig": _rng.randf_range(1.3, 2.4), "phase": _rng.randf() * TAU,
		"fall": _rng.randf_range(48.0, 88.0), "light": _rng.randf_range(0.6, 1.3), "size": _rng.randf_range(0.42, 0.72),
		"tumble": _rng.randf_range(1.6, 3.4),
		"color": Color8(_data[o + 4], _data[o + 5], _data[o + 6])})


func _draw() -> void:
	var k := size.x / IMAGE_W
	var half := _tex.get_size() * 0.5
	for l in _leaves:
		# bladet vender seg rundt sin egen akse: smalt når det ses fra kanten, litt mørkere på baksiden
		var turn := cos(float(l["age"]) * float(l["tumble"]) + float(l["phase"]))
		var s: float = l["size"] * k
		draw_set_transform(l["pos"], l["angle"], Vector2(s * (0.25 + 0.75 * absf(turn)), s))
		draw_texture(_tex, -half, (l["color"] as Color).darkened(0.0 if turn > 0.0 else 0.22))
	draw_set_transform(Vector2.ZERO)


## Et bjørkeblad: bredest nær stilken, spiss i enden, med en mørkere midtnerve
func _leaf(px: int) -> Texture2D:
	var img := Image.create_empty(px, px, false, Image.FORMAT_RGBA8)
	for y in px:
		for x in px:
			var v := (y + 0.5) / px
			var u := absf((x + 0.5) / px - 0.5) * 2.0
			var half := 0.78 * sin(PI * pow(v, 0.7)) * (1.0 - 0.45 * v)
			var a := clampf((half - u) * px * 0.5, 0.0, 1.0)
			if v < 0.12 and u < 0.08:
				a = 1.0
			var c := 0.80 if u < 0.07 else 1.0
			img.set_pixel(x, y, Color(c, c, c, a))
	return ImageTexture.create_from_image(img)
