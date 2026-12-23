class_name MapLife
extends Node2D
## M68: liv på kartet – bare visning, ingenting her endrer bygda. Smeden ved essa, hesten foran plogen, slåmaskinen og riva,
## dampskipet ved handelsbua når det er ventet, og boder under høstmarkedet.

const ITEMS := preload("res://assets/items_atlas.png")
const PEOPLE := preload("res://assets/people_atlas.png")
const MERCHANT_PACE := 3.0  # ruter i sekundet på vanlig fart
const JOB_SOW := 10
const JOB_HARVEST := 11
const JOB_HANG_HAY := 19
const JOB_GRIND := 27
const WORKING := 3          # AgentState
const EVENT_SHIP := 43
const EVENT_FAIR := 76
const DAY_TICKS := 24000.0 / 365.0

var view: Node
var ship_at := Vector2(-1, -1)    # der dampskipet legger til (-1 = ikke plass ved bua)
var ship_near := 0.0              # 0 borte … 1 ved kai
var teams: Array = []             # [posisjon, vinkel, vare i atlaset] for hestene i åkeren
var smithies: Array = []          # rektanglene til smier der noen arbeider
var merchant_way := PackedVector2Array()   # v1.07: fra skipet til handelsbua
var merchant_at := 0.0            # hvor langt han er kommet (ruter)
var _way_length := 0.0
var _quay := -1
var _ship_target := 0.0
var _ship_post := -2
var _ship_dir := Vector2.RIGHT
var _posts: Array = []
var _tools := {}                  # redskap med hest som er i bruk (fra oversikten)
var _last := {}                   # hendelsesslag → tick


static func create(owner_view: Node) -> MapLife:
	var l := MapLife.new()
	l.view = owner_view
	l.name = "MapLife"
	l.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	return l


func on_event(kind: int) -> void:
	_last[kind] = view.settlement.get_tick()


## Dager siden hendelsen (INF = ikke sett)
func _since(kind: int) -> float:
	return (view.settlement.get_tick() - _last[kind]) / DAY_TICKS if _last.has(kind) else INF


## Kalles sammen med byggene (4 ganger i sekundet): redskapen, skipet og bodene
func refresh() -> void:
	var s: SotsSettlement = view.settlement
	_tools = s.get_overview()
	_posts = view.buildings_layer.lots().filter(func(b): return b["type"] == "handelsbu" and b["state"] == "ferdig")
	_ship_target = 0.0
	if _posts.is_empty():
		_ship_post = -2
		return
	var t := s.get_trade()
	var post := int(t.get("sea_post", -1))
	var quay := int(t.get("quay", -1))
	if post != _ship_post or quay != _quay:
		_ship_post = post
		_quay = quay
		ship_at = _quay_berth(quay)
		if ship_at.x < 0.0:
			ship_at = _find_berth(post)
		_find_way(post)
	if ship_at.x >= 0.0 and int(t["next_day"]) >= 0:
		var wait := posmod(int(t["next_day"]) - int(s.get_calendar()["day"]), 365)
		if wait <= 1 or _since(EVENT_SHIP) < 1.5:
			_ship_target = 1.0


## M70: ved enden av kaia, med siden til
func _quay_berth(quay: int) -> Vector2:
	for b in view.settlement.get_buildings() if quay >= 0 else []:
		if int(b["id"]) == quay and b["berth"].x >= 0.0:
			_ship_dir = Vector2(b["berth_out"]).orthogonal()
			return b["berth"]
	return Vector2(-1, -1)


## Kjøpmannens vei fra skipet (over kaia når den finnes) til handelsbua. Uten vei står han ved bua
func _find_way(post: int) -> void:
	merchant_way = PackedVector2Array()
	merchant_at = 0.0
	_way_length = 0.0
	for b in _posts:
		if int(b["id"]) != post or ship_at.x < 0.0:
			continue
		var door := Vector2(b["x"] + b["w"] / 2.0, b["y"] + b["h"] + 0.5)
		if _quay >= 0:
			merchant_way.append(ship_at)
		var route: PackedInt32Array = view.settlement.get_road_route(int(ship_at.x), int(ship_at.y), int(door.x), int(door.y))
		var w: int = view.valley.get_width()
		for i in route:
			merchant_way.append(Vector2(i % w + 0.5, i / w + 0.5))
		if route.is_empty():
			merchant_way = PackedVector2Array([door + Vector2(-2.5, 0.4)])
		merchant_way.append(door)
	for i in range(1, merchant_way.size()):
		_way_length += merchant_way[i - 1].distance_to(merchant_way[i])


## Punktet og retningen så langt ut på veien
func _on_way(d: float) -> Array:
	for i in range(1, merchant_way.size()):
		var step := merchant_way[i - 1].distance_to(merchant_way[i])
		if d <= step and step > 0.0:
			return [merchant_way[i - 1].lerp(merchant_way[i], d / step), merchant_way[i] - merchant_way[i - 1]]
		d -= step
	return [merchant_way[-1], Vector2.DOWN] if not merchant_way.is_empty() else [Vector2(-1, -1), Vector2.DOWN]


## Nærmeste sted med åpent hav rundt (4 ruter hver vei) innen 40 ruter fra bua
func _find_berth(post: int) -> Vector2:
	var best := Vector2(-1, -1)
	for b in _posts:
		if int(b["id"]) != post:
			continue
		var c := Vector2(b["x"] + b["w"] / 2.0, b["y"] + b["h"] / 2.0)
		var best_d := 40.0
		for y in range(int(c.y) - 40, int(c.y) + 41, 2):
			for x in range(int(c.x) - 40, int(c.x) + 41, 2):
				var d := c.distance_to(Vector2(x, y))
				if d < best_d and _open_sea(x, y):
					best = Vector2(x, y)
					best_d = d
		if best.x >= 0.0:
			_ship_dir = (best - c).normalized().orthogonal()
	return best


func _open_sea(x: int, y: int) -> bool:
	for dy in [-4, 0, 4]:
		for dx in [-4, 0, 4]:
			if x + dx < 0 or y + dy < 0 or x + dx >= view.valley.get_width() or y + dy >= view.valley.get_height() \
					or int(view.valley.get_value("ground", x + dx, y + dy)) != 0:
				return false
	return true


## Hver frame: hvem som arbeider med hest og ved essa
func update_life(pos: PackedVector2Array, dirs: PackedInt32Array, delta: float) -> void:
	var ashore := _ship_target > 0.0 and ship_near >= 1.0
	merchant_at = move_toward(merchant_at, _way_length if ashore else 0.0, delta * MERCHANT_PACE * float(view.speed))
	if _ship_target > 0.0 or merchant_at <= 0.0:   # skipet venter på kjøpmannen
		ship_near = move_toward(ship_near, _ship_target, delta * 0.25 * float(view.speed))
	teams.clear()
	smithies.clear()
	if view.camera.zoom.x >= 3.0:
		_find_workers(pos, dirs)
	queue_redraw()


func _find_workers(pos: PackedVector2Array, dirs: PackedInt32Array) -> void:
	var s: SotsSettlement = view.settlement
	var jobs := s.get_job_kinds()
	var states := s.get_states()
	var left := {"ploughs": int(_tools.get("ploughs", 0)), "mowers": int(_tools.get("mowers", 0)), "rakes": int(_tools.get("rakes", 0))}
	for i in mini(jobs.size(), pos.size()):
		var tool := ""
		var item := 0
		match jobs[i]:
			JOB_GRIND:
				if states[i] == WORKING:
					var b := _building_at("smie", pos[i], 1.6)
					if not b.is_empty():
						smithies.append(Rect2(b["x"], b["y"], b["w"], b["h"]))
			JOB_SOW:
				tool = "ploughs"
				item = BuildingsLayer.Item.PLOUGH
			JOB_HANG_HAY:
				tool = "rakes"
				item = BuildingsLayer.Item.HORSE_RAKE
			JOB_HARVEST:
				if left["mowers"] > 0 and not _building_at("slatteng", pos[i], 0.0).is_empty():
					tool = "mowers"
					item = BuildingsLayer.Item.MOWER
		if tool != "" and left[tool] > 0:
			left[tool] -= 1
			teams.append([pos[i], (dirs[i] if i < dirs.size() else 0) * PI / 4.0, item])


func _building_at(type: String, p: Vector2, margin: float) -> Dictionary:
	for b in view.buildings_layer.lots():
		if b["type"] == type and b["state"] == "ferdig" and Rect2(b["x"], b["y"], b["w"], b["h"]).grow(margin).has_point(p):
			return b
	return {}


func _draw() -> void:
	if view == null or view.settlement == null:
		return
	var now := Time.get_ticks_msec() / 1000.0
	for t in teams:
		draw_set_transform(t[0], t[1])
		draw_line(Vector2(-0.9, 0), Vector2(0.8, 0), Color(0.25, 0.18, 0.1), 0.07)
		draw_texture_rect_region(ITEMS, Rect2(0.5, -0.9, 1.8, 1.8), Rect2(BuildingsLayer.Item.HORSE * 64, 0, 64, 64))
		draw_texture_rect_region(ITEMS, Rect2(-1.9, -0.75, 1.5, 1.5), Rect2(t[2] * 64, 0, 64, 64))
	draw_set_transform(Vector2.ZERO)
	for r in smithies:
		_draw_forge(r, now)
	if _since(EVENT_FAIR) < 4.0:
		for b in _posts:
			_draw_fair(Rect2(b["x"], b["y"], b["w"], b["h"]))
	if ship_near > 0.01 and ship_at.x >= 0.0:
		_draw_ship(now)
		if merchant_at > 0.0:
			_draw_merchant()


## Kjøpmannen: mørk frakk og bredbremmet hatt
func _draw_merchant() -> void:
	var at := _on_way(merchant_at)
	var p: Vector2 = at[0]
	var walking: bool = view.speed > 0 and (merchant_at < _way_length or _ship_target <= 0.0)
	var heading: Vector2 = at[1] if _ship_target > 0.0 else -at[1]
	var dir := posmod(roundi(heading.angle() / (PI / 4.0)), 8)
	var frame := 1 + int(merchant_at / 0.35) % 4 if walking else 0
	draw_texture_rect_region(PEOPLE, Rect2(p - Vector2(0.75, 0.75), Vector2(1.5, 1.5)), Rect2((dir * 6 + frame) * 32, 0, 32, 32), Color(0.42, 0.42, 0.55))
	draw_circle(p, 0.17, Color(0.09, 0.08, 0.08))
	draw_circle(p, 0.1, Color(0.2, 0.17, 0.15))


## Ambolten utenfor døra: glød som blafrer, og gnister i takt med slagene
func _draw_forge(r: Rect2, now: float) -> void:
	var p := Vector2(r.position.x + r.size.x * 0.5, r.end.y + 0.45)
	draw_circle(p, 1.1 + 0.15 * sin(now * 9.0), Color(1.0, 0.5, 0.12, 0.16))
	draw_rect(Rect2(p - Vector2(0.28, 0.12), Vector2(0.56, 0.24)), Color(0.22, 0.22, 0.24))
	draw_circle(p, 0.09, Color(1.0, 0.7, 0.25))
	var beat := fmod(now, 0.8) / 0.8
	if beat < 0.45:
		for k in 7:
			var a := TAU * k / 7.0 + floorf(now / 0.8)
			draw_circle(p + Vector2(cos(a), sin(a)) * (0.2 + beat * 1.8), 0.05, Color(1.0, 0.85, 0.4, 1.0 - beat * 2.0))


## Boder med farget duk foran handelsbua
func _draw_fair(r: Rect2) -> void:
	const CLOTH := [Color(0.72, 0.25, 0.2), Color(0.85, 0.72, 0.4), Color(0.28, 0.42, 0.55), Color(0.4, 0.52, 0.3)]
	for k in 4:
		var q := Rect2(r.position.x - 1.6 + k * 1.9, r.end.y + 0.7 + 0.25 * (k % 2), 1.4, 1.0)
		draw_rect(Rect2(q.position + Vector2(0.12, 0.12), q.size), Color(0, 0, 0, 0.3))
		draw_rect(q, CLOTH[k])
		for i in 3:
			draw_rect(Rect2(q.position.x + 0.1 + i * 0.46, q.position.y, 0.2, q.size.y), Color(0.95, 0.92, 0.84, 0.75))


## Dampskipet sett ovenfra (ca. 12 ruter langt). Glir inn langs land og toner fram
func _draw_ship(now: float) -> void:
	var away := (1.0 - ship_near) * 26.0
	var alpha := clampf(ship_near * 2.0, 0.0, 1.0)
	draw_set_transform(ship_at - _ship_dir * away, _ship_dir.angle())
	var hull := PackedVector2Array([Vector2(-5.6, -1.1), Vector2(-6.0, 0), Vector2(-5.6, 1.1), Vector2(2.6, 1.35), Vector2(4.8, 0.8),
		Vector2(6.2, 0), Vector2(4.8, -0.8), Vector2(2.6, -1.35)])
	if away > 0.5:   # kjølvann
		draw_line(Vector2(-6, 0), Vector2(-12, -1.6), Color(1, 1, 1, 0.25 * alpha), 0.3)
		draw_line(Vector2(-6, 0), Vector2(-12, 1.6), Color(1, 1, 1, 0.25 * alpha), 0.3)
	draw_colored_polygon(hull, Color(0.13, 0.12, 0.12, alpha))
	var deck := PackedVector2Array()
	for v in hull:
		deck.append(v * Vector2(0.94, 0.78))
	draw_colored_polygon(deck, Color(0.62, 0.48, 0.32, alpha))
	draw_rect(Rect2(-3.6, -0.7, 4.0, 1.4), Color(0.9, 0.88, 0.8, alpha))
	draw_rect(Rect2(0.8, -0.55, 1.5, 1.1), Color(0.34, 0.24, 0.15, alpha))
	draw_circle(Vector2(-1.4, 0), 0.5, Color(0.6, 0.16, 0.12, alpha))
	draw_circle(Vector2(-1.4, 0), 0.34, Color(0.08, 0.07, 0.07, alpha))
	draw_circle(Vector2(3.4, 0), 0.14, Color(0.3, 0.22, 0.14, alpha))
	for k in 5:
		var a := fmod(now * 0.25 + k * 0.2, 1.0)
		draw_circle(Vector2(-1.4 - a * 5.0, sin(k * 2.1) * a * 1.2), 0.4 + a * 1.1, Color(0.3, 0.3, 0.3, 0.4 * (1.0 - a) * alpha))
	draw_set_transform(Vector2.ZERO)
