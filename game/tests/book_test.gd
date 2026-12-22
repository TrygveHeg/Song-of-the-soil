extends SceneTree
## M50: bygdeboka – gårdsnavn på husene, krøniken gjennom lagring, samme lagring gir samme bok (tegn for tegn),
## seks kapitler, vinduet og eksporten (til user://test_bygdebok/). Headless.
## Kjør: godot --headless --path game --script res://tests/book_test.gd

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
	var vy := w.generate_valley(135, 240)
	var view := VALLEY_SCENE.instantiate()
	view.setup(vy)
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	var o: Vector2i = s.get_origin()
	var houses: Array[int] = []
	for off in [Vector2i(14, 0), Vector2i(-14, 0), Vector2i(0, 14), Vector2i(0, -14)]:
		houses.append(_make(s, "tommerhus", o + off, 3, 3))
	var farms := {}
	for h in houses:
		var f: String = s.get_buildings()[h]["farm"]
		assert(f != "", "huset fikk ikke gårdsnavn")
		assert(not farms.has(f), "to hus med samme gårdsnavn: " + f)
		farms[f] = true
	print("gårder: ", farms.keys())
	view.select_building(houses[0])
	assert("Farm: " in view.building_text.text)
	view.select_building(-1)
	s.step(3000)
	var chron: Array = s.get_chronicle()
	assert(chron.size() >= 5 and int(chron[0]["kind"]) == VillageBook.K_FOUNDED)
	# Boka: seks kapitler, og samme lagring gir samme bok
	var book := VillageBook.build(s, "Test", "a valley in Fjordland")
	assert(book["chapters"].size() == 6)
	var text := VillageBook.to_text(book)
	assert("The Founding" in text and "The Farms" in text and farms.keys()[0] in text)
	var bytes: PackedByteArray = s.save_state()
	var s2 := SotsSettlement.new()
	assert(s2.load_state(vy, PeopleData.load_all(), bytes))
	assert(s2.get_chronicle().size() == chron.size())
	var text2 := VillageBook.to_text(VillageBook.build(s2, "Test", "a valley in Fjordland"))
	assert(text2 == text, "samme lagring ga en annen bok")
	# Vinduet og eksporten
	view.show_book(true)
	assert(view.book_panel.visible and view.book_panel.tabs.get_child_count() == 6)
	var path: String = view.book_panel.export_book()
	assert(path.begins_with("user://test_bygdebok/"))
	assert(FileAccess.file_exists(path) and FileAccess.file_exists(path.replace(".html", ".txt")))
	assert("<h2>The Families</h2>" in FileAccess.get_file_as_string(path))
	print(text.substr(0, 600))
	print("BOKTEST OK")
	quit(0)
