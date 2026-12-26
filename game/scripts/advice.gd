class_name Advice
## v1.15 (M78): rådgiveren. list(state(view)) gir det bygda bør gjøre nå, viktigst først. Ren funksjon av bygdas tilstand,
## uten hukommelse: et råd forsvinner når det er fulgt. Bare visning.
## Et råd: {id, level (NOW/SOON/IDEA), title, why, do, build, open, pos, building}

enum { NOW, SOON, IDEA }
const LEVEL_TEXT := ["Now", "Soon", "Ideas for later"]
const MOST_IDEAS := 4
const LOW_FOOD := 60.0      # under så mange dager mat er det alvor
## Arbeidsplasser som ikke gjør noe uten folk (åker og eng har egne råd)
const WORKPLACES := ["tommerhogst", "vedskjul", "fiskebu", "jegerbu", "naust", "steinbrudd", "fjos", "sauefjos", "geitefjos", "kvernhus", "sagbruk",
	"malmgrop", "blesterovn", "vevstue", "kolmile", "tjarebrenneri", "smie", "utforskerbu"]
const FIELDS := ["aker", "potetaker", "linaker"]


static func _centre(b: Dictionary) -> Vector2:
	return Vector2(b["x"] + b["w"] * 0.5, b["y"] + b["h"] * 0.5)


## Tallene rådene bygger på, samlet ett sted (testene endrer dem)
static func state(view: Node) -> Dictionary:
	var s: SotsSettlement = view.settlement
	if s == null:
		return {}
	var count := {}
	var sites := {}
	var idle: Array = []          # ferdige arbeidsplasser uten folk
	var idle_fields: Array = []
	var ripe: Array = []
	var tired: Array = []
	var stuck: Array = []         # tomter som venter på noe de ikke får
	var bare: Array = []
	var fires: Array = []
	var meadow_idle: Array = []
	var cargo := {}
	var wanted := 0
	var stores := 0
	var room := 0                 # plass i lagrene (vektenheter)
	for b in s.get_buildings():
		if b["state"] == "revet":
			continue
		var t: String = b["type"]
		var workers := int(b["workers_wanted"])
		wanted += workers
		if b["state"] != "ferdig":
			sites[t] = int(sites.get(t, 0)) + 1
			if int(b.get("wait", 0)) & (1 | 2 | 4 | 8 | 256 | 512):
				stuck.append(b)
			continue
		count[t] = int(count.get(t, 0)) + 1
		if t in WORKPLACES and workers == 0:
			idle.append(b)
		if t in FIELDS:
			if workers == 0 and String(b.get("crop", "")) != "fallow":
				(ripe if b.get("field", PackedByteArray()).count(2) >= ValleyView.RIPE_WARN else idle_fields).append(b)
			if float(b.get("soil", 1.0)) < 0.6 and String(b.get("crop_plan", "")) != "rotate":
				tired.append(b)
		if t == "slatteng" and workers == 0:
			meadow_idle.append(b)
		if int(b.get("trees_left", -1)) == 0:
			bare.append(b)
		if b.get("fire", 0):
			fires.append(b)
		if cargo.is_empty() and not b.get("cargo_in", {}).is_empty():
			cargo = b
		if int(b.get("capacity", 0)) > 0 and int(b.get("beds", 0)) == 0:   # ikke jordkjeller
			stores += 1
			room += maxi(0, int(b["capacity"]) - int(b["used"]))
	var needs := s.get_needs()
	var pos := s.get_positions()
	var hungry := 0
	var cold := 0
	var where := Vector2(-1, -1)
	for i in needs.size():
		var n := int(needs[i])
		if n & 12:   # død eller på langtur
			continue
		hungry += n & 1
		cold += (n >> 1) & 1
		if n & 3 and where.x < 0.0 and i < pos.size():
			where = pos[i]
	var avail := {}
	for t in view.planner.types:
		avail[t] = s.is_type_available(t)
	var orders := 0
	for o in s.get_trade().get("orders", []):
		orders += 0 if o["accepted"] else 1
	var asks := 0
	for a in s.get_asks():
		asks += 0 if a["accepted"] else 1
	var pred := s.get_predators()
	return {"o": s.get_overview(), "cal": s.get_calendar(), "count": count, "sites": sites, "idle": idle, "idle_fields": idle_fields,
		"ripe": ripe, "tired": tired, "stuck": stuck, "bare": bare, "fires": fires, "meadow_idle": meadow_idle, "cargo": cargo,
		"wanted": wanted, "stores": stores, "room": room, "hungry": hungry, "cold": cold, "where": where, "avail": avail,
		"case": s.get_case(), "orders": orders, "asks": asks, "predators": maxf(float(pred["wolf"]), float(pred["bear"])),
		"dogs": int(pred["dogs"]), "rank": s.get_rank()}


static func _has(st: Dictionary, t: String) -> bool:
	return int(st["count"].get(t, 0)) + int(st["sites"].get(t, 0)) > 0


static func _any_field(st: Dictionary) -> bool:
	return FIELDS.any(func(t): return _has(st, t))


## «Field 12» eller «Field 12 and 2 more»
static func _names(some: Array) -> String:
	return String(some[0]["name"]) + (" and %d more" % (some.size() - 1) if some.size() > 1 else "")


static func _people(n: int, one: String, many: String) -> String:
	return "1 person " + one if n == 1 else "%d people %s" % [n, many]


static func _at(b: Dictionary, extra := {}) -> Dictionary:
	return {"pos": _centre(b), "building": int(b["id"])}.merged(extra)


static func list(st: Dictionary) -> Array:
	var out: Array = []
	if st.is_empty():
		return out
	var add := func(id: String, level: int, title: String, why: String, do: String, extra := {}):
		var r := {"id": id, "level": level, "title": title, "why": why, "do": do}
		r.merge(extra)
		if r.has("build") and not st["avail"].get(r["build"], false):   # bare det som kan bygges nå
			r.erase("build")
		out.append(r)
	_now(st, add)
	_soon(st, add)
	out.append_array(_ideas(st))
	var sorted: Array = []   # viktigst først, ellers i rekkefølgen de er lagt til
	for level in 3:
		sorted.append_array(out.filter(func(r): return r["level"] == level))
	return sorted


## Folk, mat, varme og det som har en frist (noen av dem er bare «snart» tidlig på året)
static func _now(st: Dictionary, add: Callable) -> void:
	var o: Dictionary = st["o"]
	var day := int(st["cal"]["day"])
	var food := float(o["food_days"])
	var wood := float(o["firewood_days"])
	var winter := InfoText.winter_days_left(day)
	if not st["fires"].is_empty():
		add.call("fire", NOW, "A building is on fire", "%s is burning. The fire can spread to buildings close by." % _names(st["fires"]),
			"People nearby carry water by themselves. Afterwards, dig a well near the houses.", _at(st["fires"][0]))
	if not st["case"].is_empty() and int(st["case"]["choice"]) == 0:
		var t := TingWindow.case_def(st["case"]["id"])
		add.call("case", NOW, "Choose in the assembly", "This year's matter: %s. %s" % [String(t["title"]).to_lower(), t["about"]],
			"Open the Assembly window and choose. You have %d days. After that the households vote." % int(st["case"]["days"]), {"open": "ting"})
	if int(st["hungry"]) > 0:
		add.call("hungry", NOW, _people(int(st["hungry"]), "is starving", "are starving"),
			"They lose health every day until they eat. The food in store lasts %d days." % maxi(0, int(food)),
			"If the stores are nearly empty: fish, hunt or buy food. If there is plenty of food, they are too far from it: build a store closer to where they work.",
			{"pos": st["where"], "build": "fiskebu" if food < LOW_FOOD else "lager"})
	if int(st["cold"]) > 0:
		add.call("cold", NOW, _people(int(st["cold"]), "is freezing", "are freezing"),
			"They have no house, no firewood at home, or are far out in the cold.",
			"See that everyone has a house, and that the woodshed has workers and timber.", {"pos": st["where"], "build": "vedskjul"})
	if not st["ripe"].is_empty():
		add.call("ripe", NOW, "Ripe crops and nobody to harvest", "%s has ripe crops. What still stands there when the frost comes, is lost." % _names(st["ripe"]),
			"Click the field and press + to give it workers.", _at(st["ripe"][0]))
	var homeless := int(o["homeless"])
	if homeless > 0:
		var building := int(st["sites"].get("tommerhus", 0))
		add.call("homeless", NOW if day >= 120 else SOON, _people(homeless, "has no house", "have no house"),
			"Without a house people freeze in winter, and they are unhappy all year.",
			"Build log houses. One has 8 beds and costs 20 timber." + (" %d %s being built already." % [building, "is" if building == 1 else "are"] if building > 0 else ""),
			{"build": "tommerhus"})
	if day >= 120 and wood >= 0.0 and wood < winter:
		add.call("firewood", NOW if day >= 150 else SOON, "Not enough firewood for the winter",
			"The first house runs out in %d days, and about %d winter days are left." % [maxi(0, int(wood)), ceili(winter)],
			"Put more people in the woodshed and the woodcutter's camp, or build another of each.", {"build": "vedskjul"})
	var harvest := 140 - day if day < 140 else 365 - day + 140
	if food >= 0.0 and int(st["hungry"]) == 0 and food < minf(LOW_FOOD, harvest):
		add.call("food_low", NOW, "The food lasts only %d days" % int(food), "It is about %d days until the next harvest. When the stores are empty, people starve." % harvest,
			"A fishing hut or a hunter's hut gives food all year. With a trading post you can also buy food.", {"build": "fiskebu"})
	elif food >= 0.0 and day >= 150 and food < harvest * 0.9:
		add.call("food_winter", SOON, "The food will not last until the harvest", "It lasts %d days, and it is about %d days until the next harvest." % [int(food), harvest],
			"Fish, hunt or buy food now, and mark one more field for next spring.", {"build": "jegerbu"})
	if day < 60 and not _any_field(st):
		add.call("field", NOW, "Sow before spring is over", "There are no fields. Grain that is sown after spring does not ripen before the frost.",
			"Mark a field on fertile ground and give it 2 or 3 workers.", {"build": "aker"})
	elif day < 70 and not st["idle_fields"].is_empty():
		add.call("sow", NOW, "Nobody is sowing", "%s has no workers. Grain must be sown in spring to ripen in time." % _names(st["idle_fields"]),
			"Click the field and press + to give it 2 or 3 workers.", _at(st["idle_fields"][0]))


static func _soon(st: Dictionary, add: Callable) -> void:
	var o: Dictionary = st["o"]
	var day := int(st["cal"]["day"])
	var folk := int(o["adults"]) + int(o["children"]) + int(o["elders"])
	var free := int(o["adults"]) - int(st["wanted"])
	var animals := int(o["cows"]) + int(o["sheep"]) + int(o["goats"]) + int(o["horses"])
	var winter := InfoText.winter_days_left(day)
	if int(o["sick"]) >= 3 and not _has(st, "urtebu"):
		add.call("sick", SOON, _people(int(o["sick"]), "is sick", "are sick"), "The sick do not work, and some may die. Sickness spreads fastest in crowded and cold houses.",
			"Build a herb hut near the houses.", {"build": "urtebu"})
	if int(o["loose_cows"]) > 0:
		add.call("loose", SOON, "%d of the cows have no cowshed" % int(o["loose_cows"]), "Cows without a cowshed get no hay in winter, and starve.",
			"Build a cowshed, or one more.", {"build": "fjos"})
	if animals > 0:
		if not _has(st, "slatteng") or not _has(st, "hesje"):
			add.call("hay_none", SOON, "The animals need hay for the winter", "They live on hay all winter. Grass is mown on a hay meadow and dried on hesjes (hay racks).",
				"Mark a hay meadow, with a few hesjes beside it.", {"build": "hesje" if _has(st, "slatteng") else "slatteng"})
		elif day >= 60 and day < 150 and not st["meadow_idle"].is_empty():
			add.call("mow", SOON, "Nobody mows the hay meadow", "%s has no workers. Hay is made in summer, in dry weather." % _names(st["meadow_idle"]),
				"Click the meadow and press + to give it workers until autumn.", _at(st["meadow_idle"][0]))
		elif day >= 150 and float(o["hay_days"]) >= 0.0 and float(o["hay_days"]) < winter:
			add.call("hay_low", SOON, "The hay will not last the winter", "It lasts %d days, and about %d winter days are left. Animals without hay starve." % [int(o["hay_days"]), ceili(winter)],
				"Next summer: a bigger meadow, more hesjes and more workers there.", {"build": "slatteng"})
	if not st["bare"].is_empty():
		add.call("trees", SOON, "No trees left to fell", "%s has no big trees around it any more, so no timber comes from there." % _names(st["bare"]),
			"Build a new woodcutter's camp where the forest is thick, and move the workers there.", _at(st["bare"][0], {"build": "tommerhogst"}))
	if int(st["stores"]) > 0 and int(st["room"]) < 20:
		add.call("room", SOON, "The stores are full", "Goods that find no room are left lying where they were made, and work stops there.",
			"Mark one more stockpile near the houses.", {"build": "lager"})
	if not st["stuck"].is_empty():
		var lines := InfoText.site_wait_lines(int(st["stuck"][0]["wait"]))
		add.call("stuck", SOON, "Building work has stopped", "%s: %s." % [_names(st["stuck"]), String(lines[0]).to_lower().trim_suffix(".")],
			"Click the site to see everything it waits for.", _at(st["stuck"][0]))
	if not st["idle"].is_empty() and free >= 2:   # ellers er rådet å frigjøre folk først
		add.call("idle", SOON, "A workplace without workers" if st["idle"].size() == 1 else "%d workplaces without workers" % st["idle"].size(),
			"Nobody works at %s, so nothing is made there." % _names(st["idle"]),
			"Click it and press + to send people there, or leave it if you do not need it now.", _at(st["idle"][0]))
	if int(st["orders"]) > 0:
		add.call("orders", SOON, "A town waits for an answer", "It asks for goods and pays well. Saying no costs nothing.", "Answer in the Trade window.", {"open": "trade"})
	if int(st["asks"]) > 0:
		add.call("asks", SOON, "Your neighbours ask for help", "Those you help will remember it, and may help you later.", "Answer in the Trade window.", {"open": "trade"})
	if folk > 10 and free < 2:
		add.call("hands", SOON, "Nobody is free for shared work", "Everyone has a fixed workplace. Few are left to build, carry goods and bring firewood to the houses.",
			"Take a few people off a workplace you can do without: click it and press −.", {"open": "priorities"})
		if not st["cargo"].is_empty():
			add.call("cargo", SOON, "Goods wait to be carried to a store", "They lie at %s and cannot be used yet." % String(st["cargo"]["name"]),
				"Free some people, or set «Building materials» to high.", _at(st["cargo"], {"open": "priorities"}))
	var sad := int(o["unhappy_households"])
	if sad > 0:
		add.call("unhappy", SOON, "An unhappy household" if sad == 1 else "%d unhappy households" % sad, "They move away if nothing gets better.",
			"Click some people to see what makes them sad. A church, varied food and room for everyone helps.", {"open": "overview", "build": "tommerhus" if _has(st, "kirke") else "kirke"})
	if not st["tired"].is_empty():
		add.call("soil", SOON, "Tired soil", "%s has had the same crop for years, and gives less." % _names(st["tired"]),
			"Click the field and choose «Rotate». The settlement then changes the crop by itself.", _at(st["tired"][0]))
	if animals > 0 and float(st["predators"]) >= 0.35 and int(st["dogs"]) == 0 and not _has(st, "ulvegrav"):
		add.call("predators", SOON, "Many wolves or bears", "They take animals that graze without protection.", "Build a wolf pit near the pasture, or buy a dog.", {"build": "ulvegrav"})
	if int(o["worn"]) >= 3:
		add.call("worn", SOON, "%d buildings are wearing out" % int(o["worn"]), "Buildings that are not repaired fall down in the end.",
			"Keep timber in store and set «Maintenance» higher. Buildings with a stone foundation last much longer.", {"open": "priorities"})


## Det neste som gjør bygda bedre, i den rekkefølgen det pleier å lønne seg
static func _ideas(st: Dictionary) -> Array:
	var o: Dictionary = st["o"]
	var folk := int(o["adults"]) + int(o["children"]) + int(o["elders"])
	var spoiled := int(o["spoiled_year"])
	var ideas: Array = []
	for i in [
		["fiskebu", "A fishing hut", "Food all year round, also when the harvest fails.", not _has(st, "jegerbu") and not _has(st, "naust")],
		["steinbrudd", "A quarry", "Buildings with a stone foundation last much longer, and many buildings need stone.", true],
		["stabbur", "A stabbur", "%d goods have spoiled this year. Grain in a stabbur does not spoil." % spoiled, spoiled > 20],
		["utforskerbu", "An explorer's hut", "Explorers find ore, stone and game you do not know about.", float(o["explored_share"]) < 0.9],
		["bronn", "A well", "Clean water, and help when a house catches fire.", true],
		["handelsbu", "A trading post", "Sell what you have too much of, and buy glass, stoves, tools and food.", true],
		["urtebu", "A herb hut", "Milder sickness for those who live near it.", folk >= 40],
		["sagbruk", "A sawmill", "Planks for a church, a school and fine houses. It needs a stream with a fall.", folk >= 40],
		["kirke", "A church", "Those who live near it are happier.", folk >= 40],
		["vevstue", "A weaving house", "With clothes in store people get cold more slowly.", folk >= 30],
		["blesterovn", "A bloomery", "Iron tools make all work faster. It needs bog ore and charcoal.", folk >= 50],
		["skolestue", "A schoolhouse", "Children who go to school become handy when they grow up.", folk >= 50],
	]:
		if i[3] and not _has(st, i[0]) and st["avail"].get(i[0], false):
			ideas.append({"id": "idea_" + i[0], "level": IDEA, "title": i[1], "why": i[2], "do": "", "build": i[0]})
	var rank: Dictionary = st["rank"]
	var left: Array[String] = []
	for n in rank["needs"]:
		if float(n["have"]) < float(n["need"]):
			left.append("%s (%d of %d)" % [String(n["what"]).to_lower(), int(n["have"]), int(n["need"])])
	if not left.is_empty():
		ideas.insert(mini(1, ideas.size()), {"id": "rank", "level": IDEA, "title": "Next stage: " + String(rank["next"]),
			"why": "The settlement grows into a new stage when it has enough. Still missing: %s." % ", ".join(left), "do": "", "open": "goals"})
	return ideas.slice(0, MOST_IDEAS)
