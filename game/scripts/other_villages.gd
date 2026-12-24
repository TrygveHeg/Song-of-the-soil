class_name OtherVillages
extends RefCounted
## M63: de PC-styrte bygdene på kontinentet. Hver er en ekte bosetting (SotsSettlement) som styres av bygdestyreren i
## kjernen, men uten dalvisning: folk, bygg og kart tegnes bare når spilleren er på besøk (ValleyView med foreign = true).
## Bygdene regnes ut i flere tråder. Alt som skjer mellom bygdene (handelen), gjøres på hovedtråden, så det er likt hver gang.

const MARKET_TICKS := 660   # omtrent ti dager: varer og priser mellom bygdene
const HEAD_START := 4       # bygdene er grunnlagt 0–3 år før spillerens

var villages: Array[Dictionary] = []   # {town, cell, name, valley, settlement}
var market_period := -1
var moved := 0                         # varer flyttet mellom bygdene siden start (statistikk for styrersjekken)
var tally := {}                        # M72: hendelsesslag → antall i de PC-styrte bygdene (statistikk for styrersjekken)
var as_player := -1                    # styrersjekken: dette stedet får forespørsler som spillerens bygd
var news: Array[String] = []           # beskjeder til bygda som vises (kartvisningen henter dem)


## Kjører work(i) for i i 0 … n − 1 i flere tråder og venter til alle er ferdige
static func parallel(n: int, work: Callable) -> void:
	if n <= 0:
		return
	WorkerThreadPool.wait_for_group_task_completion(WorkerThreadPool.add_group_task(work, n, -1, true))


## Grunnlegger bygdene på kartet (kan kjøres i en egen tråd). Bygder som ikke får plass i dalen, hoppes over.
func found(world: SotsWorld, world_seed: int) -> void:
	var towns: Array = []
	for t in world.get_towns():
		if t["kind"] == "settlement":
			towns.append(t)
	var data := PeopleData.load_all()
	var made: Array = []
	made.resize(towns.size())
	parallel(towns.size(), func(i: int):
		var t: Dictionary = towns[i]
		var valley: SotsValley = world.generate_valley(t["x"], t["y"])
		var s := SotsSettlement.new()
		if not s.found_village(valley, data, world_seed * 1000 + int(t["index"])):
			return
		s.step(24000 * ((world_seed + i) % HEAD_START))
		s.set_place(int(t["y"]) * world.get_width() + int(t["x"]))
		made[i] = _entry(t, valley, s))
	for e in made:
		if e != null:
			villages.append(e)
	exchange([])


static func _entry(t: Dictionary, valley: SotsValley, s: SotsSettlement) -> Dictionary:
	return {"town": int(t["index"]), "cell": Vector2i(t["x"], t["y"]), "name": t["name"], "valley": valley, "settlement": s}


## M77: bygda spilleren har forlatt, går videre som en av de andre
func adopt(town: Dictionary, valley: SotsValley, s: SotsSettlement) -> void:
	var e := _entry(town, valley, s)
	e["gone"] = s.is_game_over()
	villages.append(e)


## Klokka går n tick for alle bygdene unntatt den som vises (visited), som dalvisningen selv driver
func step(n: int, visited: SotsSettlement = null) -> void:
	var run: Array[SotsSettlement] = []
	for v in villages:
		if v["settlement"] != visited and not v["settlement"].is_game_over():
			run.append(v["settlement"])
	parallel(run.size(), func(i: int): run[i].step(n))


## Hver tiende dag: handelen siden sist føres over i bygda på den andre siden, og alle får vite hva de andre har og trenger.
## players: spillerens egne bygder; visited: bygda spilleren er på besøk i (dalvisningen henter hendelsene selv)
## homes (M72): spillerens bygder som {settlement, cell, name}; med meet flytter, gifter og hjelper folk hverandre på tvers
func exchange(players: Array, visited: SotsSettlement = null, meet := false, homes: Array = []) -> void:
	var all: Array = players.duplicate()
	for v in villages:
		all.append(v["settlement"])
	var traded := {}
	for s in all:
		for d in s.take_village_deals():
			var other := at_town(d.x)
			if not other.is_empty():
				other["settlement"].village_trade(d.y, d.z)
				moved += absi(d.z)
				var pair := [s.get_place(), other["settlement"].get_place()]
				pair.sort()
				traded[pair] = [s, other["settlement"]]
	if meet:   # M72: etter handelen, før alle får vite hva de andre har
		for pair in traded:   # +1 per møte med handel, hos begge
			var a: SotsSettlement = traded[pair][0]
			var b: SotsSettlement = traded[pair][1]
			a.change_goodwill(b.get_place(), 1.0)
			b.change_goodwill(a.get_place(), 1.0)
		SotsSettlement.mingle(parties(homes))
	for s in all:
		for v in villages:
			if v["settlement"] != s:
				s.set_village_market(v["town"], v["settlement"])
	for v in villages:
		var s: SotsSettlement = v["settlement"]
		if s != visited:   # ingen viser dem: ellers hoper de seg opp
			for e in s.take_events():
				if int(e["kind"]) >= 81:
					tally[int(e["kind"])] = int(tally.get(int(e["kind"]), 0)) + 1
			s.take_object_changes()
			s.take_track_changes()
		if s.is_game_over() and not v.get("gone", false):
			v["gone"] = true
			news.append("Travellers say that %s lies empty." % v["name"])


## M72: alle bygdene til SotsSettlement.mingle
func parties(homes: Array) -> Array:
	var out: Array = []
	for h in homes:
		out.append({"settlement": h["settlement"], "x": h["cell"].x, "y": h["cell"].y, "town": -1, "name": h["name"], "player": true})
	for v in villages:
		out.append({"settlement": v["settlement"], "x": v["cell"].x, "y": v["cell"].y, "town": v["town"], "name": v["name"], "player": v["town"] == as_player})
	return out


## Kalles når klokka har gått i bygda som bestemmer takten
func tick(t: int, players: Array, visited: SotsSettlement = null, homes: Array = []) -> void:
	var period := t / MARKET_TICKS
	if period == market_period:
		return
	if market_period >= 0:
		exchange(players, visited, true, homes)
	market_period = period


## Bygda på tettsted nr. town, eller {}
func at_town(town: int) -> Dictionary:
	for v in villages:
		if v["town"] == town:
			return v
	return {}


## Til lagringen, i samme form som spillerens andre bygder, med «town» i tillegg
func saves() -> Array:
	var out: Array = []
	out.resize(villages.size())
	parallel(villages.size(), func(i: int):
		var v: Dictionary = villages[i]
		var raw: PackedByteArray = v["settlement"].save_state()
		out[i] = {"valley_x": v["cell"].x, "valley_y": v["cell"].y, "town": v["town"], "size": raw.size(),
			"settlement": raw.compress(FileAccess.COMPRESSION_ZSTD)})
	return out


## Laster bygdene fra lagringen (bare dem med «town»); valleys: {rute: dal} som alt er laget. Gir antallet som ikke lot seg laste.
func load_saves(world: SotsWorld, list: Array, valleys: Dictionary) -> int:
	villages.clear()
	var towns := world.get_towns()
	var data := PeopleData.load_all()
	var mine: Array = list.filter(func(e): return e.has("town") and int(e["town"]) < towns.size())
	var made: Array = []
	made.resize(mine.size())
	parallel(mine.size(), func(i: int):
		var e: Dictionary = mine[i]
		var cell := Vector2i(int(e["valley_x"]), int(e["valley_y"]))
		var valley: SotsValley = valleys.get(cell)
		if valley == null:
			valley = world.generate_valley(cell.x, cell.y)
		var s := SotsSettlement.new()
		if s.load_state(valley, data, (e["settlement"] as PackedByteArray).decompress(int(e["size"]), FileAccess.COMPRESSION_ZSTD)):
			s.set_place(cell.y * world.get_width() + cell.x)
			made[i] = _entry(towns[int(e["town"])], valley, s))
	for e in made:
		if e != null:
			e["gone"] = e["settlement"].is_game_over()
			villages.append(e)
	return mine.size() - villages.size()


## M72: hva naboen synes om bygda, i ord
static func goodwill_text(theirs: float) -> String:
	if theirs >= 40.0:
		return "They think very well of you."
	if theirs >= 10.0:
		return "They think well of you."
	if theirs <= -20.0:
		return "They want nothing to do with you."
	if theirs <= -3.0:
		return "They are disappointed in you."
	return "They have no strong feelings about you."


## Hvordan det går i bygda, til kartet. home = spillerens bygd (M72: naboforholdet og folk som har flyttet dit)
static func text(v: Dictionary, home: SotsSettlement = null) -> String:
	var s: SotsSettlement = v["settlement"]
	if s.is_game_over():
		return "%s – an abandoned settlement\nNo one lives here any more. The houses are falling down." % v["name"]
	var d := s.get_village_summary()
	var how := "well"
	var food := float(d["food_days"])
	if food >= 0.0 and food < 30.0:
		how = "badly – there is little food"
	elif float(d["firewood_days"]) >= 0.0 and float(d["firewood_days"]) < 30.0:
		how = "poorly – there is little firewood"
	elif food >= 0.0 and food < 100.0:
		how = "fairly well"
	var lines: Array[String] = ["%s – %s settlement" % [v["name"], d["profile"]]]
	lines.append("%d people in %d houses, year %d. They are doing %s." % [d["people"], d["houses"], d["year"], how])
	lines.append("Needs: %s" % (", ".join(d["wants"]).to_lower() if not d["wants"].is_empty() else "nothing just now"))
	lines.append("Has to spare: %s" % (", ".join(d["makes"]).to_lower() if not d["makes"].is_empty() else "nothing just now"))
	if home != null:
		for n in home.get_neighbours():
			if int(n["place"]) == s.get_place():
				lines.append(goodwill_text(float(n["theirs"])))
		var ours := s.count_from(home.get_place())
		if ours > 0:
			lines.append("%d %s from your settlement %s here." % [ours, "person" if ours == 1 else "people", "lives" if ours == 1 else "live"])
	lines.append("A headman runs the settlement. You can visit it and trade with it, but not give orders or settle here.")
	return "\n".join(lines)
