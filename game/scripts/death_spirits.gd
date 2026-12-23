class_name DeathSpirits
extends Node2D
## M71: når noen dør, stiger en ånd opp i svart røyk der de ligger, og kameraet glir dit. Bare visning.
## Savnede vises ikke: folket vet ikke hvor de ligger. Tiden er ekte tid, så farten i spillet spiller ingen rolle.

const SHADER := preload("res://shaders/spirit.gdshader")
const SECONDS := 6.0         # så lenge ånden vises
const GLIDE := 0.9           # sekunder kameraet bruker
const HOLD := 6.0            # kameraet flyttes ikke til et nytt dødsfall før så lenge etter forrige
const WIDTH_TILES := 6.0     # bredden på kartet …
const WIDTH_PX := 130.0      # … men aldri mindre enn dette på skjermen
const ASPECT := 1.7
const MAX_SPIRITS := 24      # ved store ulykker
const OLD_TICKS := 400       # eldre hendelser (fra en lagring) vises ikke

var view: ValleyView
var spirits: Array = []      # {person, at, age, node}
var _since_move := INF       # sekunder siden kameraet sist ble flyttet hit
var _glide := -1.0           # 0 … 1, -1 = står stille
var _start := Vector2.ZERO
var _target := Vector2.ZERO
var _last := Vector2.ZERO    # der vi satte kameraet; står det et annet sted, har spilleren tatt over
var _pixel: ImageTexture


static func create(owner_view: ValleyView) -> DeathSpirits:
	var d := DeathSpirits.new()
	d.view = owner_view
	d.name = "DeathSpirits"
	d.z_index = 2   # over trærne og været
	var img := Image.create(1, 1, false, Image.FORMAT_RGBA8)
	img.fill(Color.WHITE)
	d._pixel = ImageTexture.create_from_image(img)
	return d


## Skal kameraet flytte seg til dødsfall? Valget står i pausemenyen og huskes
static func follow() -> bool:
	var cfg := ConfigFile.new()
	cfg.load(Guide._file())
	return bool(cfg.get_value("view", "follow_deaths", true))


static func set_follow(on: bool) -> void:
	var cfg := ConfigFile.new()
	cfg.load(Guide._file())
	cfg.set_value("view", "follow_deaths", on)
	cfg.save(Guide._file())


func on_death(person: int, tick: int) -> void:
	var s: SotsSettlement = view.settlement
	if s.get_tick() - tick > OLD_TICKS or bool(s.get_person(person).get("missing", false)):
		return
	var at := Vector2(s.get_positions()[person])
	if spirits.size() >= MAX_SPIRITS:
		spirits.pop_front()["node"].queue_free()
	var node := Sprite2D.new()
	node.texture = _pixel
	node.centered = false
	node.offset = Vector2(-0.5, -1.0)   # underkanten ved den døde
	node.position = at
	var m := ShaderMaterial.new()
	m.shader = SHADER
	m.set_shader_parameter("seed", fposmod(person * 0.618034, 1.0) * 10.0)
	m.set_shader_parameter("aspect", ASPECT)
	node.material = m
	add_child(node)
	spirits.append({"person": person, "at": at, "age": 0.0, "node": node})
	_place(spirits[-1])
	if may_move():
		_since_move = 0.0
		_glide = 0.0
		_start = view.camera.position
		_last = _start
		_target = at


## Ikke mens spilleren er i en meny, bygger, tegner vei eller drar i kartet – og ett dødsfall om gangen
func may_move() -> bool:
	return _since_move >= HOLD and not view.pause_panel.visible and not view._dragging \
		and view.planner._placing == "" and not view.road_tool.active() and follow()


func update(delta: float) -> void:
	_since_move += delta
	if _glide >= 0.0:
		if not view.camera.position.is_equal_approx(_last):
			_glide = -1.0   # spilleren flyttet kameraet selv
		else:
			_glide = minf(_glide + delta / GLIDE, 1.0)
			view.camera.position = _start.lerp(_target, smoothstep(0.0, 1.0, _glide))
			_last = view.camera.position
			if _glide >= 1.0:
				_glide = -1.0
	for s in spirits:
		s["age"] += delta
		_place(s)
	while not spirits.is_empty() and spirits[0]["age"] >= SECONDS:
		spirits.pop_front()["node"].queue_free()


func _place(s: Dictionary) -> void:
	var w := maxf(WIDTH_TILES, WIDTH_PX / view.camera.zoom.x)
	s["node"].scale = Vector2(w, w * ASPECT)
	(s["node"].material as ShaderMaterial).set_shader_parameter("t", minf(s["age"] / SECONDS, 1.0))
