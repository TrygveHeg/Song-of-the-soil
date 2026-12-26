class_name Guide
extends PanelContainer
## M64: innføringen for nye spillere: ett råd om gangen i et lite vindu nede til høyre. Bare visning – stegene leser
## bygdas tilstand og er ferdige når bygda har det de ber om. Kan slås av (menyen, vinduet og pausemenyen); valget huskes.

const LAST_YEAR := 3          # fra og med det fjerde året vises ingen råd
const WIDTH := 400.0
const TIP_SECONDS := 40.0     # så lenge et råd om noe som har hendt, står før neste steg vises igjen

## Stegene i rekkefølge: id, overskrift, hva og hvorfor, og bygget «Show me» velger ("" = ingen knapp)
const STEPS := [
	{"id": "settle", "title": "Choose a place to live", "build": "",
		"text": "Press «Settle», then click in the valley. Look for level, fertile land with forest and water close by. The overlays in the panel to the left show fertility, and where floods and avalanches can strike."},
	{"id": "timber", "title": "Timber first", "build": "tommerhogst",
		"text": "Almost everything is built of timber, and the store holds only a little. Build a woodcutter's camp near the forest. Press Space to pause while you plan."},
	{"id": "woodcutters", "title": "Send people to work", "build": "",
		"text": "A finished workplace needs workers. Click the woodcutter's camp and press + until 3 or 4 people work there. People without a workplace carry, build and clear."},
	{"id": "field", "title": "Sow before spring is over", "build": "aker",
		"text": "Grain must be sown in spring to ripen before the frost. Mark two fields of about 8×8 on fertile ground, and give each of them 2 or 3 workers. One such field feeds about 25 people."},
	{"id": "woodshed", "title": "Firewood", "build": "vedskjul",
		"text": "Without firewood people freeze to death in winter. Build a woodshed close to the store and give it workers: they split timber into firewood."},
	{"id": "houses", "title": "A roof for everyone", "build": "tommerhus",
		"text": "Everyone needs a house before winter. A log house has 8 beds and costs 20 timber, so keep the woodcutters busy."},
	{"id": "hay", "title": "Hay for the cows", "build": "slatteng",
		"text": "The cows graze in summer but need hay in winter. Mark a hay meadow, build a few hesjes (racks where the grass dries) and a cowshed. Mow in summer: give the meadow workers."},
	{"id": "fuel", "title": "Ready for winter?", "build": "vedskjul",
		"text": "Winter lasts about 150 days. The line at the top shows how many days the firewood lasts. If it is too little, build another woodcutter's camp and another woodshed."},
	{"id": "food", "title": "Food until the next harvest", "build": "fiskebu",
		"text": "The food must last until next autumn. A fishing hut or a hunter's hut gives food all year, and potatoes ripen faster than grain."},
	{"id": "stone", "title": "Build to last", "build": "steinbrudd",
		"text": "A building without a foundation rots away in a few years. Build a quarry on stony ground, and tick «Foundation» in the plan when you build the next house."},
	{"id": "store", "title": "Room for everything", "build": "lager",
		"text": "When the store is full, goods are left on the ground. Mark a second stockpile near the houses. Later a stabbur keeps grain without spoilage."},
]
const DONE_TEXT := "The settlement can look after itself through its first winter. From here on, choose your own way. «Advice» (N) always says what the settlement needs most. Explore the valley, trade with the towns, or keep animals. «Goals» (O) has ideas, and «Statistics» (T) shows how it is going."

var view: ValleyView
var step := -1                 # steget som vises (-1 = ingen, STEPS.size() = ferdig)
var skipped := {}              # id → true
var tip := ""                  # rådet om noe som har hendt, som vises nå
var show_me: Button
var skip_button: Button
var _seen := {}                # rådene som er vist
var _tip_left := 0.0
var _placed := Vector2(-1, -1)  # der vi selv satte vinduet
var _finished := false         # avslutningen er lest
var _title: Label
var _text: Label
var _progress: Label


static func _file() -> String:
	return "user://test_innstillinger.cfg" if SaveGame.testing() else "user://innstillinger.cfg"


## Er rådene slått på? Standard er på for spilleren og av i testene
static func enabled() -> bool:
	var cfg := ConfigFile.new()
	cfg.load(_file())
	return bool(cfg.get_value("guide", "on", not SaveGame.testing()))


static func set_enabled(on: bool) -> void:
	var cfg := ConfigFile.new()
	cfg.load(_file())
	cfg.set_value("guide", "on", on)
	cfg.save(_file())


static func create(owner_view: ValleyView) -> Guide:
	var g := Guide.new()
	g.view = owner_view
	g.visible = false
	g.custom_minimum_size = Vector2(WIDTH, 0)
	var box := VBoxContainer.new()
	g.add_child(box)
	g._progress = Label.new()
	g._progress.theme_type_variation = &"SectionLabel"
	box.add_child(g._progress)
	g._title = Label.new()
	g._title.add_theme_font_size_override("font_size", 18)
	g._title.add_theme_color_override("font_color", Color(1.0, 0.84, 0.45))
	box.add_child(g._title)
	g._text = Label.new()
	g._text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	g._text.custom_minimum_size = Vector2(WIDTH - 30.0, 0)
	box.add_child(g._text)
	var row := HBoxContainer.new()
	box.add_child(row)
	g.show_me = g._button(row, "Show me", "Choose this building in the build bar", g.show_building)
	g.skip_button = g._button(row, "Skip", "", g.skip)
	g._button(row, "Turn off tips", "You can turn them on again in the pause menu (Esc)", func(): g.turn(false))
	return g


func _button(row: Container, text: String, tip_text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.tooltip_text = tip_text
	b.focus_mode = Control.FOCUS_NONE
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.pressed.connect(action)
	row.add_child(b)
	return b


func turn(on: bool) -> void:
	set_enabled(on)
	refresh()


## Bygdas tilstand, slik stegene og rådene trenger den
func state() -> Dictionary:
	var s := view.settlement
	if s == null:
		return {}
	var count := {}
	var workers := {}
	var worn := 0
	for b in s.get_buildings():
		if b["state"] == "revet":
			continue
		count[b["type"]] = int(count.get(b["type"], 0)) + 1
		workers[b["type"]] = int(workers.get(b["type"], 0)) + int(b["workers_wanted"])
	var ov := s.get_overview()
	worn = int(ov.get("worn", 0))
	var cal := s.get_calendar()
	return {"count": count, "workers": workers, "worn": worn, "homeless": int(ov["homeless"]), "food": float(ov["food_days"]),
		"wood": float(ov["firewood_days"]), "day": int(cal["day"]), "year": int(cal["year"]), "deaths": int(ov["deaths_year"]),
		"snow": float(s.get_weather()["snow_cm"]), "timber": int(s.get_stock_totals()["tommer"]),
		"case": not s.get_case().is_empty(),
		"heavy_gap": not _seen.has("road") and heavy_gap(s.get_trade())}


## M73: råd til en stor ting som mangler vei hjem
static func heavy_gap(t: Dictionary) -> bool:
	if int(t.get("post", -1)) < 0 and int(t.get("land_post", -1)) < 0:
		return false
	for g in t["goods"]:
		if g.get("heavy", false) and g.get("shop", false) and float(t["credit"]) >= float(g["buy"]) and TradeWindow.freight_text(g, {}, {}, 0, 0.0) != "" \
				and (int(g.get("missing_land", 0)) & (4 | 8 | 16) or int(g.get("missing_sea", 0)) & (16 | 32)):
			return true
	return false


static func _n(st: Dictionary, type_id: String) -> int:
	return int(st["count"].get(type_id, 0))


## Er steget gjort? st = state() ({} før bygda er grunnlagt)
static func done(id: String, st: Dictionary) -> bool:
	if st.is_empty():
		return false
	match id:
		"settle": return true
		"timber": return _n(st, "tommerhogst") > 0
		"woodcutters": return int(st["workers"].get("tommerhogst", 0)) >= 2
		"field": return _n(st, "aker") >= 2 and int(st["workers"].get("aker", 0)) >= 2 or _n(st, "aker") > 0 and int(st["day"]) > 120
		"woodshed": return _n(st, "vedskjul") > 0 and int(st["workers"].get("vedskjul", 0)) > 0
		"houses": return int(st["homeless"]) == 0
		"hay": return _n(st, "slatteng") > 0 and _n(st, "hesje") > 0 and _n(st, "fjos") > 0
		"fuel": return float(st["wood"]) >= 150.0 or (float(st["wood"]) < 0.0 and int(st["homeless"]) == 0)   # < 0: ingen fyring trengs
		"food": return float(st["food"]) >= 250.0 and (_n(st, "fiskebu") + _n(st, "jegerbu") + _n(st, "naust") + _n(st, "potetaker")) > 0
		"stone": return _n(st, "steinbrudd") > 0
		"store": return _n(st, "lager") + _n(st, "stabbur") + _n(st, "kornlave") > 1
	return true


## Hvor langt man er kommet på steget ("" = ingenting å telle)
static func progress(id: String, st: Dictionary) -> String:
	if st.is_empty():
		return ""
	match id:
		"woodcutters": return "Workers wanted at the camp: %d" % int(st["workers"].get("tommerhogst", 0))
		"field": return "Fields: %d of 2, with %d workers" % [_n(st, "aker"), int(st["workers"].get("aker", 0))]
		"woodshed": return "Woodsheds: %d, with %d workers" % [_n(st, "vedskjul"), int(st["workers"].get("vedskjul", 0))]
		"houses": return "Without a house: %d people. Log houses: %d" % [int(st["homeless"]), _n(st, "tommerhus")]
		"hay": return "Hay meadow %s, hesje %s, cowshed %s" % [_tick(st, "slatteng"), _tick(st, "hesje"), _tick(st, "fjos")]
		"fuel": return "The firewood lasts %d of 150 days" % maxi(0, int(st["wood"]))
		"food": return "The food lasts %d of 250 days" % maxi(0, int(st["food"]))
	return ""


static func _tick(st: Dictionary, type_id: String) -> String:
	return "✓" if _n(st, type_id) > 0 else "–"


## Det første som mangler på et steg med flere bygg (høyet), ellers stegets eget bygg
static func building_for(s: Dictionary, st: Dictionary) -> String:
	if s["id"] == "hay" and not st.is_empty():
		for t in ["slatteng", "hesje", "fjos"]:
			if _n(st, t) == 0:
				return t
	return String(s["build"])


## Råd om noe som hender for første gang: [id, tekst] eller []
func _new_tip(st: Dictionary) -> Array:
	var tips := [
		["ground", "Logs lie on the ground because the stores are full. Mark another stockpile, or click the red warning at the top to see where they are.", not view.ground_logs_warning(0).is_empty() and int(st["timber"]) > 60],
		["homeless", "Autumn is here and %d people have no house. Set «Building» to high under «Priorities» (P), or put more people in the woodcutter's camp." % int(st["homeless"]), int(st["day"]) >= 150 and int(st["day"]) < 330 and int(st["homeless"]) > 0],
		["snow", "The first snow. Fields rest until spring, so move the field workers to timber, firewood or the quarry. The lakes freeze after some cold weeks and can be crossed.", float(st["snow"]) > 1.0 and int(st["day"]) > 180],
		["death", "Someone has died. The settlement lays out a graveyard and buries the dead by itself. «Events» (H) tells what happened, and a click on a person shows how they are.", int(st["deaths"]) > 0],
		["assembly", "Once a year, in autumn, every household meets at the assembly. This year there is a matter to settle. Open «Assembly», read what each choice leads to, and pick one. If you do nothing, the households vote.", bool(st.get("case", false))],
		["worn", "Some buildings are wearing out. They are repaired with timber when there is any to spare; a foundation of stone makes new ones last much longer.", int(st["worn"]) > 0],
		["road", "You can afford machines from the merchant's store, but no road leads there yet. «Trade» shows what each of them needs to be brought home, and the way there. In winter a horse can pull a sled over the snow instead.", bool(st.get("heavy_gap", false))],
		["soil", "The same crop year after year tires the soil. Click a field and choose «Rotate», and the settlement changes the crop itself and rests the field when it needs it.", int(st["year"]) >= 1 and int(st["day"]) < 60 and _n(st, "aker") > 0],
		["others", "You are not alone in this land. «Back to the continent» shows other settlements and towns: click one to see what it needs, or to visit.", int(st["year"]) >= 1 and int(view.world_meta.get("options", {}).get("villages", 0)) > 0],
	]
	for t in tips:
		if t[2] and not _seen.has(t[0]):
			return t
	return []


## Hører innføringen hjemme i denne dalen nå?
func wanted() -> bool:
	if not enabled() or view.foreign != "" or view.daughter or view.neighbour_known or (view.settlement == null and view.home_dir != ""):
		return false
	return view.settlement == null or (int(view.settlement.get_calendar()["year"]) < LAST_YEAR and not view.settlement.is_game_over())


func _process(delta: float) -> void:
	if tip != "" and visible:
		_tip_left -= delta
		if _tip_left <= 0.0:
			close_tip()


## Kalles jevnlig fra dalvisningen (fire ganger i sekundet)
func refresh() -> void:
	if not wanted() or _finished:
		visible = false
		return
	var st := state()
	if tip == "" and not st.is_empty():
		var t := _new_tip(st)
		if not t.is_empty():
			_seen[t[0]] = true
			tip = t[1]
			_tip_left = TIP_SECONDS
	step = STEPS.size()
	for i in STEPS.size():
		if not skipped.has(STEPS[i]["id"]) and not done(STEPS[i]["id"], st):
			step = i
			break
	visible = true
	if tip != "":
		_progress.text = "Tip"
		_title.visible = false
		_text.text = tip
		show_me.visible = false
		skip_button.text = "OK"
	elif step >= STEPS.size():
		_progress.text = "First steps – done"
		_title.visible = true
		_title.text = "Well begun"
		_text.text = DONE_TEXT
		show_me.visible = false
		skip_button.text = "OK"
	else:
		var s: Dictionary = STEPS[step]
		var how := progress(s["id"], st)
		_progress.text = "First steps  %d of %d" % [step + 1, STEPS.size()]
		_title.visible = true
		_title.text = s["title"]
		_text.text = s["text"] + ("\n" + how if how != "" else "")
		show_me.visible = building_for(s, st) != "" and view.settlement != null
		skip_button.text = "Skip"
	_place()


## Nede til høyre, over byggelinja når den når bort dit. Har spilleren flyttet vinduet, blir det stående.
func _place() -> void:
	size = Vector2(WIDTH, 0)   # krymper til teksten
	if _placed.x >= 0.0 and position.distance_to(_placed) > 1.0:
		return
	var vs := get_viewport_rect().size
	var bottom := vs.y - 60.0   # v1.14.2: over linjene om ruta under musa
	if view.build_bar.visible and view.build_bar.get_rect().end.x > vs.x - WIDTH - 8.0:
		bottom = view.build_bar.get_rect().position.y - 8.0
	position = Vector2(vs.x - WIDTH - 8.0, bottom - get_combined_minimum_size().y)
	_placed = position


func close_tip() -> void:
	tip = ""
	refresh()


## «Skip» på et steg, «OK» på et råd og på avslutningen
func skip() -> void:
	if tip != "":
		close_tip()
		return
	if step >= STEPS.size():
		_finished = true
	elif step >= 0:
		skipped[STEPS[step]["id"]] = true
	refresh()


## Åpner riktig fane i byggelinja og velger bygget, så spilleren kan merke tomta
func show_building() -> void:
	if step < 0 or step >= STEPS.size() or view.settlement == null:
		return
	var type_id := building_for(STEPS[step], state())
	if type_id == "":
		return
	view.planner.show_build_category(BuildCatalog.category_of(type_id))
	view.planner.begin_placement(type_id)
