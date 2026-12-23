class_name GoalsWindow
extends SideWindow
## M46: målene med hake og framdrift (tasten O)

## M67: hva hvert trinn gir
const RANK_GIVES := [
	"",
	"Towns send orders to your trading post, and more families want to move in.",
	"You can build an inn, where travellers pay for food and lodging.",
	"People come to church from farther away.",
	"An autumn fair is held every year, with better prices for what you sell.",
]

var text: Label
var rank_text: Label


static func create(owner_view: Node) -> GoalsWindow:
	var w := GoalsWindow.new()
	var box := w.make_box(owner_view, 560.0, "Goals")
	var scroll := ScrollContainer.new()   # lista er lengre enn skjermen på små skjermer
	scroll.custom_minimum_size = Vector2(0, 560)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	var list := VBoxContainer.new()
	list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	w.rank_text = wrap_label()
	list.add_child(w.rank_text)
	list.add_child(HSeparator.new())
	w.text = wrap_label()
	list.add_child(w.text)
	w.add_close(box)
	return w


## M67: trinnet bygda er på, og hva som skal til for det neste
static func stage_text(r: Dictionary) -> String:
	var k := int(r["rank"])
	var lines: Array[String] = ["Your settlement: %s" % r["name"]]
	if k > 0:
		lines.append(RANK_GIVES[k])
	if r["next"] == "":
		return "\n".join(lines)
	lines.append("")
	lines.append("Next: %s" % r["next"])
	for n in r["needs"]:
		var mark := "[x]" if int(n["have"]) >= int(n["need"]) else "[ ]"
		var count := "" if int(n["need"]) == 1 else ": %d of %d" % [int(n["have"]), int(n["need"])]
		lines.append("  %s %s%s" % [mark, n["what"], count])
	lines.append("Then: " + RANK_GIVES[k + 1])
	return "\n".join(lines)


func refresh() -> void:
	rank_text.text = stage_text(settlement().get_rank())
	text.text = Scenarios.goals_text(settlement().get_goals(), 24000)
