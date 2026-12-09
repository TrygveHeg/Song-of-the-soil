extends Node2D
## Tegner bygg, byggetomter, lagerstabler og stokker på bakken (M4). 1 enhet = 1 rute.
## Få bygg, så alt tegnes med _draw; refresh() kalles noen ganger i sekundet fra dalvisningen.

const WALL := Color(0.42, 0.29, 0.18)
const WALL_DARK := Color(0.30, 0.20, 0.12)
const TURF := Color(0.36, 0.46, 0.22)
const RIDGE := Color(0.24, 0.32, 0.14)
const SHINGLE := Color(0.33, 0.27, 0.22)
const LOG := Color(0.58, 0.40, 0.21)
const LOG_END := Color(0.78, 0.62, 0.40)
const FENCE := Color(0.50, 0.40, 0.27)
const YARD := Color(0.47, 0.42, 0.30, 0.55)
const SITE := Color(0.95, 0.88, 0.60, 0.95)
const WORK := Color(0.85, 0.85, 0.85)
const SELECT := Color(1.0, 0.9, 0.3)
const BLOCKED := Color(0.9, 0.2, 0.15)

var selected := -1
var _buildings: Array = []
var _ground: Array = []


func refresh(s: SotsSettlement) -> void:
	_buildings = s.get_buildings()
	_ground = s.get_ground_items()
	queue_redraw()


func _draw() -> void:
	for b in _buildings:
		_draw_building(b)
	for g in _ground:
		_draw_logs(Vector2(g["x"], g["y"]), int(g["count"]))


func _draw_building(b: Dictionary) -> void:
	var r := Rect2(b["x"], b["y"], b["w"], b["h"])
	if b["state"] == "tomt":
		_draw_site(b, r)
	else:
		match b["type"]:
			"lager":
				_draw_store(b, r)
			"tommerhus":
				_draw_house(r, TURF, RIDGE)
			_:
				_draw_house(r, SHINGLE, WALL_DARK)
	if b["unreachable"]:
		draw_line(r.position, r.end, BLOCKED, 0.2)
		draw_line(Vector2(r.end.x, r.position.y), Vector2(r.position.x, r.end.y), BLOCKED, 0.2)
	if b["id"] == selected:
		draw_rect(r.grow(0.3), SELECT, false, 0.15)


## Hus sett ovenfra: vegger, tak med møne langs den lengste siden
func _draw_house(r: Rect2, roof: Color, ridge: Color) -> void:
	draw_rect(r.grow(-0.1), WALL)
	var inner := r.grow(-0.25)
	draw_rect(inner, roof)
	if inner.size.x >= inner.size.y:
		var y := inner.get_center().y
		draw_line(Vector2(inner.position.x, y), Vector2(inner.end.x, y), ridge, 0.18)
	else:
		var x := inner.get_center().x
		draw_line(Vector2(x, inner.position.y), Vector2(x, inner.end.y), ridge, 0.18)


## Lager: gjerdet plass med en stabel per rute (10 tømmer per rute)
func _draw_store(b: Dictionary, r: Rect2) -> void:
	draw_rect(r, YARD)
	draw_rect(r.grow(-0.08), FENCE, false, 0.16)
	var stock: int = b["stock"]
	var w: int = b["w"]
	for k in ceili(stock / 10.0):
		var p := Vector2(b["x"] + k % w, b["y"] + k / w)
		_draw_stack(p, mini(10, stock - k * 10))


func _draw_stack(p: Vector2, n: int) -> void:
	var rows := clampi(ceili(n / 3.0), 1, 4)
	for i in rows:
		var y := p.y + 0.8 - i * 0.18
		draw_line(Vector2(p.x + 0.15, y), Vector2(p.x + 0.85, y), LOG, 0.16)
		draw_circle(Vector2(p.x + 0.15, y), 0.08, LOG_END)


## Byggetomt: stiplet omriss, levert tømmer som stabel, stolper for tømmer og arbeid
func _draw_site(b: Dictionary, r: Rect2) -> void:
	var c := [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]
	for i in 4:
		draw_dashed_line(c[i], c[(i + 1) % 4], SITE, 0.12, 0.4)
	if b["timber_delivered"] > 0:
		_draw_stack(r.position, mini(10, int(b["timber_delivered"]) / 2))
	var y := r.end.y + 0.3
	if b["timber_cost"] > 0:
		_draw_bar(Vector2(r.position.x, y), r.size.x, float(b["timber_delivered"]) / b["timber_cost"], LOG)
		y += 0.45
	if b["work_total"] > 0:
		_draw_bar(Vector2(r.position.x, y), r.size.x, float(b["work_done"]) / b["work_total"], WORK)


func _draw_bar(p: Vector2, w: float, f: float, col: Color) -> void:
	draw_rect(Rect2(p, Vector2(w, 0.3)), Color(0, 0, 0, 0.5))
	draw_rect(Rect2(p, Vector2(w * clampf(f, 0.0, 1.0), 0.3)), col)


## Stokker på bakken: én kort strek per stokk (høyst tre)
func _draw_logs(p: Vector2, n: int) -> void:
	for i in mini(n, 3):
		var y := p.y + 0.3 + i * 0.2
		draw_line(Vector2(p.x + 0.2, y), Vector2(p.x + 0.8, y - 0.1), LOG, 0.14)
