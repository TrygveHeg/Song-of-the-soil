class_name PortraitStage
extends Node
## M58: portrettstudioet (SPEK-ANSIKTER 5). Tre SubViewport-er: studioet (egen World3D, `supersample` ganger størrelsen),
## detaljmasken (samme verden og kamera, enkle farger) og malingen (paint.gdshader). Lyset er alltid det samme, så en
## person ser lik ut hver gang. Mål og lys ligger i studio.json, i Blenders ramme (z opp).
##
##   var stage := PortraitStage.new(); add_child(stage)
##   var img: Image = await stage.render(settlement.get_look(id))

const STUDIO := "res://portrait/studio.json"
const PAINT := preload("res://portrait/paint.gdshader")

var studio: Dictionary
var size := Vector2i.ZERO            # (0, 0) = størrelsen i studio.json
var supersample := 2
var rig: PortraitRig
var _studio: SubViewport
var _mask: SubViewport
var _paint: SubViewport
var _canvas: ColorRect
var _env: Environment


static func to_godot(v: Array) -> Vector3:
	return Vector3(float(v[0]), float(v[2]), -float(v[1]))


func _viewport() -> SubViewport:
	var v := SubViewport.new()
	v.render_target_update_mode = SubViewport.UPDATE_DISABLED
	add_child(v)
	return v


func _camera() -> Camera3D:
	var c: Dictionary = studio["camera"]
	var cam := Camera3D.new()
	cam.fov = float(c["fov_deg"])
	cam.keep_aspect = Camera3D.KEEP_HEIGHT
	cam.look_at_from_position(to_godot(c["at"]), to_godot(c["look"]), Vector3.UP)
	return cam


func _ready() -> void:
	studio = JSON.parse_string(FileAccess.get_file_as_string(STUDIO))
	if size == Vector2i.ZERO:
		size = Vector2i(int(studio["size"][0]), int(studio["size"][1]))
	_studio = _viewport()
	_studio.world_3d = World3D.new()     # delt med masken (own_world_3d ville laget en egen kopi)
	_studio.msaa_3d = Viewport.MSAA_4X
	_studio.add_child(_camera())
	for key in studio["lights"]:
		var l: Dictionary = studio["lights"][key]
		var sun := DirectionalLight3D.new()
		sun.light_color = Color(l["colour"][0], l["colour"][1], l["colour"][2])
		sun.light_energy = float(l["energy"])
		sun.shadow_enabled = key == "key"
		sun.light_angular_distance = float(l.get("soft_deg", 0.0))
		sun.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
		sun.directional_shadow_max_distance = 4.0
		_studio.add_child(sun)
		sun.look_at_from_position(to_godot(l["from"]).normalized(), Vector3.ZERO, Vector3.UP)
	var env := Environment.new()
	# Ugjennomsiktig bakgrunn: lys gjennom huden virker ikke i gjennomsiktige visninger. Omrisset tas fra masken.
	env.background_mode = Environment.BG_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	var a: Array = studio["ambient"]
	env.ambient_light_color = Color(a[0], a[1], a[2])
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	env.tonemap_exposure = float(studio["exposure"])
	env.background_energy_multiplier = 1.0 / env.tonemap_exposure
	_env = env
	var ssao: Dictionary = studio["ssao"]
	env.ssao_enabled = float(ssao["intensity"]) > 0.0
	env.ssao_radius = float(ssao["radius"])
	env.ssao_intensity = float(ssao["intensity"])
	env.ssao_light_affect = float(ssao["light_affect"])
	var we := WorldEnvironment.new()
	we.environment = env
	_studio.add_child(we)
	rig = PortraitRig.new()
	_studio.add_child(rig)

	# Masken ser det samme hodet i den samme verden, uten lys og eksponering
	_mask = _viewport()
	_mask.world_3d = _studio.world_3d
	_mask.transparent_bg = true
	_mask.msaa_3d = Viewport.MSAA_4X
	var cam := _camera()
	var plain := Environment.new()
	plain.background_mode = Environment.BG_CLEAR_COLOR
	plain.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	plain.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	cam.environment = plain
	_mask.add_child(cam)

	_paint = _viewport()
	_canvas = ColorRect.new()
	var m := ShaderMaterial.new()
	m.shader = PAINT
	_canvas.material = m
	_paint.add_child(_canvas)


## Samme pensel i alle størrelser
static func radius_for(height: int) -> int:
	return maxi(1, roundi(2.0 * height / 160.0))


## Ett portrett. stage "raw" gir studiobildet før malingen, "mask" detaljmasken (til arket og feilsøking).
func render(person: Dictionary, step := "") -> Image:
	_studio.size = size * supersample
	_mask.size = size * supersample
	_paint.size = size
	_canvas.size = Vector2(size)
	var grounds: Dictionary = studio["background"]
	_env.background_color = Color(grounds.get(person.get("region", ""), grounds["other"]))
	rig.apply(person)
	rig.set_mask_pass(false)
	_studio.render_target_update_mode = SubViewport.UPDATE_ONCE
	await RenderingServer.frame_post_draw
	if step == "raw":
		return _studio.get_texture().get_image()
	rig.set_mask_pass(true)
	_mask.render_target_update_mode = SubViewport.UPDATE_ONCE
	await RenderingServer.frame_post_draw
	rig.set_mask_pass(false)
	if step == "mask":
		return _mask.get_texture().get_image()
	var m := _canvas.material as ShaderMaterial
	m.set_shader_parameter("src", _studio.get_texture())
	m.set_shader_parameter("mask", _mask.get_texture())
	m.set_shader_parameter("ss", supersample)
	m.set_shader_parameter("radius", radius_for(size.y))
	m.set_shader_parameter("vignette", float(studio["vignette"]))
	_paint.render_target_update_mode = SubViewport.UPDATE_ONCE
	await RenderingServer.frame_post_draw
	return _paint.get_texture().get_image()
