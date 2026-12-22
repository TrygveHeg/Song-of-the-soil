extends SceneTree
## M59: slutten og katastrofen. Valget i startmenyen, scenariet «Dark Times Ahead» med en skjult katastrofe,
## ettermælet når bygda er borte og fra pausemenyen, og at alt står i lagringen. Headless.
## Kjør: godot --headless --path game --script res://tests/ending_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const MENU_SCENE := preload("res://scenes/main_menu.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	# Startmenyen: slutten velges under scenariet, endeløs er standard
	var menu: Control = MENU_SCENE.instantiate()
	root.add_child(menu)
	await process_frame
	assert(menu.chosen_ending() == "endless" and menu.ending_info.text.contains("as long as you like"))
	menu.ending_pick.select(2)
	menu.ending_pick.item_selected.emit(2)
	assert(menu.chosen_ending() == "line" and menu.ending_info.text.contains("founders"))
	menu.queue_free()
	await process_frame

	# Scenariet: katastrofe og målet «Through the dark times»
	var sc := Scenarios.scenario("morke_tider")
	assert(sc.get("disaster", false) and not Scenarios.picks_site(sc))
	var goals := Scenarios.goals_for(sc)
	assert(goals.size() == 2 and goals[1]["kind"] == "survived" and goals[1]["name"] == "Through the dark times")

	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	view.scenario = sc
	view.ending = "line"
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	assert(s.get_ending() == {"mode": "line", "state": "none"})
	var planned := s.debug_disaster_planned()
	assert(planned >= 0 and planned < 5, "ingen katastrofe planlagt")
	assert(s.get_disaster().is_empty(), "katastrofen skal være skjult til den kommer")
	assert(s.get_goals().size() == 2)
	print("planlagt katastrofe: %d" % planned)

	# Den store farsotten kommer i morgen
	s.debug_disaster(0, -1)
	var t0 := s.get_tick()
	while s.get_tick() < t0 + 70:
		s.step(1)
	var d := s.get_disaster()
	assert(d.get("name", "") == "The Great Sickness" and int(d["year"]) == 1, str(d))
	var texts: Array = []
	for e in s.take_events():
		texts.append(String(e["text"]))
	assert(texts.any(func(t): return t.begins_with("The Great Sickness")), str(texts))
	assert(s.get_legacy()["disaster"] == "The Great Sickness")
	assert(EndingWindow.highlights_text(s).contains("Great Sickness"), EndingWindow.highlights_text(s))

	# Lagringen: slutten og katastrofen følger med
	var bytes: PackedByteArray = s.save_state()
	var l := SotsSettlement.new()
	assert(l.load_state(view.valley, PeopleData.load_all(), bytes))
	assert(l.get_ending()["mode"] == "line" and l.get_disaster()["name"] == "The Great Sickness")

	# Fra pausemenyen: «End here» viser ettermælet, «Back to the game» går tilbake
	var end_here: Button = view.get_node("UI/Pause/VBox/EndHere")
	view.show_pause_menu(true)
	end_here.pressed.emit()
	var page: EndingWindow = view.game_over_panel
	assert(page.visible and page.title.text == "The book is closed" and page.keep_button.visible)
	assert(page.keep_button.text == "Back to the game")
	var rows := EndingWindow.fact_rows(s.get_legacy())
	assert(rows[0][0] == "Years" and rows[-1][0] == "Legacy" and rows.any(func(r): return r[0] == "The Great Sickness"))
	page.keep_button.pressed.emit()
	assert(not page.visible and view.speed == 1)

	# De første og de siste
	var fl := EndingWindow.first_and_last(s.get_roster(), int(s.get_legacy()["founders"]))
	assert(fl[0].size() == 3 and int(fl[0][0]["id"]) == 0 and fl[1].size() == 3 and fl[2])

	# Alle er borte: «The valley lies empty», uten «Keep playing», og grunnleggernes slekt er slutt
	for p in s.get_roster():
		if not p["dead"] and not p["moved"]:
			s.debug_kill(int(p["id"]))
	view._check_ending()
	assert(page.visible and page.title.text == "The valley lies empty" and not page.keep_button.visible)
	assert(s.get_ending()["state"] == "extinct" and int(s.get_legacy()["line_alive"]) == 0)
	assert(view.get_node("UI/GameOver") == page)
	var fl2 := EndingWindow.first_and_last(s.get_roster(), int(s.get_legacy()["founders"]))
	assert(not fl2[2] and fl2[1].size() == 3)
	page.visible = false
	view._check_ending()   # samme slutt: siden kommer ikke igjen
	assert(not page.visible)

	view.queue_free()
	await process_frame
	print("ENDETEST OK")
	quit()
