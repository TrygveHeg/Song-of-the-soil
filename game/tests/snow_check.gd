extends SceneTree
## M73 fase 0: snødybden på startstedene, per region (10 % / median / 90 % over sted og vinter).
## Kjør: godot --headless --path game --script res://tests/snow_check.gd -- --seeds=42,7,2026 --years=6

func _initialize() -> void:
	var arg := {"seeds": "42,7,2026", "years": "6"}
	for a in OS.get_cmdline_user_args():
		var p := a.trim_prefix("--").split("=")
		if p.size() == 2:
			arg[p[0]] = p[1]
	var years := int(arg["years"])
	var data := PeopleData.load_all()
	var rows := {}   # region → {navn: [tall]}
	for sd in String(arg["seeds"]).split(","):
		var w := SotsWorld.new()
		w.generate(int(sd), {})
		var sites: Array = w.get_start_sites()
		var made: Array = []
		made.resize(sites.size())
		OtherVillages.parallel(sites.size(), func(i: int):
			var v: SotsValley = w.generate_valley(int(sites[i]["x"]), int(sites[i]["y"]))
			var s := SotsSettlement.new()
			if not s.found_village(v, data, int(sd) * 100 + i):
				return
			var out := {"region": v.get_info()["region"], "mm": [], "cm": [], "over1": [], "over2": [], "last": [], "sled": []}
			for y in years:
				var mm := 0.0
				var top := 0.0
				var n1 := 0
				var n2 := 0
				var sled := 0
				var last := 0
				for d in 365:
					while int(s.get_calendar()["day"]) == d:
						s.step(5)
					var x := s.get_weather()
					mm += x["precip_mm"]
					top = maxf(top, x["snow_cm"])
					n1 += int(x["snow_cm"] > 100.0)
					n2 += int(x["snow_cm"] >= 200.0)
					sled += int(x["snow_cm"] >= 20.0)
					if d < 100 and x["snow_cm"] > 0.0:
						last = d
				out["mm"].append(mm)
				if y > 0:
					out["last"].append(last)
				out["cm"].append(top)
				out["over1"].append(n1)
				out["over2"].append(n2)
				out["sled"].append(sled)
			made[i] = out)
		for m in made:
			if m == null:
				continue
			var r: Dictionary = rows.get_or_add(m["region"], {})
			for k in m:
				if k != "region":
					r.get_or_add(k, []).append_array(m[k])
	for region in rows:
		var line := "%-12s" % region
		for k in rows[region]:
			var a: Array = rows[region][k]
			a.sort()
			line += "  %s %d/%d/%d" % [k, a[int(a.size() * 0.1)], a[a.size() / 2], a[int(a.size() * 0.9)]]
		print(line)
	quit()
