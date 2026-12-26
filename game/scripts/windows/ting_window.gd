class_name TingWindow
extends SideWindow
## M40: tinget – bygdeloven (fire knapper), klassene og oppslutningen. M54: arveregelen. M55: høytidene som sedvane.
## M76: årets sak med to valg, og to lover når bygda har tingstue. Tekstene om sakene ligger i data/cases.json.

const POLICY_NAMES := ["No law", "Dugnad", "Poor relief", "Church duty"]
const POLICY_HELP := [
	"No law: no effect.",
	"Dugnad (shared unpaid work): building, repairs and clearing go 15 % faster, but everyone gets −4 mood.",
	"Poor relief: cottars get +8 mood, farmers −3.",
	"Church duty: the church gives +12 instead of +8, but those who live too far from the church get −4.",
]
const HOLIDAY_NAMES := ["Yule", "Midsummer bonfire", "Haymaking feast"]
const HOLIDAY_HELP := [
	"Days 263–269: seven days of rest – only food, firewood, animals and funerals. Ale needs 2 grain per adult (brewed on day 256) and food for 30 days, or it is a poor Yule (−8 mood for 20 days). A good Yule gives +15 mood that fades after.",
	"Day 79: a day off with a bonfire by the water, +6 mood.",
	"The first dry day after all the hay is in (from day 131): a day off and +8 mood. Costs 1 cheese or meat per household.",
]

var case_box: VBoxContainer   # M76: saken (skjult når ingen er reist)
var case_title: Label
var case_text: Label
var case_buttons: Array = []    # A, B, la flertallet avgjøre
var case_effects: Array = []    # virkningen av A og B, med stemmene
var law_text: Label             # hva loven gjør, klassene og oppslutningen
var case_now: Label             # det som gjelder nå, og lånene
var last_box: VBoxContainer     # v1.15: siste avgjørelse, forklart, og de eldre
var _last_shown := ""
var policy_buttons: Array = []
var holiday_checks: Array = []   # jul, sankthans, slåttegilde
var heir_button: Button
var steward_check: CheckBox   # M63: bygdestyreren tar seg av bygda
var _scroll: ScrollContainer


static func create(owner_view: Node) -> TingWindow:
	var w := TingWindow.new()
	var outer := w.make_box(owner_view, 540.0, "The assembly and the settlement law")
	w._scroll = ScrollContainer.new()   # M76: saken, lovene og det som gjelder kan bli høyere enn skjermen
	w._scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	outer.add_child(w._scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	w._scroll.add_child(box)
	box.minimum_size_changed.connect(func(): w._fit.call_deferred())
	w._make_case(box)
	_title(box, "The settlement law")
	var about := wrap_label(13)
	about.text = "A law is a standing rule for everyone, and you can change it at any time. It has nothing to do with the matters above. One law can apply at a time, or two with an assembly hall."
	box.add_child(about)
	var row := HBoxContainer.new()
	box.add_child(row)
	for i in 4:
		var b := Button.new()
		b.text = POLICY_NAMES[i]
		b.toggle_mode = true
		b.focus_mode = Control.FOCUS_NONE
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.tooltip_text = POLICY_HELP[i]
		b.pressed.connect(func(): w.set_policy(i))
		row.add_child(b)
		w.policy_buttons.append(b)
	w.law_text = wrap_label()
	box.add_child(w.law_text)
	box.add_child(HSeparator.new())
	_title(box, "Customs")
	var hrow := HBoxContainer.new()
	box.add_child(hrow)
	for i in 3:
		var c := CheckBox.new()
		c.text = HOLIDAY_NAMES[i]
		c.tooltip_text = HOLIDAY_HELP[i]
		c.focus_mode = Control.FOCUS_NONE
		var bit := 1 << i
		c.toggled.connect(func(on: bool): w.set_holiday(bit, on))
		hrow.add_child(c)
		w.holiday_checks.append(c)
	w.heir_button = Button.new()
	w.heir_button.focus_mode = Control.FOCUS_NONE
	w.heir_button.tooltip_text = "Who inherits the farm: the eldest child, or (by old custom) the eldest son, if there is one."
	w.heir_button.pressed.connect(func(): w.set_heir_rule(1 - w.settlement().get_heir_rule()) if w.settlement() != null else null)
	box.add_child(w.heir_button)
	w.steward_check = CheckBox.new()
	w.steward_check.text = "Let a headman run the settlement"
	w.steward_check.focus_mode = Control.FOCUS_NONE
	w.steward_check.tooltip_text = "The headman builds what the settlement needs, sends people to work, sets priorities and lays the road to the nearest town. You can still give orders. Trade is left to you."
	w.steward_check.toggled.connect(func(on: bool): w.set_steward(on))
	box.add_child(w.steward_check)
	w.add_close(outer)
	return w


## Så høyt som innholdet, men aldri høyere enn at «Close» er på skjermen
func _fit() -> void:
	if not is_inside_tree():
		return
	var want: float = _scroll.get_child(0).get_combined_minimum_size().y
	_scroll.custom_minimum_size.y = minf(want, get_viewport_rect().size.y - 220.0)
	size.y = 0.0


func _make_case(box: VBoxContainer) -> void:
	case_box = VBoxContainer.new()
	box.add_child(case_box)
	case_title = wrap_label()
	case_title.add_theme_font_size_override("font_size", 18)
	case_box.add_child(case_title)
	case_text = wrap_label()
	case_box.add_child(case_text)
	for i in 3:
		var b := Button.new()
		b.toggle_mode = true
		b.focus_mode = Control.FOCUS_NONE
		var choice: int = [1, 2, 0][i]
		b.pressed.connect(func(): decide(choice))
		case_box.add_child(b)
		case_buttons.append(b)
		if i < 2:
			var l := wrap_label()
			case_box.add_child(l)
			case_effects.append(l)
	case_buttons[2].text = "Let the majority decide"
	case_box.add_child(HSeparator.new())
	case_now = wrap_label()
	box.add_child(case_now)
	last_box = VBoxContainer.new()   # v1.15
	box.add_child(last_box)


static func _title(box: Container, text: String) -> void:
	var l := wrap_label(18)
	l.text = text
	box.add_child(l)


static func _heading(box: Container, text: String) -> void:
	var l := Label.new()
	l.theme_type_variation = &"SectionLabel"
	l.text = text
	box.add_child(l)


## v1.15: hva tinget bestemte sist, forklart som i meldingene, og de eldre sakene på én linje hver.
## Uten saker står det når den neste kan komme.
func _refresh_last(s: SotsSettlement) -> void:
	var parts := decision_parts(MessageHelp.decisions(s, view.event_log), s)
	if str(parts) == _last_shown:
		return
	_last_shown = str(parts)
	for c in last_box.get_children():
		last_box.remove_child(c)
		c.queue_free()
	for p in parts:
		if p[0] != "":
			(_title if p == parts[0] else _heading).call(last_box, p[0])
		var l := wrap_label()
		l.text = p[1]
		last_box.add_child(l)
	last_box.add_child(HSeparator.new())


## Overskriftene og tekstene om det som er bestemt: [[overskrift, tekst]]
static func decision_parts(all: Array, s: SotsSettlement) -> Array:
	if all.is_empty():
		return [["Yearly matters", "Nothing has been decided yet. In early autumn there may be a matter to settle. You choose, or the households vote on day 171."]]
	var out: Array = [["The last decision", String(all[0]["date"])]]
	out.append_array(MessageHelp.case_sections(all[0], s))
	if all.size() > 1:
		out.append(["Earlier decisions", "\n".join(all.slice(1, 5).map(func(e): return "• %s: %s" % [e["date"], String(e["text"]).trim_prefix("The assembly has decided: ")]))])
	return out


## Alt som står om vedtakene, som én tekst (testene)
func last_words() -> String:
	return "\n".join(last_box.get_children().filter(func(c): return c is Label).map(func(c): return c.text))


static var _cases := {}


## M76: tekstene om en sak ({} når id-en er ukjent)
static func case_def(id: String) -> Dictionary:
	if _cases.is_empty():
		for c in JSON.parse_string(FileAccess.get_file_as_string("res://data/cases.json")):
			_cases[c["id"]] = c
	return _cases.get(id, {})


static func _households(n: int) -> String:
	return "1 household" if n == 1 else "%d households" % n


## M76: tekstene for saken som er reist: tittel, forklaring, og navn og virkning for de to valgene
static func case_words(c: Dictionary) -> Dictionary:
	var t := case_def(c["id"])
	var days := int(c["days"])
	var when := "today" if days == 0 else "in 1 day" if days == 1 else "in %d days" % days
	return {
		"title": "This year's matter: " + t["title"],
		"text": "%s The assembly decides %s." % [String(t["text"]).format(c), when],
		"labels": [String(t["a"]["label"]).format(c), String(t["b"]["label"]).format(c)],
		"effects": ["%s (%s for it)" % [String(t["a"]["effect"]).format(c), _households(int(c["votes_a"]))],
			"%s (%s for it)" % [String(t["b"]["effect"]).format(c), _households(int(c["votes_b"]))]],
	}


## M76: det som gjelder nå etter tidligere saker, og kornet som er lånt bort ("" = ingenting)
static func effects_text(effects: Array, loans: Array) -> String:
	var lines: Array[String] = []
	for e in effects:
		var active := String(case_def(e["id"])["a" if int(e["choice"]) == 1 else "b"].get("active", ""))
		if int(e.get("road_days", 0)) > 0:
			active = "%d days of shared road work are left" % int(e["road_days"])
		if active != "":
			lines.append("• %s – %d days left" % [active, int(e["days"])])
	for l in loans:
		lines.append("• %s has borrowed %d grain, to be paid back %s%s" % [l["name"], int(l["amount"]),
			"in %d days" % int(l["days"]) if int(l["days"]) > 0 else "now", " (they are late)" if l["late"] else ""])
	return "" if lines.is_empty() else "Decided by the assembly:\n" + "\n".join(lines)


func _refresh_case(s: SotsSettlement) -> void:
	var c: Dictionary = s.get_case()
	case_box.visible = not c.is_empty()
	if not c.is_empty():
		var t := case_words(c)
		case_title.text = t["title"]
		case_text.text = t["text"]
		for i in 2:
			case_buttons[i].text = t["labels"][i]
			case_effects[i].text = t["effects"][i]
		_show_case_choice(int(c["choice"]))
	case_now.text = effects_text(s.get_case_effects(), s.get_loans())
	case_now.visible = case_now.text != ""
	_refresh_last(s)


func _show_case_choice(choice: int) -> void:
	show_choice(case_buttons, [2, 0, 1][choice])


## M76: valget i saken (kommando, gjelder fra neste tick). 0 = la flertallet avgjøre
func decide(choice: int) -> void:
	if settlement() == null:
		return
	settlement().decide_case(choice)
	_show_case_choice(choice)


## M40: teksten i tingvinduet
static func ting_text(pol: Dictionary, today: int) -> String:
	var k := int(pol.get("policy", 0))
	var k2 := int(pol.get("policy2", 0))   # M76
	var lines: Array[String] = [POLICY_HELP[k]]
	if k2 != 0:
		lines.append(POLICY_HELP[k2])
	if pol.get("hall", false):
		lines.append("The assembly hall allows two laws at once. Click a law again to end it.")
	lines.append("")
	lines.append("Farmers (own house): %d people in %d households" % [int(pol["farmers"]), int(pol["farmer_households"])])
	lines.append("Cottars (lodgers or without a house): %d people in %d households" % [int(pol["cottars"]), int(pol["cottar_households"])])
	lines.append("Church: %s" % ("yes – gives mood to those who live within 60 tiles" if pol["church"] else "no"))
	if k != 0:
		var ting := int(pol["ting_day"])
		lines.append("")
		lines.append("The assembly meets on day %d (in %d days). Now %d %% of the households would vote for the law; under 50 %% it is repealed." % [
			ting + 1, posmod(ting - today, 365), int(pol["support"])])
		if k2 != 0:
			lines.append("%d %% would vote for %s." % [int(pol["support2"]), POLICY_NAMES[k2].to_lower()])
		lines.append("A household votes for it if it gains from the law, or if it is content (mood at least 70).")
	return "\n".join(lines)


static func heir_rule_text(rule: int) -> String:   # M54
	return "Inheritance: %s (click to change)" % ("eldest son" if rule == 1 else "eldest child")


func refresh() -> void:
	var s := settlement()
	var pol: Dictionary = s.get_politics()
	law_text.text = ting_text(pol, int(s.get_calendar()["day"]))
	var laws: Array = [int(pol["policy"])]
	if int(pol["policy2"]) != 0:
		laws.append(int(pol["policy2"]))
	show_choices(policy_buttons, laws)
	_refresh_case(s)
	heir_button.text = heir_rule_text(s.get_heir_rule())
	steward_check.set_pressed_no_signal(s.get_steward() != 0)
	var hol_on := int(s.get_holidays().get("on", 7))
	for i in holiday_checks.size():
		holiday_checks[i].set_pressed_no_signal((hol_on & (1 << i)) != 0)


## M55: slå en høytid av eller på (sedvane i tinget)
func set_holiday(bit: int, on: bool) -> void:
	var s := settlement()
	if s == null:
		return
	var bits := int(s.get_holidays().get("on", 7))
	s.set_holidays_on((bits | bit) if on else (bits & ~bit))


## M63: bygdestyreren av eller på (kommando, gjelder fra neste tick)
func set_steward(on: bool) -> void:
	if settlement() != null:
		settlement().set_steward(1 if on else 0)


## M54: arveregelen (0 eldste barn, 1 eldste sønn)
func set_heir_rule(rule: int) -> void:
	var s := settlement()
	if s == null:
		return
	s.set_heir_rule(rule)
	heir_button.text = heir_rule_text(s.get_heir_rule())


## M40: ny bygdelov (kommando, gjelder fra neste tick)
func set_policy(k: int) -> void:
	if settlement() == null:
		return
	settlement().set_policy(k)
	if k == 0 or not settlement().get_politics()["hall"]:   # med tingstue viser neste oppdatering hvilke som gjelder
		show_choice(policy_buttons, k)
