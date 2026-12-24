extends CanvasLayer
## Rapportvinduet (Ctrl+B): spilleren skriver ned en feil eller en idé mens spillet står stille. Autoload («BugReport»), så det virker
## i hovedmenyen, på kontinentkartet og i dalen. Hver rapport blir en mappe i user://reports/ med report.txt, screen.png og
## village.sots (en vanlig lagring av bygda). Ingenting sendes noe sted.
## Andre skript når vinduet med get_node("/root/BugReport") – navnet BugReport finnes ikke når testskript kompileres.

const DIR := "user://reports/"
const TEST_DIR := "user://test_reports/"   # testskript blander seg ikke med spillerens rapporter
const KINDS := [["bug", "Something is wrong", "What happened, and what did you expect?"],
	["idea", "An idea", "What would make the game better?"]]
const LOG_LINES := 200

var kind := 0
var panel: PanelContainer
var text: TextEdit
var note: Label
var save_button: Button
var with_picture: CheckBox
var with_village: CheckBox
var picture: Image = null    # skjermen slik den var før vinduet kom opp
var last_path := ""          # mappa til den siste rapporten
var _kind_buttons: Array[CheckBox] = []
var _shade: ColorRect
var _was_paused := false


func _ready() -> void:
	layer = 100
	process_mode = Node.PROCESS_MODE_ALWAYS   # virker mens resten av spillet står stille
	visible = false
	_shade = ColorRect.new()
	_shade.color = Color(0, 0, 0, 0.45)
	_shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(_shade)   # tar også museklikkene, så de ikke når spillet bak
	panel = PanelContainer.new()
	panel.set_anchors_preset(Control.PRESET_CENTER)
	panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	panel.grow_vertical = Control.GROW_DIRECTION_BOTH
	panel.custom_minimum_size = Vector2(620, 0)
	_shade.add_child(panel)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	panel.add_child(box)
	var title := Label.new()
	title.text = "Report a bug or an idea"
	title.add_theme_font_size_override("font_size", 24)
	box.add_child(title)
	var kinds := HBoxContainer.new()
	box.add_child(kinds)
	var group := ButtonGroup.new()
	for i in KINDS.size():
		var b := CheckBox.new()   # i en ButtonGroup: rund markering
		b.text = KINDS[i][1]
		b.button_group = group
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.pressed.connect(set_kind.bind(i))
		kinds.add_child(b)
		_kind_buttons.append(b)
	text = TextEdit.new()
	text.custom_minimum_size = Vector2(0, 220)
	text.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
	text.text_changed.connect(_refresh)
	box.add_child(text)
	with_picture = CheckBox.new()
	with_picture.text = "Add a picture of the screen"
	with_picture.button_pressed = true
	box.add_child(with_picture)
	with_village = CheckBox.new()
	with_village.text = "Add a copy of the settlement"
	with_village.button_pressed = true
	box.add_child(with_village)
	note = Label.new()
	note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	note.add_theme_font_size_override("font_size", 13)
	box.add_child(note)
	var row := HBoxContainer.new()
	box.add_child(row)
	save_button = Button.new()
	save_button.text = "Save report"
	save_button.tooltip_text = "Ctrl+Enter"
	save_button.pressed.connect(save_report)
	var folder := Button.new()
	folder.text = "Open the reports folder"
	folder.pressed.connect(func():
		DirAccess.make_dir_recursive_absolute(dir())
		OS.shell_open(ProjectSettings.globalize_path(dir())))
	var close_button := Button.new()
	close_button.text = "Back to the game"
	close_button.tooltip_text = "Esc. What you have written is kept until next time."
	close_button.pressed.connect(close)
	for b in [save_button, folder, close_button]:
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(b)
	set_kind(0)


static func dir() -> String:
	return TEST_DIR if SaveGame.testing() else DIR


## _input kommer før vinduene og spillet: Ctrl+B virker også mens man skriver i et felt, og B alene er fortsatt oversikten
func _input(event: InputEvent) -> void:
	if not (event is InputEventKey and event.pressed and not event.echo):
		return
	if event.keycode == KEY_B and event.is_command_or_control_pressed():
		close() if visible else open()
	elif not visible:
		return
	elif event.keycode == KEY_ESCAPE:
		close()
	elif event.keycode in [KEY_ENTER, KEY_KP_ENTER] and event.is_command_or_control_pressed():
		save_report()
	else:
		return
	get_viewport().set_input_as_handled()


func open() -> void:
	if visible:
		return
	picture = null if DisplayServer.get_name() == "headless" else get_viewport().get_texture().get_image()
	with_village.visible = _village() != null
	_was_paused = get_tree().paused
	get_tree().paused = true
	visible = true
	note.text = "The game is paused. The report is saved on this computer only."
	_refresh()
	text.grab_focus()


func close() -> void:
	if not visible:
		return
	visible = false
	picture = null
	text.release_focus()
	get_tree().paused = _was_paused


func set_kind(i: int) -> void:
	kind = i
	_kind_buttons[i].button_pressed = true   # slår av den andre i gruppa
	text.placeholder_text = KINDS[i][2]


func _refresh() -> void:
	save_button.disabled = text.text.strip_edges() == ""


## Skriver rapporten og gir mappa ("" når teksten er tom eller det ikke gikk)
func save_report() -> String:
	var words := text.text.strip_edges()
	if words == "":
		return ""
	var stamp := Time.get_datetime_string_from_system(false, true).replace(":", "").replace(" ", "_")
	var base := dir().path_join("%s_%s" % [stamp, KINDS[kind][0]])
	var path := base
	var n := 2
	while DirAccess.dir_exists_absolute(path):
		path = "%s_%d" % [base, n]
		n += 1
	var view := _village()
	var f: FileAccess = null
	if DirAccess.make_dir_recursive_absolute(path) == OK:
		f = FileAccess.open(path.path_join("report.txt"), FileAccess.WRITE)
	if f == null:
		note.text = "The report could not be saved."
		return ""
	var lines := ["Type: " + String(KINDS[kind][0]), "", words, "", "---"]
	lines.append_array(facts())
	var missing := []
	if picture != null and with_picture.button_pressed and picture.save_png(path.path_join("screen.png")) != OK:
		missing.append("the picture")
	if view != null and with_village.button_pressed and not _copy_village(view, path.path_join("village.sots")):
		missing.append("the copy of the settlement")
	if not missing.is_empty():
		lines.append("Missing: " + ", ".join(missing))
	lines.append_array(["", "--- Game log ---", _log_tail()])
	f.store_string("\n".join(lines) + "\n")
	f.close()
	last_path = path
	text.text = ""
	_refresh()
	note.text = "Thank you! The report is saved." if missing.is_empty() else "The report is saved, but without %s." % " and ".join(missing)
	return path


## Det som trengs for å finne igjen situasjonen
func facts() -> Array:
	var out := ["Version: %s" % ProjectSettings.get_setting("application/config/version", "?"),
		"Time: " + Time.get_datetime_string_from_system(false, true),
		"System: %s, %s, Godot %s" % [OS.get_name(), RenderingServer.get_video_adapter_name(), Engine.get_version_info()["string"]],
		"Window: %s, %d frames per second" % [get_viewport().get_visible_rect().size, Engine.get_frames_per_second()],
		"Scene: %s" % (get_tree().current_scene.name if get_tree().current_scene != null else "?")]
	var view := _view()
	if view == null:
		return out
	var i := view.valley.get_info()
	out.append("Map: seed %s, options %s, valley %s,%s" % [view.world_meta.get("seed", "?"), view.world_meta.get("options", {}), i["cx"], i["cy"]])
	out.append("Camera: %s, zoom %.2f" % [view.camera.position.round(), view.camera.zoom.x])
	if view.settlement == null:
		return out
	if view.foreign != "":
		out.append("Visiting: " + view.foreign)
	out.append("Tick: %d, calendar %s, speed %d" % [view.settlement.get_tick(), view.settlement.get_calendar(), view.speed])
	out.append("People: %d" % view.settlement.get_alive_count())
	out.append("Selected: person %d, building %d" % [view.selected, view._selected_building])
	return out


## Dalvisningen spilleren ser på nå (andre bygder ligger skjult i bakgrunnen)
func _view() -> ValleyView:
	for v in get_tree().get_nodes_in_group("valley_views"):
		if v.is_visible_in_tree():
			return v
	return null


func _village() -> ValleyView:
	var v := _view()
	return v if v != null and v.settlement != null else null


## save_now regner bygda som lagret; kopien her skal ikke få spillet til å tro at spilleren har lagret
func _copy_village(view: ValleyView, path: String) -> bool:
	var saved: int = view._saved_tick
	var ok: bool = view.save_now(path) != ""
	view._saved_tick = saved
	return ok


func _log_tail() -> String:
	var f := FileAccess.open(str(ProjectSettings.get_setting("debug/file_logging/log_path", "user://logs/godot.log")), FileAccess.READ)
	if f == null:
		return "(none)"
	var lines := f.get_as_text().split("\n")
	return "\n".join(lines.slice(maxi(0, lines.size() - LOG_LINES)))
