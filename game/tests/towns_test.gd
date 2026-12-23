extends SceneTree
## M62: tettsteder, landeveier og skipsleder på kontinentkartet, panelet, og valg av handelspartner. Headless.
## Kjør: godot --headless --path game --script res://tests/towns_test.gd

const MAP_SCENE := preload("res://scenes/map_view.tscn")
const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var map := MAP_SCENE.instantiate()
	root.add_child(map)
	await process_frame
	var w: SotsWorld = map.world
	var towns: Array = map._town_list
	print("tettsteder: ", towns.size(), " veier: ", map._town_roads.size(), " leder: ", map._town_lanes.size())
	assert(towns.size() >= 10 and not map._town_roads.is_empty() and not map._town_lanes.is_empty())
	var names := {}
	for t in towns:
		names[t["name"]] = true
		assert(MapView_kind(t["kind"]))
	assert(names.size() == towns.size())   # ingen heter det samme
	# Et klikk viser panelet og åpner ingen dal
	map.click_map(map.cell_center(Vector2i(towns[0]["x"], towns[0]["y"])))
	await process_frame
	assert(map.town_panel.visible and map._valley_view == null)
	assert(towns[0]["name"] in map.town_label.text and "Pays well for" in map.town_label.text)
	assert(not map.neighbour_ok(Vector2i(towns[0]["x"], towns[0]["y"])))
	# Handelsvinduet: en dal med forbindelse til flere tettsteder
	var site: Dictionary = {}
	for st in w.get_start_sites():
		site = st
		break
	var v: SotsValley = w.generate_valley(site["x"], site["y"])
	var view := VALLEY_SCENE.instantiate()
	view.setup(v)
	root.add_child(view)
	await process_frame
	var ok := false
	for d in [Vector2i(500, 500), Vector2i(450, 500), Vector2i(550, 500), Vector2i(500, 450), Vector2i(500, 550), Vector2i(400, 400), Vector2i(600, 600)]:
		if view.settle_at(d):
			ok = true
			break
	assert(ok)
	var s: SotsSettlement = view.settlement
	view.show_trade(true)
	await process_frame
	var t: Dictionary = s.get_trade()
	assert(t["partners"].size() > 0)
	print(TradeWindow.head_text(t, 10))
	for p in t["partners"]:
		print("  ", p["name"], ": ", TradeWindow.partner_text(p))
	for sea in [true, false]:
		var r: Dictionary = view.trade_panel.partner_rows[sea]
		assert(r["row"].visible == (r["links"].size() > 0))
		if r["links"].size() > 1:
			var last: int = r["links"].size() - 1
			view.trade_panel.choose_partner(sea, last)
			s.step(1)
			view.trade_panel.refresh()
			assert(r["pick"].selected == last)
	print("TETTSTEDSTEST OK")
	quit(0)


func MapView_kind(k: String) -> bool:
	return k in ["harbour town", "market village", "administrative centre"]
