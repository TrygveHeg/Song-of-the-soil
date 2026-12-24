extends SceneTree
## M63: balansesjekk for bygdestyreren: alle de PC-styrte bygdene går i noen år, og folketallet skrives per år.
## -- --seeds=42,7,2026 --count=8 --years=12. M72: --player=1 lar den første bygda få forespørsler som spillerens (ingen svarer).
## M76: --cases=1 reiser saker på tinget i alle bygdene

func _initialize() -> void:
	var arg := {"seeds": "42", "count": "8", "years": "12", "stats": "0", "player": "0", "cases": "0"}
	for a in OS.get_cmdline_user_args():
		var p := a.trim_prefix("--").split("=")
		if p.size() == 2:
			arg[p[0]] = p[1]
	var alive := 0
	var total := 0
	for sd in String(arg["seeds"]).split(","):
		var w := SotsWorld.new()
		w.generate(int(sd), {"villages": int(arg["count"])})
		var o := OtherVillages.new()
		o.found(w, int(sd))
		if arg["player"] == "1":
			o.as_player = int(o.villages[0]["town"])
		if arg["cases"] == "1":   # M76: saker på tinget også her, avgjort av flertallet
			for v in o.villages:
				v["settlement"].debug_cases_in_villages()
		var rows := {}
		var road15 := 0
		var early := 0    # M73: bygder som har handlet innen år 5
		var ranks := {}   # v1.07: året bygda nådde hvert trinn
		for v in o.villages:
			rows[v["town"]] = [v["settlement"].get_alive_count()]
		var freight := 0   # M73: tida brukt på last til og fra bua og kaia, av alt arbeid (JobKind 36 og 37)
		var work := 0
		var t0 := Time.get_ticks_msec()
		for y in int(arg["years"]):
			for k in 36:
				o.step(24000 / 36)
				RoadsOut.update(w, o.villages)   # M73
				o.exchange([], null, true)   # M72: også flytting, giftermål og hjelp
				for v in o.villages:
					for j in v["settlement"].get_job_kinds():
						work += int(not j in [0, 8, 9, 24])
						freight += int(j in [36, 37])
			for v in o.villages:
				rows[v["town"]].append(v["settlement"].get_alive_count())
				var reached: Array = ranks.get_or_add(v["town"], [])
				if y == 14:   # M73
					road15 += int(v["settlement"].get_trade()["partners"].any(func(p): return p["road"] and p["kind"] != "settlement"))
				if y == 4:
					early += int(int(v["settlement"].get_trade()["visits"]) > 0)
				while reached.size() < int(v["settlement"].get_rank()["rank"]):
					reached.append(y + 1)
		for v in o.villages:
			var s: SotsSettlement = v["settlement"]
			var d := s.get_village_summary()
			var tr := s.get_trade()
			var ov := s.get_overview()
			total += 1
			alive += int(not s.is_game_over())
			print("%s %-14s %-9s %s  humør %.2f  husløse %d  mat %.0f d  ved %.0f d  inntekt %d brukt %d" % [sd, v["name"], d["profile"], rows[v["town"]],
				ov["mood_avg"], ov["homeless"],
				d["food_days"], d["firewood_days"], tr["income"], tr["spent"]])
			print("    trinn nådd i år %s; mangler %s" % [ranks.get(v["town"], []), s.get_rank().get("needs", [])])
			if arg["stats"] == "1":
				_stats(s, tr, ov)
		print("varer flyttet mellom bygdene: ", o.moved)
		var k_ := o.tally
		print("M72: giftermål på tvers %d (%.2f per bygd og tiår), husstander flyttet %d, hjelp gitt %d, kommet fram %d, avslått %d" % [k_.get(81, 0),
			k_.get(81, 0) * 10.0 / maxf(1.0, o.villages.size() * float(arg["years"])), k_.get(83, 0), k_.get(86, 0), k_.get(87, 0), k_.get(89, 0)])
		if arg["player"] == "1":
			print("M72: forespørsler til «spilleren»: %.2f per år" % (float(k_.get(85, 0) + k_.get(88, 0)) / float(arg["years"])))
		if arg["cases"] == "1":
			var n_a := {}
			var n_b := {}
			for v in o.villages:
				for e in v["settlement"].get_chronicle():
					if int(e["kind"]) == 94:
						var n_: Dictionary = n_a if int(e["b"]) == 1 else n_b
						var id_ := SotsSettlement.case_id(int(e["a"]))
						n_[id_] = n_.get(id_, 0) + 1
			print("M76: saker avgjort med A %s og B %s (%d bygdeår)" % [n_a, n_b, o.villages.size() * int(arg["years"])])
		print("handlet innen år 5: %d" % early)
		print("vei til et tettsted innen år 15: %d, km bygd %d" % [road15, w.get_built_roads().size()])
		print("frakt til og fra handelsstedet: %.1f %% av arbeidstida" % (100.0 * freight / maxi(1, work)))
		print("seed %s: %d ms for %s år; statisk minne %.0f MB" % [sd, Time.get_ticks_msec() - t0, arg["years"], OS.get_static_memory_usage() / 1e6])
	print("%d av %d bygder lever" % [alive, total])
	quit()


## --stats=1: aldersfordelingen hvert femte år, fødsler og dødsårsaker, enslige, senger og hva som finnes for handelen
func _stats(s: SotsSettlement, tr: Dictionary, ov: Dictionary) -> void:
	var h: Dictionary = s.get_history()
	var last: int = h["people"].size() - 1
	for y in range(0, 100, 4):
		var i := -1
		for k in h["day"].size():
			if int(h["day"][k]) >= y * 365 + 180:
				i = k
				break
		if i < 0:
			break
		print("    år %2d: folk %d (barn %d, eldre %d, menn %d, kvinner %d) født %d inn %d ut %d døde %d (sult %d kulde %d alder %d syk %d) senger %d husst %d hus %d ulykkelige %d" % [y, h["people"][i], h["children"][i], h["elders"][i],
			h["men"][i], h["women"][i], h["births"][i], h["moved_in"][i], h["moved_out"][i], h["deaths"][i], h["died_hunger"][i], h["died_cold"][i], h["died_old_age"][i],
			h["died_sickness"][i], h["beds"][i], h["households"][i], h["houses"][i], h["unhappy"][i]])
	var fertile := 0
	var single := 0
	var no_bed := 0
	var by_id := {}
	for p in s.get_roster():
		by_id[p["id"]] = p
	for p in by_id.values():
		if p["dead"] or p["moved"] or p["sex"] != "woman" or p["age"] < 18 or p["age"] > 42:
			continue
		fertile += 1
		var m: Dictionary = by_id.get(p["partner"], {})
		if m.is_empty() or m["dead"] or m["moved"]:
			single += 1
	var friends := 0   # M75
	var foes := 0
	var alone := 0
	var adults := 0
	for p in by_id.values():
		if p["dead"] or p["moved"] or p["age"] < 15:
			continue
		var q := s.get_person(p["id"])
		adults += 1
		friends += q["friends"].size()
		foes += q["foes"].size()
		alone += int(q["friends"].is_empty())
	var quarrels := 0
	var peace := 0
	for e in s.get_chronicle():
		quarrels += int(e["kind"] == 91)
		peace += int(e["kind"] == 92)
	print("    M75: voksne %d, vennepar %d, uten venner %d, uvennepar %d, krangler %d, forsoninger %d, humør %.2f" % [adults, friends / 2, alone, foes / 2,
		quarrels, peace, ov["mood_avg"]])
	var n := {}
	for b in s.get_buildings():
		if b["state"] == "ferdig":
			n[b["type"]] = n.get(b["type"], 0) + 1
		elif b["state"] == "tomt":
			n[str(b["type"]) + "*"] = n.get(str(b["type"]) + "*", 0) + 1
		if b.get("beds", 0) > 0 and int(b.get("beds_free", 0)) <= 0:
			no_bed += 1
	var st: Dictionary = s.get_stock_totals()
	print("    kai %d smie %d kolmile %d gjestgiveri %d, sjøbu %s, smidd %d" % [n.get("kai", 0), n.get("smie", 0), n.get("kolmile", 0), n.get("gjestgiveri", 0),
		int(tr.get("sea_post", -1)) >= 0, tr["goods"].filter(func(g): return g["id"] in ["redskap", "hestesko"]).reduce(func(a, g): return a + int(g["made_total"]), 0)])
	print("    kvinner 18–42: %d, enslige %d, fulle hus %d  | sagbruk %d handelsbu %s bord %d vei %d besøk %d partnere %s" % [fertile, single, no_bed, n.get("sagbruk", 0),
		str(n.get("handelsbu", 0)) + ("+tomt" if n.has("handelsbu*") else ""), st["bord"], ov["roads"], tr["visits"],
		tr["partners"].map(func(p): return ("s:" if p["sea"] else "l:") + p["name"] + ("(b)" if p["kind"] == "settlement" else "") + ("!" if p["chosen"] else ""))])
