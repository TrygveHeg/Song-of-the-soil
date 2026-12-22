extends SceneTree
## M56: fløting i dalvisningen – lensa ved elva, knappen «Float the logs» på hogsten, stokkene driver til lensa. Headless.
## Kjør: godot --headless --path game --script res://tests/float_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _find_place(s: SotsSettlement, type_id: String, start: Vector2i, w := -1, h := -1, rmax := 200) -> Vector2i:
	for r in rmax:
		for y in range(start.y - r, start.y + r + 1):
			for x in range(start.x - r, start.x + r + 1):
				if maxi(absi(x - start.x), absi(y - start.y)) == r and s.can_place(type_id, x, y, w, h):
					return Vector2i(x, y)
	return Vector2i(-1, -1)


func _make(s: SotsSettlement, type_id: String, p: Vector2i, w: int, h: int) -> int:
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
	assert(BuildCatalog.BUILD_HELP.has("lense"))
	var o: Vector2i = s.get_origin()
	assert(s.get_place_reason("lense", o.x, o.y, 2, 2, PackedByteArray()) != "")
	var riv := Vector2i(-1, -1)   # nærmeste fløtbare elverute
	for r in 400:
		for y in range(o.y - r, o.y + r + 1):
			for x in range(o.x - r, o.x + r + 1):
				if riv.x < 0 and maxi(absi(x - o.x), absi(y - o.y)) == r and s.is_floatable(x, y):
					riv = Vector2i(x, y)
		if riv.x >= 0:
			break
	assert(riv.x >= 0, "ingen fløtingselv i dalen")
	var bp := _find_place(s, "lense", riv, -1, -1, 30)
	if bp.x < 0:
		for d in [Vector2i(1, 0), Vector2i(-2, 0), Vector2i(0, 1), Vector2i(0, -2), Vector2i(2, 2), Vector2i(-3, -3)]:
			print("elv ", riv, " + ", d, ": ", s.get_place_reason("lense", riv.x + d.x, riv.y + d.y, 2, 2, PackedByteArray()))
	print("lense: ", bp, " (opphav ", o, ")")
	assert(bp.x >= 0, "ingen fløtingselv i dalen")
	var boom := _make(s, "lense", bp, 2, 2)
	s.set_workers(boom, 1)
	# En hogst nær elva: knappen i byggvinduet slår fløtingen på
	var hp := _find_place(s, "tommerhogst", bp + Vector2i(6, 6))
	var hogst := _make(s, "tommerhogst", hp, 2, 2)
	s.step(1)
	var hb: Dictionary = s.get_buildings()[hogst]
	print("hogst ", hp, " float_ok ", hb.get("float_ok"))
	view.select_building(hogst)
	await process_frame
	if hb.get("float_ok", false):
		assert(view.float_button.visible and not view.float_button.disabled)
		view.float_button.emit_signal("pressed")
		s.step(1)
		assert(s.get_buildings()[hogst]["float_logs"])
		view._update_building_panel()
		assert("Log driving" in view.building_text.text)
		assert(view.float_button.text == "Stop log driving")
	# Stokker oppstrøms lensa driver ned til den i fløtingstida
	var up := Vector2i(-1, -1)
	for r in range(1, 12):
		for y in range(bp.y - r, bp.y + r + 2):
			for x in range(bp.x - r, bp.x + r + 2):
				if up.x < 0 and s.is_floatable(x, y):
					up = Vector2i(x, y)
	assert(up.x >= 0)
	s.debug_set_float_season(true)
	s.step(80)
	s.debug_float_logs(up.x, up.y, 12)
	assert(int(s.get_float_info()["floating"]) == 12)
	view.buildings_layer.refresh(s)
	s.step(60)
	var info: Dictionary = s.get_float_info()
	print("fløting: ", info)
	assert(int(info["floating"]) + int(info["arrived"]) + int(info["lost"]) == 12)
	view.select_building(boom)
	await process_frame
	print(view.building_text.text)
	assert("Log driving" in view.building_text.text)
	print("FLØTINGSTEST OK")
	quit(0)
