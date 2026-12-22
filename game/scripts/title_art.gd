extends Control
## Tittelbildet bak hovedmenyen: landskapet fra tools/blender/build_title.py i lag, med liv i.
## Utsiktspunktet står stille. Skyene driver, og været skifter: gråvær letter, sola kommer fram over fjellet
## innerst, og det skyer over igjen. Greinene på bjørkene svaier, og løvet faller blad for blad til trærne er bare.
## Bare visning: ingen spillogikk.
##
## Prøving: `godot --path game -- --title-speed=60` lar vær og løvfall gå 60 ganger så fort, og
## `--title-time=400` starter 400 sekunder ut i forløpet.

const DIR := "res://assets/title/"
const LAND := preload("res://shaders/title_land.gdshader")
const CLOUDS := preload("res://shaders/title_clouds.gdshader")
const MIST := preload("res://shaders/title_mist.gdshader")
const SUN := preload("res://shaders/title_sun.gdshader")
const TREES := preload("res://shaders/title_trees.gdshader")
const SHADE := preload("res://shaders/title_shade.gdshader")
const LEAVES := preload("res://scripts/title_leaves.gd")

const LEAF_FALL_SECONDS := 5400.0  # så lenge tar det før trærne er tomme (halvannen time)
const WEATHER_SECONDS := 960.0     # én runde gråvær → klarvær → gråvær
const COVER_GREY := 0.76           # skydekke i gråvær
const COVER_CLEAR := 0.54          # noen få skyer i klarvær

var info := {"view": [0.857, 0.857], "chimney": [0.47, 0.80], "sun": [0.4655, 0.312], "mist_y": 0.51}
var land: TextureRect
var clouds: TextureRect
var mist: ColorRect
var sun: TextureRect
var trees: TextureRect
var shade: ColorRect
var veil: ColorRect                # mørkt slør som toner bort når menyen åpnes (lagene har egne shadere, så modulate virker ikke)
var smoke: CPUParticles2D
var leaves: Control
var speed := 1.0                   # for prøving: hvor fort vær og løvfall går
var _time := 0.0                   # vinden (alltid vanlig fart)
var _slow := 0.0                   # været og skyene
var _dropped := 0.0                # andelen av løvet som har falt


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_preset(Control.PRESET_FULL_RECT)
	# prosjektet tegner med nærmeste piksel (pikselgrafikk); det malte bildet skal glattes når det skaleres
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	_read_info()
	var mask := _tex("himmel")
	var noise := _tex("skystoy")
	land = _layer("bakgrunn", LAND, {"sunny": _tex("bakgrunn_sol"), "sky_mask": mask, "noise_map": noise})
	clouds = _layer("himmel", CLOUDS, {"sky_mask": mask, "noise_map": noise})
	mist = _cover(MIST)
	smoke = _make_smoke()
	add_child(smoke)
	sun = _layer("himmel", SUN, {"sky_mask": mask, "noise_map": noise})
	trees = _layer("stamme", TREES, {"twigs": _tex("kvist"), "leaves": _tex("blad"), "leaves_sun": _tex("blad_sol"),
			"leaf_id": _tex("blad_id"), "bend_map": _tex("boy"), "noise_map": noise})
	leaves = LEAVES.new()
	add_child(leaves)
	leaves.read(DIR + "blad.json")
	shade = _cover(SHADE)
	veil = ColorRect.new()
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	veil.color = Color(0.13, 0.17, 0.15, 0.0)
	add_child(veil)
	var at := Vector2(info["sun"][0], info["sun"][1])
	for layer in [land, clouds, sun]:
		layer.material.set_shader_parameter("sun_uv", at)
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--title-speed="):
			speed = maxf(a.get_slice("=", 1).to_float(), 0.0)
		elif a.begins_with("--title-time="):
			skip(a.get_slice("=", 1).to_float())
	resized.connect(_layout)
	_layout()
	_update_weather()


func _read_info() -> void:
	var f := FileAccess.open(DIR + "title.json", FileAccess.READ)
	if f == null:
		return
	var d = JSON.parse_string(f.get_as_text())
	if d is Dictionary:
		info.merge(d, true)


func _tex(file: String) -> Texture2D:
	var path := DIR + file + ".png"
	return load(path) if ResourceLoader.exists(path) else null


## Et lag som dekker hele bildet (med margen), så UV i shaderen er bildets egne koordinater
func _layer(file: String, shader: Shader, params: Dictionary) -> TextureRect:
	var t := TextureRect.new()
	t.mouse_filter = Control.MOUSE_FILTER_IGNORE
	t.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	t.stretch_mode = TextureRect.STRETCH_SCALE
	t.texture = _tex(file)
	var m := ShaderMaterial.new()
	m.shader = shader
	for k in params:
		m.set_shader_parameter(k, params[k])
	t.material = m
	add_child(t)
	return t


## Et lag som dekker skjermen
func _cover(shader: Shader) -> ColorRect:
	var c := ColorRect.new()
	c.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var m := ShaderMaterial.new()
	m.shader = shader
	c.material = m
	add_child(c)
	return c


## Bildet dekker skjermen med margen utenfor (view = den synlige delen), bevarer formatet. Står helt stille.
func _layout() -> void:
	for c in [mist, shade, veil]:
		c.position = Vector2.ZERO
		c.size = size
	var aspect := 16.0 / 9.0
	var w := maxf(size.x, size.y * aspect) / float(info["view"][0])
	var r := Rect2((size.x - w) * 0.5, (size.y - w / aspect) * 0.5, w, w / aspect)
	for t in [land, clouds, sun, trees, leaves]:
		t.position = r.position
		t.size = r.size
	if size.y > 0:
		mist.material.set_shader_parameter("band_y", (r.position.y + float(info["mist_y"]) * r.size.y) / size.y)
	smoke.position = r.position + Vector2(info["chimney"][0], info["chimney"][1]) * r.size
	smoke.scale = Vector2.ONE * (r.size.x / 2240.0)


func _process(delta: float) -> void:
	delta = minf(delta, 0.1)
	_time += delta
	_slow += delta * speed
	var wind := gust(_time)
	# mest løv slipper i kastene; snittet av (0,3 + 1,4 × vind) er omtrent 1
	var rate := (0.3 + 1.4 * wind) / LEAF_FALL_SECONDS * speed
	_dropped = minf(_dropped + delta * rate, 1.0)
	var per_second := float(leaves.count) / LEAF_FALL_SECONDS * speed
	leaves.advance(delta, _dropped, wind, LEAVES.PER_SECOND / maxf(per_second, LEAVES.PER_SECOND))
	for layer in [land, sun, trees]:
		layer.material.set_shader_parameter("t", _time)
	trees.material.set_shader_parameter("gust", wind)
	trees.material.set_shader_parameter("dropped", _dropped)
	_update_weather()


## Still klokka fram (sekunder): været og løvet som om bildet hadde stått så lenge
func skip(seconds: float) -> void:
	_slow += seconds
	_dropped = clampf(_dropped + seconds / LEAF_FALL_SECONDS, 0.0, 1.0)
	leaves.skip_to(_dropped)


## Vindstyrken 0–1: rolige perioder og kast, uten fast takt
func gust(t: float) -> float:
	var a := 0.5 + 0.5 * sin(t * 0.21 + 1.7 * sin(t * 0.083))
	var b := 0.5 + 0.5 * sin(t * 0.57 + 2.1 * sin(t * 0.131 + 1.0))
	return clampf(a * 0.65 + b * 0.35, 0.0, 1.0)


## Hvor klart det er (0 = gråvær, 1 = klarvær) på et tidspunkt i forløpet
func clearness(t: float) -> float:
	var x := fposmod(t, WEATHER_SECONDS) / WEATHER_SECONDS
	return smoothstep(0.16, 0.40, x) * (1.0 - smoothstep(0.76, 0.96, x))


func _update_weather() -> void:
	var clear := clearness(_slow)
	var light := smoothstep(0.35, 0.95, clear)       # lyset skifter først når skyene har åpnet seg
	var cover := lerpf(COVER_GREY, COVER_CLEAR, clear)
	# forskyvningene går rundt (støyen er sømløs), så de holder seg nøyaktige også etter flere timer
	var shape := Vector2(fposmod(_slow * 0.00075, 1.0), fposmod(_slow * 0.00012, 1.0))
	var edge := Vector2(fposmod(_slow * 0.0036, 1.0), fposmod(_slow * -0.0009, 1.0))
	var wide := Vector2(fposmod(_slow * 0.00035, 1.0), fposmod(_slow * 0.00021, 1.0))
	for layer in [clouds, sun]:
		var m: ShaderMaterial = layer.material
		m.set_shader_parameter("cover", cover)
		m.set_shader_parameter("drift_shape", shape)
		m.set_shader_parameter("drift_edge", edge)
		m.set_shader_parameter("drift_wide", wide)
	for layer in [land, clouds, sun, trees]:
		layer.material.set_shader_parameter("sun", light)
	sun.visible = light > 0.003
	mist.material.set_shader_parameter("amount", 1.0 - 0.6 * light)


## Røyk fra pipa: myke grå dotter som stiger, utvider seg og drives mot venstre av vinden
func _make_smoke() -> CPUParticles2D:
	var p := CPUParticles2D.new()
	p.amount = 28
	p.lifetime = 7.0
	p.preprocess = 7.0
	p.texture = _soft_dot(48, Color(0.86, 0.84, 0.82))
	p.direction = Vector2(-0.25, -1.0)
	p.spread = 8.0
	p.initial_velocity_min = 10.0
	p.initial_velocity_max = 16.0
	p.gravity = Vector2(-4.0, -1.5)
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
