class_name PortraitPanel
extends PanelContainer
## M58: det store portrettet med navn, beskrivelse og en rad med nær slekt. Klikk på et lite portrett går til den personen.

signal person_chosen(id: int)

const LARGE := Vector2i(384, 480)
const SMALL := Vector2i(48, 60)

var person := -1
var portraits: PortraitCache
var title: Label
var picture: TextureRect
var description: Label
var kin: HFlowContainer


func _init() -> void:
	visible = false
	var box := VBoxContainer.new()
	add_child(box)
	var head := HBoxContainer.new()
	box.add_child(head)
	title = Label.new()
	title.theme_type_variation = &"TitleLabel"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	var close := Button.new()
	close.text = "✕"
	close.tooltip_text = "Close (Esc)"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_person(null, -1))
	head.add_child(close)
	picture = TextureRect.new()
	picture.custom_minimum_size = LARGE
	picture.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	picture.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	box.add_child(picture)
	description = Label.new()
	description.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	description.custom_minimum_size = Vector2(LARGE.x, 0)
	box.add_child(description)
	kin = HFlowContainer.new()
	kin.custom_minimum_size = Vector2(LARGE.x, 0)
	box.add_child(kin)


## id < 0 lukker vinduet
func show_person(settlement: SotsSettlement, id: int) -> void:
	person = id if settlement != null else -1
	visible = person >= 0
	for c in kin.get_children():
		kin.remove_child(c)
		c.queue_free()
	if not visible:
		return
	var p := settlement.get_person(id)
	title.text = p["name"]
	description.text = settlement.describe_look(id)
	portraits.show_in(picture, &"texture", settlement.get_look(id), LARGE)
	var t := settlement.get_family_tree(id)
	for group in [["Parent", t["parents"]], ["Partner", t["partner"]], ["Sibling", t["siblings"]], ["Child", t["children"]]]:
		for ref in group[1]:
			kin.add_child(small_button(settlement, portraits, ref, group[0], func(pid): person_chosen.emit(pid)))
	reset_size()


## Et lite portrett som knapp, med navnet og slektskapet i hjelpeteksten
static func small_button(settlement: SotsSettlement, cache: PortraitCache, ref: Dictionary, relation: String, chosen: Callable) -> Button:
	var b := face_button(cache, settlement.get_look(ref["id"]), "%s%s" % [relation + ": " if relation != "" else "", ref["name"]])
	var id: int = ref["id"]
	if ref.get("dead", false):
		b.modulate = Color(0.7, 0.7, 0.7)
	b.pressed.connect(func(): chosen.call(id))
	return b


## Et lite portrett i en knapp
static func face_button(cache: PortraitCache, look: Dictionary, tip: String) -> Button:
	var b := Button.new()
	b.focus_mode = Control.FOCUS_NONE
	b.custom_minimum_size = Vector2(SMALL) + Vector2(10, 10)
	b.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	b.icon_alignment = HORIZONTAL_ALIGNMENT_CENTER
	b.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	b.tooltip_text = tip
	cache.show_in(b, &"icon", look, SMALL)
	return b
