class_name PortraitRig
extends Node3D
## M58: hodet i portrettet. apply(person) setter formnøkler, farger, hår og klær etter rig.json ut fra det
## SotsSettlement.get_look(id) gir. Ingen tilfeldighet og ingen spillregler her. Delene lastes første gang de trengs.

const HEAD := "res://portrait/models/head.glb"
const WEAR := "res://portrait/models/wear/%s.glb"
const TEX := "res://portrait/textures/%s"
const RIG := "res://portrait/rig.json"
const SKIN := preload("res://portrait/skin.gdshader")
const EYE := preload("res://portrait/eye.gdshader")
const HAIR := preload("res://portrait/hair.gdshader")
const BEARD := preload("res://portrait/beard.gdshader")
const CLOTH := preload("res://portrait/cloth.gdshader")

const BEARD_LAYERS := 24
const SHELLS := ["beard", "fringe"]      # hår på huden, tegnet i BEARD_LAYERS lag

var rig: Dictionary = {}
var mesh: MeshInstance3D
var _skin: ShaderMaterial
var _eye: ShaderMaterial
var _pieces: Dictionary = {}          # delens navn -> MeshInstance3D
var mood_weights: Dictionary = {}     # uttrykkets formnøkler etter siste apply()
var _shown: Array = []
var _base := Transform3D.IDENTITY
var force: Dictionary = {}            # bare for prøvebenken: overstyrer wear()


func _ready() -> void:
	rig = JSON.parse_string(FileAccess.get_file_as_string(RIG))
	mesh = _load_mesh(HEAD)
	for i in mesh.mesh.get_surface_count():
		var m := ShaderMaterial.new()
		if mesh.mesh.surface_get_material(i).resource_name.begins_with("skin"):
			m.shader = SKIN
			_skin = m
		else:
			m.shader = EYE
			_eye = m
		mesh.set_surface_override_material(i, m)


func _load_mesh(path: String) -> MeshInstance3D:
	var scene: Node = (load(path) as PackedScene).instantiate()
	add_child(scene)
	return scene.find_children("*", "MeshInstance3D", true, false)[0]


func _piece(piece: String, hairy: bool) -> MeshInstance3D:
	if _pieces.has(piece):
		return _pieces[piece]
	var mi := _load_mesh(WEAR % piece)
	var m := ShaderMaterial.new()
	m.shader = BEARD if piece in SHELLS else (HAIR if hairy else CLOTH)
	if piece in SHELLS:
		pass
	elif hairy:
		var file := (piece + ".png" if piece == "lashes" or piece.begins_with("brow") else "hair_%s.png" % ("ponytail01" if piece.begins_with("braid") else piece))
		m.set_shader_parameter("folds", 0.75 if piece.begins_with("braid") else 0.0)
		m.set_shader_parameter("tex", load(TEX % file))
	elif piece in rig["wear"]["textured"]:
		m.set_shader_parameter("has_tex", true)
		m.set_shader_parameter("tex", load(TEX % ("cloth_%s.jpg" % piece)))
		if ResourceLoader.exists(TEX % ("cloth_%s_n.jpg" % piece)):
			m.set_shader_parameter("normal_tex", load(TEX % ("cloth_%s_n.jpg" % piece)))
		else:
			m.set_shader_parameter("normal_depth", 0.0)
	m.set_shader_parameter("scarf", piece == "skaut")
	mi.set_surface_override_material(0, m)
	_pieces[piece] = mi
	if piece in SHELLS:                      # samme hud i mange lag utenpå hverandre
		for k in range(1, BEARD_LAYERS):
			var lag := MeshInstance3D.new()
			lag.mesh = mi.mesh
			var lm := m.duplicate() as ShaderMaterial
			lag.set_surface_override_material(0, lm)
			lm.set_shader_parameter("layer", k / (BEARD_LAYERS - 1.0))
			mi.add_child(lag)
	return mi


## Kroppsformene etter kjønn og alder: baby, barn, voksen og gammel, glidende. Summen er 1; mannen på 25 er utgangspunktet.
static func body_weights(male: bool, age: float, a: Dictionary) -> Dictionary:
	var out := {"baby": 0.0, "child": 0.0, "young": 0.0, "old": 0.0}
	if age < float(a["child"]):
		var t := clampf((age - float(a["baby"])) / (float(a["child"]) - float(a["baby"])), 0.0, 1.0)
		t = sqrt(t)                       # de første årene endrer mest
		out["baby"] = 1.0 - t
		out["child"] = t
	elif age < float(a["young"]):
		var t := (age - float(a["child"])) / (float(a["young"]) - float(a["child"]))
		out["child"] = 1.0 - t
		out["young"] = t
	else:
		var t := clampf((age - float(a["old_from"])) / (float(a["old"]) - float(a["old_from"])), 0.0, 1.0)
		out["young"] = 1.0 - t
		out["old"] = t
	var keys := {}
	for k in out:
		for sex in ["male", "female"]:
			if sex + k != "maleyoung":
				keys["%s_%s" % [sex, k]] = out[k] if (sex == "male") == male else 0.0
	return keys


static func weights(person: Dictionary, r: Dictionary) -> Dictionary:
	var look: Dictionary = person["look"]
	var age := float(person["age"])
	var a: Dictionary = r["age"]
	var out := body_weights(person["sex"] == "male", age, a)
	var traits := lerpf(float(a["traits_from"]), 1.0, clampf(age / float(a["young"]), 0.0, 1.0))
	for channel in r["channels"]:
		var v := (float(look.get(channel, 0.5)) - 0.5) / 0.9 * traits
		out[r["channels"][channel][0]] = clampf(v, 0.0, 1.0)
		out[r["channels"][channel][1]] = clampf(-v, 0.0, 1.0)
	out["gaunt"] = clampf(float(look.get("gaunt", 0.0)), 0.0, 1.0)
	for m in r["moods"]:
		out[r["moods"][m][0]] = float(r["moods"][m][1]) if person.get("mood", "") == m else 0.0
	return out


static func colours(person: Dictionary, r: Dictionary) -> Dictionary:
	var c := {}
	for k in r["colours"]:
		c[k] = Color(r["colours"][k])
	var look: Dictionary = person["look"]
	var g := func(k: String, d: float) -> float: return clampf(float(look.get(k, d)), 0.0, 1.0)
	var skin: Color = c["skin_light"].lerp(c["skin_dark"], g.call("skin_tone", 0.25))
	skin = skin.lerp(c["weathered"], 0.5 * g.call("weathered", 0.0))
	var dark: float = g.call("hair_dark", 0.5)
	if float(person["age"]) < 12.0:          # barn er lysere i håret enn de blir
		dark = maxf(0.0, dark - 0.14 * (1.0 - float(person["age"]) / 12.0))
	var hair: Color = c["hair_light"].lerp(c["hair_dark"], sqrt(dark))
	hair = hair.lerp(c["hair_red"], minf(1.0, 1.6 * g.call("hair_red", 0.0) * (1.0 - dark)))
	var iris: Color = c["eye_light"].lerp(c["eye_dark"], g.call("eye_dark", 0.3))
	iris = iris.lerp(c["eye_green"], g.call("eye_green", 0.0))
	return {"skin": skin, "hair": hair, "iris": iris, "white": c["eye_white"], "pupil": c["pupil"],
		"ruddy": c["ruddy"], "grey": c["grey"]}


## 32-bits FNV-1a av teksten
static func fnv1a(text: String) -> int:
	var h := 2166136261
	for byte in text.to_utf8_buffer():
		h = ((h ^ byte) * 16777619) & 0xFFFFFFFF
	return h


## Det en person har på seg: {hair, brows, beard, clothes, headwear, colour, head_colour, patched, recede}
static func wear(person: Dictionary, r: Dictionary) -> Dictionary:
	var w: Dictionary = r["wear"]
	var look: Dictionary = person["look"]
	var dress: Dictionary = person.get("dress", {})
	var male: bool = person["sex"] == "male"
	var age := float(person["age"])
	var kind := ("man" if male else "woman") if age >= float(w["child_until"]) else ("boy" if male else "girl")
	var pick := func(options: Array, part: String) -> Variant:
		return options[fnv1a("%s:%s" % [person["id"], part]) % options.size()]
	var out := {"hair": pick.call(w["hair"][kind if age >= 2.5 else "baby"], "hair"),
		"brows": pick.call(w["brows"]["man" if male else "woman"], "brows"), "beard": "", "recede": 0.0}
	if kind == "man" and float(look.get("beard", 0.0)) >= float(w["beard"]["min"]) and age >= 18.0:
		var b: Dictionary = w["beard"]
		out["beard"] = pick.call(b["by_age"][0 if age < float(b["young"]) else (1 if age < float(b["grown"]) else 2)], "beard")
	var season := "winter" if dress.get("winter", false) else "summer"
	var has_wool: bool = dress.get("wool", true)
	out["clothes"] = pick.call(w["clothes"][kind][season if season == "summer" or has_wool else "cold"], "clothes")
	out["headwear"] = pick.call(w["headwear"][kind][season], "headwear") if age >= 2.5 else ""
	if out["headwear"] == "cap" and not has_wool:
		out["headwear"] = ""
	if age < 5.0:
		out["clothes"] = pick.call(w["clothes"]["baby"], "clothes")
	var farmer: bool = dress.get("farmer", true)
	var wool: Array = w["wool_dyed"] if farmer else w["wool_plain"]
	var cloth: Array = w["linen"]
	if out["clothes"] == "sweater":
		cloth = wool
	elif out["clothes"] == "jacket":
		cloth = w["leather"] if dress.get("leather", false) else wool
	elif farmer and not male and out["clothes"] == "blouse":
		cloth = wool
	out["colour"] = Color(pick.call(cloth, "cloth"))
	out["head_colour"] = Color(pick.call(w["leather"] if out["headwear"] == "hat" else (w["scarf"] if out["headwear"] == "skaut" else w["headcolour"] if farmer else w["wool_plain"]), "head"))
	out["patched"] = 0.0 if farmer else 0.22
	if kind == "man":
		var rc: Dictionary = w["recede"]
		out["recede"] = clampf((age - float(rc["from"])) / float(rc["over"]), 0.0, 1.0) \
			* clampf(1.6 * (1.0 - float(look.get("hairline", 0.5))), 0.0, 1.2) * float(rc["most"])
		if out["recede"] >= float(rc["bald_from"]):      # bare kransen er igjen, tettklipt: den tegnes på huden
			out["recede"] = 0.86
			out["fringe"] = true
		if out["recede"] >= float(rc["thin_from"]):      # tynt hår kjemmes flatt
			out["hair"] = rc["bald_hair"]
	if out.get("fringe", false):
		out["hair"] = ""
	if out["headwear"] == "skaut":
		out["hair"] = pick.call(w["under_skaut"], "hair")
	elif out["headwear"] != "" and not male:
		out["hair"] = pick.call(w["under_cap"], "hair")
	return out


func apply(person: Dictionary) -> void:
	var look: Dictionary = person["look"]
	var age := float(person["age"])
	var on := wear(person, rig)
	on.merge(force, true)
	if on["headwear"] in ["hat", "cap"] and on["hair"] in ["short01", "short02"] and not force.has("hair"):
		on["hair"] = "short04"            # de piggete frisyrene blir trappetrinn der hodeplagget kutter
	var cols := colours(person, rig)
	var grey := clampf(float(look.get("grey", 0.0)), 0.0, 1.0)
	var worn: Array = [[on["hair"], true], [on["brows"], true], ["lashes", true], ["beard" if on["beard"] != "" else "", true],
		["fringe" if on.get("fringe", false) else "", true], [on["clothes"], false], [on["headwear"], false]]
	for mi in _pieces.values():
		mi.visible = false
	var shown: Array = [mesh]
	var cover: Array = rig["wear"]["cover"].get(on["headwear"], [9.0, 0.0])
	for item in worn:
		if item[0] == "":
			continue
		var mi := _piece(item[0], item[1])
		mi.visible = true
		shown.append(mi)
		shown.append_array(mi.get_children())
		var m: ShaderMaterial = mi.get_surface_override_material(0)
		if not item[1]:
			m.set_shader_parameter("colour", on["head_colour"] if item[0] == on["headwear"] else on["colour"])
			m.set_shader_parameter("patched", on["patched"] if item[0] == on["clothes"] else 0.0)
			m.set_shader_parameter("patch_colour", (on["colour"] as Color).darkened(0.35))
			continue
		var scalp: bool = item[0] == on["hair"]
		var brows: bool = item[0] == on["brows"]
		m.set_shader_parameter("hair", (cols["hair"] as Color).darkened(0.25) if brows else (Color(0.12, 0.09, 0.07).lerp(cols["hair"], 0.35) if item[0] == "lashes" else cols["hair"]))
		m.set_shader_parameter("grey", cols["grey"])
		m.set_shader_parameter("grey_mix", grey * (0.5 if brows else 1.0) if item[0] != "lashes" else 0.0)
		if item[0] in SHELLS:
			var kind: Dictionary = rig["wear"]["fringe"] if item[0] == "fringe" else rig["wear"]["beard"]["kinds"][on["beard"]]
			var parts: Array = kind["parts"]
			for lag: MeshInstance3D in [mi] + mi.get_children():
				var lm: ShaderMaterial = lag.get_surface_override_material(0)
				lm.set_shader_parameter("parts", Vector3(parts[0], parts[1], parts[2]))
				lm.set_shader_parameter("reach", float(kind["reach"]))
				lm.set_shader_parameter("density", float(kind["density"]))
				for key in ["hair", "grey", "grey_mix"]:
					lm.set_shader_parameter(key, m.get_shader_parameter(key))
			continue
		m.set_shader_parameter("strength", 0.8 if item[0] == "lashes" else (0.9 if brows else 1.0))
		m.set_shader_parameter("recede", on["recede"] if scalp else 0.0)
		m.set_shader_parameter("above", float(cover[0]) - (0.014 if on["headwear"] == "skaut" else 0.0) if scalp else 9.0)
		m.set_shader_parameter("tilt", cover[1] if scalp else 0.0)
	_skin.set_shader_parameter("above", cover[0])
	_skin.set_shader_parameter("tilt", cover[1])
	# De minste rykkes nærmere, om øynene, som alle kroppsformene holdes ved
	var fr: Dictionary = rig["frame"]
	var body := body_weights(true, age, rig["age"])
	var zoom: float = 1.0 + float(fr["baby"]) * body["male_baby"] + float(fr["child"]) * body["male_child"]
	var eyes := Vector3(fr["eyes"][0], fr["eyes"][1], fr["eyes"][2])
	_base = Transform3D(Basis.from_scale(Vector3.ONE * zoom), eyes * (1.0 - zoom))
	transform = _base
	var w := weights(person, rig)
	for mi: MeshInstance3D in shown:
		for key in w:
			var i := mi.find_blend_shape_by_name(key)
			if i >= 0:
				mi.set_blend_shape_value(i, w[key])
	_shown = shown
	mood_weights = {}
	for m in rig["moods"]:
		mood_weights[rig["moods"][m][0]] = w[rig["moods"][m][0]]
	set_weight("blink", 0.0)
	_apply_skin(person, cols, on, age, grey)


## Én formnøkkel på hodet og alt det bærer (det levende portrettet: blunk og uttrykk)
func set_weight(key: String, value: float) -> void:
	for mi: MeshInstance3D in _shown:
		var i := mi.find_blend_shape_by_name(key)
		if i >= 0 and absf(mi.get_blend_shape_value(i) - value) > 0.001:
			mi.set_blend_shape_value(i, value)


## Pust: brystet hever seg, og hodet svaier så vidt
func breathe(time: float) -> void:
	var b: Dictionary = rig["breath"]
	var s := 0.5 - 0.5 * cos(TAU * time / float(b["seconds"]))
	var turn := deg_to_rad(float(b["turn_deg"])) * sin(TAU * time / float(b["turn_seconds"]))
	transform = Transform3D(Basis(Vector3.UP, turn).scaled(Vector3(1.0, 1.0 + float(b["rise"]) * s, 1.0)), Vector3.ZERO) * _base


func _apply_skin(person: Dictionary, cols: Dictionary, on: Dictionary, age: float, grey: float) -> void:
	var look: Dictionary = person["look"]
	var s: Dictionary = rig["skin"]
	for k in ["ruddy_strength", "lip_strength", "freckle_cells", "freckle_share", "ao", "ao_least", "sss", "bump", "tuck"]:
		_skin.set_shader_parameter(k, float(s[k]))
	# Hudteksturen glir fra ung over middelaldrende til gammel; barn har den glatte kvinnehuden
	var sex := "male" if person["sex"] == "male" and age >= 15.0 else "female"
	var worn := clampf(float(look.get("weathered", 0.0)), 0.0, 1.0)
	var marks: Array = Array(person.get("marks", []))
	_skin.set_shader_parameter("weathered", worn)
	# Hudteksturen har hår malt på sidene av hodet; på en skallet mann dempes den fra tinningene og opp
	_skin.set_shader_parameter("scalp", float(s["scalp_bald"]) if on.get("fringe", false) else 0.9)
	for k in ["scar", "burn", "pox", "frost"]:
		_skin.set_shader_parameter(k, 1.0 if k in marks else 0.0)
	age += worn * float(s["weathered_years"])          # rynkene kommer tidligere hos dem som er ute
	var t: Array = s["texture_ages"]
	var late := age > float(t[1])
	_skin.set_shader_parameter("tex_a", load(TEX % ("skin_%s_%s.jpg" % [sex, "middle" if late else "young"])))
	_skin.set_shader_parameter("tex_b", load(TEX % ("skin_%s_%s.jpg" % [sex, "old" if late else "middle"])))
	_skin.set_shader_parameter("tex_mix", clampf((age - float(t[1 if late else 0])) / (float(t[2 if late else 1]) - float(t[1 if late else 0])), 0.0, 1.0))
	_skin.set_shader_parameter("skin", cols["skin"])
	_skin.set_shader_parameter("hair", (cols["hair"] as Color).lerp(cols["grey"], grey))
	_skin.set_shader_parameter("ruddy_colour", cols["ruddy"])
	_skin.set_shader_parameter("ruddiness", clampf(float(look.get("ruddiness", 0.5)), 0.0, 1.0) + (0.35 if age < 12.0 else 0.0))
	_skin.set_shader_parameter("freckles", clampf(float(look.get("freckles", 0.0)), 0.0, 1.0))
	var cold := float(look.get("cold", 0.0))
	var weeping := 1.0 if person.get("mood", "") == "grief" else 0.0
	_skin.set_shader_parameter("flush", maxf(cold, 0.5 * weeping) * 1.2)
	_skin.set_shader_parameter("pale", maxf(float(look.get("sick", 0.0)), 0.6 * float(look.get("gaunt", 0.0))))
	var beard := float(look.get("beard", 0.0)) if person["sex"] == "male" else 0.0
	_skin.set_shader_parameter("stubble", beard * clampf((age - 15.0) / 6.0, 0.0, 1.0)
		* (float(s["stubble"]) if on["beard"] in ["beard_full", "beard_short"] else 0.35))
	for k in rig["eye"]:
		_eye.set_shader_parameter(k, float(rig["eye"][k]))
	for k in ["white", "iris", "pupil"]:
		_eye.set_shader_parameter(k, cols[k])
	_eye.set_shader_parameter("brown", smoothstep(0.35, 0.7, float(look.get("eye_dark", 0.3))))
	_eye.set_shader_parameter("redness", maxf(weeping, float(look.get("sick", 0.0))))
