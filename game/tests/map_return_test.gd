extends SceneTree
## Tilbake til bygda fra kontinentkartet: bygda holdes i live mens kartet vises, markøren treffes med litt slingring,
## og en annen dal åpnes først etter spørsmål og autolagring. Headless.
## Kjør: godot --headless --path game --script res://tests/map_return_test.gd

const MAP_SCENE := preload("res://scenes/map_view.tscn")
const TEST_SAVE := "user://test_saves/karttest.sots"


func _initialize() -> void:
	_run.call_deferred()


## Venter til kartvisningen er ferdig med det som lages i bakgrunnen
func _idle(map: Node) -> void:
	await process_frame
	while map.busy:
		await process_frame


func _run() -> void:
	DirAccess.remove_absolute("user://test_kartvisning.cfg")
	# Kartvisningen huskes mellom øktene: kamera, zoom og overlegg for samme kart
	var first := MAP_SCENE.instantiate()
	root.add_child(first)
	await process_frame
	first.camera.position = Vector2(300, 700)
	first.camera.zoom = Vector2(2.5, 2.5)
	first.overlay_pick.select(2)   # Regioner
	first.overlay_pick.item_selected.emit(2)
	first.queue_free()
	await process_frame
	var again := MAP_SCENE.instantiate()
	root.add_child(again)
	await process_frame
	assert(again.camera.position.distance_to(Vector2(300, 700)) < 0.01 and is_equal_approx(again.camera.zoom.x, 2.5))
	assert(again.overlay_pick.selected == 2 and again.overlay.visible)
	again.queue_free()
	await process_frame
	DirAccess.remove_absolute("user://test_kartvisning.cfg")

	var map := MAP_SCENE.instantiate()
	map.autosave_path = TEST_SAVE
	root.add_child(map)
	await process_frame
	var w: SotsWorld = map.world
	var starts: Array = w.get_start_sites()
	var cell := Vector2i(starts[0]["x"], starts[0]["y"])
	var other := Vector2i(starts[1]["x"], starts[1]["y"])
	# Biomer i farger med tegnforklaring
	map.overlay_pick.select(1)
	map._update_overlay()
	assert(map.overlay.visible and map.legend.visible)
	assert(map.legend.get_child(0).get_child_count() == 2 * w.get_biome_names().size())
	map.overlay_pick.select(0)
	map._update_overlay()
	assert(not map.legend.visible)
	await map.open_cell_bg(cell)   # dalen lages i bakgrunnen (ventevindu), så åpnes den
	var view: Node = map._valley_view
	assert(map._valley_cache.is_empty() and not map.busy)
	assert(view != null and view.cell() == cell)
	assert(view.settle_at(Vector2i(500, 500)))
	view.settlement.step(200)
	var tick: int = view.settlement.get_tick()
	# Til kartet: bygda lever, skjult og stoppet; markør og knapp finnes
	view.leave_to_map()
	assert(map._valley_view == null and map._home_view == view and is_instance_valid(view))
	assert(not view.visible and view.process_mode == Node.PROCESS_MODE_DISABLED)
	assert(map._home_button.visible and map.home_cell() == cell and map.terrain.visible)
	assert(map.camera.position.distance_to(map.cell_center(cell)) < 1.0)
	for _i in 5:
		await process_frame
	assert(view.settlement.get_tick() == tick)   # står stille mens kartet vises
	# Treff: nær markøren, også et stykke utenfor ruta; bom langt unna
	var c: Vector2 = map.cell_center(cell)
	assert(map._near(c + Vector2(6, 0), cell) and not map._near(c + Vector2(200, 0), cell))
	map.click_map(c + Vector2(5, 3))
	await _idle(map)   # dalen lages i bakgrunnen
	assert(map._valley_view == view and view.visible and map._home_view == null and not map._home_button.visible)
	assert(view.settlement.get_tick() == tick)
	# Knappen virker også
	view.leave_to_map()
	map.return_home()
	assert(map._valley_view == view and view.visible)
	# M38: en annen dal mens bygda venter: åpnes straks, bygda venter (sjøveien til en datterbygd)
	view.leave_to_map()
	map.click_map(map.cell_center(other))
	await _idle(map)   # dalen lages i bakgrunnen
	assert(not map._leave_dialog.visible and map._valley_view != null and map._valley_view.cell() == other)
	assert(map._home_view == view and map._valley_view.home_dir != "")
	map._valley_view.leave_to_map()   # ny dal uten bygd: lukkes
	assert(map._valley_view == null and map._home_view == view)
	# En annen lagring: spør først, så lagres bygda og lukkes
	map._ask_or_do(Vector2i(-1, -1), {"path": "user://test_saves/finnes_ikke.sots"})
	assert(map._leave_dialog.visible)
	map._leave_dialog.hide()
	map._pending_saved = {}
	map._on_leave_confirmed()
	await _idle(map)   # dalen lages i bakgrunnen
	assert(map._home_view == null and map._valley_view == null and map.live_villages().is_empty())
	var saved := SaveGame.read(TEST_SAVE)
	assert(not saved.is_empty() and Vector2i(saved["valley_x"], saved["valley_y"]) == cell and saved["tick"] == tick)
	# Den lagrede bygda får markør på kartet og kan åpnes derfra
	map._refresh_saved_sites()
	var found := false
	for site in map._saved_sites:
		found = found or site["cell"] == cell
	assert(found)
	map.click_map(map.cell_center(cell))
	await _idle(map)   # dalen lages i bakgrunnen
	assert(map._valley_view != null and map._valley_view.cell() == cell and map._valley_view.settlement != null)
	assert(map._valley_view.settlement.get_tick() == tick)
	DirAccess.remove_absolute(TEST_SAVE)
	print("KARTTEST OK")
	quit()
