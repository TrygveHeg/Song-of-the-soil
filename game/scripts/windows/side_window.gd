class_name SideWindow
extends PanelContainer
## Felles for vinduene i dalvisningen (logg, livshistorie, prioriteter, handel, tinget, mål og bygdebok):
## dalvisningen de hører til, overskrift, «Close», knappen som åpner og lukker dem, og set_open som fyller
## vinduet når det åpnes. Vinduene bygger seg selv i kode; valley_view lager dem i _ready med create(view).

var view: Node            # valley_view (settlement kan byttes ved lasting)
var docked := true        # står inntil hovedpanelet og lukker de andre vinduene der (view._side_opened)


## Bygger rammen: en VBox med overskrift. Underklassene legger innholdet i boksen og kaller add_close.
func make_box(owner_view: Node, width: float, title_text: String) -> VBoxContainer:
	view = owner_view
	visible = false
	offset_left = 0.0
	offset_right = width
	var box := VBoxContainer.new()
	add_child(box)
	if title_text != "":
		var title := Label.new()
		title.text = title_text
		box.add_child(title)
	return box


func settlement() -> SotsSettlement:
	return view.settlement if view != null else null


## Åpner (og fyller) eller lukker vinduet; uten bygd er det alltid lukket
func set_open(on: bool) -> void:
	visible = on and settlement() != null
	if not visible:
		return
	if docked:
		view._side_opened(self)
	refresh()


## Fyller vinduet på nytt (kalles når det åpnes, og jevnlig fra valley_view for vinduer som viser tall som endres)
func refresh() -> void:
	pass


func add_close(box: Container) -> Button:
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): set_open(false))
	box.add_child(close)
	return close


## Knappen i hovedpanelet som åpner og lukker vinduet
func add_open_button(row: Container, node_name: String, text: String, tip: String) -> Button:
	var open := Button.new()
	open.name = node_name
	open.text = text
	open.tooltip_text = tip
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): set_open(not visible))
	row.add_child(open)
	return open


## Rad med knapper der den valgte er trykket inn og de andre dempet (prioriteter, handel, bygdelov)
static func show_choice(buttons: Array, chosen: int) -> void:
	show_choices(buttons, [chosen])


## Som show_choice, men flere kan være valgt samtidig (to lover, M76)
static func show_choices(buttons: Array, chosen: Array) -> void:
	for i in buttons.size():
		buttons[i].set_pressed_no_signal(chosen.has(i))
		buttons[i].modulate = Color(1, 1, 1) if chosen.has(i) else Color(1, 1, 1, 0.45)


static func wrap_label(font_size := 0) -> Label:
	var l := Label.new()
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	if font_size > 0:
		l.add_theme_font_size_override("font_size", font_size)
	return l
