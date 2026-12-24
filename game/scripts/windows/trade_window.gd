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
var ask_box: VBoxContainer         # M72: «Neighbours»: bygder som ber om hjelp eller om å få komme
var _ask_key := ""
var _road_town := -1              # M73: stedet «Build the road to …» gjelder
var _gap_town := -1               # km som mangler dit, regnet høyst hvert 5. sekund
var _gap_km := 0
var _gap_ms := 0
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
	w.ask_box = VBoxContainer.new()
	lists.add_child(w.ask_box)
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
	_refresh_asks()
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
				_refresh_freight(g, row, t)
			if not row["level"].get_line_edit().has_focus():
				row["level"].set_value_no_signal(int(g["level"]) if int(g["mode"]) == 2 else 0)
			continue
		row["price"].text = "%.1f / %.1f%s" % [float(g["sell"]), float(g["buy"]),
			"  wanted" if g.get("wanted", false) else ("  plenty" if g.get("plenty", false) else "")]
		if g.get("heavy", false) and int(g["mode"]) == 2:   # M73: vogna er også en stor ting
			var no_way := freight_text(g, _chosen(t, false), _chosen(t, true), 0, float(s.get_weather()["snow_cm"]))
			row["price"].tooltip_text = no_way
			row["price"].mouse_filter = Control.MOUSE_FILTER_STOP
			if no_way != "":
				row["price"].text += "  no way home yet"
		if not row["level"].get_line_edit().has_focus():
			row["level"].set_value_no_signal(int(g["level"]))
		show_choice(row["mode"], int(g["mode"]))


## M72: «Granbygd is short of food and asks for 80 grain. You have 640, enough for 210 days. …»
static func ask_text(a: Dictionary) -> String:
	var s := ""
	var n := int(a["amount"])
	if a["refugees"]:
		s = "%s %s " % ["One person" if n == 1 else "%d people" % n, "from " + String(a["name"])]
		s += ("%s all who are left there, and %s" if a.get("everyone", false) else "%s lost the house in a fire, and %s") % [
			("is" if n == 1 else "are") if a.get("everyone", false) else ("has" if n == 1 else "have"), "asks" if n == 1 else "ask"]
		s += " to live here. You have %d free bed%s." % [a["free_beds"], "" if int(a["free_beds"]) == 1 else "s"]
	else:
		s = "%s is short of %s and asks for %d %s. You have %d" % [a["name"], "firewood" if a["firewood"] else "food", n, String(a["good"]).to_lower(), a["stock"]]
		var days := int(a["enough_for"])
		s += "." if days < 0 else ". Your %s lasts %d days." % ["firewood" if a["firewood"] else "food", days]
	s += " %s can be there in %d day%s." % ["Your people" if not a["refugees"] else "They", a["days"], "" if int(a["days"]) == 1 else "s"]
	return s + (" You have said yes." if a["accepted"] else " They wait %d days for an answer." % maxi(0, int(a["left"])))


func _refresh_asks() -> void:
	var asks: Array = settlement().get_asks()
	var key := ""
	for a in asks:
		key += "%d:%s " % [a["id"], a["accepted"]]
	if key != _ask_key:   # bare når noe endrer seg, så knappene ikke forsvinner under et klikk
		_ask_key = key
		for c in ask_box.get_children():
			ask_box.remove_child(c)
			c.queue_free()
		if not asks.is_empty():
			ask_box.add_child(_heading("Neighbours"))
		for a in asks:
			var row := HBoxContainer.new()
			var l := wrap_label(13)
			l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			row.add_child(l)
			if not a["accepted"]:
				for yes in [true, false]:
					var b := Button.new()
					b.text = "Accept" if yes else "Decline"
					b.focus_mode = Control.FOCUS_NONE
					b.size_flags_vertical = Control.SIZE_SHRINK_CENTER
					b.pressed.connect(func(): answer_ask(int(a["id"]), yes))
					row.add_child(b)
			ask_box.add_child(row)
	for i in asks.size():
		(ask_box.get_child(i + 1).get_child(0) as Label).text = ask_text(asks[i])


## M72: ja eller nei til en nabo (kommando, gjelder fra neste tick)
func answer_ask(id: int, yes: bool) -> void:
	if settlement() != null:
		settlement().answer_ask(id, yes)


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
	var why := wrap_label(12)   # M73: hva som er klart og hva som mangler for å få en stor ting hjem
	why.add_theme_color_override("font_color", Color(0.95, 0.65, 0.4))
	why.visible = false
	box.add_child(why)
	var help := HBoxContainer.new()
	help.visible = false
	box.add_child(help)
	var show_me := Button.new()
	show_me.text = "Show me"
	show_me.focus_mode = Control.FOCUS_NONE
	show_me.pressed.connect(func(): show_break(k))
	help.add_child(show_me)
	var road := Button.new()
	road.focus_mode = Control.FOCUS_NONE
	road.pressed.connect(func(): if _road_town >= 0: view.town_requested.emit(_road_town))
	help.add_child(road)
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
	want.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	want.value_changed.connect(func(v): order(k, int(v)))
	_shop.add_child(want)
	rows[k] = {"mode": [], "level": want, "stock": stock, "price": price, "why": why, "help": help, "show": show_me, "road": road}


## M73: sjekklista for én vei: [klart, mangler]. bits = HeavyMissing, km = landeveien som mangler på kontinentet
static func checklist(bits: int, sea: bool, town: String, km: int) -> Array:
	var rows_ := [[1, "horse"], [2, "cart"], [32, "quay"]] if sea else [[1, "horse"], [2, "cart"], [4, "road to the edge of the valley"],
		[8, "road on to %s%s" % [town, " (%d km)" % km if km > 0 and bits & 8 else ""]]]
	rows_.append_array([[16, "road to a store"], [64, "store with room"]])
	var ready: Array[String] = []
	var missing: Array[String] = []
	for r in rows_:
		(missing if bits & int(r[0]) else ready).append(r[1])
	if bits & 128:
		missing.append("less snow (too deep for horses)")
	return [ready, missing]


## M73: hva som mangler for å hente en stor ting, "" når minst én vei er åpen (eller den kan bæres)
static func freight_text(g: Dictionary, land: Dictionary, sea: Dictionary, km: int, snow: float) -> String:
	if not g.get("heavy", false) or int(g.get("missing_land", -1)) == 0 or int(g.get("missing_sea", -1)) == 0:
		return ""
	var lines: Array[String] = []
	for by_sea in [false, true]:
		var key := "missing_sea" if by_sea else "missing_land"
		if not g.has(key):
			continue
		var bits := int(g[key])
		var list := checklist(bits, by_sea, land.get("name", "the town"), km)
		var how := "By ship" if by_sea else "By road to %s" % land.get("name", "the town")
		lines.append("%s – missing: %s." % [how, ", ".join(list[1])])
		if not list[0].is_empty():
			lines.append("   Ready: %s." % ", ".join(list[0]))
		if not by_sea and bits & (2 | 4 | 8 | 16) and not bits & (1 | 128):
			lines.append("   Or wait for snow: a sled needs 20 cm (now %d cm) and no road." % roundi(snow))
	if lines.is_empty():
		return ""
	if int(g.get("mode", 0)) == 2 and int(g.get("level", 0)) > int(g.get("stock", 0)):
		lines.append("Ordered: it is bought on the first trip when everything is ready.")
	return "Cannot be brought home yet.\n" + "\n".join(lines)


func _refresh_freight(g: Dictionary, row: Dictionary, t: Dictionary) -> void:
	var land := _chosen(t, false)
	var bits := int(g.get("missing_land", 0))
	var town := int(land.get("town", -1)) if bits & 8 else -1
	if town >= 0 and view.road_gap.is_valid() and (town != _gap_town or Time.get_ticks_msec() - _gap_ms > 5000):
		_gap_town = town
		_gap_ms = Time.get_ticks_msec()
		_gap_km = int(view.road_gap.call(town).get("km", 0))
	if town >= 0:
		_road_town = town
	row["why"].text = freight_text(g, land, _chosen(t, true), _gap_km if town == _gap_town else 0, float(settlement().get_weather()["snow_cm"]))
	row["why"].visible = row["why"].text != ""
	row["show"].visible = not break_of(g).is_empty()
	row["road"].visible = town >= 0 and view.road_gap.is_valid() and view.foreign == ""
	row["road"].text = "Build the road to %s" % land.get("name", "")
	row["help"].visible = row["why"].visible and (row["show"].visible or row["road"].visible)


## M73: det «Show me» kan vise i dalen: {sea, bits}, {} når det ikke er noe sted å vise
static func break_of(g: Dictionary) -> Dictionary:
	for key in ["missing_land", "missing_sea"]:
		var bits := int(g.get(key, 0))
		if bits & (4 | 16 | 32):
			return {"sea": key == "missing_sea", "bits": bits}
	return {}


## M73: kameraet til bruddet i veien, med veiverktøyet klart – eller kaia klar til å legges ut
func show_break(k: int) -> void:
	for g in settlement().get_trade()["goods"]:
		if int(g["index"]) != k:
			continue
		var b := break_of(g)
		if b.is_empty():
			return
		var at := settlement().get_road_break(b["sea"], b["bits"])
		set_open(false)   # vinduet ligger ellers over stedet
		if at.x >= 0:
			view.camera.position = Vector2(at) + Vector2(0.5, 0.5)
			view.camera.zoom = Vector2.ONE * maxf(view.camera.zoom.x, 6.0)
			view._update_object_detail()
			view.road_tool.begin("road")
		elif int(b["bits"]) & 32:
			view.planner.begin_placement("kai")
		return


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
