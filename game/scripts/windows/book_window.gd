class_name BookWindow
extends SideWindow
## M50: bygdeboka – kapittelfaner med tekst, eksport til HTML og tekst. M58: portretter i boka og i HTML-fila.
## Åpnes fra bygdeoversikten; står midt på skjermen (ikke inntil hovedpanelet).

const BOOK_FACE := Vector2i(96, 120)

var book: Dictionary = {}    # boka som vises nå (VillageBook.build)
var tabs: TabContainer
var status: Label
var _title: Label


static func create(owner_view: Node) -> BookWindow:
	var w := BookWindow.new()
	var box := w.make_box(owner_view, 0.0, "")
	w.docked = false
	w.anchor_left = 0.5
	w.anchor_right = 0.5
	w.anchor_top = 0.5
	w.anchor_bottom = 0.5
	w.offset_left = -400.0
	w.offset_right = 400.0
	w.offset_top = -320.0
	w.offset_bottom = 320.0
	w._title = Label.new()
	w._title.text = "Village book"
	w._title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(w._title)
	w.tabs = TabContainer.new()
	w.tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	box.add_child(w.tabs)
	var row := HBoxContainer.new()
	box.add_child(row)
	var export := Button.new()
	export.text = "Export (HTML and text)"
	export.focus_mode = Control.FOCUS_NONE
	export.pressed.connect(w.export_book_with_pictures)
	row.add_child(export)
	w.status = wrap_label()
	w.status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(w.status)
	w.add_close(row)
	return w


func _region() -> String:
	return view.valley.get_info().get("region", "") if view.valley != null else ""


func book_title() -> String:
	var region := _region()
	return "The Village Book" + (" of the valley in " + region if region != "" else "")


## M77: slektsboka hører til hovedbygda
func _family() -> Array[String]:
	var host: Node = view.family_host
	if host == null or host.main_village() != view:
		return []
	return host.family.lines(settlement().get_legacy())


func refresh() -> void:
	var region := _region()
	book = VillageBook.build(settlement(), book_title(), "a valley in " + region if region != "" else "the valley", _family())
	_title.text = "%s – year %d" % [book["title"], book["year"]]
	for c in tabs.get_children():
		tabs.remove_child(c)
		c.queue_free()
	for ch in book["chapters"]:
		var text := RichTextLabel.new()
		text.name = String(ch["title"])
		text.bbcode_enabled = true
		VillageBook.fill(text, ch, func(id: int) -> Texture2D: return _picture(text, id))
		text.selection_enabled = true
		tabs.add_child(text)
	status.text = ""


## M58: plass til portrettet i boka; fylles når det er tegnet (null uten skjerm)
func _picture(text: RichTextLabel, id: int) -> Texture2D:
	if DisplayServer.get_name() == "headless":
		return null
	var tex := ImageTexture.create_from_image(Image.create(BOOK_FACE.x, BOOK_FACE.y, false, Image.FORMAT_RGB8))
	view.portraits.ask(text, settlement().get_look(id), BOOK_FACE, func(t: Texture2D): tex.update(t.get_image()))
	return tex


## Portrettene i boka som PNG i base64, til HTML-fila
func _pictures() -> Dictionary:
	var people := {}
	for ch in book["chapters"]:
		for row in ch["faces"].values():
			for id in row:
				people[id] = settlement().get_look(id)
	var out := {}
	var drawn: Dictionary = await view.portraits.draw_all(people.values(), BOOK_FACE)
	for id in drawn:
		out[id] = Marshalls.raw_to_base64(drawn[id].get_image().save_png_to_buffer())
	return out


## Knappen: venter på portrettene og skriver boka med dem
func export_book_with_pictures() -> void:
	if book.is_empty():
		return
	var b := book
	status.text = "Drawing the portraits …"
	var pictures: Dictionary = await _pictures()
	if book == b:
		export_book(pictures)


## Skriver boka til user://bygdebok/ (testene: user://test_bygdebok/); gir HTML-stien
func export_book(pictures := {}) -> String:
	if book.is_empty():
		return ""
	var dir := "user://test_bygdebok" if SaveGame.testing() else "user://bygdebok"
	var save_name: LineEdit = view.save_name
	var file_name := save_name.text.strip_edges() if save_name != null and save_name.text.strip_edges() != "" else "settlement"
	var path := VillageBook.export(book, file_name, dir, pictures)
	status.text = ("Written to " + ProjectSettings.globalize_path(path)) if path != "" else "Could not write the book"
	return path
