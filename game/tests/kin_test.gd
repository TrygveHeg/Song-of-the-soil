extends SceneTree
## M72: slekt og nabohjelp – forespørsler i handelsvinduet uten handelsbu, «Ask for help» på kartet, personvinduet og boka
## viser hvor folk kom fra og dro, og bygdene møtes hver tiende dag. Headless.
## Kjør: godot --headless --path game --script res://tests/kin_test.gd (`-- --out=<mappe>` i vindu gir skjermbilder)

const MAP_SCENE := preload("res://scenes/map_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _shot(file: String) -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			for i in 20:
				await process_frame
			root.get_texture().get_image().save_png(a.substr(6).path_join(file))


func _run() -> void:
	var map := MAP_SCENE.instantiate()
	map.world_options = {"villages": 4}
	root.add_child(map)
	await process_frame
	var site: Dictionary = map.world.get_start_sites()[0]
	map.open_cell(Vector2i(site["x"], site["y"]))
	await process_frame
	var view: ValleyView = map._valley_view
	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(0)
	for i in 3000:
		await process_frame
		if not map.others.villages.is_empty() and not map.busy:
			break
	assert(not map.others.villages.is_empty())
	view.set_process(false)   # testen driver tiden selv
	var s: SotsSettlement = view.settlement
	# To av bygdene er naboer med hverandre? Møtet gir dem hverandre, og spilleren sine
	var homes: Array = map._homes()
	assert(homes.size() == 1 and homes[0]["name"] == "your home settlement")
	map.others.exchange([s], null, true, homes)
	var near := s.get_neighbours()
	print("naboer: ", near.map(func(n): return "%s (%d dager)" % [n["name"], n["days"]]))
	assert(not near.is_empty(), "ingen naboer på dette kartet")
	var n: Dictionary = near[0]
	var v: Dictionary = map.others.at_town(int(n["town"]))
	assert(n["name"] == v["name"] and int(n["days"]) > 0 and v["settlement"].get_place() == int(n["place"]))
	assert(v["settlement"].get_neighbours().any(func(q): return int(q["place"]) == s.get_place()))
	# Forespørsler vises uten handelsbu
	s.debug_ask(int(n["place"]), false, 40)
	s.debug_ask(int(n["place"]), true, 5)
	view.show_trade(true)
	var w: TradeWindow = view.trade_panel
	assert(int(s.get_trade()["post"]) < 0 and w.ask_box.get_child_count() == 3)
	var line: String = w.ask_box.get_child(1).get_child(0).text
	print(line, "\n", w.ask_box.get_child(2).get_child(0).text)
	assert(line.begins_with("%s is short of food and asks for 40 grain." % n["name"]) and line.contains("can be there in %d day" % n["days"]))
	assert(w.ask_box.get_child(2).get_child(0).text.contains("5 people from " + n["name"]))
	await _shot("kin_trade.png")
	# Ja til den første, nei til den andre
	w.ask_box.get_child(1).get_child(1).pressed.emit()
	w.ask_box.get_child(2).get_child(2).pressed.emit()
	s.step(1)
	w.refresh()
	assert(w.ask_box.get_child_count() == 2 or w.ask_box.get_child(1).get_child_count() == 1)
	map.others.exchange([s], null, true, homes)
	assert(s.get_asks().is_empty())
	w.refresh()
	assert(w.ask_box.get_child_count() == 0)
	view._collect_events()
	assert(view.event_log.any(func(e): return String(e["text"]).contains("are promised to " + n["name"])))
	view.show_trade(false)
	# Folk går med hjelpen, og den kommer fram. Klokka går i alle bygdene
	var came := false
	for k in 12:
		s.step(660)
		map.others.step(660)
		for e in v["settlement"].take_events():
			came = came or int(e["kind"]) == 87
		map.others.exchange([s], v["settlement"], true, homes)
	for e in v["settlement"].take_events():
		came = came or int(e["kind"]) == 87
	assert(came, "hjelpen kom ikke fram")
	for q in v["settlement"].get_neighbours():
		if int(q["place"]) == s.get_place():
			assert(float(q["goodwill"]) > 0.0)
	# «Ask for help» på kartet: grå med grunnen når bygda har nok
	view.leave_to_map()
	await process_frame
	map.show_town(int(n["town"]))
	print(map.town_label.text)
	assert(map.town_panel.visible and map.ask_button.visible and map.town_label.text.contains("They "))
	assert(map.ask_button.disabled == (s.get_help_need() == 0) and (map.ask_button.tooltip_text.contains("enough") or not map.ask_button.disabled))
	await _shot("kin_map.png")
	# En som har dratt til naboen, og en som har kommet derfra
	var other: SotsSettlement = v["settlement"]
	var moved := s.debug_move_to(other, 2)
	assert(moved >= 0 and other.count_from(s.get_place()) > 0)
	map.show_town(int(n["town"]))
	assert(map.town_label.text.contains("from your settlement live"))
	var back := other.debug_move_to(s, 2)
	assert(back >= 0)
	map.visit_village(int(n["town"]))
	await process_frame
	assert(map._valley_view.foreign == n["name"])
	map._valley_view.leave_to_map()
	await process_frame
	map._activate(view)
	await process_frame
	view._update_settlers()
	view.select_person(moved)
	view._update_person_panel()
	print(view.person_text.text)
	assert(view.person_text.text.contains("Moved to " + n["name"]))
	var here := -1
	for p in s.get_roster():
		if p["came_from"] == n["name"] and not p["dead"] and not p["moved"]:
			here = int(p["id"])
	assert(here >= 0)
	view.select_person(here)
	view._update_person_panel()
	assert(view.person_text.text.contains("Moved here from %s in year 1" % n["name"]))
	await _shot("kin_person.png")
	assert(s.get_life(here)["events"].any(func(e): return e["text"] == "Moved here from " + n["name"]))
	# Boka
	var book := VillageBook.build(s, "Bok", "dalen")
	var years: Array = book["chapters"][3]["lines"]
	assert(years.any(func(l): return l.contains(n["name"])))
	# Lagring og lasting beholder naboene
	var copy := SotsSettlement.new()
	assert(copy.load_state(view.valley, PeopleData.load_all(), s.save_state()))
	assert(copy.get_neighbours().size() == near.size() and copy.count_from(int(n["place"])) == s.count_from(int(n["place"])))
	print("kin_test: OK")
	quit()
