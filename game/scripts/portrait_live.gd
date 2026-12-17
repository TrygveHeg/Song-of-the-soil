class_name PortraitLive
extends TextureRect
## M58 fase 2: det levende portrettet. Ligger oppå stillbildet i personvinduet (eller i det store portrettet): personen
## blunker hvert 3.–6. sekund, puster, og uttrykket glir over når humøret endrer seg. Tegnes FPS ganger i sekundet og bare
## mens det vises; stillbildet under synes til det første bildet er klart.

const FPS := 20.0
const BLINK := 0.18                          # sekunder fra åpent til åpent
const MOOD_SECONDS := 1.0
const OVERSAMPLE := 2

var blinks := 0                              # antall blunk (for tester)
var _stage: PortraitStage
var _person := {}
var _key := ""
var _moods := {}                             # formnøkkel -> vekt nå
var _time := 0.0
var _wait := 0.0
var _next_blink := 2.0
var _ready_in := 0


func _init() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	stretch_mode = TextureRect.STRETCH_SCALE
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	set_anchors_preset(Control.PRESET_FULL_RECT)
	self_modulate.a = 0.0


## Viser personen i target (tom person: ingenting). Samme person med nytt utseende glir over.
func follow(target: Control, person: Dictionary) -> void:
	if person.is_empty() or DisplayServer.get_name() == "headless":
		_person = {}
		self_modulate.a = 0.0
		return
	var moved := get_parent() != target
	if moved:
		if get_parent() != null:
			get_parent().remove_child(self)
		target.add_child(self)
		set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var key := "%d:%d" % [person["id"], person["key"]]
	if key == _key and not moved and not _person.is_empty():
		return
	var same: bool = not _person.is_empty() and _person["id"] == person["id"]
	_key = key
	_person = person
	if _stage == null:
		_stage = PortraitStage.new()
		add_child(_stage)
	_stage.prepare(person, Vector2i(target.custom_minimum_size) * OVERSAMPLE)
	if not same:
		_moods = _stage.rig.mood_weights.duplicate()
		_next_blink = randf_range(1.0, 3.0)
	if not same or moved:
		self_modulate.a = 0.0
		_ready_in = 2
	texture = _stage.texture()
	_wait = 0.0


func _process(delta: float) -> void:
	if _person.is_empty() or not is_visible_in_tree():
		return
	_time += delta
	_next_blink -= delta
	_wait -= delta
	if _wait > 0.0:
		return
	var step := 1.0 / FPS
	_wait = maxf(_wait + step, 0.0)
	var rig := _stage.rig
	for k in rig.mood_weights:
		_moods[k] = move_toward(float(_moods.get(k, 0.0)), float(rig.mood_weights[k]), step / MOOD_SECONDS)
		rig.set_weight(k, _moods[k])
	var shut := 0.0
	if _next_blink < BLINK:
		shut = 1.0 - absf(_next_blink / BLINK * 2.0 - 1.0)
		if _next_blink <= 0.0:
			shut = 0.0
			blinks += 1
			_next_blink = randf_range(3.0, 6.0)
	rig.set_weight("blink", minf(1.0, shut * 1.6))
	rig.breathe(_time)
	_stage.redraw()
	if _ready_in > 0:
		_ready_in -= 1
		if _ready_in == 0:
			self_modulate.a = 1.0
