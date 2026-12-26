class_name LogWindow
extends SideWindow
## Meldingene (tasten H): hvor mange bygda har mistet, og alt som har hendt, nyeste først. Lagres med bygda (v1.15).
## M58: portretter av dem det gjelder. v1.15 (M78): meldingene kan filtreres, og et klikk viser hva meldingen
## betyr og hva spilleren kan gjøre, med knapper til stedet, bygget og vinduet det gjelder.
## Hendelsene ligger i view.event_log; valley_view samler dem inn (_collect_events). Forklaringene: message_help.gd.

const LOG_FACES := 200   # så mange meldinger vises om gangen

var rows: VBoxContainer
var filter_pick: OptionButton
var chosen := {}               # meldingen som er forklart nå ({} = ingen)
var detail: PanelContainer
var detail_title: Label
var detail_text: VBoxContainer
var detail_buttons: HFlowContainer
var older: Button
var _head: Label
var _scroll: ScrollContainer
var _detail_scroll: ScrollContainer
var _limit := LOG_FACES


static func create(owner_view: Node) -> LogWindow:
	var w := LogWindow.new()
	var box := w.make_box(owner_view, 620.0, "Events: everything that has happened")
	w.custom_minimum_size = Vector2(0, 640)
	var top := HBoxContainer.new()
	box.add_child(top)
	var hint := wrap_label(13)
	hint.text = "Click a message to see what it means and what you can do."
	hint.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hint.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	top.add_child(hint)
	w.filter_pick = OptionButton.new()
	w.filter_pick.focus_mode = Control.FOCUS_NONE
	for c in MessageHelp.CATEGORIES:
		w.filter_pick.add_item(c[1])
	w.filter_pick.item_selected.connect(func(_i: int):
		w._limit = LOG_FACES
		w._scroll.scroll_vertical = 0
		w.refresh())
	top.add_child(w.filter_pick)
	w._scroll = ScrollContainer.new()
	w._scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	w._scroll.custom_minimum_size = Vector2(0, 220)
	w._scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(w._scroll)
	var all := VBoxContainer.new()
	all.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	w._scroll.add_child(all)
	w._head = wrap_label()
	w._head.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	all.add_child(w._head)
	w.rows = VBoxContainer.new()
	all.add_child(w.rows)
	w.older = Button.new()
	w.older.text = "Show older messages"
	w.older.focus_mode = Control.FOCUS_NONE
	w.older.pressed.connect(func():
		w._limit += LOG_FACES
		w.refresh())
	all.add_child(w.older)
	w._make_detail(box)
	w.add_close(box)
	return w


func _make_detail(box: VBoxContainer) -> void:
	detail = PanelContainer.new()
	detail.visible = false
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.0, 0.0, 0.0, 0.28)
	style.set_corner_radius_all(4)
	style.set_content_margin_all(10.0)
	detail.add_theme_stylebox_override("panel", style)
	box.add_child(detail)
	var d := VBoxContainer.new()
	detail.add_child(d)
	detail_title = wrap_label(16)
	d.add_child(detail_title)
	_detail_scroll = ScrollContainer.new()
	_detail_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	d.add_child(_detail_scroll)
	detail_text = VBoxContainer.new()
	detail_text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_detail_scroll.add_child(detail_text)
	detail_text.minimum_size_changed.connect(func(): _fit.call_deferred())
	detail_buttons = HFlowContainer.new()
	d.add_child(detail_buttons)


## Forklaringen er så høy som teksten, men «Close» skal alltid være på skjermen
func _fit() -> void:
	if not is_inside_tree():
		return
	_detail_scroll.custom_minimum_size.y = minf(detail_text.get_combined_minimum_size().y, get_viewport_rect().size.y - 560.0)
	size.y = 0.0


## «Bygda har mistet 34: 20 av kulde, …» og hendelsene, nyeste først
func log_text() -> String:
	if settlement() == null:
		return ""
	var events: Array = view.event_log
	var lines: Array[String] = []
	for k in range(events.size() - 1, -1, -1):
		lines.append("%s – %s" % [events[k]["date"], events[k]["text"]])
	return log_head() + "\n\n" + ("No events yet." if lines.is_empty() else "\n".join(lines))


## Første linje i loggen: hvor mange bygda har mistet, og av hva
func log_head() -> String:
	var s := settlement()
	var causes := {}
	var gone := 0
	for i in s.get_person_count():
		var p := s.get_person(i)
		if not p["dead"]:
			continue
		var c: String = "missing" if p.get("missing", false) else p["death_cause"]
		causes[c] = causes.get(c, 0) + 1
		gone += 1
	if gone == 0:
		return "No one has died or moved away yet."
	var parts: Array[String] = []
	for c in ["cold", "hunger", "hunger and cold", "old age", "avalanche", "landslide", "rockfall", "fire", "sickness", "drowning", "missing", "moved away"]:
		if causes.has(c):
			parts.append(("%d " + c if c in ["moved away", "missing"] else "%d of " + c) % causes[c])
	return "Gone from the settlement: %d (%s)" % [gone, ", ".join(parts)]


## Meldingene filteret slipper gjennom, nyeste først
func shown() -> Array:
	var want: String = MessageHelp.CATEGORIES[filter_pick.selected][0]
	var out: Array = []
	var events: Array = view.event_log
	for k in range(events.size() - 1, -1, -1):
		if MessageHelp.matches(events[k], want):
			out.append(events[k])
	return out


func refresh() -> void:
	_head.text = log_head()
	for c in rows.get_children():
		rows.remove_child(c)
		c.queue_free()
	var events := shown()
	for k in mini(events.size(), _limit):
		rows.add_child(_make_row(events[k]))
	if events.is_empty() and not view.event_log.is_empty():
		var none := wrap_label()
		none.text = "No messages of this kind yet."
		rows.add_child(none)
	older.visible = events.size() > _limit
	if not chosen.is_empty() and not view.event_log.any(func(e): return is_same(e, chosen)):
		chosen = {}   # en annen bygd, eller for gammel
	_fill_detail()


func _make_row(e: Dictionary) -> HBoxContainer:
	var row := HBoxContainer.new()
	for f in e["faces"]:
		row.add_child(face_button(f))
	var text := wrap_label()
	text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	text.text = "%s – %s" % [e["date"], e["text"]]
	text.add_theme_color_override("font_color", MessageHelp.TONE_COLORS[MessageHelp.tone(e)])
	text.mouse_filter = Control.MOUSE_FILTER_STOP
	text.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND
	text.mouse_entered.connect(func(): text.self_modulate = Color(1.25, 1.25, 1.25))
	text.mouse_exited.connect(func(): text.self_modulate = Color.WHITE)
	text.gui_input.connect(func(ev: InputEvent):
		if ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT:
			choose({} if is_same(e, chosen) else e))
	row.add_child(text)
	row.set_meta(&"entry", e)
	_mark(row)
	return row


func _mark(row: Node) -> void:
	if not row.has_meta(&"entry"):
		return
	var text: Label = row.get_child(row.get_child_count() - 1)
	if is_same(row.get_meta(&"entry"), chosen):
		var s := StyleBoxFlat.new()
		s.bg_color = Color(1.0, 0.84, 0.45, 0.18)
		text.add_theme_stylebox_override("normal", s)
	else:
		text.remove_theme_stylebox_override("normal")


## Velger en melding og viser forklaringen nederst i vinduet ({} = lukk forklaringen)
func choose(e: Dictionary) -> void:
	chosen = e
	for r in rows.get_children():
		_mark(r)
	_fill_detail()


## Åpner vinduet med en bestemt melding forklart (fra meldingene øverst på skjermen)
func open_at(e: Dictionary) -> void:
	filter_pick.select(0)
	chosen = e
	set_open(true)
	_scroll.scroll_vertical = 0


func _fill_detail() -> void:
	detail.visible = not chosen.is_empty()
	for box in [detail_text, detail_buttons]:
		for c in box.get_children():
			box.remove_child(c)
			c.queue_free()
	if chosen.is_empty():
		return
	detail_title.text = chosen["text"]
	detail_title.add_theme_color_override("font_color", MessageHelp.TONE_COLORS[MessageHelp.tone(chosen)])
	for part in MessageHelp.sections(chosen, settlement()):
		var h := wrap_label()
		h.theme_type_variation = &"SectionLabel"
		h.text = part[0]
		detail_text.add_child(h)
		var l := wrap_label()
		l.text = part[1]
		detail_text.add_child(l)
	var m := MessageHelp.about(chosen)
	if chosen.has("pos"):
		_action("Show me the place", func(): view.look_at_place(chosen["pos"], int(chosen.get("building", -1))))
	if m.has("build") and view.foreign == "" and settlement().is_type_available(m["build"]):
		_action("Build: " + String(view.planner.types[m["build"]]["name"]), func(): view.build_from_advice(m["build"]))
	var open: String = m.get("open", "")
	if MessageHelp.OPEN_TEXT.has(open):
		_action(MessageHelp.OPEN_TEXT[open], func(): view.open_window(open))


func _action(text: String, action: Callable) -> void:
	var b := Button.new()
	b.text = text
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(action)
	detail_buttons.add_child(b)


## M58: lite portrett fra en hendelse; klikk velger personen (også under varsellinja)
func face_button(look: Dictionary) -> Button:
	var b := PortraitPanel.face_button(view.portraits, look, look["name"])
	var id: int = look["id"]
	b.pressed.connect(func(): view.select_person(id))
	return b
