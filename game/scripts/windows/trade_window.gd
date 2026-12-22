class_name TradeWindow
extends SideWindow
## M39: handel med nabolandet – én rad per vare: lager, av/selg/kjøp, nivå og pris. M42: bestilling av hester.
## Oppdateres jevnlig mens det er åpent (lager og priser endrer seg).

const TRADE_MODES := ["Off", "Sell", "Buy"]

var rows := {}                # vareindeks → {mode: [Av, Selg, Kjøp], level: SpinBox, stock: Label, price: Label}
var _grid: GridContainer
var _head: Label
var _horse_label: Label
var _horse_spin: SpinBox


static func create(owner_view: Node) -> TradeWindow:
	var w := TradeWindow.new()
	var box := w.make_box(owner_view, 640.0, "Trade with the neighbouring land")
	w._head = wrap_label(13)
	box.add_child(w._head)
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(0, 380)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	w._grid = GridContainer.new()
	w._grid.columns = 7
	w._grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(w._grid)
	var horse_row := HBoxContainer.new()   # M42: bestill hester
	box.add_child(horse_row)
	w._horse_label = Label.new()
	w._horse_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	w._horse_label.add_theme_font_size_override("font_size", 13)
	horse_row.add_child(w._horse_label)
	w._horse_spin = SpinBox.new()
	w._horse_spin.min_value = 0
	w._horse_spin.max_value = 20
	w._horse_spin.custom_minimum_size = Vector2(90, 0)
	w._horse_spin.value_changed.connect(func(v): w.set_horse_order(int(v)))
	horse_row.add_child(w._horse_spin)
	w.add_close(box)
	return w


## M39: «Kjøpmannen kommer dag 110 (om 12 dager)» osv.
static func head_text(t: Dictionary, today: int) -> String:
	var lines: Array[String] = []
	if int(t.get("post", -1)) < 0:
		lines.append("Build a trading post by the sea, and the merchant will come in summer (days 90–300).")
	else:
		var next := int(t["next_day"])
		lines.append("The merchant comes on day %d (in %d days) and trades up to %d goods each way." % [
			next + 1, posmod(next - today, 365), int(t["capacity"])])
	lines.append("Relations with the neighbouring land: %d of 100 – money: %.1f coins – visits: %d" % [
		roundi(float(t["relation"])), float(t["credit"]), int(t["visits"])])
	lines.append("Sell: everything above the level. Buy: up to the level, as far as the money goes. Glass, stoves and mowers are not made in the settlement.")
	return "\n".join(lines)


## M42: «Hester bestilt: …»
static func horse_order_text(t: Dictionary) -> String:
	var s := "Horses ordered: %d (%.0f coins each, coming with the merchant)" % [int(t.get("horse_order", 0)), float(t.get("horse_price", 0.0))]
	if not t.get("has_stall", false):
		s += " – build a stable first"
	return s


func refresh() -> void:
	var s := settlement()
	var t: Dictionary = s.get_trade()
	if rows.is_empty():
		_make_rows(t)
	_head.text = head_text(t, int(s.get_calendar()["day"]))
	_horse_label.text = horse_order_text(t)
	if not _horse_spin.get_line_edit().has_focus():
		_horse_spin.set_value_no_signal(int(t.get("horse_order", 0)))
	for g in t["goods"]:
		var row: Dictionary = rows[int(g["index"])]
		row["stock"].text = str(g["stock"])
		row["price"].text = "%.1f / %.1f" % [float(g["sell"]), float(g["buy"])]
		if not row["level"].get_line_edit().has_focus():
			row["level"].set_value_no_signal(int(g["level"]))
		show_choice(row["mode"], int(g["mode"]))


func _make_rows(t: Dictionary) -> void:
	for h in ["Good", "In store", "", "", "", "Level", "Price (sell / buy)"]:
		var l := Label.new()
		l.text = h
		l.add_theme_font_size_override("font_size", 13)
		_grid.add_child(l)
	for g in t["goods"]:
		var k: int = g["index"]
		var name_label := Label.new()
		name_label.text = g["name"]
		name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_grid.add_child(name_label)
		var stock := Label.new()
		_grid.add_child(stock)
		var modes: Array = []
		for m in 3:
			var b := Button.new()
			b.text = TRADE_MODES[m]
			b.toggle_mode = true
			b.focus_mode = Control.FOCUS_NONE
			b.pressed.connect(func(): set_trade(k, m, -1))
			_grid.add_child(b)
			modes.append(b)
		var level := SpinBox.new()
		level.min_value = 0
		level.max_value = 5000
		level.step = 10
		level.custom_minimum_size = Vector2(90, 0)
		level.value_changed.connect(func(v): set_trade(k, -1, int(v)))
		_grid.add_child(level)
		var price := Label.new()
		_grid.add_child(price)
		rows[k] = {"mode": modes, "level": level, "stock": stock, "price": price}


## M42: hester kjøpmannen skal ha med neste gang (kommando)
func set_horse_order(n: int) -> void:
	if settlement() != null:
		settlement().set_horse_order(n)


## M39: setter handelen for varen (mode -1 / level -1 = som før); kommando, gjelder fra neste tick
func set_trade(k: int, mode: int, level: int) -> void:
	if settlement() == null:
		return
	var row: Dictionary = rows.get(k, {})
	if mode < 0:
		mode = 0
		if not row.is_empty():
			for m in 3:
				if row["mode"][m].button_pressed:
					mode = m
	if level < 0:
		level = int(row["level"].value) if not row.is_empty() else 0
	settlement().set_trade(k, mode, level)
	if not row.is_empty():
		show_choice(row["mode"], mode)
