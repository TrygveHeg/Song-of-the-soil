extends SceneTree
## Datterbygdsjekken (M73): styreren spiller morbygda ett år og datterbygda det neste, sjøveien og over land.
## Består når alle datterbygdene lever etter ett år. Tar rundt fire minutter for 16 seeds.
## Kjør: godot --headless --path game --script res://tests/daughter_check.gd -- --seeds=42,7,2026
## Slekta som bryter opp (M77): -- --family=1 --mother=10 --years=6 (morbygda i ti år, så den nye dalen i seks).

const DIRS := [Vector2i(3, 0), Vector2i(0, 3), Vector2i(-3, 0), Vector2i(0, -3)]
const TILES := [Vector2i(500, 500), Vector2i(300, 500), Vector2i(700, 500), Vector2i(500, 300), Vector2i(500, 700)]


func _found(w: SotsWorld, cell: Vector2i, data: Dictionary, sd: int, mother: SotsSettlement, sea: bool, family: int) -> SotsSettlement:
	for d in DIRS:
		var v: SotsValley = w.generate_valley(cell.x + d.x, cell.y + d.y)
		if v == null:
			continue
		for t in TILES:
			var s := SotsSettlement.new()
			if s.found_daughter(v, t.x, t.y, data, sd, mother, sea, family):
				return s
	return null


func _initialize() -> void:
	var seeds: Array = [42, 7, 2026, 1, 2, 3, 4, 5, 6, 8, 11, 12, 13, 14, 15, 16]
	var family := false
	var mother_years := 1
	var years := 1
	for a in OS.get_cmdline_user_args():
		if a == "--family=1":
			family = true
		if a.begins_with("--mother="):
			mother_years = int(a.substr(9))
		if a.begins_with("--years="):
			years = int(a.substr(8))
		if a.begins_with("--seeds="):
			seeds = Array(a.substr(8).split(",")).map(func(x): return int(x))
	var data := PeopleData.load_all()
	var died := 0
	for sea in [true, false]:
		var before := 0
		var after := 0
		for sd in seeds:
			var w := SotsWorld.new()
			w.generate(sd, {})
			var st: Dictionary = w.get_start_sites()[sd % 5]
			var cell := Vector2i(int(st["x"]), int(st["y"]))
			var m := SotsSettlement.new()
			if not m.start(w.generate_valley(cell.x, cell.y), 500, 500, data, sd):
				continue
			m.set_steward(1)
			m.step(24000 * mother_years + 24000 * 100 / 365)
			var s := _found(w, cell, data, sd, m, sea, m.get_place() if family else -1)
			if s == null:
				print("ingen plass: seed ", sd)
				continue
			s.set_steward(1)
			var n := s.get_alive_count()
			var each := []
			for y in years:
				s.step(24000)
				each.append(s.get_alive_count())
			before += n
			after += s.get_alive_count()
			died += int(s.get_alive_count() == 0)
			print("%s seed %d: %d -> %s" % ["sjø " if sea else "land", sd, n, ", ".join(each)])
			var why := {}
			for p in s.get_roster():
				if p["dead"]:
					why[p.get("cause", "")] = int(why.get(p.get("cause", ""), 0)) + 1
			if family:
				print("    borte: ", why)
		print("SUM %s: %d -> %d" % ["sjøveien" if sea else "over land", before, after])
	print("DATTERBYGDSJEKK ", "OK" if died == 0 else "IKKE BESTÅTT: %d døde ut" % died)
	quit(0 if died == 0 else 1)
