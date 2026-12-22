extends SceneTree
## Balansebot: spiller bygda som en vanlig spiller over flere år på startstedene i alle regionene, uten grafikk.
## Ingen bestått/ikke bestått – den skriver en tabell å lese balansen av.
## Kjør: godot --headless --path game --script res://tests/balance_bot.gd -- --seed=42 --years=10 [--sites=0,1] [--out=fil.csv]

const PLAN_DAYS := 4        # hvor ofte boten ser over bygda
const REACH := 60           # hvor langt fra opphavet den bygger
const RISK_MAX := 0.15      # hus og fjøs legges ikke der faren er større

var s: SotsSettlement
var v: SotsValley
var o := Vector2i.ZERO
var taken: Array[Rect2i] = []
var fert: Image
var forest: Image           # tettheten av skog da dalen ble laget
var cut: Array[Vector2i] = []   # hogster som er hogd ut (ny hogst legges langt unna)
var out_lines := PackedStringArray()
var debug := false
var failed := {}            # typer uten plass -> dagen de ble prøvd sist
var watch := -1             # --watch=id: følg én person dag for dag (sammen med --debug=1)


func _initialize() -> void:
	var args := {"seed": "42", "years": "10", "sites": "", "out": ""}
	for a in OS.get_cmdline_user_args():
		var kv := a.trim_prefix("--").split("=")
		if kv.size() == 2:
			args[kv[0]] = kv[1]
	debug = args.get("debug", "") == "1"
	watch = int(args.get("watch", "-1"))
	var w := SotsWorld.new()
	w.generate(int(args["seed"]), {})
	var sites := w.get_start_sites()
	var pick: Array = range(sites.size())
	if args["sites"] != "":
		pick = Array(args["sites"].split(",")).map(func(t): return int(t))
	out_lines.append("seed,site,region,year,kind,alive,adults,births,deaths,hunger,cold,sickness,oldage,fire,hazard,drowned,moved_in,moved_out,mood,food_days,firewood_days,grain,houses,beds,homeless,cows,buildings,goals")
	print(out_lines[0])
	for i in pick:
		_play(w, int(args["seed"]), i, sites[i], int(args["years"]))
	if args["out"] != "":
		var f := FileAccess.open(args["out"], FileAccess.WRITE)
		f.store_string("\n".join(out_lines) + "\n")
	print("BALANSEBOT FERDIG")
	quit()


func _play(w: SotsWorld, wseed: int, index: int, site: Dictionary, years: int) -> void:
	v = w.generate_valley(int(site["x"]), int(site["y"]))
	s = SotsSettlement.new()
	if not s.start(v, 500, 500, PeopleData.load_all(), int(v.get_info()["seed"])):
		print("%d,%d,%s: kan ikke bosettes" % [wseed, index, site["region"]])
		return
	o = s.get_origin()
	taken.clear()
	failed.clear()
	fert = v.get_layer_image("fertility")
	forest = v.get_layer_image("tree_density")
	cut.clear()
	taken.append(Rect2i(o - Vector2i(4, 4), Vector2i(9, 9)))   # plass rundt opphavet
	for b in s.get_buildings():
		taken.append(Rect2i(b["x"], b["y"], b["w"], b["h"]))
	var tally := {}
	var winter := {}
	var last_plan := -100
	var last_year := 0
	var kind := str(s.get_year()["kind"])
	while true:
		s.step(66)   # omtrent en dag
		var c := s.get_calendar()
		if debug:
			_watch_hunger(c)
			if c["day"] >= 170 and c["day"] <= 240 and c["day"] % 5 == 0:
				_houses(c)
		for e in s.take_events():
			_count(tally, e)
		var day: int = c["year"] * 365 + c["day"]
		if c["year"] != last_year or s.is_game_over():
			_report(wseed, index, site, last_year, kind, tally, winter)
			tally = {}
			winter = {}
			last_year = c["year"]
			kind = str(s.get_year()["kind"])
			if last_year >= years or s.is_game_over():
				break
		if c["day"] >= 210 and winter.is_empty():
			winter = s.get_overview()
		if day - last_plan >= PLAN_DAYS:
			last_plan = day
			_plan(int(c["year"]), int(c["day"]))
	if s.is_game_over():
		print("%d,%d,%s: bygda døde ut i år %d" % [wseed, index, site["region"], last_year + 1])


func _count(t: Dictionary, e: Dictionary) -> void:
	var text := str(e["text"])
	match int(e["kind"]):
		0:
			var why := text.get_slice(" died of ", 1)
			t["d_" + why] = t.get("d_" + why, 0) + 1
			t["deaths"] = t.get("deaths", 0) + 1
		4: t["births"] = t.get("births", 0) + 1
		54, 57, 52, 11: t["n%d" % e["kind"]] = t.get("n%d" % e["kind"], 0) + 1


func _report(wseed: int, index: int, site: Dictionary, year: int, kind: String, t: Dictionary, winter: Dictionary) -> void:
	var v2 := s.get_overview()
	var hunger := 0
	var cold := 0
	var other := {"sickness": 0, "oldage": 0, "fire": 0, "hazard": 0, "drowned": 0}
	for k: String in t:
		if not k.begins_with("d_"):
			continue
		if "hunger" in k: hunger += t[k]
		elif "cold" in k: cold += t[k]
		elif "sick" in k: other["sickness"] += t[k]
		elif "age" in k: other["oldage"] += t[k]
		elif "fire" in k: other["fire"] += t[k]
		elif "ice" in k or "drown" in k: other["drowned"] += t[k]
		else: other["hazard"] += t[k]
	var done := {}
	for b in s.get_buildings():
		if b["state"] == "ferdig" and not b["merged"]:
			done[b["type"]] = done.get(b["type"], 0) + 1
	var parts := PackedStringArray()
	for k in done:
		parts.append("%s:%d" % [k, done[k]])
	var goals := 0
	for g in s.get_goals():
		goals += int(g["done"])
	# Flyttetallene er årets, og er nullstilt ved årsskiftet: personene telles i stedet
	var line := "%d,%d,%s,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%d,%d,%d,%d,%d,%d,%d,%s,%d" % [wseed, index, site["region"],
		year + 1, kind, s.get_alive_count(), v2["adults"], t.get("births", 0), t.get("deaths", 0), hunger, cold, other["sickness"],
		other["oldage"], other["fire"], other["hazard"], other["drowned"], winter.get("moved_in_year", 0), winter.get("moved_out_year", 0),
		v2["mood_avg"], winter.get("food_days", -1), winter.get("firewood_days", -1), winter.get("grain", -1), v2["houses"], v2["beds"],
		v2["homeless"], v2["cows"], " ".join(parts), goals]
	out_lines.append(line)
	print(line)
	if debug:
		_dump()


## --debug=1: tomtene som venter, fjøsene og lagrene ved årsskiftet
func _dump() -> void:
	for b in s.get_buildings():
		if b["state"] == "revet" or b["merged"]:
			continue
		if b["state"] != "ferdig":
			print("   tomt %s (%d,%d) venter %s tømmer %d/%d stein %d/%d" % [b["type"], b["x"], b["y"], b.get("wait"), b["timber_delivered"],
				b["timber_cost"], b["stone_delivered"], b["stone_cost"]])
		elif b["type"] in ["tommerhogst", "vedskjul"]:
			print("   %s (%d,%d) trær %d unge %d arb %d ved %d tømmer %d" % [b["type"], b["x"], b["y"], b.get("trees_left", -1),
				b.get("trees_young", -1), b.get("workers", []).size(),
				b.get("firewood", 0), b.get("timber", b.get("stock", {}).get("tommer", 0)) if b.get("stock") is Dictionary else 0])
		elif b["type"] in ["fjos", "sauefjos", "steinbrudd", "slatteng", "hesje"]:
			print("   %s kyr %d høy %d stein %d arb %s" % [b["type"], b["cows"], b["hay"], b["stone_stack"], b.get("workers")])
	print("   lager ", s.get_stock_totals())


# --- Spilleren ---

func _plan(year: int, day: int) -> void:
	var ov := s.get_overview()
	var stock := s.get_stock_totals()
	var pop := s.get_alive_count()
	var n := {}
	var open := 0
	for b in s.get_buildings():
		if b["state"] == "revet" or b["merged"]:
			continue
		n[b["type"]] = n.get(b["type"], 0) + 1
		if b["state"] != "ferdig":
			open += 1
	_staff(day, ov, stock)
	# Uthogd hogst: rives, og en ny legges i skogen (som en spiller gjør når byggvinduet sier «cut down»)
	for b in s.get_buildings():
		if b["type"] == "tommerhogst" and b["state"] == "ferdig" and int(b.get("trees_left", -1)) >= 0 and int(b["trees_left"]) < 15 \
				and int(b.get("trees_young", 0)) < 200 \
				and s.get_demolish_reason(b["id"]) == "":
			cut.append(Vector2i(b["x"], b["y"]))
			s.demolish(b["id"])
			n["tommerhogst"] = n.get("tommerhogst", 1) - 1
	var today := year * 365 + day
	var want: Array = []   # [type, antall, w, h, valg]
	# Veden holder ikke: flere hogster og vedskjul (som en spiller som ser veddagene falle)
	var short := 0 if ov["firewood_days"] >= 250 else 1 if ov["firewood_days"] >= 150 else 2
	want.append(["tommerhogst", (2 if pop > 30 else 1) + short])
	want.append(["aker", ceili(pop / 25.0), 8, 8])
	want.append(["vedskjul", 1 + pop / 45 + short])
	want.append(["tommerhus", 2])
	want.append(["slatteng", 1, 8, 8])
	want.append(["hesje", 3])
	want.append(["tommerhus", ceili((pop + 4) / 8.0)])
	want.append(["fjos", 1])
	want.append(["fiskebu", 1])
	want.append(["lager", 2 + pop / 60, 6, 6])
	want.append(["steinbrudd", 1])
	want.append(["potetaker", 1 + pop / 80, 6, 6])
	want.append(["stabbur", 1 + pop / 50, 3, 3])
	if year >= 1:
		want.append(["urtebu", 1])
		want.append(["bronn", 1 + pop / 50])
		want.append(["jegerbu", 1])
		want.append(["utforskerbu", 1])
		want.append(["kornlave", 1, 5, 4])
		want.append(["slatteng", 2, 8, 8])
		want.append(["hesje", 6])
	if year >= 2:
		want.append(["sagbruk", 1])
		want.append(["sauefjos", 1])
		want.append(["vevstue", 1])
		want.append(["naust", 1])
		want.append(["ulvegrav", 1])
	if year >= 3:
		want.append(["handelsbu", 1])
		want.append(["kirke", 1])
		want.append(["kvernhus", 1])
		want.append(["skolestue", 1])
	for r in want:
		if open >= 4:
			break
		var type: String = r[0]
		if n.get(type, 0) >= int(r[1]):
			continue
		if today - int(failed.get(type, -1000)) < 120:
			continue
		if not s.is_type_available(type):
			continue
		if _build(type, r[2] if r.size() > 2 else -1, r[3] if r.size() > 3 else -1):
			n[type] = n.get(type, 0) + 1
			open += 1
		else:
			failed[type] = today
	# Kyr og sauer kjøpes når maten holder lenge
	if ov["food_days"] > 300 and day < 150:
		for b in s.get_buildings():
			if b["type"] in ["fjos", "sauefjos"] and b["state"] == "ferdig" and b["cows"] < 4 and s.get_buy_cow_reason(b["id"]) == "":
				s.buy_cow(b["id"])
				break
	if n.has("handelsbu"):
		for g in s.get_trade()["goods"]:
			if g["id"] == "korn" and ov["food_days"] > 400: s.set_trade(g["index"], 1, int(ov["grain"] * 0.7))
			elif g["id"] == "korn": s.set_trade(g["index"], 0, 0)
			elif g["id"] in ["ovn", "glass"]: s.set_trade(g["index"], 2, 1 if g["id"] == "ovn" else 6)


## Arbeidsplassene etter årstid og lager: åkrene i sesongen, ved og tømmer bare når det trengs. Hvert bygg får først
## det det må ha, så fylles det på så langt folk rekker.
func _staff(day: int, ov: Dictionary, stock: Dictionary) -> void:
	var free := int(int(ov["adults"]) * 0.7)
	var season := day >= 10 and day < 210
	var need := {   # type: [minst, helst]
		"fjos": [1, 1], "sauefjos": [1, 1],
		"aker": [2, 3] if season else [0, 0], "potetaker": [1, 2] if season else [0, 0],
		"slatteng": [2, 3] if day >= 50 and day < 200 else [0, 0],
		"vedskjul": [1, 2] if ov["firewood_days"] < 300 else [0, 0],
		"tommerhogst": [2, 4] if stock["tommer"] < 120 else [0, 0],
		"steinbrudd": [2, 3] if stock["stein"] < 60 else [0, 0],
		"fiskebu": [1, 2], "naust": [2, 2], "jegerbu": [1, 2], "utforskerbu": [1, 2],
		"sagbruk": [1, 2] if stock["bord"] < 80 else [0, 0], "vevstue": [1, 2], "kvernhus": [1, 1]}
	var give := {}
	var bs := s.get_buildings()
	for step in 2:
		for type in need:
			for b in bs:
				if b["type"] != type or b["state"] != "ferdig" or b["merged"]:
					continue
				var more := mini(need[type][step] - int(give.get(b["id"], 0)), free)
				give[b["id"]] = give.get(b["id"], 0) + maxi(more, 0)
				free -= maxi(more, 0)
	for id in give:
		s.set_workers(id, give[id])


func _build(type: String, w: int, h: int) -> bool:
	if w < 0:
		for t in s.get_building_types():
			if t["id"] == type:
				w = t["w"]
				h = t["h"]
	var field := type in ["aker", "slatteng", "potetaker"]
	var camp := type == "tommerhogst"
	var safe := type in ["tommerhus", "fjos", "sauefjos", "kornlave", "stabbur", "kirke", "lager"]
	var reach := 110 if type in ["fiskebu", "naust", "handelsbu", "kvernhus", "sagbruk", "steinbrudd", "tommerhogst"] else REACH
	var best := Vector2i(-1, -1)
	var best_score := -1e9
	for r in range(5, reach, 2):
		if best.x >= 0 and not field and not camp:
			break
		if best.x >= 0 and best_score > 1.0 - (r + 2) * 0.008:
			break
		for q in _ring(r):
			var p: Vector2i = o + q - Vector2i(w / 2, h / 2)
			var rect := Rect2i(p, Vector2i(w, h))
			if _clash(rect) or not s.can_place(type, p.x, p.y, w, h):
				continue
			if safe:
				var hz := s.get_hazard(p.x, p.y, w, h)
				var risk := 0.0
				for k in ["flood", "avalanche", "surge", "slide", "rock"]:
					risk = maxf(risk, float(hz.get(k, 0.0)))
				if risk > RISK_MAX:
					continue
			var score := -r * 0.008
			if field:
				score += _fertility(rect)
			if camp:
				if _near_cut(p):
					continue
				score += _forest(p)
			if score > best_score:
				best_score = score
				best = p
	if best.x < 0:
		return false
	s.place_building(type, best.x, best.y, w, h)
	taken.append(Rect2i(best, Vector2i(w, h)))
	return true


## Skogen rundt en hogst (radius 40), som snitt av tettheten i et grovt rutenett
func _forest(p: Vector2i) -> float:
	var sum := 0.0
	var n := 0
	for dy in range(-36, 37, 8):
		for dx in range(-36, 37, 8):
			var q := p + Vector2i(dx, dy)
			if q.x >= 0 and q.y >= 0 and q.x < forest.get_width() and q.y < forest.get_height():
				sum += forest.get_pixel(q.x, q.y).r
			n += 1
	return sum / n


func _near_cut(p: Vector2i) -> bool:
	for c in cut:
		if absi(c.x - p.x) < 60 and absi(c.y - p.y) < 60:
			return true
	return false


func _ring(r: int) -> Array:
	var a := []
	for i in range(-r, r, 2):
		a.append_array([Vector2i(i, -r), Vector2i(r, i), Vector2i(-i, r), Vector2i(-r, -i)])
	return a


func _clash(rect: Rect2i) -> bool:
	var g := rect.grow(1)   # alltid en gangvei rundt byggene
	for t in taken:
		if g.intersects(t):
			return true
	return false


func _fertility(r: Rect2i) -> float:
	var sum := 0.0
	for y in range(r.position.y, r.end.y, 2):
		for x in range(r.position.x, r.end.x, 2):
			sum += fert.get_pixel(x, y).r
	return sum / ((r.size.x + 1) / 2 * ((r.size.y + 1) / 2))


## --debug=1: husene rundt vinteren – fyrt, ved i huset, husstand
func _houses(c: Dictionary) -> void:
	var line := "   hus år %d dag %d:" % [c["year"], c["day"]]
	for b in s.get_buildings():
		if b["type"] == "tommerhus" and b["state"] == "ferdig" and not b["merged"]:
			line += " %s/%d" % ["fyrt" if b.get("heated", false) else "kald", int(b.get("firewood", 0))]
	print(line, "  ved på lager ", s.get_stock_totals().get("ved", -1))


## --debug=1: hvem sulter mens det er mat på lager, eller fryser, og hva gjør de?
func _watch_hunger(c: Dictionary) -> void:
	if s.get_overview()["food_days"] < 30:
		return
	var needs := s.get_needs()
	for i in needs.size():
		if not needs[i] & 4:
			var p := s.get_person(i)
			if p["hunger"] < (0.4 if i == watch else 0.95) and p["warmth"] > (0.6 if i == watch else 0.1):
				continue
			var at := s.get_positions()[i]
			print("   %s år %d dag %d: %s (%d) sult %.2f varme %.2f helse %.2f ved %s jobb %s oppgave %s tilstand %s vei %d" % [
				"kald" if p["warmth"] <= 0.1 else "sulten", c["year"], c["day"], p["name"], i, p["hunger"], p["warmth"], p["health"], at,
				p["job"], p["task"], p["state"], s.get_path(i).size()])
