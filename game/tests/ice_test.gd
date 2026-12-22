extends SceneTree
## M57: vintervei i dalvisningen – is i værlinja og terrengshaderen, isen åpner vei over vannet, slede med snø og hest. Headless.
## Kjør: godot --headless --path game --script res://tests/ice_test.gd

const VALLEY_SCENE := preload("res://scenes/valley_view.tscn")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var w := SotsWorld.new()
	w.generate(42, {})
	var v: SotsValley = w.generate_valley(135, 240)
	var view := VALLEY_SCENE.instantiate()
	view.setup(v)
	root.add_child(view)
	await process_frame
	assert(view.settle_at(Vector2i(500, 500)))
	var s: SotsSettlement = view.settlement
	var wx: Dictionary = s.get_weather()
	assert(wx.has("ice") and not wx["ice"])
	# En innsjørute: ikke gåbar før isen, men får en lav kostnad med trygg is
	s.debug_set_ice(true, 10)
	wx = s.get_weather()
	assert(wx["ice"] and not wx["ice_unsafe"])
	var text: String = InfoText.weather_text(wx)
	print(text)
	assert("safe ice" in text)
	view._update_clock()
	var m := view.terrain.material as ShaderMaterial
	assert(float(m.get_shader_parameter("ice")) == 1.0)
	s.debug_set_ice(true, 0)
	assert("ice unsafe" in InfoText.weather_text(s.get_weather()))
	s.debug_set_ice(false, 0)
	view._update_clock()
	assert(float(m.get_shader_parameter("ice")) == 0.0)
	# Slede: snø og en hest i stallen
	s.debug_set_snow(30.0)
	assert(not s.get_weather()["sled"])
	print("ISTEST OK")
	quit(0)
