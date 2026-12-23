extends SceneTree
## M63: balansesjekk for bygdestyreren: alle de PC-styrte bygdene går i noen år, og folketallet skrives per år.
## -- --seeds=42,7,2026 --count=8 --years=12

func _initialize() -> void:
	var arg := {"seeds": "42", "count": "8", "years": "12"}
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
		var rows := {}
		for v in o.villages:
			rows[v["town"]] = [v["settlement"].get_alive_count()]
		var sold := 0
		var t0 := Time.get_ticks_msec()
		for y in int(arg["years"]):
			for k in 36:
				o.step(24000 / 36)
				o.exchange([])
			for v in o.villages:
				rows[v["town"]].append(v["settlement"].get_alive_count())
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
		print("seed %s: %d ms for %s år; statisk minne %.0f MB" % [sd, Time.get_ticks_msec() - t0, arg["years"], OS.get_static_memory_usage() / 1e6])
	print("%d av %d bygder lever" % [alive, total])
	quit()
