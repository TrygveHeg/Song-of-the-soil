class_name TradeWindow
extends SideWindow
## M39: handel med nabolandet – én rad per vare: lager, av/selg/kjøp, nivå og pris. M42: bestilling av hester.
## Oppdateres jevnlig mens det er åpent (lager og priser endrer seg).

const TRADE_MODES := ["Off", "Sell", "Buy"]
## M65: det kjøpmannen har og bygda ikke kan lage – hva det gjør
const SHOP_EFFECTS := {
	"glass": "Window panes: a happier house that needs 15 % less firewood.",
	"ovn": "No smoke in the house, and 30 % less firewood.",
	"slamaskin": "Hay is cut twice as fast. Needs a horse.",
	"hesterive": "Grass is taken to the racks in double loads. Needs a horse.",
	"stalplog": "Fields are sown twice as fast. Needs a horse.",
	"treskeverk": "15 % more grain from the fields. Needs a horse.",
	"hund": "Guards grazing animals against wolves and bears.",
}

var rows := {}                # vareindeks → {mode: [Av, Selg, Kjøp], level: SpinBox, stock: Label, price: Label}
var _grid: GridContainer
var _shop: GridContainer          # M65: «At the merchant's store»
var _head: Label
var order_box: VBoxContainer      # M66: oppdragene fra tettstedene
var _order_key := ""
var _horse_label: Label
var _horse_spin: SpinBox
var partner_rows := {}        # M62: true (sjø) / false (land) → {row, pick: OptionButton, info: Label, links: [indeks]}


static func create(owner_view: Node) -> TradeWindow:
	var w := TradeWindow.new()
	var box := w.make_box(owner_view, 640.0, "Trade with the neighbouring land")
	w._head = wrap_label(13)
	box.add_child(w._head)
	for sea in [true, false]:   # M62: tettstedet bygda handler med til sjøs og til lands
		var row := HBoxContainer.new()
		var l := Label.new()
		l.text = "By sea:" if sea else "By road:"
		l.custom_minimum_size = Vector2(70, 0)
		row.add_child(l)
		var pick := OptionButton.new()
		pick.focus_mode = Control.FOCUS_NONE
		pick.custom_minimum_size = Vector2(170, 0)
		pick.item_selected.connect(func(i): w.choose_partner(sea, i))
		row.add_child(pick)
		var about := wrap_label(12)
		about.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(about)
		box.add_child(row)
		w.partner_rows[sea] = {"row": row, "pick": pick, "info": about, "links": []}
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(0, 330)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	var lists := VBoxContainer.new()
	lists.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(lists)
	w.order_box = VBoxContainer.new()
	lists.add_child(w.order_box)
	lists.add_child(_heading("At the merchant's store – things your people cannot make"))
	w._shop = GridContainer.new()
	w._shop.columns = 4
	w._shop.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	lists.add_child(w._shop)
	lists.add_child(_heading("Goods"))
	w._grid = GridContainer.new()
	w._grid.columns = 7
	w._grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	lists.add_child(w._grid)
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
	var sea := _chosen(t, true)
	var land := _chosen(t, false)
	if int(t.get("post", -1)) < 0:
		if land.is_empty() and sea.is_empty():
			lines.append("Build a trading post by the sea, and the merchant will come in summer (days 90–300).")
		if not sea.is_empty():
			lines.append("Build a trading post by the sea, and the steamship from %s will call in summer (days 90–300)." % sea["name"])
		if not land.is_empty():
			lines.append("%s a trading post beside a road, and your people can take goods to %s." % ["Or build" if not sea.is_empty() else "Build", land["name"]])
	if int(t.get("land_post", -1)) >= 0 and not land.is_empty():   # M62
		lines.append(trip_text(t, land["name"]))
	if int(t.get("post", -1)) >= 0 and int(t.get("sea_post", t.get("post", -1))) >= 0:
		var next := int(t["next_day"])
		lines.append("%s comes on day %d (in %d days) and trades up to %d goods each way." % [
			"The merchant" if sea.is_empty() else "The steamship from %s" % sea["name"], next + 1, posmod(next - today, 365), int(t["capacity"])])
		if int(t.get("quay", -1)) < 0:   # M70
			lines.append("With a quay in the sea the ship would call every 10 days instead of every 20, and trade up to 300 goods each way.")
	lines.append("Relations with the neighbouring land: %d of 100 – money: %.1f coins – visits: %d" % [
		roundi(float(t["relation"])), float(t["credit"]), int(t["visits"])])
	lines.append("Sell: everything above the level. Buy: up to the level, as far as the money goes. What you order at the store is fetched on the next trip, or comes with the ship.")
	return "\n".join(lines)


static func _heading(text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", 15)
	return l


static func _chosen(t: Dictionary, by_sea: bool) -> Dictionary:
	for p in t.get("partners", []):
		if p["sea"] == by_sea and p["chosen"]:
			return p
	return {}


## M62: reisen til tettstedet over land
static func trip_text(t: Dictionary, town: String) -> String:
	var team: Array[String] = []
	for k in [["trip_carts", "cart", "carts"], ["trip_packs", "pack horse", "pack horses"],
			["trip_sleds", "sled", "sleds"], ["trip_leads", "horse to pull a new cart home", "horses to pull new carts home"]]:
		var n := int(t.get(k[0], 0))
		if n > 0:
			team.append("%d %s" % [n, k[1] if n == 1 else k[2]])
	var s := ""
	if int(t.get("traveller", -1)) >= 0:
		s = "Someone is on the way to or from %s now." % town
	else:
		var wait := int(t.get("trip_in", 0))
		s = "The next trip to %s can leave %s, with room for a load of %d (%s). They are away for about %d days." % [town,
			"now" if wait <= 0 else "in %d days" % wait, int(t.get("trip_capacity", 0)),
			", ".join(team) if not team.is_empty() else "on foot", int(t.get("trip_days", 0))]
	if not t.get("trip_road", false) and int(t.get("trip_sleds", 0)) == 0:
		s += " Build a road from the trading post to the sign at the edge of the valley («Road to %s») to use carts." % town
	return s


## M62: «35 km, market village. Wants fish, wool. Has plenty of grain. Doctor, post office.»
static func partner_text(p: Dictionary) -> String:
	var s := "%d km, %s%s." % [roundi(float(p["km"])), p["kind"], ", road all the way" if p.get("road", false) else ""]
	if not p["wants"].is_empty():
		s += " Pays well for %s." % ", ".join(p["wants"]).to_lower()
	if not p["makes"].is_empty():
		s += " Sells %s cheaply." % ", ".join(p["makes"]).to_lower()
	if not p["services"].is_empty():
		s += " Has a %s." % ", ".join(p["services"])
	return s


## M42: «Hester bestilt: …»
static func horse_order_text(t: Dictionary) -> String:
	var s := "Horses ordered: %d (%.0f coins each, led home by the next traveller, or landed by a ship at a quay)" % [int(t.get("horse_order", 0)), float(t.get("horse_price", 0.0))]
	if not t.get("has_stall", false):
		s += " – build a stable first"
	return s


func refresh() -> void:
	var s := settlement()
	var t: Dictionary = s.get_trade()
	if rows.is_empty():
		_make_rows(t)
	_head.text = head_text(t, int(s.get_calendar()["day"]))
	_refresh_partners(t)
	_refresh_orders(t)
	_horse_label.text = horse_order_text(t)
	if not _horse_spin.get_line_edit().has_focus():
		_horse_spin.set_value_no_signal(int(t.get("horse_order", 0)))
	for g in t["goods"]:
		var row: Dictionary = rows[int(g["index"])]
		row["stock"].text = str(g["stock"])
		if g.get("shop", false):   # M65: antallet man vil ha; 0 = kjøper ikke
			row["price"].text = "%.0f coins%s" % [float(g["buy"]), "  cheap here" if g.get("plenty", false) else ""]
			if row.has("why"):
				row["why"].text = missing_text(g)
				row["why"].visible = row["why"].text != ""
			if not row["level"].get_line_edit().has_focus():
				row["level"].set_value_no_signal(int(g["level"]) if int(g["mode"]) == 2 else 0)
			continue
		row["price"].text = "%.1f / %.1f%s" % [float(g["sell"]), float(g["buy"]),
			"  wanted" if g.get("wanted", false) else ("  plenty" if g.get("plenty", false) else "")]
		if not row["level"].get_line_edit().has_focus():
			row["level"].set_value_no_signal(int(g["level"]))
		show_choice(row["mode"], int(g["mode"]))


## M66: «Storvik asks for 40 stockfish …» eller hvor langt et godtatt oppdrag er kommet
static func order_text(o: Dictionary) -> String:
	var good := String(o["good"]).to_lower()
	if not o["accepted"]:
		return "%s asks for %d %s and pays %d coins. You would have %d days. In store: %d. The offer stands for %d days." % [
			o["town"], o["amount"], good, roundi(float(o["pay"]) * int(o["amount"])), o["days"], o["stock"], maxi(0, int(o["left"]))]
	return "%s: %d of %d %s delivered, %d days left. In store: %d. They go with the next %s." % [
		o["town"], o["done"], o["amount"], good, maxi(0, int(o["left"])), o["stock"], "ship" if o["sea"] else "trip to town"]


## Radene bygges bare på nytt når oppdragene endrer seg, så knappene ikke forsvinner under et klikk
func _refresh_orders(t: Dictionary) -> void:
	var orders: Array = t.get("orders", [])
	var key := ""
	for o in orders:
		key += "%d:%s " % [o["id"], o["accepted"]]
	if key != _order_key:
		_order_key = key
		for c in order_box.get_children():
			order_box.remove_child(c)
			c.queue_free()
		if not orders.is_empty():
			order_box.add_child(_heading("Orders from the towns"))
		for o in orders:
			var row := HBoxContainer.new()
			var l := wrap_label(13)
			l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			row.add_child(l)
			if not o["accepted"]:
				for yes in [true, false]:
					var b := Button.new()
					b.text = "Accept" if yes else "Decline"
					b.focus_mode = Control.FOCUS_NONE
					b.pressed.connect(func(): answer_order(int(o["id"]), yes))
					row.add_child(b)
			order_box.add_child(row)
	for i in orders.size():
		(order_box.get_child(i + 1).get_child(0) as Label).text = order_text(orders[i])


## M66: ja eller nei til et oppdrag (kommando, gjelder fra neste tick)
func answer_order(id: int, yes: bool) -> void:
	if settlement() != null:
		settlement().answer_order(id, yes)


func _make_rows(t: Dictionary) -> void:
	for h in ["Good", "In store", "", "", "", "Level", "Price (sell / buy)"]:
		var l := Label.new()
		l.text = h
		l.add_theme_font_size_override("font_size", 13)
		_grid.add_child(l)
	for h in ["Item", "Owned", "Price", "Wanted"]:
		var l := Label.new()
		l.text = h
		l.add_theme_font_size_override("font_size", 13)
		_shop.add_child(l)
	for g in t["goods"]:
		if g.get("shop", false):
			_make_shop_row(g)
			continue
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


## M65: navn med virkning, antallet på lager, prisen og hvor mange bygda vil ha
func _make_shop_row(g: Dictionary) -> void:
	var k: int = g["index"]
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 0)
	var name_label := Label.new()
	name_label.text = g["name"]
	box.add_child(name_label)
	var effect := wrap_label(12)
	effect.text = SHOP_EFFECTS.get(g["id"], "")
	box.add_child(effect)
	var why := wrap_label(12)   # M73: hva som mangler for å få en stor ting hjem
	why.add_theme_color_override("font_color", Color(0.95, 0.65, 0.4))
	why.visible = false
	box.add_child(why)
	_shop.add_child(box)
	var stock := Label.new()
	_shop.add_child(stock)
	var price := Label.new()
	price.custom_minimum_size = Vector2(130, 0)
	_shop.add_child(price)
	var want := SpinBox.new()
	want.min_value = 0
	want.max_value = 500
	want.custom_minimum_size = Vector2(90, 0)
	want.value_changed.connect(func(v): order(k, int(v)))
	_shop.add_child(want)
	rows[k] = {"mode": [], "level": want, "stock": stock, "price": price, "why": why}


## M73: hvorfor en stor ting ikke kan hentes, "" når minst én vei er åpen (eller den kan bæres)
func missing_text(g: Dictionary) -> String:
	if not g.get("heavy", false):
		return ""
	var parts: Array[String] = []
	for k in [["missing_land", "By road"], ["missing_sea", "By sea"]]:
		if g.has(k[0]):
			if int(g[k[0]]) == 0:
				return ""
			parts.append("%s: %s." % [k[1], settlement().get_heavy_reason(int(g[k[0]]))])
	return "" if parts.is_empty() else "Cannot be brought home. " + " ".join(parts)


## M65: så mange vil bygda ha fra kjøpmannen (0 = ikke kjøp)
func order(k: int, n: int) -> void:
	if settlement() != null:
		settlement().set_trade(k, 2 if n > 0 else 0, n)


func _refresh_partners(t: Dictionary) -> void:
	for sea in partner_rows:
		var r: Dictionary = partner_rows[sea]
		var links: Array = []
		var names: Array = []
		for p in t.get("partners", []):
			if p["sea"] == sea:
				links.append(int(p["index"]))
				names.append(p["name"])
		r["row"].visible = not links.is_empty()
		var pick: OptionButton = r["pick"]
		if links != r["links"]:
			r["links"] = links
			pick.clear()
			for n in names:
				pick.add_item(n)
		var chosen := _chosen(t, sea)
		if not chosen.is_empty():
			pick.select(links.find(int(chosen["index"])))
			r["info"].text = partner_text(chosen)


## M62: bytter tettsted (kommando, gjelder fra neste tick)
func choose_partner(sea: bool, i: int) -> void:
	if settlement() != null and i >= 0 and i < partner_rows[sea]["links"].size():
		settlement().set_trade_partner(partner_rows[sea]["links"][i])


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
