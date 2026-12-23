class_name LogWindow
extends SideWindow
## Hendelsesloggen (tasten H): hvor mange bygda har mistet, og hendelsene siden bygda ble åpnet, nyeste først.
## M58: de nyeste LOG_FACES hendelsene vises som rader med portretter av dem det gjelder, resten som tekst.
## Hendelsene ligger i view.event_log ({date, text, faces}); valley_view samler dem inn (_collect_events).

const LOG_FACES := 200

var rows: VBoxContainer
var _head: Label
var _old: Label


static func create(owner_view: Node) -> LogWindow:
	var w := LogWindow.new()
	var box := w.make_box(owner_view, 560.0, "Events (since the settlement was opened)")
	w.custom_minimum_size = Vector2(0, 520)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	var list := VBoxContainer.new()
	list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	w._head = wrap_label()
	w._head.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	list.add_child(w._head)
	w.rows = VBoxContainer.new()
	list.add_child(w.rows)
	w._old = wrap_label()
	list.add_child(w._old)
	w.add_close(box)
	return w


## «Bygda har mistet 34: 20 av kulde, …» og hendelsene, nyeste først
func log_text() -> String:
	if settlement() == null:
		return ""
	return log_head() + "\n\n" + _lines(view.event_log.size())


## Hendelsene fra nummer `from` − 1 og bakover
func _lines(from: int) -> String:
	var events: Array = view.event_log
	if events.is_empty():
		return "No events yet."
	var lines: Array[String] = []
	for k in range(from - 1, -1, -1):
		lines.append("%s – %s" % [events[k]["date"], events[k]["text"]])
	return "\n".join(lines)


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


## M58: fyller loggen – de nyeste som rader, med portretter av dem det gjelder
func refresh() -> void:
	var events: Array = view.event_log
	_head.text = log_head()
	for c in rows.get_children():
		rows.remove_child(c)
		c.queue_free()
	var first := maxi(0, events.size() - LOG_FACES)
	for k in range(events.size() - 1, first - 1, -1):
		var e: Dictionary = events[k]
		var row := HBoxContainer.new()
		for f in e["faces"]:
			row.add_child(face_button(f))
		var text := wrap_label()
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		text.text = "%s – %s" % [e["date"], e["text"]]
		row.add_child(text)
		rows.add_child(row)
	_old.text = _lines(first) if first > 0 or events.is_empty() else ""


## M58: lite portrett fra en hendelse; klikk velger personen (også under varsellinja)
func face_button(look: Dictionary) -> Button:
	var b := PortraitPanel.face_button(view.portraits, look, look["name"])
	var id: int = look["id"]
	b.pressed.connect(func(): view.select_person(id))
	return b
