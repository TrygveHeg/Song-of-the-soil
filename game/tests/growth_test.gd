extends SceneTree
## M66–M69: oppdrag i handelsvinduet, trinnene i målvinduet, gjestgiveriet, ressurslinja og livet på kartet. Headless.
## Kjør: godot --headless --path game --script res://tests/growth_test.gd  (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _arg(key: String) -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--%s=" % key):
			return a.substr(key.length() + 3)
	return ""


func _make(s: SotsSettlement, type_id: String, near: Vector2i, reach := 60) -> int:
	for r in reach:
		for y in range(near.y - r, near.y + r + 1):
			for x in range(near.x - r, near.x + r + 1):
				if maxi(absi(x - near.x), absi(y - near.y)) == r and s.can_place(type_id, x, y):
					s.place_building(type_id, x, y)
					s.step(1)
					var id := s.get_building_at(x, y)
					s.debug_finish_building(id)
					return id
	return -1


func _good(t: Dictionary, id: String) -> int:
	for g in t["goods"]:
		if g["id"] == id:
			return int(g["index"])
	return -1


func _building(s: SotsSettlement, id: int) -> Dictionary:
	for b in s.get_buildings():
		if int(b["id"]) == id:
			return b
	return {}


func _shot(file: String) -> void:
	if _arg("out") == "":
		return
	for i in 20:
		await process_frame
	root.get_texture().get_image().save_png(_arg("out").path_join(file))


## Landruta nærmest midten av dalen med åpent hav like ved (-1 = ingen)
func _shore(v: SotsValley) -> Vector2i:
	var best := Vector2i(-1, -1)
	var best_d := INF
	for y in range(60, v.get_height() - 60, 10):
		for x in range(60, v.get_width() - 60, 10):
			if int(v.get_value("ground", x, y)) < 3:
				continue
			for d in [Vector2i(20, 0), Vector2i(-20, 0), Vector2i(0, 20), Vector2i(0, -20)]:
				if int(v.get_value("ground", x + d.x, y + d.y)) == 0 and int(v.get_value("ground", x + d.x / 2, y + d.y / 2)) == 0:
					var dist := Vector2(x - v.get_width() / 2.0, y - v.get_height() / 2.0).length()
					if dist < best_d:
						best = Vector2i(x, y)
						best_d = dist
	return best


func _run() -> void:
	DirAccess.remove_absolute("user://test_innstillinger.cfg")
	var w := SotsWorld.new()
	w.generate(42, {})
	var view: ValleyView = null
	var ok := false
	for site in w.get_start_sites():   # et sted ved havet, der handelsbua kan stå
		var valley := w.generate_valley(int(site["x"]), int(site["y"]))
		var shore := _shore(valley)
		if shore.x < 0:
			continue
		view = VALLEY_SCENE.instantiate()
		view.setup(valley)
		root.add_child(view)
		await process_frame
		ok = false
		for k in 200:   # rundt i ring ut fra stranda
			var d := shore + Vector2i(Vector2.from_angle(k * 0.9) * (10.0 + k * 0.4))
			if view.settle_at(d):
				ok = _make(view.settlement, "handelsbu", shore, 40) >= 0 and int(view.settlement.get_trade()["sea_post"]) >= 0
				break
		if ok:
			break
		view.queue_free()
		await process_frame
	assert(ok, "fant ikke et sted ved havet")
	var s: SotsSettlement = view.settlement
	view.set_speed(0)
	var origin := Vector2i(s.get_positions()[0])

	# M67: trinnene og gjestgiveriet
	assert(int(s.get_rank()["rank"]) == 0 and s.get_rank()["next"] == "Hamlet")
	assert(not s.is_type_available("gjestgiveri"))
	view.show_goals(true)
	assert(view.goals_panel.rank_text.text.contains("Next: Hamlet") and view.goals_panel.rank_text.text.contains("of 6"))
	await _shot("goals.png")
	view.show_goals(false)
	var t: Dictionary = s.get_trade()
	for i in 2:   # plass til varene testen gir bygda
		_make(s, "lager", origin + Vector2i(-10, 0))
	s.debug_add_goods(_good(t, "bord"), 20)
	s.debug_add_goods(_good(t, "torrfisk"), 60)
	s.debug_set_rank(2)
	assert(BuildCatalog.BUILD_HELP.has("gjestgiveri") and s.is_type_available("gjestgiveri"))
	var inn := _make(s, "gjestgiveri", origin + Vector2i(0, 10))
	assert(inn >= 0)

	assert(not s.debug_offer_order())   # bygda har ikke laget noe selv ennå
	var camp := _make(s, "tommerhogst", origin + Vector2i(14, 8), 200)
	s.set_workers(camp, 3)
	for i in 200:
		s.step(66)
		if s.debug_offer_order():
			break

	# M66: et oppdrag kommer, godtas og vises med framdrift
	assert(s.get_trade()["orders"].size() == 1)
	view.show_trade(true)
	assert(view.trade_panel.order_box.get_child_count() == 2)
	var row: Node = view.trade_panel.order_box.get_child(1)
	assert((row.get_child(0) as Label).text.contains(" asks for "))
	print((row.get_child(0) as Label).text)
	await _shot("orders.png")
	(row.get_child(1) as Button).pressed.emit()
	s.step(1)
	view.trade_panel.refresh()
	assert(s.get_trade()["orders"][0]["accepted"])
	row = view.trade_panel.order_box.get_child(1)
	assert(row.get_child_count() == 1 and (row.get_child(0) as Label).text.contains("delivered"))
	print((row.get_child(0) as Label).text)
	view.show_trade(false)

	# M69: ressurslinja viser tall, skjuler det bygda ikke har, og husker valget
	view.refresh_buildings()
	var bar: ResourceBar = view.resource_bar
	assert(bar.visible and not view.resources.visible)
	assert(bar.cells["people"]["label"].text == str(s.get_alive_count()))
	assert(bar.cells["food"]["label"].text.contains(" d") and bar.cells["food"]["box"].tooltip_text.contains("Grain"))
	assert(not bar.cells["pigs"]["box"].visible and not bar.cells["korn"]["box"].visible)
	bar.set_shown("korn", true)
	bar.set_shown("stein", false)
	assert(bar.cells["korn"]["box"].visible and not bar.cells["stein"]["box"].visible)
	var again := ResourceBar.create(view)
	assert(again.shown("korn") and not again.shown("stein"))
	again.free()

	# M68: smeden arbeider, plogen har hest, og dampskipet legger til
	var smithy := _make(s, "smie", origin + Vector2i(10, 0))
	s.set_workers(smithy, 1)
	s.debug_add_goods(_good(t, "jern"), 8)
	s.debug_add_goods(_good(t, "kull"), 8)
	view.camera.zoom = Vector2(16, 16)
	view._update_object_detail()
	assert(not view.overlay.visible)
	view.refresh_buildings()
	var forged := false
	for i in 400:
		s.step(8)
		view.map_life.update_life(s.get_positions(), PackedInt32Array(), 0.0)
		if not view.map_life.smithies.is_empty():
			forged = true
			break
	assert(forged)
	var b := _building(s, smithy)
	view.camera.position = Vector2(b["x"] + 1, b["y"] + 2)
	await _shot("smithy.png")
	b = _building(s, inn)
	view.camera.position = Vector2(b["x"] + 2, b["y"] + 3)
	view.map_life.on_event(MapLife.EVENT_FAIR)
	await _shot("inn.png")
	view.map_life.on_event(MapLife.EVENT_SHIP)
	view.refresh_buildings()
	var post := _building(s, int(s.get_trade()["post"]))
	print("kai: ", view.map_life.ship_at, ", handelsbu: ", post["x"], ",", post["y"])
	assert(view.map_life.ship_at.x >= 0.0 and view.map_life._ship_target == 1.0)
	view.map_life.ship_near = 1.0
	view.camera.position = (view.map_life.ship_at + Vector2(post["x"], post["y"])) / 2.0
	view.camera.zoom = Vector2(20, 20)
	await _shot("ship.png")
	# M70: kaia – skipet legger til ved enden, kommer oftere, og kjøpmannen går i land
	assert(int(s.get_trade()["every_days"]) == 20 and int(s.get_trade()["quay"]) < 0)
	assert(s.get_place_reason("kai", origin.x, origin.y).contains("quay"))
	var quay := -1
	for sz in [Vector2i(3, 8), Vector2i(8, 3), Vector2i(2, 14), Vector2i(14, 2)]:
		for r in 40:
			for y in range(int(post["y"]) - r, int(post["y"]) + r + 1):
				for x in range(int(post["x"]) - r, int(post["x"]) + r + 1):
					if quay < 0 and maxi(absi(x - int(post["x"])), absi(y - int(post["y"]))) == r and s.can_place("kai", x, y, sz.x, sz.y):
						s.place_building("kai", x, y, sz.x, sz.y)
						s.step(1)
						quay = s.get_building_at(x, y)
						s.debug_finish_building(quay)
	assert(quay >= 0, "ingen plass til kai")
	view.planner.begin_placement("kai")   # også fra byggelinja
	assert(view.planner.get_place_reason_text("kai", origin).contains("quay"))
	view.planner.cancel_placement()
	var q := _building(s, quay)
	assert(int(s.get_trade()["every_days"]) == 10 and int(s.get_trade()["capacity"]) == 300 and s.has_harbour())
	view.map_life.on_event(MapLife.EVENT_SHIP)
	view.refresh_buildings()
	assert(view.map_life.ship_at == q["berth"] and view.map_life._way_length > 5.0)
	view.set_speed(1)
	view.map_life.ship_near = 1.0
	view.map_life.update_life(s.get_positions(), PackedInt32Array(), 2.0)
	assert(view.map_life.merchant_at > 0.0 and view.map_life._on_way(view.map_life.merchant_at)[0].x > 0.0)
	view.set_speed(0)
	print("kai: ", q["x"], ",", q["y"], " ", q["w"], "x", q["h"], ", skip ", q["berth"], ", vei ", view.map_life._way_length)
	view.camera.position = q["berth"].lerp(Vector2(q["x"] + q["w"] / 2.0, q["y"] + q["h"] / 2.0), 0.6)
	view.camera.zoom = Vector2(34, 34)
	await _shot("quay.png")
	# Hesten foran plogen
	var stall := _make(s, "stall", origin + Vector2i(-6, 12))
	s.debug_set_drover_days(0)
	s.buy_cow(stall)
	s.debug_add_goods(_good(t, "stalplog"), 1)
	var field := _make(s, "aker", origin + Vector2i(12, 12))
	s.set_workers(field, 4)
	var ploughing := false
	for i in 1200:
		s.step(8)
		if i % 10 == 0:
			view.refresh_buildings()
		view.map_life.update_life(s.get_positions(), PackedInt32Array(), 0.0)
		if not view.map_life.teams.is_empty():
			ploughing = true
			break
	assert(ploughing and s.get_overview()["ploughs"] == 1)
	view.camera.position = view.map_life.teams[0][0] + Vector2(0, 5)
	view.camera.zoom = Vector2(40, 40)
	await _shot("plough.png")
	if _arg("out") != "":   # hestene med hvert redskap ved siden av hverandre, uten trær over
		view.objects.visible = false
		var at: Vector2 = view.map_life.teams[0][0]
		view.map_life.teams = [[at, 0.0, BuildingsLayer.Item.PLOUGH], [at + Vector2(0, 3), 0.0, BuildingsLayer.Item.MOWER], [at + Vector2(0, 6), 0.0, BuildingsLayer.Item.HORSE_RAKE]]
		view.map_life.set_process(false)
		view.map_life.queue_redraw()
		view.set_process(false)
		view.camera.position = at + Vector2(0, 3)
		await _shot("teams.png")
	print("VEKSTTEST OK")
	quit(0)
