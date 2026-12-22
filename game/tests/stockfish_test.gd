extends SceneTree
## M48: tørrfisk i dalvisningen – hjellen i byggemenyen, plass på åpen mark, linjene i byggvinduet,
## tegningen og varen i handelen. Headless.
## Kjør: godot --headless --path game --script res://tests/stockfish_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _find_place(s: SotsSettlement, type_id: String, start: Vector2i, w := -1, h := -1) -> Vector2i:
	for r in 80:
		for y in range(start.y - r, start.y + r + 1):
			for x in range(start.x - r, start.x + r + 1):
				if maxi(absi(x - start.x), absi(y - start.y)) == r and s.can_place(type_id, x, y, w, h):
					return Vector2i(x, y)
	return Vector2i(-1, -1)


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	var rack_type := {}
	for t in s.get_building_types():
		if t["id"] == "hjell":
			rack_type = t
	assert(not rack_type.is_empty() and rack_type["fish_rack"])
	assert(BuildCatalog.BUILD_HELP.has("hjell"))
	var found := false
	for c in BuildCatalog.BUILD_CATEGORIES:
		found = found or "hjell" in c[1]
	assert(found)
	# Skogen gir en grunn i planvinduet; åpen mark finnes et sted nær bygda
	var o: Vector2i = s.get_origin()
	var p := _find_place(s, "hjell", o + Vector2i(10, 4), 4, 2)
	assert(p.x >= 0, "fant ingen åpen plass til hjellen")
	s.place_building("hjell", p.x, p.y, 4, 2, 0, PackedByteArray())
	s.step(1)
	var id := s.get_building_at(p.x, p.y)
	assert(id >= 0)
	s.debug_finish_building(id)
	var b: Dictionary = s.get_buildings()[id]
	assert(int(b["rack_capacity"]) == 40 and int(b["rack_fish"]) == 0)
	assert("Empty" in InfoText.stockfish_lines(b)[0])
	s.debug_set_fish_rack(id, 32, 45.0)
	b = s.get_buildings()[id]
	var lines: Array[String] = InfoText.stockfish_lines(b)
	print("hjell: ", lines)
	assert(lines[0] == "32 fish hanging, 64 % dry, done in about 25 days")
	view.buildings_layer.queue_redraw()
	await process_frame
	# Tørrfisk er en vare i handelen og har navn
	assert(InfoText.GOOD_NAMES["torrfisk"] == "Stockfish")
	assert(s.get_stock_totals().has("torrfisk"))
	print("TØRRFISKTEST OK")
	quit(0)
