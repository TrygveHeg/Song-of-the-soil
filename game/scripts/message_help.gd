class_name MessageHelp
## v1.15 (M78): forklaringen til en melding i historikken: hva den betyr, hva spilleren kan gjøre, og knappene.
## Tekstene ligger i data/messages.json etter hendelsesslag (EventKind); sakene på tinget i data/cases.json.
## En melding: {date, text, faces, kind, a, b, tick, building, pos, variant, case, by} (kind -1 = nyheter utenfra)

const CATEGORIES := [["all", "All messages"], ["bad", "Trouble only"], ["people", "People"], ["food", "Food and firewood"], ["farm", "Animals and fields"],
	["goods", "Goods and tools"], ["building", "Buildings and roads"], ["trade", "Trade and neighbours"], ["assembly", "Assembly"],
	["nature", "Weather and disasters"], ["land", "Land and exploring"], ["holidays", "Holidays"], ["goals", "Goals and stages"]]
const TONE_COLORS := {"bad": Color(1.0, 0.66, 0.55), "good": Color(0.76, 0.9, 0.62), "neutral": Color(0.93, 0.9, 0.82)}
const OPEN_TEXT := {"ting": "Open Assembly", "trade": "Open Trade", "goals": "Open Goals", "priorities": "Open Priorities",
	"advice": "Open Advice", "overview": "Open the overview"}
const K_CASE_RAISED := 93
const K_CASE_DECIDED := 94
const YEAR := 24000   # tick per år
## Navn som ikke lenger er kjent når en gammel sak forklares
const CASE_DEFAULTS := {"heir": "The heir", "sibling": "a brother or sister", "head": "a farmer", "town": "town", "sick_place": "A town along the trade route",
	"homeless": "Some", "place": "A settlement nearby", "amount": "some"}
const BY_TEXT := {"you": " You decided this.", "vote": " The households voted, because you did not choose."}

static var _by_kind := {}


static func entry_for(kind: int) -> Dictionary:
	if _by_kind.is_empty():
		for m in JSON.parse_string(FileAccess.get_file_as_string("res://data/messages.json")):
			for k in m["kinds"]:
				_by_kind[int(k)] = m
	return _by_kind.get(kind, {})


## Oppslaget for meldingen, med varianten (dødsårsak, slags år, høytid eller katastrofe) lagt over
static func about(e: Dictionary) -> Dictionary:
	var kind := int(e.get("kind", -1))
	var m := entry_for(kind).duplicate()
	if m.has("variants"):
		var key := String(e.get("variant", str(int(e.get("b" if kind == 0 else "a", -1)))))
		m.merge(m["variants"].get(key, {}), true)
	return m


static func category(e: Dictionary) -> String:
	return String(about(e).get("cat", "trade"))   # nyheter utenfra handler om de andre bygdene


static func tone(e: Dictionary) -> String:
	return String(about(e).get("tone", "neutral"))


static func matches(e: Dictionary, filter: String) -> bool:
	return filter == "all" or (tone(e) == "bad" if filter == "bad" else category(e) == filter)


static func _fill(text: String, c: Dictionary) -> String:
	return text.format(c).format(CASE_DEFAULTS)


## Avsnittene i forklaringen: [[overskrift, tekst]]. s brukes til å si om en sak fortsatt gjelder.
static func sections(e: Dictionary, s: SotsSettlement) -> Array:
	if int(e.get("kind", -1)) in [K_CASE_RAISED, K_CASE_DECIDED]:
		var parts := case_sections(e, s)
		if not parts.is_empty():
			return parts
	var m := about(e)
	var out: Array = []
	if int(e.get("kind", -1)) in [44, 45, 46]:   # bygdeloven: hva den gjør
		out.append(["The law", TingWindow.POLICY_HELP[clampi(int(e["a"]), 0, 3)]])
	out.append(["What it means", String(m.get("means", "News from outside the valley."))])
	if m.has("do"):
		out.append(["What you can do", String(m["do"])])
	return out


## Saken på tinget: hva den gjelder, valgene (eller vedtaket), og hva det fører til
static func case_sections(e: Dictionary, s: SotsSettlement) -> Array:
	var id := SotsSettlement.case_id(int(e["a"]))
	var t := TingWindow.case_def(id)
	if t.is_empty():
		return []
	var c: Dictionary = e.get("case", {})
	var out: Array = [["What it is about: " + String(t["title"]), String(t["about"])]]
	if int(e["kind"]) == K_CASE_RAISED:
		out.append(["The choices", "• %s: %s\n• %s: %s" % [_fill(t["a"]["label"], c), _fill(t["a"]["effect"], c), _fill(t["b"]["label"], c), _fill(t["b"]["effect"], c)]])
		var now := s.get_case()
		var open: bool = not now.is_empty() and now["id"] == id and s.get_tick() - int(e.get("tick", 0)) < YEAR
		out.append(["What you can do", "Choose in the Assembly window. The assembly meets in %d days. If you do nothing, the households vote." % int(now["days"]) if open
			else "Nothing now. The matter has been settled."])
		return out
	var side := "a" if int(e["b"]) == 1 else "b"
	out.append(["What was decided", "«%s».%s The other choice was «%s»." % [_fill(t[side]["label"], c), BY_TEXT.get(e.get("by", ""), ""),
		_fill(t["b" if side == "a" else "a"]["label"], c)]])
	out.append(["What it means for you", _fill(t[side]["effect"], c) + _case_state(id, int(e["b"]), int(e.get("tick", 0)), s)])
	out.append(["What you can do", String(t["tip"])])
	return out


## Gjelder vedtaket fortsatt? Tomt for vedtak uten tidsfrist
static func _case_state(id: String, choice: int, tick: int, s: SotsSettlement) -> String:
	if not TingWindow.case_def(id)["a" if choice == 1 else "b"].has("active"):
		return ""
	for f in s.get_case_effects():
		if f["id"] == id and int(f["choice"]) == choice and s.get_tick() - tick <= YEAR:
			return " This applies for %d more days." % int(f["days"])
	return " This no longer applies."


## Alle vedtakene i bygda, nyeste først, som meldinger (fra krøniken, som alltid har vært lagret med bygda)
static func decisions(s: SotsSettlement, log: Array) -> Array:
	var out: Array = []
	for e in s.get_chronicle():
		if int(e["kind"]) != K_CASE_DECIDED:
			continue
		var m := from_chronicle(e, {})
		for l in log:   # historikken vet hvem som avgjorde, og navnene
			if int(l.get("kind", -1)) == K_CASE_DECIDED and int(l.get("tick", -1)) == int(e["tick"]):
				m = l
		out.push_front(m)
	return out


## «Year 3, autumn day 12» (år og dag regnes fra 1)
static func date_of(year: int, day: int) -> String:
	var k := 0 if day <= 60 else (1 if day <= 150 else (2 if day <= 210 else 3))
	return "Year %d, %s day %d" % [year, ["spring", "summer", "autumn", "winter"][k], day - [0, 60, 150, 210][k]]


## En melding fra krøniken. ctx fra VillageBook.context ({} = bare vedtakene på tinget får tekst)
static func from_chronicle(e: Dictionary, ctx: Dictionary) -> Dictionary:
	var kind := int(e["kind"])
	var text := ""
	if kind == K_CASE_DECIDED:
		var t := TingWindow.case_def(SotsSettlement.case_id(int(e["a"])))
		if not t.is_empty():
			text = "The assembly has decided: %s" % t["a" if int(e["b"]) == 1 else "b"]["done"]
	elif not ctx.is_empty():
		text = VillageBook.line(ctx, e)
	return {"date": date_of(int(e["year"]), int(e["day"])), "text": text, "faces": [], "kind": kind, "a": int(e["a"]), "b": int(e["b"]), "tick": int(e["tick"])}


## Historikken for en lagring fra før den ble lagret: de siste linjene i krøniken
static func log_from_chronicle(s: SotsSettlement, most: int) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var ctx := VillageBook.context(s, "")
	for e in s.get_chronicle():
		if entry_for(int(e["kind"])).is_empty():
			continue
		var m := from_chronicle(e, ctx)
		if m["text"] != "":
			out.append(m)
	return out.slice(maxi(0, out.size() - most))
