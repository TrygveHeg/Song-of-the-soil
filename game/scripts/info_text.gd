class_name InfoText
extends RefCounted
## Tekstene i dalvisningens vinduer: linjer til byggvinduet og personvinduet, året, farer, vær og varsler.
## Bare rene funksjoner av ordbøkene fra SotsSettlement (ingen tilstand), så de kan testes uten en dal.
## Visningsnavn på varer, dyr og ferdigheter står også her.

# ---- Tall og dager ---------------------------------------------------------------------------------------
## « (12 dager)», tom når forbruket er 0
## Små mengder med to desimaler, så et lite forbruk ikke vises som 0
static func amount_text(v: float) -> String:
	return "%.2f" % v if v > 0.0 and v < 0.95 else "%.1f" % v


static func days_text(d: float) -> String:
	return "" if d < 0.0 else " (%d days)" % floori(d)


## « – holder i 85 dager», eller « – ikke i bruk ennå» når forbruket er 0
static func days_long(d: float) -> String:
	return " – not in use yet" if d < 0.0 else " – lasts %d days" % floori(d)


## Kort stolpe for et behov i [0, 1]: «███████░░░ 70 %»
static func bar(v: float) -> String:
	var n := clampi(roundi(v * 10.0), 0, 10)
	return "%s%s %d %%" % ["█".repeat(n), "░".repeat(10 - n), roundi(v * 100.0)]


# ---- Varer, dyr og ferdigheter ---------------------------------------------------------------------------
const GOOD_NAMES := {"korn": "Grain", "ved": "Firewood", "stein": "Stone", "hoy": "Hay", "ost": "Cheese", "gras": "Grass", "fisk": "Fish", "kjott": "Meat", "mel": "Flour", "tommer": "Timber", "bord": "Planks", "myrmalm": "Bog ore", "jern": "Iron", "lin": "Flax", "klaer": "Clothes", "ull": "Wool", "skinn": "Hides", "glass": "Glass", "ovn": "Stove", "slamaskin": "Mower", "poteter": "Potatoes", "torrfisk": "Stockfish", "kull": "Charcoal", "tjaere": "Tar", "hund": "Herding dog", "vogn": "Carts", "klovsal": "Pack saddles", "hesterive": "Horse rake", "stalplog": "Steel plough", "treskeverk": "Threshing machine", "redskap": "Hand tools", "hestesko": "Horseshoes"}

## M73: lasten ved handelsbua, kaia og naustet: det som er kommet og må bæres til et lager, og det som skal ut
static func cargo_lines(b: Dictionary) -> PackedStringArray:
	var out := PackedStringArray()
	if not b.has("cargo_in"):
		return out
	for part in [["cargo_in", "Waiting to be carried to a store"], ["cargo_out", "Ready to be shipped"]]:
		var items := PackedStringArray()
		for k in b[part[0]]:
			items.append("%d %s" % [b[part[0]][k], String(GOOD_NAMES.get(k, k)).to_lower()])
		if not items.is_empty():
			out.append("%s: %s" % [part[1], ", ".join(items)])
	if not out.is_empty():
		out.append("Room for goods: %d of %d free" % [b["cargo_free"], b["cargo_room"]])
	if String(b.get("cargo_missing", "")) != "":   # store ting som ikke kommer videre
		out.append("Cannot be taken to a store yet: %s" % b["cargo_missing"])
	return out


## M73: når det som ligger klart, blir hentet (t = get_trade(), today = årets dag)
static func cargo_wait_text(b: Dictionary, t: Dictionary, today: int) -> String:
	if b.get("cargo_out", {}).is_empty():
		return ""
	if int(t.get("land_post", -1)) == int(b["id"]):
		var wait := int(t.get("trip_in", 0))
		return "Waits for the next trip to town, %s" % ("which can leave now" if wait <= 0 else "in %d days" % wait)
	if b.get("quay", false) or int(t.get("sea_post", -1)) == int(b["id"]):
		return "Waits for the next steamship, in %d days" % posmod(int(t.get("next_day", today)) - today, 365)
	return "Waits for the ship between your settlements"


## M35: dyreartene i fjøsene – entall, flertall og når de får unger
const ANIMAL_ONE := {"ku": "cow", "sau": "sheep", "geit": "goat", "gris": "pig", "hest": "horse"}
const ANIMAL_MANY := {"ku": "Cows", "sau": "Sheep", "geit": "Goats", "gris": "Pigs", "hest": "Horses"}
const ANIMAL_NOTE := {"sau": "Lambs on day 61, shorn on day 71", "geit": "Kids on day 61, milked like cows (half as much)",
	"gris": "Piglets on day 61, slaughtered down to two on day 196", "hest": "Foals on day 61; each horse makes sowing and reaping 10 % faster"}
## M53: «Skills: wood 34, farm 12, build 20» og «craft 5, catch 0, stock 8» på neste linje (skrifta har ikke søyletegn)
const SKILL_NAMES := ["Wood", "Farm", "Build", "Craft", "Catch", "Stock"]


# ---- Byggvinduet -----------------------------------------------------------------------------------------
## Slåttenga i byggpanelet (dag = årets dag, 0-basert). Før modningsdagen vokser graset; etter er brakkruter slått.
static func meadow_lines(b: Dictionary, day: int) -> Array[String]:
	var f: Array = Array(b["field"])
	var ripe: int = b["sow_start"] + b["crop_days"]
	var out: Array[String] = []
	if day < ripe:
		out.append("The grass is growing – ripe on day %d, frost on day %d" % [ripe + 1, b["frost_day"]])
	else:
		out.append("Ripe grass %d, mown %d (frost on day %d)" % [f.count(2), f.count(0), b["frost_day"]])
	out.append("Grass in the stack: %d/%d" % [b["grain_stack"], b["stack_capacity"]])
	var grazed: float = b.get("grazed", 0.0)
	if grazed > 0.0:
		out.append("Grazed: %d %% (cows at home eat from the meadow)" % floori(grazed * 100.0 + 0.5))
	return out


## M74: jorda og veksten på en åker. Nøklene er fra get_buildings (crop, crop_plan)
const CROP_NAMES := {"grain": "Grain", "potatoes": "Potatoes", "flax": "Flax", "fallow": "Fallow", "rotate": "Rotate"}
const NUMBER_WORDS := ["zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"]


static func soil_word(soil: float) -> String:
	return "rested" if soil >= 0.85 else "good" if soil >= 0.65 else "tired" if soil >= 0.5 else "worn out"


## «Soil: tired (62 %). Grain three years in a row.» og hva som kommer neste vår
static func soil_lines(b: Dictionary, day: int) -> Array[String]:
	var out: Array[String] = []
	var soil := float(b.get("soil", 1.0))
	var s := "Soil: %s (%d %%)." % [soil_word(soil), roundi(soil * 100.0)]
	var crop: String = b.get("crop", "grain")
	var years := int(b.get("crop_years", 0))
	if b.get("crop_last", "") != crop:
		years = 0
	if day >= int(b.get("sow_start", 0)):
		years += 1
	if years >= 2:
		s += " %s %s years in a row." % [CROP_NAMES[crop], NUMBER_WORDS[years] if years < NUMBER_WORDS.size() else str(years)]
	out.append(s)
	var worn := roundi((1.0 - float(b.get("soil_yield", 1.0))) * 100.0)
	if worn >= 1:
		out.append("Tired soil gives %d %% less" % worn)
	var plan: String = b.get("crop_plan", crop)
	if plan == "rotate":
		out.append("This year: %s. The settlement changes the crop itself" % CROP_NAMES[crop].to_lower())
	elif plan != crop:
		out.append("This year: %s. From next spring: %s" % [CROP_NAMES[crop].to_lower(), CROP_NAMES[plan].to_lower()])
	return out


## Fiskebua i byggpanelet (M14): fiskevannet (hav fisker hele året, ferskvann islegges om vinteren) og stakken
## M48: hjellens linjer i byggvinduet
static func stockfish_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var fish := int(b.get("rack_fish", 0))
	var days := float(b.get("rack_days", 70))
	if fish <= 0:
		out.append("Empty (0/%d fish)" % int(b.get("rack_capacity", 0)))
		out.append("Fish is hung in late winter (days 301–21)" if not b.get("hang_season", false) else "Fish from the stores is hung now")
		return out
	var dry := float(b.get("rack_dry", 0.0))
	if b.get("rack_ready", false):
		out.append("%d fish hanging, dry – being taken down as stockfish" % fish)
	else:
		out.append("%d fish hanging, %d %% dry, done in about %d days" % [fish, roundi(dry / days * 100.0), ceili(days - dry)])
	return out


static func fishery_lines(b: Dictionary, o: Dictionary = {}) -> Array[String]:
	if b.get("hunt", false):   # M29: jegerbu
		var hunt: Array[String] = ["Game: %d %% (full: %d %%)" % [roundi(float(b["fish_richness"]) * 100.0),
			roundi(float(b.get("game_base", 0.0)) * 100.0)]]
		hunt.append("Meat in the stack: %d/%d" % [b["fish_stack"], b["fish_capacity"]])
		return hunt
	var water := "sea" if b["fish_sea"] else "fresh water, frozen in winter"
	var out: Array[String] = ["Fishing water: %d %% (%s)" % [roundi(float(b["fish_richness"]) * 100.0), water]]
	out.append("Fish in the stack: %d/%d" % [b["fish_stack"], b["fish_capacity"]])
	if b.get("boat", false):   # M34: naustet
		out.append_array(boat_lines(o))
	return out


## M34: båtene i naustvinduet – banken, skreien og fangsten per tur
static func boat_lines(o: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var bank := float(o.get("bank_quality", 0.0))
	var skrei := float(o.get("skrei_quality", 0.0))
	if o.get("bank_found", false):
		out.append("Fishing bank: found (quality %d %%)" % roundi(bank * 100.0))
	elif bank > 0.0:
		out.append("Fishing bank: not found yet (the boats are searching, %d trips)" % int(o.get("boat_trips", 0)))
	else:
		out.append("Fishing bank: none within reach")
	if skrei > 0.0:
		out.append("Skrei (spawning cod): %s (quality %d %%)" % ["in season now" if o.get("skrei_season", false) else "February–April", roundi(skrei * 100.0)])
	out.append("Catch per trip: %d fish" % int(o.get("boat_catch", 1)))
	return out


## M35: hestene i «Bygda»
static func horse_text(o: Dictionary) -> String:
	var bonus := float(o.get("horse_bonus", 0.0))
	if bonus <= 0.0:
		return "Horses: none (horses in a stable make sowing and reaping faster)"
	return "Horses: sowing and reaping go %d %% faster" % roundi(bonus * 100.0)


## M61: vognene og kløvsalene i «Bygda»
static func vehicle_text(o: Dictionary) -> String:
	var carts := int(o.get("carts", 0))
	var packs := int(o.get("pack_saddles", 0))
	var sled := ""   # M73: på snø trekker hestene slede, og vognene blir stående
	if float(o.get("horse_speed", 1.0)) <= 0.0:
		sled = ". The snow is too deep for the horses"
	elif o.get("sled", false):
		sled = ". On the snow the horses pull sleds"
	if carts + packs == 0:
		return "Carts and pack saddles: none (with a horse they carry far more in one trip)" + sled
	return "Carts: %d (%d in use), pack saddles: %d (%d in use)" % [carts, int(o.get("carts_used", 0)), packs, int(o.get("pack_used", 0))] + sled


static func road_text(o: Dictionary) -> String:
	var s := "Roads: %d tiles" % int(o.get("roads", 0))
	if int(o.get("road_plan", 0)) > 0:
		s += ", %d more planned" % int(o["road_plan"])
	return s


## M42: vinduer og ildsted i huset
static func home_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	if b.get("windows", false):
		out.append("Windows: glass (bright, 15 % less firewood)")
	else:
		out.append("Windows: shutters only – glass %d/%d (bought from the merchant)" % [int(b.get("glass", 0)), int(b.get("glass_need", 0))])
	out.append("Hearth: stove (30 % less firewood, no smoke)" if b.get("stove", false)
		else "Hearth: open fireplace – smoke in the house (a stove is bought from the merchant)")
	if b.get("store_food", false):   # M45: jordkjeller
		out.append("Root cellar: %d of %d (food, half the grain spoilage)" % [int(b.get("used", 0)), int(b.get("capacity", 0))])
	if b.get("warm_animals", false):   # v0.70
		out.append("Joined to the cowshed: the warmth of the animals saves 15 % firewood")
	elif not b.get("joined", []).is_empty():
		out.append("Joined to the cowshed (no animals now)")
	return out


## M42: glass, ovn og slåmaskin i «Bygda»
static func home_text(o: Dictionary) -> String:
	var s := "Houses with glass: %d of %d, with a stove: %d" % [int(o.get("houses_windows", 0)), int(o.get("houses_done", 0)),
		int(o.get("houses_stove", 0))]
	if int(o.get("mowers", 0)) > 0:
		s += " – mowers in use: %d" % int(o["mowers"])
	return s


## M65: redskap fra kjøpmannen og hestesko fra smia
static func equipment_text(o: Dictionary) -> String:
	var parts: Array[String] = []
	for k in [["mowers", "mowers"], ["rakes", "horse rakes"], ["ploughs", "steel ploughs"], ["shod", "shod horses"]]:
		if int(o.get(k[0], 0)) > 0:
			parts.append("%s %d" % [k[1], int(o[k[0]])])
	if o.get("thresher", false):
		parts.append("threshing machine")
	if parts.is_empty():
		return "Equipment in use: none (bought at the merchant's store; each needs a horse)"
	return "Equipment in use: " + ", ".join(parts)


## M28: «Jernverktøy: ja …» / «nei …» i «Bygda»
static func tools_text(o: Dictionary) -> String:
	if o.get("fine_tools", false):   # M65
		return "Hand tools from the smithy: yes – work goes 33 %% faster, wearing out %s tools a day" % amount_text(float(o["iron_per_day"]))
	if o.get("tools", false):
		return "Iron tools: yes – work goes 25 %% faster, wearing out %s iron a day" % amount_text(float(o["iron_per_day"]))
	return "Iron tools: no (iron in store makes work 25 % faster)"


## M30: «Klær: ja …» / «nei …» i «Bygda»
static func clothes_text(o: Dictionary) -> String:
	if o.get("clothes_on", false):
		return "Clothes: yes – people get cold 30 %% more slowly, wearing out %s clothes per cold day" % amount_text(float(o["clothes_per_day"]))
	return "Clothes: no (clothes in store make people get cold 30 % more slowly)"


## Kvernhus (M26), sagbruk (M27) og blesterovn (M28) i byggpanelet: kraften og farten, varen inne og det ferdige i stakken
static func mill_lines(b: Dictionary) -> Array[String]:
	var in_key: String = b.get("mill_in", "korn")
	var out_key: String = b.get("mill_out", "mel")
	var out: Array[String] = []
	if b.get("mill_water", true):
		var verb := "sawing" if out_key == "bord" else "milling"
		out.append("Water power: %.2f (%s at %d %% speed)%s" % [float(b["mill_power"]), verb,
			roundi(float(b["mill_speed"]) * 100.0), ", the stream is frozen" if b["mill_frozen"] else ""])
	out.append("%s inside: %d/%d" % [GOOD_NAMES.get(in_key, in_key), b["mill_in_stock"], b["mill_in_capacity"]])
	if int(b.get("mill_extra_n", 0)) > 0:   # M49: kull i blesterovnen
		var ex_key: String = b.get("mill_extra", "kull")
		out.append("%s inside: %d (%d per batch)" % [GOOD_NAMES.get(ex_key, ex_key), int(b.get("mill_extra_stock", 0)), int(b["mill_extra_n"])])
	out.append("%s in the stack: %d/%d" % [GOOD_NAMES.get(out_key, out_key), b["mill_stack"], b["mill_capacity"]])
	if b.get("kiln_unattended", false):
		out.append("Burning with nobody tending it!")
	return out


## Setra i byggpanelet (M12): kyrne er der fra buføring til heimføring (dag 61–150 vist fra 1)
static func seter_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = ["Cows: %d/%d (at the seter on days 61–150)" % [b["cows"], b["cows_capacity"]]]
	out.append("Cheese in the stack: %d/%d" % [b["cheese_stack"], b["cheese_capacity"]])
	return out


## Hesja i byggpanelet (M10): gras, tørrhet og om høyet kan tas inn (tørt og de siste tre dagene tørre)
static func rack_lines(b: Dictionary, dry_streak: int) -> Array[String]:
	var out: Array[String] = ["Grass: %d/%d" % [b["hay"], b["hay_capacity"]]]
	if b["hay"] > 0:
		out.append("Dryness: %d %%" % floori(float(b["dryness"]) * 100.0 + 0.5))
		out.append("Can be taken in: %s (%d of 3 dry days)" % ["yes" if b["ready"] else "no", mini(dry_streak, 3)])
	return out


## Tilstanden i byggpanelet (M11), for ferdige tømmerbygg
static func condition_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	if b["timber_cost"] <= 0:
		return out
	out.append("Condition: %d %% (%s)" % [floori(float(b["condition"]) * 100.0 + 0.5),
		"stone walls" if b.get("stone_walls", false) else "foundation" if b["foundation"] else "no foundation – rotting"])
	if b["repairing"]:
		out.append("Being repaired")
	return out


## Hva en byggetomt venter på, med råd (bitsettet fra Settlement::site_wait)
static func site_wait_lines(w: int) -> Array[String]:
	var out: Array[String] = []
	if w == 0:
		return out
	if w & 1:
		out.append("Waiting for: a way here (no one can get through – build a bridge or move the site)")
	if w & 8:
		out.append("Waiting for: stone – build a quarry and put people there")
	elif w & 4:
		out.append("Waiting for: stone – none in store (put people at the quarry, and have room for stone in a store)")
	if w & 2:
		out.append("Waiting for: timber – none in store (put people at the woodcutter's camp)")
	if w & 512:
		out.append("Waiting for: planks – build a sawmill by a stream with a fall and put people there")
	elif w & 256:
		out.append("Waiting for: planks – none in store (put people at the sawmill, and have timber in store)")
	if w & 16:
		out.append("Waiting for: the goods to be carried here")
	if w & 32:
		out.append("Waiting for: trees on the site to be cleared")
	if w & 128:
		out.append("Waiting for: building work")
	if w & 64:
		out.append("No free people: everyone has a workplace, so the site only gets help when the workplaces run out of work")
	return out


## M19: «Verner mot flom innen 6 ruter» for voller, «Vernet av flomvoll» for bygg i vernet område
static func guard_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var g: String = b.get("guard", "")
	if g != "":
		out.append("Protects against %s within %d tiles" % ["floods" if g == "flom" else "slides", b["guard_reach"]])
	if b.get("guarded_flood", false):
		out.append("Protected by a flood bank")
	if b.get("guarded_avalanche", false):
		out.append("Protected by a slide wall")
	return out


## M56: linja om fløting for hogsten og lensa
static func float_line(b: Dictionary, info: Dictionary) -> String:
	var season: bool = info.get("season", false)
	var n := int(info.get("floating", 0))
	if b.get("boom", false) and b["state"] == "ferdig":
		return "Log driving: %s – %d logs in the river, %d reached the boom, %d lost this time" % [
			"the river is running" if season else "waiting for the spring flood", n, int(info.get("arrived", 0)), int(info.get("lost", 0))]
	if b.get("float_logs", false):
		return "Log driving: %s (%d logs in the river)" % [
			"the logs go to the river" if season else "the logs go to store until the spring flood", n]
	return ""


## v0.86: «Being improved: Stone fence – stone 10/16, work 40 %»
static func refit_line(b: Dictionary, t: Dictionary) -> String:
	var names: Array[String] = []
	for opt in BuildCatalog.PLAN_OPTIONS:
		if (int(b["refit"]) & int(opt[0])) != 0:
			names.append(BuildCatalog.option_label(int(opt[0]), t))
	var parts: Array[String] = []
	var need: PackedInt32Array = b.get("refit_need", PackedInt32Array([0, 0, 0]))
	var got: PackedInt32Array = b.get("refit_got", PackedInt32Array([0, 0, 0]))
	for k in 3:
		if need[k] > 0:
			parts.append("%s %d/%d" % [["timber", "stone", "planks"][k], got[k], need[k]])
	parts.append("work %d %%" % roundi(float(b.get("refit_progress", 0.0)) * 100.0))
	return "Being improved: %s – %s" % [", ".join(names), ", ".join(parts)]


## M23: gravplassen – hvor mange graver som er brukt, og de gravlagte (nyeste først, høyst 10)
static func graveyard_lines(b: Dictionary) -> Array[String]:
	var graves: Array = b.get("graves", [])
	var out: Array[String] = ["Graves: %d/%d" % [graves.size(), b.get("graves_capacity", 0)]]
	var shown := 0
	for i in range(graves.size() - 1, -1, -1):
		var g: Dictionary = graves[i]
		out.append("  † %s, %d years, %s" % [g["name"], g["age"], g["cause"]])
		shown += 1
		if shown == 10 and i > 0:
			out.append("  … and %d more" % i)
			break
	return out


## M54: «The farm of X. Heir: Y (14 years)»
static func odel_line(b: Dictionary) -> String:
	var who := "The farm of %s" % b.get("owner_name", "?")
	if int(b.get("heir", -1)) < 0:
		return who + ". No heir in the settlement"
	return who + ". Heir: %s (%d years)" % [b["heir_name"], int(b["heir_age"])]


# ---- Året, farer og vær ----------------------------------------------------------------------------------
## M18: «Året: uår (våren 10 dager sein, frost 15 dager tidlig, avling 70 %)»
static func year_text(y: Dictionary) -> String:
	var parts: Array[String] = []
	var delay: int = int(y["sow_start"]) - 20
	if delay > 0:
		parts.append("spring %d days late" % delay)
	var fs: int = y["frost_shift"]
	if fs < 0:
		parts.append("frost %d days early" % -fs)
	elif fs > 0:
		parts.append("frost %d days late" % fs)
	if not is_equal_approx(float(y["yield"]), 1.0):
		parts.append("harvest %d %%" % roundi(float(y["yield"]) * 100.0))
	return "The year: %s%s" % [y["kind"], "" if parts.is_empty() else " (" + ", ".join(parts) + ")"]


## M17: «Flomfare 60 %, rasfare 30 %» for fare over 5 %, ellers ""
static func hazard_text(hz: Dictionary) -> String:
	var parts: Array[String] = []
	if float(hz.get("flood", 0.0)) > 0.05:
		parts.append("flood risk %d %%" % roundi(float(hz["flood"]) * 100.0))
	if float(hz.get("avalanche", 0.0)) > 0.05:
		parts.append("avalanche risk %d %%" % roundi(float(hz["avalanche"]) * 100.0))
	for pair in [["surge", "storm surge risk"], ["slide", "landslide risk"], ["rock", "rockfall risk"]]:   # M36
		if float(hz.get(pair[0], 0.0)) > 0.05:
			parts.append("%s %d %%" % [pair[1], roundi(float(hz[pair[0]]) * 100.0)])
	if parts.is_empty():
		return ""
	var s := ", ".join(parts)
	return s.left(1).to_upper() + s.substr(1)


## «Rain   Forecast: 40 %, 35 %, 30 %» eller «Dry (3 days)   Forecast: …» (M10)
static func weather_text(wx: Dictionary) -> String:
	var w: String = wx["weather"]
	var now := w.capitalize()
	if w == "dry":
		now += " (%d %s)" % [wx["dry_streak"], "day" if wx["dry_streak"] == 1 else "days"]
	elif float(wx.get("precip_mm", 0.0)) >= 0.5:   # M73
		now += ", %d mm" % roundi(wx["precip_mm"])
		if float(wx.get("new_snow_cm", 0.0)) >= 0.5:
			now += " (+%d cm)" % roundi(wx["new_snow_cm"])
	var pct: Array[String] = []
	for c in wx["rain_chance"]:
		pct.append("%d %%" % roundi(float(c) * 100.0))
	now += ", %+.0f °C" % float(wx.get("temperature", 0.0))   # v0.56
	var snow := float(wx.get("snow_cm", 0.0))
	if snow >= 1.0:
		now += ", snow depth %d cm" % roundi(snow)
	if wx.get("ice", false):   # M57: vintervei
		now += ", ice unsafe" if wx.get("ice_unsafe", false) else ", safe ice"
	if wx.get("sled", false):
		now += ", sled"
	var horse := float(wx.get("horse_speed", 1.0))   # M73
	if horse <= 0.0:
		now += ", too deep for horses"
	elif horse < 0.995:
		now += ", horses at %d %% speed" % roundi(horse * 100.0)
	return "%s   Forecast: %s" % [now, ", ".join(pct)]


## v0.96: dager med full vinterkulde som er igjen (dag 180–209 halv kulde, 210–364 full, ellers ingen)
static func winter_days_left(day: int) -> float:
	if day >= 210:
		return 365.0 - day
	if day >= 180:
		return (210.0 - day) * 0.5 + 155.0
	return 170.0


## v0.96: forvarsel – veden for resten av vinteren (fra dag 120) og maten til neste skurd (rundt dag 140)
static func season_warnings(day: int, food_days: float, firewood_days: float) -> Array[String]:
	var out: Array[String] = []
	if day >= 120 and firewood_days >= 0.0:
		var need := winter_days_left(day)
		if firewood_days < need:
			out.append("Firewood lasts %d of about %d winter days – fell more timber and chop more firewood" % [floori(firewood_days), ceili(need)])
	if food_days >= 0.0:
		var to_harvest := 140 - day if day < 140 else 365 - day + 140
		if day >= 150 and food_days < to_harvest * 0.9:
			out.append("Food lasts %d days – about %d until the next harvest" % [floori(food_days), to_harvest])
	return out


## M52: «Predators: wolf high, bear low – protection 30 %»
static func pressure_word(v: float) -> String:
	return "none" if v < 0.02 else ("low" if v < 0.15 else ("some" if v < 0.35 else "high"))


# ---- Personvinduet ---------------------------------------------------------------------------------------
## Humøret i personpanelet (M15): godt fra 80 %, trist under 30 %, ellers nøytralt; grunnene på egen linje
static func mood_lines(p: Dictionary) -> Array[String]:
	var pct := roundi(float(p["mood"]) * 100.0)
	var word := "good" if pct >= 80 else ("sad" if pct < 30 else "neutral")
	var out: Array[String] = ["Mood: %d %% (%s)" % [pct, word]]
	var reasons: Array = Array(p["mood_reasons"])
	if reasons.size() > 0:
		out.append("  " + ", ".join(reasons))
	# M16: husstanden flytter etter en periode med trist snitthumør
	if int(p.get("leave_in_days", -1)) >= 0:
		out.append("The household is unhappy: moving away in %d days" % p["leave_in_days"])
	return out


## M16: «†» for døde, «(flyttet)» for utflyttede
static func gone_mark(ref: Dictionary) -> String:
	if not ref["dead"]:
		return ""
	if not ref.get("moved", false):
		return " †"
	return " (moved to %s)" % ref["moved_to"] if ref.get("moved_to", "") != "" else " (moved away)"   # M72


## M75: venner og uvenner med grunnen ("" = ingen)
static func bonds_text(p: Dictionary) -> String:
	var out := ""
	for row in [["friends", "Friends"], ["foes", "At odds with"]]:
		var names: Array = []
		for b in p.get(row[0], []):
			names.append("%s (%s)" % [b["name"], b["why"]])
		if not names.is_empty():
			out += "%s: %s\n" % [row[1], ", ".join(names)]
	return out


static func skills_text(sk: PackedInt32Array) -> String:
	var parts: Array[String] = []
	for k in mini(sk.size(), SKILL_NAMES.size()):
		var lvl := sk[k]
		parts.append("%s %d" % [SKILL_NAMES[k], lvl])
	return "Skills: " + ", ".join(parts.slice(0, 3)) + "\n        " + ", ".join(parts.slice(3))


## M51: «Sick: pneumonia (day 4 of about 9)»
static func sick_line(p: Dictionary) -> String:
	var t := "Sick: %s (day %d of about %d)" % [p["sick"], p["sick_day"], p["sick_days"]]
	if p.get("healer_near", false):
		t += " – the herb hut helps"
	return t


## M73: «Ordered: 2 – the drover is here in about 9 days, and is paid in grain when he arrives»
static func drover_text(n: int, d: Dictionary) -> String:
	var days := maxi(1, int(d.get("days", 1)))
	var when := "about %d day%s" % [days, "" if days == 1 else "s"]
	if d.has("pos"):
		return "Ordered: %d – the drover is on his way through the valley, %s left" % [n, when]
	return "Ordered: %d – the drover is here in %s, and is paid in grain when he arrives" % [n, when]
