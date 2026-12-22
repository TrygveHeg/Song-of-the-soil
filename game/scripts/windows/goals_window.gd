class_name GoalsWindow
extends SideWindow
## M46: målene med hake og framdrift (tasten O)

var text: Label


static func create(owner_view: Node) -> GoalsWindow:
	var w := GoalsWindow.new()
	var box := w.make_box(owner_view, 460.0, "Goals")
	w.text = wrap_label()
	w.text.custom_minimum_size = Vector2(420, 0)
	box.add_child(w.text)
	w.add_close(box)
	return w


func refresh() -> void:
	text.text = Scenarios.goals_text(settlement().get_goals(), 24000)
