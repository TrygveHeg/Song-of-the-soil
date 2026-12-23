extends SceneTree
## M63: PC-styrte bygder: grunnlegging, takt, besøk uten å kunne bestemme, kartpanelet, lagring og lasting, og
## bygdestyreren i egen bygd. Headless. Skjermbilder i vindu: -- --out=<mappe>. Antall bygder: -- --count=16

const MAP_SCENE := preload("res://scenes/map_view.tscn")
var out := ""


func _initialize() -> void:
	var count := 4
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.substr(6)
		if a.begins_with("--count="):
			count = int(a.substr(8))
	var map: Node = MAP_SCENE.instantiate()
	map.world_seed = 42
	map.world_options = {"villages": count}
	map.autosave_path = SaveGame.dir() + "bygder_test.sots"
	root.add_child(map)
	await process_frame
	var places: Array = map._town_list.filter(func(t): return t["kind"] == "settlement")
	assert(places.size() == count, "feil antall plasser: %d" % places.size())
	assert(map.others.villages.is_empty())
	map.show_town(places[0]["index"])
	assert(map.town_label.text.contains("on their way") and not map.visit_button.visible)
	var site: Dictionary = map.world.get_start_sites()[0]
	map.open_cell(Vector2i(site["x"], site["y"]))
	await process_frame
	var home: Node = map._valley_view
	var mem := OS.get_static_memory_usage()
	var t0 := Time.get_ticks_msec()
	assert(home.settle_at(Vector2i(500, 500)))
	await process_frame
	await _idle(map)
	print("grunnlegging av %d bygder: %d ms" % [map.others.villages.size(), Time.get_ticks_msec() - t0])
	assert(map.others.villages.size() >= count - 1, "for få bygder: %d" % map.others.villages.size())
	assert(home.process_mode != Node.PROCESS_MODE_DISABLED)
	home.process_mode = Node.PROCESS_MODE_DISABLED   # testen driver klokka selv
	# De andre bygdene går i takt med spillerens
	var v: Dictionary = map.others.villages[0]
	var before: int = v["settlement"].get_tick()
	t0 = Time.get_ticks_usec()
	for i in 200:
		home.settlement.step(10)
		home.ticked.emit(10)
	print("2000 tick for alle: %.1f ms (%.0f µs per tick)" % [(Time.get_ticks_usec() - t0) / 1000.0, (Time.get_ticks_usec() - t0) / 2000.0])
	assert(v["settlement"].get_tick() == before + 2000)
	assert(map.others.market_period >= 0)
	# Kartet: panelet forteller hvordan det går, og «Visit» åpner dalen
	map._park_valley()
	map.show_town(v["town"])
	assert(map.visit_button.visible and map.town_label.text.contains("people in") and map.town_label.text.contains("headman"))
	await _shot("kart", map)
	map.visit_village(v["town"])
	await process_frame
	var guest: Node = map._valley_view
	assert(guest != null and guest.foreign == v["name"] and guest.settlement == v["settlement"])
	assert(not guest.build_bar.visible and not guest.windows_row2.visible)
	assert(map.live_villages().size() == 1 and map._home_view == home)
	guest.show_trade(true)
	guest.show_ting(true)
	guest.show_priorities(true)
	assert(not guest.trade_panel.visible and not guest.ting_panel.visible and not guest.priority_panel.visible)
	for b in guest.settlement.get_buildings():
		if b["state"] == "ferdig" and b["slots"] > 0:
			guest.select_building(b["id"])
			break
	assert(guest.building_panel.visible and not guest.demolish_button.visible and not guest.workers_row.visible)
	await _shot("besok", map)
	# Tiden går hjemme også mens man er på besøk, og lagringen gjelder spillerens bygd
	guest.process_mode = Node.PROCESS_MODE_DISABLED
	var home_tick: int = home.settlement.get_tick()
	var guest_tick: int = guest.settlement.get_tick()
	guest.settlement.step(20)
	guest.ticked.emit(20)
	assert(home.settlement.get_tick() == home_tick + 20 and guest.settlement.get_tick() == guest_tick + 20)
	var path := SaveGame.dir() + "bygder_test.sots"
	t0 = Time.get_ticks_msec()
	assert(guest.save_now(path) != "")
	print("lagring: %d ms, %.1f MB" % [Time.get_ticks_msec() - t0, FileAccess.open(SaveGame.real_path(path), FileAccess.READ).get_length() / 1e6])
	var data := SaveGame.read(path)
	assert(int(data["valley_x"]) == home.cell().x and data["villages"].size() == map.others.villages.size())
	guest.leave_to_map()
	await process_frame
	assert(map._valley_view == null and map._home_view == home and is_instance_valid(home))
	# Handelen mellom bygdene flytter ekte varer
	var stone: int = v["settlement"].get_stock_totals()["stein"]
	v["settlement"].village_trade(3, 5)
	assert(v["settlement"].get_stock_totals()["stein"] >= stone)
	# Lasting gir de samme bygdene
	var people: Array = map.others.villages.map(func(q): return q["settlement"].get_alive_count())
	t0 = Time.get_ticks_msec()
	await map.open_saved_bg({"path": path})
	print("lasting: %d ms" % (Time.get_ticks_msec() - t0))
	assert(map.others.villages.size() == people.size() and map.live_villages().size() == 1)
	assert(map.others.villages.map(func(q): return q["settlement"].get_alive_count()) == people)
	assert(map.others.villages[0]["settlement"].get_tick() == guest_tick + 20)
	# Bygdestyreren i egen bygd
	var mine: Node = map._valley_view
	mine.process_mode = Node.PROCESS_MODE_DISABLED
	mine.ting_panel.set_steward(true)
	mine.settlement.step(24000 / 12)
	assert(mine.settlement.get_steward() == 1 and mine.settlement.get_buildings().size() >= 4, "bygdestyreren bygger ikke")
	mine.show_ting(true)
	assert(mine.ting_panel.steward_check.button_pressed)
	DirAccess.remove_absolute(SaveGame.real_path(path))
	print("Bygdetest OK")
	quit()


func _idle(map: Node) -> void:
	while map.busy:
		await process_frame


func _shot(name: String, map: Node) -> void:
	if out == "":
		return
	for i in 30:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(out + "/" + name + ".png")
