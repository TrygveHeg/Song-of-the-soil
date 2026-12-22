extends SceneTree
## M54: odel og kår i dalvisningen – kårstua finnes, byggvinduet viser eier og arving, arveregelen i tinget. Headless.
## Kjør: godot --headless --path game --script res://tests/odel_test.gd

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
	var kaar := {}
	for t in s.get_building_types():
		if t["id"] == "karstue":
			kaar = t
	assert(not kaar.is_empty() and kaar["retire_house"])
	assert(BuildCatalog.BUILD_HELP.has("karstue"))
	var o: Vector2i = s.get_origin()
	var house := _make(view, "tommerhus", o + Vector2i(8, 0), 3, 3)
	var cottage := _make(view, "karstue", o + Vector2i(-8, 0), 2, 3)
	s.step(2)
	var b: Dictionary = s.get_buildings()[house]
	print("hus: household ", b["household"], " eier ", b.get("owner_name", ""), " arving ", b.get("heir_name", ""))
	assert(int(b["household"]) >= 0 and int(b.get("owner", -1)) >= 0)
	var c: Dictionary = s.get_buildings()[cottage]
	assert(c["retire_house"] and int(c["household"]) < 0)   # kårstua tar ikke inn husløse
	view.select_building(house)
	await process_frame
	print(view.building_text.text)
	assert("The farm of " in view.building_text.text)
	view.select_building(cottage)
	await process_frame
	assert("waiting for an old couple" in view.building_text.text)
	# Arveregelen i tinget
	view.show_ting(true)
	await process_frame
	assert(s.get_heir_rule() == 0 and "eldest child" in view.ting_panel.heir_button.text)
	view.ting_panel.heir_button.emit_signal("pressed")
	assert(s.get_heir_rule() == 1 and "eldest son" in view.ting_panel.heir_button.text)
	var saved: PackedByteArray = s.save_state()
	var s2 := SotsSettlement.new()
	assert(s2.load_state(view.valley, PeopleData.load_all(), saved))
	assert(s2.get_heir_rule() == 1)
	assert(VillageBook.templates()["lines"].has("farm_taken"))
	print("ODELSTEST OK")
	quit(0)
