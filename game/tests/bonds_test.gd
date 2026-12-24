extends SceneTree
## M75: venner og uvenner i personvinduet, hendelsene, livshistorien og bygdeboka, og versjonen på startsiden. Headless
## Kjør: godot --headless --path game --script res://tests/bonds_test.gd   (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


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
	var menu = load("res://scenes/main_menu.tscn").instantiate()
	root.add_child(menu)
	await process_frame
	var version := str(ProjectSettings.get_setting("application/config/version"))
	assert(menu.get_node("Version").text == "Version " + version and menu.get_node("Version").is_visible_in_tree())
	if _out() != "":
		await create_timer(3.0).timeout
	await _shot("menu")
	menu.queue_free()

	var w := SotsWorld.new()
	w.generate(42, {})
	var view: ValleyView = VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	view.selected = 0
	view._update_person_panel()
	assert(not view.person_text.text.contains("Friends:"))
	s.debug_bond(0, 2, 50, 3)
	s.debug_bond(0, 3, -60, 8)
	s.debug_bond(0, 4, 20, 1)   # bare en kjent: vises ikke
	var p := s.get_person(0)
	assert(p["friends"].size() == 1 and p["friends"][0]["id"] == 2 and p["friends"][0]["why"] == "put out the fire")
	assert(p["foes"].size() == 1 and p["foes"][0]["id"] == 3 and p["foes"][0]["value"] == -60)
	assert(s.get_person(3)["foes"][0]["id"] == 0)
	view._update_person_panel()
	var text: String = view.person_text.text
	assert(text.contains("Friends: %s (put out the fire)" % s.get_person(2)["name"]))
	assert(text.contains("At odds with: %s (a quarrel)" % s.get_person(3)["name"]))
	assert(text.contains("good friends"))   # humøret
	s.debug_bond(1, 5, -45, 5)   # arvestrid: gir hendelsen selv
	assert(s.debug_reconcile(1, 5))
	var life := ""
	for e in s.get_life(0)["events"]:
		life += e["text"] + "\n"
	assert(life.contains("Became friends with ") and life.contains("Fell out with "))
	view.advance(0.1)
	view._collect_events()
	var log_text := ""
	for e in view.event_log:
		log_text += e["text"] + "\n"
		if e["text"].contains("have quarrelled"):
			assert(e["faces"].size() == 2)
	assert(log_text.contains("have quarrelled") and log_text.contains("have made peace"))
	var kinds: Array = []
	for e in s.get_chronicle():
		kinds.append(e["kind"])
	assert(kinds.has(VillageBook.K_QUARREL) and kinds.has(VillageBook.K_RECONCILED))
	var book := VillageBook.to_text(VillageBook.build(s, "Test", "Valley"))
	assert(book.contains("made peace") or book.contains("shook hands"))
	assert(book.contains("quarrelled") or book.contains("bad blood"))
	var again := SotsSettlement.new()
	assert(again.load_state(view.valley, PeopleData.load_all(), s.save_state()))
	assert(again.get_person(0)["friends"].size() == 1 and again.get_person(0)["foes"].size() == 1)
	if view.has_method("select_person"):
		view.select_person(0)
	await _shot("person")
	print("BONDS OK")
	quit()
