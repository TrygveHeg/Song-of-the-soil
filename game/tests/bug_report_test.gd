extends SceneTree
## Rapportvinduet (Ctrl+B): spillet står stille, rapporten får tekst, fakta og en kopi av bygda som kan lastes.
## Kjør: godot --headless --path game --script res://tests/bug_report_test.gd  (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
var out := ""


func _initialize() -> void:
	_run.call_deferred()


func _key(code: Key, ctrl := false) -> void:
	var e := InputEventKey.new()
	e.keycode = code
	e.physical_keycode = code
	e.ctrl_pressed = ctrl
	e.pressed = true
	Input.parse_input_event(e)
	Input.flush_buffered_events()
	await process_frame


func _shot(name: String) -> void:
	if out == "":
		return
	for i in 4:
		await process_frame
	root.get_texture().get_image().save_png(out.path_join(name + ".png"))


func _run() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.trim_prefix("--out=")
	await process_frame
	var r = root.get_node("BugReport")
	# Uten bygd (hovedmenyen): ingen kopi av bygda
	var menu: Node = load("res://scenes/main_menu.tscn").instantiate()
	root.add_child(menu)
	for i in 3:
		await process_frame
	if out != "":
		await create_timer(2.5).timeout
	await _shot("bug_menu")
	await _key(KEY_B, true)
	assert(r.visible and paused and not r.with_village.visible and r.save_button.disabled)
	assert(r.save_report() == "")   # tom tekst
	await _key(KEY_ESCAPE)
	assert(not r.visible and not paused)
	menu.queue_free()
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(3)
	for i in 5:
		await process_frame
	# B alene er fortsatt oversikten; Ctrl+B er bare rapporten
	await _key(KEY_B)
	assert(view.overview_panel.visible and not r.visible)
	await _key(KEY_B)
	var saved: int = view._saved_tick
	await _key(KEY_B, true)
	assert(r.visible and paused and not view.overview_panel.visible and r.with_village.visible)
	var tick: int = view.settlement.get_tick()
	for i in 30:
		await process_frame
	assert(view.settlement.get_tick() == tick)   # spillet står stille
	r.set_kind(1)
	assert(r._kind_buttons[1].button_pressed and not r._kind_buttons[0].button_pressed)
	r.text.text = "Let the cat come along to the seter"
	r._refresh()
	await _shot("bug_window")
	# Lukkes vinduet, blir teksten stående
	await _key(KEY_ESCAPE)
	assert(not paused and r.text.text != "")
	await _key(KEY_B, true)
	tick = view.settlement.get_tick()
	await _key(KEY_ENTER, true)
	var path: String = r.last_path
	assert(path.begins_with("user://test_reports/") and path.ends_with("_idea") and r.text.text == "")
	var txt := FileAccess.get_file_as_string(path.path_join("report.txt"))
	assert(txt.contains("Let the cat come along to the seter") and txt.contains("Type: idea") and txt.contains("Tick: %d" % tick))
	assert(txt.contains("Version: 1."))
	assert(FileAccess.file_exists(path.path_join("screen.png")) == (DisplayServer.get_name() != "headless"))
	assert(view._saved_tick == saved)   # spilleren har ikke lagret selv
	var info := SaveGame.read(path.path_join("village.sots"))
	assert(int(info["tick"]) == tick)
	var s := SotsSettlement.new()
	assert(s.load_state(view.valley, PeopleData.load_all(), info["settlement"]) and s.get_alive_count() == view.settlement.get_alive_count())
	# To rapporter i samme sekund får hver sin mappe
	r.text.text = "Second"
	var other: String = r.save_report()
	assert(other != "" and other != path)
	await _shot("bug_saved")
	r.close()
	assert(not paused)
	for i in 10:
		await process_frame
	assert(view.settlement.get_tick() >= tick)
	if out != "":
		view.show_pause_menu(true)
		await _shot("bug_pause")
	for p in [path, other]:
		for f in DirAccess.get_files_at(p):
			DirAccess.remove_absolute(String(p).path_join(f))
		DirAccess.remove_absolute(p)
	print("bug_report_test: OK")
	quit()
