extends SceneTree
## Balansebot: spiller bygda som en vanlig spiller over flere år på startstedene i alle regionene, uten grafikk.
## Skriver en tabell (ett år per linje) og en oppsummering per seed. Med --check=1 avslutter den med kode 1 når
## balansekravene under ikke holder (balansesjekken, se docs/STATUS.md).
## Kjør: godot --headless --path game --script res://tests/balance_bot.gd -- --seed=42 --years=10 [--sites=0,1] [--out=fil.csv] [--save=mappe]
##       … -- --seeds=42,7,2026 --years=12 --check=1     (balansesjekken, ca. 2 min per seed og 10 år)
## Som en spiller: grunnlegger bygda der jorda er god og skogen nær (_origins), bygger grunnmur når det er stein,
## flytter uthogde hogster (men aldri den siste uten tømmer på lager), og når veden ikke rekker vinteren, får ved
## forrang foran tomtene og vedlikeholdet, og bare hogster, vedskjul og hus bygges.

const PLAN_DAYS := 4        # hvor ofte boten ser over bygda
const REACH := 60           # hvor langt fra opphavet den bygger
const RISK_MAX := 0.15      # hus og fjøs legges ikke der faren er større
# Balansekravene (--check=1)
const CHECK_EARLIEST_END := 5     # ingen bygd dør ut før dette året
const CHECK_SURVIVE := 0.75       # minst denne andelen av bygdene lever ved slutten
const CHECK_NEED_DEATHS := 1.5    # høyst så mange døde av sult og kulde per bygd og år (snitt over alle)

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
var cur := {}               # bygda som spilles nå: år, sult og kulde (til oppsummeringen)
var results: Array[Dictionary] = []
var trace_from := -1        # --trace=år: hver 20. dag fra det året: ved, tømmer, hogstene og hva folk gjør
var store_near_camps := false   # --campstore=1: et lager ved hver hogst (hjalp ikke i seed 2026, derfor av)
var save_dir := ""          # --save=mappe: bygda lagres når den er spilt (seed_sted.bin), til feilsøking og skjermbilder


func _initialize() -> void:
	var args := {"seed": "42", "years": "10", "sites": "", "out": ""}
	for a in OS.get_cmdline_user_args():
		var kv := a.trim_prefix("--").split("=")
		if kv.size() == 2:
			args[kv[0]] = kv[1]
	debug = args.get("debug", "") == "1"
	watch = int(args.get("watch", "-1"))
	save_dir = args.get("save", "")
	store_near_camps = args.get("campstore", "0") != "0"
	trace_from = int(args.get("trace", "-1"))
	var seeds: Array = [int(args["seed"])]
	if args.has("seeds"):
		seeds = Array(args["seeds"].split(",")).map(func(t): return int(t))
	out_lines.append("seed,site,region,year,kind,alive,adults,births,deaths,hunger,cold,sickness,oldage,fire,hazard,drowned,moved_in,moved_out,mood,food_days,firewood_days,grain,houses,beds,homeless,cows,buildings,goals")
	print(out_lines[0])
	for wseed in seeds:
		var w := SotsWorld.new()
		w.generate(wseed, {})
		var sites := w.get_start_sites()
		var pick: Array = range(sites.size())
		if args["sites"] != "":
			pick = Array(args["sites"].split(",")).map(func(t): return int(t))
		for i in pick:
			if i < sites.size():
				_play(w, wseed, i, sites[i], int(args["years"]))
	if args["out"] != "":
		var f := FileAccess.open(args["out"], FileAccess.WRITE)
		f.store_string("\n".join(out_lines) + "\n")
	var ok := _summary(int(args["years"]))
	print("BALANSEBOT FERDIG")
	quit(0 if ok or args.get("check", "") != "1" else 1)


## Stedene i dalen bygda kan grunnlegges, best først: god jord innen 30 ruter, skog innen 45, ingen naturfare
## nærmere enn 8 ruter og ikke for langt fra midten (dalen er laget rundt startruta)
func _origins() -> Array[Vector2i]:
	var fe := v.get_layer_image("fertility")
	var tr := v.get_layer_image("tree_density")
	var gr := v.get_layer_image("ground")
	var risks: Array[Image] = []
	for n in ["flood_risk", "avalanche_risk", "surge_risk", "slide_risk", "rock_risk"]:
		var im := v.get_layer_image(n)
		if im != null and not im.is_empty():
			risks.append(im)
	var W := fe.get_width()
	var H := fe.get_height()
	var scored: Array = []
	for cy in range(H / 5, H * 4 / 5, 25):
		for cx in range(W / 5, W * 4 / 5, 25):
			var g := int(gr.get_pixel(cx, cy).r)
			if g <= 2:   # hav, innsjø, elv
				continue
			var risky := false
			for im in risks:
				for dy in range(-8, 9, 4):
					for dx in range(-8, 9, 4):
						var q := Vector2i(clampi(cx + dx, 0, W - 1), clampi(cy + dy, 0, H - 1))
						if im.get_pixel(q.x, q.y).r > 0.05:
							risky = true
			if risky:
				continue
			var f := 0.0
			var t := 0.0
			var n := 0
			for dy in range(-45, 46, 9):
				for dx in range(-45, 46, 9):
					var q := Vector2i(clampi(cx + dx, 0, W - 1), clampi(cy + dy, 0, H - 1))
					t += tr.get_pixel(q.x, q.y).r
					if absi(dx) <= 27 and absi(dy) <= 27:
						f += fe.get_pixel(q.x, q.y).r
					n += 1
			var score := f / 49.0 + 0.7 * minf(t / n, 0.5) - Vector2(cx - W / 2, cy - H / 2).length() * 0.0005
			scored.append([score, Vector2i(cx, cy)])
	scored.sort_custom(func(a, b): return a[0] > b[0])
	var out: Array[Vector2i] = []
	for e in scored:
		out.append(e[1])
	out.append(Vector2i(W / 2, H / 2))
	return out


## Oppsummering og balansekravene. Gir true når kravene holder.
func _summary(years: int) -> bool:
	print("--- oppsummering ---")
	var by_seed := {}
	for r in results:
		by_seed[r["seed"]] = by_seed.get(r["seed"], []) + [r]
	var alive := 0
	var need := 0
	var village_years := 0
	var early: Array[String] = []
	for sd in by_seed:
		var line := "seed %d:" % sd
		for r: Dictionary in by_seed[sd]:
			line += " %d:%s" % [r["site"], ("%d" % r["people"]) if not r["died"] else "†år%d" % r["years"]]
			alive += 0 if r["died"] else 1
			need += r["hunger"] + r["cold"]
			village_years += r["years"]
			if r["died"] and r["years"] < CHECK_EARLIEST_END:
				early.append("seed %d sted %d døde ut i år %d" % [sd, r["site"], r["years"]])
		print(line)
	var n := results.size()
	var share := float(alive) / maxf(1.0, n)
	var per_year := float(need) / maxf(1.0, village_years)
	print("lever ved slutten: %d av %d (%.0f %%, krav %.0f %%)" % [alive, n, share * 100.0, CHECK_SURVIVE * 100.0])
	print("døde av sult og kulde: %d, %.2f per bygd og år (krav høyst %.2f)" % [need, per_year, CHECK_NEED_DEATHS])
	var ok := early.is_empty() and share >= CHECK_SURVIVE and per_year <= CHECK_NEED_DEATHS
	for e in early:
		print("for tidlig: " + e)
	print("BALANSE %s" % ("BESTÅTT" if ok else "IKKE BESTÅTT"))
	return ok


func _play(w: SotsWorld, wseed: int, index: int, site: Dictionary, years: int) -> void:
	v = w.generate_valley(int(site["x"]), int(site["y"]))
	var started := false
	for c in _origins():   # som en spiller: der jorda er god, skogen nær og ingen naturfare
		s = SotsSettlement.new()
		if s.start(v, c.x, c.y, PeopleData.load_all(), int(v.get_info()["seed"])):
			started = true
			break
	if not started:
		print("%d,%d,%s: kan ikke bosettes" % [wseed, index, site["region"]])
		return
	cur = {"seed": wseed, "site": index, "region": site["region"], "years": 0, "hunger": 0, "cold": 0, "people": 0, "died": false}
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
		if trace_from >= 0 and c["year"] >= trace_from and c["day"] % 20 == 0:
			_trace(c)
		if debug:
			_watch_hunger(c)
			if c["day"] >= 170 and c["day"] <= 240 and c["day"] % 5 == 0:
				_houses(c)
		for e in s.take_events():
			_count(tally, e)
			if trace_from >= 0 and c["year"] >= trace_from:
				print("   HENDELSE år %d dag %d: %s" % [c["year"], c["day"], e.get("text", "")])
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
	cur["died"] = s.is_game_over()
	if save_dir != "":   # lastes med valley_view.load_settlement i dalen fra samme startsted
		DirAccess.make_dir_recursive_absolute(save_dir)
		var f := FileAccess.open(save_dir.path_join("%d_%d.bin" % [wseed, index]), FileAccess.WRITE)
		if f != null:
			f.store_buffer(s.save_state())
	cur["people"] = s.get_alive_count()
	results.append(cur)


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
	cur["years"] = year + 1
	cur["hunger"] += hunger
	cur["cold"] += cold
	if debug:
		_dump()


## --trace=år: ved og tømmer, vedlikehold og tomter, hogstene (trær som kan felles, ungskog, arbeidere) og oppgavene
func _trace(c: Dictionary) -> void:
	var cut: Array[String] = []   # bygg folk ikke når (lager, hus)
	for b in s.get_buildings():
		if b["state"] == "ferdig" and b.get("unreachable", false):
			cut.append("%s(%d,%d)" % [b["type"], b["x"], b["y"]])
	if not cut.is_empty():
		print("   KAN IKKE NÅS: ", " ".join(cut))
	var regs := {}   # område → [folk, hus, lagre]
	var pos := s.get_positions()
	var nd := s.get_needs()
	for i in pos.size():
		if int(nd[i]) & 12 == 0:
			var r: int = s.debug_region_at(pos[i].x, pos[i].y)
			if not regs.has(r): regs[r] = [0, 0, 0]
			regs[r][0] += 1
	for b in s.get_buildings():
		if b["state"] == "ferdig" and b["type"] in ["tommerhus", "lager"]:
			var r: int = s.debug_region_at(b["x"] - 0.5, b["y"] + 0.5)
			if not regs.has(r): regs[r] = [0, 0, 0]
			regs[r][1 if b["type"] == "tommerhus" else 2] += 1
	print("   OMRÅDER (hjem %d): %s" % [s.get_home_region(), regs])
	var rep := 0
	var sites := 0
	var camps: Array[String] = []
	for b in s.get_buildings():
		if b["state"] == "ferdig" and b.get("repairing", false): rep += 1
		if b["state"] == "tomt": sites += 1
		if b["type"] == "tommerhogst" and b["state"] == "ferdig":
			camps.append("(%d,%d) %d/%d/%d" % [b["x"], b["y"], b.get("trees_left", -1), b.get("trees_young", -1), b.get("workers", []).size()])
		if b["type"] in ["lager", "vedskjul"] and b["state"] == "ferdig":
			camps.append("%s(%d,%d)" % [b["type"], b["x"], b["y"]])
	var tasks := {}
	for i in s.get_person_count():
		var pp: Dictionary = s.get_person(i)
		if pp.is_empty() or pp.get("dead", true): continue
		var w := String(pp.get("task", "")).split(" ")
		var tk := w[0] + (" " + w[1] if w.size() > 1 else "")
		tasks[tk] = tasks.get(tk, 0) + 1
	var work := {}   # livsloggen: hva alle har gjort så langt (felt, til vedskjulet, kløyvd, i elva, reparert)
	for i in s.get_person_count():
		for wk in s.get_life(i).get("work", []):
			if wk["text"] in ["Trees felled", "Logs fetched to the woodshed", "Times split firewood", "Logs put in the river", "Repairs",
					"Loads to building sites", "Loads delivered to store"]:
				work[wk["text"]] = work.get(wk["text"], 0) + int(wk["n"])
	tasks["LOGG"] = work
	var ground := 0
	for g in s.get_ground_items():
		ground += int(g["count"])
	tasks["BAKKE"] = ground
	tasks["ELV"] = s.get_float_info()
	tasks["BÅRET"] = s.get_carrying_goods() if s.has_method("get_carrying_goods") else {}
	var ov := s.get_overview()
	var st := s.get_stock_totals()
	print("TRACE år %d dag %d: tømmer %d ved %d veddager %.0f ved/dag %.2f vedlikehold %d tomter %d hogster(trær/unge/arb) %s %s" % [
		c["year"], c["day"], st["tommer"], st["ved"], ov["firewood_days"], ov["firewood_per_day"], rep, sites, " ".join(camps), tasks])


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
	# Uthogd hogst: rives, og en ny legges i skogen (som en spiller gjør når byggvinduet sier «cut down»). Men aldri den
	# siste som gir tømmer når lageret er tomt: en ny hogst koster tømmer (ellers vranglås, sett i seed 2026)
	var good_camps := 0
	for b in s.get_buildings():
		if b["type"] == "tommerhogst" and b["state"] == "ferdig" and int(b.get("trees_left", -1)) >= 15:
			good_camps += 1
	var spare_timber := int(stock.get("tommer", 0)) >= 20
	for b in s.get_buildings():
		if b["type"] == "tommerhogst" and b["state"] == "ferdig" and int(b.get("trees_left", -1)) >= 0 and int(b["trees_left"]) < 15 \
				and int(b.get("trees_young", 0)) < 200 and (good_camps > 0 or spare_timber) \
				and s.get_demolish_reason(b["id"]) == "":
			cut.append(Vector2i(b["x"], b["y"]))
			s.demolish(b["id"])
			n["tommerhogst"] = n.get("tommerhogst", 1) - 1
	var today := year * 365 + day
	var short := 0 if ov["firewood_days"] >= 250 else 1 if ov["firewood_days"] >= 150 else 2
	var want: Array = []   # [type, antall, w, h, valg]
	# Vintervarselet (v0.96): rekker ikke veden vinteren, får veden forrang og to hogster til i gammel skog
	var need := 0.0 if day < 120 else (365.0 - day if day >= 210 else 170.0)
	var wood_low: bool = ov["firewood_days"] >= 0 and ov["firewood_days"] < need
	if wood_low:
		short += 2
	# Veden holder ikke: flere hogster og vedskjul (som en spiller som ser veddagene falle)
	want.append(["tommerhogst", (2 if pop > 30 else 1) + short])
	want.append(["aker", ceili(pop / 25.0), 8, 8])
	want.append(["vedskjul", 1 + pop / 45 + short])
	want.append(["tommerhus", 2])
	want.append(["slatteng", 1, 8, 8])
	want.append(["hesje", 3])
	want.append(["tommerhus", ceili((pop + 4) / 8.0)])
	want.append(["fjos", 1])
	want.append(["fiskebu", 1])
	# Fulle lagre: stokkene blir liggende på bakken (seed 2026 sted 7: over 5000), så flere lagre
	var stores_full := _stores_full()
	want.append(["lager", maxi(2 + pop / 60, n.get("lager", 0) + 1) if stores_full else 2 + pop / 60, 6, 6])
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
	# ... og bare hogster, vedskjul og hus bygges, og tømmeret går til veden før tomtene
	s.set_work_priority(1, 3 if wood_low else 2)   # ved
	s.set_work_priority(4, 1 if wood_low else 2)   # forsyning av tomtene
	s.set_work_priority(6, 1 if wood_low else 2)   # vedlikehold
	# Et lager ved hver hogst som ikke har et innen 20 ruter (ellers bæres hver stokk helt hjem)
	if store_near_camps:
		var stores: Array[Vector2i] = []
		for b in s.get_buildings():
			if b["type"] == "lager" and b["state"] != "revet":
				stores.append(Vector2i(b["x"] + b["w"] / 2, b["y"] + b["h"] / 2))
		for b in s.get_buildings():
			if b["type"] != "tommerhogst" or b["state"] != "ferdig":
				continue
			var cp := Vector2i(b["x"], b["y"])
			var near := false
			for st in stores:
				near = near or maxi(absi(st.x - cp.x), absi(st.y - cp.y)) <= 20
			if not near and _build("lager", 4, 4, cp):
				stores.append(cp)
	for r in want:
		if open >= 4:
			break
		var type: String = r[0]
		if wood_low and not type in ["tommerhogst", "vedskjul", "tommerhus"] and not (type == "lager" and stores_full):
			continue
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


## Lagrene er (nesten) fulle og det ligger stokker på bakken – som spilleren ser i varsellinja
func _stores_full() -> bool:
	var cap := 0
	var used := 0
	for b in s.get_buildings():
		if b["type"] == "lager" and b["state"] == "tomt":
			return false   # et nytt lager er alt på vei
		if b["type"] in ["lager", "kornlave", "stabbur"] and b["state"] == "ferdig":
			cap += int(b["capacity"])
			used += int(b["used"])
	var ground := 0
	for g in s.get_ground_items():
		ground += int(g["count"])
	return ground >= 20 and used >= cap * 0.9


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


func _build(type: String, w: int, h: int, center := Vector2i(-1, -1)) -> bool:
	var c0 := o if center.x < 0 else center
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
	var ice: bool = s.get_weather().get("ice", false)   # v0.98: som spilleren som ser «Only reachable over the ice»
	for r in range(5, reach, 2):
		if best.x >= 0 and not field and not camp:
			break
		if best.x >= 0 and best_score > 1.0 - (r + 2) * 0.008:
			break
		for q in _ring(r):
			var p: Vector2i = c0 + q - Vector2i(w / 2, h / 2)
			var rect := Rect2i(p, Vector2i(w, h))
			if _clash(rect) or not s.can_place(type, p.x, p.y, w, h):
				continue
			if ice and s.get_hazard(p.x, p.y, w, h).get("ice_only", false):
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
	# Grunnmur når steinbruddet har gitt nok stein (bygg uten grunnmur står bare noen år, og vedlikeholdet tar tømmeret)
	var opt := 0
	for t in s.get_building_types():
		if t["id"] == type and int(t["options"]) & 1:
			var c := s.get_build_cost(type, w, h, 1)
			if int(s.get_stock_totals()["stein"]) >= int(c["stone"]) + 10:
				opt = 1
	s.place_building(type, best.x, best.y, w, h, opt)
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
				# v0.96: trærne som står der nå (skogen vokser igjen): store trær teller fullt, små halvt
				var ob := s.get_object(q.y * forest.get_width() + q.x)
				if (ob >> 4) in [1, 2, 3]:
					sum += 1.0 if (ob & 15) >= 6 else 0.5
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
