extends SceneTree
## M52: rovdyr i dalvisningen – ulvegrava i menyen, trykket fra dalen, vernlinja i fjøsvinduet, hunden som vare,
## oversikten og hendelsesteksten. Headless.
## Kjør: godot --headless --path game --script res://tests/predator_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _find_place(s: SotsSettlement, type_id: String, start: Vector2i, w := -1, h := -1) -> Vector2i:
	for r in 60:
		for y in range(start.y - r, start.y + r + 1):
			for x in range(start.x - r, start.x + r + 1):
				if maxi(absi(x - start.x), absi(y - start.y)) == r and s.can_place(type_id, x, y, w, h):
					return Vector2i(x, y)
	return Vector2i(-1, -1)


func _make(s: SotsSettlement, type_id: String, near: Vector2i, w: int, h: int) -> int:
	var p := _find_place(s, type_id, near, w, h)
	assert(p.x >= 0, "fant ingen plass til " + type_id)
	s.place_building(type_id, p.x, p.y, w, h, 0, PackedByteArray())
	s.step(1)
	var id := s.get_building_at(p.x, p.y)
	assert(id >= 0)
	s.debug_finish_building(id)
	return id


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	var ids := {}
	for t in s.get_building_types():
		ids[t["id"]] = t
	assert(ids.has("ulvegrav") and ids["ulvegrav"]["wolf_trap"])
	assert(BuildCatalog.BUILD_HELP.has("ulvegrav"))
	var pr: Dictionary = s.get_predators()
	print("rovdyr i fjorddalen: ", pr)
	assert(float(pr["wolf"]) >= 0.0 and float(pr["wolf"]) <= 1.0 and float(pr["bear"]) > 0.0)
	assert(int(pr["taken_year"]) == 0 and int(pr["dogs"]) == 0)
	# Fjøs med kyr: vernlinja i byggvinduet (kyrne beiter hjemme)
	var o: Vector2i = s.get_origin()
	var barn := _make(s, "fjos", o + Vector2i(14, 0), 4, 3)
	s.debug_set_drover_days(0)
	s.buy_cow(barn)
	s.step(2)
	var b: Dictionary = s.get_buildings()[barn]
	assert(b["pastured"])
	var line: String = view.predator_line(b)
	print(line)
	assert(line.begins_with("Predators: wolf ") and line.ends_with("protection 30 %"))   # folk i nærheten
	# Ulvegrav i nærheten gir 30 % til
	_make(s, "ulvegrav", o + Vector2i(14, 6), 2, 2)
	b = s.get_buildings()[barn]
	assert(absf(float(b["predator_guard"]) - 0.6) < 0.001)
	assert(view.predator_line(b).ends_with("protection 60 %"))
	# Hunden er en vare som kan kjøpes
	assert(InfoText.GOOD_NAMES["hund"] == "Herding dog")
	var found := false
	for g in s.get_trade()["goods"]:
		found = found or g["id"] == "hund"
	assert(found)
	assert("Animals taken by predators this year: 0" in view.overview_text())
	view.buildings_layer.queue_redraw()
	await process_frame
	print("ROVDYRTEST OK")
	quit(0)
