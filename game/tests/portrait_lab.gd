extends SceneTree
## M58: prøvebenk for portrettene – frisyrer, skjegg, klær, aldre og uttrykk som ark. Trenger vindu.
## Kjør: godot --path game --script res://tests/portrait_lab.gd -- --out=<mappe> [--only=ages] [--large]

var size := Vector2i(256, 320)


func _initialize() -> void:
	_run.call_deferred()


func _person(id: int, sex: String, age: float, over := {}, look := {}) -> Dictionary:
	var rng := RandomNumberGenerator.new()
	rng.seed = id
	var l := {}
	for k in ["face_width", "face_length", "jaw", "chin", "cheekbones", "nose_length", "nose_width", "nose_bridge", "mouth_width",
			"lips", "eye_spacing", "eye_size", "brow", "ears", "build", "ruddiness", "hairline"]:
		l[k] = clampf(rng.randfn(0.5, 0.16), 0.0, 1.0)
	l.merge({"skin_tone": 0.22, "hair_dark": 0.3, "hair_red": 0.1, "eye_dark": 0.15, "beard": 0.85, "freckles": 0.15,
		"grey": clampf((age - 40.0) / 30.0, 0.0, 1.0)}, true)
	l.merge(look, true)
	var p := {"id": id, "sex": sex, "age": age, "region": "Fjordland", "look": l}
	p.merge(over, true)
	return p


func _run() -> void:
	var out := "user://portrait_lab"
	var only := ""
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.substr(6)
		if a == "--large":
			size = Vector2i(384, 480)
		if a.begins_with("--only="):
			only = a.substr(7)
	DirAccess.make_dir_recursive_absolute(out)
	var sheets := {"hair": [], "brows": [], "scarf": [], "beards": [], "ages": [], "moods": [], "clothes": [], "folk": [], "marks": [], "mouths": [], "recede": []}
	for k in ["short01", "short02", "short04", "long01", "ponytail01", "braids", "braid_crown", "braid_bun"]:
		sheets["hair"].append([_person(3, "female" if not k.begins_with("short") else "male", 24.0, {}, {"hair_dark": 0.1 if k.ends_with("1") else 0.55}), {"hair": k, "beard": ""}])
	for k in 8:   # flettene på barn og gamle, under lue og skaut, på smale og brede hoder
		sheets["hair"].append([_person(70 + k, "female", [5.0, 9.0, 14.0, 40.0, 60.0, 78.0, 25.0, 25.0][k], {}, {"face_width": 0.1 if k % 2 else 0.9, "build": 0.9 if k % 3 == 0 else 0.3, "hair_dark": 0.13 * k}),
			{"hair": ["braids", "braid_crown", "braid_bun"][k % 3], "headwear": ["", "", "", "", "", "", "cap", "skaut"][k]} if k < 6 else {"hair": "braids", "headwear": "cap" if k == 6 else "skaut"}])
	for k in ["001", "008", "009", "012", "006", "010"]:
		sheets["brows"].append([_person(3, "male" if k in ["001", "008", "009", "012"] else "female", 24.0), {"brows": "brow" + k, "beard": "", "hair": "short04" if k in ["001", "008", "009", "012"] else "ponytail01"}])
	for k in 5:
		sheets["scarf"].append([_person(20 + k, "female", 20.0 + 14 * k), {"headwear": "skaut", "hair": "ponytail01", "head_colour": Color(["#e6dfd0", "#7c2d26", "#2f4a6b", "#d8ccb2", "#3a3a3c"][k])}])
	var n := 0
	for b in ["beard_full", "beard_short", "moustache", "sideburns", "beard_full"]:
		n += 1
		sheets["beards"].append([_person(5, "male", 34.0 if n < 5 else 70.0, {}, {"hair_dark": 0.7 if n % 2 else 0.1}), {"beard": b, "hair": "short04", "headwear": ""}])
	for k in 4:   # skjegg på ulike kjever og bygninger
		sheets["beards"].append([_person(40 + k, "male", 30.0 + 12 * k, {}, {"hair_dark": 0.25 * k, "build": 0.1 + 0.27 * k, "chin": 0.9 - 0.25 * k}),
			{"beard": "beard_short" if k % 2 else "beard_full", "hair": "short04", "headwear": "", "clothes": "tunic"}])
	for r in [45.0, 58.0, 70.0]:
		sheets["beards"].append([_person(11, "male", r, {}, {"hairline": 0.2, "hair_dark": 0.5}), {"beard": "", "headwear": ""}])
	for sex in ["male", "female"]:
		for age in [1.0, 4.0, 8.0, 12.0, 17.0, 30.0, 50.0, 78.0]:
			sheets["ages"].append([_person(7, sex, age), {"headwear": "", "clothes": "shift" if sex == "female" else "tunic"}])
	for m in ["neutral", "glad", "grim", "weary", "grief"]:
		sheets["moods"].append([_person(9, "female", 33.0, {"mood": m}), {"headwear": ""}])
	sheets["moods"].append([_person(9, "female", 33.0, {"mood": "weary"}, {"sick": 1.0}), {"headwear": ""}])
	sheets["moods"].append([_person(9, "female", 33.0, {}, {"gaunt": 1.0}), {"headwear": ""}])
	sheets["moods"].append([_person(9, "female", 33.0, {}, {"cold": 1.0}), {"headwear": ""}])
	for c in ["shirt", "tunic", "sweater", "jacket"]:
		sheets["clothes"].append([_person(13, "male", 30.0), {"clothes": c, "beard": ""}])
	for k in 3:
		sheets["clothes"].append([_person(16 + k, "male", 25.0 + 22 * k), {"clothes": ["jacket", "shirt", "sweater"][k], "headwear": "hat", "head_colour": Color(["#4f3826", "#6b4a30", "#7a5a3c"][k])}])
	for c in ["blouse", "shift", "sweater"]:
		sheets["clothes"].append([_person(14, "female", 30.0), {"clothes": c, "hair": "long01"}])
	sheets["clothes"].append([_person(15, "male", 40.0, {"dress": {"farmer": false}}), {"clothes": "shirt", "headwear": "hat", "patched": 0.22}])
	sheets["clothes"].append([_person(15, "male", 40.0), {"clothes": "sweater", "headwear": "cap"}])
	sheets["clothes"].append([_person(14, "female", 30.0), {"clothes": "sweater", "headwear": "cap", "hair": "ponytail01"}])
	for k in 16:
		sheets["folk"].append([_person(100 + k, "male" if k % 2 else "female", 16.0 + k * 4.0, {"dress": {"winter": k % 3 == 0, "farmer": k % 4 != 1}},
			{"hair_dark": fmod(k * 0.37, 1.0), "eye_dark": fmod(k * 0.61, 1.0), "freckles": fmod(k * 0.45, 1.0), "hair_red": 0.9 if k % 5 == 2 else 0.1}), {}])
	for m in [[], ["scar"], ["burn"], ["pox"], ["frost"]]:
		sheets["marks"].append([_person(9, "female", 33.0, {"marks": m}), {"headwear": "", "hair": "ponytail01"}])
	for m in [["scar"], ["burn"], ["pox"], ["frost"]]:
		sheets["marks"].append([_person(5, "male", 52.0, {"marks": m}, {"weathered": 0.8}), {"headwear": "", "hair": "short04", "beard": "beard_short"}])
	sheets["marks"].append([_person(7, "male", 9.0, {"marks": ["scar", "pox"]}), {"headwear": ""}])
	for k in 5:
		sheets["marks"].append([_person(30, "male", 45.0, {}, {"weathered": 0.25 * k}), {"headwear": "", "beard": ""}])
	for k in 10:   # skjegg rundt munnen: leppeformer, aldre, uttrykk
		sheets["mouths"].append([_person(60 + k, "male", [25.0, 34.0, 48.0, 62.0, 80.0][k % 5], {"mood": ["neutral", "glad", "grim", "weary", "grief"][k % 5]},
			{"lips": [0.1, 0.9][k % 2], "mouth_width": [0.1, 0.5, 0.9][k % 3], "hair_dark": 0.2 * (k % 5)}),
			{"beard": ["beard_full", "beard_short", "moustache"][k % 3], "hair": "short04", "headwear": ""}])
	for k in 10:   # viker: alder, frisyre, hårfeste, med og uten hatt
		sheets["recede"].append([_person(80 + k, "male", [44.0, 52.0, 60.0, 68.0, 76.0][k % 5], {}, {"hairline": [0.2, 0.5, 0.8][k % 3], "hair_dark": 0.15 * (k % 6)}),
			{"beard": "", "headwear": "" if k < 5 else "hat"}])
	var stage := PortraitStage.new()
	root.add_child(stage)
	await process_frame
	for name in sheets:
		if only != "" and name != only:
			continue
		var list: Array = sheets[name]
		var cols := 8 if list.size() > 10 or list.size() == 8 else mini(list.size(), 5)
		var sheet := Image.create(cols * (size.x + 4), ceili(list.size() / float(cols)) * (size.y + 4), false, Image.FORMAT_RGB8)
		for k in list.size():
			stage.rig.force = list[k][1]
			var img: Image = await stage.render(list[k][0], size)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, size), Vector2i((k % cols) * (size.x + 4), (k / cols) * (size.y + 4)))
		sheet.save_png(out.path_join("lab_%s.png" % name))
	print("LAB OK")
	quit(0)
