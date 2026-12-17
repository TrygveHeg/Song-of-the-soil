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
	if out != "":
		assert(view.portraits.drawn > 5 and view.portrait_picture.texture != null)
	print("PORTRETTEST OK")
	quit(0)
