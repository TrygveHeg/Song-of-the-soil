class_name EndingWindow
extends PanelContainer
## M59: ettermælet. Vises når slutten spilleren valgte kommer (eller bygda er borte), og fra pausemenyen («End here»).
## Hvordan det endte, tallene for bygda, poengene, katastrofen, de viktigste hendelsene og portretter av de første
## og de siste. «Keep playing» når noen lever; da kommer ikke siden igjen for samme slutt.

const TITLES := {
	"extinct": "The valley lies empty",
	"abandoned": "The valley was abandoned",
	"goals": "All the goals are reached",
	"line": "The founders' line has ended",
	"years": "Fifty years have passed",
	"closed": "The book is closed",
	"leaving": "The family moves on",
}
const SUBTITLES := {
	"extinct": "Everyone in the settlement has died.",
	"abandoned": "The last of them packed what they had and left the valley.",
	"goals": "The settlement has done all it set out to do.",
	"line": "No one of the founders' blood lives in the valley any more. Others live on in the houses they built.",
	"years": "Half a century has gone by since the first settlers came.",
	"closed": "This is how the settlement stands today.",
	"leaving": "This chapter ends here. A headman takes over the settlement, and the family goes on somewhere else.",
}
const FAMILY_GONE := " No one of the family is left anywhere in the land. This is the last page."
const FACE := Vector2i(96, 120)
## Hendelsesslagene som regnes som de viktigste (krøniken)
const HIGHLIGHTS := [68, 95, 49, 52, 57, 16, 17, 18, 36, 37, 38, 40, 33, 39]

var view: ValleyView
var state := ""
var title: Label
var subtitle: Label
var facts: GridContainer
var highlights: Label
var first_row: HBoxContainer
var last_row: HBoxContainer
var last_title: Label
var keep_button: Button
var family_button: Button          # M77: «Carry the family on»
var family_box: VBoxContainer      # valgene
var family_dialog: ConfirmationDialog
var _family_choice := {}
var book_button: Button
var close_button: Button


static func create(owner_view: ValleyView) -> EndingWindow:
	var w := EndingWindow.new()
	w.view = owner_view
	w.name = "GameOver"   # testene og eldre kode kjenner vinduet som UI/GameOver
	w.visible = false
	w.set_anchors_preset(Control.PRESET_CENTER)
	w.grow_horizontal = Control.GROW_DIRECTION_BOTH
	w.grow_vertical = Control.GROW_DIRECTION_BOTH
	w.custom_minimum_size = Vector2(760, 0)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 8)
	w.add_child(box)
	w.title = Label.new()
	w.title.add_theme_font_size_override("font_size", 30)
	w.title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(w.title)
	w.subtitle = Label.new()
	w.subtitle.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	w.subtitle.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(w.subtitle)
	box.add_child(HSeparator.new())
	var mid := HBoxContainer.new()
	mid.add_theme_constant_override("separation", 18)
	box.add_child(mid)
	w.facts = GridContainer.new()
	w.facts.columns = 2
	w.facts.add_theme_constant_override("h_separation", 14)
	w.facts.custom_minimum_size = Vector2(330, 0)
	mid.add_child(w.facts)
	var faces := VBoxContainer.new()
	mid.add_child(faces)
	var ft := Label.new()
	ft.text = "The first"
	faces.add_child(ft)
	w.first_row = HBoxContainer.new()
	faces.add_child(w.first_row)
	w.last_title = Label.new()
	faces.add_child(w.last_title)
	w.last_row = HBoxContainer.new()
	faces.add_child(w.last_row)
	box.add_child(HSeparator.new())
	var ht := Label.new()
	ht.text = "Remembered"
	box.add_child(ht)
	w.highlights = Label.new()
	w.highlights.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	w.highlights.add_theme_font_size_override("font_size", 13)
	var scroll := ScrollContainer.new()   # M77: siden skal få plass på skjermen også med valgene for slekta
	scroll.custom_minimum_size = Vector2(0, 110)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	w.highlights.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(w.highlights)
	box.add_child(scroll)
	w.family_box = VBoxContainer.new()   # M77
	w.family_box.visible = false
	box.add_child(w.family_box)
	w.family_dialog = ConfirmationDialog.new()
	w.family_dialog.title = "Carry the family on?"
	w.family_dialog.ok_button_text = "Move on"
	w.family_dialog.cancel_button_text = "Cancel"
	w.family_dialog.dialog_autowrap = true
	w.family_dialog.min_size = Vector2i(460, 0)
	w.family_dialog.dialog_text = "A headman takes over this settlement for good. You can visit it and trade with it, but not give orders here again."
	w.family_dialog.confirmed.connect(func(): w.carry_on(w._family_choice))
	w.add_child(w.family_dialog)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 12)
	box.add_child(row)
	w.keep_button = Button.new()
	w.keep_button.name = "Keep"
	w.keep_button.text = "Keep playing"
	w.keep_button.pressed.connect(w.keep_playing)
	row.add_child(w.keep_button)
	w.family_button = Button.new()
	w.family_button.name = "CarryOn"
	w.family_button.text = "Carry the family on"
	w.family_button.tooltip_text = "Begin a new chapter with the same family in another place"
	w.family_button.pressed.connect(func(): w.show_choices(not w.family_box.visible))
	row.add_child(w.family_button)
	w.book_button = Button.new()
	w.book_button.text = "Read the village book"
	w.book_button.pressed.connect(func():
		w.visible = false
		owner_view.show_book(true))
	row.add_child(w.book_button)
	w.close_button = Button.new()
	w.close_button.name = "Back"
	w.close_button.text = "Close the book"
	w.close_button.tooltip_text = "Back to the continent"
	w.close_button.pressed.connect(func(): owner_view.confirm_leave(func(): owner_view.closed.emit()))
	row.add_child(w.close_button)
	return w


## Viser siden for en slutt (state fra get_ending, eller "closed" fra pausemenyen)
func open(new_state: String) -> void:
	state = new_state
	var s := view.settlement
	if s == null:
		return
	title.text = TITLES.get(state, "The end")
	subtitle.text = SUBTITLES.get(state, "")
	var alive := s.get_alive_count()
	keep_button.visible = alive > 0
	keep_button.text = "Back to the game" if state in ["closed", "leaving"] else "Keep playing"
	_fill_family()
	_fill_facts(s.get_legacy())
	highlights.text = highlights_text(s)
	_fill_faces(s)
	visible = true


func keep_playing() -> void:
	if not state in ["closed", "leaving"] and view.settlement != null:
		view.settlement.keep_playing()
	visible = false
	view.set_speed(1)


## M77: valgene for slekta. Siden fra pausemenyen («End here») viser dem bare når slekta kan bryte opp uten en slutt
func _fill_family() -> void:
	for c in family_box.get_children():
		family_box.remove_child(c)
		c.queue_free()
	var options: Array = view.family_options() if state != "closed" or view.family_may_leave() else []
	for o in options:
		var b := Button.new()
		b.text = o["text"]
		b.focus_mode = Control.FOCUS_NONE
		b.pressed.connect(_choose.bind(o))
		family_box.add_child(b)
	family_button.visible = not options.is_empty()
	show_choices(state == "leaving")
	if state in ["extinct", "abandoned", "line"] and view.family_host != null and view.family_host.family_living() == 0:
		subtitle.text += FAMILY_GONE


func show_choices(on: bool) -> void:
	family_box.visible = on and family_box.get_child_count() > 0


## En ny dal velges på kartet, og spørsmålet kommer der; ellers spør vi her
func _choose(option: Dictionary) -> void:
	if option["kind"] == "valley":
		carry_on(option)
		return
	_family_choice = option
	family_dialog.popup_centered()


func carry_on(option: Dictionary) -> void:
	var why := "leaving" if state == "closed" else state
	visible = false
	view.family_host.carry_on(view, option, why)


func _fill_facts(l: Dictionary) -> void:
	for c in facts.get_children():
		c.queue_free()
	var rows := fact_rows(l)
	var story: FamilyStory = view.family_host.family if view.family_host != null else null   # M77
	if story != null and not story.chapters.is_empty() and view.family_host.main_village() == view:
		rows.append(["The whole family", "%d points in %d chapters" % [story.points() + int(l["score"]), story.chapters.size() + 1]])
	for row in rows:
		var k := Label.new()
		k.text = row[0]
		k.modulate = Color(1, 1, 1, 0.75)
		facts.add_child(k)
		var v := Label.new()
		v.text = row[1]
		facts.add_child(v)


## Radene [navn, verdi] i tallene (ren funksjon, brukt av testene)
static func fact_rows(l: Dictionary) -> Array:
	var rows := []
	var years := int(l.get("years", 0))
	rows.append(["Years", "%d" % years])
	rows.append(["Living now", "%d" % int(l.get("alive", 0))])
	rows.append(["Most people at once", "%d" % int(l.get("peak", 0))])
	rows.append(["Born in the valley", "%d" % int(l.get("born", 0))])
	rows.append(["Died", "%d" % int(l.get("died", 0))])
	rows.append(["Moved away", "%d" % int(l.get("moved_away", 0))])
	rows.append(["Generations", "%d" % int(l.get("generations", 0))])
	rows.append(["Farms with names", "%d" % int(l.get("farms", 0))])
	rows.append(["Goals reached", "%d of %d" % [int(l.get("goals_done", 0)), int(l.get("goals_total", 0))]])
	rows.append(["Of the founders' blood", "%d living" % int(l.get("line_alive", 0))])
	var dis := String(l.get("disaster", ""))
	if dis != "":
		var how := "came through it" if l.get("disaster_survived", false) else "still in its shadow"
		if int(l.get("alive", 0)) == 0:
			how = "did not survive it"
		rows.append([dis, "%s – %d died" % [how, int(l.get("disaster_deaths", 0))]])
	rows.append(["Legacy", "%d points" % int(l.get("score", 0))])
	return rows


## De viktigste hendelsene fra krøniken, med år (høyst ti, de største først, så i tidsrekkefølge)
static func highlights_text(s: SotsSettlement) -> String:
	var chron: Array = s.get_chronicle()
	var picked: Array = []
	for e in chron:
		var k := int(e["kind"])
		if k in HIGHLIGHTS:
			picked.append(e)
	picked.sort_custom(func(a, b): return HIGHLIGHTS.find(int(a["kind"])) < HIGHLIGHTS.find(int(b["kind"])) \
		or (int(a["kind"]) == int(b["kind"]) and int(a["tick"]) < int(b["tick"])))
	picked = picked.slice(0, 10)
	picked.sort_custom(func(a, b): return int(a["tick"]) < int(b["tick"]))
	var place := "the valley"
	var ctx := {"t": VillageBook.templates(), "roster": s.get_roster(), "buildings": s.get_buildings(),
		"types": s.get_building_types(), "goals": s.get_goals(), "place": place}
	var lines: Array[String] = []
	for e in picked:
		var l := VillageBook.line(ctx, e)
		if l != "":
			lines.append("Year %d: %s" % [int(e["year"]), l])
	return "\n".join(lines) if not lines.is_empty() else "Nothing great or terrible happened."


## De første (grunnleggerne, de eldste først) og de siste (de eldste som lever, eller de siste som døde)
static func first_and_last(roster: Array, founders: int) -> Array:
	var first: Array = []
	for p in roster:
		if int(p["id"]) < founders:
			first.append(p)
	first.sort_custom(func(a, b): return int(a["id"]) < int(b["id"]))   # den første husstanden først
	var living: Array = roster.filter(func(p): return not p["dead"] and not p["moved"])
	var last: Array
	if not living.is_empty():
		living.sort_custom(func(a, b): return int(a["age"]) > int(b["age"]))
		last = living
	else:
		last = roster.filter(func(p): return p["dead"] or p["moved"])
		last.sort_custom(func(a, b): return int(a["died_year"]) > int(b["died_year"]) or \
			(int(a["died_year"]) == int(b["died_year"]) and int(a["id"]) > int(b["id"])))
	return [first.slice(0, 3), last.slice(0, 3), not living.is_empty()]


func _fill_faces(s: SotsSettlement) -> void:
	var fl := first_and_last(s.get_roster(), int(s.get_legacy().get("founders", 0)))
	last_title.text = "The eldest living" if fl[2] else "The last"
	_face_row(first_row, fl[0])
	_face_row(last_row, fl[1])


func _face_row(row: HBoxContainer, people: Array) -> void:
	for c in row.get_children():
		c.queue_free()
	for p in people:
		var box := VBoxContainer.new()
		var pic := TextureRect.new()
		pic.custom_minimum_size = Vector2(FACE)
		pic.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		pic.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		box.add_child(pic)
		var name_label := Label.new()
		name_label.text = String(p["first_name"])
		name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		name_label.add_theme_font_size_override("font_size", 12)
		name_label.custom_minimum_size = Vector2(FACE.x, 0)
		box.add_child(name_label)
		row.add_child(box)
		if view.portraits != null:
			view.portraits.show_in(pic, &"texture", view.settlement.get_look(int(p["id"])), FACE)
