extends Control
## Hovedmeny (M7): Nytt spill (kontinentkartet), Fortsett (nyeste lagring), Last inn (liste), Avslutt.

const MAP_SCENE := preload("res://scenes/map_view.tscn")

@onready var continue_button: Button = $Center/VBox/Continue
@onready var load_button: Button = $Center/VBox/Load
@onready var load_list: VBoxContainer = $Center/VBox/LoadList
@onready var note: Label = $Center/VBox/Note


func _ready() -> void:
	$Center/VBox/New.pressed.connect(start_new)
	continue_button.pressed.connect(continue_latest)
	load_button.pressed.connect(show_load_list)
	$Center/VBox/Quit.pressed.connect(func(): get_tree().quit())
	var none := SaveGame.list().is_empty()
	continue_button.disabled = none
	load_button.disabled = none


func start_new() -> void:
	get_tree().change_scene_to_packed(MAP_SCENE)


func continue_latest() -> void:
	var latest := SaveGame.latest()
	if latest.is_empty():
		note.text = "Ingen lagringer ennå."
		return
	_open(latest)


func show_load_list() -> void:
	for c in load_list.get_children():
		load_list.remove_child(c)
		c.queue_free()
	for e in SaveGame.list():
		var b := Button.new()
		b.text = SaveGame.describe(e)
		b.pressed.connect(func(): _open(e))
		load_list.add_child(b)
	load_list.visible = load_list.get_child_count() > 0
	note.text = "" if load_list.visible else "Ingen lagringer ennå."


## Kartvisningen tar over som aktiv scene og åpner lagringen i _ready; går det galt, blir menyen stående
func _open(info: Dictionary) -> void:
	var map := MAP_SCENE.instantiate()
	map.pending_load = info
	var tree := get_tree()
	tree.root.add_child(map)
	if not map.load_ok:
		note.text = "Kunne ikke laste: %s." % map.load_error
		tree.root.remove_child(map)
		map.queue_free()
		return
	tree.current_scene = map
	queue_free()
