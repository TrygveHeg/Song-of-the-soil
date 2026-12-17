class_name PortraitRig
extends Node3D
## M58: hodet portrettet males fra. apply(person) setter formnøkler, farger, hår og klær etter rig.json ut fra det
## SotsSettlement.get_look(id) gir. Ingen tilfeldighet og ingen spillregler her.

const HEAD := "res://portrait/models/head.glb"
const WEAR := "res://portrait/models/wear/%s.glb"
const RIG := "res://portrait/rig.json"
const SKIN := preload("res://portrait/skin.gdshader")
const EYE := preload("res://portrait/eye.gdshader")
const HAIR := preload("res://portrait/portrait_hair.gdshader")
const CLOTH := preload("res://portrait/portrait_cloth.gdshader")

var rig: Dictionary = {}
var mesh: MeshInstance3D
var _skin: ShaderMaterial
var _eye: ShaderMaterial
var _all: Array[ShaderMaterial] = []
var _pieces: Dictionary = {}          # delens navn -> MeshInstance3D
var _scalp: Array = []                # delene som er hår på hodet


func _ready() -> void:
	rig = JSON.parse_string(FileAccess.get_file_as_string(RIG))
	var scene: Node = (load(HEAD) as PackedScene).instantiate()
	add_child(scene)
	mesh = _find_mesh(scene)
	for i in mesh.mesh.get_surface_count():
		var skin := mesh.mesh.surface_get_material(i).resource_name == "skin"
		var m := _material(SKIN if skin else EYE)
		mesh.set_surface_override_material(i, m)
		if skin:
			_skin = m
		else:
			_eye = m
	for kind in rig["wear"]["hair"]:
		for choice in rig["wear"]["hair"][kind]:
			_scalp.append_array(choice)
	for piece in pieces(rig):
		var node: Node = (load(WEAR % piece) as PackedScene).instantiate()
		add_child(node)
		var mi := _find_mesh(node)
		for i in mi.mesh.get_surface_count():
			var part := mi.mesh.surface_get_material(i).resource_name
			var m := _material(HAIR if part == "hair" else CLOTH)
			m.set_meta("part", part)
			mi.set_surface_override_material(i, m)
		mi.visible = false
		_pieces[piece] = mi


func _material(shader: Shader) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader
	_all.append(m)
	return m


func _find_mesh(n: Node) -> MeshInstance3D:
	if n is MeshInstance3D:
		return n
	for c in n.get_children():
		var found := _find_mesh(c)
		if found:
			return found
	return null


## Alle delene tabellene i rig.json nevner
static func pieces(r: Dictionary) -> Array:
	var w: Dictionary = r["wear"]
	var choices: Array = []
	for part in ["hair", "clothes", "headwear"]:
		for kind in w[part]:
			choices.append_array(w[part][kind])
	for band in w["beard"]["by_age"]:
		choices.append_array(band)
	var out := []
	for choice in choices:
		for p in choice:
			if not out.has(p):
				out.append(p)
	return out


static func weights(person: Dictionary, r: Dictionary) -> Dictionary:
	var look: Dictionary = person["look"]
	var out := {}
	for channel in r["channels"]:
		var v := float(look.get(channel, 0.5))
		out[r["channels"][channel][0]] = clampf((v - 0.5) / 0.9, 0.0, 1.0)
		out[r["channels"][channel][1]] = clampf((0.5 - v) / 0.9, 0.0, 1.0)
	for channel in r["one_way"]:
		out[r["one_way"][channel]] = clampf(float(look.get(channel, 0.0)), 0.0, 1.0)
	var mood: String = person.get("mood", "neutral")
	for m in r["moods"]:
		out[r["moods"][m]] = 1.0 if mood == m else 0.0
	out[r["female"]] = 1.0 if person["sex"] == "female" else 0.0
	var age := float(person["age"])
	var child: Dictionary = r["age"]["child"]
	var old: Dictionary = r["age"]["old"]
	out[child["key"]] = clampf((float(child["until"]) - age) / float(child["over"]), 0.0, 1.0)
	out[old["key"]] = clampf((age - float(old["from"])) / float(old["over"]), 0.0, 1.0)
	return out


static func colours(person: Dictionary, r: Dictionary) -> Dictionary:
	var c := {}
	for k in r["colours"]:
		c[k] = Color(r["colours"][k])
	var look: Dictionary = person["look"]
	var g := func(k: String, d: float) -> float: return clampf(float(look.get(k, d)), 0.0, 1.0)
	var skin: Color = c["skin_light"].lerp(c["skin_dark"], g.call("skin_tone", 0.25))
	skin = skin.lerp(c["weathered"], 0.5 * g.call("weathered", 0.0))
	skin = skin.lerp(c["gaunt"], 0.25 * g.call("gaunt", 0.0))
	var dark: float = g.call("hair_dark", 0.5)
	var hair: Color = c["hair_light"].lerp(c["hair_dark"], dark)
	hair = hair.lerp(c["hair_red"], minf(1.0, 1.6 * g.call("hair_red", 0.0) * (1.0 - dark)))
	hair = hair.lerp(c["grey"], minf(1.0, 1.1 * g.call("grey", 0.0)))
	var iris: Color = c["eye_light"].lerp(c["eye_dark"], g.call("eye_dark", 0.3))
	iris = iris.lerp(c["eye_green"], g.call("eye_green", 0.0))
	return {"skin": skin, "hair": hair, "iris": iris, "white": c["eye_white"], "pupil": c["pupil"], "ruddy": c["ruddy"]}


## 32-bits FNV-1a av teksten
static func fnv1a(text: String) -> int:
	var h := 2166136261
	for byte in text.to_utf8_buffer():
		h = ((h ^ byte) * 16777619) & 0xFFFFFFFF
	return h


## Delene en person har på seg, med farger og hårets mål
static func wear(person: Dictionary, r: Dictionary) -> Dictionary:
	var w: Dictionary = r["wear"]
	var look: Dictionary = person["look"]
	var male: bool = person["sex"] == "male"
	var age := float(person["age"])
	var grown := age >= float(w["child_until"])
	var kind := ("man" if male else "woman") if grown else ("boy" if male else "girl")
	var pick := func(options: Array, part: String) -> Variant:
		return options[fnv1a("%s:%s" % [person["id"], part]) % options.size()]
	var beard := float(look.get("beard", 0.0)) if kind == "man" else 0.0
	var on: Array = (pick.call(w["hair"][kind], "hair") as Array).duplicate()
	var b: Dictionary = w["beard"]
	if beard >= float(b["min"]):
		var band := 0 if age < float(b["young"]) else (1 if age < float(b["grown"]) else 2)
		on += pick.call(b["by_age"][band], "beard")
	on += pick.call(w["clothes"][kind], "clothes")
	var head: Array = pick.call(w["headwear"][kind], "headwear")
	on += head
	var cols := {}
	for m in w["colours"]:
		cols[m] = Color(pick.call(w["colours"][m], m))
	var rc: Dictionary = w["recede"]
	var recede := 0.0
	if kind == "man":
		recede = clampf((age - float(rc["from"])) / float(rc["over"]), 0.0, 1.0) * 2.0 \
			* (1.0 - float(look.get("hairline", 0.5))) * float(rc["gain"])
		recede = clampf(recede, 0.0, float(rc["most"]))
	return {"pieces": on, "colours": cols, "covered": not head.is_empty(), "recede": recede,
		"crown": recede * float(rc["crown"]), "stubble": float(w["stubble"]) * beard,
		"curl": clampf(float(look.get("hair_curl", 0.5)), 0.0, 1.0),
		"thick": clampf(float(look.get("hair_thick", 0.5)), -0.5, 1.5)}


func set_mask_pass(on: bool) -> void:
	for m in _all:
		m.set_shader_parameter("mask_pass", on)


func apply(person: Dictionary) -> void:
	var w := weights(person, rig)
	var dressed := wear(person, rig)
	var cols := colours(person, rig)
	for mi in [mesh] + _pieces.values():
		for key in w:
			var i: int = mi.find_blend_shape_by_name(key)
			if i >= 0:
				mi.set_blend_shape_value(i, w[key])
	for piece in _pieces:
		var mi: MeshInstance3D = _pieces[piece]
		mi.visible = dressed["pieces"].has(piece)
		if not mi.visible:
			continue
		var scalp := _scalp.has(piece)
		for i in mi.get_surface_override_material_count():
			var m: ShaderMaterial = mi.get_surface_override_material(i)
			var part: String = m.get_meta("part")
			if part == "hair":
				m.set_shader_parameter("hair", cols["hair"])
				m.set_shader_parameter("skin", cols["skin"])
				m.set_shader_parameter("recede", dressed["recede"] if scalp else 0.0)
				m.set_shader_parameter("crown", dressed["crown"] if scalp else 0.0)
				m.set_shader_parameter("curl", dressed["curl"])
				m.set_shader_parameter("thick", dressed["thick"])
				m.set_shader_parameter("shell", scalp and not piece in ["braid", "knot"])
				m.set_shader_parameter("pressed", dressed["covered"])
			else:
				m.set_shader_parameter("colour", dressed["colours"].get(part, Color(0.6, 0.55, 0.5)))
				m.set_shader_parameter("pattern", 1 if part == "kofte" else 0)
				m.set_shader_parameter("pattern_colour", dressed["colours"]["kofte_pattern"])
	var look: Dictionary = person["look"]
	var s: Dictionary = rig["skin"]
	for k in s:
		if k != "brows":
			_skin.set_shader_parameter(k, Vector3(s[k][0], s[k][1], s[k][2]) if s[k] is Array else s[k])
	_skin.set_shader_parameter("skin", cols["skin"])
	_skin.set_shader_parameter("hair", cols["hair"])
	_skin.set_shader_parameter("ruddy_colour", cols["ruddy"])
	_skin.set_shader_parameter("ruddiness", maxf(0.0, float(look.get("ruddiness", 0.5))))
	_skin.set_shader_parameter("freckles", maxf(0.0, float(look.get("freckles", 0.0))))
	_skin.set_shader_parameter("stubble", dressed["stubble"])
	_skin.set_shader_parameter("brows", maxf(0.0, float(s["brows"]["base"])
		+ float(s["brows"]["thick"]) * float(look.get("hair_thick", 0.5))))
	for k in rig["eye"]:
		_eye.set_shader_parameter(k, rig["eye"][k])
	_eye.set_shader_parameter("white", cols["white"])
	_eye.set_shader_parameter("iris", cols["iris"])
	_eye.set_shader_parameter("pupil", cols["pupil"])
	_eye.set_shader_parameter("brown", smoothstep(0.35, 0.7, float(look.get("eye_dark", 0.3))))
