extends SceneTree
## M64: innføringen: stegene følger bygda, «Show me», «Skip», råd, og av og på. Headless. Skjermbilder i vindu: -- --out=<mappe>

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
var out := ""


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.substr(6)
	var world := SotsWorld.new()
	world.generate(42, {})
	var site: Dictionary = world.get_start_sites()[0]
	assert(not Guide.enabled(), "innføringen skal være av i testene")
	# Menyen husker valget
	var menu: Control = load("res://scenes/main_menu.tscn").instantiate()
	root.add_child(menu)
	await process_frame
	assert(not menu.guide_check.button_pressed)
	menu.guide_check.button_pressed = true
	assert(Guide.enabled())
	menu.queue_free()
	var view: ValleyView = VALLEY_SCENE.instantiate()
	view.setup(world.generate_valley(site["x"], site["y"]))
	root.add_child(view)
	await process_frame
	view.set_process(false)
	var g := view.guide
	g.refresh()
	assert(g.visible and g.step == 0 and g._title.text == "Choose a place to live" and not g.show_me.visible)
	await _shot("1_start")
	assert(view.settle_at(Vector2i(500, 500)))
	view.set_speed(0)
	g.refresh()
	assert(Guide.STEPS[g.step]["id"] == "timber" and g.show_me.visible)
	await _shot("2_tommer")
	# «Show me» velger bygget i riktig fane
	g.show_building()
	assert(view.planner.is_placing() and view.planner._placing == "tommerhogst" and view.planner._build_category == 2)
	view.planner.cancel_placement()
	_place(view, "tommerhogst")
	g.refresh()
	assert(Guide.STEPS[g.step]["id"] in ["woodcutters", "field"], Guide.STEPS[g.step]["id"])
	for b in view.settlement.get_buildings():
		if b["type"] == "tommerhogst":
			view.settlement.set_workers(b["id"], 4)
	view.settlement.step(1)
	g.refresh()
	assert(Guide.STEPS[g.step]["id"] == "field" and g._text.text.contains("Fields: 0 of 2"))
	# Annen rekkefølge: vedskjulet først er greit, og «Skip» hopper over åkeren
	_place(view, "vedskjul")
	for b in view.settlement.get_buildings():
		if b["type"] == "vedskjul":
			view.settlement.set_workers(b["id"], 1)
	view.settlement.step(1)
	g.skip()
	assert(Guide.STEPS[g.step]["id"] == "houses" and g._text.text.contains("Without a house: 50"))
	await _shot("3_hus")
	# Et råd når noe hender, én gang
	view.settlement.debug_kill(0)
	view.settlement.step(1)
	g.refresh()
	assert(g.tip.contains("graveyard") and g.skip_button.text == "OK")
	g.skip()
	assert(g.tip == "" and Guide.STEPS[g.step]["id"] == "houses")
	# Alle stegene kan bli ferdige, og teksten til slutt lukkes
	for s in Guide.STEPS:
		g.skipped[s["id"]] = true
	g.refresh()
	assert(g.visible and g._title.text == "Well begun")
	g.skip()
	assert(not g.visible)
	# Alle byggene det vises til, finnes
	for s in Guide.STEPS:
		assert(s["build"] == "" or view.planner.types.has(s["build"]), s["build"])
	# Av og på: vinduet, pausemenyen, og på besøk hos andre
	g._finished = false
	g.skipped.clear()
	g.turn(false)
	assert(not g.visible and not Guide.enabled())
	view.show_pause_menu(true)
	assert(not view.guide_check.button_pressed)
	view.guide_check.button_pressed = true
	assert(g.visible and Guide.enabled())
	view.show_pause_menu(false)
	view.foreign = "Bergvik"
	g.refresh()
	assert(not g.visible)
	view.foreign = ""
	Guide.set_enabled(false)
	DirAccess.remove_absolute(Guide._file())
	print("Innføringstest OK")
	quit()


func _place(view: ValleyView, type_id: String) -> void:
	var o: Vector2i = view.settlement.get_origin()
	for r in range(6, 50, 2):
		for d in [Vector2i(r, 0), Vector2i(-r, 0), Vector2i(0, r), Vector2i(0, -r), Vector2i(r, r), Vector2i(-r, -r)]:
			if view.settlement.can_place(type_id, o.x + d.x, o.y + d.y):
				view.settlement.place_building(type_id, o.x + d.x, o.y + d.y)
				view.settlement.step(1)
				return
	assert(false, "ingen plass til " + type_id)


func view_refresh() -> void:   # dalvisningens prosess er av i testen
	for v in root.get_children():
		if v is ValleyView:
			v.guide.refresh()


func _shot(name: String) -> void:
	if out == "":
		return
	for i in 20:
		view_refresh()
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(out + "/" + name + ".png")
