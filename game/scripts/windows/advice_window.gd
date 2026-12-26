class_name AdviceWindow
extends SideWindow
## v1.15 (M78): «Advice» (tasten N): det bygda bør gjøre nå, snart og senere, med hvorfor og en knapp. Rådene: advice.gd.

const LEVEL_COLORS := [Color(0.95, 0.42, 0.3), Color(0.95, 0.75, 0.35), Color(0.5, 0.68, 0.45)]

var cards: VBoxContainer
var advice: Array = []        # rådene som gjelder nå
var open_button: Button
var _scroll: ScrollContainer
var _shown := ""              # det som står i vinduet (kortene lages bare på nytt når rådene endres)


static func create(owner_view: Node) -> AdviceWindow:
	var w := AdviceWindow.new()
	var box := w.make_box(owner_view, 520.0, "Advice: what the settlement should do now")
	w._scroll = ScrollContainer.new()
	w._scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(w._scroll)
	w.cards = VBoxContainer.new()
	w.cards.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	w.cards.add_theme_constant_override("separation", 6)
	w._scroll.add_child(w.cards)
	w.cards.minimum_size_changed.connect(func(): w._fit.call_deferred())
	w.add_close(box)
	return w


## Så høyt som rådene, men aldri høyere enn at «Close» er på skjermen
func _fit() -> void:
	if not is_inside_tree():
		return
	_scroll.custom_minimum_size.y = minf(cards.get_combined_minimum_size().y, get_viewport_rect().size.y - 260.0)
	size.y = 0.0


## Regner ut rådene på nytt; knappen viser alltid hvor mange som haster
func refresh() -> void:
	if settlement() == null:
		return
	advice = Advice.list(Advice.state(view)) if view.foreign == "" else []
	_update_button()
	if not visible or _shown == str(advice):
		return
	_shown = str(advice)
	for c in cards.get_children():
		cards.remove_child(c)
		c.queue_free()
	if advice.is_empty() or int(advice[0]["level"]) != Advice.NOW:
		var calm := wrap_label()
		calm.text = "Nothing is urgent now."
		cards.add_child(calm)
	var level := -1
	for r in advice:
		if int(r["level"]) != level:
			level = int(r["level"])
			var h := Label.new()
			h.theme_type_variation = &"SectionLabel"
			h.text = Advice.LEVEL_TEXT[level]
			cards.add_child(h)
		cards.add_child(_card(r))


func _card(r: Dictionary) -> PanelContainer:
	var card := PanelContainer.new()
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0, 0, 0, 0.25)
	style.border_color = LEVEL_COLORS[int(r["level"])]
	style.border_width_left = 4
	style.set_corner_radius_all(3)
	style.set_content_margin_all(8.0)
	style.content_margin_left = 12.0
	card.add_theme_stylebox_override("panel", style)
	var box := VBoxContainer.new()
	card.add_child(box)
	var title := wrap_label(17)
	title.text = r["title"]
	title.add_theme_color_override("font_color", Color(1.0, 0.86, 0.5))
	box.add_child(title)
	for k in ["why", "do"]:
		if r[k] != "":
			var l := wrap_label()
			l.text = r[k]
			if k == "do":
				l.add_theme_color_override("font_color", Color(0.8, 0.92, 0.7))
			box.add_child(l)
	var row := HFlowContainer.new()
	if r.has("pos") and r["pos"].x >= 0.0:
		_button(row, "Show me", func(): view.look_at_place(r["pos"], int(r.get("building", -1))))
	if r.has("build"):
		_button(row, "Build: " + String(view.planner.types[r["build"]]["name"]), func(): view.build_from_advice(r["build"]))
	if r.has("open"):
		_button(row, MessageHelp.OPEN_TEXT[r["open"]], func(): view.open_window(r["open"]))
	if row.get_child_count() > 0:
		box.add_child(row)
	return card


func _button(row: Container, text: String, action: Callable) -> void:
	var b := Button.new()
	b.text = text
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(action)
	row.add_child(b)


## «Advice (2)» i gult når noe haster, så spilleren ser det uten å åpne vinduet
func _update_button() -> void:
	if open_button == null:
		return
	var urgent := advice.filter(func(r): return r["level"] == Advice.NOW).size()
	open_button.text = "Advice (%d)" % urgent if urgent > 0 else "Advice"
	open_button.modulate = Color(1.0, 0.82, 0.45) if urgent > 0 else Color.WHITE
