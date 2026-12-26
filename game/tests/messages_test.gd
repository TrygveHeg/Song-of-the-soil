extends SceneTree
## v1.15 (M78): meldingene kan klikkes og forklares, historikken lagres, tinget viser siste avgjørelse, og rådene.
## Kjør: godot --headless --path game --script res://tests/messages_test.gd   (`-- --out=<mappe>` i vindu gir skjermbilder,
## `-- --village=<village.sots>` tar bilder av en kopi av en lagret bygd i stedet)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const NOT_SHOWN := [3, 55, 56]   # ny årstid, og de som bare står i krøniken
const LAST_KIND := 95


func _initialize() -> void:
	_run.call_deferred()


func _arg(key: String) -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--" + key + "="):
			return a.substr(key.length() + 3)
	return ""


func _shot(name: String) -> void:
	if _arg("out") == "":
		return
	DirAccess.make_dir_recursive_absolute(_arg("out"))
	for i in 40:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(_arg("out") + "/" + name + ".png")


func _run() -> void:
	if _arg("village") != "":
		await _village(_arg("village"))
		quit(0)
		return
	_check_texts()
	var w := SotsWorld.new()
	w.generate(42, {})
	var valley := w.generate_valley(135, 240)
	var view: ValleyView = VALLEY_SCENE.instantiate()
	view.setup(valley)
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(0)
	var s: SotsSettlement = view.settlement
	var log := view.log_panel

	# Tinget før den første saken
	view.show_ting(true)
	assert(view.ting_panel.last_words().contains("Nothing has been decided yet"))
	view.show_ting(false)

	# Saken om kyrne: varselet, forklaringen, vedtaket
	s.debug_raise_case(2, -1, -1)
	view.refresh_buildings()
	assert(view.news_box.get_child_count() == 1 and view.news_box.get_child(0).text.contains("cows be kept off"))
	assert(not view.warnings.text.contains("cows be kept off"))
	await _shot("0_news")
	view.news_box.get_child(0).pressed.emit()
	assert(log.visible and log.detail.visible)
	var said := _detail(log)
	assert(said.contains("Cows on the hay meadow") and said.contains("the cows live on all winter"), said)
	assert(said.contains("Keep the cows off: For a year") and said.contains("Let them graze: Nothing changes: the cows eat there"), said)
	assert(said.contains("If you do nothing, the households vote"), said)
	assert(_buttons(log).has("Open Assembly"))
	await _shot("1_case")
	s.decide_case(2)
	s.step(1)
	view.refresh_buildings()
	s.debug_decide_case()
	view.refresh_buildings()
	var told: Dictionary = view.event_log.back()
	assert(told["kind"] == 94 and told["by"] == "you")
	log.open_at(told)
	said = _detail(log)
	assert(said.contains("«Let them graze». You decided this. The other choice was «Keep the cows off».") and said.contains("too little hay this winter") and said.contains("mark a bigger hay meadow"), said)
	assert(_shown_first(log).contains("the cows may still eat the grass"))
	await _shot("2_decided")
	view.show_ting(true)
	var last := view.ting_panel.last_words()
	assert(last.contains("Cows on the hay meadow") and last.contains("the cows live on all winter") and last.contains("You decided this"), last)
	await _shot("3_assembly")
	# En sak med tidsfrist, avgjort av husstandene
	s.debug_raise_case(4, -1, -1)
	view.refresh_buildings()
	s.debug_decide_case()
	view.refresh_buildings()
	assert(view.event_log.back()["by"] == "vote")
	view.show_ting(true)
	last = view.ting_panel.last_words()
	assert(last.contains("The forest is running out") and last.contains("The households voted") and last.contains("Earlier decisions\n• Year 1"), last)
	view.show_ting(false)

	# Et dødsfall: stedet, årsaken og filteret
	s.debug_kill(0)
	s.step(1)
	view.refresh_buildings()
	var died: Dictionary = view.event_log.filter(func(e): return e["kind"] == 0).back()
	assert(died["faces"].size() == 1 and died.has("pos"))
	log.open_at(died)
	assert(_buttons(log).has("Show me the place") and _detail(log).contains("What it means"))
	log.detail_buttons.get_child(0).pressed.emit()
	assert(view.camera.position.is_equal_approx(died["pos"]))
	for i in MessageHelp.CATEGORIES.size():
		log.filter_pick.select(i)
		log.refresh()
		if MessageHelp.CATEGORIES[i][0] == "assembly":
			assert(log.shown().size() == 4 and log.rows.get_child_count() == 4)
	log.filter_pick.select(0)
	log.refresh()
	# Klikk i lista åpner og lukker forklaringen
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	log.choose({})
	var row: Node = log.rows.get_child(0)
	row.get_child(row.get_child_count() - 1).gui_input.emit(click)
	assert(is_same(log.chosen, view.event_log.back()) and log.detail.visible)
	row.get_child(row.get_child_count() - 1).gui_input.emit(click)
	assert(not log.detail.visible)

	# Lagring: hele historikken er der igjen, med portretter
	var path: String = view.save_now(SaveGame.dir() + "meldinger.sots")
	assert(path != "")
	var data := SaveGame.read(path)
	assert(data["log"].size() == view.event_log.size())
	var before := view.event_log.duplicate()
	view.show_log(false)
	assert(view.load_settlement(data["settlement"]))   # eldre lagringer: fra krøniken
	assert(view.event_log.any(func(e): return e["kind"] == 94 and e["text"].contains("the cows may still eat")))
	assert(view.event_log.any(func(e): return e["kind"] == 0) and not view.event_log.any(func(e): return e["text"] == "?" or e["text"].contains("{")))
	view.restore_log(data["log"])
	assert(view.event_log.size() == before.size())
	for k in before.size():
		assert(view.event_log[k]["text"] == before[k]["text"] and view.event_log[k]["kind"] == before[k]["kind"])
	var again: Dictionary = view.event_log.filter(func(e): return e["kind"] == 0).back()
	assert(again["faces"].size() == 1 and again["faces"][0]["name"] == died["faces"][0]["name"] and again["faces"][0].has("look"))
	log.open_at(view.event_log.filter(func(e): return e["kind"] == 94).front())
	assert(_detail(log).contains("You decided this"))
	view.show_log(false)
	SaveGame.remove(path)

	await _advice(view)
	print("messages_test: OK")
	quit(0)


## Alle hendelsene har en forklaring, og alt den viser til, finnes
func _check_texts() -> void:
	var types := {}
	for t in JSON.parse_string(FileAccess.get_file_as_string("res://data/buildings.json")):
		types[t["id"]] = true
	var cats := MessageHelp.CATEGORIES.map(func(c): return c[0])
	for k in LAST_KIND + 1:
		var m := MessageHelp.entry_for(k)
		if k in NOT_SHOWN:
			assert(m.is_empty())
			continue
		assert(not m.is_empty(), "hendelse %d mangler i messages.json" % k)
		var all: Array = [m] + m.get("variants", {}).values()
		for v in all:
			assert(v.get("build", "vedskjul") in types, str(v))
			assert(v.get("open", "building") == "building" or MessageHelp.OPEN_TEXT.has(v["open"]), str(v))
		assert(m["cat"] in cats and MessageHelp.TONE_COLORS.has(m["tone"]) and m["means"].length() > 10)
	assert(MessageHelp.about({"kind": 0, "b": 2})["build"] == "vedskjul")
	assert(MessageHelp.about({"kind": 0, "b": 2, "variant": "missing"})["means"].contains("nobody saw it"))
	assert(MessageHelp.tone({"kind": 19, "a": 2}) == "bad" and MessageHelp.tone({"kind": 19, "a": 0}) == "good")
	assert(MessageHelp.date_of(3, 171) == "Year 3, autumn day 21")
	assert(MessageHelp.sections({"kind": 44, "a": 1}, null)[0][1].contains("15 % faster"))
	for k in range(1, 9):
		assert(TingWindow.case_def(SotsSettlement.case_id(k))["about"].length() > 40)


func _detail(log: LogWindow) -> String:
	return "\n".join(log.detail_text.get_children().map(func(c): return c.text))


func _buttons(log: LogWindow) -> Array:
	return log.detail_buttons.get_children().map(func(c): return c.text)


func _shown_first(log: LogWindow) -> String:
	var row: Node = log.rows.get_child(0)
	return row.get_child(row.get_child_count() - 1).text


func _ids(st: Dictionary) -> Array:
	return Advice.list(st).map(func(r): return r["id"])


## Rådene følger bygda: rekkefølgen, knappene, og at et råd forsvinner når det er fulgt
func _advice(view: ValleyView) -> void:
	var s: SotsSettlement = view.settlement
	view.set_speed(0)
	view.show_advice(true)
	var win := view.advice_panel
	assert(win.visible and not win.advice.is_empty() and win.cards.get_child_count() >= win.advice.size())
	assert(_ids({}).is_empty())
	var st := Advice.state(view)
	var ids := _ids(st)
	assert(ids.has("field") and ids.has("homeless") and ids.has("rank"), str(ids))
	assert(win.open_button.text.begins_with("Advice ("))
	var levels: Array = win.advice.map(func(r): return r["level"])
	var sorted := levels.duplicate()
	sorted.sort()
	assert(levels == sorted and levels.count(Advice.IDEA) <= Advice.MOST_IDEAS)
	await _shot("4_advice")
	var r: Dictionary = win.advice.filter(func(q): return q["id"] == "field")[0]
	assert(r["build"] == "aker")
	view.build_from_advice(r["build"])
	assert(view.planner.is_placing())
	view.planner.cancel_placement()
	# Åkeren er lagt ut: rådet forsvinner; uten folk kommer et nytt
	var placed := false
	for y in range(440, 560, 6):
		for x in range(440, 560, 6):
			if not placed and s.can_place("aker", x, y):
				s.place_building("aker", x, y)
				placed = true
	assert(placed)
	s.step(1)
	assert(not _ids(Advice.state(view)).has("field"))
	var field := -1
	for b in s.get_buildings():
		if b["type"] == "aker":
			field = b["id"]
	s.debug_finish_building(field)
	s.set_workers(field, 0)
	s.step(1)
	assert(_ids(Advice.state(view)).has("sow"))
	s.set_workers(field, 2)
	s.step(1)
	assert(not _ids(Advice.state(view)).has("sow"))
	# Saken på tinget og oppdragene
	s.debug_raise_case(4, -1, -1)
	assert(_ids(Advice.state(view))[0] == "case")
	win.refresh()
	view.open_window("ting")
	assert(view.ting_panel.visible and not win.visible)
	s.decide_case(1)
	s.step(1)
	assert(not _ids(Advice.state(view)).has("case"))
	# Rene tall: sult, ved, høy, trøtt jord, tekst uten rester
	st = Advice.state(view)
	st["hungry"] = 1
	st["cold"] = 4
	st["cal"]["day"] = 215
	st["o"]["firewood_days"] = 20.0
	st["o"]["food_days"] = 30.0
	st["o"]["hay_days"] = 12.0
	st["o"]["cows"] = 5
	st["o"]["sick"] = 4
	st["o"]["worn"] = 4
	st["o"]["unhappy_households"] = 1
	st["o"]["spoiled_year"] = 90
	st["count"]["slatteng"] = 1
	st["count"]["hesje"] = 2
	st["orders"] = 1
	st["asks"] = 1
	st["room"] = 0
	st["stores"] = 1
	var b0: Dictionary = s.get_buildings()[field]
	for k in ["idle", "ripe", "tired", "stuck", "bare", "fires"]:
		st[k] = [b0, b0]
	b0["wait"] = 2
	var all := Advice.list(st)
	ids = all.map(func(q): return q["id"])
	for id in ["fire", "hungry", "cold", "ripe", "firewood", "sick", "hay_low", "trees", "room", "stuck", "idle", "orders", "asks", "unhappy", "soil", "worn"]:
		assert(ids.has(id), id + " mangler: " + str(ids))
	for q in all:
		for k in ["title", "why", "do"]:
			assert(not q[k].contains("%") and not q[k].contains("..") and not q[k].contains("{"), str(q))
		if q.has("open"):
			assert(MessageHelp.OPEN_TEXT.has(q["open"]))
	assert(all[1]["title"] == "Choose in the assembly" or all[1]["title"] == "1 person is starving", all[1]["title"])
	view.show_advice(false)
	# Tasten N
	var key := InputEventKey.new()
	key.keycode = KEY_N
	key.pressed = true
	view._unhandled_input(key)
	assert(win.visible)
	view.show_advice(false)


## Bilder av en ekte bygd (en kopi av lagringen i en rapport)
func _village(path: String) -> void:
	var f := FileAccess.open_compressed(path, FileAccess.READ, FileAccess.COMPRESSION_ZSTD)
	var head: Dictionary = f.get_var()
	var bytes: PackedByteArray = f.get_var()
	var w := SotsWorld.new()
	w.generate(int(head["seed"]), head["options"])
	var view: ValleyView = VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(int(head["valley_x"]), int(head["valley_y"])))
	root.add_child(view)
	await process_frame
	assert(view.load_settlement(bytes), view.last_load_error)
	print(view.log_panel.log_text().left(1500))
	view.show_log(true)
	if not view.event_log.is_empty():
		view.log_panel.open_at(view.event_log.back())
	await _shot("v_events")
	view.show_ting(true)
	print(view.ting_panel.last_words())
	await _shot("v_assembly")
	view.show_advice(true)
	for r in view.advice_panel.advice:
		print(r["level"], " ", r["title"], " | ", r["why"], " | ", r["do"])
	await _shot("v_advice")
