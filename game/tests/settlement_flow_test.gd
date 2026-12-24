extends SceneTree
## Hele flyten i dalvisningen uten mus: bosett, klokke, valg av nybygger, lang pause, bygg et hus
## (M4), lukk og åpne igjen.
## Kjør: godot --headless --path game --script res://tests/settlement_flow_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _make_view(w: SotsWorld) -> Node:
	var s0: Dictionary = w.get_start_sites()[0]
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(s0["x"], s0["y"]))
	root.add_child(view)
	return view


## Nærmeste lovlige plass for et bygg, ring for ring rundt start
func _find_place(s: SotsSettlement, type_id: String, start: Vector2i, w := -1, h := -1) -> Vector2i:
	for r in 60:
		for y in range(start.y - r, start.y + r + 1):
			for x in range(start.x - r, start.x + r + 1):
				if maxi(absi(x - start.x), absi(y - start.y)) == r and s.can_place(type_id, x, y, w, h):
					return Vector2i(x, y)
	return Vector2i(-1, -1)


func _press(key: Key) -> void:
	var e := InputEventKey.new()
	e.keycode = key
	e.physical_keycode = key
	e.pressed = true
	root.push_input(e)
	await process_frame
	var r := e.duplicate()
	r.pressed = false
	root.push_input(r)
	await process_frame


func game_over_hide(view: Node) -> void:
	view.get_node("UI/GameOver").visible = false


func _initialize() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := _make_view(w)
	await process_frame

	# Overlegg i farger med tegnforklaring: kodelag gir en farge per kategori, ressurslag skyggelegger ukjent land
	view.overlay_pick.select(1)   # Grunntype
	view._update_overlay()
	var ng: int = view.valley.get_ground_names().size()
	assert(view.overlay.visible and view.legend.visible)
	assert(view.overlay.material.get_shader_parameter("categories") == ng)
	assert(view.legend.get_child(0).get_child_count() == 2 * ng)
	for i in view.OVERLAYS.size():
		if view.OVERLAYS[i][1] == "stone":
			view.overlay_pick.select(i)
	view._update_overlay()
	assert(view.overlay.material.get_shader_parameter("use_mask") == true)
	assert(view.legend.get_child_count() == 3)   # fargestripe + lo/hi + «Not explored yet …» (v0.85)
	view.overlay_pick.select(0)
	view._update_overlay()
	assert(not view.overlay.visible and not view.legend.visible)

	# Spillbarhet rundt midten (startstedet for seed 42)
	var chk: Dictionary = view.valley.get_check()
	assert(chk["farm_ok"] and chk["forest_ok"] and chk["water_ok"])
	assert(view.info.text.contains("Around the centre: soil, forest and water"))

	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(10)
	for i in 600:
		view.advance(1.0 / 60.0)
	var t: int = view.settlement.get_tick()
	assert(t > 0)
	# Lagring med navn fra pausemenyen, og sletting fra lista
	# Testene lagrer aldri i spillerens mappe (en test skrev en gang over den ekte autolagringen)
	assert(SaveGame.testing() and SaveGame.dir() == SaveGame.TEST_DIR)
	assert(SaveGame.real_path(SaveGame.DIR + SaveGame.AUTOSAVE) == SaveGame.TEST_DIR + SaveGame.AUTOSAVE)
	assert(SaveGame.new_path(" Gård: på \"vestsida\"? ") == SaveGame.dir() + "Gård på vestsida.sots")
	assert(SaveGame.new_path("autolagring") != SaveGame.dir() + SaveGame.AUTOSAVE)
	view.show_pause_menu(true)
	view.save_name.text = "_flyttest navn"
	view.get_node("UI/Pause/VBox/Save").pressed.emit()
	var named := SaveGame.dir() + "_flyttest navn.sots"
	assert(FileAccess.file_exists(named) and view.pause_note.text.contains("_flyttest navn"))
	view._show_load_list()
	var del_btn: Button = null
	for row in view.load_list.get_children():
		if (row.get_child(0) as Button).text.begins_with("_flyttest navn") and row.get_child_count() == 2:
			del_btn = row.get_child(1)
	assert(del_btn != null)
	del_btn.pressed.emit()
	assert(FileAccess.file_exists(named))   # første klikk spør bare
	del_btn.pressed.emit()
	assert(not FileAccess.file_exists(named))
	view.show_pause_menu(false)

	# Jevn gange: på 1× tegnes folk mellom forrige og siste tick
	view.set_speed(1)
	var moved := false
	for k in 40:
		view.advance(1.0 / 60.0)
		view._update_settlers()
		assert(view.draw_pos.size() == view.settlement.get_person_count())
		if view._tick_step == 1 and view._acc > 0.1 and view._acc < 0.9:
			for i in view.draw_pos.size():
				var a: Vector2 = view._tick_prev[i]
				var b: Vector2 = view._tick_cur[i]
				if a.distance_to(b) > 0.01 and a.distance_to(b) < 2.0:
					assert(view.interp_pos[i].distance_to(a.lerp(b, clampf(view._acc, 0.0, 1.0))) < 0.001)
					assert(view.draw_pos[i].distance_to(view.interp_pos[i]) < 0.5)   # avrundede hjørner: lite etterslep
					moved = true
	assert(moved, "ingen ble tegnet mellom to tick")
	view.set_speed(10)
	t = view.settlement.get_tick()
	view.select_person(0)
	assert(view.selected == 0)

	# Mellomrom (trykk + slipp) pauser også etter at en hastighetsknapp er klikket
	var x10: Button = view.get_node("UI/Panel/VBox/Speed/X10")
	# Et museklikk gir knappen fokus hvis fokusmodusen tillater det (headless treffer ikke klikk)
	if x10.focus_mode != Control.FOCUS_NONE:
		x10.grab_focus()
	view.set_speed(10)
	var space := InputEventKey.new()
	space.keycode = KEY_SPACE
	space.physical_keycode = KEY_SPACE
	space.pressed = true
	root.push_input(space)
	await process_frame
	var release := space.duplicate()
	release.pressed = false
	root.push_input(release)
	await process_frame
	assert(view.speed == 0, "mellomrom ble spist av en knapp med fokus")

	# Lang pause gir ingen tick; et stort hopp i tid på 10× gir høyst 40 tick på én frame
	view.set_speed(0)
	view.advance(30.0)
	assert(view.settlement.get_tick() == t)
	view.set_speed(10)
	view.advance(30.0)
	assert(view.settlement.get_tick() - t <= 40)

	# M4: tømmerhus og tømmerhogst; Esc i plasseringsmodus avbryter bare plasseringen
	var s: SotsSettlement = view.settlement
	var o: Vector2i = s.get_origin()
	var closes := [0]
	view.closed.connect(func(): closes[0] += 1)
	var house_tile := _find_place(s, "tommerhus", o + Vector2i(0, -10))
	view.planner.begin_placement("tommerhus")
	assert(view.planner.is_placing())
	assert(view.planner.place_at(house_tile))
	assert(view.planner.is_placing(), "blir i plasseringsmodus etter et klikk")
	await _press(KEY_ESCAPE)
	assert(not view.planner.is_placing())
	assert(closes[0] == 0, "Esc i plasseringsmodus lukket dalen")
	# Byggeplanen via input (build_planner.gd): R snur, musa flytter forhåndsvisningen, høyreklikk avbryter
	view.planner.begin_placement("tommerhus")
	await _press(KEY_R)
	assert(view.planner._place_turned, "R snur bygget")
	view._unhandled_input(InputEventMouseMotion.new())
	view.planner.process()
	await process_frame   # _process og tegningen av forhåndsvisningen
	var right := InputEventMouseButton.new()
	right.button_index = MOUSE_BUTTON_RIGHT
	right.pressed = true
	view._unhandled_input(right)
	assert(not view.planner.is_placing(), "høyreklikk avbryter plasseringen")
	var hut_tile := _find_place(s, "tommerhogst", o + Vector2i(14, 8))
	view.planner.begin_placement("tommerhogst")
	assert(view.planner.place_at(hut_tile))
	view.planner.cancel_placement()
	s.step(1)
	var hid := s.get_building_at(house_tile.x, house_tile.y)
	var uid := s.get_building_at(hut_tile.x, hut_tile.y)
	assert(hid >= 0 and uid >= 0)
	assert(s.get_buildings()[hid].has("wait") and s.get_buildings()[hid]["wait"] != 0)   # tomta venter på noe
	assert(InfoText.site_wait_lines(12)[0].contains("quarry") and InfoText.site_wait_lines(0).is_empty())
	s.set_workers(uid, 2)
	var ticks := 0
	while s.get_buildings()[hid]["state"] != "ferdig" and ticks < 30000:
		s.step(200)
		ticks += 200
	assert(s.get_buildings()[hid]["state"] == "ferdig", "huset ble ikke ferdig")
	print("Huset sto etter ", ticks, " tick")
	view.refresh_buildings()
	view.select_building(hid)
	var panel_text: String = view.building_text.text
	assert(view.get_node("UI/Building").visible)
	assert(view.building_title.text.contains("Log house") and panel_text.contains("Timber: 20/20"))
	assert(not panel_text.contains("Waiting for") and s.get_buildings()[hid]["wait"] == 0)
	assert(panel_text.contains("Lives here: household") and panel_text.contains("Beds: "), panel_text)   # M21
	assert(s.get_buildings()[hid]["households"].size() >= 1 and s.get_overview()["cow_price"] == 60)
	# Flyttbare vinduer: trykk og dra i byggpanelet flytter det, slipp stopper
	var bp: Control = view.get_node("UI/Building")
	root.size = Vector2i(1600, 900)   # headless er 64 × 64
	bp.position = Vector2(400, 100)
	var start_pos := bp.position
	var press := InputEventMouseButton.new()
	press.button_index = MOUSE_BUTTON_LEFT
	press.pressed = true
	bp.gui_input.emit(press)
	var drag := InputEventMouseMotion.new()
	drag.relative = Vector2(-40, 25)
	bp.gui_input.emit(drag)
	assert(bp.position.distance_to(start_pos + Vector2(-40, 25)) < 0.5, str(bp.position))
	press.pressed = false
	bp.gui_input.emit(press)
	bp.gui_input.emit(drag)
	assert(bp.position.distance_to(start_pos + Vector2(-40, 25)) < 0.5)
	view.UiDrag.move_by(bp, Vector2(-100000, -100000))   # holdes på skjermen
	assert(bp.position.y >= 0.0 and bp.position.x + bp.size.x >= 59.0)
	assert(InfoText.amount_text(0.03) == "0.03" and InfoText.amount_text(2.0) == "2.0" and InfoText.amount_text(0.0) == "0.0")
	# Vinduer som står stille: knappene i byggvinduet flytter seg ikke når teksten blir kortere eller lengre
	await process_frame
	var minus: Control = view.workers_row.get_node("Minus")
	var at_minus := minus.global_position
	var at_riv: Vector2 = view.demolish_button.global_position
	view.building_text.text = "kort"
	await process_frame
	await process_frame
	assert(minus.global_position == at_minus and view.demolish_button.global_position == at_riv, "knappene flyttet seg")
	view.building_text.text = "lang\n".repeat(60)
	await process_frame
	await process_frame
	assert(minus.global_position == at_minus and view.demolish_button.global_position == at_riv, "knappene flyttet seg")
	assert(not view.workers_row.visible or view.demolish_button.global_position.y - minus.global_position.y > 60.0, "«Riv» står for nær arbeiderknappene")
	# «Riv» spør først
	view._ask_demolish()
	assert(view._demolish_dialog.visible and view._demolish_dialog.dialog_text.begins_with("Demolish Log house"))
	view._demolish_dialog.hide()
	assert(s.get_buildings()[hid]["state"] == "ferdig")
	# Byggelinja: kategorier viser bare sine knapper
	view.planner.show_build_category(1)
	for b in view.build_menu.get_children():
		if b.get_meta("type_id", "") in ["fjos", "lager"]:
			assert(b.visible == (b.get_meta("type_id") == "fjos"))
	view.planner.show_build_category(0)
	# Vinduene til venstre: ett om gangen, inntil hovedpanelet
	view.show_overview(true)
	view.show_priorities(true)
	assert(view.priority_panel.visible and not view.overview_panel.visible)
	assert(view.priority_panel.position.x >= view.get_node("UI/Panel").get_rect().end.x)
	view.show_priorities(false)
	assert(s.get_buildings()[hid].has("burning") and (int(s.get_calendar()["day"]) >= 180 or not s.get_buildings()[hid]["burning"]))   # ingen fyring før senhøsten
	view.select_building(-1)
	# Hendelsesloggen (H): hendelsene fra byggingen er med, med dato, og panelet åpnes og lukkes
	view.refresh_buildings()
	await _press(KEY_H)
	assert(view.log_panel.visible and view.log_panel.log_text().contains("Year 1"), view.log_panel.log_text().left(300))
	assert(view.log_panel.log_text().begins_with("No one has died") or view.log_panel.log_text().begins_with("Gone from the settlement"))
	await _press(KEY_H)
	assert(not view.log_panel.visible)

	# M5: åker, årstid, ressurslinje, behov og varsler
	var field_tile := _find_place(s, "aker", o + Vector2i(-25, 12))
	assert(field_tile.x >= 0, "fant ingen plass til åker")
	assert(view.planner.get_place_reason_text("aker", Vector2i(-50, -50)) != "")
	view.planner.begin_placement("aker")
	assert(view.planner.place_at(field_tile))
	view.planner.cancel_placement()
	s.step(1)
	var fid := s.get_building_at(field_tile.x, field_tile.y)
	assert(fid >= 0)
	s.set_workers(fid, 4)
	var ripe_seen := false
	var harvested := false
	while s.get_calendar()["day"] < 156 and not s.is_game_over():
		s.step(100)
		var f: Dictionary = s.get_buildings()[fid]
		if f["state"] == "ferdig":
			ripe_seen = ripe_seen or Array(f["field"]).has(2)
			harvested = harvested or f["grain_stack"] > 0
		for e in s.take_events():
			assert(e["text"] != "")
	print("Åker: ", s.get_buildings()[fid]["name"], " frost dag ", s.get_buildings()[fid]["frost_day"], ", moden sett ", ripe_seen, ", høstet ", harvested)
	assert(ripe_seen and harvested, "åkeren ga ikke korn")
	view.refresh_buildings()
	var st: Dictionary = s.get_stock_totals()
	var res_text: String = view.get_node("UI/Resources").text
	assert(res_text.begins_with("People: %d   |   Food: " % s.get_alive_count()), res_text)   # v0.85: all mat samlet først (v0.96: grupper)
	assert(res_text.contains("(grain %d, potatoes" % st["korn"]) and res_text.contains("days)"), res_text)
	assert(res_text.contains("Firewood: %d" % st["ved"]) and res_text.contains("Timber: %d" % st["tommer"]), res_text)
	view._update_clock()
	assert(view.get_node("UI/Panel/VBox/Clock").text.begins_with("Summer") or view.get_node("UI/Panel/VBox/Clock").text.begins_with("Autumn"))
	view.select_person(0)
	assert(view.person_text.text.contains("Hunger"))
	view.select_person(-1)
	view.select_building(fid)
	assert(view.building_text.text.contains("Frost-free"))
	view.select_building(-1)
	assert(view.warnings_text() is String)
	view.show_game_over()
	assert(view.get_node("UI/GameOver").visible)

	# M6: gener i personpanelet og slektstre
	var alive := 0
	while s.get_person(alive)["dead"]:
		alive += 1
	view.select_person(alive)
	assert(view.person_text.text.contains("Genes:"))
	view.show_family_tree(alive)
	assert(view.get_node("UI/FamilyTree").visible)
	assert(view.family_tree_text().contains(s.get_person(alive)["first_name"]))
	view.show_family_tree(-1)
	assert(not view.get_node("UI/FamilyTree").visible)

	# M7: bygdeoversikt
	view.show_overview(true)
	assert(view.get_node("UI/Overview").visible)
	assert(view.overview_text().contains("Food") and view.overview_text().contains("days"), view.overview_text())
	view.show_overview(false)
	assert(not view.get_node("UI/Overview").visible)
	# M8: stein, steinbrudd og lagerbygg
	var stone_button := false
	for b in view.build_menu.get_children():
		stone_button = stone_button or (b is Button and b.text.contains("12 stone"))
	assert(stone_button, "byggemenyen viser ikke steinkostnaden")
	view.refresh_buildings()
	assert(view.get_node("UI/Resources").text.contains("Stone: "))
	assert(view.overview_text().contains("Spoiled this year"))
	var no_stone := false
	for y in range(o.y - 30, o.y + 30):
		for x in range(o.x - 30, o.x + 30):
			if not no_stone and s.can_place("stabbur", x, y) and s.can_place("stabbur", x + 1, y + 1):
				no_stone = view.planner.get_place_reason_text("steinbrudd", Vector2i(x, y)).begins_with("too little stone here")
	assert(no_stone, "fant ingen plass med grunnen «for lite stein her»")
	var barn_tile := _find_place(s, "kornlave", o + Vector2i(-12, 22))
	view.planner.begin_placement("kornlave")
	assert(view.planner.place_at(barn_tile))
	view.planner.cancel_placement()
	s.step(1)
	var barn := s.get_building_at(barn_tile.x, barn_tile.y)
	view.select_building(barn)
	assert(view.building_text.text.contains("Stone: 0/12"), view.building_text.text)
	view.select_building(-1)
	# M9: husdyr og høy
	var barn_button := false
	var meadow_button := false
	for b in view.build_menu.get_children():
		barn_button = barn_button or (b is Button and b.text == "Cowshed\n20 timber")
		meadow_button = meadow_button or (b is Button and b.text.begins_with("Hay meadow\n"))
	assert(barn_button and meadow_button, "byggemenyen mangler fjøs eller slåtteng")
	view.refresh_buildings()
	var res: String = view.get_node("UI/Resources").text
	assert(res.contains("Hay: ") and res.contains("cheese ") and res.contains("Cows: "), res)
	assert(view.overview_text().contains("Cows: ") and view.overview_text().contains("without a cowshed"), view.overview_text())
	var fjos_tile := _find_place(s, "fjos", o + Vector2i(14, 22))
	view.planner.begin_placement("fjos")
	assert(view.planner.place_at(fjos_tile))
	view.planner.cancel_placement()
	s.step(1)
	view.select_building(s.get_building_at(fjos_tile.x, fjos_tile.y))
	var fjos_text: String = view.building_text.text
	assert(fjos_text.contains("Cows: 0/6") and fjos_text.contains("Timber: 0/20"), fjos_text)
	var fjos_id := s.get_building_at(fjos_tile.x, fjos_tile.y)   # M21: tomta kan ikke kjøpe ku
	assert(not view.buy_cow_button.visible and s.get_buy_cow_reason(fjos_id).contains("finished cowshed"))
	view.select_building(-1)
	# Gjennomgang: en ny slåtteng før dag 80 er ikke «slått», graset vokser
	var meadow_tile := _find_place(s, "slatteng", o + Vector2i(-24, -20))
	view.planner.begin_placement("slatteng")
	assert(view.planner.place_at(meadow_tile))
	view.planner.cancel_placement()
	s.step(1)
	view.select_building(s.get_building_at(meadow_tile.x, meadow_tile.y))
	var mb: Dictionary = s.get_buildings()[s.get_building_at(meadow_tile.x, meadow_tile.y)]
	var spring := "\n".join(InfoText.meadow_lines(mb, 30))
	assert(spring.contains("The grass is growing") and not spring.contains("mown 64"), spring)
	assert("\n".join(InfoText.meadow_lines(mb, 90)).contains("Ripe grass"))
	view.select_building(-1)
	# M12: beite, seter og stølsdrift
	var grazed_mb := mb.duplicate()
	grazed_mb["grazed"] = 0.3
	var grazed_text := "\n".join(InfoText.meadow_lines(grazed_mb, 90))
	assert(grazed_text.contains("Grazed: 30 %"), grazed_text)
	assert(not "\n".join(InfoText.meadow_lines(mb, 90)).contains("Grazed"))
	var seter_text := "\n".join(InfoText.seter_lines({"cows": 6, "cows_capacity": 8, "cheese_stack": 3, "cheese_capacity": 30}))
	assert(seter_text.contains("Cows: 6/8 (at the seter on days 61–150)") and seter_text.contains("Cheese in the stack: 3/30"), seter_text)
	assert(view.planner.get_place_reason_text("seter", o + Vector2i(5, 0)).begins_with("too close to the settlement"))
	# M13: bro må stå på vann
	assert(view.planner.get_place_reason_text("bro", o + Vector2i(5, 0)).begins_with("a bridge must stand on water"))
	assert(view.overview_text().contains("at the seter"), view.overview_text())
	# M14: fiskebu
	var fish_text := "\n".join(InfoText.fishery_lines({"fish_richness": 0.25, "fish_sea": false, "fish_stack": 3, "fish_capacity": 20}))
	assert(fish_text.contains("Fishing water: 25 % (fresh water, frozen in winter)") and fish_text.contains("Fish in the stack: 3/20"), fish_text)
	assert("\n".join(InfoText.fishery_lines({"fish_richness": 0.6, "fish_sea": true, "fish_stack": 0, "fish_capacity": 20})).contains("Fishing water: 60 % (sea)"))
	# M35: hestene i «Bygda»
	assert(InfoText.horse_text({"horse_bonus": 0.3}) == "Horses: sowing and reaping go 30 % faster")
	assert(InfoText.horse_text({}).begins_with("Horses: none"))
	# M34: naustet viser banken, skreien og fangsten per tur
	var bl34 := "\n".join(InfoText.fishery_lines({"boat": true, "fish_richness": 0.6, "fish_sea": true, "fish_stack": 0, "fish_capacity": 30},
		{"bank_found": true, "bank_quality": 0.48, "skrei_quality": 0.5, "skrei_season": false, "boat_catch": 2}))
	assert(bl34.contains("Fishing bank: found (quality 48 %)") and bl34.contains("Skrei (spawning cod): February–April") and bl34.contains("Catch per trip: 2 fish"), bl34)
	assert(view.planner.get_place_reason_text("fiskebu", o + Vector2i(5, 0)).begins_with("too little fishing water here"))
	assert(view.overview_text().contains("Fish: "), view.overview_text())
	assert(view.resources_text().contains("fish "), view.resources_text())
	# v0.96: ressurslinja i grupper, vintervarsel, klikk på varslene og statistikkvinduet
	assert(view.resources_text().contains("   |   Firewood: ") and view.resources_text().begins_with("People: "), view.resources_text())
	assert(InfoText.season_warnings(100, 50.0, 10.0).is_empty())
	assert(InfoText.season_warnings(215, 900.0, 80.0)[0].begins_with("Firewood lasts 80 of about 150"), str(InfoText.season_warnings(215, 900.0, 80.0)))
	assert(InfoText.season_warnings(300, 30.0, 900.0)[0] == "Food lasts 30 days – about 205 until the next harvest", str(InfoText.season_warnings(300, 30.0, 900.0)))
	view.warning_targets.assign([Vector2(12, 34), Vector2(56, 78)])
	assert(view.jump_to_warning() and view.jump_to_warning() and view.camera.position == Vector2(56, 78))
	view.show_stats(true)
	assert(view.stats_panel.visible and view.stats_graph != null)
	var hist: Dictionary = view.settlement.get_history()
	assert(hist.has("day") and hist.has("people") and hist["day"].size() == hist["people"].size(), str(hist.keys()))
	assert(StatsWindow.summary(hist) != "")
	# v0.97: statistikkvinduet med faner – alle fanene tegnes uten feil, og historikken har alle tallene
	for k in ["died_hunger", "grain", "timber", "cows", "temperature", "workers", "moved_in_year"]:
		assert(hist.has(k) and hist[k].size() == hist["day"].size(), k)
	for ti in view.stats_panel.TABS.size():
		view.stats_panel.show_tab(ti)
	for ri in view.stats_panel.RANGES.size():
		view.stats_panel.set_range(ri)
	# v0.99: det som er laget og handelen per år, og tallene til CSV
	assert(hist.has("made_grain") and hist.has("sold") and hist.has("spent") and hist["made_timber"].size() == hist["day"].size())
	view.stats_panel.show_tab("Production")
	assert(view.stats_panel.bars["harvest"].stacks.size() == 4 and view.stats_panel.bars["made_mat"].labels.size() >= 1)
	view.stats_panel.show_tab("Trade")
	assert(view.stats_panel.bars["trade_year"].stacks.size() == 2)
	var py := StatsWindow.per_year({"day": PackedInt32Array([10, 364, 370, 729, 740]), "x": PackedFloat32Array([1, 5, 6, 12, 13])},
		"x", Vector2i(1, 3))
	assert(py == [5.0, 7.0, 1.0], str(py))
	var pyn := StatsWindow.per_year({"day": PackedInt32Array([364, 729]), "x": PackedFloat32Array([NAN, 12])}, "x", Vector2i(1, 2))
	assert(pyn == [0.0, 0.0], str(pyn))   # eldre lagring: første kjente år har ikke noe år før seg
	var csv_path: String = view.stats_panel.export_csv()
	var csv := FileAccess.get_file_as_string(csv_path)
	assert(csv_path.begins_with("user://test_statistikk/") and csv.begins_with("year,day,people,"), csv.left(200))
	assert(csv.count("\n") == hist["day"].size() + 1 and view.stats_panel.export_note.text.begins_with("Written to"))
	view.stats_panel.show_tab("Deaths")
	assert(view.stats_panel.bars["causes"].rows.size() == 5)
	view.stats_panel.show_tab("Work")
	assert(view.stats_panel.bars["skills"].rows.size() == 6 and view.stats_panel.bars["jobs"].rows.size() >= 3)
	view.stats_panel.show_tab("People")
	var pyr: Array = view.stats_panel.bars["pyramid"].rows
	var in_pyr := 0
	for row in pyr:
		in_pyr += int(row["left"]) + int(row["right"])
	assert(in_pyr == view.settlement.get_alive_count(), "%d %d" % [in_pyr, view.settlement.get_alive_count()])
	assert(view.stats_panel.summary({"day": PackedInt32Array()}).begins_with("The first point"))
	view.show_stats(false)
	assert(view.overview_text().contains("Flour: ") and view.resources_text().contains("flour "))   # M26
	var ml: Array[String] = InfoText.mill_lines({"mill_power": 0.5, "mill_speed": 0.5, "mill_frozen": false, "mill_in_stock": 5,
		"mill_in_capacity": 20, "mill_stack": 6, "mill_capacity": 30})
	assert(ml.size() == 3 and ml[0].contains("50 %") and ml[2] == "Flour in the stack: 6/30", str(ml))
	var sl: Array[String] = InfoText.mill_lines({"mill_power": 1.0, "mill_speed": 1.0, "mill_frozen": false, "mill_in_stock": 2,
		"mill_in_capacity": 6, "mill_stack": 8, "mill_capacity": 40, "mill_in": "tommer", "mill_out": "bord"})   # M27: sagbruk
	assert(sl[0].contains("sawing") and sl[1] == "Timber inside: 2/6" and sl[2] == "Planks in the stack: 8/40", str(sl))
	assert(view.resources_text().contains("Planks: ") and view.overview_text().contains("Planks: "))
	assert(InfoText.site_wait_lines(512 | 256)[0].contains("build a sawmill"), str(InfoText.site_wait_lines(512 | 256)))
	var bl: Array[String] = InfoText.mill_lines({"mill_water": false, "mill_power": 1.0, "mill_speed": 1.0, "mill_frozen": false,
		"mill_in_stock": 4, "mill_in_capacity": 8, "mill_stack": 3, "mill_capacity": 20, "mill_in": "myrmalm", "mill_out": "jern"})   # M28
	assert(bl.size() == 2 and bl[0] == "Bog ore inside: 4/8" and bl[1] == "Iron in the stack: 3/20", str(bl))
	assert(view.overview_text().contains("Iron tools: no"), view.overview_text())
	assert(InfoText.tools_text({"tools": true, "iron_per_day": 0.12}).contains("0.12 iron a day"), InfoText.tools_text({"tools": true, "iron_per_day": 0.12}))
	var hl: Array[String] = InfoText.fishery_lines({"hunt": true, "fish_richness": 0.64, "game_base": 0.8, "fish_stack": 3,
		"fish_capacity": 20, "fish_sea": false})   # M29
	assert(hl[0] == "Game: 64 % (full: 80 %)" and hl[1] == "Meat in the stack: 3/20", str(hl))
	assert(view.overview_text().contains("Meat: ") and view.resources_text().contains("meat "))
	var wl: Array[String] = InfoText.mill_lines({"mill_water": false, "mill_power": 1.0, "mill_speed": 1.0, "mill_frozen": false,
		"mill_in_stock": 6, "mill_in_capacity": 9, "mill_stack": 2, "mill_capacity": 20, "mill_in": "lin", "mill_out": "klaer"})   # M30
	assert(wl.size() == 2 and wl[0] == "Flax inside: 6/9" and wl[1] == "Clothes in the stack: 2/20", str(wl))
	assert(view.overview_text().contains("Clothes: no"), view.overview_text())
	assert(InfoText.clothes_text({"clothes_on": true, "clothes_per_day": 0.25}).contains("30 % more slowly"))
	assert(view.overview_text().contains("Sheep: 0, wool: 0"), view.overview_text())   # M31
	var fold := _find_place(view.settlement, "sauefjos", o + Vector2i(-12, 6))
	assert(fold.x >= 0)
	view.settlement.place_building("sauefjos", fold.x, fold.y, -1, -1, 1)
	view.settlement.step(1)
	var fold_id: int = view.settlement.get_building_at(fold.x, fold.y)
	view.settlement.debug_finish_building(fold_id)
	var why: String = view.settlement.get_buy_cow_reason(fold_id)
	if why == "":
		view.settlement.debug_set_drover_days(0)
		view.settlement.buy_cow(fold_id)
		view.settlement.step(1)
		var fb: Dictionary = view.settlement.get_buildings()[fold_id]
		assert(fb["sheep"] and fb["cows"] == 1, str(fb["cows"]))
		assert(view.settlement.get_overview()["sheep"] == 1 and view.resources_text().contains("Sheep: 1"), view.resources_text())
	else:
		assert(why.contains("sau") or why.contains("korn"), why)
	print("SAUEFJØS ", why, " ", view.settlement.get_calendar())
	var ore_reason := false   # en malmgrop utenfor myr får forklaringen
	for k in range(4, 30):
		ore_reason = ore_reason or view.planner.get_place_reason_text("malmgrop", o + Vector2i(k, -k)).begins_with("too little bog ore here")
	assert(ore_reason)
	# M15: humør og sorg
	var mood_text := "\n".join(InfoText.mood_lines({"mood": 0.72, "mood_reasons": ["has a house", "grieving for Olav"]}))
	assert(mood_text.contains("Mood: 72 % (neutral)") and mood_text.contains("has a house, grieving for Olav"), mood_text)
	assert("\n".join(InfoText.mood_lines({"mood": 0.85, "mood_reasons": []})).contains("Mood: 85 % (good)"))
	assert("\n".join(InfoText.mood_lines({"mood": 0.2, "mood_reasons": ["hungry"]})).contains("Mood: 20 % (sad)"))
	# M16: flyttevarsel og merke i slektstreet
	var leave_text := "\n".join(InfoText.mood_lines({"mood": 0.2, "mood_reasons": [], "leave_in_days": 12}))
	assert(leave_text.contains("moving away in 12 days"), leave_text)
	assert(InfoText.gone_mark({"dead": true, "moved": true}) == " (moved away)" and InfoText.gone_mark({"dead": true}) == " †")
	assert(InfoText.gone_mark({"dead": false, "moved": false}) == "")
	assert(view.overview_text().contains("moved in") and view.overview_text().contains("Unhappy households"))
	# M17: farer i tekst
	assert(InfoText.hazard_text({"flood": 0.6, "avalanche": 0.3}) == "Flood risk 60 %, avalanche risk 30 %")
	assert(InfoText.hazard_text({"flood": 0.0, "avalanche": 0.2}) == "Avalanche risk 20 %")
	assert(InfoText.hazard_text({"flood": 0.01, "avalanche": 0.0}) == "")
	assert(InfoText.hazard_text({"surge": 0.5, "rock": 0.2}) == "Storm surge risk 50 %, rockfall risk 20 %")   # M36
	# M39: handelsvinduet – sett korn til «selg over 300», gjelder fra neste tick
	view.show_trade(true)
	assert(view.trade_panel.visible and view.trade_panel.rows.size() == 31)   # M65: fem nye   # M61: vogn og kløvsal; M52: hund; M42: glass, ovn, slåmaskin; M45: poteter; M48: tørrfisk; M49: kull, tjære
	view.trade_panel.set_horse_order(2)   # M42: bestill hester
	view.trade_panel.set_trade(2, 1, 300)
	view.settlement.step(1)
	var tr: Dictionary = view.settlement.get_trade()
	assert(int(tr["goods"][2]["mode"]) == 1 and int(tr["goods"][2]["level"]) == 300 and tr["goods"][2]["id"] == "korn")
	assert(TradeWindow.head_text(tr, 0).begins_with("Build a trading post"))
	assert(int(tr["horse_order"]) == 2 and TradeWindow.horse_order_text(tr).contains("build a stable first"))
	var home_l: Array[String] = InfoText.home_lines({"glass": 1, "glass_need": 3, "windows": false, "stove": false})
	assert(home_l[0].contains("shutters") and home_l[0].contains("1/3") and home_l[1].contains("open fireplace"))
	assert(InfoText.home_text({"houses_done": 2, "houses_windows": 1, "houses_stove": 0}) == "Houses with glass: 1 of 2, with a stove: 0")
	view.trade_panel.set_horse_order(0)
	assert(TradeWindow.head_text({"post": 3, "next_day": 109, "capacity": 120, "relation": 12.0, "credit": 4.0, "visits": 1}, 100)
		.begins_with("The merchant comes on day 110 (in 9 days)"))
	view.show_trade(false)
	# M40: tinget – sett loven fattigkasse, gjelder fra neste tick
	view.show_ting(true)
	assert(view.ting_panel.visible and not view.trade_panel.visible and view.ting_panel.policy_buttons.size() == 4)
	view.ting_panel.set_policy(2)
	view.settlement.step(1)
	var pol: Dictionary = view.settlement.get_politics()
	assert(int(pol["policy"]) == 2 and pol["policy_name"] == "poor relief")
	assert(int(pol["farmers"]) + int(pol["cottars"]) == view.settlement.get_alive_count())
	assert(TingWindow.ting_text(pol, 0).contains("The assembly meets on day 171"))
	assert(view.settlement.get_person(0)["class"] in ["farmer", "cottar"])
	view.ting_panel.set_policy(0)
	view.show_ting(false)
	# M41: lyden – bakgrunn etter årstid, lyd ved hendelser, M slår av
	assert(view.sound != null and view.sound._fx.size() == 8 and view.sound._fx["klokke"] != null)
	var amb: Dictionary = view.sound.ambience_target()
	assert(amb.values().max() == 1.0)
	view.sound.on_event(0)
	assert(view.sound._last_event.has("klokke"))
	await _press(KEY_M)
	assert(view.sound.muted and view.sound.ambience_target().values().max() == 0.0)
	await _press(KEY_M)
	assert(not view.sound.muted)
	assert(view.overview_text().contains("In danger zones"))
	# M19: voller i byggpanelet
	assert(InfoText.guard_lines({"guard": "flom", "guard_reach": 6}) == ["Protects against floods within 6 tiles"])
	assert(InfoText.guard_lines({"guard": "", "guarded_flood": true, "guarded_avalanche": false}) == ["Protected by a flood bank"])
	# M18: årets karakter i tekst
	var bad_year: String = InfoText.year_text({"kind": "bad year", "sow_start": 30, "frost_shift": -15, "yield": 0.7})
	assert(bad_year == "The year: bad year (spring 10 days late, frost 15 days early, harvest 70 %)", bad_year)
	assert(InfoText.year_text({"kind": "normal year", "sow_start": 20, "frost_shift": 0, "yield": 1.0}) == "The year: normal year")
	assert(view.overview_text().contains("The year: normal year"))
	assert(view.overview_text().contains("Mood: "), view.overview_text())
	# M10: vær i klokkelinja, hesje i menyen og hesjepanelet
	view._update_clock()
	var clock_text: String = view.get_node("UI/Panel/VBox/Clock").text
	assert(clock_text.contains("Forecast:") and clock_text.contains("%"), clock_text)
	var rack_button := false
	for b in view.build_menu.get_children():
		rack_button = rack_button or (b is Button and b.text == "Hesje\n2 timber")
	assert(rack_button, "byggemenyen mangler hesje")
	var rack_tile := _find_place(s, "hesje", o + Vector2i(-28, -10))
	view.planner.begin_placement("hesje")
	assert(view.planner.place_at(rack_tile))
	view.planner.cancel_placement()
	s.step(1)
	var rid := s.get_building_at(rack_tile.x, rack_tile.y)
	assert(rid >= 0)
	view.select_building(rid)
	var rack_text: String = view.building_text.text
	assert(rack_text.contains("Grass: 0/40"), rack_text)
	view.select_building(-1)
	var ready_rack := {"hay": 40, "hay_capacity": 40, "dryness": 1.0, "ready": true}
	var wet_rack := {"hay": 40, "hay_capacity": 40, "dryness": 0.6, "ready": false}
	assert("\n".join(InfoText.rack_lines(ready_rack, 3)).contains("Can be taken in: yes"))
	var wet_text := "\n".join(InfoText.rack_lines(wet_rack, 1))
	assert(wet_text.contains("Can be taken in: no") and wet_text.contains("Dryness: 60 %") and wet_text.contains("1 of 3"), wet_text)
	assert(view.overview_text().contains("drying"), view.overview_text())

	# v0.72: uten stein på lager (og uten steinbrudd) vises ikke grunnmur; med stein gjør den det
	var stone_now: int = view.settlement.get_stock_totals()["stein"]
	assert(((int(view.settlement.get_unavailable_options("tommerhus")) & 1) != 0) == (stone_now == 0 and not view.settlement.is_type_available("kornlave")))
	view.settlement.debug_add_goods(3, 20)
	assert((int(view.settlement.get_unavailable_options("tommerhus")) & 1) == 0 and view.settlement.is_type_available("kornlave"))
	# M11: størrelse og grunnmur i plasseringsmodus (E/C/Z bredde og dybde, R snu, F grunnmur)
	view.planner.begin_placement("tommerhus")
	assert(view.planner.placement_size() == Vector2i(3, 3) and not view.planner.placement_foundation())
	await _press(KEY_E)
	assert(view.planner.placement_size() == Vector2i(4, 3))
	await _press(KEY_C)
	assert(view.planner.placement_size() == Vector2i(4, 4))
	await _press(KEY_Z)
	await _press(KEY_F)
	assert(view.planner.placement_foundation())
	await _press(KEY_R)
	assert(view.planner.placement_size() == Vector2i(3, 4))
	await _press(KEY_E)   # snudd: E gjør fortsatt bygget bredere på skjermen
	assert(view.planner.placement_size() == Vector2i(4, 4), str(view.planner.placement_size()))
	await _press(KEY_Q)
	await _press(KEY_R)
	assert(view.planner.placement_size() == Vector2i(4, 3))
	var place_text: String = view.get_node("UI/Panel/VBox/Status").text
	assert(place_text.contains("4×3") and place_text.contains("27 timber") and place_text.contains("6 stone"), place_text)
	assert(view.planner.placement_status().contains("Esc cancels"), view.planner.placement_status())
	var big_tile := _find_place(s, "tommerhus", o + Vector2i(30, 10), 4, 3)
	assert(view.planner.place_at(big_tile))
	view.planner.cancel_placement()
	s.step(1)
	var big_id := s.get_building_at(big_tile.x, big_tile.y)
	assert(big_id >= 0)
	var big: Dictionary = s.get_buildings()[big_id]
	assert(big["w"] == 4 and big["h"] == 3 and big["foundation"] and big["stone_cost"] == 6, str(big))
	view.select_building(hid)   # huset fra starten er ferdig og har stått noen dager
	var house_text: String = view.building_text.text
	assert(house_text.contains("Condition: ") and house_text.contains("no foundation – rotting"), house_text)
	view.select_building(-1)
	var bare_lines := "\n".join(InfoText.condition_lines({"condition": 0.85, "foundation": false, "repairing": true, "timber_cost": 20}))
	assert(bare_lines.contains("Condition: 85 %") and bare_lines.contains("no foundation – rotting") and bare_lines.contains("Being repaired"), bare_lines)
	var founded_lines := "\n".join(InfoText.condition_lines({"condition": 1.0, "foundation": true, "repairing": false, "timber_cost": 20}))
	assert(founded_lines.contains("Condition: 100 % (foundation)"), founded_lines)
	assert(view.overview_text().contains("Worn buildings: 0"), view.overview_text())

	# M25: byggeplan – merk tomta ved å dra, velg i planvinduet, «Bygg» legger ut tomta med valgene
	view.planner.begin_placement("fjos")
	var fj := _find_place(s, "fjos", o + Vector2i(-30, 20), 5, 4)
	assert(fj.x >= 0)
	view.planner._begin_mark(Vector2(fj) + Vector2(0.5, 0.5), true)   # rektangel (som med Shift)
	view.planner._mark_to = fj + Vector2i(4, 3)
	assert(view.planner._mark_rect() == Rect2i(fj, Vector2i(5, 4)), str(view.planner._mark_rect()))
	view.planner._mark_to = fj + Vector2i(20, 1)   # for langt: holdes innenfor typens grenser (snudd om det passer bedre)
	assert(view.planner._mark_rect().size.x <= 6 and view.planner._mark_rect().size.y >= 3, str(view.planner._mark_rect()))
	view.planner._end_mark(Vector2(fj + Vector2i(4, 3)) + Vector2(0.5, 0.5))
	assert(view.planner.is_planning() and view.plan_panel.visible and view.planner.is_placing())
	assert(not view.building_panel.visible and not view.person_panel.visible)
	assert(view.plan_title.text == "Plan Cowshed", view.plan_title.text)
	var plan0: String = view.plan_text.text
	assert(plan0.contains("Cowshed 5×4") and plan0.contains("Costs: ") and plan0.contains("room for") and plan0.contains("Lasts: "), plan0)
	for bit in [BuildCatalog.OPT_FOUNDATION, BuildCatalog.OPT_STONE, BuildCatalog.OPT_FLOORS, BuildCatalog.OPT_MANURE]:
		assert(not view.planner.plan_checks[bit].disabled, "fjøset har alle valgene")
	assert(view.planner.plan_checks[BuildCatalog.OPT_PLANKS].disabled, "fjøset kles ikke med bord")
	var build_at: Vector2 = view.plan_build_button.global_position
	view.planner.set_plan_option(BuildCatalog.OPT_MANURE, true)
	view.planner.set_plan_option(BuildCatalog.OPT_STONE, true)
	assert(view.planner.plan_checks[BuildCatalog.OPT_FOUNDATION].disabled and view.planner.plan_checks[BuildCatalog.OPT_FOUNDATION].button_pressed, "steinvegger har grunnmur")
	var plan1: String = view.plan_text.text
	assert(plan1.contains("Manure cellar: up to") and plan1 != plan0, plan1)
	assert(view.plan_build_button.global_position == build_at, "Bygg-knappen flyttet seg")
	await _press(KEY_ESCAPE)   # Esc forkaster planen, men blir i plasseringsmodus
	assert(not view.planner.is_planning() and not view.plan_panel.visible and view.planner.is_placing())
	assert(view.planner.open_plan(fj, Vector2i(5, 4)))
	await _press(KEY_ENTER)    # Enter = Bygg
	assert(not view.planner.is_planning() and view.planner.is_placing())
	view.planner.cancel_placement()
	s.step(1)
	var plan_id := s.get_building_at(fj.x, fj.y)
	assert(plan_id >= 0)
	var plan_b: Dictionary = s.get_buildings()[plan_id]
	assert(plan_b["manure_cellar"] and plan_b["stone_walls"] and plan_b["foundation"] and plan_b["floors"] == 1 and plan_b["w"] == 5, str(plan_b))
	view.select_building(plan_id)
	assert(view.building_text.text.contains("Built with: stone walls, manure cellar"), view.building_text.text)
	view.select_building(-1)
	# Huset har ikke møkkakjeller: valget er grått
	view.planner.begin_placement("tommerhus")
	assert(view.planner.open_plan(_find_place(s, "tommerhus", o + Vector2i(-30, -20)), Vector2i(3, 3)))
	assert(view.planner.plan_checks[BuildCatalog.OPT_MANURE].disabled and not view.planner.plan_checks[BuildCatalog.OPT_FLOORS].disabled)
	view.planner.set_plan_option(BuildCatalog.OPT_FLOORS, true)
	assert(view.plan_text.text.contains("16 beds") and view.plan_text.text.contains("Firewood: 1.5"), view.plan_text.text)
	view.planner.set_plan_option(BuildCatalog.OPT_FLOORS, false)
	# v0.72: uten sagbruk eller bord på lager vises ikke bordkledning; med bord på lager gjør den det
	if int(s.get_stock_totals()["bord"]) == 0:
		assert(not view.planner.plan_checks[BuildCatalog.OPT_PLANKS].visible and not s.is_type_available("skolestue"))
		var extra_store := _find_place(s, "lager", o + Vector2i(30, -30))   # lageret er fullt: et nytt tar imot bordene
		s.place_building("lager", extra_store.x, extra_store.y, 4, 4, 0)
		s.step(1)
		s.debug_finish_building(s.get_building_at(extra_store.x, extra_store.y))
		s.debug_add_goods(9, 20)
		view.planner.set_plan_option(BuildCatalog.OPT_FLOORS, false)
	assert(view.planner.plan_checks[BuildCatalog.OPT_PLANKS].visible and s.is_type_available("skolestue"),
		"bord %d, skolestue %s, mangler %d" % [s.get_stock_totals()["bord"], s.is_type_available("skolestue"), s.get_unavailable_options("tommerhus")])
	# M27: bordkledning koster bord og sparer ved; steinvegger utelukker den
	assert(not view.planner.plan_checks[BuildCatalog.OPT_PLANKS].disabled)
	view.planner.set_plan_option(BuildCatalog.OPT_PLANKS, true)
	assert(view.plan_text.text.contains("9 planks") and view.plan_text.text.contains("Firewood: 0.7"), view.plan_text.text)
	view.planner.set_plan_option(BuildCatalog.OPT_STONE, true)
	assert(view.planner.plan_checks[BuildCatalog.OPT_PLANKS].disabled and not view.planner.plan_checks[BuildCatalog.OPT_PLANKS].button_pressed)
	assert(not view.plan_text.text.contains("bord"), view.plan_text.text)
	view.planner.set_plan_option(BuildCatalog.OPT_STONE, false)
	view.planner.set_plan_option(BuildCatalog.OPT_PLANKS, false)
	view.planner.cancel_placement()
	assert(not view.plan_panel.visible)

	# v0.68: tomt med vegger. Åker i L-form: seks vegger, den siste lukker tomta og åpner planen
	view.planner.begin_placement("aker")
	assert(view.planner.wall_mode())
	var ak := _find_place(s, "aker", o + Vector2i(25, 25), 8, 8)
	assert(ak.x >= 0)
	var l_corners: Array[Vector2i] = [ak, ak + Vector2i(8, 0), ak + Vector2i(8, 4), ak + Vector2i(4, 4), ak + Vector2i(4, 8),
		ak + Vector2i(0, 8), ak]
	# Første vegg dras med musa (trykk, dra skrått – veggen holder seg vannrett – slipp)
	view.planner._begin_mark(Vector2(ak) + Vector2(0.1, 0.1))
	assert(not view.planner._rect_mark)
	view.planner._end_mark(Vector2(ak + Vector2i(8, 1)) + Vector2(0.2, 0.1))
	assert(view.planner.walls.size() == 1 and view.planner.walls[0][1] == ak + Vector2i(8, 0), str(view.planner.walls))
	assert(view.status.text.contains("1 wall"), view.status.text)
	view.planner.add_wall(l_corners[1], l_corners[2])
	view.planner.undo_wall()   # høyreklikk/Backspace angrer siste vegg
	assert(view.planner.walls.size() == 1)
	for i in range(1, 5):
		assert(not view.planner.add_wall(l_corners[i], l_corners[i + 1]), "tomta lukket for tidlig")
	assert(view.planner.add_wall(l_corners[5], l_corners[6]), view.status.text)
	assert(view.planner.is_planning() and view.planner.walls.is_empty())
	assert(view.plan_text.text.contains("Field 8×8 (48 tiles, L shape)"), view.plan_text.text)
	await _press(KEY_ENTER)
	view.planner.cancel_placement()
	s.step(1)
	var ak_id := s.get_building_at(ak.x, ak.y)
	assert(ak_id >= 0 and s.get_building_at(ak.x + 6, ak.y + 6) == -1)
	var ak_b: Dictionary = s.get_buildings()[ak_id]
	assert(ak_b["mask"].size() == 64 and ak_b["mask"].count(0) == 16, str(ak_b["mask"]))
	view.refresh_buildings()
	# Hus i T-form (6×5: 6×3 med en fløy på 2×2 midt under) og U-form (avvist: taket)
	view.planner.begin_placement("tommerhus")
	var th := _find_place(s, "tommerhus", o + Vector2i(-25, 25), 6, 5)
	assert(th.x >= 0)
	var t_pts: Array[Vector2i] = [th, th + Vector2i(6, 0), th + Vector2i(6, 3), th + Vector2i(4, 3), th + Vector2i(4, 5),
		th + Vector2i(2, 5), th + Vector2i(2, 3), th + Vector2i(0, 3), th]
	for i in t_pts.size() - 1:
		view.planner.add_wall(t_pts[i], t_pts[i + 1])
	assert(view.planner.is_planning(), view.status.text)
	assert(view.plan_text.text.contains("T shape"), view.plan_text.text)
	await _press(KEY_ENTER)
	view.planner.cancel_placement()
	s.step(1)
	var th_id := s.get_building_at(th.x, th.y)
	assert(th_id >= 0 and s.get_buildings()[th_id]["roof_parts"].size() == 2)
	view.planner.begin_placement("tommerhus")
	var uh := _find_place(s, "tommerhus", o + Vector2i(-25, -30), 5, 4)
	var u_pts: Array[Vector2i] = [uh, uh + Vector2i(2, 0), uh + Vector2i(2, 2), uh + Vector2i(3, 2), uh + Vector2i(3, 0),
		uh + Vector2i(5, 0), uh + Vector2i(5, 4), uh + Vector2i(0, 4), uh]
	for i in u_pts.size() - 1:
		assert(not view.planner.add_wall(u_pts[i], u_pts[i + 1]))
	assert(not view.planner.is_planning() and view.status.text.contains("rectangle, L or T"), view.status.text)
	view.planner.cancel_placement()
	assert(view.planner.walls.is_empty())
	# v0.69: påbygg – tre vegger fra siden av et ferdig hus lukker en tomt mot husveggen
	var ph := _find_place(s, "tommerhus", o + Vector2i(30, -25), 6, 3)
	assert(ph.x >= 0)
	view.planner.begin_placement("tommerhus")
	assert(view.planner.place_at(ph))
	view.planner.cancel_placement()
	s.step(1)
	var ph_id := s.get_building_at(ph.x, ph.y)
	s.debug_finish_building(ph_id)
	assert(s.get_buildings()[ph_id]["w"] == 3)
	view.planner.begin_placement("tommerhus")
	assert(not view.planner.add_wall(ph + Vector2i(3, 0), ph + Vector2i(6, 0)))
	assert(not view.planner.add_wall(ph + Vector2i(6, 0), ph + Vector2i(6, 3)))
	assert(view.planner.add_wall(ph + Vector2i(6, 3), ph + Vector2i(3, 3)), view.status.text)
	assert(view.plan_title.text == "Extend log house", view.plan_title.text)
	assert(view.plan_text.text.contains("Extension to") and view.plan_text.text.contains("Also gives"), view.plan_text.text)
	await _press(KEY_ENTER)
	view.planner.cancel_placement()
	s.step(1)
	var piece_id := s.get_building_at(ph.x + 4, ph.y + 1)
	assert(piece_id >= 0 and piece_id != ph_id and s.get_buildings()[piece_id]["extends"] == ph_id)
	s.debug_finish_building(piece_id)
	assert(s.get_buildings()[ph_id]["w"] == 6 and s.get_building_at(ph.x + 4, ph.y + 1) == ph_id)
	assert(s.get_buildings()[piece_id]["merged"])
	view.refresh_buildings()

	# M7: rive. Lageret med korn kan ikke rives (knappen er av, grunnen i verktøytipset); en ny tomt kan.
	view.select_building(0)
	var riv: Button = view.demolish_button
	assert(riv.disabled and riv.tooltip_text != "", "lageret med korn kunne rives")
	var site_tile := _find_place(s, "tommerhus", o + Vector2i(10, -25))
	view.planner.begin_placement("tommerhus")
	assert(view.planner.place_at(site_tile))
	view.planner.cancel_placement()
	s.step(1)
	var sid := s.get_building_at(site_tile.x, site_tile.y)
	assert(sid >= 0)
	view.select_building(sid)
	assert(not riv.disabled)
	view._on_demolish()
	s.step(1)
	assert(s.get_buildings()[sid]["state"] == "revet")
	assert(s.get_building_at(site_tile.x, site_tile.y) == -1)
	view.refresh_buildings()
	assert(not view.get_node("UI/Building").visible, "panelet for et revet bygg står åpent")

	# M7: lagring, lasting og pausemeny
	view.select_person(-1)
	view.select_building(-1)
	view.world_meta = {"seed": 42, "options": {}}
	var path: String = view.save_now(SaveGame.dir() + "flyttest.sots")
	assert(FileAccess.file_exists(path))
	var saved := SaveGame.read(path)
	assert(saved.has("settlement") and saved["settlement"].size() > 0 and saved["tick"] == s.get_tick())
	assert(SaveGame.list().any(func(e): return e["path"] == path))
	var loaded := VALLEY_SCENE.instantiate()
	loaded.setup(view.valley)
	root.add_child(loaded)
	await process_frame
	assert(loaded.load_settlement(saved["settlement"]))
	assert(loaded.settlement.get_tick() == s.get_tick())
	assert(loaded.settlement.get_person_count() == s.get_person_count())
	loaded.show_pause_menu(true)
	assert(loaded.get_node("UI/Pause").visible and loaded.speed == 0)
	loaded.show_pause_menu(false)
	assert(not loaded.get_node("UI/Pause").visible)
	assert(not loaded.load_settlement(PackedByteArray([1, 2, 3])))
	assert(loaded.settlement.get_tick() == s.get_tick(), "en mislykket lasting byttet bygda")
	loaded.queue_free()
	var bad := FileAccess.open(SaveGame.dir() + "odelagt.sots", FileAccess.WRITE)
	bad.store_string("tull")
	bad.close()
	assert(SaveGame.read(SaveGame.dir() + "odelagt.sots").is_empty())
	DirAccess.remove_absolute(SaveGame.dir() + "odelagt.sots")
	# Hovedmenyen ser lagringen; kartvisningen åpner den med samme kontinent og dal
	var menu: Control = load("res://scenes/main_menu.tscn").instantiate()
	root.add_child(menu)
	await process_frame
	assert(not menu.get_node("Center/VBox/Continue").disabled)
	menu.show_load_list()
	assert(menu.get_node("Center/VBox/LoadList").get_child_count() >= 1)
	menu.queue_free()
	var map: Node = load("res://scenes/map_view.tscn").instantiate()
	map.pending_load = SaveGame.list().filter(func(e): return e["path"] == path)[0]
	root.add_child(map)
	await process_frame
	assert(map.world_seed == 42 and map._valley_view != null, "kartvisningen åpnet ikke lagringen")
	assert(map._valley_view.settlement.get_tick() == s.get_tick())
	# Gjennomgang: en lagring C++ avviser (hodet er greit) skal ikke kaste bygda som går, og feilen vises
	var running: Node = map._valley_view
	var rejected := {"seed": 42, "options": {}, "valley_x": saved["valley_x"], "valley_y": saved["valley_y"],
		"tick": 1, "settlement": PackedByteArray([1, 2, 3])}
	assert(not map.open_saved(rejected))
	await process_frame
	assert(map._valley_view == running and is_instance_valid(running) and not running.is_queued_for_deletion(),
		"bygda som gikk ble kastet")
	assert(running.settlement.get_tick() == s.get_tick())
	assert(running.get_node("UI/Panel/VBox/Status").text.contains("Could not load"))
	map.queue_free()
	await process_frame
	# … og fra hovedmenyen blir man i menyen med en melding
	var menu2: Control = load("res://scenes/main_menu.tscn").instantiate()
	root.add_child(menu2)
	await process_frame
	menu2._open(rejected)
	await process_frame
	assert(is_instance_valid(menu2) and menu2.is_inside_tree() and not menu2.is_queued_for_deletion(),
		"hovedmenyen forsvant etter en mislykket lasting")
	assert(menu2.get_node("Center/VBox/Note").text.contains("Could not load"))
	menu2.queue_free()
	await process_frame
	# Nytt spill: kartet lages i hovedmenyen og følger med til kontinentkartet, som ikke kan endre det
	var menu3: Control = load("res://scenes/main_menu.tscn").instantiate()
	root.add_child(menu3)
	await process_frame
	menu3.show_new_page(true)
	assert(menu3.new_page.visible and not menu3.get_node("Center").visible)
	# Kartvalgene er en avansert meny som er lukket til den åpnes
	assert(not menu3.advanced.visible and menu3.seed_box.is_visible_in_tree() == false)
	menu3.show_advanced(true)
	assert(menu3.advanced.visible and menu3.advanced_button.text.ends_with("▾"))
	menu3.seed_box.value = 7
	menu3.lofoten_pick.selected = 2
	menu3.make_preview()
	assert(menu3.preview.texture != null and menu3.chosen() == {"seed": 7, "options": {"lofoten": false, "villages": 8}})
	var made: SotsWorld = menu3._world
	menu3.make_preview()   # samme valg: samme kart, ikke laget på nytt
	assert(menu3._world == made)
	menu3.seed_box.value = 8   # kartet lages i bakgrunnen, så settes forhåndsvisningen
	await menu3.make_preview_bg()
	assert(menu3._world != made and int(menu3._world.get_info()["seed"]) == 8 and not menu3._busy)
	var map3: Node = load("res://scenes/map_view.tscn").instantiate()
	map3.given_world = made
	map3.world_seed = 7
	map3.world_options = {"lofoten": false}
	root.add_child(map3)
	await process_frame
	assert(map3.world == made and map3.world_seed == 7 and map3.info.text.begins_with("Seed 7"))
	assert(not map3.has_node("UI/Panel/VBox/Generate") and not map3.has_node("UI/Panel/VBox/SeedRow"))
	map3.queue_free()
	menu3.queue_free()
	await process_frame
	DirAccess.remove_absolute(path)
	# M24: P åpner prioriteter; et klikk på «Høy» for «Høy fra hesjene» settes neste tick, Esc lukker
	game_over_hide(view)
	await _press(KEY_P)
	assert(view.priority_panel.visible, "P åpnet ikke prioritetene")
	var pr: Array = view.settlement.get_work_priorities()
	assert(pr.size() == 9 and pr[0]["name"] == "Burials" and pr[0]["priority"] == 3 and pr[3]["priority"] == 2)
	view.priority_panel.buttons[3][3].emit_signal("pressed")
	assert(view.priority_panel.buttons[3][3].button_pressed and not view.priority_panel.buttons[3][2].button_pressed)
	view.settlement.step(1)
	assert(view.settlement.get_work_priorities()[3]["priority"] == 3)
	await _press(KEY_ESCAPE)
	assert(not view.priority_panel.visible)
	# Esc uten panel eller modus åpner pausemenyen i stedet for å lukke dalen
	await _press(KEY_ESCAPE)
	assert(view.get_node("UI/Pause").visible, "Esc åpnet ikke pausemenyen")
	assert(closes[0] == 0, "Esc lukket dalen")
	await _press(KEY_ESCAPE)
	assert(not view.get_node("UI/Pause").visible)

	# Lukk dalen og åpne en ny
	view.closed.emit()
	view.queue_free()
	await process_frame
	var view2 := _make_view(w)
	await process_frame
	assert(view2.settle_at(Vector2i(500, 500)))
	view2.set_speed(1)
	view2.advance(0.5)
	assert(view2.settlement.get_tick() > 0)
	print("FLYTTEST OK")
	quit()
