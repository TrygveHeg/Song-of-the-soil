class_name RoadsOut
extends RefCounted
## M73: landeveiene bygdene bygger på kontinentet. Hver bygd bygger sine kilometer i kjernen; her legges de på kartet, og
## lenkene til tettstedene regnes om for alle bygdene. sites: [{settlement, cell}], spillerens bygder og de andre.

const DAY_TICKS := 66
const HEADMAN_CREW := 2   # laget styreren sender ut
const WAIT := {2: "waiting for the summer half of the year", 4: "waiting for more food in store", 8: "waiting for timber for a bridge"}


## Kalles omtrent hver dag. true når kartet har fått ny vei
static func update(world: SotsWorld, sites: Array) -> bool:
	var built := PackedInt32Array()
	for e in sites:
		built.append_array(e["settlement"].take_built_road())
	if not built.is_empty():
		world.add_road(built)
		refresh(world, sites)
	for e in sites:   # styreren har ferdig vei i dalen og vil videre
		var s: SotsSettlement = e["settlement"]
		var town: int = s.wants_road_out()
		if town >= 0:
			s.order_road_out(world, e["cell"].x, e["cell"].y, town, HEADMAN_CREW)
	return not built.is_empty()


static func refresh(world: SotsWorld, sites: Array) -> void:
	OtherVillages.parallel(sites.size(), func(i: int): sites[i]["settlement"].update_links(world, sites[i]["cell"].x, sites[i]["cell"].y))


## «5 km of road are missing: about 220 days of work and 10 timber for bridges.»
static func gap_text(gap: Dictionary, crew: int) -> String:
	if int(gap.get("km", 0)) == 0:
		return "There is a road all the way."
	var s := "%d km of road %s missing: about %d days of work" % [gap["km"], "is" if int(gap["km"]) == 1 else "are", roundi(gap["days"])]
	if int(gap["timber"]) > 0:
		s += " and %d timber for bridges" % gap["timber"]
	return s + ". %d people need about %d days. They work from day 60 to day 210, and eat from the stores." % [crew, ceili(float(gap["days"]) / crew)]


## Hvordan det går med veien bygda bygger, "" uten
static func status_text(o: Dictionary) -> String:
	if o.is_empty():
		return ""
	var s := "The road to %s: %d km built, %d km left (about %d days of work)." % [o["name"], o["built"], o["left"], roundi(o["days_left"])]
	if int(o["crew"]) == 0:
		return s + " The work is stopped."
	s += " %d of %d people are out." % [o["out"], o["crew"]]
	var why: Array[String] = []
	for k in WAIT:
		if int(o["wait"]) & k:
			why.append(WAIT[k])
	return s if why.is_empty() else s + " They are " + " and ".join(why) + "."
