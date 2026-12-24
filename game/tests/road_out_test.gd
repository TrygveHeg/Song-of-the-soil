extends SceneTree
## M73: veien ut av dalen – traseen og bestillingen på kontinentkartet, laget, veien for naboene, lagring og lasting. Headless.
## Kjør: godot --headless --path game --script res://tests/road_out_test.gd (`-- --out=<mappe>` i vindu gir skjermbilder)

const MAP_SCENE := preload("res://scenes/map_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _shot(file: String) -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			for i in 20:
				await process_frame
			root.get_texture().get_image().save_png(a.substr(6).path_join(file))


## Stedet over land uten vei, med færrest dagsverk igjen; {} om det ikke finnes
func _target(map: Node, view: Node) -> Dictionary:
	var best := {}
	for p in view.settlement.get_trade()["partners"]:
		if p["sea"] or p["road"]:
			continue
		var gap: Dictionary = map.world.road_gap(view.cell().x, view.cell().y, p["town"])
		assert(gap["km"] > 0 and gap["cells"].size() == gap["km"] and gap["route"].size() >= 2)
		if best.is_empty() or gap["days"] < best["gap"]["days"]:
			best = {"town": int(p["town"]), "name": p["name"], "gap": gap}
	return best


func _road(s: SotsSettlement, town: int) -> bool:
	return s.get_trade()["partners"].any(func(p): return int(p["town"]) == town and not p["sea"] and p["road"])


func _run() -> void:
	var map := MAP_SCENE.instantiate()
	root.add_child(map)
	await process_frame
	var view: Node = null
	var to := {}
	for site in map.world.get_start_sites():
		map.open_cell(Vector2i(site["x"], site["y"]))
		await process_frame
		view = map._valley_view
		for k in 60:
			if view.settle_at(Vector2i(500, 500) + Vector2i(Vector2.from_angle(k * 0.9) * k * 5.0)):
				break
		if view.settlement != null:
			to = _target(map, view)
			if not to.is_empty() and to["gap"]["days"] < 200:
				break
		view.queue_free()
		map._villages.clear()
		map._valley_view = null
		to = {}
		await process_frame
	assert(not to.is_empty(), "fant ingen dal med kort vei igjen")
	var s: SotsSettlement = view.settlement
	view.set_speed(0)
	assert(view.road_gap.call(to["town"])["km"] == to["gap"]["km"])
	view.town_requested.emit(to["town"])   # fase E: «Build the road to …» i handelsvinduet åpner stedet på kontinentkartet
	assert(map._valley_view == null and map.town_panel.visible and map.road_box.visible)
	await process_frame
	# Panelet: hva som mangler, og knappen
	map.show_town(to["town"])
	print(map.road_label.text)
	assert(map.road_box.visible and map.road_button.text == "Build the road to %s" % to["name"])
	assert(map.road_label.text.begins_with("%d km of road" % to["gap"]["km"]))
	map.camera.position = map.cell_center(view.cell())
	map.camera.zoom = Vector2(4, 4)
	await _shot("gap.png")
	map.road_crew.value = 6
	map.toggle_road()
	assert(map.road_button.text == "Stop the road work" and s.get_road_out()["crew"] == 6)
	assert(map.road_label.text.contains("waiting for the summer"))
	map.toggle_road()
	assert(map.road_button.text == "Take up the work again" and map.road_label.text.contains("stopped"))
	map.toggle_road()
	# Laget drar ut dag 60 og bygger km for km; kartet får veien med en gang
	var roads: int = map._town_roads.size()
	var most := 0
	var told := ""
	for i in 170:
		s.step(66)
		most = maxi(most, int(s.get_road_out().get("out", 0)))
		map._update_roads()
		for e in s.take_events():
			if int(e["kind"]) == 79:
				told = e["text"]
		if told != "":
			break
	print(told, " (lag på ", most, ", dag ", s.get_calendar()["day"], ")")
	assert(told == "The road to %s is finished: %d km" % [to["name"], to["gap"]["km"]] and most == 6)
	assert(_road(s, to["town"]) and s.get_road_out().is_empty())
	assert(map.world.get_built_roads().size() == to["gap"]["km"] and map._town_roads.size() > roads)
	map.show_town(to["town"])
	assert(not map.road_box.visible)
	map.hide_town()
	await _shot("built.png")
	var book := VillageBook.build(s, "Test", "Valley")
	assert(VillageBook.to_text(book).contains(to["name"]), "veien står ikke i bygdeboka")
	# Lagring: veien er der etter lasting, og borte i en lagring fra før den ble bygd
	var path: String = view.save_now(SaveGame.dir() + "veitest.sots")
	assert(path != "")
	var data := SaveGame.read(path)
	assert(data["built_roads"].size() == to["gap"]["km"])
	map.world.set_built_roads(PackedInt32Array())
	assert(map.world.road_gap(view.cell().x, view.cell().y, to["town"])["km"] == to["gap"]["km"])
	assert(map.open_saved(data))
	assert(map.world.get_built_roads().size() == to["gap"]["km"] and _road(map._valley_view.settlement, to["town"]))
	data.erase("built_roads")
	assert(map.open_saved(data) and map.world.get_built_roads().is_empty() and not _road(map._valley_view.settlement, to["town"]))
	SaveGame.remove(path)
	print("VEI UT-TEST OK")
	quit(0)
