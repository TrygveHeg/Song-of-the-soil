class_name BuildingsLayer
extends Node2D
## Tegner bygg, byggetomter, lagerstabler og stokker på bakken (M4). 1 enhet = 1 rute.
## M5: åker med en farge per rute (brakk, sådd → grønn etter vekst, moden), vedskjul med vedstabel,
## røyk fra oppvarmede hus, og tre varer i lageret.
## M8: stein i lageret, steinbrudd (grop med blokker og stakk), kornlåve og stabbur, stein levert på tomta.
## M9: slåtteng, fjøs med høy, ost og kyr, løse kyr ved startlageret.
## M10: hesjer (staur med gras, gulere jo tørrere) og vær: blått regnslør eller snøprikker over dalen.
## M11: grå steinkant rundt bygg med grunnmur; slitte bygg (under 50 %) mørkere med brune råteflekker.
## M12: setra – lite hus med torvtak og skigard rundt, kyrne inne i gjerdet og oststakken foran.
## M13: bro – tømmerplanker på tvers og mørke rekkverk langs langsidene.
## M14: fiskebu – lite hus med skifertak og en tørkehjell med fisk ved siden av.
## M23: gravplass – steingard rundt, en haug med trekors per grav; lik i hvitt liksvøp (brunt og grønt når de råtner),
## og liket den som bærer det holder.
## Få bygg, så alt tegnes med _draw; refresh() kalles noen ganger i sekundet fra dalvisningen.

const WALL := Color(0.42, 0.29, 0.18)
const WALL_DARK := Color(0.30, 0.20, 0.12)
const PAINTED := Color(0.86, 0.84, 0.78)   # M42: hvitmalt våningshus
const GALLERY := Color(0.55, 0.40, 0.24)   # M45: svalgang av bord
const TOWER_ROOF := Color(0.30, 0.30, 0.33)   # M45: kirketårnets tak
const ROSE := [Color(0.75, 0.18, 0.14), Color(0.20, 0.35, 0.65), Color(0.90, 0.75, 0.25)]   # M45: rosemaling
const TURF := Color(0.36, 0.46, 0.22)
const RIDGE := Color(0.24, 0.32, 0.14)
const SHINGLE := Color(0.33, 0.27, 0.22)
const LOG := Color(0.58, 0.40, 0.21)
const LOG_END := Color(0.78, 0.62, 0.40)
const PLANK := Color(0.86, 0.72, 0.48)   # M27: bord
const FENCE := Color(0.50, 0.40, 0.27)
const STONE_FENCE := Color(0.55, 0.55, 0.52)   # M45: steingjerde
const OPT_ROOF := BuildCatalog.OPT_ROOF   # M45: valgbitene (build_catalog.gd)
const OPT_FENCE := BuildCatalog.OPT_FENCE
const OPT_GALLERY := BuildCatalog.OPT_GALLERY
const OPT_DECOR := BuildCatalog.OPT_DECOR
const OPT_TAR := BuildCatalog.OPT_TAR
const OPT_UPGRADE := BuildCatalog.OPT_UPGRADE
const FLOOR := Color(0.44, 0.33, 0.22)   # v1.14.2: bordgolvet i lagrene
const FLOOR_GAP := Color(0.24, 0.17, 0.11, 0.8)
const SITE := Color(0.95, 0.88, 0.60, 0.95)
const WORK := Color(0.85, 0.85, 0.85)
const FOUNDATION := Color(0.55, 0.55, 0.52)   # M11
const ROT := Color(0.33, 0.22, 0.10, 0.85)
const SELECT := Color(1.0, 0.9, 0.3)
const BLOCKED := Color(0.9, 0.2, 0.15)
const FALLOW := Color(0.45, 0.33, 0.20)
const SOWN := Color(0.32, 0.27, 0.16)
const GREEN := Color(0.33, 0.55, 0.20)
const RIPE := Color(0.86, 0.73, 0.30)
const FIREWOOD := Color(0.70, 0.50, 0.30)
const GRAIN := Color(0.90, 0.78, 0.35)
const SMOKE := Color(0.75, 0.75, 0.75, 0.7)
const FIRE_OUTER := Color(0.95, 0.42, 0.08, 0.9)   # M47
const FIRE_INNER := Color(1.0, 0.85, 0.3, 0.95)
const STONE := Color(0.62, 0.62, 0.60)
const STONE_DARK := Color(0.40, 0.40, 0.39)
const PIT := Color(0.33, 0.31, 0.29)
const BOG_PIT := Color(0.30, 0.22, 0.14)   # M28: malmgrop
const RUST := Color(0.52, 0.27, 0.13)
const ANTLER := Color(0.85, 0.78, 0.62)   # M29
const BARN_ROOF := Color(0.48, 0.30, 0.20)
const BYRE_WALL := Color(0.55, 0.16, 0.12)       # M9: fjøs (rødmalt)
const BYRE_ROOF := Color(0.30, 0.24, 0.20)
const MEADOW := Color(0.42, 0.58, 0.26)
const MEADOW_RIPE := Color(0.55, 0.68, 0.30)
const MEADOW_CUT := Color(0.62, 0.66, 0.40)
const HAY := Color(0.72, 0.74, 0.38)
const CHEESE := Color(0.95, 0.85, 0.45)
const COW := Color(0.40, 0.25, 0.15)
const COW_SPOT := Color(0.92, 0.90, 0.85)
const RACK_POLE := Color(0.38, 0.27, 0.16)
const RAIN_VEIL := Color(0.45, 0.55, 0.80, 0.12)
const SNOW := Color(1.0, 1.0, 1.0, 0.75)
const FISH := Color(0.70, 0.72, 0.75)   # M14: tørrfisk på hjellen
const SHROUD := Color(0.90, 0.88, 0.80)
const SHROUD_ROT := Color(0.72, 0.66, 0.42)
const FLY := Color(0.08, 0.08, 0.06)

## Grafikk 3: tak fra Blender (tools/blender/build_roofs.py); [møne øst–vest, møne nord–sør]. Et bilde er 256 px og
## dekker 4 ruter langs mønet (64 px per rute) og hele takdybden.
const ROOFS := {
	"torv": [preload("res://assets/roofs/torv_ew.png"), preload("res://assets/roofs/torv_ns.png")],
	"spon": [preload("res://assets/roofs/spon_ew.png"), preload("res://assets/roofs/spon_ns.png")],
	"skifer": [preload("res://assets/roofs/skifer_ew.png"), preload("res://assets/roofs/skifer_ns.png")],
}
const ROOF_SHADOW := Color(0, 0, 0, 0.28)
## Grafikk 4: varer og kyr (tools/blender/build_items.py), 64 px = én rute; kolonne = vare, rad = mengde ¼–full
## (for kua fargevariant). Åker og eng (tools/blender/build_fields.py): 256 px = 4×4 ruter, sømløse.
const ITEMS := preload("res://assets/items_atlas.png")
enum Item { TIMBER, FIREWOOD, GRAIN, STONE, HAY, CHEESE, FISH, COW, FLOUR, PLANKS, ORE, IRON, MEAT, FLAX, CLOTHES, WOOL, SHEEP,
	HIDE, GOAT, PIG, HORSE,   # M35: skinn og tre nye dyr (kolonne 17–20)
	GLASS, STOVE, MOWER,       # M42: kjøpte varer (kolonne 21–23)
	POTATO,                    # M45: poteter (kolonne 24)
	STOCKFISH,                 # M48: tørrfisk (kolonne 25)
	CHARCOAL, TAR,             # M49: kull og tjære (kolonne 26–27)
	DOG,                       # M52: gjeterhund (kolonne 28)
	CART, PACK_SADDLE,         # M61: vogn og kløvsal (kolonne 29–30)
	HORSE_RAKE, PLOUGH, THRESHER, HAND_TOOLS, HORSESHOES }   # M65 (kolonne 31–35)
# Varen (sots::Good) → atlaskolonnen
const GOOD_ITEMS := [Item.TIMBER, Item.FIREWOOD, Item.GRAIN, Item.STONE, Item.HAY, Item.CHEESE, Item.HAY, Item.FISH, Item.FLOUR, Item.PLANKS,
	Item.ORE, Item.IRON, Item.MEAT, Item.FLAX, Item.CLOTHES, Item.WOOL, Item.HIDE, Item.GLASS, Item.STOVE, Item.MOWER, Item.POTATO,
	Item.STOCKFISH, Item.CHARCOAL, Item.TAR, Item.DOG, Item.CART, Item.PACK_SADDLE,
	Item.HORSE_RAKE, Item.PLOUGH, Item.THRESHER, Item.HAND_TOOLS, Item.HORSESHOES]
## Varenøklene i samme rekkefølge (kGoodKeys i extension)
const GOOD_KEYS := ["tommer", "ved", "korn", "stein", "hoy", "ost", "gras", "fisk", "mel", "bord", "myrmalm", "jern", "kjott", "lin", "klaer",
	"ull", "skinn", "glass", "ovn", "slamaskin", "poteter", "torrfisk", "kull", "tjaere", "hund", "vogn", "klovsal", "hesterive", "stalplog",
	"treskeverk", "redskap", "hestesko"]
const BIG_GOODS := ["ovn", "slamaskin", "vogn", "hesterive", "stalplog", "treskeverk"]
# Grafikk 5: lange bygg som sømløse striper (tools/blender/build_structures.py), 64 px per rute, 4 ruter langs lengden.
# <navn>_ns: (bredde + 1) ruter bred, stripa til venstre; <navn>_ew: (bredde + 1) ruter høy, stripa øverst.
const STRUCT_DIR := "res://assets/structures/"
const GRAVES := preload("res://assets/graves.png")   # 4 celler: fersk, trekors, bautastein, jernkors
var _strips := {}
const FIELD_TEX := {
	"brakk": preload("res://assets/fields/brakk.png"), "sadd": preload("res://assets/fields/sadd.png"),
	"gronn": preload("res://assets/fields/gronn.png"), "moden": preload("res://assets/fields/moden.png"),
	"eng": preload("res://assets/ground/00_eng.png"), "eng_moden": preload("res://assets/fields/eng_moden.png"),
	"eng_slatt": preload("res://assets/fields/eng_slatt.png"),
}

var selected := -1
var _stone := false   # M25: bygget som tegnes, har steinvegger (skifertak, grå vegger)
var _swap_roof := false   # M45: det andre taket enn typens vanlige (torv ↔ spon)
var _parts: Array = []   # v0.68: takdelene (Rect2) for hus i L- og T-form; tom = hele bygget
var _mask_b: Dictionary = {}   # v0.68: bygget som tegnes, når tomta ikke er et rektangel
var _buildings: Array = []
var _ground: Array = []
var _loose_cows := 0
var _corpses: Array = []   # M23
var _weather := "dry"
var _year := 0
var _holiday := ""                   # M55: dagens høytid ("Yule", "Midsummer" …)
var _bonfire := Vector2i(-1, -1)     # M55: bålplassen ved sankthans
var _floating: Array = []            # M56: [Vector3i(x, y, stokker)] i elva
var map_size := Vector2.ZERO   # settes av dalvisningen (for værsløret)
var _veil: Node2D
var shelters := Node2D.new()   # v1.14.2: takene over lagrene (dalvisningen legger dem over folk)


func _ready() -> void:
	texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED   # taket gjentas langs mønet
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_veil = Node2D.new()   # været tegnes over alt på kartet (også trærne, som ligger over folk)
	_veil.z_index = 1
	add_child(_veil)
	_veil.draw.connect(func(): _draw_weather(_veil))
	shelters.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	shelters.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	shelters.draw.connect(_draw_shelters)


## v0.85: byggene og tomtene som står (for omrisset over overleggene)
func lots() -> Array:
	return _buildings.filter(func(b): return b["state"] != "revet" and not b.get("merged", false))


func refresh(s: SotsSettlement) -> void:
	_buildings = s.get_buildings()
	_ground = s.get_ground_items()
	_loose_cows = s.get_loose_cows()
	_corpses = s.get_corpses()
	_weather = s.get_weather()["weather"]
	_year = int(s.get_calendar()["year"])
	_holiday = String(s.get_calendar().get("holiday", ""))
	_floating = s.get_floating()
	if _holiday == "Midsummer" and _bonfire.x < 0:
		_bonfire = s.get_holidays()["bonfire"]
	queue_redraw()
	_veil.queue_redraw()
	shelters.queue_redraw()


func _draw() -> void:
	for b in _buildings:
		if b["state"] != "revet":
			_draw_building(b)
	for b in _buildings:   # M73
		if b["state"] == "ferdig" and b.has("cargo_in"):
			_draw_cargo(b)
	_draw_joins()
	for g in _ground:
		_draw_logs(Vector2(g["x"], g["y"]), int(g["count"]))
	# Kyr og sauer tegnes av animals_layer.gd (de rusler rundt)
	for c in _corpses:
		_draw_corpse(c)
	if _holiday == "Yule":   # M55: lys i vinduene i hus med glass
		for b in _buildings:
			if b["state"] == "ferdig" and b.get("windows", false) and int(b.get("household", -1)) >= 0:
				_draw_yule_lights(b)
	if _holiday == "Midsummer" and _bonfire.x >= 0:
		_draw_bonfire(Vector2(_bonfire) + Vector2(0.5, 0.5))
	for f in _floating:   # M56: stokker som driver i elva
		_draw_floating(Vector2(f.x, f.y), f.z)


## M56: små brune stokker på skrå i elveruta (høyst fem)
func _draw_floating(t: Vector2, n: int) -> void:
	const OFF := [Vector2(0.5, 0.5), Vector2(0.25, 0.3), Vector2(0.72, 0.68), Vector2(0.3, 0.75), Vector2(0.7, 0.25)]
	for k in mini(n, 5):
		var c: Vector2 = t + OFF[k]
		var d := Vector2(0.32, 0.12 if (k % 2) == 0 else -0.12)
		draw_line(c - d, c + d, Color(0.3, 0.2, 0.11), 0.13)
		draw_line(c - d * 0.9, c + d * 0.9, Color(0.55, 0.4, 0.24), 0.07)


## M56: lensa – plankebrygge med stolper og en kjede av stokker ut i elva
func _draw_boom(r: Rect2) -> void:
	draw_rect(r.grow(-0.1), Color(0.42, 0.31, 0.19))
	for k in int(r.size.x * 3):
		var x := r.position.x + 0.1 + (k + 0.5) * (r.size.x - 0.2) / (r.size.x * 3)
		draw_line(Vector2(x, r.position.y + 0.12), Vector2(x, r.end.y - 0.12), Color(0.33, 0.24, 0.14), 0.03)
	for c in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
		draw_circle(c.lerp(r.get_center(), 0.12), 0.12, Color(0.25, 0.18, 0.1))


## M55: gult skjær i vinduene langs langveggene
func _draw_yule_lights(b: Dictionary) -> void:
	var r := Rect2(b["x"], b["y"], b["w"], b["h"])
	var n := maxi(1, int(r.size.x) - 1)
	for k in n:
		var x := r.position.x + (k + 1) * r.size.x / (n + 1)
		for y in [r.position.y, r.end.y]:
			draw_circle(Vector2(x, y), 0.32, Color(1.0, 0.8, 0.35, 0.35))
			draw_rect(Rect2(x - 0.12, y - 0.06, 0.24, 0.12), Color(1.0, 0.86, 0.45, 0.95))


## M55: sankthansbål – stabel med flammer og glød
func _draw_bonfire(p: Vector2) -> void:
	draw_circle(p, 1.4, Color(1.0, 0.55, 0.15, 0.18))
	draw_circle(p, 0.8, Color(1.0, 0.6, 0.2, 0.3))
	for k in 6:
		var a := TAU * k / 6.0
		draw_line(p + Vector2(cos(a), sin(a)) * 0.55, p - Vector2(cos(a), sin(a)) * 0.15, Color(0.35, 0.24, 0.14), 0.12)
	draw_circle(p, 0.35, Color(1.0, 0.45, 0.1))
	draw_circle(p + Vector2(0, -0.1), 0.2, Color(1.0, 0.85, 0.35))


## M10: lett blått slør når det regner, hvite prikker (fast mønster) når det snør
func _draw_weather(ci: CanvasItem) -> void:
	if map_size == Vector2.ZERO or _weather == "dry":
		return
	if _weather == "rain":
		ci.draw_rect(Rect2(Vector2.ZERO, map_size), RAIN_VEIL)
		return
	ci.draw_rect(Rect2(Vector2.ZERO, map_size), Color(1, 1, 1, 0.06))
	var step := 14.0
	for y in range(0, int(map_size.y / step)):
		for x in range(0, int(map_size.x / step)):
			var j := float((x * 7 + y * 13) % 11) / 11.0
			ci.draw_circle(Vector2((x + j) * step, (y + 1.0 - j) * step), 0.35, SNOW)


func _draw_building(b: Dictionary) -> void:
	var r := Rect2(b["x"], b["y"], b["w"], b["h"])
	_stone = b.get("stone_walls", false)
	_swap_roof = (int(b.get("options", 0)) & OPT_ROOF) != 0
	_parts = []
	_mask_b = {}
	var mask: PackedByteArray = b.get("mask", PackedByteArray())
	if not mask.is_empty():   # v0.68
		_mask_b = b
		for p in b.get("roof_parts", []):
			var pr: Rect2i = p
			_parts.append(Rect2(r.position + Vector2(pr.position), Vector2(pr.size)))
	if b["state"] == "tomt":
		_draw_site(b, r)
	else:
		if b.get("foundation", false) and b["timber_cost"] > 0:
			for p in (_parts if not _parts.is_empty() else [r]):
				draw_rect(p.grow(0.12), FOUNDATION)
		match b["type"]:
			"lager":
				_draw_store(b, r)
			"tommerhus", "vaningshus":   # M42: våningshuset har spontak og malte bordvegger
				if b["type"] == "vaningshus":
					_draw_house(r, SHINGLE, RIDGE, PAINTED)
				else:
					_draw_house(r, TURF, RIDGE)
				if b.get("burning", false):   # røyk bare når det fyres (kaldt og ved i huset)
					_draw_smoke(r)
			"aker", "linaker", "potetaker":   # M30: linåkeren tegnes som åkeren; M45 potetåkeren
				_draw_field(b, r)
			"smie":   # M45: lav smie med torvtak og røyk fra essa
				_draw_house(r, TURF, RIDGE, STONE_DARK)
				_draw_smoke(r)
			"skolestue", "tingstue":   # M45: hvitmalte fellesbygg
				_draw_house(r, SHINGLE, RIDGE, PAINTED)
			"slatteng":
				_draw_meadow(b, r)
			"fjos":
				_draw_byre(b, r)
			"sauefjos":   # M31
				_draw_fold(b, r)
			"geitefjos":   # M35: som sauefjøset, ost ved døra
				_draw_house(r, TURF, RIDGE)
				draw_item(Item.HAY, Vector2(r.end.x + 0.05, r.position.y + 0.1), int(b["hay"]), int(b["hay_capacity"]))
				draw_item(Item.CHEESE, Vector2(r.position.x + 0.1, r.end.y + 0.05), int(b["cheese_stack"]), int(b["cheese_capacity"]))
			"grisehus":   # M35: lavt hus med torvtak og en innhegning foran
				_draw_sty(b, r)
			"stall":   # M35: rødmalt stall med spontak
				_draw_house(r, SHINGLE, WALL_DARK, BYRE_WALL)
				draw_item(Item.HAY, Vector2(r.end.x + 0.05, r.position.y + 0.1), int(b["hay"]), int(b["hay_capacity"]))
			"seter":
				_draw_seter(b, r)
			"bro":
				_draw_bridge(r)
			"kai":   # M70
				_draw_quay(b, r)
			"flomvoll", "skredvoll":   # M19: jordvoll med stein / rygg av steinblokker
				_draw_wall(b["type"], r)
			"fiskebu":
				_draw_fishery(b, r)
			"naust":   # M34
				_draw_boathouse(b, r)
			"jegerbu":   # M29
				_draw_hunting_lodge(b, r)
			"vevstue":   # M30
				_draw_weaving(b, r)
			"kvernhus", "sagbruk":   # M26, M27
				_draw_mill(b, r)
			"utforskerbu":   # M22: liten bu med en stang og vimpel
				_draw_explorer(r)
			"gravplass":   # M23
				_draw_graveyard(b, r)
			"hesje":
				_draw_rack(b, r)
			"vedskjul":
				_draw_house(r, SHINGLE, WALL_DARK)
				_draw_woodpile(Vector2(r.end.x + 0.1, r.position.y), int(b["firewood"]))
			"steinbrudd":
				_draw_quarry(b, r)
			"malmgrop":   # M28
				_draw_ore_pit(b, r)
			"skjerp":   # M33: liten grop med jordhaug og en spade
				_draw_prospect(r)
			"blesterovn":
				_draw_bloomery(b, r)
			"kornlave":
				_draw_house(r, SHINGLE, WALL_DARK)
			"kolmile":   # M49
				_draw_kiln(b, r)
			"tjarebrenneri":
				_draw_tar_kiln(b, r)
			"hjell":   # M48
				_draw_fish_rack(b, r)
			"lense":   # M56
				_draw_boom(r)
			"ulvegrav":   # M52: steinsatt grav med et lokk av kvister
				draw_rect(r.grow(-0.15), STONE)
				draw_rect(r.grow(-0.4), Color(0.1, 0.08, 0.06))
				for k in 5:
					var y := r.position.y + 0.5 + k * (r.size.y - 1.0) / 4.0
					draw_line(Vector2(r.position.x + 0.4, y), Vector2(r.end.x - 0.4, y + 0.15), Color(0.45, 0.36, 0.22), 0.07)
			"gjestgiveri":   # M67: hvitmalt, med skilt og bord ute
				_draw_house(r, SHINGLE, RIDGE, PAINTED)
				var sign_at := Vector2(r.position.x + r.size.x * 0.5, r.end.y + 0.12)
				draw_line(sign_at, sign_at + Vector2(0, 0.7), WALL_DARK, 0.1)
				draw_circle(sign_at + Vector2(0, 0.75), 0.24, Color(0.85, 0.68, 0.25))
				for k in 2:
					var q := Vector2(r.position.x + r.size.x * (0.2 + 0.6 * k), r.end.y + 0.55)
					draw_rect(Rect2(q - Vector2(0.5, 0.16), Vector2(1.0, 0.32)), Color(0.5, 0.37, 0.22))
			"urtebu":   # M51: lita bu med torvtak og urter til tørk
				_draw_herb_hut(r)
			"bronn":   # M47: steinsatt brønn med vindebom
				draw_circle(r.get_center(), 0.48, STONE)
				draw_circle(r.get_center(), 0.3, Color(0.12, 0.2, 0.28))
				draw_line(r.position + Vector2(0.1, 0.5), r.position + Vector2(0.9, 0.5), WALL_DARK, 0.1)
			"stabbur":
				# Stabbur: lite hus på steinstolper
				for c in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
					draw_circle(c.lerp(r.get_center(), 0.15), 0.2, STONE)
				_draw_house(r.grow(-0.2), SHINGLE, WALL_DARK)
			_:
				_draw_house(r, SHINGLE, WALL_DARK)
		_draw_extras(b, r)
	if b["state"] == "ferdig" and b.get("condition", 1.0) < 0.5:
		_draw_worn(r, float(b["condition"]))
	if float(b.get("fire", 0.0)) > 0.0:   # M47
		_draw_fire(r, float(b["fire"]))
	if b["unreachable"]:
		draw_line(r.position, r.end, BLOCKED, 0.2)
		draw_line(Vector2(r.end.x, r.position.y), Vector2(r.position.x, r.end.y), BLOCKED, 0.2)
	if b["id"] == selected:
		draw_rect(r.grow(0.3), SELECT, false, 0.15)


const RACK_FISH_WET := Color(0.70, 0.70, 0.66)
const RACK_FISH_DRY := Color(0.52, 0.44, 0.33)

## M48: hjell – stolper og rår på langs, fisken henger i par over rårne (tettere jo mer, brunere jo tørrere)
func _draw_fish_rack(b: Dictionary, r: Rect2) -> void:
	var along := r.size.x >= r.size.y
	var n := maxi(2, int(r.size.y if along else r.size.x) + 1)   # rår
	var poles: Array[Vector2] = []
	for i in n:
		var t := (i + 0.5) / n
		var a := Vector2(r.position.x, r.position.y + t * r.size.y) if along else Vector2(r.position.x + t * r.size.x, r.position.y)
		var e := Vector2(r.end.x, a.y) if along else Vector2(a.x, r.end.y)
		draw_line(a + Vector2(0.06, 0.06), e + Vector2(0.06, 0.06), ROOF_SHADOW, 0.08)
		poles.append(a)
		poles.append(e)
	var fish := int(b.get("rack_fish", 0))
	var cap := maxi(1, int(b.get("rack_capacity", 1)))
	var dry := clampf(float(b.get("rack_dry", 0.0)) / maxf(1.0, float(b.get("rack_days", 70))), 0.0, 1.0)
	var col := RACK_FISH_WET.lerp(RACK_FISH_DRY, dry)
	var length := r.size.x if along else r.size.y
	var per := int(length * 2.0)   # fiskepar per rå
	var shown := int(ceil(float(fish) / cap * per * n))
	for k in shown:
		var row := k % n
		var j := k / n
		var t := (row + 0.5) / n
		var u := (j + 0.5) / per
		var p := Vector2(r.position.x + u * r.size.x, r.position.y + t * r.size.y) if along else Vector2(r.position.x + t * r.size.x, r.position.y + u * r.size.y)
		var off := Vector2(0, 0.2) if along else Vector2(0.2, 0)
		draw_line(p - off * 1.1, p + off * 1.1, Color(0.15, 0.12, 0.09, 0.8), 0.24)   # mørk kant
		draw_line(p - off, p + off, col, 0.17)
	for i in n:   # rårne over fisken
		draw_line(poles[i * 2], poles[i * 2 + 1], RACK_POLE, 0.07)
	for c in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
		draw_circle(c.lerp(r.get_center(), 0.05), 0.08, RACK_POLE)


## M11: slitt bygg – mørkere jo dårligere, med faste råteflekker (samme mønster hver gang)
func _draw_worn(r: Rect2, condition: float) -> void:
	draw_rect(r, Color(0, 0, 0, 0.45 * (1.0 - condition / 0.5)))
	var n := 2 + int(r.size.x * r.size.y / 4.0)
	for k in n:
		var u := fposmod(sin(k * 12.9898 + r.position.x * 78.233) * 43758.5453, 1.0)
		var v := fposmod(sin(k * 39.346 + r.position.y * 11.135) * 24634.6345, 1.0)
		draw_circle(r.position + Vector2(u, v) * r.size, 0.18, ROT)


## Hus sett ovenfra: skygge mot sørøst, en smal veggkant og taket med mønet langs den lengste siden.
## roof = TURF gir torvtak, ellers spon; bygg med steinvegger får skifer og grå vegger.
func _draw_house(r: Rect2, roof: Color, _ridge: Color, wall := WALL) -> void:
	var kind := "torv" if (roof == TURF) != _swap_roof else "spon"
	if _stone:
		kind = "skifer"
		wall = STONE_DARK
	# v0.68: et hus i L- eller T-form er to deler; fløyen (del 2) går inn under hovedtaket
	var rects: Array = _parts if _parts.size() > 1 else [r]
	var grow := [0.0, 0.0, 0.0, 0.0]   # fløyens side mot hoveddelen: venstre, topp, høyre, bunn
	if rects.size() > 1:
		var m: Rect2 = rects[0]
		var w: Rect2 = rects[1]
		if is_equal_approx(w.position.y, m.end.y): grow[1] = 0.32
		elif is_equal_approx(w.end.y, m.position.y): grow[3] = 0.32
		elif is_equal_approx(w.position.x, m.end.x): grow[0] = 0.32
		elif is_equal_approx(w.end.x, m.position.x): grow[2] = 0.32
	for p in rects:
		draw_rect(Rect2(p.position + Vector2(0.3, 0.3), p.size).grow(-0.05), ROOF_SHADOW)
	for i in rects.size():
		var p: Rect2 = rects[i]
		var g: Array = grow if i == 1 else [0.0, 0.0, 0.0, 0.0]
		draw_rect(p.grow(-0.05).grow_individual(g[0], g[1], g[2], g[3]), wall)
	for i in range(rects.size() - 1, -1, -1):   # fløyen først, hovedtaket over
		var p: Rect2 = rects[i]
		var g: Array = grow if i == 1 else [0.0, 0.0, 0.0, 0.0]
		var inner := p.grow(-0.16).grow_individual(g[0], g[1], g[2], g[3])
		var ew := inner.size.x >= inner.size.y
		var tex: Texture2D = ROOFS[kind][0 if ew else 1]
		var src := Rect2(0, 0, inner.size.x * 64.0, 256.0) if ew else Rect2(0, 0, 256.0, inner.size.y * 64.0)
		draw_texture_rect_region(tex, inner, src)


## Lager: gjerdet plass; ruter fylles i rekkefølge med tømmerstabler (10 per rute), ved (20 per rute)
## og kornsekker (100 per rute). v1.14.2: varene ligger på et bordgolv, og et skur dekker den nordre delen
## (_draw_shelters); rutene fylles fra sør, så man ser hva som ligger der
func _draw_store(b: Dictionary, r: Rect2) -> void:
	draw_rect(r, FLOOR)
	for y in range(0, int(r.size.y) * 2):   # bordene
		draw_line(Vector2(r.position.x, r.position.y + y * 0.5), Vector2(r.end.x, r.position.y + y * 0.5), FLOOR_GAP, 0.05)
	draw_rect(r.grow(-0.08), FENCE, false, 0.16)
	var place := func(i: int) -> Vector2: return Vector2(b["x"] + i % int(b["w"]), b["y"] + int(b["h"]) - 1 - i / int(b["w"]))
	var st: Dictionary = b["stock"]
	var tiles: int = b["w"] * b["h"]
	var k := 0
	var timber: int = st["tommer"]
	for i in ceili(timber / 10.0):
		if k < tiles:
			_draw_stack(place.call(k), mini(10, timber - i * 10))
		k += 1
	var wood: int = st["ved"]
	for i in ceili(wood / 20.0):
		if k < tiles:
			_draw_woodpile(place.call(k), mini(20, wood - i * 20))
		k += 1
	# Grafikk 4: korn, stein, høy, ost, fisk, mel (M26) og bord (M27), én stabel per rute (full: 100, 10, 40, 20, 20, 100, 40)
	for g in [["korn", Item.GRAIN, 100], ["stein", Item.STONE, 10], ["hoy", Item.HAY, 40], ["ost", Item.CHEESE, 20],
			["fisk", Item.FISH, 20], ["mel", Item.FLOUR, 100], ["bord", Item.PLANKS, 40], ["myrmalm", Item.ORE, 10],
			["jern", Item.IRON, 20], ["kjott", Item.MEAT, 20], ["lin", Item.FLAX, 50], ["klaer", Item.CLOTHES, 20], ["ull", Item.WOOL, 30],
			["skinn", Item.HIDE, 30], ["glass", Item.GLASS, 20], ["ovn", Item.STOVE, 2], ["slamaskin", Item.MOWER, 1],
			["poteter", Item.POTATO, 50], ["torrfisk", Item.STOCKFISH, 30],
			["kull", Item.CHARCOAL, 30], ["tjaere", Item.TAR, 10], ["hund", Item.DOG, 3],
			["vogn", Item.CART, 1], ["klovsal", Item.PACK_SADDLE, 4],
			["hesterive", Item.HORSE_RAKE, 1], ["stalplog", Item.PLOUGH, 1], ["treskeverk", Item.THRESHER, 1],
			["redskap", Item.HAND_TOOLS, 10], ["hestesko", Item.HORSESHOES, 10]]:
		var n: int = st.get(g[0], 0)
		var full: int = g[2]
		for i in ceili(n / float(full)):
			if k < tiles:
				draw_item(g[1], place.call(k), mini(full, n - i * full), full)
			k += 1


## v1.14.2: skurtaket over et lager: den nordre halvdelen, eller nesten hele når det er bygd ut («Full roof»)
static func shelter_rect(b: Dictionary) -> Rect2:
	var h := float(b["h"])
	var deep := h - 0.6 if (int(b.get("options", 0)) & OPT_UPGRADE) != 0 else ceilf(h * 0.5)
	return Rect2(b["x"] - 0.15, b["y"] - 0.15, b["w"] + 0.3, deep + 0.15)


func _draw_shelters() -> void:
	for b in _buildings:
		if b["type"] != "lager" or b["state"] != "ferdig" or b.get("merged", false):
			continue
		var r := shelter_rect(b)
		shelters.draw_rect(Rect2(r.position + Vector2(0.3, 0.3), r.size), ROOF_SHADOW)
		for i in 1 + int(ceilf(r.size.x / 3.0)):   # stolpene langs den åpne siden
			shelters.draw_circle(Vector2(lerpf(r.position.x + 0.25, r.end.x - 0.25, i / ceilf(r.size.x / 3.0)), r.end.y + 0.08), 0.16, WALL_DARK)
		shelters.draw_rect(r, WALL_DARK)
		var inner := r.grow(-0.1)
		shelters.draw_texture_rect_region(ROOFS["spon"][0], inner, Rect2(0, 0, inner.size.x * 64.0, 256.0))
		if b.get("condition", 1.0) < 0.5:
			shelters.draw_rect(r, Color(0, 0, 0, 0.45 * (1.0 - float(b["condition"]) / 0.5)))


## Steinbrudd: grå grop med blokker, stakken med brutt stein i hjørnet
func _draw_quarry(b: Dictionary, r: Rect2) -> void:
	draw_rect(r.grow(-0.05), PIT)
	draw_rect(r.grow(-0.05), STONE_DARK, false, 0.15)
	for p in [Vector2(0.8, 0.9), Vector2(1.9, 0.7), Vector2(1.3, 1.9), Vector2(2.2, 2.1)]:
		draw_circle(r.position + p, 0.32, STONE_DARK)
		draw_circle(r.position + p - Vector2(0.06, 0.06), 0.24, STONE)
	_draw_stones(Vector2(r.end.x + 0.05, r.end.y - 1.0), mini(10, int(b["stone_stack"])))


## M28: malmgrop – brun grop i myra med rustne klumper, myrmalmen i stakken ved siden av
func _draw_ore_pit(b: Dictionary, r: Rect2) -> void:
	draw_rect(r.grow(-0.1), BOG_PIT)
	draw_rect(r.grow(-0.1), WALL_DARK, false, 0.12)
	for p in [Vector2(0.6, 0.7), Vector2(1.4, 0.6), Vector2(1.0, 1.4)]:
		draw_circle(r.position + p, 0.22, RUST)
	draw_item(Item.ORE, Vector2(r.end.x + 0.05, r.end.y - 1.0), int(b["stone_stack"]), maxi(1, int(b.get("quarry_capacity", 20))))


## M33: skjerp – en grop med jordhaugen ved siden av
func _draw_prospect(r: Rect2) -> void:
	var c := r.get_center()
	draw_circle(c + Vector2(0.25, 0.2), 0.42, Color(0.55, 0.42, 0.28))
	draw_circle(c + Vector2(-0.1, -0.05), 0.36, Color(0.22, 0.17, 0.12))
	draw_circle(c + Vector2(-0.12, -0.08), 0.22, Color(0.12, 0.09, 0.07))
	draw_line(c + Vector2(0.35, -0.45), c + Vector2(0.05, 0.15), RACK_POLE, 0.07)


## M28: blesterovn – lite hus med en rund steinovn ved siden av, røyk når det er malm i ovnen, jern i stakken
func _draw_bloomery(b: Dictionary, r: Rect2) -> void:
	_draw_house(Rect2(r.position, Vector2(r.size.x, r.size.y * 0.6)), SHINGLE, WALL_DARK)
	var c := Vector2(r.get_center().x, r.end.y - 0.45)
	draw_circle(c + Vector2(0.08, 0.08), 0.5, ROOF_SHADOW)
	draw_circle(c, 0.48, STONE_DARK)
	draw_circle(c, 0.3, STONE)
	var hot: bool = int(b.get("mill_in_stock", 0)) > 0 and not (b.get("workers", []) as Array).is_empty()
	draw_circle(c, 0.16, Color(0.95, 0.45, 0.1) if hot else PIT)
	if hot:
		_draw_smoke(Rect2(c - Vector2(0.9, 0.0), Vector2(1, 1)))
	draw_item(Item.IRON, Vector2(r.end.x + 0.05, r.end.y - 1.0), int(b.get("mill_stack", 0)), maxi(1, int(b.get("mill_capacity", 20))))


const KILN_EARTH := Color(0.27, 0.22, 0.16)
const KILN_TURF := Color(0.33, 0.38, 0.2)

## M49: kolmile – en rund haug dekket med torv og jord; ryker når den brenner, rødt glimt når ingen passer den
## M51: urtebua – lita torvtekt bu med urtebunter som henger til tørk og et lite urtebed
func _draw_herb_hut(r: Rect2) -> void:
	var hut := Rect2(r.position + Vector2(0.15, 0.1), Vector2(r.size.x * 0.62, r.size.y * 0.7))
	_draw_house(hut, TURF, WALL_DARK)
	var bed := Rect2(Vector2(hut.end.x + 0.12, r.position.y + 0.25), Vector2(r.end.x - hut.end.x - 0.3, r.size.y - 0.5))
	draw_rect(bed, Color(0.32, 0.22, 0.14))
	for k in 6:
		var q := bed.position + Vector2(bed.size.x * (0.25 + 0.5 * (k % 2)), bed.size.y * (0.12 + 0.16 * (k / 2)))
		draw_circle(q, 0.11, Color(0.42, 0.6, 0.3) if k % 3 else Color(0.62, 0.5, 0.75))
	for k in 4:   # bunter under takskjegget
		var q := Vector2(hut.position.x + hut.size.x * (0.15 + 0.23 * k), hut.end.y + 0.12)
		draw_line(q, q + Vector2(0, 0.22), Color(0.55, 0.5, 0.3), 0.08)


func _draw_kiln(b: Dictionary, r: Rect2) -> void:
	var c := r.get_center()
	var rad := minf(r.size.x, r.size.y) * 0.42
	draw_circle(c + Vector2(0.12, 0.12), rad, ROOF_SHADOW)
	draw_circle(c, rad, KILN_EARTH)
	draw_circle(c - Vector2(0.15, 0.15), rad * 0.7, KILN_TURF)
	for i in 6:   # vedkubbene som stikker fram ved foten
		var a := i * TAU / 6.0 + 0.3
		draw_line(c + Vector2(cos(a), sin(a)) * rad * 0.85, c + Vector2(cos(a), sin(a)) * rad * 1.05, WALL_DARK, 0.1)
	var burning: bool = int(b.get("mill_in_stock", 0)) >= 6
	if burning:
		_draw_smoke(Rect2(c - Vector2(0.5, 0.9), Vector2(1, 1)))
	if b.get("kiln_unattended", false):
		draw_circle(c, 0.18, Color(0.95, 0.35, 0.08))
	draw_item(Item.CHARCOAL, Vector2(r.end.x + 0.05, r.end.y - 1.0), int(b.get("mill_stack", 0)), maxi(1, int(b.get("mill_capacity", 24))))


## M49: tjærebrenneri – en trakt (tjæredal) av stein i skråningen, med tønner ved siden av
func _draw_tar_kiln(b: Dictionary, r: Rect2) -> void:
	var c := r.get_center() - Vector2(0.3, 0.0)
	var rad := minf(r.size.x, r.size.y) * 0.36
	draw_circle(c + Vector2(0.1, 0.1), rad, ROOF_SHADOW)
	draw_circle(c, rad, STONE_DARK)
	draw_circle(c, rad * 0.72, Color(0.14, 0.1, 0.07))
	if int(b.get("mill_in_stock", 0)) >= 5:
		_draw_smoke(Rect2(c - Vector2(0.5, 0.9), Vector2(1, 1)))
	draw_line(c + Vector2(rad * 0.7, 0.2), Vector2(r.end.x - 0.35, r.end.y - 0.5), PIT, 0.12)   # renna
	draw_item(Item.TAR, Vector2(r.end.x - 0.95, r.end.y - 1.0), int(b.get("mill_stack", 0)), maxi(1, int(b.get("mill_capacity", 10))))


## Steinhaug: opptil ti små steiner i en rute
func _draw_stones(p: Vector2, n: int) -> void:
	draw_item(Item.STONE, p, n, 10)


## Åker: en farge per rute, gjerde rundt, kornstakk i hjørnet
func _draw_field(b: Dictionary, r: Rect2) -> void:
	var field: PackedByteArray = b["field"]
	var growth: PackedFloat32Array = b["growth"]
	var w: int = b["w"]
	var flax: bool = b.get("field_crop", "korn") == "lin"
	var potato: bool = b.get("field_crop", "korn") == "poteter"   # M45: grønt riskapp, ikke gult korn"
	for k in field.size():
		var x: int = b["x"] + k % w
		var y: int = b["y"] + k / w
		if field[k] == 3:   # v0.68: utenfor tomta
			continue
		if field[k] == 1:   # sådd: fra spirer til grønne rader etter veksten
			_draw_field_tile(FIELD_TEX["sadd"], x, y)
			_draw_field_tile(FIELD_TEX["gronn"], x, y, clampf(growth[k], 0.0, 1.0))
			if flax:   # M30: linen blomstrer blått før den modnes
				_draw_flax_bloom(x, y, smoothstep(0.45, 0.85, growth[k]))
		elif field[k] == 2 and potato:
			_draw_field_tile(FIELD_TEX["sadd"], x, y)
			_draw_field_tile(FIELD_TEX["gronn"], x, y)
		else:
			_draw_field_tile(FIELD_TEX["moden" if field[k] == 2 else "brakk"], x, y)
	_draw_outline(b, r, STONE_FENCE if int(b.get("options", 0)) & OPT_FENCE else FENCE, 0.2 if int(b.get("options", 0)) & OPT_FENCE else 0.12)
	var stack: String = b.get("stack_good", b.get("field_crop", "korn"))   # M74: kan være fjorårets vekst
	draw_item(Item.FLAX if stack == "lin" else Item.POTATO if stack == "poteter" else Item.GRAIN, _stack_corner(b, r), int(b["grain_stack"]), int(b["stack_capacity"]))


## Linblomster (M30): små blå prikker spredt i ruta, faste for ruta (ikke tilfeldige hver tegning)
func _draw_flax_bloom(x: int, y: int, a: float) -> void:
	if a <= 0.01:
		return
	var h: int = (x * 73856093) ^ (y * 19349663)
	for i in 7:
		h = (h * 1103515245 + 12345) & 0x7fffffff
		var px := float(h % 1000) / 1000.0
		h = (h * 1103515245 + 12345) & 0x7fffffff
		var py := float(h % 1000) / 1000.0
		draw_circle(Vector2(x + 0.08 + px * 0.84, y + 0.08 + py * 0.84), 0.06, Color(0.42, 0.56, 0.98, 0.9 * a))


## Slåtteng (M9): gras per rute – modent gras høyt og lyst, slått eng stripete; høystakk i hjørnet
func _draw_meadow(b: Dictionary, r: Rect2) -> void:
	var field: PackedByteArray = b["field"]
	var w: int = b["w"]
	for k in field.size():
		var x: int = b["x"] + k % w
		var y: int = b["y"] + k / w
		if field[k] == 3:   # v0.68: utenfor tomta
			continue
		var tex := "eng"
		if field[k] == 2:
			tex = "eng_moden"
		elif b["state"] == "ferdig" and b["day"] >= b["sow_start"] + b["crop_days"]:   # slått (ikke voksende) gras
			tex = "eng_slatt"
		_draw_field_tile(FIELD_TEX[tex], x, y)
	_draw_outline(b, r, STONE_FENCE if int(b.get("options", 0)) & OPT_FENCE else FENCE, 0.2 if int(b.get("options", 0)) & OPT_FENCE else 0.12)
	draw_item(Item.HAY, _stack_corner(b, r), int(b["grain_stack"]), int(b["stack_capacity"]))


## v0.70: hus og fjøs som deler vegg: takdal (mørk renne) og vegg over mellomrommet der de møtes
func _draw_joins() -> void:
	for b in _buildings:
		for o_id in b.get("joined", []):
			if int(o_id) < int(b["id"]) or int(o_id) >= _buildings.size():
				continue
			var o: Dictionary = _buildings[int(o_id)]
			var a := Rect2(b["x"], b["y"], b["w"], b["h"])
			var c := Rect2(o["x"], o["y"], o["w"], o["h"])
			var seam := Rect2()
			if is_equal_approx(a.end.x, c.position.x) or is_equal_approx(c.end.x, a.position.x):   # side om side
				var x := a.end.x if is_equal_approx(a.end.x, c.position.x) else a.position.x
				var y0 := maxf(a.position.y, c.position.y)
				var y1 := minf(a.end.y, c.end.y)
				if y1 - y0 < 0.5:
					continue
				seam = Rect2(x - 0.16, y0 + 0.16, 0.32, y1 - y0 - 0.32)
			elif is_equal_approx(a.end.y, c.position.y) or is_equal_approx(c.end.y, a.position.y):   # over og under
				var y := a.end.y if is_equal_approx(a.end.y, c.position.y) else a.position.y
				var x0 := maxf(a.position.x, c.position.x)
				var x1 := minf(a.end.x, c.end.x)
				if x1 - x0 < 0.5:
					continue
				seam = Rect2(x0 + 0.16, y - 0.16, x1 - x0 - 0.32, 0.32)
			else:
				continue
			draw_rect(seam, WALL_DARK)
			draw_rect(seam.grow(-0.08), Color(0.12, 0.09, 0.06))


## v0.68: gjerdet langs tomta (rektangelet når tomta ikke har egen form)
func _draw_outline(b: Dictionary, r: Rect2, col: Color, width: float, dashed := false) -> void:
	var mask: PackedByteArray = b.get("mask", PackedByteArray())
	if mask.is_empty():
		if dashed:
			var c := [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]
			for i in 4:
				draw_dashed_line(c[i], c[(i + 1) % 4], col, width, 0.4)
		else:
			draw_rect(r, col, false, width)
		return
	for seg in mask_outline(Vector2i(b["x"], b["y"]), Vector2i(b["w"], b["h"]), mask):
		if dashed:
			draw_dashed_line(seg[0], seg[1], col, width, 0.4)
		else:
			draw_line(seg[0], seg[1], col, width)


## v0.68: stakken står i den siste ruta av tomta (nederst til høyre i et rektangel)
func _stack_corner(b: Dictionary, r: Rect2) -> Vector2:
	var mask: PackedByteArray = b.get("mask", PackedByteArray())
	if mask.is_empty():
		return r.end - Vector2(1.0, 1.0)
	var w := int(b["w"])
	for k in range(mask.size() - 1, -1, -1):
		if mask[k] != 0:
			return r.position + Vector2(k % w, k / w)
	return r.end - Vector2(1.0, 1.0)


## Fjøs (M9): rødt hus, høy i en stakk ved gavlen, ost ved døra og kyrne som brune prikker på tunet
func _draw_byre(b: Dictionary, r: Rect2) -> void:
	_draw_house(r, SHINGLE, WALL_DARK, BYRE_WALL)   # rødmalt fjøs
	draw_item(Item.HAY, Vector2(r.end.x + 0.05, r.position.y + 0.1), int(b["hay"]), int(b["hay_capacity"]))
	draw_item(Item.CHEESE, Vector2(r.position.x + 0.1, r.end.y + 0.05), int(b["cheese_stack"]), int(b["cheese_capacity"]))



## Sauefjøs (M31): lavt fjøs med torvtak, høy ved gavlen, ullsekker ved døra og sauene på tunet
func _draw_fold(b: Dictionary, r: Rect2) -> void:
	_draw_house(r, TURF, RIDGE)
	draw_item(Item.HAY, Vector2(r.end.x + 0.05, r.position.y + 0.1), int(b["hay"]), int(b["hay_capacity"]))
	draw_item(Item.WOOL, Vector2(r.position.x + 0.1, r.end.y + 0.05), int(b["cheese_stack"]), int(b["cheese_capacity"]))


## M35: grisehus – lavt hus med torvtak og en grind av staur foran døra
func _draw_sty(b: Dictionary, r: Rect2) -> void:
	_draw_house(Rect2(r.position, Vector2(r.size.x, r.size.y * 0.7)), TURF, RIDGE)
	var pen := Rect2(r.position.x, r.position.y + r.size.y * 0.7, r.size.x, r.size.y * 0.3 + 1.2)
	draw_rect(pen, Color(0.42, 0.34, 0.24, 0.5))
	draw_rect(pen, RACK_POLE, false, 0.08)
	draw_item(Item.HAY, Vector2(r.end.x + 0.05, r.position.y + 0.1), int(b["hay"]), int(b["hay_capacity"]))


## Sauer: små figurer i fire farger (fast per plass), fire på rad
func draw_sheep(p: Vector2, n: int) -> void:
	for i in n:
		var q := p + Vector2(0.62 * (i % 4), 0.38 * (i / 4) - 0.2)
		var v := (i * 5 + int(p.x) + int(p.y) * 3) % 4
		draw_texture_rect_region(ITEMS, Rect2(q, Vector2(0.7, 0.7)), Rect2(Item.SHEEP * 64, v * 64, 64, 64))


## Hesje: staur langs midten, graset som en grønn stripe (gulere jo tørrere, tykkere jo mer)
func _draw_rack(b: Dictionary, r: Rect2) -> void:
	var n := maxf(r.size.x, r.size.y)
	_draw_strip("hesje_tom", r, 0.5, n - 1.0)   # fra første til siste rutemidte
	if b["hay"] > 0:
		var f := minf(1.0, float(b["hay"]) / maxf(1.0, float(b["hay_capacity"])))
		var length := maxf(0.6, (n - 1.0) * f)
		_draw_strip("hesje_vat", r, 0.5, length)
		_draw_strip("hesje_torr", r, 0.5, length, clampf(float(b["dryness"]), 0.0, 1.0))


## Grafikk 5: tegner en stripe langs byggets lengste side, fra `from` og `length` ruter langs lengden.
## Bildet er bredere enn bygget (skyggen faller i en ekstra rute mot øst eller sør).
func _draw_strip(key: String, r: Rect2, from := 0.0, length := -1.0, a := 1.0) -> void:
	var ns := r.size.y >= r.size.x
	var tex := _strip_tex(key + ("_ns" if ns else "_ew"))
	if tex == null:
		return
	var n := (r.size.y if ns else r.size.x)
	if length < 0.0:
		length = n - from
	var cross := float(tex.get_width() if ns else tex.get_height()) / 64.0
	var col := Color(1, 1, 1, a)
	# På tvers trekkes et halvt piksel inn, ellers henter lineær filtrering den motsatte kanten (texture_repeat)
	if ns:
		draw_texture_rect_region(tex, Rect2(r.position.x, r.position.y + from, cross, length),
			Rect2(0.5, from * 64.0, cross * 64.0 - 1.0, length * 64.0), col)
	else:
		draw_texture_rect_region(tex, Rect2(r.position.x + from, r.position.y, length, cross),
			Rect2(from * 64.0, 0.5, length * 64.0, cross * 64.0 - 1.0), col)


func _strip_tex(key: String) -> Texture2D:
	if not _strips.has(key):
		var path := STRUCT_DIR + key + ".png"
		_strips[key] = load(path) if ResourceLoader.exists(path) else null
	return _strips[key]


## Kyr: brune prikker med en lys flekk, tre i hver rad
## Fiskebu (M14): hus, og en hjell (to staur og en slå) med fisk som henger – flere jo fullere stakken er
## M30: vevstue – lite hus med spontak og en oppstadvev (ramme med varp) ved siden av, klær i stakken
func _draw_weaving(b: Dictionary, r: Rect2) -> void:
	_draw_house(r, SHINGLE, WALL_DARK)
	var x0 := r.end.x + 0.15
	var y0 := r.position.y + 0.2
	draw_rect(Rect2(x0, y0, 0.9, 1.1), RACK_POLE, false, 0.08)
	for i in 5:
		var x := x0 + 0.15 + 0.15 * i
		draw_line(Vector2(x, y0 + 0.05), Vector2(x, y0 + 1.05), Color(0.9, 0.87, 0.78), 0.03)
	var woven := clampf(float(b.get("mill_in_stock", 0)) / maxf(1.0, float(b.get("mill_in_capacity", 9))), 0.0, 1.0)
	if woven > 0.0:
		draw_rect(Rect2(x0 + 0.08, y0 + 1.05 - 0.9 * woven, 0.74, 0.9 * woven), Color(0.78, 0.72, 0.58))
	draw_item(Item.CLOTHES, Vector2(r.position.x, r.end.y + 0.05), int(b.get("mill_stack", 0)), maxi(1, int(b.get("mill_capacity", 20))))


## M29: jegerbu – lav bu med torvtak, et elggevir over døra og kjøttet i stakken ved siden av
func _draw_hunting_lodge(b: Dictionary, r: Rect2) -> void:
	_draw_house(r, TURF, RIDGE)
	var c := Vector2(r.get_center().x, r.end.y + 0.05)
	for sx in [-1.0, 1.0]:
		var base := c + Vector2(0.1 * sx, 0.0)
		draw_line(base, base + Vector2(0.45 * sx, -0.25), ANTLER, 0.09)
		for k in 3:
			var p := base + Vector2((0.15 + 0.12 * k) * sx, -0.08 - 0.06 * k)
			draw_line(p, p + Vector2(0.05 * sx, -0.18), ANTLER, 0.06)
	draw_item(Item.MEAT, Vector2(r.end.x + 0.05, r.end.y - 1.0), int(b.get("fish_stack", 0)), maxi(1, int(b.get("fish_capacity", 20))))


func _draw_fishery(b: Dictionary, r: Rect2) -> void:
	_draw_house(r, SHINGLE, WALL_DARK)
	_draw_fishery_stack(b, Vector2(r.end.x + 0.2, r.position.y + 0.2))


## Fiskehjell med fisk etter hvor full stakken er (fiskebu og naust)
func _draw_fishery_stack(b: Dictionary, at: Vector2) -> void:
	var x0 := at.x
	var x1 := x0 + 1.4
	var y0 := at.y
	draw_line(Vector2(x0, y0), Vector2(x0, y0 + 1.2), RACK_POLE, 0.1)
	draw_line(Vector2(x1, y0), Vector2(x1, y0 + 1.2), RACK_POLE, 0.1)
	draw_line(Vector2(x0, y0 + 0.1), Vector2(x1, y0 + 0.1), RACK_POLE, 0.08)
	var cap := maxi(1, int(b.get("fish_capacity", 20)))
	var n := ceili(6.0 * float(b.get("fish_stack", 0)) / cap)
	for i in n:
		var fx := x0 + 0.2 + 0.2 * i
		draw_line(Vector2(fx, y0 + 0.15), Vector2(fx, y0 + 0.75), FISH, 0.1)


## M34: naust – langt hus med torvtak og en båt i vannet ved siden av, eller ute på sjøen når noen fisker
func _draw_boathouse(b: Dictionary, r: Rect2) -> void:
	_draw_house(r, TURF, RIDGE)
	var dir: Vector2 = b.get("sea_dir", Vector2.RIGHT)
	var c := r.get_center() + dir * (r.size.length() * 0.5 + 0.8)
	if b.get("boat_out", false):
		c = r.get_center() + dir * (r.size.length() * 0.5 + 7.0) + dir.orthogonal() * sin(Time.get_ticks_msec() * 0.0005) * 1.5
	var ang := dir.angle()
	var pts := PackedVector2Array()
	for p in [Vector2(-0.9, 0), Vector2(-0.4, -0.32), Vector2(0.5, -0.3), Vector2(1.0, 0), Vector2(0.5, 0.3), Vector2(-0.4, 0.32)]:
		pts.append(c + (p as Vector2).rotated(ang))
	var shadow := PackedVector2Array()
	for p in pts:
		shadow.append(p + Vector2(0.08, 0.08))
	draw_colored_polygon(shadow, ROOF_SHADOW)
	draw_colored_polygon(pts, LOG)
	draw_polyline(pts + PackedVector2Array([pts[0]]), WALL_DARK, 0.06)
	draw_line(c + Vector2(-0.2, 0).rotated(ang), c + Vector2(0.3, 0).rotated(ang), WALL_DARK, 0.08)
	# Hjellet står på landsiden, motsatt av sjøen
	_draw_fishery_stack(b, r.get_center() - dir * (r.size.length() * 0.5 + 1.0) - Vector2(0.7, 0.6))


## M26: kvernhus – lite hus med spontak, vasshjul på siden mot bekken, melsekker i stakken
## M27: sagbruket er likt, men har bordstabel i stakken og en tømmerstokk ved veggen
func _draw_mill(b: Dictionary, r: Rect2) -> void:
	var dir: Vector2 = b.get("mill_dir", Vector2.RIGHT)
	var side := Vector2(signf(dir.x), 0.0) if absf(dir.x) >= absf(dir.y) else Vector2(0.0, signf(dir.y))
	var c := r.get_center() + side * (r.size * 0.5 + Vector2(0.15, 0.15))
	draw_circle(c + Vector2(0.08, 0.08), 0.62, ROOF_SHADOW)
	draw_circle(c, 0.6, WALL_DARK)
	draw_circle(c, 0.45, LOG)
	var spin := 0.0 if b.get("mill_frozen", false) else Time.get_ticks_msec() * 0.0015
	for k in 6:
		var a := spin + k * TAU / 6.0
		draw_line(c, c + Vector2(cos(a), sin(a)) * 0.58, WALL_DARK, 0.08)
	draw_circle(c, 0.12, WALL_DARK)
	_draw_house(r, SHINGLE, WALL_DARK)
	var saw: bool = b.get("mill_out", "mel") == "bord"
	var cap := maxi(1, int(b.get("mill_capacity", 30)))
	draw_item(Item.PLANKS if saw else Item.FLOUR, Vector2(r.position.x, r.end.y + 0.05), int(b.get("mill_stack", 0)), cap)
	if saw and int(b.get("mill_in_stock", 0)) > 0:
		draw_item(Item.TIMBER, Vector2(r.end.x - 1.0, r.end.y + 0.05), mini(3, int(b["mill_in_stock"])), 10)


## M22: utforskerbu – lite hus med torvtak og en stang med rød vimpel
func _draw_explorer(r: Rect2) -> void:
	_draw_house(r, TURF, RIDGE)
	var x := r.end.x + 0.3
	var y := r.position.y
	draw_line(Vector2(x, y + 1.4), Vector2(x, y - 0.4), RACK_POLE, 0.1)
	draw_colored_polygon(PackedVector2Array([Vector2(x, y - 0.4), Vector2(x + 0.7, y - 0.2), Vector2(x, y)]),
		Color(0.75, 0.15, 0.12))


## M23: gravplass – lav steingard med grind i sør, graver i rader (haug og kors) i rekkefølge
func _draw_graveyard(b: Dictionary, r: Rect2) -> void:
	draw_rect(r, Color(0.40, 0.48, 0.28, 0.35))
	var w := int(b["w"])
	var graves: Array = b.get("graves", [])
	for i in graves.size():
		var g: Dictionary = graves[i]
		var v := 0 if int(g.get("year", -1)) >= _year else 1 + posmod(int(g.get("id", i)) * 7, 3)
		draw_texture_rect_region(GRAVES, Rect2(r.position + Vector2(i % w, i / w), Vector2(1, 1)), Rect2(v * 64, 0, 64, 64))
	# Steingard: muren midt i et 1 rute bredt bilde, sentrert på kanten; grind (åpning) midt i sør
	var gate := r.get_center().x
	_draw_strip("steingard", Rect2(r.position.x - 0.5, r.position.y, 1, r.size.y))
	_draw_strip("steingard", Rect2(r.end.x - 0.5, r.position.y, 1, r.size.y))
	_draw_strip("steingard", Rect2(r.position.x, r.position.y - 0.5, r.size.x, 1))
	_draw_strip("steingard", Rect2(r.position.x, r.end.y - 0.5, gate - 0.5 - r.position.x, 1))
	_draw_strip("steingard", Rect2(gate + 0.5, r.end.y - 0.5, r.end.x - gate - 0.5, 1))


## M23: et lik i liksvøp (avlangt); båret holdes litt foran bæreren, råtnende er brune med fluer
func _draw_corpse(c: Dictionary) -> void:
	var p := Vector2(c["x"], c["y"])
	if c.get("missing", false):   # v1.05: restene av en savnet
		draw_circle(p + Vector2(-0.24, 0.0), 0.08, SHROUD)
		for k in 3:
			draw_line(p + Vector2(-0.08 + k * 0.12, -0.1), p + Vector2(-0.06 + k * 0.12, 0.1), SHROUD, 0.035)
		draw_line(p + Vector2(-0.14, 0.0), p + Vector2(0.32, 0.03), SHROUD, 0.045)
		return
	var col: Color = SHROUD_ROT if c["rotting"] else SHROUD
	if c["carried"]:
		p += Vector2(0.18, -0.05)
		draw_rect(Rect2(p - Vector2(0.24, 0.07), Vector2(0.48, 0.14)), col)
		return
	draw_rect(Rect2(p - Vector2(0.36, 0.06), Vector2(0.84, 0.26)), Color(0, 0, 0, 0.3))   # skygge
	draw_rect(Rect2(p - Vector2(0.42, 0.16), Vector2(0.84, 0.32)), Color(0.15, 0.12, 0.08))
	draw_rect(Rect2(p - Vector2(0.38, 0.12), Vector2(0.76, 0.24)), col)
	draw_circle(p + Vector2(-0.32, 0.0), 0.15, Color(0.15, 0.12, 0.08))
	draw_circle(p + Vector2(-0.32, 0.0), 0.11, col.lightened(0.08))
	if c["rotting"]:
		draw_rect(Rect2(p + Vector2(-0.1, -0.06), Vector2(0.3, 0.12)), Color(0.36, 0.40, 0.18, 0.8))
	if c["rotting"]:
		var t := Time.get_ticks_msec() * 0.004
		for k in 3:
			draw_circle(p + Vector2(sin(t + k * 2.1) * 0.3, -0.18 + cos(t * 1.3 + k) * 0.1), 0.03, FLY)


## Bro (M13): dekke av planker på tvers av lengden, rekkverk langs langsidene
## M19: voll – grå steinrygg med steiner langs ryggen
func _draw_wall(kind: String, r: Rect2) -> void:
	_draw_strip("%s_%d" % [kind, clampi(int(minf(r.size.x, r.size.y)), 1, 2)], r)


## M70: kai – plankedekke på peler, pullerter der skipet legger til, og last som venter
func _draw_quay(b: Dictionary, r: Rect2) -> void:
	var out := Vector2(b.get("berth_out", Vector2i(0, 1)))
	var along := absf(out.x) > 0.5
	draw_rect(Rect2(r.position + Vector2(0.18, 0.22), r.size), Color(0, 0, 0, 0.35))
	draw_rect(r, Color(0.27, 0.2, 0.13))
	var n := int(r.size.x if along else r.size.y) * 3
	for k in n:   # plankene ligger på tvers
		var c := Color(0.52, 0.41, 0.28).lightened(0.09 * float((k * 7 + int(r.position.x)) % 4) / 3.0)
		var q := Rect2(r.position + Vector2(k / 3.0 + 0.02, 0.1), Vector2(0.29, r.size.y - 0.2)) if along \
			else Rect2(r.position + Vector2(0.1, k / 3.0 + 0.02), Vector2(r.size.x - 0.2, 0.29))
		draw_rect(q, c)
	var len_ := r.size.x if along else r.size.y
	for k in range(0, int(len_) + 1, 2):   # pelene langs sidene
		for side in 2:
			var p := r.position + (Vector2(k, side * r.size.y) if along else Vector2(side * r.size.x, k))
			draw_circle(p, 0.17, Color(0.18, 0.13, 0.09))
			draw_circle(p, 0.1, Color(0.42, 0.33, 0.23))
	var end := r.get_center() + out * (len_ / 2.0 - 0.35)
	var across := Vector2(-out.y, out.x).abs()
	var half := (r.size.y if along else r.size.x) / 2.0 - 0.45
	for side in [-1.0, 1.0]:
		draw_circle(end + across * half * side, 0.16, Color(0.1, 0.1, 0.11))
		draw_circle(end + across * half * side, 0.09, Color(0.3, 0.3, 0.32))
	var mid := r.get_center() - out * (len_ / 2.0 - 2.2)
	draw_item(Item.PLANKS, mid + across * half - Vector2(0.5, 0.5), 3, 4)
	draw_item(Item.GRAIN, mid + out * 1.1 + across * half - Vector2(0.5, 0.5), 3, 4)


## M73: kasser, stokker og redskap som ligger ved bua, kaia og naustet: det som er kommet først, så det som skal ut
func _draw_cargo(b: Dictionary) -> void:
	var r := Rect2(b["x"], b["y"], b["w"], b["h"])
	var list: Array = []
	for part in ["cargo_in", "cargo_out"]:
		for k in b[part]:
			list.append([GOOD_KEYS.find(k), int(b[part][k])])
	var out := Vector2(b.get("berth_out", Vector2i(0, 1)))
	var along := Vector2(1, 0) if not b.get("quay", false) else out   # på kaia ligger det innover dekket
	var room := int(absf(r.size.dot(along.abs())))
	for i in mini(list.size(), maxi(2, room) * 2):
		var step := float(i / 2) + 0.1
		var p: Vector2
		if b.get("quay", false):
			p = r.get_center() - out * (r.size.dot(out.abs()) / 2.0 - 1.0 - step) + Vector2(-out.y, out.x) * (0.45 if i % 2 == 0 else -0.45)
		else:   # på bakken foran veggen
			p = Vector2(r.position.x + 0.5 + step, r.end.y + 0.45 + 0.85 * (i % 2))
		var big: bool = GOOD_KEYS[list[i][0]] in BIG_GOODS
		draw_item(item_of_good(list[i][0]), p - Vector2(0.45, 0.45), list[i][1], 1 if big else 20, 1.15 if big else 0.9)


func _draw_bridge(r: Rect2) -> void:
	_draw_strip("bro_%d" % clampi(int(minf(r.size.x, r.size.y)), 1, 2), r)


## Seter (M12): skigard langs kanten, lite torvtakshus i ett hjørne, kyrne på vollen
func _draw_seter(b: Dictionary, r: Rect2) -> void:
	draw_rect(r, MEADOW)
	draw_rect(r.grow(-0.1), FENCE, false, 0.12)
	var hut := Rect2(r.position + Vector2(0.25, 0.25), Vector2(1.6, 1.4))
	_draw_house(hut, TURF, RIDGE)
	draw_item(Item.CHEESE, Vector2(hut.position.x, hut.end.y + 0.05), int(b["cheese_stack"]), int(b["cheese_capacity"]))


func draw_cows(p: Vector2, n: int) -> void:
	for i in n:
		var q := p + Vector2(0.95 * (i % 3), 0.42 * (i / 3) - 0.3)
		var v := (i * 7 + int(p.x) + int(p.y) * 3) % 4   # fast farge per plass
		draw_texture_rect_region(ITEMS, Rect2(q, Vector2(1, 1)), Rect2(Item.COW * 64, v * 64, 64, 64))


## En vare fra atlaset i en rute (p = øvre venstre hjørne); mengden n av full gir raden (¼, ½, ¾, full)
static func item_of_good(good: int) -> int:
	return GOOD_ITEMS[good] if good >= 0 and good < GOOD_ITEMS.size() else Item.GRAIN


func draw_item(item: int, p: Vector2, n: int, full: int, size := 1.0) -> void:
	if n <= 0:
		return
	var row := clampi(ceili(4.0 * n / maxf(1.0, float(full))) - 1, 0, 3)
	draw_texture_rect_region(ITEMS, Rect2(p, Vector2(size, size)), Rect2(item * 64, row * 64, 64, 64))


## Vedstabel (20 ved er en full stabel)
func _draw_woodpile(p: Vector2, n: int) -> void:
	draw_item(Item.FIREWOOD, p, n, 20)


## Én rute av en åker eller eng med sin del av en sømløs tekstur (rutas koordinater mod 4)
func _draw_field_tile(tex: Texture2D, x: int, y: int, a := 1.0) -> void:
	draw_texture_rect_region(tex, Rect2(x, y, 1, 1), Rect2(posmod(x, 4) * 64, posmod(y, 4) * 64, 64, 64),
		Color(1, 1, 1, a))


## M45: synlige byggevalg – svalgang langs sørveggen, rosemaling (fargeprikker langs veggene),
## kirketårn med kors i vestenden
func _draw_extras(b: Dictionary, r: Rect2) -> void:
	var o := int(b.get("options", 0))
	if o & OPT_GALLERY:
		draw_rect(Rect2(r.position.x + 0.2, r.end.y - 0.02, r.size.x - 0.4, 0.3), GALLERY)
		for i in int(r.size.x) + 1:
			draw_line(Vector2(r.position.x + 0.2 + i * (r.size.x - 0.4) / maxf(1.0, r.size.x), r.end.y),
				Vector2(r.position.x + 0.2 + i * (r.size.x - 0.4) / maxf(1.0, r.size.x), r.end.y + 0.28), WALL_DARK, 0.04)
	if o & OPT_DECOR:
		var n := int(r.size.x * 2)
		for i in n:
			var x := r.position.x + (i + 0.5) * r.size.x / n
			draw_circle(Vector2(x, r.end.y - 0.12), 0.06, ROSE[i % ROSE.size()])
			draw_circle(Vector2(x, r.position.y + 0.12), 0.06, ROSE[(i + 1) % ROSE.size()])
	if (o & OPT_UPGRADE) and b["type"] == "kirke":
		var t := Rect2(r.position.x - 0.6, r.get_center().y - 0.7, 1.4, 1.4)
		draw_rect(Rect2(t.position + Vector2(0.25, 0.25), t.size), ROOF_SHADOW)
		draw_rect(t, PAINTED)
		draw_rect(t.grow(-0.2), TOWER_ROOF)
		draw_line(t.get_center() - Vector2(0.3, 0), t.get_center() + Vector2(0.3, 0), WALL_DARK, 0.08)
		draw_line(t.get_center() - Vector2(0, 0.4), t.get_center() + Vector2(0, 0.3), WALL_DARK, 0.08)


## Røyk fra pipa: tre grå prikker som stiger
## M47: brann – svidd tak, flammer som flimrer (fra klokka) og tykk røyk; mer jo lenger det har brent
func _draw_fire(r: Rect2, f: float) -> void:
	draw_rect(r, Color(0.08, 0.05, 0.03, 0.55 * f))
	var t := Time.get_ticks_msec() / 1000.0
	var n := 3 + int(r.size.x * r.size.y * 0.6 * (0.4 + f))
	for k in n:
		var u := fposmod(sin(k * 12.9898 + r.position.x * 7.0) * 43758.5453, 1.0)
		var v := fposmod(sin(k * 39.346 + r.position.y * 3.0) * 24634.6345, 1.0)
		var p := r.position + Vector2(u, v) * r.size
		var flick := 0.75 + 0.25 * sin(t * 9.0 + k * 1.7)
		var h := (0.35 + 0.5 * f) * flick
		draw_colored_polygon(PackedVector2Array([p + Vector2(-0.22, 0.1), p + Vector2(0.22, 0.1), p + Vector2(0.0, -h)]), FIRE_OUTER)
		draw_colored_polygon(PackedVector2Array([p + Vector2(-0.1, 0.08), p + Vector2(0.1, 0.08), p + Vector2(0.0, -h * 0.55)]), FIRE_INNER)
	var c := Vector2(r.get_center().x, r.position.y)
	for i in 5:
		var drift := Vector2(0.25 * i + 0.1 * sin(t * 1.3 + i), -0.6 * i - 0.3)
		draw_circle(c + drift, 0.3 + 0.12 * i, Color(0.18, 0.17, 0.16, 0.55 - 0.08 * i))


func _draw_smoke(r: Rect2) -> void:
	var c := Vector2(r.get_center().x + 0.4, r.position.y + 0.3)
	for i in 3:
		draw_circle(c + Vector2(0.15 * i, -0.45 * i), 0.18 + 0.06 * i, SMOKE)


func _draw_stack(p: Vector2, n: int) -> void:
	draw_item(Item.TIMBER, p, n, 10)


## Byggetomt: stiplet omriss, levert tømmer som stabel, stolper for tømmer og arbeid
func _draw_site(b: Dictionary, r: Rect2) -> void:
	_draw_outline(b, r, SITE, 0.12, true)   # v0.68: tomtas form
	if b["timber_delivered"] > 0:
		_draw_stack(r.position, mini(10, int(b["timber_delivered"]) / 2))
	if b.get("stone_delivered", 0) > 0:
		_draw_stones(Vector2(r.end.x - 1.0, r.position.y), mini(10, int(b["stone_delivered"])))
	if int(b.get("planks_delivered", 0)) > 0:   # M27
		draw_item(Item.PLANKS, Vector2(r.position.x, r.end.y - 1.0), int(b["planks_delivered"]), maxi(1, int(b["planks_cost"])))
	var y := r.end.y + 0.3
	if b["timber_cost"] > 0:
		_draw_bar(Vector2(r.position.x, y), r.size.x, float(b["timber_delivered"]) / b["timber_cost"], LOG)
		y += 0.45
	if b.get("stone_cost", 0) > 0:
		_draw_bar(Vector2(r.position.x, y), r.size.x, float(b["stone_delivered"]) / b["stone_cost"], STONE)
		y += 0.45
	if int(b.get("planks_cost", 0)) > 0:   # M27
		_draw_bar(Vector2(r.position.x, y), r.size.x, float(b["planks_delivered"]) / b["planks_cost"], PLANK)
		y += 0.45
	if b["work_total"] > 0:
		_draw_bar(Vector2(r.position.x, y), r.size.x, float(b["work_done"]) / b["work_total"], WORK)


func _draw_bar(p: Vector2, w: float, f: float, col: Color) -> void:
	draw_rect(Rect2(p, Vector2(w, 0.3)), Color(0, 0, 0, 0.5))
	draw_rect(Rect2(p, Vector2(w * clampf(f, 0.0, 1.0), 0.3)), col)


## Stokker på bakken: én kort strek per stokk (høyst tre)
func _draw_logs(p: Vector2, n: int) -> void:
	draw_item(Item.TIMBER, p, mini(n, 3), 10)


## Omrisset av en tomt: kantene mellom en rute som er med og en som ikke er det ([Vector2, Vector2])
static func mask_outline(at: Vector2i, sz: Vector2i, mask: PackedByteArray) -> Array:
	var out := []
	var has := func(x: int, y: int) -> bool:
		return x >= 0 and y >= 0 and x < sz.x and y < sz.y and (mask.is_empty() or mask[y * sz.x + x] != 0)
	for y in sz.y:
		for x in sz.x:
			if not has.call(x, y):
				continue
			var p := Vector2(at + Vector2i(x, y))
			if not has.call(x, y - 1):
				out.append([p, p + Vector2(1, 0)])
			if not has.call(x, y + 1):
				out.append([p + Vector2(0, 1), p + Vector2(1, 1)])
			if not has.call(x - 1, y):
				out.append([p, p + Vector2(0, 1)])
			if not has.call(x + 1, y):
				out.append([p + Vector2(1, 0), p + Vector2(1, 1)])
	return out
