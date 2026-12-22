extends SceneTree
## M47: husbrann i dalvisningen – brønnen i byggemenyen, brannfare i planvinduet, et hus som brenner
## (hendelse, felt og tegning) og slukking. Headless.
## Kjør: godot --headless --path game --script res://tests/fire_test.gd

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


func _make(view: Node, type_id: String, near: Vector2i, w: int, h: int) -> int:
	var s: SotsSettlement = view.settlement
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
	var types: Array = s.get_building_types()
	var well_type := {}
	for t in types:
		if t["id"] == "bronn":
			well_type = t
	assert(not well_type.is_empty() and well_type["well"])
	assert(BuildCatalog.BUILD_HELP.has("bronn"))
	var o: Vector2i = s.get_origin()
	var house := _make(view, "tommerhus", o + Vector2i(14, 0), 3, 3)
	var hb: Dictionary = s.get_buildings()[house]
	var shed := _make(view, "vedskjul", Vector2i(int(hb["x"]) + 4, int(hb["y"])), 2, 2)
	# Brannfare: vedskjulet ligger innen 3 ruter fra huset
	assert(int(s.get_hazard(int(hb["x"]), int(hb["y"]), 3, 3)["fire_near"]) >= 2)
	# Tenn på huset: hendelse, felt, og bygningslaget tegner flammer uten feil
	s.debug_ignite(house)
	s.step(5)
	assert(float(s.get_buildings()[house]["fire"]) > 0.0)
	var started := false
	for e in s.take_events():
		started = started or String(e["text"]).begins_with("Fire! ")
	assert(started)
	view.refresh_buildings()
	await process_frame
	# Folk går for å slukke
	var fighting := false
	for t in 200:
		s.step(5)
		for k in s.get_job_kinds():
			fighting = fighting or int(k) == 30   # JobKind::FightFire
		if fighting:
			break
	assert(fighting, "ingen gikk for å slukke")
	var out := false
	var gone := false
	for t in 600:
		s.step(5)
		for e in s.take_events():
			out = out or String(e["text"]).ends_with(" is out")
			gone = gone or String(e["text"]).contains("burned down")
		if out or gone:
			break
	assert(out or gone)
	print("brann: slukket ", out, ", nedbrent ", gone, ", vedskjul ", s.get_buildings()[shed]["state"])
	view.queue_free()
	await process_frame
	print("BRANNTEST OK")
	quit()
