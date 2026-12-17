extends SceneTree
## M53: ferdigheter i dalvisningen – seks nivåer i personvinduet, grunnleggerne får nivåer etter første dag. Headless.
## Kjør: godot --headless --path game --script res://tests/skills_test.gd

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
	s.step(70)   # en dag: grunnleggerne får nivåene sine
	var any := false
	var adult := -1
	for i in s.get_person_count():
		var p: Dictionary = s.get_person(i)
		var sk: PackedInt32Array = p["skills"]
		assert(sk.size() == 6)
		for v in sk:
			assert(v >= 0 and v <= 100)
			any = any or v > 0
		if adult < 0 and int(p["age"]) >= 20:
			adult = i
	assert(any and adult >= 0)
	view.select_person(adult)
	await process_frame
	print(view.person_text.text)
	assert("Skills: Wood " in view.person_text.text and "Stock " in view.person_text.text)
	print("FERDIGHETSTEST OK")
	quit(0)
