extends SceneTree
## M20 nabodaler: fra kanten av dalen til nabodalen og tilbake. Bygda venter (stoppet) imens, kameraet fortsetter
## over kanten, «Tilbake til bygda» viser retningen, og «Bosett» i en nabodal spør og lagrer bygda først. Headless.
## Kjør: godot --headless --path game --script res://tests/neighbour_test.gd

const MAP_SCENE := preload("res://scenes/map_view.tscn")
const TEST_SAVE := "user://test_saves/nabotest.sots"
const EAST := Vector2i(1, 0)
const WEST := Vector2i(-1, 0)


func _initialize() -> void:
	_run.call_deferred()


## Venter til kartvisningen er ferdig med det som lages i bakgrunnen
func _idle(map: Node) -> void:
	await process_frame
	while map.busy:
		await process_frame


func _run() -> void:
	var map := MAP_SCENE.instantiate()
	map.autosave_path = TEST_SAVE
	root.add_child(map)
	await process_frame
	var w: SotsWorld = map.world
	# Retningstekst
	assert(map.dir_text(Vector2i(10, 10), Vector2i(7, 10)) == "west")
	assert(map.dir_text(Vector2i(10, 10), Vector2i(13, 7)) == "northeast")
	assert(map.dir_text(Vector2i(10, 10), Vector2i(10, 10)) == "here")
	# Utenfor kartet eller bare hav: ingen nabodal
	assert(not map.neighbour_ok(Vector2i(-5, -5)))
	var starts: Array = w.get_start_sites()
	var cell := Vector2i(-1, -1)
	for s in starts:   # en startdal med nabodal i øst
		var c := Vector2i(s["x"], s["y"])
		if map.neighbour_ok(c + EAST * 3):
			cell = c
			break
	assert(cell.x >= 0)
	map.open_cell(cell)
	var home: Node = map._valley_view
	assert(EAST in home.neighbours and home.home_dir == "" and not home.home_button.visible)
	assert(home.edge_buttons.has(EAST))
	# Kantknappen vises bare nær kanten
	var size := Vector2(home.valley.get_width(), home.valley.get_height())
	home.camera.position = size * 0.5
	home.camera.zoom = Vector2(4, 4)
	home._update_edge_buttons()
	assert(home.edges_in_view().is_empty() and not home.edge_buttons[EAST].visible)
	home.camera.position = Vector2(size.x - 10.0, 400.0)
	home._update_edge_buttons()
	assert(EAST in home.edges_in_view() and home.edge_buttons[EAST].visible)
	assert(home.settle_at(Vector2i(500, 500)))
	home.settlement.step(100)
	# M37: utforskeren kan dra til nabodalene som finnes; en utforsket nabodal er kjent
	assert(home.settlement.get_neighbour_dirs() == home.neighbour_mask() and home.neighbour_mask() & (1 << 2))
	home.settlement.debug_set_neighbours_explored(1 << 2)
	var tick: int = home.settlement.get_tick()
	# Til nabodalen i øst: bygda venter, kameraet fortsetter i vestkanten
	home.edge_buttons[EAST].pressed.emit()
	await _idle(map)   # dalen lages i bakgrunnen (bygda går så lenge)
	tick = home.settlement.get_tick()
	var east: Node = map._valley_view
	assert(east != null and east != home and east.cell() == cell + EAST * 3)
	assert(east.neighbour_known and east.tile_explored(5, 5))   # M37
	assert(map.neighbour_explored(cell + EAST * 3) and not map.neighbour_explored(cell + WEST * 3))
	for d in east.known_deposits():
		assert(not d["hidden"])
	assert(map._home_view == home and not home.visible and home.process_mode == Node.PROCESS_MODE_DISABLED)
	assert(east.camera.position.distance_to(Vector2(0.0, 400.0)) < 11.0, str(east.camera.position))
	assert(east.camera.zoom == Vector2(4, 4))
	assert(east.home_dir == "west" and east.home_button.visible and WEST in east.neighbours)
	for _i in 5:
		await process_frame
	assert(home.settlement.get_tick() == tick)
	# Videre østover: besøket lukkes, bygda venter fortsatt, retningen er fortsatt vest
	var east2_cell: Vector2i = east.cell() + EAST * 3
	if map.neighbour_ok(east2_cell):
		map.open_neighbour(EAST, Vector2(size.x - 5.0, 300.0))
		await process_frame
		assert(not is_instance_valid(east) and map._valley_view.cell() == east2_cell)
		assert(map._valley_view.home_dir == "west" and map._home_view == home)
		map.open_neighbour(WEST, Vector2(5.0, 300.0))
		east = map._valley_view
		assert(east.cell() == cell + EAST * 3)
	# Vestover inn i bygdas dal: det er bygda som vises, med kameraet ved østkanten
	map.open_neighbour(WEST, Vector2(3.0, 250.0))
	await process_frame
	assert(map._valley_view == home and home.visible and map._home_view == null)
	assert(not is_instance_valid(east))
	assert(home.camera.position.distance_to(Vector2(size.x, 250.0)) < 4.0, str(home.camera.position))
	assert(home.settlement.get_tick() >= tick)   # hjemme går klokka igjen
	# Knappen «Tilbake til bygda» fra en nabodal
	home.edge_buttons[EAST].pressed.emit()
	await _idle(map)   # dalen lages i bakgrunnen
	east = map._valley_view
	east.home_button.pressed.emit()
	await process_frame
	assert(map._valley_view == home and home.visible and not is_instance_valid(east))
	# Fra nabodalen til kartet: bygda venter fortsatt og kan hentes med kartknappen
	home.edge_buttons[EAST].pressed.emit()
	await _idle(map)   # dalen lages i bakgrunnen
	east = map._valley_view
	east.leave_to_map()
	await process_frame
	assert(map._valley_view == null and map._home_view == home and map._home_button.visible and map.terrain.visible)
	map.return_home()
	assert(map._valley_view == home)
	# M38: «Bosett» i den utforskede nabodalen: datterbygd med nybyggere fra bygda; bygdene lever side om side
	var before: int = home.settlement.get_alive_count()
	home.edge_buttons[EAST].pressed.emit()
	await _idle(map)   # dalen lages i bakgrunnen
	east = map._valley_view
	east._settle_mode = true
	east._left_click(Vector2(500, 500))
	assert(map._daughter_dialog.visible and not map._leave_dialog.visible and east.settlement == null)
	map._daughter_dialog.hide()
	map._daughter_action.call()
	assert(east.settlement != null and map._valley_view == east and map._home_view == home)
	var moved: int = east.settlement.get_alive_count()
	assert(moved >= 6 and home.settlement.get_alive_count() == before - moved, "%d %d" % [moved, before])
	assert(map.live_villages().size() == 2 and east.home_button.visible)
	assert(east.home_button.text == "To the other settlement (west)")
	# Bygda hjemme går i takt i bakgrunnen
	var t_home: int = home.settlement.get_tick()
	var t_east: int = east.settlement.get_tick()
	east.speed = 1
	east.advance(0.5)
	assert(east.settlement.get_tick() > t_east and home.settlement.get_tick() - t_home == east.settlement.get_tick() - t_east)
	assert(map.sail() == 0)   # ingen naust: ikke noe skip
	# Lagringen tar med begge bygdene
	east.save_now(TEST_SAVE)
	var both := SaveGame.read(TEST_SAVE)
	assert(both["villages"].size() == 1 and Vector2i(both["villages"][0]["valley_x"], both["villages"][0]["valley_y"]) == cell)
	# Bytte bygd: knappen parkerer datterbygda, kantknappen henter den igjen
	east.home_button.pressed.emit()
	assert(map._valley_view == home and map._home_view == east and is_instance_valid(east) and not east.visible)
	home.edge_buttons[EAST].pressed.emit()
	await _idle(map)   # dalen lages i bakgrunnen
	assert(map._valley_view == east and map._home_view == home)
	# Lasting gir begge bygdene tilbake
	assert(map.open_saved(both))
	await process_frame
	assert(map.live_villages().size() == 2 and map.village_at(cell) != null and map.village_at(cell + EAST * 3) != null)
	assert(map._valley_view == map.village_at(cell + EAST * 3))
	# «Bosett» i en ukjent nabodal: spør først; bekreftet lagres bygdene og lukkes, og den nye grunnlegges
	home = map.village_at(cell)
	east = map._valley_view
	map._activate(home, east)
	assert(map._valley_view == home and map._home_view == east)
	home.settlement.debug_set_neighbours_explored(0)
	var other_dir: Vector2i = EAST
	for d in home.neighbours:
		if d != EAST:
			other_dir = d
	assert(other_dir != EAST)
	var tick2: int = home.settlement.get_tick()
	home.edge_buttons[other_dir].pressed.emit()
	await _idle(map)   # dalen lages i bakgrunnen
	var far: Node = map._valley_view
	far._settle_mode = true
	far._left_click(Vector2(500, 500))
	assert(map._leave_dialog.visible and far.settlement == null and map._home_view == home)
	map._leave_dialog.hide()
	map._on_leave_confirmed()
	await _idle(map)   # dalen lages i bakgrunnen
	await process_frame
	assert(map._home_view == null and not is_instance_valid(home) and not is_instance_valid(east))
	assert(far.settlement != null and not far.home_button.visible and map._valley_view == far)
	assert(map.live_villages().size() == 1)
	var saved := SaveGame.read(TEST_SAVE)
	assert(not saved.is_empty() and Vector2i(saved["valley_x"], saved["valley_y"]) == cell and saved["tick"] == tick2)
	assert(saved["villages"].size() == 1)
	DirAccess.remove_absolute(TEST_SAVE)
	print("NABOTEST OK")
	quit()
