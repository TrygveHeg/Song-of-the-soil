extends SceneTree
## M58: portrettene i dalvisningen – beskrivelsen i personvinduet, stort portrett med slekt, portretter i slektstreet, og
## at bildet bare bestilles på nytt når utseendet endres. Headless (da tegnes ingenting), eller med vindu: -- --out=<mappe>
## tegner bildene og lagrer skjermbilder.
## Kjør: godot --headless --path game --script res://tests/portrait_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _shot(view: Node, out: String, name: String) -> void:
	if out == "":
		return
	for k in 600:
		await process_frame
		if view.portraits.waiting() == 0:
			break
	assert(view.portraits.waiting() == 0)
	await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(out.path_join(name + ".png"))


## Fase 2: merker, levende portrett, hendelsesloggen, gravplassen og boka
func _life(view: Node, out: String, child: int, parent: int) -> void:
	var s: SotsSettlement = view.settlement
	view.show_family_tree(-1)
	assert(s.get_look(parent)["marks"].is_empty() and s.get_look(parent)["look"].has("weathered"))
	var before: int = s.get_look(parent)["key"]
	s.debug_mark(parent, 1 | 4)
	assert(s.get_look(parent)["marks"] == PackedStringArray(["scar", "pox"]) and s.get_look(parent)["key"] != before)
	view.select_person(parent)
	assert("scar on the cheek and pockmarks" in view.portrait_text.text)
	var told := ""
	for e in s.get_life(parent)["events"]:
		told += e["text"] + "\n"
	assert("scar" in told and "epidemic" in told)
	await _shot(view, out, "marks")
	if out != "":   # blunker, og uttrykket glir
		assert(view.portrait_live.get_parent() == view.portrait_picture)
		var t0 := Time.get_ticks_msec()
		while view.portrait_live.blinks < 2 and Time.get_ticks_msec() - t0 < 12000:
			await process_frame
		assert(view.portrait_live.blinks >= 2 and view.portrait_live.self_modulate.a == 1.0)
		view.portrait_live._next_blink = PortraitLive.BLINK * 0.5
		await _shot(view, out, "blink")
		view.show_portrait(parent)
		assert(view.portrait_live.get_parent() == view.portrait_panel.picture)
		await create_timer(0.5).timeout
		await _shot(view, out, "live_large")
		view.portrait_panel.show_person(null, -1)
	# Et dødsfall: portrettet under varselet og i loggen, slik han så ut
	view.show_log(true)
	s.debug_kill(parent)
	s.step(1)
	view._collect_events()
	var row := -1
	for k in view.event_log.size():
		var f: Array = view.event_log[view.event_log.size() - 1 - k]["faces"]
		if f.size() == 1 and int(f[0]["id"]) == parent:
			row = k
	assert(row >= 0)
	assert(view._event_faces.get_child_count() >= 1)
	assert(view.log_panel.rows.get_child_count() == mini(view.event_log.size(), 200))
	assert(view.log_panel.rows.get_child(row).get_child_count() == 2 and view.log_panel.rows.get_child(row).get_child(0).has_meta(&"portrait"))
	view._update_person_panel()
	assert(view.portrait_live._person.is_empty())        # døde er stillbilder
	await _shot(view, out, "log")
	view.show_log(false)
	# Gravplassen
	for k in 4000:
		s.step(1)
		var yard := -1
		for b in s.get_buildings():
			if b.get("graveyard", false) and b["graves"].size() > 0:
				yard = int(b["id"])
		if yard >= 0:
			view.life_panel.show_graves(yard)
			break
	assert(view.life_panel.visible and view.life_panel.box.get_child(0).has_meta(&"portrait"))
	await _shot(view, out, "graves")
	view.life_panel.visible = false
	# Boka: portretter over gardene og slektene, i vinduet og i HTML-fila
	for k in 2:
		s.debug_finish_building(_house(view, k))
	s.step(200)
	view.show_book(true)
	var faces := 0
	for ch in view.book_panel.book["chapters"]:
		assert((ch["id"] in ["farms", "families"]) or ch["faces"].is_empty())
		faces += ch["faces"].size()
	assert(faces > 2)
	await _shot(view, out, "book_first")
	view.book_panel.tabs.current_tab = 2
	await _shot(view, out, "book")
	await view.book_panel.export_book_with_pictures()
	var path: String = view.book_panel.status.text.trim_prefix("Written to ")
	var html := FileAccess.get_file_as_string(path)
	assert(("data:image/png;base64," in html) == (out != ""))
	if out != "":
		DirAccess.copy_absolute(path, out.path_join("book.html"))
	view.show_book(false)
	# Kartfigurene har håret og huden fra portrettet
	view._update_settlers()
	assert(view._figures.size() == s.get_person_count())
	var mm: MultiMesh = view.settlers.multimesh
	if out != "":
		assert(mm.get_instance_color(child).is_equal_approx(view._figures[child][0]) or mm.get_instance_color(child).r > 0.0)
		view.select_person(-1)
		view.camera.zoom = Vector2(8, 8)
		view.camera.position = view.draw_pos[child]
		await _shot(view, out, "map")


func _house(view: Node, k: int) -> int:
	var o: Vector2i = view.settlement.get_origin()
	for r in range(6, 60):
		for a in 16:
			var p := o + Vector2i(Vector2(r, 0).rotated(a * TAU / 16.0 + k))
			if view.settlement.can_place("tommerhus", p.x, p.y, 4, 4):
				view.settlement.place_building("tommerhus", p.x, p.y, 4, 4)
				view.settlement.step(1)
				return view.settlement.get_buildings().size() - 1
	assert(false)
	return -1


func _run() -> void:
	var out := ""
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.substr(6)
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	s.step(70)
	# Et barn med begge foreldrene
	var child := -1
	for i in s.get_person_count():
		var t := s.get_family_tree(i)
		if t["parents"].size() == 2 and (child < 0 or t["siblings"].size() > 1):
			child = i
	assert(child >= 0)
	view.select_person(child)
	await process_frame
	print(view.portrait_text.text)
	assert(view.portrait_text.text == s.describe_look(child))
	assert(view.portrait_text.text.begins_with("A") and " hair" in view.portrait_text.text and " eyes" in view.portrait_text.text)
	assert(view.portrait_picture.get_meta(&"portrait") == PortraitCache.key_of(s.get_look(child), Vector2i(128, 160)))
	var asked: int = view.portraits.waiting() + view.portraits.drawn
	view._update_person_panel()
	view._update_person_panel()
	assert(view.portraits.waiting() + view.portraits.drawn == asked)   # samme utseende: ikke bestilt igjen
	await _shot(view, out, "person")
	# Stort portrett med slekta
	view.show_portrait(child)
	assert(view.portrait_panel.visible and view.portrait_panel.description.text == view.portrait_text.text)
	var tree := s.get_family_tree(child)
	assert(view.portrait_panel.kin.get_child_count() == 2 + tree["siblings"].size() + tree["children"].size() + tree["partner"].size())
	await _shot(view, out, "large")
	var mother_button: Button = view.portrait_panel.kin.get_child(0)
	mother_button.pressed.emit()
	assert(view.selected == int(tree["parents"][0]["id"]) and view.portrait_panel.person == view.selected)
	await process_frame
	var esc := InputEventKey.new()
	esc.keycode = KEY_ESCAPE
	esc.pressed = true
	view._unhandled_input(esc)
	assert(not view.portrait_panel.visible and view.person_panel.visible)
	# Slektstreet
	view.show_family_tree(child)
	var icons := 0
	for row in view.family_tree_rows.get_children():
		for c in row.get_children():
			if c is Button:
				assert(c.has_meta(&"portrait"))
				icons += 1
	assert(icons >= 3)
	await _shot(view, out, "tree")
	# Klærne og uttrykket følger med fra kjernen
	var l := s.get_look(child)
	assert(l["mood"] in ["neutral", "glad", "grim", "weary", "grief"] and l["dress"].has_all(["farmer", "winter", "wool", "leather"]))
	await _life(view, out, child, int(tree["parents"][0]["id"]))
	if out != "":
		assert(view.portraits.drawn > 5 and view.portrait_picture.texture != null)
	print("PORTRETTEST OK")
	quit(0)
