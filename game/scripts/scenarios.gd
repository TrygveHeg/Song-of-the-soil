class_name Scenarios
## M46: mål (data/goals.json) og startscenarier (data/scenarios.json).
## Målene sendes til simuleringen i data["goals"]; scenariet i data["scenario"] (se SotsSettlement.start).


static func _read(path: String) -> Variant:
	var parsed = JSON.parse_string(FileAccess.get_file_as_string(path))
	if parsed == null:
		push_error("Scenarios: could not read %s" % path)
		return []
	return parsed


static func goals() -> Array:
	return _read("res://data/goals.json")


static func scenarios() -> Array:
	return _read("res://data/scenarios.json")


static func scenario(id: String) -> Dictionary:
	for s in scenarios():
		if s["id"] == id:
			return s
	return {}


## Scenariets ekstra mål (bare i det scenariet), eller {}
static func extra_goal(sc: Dictionary) -> Dictionary:
	if not sc.has("extra_goal"):
		return {}
	var g: Dictionary = sc["extra_goal"].duplicate()
	g["id"] = "%s_extra" % sc["id"]
	g["scenario"] = sc["id"]
	return g


## Alle mål, også ekstramålene til hvert scenario (simuleringen tar bare med dem som hører til bygda)
static func all_goals() -> Array:
	var out := goals()
	for s in scenarios():
		var g := extra_goal(s)
		if not g.is_empty():
			out.append(g)
	return out


## Målene for et scenario: lista i «goals» ("all" = alle vanlige) og ekstramålet
static func goals_for(sc: Dictionary) -> Array:
	var all := goals()
	var out := []
	var want = sc.get("goals", "all")
	for g in all:
		if typeof(want) == TYPE_STRING or (want as Array).has(g["id"]):
			out.append(g)
	var e := extra_goal(sc)
	if not e.is_empty():
		out.append(e)
	return out


## Om scenariet velger startstedet selv (region, hav eller et kjennetegn)
static func picks_site(sc: Dictionary) -> bool:
	return sc.has("region") or sc.get("needs_sea", false) or sc.has("prefer")


static func _near_sea(w: SotsWorld, x: int, y: int) -> bool:
	for dy in range(-3, 4):
		for dx in range(-3, 4):
			if w.get_value("ocean", x + dx, y + dy) > 0.5:
				return true
	return false


## Hvor godt ruta passer «prefer»: river = største vannføring rundt, steep = gjennomsnittlig helning
static func _score(w: SotsWorld, x: int, y: int, prefer: String) -> float:
	var best := 0.0
	var sum := 0.0
	for dy in range(-2, 3):
		for dx in range(-2, 3):
			if prefer == "river":
				best = maxf(best, w.get_value("flow", x + dx, y + dy))
			else:
				sum += w.get_value("slope", x + dx, y + dy)
	return best if prefer == "river" else sum / 25.0


static func _fits(w: SotsWorld, x: int, y: int, sc: Dictionary, regions: PackedStringArray) -> bool:
	if w.town_at(x, y, 1) >= 0:   # M62: der bor det folk fra før
		return false
	if w.get_value("playable", x, y) < 0.5 or w.get_value("land", x, y) < 0.5:
		return false
	if sc.has("region"):
		var r := int(w.get_value("region", x, y))
		if r < 0 or r >= regions.size() or regions[r] != sc["region"]:
			return false
	return not sc.get("needs_sea", false) or _near_sea(w, x, y)


## Startstedet for scenariet: først de foreslåtte startstedene, så landruter i fast rekkefølge.
## Med «prefer» velges den beste av dem som passer. Deterministisk fra kartet. (-1, -1) = fant ingen.
static func find_site(w: SotsWorld, sc: Dictionary) -> Vector2i:
	var regions := w.get_region_names()
	var prefer: String = sc.get("prefer", "")
	var cands: Array[Vector2i] = []
	for s in w.get_start_sites():
		if _fits(w, int(s["x"]), int(s["y"]), sc, regions):
			cands.append(Vector2i(int(s["x"]), int(s["y"])))
	if cands.is_empty() or prefer != "":
		var info := w.get_info()
		var ww := int(info.get("width", 320))
		var hh := int(info.get("height", 448))
		for y in range(6, hh - 6, 6):
			for x in range(6, ww - 6, 6):
				if _fits(w, x, y, sc, regions) and w.get_value("farmable", x, y) > 0.3:
					cands.append(Vector2i(x, y))
	if cands.is_empty():
		return Vector2i(-1, -1)
	if prefer == "":
		return cands[0]
	var best := cands[0]
	var best_score := -1.0
	for c in cands:
		var sc_v := _score(w, c.x, c.y, prefer)
		if sc_v > best_score + 1e-6:
			best_score = sc_v
			best = c
	return best


## Teksten i målvinduet
static func goals_text(goals: Array, ticks_per_year: int) -> String:
	if goals.is_empty():
		return "No goals."
	var lines: Array[String] = []
	var done := 0
	for g in goals:
		if g["done"]:
			done += 1
	lines.append("%d of %d goals reached." % [done, goals.size()])
	lines.append("")
	var texts := {}
	for g in all_goals():
		texts[g["id"]] = g.get("text", "")
	for g in goals:
		var mark := "[x]" if g["done"] else "[ ]"
		var line := "%s %s" % [mark, g["name"]]
		if g["done"]:
			line += " – year %d" % (int(g["tick"]) / ticks_per_year + 1)
		lines.append(line)
		var t: String = texts.get(g["id"], "")
		var prog := ""
		if not g["done"] and int(g["target"]) > 1 and String(g["kind"]) != "winter_stock":
			prog = " (%d of %d)" % [mini(int(g["value"]), int(g["target"])), int(g["target"])]
		if t != "" or prog != "":
			lines.append("      " + t + prog)
	return "\n".join(lines)
