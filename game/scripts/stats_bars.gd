class_name StatsBars
extends Control
## v0.97: søylediagram (statistikkvinduet). Bare visning.
## Loddrett (vertical = true): én stablet søyle per kategori (f.eks. år), stacks: [{name, color, values}] med én verdi per
## kategori. Vannrett: rader [{label, value, color, note}] (f.eks. arbeid eller ferdigheter), lengst først om sort = true.
## Pyramide (pyramid = true): rader [{label, left, right}] – menn til venstre, kvinner til høyre (alderspyramiden).

const FS := 12

var title := ""
var vertical := true
var pyramid := false
var labels: Array = []      # kategoriene (loddrett)
var stacks: Array = []      # loddrett
var rows: Array = []        # vannrett og pyramide
var left_name := "Men"
var right_name := "Women"
var left_color := Color(0.45, 0.65, 0.95)
var right_color := Color(0.95, 0.55, 0.65)
var max_value := -1.0       # fast skala (f.eks. 100 for ferdigheter); -1 = etter dataene
var empty_text := "Nothing to show yet."
var font: Font
var hover := -1


func _init() -> void:
	custom_minimum_size = Vector2(440, 210)
	mouse_filter = Control.MOUSE_FILTER_STOP
	size_flags_horizontal = Control.SIZE_EXPAND_FILL


func _ready() -> void:
	font = get_theme_default_font()


func set_stacks(new_labels: Array, new_stacks: Array) -> void:
	vertical = true
	pyramid = false
	labels = new_labels
	stacks = new_stacks
	queue_redraw()


func set_rows(new_rows: Array) -> void:
	vertical = false
	rows = new_rows
	queue_redraw()


func _gui_input(e: InputEvent) -> void:
	if e is InputEventMouseMotion:
		var i := _index_at(e.position)
		if i != hover:
			hover = i
			queue_redraw()


func _notification(what: int) -> void:
	if what == NOTIFICATION_MOUSE_EXIT and hover != -1:
		hover = -1
		queue_redraw()


func _top() -> float:
	return 40.0 if vertical or pyramid else 24.0


func _plot_rect() -> Rect2:
	var t := _top()
	if vertical:
		return Rect2(46, t, size.x - 56, size.y - t - 20)
	return Rect2(4, t, size.x - 8, size.y - t - 4)


func _count() -> int:
	return labels.size() if vertical else rows.size()


func _index_at(p: Vector2) -> int:
	var r := _plot_rect()
	var n := _count()
	if n == 0 or not r.has_point(p):
		return -1
	if vertical:
		return clampi(int((p.x - r.position.x) / r.size.x * n), 0, n - 1)
	if pyramid:   # fra toppen (eldst øverst)
		return clampi(int((p.y - r.position.y) / (r.size.y / n)), 0, n - 1)
	return clampi(int((p.y - r.position.y) / _row_h(r, n)), 0, n - 1) if p.y - r.position.y < _row_h(r, n) * n else -1


## Alle søylene er null (f.eks. ingen handel ennå)
func all_zero() -> bool:
	for st in stacks:
		for v in st["values"]:
			if float(v) > 0.0:
				return false
	return true


func _row_h(r: Rect2, n: int) -> float:
	return clampf(r.size.y / maxf(1, n), 10.0, 22.0)


func _draw() -> void:
	if title != "":
		draw_string(font, Vector2(4, 15), title, HORIZONTAL_ALIGNMENT_LEFT, -1, FS + 2, Color(0.95, 0.88, 0.7))
	var r := _plot_rect()
	draw_rect(r, Color(0, 0, 0, 0.25))
	if _count() == 0 or (vertical and not pyramid and all_zero()):   # v0.99: søyler med bare nuller er også tomme
		draw_string(font, r.position + Vector2(10, r.size.y * 0.5), empty_text, HORIZONTAL_ALIGNMENT_LEFT, -1, FS, Color(1, 1, 1, 0.7))
		return
	if vertical:
		_draw_vertical(r)
	elif pyramid:
		_draw_pyramid(r)
	else:
		_draw_rows(r)


func _draw_vertical(r: Rect2) -> void:
	var x := 4.0
	for s in stacks:   # forklaringen
		var nm: String = s["name"]
		var w := font.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, FS).x
		if x + w + 18 > size.x:
			break
		draw_rect(Rect2(x, 24, 10, 10), s["color"])
		draw_string(font, Vector2(x + 13, 33), nm, HORIZONTAL_ALIGNMENT_LEFT, -1, FS, s["color"])
		x += w + 24
	var n := labels.size()
	var totals := PackedFloat32Array()
	totals.resize(n)
	for s in stacks:
		var vals: Array = s["values"]
		for i in mini(n, vals.size()):
			totals[i] += float(vals[i])
	var whole := true
	for t in totals:
		whole = whole and absf(t - roundf(t)) < 0.001
	var ax := StatsGraph.axis(0.0, maxf(0.0, Array(totals).max() if n > 0 else 0.0), whole)
	var top := ax.y
	var tv := 0.0
	while tv <= top + ax.z * 0.01:
		var yy := r.end.y - tv / top * r.size.y
		draw_line(Vector2(r.position.x, yy), Vector2(r.end.x, yy), Color(1, 1, 1, 0.06))
		draw_string(font, Vector2(2, yy + 4), StatsGraph.short(tv), HORIZONTAL_ALIGNMENT_RIGHT, 40, FS - 1, Color(1, 1, 1, 0.7))
		tv += ax.z
	var bw := r.size.x / n
	var step := maxi(1, int(ceil(n / maxf(1.0, r.size.x / 36.0))))   # etikettene går ikke i hverandre
	for i in n:
		var y := r.end.y
		for s in stacks:
			var vals: Array = s["values"]
			var v := float(vals[i]) if i < vals.size() else 0.0
			if v <= 0.0:
				continue
			var h := v / top * r.size.y
			draw_rect(Rect2(r.position.x + i * bw + 1, y - h, maxf(1.0, bw - 2), h), s["color"])
			y -= h
		if i % step == 0:
			draw_string(font, Vector2(r.position.x + i * bw, r.end.y + 14), str(labels[i]), HORIZONTAL_ALIGNMENT_LEFT, -1, FS - 1,
				Color(1, 1, 1, 0.55))
	if hover >= 0 and hover < n:
		draw_rect(Rect2(r.position.x + hover * bw, r.position.y, bw, r.size.y), Color(1, 1, 1, 0.08))
		var lines: Array = [["%s – total %s" % [labels[hover], StatsGraph.short(totals[hover])], Color.WHITE]]
		for s in stacks:
			var vals: Array = s["values"]
			var v := float(vals[hover]) if hover < vals.size() else 0.0
			if v > 0.0:
				lines.append(["%s: %s" % [s["name"], StatsGraph.short(v)], s["color"]])
		_tip(r, r.position.x + (hover + 0.5) * bw, lines)


func _draw_rows(r: Rect2) -> void:
	var n := rows.size()
	var top := max_value
	if top <= 0.0:
		top = 1.0
		for row in rows:
			top = maxf(top, float(row["value"]))
	var rh := _row_h(r, n)
	var label_w := minf(170.0, r.size.x * 0.38)
	var note_w := 50.0   # plass til det lengste notatet etter søyla (v0.99: «sold 720, bought 0»)
	for row in rows:
		var note := str(row.get("note", StatsGraph.short(float(row["value"]))))
		note_w = maxf(note_w, font.get_string_size(note, HORIZONTAL_ALIGNMENT_LEFT, -1, FS - 1).x + 8.0)
	note_w = minf(note_w, r.size.x * 0.35)
	for i in n:
		var row: Dictionary = rows[i]
		var y := r.position.y + i * rh
		if y + rh > r.end.y + 1:
			break
		var c: Color = row.get("color", Color(0.75, 0.7, 0.55))
		draw_string(font, Vector2(r.position.x + 4, y + rh * 0.5 + 5), str(row["label"]), HORIZONTAL_ALIGNMENT_LEFT, label_w - 8, FS,
			Color(1, 1, 1, 0.85))
		var w := (r.size.x - label_w - note_w) * clampf(float(row["value"]) / top, 0.0, 1.0)
		draw_rect(Rect2(r.position.x + label_w, y + 2, maxf(1.0, w), rh - 4), c if hover != i else c.lightened(0.25))
		draw_string(font, Vector2(r.position.x + label_w + w + 4, y + rh * 0.5 + 5), str(row.get("note", StatsGraph.short(float(row["value"])))),
			HORIZONTAL_ALIGNMENT_LEFT, -1, FS - 1, Color(1, 1, 1, 0.75))


func _draw_pyramid(r: Rect2) -> void:
	draw_rect(Rect2(4, 24, 10, 10), left_color)
	draw_string(font, Vector2(17, 33), left_name, HORIZONTAL_ALIGNMENT_LEFT, -1, FS, left_color)
	draw_rect(Rect2(80, 24, 10, 10), right_color)
	draw_string(font, Vector2(93, 33), right_name, HORIZONTAL_ALIGNMENT_LEFT, -1, FS, right_color)
	var n := rows.size()
	var top := 1.0
	for row in rows:
		top = maxf(top, maxf(float(row["left"]), float(row["right"])))
	var rh := r.size.y / maxf(1, n)
	var mid := r.position.x + r.size.x * 0.5
	var half := r.size.x * 0.5 - 40
	for i in n:   # yngst nederst
		var row: Dictionary = rows[i]
		var y := r.end.y - (i + 1) * rh
		var lw := half * float(row["left"]) / top
		var rw := half * float(row["right"]) / top
		var hl := 0.25 if hover == n - 1 - i else 0.0
		draw_rect(Rect2(mid - 20 - lw, y + 1, lw, maxf(1.0, rh - 2)), left_color.lightened(hl))
		draw_rect(Rect2(mid + 20, y + 1, rw, maxf(1.0, rh - 2)), right_color.lightened(hl))
		if rh >= 10:
			draw_string(font, Vector2(mid - 20, y + rh * 0.5 + 5), str(row["label"]), HORIZONTAL_ALIGNMENT_CENTER, 40, FS - 2, Color(1, 1, 1, 0.7))
	if hover >= 0 and hover < n:
		var row: Dictionary = rows[n - 1 - hover]
		_tip(r, mid, [["Age %s" % row["label"], Color.WHITE], ["%s: %d" % [left_name, row["left"]], left_color],
			["%s: %d" % [right_name, row["right"]], right_color]])


func _tip(r: Rect2, x: float, lines: Array) -> void:
	var bw := 180.0
	var bx := x + 10 if x < r.position.x + r.size.x * 0.6 else x - bw - 10
	draw_rect(Rect2(bx, r.position.y + 4, bw, 16 * lines.size() + 6), Color(0.08, 0.07, 0.06, 0.92))
	for i in lines.size():
		draw_string(font, Vector2(bx + 6, r.position.y + 20 + 16 * i), lines[i][0], HORIZONTAL_ALIGNMENT_LEFT, bw - 10, FS, lines[i][1])
