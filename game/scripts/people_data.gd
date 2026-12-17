class_name PeopleData
## Leser navn, egenskaper, gener, byggtyper og varer fra game/data/ og setter dem sammen til den Dictionary-en
## SotsSettlement.start() tar imot.


static func _read(path: String) -> Variant:
	var text := FileAccess.get_file_as_string(path)
	var parsed = JSON.parse_string(text)
	if parsed == null:
		push_error("PeopleData: could not read %s" % path)
	return parsed


static func load_all() -> Dictionary:
	var names: Dictionary = _read("res://data/names.json")
	var male: Array = []
	for m in names["male"]:
		male.append({"name": m["name"], "genitive": m.get("genitive", "")})
	var traits: Array = _read("res://data/traits.json")
	var genes: Array = []
	for g in _read("res://data/genes.json"):
		# M32: egenskap, dominans, frekvenser og utseende (før M32 ble «trait» ikke sendt videre)
		genes.append({"id": g["id"], "name": g["name"], "alleles": PackedStringArray(g["alleles"]),
			"trait": g.get("trait", ""), "dominance": g.get("dominance", "recessiv"),
			"freq": g.get("freq", []), "region_freq": g.get("region_freq", {}),
			"phenotypes": PackedStringArray(g.get("phenotypes", []))})
	return {
		"male": male,
		"female": PackedStringArray(names["female"]),
		"traits": traits,
		"genes": genes,
		"looks": _read("res://data/looks.json"),   # M58: utseendegener
		"buildings": _read("res://data/buildings.json"),
		"goods": _read("res://data/goods.json"),
		"goals": Scenarios.all_goals(),   # M46
		"farms": names.get("farms", {}),   # M50: gårdsnavn etter terrenget
		"farm_prefixes": PackedStringArray(names.get("farm_prefixes", [])),
	}
