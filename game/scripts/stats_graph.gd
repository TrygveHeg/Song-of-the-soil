class_name StatsGraph
extends Control
## v0.96: linjediagram over bygdas historie (statistikkvinduet, tasten T). Bare visning.
## series: [{name, color, values: PackedFloat32Array}], days: dagnummer for hvert punkt (samme lengde).
## Hver graf får egen skala (0 … største verdi), så folketall og veddager kan stå i samme diagram;
## venstre akse viser tallene til den første valgte serien.

const DAYS_PER_YEAR := 365
const PAD_LEFT := 44.0
const PAD_BOTTOM := 22.0
const PAD_TOP := 8.0
const PAD_RIGHT := 10.0

var series: Array = []
var days := PackedInt32Array()
var font: Font
var hover := -1   # punktet under musa (-1 = ingen)


func _ready() -> void:
	custom_minimum_size = Vector2(560, 260)
	mouse_filter = Control.MOUSE_FILTER_STOP
	font = get_theme_default_font()


func set_data(new_days: PackedInt32Array, new_series: Array) -> void:
	days = new_days
	series = new_series
	queue_redraw()


func _gui_input(e: InputEvent) -> void:
	if e is InputEventMouseMotion:
		var i := _index_at(e.position.x)
		if i != hover:
			hover = i
			queue_redraw()


func _notification(what: int) -> void:
	if what == NOTIFICATION_MOUSE_EXIT and hover != -1:
		hover = -1
		queue_redraw()


func _plot_rect() -> Rect2:
	return Rect2(PAD_LEFT, PAD_TOP, size.x - PAD_LEFT - PAD_RIGHT, size.y - PAD_TOP - PAD_BOTTOM)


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


func _draw() -> void:
	var r := _plot_rect()
	draw_rect(r, Color(0, 0, 0, 0.25))
	var fs := 12
	if days.size() < 2 or series.is_empty():
		draw_string(font, r.position + Vector2(10, r.size.y * 0.5), "No history yet – the first point comes after 10 days.",
			HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(1, 1, 1, 0.7))
		return
	var d0 := days[0]
	var d1 := days[days.size() - 1]
	var span := maxf(1.0, d1 - d0)
	# Årslinjer
	var y0 := int(ceil(d0 / float(DAYS_PER_YEAR)))
	for y in range(y0, int(d1 / float(DAYS_PER_YEAR)) + 1):
		var x := r.position.x + (y * DAYS_PER_YEAR - d0) / span * r.size.x
		draw_line(Vector2(x, r.position.y), Vector2(x, r.end.y), Color(1, 1, 1, 0.12))
		draw_string(font, Vector2(x + 2, r.end.y + 15), "Year %d" % (y + 1), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(1, 1, 1, 0.6))
	# Venstre akse: den første seriens skala
	var first: Dictionary = series[0]
	var top := nice_max(_max_of(first["values"]))
	for k in 5:
		var v := top * k / 4.0
		var yy := r.end.y - r.size.y * k / 4.0
		draw_line(Vector2(r.position.x, yy), Vector2(r.end.x, yy), Color(1, 1, 1, 0.06))
		draw_string(font, Vector2(2, yy + 4), _short(v), HORIZONTAL_ALIGNMENT_LEFT, PAD_LEFT - 4, fs, first["color"])
	for s in series:
		var vals: PackedFloat32Array = s["values"]
		var m := nice_max(_max_of(vals))
		var pts := PackedVector2Array()
		for i in mini(vals.size(), days.size()):
			pts.append(Vector2(r.position.x + (days[i] - d0) / span * r.size.x, r.end.y - clampf(vals[i] / m, 0.0, 1.0) * r.size.y))
		if pts.size() >= 2:
			draw_polyline(pts, s["color"], 2.0, true)
	if hover >= 0:
		var hx := r.position.x + (days[hover] - d0) / span * r.size.x
		draw_line(Vector2(hx, r.position.y), Vector2(hx, r.end.y), Color(1, 1, 1, 0.5))
		var lines: Array[String] = ["Year %d, day %d" % [days[hover] / DAYS_PER_YEAR + 1, days[hover] % DAYS_PER_YEAR + 1]]
		for s in series:
			var vals: PackedFloat32Array = s["values"]
			if hover < vals.size():
				lines.append("%s: %s" % [s["name"], _short(vals[hover])])
		var bx := hx + 8 if hx < r.position.x + r.size.x * 0.6 else hx - 170
		draw_rect(Rect2(bx, r.position.y + 4, 162, 16 * lines.size() + 6), Color(0.08, 0.07, 0.06, 0.9))
		for i in lines.size():
			var c: Color = Color.WHITE if i == 0 else series[i - 1]["color"]
			draw_string(font, Vector2(bx + 6, r.position.y + 20 + 16 * i), lines[i], HORIZONTAL_ALIGNMENT_LEFT, 156, fs, c)


static func _max_of(vals: PackedFloat32Array) -> float:
	var m := 0.0
	for v in vals:
		m = maxf(m, v)
	return m


static func _short(v: float) -> String:
	if absf(v) >= 1000.0:
		return "%.1fk" % (v / 1000.0)
	if absf(v) < 10.0 and absf(v - roundf(v)) > 0.01:
		return "%.2f" % v
	return "%d" % roundi(v)
