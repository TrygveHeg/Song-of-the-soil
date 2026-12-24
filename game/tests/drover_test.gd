extends SceneTree
## M73: driftekaren med kjøpte dyr, varene til skipet mellom bygdene og lasset til en datterbygd over land. Headless.
## Kjør: godot --headless --path game --script res://tests/drover_test.gd (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _arg(key: String) -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--%s=" % key):
			return a.substr(key.length() + 3)
	return ""


func _make(s: SotsSettlement, type_id: String, near: Vector2i, reach := 60) -> int:
	for r in reach:
		for y in range(near.y - r, near.y + r + 1):
			for x in range(near.x - r, near.x + r + 1):
				if maxi(absi(x - near.x), absi(y - near.y)) == r and s.can_place(type_id, x, y):
					s.place_building(type_id, x, y)
					s.step(1)
					var id := s.get_building_at(x, y)
					s.debug_finish_building(id)
					return id
	return -1


func _good(t: Dictionary, id: String) -> int:
	for g in t["goods"]:
		if g["id"] == id:
			return int(g["index"])
	return -1


func _building(s: SotsSettlement, id: int) -> Dictionary:
	for b in s.get_buildings():
		if int(b["id"]) == id:
			return b
	return {}


func _shot(file: String) -> void:
	if _arg("out") == "":
		return
	for i in 20:
		await process_frame
	root.get_texture().get_image().save_png(_arg("out").path_join(file))


## Landruta nærmest midten av dalen med åpent hav like ved (-1 = ingen)
func _shore(v: SotsValley) -> Vector2i:
	var best := Vector2i(-1, -1)
	var best_d := INF
	for y in range(60, v.get_height() - 60, 10):
		for x in range(60, v.get_width() - 60, 10):
			if int(v.get_value("ground", x, y)) < 3:
				continue
			for d in [Vector2i(20, 0), Vector2i(-20, 0), Vector2i(0, 20), Vector2i(0, -20)]:
				if int(v.get_value("ground", x + d.x, y + d.y)) == 0 and int(v.get_value("ground", x + d.x / 2, y + d.y / 2)) == 0:
					var dist := Vector2(x - v.get_width() / 2.0, y - v.get_height() / 2.0).length()
					if dist < best_d:
						best = Vector2i(x, y)
						best_d = dist
	return best


func _run() -> void:
	DirAccess.remove_absolute("user://test_innstillinger.cfg")
	var data := PeopleData.load_all()
	var w := SotsWorld.new()
	w.generate(42, {})
	var view: ValleyView = null
	var shore := Vector2i(-1, -1)
	var valley: SotsValley = null
	var boat := -1
	for site in w.get_start_sites():   # et sted ved havet, der naustet kan stå
		valley = w.generate_valley(int(site["x"]), int(site["y"]))
		shore = _shore(valley)
		if shore.x < 0:
			continue
		view = VALLEY_SCENE.instantiate()
		view.setup(valley)
		root.add_child(view)
		await process_frame
		for k in 200:
			var d := shore + Vector2i(Vector2.from_angle(k * 0.9) * (10.0 + k * 0.4))
			if view.settle_at(d):
				boat = _make(view.settlement, "naust", shore, 40)
				break
		if boat >= 0:
			break
		view.queue_free()
		await process_frame
	assert(boat >= 0, "fant ikke et sted med naust")
	var s: SotsSettlement = view.settlement
	view.set_speed(0)
	var origin := Vector2i(s.get_origin())

	# To kyr bestilles: linja i byggvinduet, driftekaren på veien, dyra i fjøset og kornet betalt først da
	var barn := _make(s, "fjos", origin + Vector2i(12, 0))
	s.debug_add_goods(_good(s.get_trade(), "korn"), 400)
	var before := int(_building(s, barn)["cows"])
	assert(s.get_drover().is_empty())
	s.buy_cow(barn)
	s.buy_cow(barn)
	s.step(1)
	assert(int(_building(s, barn)["ordered"]) == 2 and int(_building(s, barn)["cows"]) == before)
	view._selected_building = barn
	view._update_building_panel()
	print(InfoText.drover_text(2, s.get_drover()))
	assert(view.building_text.text.contains("Ordered: 2 – the drover is here in about "), view.building_text.text)
	var seen := false
	var came := false
	var ordered_at := s.get_tick()
	for i in 4000:
		s.step(1)
		var dr := s.get_drover()
		if dr.has("pos") and not seen:
			seen = true
			assert(dr["animals"].size() == 2 and InfoText.drover_text(2, dr).contains("on his way"))
			for k in 150:
				s.step(1)
			view.refresh_buildings()
			view._refresh_animals()
			dr = s.get_drover()
			assert(view.animals_layer.drover.has("pos"))
			view.camera.position = dr["pos"]
			view.camera.zoom = Vector2(20, 20)
			await _shot("drover.png")
		for e in s.take_events():
			if String(e["text"]).begins_with("The drover brought"):
				came = true
				print(e["text"], " etter ", (s.get_tick() - ordered_at) * 365 / 24000, " dager")
				assert((s.get_tick() - ordered_at) * 365 / 24000 <= 25)
				assert(e["text"] == "The drover brought 2 cows", e["text"])
		if came:
			break
	assert(seen and came and s.get_drover().is_empty())
	assert(int(_building(s, barn)["cows"]) >= before + 2 and int(_building(s, barn)["ordered"]) == 0)

	# Skipet: lasten bestemmes først, folk bærer den til naustet, og skipet tar det som ligger der
	var other := SotsSettlement.new()
	assert(other.start(valley, origin.x, origin.y, data, 9))
	assert(_make(other, "naust", shore, 40) >= 0)
	other.set_steward(0)
	s.debug_add_goods(_good(s.get_trade(), "korn"), 500)
	assert(s.has_harbour() and other.has_harbour())
	assert(s.ship_to(other) == 0, "uten plan ligger det ikke noe ved naustet")
	s.plan_ship(other)
	s.step(8 * 66)
	var waiting := 0
	for n in _building(s, boat)["cargo_out"].values():
		waiting += int(n)
	var moved := s.ship_to(other)
	print("skipet tok ", moved, " av ", waiting, " varer ved naustet")
	assert(moved > 0 and moved <= waiting)

	# Datterbygd over land: mat for turen og litt tømmer, ikke fullt startlager
	s.debug_add_goods(_good(s.get_trade(), "korn"), 500)
	for by_sea in [false, true]:
		var d := SotsSettlement.new()
		var ok := false
		for k in 200:
			var at := Vector2i(500, 500) + Vector2i(Vector2.from_angle(k * 0.9) * k * 2.0)
			if d.found_daughter(valley, at.x, at.y, data, 5, s, by_sea):
				ok = true
				break
		assert(ok, "ingen datterbygd")
		var got := d.get_stock_totals()
		print("datterbygd ", "sjøveien" if by_sea else "over land", ": ", d.get_alive_count(), " folk, korn ", got["korn"], ", tømmer ", got["tommer"], ", ved ", got["ved"])
		assert(int(got["korn"]) > 0 and (by_sea or int(got["korn"]) <= d.get_alive_count() * 14))
		s.debug_add_goods(_good(s.get_trade(), "korn"), 500)
	print("DRIFTEKARTEST OK")
	quit()
