extends SceneTree
## Varene i visningen: hver vare i goods.json har navn, bilde og en plass i ressurslinja (eller står i NOT_SHOWN), headless.
## Listene i simuleringen (skip, frakt, handel mellom bygder) sjekkes av test_goods_lists i kjernetestene.
## Kjør: godot --headless --path game --script res://tests/goods_test.gd

## Varer ressurslinja med vilje ikke viser: gras lagres aldri, resten kjøpes enkeltvis og står i handelsvinduet
const NOT_SHOWN := ["gras", "glass", "ovn", "slamaskin", "hund", "hesterive", "stalplog", "treskeverk"]


func _initialize() -> void:
	var goods: Array = JSON.parse_string(FileAccess.get_file_as_string("res://data/goods.json"))
	var ids := goods.map(func(g): return g["id"])
	var bad := []
	if ids != BuildingsLayer.GOOD_KEYS:
		bad.append("GOOD_KEYS har ikke samme varer og rekkefølge som goods.json")
	if BuildingsLayer.GOOD_ITEMS.size() != ids.size():
		bad.append("GOOD_ITEMS har %d bilder til %d varer" % [BuildingsLayer.GOOD_ITEMS.size(), ids.size()])
	var shown := ResourceBar.ENTRIES.map(func(e): return e[0])
	for id in ids:
		if not InfoText.GOOD_NAMES.has(id):
			bad.append(id + " mangler i InfoText.GOOD_NAMES")
		if (id in shown) == (id in NOT_SHOWN):
			bad.append(id + " må stå i enten ResourceBar.ENTRIES eller NOT_SHOWN")
	for line in bad:
		printerr("VARE: ", line)
	print("VARETEST ", "OK" if bad.is_empty() else "IKKE BESTÅTT")
	quit(0 if bad.is_empty() else 1)
