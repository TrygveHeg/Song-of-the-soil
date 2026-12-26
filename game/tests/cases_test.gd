extends SceneTree
## M76: sakene på tinget – tekstene, valget i tingvinduet, varselet, virkningene, boka og lagringen. Headless
## Kjør: godot --headless --path game --script res://tests/cases_test.gd   (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const KINDS := 8


func _initialize() -> void:
	_run.call_deferred()


func _out() -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			return a.substr(6)
	return ""


func _shot(name: String) -> void:
	if _out() == "":
		return
	DirAccess.make_dir_recursive_absolute(_out())
	for i in 90:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(_out() + "/" + name + ".png")


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view: ValleyView = VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	assert(s.get_case().is_empty() and s.get_case_effects().is_empty())
	view.show_ting(true)
	var ting: TingWindow = view.ting_panel
	ting.refresh()
	assert(not ting.case_box.visible and not ting.case_now.visible)

	# Alle sakene har tekst, og ingen plassholdere blir stående
	for k in range(1, KINDS + 1):
		assert(not TingWindow.case_def(SotsSettlement.case_id(k)).is_empty())
		s.debug_raise_case(k, 0 if k == 1 else -1, 0 if k == 1 else 40 if k == 8 else -1)
		var c := s.get_case()
		assert(c["id"] == SotsSettlement.case_id(k) and int(c["votes_a"]) + int(c["votes_b"]) > 0)
		var t := TingWindow.case_words(c)
		for text in [t["title"], t["text"]] + t["labels"] + t["effects"]:
			assert(text != "" and not text.contains("{"))
		s.debug_decide_case()
		assert(s.get_case().is_empty())
	view._collect_events()

	# Valget: skogen skal hvile
	s.debug_raise_case(4, -1, -1)
	view.advance(0.1)
	assert(view.warnings_text().contains("the assembly waits for your choice"))
	ting.refresh()
	assert(ting.case_box.visible and ting.case_title.text.contains("The forest is running out"))
	assert(ting.case_buttons[2].button_pressed)
	ting.case_buttons[0].pressed.emit()
	view.advance(0.1)
	s.step(1)
	assert(int(s.get_case()["choice"]) == 1)
	ting.refresh()
	assert(ting.case_buttons[0].button_pressed and not ting.case_buttons[2].button_pressed)
	assert(not view.warnings_text().contains("the assembly waits for your choice"))
	await _shot("case")
	s.debug_decide_case()
	ting.refresh()
	assert(not ting.case_box.visible and ting.case_now.text.contains("The forest rests"))
	view._collect_events()
	var log_text := ""
	for e in view.event_log:
		log_text += e["text"] + "\n"
	assert(log_text.contains("The yearly assembly asks: the big trees are running out"))
	assert(log_text.contains("The assembly has decided: the woodcutters fell half as much"))
	s.step(1)
	var kinds: Array = []
	for e in s.get_chronicle():
		kinds.append(e["kind"])
	assert(kinds.has(VillageBook.K_CASE_DECIDED))
	assert(VillageBook.to_text(VillageBook.build(s, "Test", "Valley")).contains("the forest was to rest"))

	# Lagringen tar med saken og det som gjelder
	s.debug_raise_case(7, -1, -1)
	s.decide_case(2)
	s.step(1)
	var again := SotsSettlement.new()
	assert(again.load_state(view.valley, PeopleData.load_all(), s.save_state()))
	assert(again.get_case()["id"] == "school" and int(again.get_case()["choice"]) == 2)
	assert(again.get_case_effects().size() == s.get_case_effects().size())

	# To lover med tingstue
	assert(not s.get_politics()["hall"])
	ting.set_policy(1)
	s.step(1)
	ting.set_policy(2)
	s.step(1)
	assert(int(s.get_politics()["policy"]) == 2 and int(s.get_politics()["policy2"]) == 0)
	var type := {}
	for t in s.get_building_types():
		if t["id"] == "tingstue":
			type = t
	var placed := false
	for y in range(480, 530):
		for x in range(480, 530):
			if not placed and s.can_place("tingstue", x, y):
				s.place_building("tingstue", x, y)
				placed = true
	assert(placed and not type.is_empty())
	s.step(1)
	for b in s.get_buildings():
		if b["type"] == "tingstue" or b.get("type_id", "") == "tingstue":
			s.debug_finish_building(b["id"])
	s.step(1)
	assert(s.get_politics()["hall"])
	ting.set_policy(1)
	s.step(1)
	var pol := s.get_politics()
	assert([int(pol["policy"]), int(pol["policy2"])].has(1) and [int(pol["policy"]), int(pol["policy2"])].has(2))
	ting.refresh()
	assert(ting.policy_buttons[1].button_pressed and ting.policy_buttons[2].button_pressed and not ting.policy_buttons[0].button_pressed)
	assert(TingWindow.ting_text(pol, 0).contains("two laws at once"))
	await _shot("laws")
	print("CASES OK")
	quit()
