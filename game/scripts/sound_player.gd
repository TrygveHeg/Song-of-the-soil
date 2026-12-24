extends Node
## M41: lydene i dalen. Bakgrunn etter årstid og vær (vind, sommer med fugler, vinter, regn) som glir over i
## hverandre, arbeidslyder (øks og hammer) når kameraet er nær folk som hogger og bygger, og lyder ved hendelser
## (kirkeklokke, skred, varsel, skip). Lydene lages av tools/sound/build_sounds.py. Bare visning: påvirker ikke
## simuleringen. M slår lyden av og på (gjelder alle dalene).

const DIR := "res://assets/sound/"
const AMBIENT := ["vind", "vinter", "sommer", "regn"]
const EFFECTS := ["oks", "hammer", "klokke", "skred", "varsel", "klikk", "skip", "maal"]
const AMBIENT_DB := -14.0    # full bakgrunn
const FADE_PER_S := 0.35     # så fort bakgrunnen glir over (andel per sekund)
const WORK_EVERY := 0.4      # sekunder mellom hver mulige arbeidslyd
const POOL := 6
## Hendelse (EventKind) → lyd
const EVENT_SOUNDS := {
	0: "klokke", 22: "klokke",                       # død, gravferd
	18: "skred", 37: "skred", 38: "skred",           # snøskred, jordskred, steinskred
	11: "varsel", 16: "varsel", 17: "varsel", 36: "varsel",   # sammenfall, flom, stormflo
	41: "skip", 43: "skip", 70: "skip",                          # skipet, kjøpmannen
	45: "klokke", 46: "klokke",                      # tinget
	73: "maal", 75: "maal",                          # M66: oppdrag levert, M67: nytt trinn
	49: "maal",                                      # M46: et mål er nådd
	50: "varsel", 52: "klokke",                      # M47: brann, nedbrent
	57: "varsel", 58: "klokke",                      # M51: farsott
	93: "varsel", 94: "klokke",                      # M76: sak på tinget, avgjort
	59: "varsel",                                    # M52: rovdyr tok dyr
}
## Jobbslag (JobKind) → arbeidslyd
const WORK_SOUNDS := {3: "oks", 14: "oks", 5: "hammer", 20: "hammer", 16: "hammer"}

static var muted := false

var view: Node = null
var _amb := {}        # navn → AudioStreamPlayer
var _level := {}      # navn → lineært nivå 0–1
var _fx := {}         # navn → AudioStream
var _pool: Array[AudioStreamPlayer] = []
var _next := 0
var _work_timer := 0.0
var _last_event := {}  # lyd → sekunder siden sist (samme lyd ikke oftere enn hvert 2. sekund)


func _ready() -> void:
	for n in AMBIENT:
		var s := _load(n)
		if s is AudioStreamWAV:
			s = s.duplicate()
			s.loop_mode = AudioStreamWAV.LOOP_FORWARD
			s.loop_begin = 0
			s.loop_end = s.data.size() / 2
		var p := AudioStreamPlayer.new()
		p.stream = s
		p.volume_db = -80.0
		add_child(p)
		if s != null:
			p.play()
		_amb[n] = p
		_level[n] = 0.0
	for n in EFFECTS:
		_fx[n] = _load(n)
	for i in POOL:
		var p := AudioStreamPlayer.new()
		add_child(p)
		_pool.append(p)


func _load(n: String) -> AudioStream:
	var path := DIR + n + ".wav"
	return load(path) if ResourceLoader.exists(path) else null


## Bakgrunnen som passer nå: {navn: nivå}
func ambience_target() -> Dictionary:
	var t := {"vind": 0.0, "vinter": 0.0, "sommer": 0.0, "regn": 0.0}
	if muted:
		return t
	var season := ""
	var weather := ""
	if view != null and view.settlement != null:
		season = String(view.settlement.get_calendar()["season"])
		weather = String(view.settlement.get_weather()["weather"])
	match season:
		"winter":
			t["vinter"] = 1.0
		"summer":
			t["sommer"] = 1.0
		_:
			t["vind"] = 1.0
	if weather == "rain":
		t["regn"] = 1.0
		for k in ["vind", "vinter", "sommer"]:
			t[k] *= 0.5
	return t


func _process(delta: float) -> void:
	var target := ambience_target()
	for n in _amb:
		var v: float = _level[n]
		v = move_toward(v, target[n], FADE_PER_S * delta)
		_level[n] = v
		_amb[n].volume_db = AMBIENT_DB + linear_to_db(maxf(v, 0.0001))
	for k in _last_event.keys():
		_last_event[k] += delta
	_work_timer += delta
	if _work_timer >= WORK_EVERY:
		_work_timer = 0.0
		_work_sound()


## Øks og hammer når kameraet er nær nok (zoom ≥ 3) og klokka går
func _work_sound() -> void:
	if muted or view == null or view.settlement == null or view.speed <= 0 or view.camera.zoom.x < 3.0:
		return
	var rect: Rect2 = view.visible_rect()
	var pos: PackedVector2Array = view.settlement.get_positions()
	var jobs: PackedByteArray = view.settlement.get_job_kinds()
	var states: PackedByteArray = view.settlement.get_states()
	var found: Array[String] = []
	for i in mini(pos.size(), jobs.size()):
		if states[i] == 3 and WORK_SOUNDS.has(jobs[i]) and rect.has_point(pos[i]):
			found.append(WORK_SOUNDS[jobs[i]])
	if found.is_empty() or randf() > minf(1.0, found.size() * 0.3):
		return
	var near := clampf((view.camera.zoom.x - 3.0) / 9.0, 0.0, 1.0)   # nærmere = sterkere
	play(found[randi() % found.size()], lerpf(-22.0, -10.0, near), randf_range(0.9, 1.1))


## Lyd for en hendelse fra simuleringen
func on_event(kind: int) -> void:
	if EVENT_SOUNDS.has(kind):
		var n: String = EVENT_SOUNDS[kind]
		if _last_event.get(n, 99.0) >= 2.0:
			_last_event[n] = 0.0
			play(n, -6.0)


func play(n: String, db := 0.0, pitch := 1.0) -> void:
	if muted or not _fx.has(n) or _fx[n] == null:
		return
	var p := _pool[_next]
	_next = (_next + 1) % _pool.size()
	p.stream = _fx[n]
	p.volume_db = db
	p.pitch_scale = pitch
	p.play()


static func toggle_mute() -> bool:
	muted = not muted
	return muted
