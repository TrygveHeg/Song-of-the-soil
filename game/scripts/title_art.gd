extends Control
## Tittelbildet bak hovedmenyen: landskapet fra tools/blender/build_title.py i lag, med liv i.
## Bakgrunn (sakte innzooming), skyer bak fjellene, tåke over fjorden, røyk fra pipa på garden,
## bjørkeblad som faller, og bjørkene i forgrunnen som vaier. Musa gir litt parallakse mellom lagene.
## Bare visning: ingen spillogikk.

const DIR := "res://assets/title/"
const CLOUDS := preload("res://shaders/title_clouds.gdshader")
const MIST := preload("res://shaders/title_mist.gdshader")
const SWAY := preload("res://shaders/title_sway.gdshader")
const SHADE := preload("res://shaders/title_shade.gdshader")

const BG_PARALLAX := 10.0          # piksler bakgrunnen flytter seg med musa
const FG_PARALLAX := 34.0          # piksler forgrunnen flytter seg
const ZOOM_SECONDS := 60.0         # én vei av den langsomme inn- og utzoomingen
const ZOOM_AMOUNT := 0.035

var info := {"view": [0.857, 0.857], "chimney": [0.47, 0.80], "mist_y": 0.51, "horizon_y": 0.36}
var bg: TextureRect
var fg: TextureRect
var clouds: ColorRect
var mist: ColorRect
var shade: ColorRect
var smoke: CPUParticles2D
var leaves: CPUParticles2D
var _cloud_mat: ShaderMaterial
var _mist_mat: ShaderMaterial
var _look := Vector2.ZERO          # glidende musposisjon, -1..1
var _time := 0.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_preset(Control.PRESET_FULL_RECT)
	# prosjektet tegner med nærmeste piksel (pikselgrafikk); det malte bildet skal glattes når det skaleres
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	_read_info()
	bg = _layer(DIR + "bakgrunn.png")
	clouds = ColorRect.new()
	clouds.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_cloud_mat = ShaderMaterial.new()
	_cloud_mat.shader = CLOUDS
	if ResourceLoader.exists(DIR + "himmel.png"):
		_cloud_mat.set_shader_parameter("sky_mask", load(DIR + "himmel.png"))
	clouds.material = _cloud_mat
	add_child(clouds)
	mist = ColorRect.new()
	mist.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_mist_mat = ShaderMaterial.new()
	_mist_mat.shader = MIST
	mist.material = _mist_mat
	add_child(mist)
	smoke = _make_smoke()
	add_child(smoke)
	fg = _layer(DIR + "forgrunn.png")
	var sm := ShaderMaterial.new()
	sm.shader = SWAY
	fg.material = sm
	leaves = _make_leaves()
	add_child(leaves)
	shade = ColorRect.new()
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var shm := ShaderMaterial.new()
	shm.shader = SHADE
	shade.material = shm
	add_child(shade)
	resized.connect(_layout)
	_layout()


func _read_info() -> void:
	var f := FileAccess.open(DIR + "title.json", FileAccess.READ)
	if f == null:
		return
	var d = JSON.parse_string(f.get_as_text())
	if d is Dictionary:
		info.merge(d, true)


func _layer(path: String) -> TextureRect:
	var t := TextureRect.new()
	t.mouse_filter = Control.MOUSE_FILTER_IGNORE
	t.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	t.stretch_mode = TextureRect.STRETCH_SCALE
	if ResourceLoader.exists(path):
		t.texture = load(path)
	add_child(t)
	return t


## Bildet dekker skjermen med margen rundt (view = den synlige delen), bevarer formatet
func _cover_rect(zoom: float, shift: Vector2) -> Rect2:
	var vf := float(info["view"][0])
	var aspect := 16.0 / 9.0
	var w := maxf(size.x, size.y * aspect) / vf * zoom
	var h := w / aspect
	return Rect2(Vector2((size.x - w) * 0.5, (size.y - h) * 0.5) + shift, Vector2(w, h))


func _layout() -> void:
	for c in [clouds, mist, shade]:
		c.position = Vector2.ZERO
		c.size = size
	_cloud_mat.set_shader_parameter("screen_size", size)
	_place()


func _place() -> void:
	var zoom := 1.0 + ZOOM_AMOUNT * (0.5 - 0.5 * cos(_time / ZOOM_SECONDS * PI))
	var r_bg := _cover_rect(zoom, -_look * BG_PARALLAX)
	bg.position = r_bg.position
	bg.size = r_bg.size
	var r_fg := _cover_rect(zoom * 1.01, -_look * FG_PARALLAX)
	fg.position = r_fg.position
	fg.size = r_fg.size
	if size.x > 0 and size.y > 0:
		_cloud_mat.set_shader_parameter("mask_rect", Vector4(r_bg.position.x / size.x, r_bg.position.y / size.y,
				r_bg.size.x / size.x, r_bg.size.y / size.y))
		var my: float = (r_bg.position.y + float(info["mist_y"]) * r_bg.size.y) / size.y
		_mist_mat.set_shader_parameter("band_y", my)
	var ch := Vector2(info["chimney"][0], info["chimney"][1])
	smoke.position = r_bg.position + ch * r_bg.size
	smoke.scale = Vector2.ONE * (r_bg.size.x / 2240.0)
	leaves.position = Vector2(r_fg.position.x + r_fg.size.x * 0.9, r_fg.position.y + r_fg.size.y * 0.3)
	leaves.emission_rect_extents = Vector2(r_fg.size.x * 0.12, r_fg.size.y * 0.2)


func _process(delta: float) -> void:
	_time += delta
	if size.x > 0 and size.y > 0:
		var m := get_local_mouse_position() / size * 2.0 - Vector2.ONE
		m = m.clamp(Vector2(-1, -1), Vector2(1, 1))
		_look = _look.lerp(m, clampf(delta * 1.5, 0.0, 1.0))
	_place()


## Røyk fra pipa: myke grå dotter som stiger, utvider seg og drives mot høyre av vinden
func _make_smoke() -> CPUParticles2D:
	var p := CPUParticles2D.new()
	p.amount = 28
	p.lifetime = 7.0
	p.preprocess = 7.0
	p.texture = _soft_dot(48, Color(0.86, 0.84, 0.82))
	p.direction = Vector2(0.25, -1.0)
	p.spread = 8.0
	p.initial_velocity_min = 10.0
	p.initial_velocity_max = 16.0
	p.gravity = Vector2(4.0, -1.5)
	p.scale_amount_min = 0.12
	p.scale_amount_max = 0.18
	var sc := Curve.new()
	sc.add_point(Vector2(0.0, 0.3))
	sc.add_point(Vector2(1.0, 1.6))
	p.scale_amount_curve = sc
	var g := Gradient.new()
	g.set_color(0, Color(1, 1, 1, 0.0))
	g.set_color(1, Color(1, 1, 1, 0.0))
	g.add_point(0.12, Color(1, 1, 1, 0.55))
	g.add_point(0.6, Color(1, 1, 1, 0.25))
	p.color_ramp = g
	return p


## Gule bjørkeblad som løsner fra treet til høyre og daler ned
func _make_leaves() -> CPUParticles2D:
	var p := CPUParticles2D.new()
	p.amount = 10
	p.lifetime = 9.0
	p.preprocess = 9.0
	p.texture = _leaf(14)
	p.emission_shape = CPUParticles2D.EMISSION_SHAPE_RECTANGLE
	p.direction = Vector2(-0.6, 1.0)
	p.spread = 25.0
	p.initial_velocity_min = 18.0
	p.initial_velocity_max = 34.0
	p.gravity = Vector2(-6.0, 14.0)
	p.angular_velocity_min = -90.0
	p.angular_velocity_max = 90.0
	p.angle_min = 0.0
	p.angle_max = 360.0
	p.scale_amount_min = 0.6
	p.scale_amount_max = 1.1
	p.color = Color(0.93, 0.66, 0.24)
	var g := Gradient.new()
	g.set_color(0, Color(1, 1, 1, 0.0))
	g.set_color(1, Color(1, 1, 1, 0.0))
	g.add_point(0.08, Color(1, 1, 1, 1.0))
	g.add_point(0.85, Color(1, 1, 1, 0.9))
	p.color_ramp = g
	return p


func _soft_dot(px: int, c: Color) -> Texture2D:
	var t := GradientTexture2D.new()
	t.width = px
	t.height = px
	t.fill = GradientTexture2D.FILL_RADIAL
	t.fill_from = Vector2(0.5, 0.5)
	t.fill_to = Vector2(1.0, 0.5)
	var g := Gradient.new()
	g.set_color(0, c)
	g.set_color(1, Color(c.r, c.g, c.b, 0.0))
	t.gradient = g
	return t


func _leaf(px: int) -> Texture2D:
	var img := Image.create_empty(px, px, false, Image.FORMAT_RGBA8)
	var c := Vector2(px, px) * 0.5
	for y in px:
		for x in px:
			var d := (Vector2(x, y) + Vector2(0.5, 0.5) - c) / c
			# avlangt blad: ellipse på skrå
			var r := Vector2(d.x * 0.8 + d.y * 0.6, -d.x * 0.6 + d.y * 0.8)
			var v := (r.x * r.x) / 0.9 + (r.y * r.y) / 0.25
			var a := clampf((1.0 - v) * 4.0, 0.0, 1.0)
			img.set_pixel(x, y, Color(1, 1, 1, a))
	return ImageTexture.create_from_image(img)
