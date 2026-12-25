extends SceneTree
## M74: jorda og valget av vekst i byggvinduet, overlegget «Soil», hendelsen når jorda er sliten. Headless
## Kjør: godot --headless --path game --script res://tests/soil_test.gd   (`-- --out=<mappe>` i vindu gir skjermbilder)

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
	for i in 20:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(_out() + "/" + name + ".png")


func _make(view: Node, type_id: String, near: Vector2i) -> int:
	var s: SotsSettlement = view.settlement
	for r in 60:
		for y in range(near.y - r, near.y + r + 1):
			for x in range(near.x - r, near.x + r + 1):
				if maxi(absi(x - near.x), absi(y - near.y)) == r and s.can_place(type_id, x, y, 6, 6):
					s.place_building(type_id, x, y, 6, 6, 0, PackedByteArray())
					s.step(1)
					var id := s.get_building_at(x, y)
					s.debug_finish_building(id)
					return id
	return -1


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view: ValleyView = VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	var soil := -1
	for i in view.OVERLAYS.size():
		if view.OVERLAYS[i][1] == "soil":
			soil = i
	assert(soil > 0)
	view.overlay_pick.select(soil)   # uten bygd: ingen åkrer, ingen feil
	view._update_overlay()
	assert(not view.overlay.visible and view.legend.visible)
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	var o: Vector2i = s.get_origin()
	var a := _make(view, "aker", o + Vector2i(-14, 6))
	var p := _make(view, "potetaker", o + Vector2i(12, 6))
	var e := _make(view, "slatteng", o + Vector2i(0, 16))
	assert(a >= 0 and p >= 0 and e >= 0)
	# v1.14.1: modent korn uten folk gir varsel, og klikket går til åkeren. Enga teller ikke med
	assert(not "nobody to harvest" in view.warnings_text())
	s.debug_ripen(e)
	assert(not "nobody to harvest" in view.warnings_text())
	s.debug_ripen(a)
	assert("give the field workers" in view.warnings_text(), view.warnings_text())
	var ripe: Dictionary = s.get_buildings()[a]
	assert(Vector2(ripe["x"] + 3.0, ripe["y"] + 3.0) in view.warning_targets)
	await _shot("0_modent")
	s.debug_ripen(p)
	assert("give the 2 fields workers" in view.warnings_text())
	for f in [a, p, e]:
		s.debug_ripen(f, false)
	view.select_building(e)
	view.refresh_buildings()
	assert(not view.crop_pick.visible)   # slåttenga har ingen vekst å velge
	view.select_building(a)
	view.refresh_buildings()
	assert(view.crop_pick.visible and view.crop_pick.text == "Crop: Grain")
	assert("Soil: rested (100 %)" in view.building_text.text, view.building_text.text)
	var b: Dictionary = s.get_buildings()[a]
	assert(b["crop"] == "grain" and b["crop_plan"] == "grain" and "potatoes" in b["crop_options"] and s.get_buildings()[p]["crop"] == "potatoes")
	# Urørt åker: valget gjelder med en gang det er såtid
	view.crop_pick.item_selected.emit(1)
	while int(s.get_calendar()["day"]) <= int(b["sow_start"]):
		s.step(20)
	view.refresh_buildings()
	assert(s.get_buildings()[a]["crop"] == "potatoes" and s.get_buildings()[a]["field_crop"] == "poteter")
	assert(view.crop_pick.text == "Crop: Potatoes")
	# Sådd åker: valget venter til neste vår
	s.set_workers(a, 4)
	for i in 100:
		s.step(66)
		if Array(s.get_buildings()[a]["field"]).has(1):
			break
	assert(Array(s.get_buildings()[a]["field"]).has(1))
	view.set_crop(a, "rotate")
	s.step(1)
	view.refresh_buildings()
	assert(s.get_buildings()[a]["crop"] == "potatoes" and "changes the crop itself" in view.building_text.text)
	view.set_crop(a, "grain")
	s.step(1)
	view.refresh_buildings()
	assert("From next spring: grain" in view.building_text.text, view.building_text.text)
	# Overlegget viser jorda, og sliten jord gir mindre
	s.debug_set_soil(a, 0.55)
	view._update_overlay()
	assert(view.overlay.visible)
	var img := s.get_soil_image(0.4, 1.0)
	var at := Vector2i(int(b["x"]), int(b["y"]))
	assert(img.get_size() == Vector2i(1000, 1000) and absf(img.get_pixelv(at).r - 0.25) < 0.01 and img.get_pixel(1, 1).a == 0.0)
	view.refresh_buildings()
	assert("Soil: tired (55 %)" in view.building_text.text and "gives 27 % less" in view.building_text.text, view.building_text.text)
	view.camera.position = Vector2(at) + Vector2(12, 3)
	view.camera.zoom = Vector2(14, 14)
	view._update_object_detail()
	await _shot("jord_overlegg")
	view.overlay_pick.select(0)
	view._update_overlay()
	await _shot("jord_vindu")
	# Hendelsen kommer ved årsskiftet
	var told := false
	for i in 400:
		s.step(66)
		for ev in s.take_events():
			told = told or (int(ev["kind"]) == 90 and "soil is tired" in String(ev["text"]))
		if told:
			break
	assert(told)
	print("soil_test OK")
	quit(0)
