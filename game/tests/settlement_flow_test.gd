extends SceneTree
## Hele flyten i dalvisningen uten mus: bosett, klokke, valg av nybygger, lang pause, lukk og åpne igjen.
## Kjør: godot --headless --path game --script res://tests/settlement_flow_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _make_view(w: SotsWorld) -> Node:
	var s0: Dictionary = w.get_start_sites()[0]
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(s0["x"], s0["y"]))
	root.add_child(view)
	return view


func _initialize() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := _make_view(w)
	await process_frame

	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(10)
	for i in 600:
		view.advance(1.0 / 60.0)
	var t: int = view.settlement.get_tick()
	assert(t > 0)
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
