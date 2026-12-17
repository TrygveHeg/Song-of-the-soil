class_name PortraitStage
extends Node
## M58: portrettstudioet (SPEK-ANSIKTER 5): en SubViewport med egen World3D. Bildet tegnes større og skaleres ned. Lyset er
## alltid det samme, så en person ser lik ut hver gang. Mål og lys ligger i studio.json, i Blenders ramme (z opp).
##
##   var stage := PortraitStage.new(); add_child(stage)
##   var img: Image = await stage.render(settlement.get_look(id), Vector2i(128, 160))

const STUDIO := "res://portrait/studio.json"
const DRAW_HEIGHT := 480               # minste høyde bildet tegnes i før det skaleres ned (og minst det dobbelte)

var studio: Dictionary
var rig: PortraitRig
var _view: SubViewport
var _env: Environment


static func to_godot(v: Array) -> Vector3:
	return Vector3(float(v[0]), float(v[2]), -float(v[1]))


func _ready() -> void:
	studio = JSON.parse_string(FileAccess.get_file_as_string(STUDIO))
	_view = SubViewport.new()
	_view.render_target_update_mode = SubViewport.UPDATE_DISABLED
	_view.own_world_3d = true
	_view.msaa_3d = Viewport.MSAA_4X
	_view.positional_shadow_atlas_size = 0
	add_child(_view)
	var c: Dictionary = studio["camera"]
	var cam := Camera3D.new()
	cam.fov = float(c["fov_deg"])
	cam.keep_aspect = Camera3D.KEEP_HEIGHT
	cam.look_at_from_position(to_godot(c["at"]), to_godot(c["look"]), Vector3.UP)
	_view.add_child(cam)
	for key in studio["lights"]:
		var l: Dictionary = studio["lights"][key]
		var sun := DirectionalLight3D.new()
		sun.light_color = Color(l["colour"][0], l["colour"][1], l["colour"][2])
		sun.light_energy = float(l["energy"])
		sun.shadow_enabled = key == "key"
		sun.light_angular_distance = float(l.get("soft_deg", 0.0))
		sun.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
		sun.directional_shadow_max_distance = 4.0
		_view.add_child(sun)
		sun.look_at_from_position(to_godot(l["from"]).normalized(), Vector3.ZERO, Vector3.UP)
	_env = Environment.new()
	# Ugjennomsiktig bakgrunn: lys gjennom huden virker ikke i gjennomsiktige visninger
	_env.background_mode = Environment.BG_COLOR
	_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	var a: Array = studio["ambient"]
	_env.ambient_light_color = Color(a[0], a[1], a[2])
	_env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	_env.tonemap_exposure = float(studio["exposure"])
	_env.background_energy_multiplier = 1.0 / _env.tonemap_exposure
	var ssao: Dictionary = studio["ssao"]
	_env.ssao_enabled = float(ssao["intensity"]) > 0.0
	_env.ssao_radius = float(ssao["radius"])
	_env.ssao_intensity = float(ssao["intensity"])
	_env.ssao_light_affect = float(ssao["light_affect"])
	var we := WorldEnvironment.new()
	we.environment = _env
	_view.add_child(we)
	rig = PortraitRig.new()
	_view.add_child(rig)


## Gjør personen klar i pixels; redraw() tegner, texture() viser det sist tegnede (det levende portrettet)
func prepare(person: Dictionary, pixels: Vector2i) -> void:
	_view.size = pixels
	var grounds: Dictionary = studio["background"]
	_env.background_color = Color(grounds.get(person.get("region", ""), grounds["other"]))
	rig.apply(person)


func redraw() -> void:
	_view.render_target_update_mode = SubViewport.UPDATE_ONCE


func texture() -> ViewportTexture:
	return _view.get_texture()


func render(person: Dictionary, size := Vector2i(128, 160)) -> Image:
	prepare(person, size * maxi(2, ceili(float(DRAW_HEIGHT) / size.y)))
	redraw()
	await RenderingServer.frame_post_draw
	var img := _view.get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.resize(size.x, size.y, Image.INTERPOLATE_LANCZOS)
	return img
