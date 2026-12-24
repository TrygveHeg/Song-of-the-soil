class_name FamilyStory
extends RefCounted
## M77: slektsboka. Når slekta bryter opp, blir bygda de forlater et avsluttet kapittel med tall, grunn og hendelser.
## Kartvisningen eier den, og den ligger i hodet på lagringsfila.

const FROM_YEARS := 10   # år i kapitlet før slekta kan bryte opp uten at spillet er slutt
const REASONS := {
	"extinct": "Everyone in the settlement had died.",
	"abandoned": "The last of them had left the valley.",
	"goals": "All the goals had been reached.",
	"line": "No one of the family was left there.",
	"years": "Fifty years had passed.",
	"leaving": "They chose to move on.",
}
const HOW := {
	"daughter": "%s became the head of the family in the daughter settlement.",
	"neighbour": "%s and the kin in %s took charge there.",
	"valley": "%s led a household to a new valley.",
}

var line := -1            # stedet (kontinentruta) der slekta kom til landet; -1 = fortsatt i det første kapitlet
var home := -1            # stedet til hovedbygda
var home_name := ""       # navnet når den er tatt over fra en styrer
var chapters: Array = []  # {name, region, years, peak, born, generations, alive, score, reason, how, head, to, highlights}


func to_dict() -> Dictionary:
	return {} if chapters.is_empty() else {"line": line, "home": home, "home_name": home_name, "chapters": chapters}


static func from_dict(d: Dictionary) -> FamilyStory:
	var f := FamilyStory.new()
	f.line = int(d.get("line", -1))
	f.home = int(d.get("home", -1))
	f.home_name = d.get("home_name", "")
	f.chapters = d.get("chapters", [])
	return f


## Poengene i kapitlene som er avsluttet
func points() -> int:
	var n := 0
	for c in chapters:
		n += int(c["score"])
	return n


## Kapitlet for bygda slekta forlater. reason: slutten (get_ending) eller «leaving»
static func record(s: SotsSettlement, region: String, reason: String) -> Dictionary:
	var l := s.get_legacy()
	var c := {"name": "", "region": region, "reason": reason, "how": "", "head": "", "to": "", "highlights": EndingWindow.highlights_text(s)}
	for k in ["years", "peak", "born", "generations", "alive", "score"]:
		c[k] = int(l[k])
	return c


static func _count(n: int, one: String, many: String) -> String:
	return "%d %s" % [n, one if n == 1 else many]


## Kapitlet «The family» i bygdeboka; tomt før slekta har flyttet. now = ettermælet for bygda de bor i nå
func lines(now: Dictionary) -> Array[String]:
	var out: Array[String] = []
	if chapters.is_empty():
		return out
	var years := 0
	for i in chapters.size():
		var c: Dictionary = chapters[i]
		years += int(c["years"])
		out.append("Chapter %d – %s%s, %s" % [i + 1, c["name"], ", a valley in " + c["region"] if c["region"] != "" else "", _count(c["years"], "year", "years")])
		out.append("    %s at the most, %s born and %s. %s there when the family left." % [_count(c["peak"], "person", "people"),
			_count(c["born"], "child", "children"), _count(c["generations"], "generation", "generations"),
			"No one lived" if int(c["alive"]) == 0 else _count(c["alive"], "person still lived", "people still lived")])
		var how: String = HOW.get(c["how"], "%s led the family on.")
		out.append("    %s %s" % [REASONS.get(c["reason"], ""), how % ([c["head"], c["to"]] if c["how"] == "neighbour" else [c["head"]])])
		for h in String(c["highlights"]).split("\n", false):
			out.append("    " + h)
		out.append("    %d points" % int(c["score"]))
	out.append("Chapter %d – %s, %s so far" % [chapters.size() + 1, home_name if home_name != "" else "the settlement where the family lives now", _count(int(now.get("years", 0)), "year", "years")])
	out.append("    %s of the family %s here." % [_count(int(now.get("line_alive", 0)), "person", "people"), "lives" if int(now.get("line_alive", 0)) == 1 else "live"])
	out.append("    %d points" % int(now.get("score", 0)))
	out.append("The whole family: %d points in %s" % [points() + int(now.get("score", 0)), _count(years + int(now.get("years", 0)), "year", "years")])
	return out
