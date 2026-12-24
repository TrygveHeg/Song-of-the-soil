extends SceneTree
## M65: kjøpmannens redskap i handelsvinduet, og smia som lager håndverktøy og hestesko. Headless.
## Kjør: godot --headless --path game --script res://tests/shop_test.gd
## (`-- --out=<mappe>` i vindu gir skjermbilder, `-- --old=<fil>` laster en lagring fra v1.03, seed 42, første startsted)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const GOODS := ["hesterive", "stalplog", "treskeverk", "redskap", "hestesko"]


func _initialize() -> void:
	_run.call_deferred()


func _arg(key: String) -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--%s=" % key):
			return a.substr(key.length() + 3)
	return ""


func _make(s: SotsSettlement, type_id: String, near: Vector2i) -> int:
	for r in 60:
		for y in range(near.y - r, near.y + r + 1):
			for x in range(near.x - r, near.x + r + 1):
				if maxi(absi(x - near.x), absi(y - near.y)) == r and s.can_place(type_id, x, y):
					s.place_building(type_id, x, y)
					s.step(1)
					var id := s.get_building_at(x, y)
					s.debug_finish_building(id)
					return id
	return -1


func _good(t: Dictionary, id: String) -> Dictionary:
	for g in t["goods"]:
		if g["id"] == id:
			return g
	return {}


func _shot(file: String) -> void:
	if _arg("out") == "":
		return
	for i in 20:
		await process_frame
	root.get_texture().get_image().save_png(_arg("out").path_join(file))


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var site: Dictionary = w.get_start_sites()[0]
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(int(site["x"]), int(site["y"])))
	root.add_child(view)
	await process_frame
	if _arg("old") != "":   # eldre lagring: gamle varer urørt, nye varer 0, og bygda lever videre
		assert(view.load_settlement(FileAccess.get_file_as_bytes(_arg("old"))), view.last_load_error)
		var o: SotsSettlement = view.settlement
		var before := o.get_alive_count()
		assert(before > 0 and o.get_stock_totals()["korn"] + o.get_stock_totals()["tommer"] > 0)
		for g in GOODS:
			assert(int(o.get_stock_totals()[g]) == 0)
		o.step(3000)
		print("gammel lagring: ", before, " → ", o.get_alive_count(), " folk")
		print("BUTIKKTEST OK (gammel lagring)")
		quit(0)
		return
	var ok := false
	for d in [Vector2i(500, 500), Vector2i(450, 500), Vector2i(550, 500), Vector2i(500, 450), Vector2i(500, 550)]:
		if view.settle_at(d):
			ok = true
			break
	assert(ok)
	var s: SotsSettlement = view.settlement
	for g in GOODS:
		assert(s.get_stock_totals().has(g) and InfoText.GOOD_NAMES.has(g))
	assert(BuildingsLayer.ITEMS.get_width() == 64 * BuildingsLayer.Item.size())
	assert("none" in InfoText.equipment_text(s.get_overview()))
	# Handelsvinduet: kjøpmannens del har virkning og bestilling, resten er som før
	view.show_trade(true)
	await process_frame
	var t: Dictionary = s.get_trade()
	var shop := 0
	for g in t["goods"]:
		if g["shop"]:
			shop += 1
			assert(TradeWindow.SHOP_EFFECTS.has(g["id"]), g["id"])
			assert(view.trade_panel.rows[int(g["index"])]["mode"].is_empty())
	assert(shop == TradeWindow.SHOP_EFFECTS.size() and not _good(t, "redskap")["shop"])
	var rake := _good(t, "hesterive")
	view.trade_panel.rows[int(rake["index"])]["level"].value = 1
	s.step(1)
	rake = _good(s.get_trade(), "hesterive")
	assert(int(rake["mode"]) == 2 and int(rake["level"]) == 1)
	view.trade_panel.refresh()
	assert(int(view.trade_panel.rows[int(rake["index"])]["level"].value) == 1)
	await _shot("shop.png")
	view.trade_panel.order(int(rake["index"]), 0)
	s.step(1)
	assert(int(_good(s.get_trade(), "hesterive")["mode"]) == 0)
	view.show_trade(false)
	# Smia: én smed, jern og kull inn, verktøy ut
	var origin: Vector2i = Vector2i(s.get_positions()[0])
	assert(BuildCatalog.BUILD_HELP["smie"].contains("hand tools"))
	var smithy := _make(s, "smie", origin + Vector2i(8, 0))
	assert(smithy >= 0)
	s.set_workers(smithy, 1)
	s.debug_add_goods(GoodIndex(t, "jern"), 6)
	s.debug_add_goods(GoodIndex(t, "kull"), 6)
	for i in 40:
		s.step(66)
		if int(s.get_stock_totals()["redskap"]) >= 2 and s.get_overview()["fine_tools"]:
			break
	print("verktøy: ", s.get_stock_totals()["redskap"], ", ", InfoText.tools_text(s.get_overview()))
	assert(int(s.get_stock_totals()["redskap"]) >= 2 and InfoText.tools_text(s.get_overview()).contains("33 %"))
	for b in s.get_buildings():
		if int(b["id"]) == smithy:
			assert("\n".join(InfoText.mill_lines(b)).contains("Iron inside"))
	for g in ["hesterive", "stalplog", "treskeverk", "hestesko"]:
		s.debug_add_goods(GoodIndex(t, g), 2)
	# M73: lasten i byggvinduet, på engelsk
	var cargo := InfoText.cargo_lines({"cargo_in": {"ved": 3, "slamaskin": 1}, "cargo_out": {"korn": 40}, "cargo_room": 160, "cargo_free": 80})
	assert(cargo.size() == 3 and cargo[0].contains("3 firewood, 1 mower") and cargo[1].contains("40 grain"))
	view.refresh_buildings()
	view.camera.position = Vector2(origin)
	view.camera.zoom = Vector2(18, 18)
	await _shot("goods.png")
	print("BUTIKKTEST OK")
	quit(0)


func GoodIndex(t: Dictionary, id: String) -> int:
	return int(_good(t, id)["index"])
