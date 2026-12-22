extends SceneTree
## v0.86: ombygging – «Improve …» i byggvinduet legger til steingjerde rundt en ferdig åker. Headless.
## Kjør: godot --headless --path game --script res://tests/refit_test.gd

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
	var o: Vector2i = s.get_origin()
	var field := _make(view, "aker", o + Vector2i(-14, 6), 6, 5)
	s.step(2)
	view.select_building(field)
	await process_frame
	assert(view.refit_button.visible and view.refit_button.text.begins_with("Improve"))
	view._fill_refit_menu()
	var pop: PopupMenu = view.refit_button.get_popup()
	var fence := -1
	for i in pop.item_count:
		print(pop.get_item_text(i))
		if pop.get_item_text(i).begins_with("Stone fence"):
			fence = i
	assert(fence >= 0)
	var opts: Array = s.get_refit_options(field)
	var need := 0
	for op in opts:
		if int(op["bit"]) == BuildCatalog.OPT_FENCE:
			need = int(op["stone"])
	s.debug_add_goods(3, need + 5)   # 3 = stein
	pop.id_pressed.emit(pop.get_item_id(fence))
	s.step(1)
	view.select_building(field)
	await process_frame
	assert(view.refit_button.text == "Cancel improvement")
	assert("Being improved: Stone fence" in view.building_text.text)
	for k in 40:
		s.step(100)
		if int(s.get_buildings()[field]["options"]) & BuildCatalog.OPT_FENCE:
			break
	assert(int(s.get_buildings()[field]["options"]) & BuildCatalog.OPT_FENCE)
	view.select_building(field)
	await process_frame
	print(view.building_text.text)
	assert("stone fence" in view.building_text.text)
	print("OMBYGGINGSTEST OK")
	quit(0)
