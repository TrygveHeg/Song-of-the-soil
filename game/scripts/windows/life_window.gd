class_name LifeWindow
extends SideWindow
## Livshistorien til én person (også døde og utflyttede), eller lista over de gravlagte på en gravplass:
## én knapp per grav (nyeste først, med bleknet portrett) som åpner livshistorien.

## Omtrentlig vekt per enhet (kg), for «tonn båret»
const GOOD_KG := {"tommer": 150, "ved": 20, "korn": 25, "stein": 60, "hoy": 30, "ost": 5, "gras": 25, "fisk": 4,
	"mel": 25, "bord": 15, "myrmalm": 40, "jern": 10, "kjott": 10, "lin": 8, "klaer": 3, "ull": 5, "skinn": 5, "poteter": 25, "torrfisk": 2, "kull": 8, "tjaere": 30, "hund": 20}
const GOOD_TITLES := {"tommer": "logs of timber", "ved": "armfuls of firewood", "korn": "sacks of grain", "stein": "stones",
	"hoy": "loads of hay", "ost": "cheeses", "gras": "loads of grass", "fisk": "fish", "mel": "sacks of flour", "bord": "planks",
	"myrmalm": "baskets of bog ore", "jern": "iron", "kjott": "meat", "lin": "flax", "klaer": "clothes", "ull": "wool", "skinn": "hides", "poteter": "sacks of potatoes", "torrfisk": "stockfish", "kull": "baskets of charcoal", "tjaere": "barrels of tar", "hund": "dogs"}

var person := -1              # den som vises (-1 = lista over graver)
var box: VBoxContainer        # innholdet (rullbart)
var _title: Label


static func create(owner_view: Node) -> LifeWindow:
	var w := LifeWindow.new()
	var outer := w.make_box(owner_view, 560.0, "")
	w.custom_minimum_size = Vector2(0, 560)
	w._title = Label.new()
	outer.add_child(w._title)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	outer.add_child(scroll)
	w.box = VBoxContainer.new()
	w.box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(w.box)
	w.add_close(outer)
	return w


func _open_empty(title: String) -> void:
	view._side_opened(self)
	visible = true
	for c in box.get_children():
		box.remove_child(c)
		c.queue_free()
	_title.text = title


func show_life(id: int) -> void:
	var s := settlement()
	if s == null or id < 0:
		return
	person = id
	_open_empty("Life story – %s" % s.get_person(id)["name"])
	var label := wrap_label()
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	label.text = life_text(s.get_life(id), float(view.valley.get_info()["tile_m"]))
	box.add_child(label)


## Teksten i livshistorien: arbeid, båret (med omtrentlig vekt), bygging, strekning og hendelser
static func life_text(life: Dictionary, tile_m: float) -> String:
	var out: Array[String] = []
	var work: Array = life.get("work", [])
	out.append("Work:")
	if work.is_empty():
		out.append("  nothing yet")
	for w in work:
		out.append("  %s: %d" % [w["text"], w["n"]])
	var hours := float(life.get("build_hours", 0.0))
	if hours >= 1.0:
		out.append("  Building work: %d hours" % roundi(hours))
	out.append("  Walked: %.1f km" % (float(life.get("walked_tiles", 0.0)) * tile_m / 1000.0))
	var carried: Dictionary = life.get("carried", {})
	if not carried.is_empty():
		out.append("")
		out.append("Carried:")
		var kg := 0.0
		for key in carried:
			out.append("  %d %s" % [carried[key], GOOD_TITLES.get(key, key)])
			kg += float(carried[key]) * float(GOOD_KG.get(key, 10))
		out.append("  In all about %s" % ("%.1f tonnes" % (kg / 1000.0) if kg >= 1000.0 else "%d kg" % roundi(kg)))
	out.append("")
	out.append("Events:")
	for e in life.get("events", []):
		out.append("  %s: %s" % [e["date"], e["text"]])
	return "\n".join(out)


## Gravplassen: én knapp per gravlagt (nyeste først) som åpner livshistorien
func show_graves(building_id: int) -> void:
	var s := settlement()
	if s == null or building_id < 0:
		return
	var b: Dictionary = s.get_buildings()[building_id]
	person = -1
	var graves: Array = b.get("graves", [])
	_open_empty("The buried (%d)" % graves.size())
	for i in range(graves.size() - 1, -1, -1):
		var g: Dictionary = graves[i]
		var btn := Button.new()
		btn.text = "† %s, %d years, %s" % [g["name"], g["age"], g["cause"]]
		btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
		btn.focus_mode = Control.FOCUS_NONE
		var pid: int = g["id"]
		btn.custom_minimum_size.y = PortraitPanel.SMALL.y + 10   # M58: bleknet portrett
		btn.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
		for c in ["icon_normal_color", "icon_hover_color", "icon_pressed_color"]:
			btn.add_theme_color_override(c, Color(0.85, 0.85, 0.9, 0.6))
		view.portraits.show_in(btn, &"icon", s.get_look(pid), PortraitPanel.SMALL)
		btn.pressed.connect(func(): show_life(pid))
		box.add_child(btn)
