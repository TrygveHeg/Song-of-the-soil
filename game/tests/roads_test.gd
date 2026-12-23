extends SceneTree
## M60–M61: stier i bakkeshaderen, veiverktøyet (dra, bestill, fjern, avbryt), kjøretøy og tekster. Headless.
## Kjør: godot --headless --path game --script res://tests/roads_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var v: SotsValley = w.generate_valley(135, 240)
	var view := VALLEY_SCENE.instantiate()
	view.setup(v)
	root.add_child(view)
	await process_frame
	assert(view._track_image != null)
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	await process_frame
	# Knappene er alltid synlige i sin kategori og åpner verktøyet
	view.planner.show_build_category(BuildPlanner.ROAD_CATEGORY)
	var tools := 0
	for b in view.build_menu.get_children():
		if b.has_meta("tool"):
			tools += 1
			assert(b.visible and int(b.get_meta("category")) == BuildPlanner.ROAD_CATEGORY)
	assert(tools == 2)
	var road: RoadTool = view.road_tool
	road.begin("road")
	assert(road.active())
	# Trasé fra der folk står, til et sted noen ruter unna
	var from := Vector2i(s.get_positions()[0])
	var to := Vector2i(-1, -1)
	for d in [Vector2i(12, 0), Vector2i(-12, 0), Vector2i(0, 12), Vector2i(0, -12), Vector2i(9, 9)]:
		var r := s.get_road_route(from.x, from.y, from.x + d.x, from.y + d.y)
		if r.size() >= 9 and r.size() <= 30:
			to = from + d
			break
	assert(to.x >= 0)
	road.press(Vector2(from))
	assert(road.release(Vector2(to)))
	s.step(1)
	road.refresh()
	assert(road.plan.size() >= 8 and int(s.get_overview()["road_plan"]) == road.plan.size())
	assert("planned" in InfoText.road_text(s.get_overview()))
	# Fjern planen igjen
	road.begin("remove")
	road.press(Vector2(from) - Vector2(30, 30))
	road.release(Vector2(from) + Vector2(30, 30))
	s.step(1)
	road.refresh()
	assert(road.plan.is_empty())
	# Bygg den på ordentlig
	road.begin("road")
	road.press(Vector2(from))
	assert(road.release(Vector2(to)))
	for i in 60:
		s.step(66)
		if i > 0 and s.get_road_plan().is_empty():
			break
	print("vei: ", s.get_overview()["roads"], " ruter, plan ", s.get_road_plan().size())
	assert(s.get_road_plan().is_empty() and int(s.get_overview()["roads"]) >= 8)
	# Kartet som shaderen får, følger med
	view._apply_track_changes()
	var seen := 0
	for i in s.get_road_route(from.x, from.y, to.x, to.y):
		if roundi(view._track_image.get_pixel(i % 1000, i / 1000).r * 255.0) == 3:
			seen += 1
	assert(seen >= 8)
	# Å plassere et bygg avbryter verktøyet, og omvendt
	road.begin("road")
	view.planner.begin_placement("tommerlager" if view.planner.types.has("tommerlager") else view.planner.types.keys()[0])
	assert(not road.active() and view.planner.is_placing())
	road.begin("remove")
	assert(road.active() and not view.planner.is_placing())
	road.cancel()
	assert(not road.active())
	# Vogn og kløvsal: varene, byggene og tekstene
	assert(s.get_vehicles().size() == s.get_positions().size())
	assert(BuildingsLayer.GOOD_ITEMS.size() == s.get_stock_totals().size())
	assert(s.get_stock_totals().has("vogn") and s.get_stock_totals().has("klovsal"))
	assert(view.planner.types.has("vognmaker") and view.planner.types.has("salmaker"))
	assert("none" in InfoText.vehicle_text(s.get_overview()))
	print("VEITEST OK")
	quit(0)
