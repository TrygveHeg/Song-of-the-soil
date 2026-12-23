extends SceneTree
## M71: ånden i svart røyk og kameraet som glir til den døde.
## Kjør: godot --headless --path game --script res://tests/spirit_test.gd  (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var out := ""
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.trim_prefix("--out=")
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(0)
	view.set_process(false)   # testen driver tiden selv
	var s: SotsSettlement = view.settlement
	var d: DeathSpirits = view.death_spirits
	s.step(1)
	view._collect_events()
	assert(d.spirits.is_empty() and DeathSpirits.follow())
	# Et dødsfall: ånden står der den døde ligger, og kameraet glir dit
	view.camera.position = Vector2(450, 470)
	s.debug_kill(0)
	view._collect_events()
	var at := Vector2(s.get_positions()[0])
	assert(d.spirits.size() == 1 and d.spirits[0]["at"] == at)
	d.update(0.3)
	assert(view.camera.position != at and view.camera.position != Vector2(450, 470))
	for i in 10:
		d.update(0.1)
	assert(view.camera.position.is_equal_approx(at))
	# Et nytt dødsfall straks etter: ny ånd, men kameraet står
	s.debug_kill(1)
	view._collect_events()
	assert(d.spirits.size() == 2 and not d.may_move())
	d.update(0.5)
	assert(view.camera.position.is_equal_approx(at))
	for i in 70:
		d.update(0.1)
	assert(d.spirits.is_empty() and d.may_move())
	# Spilleren tar over kameraet
	s.debug_kill(2)
	view._collect_events()
	d.update(0.1)
	view.camera.position = Vector2(300, 300)
	d.update(0.5)
	d.update(0.5)
	assert(view.camera.position == Vector2(300, 300))
	for i in 70:
		d.update(0.1)
	# Ikke mens man plasserer et bygg, i pausemenyen eller når det er slått av
	view.planner.begin_placement("tommerhus")
	assert(not d.may_move())
	view.planner.cancel_placement()
	assert(d.may_move())
	view.show_pause_menu(true)
	assert(view.follow_check.button_pressed and not d.may_move())
	view.follow_check.button_pressed = false
	view.show_pause_menu(false)
	assert(not d.may_move())
	s.debug_kill(3)
	view._collect_events()
	d.update(1.0)
	assert(d.spirits.size() == 1 and view.camera.position == Vector2(300, 300))
	DeathSpirits.set_follow(true)
	# Mens en annen bygd vises, og for gamle hendelser: ingen ånd
	s.debug_kill(4)
	view.background_step(1)
	assert(d.spirits.size() == 1)
	d.on_death(4, s.get_tick() - 5000)
	assert(d.spirits.size() == 1)
	if out != "":
		DirAccess.make_dir_recursive_absolute(out)
		for i in 70:
			d.update(0.1)
		var n := 0
		for zoom in [6.0, 20.0, 1.5]:
			view.camera.zoom = Vector2(zoom, zoom)
			s.debug_kill(5 + n)
			view._collect_events()
			for k in 5:
				for i in 11:
					d.update(0.1)
				view._update_settlers()
				await process_frame
				await process_frame
				root.get_texture().get_image().save_png("%s/z%d_%d.png" % [out, int(zoom), k])
			for i in 70:
				d.update(0.1)
			n += 1
	print("ÅNDETEST OK")
	quit(0)
