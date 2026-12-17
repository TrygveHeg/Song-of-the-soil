extends SceneTree
## M58 fase 0: prøvearket – to foreldre, tre barn i ulik alder og én fra en annen region, som kort og stort portrett.
## Trenger vindu (tegner på skjermkortet).
## Kjør: godot --path game --script res://tests/portrait_sheet.gd -- --out=<mappe>

const CARD := Vector2i(128, 160)
const LARGE := Vector2i(384, 480)

var _fail := 0


func _initialize() -> void:
	_run.call_deferred()


func _check(ok: bool, what: String) -> void:
	if not ok:
		_fail += 1
		printerr("FEIL: ", what)


func _village(w: SotsWorld, site: Dictionary, rng_seed: int) -> SotsSettlement:
	var v: SotsValley = w.generate_valley(int(site["x"]), int(site["y"]))
	var info := v.get_info()
	var mid := Vector2i(int(info["width"]) / 2, int(info["height"]) / 2)
	for r in range(0, mini(mid.x, mid.y) - 20, 20):
		for d: Vector2i in [Vector2i(r, 0), Vector2i(-r, 0), Vector2i(0, r), Vector2i(0, -r), Vector2i(r, r), Vector2i(-r, -r)]:
			var s := SotsSettlement.new()
			if s.start(v, mid.x + d.x, mid.y + d.y, PeopleData.load_all(), rng_seed):
				return s
	return null


## Paret med flest barn: [far, mor, barn …]
func _family(s: SotsSettlement) -> Array:
	var best: Array = []
	for id in s.get_person_count():
		var t := s.get_family_tree(id)
		var kids: Array = t["children"]
		var mate: Array = t["partner"]
		if s.get_person(id)["sex"] != "man" or kids.size() + 2 <= best.size() or mate.is_empty():
			continue
		best = [id, int(mate[0]["id"])]
		for k in kids:
			best.append(int(k["id"]))
	return best


func _run() -> void:
	var out := "user://portrait_sheet"
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.substr(6)
	DirAccess.make_dir_recursive_absolute(out)
	var w := SotsWorld.new()
	w.generate(42, {})
	var sites: Array = w.get_start_sites()
	var home: Dictionary = sites[0]
	var away: Dictionary = {}
	for site in sites:
		if site["region"] != home["region"] and (away.is_empty() or site["region"] == "North Coast"):
			away = site
	var s: SotsSettlement
	var family: Array = []
	for rng_seed in range(1, 12):
		s = _village(w, home, rng_seed)
		_check(s != null, "ingen plass til bygda")
		if s == null:
			break
		family = _family(s)
		if family.size() >= 5:
			break
	_check(family.size() >= 5, "fant ingen familie med tre barn")
	var other := _village(w, away, 5)
	_check(other != null, "ingen plass til bygda i den andre regionen")
	if _fail > 0:
		quit(1)
		return
	var ages := [42.0, 39.0, 19.0, 10.0, 4.0]
	var people: Array = []
	for k in 5:
		people.append(s.get_look_at_age(family[k], ages[k]))
	var brown := 0                          # helst en brunøyd mann: øynene skal ha blikk også der
	for id in other.get_person_count():
		var l := other.get_look(id)
		if l["sex"] == "male" and float(l["look"]["eye_dark"]) > 0.6:
			brown = id
			break
	people.append(other.get_look_at_age(brown, 62.0))
	for p in people:
		_check((p["look"] as Dictionary).size() == 32, "look mangler verdier: %d" % (p["look"] as Dictionary).size())
		p.erase("key")                      # 64 bit, ikke plass i JSON-tall
		print(p["id"], " ", p["sex"], " ", p["age"], " ", p["region"], " hår ", p["look"].get("hair_dark"), " øyne ", p["look"].get("eye_dark"))
	var f := FileAccess.open(out.path_join("looks.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(people, " "))
	f.close()

	var stage := PortraitStage.new()
	root.add_child(stage)
	await process_frame
	for k in people.size():
		for step in ["", "raw", "mask"]:
			stage.size = LARGE
			var img: Image = await stage.render(people[k], step)
			img.save_png(out.path_join("ny_%d_stor%s.png" % [k, "" if step == "" else "_" + step]))
		stage.size = CARD
		var t0 := Time.get_ticks_usec()
		var card: Image = await stage.render(people[k])
		print("kort ", k, ": ", (Time.get_ticks_usec() - t0) / 1000, " ms")
		card.save_png(out.path_join("ny_%d_kort.png" % k))
		var again: Image = await stage.render(people[k])
		_check(card.get_data() == again.get_data(), "samme look ga et annet bilde")
	print("PORTRETTARK OK" if _fail == 0 else "PORTRETTARK FEILET")
	quit(0 if _fail == 0 else 1)
