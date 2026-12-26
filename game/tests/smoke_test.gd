extends SceneTree
## Røyktest for GDExtension-en.
## Kjør: godot --headless --path game --script res://tests/smoke_test.gd

func _init() -> void:
	var w := SotsWorld.new()
	print("Grunnformer: ", w.get_shape_names())
	assert(w.shapes_from_json(), "grunnformene ble ikke lest fra data/shapes.json")
	assert(w.get_shape_names().size() == 6 and w.get_feature_names().size() == 3)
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
	assert(v.get_layer_names().has("flood_risk") and v.get_layer_names().has("avalanche_risk"))   # M17
	assert(v.get_layer_names().has("surge_risk") and v.get_layer_names().has("slide_risk") and v.get_layer_names().has("rock_risk"))   # M36
	# M3: objekter og bosetting
	assert(v.get_object_image().get_format() == Image.FORMAT_R8)
	var s := SotsSettlement.new()
	assert(s.start(v, 500, 500, PeopleData.load_all(), 2))   # frø uten dødsfall de første 1000 tick (testen krever ingen sorg)
	# M5: varer, årstid, behov
	assert(s.get_stock_totals()["korn"] == 900 and s.get_stock_totals()["ved"] == 40)
	assert(s.get_calendar()["season"] == "spring" and s.get_calendar()["season_day"] == 0)
	assert(s.get_needs().size() == 50)
	assert(s.get_alive_count() == 50 and not s.is_game_over())
	var p_needs: Dictionary = s.get_person(0)
	assert(p_needs.has("hunger") and p_needs["warmth"] == 1.0 and p_needs["dead"] == false)
	s.step(1000)
	assert(s.get_positions().size() == 50)
	var p0: Dictionary = s.get_person(0)
	assert(p0["name"] != "" and p0.has("traits"))
	# M32: egenskapene følger genene; hårfarge og øyefarge vises som utseende
	var looks := 0
	for g in p0["genes"]:
		if str(g["phenotype"]) != "":
			looks += 1
	assert(p0["genes"].size() >= 10 and looks == 2)
	print("Bosetting: tick ", s.get_tick(), "  ", s.get_calendar(), "  første nybygger: ", p0["name"], " (", p0["age"], " år, ", p0["state"], ")")
	# M4: bygg og varer
	assert(s.get_stock_total() == 30)
	assert(s.get_stock_totals().has("stein"))
	assert(s.get_stock_totals().has("hoy") and s.get_stock_totals().has("ost"))
	assert(s.get_stock_totals().has("gras"))   # M10
	assert(s.get_stock_totals().has("fisk"))   # M14
	assert(s.get_building_types()[8]["meadow"] and s.get_building_types()[9]["cows_capacity"] == 6)
	assert(s.get_carrying_goods().size() == 50)
	assert(s.take_events() is Array)
	assert(s.get_place_reason("aker", -5, -5) != "")
	# M11: størrelsesgrenser og bygg i valgt størrelse
	assert(s.get_building_types()[0]["min_w"] == 4 and s.get_building_types()[0]["max_w"] == 10)
	assert(s.get_place_reason("tommerhus", 0, 0, 9, 9) == "too big: 9×9 tiles, it can be at most 6×5")
	# M12: setra står i utmarka
	assert(s.get_building_types()[11]["id"] == "seter" and s.get_building_types()[11]["seter"])
	assert(s.get_building_types()[12]["id"] == "bro" and s.get_building_types()[12]["bridge"])   # M13
	assert(not s.get_building_types()[11]["bridge"])
	assert(s.get_building_types().size() == 50)   # M67: 49, M61: 48, M56: 46, M54: 45, M52: 44, M51: 43, M49: 42, M48: 40, M47: 39, M45: 38, M42: 34, M40: 33, M39: 32, M14: 14, M19: 16, M22: 17, M23: 18, M26: 19, M27: 20, M28: 22, M29: 23, M30: 25, M31: 26, M33: 27, M34: 28, M35: 31
	assert(s.get_building_types()[28]["animal"] == "geit" and s.get_building_types()[29]["animal"] == "gris" and s.get_building_types()[30]["animal"] == "hest")   # M35
	assert(s.get_stock_totals().has("skinn") and s.get_overview().has("horses") and s.get_overview()["horse_price"] == 80)
	var m42: Dictionary = s.get_building_types()[33]   # M42: våningshus, bord til kirka, kjøpte varer
	assert(m42["id"] == "vaningshus" and m42["fine"] and s.get_building_types()[32]["cost_planks"] == 30)
	assert(s.get_stock_totals().has("glass") and s.get_stock_totals().has("slamaskin") and s.get_overview().has("houses_stove"))
	assert(int(s.get_build_cost("vaningshus", 4, 4, 0)["planks"]) == 16)
	assert(s.get_building_types()[27]["id"] == "naust" and s.get_building_types()[27]["boat"])   # M34
	assert(s.get_overview().has("bank_found") and s.get_overview().has("boat_catch"))
	assert(s.get_building_types()[26]["id"] == "skjerp" and s.get_building_types()[26]["prospect"] == 12)   # M33
	assert(s.get_deposit_hints() is PackedInt32Array)
	assert(s.get_building_types()[22]["id"] == "jegerbu" and s.get_building_types()[22]["hunt"])   # M29
	assert(s.get_stock_totals().has("kjott") and s.get_overview().has("meat"))
	var m30: Array = s.get_building_types()   # M30: linåker og vevstue
	assert(m30.size() >= 26 and m30[23]["id"] == "linaker" and m30[23]["field_crop"] == "lin" and m30[24]["id"] == "vevstue", str(m30.size()))
	assert(m30[24]["mill"] and not m30[24]["mill_water"])
	assert(s.get_stock_totals().has("lin") and s.get_stock_totals().has("klaer") and s.get_overview().has("clothes_on"))
	assert(m30[25]["id"] == "sauefjos" and m30[25]["sheep"] and m30[25]["cows_capacity"] == 12)   # M31
	assert(s.get_stock_totals().has("ull") and s.get_overview().has("sheep") and s.get_overview()["sheep_price"] == 20)
	assert(s.get_building_types()[20]["id"] == "malmgrop" and s.get_building_types()[20]["quarry_good"] == "myrmalm")   # M28
	assert(s.get_building_types()[21]["id"] == "blesterovn" and not s.get_building_types()[21]["mill_water"])
	assert(s.get_stock_totals().has("jern") and s.get_overview().has("tools") and not s.get_overview()["tools"])
	assert(s.get_building_types()[18]["id"] == "kvernhus" and s.get_building_types()[18]["mill"])   # M26
	assert(s.get_building_types()[19]["id"] == "sagbruk" and s.get_building_types()[19]["mill"])   # M27
	for t in s.get_building_types():   # M27: bare tømmerhuset kan bordkles
		assert(bool(int(t.get("options", 0)) & 16) == (t["id"] == "tommerhus"), t["id"])
	var clad: Dictionary = s.get_build_cost("tommerhus", 3, 3, 16)
	assert(int(clad["planks"]) == 9 and absf(float(clad["burn"]) - 0.7) < 0.01)
	assert(s.get_stock_totals().has("bord") and s.get_overview().has("planks"))
	assert(s.get_building_types()[13]["id"] == "fiskebu" and s.get_building_types()[13]["fishery"])
	assert(not s.get_building_types()[12]["fishery"])
	# M22: utforskerbu og kjent-kartet
	assert(s.get_building_types()[16]["id"] == "utforskerbu" and s.get_building_types()[16]["explorer"])
	assert(s.is_explored(s.get_origin().x, s.get_origin().y))
	var ex: Image = s.get_explored_image()
	assert(ex != null and ex.get_width() * s.get_explore_cell() >= v.get_width())
	var share: float = s.get_overview()["explored_share"]
	assert(share > 0.0 and share < 1.0)
	assert(s.get_known_deposits().size() <= v.get_deposits().size())
	var near: String = s.get_place_reason("seter", s.get_origin().x + 5, s.get_origin().y)
	assert(near.begins_with("too close to the settlement"), near)
	var bc: Dictionary = s.get_build_cost("tommerhus", 4, 4, true)
	assert(bc["timber"] == 36 and bc["stone"] == 8 and bc["work"] == 1147, str(bc))
	assert(s.get_building_types()[2]["foundation_ok"] and not s.get_building_types()[0]["foundation_ok"])
	var o: Vector2i = s.get_origin()
	var placed := false
	for r in range(5, 60):
		for dx in range(-r, r + 1):
			if not placed and s.can_place("tommerhus", o.x + dx, o.y - r, 4, 4):
				s.place_building("tommerhus", o.x + dx, o.y - r, 4, 4, true)
				placed = true
	assert(placed)
	s.step(1)
	var bs: Array = s.get_buildings()
	# Lageret, tomta og (om en grunnlegger alt er død av alderdom) gravplassen
	var hi := -1
	for i in bs.size():
		if bs[i]["type"] == "tommerhus":
			hi = i
	assert(hi >= 0 and bs.size() <= 3, str(bs.map(func(b): return [b["type"], b["state"]])))
	assert(bs[hi]["state"] == "tomt" and bs[hi]["timber_cost"] == 36)   # M11: 4×4 koster 20 × 16/9
	assert(bs[hi]["w"] == 4 and bs[hi]["h"] == 4 and bs[hi]["firewood_capacity"] == 36)   # M11
	assert(bs[hi]["foundation"] and bs[hi]["stone_cost"] == 8 and bs[hi]["condition"] == 1.0 and not bs[hi]["repairing"])
	assert(not bs[hi]["seter"] and bs[hi]["grazed"] == 0.0)   # M12
	assert(not bs[hi]["fishery"] and bs[hi]["fish_stack"] == 0 and bs[hi]["fish_richness"] == 0.0 and not bs[hi]["fish_sea"])   # M14
	assert(s.get_carrying().size() == 50)
	assert(s.get_person(0).has("job") and s.get_person(0).has("task"))
	# M6: gener, graviditet, søsken og slektstre
	var p6: Dictionary = s.get_person(0)
	assert(p6.has("genes") and p6.has("pregnant") and p6.has("siblings"))
	assert(p6["genes"].size() == 10 and String(p6["genes"][0]["alleles"]).length() == 2)   # M32: 10 gener
	var tree: Dictionary = s.get_family_tree(0)
	assert(tree.has("children") and tree.has("parents") and tree.has("grandparents") and tree["self"].size() == 1)
	# M7: oversikt, riving og lagring
	var ov: Dictionary = s.get_overview()
	assert(ov.has("food_days") and ov["grain"] > 0 and ov["grain"] <= 900 and ov["food_days"] > 0 and ov["adults"] + ov["children"] + ov["elders"] == s.get_alive_count() and s.get_alive_count() >= 48)
	assert(ov.has("stone") and ov.has("spoiled_year"))
	assert(s.get_building_types()[6]["cost_stone"] == 12)
	# M9: kyr, høy og ost
	assert(ov.has("cows") and ov.has("hay") and ov.has("cheese") and ov.has("hay_days") and ov.has("loose_cows"))
	assert(ov["cows"] == 4 and ov["loose_cows"] == 4)
	assert(s.get_loose_cows() == 4)
	var b0: Dictionary = s.get_buildings()[0]
	assert(b0.has("cows") and b0.has("hay") and b0.has("cheese_stack") and b0.has("meadow") and b0.has("cows_capacity"))
	# M10: vær og hesjer
	var wx: Dictionary = s.get_weather()
	assert(wx.has("weather") and wx.has("dry_streak") and wx.has("rain_chance"), str(wx))
	assert(wx["weather"] in ["dry", "rain", "snow"])
	var rc: Array = wx["rain_chance"]
	assert(rc.size() == 3)
	for c in rc:
		assert(c >= 0.0 and c <= 1.0)
	assert(s.get_building_types()[10]["hay_rack"] and s.get_building_types()[10]["id"] == "hesje")
	assert(ov.has("hay_drying"))
	assert(ov.has("worn") and ov["worn"] == 0)   # M11
	assert(ov.has("cows_seter") and ov["cows_seter"] == 0)   # M12
	assert(ov.has("fish") and ov["fish"] == 0)   # M14
	assert(ov.has("mood_avg") and ov["mood_avg"] > 0.0 and ov.has("grieving") and ov["grieving"] == 0)   # M15
	var p15: Dictionary = s.get_person(0)
	assert(p15.has("mood") and p15.has("grief") and p15["grief_for"] == "" and not p15.has("mood_reasons"))   # M15
	assert(s.get_mood_reasons(0) is PackedStringArray and s.get_mood_reasons(0).size() > 0 and s.get_mood_reasons(-1).is_empty())   # M15: bare for personpanelet
	assert(ov["moved_in_year"] == 0 and ov["moved_out_year"] == 0 and ov.has("unhappy_households"))   # M16
	assert(p15["moved"] == false and p15.has("unhappy_days") and p15.has("leave_in_days"))   # M16
	assert(ov.has("flood_exposed") and ov.has("avalanche_exposed"))   # M17
	assert(ov.has("unburied") and ov.has("rotting") and ov.has("buried") and s.get_corpses() is Array)   # M23
	var hz: Dictionary = s.get_hazard(0, 0, 3, 3)
	assert(hz.has("flood") and hz.has("avalanche"))
	var guard_types := 0   # M19: voller
	for t in s.get_building_types():
		guard_types += 1 if t.get("guard", "") != "" else 0
	assert(guard_types == 2)
	var yr: Dictionary = s.get_year()   # M18: første året er vanlig
	assert(yr["kind"] == "normal year" and yr["sow_start"] == 20 and yr["frost_shift"] == 0 and ov["year_kind"] == 1)
	assert(b0.has("hay_rack") and b0.has("dryness") and b0.has("ready"))
	assert(s.get_demolish_reason(0) != "")
	assert(s.get_demolish_reason(99) != "")
	s.demolish(1)
	s.step(1)
	assert(s.get_buildings()[1]["state"] == "revet")
	var bytes: PackedByteArray = s.save_state()
	assert(bytes.size() > 0)
	var s2 := SotsSettlement.new()
	assert(s2.load_state(v, PeopleData.load_all(), bytes), s2.get_load_error())
	assert(s2.get_tick() == s.get_tick() and s2.get_person_count() == s.get_person_count())
	assert(not s2.load_state(v, PeopleData.load_all(), PackedByteArray([1, 2, 3])))
	assert(s2.get_load_error() != "" and s2.get_tick() == s.get_tick())
	s.step(400)
	print("Bygg: ", s.get_buildings()[1], "  tømmer i lager: ", s.get_stock_total(), "  stokker: ", s.get_ground_items().size(), "  endringer: ", s.take_object_changes().size())
	# Gjennomgang M9: arbeiderne på slåttenga har riktig tittel
	var mt := Vector2i(-1, -1)
	for r in range(8, 60):
		for dx in range(-r, r + 1):
			if mt.x < 0 and s.can_place("slatteng", o.x + dx, o.y + r):
				mt = Vector2i(o.x + dx, o.y + r)
	assert(mt.x >= 0)
	s.place_building("slatteng", mt.x, mt.y)
	s.step(1)
	var mid := s.get_building_at(mt.x, mt.y)
	for i in 60:
		if s.get_buildings()[mid]["state"] != "ferdig":
			s.step(100)
	assert(s.get_buildings()[mid]["state"] == "ferdig")
	s.set_workers(mid, 2)
	s.step(40)   # arbeidere fordeles med jevne mellomrom (assign_interval)
	var titled := false
	for i in s.get_person_count():
		titled = titled or String(s.get_person(i)["job"]).begins_with("mower at ")
	assert(titled, "ingen slåttekar")
	w.generate(42, {})
	assert(w.get_info()["shape"] == info["shape"])  # deterministisk
	print("RØYKTEST OK -> ", ProjectSettings.globalize_path("user://smoke_terreng.png"))
	quit()
