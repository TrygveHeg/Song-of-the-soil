extends SceneTree
## M77: slektens vei videre – ettermælet med valgene, en nabobygd, en datterbygd og en ny dal, den gamle bygda med styrer,
## slektsboka, og lagring og lasting etterpå. Headless.
## Kjør: godot --headless --path game --script res://tests/family_test.gd (`-- --out=<mappe>` i vindu gir skjermbilder)

const MAP_SCENE := preload("res://scenes/map_view.tscn")
const SAVE := "user://saves/test_slekt.sots"


func _initialize() -> void:
	_run.call_deferred()


func _shot(file: String) -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			for i in 40:
				await process_frame
			root.get_texture().get_image().save_png(a.substr(6).path_join(file))


## Knappen for valget i ettermælet
func _option(page: EndingWindow, kind: String) -> Dictionary:
	for o in page.view.family_options():
		if o["kind"] == kind:
			return o
	return {}


func _quiet(view: Node) -> void:   # testen driver tiden selv
	view.set_process(false)
	view.set_speed(0)


func _run() -> void:
	var map := MAP_SCENE.instantiate()
	map.world_options = {"villages": 4}
	map.ending = "line"
	root.add_child(map)
	await process_frame
	var site: Dictionary = map.world.get_start_sites()[0]
	var cell := Vector2i(site["x"], site["y"])
	map.open_cell(cell)
	await process_frame
	var view: ValleyView = map._valley_view
	assert(view.settle_at(Vector2i(500, 500)))
	_quiet(view)
	for i in 3000:
		await process_frame
		if not map.others.villages.is_empty() and not map.busy:
			break
	assert(map.others.villages.size() == 4)
	var s: SotsSettlement = view.settlement
	var line := s.get_place()
	assert(map.family_line() == line and map.main_village() == view)
	assert(int(s.get_family(line)["alive"]) == s.get_alive_count())

	# De første ti årene kan slekta bare bryte opp når spillet er slutt
	var page: EndingWindow = view.game_over_panel
	var carry: Button = view.get_node("UI/Pause/VBox/CarryOn")
	view.show_pause_menu(true)
	assert(not carry.visible and not view.family_may_leave())
	view.show_pause_menu(false)
	view.show_ending("closed")
	assert(page.visible and not page.family_button.visible)
	page.keep_playing()
	assert(map.family_options(view).size() == 1 and map.family_options(view)[0]["kind"] == "valley")
	s.set_steward(1)
	for y in 10:
		s.step(24000)
	view._collect_events()
	assert(not s.is_game_over() and view.family_may_leave(), "bygda overlevde ikke ti år")
	view.show_pause_menu(true)
	assert(carry.visible)
	view.show_pause_menu(false)

	# En datterbygd og kin i en nabobygd
	var near := Vector2i(-1, -1)
	for r in [3, 6, 9]:
		for d in [Vector2i(0, -1), Vector2i(0, 1), Vector2i(-1, 0), Vector2i(1, 0), Vector2i(1, 1), Vector2i(-1, -1)]:
			var c: Vector2i = cell + d * r
			if near.x < 0 and map.neighbour_ok(c) and map.land_way(cell, c, 40) and map.world.get_value("land", c.x, c.y) >= 0.5:
				near = c
	assert(near.x >= 0)
	view.leave_to_map()
	map.open_cell(near)
	await process_frame
	var dview: ValleyView = map._valley_view
	assert(dview.found_daughter_at(Vector2i(500, 500), s), dview.status.text)
	_quiet(dview)
	var d: SotsSettlement = dview.settlement
	assert(int(d.get_family(line)["alive"]) > 0)
	var v: Dictionary = map.others.villages[0]
	assert(s.debug_move_to(v["settlement"], 1) >= 0)
	var n: SotsSettlement = v["settlement"]
	assert(int(n.get_family(line)["alive"]) > 0)
	map._visit_home()
	_quiet(view)
	assert(map._valley_view == view and map.main_village() == view)

	# «Carry the family on» fra pausemenyen: tre valg
	view.show_pause_menu(true)
	carry.pressed.emit()
	assert(page.visible and page.title.text == "The family moves on" and page.family_box.visible)
	assert(page.family_box.get_child_count() == 3, str(map.family_options(view)))
	for b in page.family_box.get_children():
		print(b.text)
	await _shot("family_choices.png")

	# 1: nabobygda. Spilleren tar over den slik den er, og den gamle får styrer
	var n_tick := n.get_tick()
	var old_points: int = s.get_legacy()["score"]
	var chosen := _option(page, "neighbour")
	page._choose(chosen)
	assert(page._family_choice == chosen and page.visible)   # spør først
	page.family_dialog.hide()
	page.carry_on(chosen)
	await process_frame
	var nview: ValleyView = map._valley_view
	_quiet(nview)
	assert(nview != view and nview.settlement == n and map.main_village() == nview and n.get_tick() == n_tick)
	assert(n.get_steward() == 0 and s.get_steward() == 2 and n.get_ending()["mode"] == "line")
	assert(int(n.get_legacy()["years"]) == 0 and int(n.get_legacy()["score"]) == 0)
	assert(int(n.get_legacy()["line_alive"]) > 0)
	assert(map.others.villages.size() == 4 and map.live_villages().size() == 2)
	var old: Dictionary = {}
	for q in map.others.villages:
		if q["settlement"] == s:
			old = q
	assert(not old.is_empty() and old["cell"] == cell and String(old["name"]) != "")
	assert(map.world.get_extra_towns().size() == 1 and map.world.town_at(cell.x, cell.y, 0) == int(old["town"]))
	assert(map.family.chapters.size() == 1 and map.family.points() == old_points and map.family.chapters[0]["name"] == old["name"])
	assert(nview.event_log.any(func(e): return String(e["text"]).contains("The family from %s has taken charge" % old["name"])), str(nview.event_log))
	# Ordre virker i den nye bygda, og den gamle kan bare besøkes
	n.set_work_priority(0, 3)
	n.step(1)
	assert(int(n.get_work_priorities()[0]["priority"]) == 3)
	# Alle bygdene går i samme takt
	var t0 := [n.get_tick(), s.get_tick(), d.get_tick()]
	n.step(700)
	map._on_ticked(700, nview)
	assert(n.get_tick() - t0[0] == 700 and s.get_tick() - t0[1] == 700 and d.get_tick() - t0[2] == 700)
	nview.show_book(true)
	var tab: String = nview.book_panel.book["chapters"][0]["id"]
	assert(tab == "family")
	print("\n".join(nview.book_panel.book["chapters"][0]["lines"]))
	await _shot("family_book.png")
	nview.show_book(false)
	nview.leave_to_map()
	await process_frame
	map.show_town(int(old["town"]))
	assert(map.visit_button.visible and map.town_label.text.contains("A headman runs the settlement"))
	map.camera.position = map.cell_center(cell)
	map.camera.zoom = Vector2(2.5, 2.5)
	await _shot("family_map.png")
	map.visit_village(int(old["town"]))
	assert(map._valley_view.foreign == old["name"] and not map._valley_view.windows_row2.visible)
	assert(map._valley_view.family_options().is_empty())
	assert(map._home_view == nview)
	map._visit_home()
	await process_frame

	# 2: datterbygda. Nabobygda får tilbake styreren og beholder nummeret og navnet sitt
	assert(map._valley_view == nview)
	_quiet(nview)
	nview.show_ending("leaving")
	nview.game_over_panel.carry_on(_option(nview.game_over_panel, "daughter"))
	await process_frame
	assert(map._valley_view == dview and map.main_village() == dview and map.live_villages().size() == 1)
	_quiet(dview)
	assert(map.others.villages.size() == 5 and map.others.at_town(int(v["town"]))["name"] == v["name"])
	assert(map.world.get_extra_towns().size() == 1 and n.get_steward() == 2)
	assert(map.family_line() == line and map.family.chapters.size() == 2)

	# 3: en ny dal. Kartet åpnes, og for lange veier over land går ikke
	dview.show_ending("leaving")
	var go := _option(dview.game_over_panel, "valley")
	assert(not go.is_empty())
	dview.game_over_panel._choose(go)
	assert(map._valley_view == null and map.family_leaving == "leaving" and map.family_hint.visible)
	await _shot("family_valley.png")
	map.return_home()   # de ble likevel
	assert(map.family_leaving == "" and not map.family_hint.visible)
	dview.show_ending("leaving")
	dview.game_over_panel._choose(go)
	assert(not map.land_way(near, near + Vector2i(60, 0), 40))
	var fresh := Vector2i(-1, -1)
	for r in range(3, 30, 3):
		for dir in [Vector2i(0, -1), Vector2i(0, 1), Vector2i(-1, 0), Vector2i(1, 0)]:
			var c: Vector2i = near + dir * r
			if fresh.x < 0 and map.neighbour_ok(c) and map.village_at(c) == null and map.world.get_value("land", c.x, c.y) >= 0.5 and map.land_way(near, c, 40):
				fresh = c
	assert(fresh.x >= 0)
	map.open_cell(fresh)
	await process_frame
	var fview: ValleyView = map._valley_view
	map._ask_settle(Vector2i(500, 500))
	assert(map._daughter_dialog.visible and map._daughter_dialog.dialog_text.contains("for good"))
	map._daughter_dialog.hide()
	map._daughter_dialog.confirmed.emit()
	await process_frame
	assert(fview.settlement != null and map.main_village() == fview and map._valley_view == fview, fview.status.text)
	_quiet(fview)
	var f: SotsSettlement = fview.settlement
	assert(f.get_alive_count() >= 6 and int(f.get_family(line)["alive"]) > 0 and f.get_tick() < 10)
	assert(map.family.chapters.size() == 3 and map.others.villages.size() == 6 and map.live_villages().size() == 1)

	# Lagring og lasting: slektsboka, de forlatte bygdene og hovedbygda
	assert(fview.save_now(SAVE) != "")
	var towns: Array = map.world.get_towns().map(func(t): return t["name"])
	var ticks: Array = map.others.villages.map(func(q): return [q["name"], q["settlement"].get_tick()])
	var points: int = map.family.points()
	var again := MAP_SCENE.instantiate()
	map.queue_free()
	await process_frame
	again.pending_load = SaveGame.read(SAVE)
	root.add_child(again)
	await process_frame
	assert(again.load_ok, again.load_error)
	assert(again.world.get_towns().map(func(t): return t["name"]) == towns)
	assert(again.others.villages.map(func(q): return [q["name"], q["settlement"].get_tick()]) == ticks)
	assert(again.family.points() == points and again.family_line() == line and again.main_village() == again._valley_view)
	assert(int(again._valley_view.settlement.get_family(line)["alive"]) == int(f.get_family(line)["alive"]))
	assert(again._valley_view.settlement.get_steward() == 0)

	# Når ingen av slekta lever noe sted, er ettermælet den siste siden
	for q in again.others.villages + [{"settlement": again._valley_view.settlement}]:
		var x: SotsSettlement = q["settlement"]
		while int(x.get_family(line)["alive"]) > 0:
			x.debug_kill(int(x.get_family(line)["head_id"]))
	assert(again.family_living() == 0)
	var last: EndingWindow = again._valley_view.game_over_panel
	again._valley_view.show_ending("line")
	assert(last.subtitle.text.contains("This is the last page") and not last.family_button.visible)
	SaveGame.remove(SAVE)
	print("SLEKTSTEST OK")
	quit()
