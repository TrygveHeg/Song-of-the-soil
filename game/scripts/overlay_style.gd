extends RefCounted
## Farger og tegnforklaring for overleggene (kontinentkartet og dalen). Et overlegg er
## [visningsnavn, lag, lo, hi, stil]; stilen er en fargeskala i SCALES eller «kat:navn» for kodelag med
## én farge per kategori (CATEGORY_COLORS). Navnene på kategoriene gir visningen selv (fra SotsWorld/SotsValley).

const SHADER := preload("res://shaders/overlay.gdshader")

## Fargeskalaer fra lav til høy verdi
const SCALES := {
	"mengde": [Color(0.16, 0.12, 0.30), Color(0.18, 0.40, 0.55), Color(0.30, 0.66, 0.45), Color(0.96, 0.88, 0.32)],
	"hoyde": [Color(0.20, 0.42, 0.22), Color(0.62, 0.62, 0.30), Color(0.55, 0.40, 0.25), Color(0.96, 0.96, 0.98)],
	"temperatur": [Color(0.20, 0.30, 0.78), Color(0.85, 0.86, 0.86), Color(0.85, 0.28, 0.16)],
	"vann": [Color(0.93, 0.95, 0.98), Color(0.45, 0.66, 0.90), Color(0.06, 0.20, 0.55)],
	"gronn": [Color(0.93, 0.90, 0.75), Color(0.55, 0.72, 0.35), Color(0.08, 0.35, 0.12)],
	"fare": [Color(0.96, 0.95, 0.80), Color(0.98, 0.70, 0.25), Color(0.72, 0.10, 0.08)],
	"helning": [Color(0.95, 0.95, 0.90), Color(0.70, 0.55, 0.40), Color(0.25, 0.15, 0.10)],
	"ja_nei": [Color(0.20, 0.18, 0.22), Color(0.95, 0.82, 0.30)],
}

## Én farge per kode, i kodenes rekkefølge
const CATEGORY_COLORS := {
	"biome": [Color(0.10, 0.25, 0.55), Color(0.35, 0.60, 0.85), Color(0.95, 0.97, 1.00), Color(0.62, 0.62, 0.60),
		Color(0.62, 0.78, 0.45), Color(0.10, 0.35, 0.18), Color(0.30, 0.58, 0.25), Color(0.45, 0.40, 0.22),
		Color(0.85, 0.85, 0.40), Color(0.38, 0.38, 0.40), Color(0.90, 0.82, 0.58)],
	"region": [Color(0.10, 0.25, 0.55), Color(0.20, 0.62, 0.60), Color(0.90, 0.78, 0.30), Color(0.55, 0.40, 0.75),
		Color(0.70, 0.30, 0.28)],
	"rock": [Color(0.70, 0.62, 0.55), Color(0.85, 0.55, 0.55), Color(0.35, 0.40, 0.48), Color(0.35, 0.58, 0.40),
		Color(0.90, 0.90, 0.80), Color(0.88, 0.72, 0.45)],
	"ground": [Color(0.10, 0.25, 0.55), Color(0.35, 0.60, 0.85), Color(0.30, 0.50, 0.90), Color(0.45, 0.45, 0.47),
		Color(0.84, 0.70, 0.50), Color(0.66, 0.70, 0.52), Color(0.70, 0.45, 0.30), Color(0.55, 0.62, 0.30),
		Color(0.40, 0.36, 0.20), Color(0.92, 0.84, 0.60), Color(0.95, 0.97, 1.00)],
	"vegetation": [Color(0.55, 0.55, 0.55), Color(0.30, 0.60, 0.25), Color(0.10, 0.35, 0.18), Color(0.62, 0.78, 0.45),
		Color(0.85, 0.85, 0.40), Color(0.60, 0.45, 0.62), Color(0.45, 0.40, 0.22), Color(0.95, 0.97, 1.00)],
}


static func is_category(style: String) -> bool:
	return style.begins_with("kat:")


static func _scale_texture(style: String) -> Texture2D:
	var cols: Array = SCALES.get(style, SCALES["mengde"])
	var offs := PackedFloat32Array()
	var pcs := PackedColorArray()
	for i in cols.size():
		offs.append(float(i) / float(cols.size() - 1))
		pcs.append(cols[i])
	var g := Gradient.new()
	g.offsets = offs
	g.colors = pcs
	var t := GradientTexture1D.new()
	t.gradient = g
	t.width = 256
	return t


static func _category_texture(key: String, n: int) -> Texture2D:
	var cols: Array = CATEGORY_COLORS.get(key, [])
	var img := Image.create(maxi(1, n), 1, false, Image.FORMAT_RGBA8)
	for i in n:
		img.set_pixel(i, 0, cols[i] if i < cols.size() else Color.from_hsv(fmod(i * 0.618, 1.0), 0.55, 0.85))
	return ImageTexture.create_from_image(img)


## Materialet for overlegget o (kategorinavnene trengs for antallet kategorier)
static func material(o: Array, names: PackedStringArray = PackedStringArray()) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = SHADER
	var style: String = o[4] if o.size() > 4 else "mengde"
	if is_category(style):
		var n := maxi(names.size(), int(o[3]) + 1)
		m.set_shader_parameter("categories", n)
		m.set_shader_parameter("palette", _category_texture(style.substr(4), n))
	else:
		m.set_shader_parameter("categories", 0)
		m.set_shader_parameter("palette", _scale_texture(style))
	return m


static func _num(v: float) -> String:
	return str(int(v)) if is_equal_approx(v, roundf(v)) else "%.1f" % v


## v0.85: en verdi i tegnforklaringen (andeler som prosent, ellers tall med enhet)
static func value_text(v: float, opts: Dictionary) -> String:
	if opts.get("frac", false):
		return "%d %%" % roundi(v * 100.0)
	return _num(snappedf(v, 0.1) if absf(v) < 10.0 else roundf(v)) + String(opts.get("unit", ""))


## v0.85: runde tall for skalaen (1, 2, 2,5, 5 × tierpotens)
static func nice_ceil(v: float) -> float:
	if v <= 0.0:
		return 0.0
	var mag := pow(10.0, floorf(log(v) / log(10.0)))
	for f in [1.0, 2.0, 2.5, 5.0, 10.0]:
		if f * mag >= v - 1e-9:
			return f * mag
	return 10.0 * mag


## v0.85: en forklarende linje under skalaen
static func add_note(box: VBoxContainer, text: String) -> void:
	box.visible = true
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size = Vector2(220, 0)
	l.add_theme_font_size_override("font_size", 12)
	box.add_child(l)


## Fyller box med tegnforklaringen for overlegget o (tom for «Ingen»)
static func fill_legend(box: VBoxContainer, o: Array, names: PackedStringArray = PackedStringArray()) -> void:
	for c in box.get_children():
		box.remove_child(c)
		c.queue_free()
	box.visible = o[1] != ""
	if not box.visible:
		return
	var style: String = o[4] if o.size() > 4 else "mengde"
	if is_category(style):
		var key := style.substr(4)
		var cols: Array = CATEGORY_COLORS.get(key, [])
		var grid := GridContainer.new()
		grid.columns = 2
		box.add_child(grid)
		for i in names.size():
			var sw := ColorRect.new()
			sw.custom_minimum_size = Vector2(14, 14)
			sw.color = cols[i] if i < cols.size() else Color.from_hsv(fmod(i * 0.618, 1.0), 0.55, 0.85)
			sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			grid.add_child(sw)
			var l := Label.new()
			l.text = names[i]
			l.add_theme_font_size_override("font_size", 12)
			grid.add_child(l)
		return
	var bar := TextureRect.new()
	bar.texture = _scale_texture(style)
	bar.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	bar.stretch_mode = TextureRect.STRETCH_SCALE
	bar.custom_minimum_size = Vector2(0, 12)
	box.add_child(bar)
	var row := HBoxContainer.new()
	box.add_child(row)
	var lo := Label.new()
	var hi := Label.new()
	var unit_frac: bool = is_equal_approx(float(o[2]), 0.0) and is_equal_approx(float(o[3]), 1.0)
	lo.text = "little" if unit_frac else _num(float(o[2]))
	hi.text = "much" if unit_frac else _num(float(o[3])) + " or more"
	if o.size() > 5 and o[5] is Dictionary:   # v0.85: skala etter dalen
		var opts: Dictionary = o[5]
		lo.text = value_text(float(o[2]), opts)
		hi.text = value_text(float(o[3]), opts) + (" or more" if opts.get("more", false) else "")
	if style == "ja_nei":
		lo.text = "no"
		hi.text = "yes"
	for l in [lo, hi]:
		l.add_theme_font_size_override("font_size", 12)
	lo.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(lo)
	row.add_child(hi)
