extends SceneTree
## M51: sykdom i dalvisningen – urtebua i menyen, personvinduet for en syk, blek figur (bit 16),
## varsellinja, oversikten og bygdeboka for farsott. Headless.
## Kjør: godot --headless --path game --script res://tests/sickness_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var view := VALLEY_SCENE.instantiate()
	view.setup(w.generate_valley(135, 240))
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	var ids := {}
	for t in s.get_building_types():
		ids[t["id"]] = t
	assert(ids.has("urtebu") and ids["urtebu"]["healer"])
	assert(BuildCatalog.BUILD_HELP.has("urtebu"))
	var found := false
	for c in BuildCatalog.BUILD_CATEGORIES:
		found = found or "urtebu" in c[1]
	assert(found)
	# En syk person: personvinduet, blek figur og varsellinja
	s.debug_make_sick(0, 2, 9.0, 0.4)
	s.step(1)
	var p: Dictionary = s.get_person(0)
	assert(p["sick"] == "pneumonia" and int(p["sick_days"]) == 9)
	assert(s.get_needs()[0] & 16)
	view.select_person(0)
	await process_frame
	print("person: ", view.person_text.text)
	assert("Sick: pneumonia (day 1 of about 9)" in view.person_text.text)
	assert("1 sick" in view.warnings_text())
	var o: Dictionary = s.get_overview()
	assert(int(o["sick"]) == 1 and not o["epidemic"])
	assert("Sick now: 1" in view.overview_text())
	# Humøret: noen i husstanden er syke
	var reasons: Array = s.get_mood_reasons(0)
	assert("someone at home is sick" in reasons)
	# Bygdeboka skriver farsotten
	var ctx := {"t": VillageBook.templates(), "roster": s.get_roster(), "buildings": s.get_buildings(),
		"types": s.get_building_types(), "goals": s.get_goals(), "place": "a valley"}
	var line := VillageBook.line(ctx, {"kind": 57, "a": 40, "b": 0, "tick": 3000, "year": 1})
	assert(line != "" and "epidemic" in line)
	assert("died of it" in VillageBook.line(ctx, {"kind": 58, "a": 3, "b": 0, "tick": 6000, "year": 1}))
	view.buildings_layer.queue_redraw()
	await process_frame
	print("SYKDOMSTEST OK")
	quit(0)
