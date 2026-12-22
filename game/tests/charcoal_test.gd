extends SceneTree
## M49: kolmile og tjære i dalvisningen – byggene i menyen, grunnen når det mangler furuskog,
## blesterovnens kull i byggvinduet, byggevalget «Tarred roof» og tegningen. Headless.
## Kjør: godot --headless --path game --script res://tests/charcoal_test.gd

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


func _make(s: SotsSettlement, type_id: String, near: Vector2i, w: int, h: int, opts := 0) -> int:
	var p := _find_place(s, type_id, near, w, h)
	assert(p.x >= 0, "fant ingen plass til " + type_id)
	s.place_building(type_id, p.x, p.y, w, h, opts, PackedByteArray())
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
	assert(ids.has("kolmile") and ids.has("tjarebrenneri"))
	assert(ids["tjarebrenneri"]["pine"])
	for k in ["kolmile", "tjarebrenneri"]:
		assert(BuildCatalog.BUILD_HELP.has(k))
		var found := false
		for c in BuildCatalog.BUILD_CATEGORIES:
			found = found or k in c[1]
		assert(found)
	var o: Vector2i = s.get_origin()
	# Tjærebrenneriet: fjorddalen har nok furuskog nær bygda (avslaget uten furu testes i kjernen)
	var tar_spot := _find_place(s, "tjarebrenneri", o + Vector2i(0, -12), 3, 3)
	assert(tar_spot.x >= 0)
	assert(s.get_place_reason("tjarebrenneri", tar_spot.x, tar_spot.y, 3, 3) == "")
	_make(s, "tjarebrenneri", o + Vector2i(0, -12), 3, 3)
	# Kolmila står og blesterovnen viser kullet i byggvinduet
	var kiln := _make(s, "kolmile", o + Vector2i(12, 0), 3, 3)
	var oven := _make(s, "blesterovn", o + Vector2i(-12, 0), 2, 2)
	var ob: Dictionary = s.get_buildings()[oven]
	assert(int(ob["mill_extra_n"]) == 2 and ob["mill_extra"] == "kull")
	var lines: Array[String] = InfoText.mill_lines(ob)
	print("blesterovn: ", lines)
	assert("Charcoal inside: 0 (2 per batch)" in lines)
	assert(s.get_buildings()[kiln]["mill_tended"])
	# Tjærebredd tak: valget finnes for tømmerhuset, taket venter på tjære
	var tar_opt := false
	for row in BuildCatalog.PLAN_OPTIONS:
		tar_opt = tar_opt or (row[0] == BuildCatalog.OPT_TAR)
	assert(tar_opt)
	var house := _make(s, "tommerhus", o + Vector2i(0, 14), 3, 3, BuildCatalog.OPT_TAR)
	var hb: Dictionary = s.get_buildings()[house]
	assert(int(hb["tar_need"]) == 1 and int(hb["tar"]) == 0)
	view.buildings_layer.queue_redraw()
	await process_frame
	assert(InfoText.GOOD_NAMES["kull"] == "Charcoal" and InfoText.GOOD_NAMES["tjaere"] == "Tar")
	print("KULLTEST OK")
	quit(0)
