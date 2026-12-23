class_name TingWindow
extends SideWindow
## M40: tinget – bygdeloven (fire knapper), klassene og oppslutningen. M54: arveregelen. M55: høytidene som sedvane.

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

var policy_buttons: Array = []
var holiday_checks: Array = []   # jul, sankthans, slåttegilde
var heir_button: Button
var steward_check: CheckBox   # M63: bygdestyreren tar seg av bygda
var _text: Label


static func create(owner_view: Node) -> TingWindow:
	var w := TingWindow.new()
	var box := w.make_box(owner_view, 520.0, "The assembly and the settlement law")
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
	w._text = wrap_label()
	w._text.custom_minimum_size = Vector2(480, 0)
	box.add_child(w._text)
	w.add_close(box)
	return w


## M40: teksten i tingvinduet
static func ting_text(pol: Dictionary, today: int) -> String:
	var k := int(pol.get("policy", 0))
	var lines: Array[String] = [POLICY_HELP[k]]
	lines.append("")
	lines.append("Farmers (own house): %d people in %d households" % [int(pol["farmers"]), int(pol["farmer_households"])])
	lines.append("Cottars (lodgers or without a house): %d people in %d households" % [int(pol["cottars"]), int(pol["cottar_households"])])
	lines.append("Church: %s" % ("yes – gives mood to those who live within 60 tiles" if pol["church"] else "no"))
	if k != 0:
		var ting := int(pol["ting_day"])
		lines.append("")
		lines.append("The assembly meets on day %d (in %d days). Now %d %% of the households would vote for the law; under 50 %% it is repealed." % [
			ting + 1, posmod(ting - today, 365), int(pol["support"])])
		lines.append("A household votes for it if it gains from the law, or if it is content (mood at least 70).")
	return "\n".join(lines)


static func heir_rule_text(rule: int) -> String:   # M54
	return "Inheritance: %s (click to change)" % ("eldest son" if rule == 1 else "eldest child")


func refresh() -> void:
	var s := settlement()
	var pol: Dictionary = s.get_politics()
	_text.text = ting_text(pol, int(s.get_calendar()["day"]))
	show_choice(policy_buttons, int(pol["policy"]))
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
	show_choice(policy_buttons, k)
