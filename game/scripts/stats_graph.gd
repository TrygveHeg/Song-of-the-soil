class_name StatsGraph
extends Control
## v0.96/v0.97: linjediagram over bygdas historie (statistikkvinduet, tasten T). Bare visning.
## series: [{name, color, values: PackedFloat32Array}], days: dagnummer for hvert punkt (samme lengde).
## NAN i en serie er et hull (f.eks. «veddager» når ingen hus brenner ved).
## shared = true: alle seriene på samme skala (samme enhet, f.eks. varer); ellers får hver serie sin egen skala, og
## venstre akse viser tallene til den første synlige serien. Et klikk på et navn i forklaringen skjuler eller viser serien.

const DAYS_PER_YEAR := 365
const PAD_LEFT := 46.0
const PAD_BOTTOM := 20.0
const PAD_RIGHT := 10.0
const FS := 12

var title := ""
var shared := false
var unit := ""            # etter tallene i svevevinduet (f.eks. " °C")
var series: Array = []
var days := PackedInt32Array()
var hidden_series := {}          # navn → true for serier som er skjult
var font: Font
var hover := -1           # punktet under musa (-1 = ingen)
var _legend_rects: Array = []   # [Rect2, navn]


func _init() -> void:
	custom_minimum_size = Vector2(440, 210)
	mouse_filter = Control.MOUSE_FILTER_STOP
	size_flags_horizontal = Control.SIZE_EXPAND_FILL


func _ready() -> void:
	font = get_theme_default_font()


func set_data(new_days: PackedInt32Array, new_series: Array) -> void:
	days = new_days
	series = new_series
	if hover >= days.size():
		hover = -1
	queue_redraw()


func visible_series() -> Array:
	var out: Array = []
	for s in series:
		if not hidden_series.has(s["name"]):
			out.append(s)
	return out


func _gui_input(e: InputEvent) -> void:
	if e is InputEventMouseMotion:
		var i := _index_at(e.position.x)
		if i != hover:
			hover = i
			queue_redraw()
	elif e is InputEventMouseButton and e.pressed and e.button_index == MOUSE_BUTTON_LEFT:
		for lr in _legend_rects:
			if (lr[0] as Rect2).has_point(e.position):
				toggle(lr[1])
				accept_event()
				return


func toggle(name: String) -> void:
	if hidden_series.has(name):
		hidden_series.erase(name)
	else:
		hidden_series[name] = true
	queue_redraw()


func _notification(what: int) -> void:
	if what == NOTIFICATION_MOUSE_EXIT and hover != -1:
		hover = -1
		queue_redraw()


func _top() -> float:
	return 40.0 if title != "" else 22.0


func _plot_rect() -> Rect2:
	var t := _top()
	return Rect2(PAD_LEFT, t, size.x - PAD_LEFT - PAD_RIGHT, size.y - t - PAD_BOTTOM)


func _index_at(x: float) -> int:
	if days.size() < 2:
		return -1
	var r := _plot_rect()
	if x < r.position.x or x > r.end.x:
		return -1
	var d0 := days[0]
	var d1 := days[days.size() - 1]
	var day := d0 + (x - r.position.x) / r.size.x * maxf(1.0, d1 - d0)
	var best := 0
	for i in days.size():
		if absf(days[i] - day) < absf(days[best] - day):
			best = i
	return best


static func nice_max(v: float) -> float:
	if v <= 0.0:
		return 1.0
	var p := pow(10.0, floorf(log(v) / log(10.0)))
	for m in [1.0, 2.0, 2.5, 5.0, 10.0]:
		if v <= m * p:
			return m * p
	return 10.0 * p


## Aksen for verdiene: Vector3(lo, hi, steg) med runde steg (1, 2, 2,5 eller 5 × 10^k; bare hele tall når alle
## verdiene er hele), lo er 0 med mindre noe er negativt, og høyst omtrent fem streker
static func range_of(vals_list: Array) -> Vector3:
	var lo := 0.0
	var hi := 0.0
	var whole := true
	for vals: PackedFloat32Array in vals_list:
		for v in vals:
			if is_nan(v):
				continue
			lo = minf(lo, v)
			hi = maxf(hi, v)
			whole = whole and absf(v - roundf(v)) < 0.001
	return axis(lo, hi, whole)


static func axis(lo: float, hi: float, whole := false) -> Vector3:
	if hi - lo <= 0.0:
		hi = lo + (1.0 if not whole else 4.0)
	var raw := (hi - lo) / 4.0
	var p := pow(10.0, floorf(log(raw) / log(10.0)))
	var step := 10.0 * p
	for m in ([1.0, 2.0, 5.0] if whole else [1.0, 2.0, 2.5, 5.0]):
		if raw <= m * p:
			step = m * p
			break
	if whole:
		step = maxf(1.0, roundf(step))
	var a := floorf(lo / step) * step
	var b := ceilf(hi / step) * step
	return Vector3(a, maxf(b, a + step), step)


## Sann når alle seriene bare har nuller (eller hull)
static func all_zero(vals_list: Array) -> bool:
	for vals: PackedFloat32Array in vals_list:
		for v in vals:
			if not is_nan(v) and v != 0.0:
				return false
	return true


func _draw() -> void:
	_legend_rects.clear()
	var x := 4.0
	if title != "":
		draw_string(font, Vector2(4, 15), title, HORIZONTAL_ALIGNMENT_LEFT, -1, FS + 2, Color(0.95, 0.88, 0.7))
	# Forklaringen: et klikk skjuler eller viser serien
	var ly := 33.0 if title != "" else 15.0
	for s in series:
		var nm: String = s["name"]
		var w := font.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, FS).x
		if x + w + 18 > size.x:
			break
		var off := hidden_series.has(nm)
		var c: Color = s["color"]
		draw_rect(Rect2(x, ly - 9, 10, 10), c if not off else Color(c, 0.25), not off)
		draw_string(font, Vector2(x + 13, ly), nm, HORIZONTAL_ALIGNMENT_LEFT, -1, FS, Color(c, 0.35) if off else c)
		_legend_rects.append([Rect2(x, ly - 12, w + 16, 16), nm])
		x += w + 26
	var r := _plot_rect()
	draw_rect(r, Color(0, 0, 0, 0.25))
	var vis := visible_series()
	if days.size() < 2 or vis.is_empty():
		draw_string(font, r.position + Vector2(10, r.size.y * 0.5), "No history yet – the first point comes after 10 days."
			if days.size() < 2 else "Click a name above to show it.", HORIZONTAL_ALIGNMENT_LEFT, -1, FS, Color(1, 1, 1, 0.7))
		return
	var d0 := days[0]
	var d1 := days[days.size() - 1]
	var span := maxf(1.0, d1 - d0)
	# Årslinjer (hvert år, eller sjeldnere når det er mange)
	var years := int(span / DAYS_PER_YEAR) + 1
	var fit := maxi(1, int(r.size.x / 58.0))   # så mange årstall får plass uten å gå i hverandre
	var step := 1
	for m in [1, 2, 5, 10, 20, 50, 100]:
		step = m
		if years / m <= fit:
			break
	for y in range(int(ceil(d0 / float(DAYS_PER_YEAR))), int(d1 / float(DAYS_PER_YEAR)) + 1):
		if y % step != 0:
			continue
		var xx := r.position.x + (y * DAYS_PER_YEAR - d0) / span * r.size.x
		draw_line(Vector2(xx, r.position.y), Vector2(xx, r.end.y), Color(1, 1, 1, 0.12))
		draw_string(font, Vector2(xx + 2, r.end.y + 14), "Year %d" % (y + 1), HORIZONTAL_ALIGNMENT_LEFT, -1, FS - 1, Color(1, 1, 1, 0.55))
	var all_vals: Array = []
	for s in vis:
		all_vals.append(s["values"])
	if all_zero(all_vals):
		draw_string(font, r.position + Vector2(10, r.size.y * 0.5), "Nothing yet – all zero.", HORIZONTAL_ALIGNMENT_LEFT, -1, FS,
			Color(1, 1, 1, 0.6))
		return
	# Skalaene
	var ranges := {}
	if shared:
		var all: Array = []
		for s in vis:
			all.append(s["values"])
		var rg := range_of(all)
		for s in vis:
			ranges[s["name"]] = rg
	else:
		for s in vis:
			ranges[s["name"]] = range_of([s["values"]])
	var first: Dictionary = vis[0]
	var frg: Vector3 = ranges[first["name"]]
	var v := frg.x
	while v <= frg.y + frg.z * 0.01:
		var yy := r.end.y - (v - frg.x) / (frg.y - frg.x) * r.size.y
		draw_line(Vector2(r.position.x, yy), Vector2(r.end.x, yy), Color(1, 1, 1, 0.06))
		draw_string(font, Vector2(2, yy + 4), short(v), HORIZONTAL_ALIGNMENT_RIGHT, PAD_LEFT - 6, FS - 1,
			Color(1, 1, 1, 0.8) if shared else first["color"])
		v += frg.z
	if frg.x < 0.0:   # nullinja
		var zy := r.end.y - (0.0 - frg.x) / (frg.y - frg.x) * r.size.y
		draw_line(Vector2(r.position.x, zy), Vector2(r.end.x, zy), Color(1, 1, 1, 0.3))
	for s in vis:
		var vals: PackedFloat32Array = s["values"]
		var rg: Vector3 = ranges[s["name"]]
		var pts := PackedVector2Array()
		for i in mini(vals.size(), days.size()):
			if is_nan(vals[i]):
				_line(pts, s["color"])
				pts.clear()
				continue
			pts.append(Vector2(r.position.x + (days[i] - d0) / span * r.size.x,
				r.end.y - clampf((vals[i] - rg.x) / maxf(0.0001, rg.y - rg.x), 0.0, 1.0) * r.size.y))
		_line(pts, s["color"])
	if hover >= 0:
		var hx := r.position.x + (days[hover] - d0) / span * r.size.x
		draw_line(Vector2(hx, r.position.y), Vector2(hx, r.end.y), Color(1, 1, 1, 0.5))
		var lines: Array = [["Year %d, day %d" % [days[hover] / DAYS_PER_YEAR + 1, days[hover] % DAYS_PER_YEAR + 1], Color.WHITE]]
		for s in vis:
			var vals: PackedFloat32Array = s["values"]
			if hover < vals.size():
				lines.append(["%s: %s%s" % [s["name"], "–" if is_nan(vals[hover]) else short(vals[hover]), unit], s["color"]])
		var bw := 190.0
		var bx := hx + 8 if hx < r.position.x + r.size.x * 0.6 else hx - bw - 8
		draw_rect(Rect2(bx, r.position.y + 4, bw, 16 * lines.size() + 6), Color(0.08, 0.07, 0.06, 0.92))
		for i in lines.size():
			draw_string(font, Vector2(bx + 6, r.position.y + 20 + 16 * i), lines[i][0], HORIZONTAL_ALIGNMENT_LEFT, bw - 10, FS, lines[i][1])


func _line(pts: PackedVector2Array, c: Color) -> void:
	if pts.size() >= 2:
		draw_polyline(pts, c, 2.0, true)
	elif pts.size() == 1:
		draw_circle(pts[0], 2.0, c)


static func short(v: float) -> String:
	if absf(v) >= 10000.0:
		return "%dk" % roundi(v / 1000.0)
	if absf(v) >= 1000.0:
		return "%.1fk" % (v / 1000.0)
	if absf(v) < 10.0 and absf(v - roundf(v)) > 0.01:
		return "%.1f" % v if absf(v) >= 1.0 else "%.2f" % v
	return "%d" % roundi(v)
