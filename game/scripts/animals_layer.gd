extends Node2D
## Dyr som rusler (spilletest): kyr og sauer er tall per fjøs i simuleringen, ikke agenter. Her får hvert dyr en
## figur som går sakte mellom tilfeldige punkter i et beite rundt fjøset (tunet foran døra), på setervollen eller
## rundt lageret (kyr uten fjøs). Bare visning: ingenting her påvirker simuleringen. Står still når spillet er på pause.

const ITEMS := preload("res://assets/items_atlas.png")
const COW_ITEM := 7     # buildings_layer.Item.COW
const SHEEP_ITEM := 16  # buildings_layer.Item.SHEEP
const GOAT_ITEM := 18   # M35: buildings_layer.Item.GOAT, PIG, HORSE
const PIG_ITEM := 19
const HORSE_ITEM := 20
const WALK := 0.25      # ruter per sekund ved 1×
const MAX_STEP := 0.5   # ruter per bilde (høy fart skal ikke teleportere dyrene)

var drover := {}        # M73: driftekaren og dyra han driver (get_drover)
var speed := 1          # settes av dalvisningen (0 = pause)
var _herds: Array = []                 # [{key, area: Rect2, n, item, size}]
var _animals := {}                     # "nøkkel:i" -> {pos, target, wait, color}
var _occupied: Callable                # (x, y) -> bool: rute med bygg (dyrene går ikke dit)
var _rng := RandomNumberGenerator.new()


func _ready() -> void:
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_rng.seed = 1234


## Flokkene fra byggene. occupied(x, y) sier om ruta har et bygg som ikke er beite.
func refresh(buildings: Array, loose_cows: int, occupied: Callable) -> void:
	_occupied = occupied
	_herds.clear()
	for b in buildings:
		if b["state"] != "ferdig":
			continue
		var n := int(b.get("cows", 0))
		if n <= 0:
			continue
		var r := Rect2(b["x"], b["y"], b["w"], b["h"])
		match b["type"]:
			"fjos":
				_herds.append({"key": "f%d" % b["id"], "area": _yard(r, 3.0), "n": n, "item": COW_ITEM, "size": 1.0})
			"sauefjos":
				_herds.append({"key": "s%d" % b["id"], "area": _yard(r, 3.0), "n": n, "item": SHEEP_ITEM, "size": 0.7})
			"geitefjos":   # M35
				_herds.append({"key": "g%d" % b["id"], "area": _yard(r, 3.0), "n": n, "item": GOAT_ITEM, "size": 0.65})
			"grisehus":   # griser i innhegningen foran huset
				_herds.append({"key": "p%d" % b["id"], "area": Rect2(r.position.x, r.position.y + r.size.y * 0.7, r.size.x, r.size.y * 0.3 + 1.2).grow(-0.3),
					"n": n, "item": PIG_ITEM, "size": 0.6})
			"stall":
				_herds.append({"key": "h%d" % b["id"], "area": _yard(r, 4.0), "n": n, "item": HORSE_ITEM, "size": 1.1})
			"seter":
				_herds.append({"key": "v%d" % b["id"], "area": r.grow(-0.6), "n": mini(n, 12), "item": COW_ITEM, "size": 1.0})
	if loose_cows > 0 and not buildings.is_empty():
		var st: Dictionary = buildings[0]
		var r := Rect2(st["x"], st["y"], st["w"], st["h"])
		_herds.append({"key": "l", "area": r.grow(4.0), "n": loose_cows, "item": COW_ITEM, "size": 1.0})
	# Dyr som ikke lenger finnes, glemmes
	var keep := {}
	for h in _herds:
		for i in h["n"]:
			keep["%s:%d" % [h["key"], i]] = true
	for k in _animals.keys():
		if not keep.has(k):
			_animals.erase(k)
	queue_redraw()


## Tunet: et belte rundt bygget, bredest foran døra (sørsiden)
func _yard(r: Rect2, depth: float) -> Rect2:
	return Rect2(r.position.x - 1.5, r.position.y - 1.0, r.size.x + 3.0, r.size.y + 1.0 + depth)


func _free(p: Vector2) -> bool:
	return not _occupied.is_valid() or not _occupied.call(int(floor(p.x)), int(floor(p.y)))


func _pick(area: Rect2) -> Vector2:
	for t in 8:
		var p := area.position + Vector2(_rng.randf() * area.size.x, _rng.randf() * area.size.y)
		if _free(p):
			return p
	return Vector2(-1, -1)


func _process(delta: float) -> void:
	if _herds.is_empty():
		if drover.has("pos"):
			queue_redraw()
		return
	var dt := delta * speed
	for h in _herds:
		var area: Rect2 = h["area"]
		for i in h["n"]:
			var key := "%s:%d" % [h["key"], i]
			var a: Dictionary = _animals.get(key, {})
			if a.is_empty():
				var p := _pick(area)
				if p.x < 0:
					continue
				a = {"pos": p, "target": p, "wait": _rng.randf() * 6.0, "color": _rng.randi() % 4, "angle": _rng.randf() * TAU}
				_animals[key] = a
			if dt <= 0.0:
				continue
			if a["wait"] > 0.0:
				a["wait"] -= dt
				continue
			var pos: Vector2 = a["pos"]
			var to: Vector2 = a["target"] - pos
			var step := minf(WALK * dt, MAX_STEP)
			if to.length() <= step:
				a["pos"] = a["target"]
				a["wait"] = 2.0 + _rng.randf() * 8.0   # beiter en stund
				var nt := _pick(area)
				if nt.x >= 0 and nt.distance_to(a["target"]) < 4.0:   # korte rusleturer
					a["target"] = nt
				elif nt.x >= 0:
					a["target"] = a["target"].lerp(nt, 4.0 / nt.distance_to(a["target"]))
				continue
			var nxt := pos + to.normalized() * step
			if not _free(nxt):   # et bygg i veien: velg et nytt mål
				a["wait"] = 1.0
				var nt2 := _pick(area)
				if nt2.x >= 0:
					a["target"] = nt2
				continue
			# Snur seg mot retningen den går (bildet ser mot øst), litt etter litt
			a["angle"] = lerp_angle(float(a["angle"]), to.angle(), minf(1.0, dt * 3.0))
			a["pos"] = nxt
	queue_redraw()


## M73: driftekaren går først, og dyra følger etter i en liten flokk
func _draw_drover() -> void:
	if not drover.has("pos"):
		return
	var pos: Vector2 = drover["pos"]
	var dir: Vector2 = (drover["to"] - pos).normalized() if drover["to"] != pos else Vector2.RIGHT
	draw_set_transform(pos, dir.angle(), Vector2.ONE)
	draw_circle(Vector2(0.05, 0.06), 0.3, Color(0, 0, 0, 0.3))
	draw_circle(Vector2.ZERO, 0.28, Color("5a4630"))
	draw_circle(Vector2.ZERO, 0.17, Color("2f2a24"))
	draw_line(Vector2(0.1, 0.3), Vector2(0.75, 0.3), Color("9a7b4f"), 0.07)
	var kinds: PackedInt32Array = drover["animals"]
	var items := [COW_ITEM, SHEEP_ITEM, GOAT_ITEM, PIG_ITEM, HORSE_ITEM]
	var sizes := [1.0, 0.7, 0.65, 0.6, 1.1]
	for i in kinds.size():
		var s: float = sizes[kinds[i]]
		var at := pos - dir * (1.0 + 0.55 * i) + dir.orthogonal() * (0.45 if i % 2 == 0 else -0.45)
		draw_set_transform(at, dir.angle(), Vector2.ONE)
		draw_texture_rect_region(ITEMS, Rect2(Vector2(-s, -s) * 0.5, Vector2(s, s)), Rect2(items[kinds[i]] * 64, (i % 4) * 64, 64, 64))


func _draw() -> void:
	_draw_drover()
	for h in _herds:
		var s: float = h["size"]
		for i in h["n"]:
			var a: Dictionary = _animals.get("%s:%d" % [h["key"], i], {})
			if a.is_empty():
				continue
			var src := Rect2(h["item"] * 64, int(a["color"]) * 64, 64, 64)
			draw_set_transform(a["pos"], float(a["angle"]), Vector2.ONE)   # dreid mot retningen den går
			draw_texture_rect_region(ITEMS, Rect2(Vector2(-s, -s) * 0.5, Vector2(s, s)), src)
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
