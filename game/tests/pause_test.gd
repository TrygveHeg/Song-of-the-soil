extends SceneTree
## Rapportene fra spilleren 26. desember 2026 (v1.14.2), i samme dal: rammen rundt startlageret, ordrer på pause,
## åker tegnet med musa (også unøyaktig, for stor og som utvidelse), tekstene fra tinget og taket over lagrene.
## Kjør: godot --headless --path game --script res://tests/pause_test.gd  (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
var out := ""
var view: ValleyView


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	if out == "":
		return
	for i in 4:
		await process_frame
	root.get_texture().get_image().save_png(out.path_join(name + ".png"))


## Drar en vegg med musa: trykk i a, slipp i b (dalkoordinater)
func _drag(a: Vector2, b: Vector2) -> void:
	view.planner._begin_mark(a)
	view.planner._end_mark(b)


func _free(s: SotsSettlement, from: Vector2i, w: int, h: int) -> Vector2i:
	for r in 80:
		for y in range(from.y - r, from.y + r + 1):
			for x in range(from.x - r, from.x + r + 1):
				if maxi(absi(x - from.x), absi(y - from.y)) != r:
					continue
				var ok := true
				for k in w * h:
					if s.get_tile_problem("aker", x + k % w, y + k / w) != 0:
						ok = false
						break
				if ok:
					return Vector2i(x, y)
	return Vector2i(-1, -1)


func _count(type: String) -> int:
	return view.settlement.get_buildings().filter(func(b): return b["type"] == type and b["state"] != "revet").size()


func _run() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.trim_prefix("--out=")
	var world := SotsWorld.new()
	world.generate(217214, {})
	view = VALLEY_SCENE.instantiate()
	view.valley = world.generate_valley(75, 235)
	view.start_camera = Vector2(396, 734)
	view.start_zoom = Vector2(20, 20)
	root.add_child(view)
	await process_frame

	# 1: «Settle» viser rammen, og lageret havner akkurat der
	view.settle_button.pressed.emit()
	view.set_process(false)
	var t0 := Time.get_ticks_msec()
	view.update_settle(Vector2(392.5, 733.5))
	print("søk etter plass: %d ms" % (Time.get_ticks_msec() - t0))
	var frame: Rect2i = view.settle_rect
	assert(frame.size == Vector2i(6, 6) and view.status.text.contains("6×6"), str(frame))
	await _shot("1_settle")
	view._left_click(Vector2(392.5, 733.5))
	var s := view.settlement
	var store: Dictionary = s.get_buildings()[0]
	assert(Rect2i(store["x"], store["y"], store["w"], store["h"]) == frame, "%s mot %s" % [store, frame])
	assert(not view.settle_rect.has_area())

	# 2 og 5: på pause vises tomta straks, og tida står stille
	view.set_speed(0)
	view.set_process(true)
	await process_frame
	var tick := s.get_tick()
	var hut := Vector2i(-1, -1)
	for r in range(5, 40):
		if s.can_place("tommerhogst", frame.position.x + r, frame.position.y):
			hut = frame.position + Vector2i(r, 0)
			break
	s.place_building("tommerhogst", hut.x, hut.y)
	await process_frame
	await process_frame
	var hut_id := s.get_building_at(hut.x, hut.y)
	assert(hut_id >= 0 and s.get_tick() == tick)
	assert(view.buildings_layer.lots().any(func(b): return b["id"] == hut_id))   # tegnes
	view.select_building(hut_id)
	view._change_workers(1)
	await process_frame
	await process_frame
	assert(int(s.get_buildings()[hut_id]["workers_wanted"]) > 0 and s.get_tick() == tick)
	s.set_work_priority(0, 3)
	await process_frame
	await process_frame
	assert(int(s.get_work_priorities()[0]["priority"]) == 3)
	view.select_building(-1)

	# 3: åker med fire vegger der hver bommer litt – tomta lukkes likevel
	view.camera.zoom = Vector2(20, 20)
	var at := _free(s, Vector2i(404, 736), 20, 9)
	assert(at.x >= 0)
	view.camera.position = Vector2(at) + Vector2(10, 5)
	var p := Vector2(at)
	view.planner.begin_placement("aker")
	_drag(p, p + Vector2(8.2, 0.3))
	_drag(p + Vector2(8.7, 0.4), p + Vector2(8.3, 7.8))   # begynner én rute for langt til høyre
	_drag(p + Vector2(7.6, 8.4), p + Vector2(0.8, 8.1))   # slutter én rute for tidlig
	assert(view.planner.walls.size() == 3 and view.planner.loose_ends().size() == 2, str(view.planner.walls))
	await _shot("3_tre_vegger")
	_drag(p + Vector2(0.7, 7.6), p + Vector2(0.2, 0.7))
	assert(view.planner.is_planning(), "%s %s" % [view.status.text, view.planner.walls])
	assert(view.planner._plan_size == Vector2i(8, 8) and not view.planner.join_check.visible, str(view.planner._plan_size))
	await _shot("3_lukket")
	assert(view.planner.confirm_plan())
	await process_frame
	await process_frame
	var field := s.get_building_at(at.x, at.y)
	assert(field >= 0 and _count("aker") == 1)
	s.debug_finish_building(field)

	# … og utvidelse: tre vegger fra kanten av åkeren, åkeren blir større enn 12 ruter
	_drag(p + Vector2(8.9, 0.1), p + Vector2(18.1, 0.2))
	_drag(p + Vector2(18, 0), p + Vector2(18, 8))
	_drag(p + Vector2(18, 8), p + Vector2(8.8, 8))
	assert(view.planner.is_planning() and view.planner._plan_extends == field, "%s %s" % [view.status.text, view.planner.walls])
	assert(view.planner.join_check.visible and view.planner.join_check.button_pressed and view.plan_title.text == "Extend field")
	await _shot("3_utvidelse")
	view.planner.set_plan_join(false)
	assert(view.plan_title.text == "Plan Field" and view.planner._plan_near == field)
	view.planner.set_plan_join(true)
	assert(view.planner.confirm_plan())
	await process_frame
	await process_frame
	var piece := s.get_building_at(at.x + 14, at.y + 4)
	if piece != field:
		assert(s.get_buildings()[piece]["extends"] == field)
		s.debug_finish_building(piece)
	assert(int(s.get_buildings()[field]["w"]) == 18, str(s.get_buildings()[field]["w"]))

	# Et klikk rett ved siden av foreslår et eget bygg, men lar spilleren velge
	view.planner.cancel_placement()
	view.planner.begin_placement("slatteng")
	var m := _free(s, at + Vector2i(0, 20), 16, 8)
	assert(m.x >= 0 and view.planner.place_at(m))
	await process_frame
	await process_frame
	s.debug_finish_building(s.get_building_at(m.x, m.y))
	assert(view.planner.open_plan(m + Vector2i(8, 0), Vector2i(8, 8)))
	assert(view.planner._plan_extends == -1 and view.planner.join_check.visible and not view.planner.join_check.button_pressed)
	view.planner.confirm_plan()
	await process_frame
	await process_frame
	assert(s.get_building_at(m.x + 8, m.y) != s.get_building_at(m.x, m.y) and _count("slatteng") == 2)
	view.planner.cancel_placement()

	# For stor tomt: veggene er lukket, og spilleren får vite hva som er galt
	view.planner.begin_placement("aker")
	var big: Array[Vector2i] = [Vector2i(0, 0), Vector2i(30, 0), Vector2i(30, 6), Vector2i(0, 6), Vector2i(0, 0)]
	var b0 := _free(s, at + Vector2i(0, 40), 30, 6)
	if b0.x >= 0:
		for i in 4:
			view.planner.add_wall(b0 + big[i], b0 + big[i + 1])
		assert(not view.planner.is_planning() and not view.planner._bad_lot.is_empty())
		assert(view.warnings.text.contains("The plot is closed, but it cannot be used: too big: 30×6 tiles, it can be at most 24×24"), view.warnings.text)
		view.camera.position = Vector2(b0) + Vector2(15, 3)
		await _shot("3_for_stor")
		view.planner.undo_wall()
		assert(view.planner._bad_lot.is_empty())
	view.planner.cancel_placement()

	# Ruter som ikke kan dyrkes (her et bygg midt i), går veggene rundt
	view.planner.begin_placement("aker")
	var round_hut := hut - Vector2i(3, 3)
	for i in 4:
		view.planner.add_wall(round_hut + [Vector2i(0, 0), Vector2i(8, 0), Vector2i(8, 8), Vector2i(0, 8)][i],
			round_hut + [Vector2i(8, 0), Vector2i(8, 8), Vector2i(0, 8), Vector2i(0, 0)][i])
	print("rundt bua: ", view.planner.is_planning(), " ", view.status.text)
	if view.planner.is_planning():
		assert(view.planner._plan_mask.count(1) <= 60)
	view.planner.cancel_placement()

	# 4: tinget sier hva det gjelder og hva vedtaket fører til
	s.take_events()
	s.debug_raise_case(2, -1, -1)
	var asked: Array = s.take_events().map(func(e): return e["text"])
	assert(asked.any(func(t): return t.begins_with("The yearly assembly asks: hay is short. Should the cows be kept off the hay meadows?")), str(asked))
	s.decide_case(2)
	s.debug_decide_case()
	var told: Array = s.take_events().map(func(e): return e["text"])
	print(told)
	assert(told.any(func(t): return t.contains("the cows may still eat the grass on the hay meadows. Nothing changes")), str(told))

	# 6: skurtaket ligger over folk og under trærne, og dekker mer når det er bygd ut
	assert(view.buildings_layer.shelters.get_index() > view.settlers.get_index() and view.buildings_layer.shelters.get_index() < view.objects.get_index())
	assert(BuildingsLayer.shelter_rect(store).size.y < BuildingsLayer.shelter_rect(store.merged({"options": BuildingsLayer.OPT_UPGRADE}, true)).size.y)
	view.camera.position = Vector2(frame.get_center())
	view.camera.zoom = Vector2(40, 40)
	await _shot("6_lager")
	view.camera.zoom = Vector2(14, 14)
	await _shot("6_lager_ute")
	print("OK pause_test")
	quit()
