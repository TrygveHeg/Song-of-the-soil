class_name BuildCatalog
extends RefCounted
## Byggemenyen og byggevalgene: kategoriene og hjelpetekstene i byggelinja, valgbitene (som i SotsSettlement),
## navn og forklaring per valg og kostnadstekster. Bare data og rene funksjoner (brukes av BuildPlanner,
## byggvinduet i valley_view og testene).

## Byggelinja nederst til venstre: kategorier øverst, faste knapper (navn og kostnad) under
const BUILD_CATEGORIES := [
	["Homes and storage", ["lager", "tommerhus", "vaningshus", "vedskjul", "kornlave", "stabbur", "karstue", "kirke", "skolestue", "tingstue"]],
	["Food and animals", ["aker", "potetaker", "linaker", "slatteng", "hesje", "fjos", "sauefjos", "geitefjos", "grisehus", "stall", "seter", "fiskebu", "naust", "hjell", "jegerbu", "kvernhus"]],
	["Raw materials", ["tommerhogst", "lense", "steinbrudd", "sagbruk", "kolmile", "tjarebrenneri", "malmgrop", "blesterovn", "smie", "vognmaker", "salmaker", "vevstue", "utforskerbu", "skjerp"]],
	["Travel and protection", ["bro", "kai", "flomvoll", "skredvoll", "bronn", "urtebu", "ulvegrav", "handelsbu", "gjestgiveri"]],
]
const BUILD_HELP := {
	"lager": "Stores timber, firewood, grain, stone and food.",
	"tommerhus": "Log-built house for one household (and lodgers), timber only. Needs firewood in winter. Glass and a stove from the merchant make it brighter and warmer.",
	"vaningshus": "Larger, plank-clad house with more beds. Needs planks from the sawmill. Fine house: +4 mood, and it keeps the warmth better.",
	"vedskjul": "Splits timber into firewood.",
	"kornlave": "Store for grain, flour and hay, with little spoilage. Needs stone.",
	"stabbur": "Stabbur: a storehouse for grain and flour raised on stone posts, with no spoilage. Needs stone.",
	"aker": "Grain: sown in spring, harvested before the frost.",
	"potetaker": "Potatoes: ripen faster than grain (55 days) and give 20 per tile. Good and bad years count only half.",
	"smie": "Smithy: 1 iron and 1 charcoal become 2 hand tools (all work goes 33 % faster) or 2 sets of horseshoes (shod horses are half as useful again in the fields). The smith makes what the settlement lacks, and more if you sell it. Tools wear out half as fast. Needs stone.",
	"skolestue": "Children who live within 40 tiles for half a year become handy when they grow up. Needs planks.",
	"tingstue": "The assembly meets indoors: laws get 15 percentage points more support, and two laws can apply at once. Needs planks.",
	"kolmile": "Charcoal kiln: 6 timber burn slowly into 4 charcoal over two days. The bloomery needs charcoal. Someone must tend the kiln – left alone for half a day, half the charcoal burns to ash.",
	"tjarebrenneri": "Tar kiln: 5 timber become 1 tar in three days. Needs pine forest around it. Tar makes roofs last longer and boats catch more, and sells well.",
	"hjell": "Drying rack: fish hung here in late winter dries in the wind into stockfish (2 fish make 1). Stockfish never rots and sells well. Needs open ground.",
	"ulvegrav": "Wolf pit: a deep pit with a stone lining. Animals grazing within 80 tiles are safer from wolves and bears (+30 % protection).",
	"lense": "Log boom: stands on the bank of a big river and catches the logs floating down in the spring flood. Its worker carries them to store. Woodcutter's camps near the river can float their logs down to it.",
	"karstue": "Retirement cottage: when the heir marries and takes over the farm, the old couple move here (within 20 tiles of the farm). With their own cottage and enough food they are content; without one they live on as lodgers and grumble.",
	"urtebu": "Herb hut: the wise woman keeps herbs here. Sick people living within 60 tiles get milder sickness and recover faster.",
	"bronn": "Well: water close by when a house catches fire, and clean water – no dysentery in summer for houses near a well. Without water nearby, people can only beat the flames with spruce branches.",
	"linaker": "Flax: sown and harvested like grain, but gives flax for the weaving house (6 per tile against 16 grain).",
	"vevstue": "Weaves 3 flax (or wool, or hides) into 1 clothes. Clothes in store make people get cold 30 % more slowly; the clothes wear out in winter.",
	"slatteng": "Grass for hay: mown in summer and hung on hesjes.",
	"hesje": "Hesje: a hay rack where the grass dries into hay.",
	"fjos": "Cows give cheese; they need hay in winter.",
	"sauefjos": "Sheep are bought for grain, eat little hay and give wool in summer (for clothes in the weaving house).",
	"geitefjos": "Goats are bought for grain, eat little hay and give a little cheese.",
	"grisehus": "Pigs are bought for grain and have many piglets; in autumn they are slaughtered for meat.",
	"stall": "Horses are bought for grain and eat like a cow. Each horse makes sowing and reaping 10 % faster.",
	"seter": "Seter: a summer farm in the outfields with summer grazing and more milk.",
	"fiskebu": "Fishing by the sea, a lake or a river. Fresh water freezes in winter.",
	"kirke": "People who live within 60 tiles are happier (+8). With the church duty law it gives +12. Needs planks from the sawmill.",
	"gjestgiveri": "Inn: travellers stay here from spring to autumn. They eat of your food, pay for it and bring news, which lifts the mood a little. Can be built when the settlement has become a village (see Goals).",
	"handelsbu": "By the sea the steamship calls here in summer. Inland it must stand beside a road; then someone travels to town with the goods. The «Trade» window says what to buy and sell, and with which town or settlement. Built of logs, so no planks are needed.",
	"vognmaker": "Cartwright: 6 planks and 1 iron become a cart. With a horse, a cart carries five times as much – but only between places that lie along the same road. Makes one cart per horse.",
	"salmaker": "Saddler: 3 hides become a pack saddle. A pack horse carries twice as much as a person, and needs no road. Makes one saddle per horse.",
	"naust": "Boats by the sea. After a few trips the boats find the fishing bank off the coast and catch more fish; in winter the skrei (spawning cod) arrive.",
	"jegerbu": "Hunts elk and reindeer in explored forest and mountains and gives meat, which does not rot. The game runs out where hunting is hard.",
	"kvernhus": "Grinds 5 grain into 6 flour by a stream with a fall (see the Water power overlay). Flour does not rot. Stands still in winter.",
	"tommerhogst": "Fells trees nearby and gives timber.",
	"malmgrop": "Digs bog ore in a bog. A found bog ore deposit (by the explorer or a test pit) gives much more.",
	"blesterovn": "Smelts 2 bog ore into 1 iron. Iron in store gives iron tools: all work goes 25 % faster, and the tools wear out.",
	"sagbruk": "Saws 1 timber into 4 planks by a stream with a fall (see the Water power overlay). Planks are needed for plank-clad houses. Stands still in winter.",
	"steinbrudd": "Breaks stone where the ground is stony.",
	"utforskerbu": "Explorers search for resources in unknown land. Some deposits lie underground and show only signs (?).",
	"skjerp": "A pit dug where the explorer saw signs (?). A finished test pit finds hidden deposits within 12 tiles.",
	"bro": "Timber bridge over water.",
	"kai": "Quay for the steamship. Lay it from the shore out into the sea (R turns it), with open water at the outer end. The ship then comes twice as often and carries more than twice as much. You still need a trading post by the sea to trade.",
	"flomvoll": "Stone bank that lowers the flood and storm surge risk around it.",
	"skredvoll": "Stone wall that lowers the risk of avalanches, landslides and rockfalls around it.",
}

## M25: byggevalgene som bitsett (samme bit som i SotsSettlement)
const OPT_FOUNDATION := 1
const OPT_STONE := 2
const OPT_FLOORS := 4
const OPT_MANURE := 8
const OPT_PLANKS := 16   # M27
# M45: flere valg (samme bit som i SotsSettlement)
const OPT_CELLAR := 1 << 5
const OPT_ROOF := 1 << 6
const OPT_FENCE := 1 << 7
const OPT_DRAIN := 1 << 8
const OPT_CLEAR := 1 << 9
const OPT_HAYLOFT := 1 << 10
const OPT_BRIDGE := 1 << 11
const OPT_QUICK := 1 << 12
const OPT_GALLERY := 1 << 13
const OPT_FIREPLACE := 1 << 14
const OPT_LOFT := 1 << 15
const OPT_PRIVY := 1 << 16
const OPT_UPGRADE := 1 << 17
const OPT_CALVING := 1 << 18
const OPT_MANURE_PIT := 1 << 19
const OPT_THRESHING := 1 << 20
const OPT_DRYING := 1 << 21
const OPT_GRAIN_RACK := 1 << 22
const OPT_DECOR := 1 << 23
const OPT_TAR := 1 << 24   # M49
const PLAN_OPTIONS := [
	[OPT_FOUNDATION, "Foundation", "The building stands on stone: lasts twice as long, and floods do half the damage."],
	[OPT_STONE, "Stone walls", "Walls of stone instead of timber: little timber, much stone and more work. A foundation comes with it, and the building lasts three times as long."],
	[OPT_FLOORS, "Two storeys", "Twice as many beds or twice the storage (a hayloft in the cowshed), for 1.7 × materials and 1.8 × work. A house uses more firewood."],
	[OPT_PLANKS, "Plank cladding", "Planks from the sawmill over the log walls: the house lasts 1.5 × as long and uses 30 % less firewood. Not for stone houses."],
	[OPT_MANURE, "Manure cellar", "The cows give manure in winter. In spring the field workers carry it out, and manured fields and hay meadows give 30 % more."],
	[OPT_MANURE_PIT, "Manure pit", "Twice as much room for manure in the cellar (6 stone)."],
	[OPT_CELLAR, "Root cellar", "A small food store in the house (40): the grain rots half as fast, and the family eats at home. Costs stone and work."],
	[OPT_GALLERY, "Gallery", "A covered gallery along the house: +2 mood for those who live there. Costs planks."],
	[OPT_FIREPLACE, "Fireplace", "A stone fireplace in the living room: half the smoke penalty as long as the house has no stove (6 stone)."],
	[OPT_LOFT, "Loft room", "A small room in the loft: two more beds (4 timber)."],
	[OPT_PRIVY, "Privy", "+1 mood for those who live there (2 timber)."],
	[OPT_ROOF, "Change roof", ""],
	[OPT_FENCE, "Stone fence", "A stone fence around it (stone by the perimeter): 10 % more harvest, and the cows do not graze the meadow."],
	[OPT_DRAIN, "Drainage", "Bog and clay get better soil (+25 % fertility), and rain floods do not take the harvest. Much work."],
	[OPT_CLEAR, "Stone clearing", "The stones are cleared away: they go to store (one stone per four tiles), and the harvest is 5 % larger."],
	[OPT_GRAIN_RACK, "Grain racks", "The grain dries on racks: the grain in the field stack rots only 30 % as fast."],
	[OPT_HAYLOFT, "Hayloft", "Grass from the mowing can be carried straight in and becomes hay (80 % of what hangs on a hesje), also in winter."],
	[OPT_BRIDGE, "Barn bridge", "A ramp up to the barn: with a horse in the settlement people carry twice as much in here."],
	[OPT_CALVING, "Calving pen", "30 % more calves and lambs, and half as many animals starve (4 timber)."],
	[OPT_THRESHING, "Threshing barn", "In winter the grain is threshed indoors: 0.2 % more grain per day (6 timber)."],
	[OPT_DRYING, "Drying loft", "The grain can be cut when 90 % ripe and dry indoors, so the frost takes less (8 timber)."],
	[OPT_UPGRADE, "Upgrade", ""],
	[OPT_TAR, "Tarred roof", "The roof is painted with tar when the building is finished: 1 tar per 10 roof tiles, and the building lasts 40 % longer."],
	[OPT_DECOR, "Decoration and rose painting", "+1 mood for households within 12 tiles (at most +3 in all). Costs planks and work."],
	[OPT_QUICK, "Quick building", "Half the work, but the building lasts only half as long."],
]
## M45: oppgraderingene (navnet står i byggtypen)
const UPGRADE_TIPS := {
	"Dairy": "30 % more cheese from the milk.",
	"Loft room": "50 % more room in the stabbur.",
	"Full roof": "The roof covers the whole stockpile, not just half of it: the grain rots 40 % more slowly.",
	"Sawhorse": "One more firewood per timber.",
	"Second loom": "The weaving house weaves twice as fast.",
	"Double millstones": "The watermill grinds 60 % faster.",
	"Frame saw": "Twice as many planks per log.",
	"Two boats": "Twice as many workplaces in the boathouse.",
	"Tower and bell": "The church reaches 50 % further and gives +1 more mood.",
}


## Kostnaden for byggtypen i standardstørrelse («6 timber, 4 stone»)
static func type_cost_text(t: Dictionary) -> String:
	var cost := []
	if t["cost_timber"] > 0:
		cost.append("%d timber" % t["cost_timber"])
	if t.get("cost_stone", 0) > 0:
		cost.append("%d stone" % t["cost_stone"])
	var planks: int = int(t.get("cost_planks", 0))   # M42: bord – våningshuset er bordkledd (én per rute)
	if t.get("fine", false):
		planks += int(t["w"]) * int(t["h"])
	if planks > 0:
		cost.append("%d planks" % planks)
	return ", ".join(cost) if not cost.is_empty() else "free"


## Kostnaden på byggeknappen: tømmer og stein på én linje, bord på neste (M42), så ingenting kuttes
static func button_cost_text(t: Dictionary) -> String:
	var parts := type_cost_text(t).split(", ")
	var first: Array[String] = []
	var rest: Array[String] = []
	for x in parts:
		(rest if x.ends_with(" planks") else first).append(x)
	var lines: Array[String] = []
	if not first.is_empty():
		lines.append(", ".join(first))
	lines.append_array(rest)
	return "\n".join(lines)


static func category_of(type_id: String) -> int:
	for k in BUILD_CATEGORIES.size():
		if type_id in BUILD_CATEGORIES[k][1]:
			return k
	return BUILD_CATEGORIES.size() - 1


## v0.86: navnet på ett valg (oppgraderingen heter som i byggtypen)
static func option_label(bit: int, t: Dictionary) -> String:
	if bit == OPT_UPGRADE and String(t.get("upgrade", "")) != "":
		return String(t["upgrade"])
	for opt in PLAN_OPTIONS:
		if int(opt[0]) == bit:
			return opt[1]
	return "?"


## «steinvegger, to etasjer» for valgene i bitsettet
static func option_names(o: int) -> String:
	var out: Array[String] = []
	for opt in PLAN_OPTIONS:
		if (o & int(opt[0])) != 0:
			out.append(String(opt[1]).to_lower())
	return ", ".join(out)


## v0.86: kostnaden for et valg på et ferdig bygg («4 timber, 2 stone» eller «only work»)
static func cost_text(c: Dictionary) -> String:
	var parts: Array[String] = []
	for k in [["timber", "timber"], ["stone", "stone"], ["planks", "planks"]]:
		if int(c.get(k[0], 0)) > 0:
			parts.append("%d %s" % [int(c[k[0]]), k[1]])
	return ", ".join(parts) if parts.size() > 0 else "only work"
