class_name PriorityWindow
extends SideWindow
## M24: arbeidsprioriteter (tasten P) – én rad per slag fellesarbeid, fire knapper (den valgte er trykket inn)

const PRIORITY_NAMES := ["Off", "Low", "Normal", "High"]

var buttons: Array = []    # per slag: [Av, Lav, Vanlig, Høy]
var _grid: GridContainer


static func create(owner_view: Node) -> PriorityWindow:
	var w := PriorityWindow.new()
	var box := w.make_box(owner_view, 600.0, "Priorities for shared work")
	var help := wrap_label(13)
	help.text = "High: people with a fixed job help too. Off: not done."
	box.add_child(help)
	w._grid = GridContainer.new()
	w._grid.columns = 5
	box.add_child(w._grid)
	w.add_close(box)
	return w


func refresh() -> void:
	var s := settlement()
	if buttons.is_empty():
		for w in s.get_work_priorities():
			var name_label := Label.new()
			name_label.text = w["name"]
			name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			_grid.add_child(name_label)
			var row: Array = []
			for p in 4:
				var b := Button.new()
				b.text = PRIORITY_NAMES[p]
				b.toggle_mode = true
				b.focus_mode = Control.FOCUS_NONE
				b.add_theme_color_override("font_pressed_color", Color(1.0, 0.86, 0.35))
				var kind: int = w["id"]
				b.pressed.connect(func(): set_work_priority(kind, p))
				_grid.add_child(b)
				row.append(b)
			buttons.append(row)
	for w in s.get_work_priorities():
		show_choice(buttons[int(w["id"])], int(w["priority"]))


## Setter prioriteten (kommando, utføres neste tick) og viser valget straks
func set_work_priority(kind: int, priority: int) -> void:
	if settlement() == null:
		return
	settlement().set_work_priority(kind, priority)
	if kind < buttons.size():
		show_choice(buttons[kind], priority)
