extends SceneTree
## M73: store ting krever hest og vogn på vei eller slede på snø – mangellista i handelsvinduet, varselet, sleden. Headless.
## Kjør: godot --headless --path game --script res://tests/freight_test.gd (`-- --out=<mappe>` i vindu gir skjermbilder)

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _arg(key: String) -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--%s=" % key):
			return a.substr(key.length() + 3)
	return ""


func _make(s: SotsSettlement, type_id: String, near: Vector2i, reach := 60) -> int:
	for r in reach:
		for y in range(near.y - r, near.y + r + 1):
			for x in range(near.x - r, near.x + r + 1):
				if maxi(absi(x - near.x), absi(y - near.y)) == r and s.can_place(type_id, x, y):
					s.place_building(type_id, x, y)
					s.step(1)
					var id := s.get_building_at(x, y)
					s.debug_finish_building(id)
					return id
	return -1


func _good(t: Dictionary, id: String) -> int:
	for g in t["goods"]:
		if g["id"] == id:
			return int(g["index"])
	return -1


func _building(s: SotsSettlement, id: int) -> Dictionary:
	for b in s.get_buildings():
		if int(b["id"]) == id:
			return b
	return {}


func _shot(file: String) -> void:
	if _arg("out") == "":
		return
	for i in 20:
		await process_frame
	root.get_texture().get_image().save_png(_arg("out").path_join(file))


## Landruta nærmest midten av dalen med åpent hav like ved (-1 = ingen)
func _shore(v: SotsValley) -> Vector2i:
	var best := Vector2i(-1, -1)
	var best_d := INF
	for y in range(60, v.get_height() - 60, 10):
		for x in range(60, v.get_width() - 60, 10):
			if int(v.get_value("ground", x, y)) < 3:
				continue
			for d in [Vector2i(20, 0), Vector2i(-20, 0), Vector2i(0, 20), Vector2i(0, -20)]:
				if int(v.get_value("ground", x + d.x, y + d.y)) == 0 and int(v.get_value("ground", x + d.x / 2, y + d.y / 2)) == 0:
					var dist := Vector2(x - v.get_width() / 2.0, y - v.get_height() / 2.0).length()
					if dist < best_d:
						best = Vector2i(x, y)
						best_d = dist
	return best


func _run() -> void:
	DirAccess.remove_absolute("user://test_innstillinger.cfg")
	var w := SotsWorld.new()
	w.generate(42, {})
	var view: ValleyView = null
	var ok := false
	for site in w.get_start_sites():   # et sted ved havet, der handelsbua kan stå
		var valley := w.generate_valley(int(site["x"]), int(site["y"]))
		var shore := _shore(valley)
		if shore.x < 0:
			continue
		view = VALLEY_SCENE.instantiate()
		view.setup(valley)
		root.add_child(view)
		await process_frame
		ok = false
		for k in 200:   # rundt i ring ut fra stranda
			var d := shore + Vector2i(Vector2.from_angle(k * 0.9) * (10.0 + k * 0.4))
			if view.settle_at(d):
				ok = _make(view.settlement, "handelsbu", shore, 40) >= 0 and int(view.settlement.get_trade()["sea_post"]) >= 0
				break
		if ok:
			break
		view.queue_free()
		await process_frame
	assert(ok, "fant ikke et sted ved havet")
	var s: SotsSettlement = view.settlement
	view.set_speed(0)
	var origin := Vector2i(s.get_positions()[0])

	var t: Dictionary = s.get_trade()
	var mower := _good(t, "slamaskin")
	view.show_trade(true)
	await process_frame
	var row: Dictionary = view.trade_panel.rows[mower]
	# Uten hest, vogn og kai: grunnene står under varen; det som kan bæres, har ingen
	print(row["why"].text)
	assert(row["why"].visible and row["why"].text.contains("By ship – missing: horse, cart, quay"))
	# M73 fase E: sjekklista, «Show me» og omrisset ved veien
	assert(row["help"].visible and row["show"].visible and TradeWindow.break_of({"missing_land": 9}).is_empty())
	var land := {"name": "Storvik"}
	var text := TradeWindow.freight_text({"heavy": true, "missing_land": 8, "mode": 2, "level": 1, "stock": 0}, land, {}, 5, 12.0)
	assert(text.contains("By road to Storvik – missing: road on to Storvik (5 km).") and text.contains("now 12 cm") and text.contains("Ordered:"), text)
	assert(text.contains("Ready: horse, cart, road to the edge of the valley, road to a store, store with room."), text)
	assert(TradeWindow.freight_text({"heavy": true, "missing_land": 8, "missing_sea": 0}, land, {}, 5, 0.0) == "")
	assert(Guide.heavy_gap({"post": 1, "credit": 500.0, "goods": [{"heavy": true, "shop": true, "buy": 80.0, "missing_land": 4}]}))
	assert(not Guide.heavy_gap({"post": 1, "credit": 10.0, "goods": [{"heavy": true, "shop": true, "buy": 80.0, "missing_land": 4}]}))
	view.trade_panel.show_break(mower)
	assert(not view.trade_panel.visible and view.road_tool.active() and s.get_near_roads().is_empty())
	var store := {}
	for b in s.get_buildings():
		if b["type"] == "lager" and b["state"] == "ferdig":
			store = b
	assert(view.camera.position.distance_to(Vector2(store["x"] + 3, store["y"] + 3)) < 12.0, "Show me gikk ikke til lageret")
	for i in 6:   # en veistubb ved lageret: innen 15 ruter
		s.debug_set_track(int(store["x"]) - 10, int(store["y"]) + i, 3)
	view.road_tool.refresh()
	assert(int(store["id"]) in view.road_tool.near)
	view.camera.position = Vector2(store["x"], store["y"])
	view.camera.zoom = Vector2(12, 12)
	view._update_object_detail()
	await _shot("near_road.png")
	for i in 6:
		s.debug_set_track(int(store["x"]) - 10, int(store["y"]) + i, 0)
	view.road_tool.cancel()
	assert(not view.trade_panel.rows[_good(t, "glass")]["why"].visible and not view.trade_panel.rows[_good(t, "hund")]["why"].visible)
	for g in t["goods"]:
		if g["id"] == "treskeverk":
			assert(int(g["load"]) == 80 and g["heavy"])
	assert(TradeWindow.trip_text({"trip_sleds": 2, "trip_capacity": 170, "trip_days": 4}, "Storvik").contains("2 sleds"))
	await _shot("missing.png")
	view.show_trade(false)
	# Slåmaskinen ligger på bua og kan ikke flyttes: varsel én gang
	var post := int(t["post"])
	s.debug_add_cargo(post, mower, 1, false)
	var warned := 0
	s.debug_set_snow(0.0)
	for i in 5:
		s.step(66)
		for e in s.take_events():
			if String(e["text"]).contains("The mower is at the trading post, but cannot be taken to a store"):
				warned += 1
				print(e["text"])
				assert(String(e["text"]).contains("no horse"))
	assert(warned == 1)
	s.debug_add_cargo(post, _good(t, "korn"), 40, true)
	s.debug_add_cargo(post, _good(t, "stein"), 6, false)
	var pb := _building(s, post)
	assert(String(pb["cargo_missing"]).contains("no horse"))
	view._selected_building = post
	view.refresh_buildings()
	view._update_building_panel()
	print(view.building_text.text)
	assert(view.building_text.text.contains("Cannot be taken to a store yet: no horse") and view.building_text.text.contains("Waits for the next steamship"))
	view.camera.position = Vector2(pb["x"] + 2.0, pb["y"] + 3.0)
	view.camera.zoom = Vector2(40, 40)
	view._update_object_detail()
	await _shot("cargo.png")
	# Med hest og snø kjøres den med slede
	var stall := _make(s, "stall", origin + Vector2i(-6, 12))
	s.debug_add_goods(_good(t, "korn"), 200)
	s.debug_set_drover_days(0)
	s.buy_cow(stall)
	s.step(1)
	assert(int(s.get_overview()["horses"]) >= 1, "ingen hest")
	s.debug_set_snow(60.0)
	assert(s.get_weather()["sled"])
	assert(InfoText.weather_text(s.get_weather()).contains("sled") and InfoText.vehicle_text(s.get_overview()).contains("sleds"))
	var seen := false
	for i in 4000:
		s.debug_set_snow(60.0)
		s.step(4)
		var v := s.get_vehicles()
		var c := s.get_carrying()
		var goods := s.get_carrying_goods()
		for p in v.size():
			if v[p] == 3 and c[p] > 0 and goods[p] == mower and not seen:
				seen = true
				view.draw_pos = PackedVector2Array()
				view.carry_layer.queue_redraw()
				view.camera.position = s.get_positions()[p]
				view.camera.zoom = Vector2(40, 40)
				view.objects.visible = false
				await _shot("sled.png")
				view.objects.visible = true
		if int(s.get_stock_totals()["slamaskin"]) == 1:
			break
	assert(seen and int(s.get_stock_totals()["slamaskin"]) == 1)
	# For dyp snø
	s.debug_set_snow(150.0)
	assert(InfoText.weather_text(s.get_weather()).contains("horses at 50 % speed"))
	s.debug_set_snow(210.0)
	assert(InfoText.weather_text(s.get_weather()).contains("too deep for horses"))
	assert(s.get_dropped().is_empty())
	print("FRAKTTEST OK")
	quit(0)
