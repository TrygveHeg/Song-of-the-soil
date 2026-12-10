extends RefCounted
## Flyttbare vinduer: et panel kan dras med venstre museknapp hvor som helst der det ikke er en knapp,
## liste eller annen kontroll som tar musa selv. Panelet holdes innenfor skjermen.
## Bruk: const UiDrag := preload("res://scripts/ui_drag.gd"); UiDrag.make_draggable(panel)

const KEEP_VISIBLE := 60.0   # så mye av panelet (piksler) som alltid er synlig


static func make_draggable(panel: Control) -> void:
	panel.mouse_filter = Control.MOUSE_FILTER_STOP
	panel.mouse_default_cursor_shape = Control.CURSOR_MOVE
	var state := {"drag": false}
	panel.gui_input.connect(func(e: InputEvent):
		if e is InputEventMouseButton and e.button_index == MOUSE_BUTTON_LEFT:
			state["drag"] = e.pressed
			if e.pressed:
				panel.move_to_front()   # det man drar i, legger seg øverst
			panel.accept_event()
		elif e is InputEventMouseMotion and state["drag"]:
			move_by(panel, e.relative)
			panel.accept_event())


## Flytter panelet, men aldri så langt at det forsvinner ut av skjermen
static func move_by(panel: Control, delta: Vector2) -> void:
	var vs := panel.get_viewport_rect().size
	var p := panel.position + delta
	var lo := KEEP_VISIBLE - panel.size.x
	p.x = clampf(p.x, lo, maxf(lo, vs.x - KEEP_VISIBLE))
	p.y = clampf(p.y, 0.0, maxf(0.0, vs.y - 30.0))
	panel.position = p
