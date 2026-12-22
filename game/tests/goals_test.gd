extends SceneTree
## M46: mål og scenarier. Scenariet velger samme startsted hver gang, setter folk, varer og mål, og målene
## overlever lagring og lasting. Headless.
## Kjør: godot --headless --path game --script res://tests/goals_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")
const MAP_SCENE := preload("res://scenes/map_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _idle(map: Node) -> void:
	await process_frame
	while map.busy:
		await process_frame


func _run() -> void:
	# Data: åtte mål, fem scenarier, ekstramålene hører bare til sitt scenario
	var goals := Scenarios.goals()
	assert(goals.size() == 8)
	var scs := Scenarios.scenarios()
	assert(scs.size() == 6 and scs[0]["id"] == "fri")
	var coast := Scenarios.scenario("karrig_nordkyst")
	var coast_goals := Scenarios.goals_for(coast)
	assert(coast_goals.size() == 3 and coast_goals[2]["id"] == "karrig_nordkyst_extra")
	assert(Scenarios.goals_for(Scenarios.scenario("fri")).size() == 8)
	assert(Scenarios.all_goals().size() == 8 + 4)
	for g in Scenarios.all_goals():   # alle typene i målene finnes
		if g.has("type"):
			var found := false
			for b in PeopleData.load_all()["buildings"]:
				found = found or b["id"] == g["type"]
			assert(found)

	# Startstedet: deterministisk og i riktig region
	var w := SotsWorld.new()
	w.generate(42, {})
	var site := Scenarios.find_site(w, coast)
	assert(site.x >= 0 and site == Scenarios.find_site(w, coast))
	assert(w.get_region_names()[int(w.get_value("region", site.x, site.y))] == "North Coast")
	var flood := Scenarios.find_site(w, Scenarios.scenario("flomdalen"))
	var steep := Scenarios.find_site(w, Scenarios.scenario("brattlendt"))
	assert(flood.x >= 0 and steep.x >= 0 and flood != steep)
	assert(w.get_region_names()[int(w.get_value("region", flood.x, flood.y))] == "Lowlands")
	assert(w.get_region_names()[int(w.get_value("region", steep.x, steep.y))] == "Fjordland")
	assert(not Scenarios.picks_site(Scenarios.scenario("etter_uaret")))

	# Kartet åpner scenariets dal straks
	var map := MAP_SCENE.instantiate()
	map.given_world = w
	map.world_seed = 42
	map.scenario = coast
	root.add_child(map)
	await _idle(map)
	await process_frame
	await _idle(map)
	assert(map.scenario_site == site)
	assert(map._valley_view != null and map._valley_view.scenario.get("id", "") == "karrig_nordkyst")
	var vi: Dictionary = map._valley_view.valley.get_info()
	assert(Vector2i(int(vi["cx"]), int(vi["cy"])) == site)
	map.queue_free()
	await process_frame

	# Bosetting med scenario: åtte nybyggere, 40 korn, ingen kyr, scenariets mål
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	view.scenario = coast
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	assert(s.get_alive_count() == 8)
	assert(int(s.get_stock_totals()["korn"]) == 40)
	assert(int(s.get_overview()["cows"]) == 0)
	assert(s.get_scenario_id() == "karrig_nordkyst")
	var got: Array = s.get_goals()
	assert(got.size() == 3 and got[2]["name"] == "Out to sea" and not got[0]["done"])
	view.show_goals(true)
	assert(view.goals_panel.visible and view.goals_panel.text.text.begins_with("0 of 3 goals reached."))
	view.show_goals(false)
	# Lagring og lasting: målene står i lagringen, også navnet på ekstramålet
	var bytes: PackedByteArray = s.save_state()
	var l := SotsSettlement.new()
	assert(l.load_state(view.valley, PeopleData.load_all(), bytes))
	assert(l.get_goals().size() == 3 and l.get_goals()[2]["name"] == "Out to sea" and l.get_scenario_id() == "karrig_nordkyst")
	view.queue_free()
	await process_frame

	# «Etter uåret»: halve lagre og uår det første året
	var lean := VALLEY_SCENE.instantiate()
	lean.setup(w.generate_valley(135, 240))
	lean.scenario = Scenarios.scenario("etter_uaret")
	root.add_child(lean)
	await process_frame
	assert(lean.settle_at(Vector2i(500, 500)))
	assert(int(lean.settlement.get_stock_totals()["korn"]) == 450)
	assert(lean.settlement.get_year()["kind"] == "bad year")
	lean.queue_free()
	await process_frame

	# Fri bygd: alle de åtte målene, ingen ekstramål
	var free := VALLEY_SCENE.instantiate()
	free.setup(w.generate_valley(135, 240))
	root.add_child(free)
	await process_frame
	assert(free.settle_at(Vector2i(500, 500)))
	assert(free.settlement.get_goals().size() == 8 and free.settlement.get_scenario_id() == "")
	free.queue_free()
	await process_frame
	print("MÅLTEST OK")
	quit()
