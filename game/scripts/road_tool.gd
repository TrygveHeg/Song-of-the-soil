class_name RoadTool
extends RefCounted
## M61: veier. Dra fra der veien skal begynne til der den skal slutte: kjernen finner en trasé (helst flatt og tørt,
## langs veier og stier som finnes), og når knappen slippes, blir den lagt i planen. Arbeidsfolk bygger rute for rute.
## «Remove road» fjerner vei og plan i et rektangel. valley_view eier verktøyet (view.road_tool) og sender musa hit.

const COL_ROUTE := Color(0.95, 0.78, 0.3, 0.75)
const COL_PLAN := Color(0.95, 0.85, 0.55, 0.55)
const COL_REMOVE := Color(0.95, 0.25, 0.2, 0.35)
const COL_NEAR := Color(0.45, 0.95, 0.4, 0.95)   # M73: nær nok veinettet til at store ting kan kjøres dit
const REROUTE_MS := 80   # traseen regnes ikke oftere enn dette mens musa flyttes

var view: ValleyView
var mode := ""                          # "" av, "road" bygg, "remove" fjern
var route := PackedInt32Array()         # traseen som vises mens det dras
var plan := PackedInt32Array()          # det som er planlagt og ikke bygd ennå
var near := PackedInt32Array()          # M73: byggene innen 15 ruter fra veinettet (bare mens verktøyet er i bruk)
var _from := Vector2i(-1, -1)
var _to := Vector2i(-1, -1)
var _dragging := false
var _stale := false
var _last_ms := 0


func _init(owner_view: ValleyView) -> void:
	view = owner_view


func active() -> bool:
	return mode != ""


func begin(m: String) -> void:
	if view.settlement == null:
		return
	view.planner.cancel_placement()
	mode = m
	near = view.settlement.get_near_roads()
	_reset()
	view.status.text = status_text()


func cancel() -> void:
	mode = ""
	_reset()
	view.status.text = ""


func _reset() -> void:
	_dragging = false
	_from = Vector2i(-1, -1)
	route = PackedInt32Array()
	view.preview.queue_redraw()


func status_text() -> String:
	if mode == "remove":
		return "Remove road: drag over the road or the planned road. Esc cancels."
	return "Road: drag from start to end, Esc cancels. Green: close enough to a road for heavy goods."


static func _tile(p: Vector2) -> Vector2i:
	return Vector2i(int(floor(p.x)), int(floor(p.y)))


## Venstre knapp ned (fra valley_view._left_click)
func press(p: Vector2) -> void:
	_from = _tile(p)
	_to = _from
	_dragging = true
	route = PackedInt32Array()
	view.preview.queue_redraw()


## Slipp bestiller, høyre knapp avbryter; true når hendelsen er brukt
func mouse_button(event: InputEventMouseButton) -> bool:
	if not active():
		return false
	if event.button_index == MOUSE_BUTTON_RIGHT and event.pressed:
		if _dragging:
			_reset()
			view.status.text = status_text()
		else:
			cancel()
		return true
	if event.button_index == MOUSE_BUTTON_LEFT and not event.pressed and _dragging:
		release(view.get_global_mouse_position())
		return true
	return false


func mouse_moved() -> void:
	if not _dragging:
		return
	var t := _tile(view.get_global_mouse_position())
	if t == _to:
		return
	_to = t
	_stale = true
	view.preview.queue_redraw()


## Hver frame: ny trasé når musa har flyttet seg (men ikke for hver eneste rute)
func process() -> void:
	if not _dragging or not _stale or mode != "road" or Time.get_ticks_msec() - _last_ms < REROUTE_MS:
		return
	_reroute()


func _reroute() -> void:
	_stale = false
	route = view.settlement.get_road_route(_from.x, _from.y, _to.x, _to.y)
	_last_ms = Time.get_ticks_msec()
	view.status.text = route_text()
	view.preview.queue_redraw()


func new_tiles() -> int:
	var n := 0
	var w := view.valley.get_width()
	for i in route:
		if view.settlement.get_track(i % w, i / w) != 3:
			n += 1
	return n


## «Road: 42 new tiles, about 19 days of work for one person»
func route_text() -> String:
	if route.is_empty():
		return "No road can be built there – water or steep ground is in the way (a bridge must be built first)."
	var days := float(view.settlement.get_road_work(route)) * 365.0 / 24000.0
	return "Road: %d new tiles, about %s days of work for one person. Release to order it." % [new_tiles(), InfoText.amount_text(days)]


## Bestiller veien (eller fjerningen) fra der dragningen startet til p; true når noe ble bestilt
func release(p: Vector2) -> bool:
	_to = _tile(p)
	_dragging = false
	var ok := false
	if mode == "remove":
		var r := remove_rect()
		view.settlement.remove_road(r.position.x, r.position.y, r.size.x, r.size.y)
		view.status.text = status_text()
		ok = true
	elif _to != _from:
		_reroute()
		if route.is_empty():
			view.status.text = route_text()
		elif new_tiles() > 0:
			view.settlement.build_road(route)
			view.status.text = "The road is planned: %d tiles. Drag again for more road, Esc when you are done." % new_tiles()
			ok = true
	route = PackedInt32Array()
	view.preview.queue_redraw()
	return ok


func remove_rect() -> Rect2i:
	return Rect2i(Vector2i(mini(_from.x, _to.x), mini(_from.y, _to.y)), (_to - _from).abs() + Vector2i.ONE)


## Planen fra kjernen (kalles jevnlig)
func refresh() -> void:
	var now := view.settlement.get_road_plan() if view.settlement != null else PackedInt32Array()
	if now != plan:
		plan = now
		view.preview.queue_redraw()
	if active() and view.settlement != null:
		var by_road := view.settlement.get_near_roads()
		if by_road != near:
			near = by_road
			view.preview.queue_redraw()


func draw() -> void:
	if view.settlement == null:
		return
	var w := view.valley.get_width()
	for i in plan:
		view.preview.draw_rect(Rect2(i % w + 0.2, i / w + 0.2, 0.6, 0.6), COL_PLAN)
	if active():
		for b in view.buildings_layer.lots():
			if int(b["id"]) not in near:
				continue
			for s in view.buildings_layer.mask_outline(Vector2i(int(b["x"]), int(b["y"])), Vector2i(int(b["w"]), int(b["h"])), b.get("mask", PackedByteArray())):
				view.preview.draw_line(s[0], s[1], Color(0, 0, 0, 0.6), 0.36)
				view.preview.draw_line(s[0], s[1], COL_NEAR, 0.2)
	if not _dragging:
		return
	if mode == "remove":
		view.preview.draw_rect(Rect2(remove_rect()), COL_REMOVE)
		return
	for i in route:
		view.preview.draw_rect(Rect2(i % w, i / w, 1, 1), COL_ROUTE)
	if route.is_empty():
		view.preview.draw_line(Vector2(_from) + Vector2(0.5, 0.5), Vector2(_to) + Vector2(0.5, 0.5), COL_REMOVE, 0.4)
