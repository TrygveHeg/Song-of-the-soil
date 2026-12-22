extends SceneTree
## M55: høytider i dalvisningen – jul i klokka og humøret, avkrysning i tinget slår av høytidene. Headless.
## Kjør: godot --headless --path game --script res://tests/holiday_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _to_day(s: SotsSettlement, d: int) -> void:
	for i in 200000:
		if int(s.get_calendar()["day"]) == d:
			return
		s.step(5)
	assert(false, "kom aldri til dag %d" % d)


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	assert(int(s.get_holidays()["on"]) == 7)
	# Tinget: tre avkrysninger, alle på
	view.show_ting(true)
	await process_frame
	assert(view.ting_panel.holiday_checks.size() == 3)
	for c in view.ting_panel.holiday_checks:
		assert(c.button_pressed)
	# Sankthans: klokka viser høytiden og bålet har en plass
	_to_day(s, 78)
	s.step(5)
	view._update_clock()
	print(view.clock.text)
	assert("Midsummer" in view.clock.text)
	var hol: Dictionary = s.get_holidays()
	assert(int(hol["today"]) == 2)
	var fire: Vector2i = hol["bonfire"]
	assert(fire.x >= 0 and fire.y >= 0)
	# Jul med humør
	_to_day(s, 263)
	s.step(5)
	view._update_clock()
	print(view.clock.text, "  humør fra høytiden: ", s.get_holidays()["mood"])
	var yule_ok: bool = "Yule" in view.clock.text
	var poor := false
	for e in s.take_events():
		if int(e.get("kind", -1)) == 64:
			poor = true
	assert(yule_ok or poor)
	if yule_ok:
		assert(int(s.get_holidays()["mood"]) > 0)
	# Slå av jul i tinget
	view.ting_panel.holiday_checks[0].button_pressed = false
	assert(int(s.get_holidays()["on"]) == 6)
	view.ting_panel.holiday_checks[0].button_pressed = true
	assert(int(s.get_holidays()["on"]) == 7)
	print("HØYTIDSTEST OK")
	quit(0)
