extends SceneTree
## Røyktest for GDExtension-en.
## Kjør: godot --headless --path game --script res://tests/smoke_test.gd

func _init() -> void:
	var w := SotsWorld.new()
	print("Grunnformer: ", w.get_shape_names())
	w.generate(42, {})
	var info := w.get_info()
	print("Info: ", info)
	var img := w.get_terrain_image()
	assert(img.get_width() == w.get_width())
	img.save_png("user://smoke_terreng.png")
	var h := w.get_layer_image("elev_m")
	print("Høydelag: ", h.get_format(), " ", h.get_size(), "  høyde i (100, 200): ", w.get_value("elev_m", 100, 200))
	var st := w.get_stats()
	print("Statistikk: ", st)
	assert(st["flatbygdene_coast_cells"] == 0)
	print("Startsteder: ", w.get_start_sites().size(), "  fiskeplasser: ", w.get_fish_features().size())
	assert(w.get_start_sites().size() >= 6)
	for n in w.get_layer_names():
		assert(w.get_layer_image(n) != null)
	var s0: Dictionary = w.get_start_sites()[0]
	var v: SotsValley = w.generate_valley(s0["x"], s0["y"])
	assert(v.get_width() == 1000)
	v.get_terrain_image().save_png("user://smoke_dal.png")
	print("Dal: ", v.get_info(), "  forekomster: ", v.get_deposits().size())
	for n in v.get_layer_names():
		assert(v.get_layer_image(n) != null)
	# M3: objekter og bosetting
	assert(v.get_object_image().get_format() == Image.FORMAT_R8)
	var s := SotsSettlement.new()
	assert(s.start(v, 500, 500, PeopleData.load_all(), 1))
	s.step(1000)
	assert(s.get_positions().size() == 50)
	var p0: Dictionary = s.get_person(0)
	assert(p0["name"] != "" and p0["traits"].size() >= 2)
	print("Bosetting: tick ", s.get_tick(), "  ", s.get_calendar(), "  første nybygger: ", p0["name"], " (", p0["age"], " år, ", p0["state"], ")")
	w.generate(42, {})
	assert(w.get_info()["shape"] == info["shape"])  # deterministisk
	print("RØYKTEST OK -> ", ProjectSettings.globalize_path("user://smoke_terreng.png"))
	quit()
