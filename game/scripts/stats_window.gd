class_name StatsWindow
extends PanelContainer
## v0.97: statistikkvinduet (tasten T): faner med grafer over bygdas historie (ett punkt hver tiende dag, fra
## SotsSettlement.get_history) og søyler laget av folkelista (get_roster), byggene og personene. Bare visning.
## Grafene oppdateres bare når vinduet er åpent og det har kommet et nytt punkt (eller fanen eller tidsrommet endres).

const C_PEOPLE := Color(0.95, 0.85, 0.55)
const C_FOOD := Color(0.55, 0.85, 0.45)
const C_WOOD := Color(0.95, 0.55, 0.3)
const C_HAY := Color(0.85, 0.8, 0.4)
const C_MOOD := Color(0.6, 0.75, 1.0)
const PALETTE := [Color(0.95, 0.8, 0.45), Color(0.55, 0.85, 0.45), Color(0.45, 0.7, 0.95), Color(0.95, 0.55, 0.35),
	Color(0.8, 0.55, 0.95), Color(0.6, 0.9, 0.85), Color(0.95, 0.5, 0.65), Color(0.75, 0.75, 0.75)]
## Dødsårsakene (get_roster «cause») i grupper som i historikken
const CAUSES := [["Hunger", ["hunger", "hunger and cold"], Color(0.9, 0.7, 0.3)], ["Cold", ["cold"], Color(0.5, 0.75, 1.0)],
	["Old age", ["old age"], Color(0.7, 0.7, 0.7)], ["Sickness", ["sickness"], Color(0.6, 0.85, 0.45)],
	["Accident", ["avalanche", "landslide", "rockfall", "fire", "drowning"], Color(0.95, 0.45, 0.4)]]
const RANGES := [["All years", 0], ["Last 20 years", 20], ["Last 5 years", 5], ["Last year", 1]]
const TABS := ["Overview", "People", "Deaths", "Food", "Production", "Materials", "Animals", "Trade", "Work", "Weather"]
## v0.99: det som er laget i bygda per år (fra tall som bare vokser i historikken): [overskrift, nøkkel, [[navn, kolonne, farge]]]
const MADE_BARS := [
	["Harvest per year", "harvest", [["Grain", "made_grain", Color(0.95, 0.8, 0.45)], ["Potatoes", "made_potatoes",
		Color(0.95, 0.5, 0.65)], ["Flax", "made_flax", Color(0.6, 0.75, 0.95)], ["Hay", "made_hay", Color(0.85, 0.8, 0.4)]]],
	["Food from animals, fishing and hunting per year", "made_food", [["Cheese", "made_cheese", Color(0.55, 0.85, 0.45)],
		["Fish", "made_fish", Color(0.45, 0.7, 0.95)], ["Meat", "made_meat", Color(0.95, 0.55, 0.35)]]],
	["Timber, firewood, stone and planks per year", "made_mat", [["Timber", "made_timber", Color(0.75, 0.55, 0.35)],
		["Firewood", "made_firewood", Color(0.95, 0.55, 0.3)], ["Stone", "made_stone", Color(0.7, 0.7, 0.75)],
		["Planks", "made_planks", Color(0.95, 0.8, 0.55)]]],
	["Iron, wool and clothes per year", "made_craft", [["Iron", "made_iron", Color(0.65, 0.7, 0.8)], ["Wool", "made_wool",
		Color(0.95, 0.95, 0.85)], ["Clothes", "made_clothes", Color(0.85, 0.55, 0.85)]]],
	["Goods traded with the merchant per year", "trade_year", [["Sold", "sold", Color(0.95, 0.8, 0.45)],
		["Bought", "bought", Color(0.55, 0.7, 0.95)]]],
	["Money from the merchant per year", "money_year", [["Earned", "income", Color(0.95, 0.85, 0.4)],
		["Spent", "spent", Color(0.95, 0.5, 0.4)]]],
]

var view: Node                  # valley_view (settlement kan byttes ved lasting)
var tabs: TabContainer
var range_pick: OptionButton
var summary_label: Label
var graphs := {}                # nøkkel → StatsGraph
var bars := {}                  # nøkkel → StatsBars
var _defs := {}                 # graf → [[navn, nøkkel, farge, skala], …]
var _last_day := -2
var _last_tab := -1
var _range := 0
var export_note: Label          # v0.99: hvor CSV-fila ble skrevet


static func create(owner_view: Node) -> StatsWindow:
	var w := StatsWindow.new()
	w.view = owner_view
	w._build()
	return w


func _settlement() -> SotsSettlement:
	return view.settlement if view != null else null


func _build() -> void:
	name = "StatsWindow"
	visible = false
	set_anchors_preset(Control.PRESET_CENTER)
	offset_left = -500.0
	offset_right = 500.0
	offset_top = -340.0
	offset_bottom = 340.0
	var box := VBoxContainer.new()
	add_child(box)
	var head := HBoxContainer.new()
	box.add_child(head)
	var title := Label.new()
	title.text = "Statistics"
	title.add_theme_font_size_override("font_size", 20)
	head.add_child(title)
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(gap)
	var rl := Label.new()
	rl.text = "Show:"
	head.add_child(rl)
	range_pick = OptionButton.new()
	range_pick.focus_mode = Control.FOCUS_NONE
	for r in RANGES:
		range_pick.add_item(r[0])
	range_pick.item_selected.connect(func(i: int): set_range(i))
	head.add_child(range_pick)
	var export := Button.new()   # v0.99: tallene til et regneark
	export.text = "Export CSV"
	export.tooltip_text = "Write all the numbers (one row every ten days) to a CSV file for a spreadsheet"
	export.focus_mode = Control.FOCUS_NONE
	export.pressed.connect(func(): export_csv())
	head.add_child(export)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): view.show_stats(false))
	head.add_child(close)
	tabs = TabContainer.new()
	tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tabs.custom_minimum_size = Vector2(980, 600)
	tabs.tab_changed.connect(func(_t: int): refresh(true))
	box.add_child(tabs)
	var hint := Label.new()
	hint.text = "Point at a graph to read the values; click a name above a graph to hide or show it."
	hint.add_theme_font_size_override("font_size", 12)
	hint.modulate = Color(1, 1, 1, 0.6)
	box.add_child(hint)
	export_note = Label.new()
	export_note.add_theme_font_size_override("font_size", 12)
	export_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(export_note)

	var g := _tab("Overview")
	summary_label = Label.new()
	summary_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	summary_label.custom_minimum_size = Vector2(440, 210)
	summary_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	summary_label.add_theme_font_size_override("font_size", 14)
	g.add_child(summary_label)
	_graph(g, "people", "People", true, [["People", "people", C_PEOPLE], ["Homeless", "homeless", Color(0.95, 0.45, 0.4)]])
	_graph(g, "supply", "Days the stores last", true, [["Food", "food_days", C_FOOD], ["Firewood", "firewood_days", C_WOOD],
		["Hay", "hay_days", C_HAY]])
	_graph(g, "mood", "Mood and health", false, [["Mood (%)", "mood", C_MOOD, 100.0], ["Sick", "sick", Color(0.6, 0.85, 0.45)],
		["Grieving", "grieving", Color(0.8, 0.8, 0.8)]])

	g = _tab("People")
	_graph(g, "ages", "People by age", true, [["Adults", "adults", C_PEOPLE], ["Children", "children", Color(0.55, 0.85, 0.45)],
		["Elders", "elders", Color(0.75, 0.75, 0.75)], ["All", "people", Color(1, 1, 1, 0.6)]])
	_bars(g, "pyramid", "Age pyramid (now)")
	bars["pyramid"].pyramid = true
	bars["pyramid"].vertical = false
	_bars(g, "born", "Born, moved in and moved away per year")
	_graph(g, "homes", "Homes", true, [["Households", "households", C_PEOPLE], ["Houses", "houses", Color(0.75, 0.6, 0.4)],
		["Beds", "beds", Color(0.55, 0.7, 0.95)], ["Homeless", "homeless", Color(0.95, 0.45, 0.4)]])
	_graph(g, "sexes", "Men and women", true, [["Men", "men", Color(0.45, 0.65, 0.95)], ["Women", "women", Color(0.95, 0.55, 0.65)]])
	_graph(g, "unhappy", "Unhappy households and grief", true, [["Unhappy households", "unhappy", Color(0.95, 0.55, 0.35)],
		["Grieving", "grieving", Color(0.8, 0.8, 0.8)], ["Sick", "sick", Color(0.6, 0.85, 0.45)]])

	g = _tab("Deaths")
	_bars(g, "deaths_year", "Deaths per year by cause")
	_bars(g, "causes", "All deaths by cause")
	var cause_series: Array = []
	for c in CAUSES:
		cause_series.append([c[0], "died_" + String(c[0]).to_lower().replace(" ", "_"), c[2]])
	_graph(g, "died", "Deaths since the founding", true, cause_series)
	_bars(g, "death_age", "Age at death")

	g = _tab("Food")
	_graph(g, "food_kinds", "Food in the stores", true, [["Grain", "grain", PALETTE[0]], ["Potatoes", "potatoes", PALETTE[6]],
		["Flour", "flour", Color(0.9, 0.9, 0.85)], ["Cheese", "cheese", PALETTE[1]], ["Fish", "fish", PALETTE[2]],
		["Meat", "meat", PALETTE[3]], ["Stockfish", "stockfish", PALETTE[5]]])
	_graph(g, "food_all", "All food", false, [["Food", "food", C_FOOD], ["Days it lasts", "food_days", C_PEOPLE]])
	_graph(g, "food_use", "Eaten per day", false, [["Food a day", "food_per_day", C_FOOD], ["People", "people", C_PEOPLE]])

	g = _tab("Production")
	for mb in MADE_BARS.slice(0, 4):
		_bars(g, mb[1], mb[0])

	g = _tab("Materials")
	_graph(g, "wood", "Firewood", false, [["Firewood", "firewood", C_WOOD], ["Days it lasts", "firewood_days", C_PEOPLE],
		["Burnt a day (winter)", "firewood_per_day", Color(0.8, 0.8, 0.8)]])
	_graph(g, "build_mat", "Building materials", true, [["Timber", "timber", Color(0.75, 0.55, 0.35)], ["Stone", "stone",
		Color(0.7, 0.7, 0.75)], ["Planks", "planks", Color(0.95, 0.8, 0.55)]])
	_graph(g, "metal", "Ore, iron, charcoal and tar", true, [["Bog ore", "ore", Color(0.75, 0.45, 0.3)], ["Iron", "iron",
		Color(0.65, 0.7, 0.8)], ["Charcoal", "charcoal", Color(0.5, 0.5, 0.5)], ["Tar", "tar", Color(0.55, 0.4, 0.25)]])
	_graph(g, "textiles", "Flax, wool, hides and clothes", true, [["Flax", "flax", Color(0.6, 0.75, 0.95)], ["Wool", "wool",
		Color(0.95, 0.95, 0.85)], ["Hides", "hides", Color(0.75, 0.55, 0.4)], ["Clothes", "clothes", Color(0.85, 0.55, 0.85)]])

	g = _tab("Animals")
	_graph(g, "animals", "Animals", true, [["Cows", "cows", Color(0.75, 0.55, 0.4)], ["Sheep", "sheep", Color(0.95, 0.95, 0.85)],
		["Goats", "goats", Color(0.7, 0.65, 0.5)], ["Pigs", "pigs", Color(0.95, 0.65, 0.7)], ["Horses", "horses", Color(0.55, 0.45, 0.35)]])
	_graph(g, "hay", "Hay", false, [["Hay", "hay", C_HAY], ["Days it lasts", "hay_days", Color(0.8, 0.85, 1.0)]])

	g = _tab("Trade")
	_bars(g, "trade_year", MADE_BARS[4][0])
	_bars(g, "money_year", MADE_BARS[5][0])
	_graph(g, "trade_money", "Money since the founding", true, [["Money now", "money", Color(0.95, 0.85, 0.4)],
		["Earned in all", "income", Color(0.55, 0.85, 0.45)], ["Spent in all", "spent", Color(0.95, 0.5, 0.4)]])
	_bars(g, "trade_goods", "Sold and bought since the founding, by good")
	for k in ["trade_year", "money_year", "trade_goods"]:
		bars[k].empty_text = "Nothing traded yet – build a trading post by the sea, and set what to sell and buy in «Trade»."

	g = _tab("Work")
	_bars(g, "jobs", "Who works where (now)")
	_bars(g, "skills", "Skills (average of the adults, best in brackets)")
	bars["skills"].max_value = 100.0
	_graph(g, "workers", "Workers", true, [["With a workplace", "workers", C_PEOPLE], ["Adults", "adults", Color(0.75, 0.75, 0.75)]])
	_graph(g, "buildings", "Buildings", false, [["Buildings", "buildings", Color(0.75, 0.6, 0.4)], ["Worn", "worn", Color(0.95, 0.45, 0.4)]])
	_graph(g, "money", "Money and the explored valley", false, [["Money", "money", Color(0.95, 0.85, 0.4)],
		["Explored (%)", "explored", Color(0.55, 0.85, 0.45), 100.0]])

	g = _tab("Weather")
	_graph(g, "temp", "Temperature at the settlement", false, [["Temperature", "temperature", Color(0.95, 0.55, 0.35)]])
	graphs["temp"].unit = " °C"
	_graph(g, "snow", "Snow on the ground", false, [["Snow (cm)", "snow", Color(0.85, 0.9, 1.0)]])


func _tab(title: String) -> GridContainer:
	var sc := ScrollContainer.new()
	sc.name = title
	sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	tabs.add_child(sc)
	var g := GridContainer.new()
	g.columns = 2
	g.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	g.add_theme_constant_override("h_separation", 12)
	g.add_theme_constant_override("v_separation", 12)
	sc.add_child(g)
	return g


func _graph(parent: Control, key: String, title: String, shared: bool, defs: Array) -> StatsGraph:
	var gr := StatsGraph.new()
	gr.title = title
	gr.shared = shared
	parent.add_child(gr)
	graphs[key] = gr
	_defs[gr] = defs
	return gr


func _bars(parent: Control, key: String, title: String) -> StatsBars:
	var b := StatsBars.new()
	b.title = title
	parent.add_child(b)
	bars[key] = b
	return b


func set_range(i: int) -> void:
	_range = clampi(i, 0, RANGES.size() - 1)
	range_pick.select(_range)
	refresh(true)


func show_tab(name_or_index) -> void:
	tabs.current_tab = TABS.find(name_or_index) if name_or_index is String else int(name_or_index)
	refresh(true)


## Tegner fanen som vises på nytt (force) eller når det har kommet et nytt punkt
func refresh(force := false) -> void:
	var s := _settlement()
	if not visible or s == null:
		return
	var h: Dictionary = s.get_history()
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	var last := days[days.size() - 1] if days.size() > 0 else -1
	if not force and last == _last_day and tabs.current_tab == _last_tab:
		return
	_last_day = last
	_last_tab = tabs.current_tab
	# Tidsrommet: punktene fra (siste dag − år × 365)
	var from := 0
	var years: int = RANGES[_range][1]
	if years > 0 and days.size() > 0:
		while from < days.size() - 1 and days[from] < last - years * 365:
			from += 1
	var shown := days.slice(from)
	var page := tabs.get_current_tab_control()
	for gr: StatsGraph in graphs.values():
		if not page.is_ancestor_of(gr):
			continue
		var series: Array = []
		for d in _defs[gr]:
			series.append({"name": d[0], "color": d[2], "values": column(h, d[1], from, d[3] if d.size() > 3 else 1.0)})
		gr.set_data(shown, series)
	match TABS[tabs.current_tab]:
		"Overview":
			summary_label.text = summary(h)
		"People":
			_fill_people(s, years)
		"Deaths":
			_fill_deaths(s, years)
		"Production":
			_fill_made(h, s, years, 0, 4)
		"Trade":
			_fill_made(h, s, years, 4, 6)
			_fill_trade_goods(s)
		"Work":
			_fill_work(s)


## En kolonne fra punkt «from», ganget med «scale»; negative dagtall (ingen forbruk) blir hull
static func column(h: Dictionary, key: String, from: int, scale := 1.0) -> PackedFloat32Array:
	var src = h.get(key, PackedFloat32Array())
	var out := PackedFloat32Array()
	var days_key := key.ends_with("_days")
	for i in range(from, src.size()):
		var v := float(src[i])
		out.append(NAN if days_key and v < 0.0 else v * scale)
	return out


## v0.99: et tall som bare vokser (made_*, sold, income …) per år: verdien ved årsslutt minus året før. Året som går, teller
## til siste punkt. NaN (eldre lagringer) er ukjent: et år uten et kjent år før seg gir 0 (unntatt det første året).
static func per_year(h: Dictionary, key: String, span: Vector2i) -> Array:
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	var col = h.get(key, PackedFloat32Array())
	var end_of := {}   # år (1-basert) → siste kjente verdi det året
	for i in mini(days.size(), col.size()):
		var v := float(col[i])
		if not is_nan(v):
			end_of[days[i] / 365 + 1] = v
	var out: Array = []
	for y in range(span.x, span.y + 1):
		var v := 0.0
		if end_of.has(y):
			if y == 1:
				v = end_of[y]
			elif end_of.has(y - 1):
				v = maxf(0.0, end_of[y] - float(end_of[y - 1]))
		out.append(v)
	return out


func _fill_made(h: Dictionary, s: SotsSettlement, years: int, first: int, last: int) -> void:
	var now_year := int(s.get_tick() / 24000) + 1
	var span := year_span(now_year, years)
	var labels: Array = []
	for y in range(span.x, span.y + 1):
		labels.append("Y%d" % y)
	for mb in MADE_BARS.slice(first, last):
		var stacks: Array = []
		for d in mb[2]:
			stacks.append({"name": d[0], "color": d[2], "values": per_year(h, d[1], span)})
		bars[mb[1]].set_stacks(labels, stacks)


## v0.99: solgt og kjøpt per vare fra grunnleggelsen (bare varer det er handlet med)
func _fill_trade_goods(s: SotsSettlement) -> void:
	var rows: Array = []
	for g in s.get_trade().get("goods", []):
		var sold := int(g.get("sold_total", 0))
		var bought := int(g.get("bought_total", 0))
		if sold + bought > 0:
			rows.append({"label": g["name"], "value": sold + bought, "color": Color(0.95, 0.8, 0.45) if sold >= bought
				else Color(0.55, 0.7, 0.95), "note": "sold %d, bought %d" % [sold, bought]})
	rows.sort_custom(func(a, b): return a["value"] > b["value"])
	bars["trade_goods"].set_rows(rows)


## v0.99: hele historikken som CSV (én rad per punkt, år og dag først); gir stien, "" ved feil.
## Fila heter som lagringen (navnefeltet i pausemenyen) og legges i user://statistikk/ (testene: user://test_statistikk/).
func export_csv() -> String:
	var s := _settlement()
	if s == null:
		return ""
	var text := csv_text(s.get_history())
	var dir := "user://test_statistikk" if SaveGame.testing() else "user://statistikk"
	DirAccess.make_dir_recursive_absolute(dir)
	var base := "settlement"
	if view != null and view.save_name != null and view.save_name.text.strip_edges() != "":
		base = view.save_name.text.strip_edges().validate_filename()
	var path := "%s/%s_year%d.csv" % [dir, base, int(s.get_tick() / 24000) + 1]
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		export_note.text = "Could not write the file."
		return ""
	f.store_string(text)
	f.close()
	export_note.text = "Written to " + ProjectSettings.globalize_path(path)
	return path


## Historikken som CSV-tekst: kolonnene year, day og alle tallene i historikken (punktum som desimaltegn, tomt = ukjent)
static func csv_text(h: Dictionary) -> String:
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	var keys: Array = []
	for k in h.keys():
		if k != "day":
			keys.append(k)
	var lines: Array[String] = [",".join(PackedStringArray(["year", "day"] + keys))]
	for i in days.size():
		var row := PackedStringArray([str(days[i] / 365 + 1), str(days[i] % 365 + 1)])
		for k in keys:
			var col = h[k]
			var v := float(col[i]) if i < col.size() else NAN
			row.append("" if is_nan(v) else (str(roundi(v)) if absf(v - roundf(v)) < 0.0001 else String.num(v, 3)))
		lines.append(",".join(row))
	return "\n".join(lines) + "\n"


## Årene som vises i søylene (1-basert): de siste «years» årene, eller alle
static func year_span(now_year: int, years: int) -> Vector2i:
	return Vector2i(maxi(1, now_year - years + 1) if years > 0 else 1, now_year)


func _fill_people(s: SotsSettlement, years: int) -> void:
	var roster: Array = s.get_roster()
	var now_year := int(s.get_tick() / 24000) + 1
	var span := year_span(now_year, years)
	var bands := 0
	for p in roster:
		if not p["dead"] and not p["moved"]:
			bands = maxi(bands, int(p["age"]) / 5 + 1)
	var rows: Array = []
	for b in bands:
		rows.append({"label": "%d–%d" % [b * 5, b * 5 + 4], "left": 0, "right": 0})
	for p in roster:
		if p["dead"] or p["moved"]:
			continue
		var b := int(p["age"]) / 5
		rows[b]["left" if p["sex"] == "man" else "right"] += 1
	bars["pyramid"].set_rows(rows)
	var labels: Array = []
	var born: Array = []
	var came: Array = []
	var left: Array = []
	for y in range(span.x, span.y + 1):
		labels.append("Y%d" % y)
		born.append(0)
		came.append(0)
		left.append(0)
	var h: Dictionary = s.get_history()
	for p in roster:
		var by := int(p["born_year"])
		if not p["founder"] and by >= span.x and by <= span.y and int(p["mother"]) >= 0:
			born[by - span.x] += 1
		if p["moved"] and int(p["died_year"]) >= span.x:
			left[int(p["died_year"]) - span.x] += 1
	# Innflyttede: fra historikken (årets tall på årets siste punkt)
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	var mi = h.get("moved_in_year", PackedFloat32Array())
	for i in days.size():
		var y := days[i] / 365 + 1
		if y >= span.x and y <= span.y and i < mi.size():
			came[y - span.x] = maxi(came[y - span.x], int(mi[i]))
	bars["born"].set_stacks(labels, [{"name": "Born", "color": Color(0.85, 0.6, 0.95), "values": born},
		{"name": "Moved in", "color": Color(0.55, 0.85, 0.45), "values": came},
		{"name": "Moved away", "color": Color(0.75, 0.75, 0.75), "values": left}])


func _fill_deaths(s: SotsSettlement, years: int) -> void:
	var roster: Array = s.get_roster()
	var now_year := int(s.get_tick() / 24000) + 1
	var span := year_span(now_year, years)
	var labels: Array = []
	for y in range(span.x, span.y + 1):
		labels.append("Y%d" % y)
	var per_cause: Array = []
	var totals: Array = []
	for c in CAUSES:
		var v: Array = []
		v.resize(labels.size())
		v.fill(0)
		per_cause.append(v)
		totals.append(0)
	var ages: Array = []
	ages.resize(10)
	ages.fill(0)
	for p in roster:
		if not p["dead"]:
			continue
		var k := cause_index(String(p["cause"]))
		if k < 0:
			continue
		totals[k] += 1
		ages[mini(9, int(p["age"]) / 10)] += 1
		var y := int(p["died_year"])
		if y >= span.x and y <= span.y:
			per_cause[k][y - span.x] += 1
	var stacks: Array = []
	var rows: Array = []
	var all := 0
	for t in totals:
		all += t
	for i in CAUSES.size():
		stacks.append({"name": CAUSES[i][0], "color": CAUSES[i][2], "values": per_cause[i]})
		rows.append({"label": CAUSES[i][0], "value": totals[i], "color": CAUSES[i][2],
			"note": "%d (%d %%)" % [totals[i], roundi(100.0 * totals[i] / maxf(1, all))]})
	bars["deaths_year"].set_stacks(labels, stacks)
	bars["causes"].set_rows(rows)
	var age_labels: Array = []
	for d in 10:
		age_labels.append("%d+" % (d * 10) if d == 9 else "%d–%d" % [d * 10, d * 10 + 9])
	bars["death_age"].set_stacks(age_labels, [{"name": "Died at this age", "color": Color(0.8, 0.8, 0.8), "values": ages}])


static func cause_index(cause: String) -> int:
	for i in CAUSES.size():
		if cause in CAUSES[i][1]:
			return i
	return -1


func _fill_work(s: SotsSettlement) -> void:
	var type_names := {}
	for t in s.get_building_types():
		type_names[t["id"]] = t["name"]
	var per_type := {}
	var working := {}
	for b in s.get_buildings():
		if b["state"] == "revet":
			continue
		for w in b.get("workers", []):
			var nm: String = type_names.get(b["type"], b["type"])
			per_type[nm] = per_type.get(nm, 0) + 1
			working[int(w["id"])] = true
	var ov: Dictionary = s.get_overview()
	var rows: Array = []
	for nm in per_type:
		rows.append({"label": nm, "value": per_type[nm], "color": Color(0.75, 0.65, 0.45)})
	rows.sort_custom(func(a, b): return a["value"] > b["value"])
	rows.append({"label": "Common work", "value": maxi(0, int(ov["adults"]) - working.size()), "color": Color(0.55, 0.7, 0.95)})
	rows.append({"label": "Children", "value": ov["children"], "color": Color(0.55, 0.85, 0.45)})
	rows.append({"label": "Elders", "value": ov["elders"], "color": Color(0.75, 0.75, 0.75)})
	bars["jobs"].set_rows(rows)
	# Ferdighetene: snitt og beste blant de voksne
	var names: Array = InfoText.SKILL_NAMES
	var sums: Array = []
	var best: Array = []
	for k in names.size():
		sums.append(0.0)
		best.append(0)
	var n := 0
	for p in s.get_roster():
		if p["dead"] or p["moved"] or int(p["age"]) < 16:
			continue
		var sk: PackedInt32Array = s.get_person(int(p["id"])).get("skills", PackedInt32Array())
		for k in mini(sk.size(), names.size()):
			sums[k] += sk[k]
			best[k] = maxi(best[k], sk[k])
		n += 1
	var srows: Array = []
	for k in names.size():
		var avg: float = sums[k] / maxf(1, n)
		srows.append({"label": names[k], "value": avg, "color": PALETTE[k % PALETTE.size()], "note": "%d (%d)" % [roundi(avg), best[k]]})
	bars["skills"].set_rows(srows)


## Kort sammendrag: tallene nå og for et år siden
static func summary(h: Dictionary) -> String:
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	if days.size() == 0:
		return "The first point is recorded after 10 days."
	var n := days.size() - 1
	var back := n
	while back > 0 and days[n] - days[back - 1] <= 365:
		back -= 1
	var lines: Array[String] = ["Year %d, day %d" % [days[n] / 365 + 1, days[n] % 365 + 1], ""]
	for row in [["People", "people"], ["Households", "households"], ["Homeless", "homeless"], ["Food (days)", "food_days"],
			["Firewood (days)", "firewood_days"], ["Hay (days)", "hay_days"], ["Animals", "animals"], ["Buildings", "buildings"],
			["Money", "money"]]:
		var col = h.get(row[1], [])
		if col.size() <= n:
			continue
		var now := float(col[n])
		var then := float(col[back])
		var txt := "–" if now < 0.0 else StatsGraph.short(now)
		if back < n and now >= 0.0 and then >= 0.0:
			txt += "   (%s%s in a year)" % ["+" if now >= then else "", StatsGraph.short(now - then)]
		lines.append("%s: %s" % [row[0], txt])
	var b = h.get("births", [])
	var d = h.get("deaths", [])
	if b.size() > n and d.size() > n:
		lines.append("")
		lines.append("Born since the founding: %d, died: %d." % [roundi(float(b[n])), roundi(float(d[n]))])
		if back < n:
			lines.append("The last year: %d born, %d died." % [roundi(float(b[n]) - float(b[back])), roundi(float(d[n]) - float(d[back]))])
	return "\n".join(lines)
