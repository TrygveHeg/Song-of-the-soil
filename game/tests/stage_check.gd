extends SceneTree
## v1.07: hvor lang tid trinnene tar. Bygdestyreren spiller hvert startsted fra første dag, og året hvert trinn nås, skrives ut.
## Kjør: godot --headless --path game --script res://tests/stage_check.gd -- --seeds=42,7,2026 --years=25

func _initialize() -> void:
	var arg := {"seeds": "42", "years": "25"}
	for a in OS.get_cmdline_user_args():
		var p := a.trim_prefix("--").split("=")
		if p.size() == 2:
			arg[p[0]] = p[1]
	var data := PeopleData.load_all()
	for sd in String(arg["seeds"]).split(","):
		var w := SotsWorld.new()
		w.generate(int(sd), {})
		var sites := w.get_start_sites()
		var lines: Array = []
		lines.resize(sites.size())
		OtherVillages.parallel(sites.size(), func(i: int):
			var site: Dictionary = sites[i]
			var s := SotsSettlement.new()
			if not s.found_village(w.generate_valley(int(site["x"]), int(site["y"])), data, int(sd) * 100 + i):
				lines[i] = "%s/%d: ikke plass" % [sd, i]
				return
			var reached: Array = []
			for y in int(arg["years"]):
				for q in 4:
					s.step(6000)
					while reached.size() < int(s.get_rank()["rank"]):
						reached.append("%.2f" % (y + q * 0.25 + 0.25))
			var left := []
			for n in s.get_rank().get("needs", []):
				if n["have"] < n["need"]:
					left.append("%s %d/%d" % [n["what"], n["have"], n["need"]])
			var t := s.get_trade()
			var kai := s.get_buildings().filter(func(b): return b["type"] == "kai" and b["state"] == "ferdig").size()
			lines[i] = "%s/%d %-11s folk %3d  trinn nådd etter år %s  mangler %s  sjøbu %s kai %d forhold %.0f inntekt %.0f" % [sd, i, site.get("region", ""),
				s.get_alive_count(), reached, left, int(t.get("sea_post", -1)) >= 0, kai, t["relation"], t["income"]])
		for l in lines:
			print(l)
	quit()
