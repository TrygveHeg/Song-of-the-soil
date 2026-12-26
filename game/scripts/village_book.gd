class_name VillageBook
## M50: bygdeboka – en bok om bygda, laget av krøniken (get_chronicle), personlista (get_roster), byggene og
## gravplassen. Tekstene er setninger med variasjon fra data/book.json; varianten velges av hendelsen selv
## (tick og a), så samme lagring gir samme bok, tegn for tegn. Eksport som HTML (skrives ut som PDF fra
## nettleseren) og ren tekst.

## Hendelsesslag (EventKind i settlement.hpp)
const K_DEATH := 0
const K_BIRTH := 4
const K_MARRIAGE := 5
const K_COLLAPSED := 11
const K_EMIGRATED := 14
const K_IMMIGRATED := 15
const K_SPRING_FLOOD := 16
const K_RAIN_FLOOD := 17
const K_AVALANCHE := 18
const K_YEAR := 19
const K_DISCOVERY := 21
const K_GRAVEYARD := 25
const K_BANK := 33
const K_SURGE := 36
const K_LANDSLIDE := 37
const K_ROCKFALL := 38
const K_NEIGHBOUR := 39
const K_SETTLERS := 40
const K_MERCHANT := 43
const K_POLICY_SET := 44
const K_TING := 45
const K_REPEALED := 46
const K_HORSES := 47
const K_GOAL := 49
const K_BURNED := 52
const K_EPIDEMIC := 57   # M51
const K_EPIDEMIC_END := 58
const K_FARM_TAKEN := 61   # M54
const K_POOR_YULE := 64    # M55
const K_FOUNDED := 55
const K_BUILDING_DONE := 56
const K_DISASTER := 68   # M59
const K_ROAD := 69       # M61
const K_TOWN_TRIP := 70  # M62
const K_REMAINS := 71    # v1.05
const K_ORDER := 73      # M66
const K_RANK := 75       # M67
const K_ROAD_OUT := 79   # M73
const K_FAIR := 76
const K_MARRIED_IN := 81    # M72
const K_MARRIED_OUT := 82
const K_NEIGHBOURS_CAME := 83
const K_LEFT := 84
const K_HELP_GIVEN := 86
const K_HELP_CAME := 87
const K_QUARREL := 91       # M75
const K_RECONCILED := 92
const K_CASE_DECIDED := 94   # M76
const K_HANDED_OVER := 95   # M77
const RANKS := ["a new settlement", "a hamlet", "a village", "a parish", "a market village"]
const DISASTER_NAMES := ["the Great Sickness", "the Great Flood", "the Great Slide", "the Years Without Summer", "the Great Fire"]
const DISASTERS := [K_DISASTER, K_SPRING_FLOOD, K_RAIN_FLOOD, K_AVALANCHE, K_SURGE, K_LANDSLIDE, K_ROCKFALL, K_BURNED, K_EPIDEMIC, K_EPIDEMIC_END,
	K_POOR_YULE]
const CHAPTERS := ["founding", "farms", "families", "years", "disasters", "buried"]

static var _tpl: Dictionary = {}


static func templates() -> Dictionary:
	if _tpl.is_empty():
		_tpl = JSON.parse_string(FileAccess.get_file_as_string("res://data/book.json"))
	return _tpl


## Det line() trenger for å skrive linjene
static func context(s: SotsSettlement, place: String) -> Dictionary:
	return {"t": templates(), "roster": s.get_roster(), "buildings": s.get_buildings(), "types": s.get_building_types(), "goals": s.get_goals(), "place": place}


## Boka som {title, year, chapters: [{id, title, lines: [String]}]}. place = stedsnavnet (f.eks. dalens region).
## family (M77): linjene i slektsboka, tomt før slekta har flyttet
static func build(s: SotsSettlement, title: String, place: String, family: Array[String] = []) -> Dictionary:
	var t := templates()
	var chron: Array = s.get_chronicle()
	var ctx := context(s, place)
	var chapters: Array = []
	if not family.is_empty():
		chapters.append({"id": "family", "title": "The family", "lines": family, "faces": {}})
	for id in CHAPTERS:
		var lines: Array[String] = []
		var faces := {}   # M58: linjenummer -> person-id-er med portrett over linja
		match id:
			"founding": lines = _founding(ctx, chron)
			"farms": lines = _farms(ctx, chron, faces)
			"families": lines = _families(ctx, faces)
			"years": lines = _years(ctx, chron)
			"disasters": lines = _disasters(ctx, chron)
			"buried": lines = _buried(ctx)
		chapters.append({"id": id, "title": t["chapters"][id], "lines": lines, "faces": faces})
	return {"title": title, "year": int(s.get_tick() / 24000) + 1, "chapters": chapters}


# ---- hjelpere ----------------------------------------------------------------------------------------------

static func _pick(ctx: Dictionary, key: String, e: Dictionary, vals: Dictionary) -> String:
	var variants: Array = ctx["t"]["lines"].get(key, ["?"])
	var k := absi(int(e.get("tick", 0)) * 7 + int(e.get("a", 0)) * 31 + int(e.get("b", 0))) % variants.size()
	return String(variants[k]).format(vals)


static func _name(ctx: Dictionary, id: int) -> String:
	var r: Array = ctx["roster"]
	return String(r[id]["name"]) if id >= 0 and id < r.size() else "someone"


static func _season(ctx: Dictionary, e: Dictionary) -> String:
	var day := int(e.get("day", 1)) - 1
	var k := 0 if day < 60 else (1 if day < 150 else (2 if day < 210 else 3))
	return ctx["t"]["seasons"][k]


static func _building(ctx: Dictionary, id: int) -> String:
	var b: Array = ctx["buildings"]
	if id < 0 or id >= b.size():
		return "a building"
	var farm: String = b[id].get("farm", "")
	return "the house at " + farm if farm != "" else "the " + String(b[id]["name"]).to_lower()


static func _type_name(ctx: Dictionary, type_id: int) -> String:
	var ty: Array = ctx["types"]
	return String(ty[type_id]["name"]).to_lower() if type_id >= 0 and type_id < ty.size() else "building"


static func _years_text(p: Dictionary) -> String:
	var born := "born before the settlement" if p["founder"] else "born year %d" % p["born_year"]
	if p["dead"]:
		return "%s, died year %d" % [born, p["died_year"]]
	if p["moved"]:
		return "%s, moved %s" % [born, "to " + String(p["moved_to"]) if p.get("moved_to", "") != "" else "away"]
	if p.get("came_from", "") != "":   # M72
		return "%s, came from %s" % [born, p["came_from"]]
	return born


## Én setning for en hendelse (tom = ikke i boka)
static func line(ctx: Dictionary, e: Dictionary) -> String:
	var a := int(e["a"])
	var b := int(e["b"])
	var season := _season(ctx, e)
	match int(e["kind"]):
		K_FOUNDED:
			return _pick(ctx, "founded", e, {"households": b, "people": a, "place": ctx["place"]})
		K_BIRTH:
			var child := _name(ctx, b)
			var father := -1
			if b >= 0 and b < ctx["roster"].size():
				father = int(ctx["roster"][b]["father"])
			return _pick(ctx, "birth", e, {"child": child, "mother": _name(ctx, a), "father": _name(ctx, father), "season": season})
		K_MARRIAGE:
			return _pick(ctx, "marriage", e, {"woman": _name(ctx, a), "man": _name(ctx, b)})
		K_DEATH:
			var age := 0
			var cause := "unknown causes"
			if a >= 0 and a < ctx["roster"].size():
				age = int(ctx["roster"][a]["age"])
				cause = String(ctx["roster"][a]["cause"])
				if ctx["roster"][a].get("missing", false):   # v1.05
					return _pick(ctx, "missing", e, {"person": _name(ctx, a), "age": age, "season": season})
			return _pick(ctx, "death", e, {"person": _name(ctx, a), "cause": cause, "age": age, "season": season})
		K_EMIGRATED:
			return _pick(ctx, "emigrated", e, {"person": _name(ctx, a), "count": b})
		K_IMMIGRATED:
			return _pick(ctx, "immigrated", e, {"person": _name(ctx, a), "count": b})
		K_SPRING_FLOOD, K_RAIN_FLOOD, K_SURGE:
			return _pick(ctx, "flood", e, {"count": b, "season": season}) if b > 0 else ""
		K_AVALANCHE, K_LANDSLIDE, K_ROCKFALL:
			var what: String = {K_AVALANCHE: "An avalanche", K_LANDSLIDE: "A landslide", K_ROCKFALL: "A rockfall"}[int(e["kind"])]
			# a = antall bygg skredet tok (ikke en bygnings-id)
			var loss := ("took %d %s" % [a, "building" if a == 1 else "buildings"]) if a > 0 else ("took no buildings" if b > 0 else "did no harm")
			if b > 0:
				loss += ", and %d died" % b
			return _pick(ctx, "slide", e, {"what": what, "what_lower": what.to_lower(), "loss": loss, "season": season})
		K_YEAR:
			return _pick(ctx, "year_kind", e, {"kind": ctx["t"]["year_kinds"][clampi(a, 0, 2)], "year": e["year"]})
		K_BUILDING_DONE:
			var farm := ""
			if a >= 0 and a < ctx["buildings"].size():
				farm = ctx["buildings"][a].get("farm", "")
			if farm != "":
				return _pick(ctx, "house", e, {"farm": farm})
			var tn := _type_name(ctx, b)
			return _pick(ctx, "building_first", e, {"type": tn, "type_cap": tn.capitalize()})
		K_COLLAPSED:
			return _pick(ctx, "collapsed", e, {"building": _building(ctx, a).capitalize()})
		K_BURNED:
			return _pick(ctx, "burned", e, {"building": _building(ctx, a).capitalize(), "victims": (" – %d died" % b) if b > 0 else ""})
		K_EPIDEMIC:
			return _pick(ctx, "epidemic", e, {"season": season})
		K_EPIDEMIC_END:
			return _pick(ctx, "epidemic_end", e, {"victims": (", and %d had died of it" % a) if a > 0 else ", and nobody had died of it"})
		K_POOR_YULE:
			return _pick(ctx, "poor_yule", e, {})
		K_DISASTER:
			var dn: String = DISASTER_NAMES[clampi(a, 0, DISASTER_NAMES.size() - 1)]
			return _pick(ctx, "disaster", e, {"name": dn, "name_cap": dn.substr(0, 1).to_upper() + dn.substr(1), "season": season})
		K_FARM_TAKEN:
			return _pick(ctx, "farm_taken", e, {"heir": _name(ctx, b), "farm": _building(ctx, a)})
		K_GRAVEYARD:
			return _pick(ctx, "graveyard", e, {})
		K_DISCOVERY:
			return _pick(ctx, "discovery", e, {})
		K_BANK:
			return _pick(ctx, "bank", e, {})
		K_NEIGHBOUR:
			return _pick(ctx, "neighbour", e, {"dir": ctx["t"]["directions"][clampi(a, 0, 7)]})
		K_SETTLERS:
			return _pick(ctx, "settlers", e, {"count": a})
		K_MERCHANT:
			return _pick(ctx, "merchant", e, {"visits": a})
		K_ROAD:
			return _pick(ctx, "road", e, {"count": a})
		K_ROAD_OUT:
			return _pick(ctx, "road_out", e, {"town": e.get("name", "town"), "km": b})
		K_MARRIED_IN, K_MARRIED_OUT, K_NEIGHBOURS_CAME, K_LEFT:   # M72
			var key: String = {K_MARRIED_IN: "married_in", K_MARRIED_OUT: "married_out", K_NEIGHBOURS_CAME: "neighbours_came", K_LEFT: "left_for_neighbour"}[int(e["kind"])]
			return _pick(ctx, key, e, {"person": _name(ctx, a), "place": e.get("name", "another settlement"), "season": season})
		K_QUARREL, K_RECONCILED:   # M75
			return _pick(ctx, "quarrel" if int(e["kind"]) == K_QUARREL else "reconciled", e, {"one": _name(ctx, a), "other": _name(ctx, b), "season": season})
		K_CASE_DECIDED:   # M76
			var matter: Dictionary = TingWindow.case_def(SotsSettlement.case_id(a))
			return "" if matter.is_empty() else _pick(ctx, "case_decided", e, {"what": matter["a" if b == 1 else "b"]["book"]})
		K_HANDED_OVER:   # M77
			return _pick(ctx, "taken_over" if b == 1 else "handed_over", e, {"place": e.get("name", "another settlement")})
		K_HELP_GIVEN, K_HELP_CAME:
			return _pick(ctx, "help_given" if int(e["kind"]) == K_HELP_GIVEN else "help_came", e, {"place": e.get("name", "another settlement"), "count": b, "season": season})
		K_REMAINS:
			return _pick(ctx, "remains", e, {"person": _name(ctx, a), "finder": _name(ctx, b)})
		K_ORDER:
			return _pick(ctx, "order", e, {"count": b})
		K_RANK:
			return _pick(ctx, "rank", e, {"rank": RANKS[clampi(a, 0, 4)]})
		K_FAIR:
			return _pick(ctx, "fair", e, {"count": a, "coins": b}) if a > 0 else ""
		K_TOWN_TRIP:
			return _pick(ctx, "town_trip", e, {})
		K_HORSES:
			return _pick(ctx, "horses", e, {"count": a})
		K_POLICY_SET:
			return _pick(ctx, "policy_set", e, {"policy": ctx["t"]["policies"][clampi(a, 0, 3)]})
		K_TING:
			return _pick(ctx, "ting", e, {"policy": ctx["t"]["policies"][clampi(a, 0, 3)], "pct": b})
		K_REPEALED:
			return _pick(ctx, "repealed", e, {"policy": ctx["t"]["policies"][clampi(a, 0, 3)], "pct": b})
		K_GOAL:
			var g: Array = ctx["goals"]
			return _pick(ctx, "goal", e, {"goal": String(g[a]["name"]) if a >= 0 and a < g.size() else "?"})
	return ""


# ---- kapitlene ---------------------------------------------------------------------------------------------

static func _founding(ctx: Dictionary, chron: Array) -> Array[String]:
	var out: Array[String] = []
	for e in chron:
		if int(e["kind"]) == K_FOUNDED:
			out.append(line(ctx, e))
			break
	# Husstandene som kom: grunnleggerne gruppert etter husstand, eldste først
	var by_house := {}
	for p in ctx["roster"]:
		if p["founder"]:
			var h := int(p["household"])
			if not by_house.has(h):
				by_house[h] = []
			by_house[h].append(p)
	var keys := by_house.keys()
	keys.sort()
	for h in keys:
		var members: Array = by_house[h]
		members.sort_custom(func(x, y): return int(x["born_year"]) < int(y["born_year"]) or (int(x["born_year"]) == int(y["born_year"]) and int(x["id"]) < int(y["id"])))
		var names: PackedStringArray = []
		for m in members:
			names.append(String(m["first_name"]))
		out.append("The household of %s: %s." % [members[0]["name"], ", ".join(names)])
	return out


static func _farms(ctx: Dictionary, chron: Array, faces: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var built := {}
	for e in chron:
		if int(e["kind"]) == K_BUILDING_DONE:
			built[int(e["a"])] = int(e["year"])
	var farms: Array = []
	for b in ctx["buildings"]:
		if String(b.get("farm", "")) != "":
			farms.append(b)
	farms.sort_custom(func(x, y): return int(built.get(int(x["id"]), 0)) < int(built.get(int(y["id"]), 0)) or (int(built.get(int(x["id"]), 0)) == int(built.get(int(y["id"]), 0)) and int(x["id"]) < int(y["id"])))
	for b in farms:
		var id := int(b["id"])
		var head := "%s – %s" % [b["farm"], String(b["name"]).to_lower()]
		if built.has(id):
			head += ", built year %d" % built[id]
		if b["state"] == "revet":
			head += " (gone)"
		var owner := int(b.get("owner", -1))
		if owner >= 0 and owner < ctx["roster"].size() and b["state"] != "revet":
			faces[out.size()] = _couple(ctx["roster"], owner)
		out.append(head)
		var hh := int(b.get("household", -1))
		if hh >= 0 and b["state"] != "revet":
			var names: PackedStringArray = []
			for p in ctx["roster"]:
				if int(p["household"]) == hh and not p["dead"] and not p["moved"]:
					names.append(String(p["first_name"]))
			if names.size() > 0:
				out.append("    Living there now: %s." % ", ".join(names))
		for e in chron:   # ulykker på garden
			if int(e["a"]) == id and int(e["kind"]) in [K_BURNED, K_COLLAPSED, K_AVALANCHE, K_LANDSLIDE, K_ROCKFALL, K_FARM_TAKEN]:
				out.append("    Year %d: %s" % [e["year"], line(ctx, e)])
	if out.is_empty():
		out.append("No farms have been built yet.")
	return out


static func _families(ctx: Dictionary, faces: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var r: Array = ctx["roster"]
	var seen := {}
	for p in r:   # én slekt per grunnleggerpar (eller enslig grunnlegger) med barn
		if not p["founder"] or seen.has(int(p["id"])):
			continue
		if PackedInt32Array(p["children"]).is_empty():
			continue
		var partner := int(p["partner"])
		seen[int(p["id"])] = true
		if partner >= 0:
			seen[partner] = true
		var head := String(p["name"])
		if partner >= 0 and partner < r.size():
			head += " and " + String(r[partner]["name"])
		faces[out.size()] = _couple(r, int(p["id"]))
		out.append("The family of %s" % head)
		_descendants(r, p, 1, out)
	if out.is_empty():
		out.append("No families have grown yet.")
	return out


static func _couple(r: Array, id: int) -> Array:
	var partner := int(r[id]["partner"])
	return [id, partner] if partner >= 0 and partner < r.size() else [id]


static func _descendants(r: Array, p: Dictionary, depth: int, out: Array[String]) -> void:
	if depth > 3:
		return
	for c in PackedInt32Array(p["children"]):
		if c < 0 or c >= r.size():
			continue
		var child: Dictionary = r[c]
		out.append("%s%s (%s)" % ["    ".repeat(depth), child["name"], _years_text(child)])
		_descendants(r, child, depth + 1, out)


static func _years(ctx: Dictionary, chron: Array) -> Array[String]:
	var out: Array[String] = []
	var by_year := {}
	for e in chron:
		var y := int(e["year"])
		if not by_year.has(y):
			by_year[y] = []
		by_year[y].append(e)
	var years := by_year.keys()
	years.sort()
	for y in years:
		var births := 0
		var deaths := 0
		var kind := ""
		var notes: Array[String] = []
		for e in by_year[y]:
			var k := int(e["kind"])
			if k == K_BIRTH:
				births += 1
			elif k == K_DEATH:
				deaths += 1
			elif k == K_YEAR:
				kind = ctx["t"]["year_kinds"][clampi(int(e["a"]), 0, 2)]
			if k in [K_BIRTH, K_DEATH, K_YEAR]:
				continue
			var l := line(ctx, e)
			if l != "":
				notes.append(l)
		var head := "Year %d" % y
		if kind != "":
			head += " – " + kind
		head += ". Born: %d. Died: %d." % [births, deaths]
		out.append(head)
		for n in notes:
			out.append("    " + n)
	return out


static func _disasters(ctx: Dictionary, chron: Array) -> Array[String]:
	var out: Array[String] = []
	for e in chron:
		if int(e["kind"]) in DISASTERS:
			var l := line(ctx, e)
			if l == "":
				continue
			out.append("Year %d, %s: %s" % [e["year"], _season(ctx, e), l])
			# De omkomne samme år med en dødsårsak som passer
			var cause: String = {K_AVALANCHE: "avalanche", K_LANDSLIDE: "landslide", K_ROCKFALL: "rockfall", K_BURNED: "fire"}.get(int(e["kind"]), "")
			if cause != "":
				var dead: PackedStringArray = []
				for p in ctx["roster"]:
					if p["dead"] and int(p["died_year"]) == int(e["year"]) and String(p["cause"]) == cause:
						dead.append(String(p["name"]))
				if dead.size() > 0:
					out.append("    Lost: %s." % ", ".join(dead))
	if out.is_empty():
		out.append("The valley has been spared so far.")
	return out


static func _buried(ctx: Dictionary) -> Array[String]:
	var buried := {}
	for b in ctx["buildings"]:
		if b.get("graveyard", false):
			for g in b.get("graves", []):
				buried[int(g["id"])] = true
	var people: Array = []
	for p in ctx["roster"]:
		if buried.has(int(p["id"])):
			people.append(p)
	people.sort_custom(func(x, y): return String(x["name"]) < String(y["name"]) or (String(x["name"]) == String(y["name"]) and int(x["id"]) < int(y["id"])))
	var out: Array[String] = []
	for p in people:
		out.append("%s – died year %d, %d years old (%s)" % [p["name"], p["died_year"], p["age"], p["cause"]])
	if out.is_empty():
		out.append("Nobody lies in the graveyard yet.")
	return out


# ---- utdata ------------------------------------------------------------------------------------------------

static func to_text(book: Dictionary) -> String:
	var parts: PackedStringArray = [String(book["title"]).to_upper(), "Written in year %d" % book["year"], ""]
	for c in book["chapters"]:
		parts.append(String(c["title"]))
		parts.append("-".repeat(String(c["title"]).length()))
		for l in c["lines"]:
			parts.append(l)
		parts.append("")
	return "\n".join(parts)


## Kapitlet i et RichTextLabel; picture(id) -> Texture2D eller null gir portrettene over linjene
static func fill(text: RichTextLabel, chapter: Dictionary, picture: Callable) -> void:
	text.append_text("[b]%s[/b]\n" % chapter["title"])
	for k in chapter["lines"].size():
		text.append_text("\n")
		var any := false
		for id in chapter.get("faces", {}).get(k, []):
			var tex: Texture2D = picture.call(id)
			if tex != null:
				text.add_image(tex, 96, 120)
				text.add_text(" ")
				any = true
		text.append_text(("\n" if any else "") + String(chapter["lines"][k]).replace("[", "[lb]"))


static func _esc(s: String) -> String:
	return s.xml_escape()


## pictures: person-id -> PNG som base64 (M58; tom = boka uten portretter)
static func to_html(book: Dictionary, pictures := {}) -> String:
	var parts: PackedStringArray = [
		"<!DOCTYPE html>", "<html><head><meta charset=\"utf-8\">",
		"<title>%s</title>" % _esc(book["title"]),
		"<style>body{font-family:Georgia,serif;max-width:42em;margin:3em auto;line-height:1.5;color:#2b2118;background:#fbf7ee}" +
		"h1{text-align:center;font-variant:small-caps}h2{border-bottom:1px solid #b9a98a;margin-top:2em}" +
		"p{margin:.3em 0}p.in{margin-left:2em;color:#4a3d2f}.sub{text-align:center;color:#7a6a55}img{margin:.8em .4em 0 0;border:1px solid #b9a98a}</style>",
		"</head><body>", "<h1>%s</h1>" % _esc(book["title"]), "<p class=\"sub\">Written in year %d</p>" % book["year"]]
	for c in book["chapters"]:
		parts.append("<h2>%s</h2>" % _esc(c["title"]))
		for k in c["lines"].size():
			var s := String(c["lines"][k])
			var row := ""
			for id in c.get("faces", {}).get(k, []):
				if pictures.has(id):
					row += "<img width=\"96\" height=\"120\" alt=\"\" src=\"data:image/png;base64,%s\">" % pictures[id]
			if row != "":
				parts.append("<p>%s</p>" % row)
			var cls := " class=\"in\"" if s.begins_with("    ") else ""
			parts.append("<p%s>%s</p>" % [cls, _esc(s.strip_edges())])
	parts.append("</body></html>")
	return "\n".join(parts)


## Skriver boka til dir (standard user://bygdebok/) som <navn>_year<N>.html og .txt; gir HTML-stien
static func export(book: Dictionary, file_name: String, dir := "user://bygdebok", pictures := {}) -> String:
	DirAccess.make_dir_recursive_absolute(dir)
	var safe := file_name.validate_filename().replace(" ", "_")
	if safe == "":
		safe = "settlement"
	var base := "%s/%s_year%d" % [dir, safe, book["year"]]
	var f := FileAccess.open(base + ".html", FileAccess.WRITE)
	if f == null:
		return ""
	f.store_string(to_html(book, pictures))
	f.close()
	var t := FileAccess.open(base + ".txt", FileAccess.WRITE)
	if t != null:
		t.store_string(to_text(book))
		t.close()
	return base + ".html"
