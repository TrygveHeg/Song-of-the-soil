extends RefCounted
## Tungt arbeid (kontinentkart, dalkart) i en egen tråd, med et vindu som viser hva som lages og hvor lenge det
## har tatt, så spillet ikke fryser. Arbeidet får ikke røre noder eller annet som hovedtråden bruker samtidig;
## kartet (SotsWorld) leses bare (generate_valley er const), et nytt kart lages i et eget objekt.
## Bruk: var v = await BG_TASK.run(self, func(): return world.generate_valley(x, y), "Lager dalkart")


static func run(host: Node, work: Callable, text: String) -> Variant:
	var layer := CanvasLayer.new()
	layer.layer = 100
	var shade := ColorRect.new()   # demper bildet og tar imot museklikk så lenge
	shade.color = Color(0, 0, 0, 0.35)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_STOP
	layer.add_child(shade)
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	shade.add_child(center)
	var panel := PanelContainer.new()
	center.add_child(panel)
	var label := Label.new()
	label.text = text + " …"
	panel.add_child(label)
	host.add_child(layer)
	var thread := Thread.new()
	thread.start(work)
	var t0 := Time.get_ticks_msec()
	var dots := 0
	while thread.is_alive():
		dots = (dots + 1) % 40
		label.text = "%s %s  %.1f s" % [text, ".".repeat(1 + dots / 10), (Time.get_ticks_msec() - t0) / 1000.0]
		await host.get_tree().process_frame
	var result: Variant = thread.wait_to_finish()
	layer.queue_free()
	return result
