extends Node2D
## Dalkart (M2): 3×3 km rundt valgt kontinentrute, 1000×1000 ruter à 3 m.
## Åpnes fra kartvisningen med venstreklikk. Panorer med høyre/midtre museknapp eller WASD,
## zoom med musehjulet.
## M3: «Bosett» og et venstreklikk starter en bosetting. Klokka drives herfra (advance), simuleringen
## ligger i C++ (SotsSettlement). Venstreklikk på en nybygger viser infopanelet. Mellomrom = pause,
## F1 = feilsøkingsvisning (sti og mål), G i feilsøkingsvisning = alle går til ruta under musa.
## M4: byggemeny etter bosetting; valgt bygg følger musa (grønt = lovlig), venstreklikk plasserer,
## høyreklikk/Esc avbryter. Klikk på et bygg viser byggpanelet. Esc utenfor en modus lukker dalen.
## M5: årstid i klokka, ressurslinje med tre varer og folketall, varsellinje (sulter/fryser og siste
## hendelser), behov i personpanelet, åker/vedskjul/hus i byggpanelet, og «Bygda er tom» når alle er døde.
## M7: Esc lukker først modus og paneler, deretter åpnes pausemenyen (Fortsett, Lagre, Last inn, Tilbake til
## kontinentet, Hovedmeny). Å forlate en bygd som ikke er lagret siden siste tick krever bekreftelse.
## Autosave dag 0 hvert år fra år 2. «Riv» i byggpanelet; «Bygda» (B) viser folk, hus, mat og ved i dager.
## M20: ved kanten av dalen vises knapper til nabodalene (kartvisningen åpner dem); i en nabodal mens bygda venter
## viser «Tilbake til bygda (retning)» veien hjem, og «Bosett» der spør kartvisningen før bygda forlates.

signal closed
signal to_main_menu
signal load_requested(info: Dictionary)  # kartvisningen åpner lagringen (kan være en annen dal)
signal to_map   # bygda holdes i live (pauset og skjult) mens kontinentkartet vises
signal to_neighbour(dir: Vector2i, cam: Vector2)   # M20: nabodalen i retning dir; cam = kameraets posisjon her
signal home_requested                              # M20: tilbake til bygda som venter
signal settle_requested(tile: Vector2i)            # M20: «Bosett» mens bygda venter (kartvisningen spør først)
signal settled                                     # M38: dalen har fått en bygd (grunnlagt eller lastet)
signal ticked(n: int)                              # M38: klokka gikk n tick (de andre bygdene går i takt)

## Overlegg: [visningsnavn, lag, lo, hi, stil] – stilen er en fargeskala eller «kat:…» for kodelag (overlay_style.gd)
const OVERLAYS := [
	["None", "", 0.0, 1.0, ""],
	["Ground", "ground", 0.0, 10.0, "kat:ground"],
	["Vegetation", "vegetation", 0.0, 7.0, "kat:vegetation"],
	["Elevation (m)", "height_m", 0.0, 1500.0, "hoyde"],
	["Slope", "slope", 0.0, 1.0, "helning"],
	["Fertility", "fertility", 0.0, 1.0, "gronn"],
	["Soil depth", "soil_depth", 0.0, 1.0, "mengde"],
	["Forest density", "tree_density", 0.0, 1.0, "gronn"],
	["Growing season (days)", "grow_days", 0.0, 200.0, "gronn"],
	["Snow", "snow", 0.0, 1.0, "vann"],
	["River flow", "flow", 0.0, 50.0, "vann"],
	["Stone", "stone", 0.0, 1.0, "mengde"],
	["Peat", "peat", 0.0, 1.0, "mengde"],
	["Deposits (richness)", "deposit_richness", 0.0, 1.0, "mengde"],
	["Fish", "fish", 0.0, 1.0, "mengde"],
	["Reindeer", "reindeer", 0.0, 1.0, "mengde"],
	["Elk", "elk", 0.0, 1.0, "mengde"],
	["Flood risk", "flood_risk", 0.0, 1.0, "fare"],      # M17
	["Avalanche risk", "avalanche_risk", 0.0, 1.0, "fare"],
	["Storm surge risk", "surge_risk", 0.0, 1.0, "fare"],   # M36
	["Landslide risk", "slide_risk", 0.0, 1.0, "fare"],
	["Rockfall risk", "rock_risk", 0.0, 1.0, "fare"],
	["Water power", "waterpower", 0.0, 0.5, "mengde"],     # M26: fall × vannføring i bekker og elver
]
## v0.85: enhet for verdien i tegnforklaringen
const OVERLAY_UNITS := {"height_m": " m", "grow_days": " days"}
## M22: lag som bare vises der bygda har utforsket (ukjent land skyggelegges)
const RESOURCE_LAYERS := ["stone", "peat", "deposit_richness", "fish", "reindeer", "elk"]
const OverlayStyle := preload("res://scripts/overlay_style.gd")
var legend: VBoxContainer   # tegnforklaringen under overleggsvalget
var _explored_share := -1.0   # M22: sist viste utforskede andel (endring → tegn overlegg og forekomster på nytt)

const TICKS_PER_SECOND := 20      # samme som sots::kTicksPerSecond
const MAX_TICKS_PER_FRAME := 40
const MAX_BACKLOG_SECONDS := 0.25  # mer etterslep enn dette tas ikke igjen
## Grafikk 1: folk fra people_atlas.png (tools/blender/build_people.py). Kolonne = retning * 6 + bilde,
## rad = type (0 mann, 1 kvinne, 2 gutt, 3 jente, 4 gammel mann, 5 gammel kone).
const PEOPLE_SHADER := preload("res://shaders/people.gdshader")
## Grafikk 2: bakketeksturer (tools/blender/build_ground.py), lagindeks = rekkefølgen her
const TERRAIN_SHADER := preload("res://shaders/terrain.gdshader")
const GROUND_TEXTURES := [
	preload("res://assets/ground/00_eng.png"), preload("res://assets/ground/01_barskog.png"),
	preload("res://assets/ground/02_lovskog.png"), preload("res://assets/ground/03_berg.png"),
	preload("res://assets/ground/04_lynghei.png"), preload("res://assets/ground/05_myr.png"),
	preload("res://assets/ground/06_strand.png"), preload("res://assets/ground/07_grus.png"),
	preload("res://assets/ground/08_jord.png"), preload("res://assets/ground/09_sno.png"),
	preload("res://assets/ground/10_vann.png"),
]
static var _ground_array: Texture2DArray   # felles for alle daler (lages første gang)
const PEOPLE_ATLAS := preload("res://assets/people_atlas.png")
const PEOPLE_MASK := preload("res://assets/people_mask.png")   # M58: rød = hår, grønn = hud
const PERSON_SIZE := 1.5     # ruter som en atlascelle dekker (figuren ≈ en halv rute; ekte størrelse ville vært 0,4)
const STRIDE := 0.35         # ruter per gangbilde
const CHILD_AGE := 15.0
const ELDER_AGE := 60.0
var _prev_pos := PackedVector2Array()   # forrige posisjon per person (retning og gange)
## Jevn gange: posisjonene ved forrige og siste tick; figurene tegnes mellom dem etter hvor langt det er til neste
## tick (_acc). Bare når klokka gikk ett tick sist (på høy fart tegnes de der de er).
var _tick_prev := PackedVector2Array()
var _tick_cur := PackedVector2Array()
var _pos_tick := -1
var _tick_step := 0
var draw_pos := PackedVector2Array()    # der folk tegnes denne framen (figurer, bæring, ringer)
## Rundere stier: figuren følger posisjonen med et lite etterslep, så knekkene i rutestiene (8 retninger) rundes av.
## Bare tegning; etterslepet er fast i ruter (raten følger farten), og hopp over 2 ruter tas straks.
const CORNER_RATE := 10.0
var _shown := PackedVector2Array()
var interp_pos := PackedVector2Array()   # mellom tickene, før avrundingen (testene)
var _dir := PackedInt32Array()          # 0 = øst, så med klokka i steg på 45°
var _walked := PackedFloat32Array()     # tilbakelagt strekning (gangbilde)
var _anim_time := 0.0                   # arbeidsbildet veksler med tiden
const COLOR_LOG := Color(0.58, 0.40, 0.21)
const COLOR_FIREWOOD := Color(0.70, 0.50, 0.30)
const COLOR_GRAIN := Color(0.90, 0.78, 0.35)
const COLOR_STONE := Color(0.62, 0.62, 0.60)
const COLOR_HAY := Color(0.72, 0.74, 0.38)
const COLOR_CHEESE := Color(0.95, 0.85, 0.45)
const COLOR_GRASS := Color(0.40, 0.62, 0.25)   # M10: slått gras som bæres
const COLOR_HUNGRY := Color(0.95, 0.25, 0.20)
const COLOR_COLD := Color(0.35, 0.65, 1.0)
const COLOR_WARN := Color(1.0, 0.45, 0.35)
const EVENT_SECONDS := 10.0          # hendelser står i varsellinja så lenge

var valley: SotsValley
var settlement: SotsSettlement = null
var selected := -1
var speed := 1
var _last_speed := 1
var _acc := 0.0
var _settle_mode := false
var _debug := false
var _info_timer := 0.0
var _dragging := false
var _placing := ""                 # byggtype som plasseres, "" = ingen
var _types := {}                   # id → {id, name, w, h, cost_timber}
var _selected_building := -1
var _object_image: Image
var _preview_tile := Vector2i(-1, -1)
var _place_w := 0                  # M11: valgt bredde og dybde (typens grenser), snudd og grunnmur
var _place_d := 0
var _place_turned := false
var _place_foundation := false     # (ubrukt fra M25: valgene står i _plan_options)
# M25: byggeplan – tomta merkes (dra med musa), så velges valgene i planvinduet før «Bygg»
var _plan_options := {}            # byggtype → valgte valg (bitsett, som i SotsSettlement)
var _plan_active := false
var _plan_tile := Vector2i.ZERO
var _plan_size := Vector2i.ZERO
var _marking := false              # venstre knapp holdes nede: tomta merkes
var _mark_from := Vector2i.ZERO
var _mark_to := Vector2i.ZERO
# v0.68: tomt med vegger – hver dragning er én vegg langs rutekantene (hjørnepunkter); når veggene lukker et
# område, blir det tomta. Åker og eng kan få hvilken som helst form, hus rektangel, L eller T.
var walls: Array = []              # [Vector2i, Vector2i] per vegg
var _wall_from := Vector2i.ZERO
var _wall_to := Vector2i.ZERO
var _rect_mark := false            # Shift (eller typer uten form): tomta merkes som rektangel
var _plan_mask := PackedByteArray()   # tomtas form i planen (tom = hele rektangelet)
var _plan_extends := -1            # v0.69: planen er et påbygg til dette bygget (-1 = eget bygg)
const WALL_MAX := 40               # lengste vegg i ruter
var plan_checks := {}              # valg-bit → CheckBox
var _events: Array = []            # [{text, left}] siste hendelser, nyeste sist
var _game_over_shown := false
var world_meta := {}               # {seed, options} fra kartvisningen, lagres med bygda
var scenario := {}                 # M46: scenariet for den første bygda ({} = fri bygd)
var last_load_error := ""
var _saved_tick := -1              # tick ved siste lagring
var _autosaved_year := -1
var _speed_before_pause := 1
var _pending_leave := Callable()
const UiDrag := preload("res://scripts/ui_drag.gd")   # flyttbare vinduer
const EDGE_MARGIN := 25.0                   # M20: kantknappene vises når man ser så nær kanten (ruter)
const NEIGHBOUR_TEXT := {
	Vector2i(0, -1): "▲ Valley to the north", Vector2i(0, 1): "▼ Valley to the south",
	Vector2i(-1, 0): "◀ Valley to the west", Vector2i(1, 0): "▶ Valley to the east",
}
var neighbours: Array[Vector2i] = []        # M20: retninger med nabodal (settes av kartvisningen før _ready)
var neighbour_known := false                # M37: nabodal som bygda har utforsket (hele dalen er kjent)
var save_extras := Callable()               # M38: gir de andre bygdene ved lagring (fra kartvisningen)
## M37: retningene i kjernen (0 nord, 1 nordøst … 7 nordvest; y peker sørover)
const NEIGHBOUR_DIRS: Array[Vector2i] = [Vector2i(0, -1), Vector2i(1, -1), Vector2i(1, 0), Vector2i(1, 1),
	Vector2i(0, 1), Vector2i(-1, 1), Vector2i(-1, 0), Vector2i(-1, -1)]
var home_dir := ""                          # M20: retning til bygda som venter ("" = ingen bygd venter)
var start_camera := Vector2(-1, -1)         # M20: kameraets start (fortsetter fra dalen man kom fra)
var start_zoom := Vector2(0.8, 0.8)
var edge_buttons := {}                      # retning → Button
var home_button: Button
var buy_cow_button: Button                   # M21
var float_button: Button                     # M56: hogsten fløter tømmeret
var graves_button: Button                     # livshistorie: de gravlagte på gravplassen
var refit_button: MenuButton                  # v0.86: bygg om (legg til valg)
var _refit_bits: Array = []                   # valgbitene i refit_button-menyen
var portraits: PortraitCache                 # M58: tegner og husker portrettene
var portrait_panel: PortraitPanel            # M58: det store portrettet
var portrait_picture: TextureRect            # M58: portrettet i personvinduet
var portrait_text: Label                     # M58: beskrivelsen ved siden av det
var portrait_live: PortraitLive               # M58: blunk og pust oppå det ene av dem
var _figures: Array = []                     # M58: [farge, barhodet] per person på kartet
var _figure_next := 0
var _rig_data: Dictionary = {}
var _portrait_of: Array = []                 # [person, look_key]: beskrivelsen regnes bare ut når bildet endres
var life_panel: PanelContainer                # livshistorie for én person (eller lista over graver)
var _life_title: Label
var _life_box: VBoxContainer
var life_person := -1                         # den som vises (-1 = lista over graver)
var _cow_price := 60
var _sheep_price := 20   # M31
var _animal_prices := {"ku": 60, "sau": 20, "geit": 15, "gris": 25, "hest": 80}   # M35: pris i korn per dyreart
## M35: dyreartene i fjøsene – entall, flertall og når de får unger
const ANIMAL_ONE := {"ku": "cow", "sau": "sheep", "geit": "goat", "gris": "pig", "hest": "horse"}
const ANIMAL_MANY := {"ku": "Cows", "sau": "Sheep", "geit": "Goats", "gris": "Pigs", "hest": "Horses"}
const ANIMAL_NOTE := {"sau": "Lambs on day 61, shorn on day 71", "geit": "Kids on day 61, milked like cows (half as much)",
	"gris": "Piglets on day 61, slaughtered down to two on day 196", "hest": "Foals on day 61; each horse makes sowing and reaping 10 % faster"}
const LOG_FACES := 200                      # M58: de nyeste hendelsene vises som rader med portretter
const BOOK_FACE := Vector2i(96, 120)
const LOG_MAX := 2000                       # hendelsesloggen: så mange hendelser huskes
var event_log: Array[Dictionary] = []       # {date, text}, eldste først (siden bygda ble åpnet)
var log_panel: PanelContainer
var priority_panel: PanelContainer   # M24: arbeidsprioriteter
var _priority_buttons: Array = []    # per slag: [Av, Lav, Vanlig, Høy]
var _priority_grid: GridContainer
var trade_panel: PanelContainer      # M39: handel med nabolandet
var windows_row2: HBoxContainer      # M39: andre knapperad (Prioriteter, Handel, Tinget)
var ting_panel: PanelContainer       # M40: bygdeloven og tinget
var goals_panel: PanelContainer      # M46: målene
var book_panel: PanelContainer       # M50: bygdeboka
var book: Dictionary = {}            # M50: boka som vises nå (VillageBook.build)
var _book_tabs: TabContainer
var _book_status: Label
var _book_title: Label
var _goals_text: Label
var stats_panel: PanelContainer       # v0.96: statistikken (T)
var stats_graph: StatsGraph
var _stats_checks: Array[CheckBox] = []
var _stats_text: Label
var _stats_last_day := -1
var _stats_on := [true, true, true, false, false, false, false]   # STATS_SERIES som vises
var _ting_text: Label
var _policy_buttons: Array = []
var _heir_button: Button   # M54
var _holiday_checks: Array = []   # M55: jul, sankthans, slåttegilde
const HOLIDAY_NAMES := ["Yule", "Midsummer bonfire", "Haymaking feast"]
const HOLIDAY_HELP := [
	"Days 263–269: seven days of rest – only food, firewood, animals and funerals. Ale needs 2 grain per adult (brewed on day 256) and food for 30 days, or it is a poor Yule (−8 mood for 20 days). A good Yule gives +15 mood that fades after.",
	"Day 79: a day off with a bonfire by the water, +6 mood.",
	"The first dry day after all the hay is in (from day 131): a day off and +8 mood. Costs 1 cheese or meat per household.",
]
const POLICY_NAMES := ["No law", "Dugnad", "Poor relief", "Church duty"]
const POLICY_HELP := [
	"No law: no effect.",
	"Dugnad (shared unpaid work): building, repairs and clearing go 15 % faster, but everyone gets −4 mood.",
	"Poor relief: cottars get +8 mood, farmers −3.",
	"Church duty: the church gives +12 instead of +8, but those who live too far from the church get −4.",
]
var _trade_grid: GridContainer
var _trade_head: Label
var _horse_label: Label   # M42
var _horse_spin: SpinBox
var _trade_rows := {}                # vareindeks → {mode: [Av, Selg, Kjøp], level: SpinBox, stock: Label, price: Label}
const TRADE_MODES := ["Off", "Sell", "Buy"]
var _log_text: Label
var _log_rows: VBoxContainer                 # M58: de nyeste hendelsene med portretter
var _log_old: Label                          # … og resten som tekst
var _event_faces: HBoxContainer              # M58: portretter under varsellinja

@onready var terrain: Sprite2D = $Terrain
@onready var objects: Sprite2D = $Objects
@onready var overlay: Sprite2D = $Overlay
@onready var markers: Node2D = $Markers
@onready var camera: Camera2D = $Camera
@onready var overlay_pick: OptionButton = $UI/Panel/VBox/OverlayPick
@onready var info: Label = $UI/Panel/VBox/InfoBox/Info
@onready var hover: Label = $UI/Hover
@onready var settlers: MultiMeshInstance2D = $Settlers
@onready var settle_button: Button = $UI/Panel/VBox/Settle
@onready var status: Label = $UI/Panel/VBox/Status
@onready var clock: Label = $UI/Panel/VBox/Clock
@onready var speed_row: HBoxContainer = $UI/Panel/VBox/Speed
@onready var person_panel: PanelContainer = $UI/Person
@onready var person_text: Label = $UI/Person/VBox/Body/Inset/Content/Text
@onready var person_title: Label = $UI/Person/VBox/Header/Title
@onready var family_box: VBoxContainer = $UI/Person/VBox/Body/Inset/Content/Family
@onready var buildings_layer: Node2D = $Buildings
var animals_layer: Node2D   # spilletest: kyr og sauer som rusler (lages i _ready, over byggene)
const ANIMALS_LAYER := preload("res://scripts/animals_layer.gd")
const SOUND_PLAYER := preload("res://scripts/sound_player.gd")   # M41
var sound: Node = null   # M41: lydene i dalen
@onready var carry_layer: Node2D = $Carry
@onready var preview: Node2D = $Preview
@onready var build_menu: GridContainer = $UI/BuildBar/VBox/BuildMenu
@onready var build_bar: PanelContainer = $UI/BuildBar
@onready var build_tabs: HBoxContainer = $UI/BuildBar/VBox/Tabs
@onready var windows_row: HBoxContainer = $UI/Panel/VBox/Windows
@onready var building_panel: PanelContainer = $UI/Building
@onready var building_text: Label = $UI/Building/VBox/Body/Inset/Text
@onready var building_title: Label = $UI/Building/VBox/Header/Title
@onready var workers_row: HBoxContainer = $UI/Building/VBox/Actions/Workers
@onready var resources: Label = $UI/Resources
@onready var warnings: Label = $UI/Warnings
@onready var game_over_panel: PanelContainer = $UI/GameOver
@onready var family_tree_panel: PanelContainer = $UI/FamilyTree
@onready var family_tree_rows: VBoxContainer = $UI/FamilyTree/VBox/Rows
@onready var pause_panel: PanelContainer = $UI/Pause
@onready var pause_note: Label = $UI/Pause/VBox/Note
@onready var load_list: VBoxContainer = $UI/Pause/VBox/LoadList
var save_name: LineEdit   # navnet på neste lagring (tomt = dato og tid)
@onready var confirm: ConfirmationDialog = $UI/Confirm
@onready var overview_panel: PanelContainer = $UI/Overview
@onready var demolish_button: Button = $UI/Building/VBox/Actions/Demolish
@onready var plan_panel: PanelContainer = $UI/Plan                       # M25
@onready var plan_title: Label = $UI/Plan/VBox/Header/Title
@onready var plan_text: Label = $UI/Plan/VBox/Body/Inset/Text
@onready var plan_build_button: Button = $UI/Plan/VBox/Actions/Row/Build
@onready var plan_discard_button: Button = $UI/Plan/VBox/Actions/Row/Discard


## Kalles før scenen legges inn i treet
func setup(v: SotsValley) -> void:
	valley = v


## Dalens rute på kontinentet
func cell() -> Vector2i:
	var i := valley.get_info()
	return Vector2i(i["cx"], i["cy"])


## Til kontinentkartet: en levende bygd holdes i gang (skjult og stoppet), ellers lukkes dalen
func leave_to_map() -> void:
	if settlement != null and not settlement.is_game_over():
		to_map.emit()
	else:
		confirm_leave(func(): closed.emit())


## Skjuler eller viser dalen; skjult dal går ikke (ingen prosess eller input)
func set_active(on: bool) -> void:
	visible = on
	$UI.visible = on
	process_mode = Node.PROCESS_MODE_INHERIT if on else Node.PROCESS_MODE_DISABLED
	if on:
		camera.make_current()


func _ready() -> void:
	for o in OVERLAYS:
		overlay_pick.add_item(o[0])
	overlay_pick.item_selected.connect(func(_i): _update_overlay(); markers.queue_redraw())
	legend = VBoxContainer.new()
	legend.visible = false
	overlay_pick.get_parent().add_child(legend)
	overlay_pick.get_parent().move_child(legend, overlay_pick.get_index() + 1)
	$UI/Panel/VBox/Back.pressed.connect(leave_to_map)
	markers.draw.connect(_draw_markers)
	settle_button.pressed.connect(func():
		_settle_mode = true
		status.text = "Left-click where the settlement should be.")
	$UI/Panel/VBox/Speed/Pause.pressed.connect(func(): set_speed(0))
	$UI/Panel/VBox/Speed/X1.pressed.connect(func(): set_speed(1))
	$UI/Panel/VBox/Speed/X3.pressed.connect(func(): set_speed(3))
	$UI/Panel/VBox/Speed/X10.pressed.connect(func(): set_speed(10))
	$UI/Building/VBox/Actions/Workers/Minus.pressed.connect(func(): _change_workers(-1))
	$UI/Building/VBox/Actions/Workers/Plus.pressed.connect(func(): _change_workers(1))
	$UI/Building/VBox/Header/Close.pressed.connect(func(): select_building(-1))
	$UI/Person/VBox/Header/Close.pressed.connect(func(): select_person(-1))
	$UI/GameOver/VBox/Back.pressed.connect(func(): confirm_leave(func(): closed.emit()))
	demolish_button.pressed.connect(_ask_demolish)
	$UI/Panel/VBox/Windows/OverviewButton.pressed.connect(func(): show_overview(not overview_panel.visible))
	$UI/Overview/VBox/Header/Close.pressed.connect(func(): show_overview(false))
	$UI/Pause/VBox/Resume.pressed.connect(func(): show_pause_menu(false))
	save_name = LineEdit.new()
	save_name.placeholder_text = "Name of the save (empty = date and time)"
	save_name.select_all_on_focus = true
	$UI/Pause/VBox.add_child(save_name)
	$UI/Pause/VBox.move_child(save_name, $UI/Pause/VBox/Save.get_index())
	save_name.text_submitted.connect(func(_t): $UI/Pause/VBox/Save.pressed.emit())
	$UI/Pause/VBox/Save.pressed.connect(func():
		var path := save_now(SaveGame.new_path(save_name.text))
		save_name.release_focus()
		pause_note.text = "Saved as «%s»." % path.get_file().get_basename() if path != "" else "Saving failed.")
	$UI/Pause/VBox/Load.pressed.connect(_show_load_list)
	$UI/Pause/VBox/Continent.pressed.connect(func():
		show_pause_menu(false)
		leave_to_map())
	$UI/Pause/VBox/MainMenu.pressed.connect(func(): confirm_leave(func(): to_main_menu.emit()))
	confirm.confirmed.connect(func():
		var action := _pending_leave
		_pending_leave = Callable()
		if action.is_valid():
			action.call())
	$UI/Person/VBox/Actions/Tree.pressed.connect(func(): show_family_tree(selected))
	$UI/FamilyTree/VBox/Close.pressed.connect(func(): show_family_tree(-1))
	carry_layer.draw.connect(_draw_carry)
	preview.draw.connect(_draw_preview)
	# Knappene skal ikke ta tastaturfokus: ellers spiser de mellomrom (pause) og Esc
	for b in find_children("*", "BaseButton", true, false):
		(b as BaseButton).focus_mode = Control.FOCUS_NONE
	camera.make_current()
	terrain.texture = ImageTexture.create_from_image(valley.get_terrain_image())
	terrain.material = terrain_material(valley)
	set_object_image(valley.get_object_image())
	camera.position = Vector2(valley.get_width(), valley.get_height()) * 0.5
	buildings_layer.map_size = Vector2(valley.get_width(), valley.get_height())   # M10: værsløret
	animals_layer = ANIMALS_LAYER.new()
	add_child(animals_layer)
	sound = SOUND_PLAYER.new()   # M41
	sound.view = self
	add_child(sound)
	move_child(animals_layer, buildings_layer.get_index() + 1)
	# Feilliste: folk og dyr går under trekronene – trærne tegnes over dem, men under overlegg og markører
	move_child(objects, carry_layer.get_index())
	move_child(overlay, objects.get_index())
	move_child(markers, overlay.get_index())
	camera.zoom = start_zoom
	if start_camera.x >= 0.0:
		camera.position = start_camera
	_update_object_detail()
	_make_edge_buttons()
	buy_cow_button = Button.new()   # M21: i byggpanelet, over «Riv»
	buy_cow_button.visible = false
	buy_cow_button.focus_mode = Control.FOCUS_NONE
	buy_cow_button.pressed.connect(func():
		if settlement != null and _selected_building >= 0:
			settlement.buy_cow(_selected_building))
	$UI/Building/VBox/Actions.add_child(buy_cow_button)
	$UI/Building/VBox/Actions.move_child(buy_cow_button, $UI/Building/VBox/Actions/Gap.get_index())
	float_button = Button.new()   # M56: fløting fra tømmerhogsten
	float_button.visible = false
	float_button.focus_mode = Control.FOCUS_NONE
	float_button.pressed.connect(func():
		if settlement != null and _selected_building >= 0:
			var fb: Dictionary = settlement.get_buildings()[_selected_building]
			set_float_logs(_selected_building, not fb.get("float_logs", false)))
	$UI/Building/VBox/Actions.add_child(float_button)
	$UI/Building/VBox/Actions.move_child(float_button, $UI/Building/VBox/Actions/Gap.get_index())
	refit_button = MenuButton.new()   # v0.86: legg til et byggevalg på et ferdig bygg
	refit_button.text = "Improve …"
	refit_button.visible = false
	refit_button.flat = false
	refit_button.focus_mode = Control.FOCUS_NONE
	refit_button.about_to_popup.connect(_fill_refit_menu)
	refit_button.get_popup().id_pressed.connect(func(i: int): start_refit(_selected_building, int(_refit_bits[i])) if i < _refit_bits.size() else null)
	$UI/Building/VBox/Actions.add_child(refit_button)
	$UI/Building/VBox/Actions.move_child(refit_button, $UI/Building/VBox/Actions/Gap.get_index())
	graves_button = Button.new()   # livshistorie: gravplassen viser de gravlagte
	graves_button.text = "The buried …"
	graves_button.visible = false
	graves_button.focus_mode = Control.FOCUS_NONE
	graves_button.pressed.connect(func(): show_graves(_selected_building))
	$UI/Building/VBox/Actions.add_child(graves_button)
	$UI/Building/VBox/Actions.move_child(graves_button, $UI/Building/VBox/Actions/Gap.get_index())
	var life_button := Button.new()   # livshistorie i personvinduet
	life_button.name = "Life"
	life_button.text = "Life story"
	life_button.focus_mode = Control.FOCUS_NONE
	life_button.pressed.connect(func(): show_life(selected))
	$UI/Person/VBox/Actions.add_child(life_button)
	_make_log_panel()
	_make_priority_panel()
	_make_trade_panel()   # M39
	_make_ting_panel()    # M40
	_make_goals_panel()   # M46
	_make_stats_panel()   # v0.96
	warnings.mouse_filter = Control.MOUSE_FILTER_STOP   # v0.96: klikk går til stedet
	warnings.gui_input.connect(_on_warnings_input)
	_make_book_panel()    # M50
	_make_life_panel()
	_make_portraits()     # M58
	_make_demolish_dialog()
	_make_plan_panel()
	for p in [overview_panel, log_panel, priority_panel, family_tree_panel, trade_panel, ting_panel, goals_panel, stats_panel]:
		_dock_left(p)
	for p in [$UI/Panel, $UI/Person, $UI/Building, $UI/GameOver, $UI/FamilyTree, $UI/Pause, $UI/Overview, log_panel,
			priority_panel, plan_panel, trade_panel, ting_panel, goals_panel, stats_panel, book_panel, portrait_panel]:
		UiDrag.make_draggable(p)
	_update_info()
	markers.queue_redraw()


## M20: knapper midt på skjermkantene til nabodalene, og «Tilbake til bygda» i panelet
func _make_edge_buttons() -> void:
	for d in neighbours:
		var b := Button.new()
		b.text = NEIGHBOUR_TEXT[d]
		b.focus_mode = Control.FOCUS_NONE
		b.visible = false
		var dir: Vector2i = d
		b.pressed.connect(func(): to_neighbour.emit(dir, camera.position))
		$UI.add_child(b)
		edge_buttons[d] = b
	home_button = Button.new()
	home_button.focus_mode = Control.FOCUS_NONE
	home_button.pressed.connect(func(): home_requested.emit())
	$UI/Panel/VBox.add_child(home_button)
	$UI/Panel/VBox.move_child(home_button, 1)
	set_home_dir(home_dir)
	_update_edge_buttons()


func set_home_dir(text: String) -> void:
	home_dir = text
	if home_button != null:
		home_button.text = ("To the other settlement (%s)" if settlement != null else "Back to the settlement (%s)") % text
		home_button.visible = text != ""


## Den synlige delen av dalen (ruter)
func visible_rect() -> Rect2:
	var half := get_viewport_rect().size / (2.0 * camera.zoom)
	return Rect2(camera.position - half, half * 2.0)


## Retningene der man ser kanten av dalen
func edges_in_view() -> Array[Vector2i]:
	var r := visible_rect()
	var out: Array[Vector2i] = []
	if r.position.y < EDGE_MARGIN:
		out.append(Vector2i(0, -1))
	if r.end.y > valley.get_height() - EDGE_MARGIN:
		out.append(Vector2i(0, 1))
	if r.position.x < EDGE_MARGIN:
		out.append(Vector2i(-1, 0))
	if r.end.x > valley.get_width() - EDGE_MARGIN:
		out.append(Vector2i(1, 0))
	return out


func _update_edge_buttons() -> void:
	if edge_buttons.is_empty():
		return
	var shown := edges_in_view()
	var vs := get_viewport_rect().size
	for d in edge_buttons:
		var b: Button = edge_buttons[d]
		b.visible = d in shown
		if not b.visible:
			continue
		var sz := b.get_combined_minimum_size()
		var pos := Vector2((vs.x - sz.x) * 0.5, (vs.y - sz.y) * 0.5)
		if d.y < 0:
			pos.y = 48.0   # under ressurslinja
		elif d.y > 0:
			pos.y = vs.y - sz.y - 40.0
			if build_bar.visible and pos.x < build_bar.get_rect().end.x:
				pos.y = build_bar.get_rect().position.y - sz.y - 8.0
		elif d.x < 0:
			var pr: Rect2 = $UI/Panel.get_rect()   # til høyre for panelet om det står i veien (det kan flyttes)
			pos.x = pr.end.x + 8.0 if pr.position.x < 200.0 and pr.position.y < pos.y + sz.y and pr.end.y > pos.y else 8.0
		else:
			pos.x = vs.x - sz.x - 8.0
		b.position = pos


## Grafikk 2: bakken tegnes med teksturer etter dalens lag (shaders/terrain.gdshader)
static func terrain_material(v: SotsValley) -> ShaderMaterial:
	if _ground_array == null:
		var imgs: Array[Image] = []
		for t in GROUND_TEXTURES:
			var img: Image = (t as Texture2D).get_image()
			img.convert(Image.FORMAT_RGBA8)
			img.generate_mipmaps()
			imgs.append(img)
		_ground_array = Texture2DArray.new()
		_ground_array.create_from_images(imgs)
	var m := ShaderMaterial.new()
	m.shader = TERRAIN_SHADER
	m.set_shader_parameter("ground_tex", _ground_array)
	m.set_shader_parameter("tile_m", float(v.get_info()["tile_m"]))
	for pair in [["ground_map", "ground"], ["veg_map", "vegetation"], ["density_map", "tree_density"], ["height_map", "height_m"],
			["flow_map", "flow"]]:   # M57: vannføringen avgjør hvilke elver som fryser
		m.set_shader_parameter(pair[0], ImageTexture.create_from_image(v.get_layer_image(pair[1])))
	return m


## Trær og steinblokker. Bildet kommer fra dalen før bosetting, og fra bosettingen etterpå.
func set_object_image(img: Image) -> void:
	_object_image = img
	objects.texture = ImageTexture.create_from_image(img)
	(objects.material as ShaderMaterial).set_shader_parameter("object_map", objects.texture)


## Sprites når én rute er minst 4 piksler, ellers flat farge
func _update_object_detail() -> void:
	(objects.material as ShaderMaterial).set_shader_parameter("detail", 1.0 if camera.zoom.x >= 4.0 else 0.0)


## Starter en bosetting ved ruta (eller nærmeste egnede rute). false om det ikke går.
func settle_at(tile: Vector2i) -> bool:
	var s := SotsSettlement.new()
	var data := PeopleData.load_all()
	if not scenario.is_empty():   # M46: folk, varer, første år og målene
		data["scenario"] = scenario
		data["goals"] = Scenarios.goals_for(scenario)
	if not s.start(valley, tile.x, tile.y, data, int(valley.get_info()["seed"])):
		status.text = "Cannot settle here: too little connected land nearby."
		return false
	_begin(s)
	status.text = "The settlement was founded at (%d, %d)." % [s.get_origin().x, s.get_origin().y]
	return true


## M38: datterbygd – nybyggerne og startlageret kommer fra morbygda (mother). false om det ikke går.
func found_daughter_at(tile: Vector2i, mother: SotsSettlement) -> bool:
	var s := SotsSettlement.new()
	if not s.found_daughter(valley, tile.x, tile.y, PeopleData.load_all(), int(valley.get_info()["seed"]), mother):
		status.text = "Cannot found a daughter settlement here: too little connected land, or too few people in the mother settlement."
		return false
	_begin(s)
	status.text = "The daughter settlement was founded at (%d, %d)." % [s.get_origin().x, s.get_origin().y]
	return true


## M38: dalen har hav (grunntype 0), så skip kan nå den
func has_sea() -> bool:
	var img: Image = valley.get_layer_image("ground")
	for y in range(0, img.get_height(), 8):
		for x in range(0, img.get_width(), 8):
			if is_zero_approx(img.get_pixel(x, y).r):
				return true
	return false


## M38: klokka går i bakgrunnen mens en annen bygd vises (hendelsene havner i loggen)
func background_step(n: int) -> void:
	if settlement == null or settlement.is_game_over() or n <= 0:
		return
	settlement.step(n)
	_collect_events()


## Laster en lagret bosetting i denne dalen. false (og last_load_error) om bytene ikke passer;
## bygda som eventuelt går, beholdes da.
func load_settlement(bytes: PackedByteArray) -> bool:
	var s := SotsSettlement.new()
	if not s.load_state(valley, PeopleData.load_all(), bytes):
		last_load_error = s.get_load_error()
		status.text = "Could not load: %s." % last_load_error
		return false
	_begin(s)
	_saved_tick = s.get_tick()
	_autosaved_year = int(s.get_calendar()["year"])
	set_speed(0)
	status.text = "The settlement is loaded."
	if s.was_rebased():   # lagret med en eldre dalgenerator: trær og veier er lagt på nytt etter dalen
		status.text = "The settlement is loaded. The valley is now made a little differently than when it was saved, so trees and paths have been laid out again."
	return true


## Lagrer bygda (standard: ny fil med dato og tid). Gir filstien, eller "" om noe gikk galt.
func save_now(path := "") -> String:
	if settlement == null:
		return ""
	if path == "":
		path = SaveGame.new_path()
	var i := valley.get_info()
	var info := {
		"seed": world_meta.get("seed", 0), "options": world_meta.get("options", {}),
		"valley_x": i["cx"], "valley_y": i["cy"], "tick": settlement.get_tick(),
		"settlement": settlement.save_state(),
	}
	if save_extras.is_valid():   # M38: de andre bygdene
		info["villages"] = save_extras.call(self)
	if SaveGame.save(path, info) != OK:
		return ""
	_saved_tick = settlement.get_tick()
	return path


## Gjør action straks om bygda er lagret (eller tom), ellers etter bekreftelse
func confirm_leave(action: Callable) -> void:
	if settlement == null or settlement.is_game_over() or settlement.get_tick() == _saved_tick:
		action.call()
		return
	_pending_leave = action
	confirm.popup_centered()


func show_pause_menu(on: bool) -> void:
	if on == pause_panel.visible:
		return
	pause_panel.visible = on
	load_list.visible = false
	pause_note.text = ""
	$UI/Pause/VBox/Save.disabled = settlement == null
	if on:
		_speed_before_pause = speed
		set_speed(0)
	else:
		set_speed(_speed_before_pause)


func _show_load_list() -> void:
	for c in load_list.get_children():
		load_list.remove_child(c)
		c.queue_free()
	var saves := SaveGame.list()
	pause_note.text = "No saves yet." if saves.is_empty() else ""
	for e in saves:
		var row := HBoxContainer.new()
		var b := Button.new()
		b.text = SaveGame.describe(e)
		b.focus_mode = Control.FOCUS_NONE
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.pressed.connect(func(): confirm_leave(func(): load_requested.emit(e)))
		row.add_child(b)
		if e["name"] != "Autosave":   # slett: første klikk spør, andre sletter
			var del := Button.new()
			del.text = "Delete"
			del.focus_mode = Control.FOCUS_NONE
			del.pressed.connect(func():
				if del.text == "Delete":
					del.text = "Sure?"
					return
				SaveGame.remove(e["path"])
				_show_load_list()
				pause_note.text = "«%s» has been deleted." % e["name"])
			row.add_child(del)
		load_list.add_child(row)
	load_list.visible = not saves.is_empty()


## Felles for ny og lastet bosetting: tegning, byggemeny og paneler
func _begin(s: SotsSettlement) -> void:
	settlement = s
	settlement.set_neighbour_dirs(neighbour_mask())   # M37: utforskeren kan dra dit
	settled.emit()   # M38
	_explored_share = -1.0
	_settle_mode = false
	settle_button.visible = false
	clock.visible = true
	speed_row.visible = true
	set_object_image(s.get_object_image())
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_2D
	mm.use_custom_data = true
	mm.use_colors = true   # M58: hår og hud
	var quad := QuadMesh.new()
	quad.size = Vector2(PERSON_SIZE, -PERSON_SIZE)   # negativ høyde: bildets øverste rad er nord (QuadMesh har Y opp)
	mm.mesh = quad
	mm.instance_count = s.get_person_count()
	settlers.multimesh = mm
	var sm := ShaderMaterial.new()
	sm.shader = PEOPLE_SHADER
	sm.set_shader_parameter("atlas", PEOPLE_ATLAS)
	sm.set_shader_parameter("mask", PEOPLE_MASK)
	_figures.clear()
	settlers.material = sm
	_prev_pos = PackedVector2Array()
	_tick_cur = PackedVector2Array()
	_pos_tick = -1
	_dir = PackedInt32Array()
	_walked = PackedFloat32Array()
	_acc = 0.0
	_update_settlers()
	_build_menu()
	resources.visible = true
	warnings.visible = true
	windows_row.visible = true
	if windows_row2 != null:
		windows_row2.visible = true   # M39
	_cow_price = int(s.get_overview().get("cow_price", 60))   # M21
	_sheep_price = int(s.get_overview().get("sheep_price", 20))
	var ov0: Dictionary = s.get_overview()
	_animal_prices = {"ku": _cow_price, "sau": _sheep_price, "geit": int(ov0.get("goat_price", 15)),
		"gris": int(ov0.get("pig_price", 25)), "hest": int(ov0.get("horse_price", 80))}
	refresh_buildings()


## «Tømmer: 30   Ved: 40 (12 dager)   Stein: 0   Bord: 0   Korn: 900 (85 dager)   Mel: 0   Høy: 0   Ost: 0   Fisk: 0   Kjøtt: 0   Kyr: 4   Folk: 50».
## Dagene regnes av all ved og all mat (korn, mel, ost og fisk) i bygda (også i stakker, skjul, hus og det som bæres).
func resources_text() -> String:
	var st: Dictionary = settlement.get_stock_totals()
	var ov: Dictionary = settlement.get_overview()
	# v0.96: linja er delt i grupper – folk, mat (all mat samlet først, dagene gjelder all mat), brensel, byggevarer,
	# håndverk og dyr; varer bygda ikke har noe av, vises ikke utenom de faste
	var food := 0
	for k in FOOD_KEYS:
		food += int(st.get(k[0], 0))
	var groups: Array[String] = []
	groups.append("People: %d" % settlement.get_alive_count())
	var fd := "Food: %d%s (grain %d, potatoes %d, flour %d, cheese %d, fish %d, meat %d" % [
		food, _days(ov["food_days"]), st["korn"], st["poteter"], st["mel"], st["ost"], st["fisk"], st["kjott"]]
	if int(st.get("torrfisk", 0)) > 0:   # M48
		fd += ", stockfish %d" % st["torrfisk"]
	groups.append(fd + ")")
	var fuel := "Firewood: %d%s" % [st["ved"], _days(ov["firewood_days"])]
	if int(st.get("kull", 0)) > 0:   # M49
		fuel += "  Charcoal: %d" % st["kull"]
	groups.append(fuel)
	var mat := "Timber: %d  Stone: %d  Planks: %d" % [st["tommer"], st["stein"], st["bord"]]
	if int(st.get("tjaere", 0)) > 0:
		mat += "  Tar: %d" % st["tjaere"]
	groups.append(mat)
	var craft: Array[String] = []   # M28, M30, M31, M35
	for pair in [["myrmalm", "Ore"], ["jern", "Iron"], ["lin", "Flax"], ["klaer", "Clothes"], ["ull", "Wool"], ["skinn", "Hides"]]:
		if int(st.get(pair[0], 0)) > 0:
			craft.append("%s: %d" % [pair[1], st[pair[0]]])
	if not craft.is_empty():
		groups.append("  ".join(craft))
	var animals := "Cows: %d  Hay: %d" % [ov["cows"], st["hoy"]]
	for pair in [["sheep", "Sheep"], ["goats", "Goats"], ["pigs", "Pigs"], ["horses", "Horses"]]:
		if int(ov.get(pair[0], 0)) > 0:
			animals += "  %s: %d" % [pair[1], ov[pair[0]]]
	groups.append(animals)
	return "   |   ".join(groups)


## « (12 dager)», tom når forbruket er 0
## Små mengder med to desimaler, så et lite forbruk ikke vises som 0
static func amount_text(v: float) -> String:
	return "%.2f" % v if v > 0.0 and v < 0.95 else "%.1f" % v


static func _days(d: float) -> String:
	return "" if d < 0.0 else " (%d days)" % floori(d)


## Vinduene «Bygda», «Hendelser», «Prioriteter» og slektstreet står inntil hovedpanelet (venstre kant), ett om gangen
func _dock_left(panel: Control) -> void:
	var w := panel.offset_right - panel.offset_left
	panel.set_anchors_preset(Control.PRESET_TOP_LEFT)
	panel.grow_horizontal = Control.GROW_DIRECTION_END
	panel.grow_vertical = Control.GROW_DIRECTION_END   # slektstreet vokser med portrettene
	panel.offset_left = 346.0
	panel.offset_top = 84.0   # under ressurslinja og varslene
	panel.offset_right = 346.0 + w
	panel.offset_bottom = 136.0


func _side_opened(panel: Control) -> void:
	var main_end: float = $UI/Panel.get_rect().end.x + 4.0   # hovedpanelet kan være bredere enn 346 px
	if panel.position.x < main_end:
		panel.position.x = main_end
	for p in [overview_panel, log_panel, priority_panel, family_tree_panel, life_panel, trade_panel, ting_panel, goals_panel,
			stats_panel]:
		if p != panel and p != null and p.visible:
			if p == family_tree_panel:
				show_family_tree(-1)
			else:
				p.visible = false


func show_overview(on: bool) -> void:
	overview_panel.visible = on and settlement != null
	if overview_panel.visible:
		_side_opened(overview_panel)
	if overview_panel.visible:
		_refresh_overview()


## v0.85: oversikten (B) i kategorier: [tittel, sammendrag, linjer]. Et klikk på en kategori viser linjene.
const FOOD_KEYS := [["korn", "grain"], ["mel", "flour"], ["poteter", "potatoes"], ["ost", "cheese"], ["fisk", "fish"],
	["torrfisk", "stockfish"], ["kjott", "meat"]]


func overview_sections() -> Array:
	if settlement == null:
		return []
	var o: Dictionary = settlement.get_overview()
	var st: Dictionary = settlement.get_stock_totals()
	var food := 0
	var parts: PackedStringArray = []
	for k in FOOD_KEYS:
		var n := int(st.get(k[0], 0))
		food += n
		if n > 0:
			parts.append("%s %d" % [k[1], n])
	var people: Array[String] = [
		"People: %d adults, %d children, %d elderly" % [o["adults"], o["children"], o["elders"]],
		"Houses: %d, beds %d (%d in use)" % [o["houses"], o["beds"], o["beds_used"]],
		"Homeless: %d" % o["homeless"],
		"Mood: %d %% on average, %d grieving" % [roundi(float(o["mood_avg"]) * 100.0), o["grieving"]],
		"Unhappy households: %d" % o["unhappy_households"],
		"This year: %d births, %d deaths, %d moved in, %d moved away" % [o["births_year"], o["deaths_year"],
			o["moved_in_year"], o["moved_out_year"]],
		"Sick now: %d%s, died of sickness this year: %d" % [o.get("sick", 0),   # M51
			" (epidemic)" if o.get("epidemic", false) else "", o.get("sick_deaths_year", 0)],
		"Buried: %d, unburied: %d%s" % [o["buried"], o["unburied"],
			" (%d rotting)" % o["rotting"] if int(o["rotting"]) > 0 else ""],
		home_text(o),
		clothes_text(o),
	]
	var food_lines: Array[String] = [
		"Food: %d in all, %.1f eaten per day%s" % [food, o["grain_per_day"], _days_long(o["food_days"])],
		"Grain: %d" % o["grain"],
		"Flour: %d" % o["flour"],
		"Potatoes: %d" % int(st.get("poteter", 0)),
		"Cheese: %d" % o["cheese"],
		"Fish: %d" % o["fish"],
		"Stockfish: %d" % int(st.get("torrfisk", 0)),
		"Meat: %d" % o["meat"],
		"Spoiled this year: %d grain" % o["spoiled_year"],
		year_text(settlement.get_year()),
	]
	var materials: Array[String] = [
		"Firewood: %d, %s per winter day%s" % [o["firewood"], amount_text(o["firewood_per_day"]), _days_long(o["firewood_days"])],
		"Timber: %d" % int(st.get("tommer", 0)),
		"Stone: %d" % o["stone"],
		"Planks: %d" % o["planks"],
		"Charcoal: %d, tar: %d" % [int(st.get("kull", 0)), int(st.get("tjaere", 0))],
		"Bog ore: %d, iron: %d" % [o["ore"], o["iron"]],
		tools_text(o),
		"Flax: %d, clothes: %d" % [o["flax"], o["clothes"]],
		"Wool: %d, hides: %d" % [o.get("wool", 0), o.get("hides", 0)],
		"Worn buildings: %d (under 50 %%)" % o["worn"],
	]
	var animals: Array[String] = [
		"Cows: %d (%d at the seter, %d without a cowshed)" % [o["cows"], o["cows_seter"], o["loose_cows"]],
		"Hay: %d stored, %d drying, %s per winter day%s" % [o["hay"], o["hay_drying"], amount_text(o["hay_per_day"]),
			_days_long(o["hay_days"])],
		"Sheep: %d, wool: %d" % [o.get("sheep", 0), o.get("wool", 0)],
		"Goats: %d, pigs: %d, horses: %d, hides: %d" % [o.get("goats", 0), o.get("pigs", 0), o.get("horses", 0), o.get("hides", 0)],
		horse_text(o),
		"Calves this year: %d, cows died this year: %d" % [o["calves_year"], o["cows_died_year"]],
		"Animals taken by predators this year: %d" % o.get("predator_taken_year", 0),   # M52
	]
	var land: Array[String] = [
		"Explored: %.0f %% of the valley, %d of %d neighbouring valleys" % [float(o["explored_share"]) * 100.0,
			int(o.get("neighbours_explored", 0)), int(o.get("neighbours", 0))],
		("Boathouse: the ship sails to the other settlements with a boathouse every %d days" % settlement.get_ship_every_days())
			if settlement.has_harbour() else "Without a boathouse the ship does not sail between the settlements",
		"In danger zones: %d buildings (flood), %d (avalanche), %d (storm surge), %d (landslide), %d (rockfall)" % [o["flood_exposed"],
			o["avalanche_exposed"], o.get("surge_exposed", 0), o.get("slide_exposed", 0), o.get("rock_exposed", 0)],
	]
	var alive := int(o["adults"]) + int(o["children"]) + int(o["elders"])
	return [
		["People and homes", "%d people, %d homeless" % [alive, int(o["homeless"])], people],
		["Food", "%d%s" % [food, _days_long(o["food_days"])] + ((" (" + ", ".join(parts) + ")") if parts.size() > 0 else ""), food_lines],
		["Fuel and materials", "firewood %d%s" % [int(o["firewood"]), _days_long(o["firewood_days"])], materials],
		["Animals", "%d cows, hay%s" % [int(o["cows"]), _days_long(o["hay_days"])], animals],
		["Land and dangers", "%.0f %% explored" % (float(o["explored_share"]) * 100.0), land],
	]


## Hele oversikten som tekst (testene og eksport)
func overview_text() -> String:
	var lines: Array[String] = []
	for sec in overview_sections():
		lines.append("%s: %s" % [sec[0], sec[1]])
		for l in sec[2]:
			lines.append("  " + l)
	return "\n".join(lines)


var _overview_box: VBoxContainer   # v0.85: kategoriknappene
var _overview_buttons: Array = []
var _overview_detail: Label
var _overview_open := 1            # åpen kategori (-1 ingen); maten er åpen fra start


func _refresh_overview() -> void:
	var text_label: Label = $UI/Overview/VBox/Inset/Text
	var secs := overview_sections()
	if _overview_box == null:
		text_label.visible = false
		_overview_box = VBoxContainer.new()
		_overview_box.custom_minimum_size = Vector2(420, 0)
		$UI/Overview/VBox/Inset.add_child(_overview_box)
		for i in secs.size():
			var btn := Button.new()
			btn.flat = true
			btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
			btn.focus_mode = Control.FOCUS_NONE
			btn.pressed.connect(func():
				_overview_open = -1 if _overview_open == i else i
				_refresh_overview())
			_overview_box.add_child(btn)
			_overview_buttons.append(btn)
		_overview_detail = Label.new()
		_overview_detail.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		_overview_detail.custom_minimum_size = Vector2(400, 0)
		_overview_detail.add_theme_font_size_override("font_size", 13)
		var m := MarginContainer.new()
		m.name = "Detail"
		m.add_theme_constant_override("margin_left", 18)
		m.add_child(_overview_detail)
		_overview_box.add_child(m)
	for i in mini(secs.size(), _overview_buttons.size()):
		var sec: Array = secs[i]
		_overview_buttons[i].text = "%s %s – %s" % ["▾" if i == _overview_open else "▸", sec[0], sec[1]]
	var detail: Control = _overview_detail.get_parent()
	detail.visible = _overview_open >= 0 and _overview_open < secs.size()
	if detail.visible:
		_overview_detail.text = "\n".join(Array(secs[_overview_open][2]).filter(func(x): return String(x) != ""))
		_overview_box.move_child(detail, _overview_open + 1)
	text_label.text = overview_text()


## « – holder i 85 dager», eller « – ikke i bruk ennå» når forbruket er 0
static func _days_long(d: float) -> String:
	return " – not in use yet" if d < 0.0 else " – lasts %d days" % floori(d)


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


## M28: «Jernverktøy: ja …» / «nei …» i «Bygda»
static func tools_text(o: Dictionary) -> String:
	if o.get("tools", false):
		return "Iron tools: yes – work goes 25 %% faster, wearing out %s iron a day" % amount_text(float(o["iron_per_day"]))
	return "Iron tools: no (iron in store makes work 25 % faster)"


## M30: «Klær: ja …» / «nei …» i «Bygda»
static func clothes_text(o: Dictionary) -> String:
	if o.get("clothes_on", false):
		return "Clothes: yes – people get cold 30 %% more slowly, wearing out %s clothes per cold day" % amount_text(float(o["clothes_per_day"]))
	return "Clothes: no (clothes in store make people get cold 30 % more slowly)"


const GOOD_NAMES := {"korn": "Grain", "mel": "Flour", "tommer": "Timber", "bord": "Planks", "myrmalm": "Bog ore", "jern": "Iron", "lin": "Flax", "klaer": "Clothes", "ull": "Wool", "skinn": "Hides", "glass": "Glass", "ovn": "Stove", "slamaskin": "Mower", "poteter": "Potatoes", "torrfisk": "Stockfish", "kull": "Charcoal", "tjaere": "Tar", "hund": "Herding dog"}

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
	return " (moved away)" if ref.get("moved", false) else " †"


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


## Riv valgt bygg (kommando, utføres neste tick)
var _demolish_dialog: ConfirmationDialog


func _make_demolish_dialog() -> void:
	_demolish_dialog = ConfirmationDialog.new()
	_demolish_dialog.title = "Demolish?"
	_demolish_dialog.ok_button_text = "Demolish"
	_demolish_dialog.cancel_button_text = "Cancel"
	_demolish_dialog.confirmed.connect(_on_demolish)
	$UI.add_child(_demolish_dialog)


## «Riv» spør først (det er lett å bomme med musa)
func _ask_demolish() -> void:
	if settlement == null or _selected_building < 0 or settlement.get_demolish_reason(_selected_building) != "":
		return
	var b: Dictionary = settlement.get_buildings()[_selected_building]
	_demolish_dialog.dialog_text = ("Cancel the site for %s?" if b["state"] == "tomt" else "Demolish %s?") % b["name"]
	_demolish_dialog.popup_centered()


func _on_demolish() -> void:
	if settlement == null or _selected_building < 0:
		return
	if settlement.get_demolish_reason(_selected_building) != "":
		return
	settlement.demolish(_selected_building)
	status.text = "The building is being demolished."


## Én knapp per byggtype, i to kolonner (M22: 17 typer). Størrelsen vises når bygget plasseres.
## Byggelinja nederst til venstre: kategorier øverst, faste knapper (navn og kostnad) under
const BUILD_CATEGORIES := [
	["Homes and storage", ["lager", "tommerhus", "vaningshus", "vedskjul", "kornlave", "stabbur", "karstue", "kirke", "skolestue", "tingstue"]],
	["Food and animals", ["aker", "potetaker", "linaker", "slatteng", "hesje", "fjos", "sauefjos", "geitefjos", "grisehus", "stall", "seter", "fiskebu", "naust", "hjell", "jegerbu", "kvernhus"]],
	["Raw materials", ["tommerhogst", "lense", "steinbrudd", "sagbruk", "kolmile", "tjarebrenneri", "malmgrop", "blesterovn", "smie", "vevstue", "utforskerbu", "skjerp"]],
	["Travel and protection", ["bro", "flomvoll", "skredvoll", "bronn", "urtebu", "ulvegrav", "handelsbu"]],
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
	"smie": "The smith tends the iron tools, so they wear out half as fast. Needs stone.",
	"skolestue": "Children who live within 40 tiles for half a year become handy when they grow up. Needs planks.",
	"tingstue": "The assembly meets indoors: laws get 15 percentage points more support. Needs planks.",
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
	"handelsbu": "By the sea. In summer the merchant from the neighbouring land comes here; the «Trade» window says what he should buy and sell. Needs a few planks.",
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
	"flomvoll": "Stone bank that lowers the flood and storm surge risk around it.",
	"skredvoll": "Stone wall that lowers the risk of avalanches, landslides and rockfalls around it.",
}
var _build_category := 0
var _build_tab_group := ButtonGroup.new()


static func _cost_text(t: Dictionary) -> String:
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
static func _button_cost_text(t: Dictionary) -> String:
	var parts := _cost_text(t).split(", ")
	var first: Array[String] = []
	var rest: Array[String] = []
	for x in parts:
		(rest if x.ends_with(" planks") else first).append(x)
	var lines: Array[String] = []
	if not first.is_empty():
		lines.append(", ".join(first))
	lines.append_array(rest)
	return "\n".join(lines)


static func _category_of(type_id: String) -> int:
	for k in BUILD_CATEGORIES.size():
		if type_id in BUILD_CATEGORIES[k][1]:
			return k
	return BUILD_CATEGORIES.size() - 1


func _build_menu() -> void:
	_types.clear()
	for c in build_menu.get_children() + build_tabs.get_children():
		c.get_parent().remove_child(c)
		c.queue_free()
	for k in BUILD_CATEGORIES.size():
		var tab := Button.new()
		tab.text = BUILD_CATEGORIES[k][0]
		tab.toggle_mode = true
		tab.button_group = _build_tab_group
		tab.focus_mode = Control.FOCUS_NONE
		tab.custom_minimum_size = Vector2(150, 0)
		tab.add_theme_color_override("font_pressed_color", Color(1.0, 0.84, 0.45))
		tab.add_theme_color_override("font_hover_pressed_color", Color(1.0, 0.88, 0.55))
		tab.pressed.connect(func(): show_build_category(k))
		build_tabs.add_child(tab)
	var hint := Label.new()
	hint.text = "  Right-click cancels placing"
	hint.theme_type_variation = &"SectionLabel"
	hint.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	build_tabs.add_child(hint)
	for t in settlement.get_building_types():
		_types[t["id"]] = t
		if t.get("auto", false):   # M23: gravplassen legges ut av bygda selv
			continue
		var b := Button.new()
		b.text = "%s\n%s" % [t["name"], _button_cost_text(t)]
		b.add_theme_font_size_override("font_size", 13)
		b.custom_minimum_size = Vector2(158, 52)
		b.focus_mode = Control.FOCUS_NONE
		b.clip_text = true
		var size := "%d×%d" % [t["w"], t["h"]]
		if t["min_w"] != t["max_w"] or t["min_h"] != t["max_h"]:
			size += " (adjustable)"
		b.tooltip_text = "%s – %s\n%s\nCost: %s" % [t["name"], size, BUILD_HELP.get(t["id"], ""), _cost_text(t)]
		var id: String = t["id"]
		b.set_meta("type_id", id)
		b.set_meta("category", _category_of(id))
		b.pressed.connect(func(): begin_placement(id))
		build_menu.add_child(b)
	build_bar.visible = true
	show_build_category(_build_category)


func show_build_category(k: int) -> void:
	_build_category = k
	for i in build_tabs.get_child_count():
		var tab := build_tabs.get_child(i)
		if tab is Button:
			tab.set_pressed_no_signal(i == k)
	refresh_build_availability()


## v0.72: bygg som krever stein eller bord bygda ikke kan skaffe ennå, vises ikke i byggemenyen
func refresh_build_availability() -> void:
	if settlement == null:
		return
	for b in build_menu.get_children():
		b.visible = int(b.get_meta("category", 0)) == _build_category and \
			settlement.is_type_available(String(b.get_meta("type_id", "")))


func begin_placement(type_id: String) -> void:
	if settlement == null or not _types.has(type_id):
		return
	_placing = type_id
	var t: Dictionary = _types[type_id]
	_place_w = t["w"]
	_place_d = t["h"]
	_place_turned = false
	_place_foundation = false
	discard_plan()
	_marking = false
	walls.clear()
	_refresh_placement()


## Valgt fotavtrykk (bredde × dybde, snudd om R er trykket)
func placement_size() -> Vector2i:
	return Vector2i(_place_d, _place_w) if _place_turned else Vector2i(_place_w, _place_d)


func placement_foundation() -> bool:
	return (plan_options() & OPT_FOUNDATION) != 0


## M11: Q/E bredde, Z/C dybde (innenfor typens grenser), R snu, F grunnmur (bare der den kan velges)
func _placement_key(key: Key) -> bool:
	var t: Dictionary = _types[_placing]
	# Snudd bygg: Q/E og Z/C gjelder fortsatt bredde og dybde slik de står på skjermen
	if _place_turned:
		key = {KEY_Q: KEY_Z, KEY_E: KEY_C, KEY_Z: KEY_Q, KEY_C: KEY_E}.get(key, key)
	match key:
		KEY_Q: _place_w = maxi(_place_w - 1, t["min_w"])
		KEY_E: _place_w = mini(_place_w + 1, t["max_w"])
		KEY_Z: _place_d = maxi(_place_d - 1, t["min_h"])
		KEY_C: _place_d = mini(_place_d + 1, t["max_h"])
		KEY_R: _place_turned = not _place_turned
		KEY_F: set_plan_option(OPT_FOUNDATION, not placement_foundation())
		KEY_BACKSPACE:   # v0.68: angre siste vegg
			if walls.is_empty() or _plan_active:
				return false
			undo_wall()
			return true
		KEY_ENTER, KEY_KP_ENTER:
			if not _plan_active:
				return false
			confirm_plan()
			return true
		_: return false
	if _plan_active and key in [KEY_Q, KEY_E, KEY_Z, KEY_C, KEY_R]:   # størrelsen gjelder neste tomt
		return true
	_refresh_placement()
	return true


## Statuslinja i plasseringsmodus: størrelse, kostnad, grunnmur og tastene, og grunnen om plassen ikke går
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


## M19: «Verner mot flom innen 6 ruter» for voller, «Vernet av flomvoll» for bygg i vernet område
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


func placement_status(reason := "") -> String:
	var t: Dictionary = _types[_placing]
	var sz := placement_size()
	if _plan_active:   # M25
		return "Plan %s %d×%d: choose on the right and press Build (Enter). Esc discards." % [
			t["name"], _plan_size.x, _plan_size.y]
	if _marking:
		sz = _mark_rect().size
	var c: Dictionary = settlement.get_build_cost(_placing, sz.x, sz.y, plan_options())
	var parts: Array[String] = ["%d timber" % c["timber"]]
	if c["stone"] > 0:
		parts.append("%d stone" % c["stone"])
	if int(c.get("planks", 0)) > 0:   # M42
		parts.append("%d planks" % c["planks"])
	var drag := int(t["min_w"]) != int(t["max_w"]) or int(t["min_h"]) != int(t["max_h"])
	var how := "drag to mark" if drag else "click to mark"
	if wall_mode():   # v0.68
		how = "drag walls around the plot (Shift: rectangle, right-click undoes a wall) or click to mark"
		if _marking and not _rect_mark:
			return "Wall: %d tiles. Release to put it up." % wall_length(_wall_from, _wall_to)
		if not walls.is_empty() and reason == "":
			return "%s: %d %s – close the plot with more walls. Right-click undoes the last wall." % [
				t["name"], walls.size(), "wall" if walls.size() == 1 else "walls"]
	var text := "%s %d×%d: %s – %s the plot, R turns" % [t["name"], sz.x, sz.y, ", ".join(parts), how]
	var hz := hazard_text(settlement.get_hazard(_preview_tile.x, _preview_tile.y, sz.x, sz.y))   # M17
	if hz != "":
		text += ". " + hz
	if reason == "":
		return text + ". Esc cancels."
	return text + ". " + reason.left(1).to_upper() + reason.substr(1) + "."


func _refresh_placement() -> void:
	_preview_tile = Vector2i(-1000000, -1000000)   # tvinger ny sjekk av plassen i _process
	status.text = placement_status()
	preview.queue_redraw()


func cancel_placement() -> void:
	discard_plan()
	_marking = false
	walls.clear()
	_placing = ""
	status.text = ""
	preview.queue_redraw()


# ---- M25: byggeplan med valg ------------------------------------------------------------------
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
	"Roof over": "A roof over the stockpile: the grain rots 40 % more slowly.",
	"Sawhorse": "One more firewood per timber.",
	"Second loom": "The weaving house weaves twice as fast.",
	"Double millstones": "The watermill grinds 60 % faster.",
	"Frame saw": "Twice as many planks per log.",
	"Two boats": "Twice as many workplaces in the boathouse.",
	"Tower and bell": "The church reaches 50 % further and gives +1 more mood.",
}


## v0.86: navnet på ett valg (oppgraderingen heter som i byggtypen)
static func option_label(bit: int, t: Dictionary) -> String:
	if bit == OPT_UPGRADE and String(t.get("upgrade", "")) != "":
		return String(t["upgrade"])
	for opt in PLAN_OPTIONS:
		if int(opt[0]) == bit:
			return opt[1]
	return "?"


## v0.86: «Being improved: Stone fence – stone 10/16, work 40 %»
## M56: fløting – knappen i byggvinduet til tømmerhogsten
func _update_float_button(b: Dictionary) -> void:
	float_button.visible = b["state"] == "ferdig" and b.has("float_logs")
	if not float_button.visible:
		return
	var on: bool = b["float_logs"]
	float_button.text = "Stop log driving" if on else "Float the logs"
	float_button.disabled = not on and not b.get("float_ok", false)
	float_button.tooltip_text = ("The cutters carry the logs to the store again" if on
		else "In the spring flood the cutters carry the logs to the river, and they float down to a log boom"
		if b.get("float_ok", false) else "No river big enough for log driving within 20 tiles")


func set_float_logs(id: int, on: bool) -> void:
	if settlement == null:
		return
	settlement.set_float_logs(id, on)   # kommando: gjelder fra neste tick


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


static func refit_line(b: Dictionary, t: Dictionary) -> String:
	var names: Array[String] = []
	for opt in PLAN_OPTIONS:
		if (int(b["refit"]) & int(opt[0])) != 0:
			names.append(option_label(int(opt[0]), t))
	var parts: Array[String] = []
	var need: PackedInt32Array = b.get("refit_need", PackedInt32Array([0, 0, 0]))
	var got: PackedInt32Array = b.get("refit_got", PackedInt32Array([0, 0, 0]))
	for k in 3:
		if need[k] > 0:
			parts.append("%s %d/%d" % [["timber", "stone", "planks"][k], got[k], need[k]])
	parts.append("work %d %%" % roundi(float(b.get("refit_progress", 0.0)) * 100.0))
	return "Being improved: %s – %s" % [", ".join(names), ", ".join(parts)]


static func cost_text(c: Dictionary) -> String:
	var parts: Array[String] = []
	for k in [["timber", "timber"], ["stone", "stone"], ["planks", "planks"]]:
		if int(c.get(k[0], 0)) > 0:
			parts.append("%d %s" % [int(c[k[0]]), k[1]])
	return ", ".join(parts) if parts.size() > 0 else "only work"


func _update_refit_button(b: Dictionary) -> void:
	var busy := int(b.get("refit", 0)) != 0
	var opts: Array = settlement.get_refit_options(int(b["id"])) if b["state"] == "ferdig" and not busy else []
	refit_button.visible = b["state"] == "ferdig" and (busy or opts.size() > 0)
	refit_button.text = "Cancel improvement" if busy else "Improve …"
	refit_button.tooltip_text = ("Stop the work; what has been delivered goes back to store" if busy
		else "Add an option to the finished building – it stays in use while people carry materials and work")


func _fill_refit_menu() -> void:
	var pop := refit_button.get_popup()
	pop.clear()
	_refit_bits.clear()
	if settlement == null or _selected_building < 0:
		return
	var b: Dictionary = settlement.get_buildings()[_selected_building]
	if int(b.get("refit", 0)) != 0:   # knappen avlyser
		pop.add_item("Cancel the improvement (materials go back to store)", 0)
		_refit_bits.append(-1)
		return
	var t: Dictionary = _types.get(b["type"], {})
	for o in settlement.get_refit_options(_selected_building):
		var bit := int(o["bit"])
		pop.add_item("%s (%s)" % [option_label(bit, t), cost_text(o)], _refit_bits.size())
		var tip := ""
		for opt in PLAN_OPTIONS:
			if int(opt[0]) == bit:
				tip = opt[2]
		if bit == OPT_UPGRADE:
			tip = UPGRADE_TIPS.get(String(t.get("upgrade", "")), tip)
		pop.set_item_tooltip(pop.item_count - 1, tip)
		_refit_bits.append(bit)


## v0.86: legg til et valg på et ferdig bygg (kommando); -1 avlyser
func start_refit(id: int, bit: int) -> void:
	if settlement == null or id < 0:
		return
	if bit < 0:
		settlement.cancel_refit(id)
	else:
		settlement.refit(id, bit)


## «steinvegger, to etasjer» for valgene i bitsettet
static func option_names(o: int) -> String:
	var out: Array[String] = []
	for opt in PLAN_OPTIONS:
		if (o & int(opt[0])) != 0:
			out.append(String(opt[1]).to_lower())
	return ", ".join(out)


func _make_plan_panel() -> void:
	var box: VBoxContainer = $UI/Plan/VBox/Actions/Options
	for opt in PLAN_OPTIONS:
		var c := CheckBox.new()
		c.text = opt[1]
		c.tooltip_text = opt[2]
		c.focus_mode = Control.FOCUS_NONE
		var bit: int = opt[0]
		c.toggled.connect(func(on: bool): set_plan_option(bit, on))
		box.add_child(c)
		plan_checks[bit] = c
	plan_build_button.pressed.connect(confirm_plan)
	plan_discard_button.pressed.connect(discard_plan)
	$UI/Plan/VBox/Header/Close.pressed.connect(discard_plan)


## Valgene for byggtypen som plasseres (bare de typen har)
func plan_options() -> int:
	if _placing == "" or not _types.has(_placing):
		return 0
	if _plan_active and _plan_extends >= 0 and settlement != null:   # v0.69: påbygget bygges som bygget
		return int(settlement.get_buildings()[_plan_extends].get("options", 0))
	var o := int(_plan_options.get(_placing, 0)) & int(_types[_placing].get("options", 0))
	if settlement != null:   # v0.72: valg bygda ikke kan skaffe materialene til
		o &= ~int(settlement.get_unavailable_options(_placing))
	return o


func set_plan_option(bit: int, on: bool) -> void:
	if _placing == "" or (int(_types[_placing].get("options", 0)) & bit) == 0:
		return
	var o := int(_plan_options.get(_placing, 0))
	_plan_options[_placing] = o | bit if on else o & ~bit
	_update_plan_panel()
	if not _plan_active:
		_refresh_placement()


## Merket tomt: venstre knapp ned i _mark_from, musa i _mark_to. Størrelsen holdes innenfor typens grenser
## (begge retninger), og tomta vokser fra startruta mot musa.
func _mark_rect() -> Rect2i:
	var t: Dictionary = _types[_placing]
	var dx := absi(_mark_to.x - _mark_from.x) + 1
	var dy := absi(_mark_to.y - _mark_from.y) + 1
	var a := Vector2i(clampi(dx, t["min_w"], t["max_w"]), clampi(dy, t["min_h"], t["max_h"]))
	var b := Vector2i(clampi(dx, t["min_h"], t["max_h"]), clampi(dy, t["min_w"], t["max_w"]))
	var sz := a if absi(a.x - dx) + absi(a.y - dy) <= absi(b.x - dx) + absi(b.y - dy) else b
	var x := _mark_from.x if _mark_to.x >= _mark_from.x else _mark_from.x - sz.x + 1
	var y := _mark_from.y if _mark_to.y >= _mark_from.y else _mark_from.y - sz.y + 1
	return Rect2i(Vector2i(x, y), sz)


## rect = true: tomta merkes som rektangel også for typer med vegger (Shift gjør det samme)
func _begin_mark(p: Vector2, rect := false) -> void:
	discard_plan()
	_marking = true
	_mark_from = Vector2i(int(floor(p.x)), int(floor(p.y)))
	_mark_to = _mark_from
	_rect_mark = rect or not wall_mode() or Input.is_key_pressed(KEY_SHIFT)
	_wall_from = corner_at(p)
	_wall_to = _wall_from
	preview.queue_redraw()


## Slipp: et klikk på stedet bruker valgt størrelse midt under musa; et drag merker rektangelet
## (eller, med vegger, setter opp en vegg)
func _end_mark(p: Vector2) -> void:
	if not _marking:
		return
	_marking = false
	_mark_to = Vector2i(int(floor(p.x)), int(floor(p.y)))
	if not _rect_mark:   # v0.68
		var to := snap_wall(_wall_from, corner_at(p))
		if to != _wall_from:
			add_wall(_wall_from, to)
			return
		if not walls.is_empty():   # et klikk midt i veggarbeidet gjør ingenting
			preview.queue_redraw()
			return
	var r := Rect2i(_placement_tile(p), placement_size())
	if _mark_to != _mark_from:
		r = _mark_rect()
		# Neste klikk bruker samme størrelse
		var t: Dictionary = _types[_placing]
		_place_turned = not (r.size.x >= int(t["min_w"]) and r.size.x <= int(t["max_w"]) and
			r.size.y >= int(t["min_h"]) and r.size.y <= int(t["max_h"]))
		_place_w = r.size.y if _place_turned else r.size.x
		_place_d = r.size.x if _place_turned else r.size.y
	open_plan(r.position, r.size)


## Åpner planvinduet for en merket tomt; false (og grunnen i statuslinja) om bygget ikke kan stå der.
## mask = tomtas form rad for rad (tom = hele rektangelet)
func open_plan(tile: Vector2i, sz: Vector2i, mask := PackedByteArray()) -> bool:
	if settlement == null or _placing == "":
		return false
	if not mask.is_empty() and mask.count(0) == 0:
		mask = PackedByteArray()
	var reason := settlement.get_place_reason(_placing, tile.x, tile.y, sz.x, sz.y, mask)
	if not settlement.can_place(_placing, tile.x, tile.y, sz.x, sz.y, mask):
		_preview_tile = tile
		status.text = placement_status(reason if reason != "" else "cannot stand here")
		preview.queue_redraw()
		return false
	_plan_active = true
	_plan_tile = tile
	_plan_size = sz
	_plan_mask = mask
	_plan_extends = settlement.get_extension_target(_placing, tile.x, tile.y, sz.x, sz.y, mask)
	select_person(-1)
	select_building(-1)
	plan_panel.visible = true
	_update_plan_panel()
	status.text = placement_status()
	preview.queue_redraw()
	return true


func is_planning() -> bool:
	return _plan_active


## «Bygg»: planen blir en byggetomt med valgene (kommando, utføres neste tick); man kan merke neste tomt straks
func confirm_plan() -> bool:
	if not _plan_active or settlement == null:
		return false
	var ok := settlement.can_place(_placing, _plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y, _plan_mask)
	if ok:
		settlement.place_building(_placing, _plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y, plan_options(),
			_plan_mask)
	discard_plan()
	status.text = ("The building site is laid out. " if ok else "The place is no longer free. ") + placement_status()
	return ok


func discard_plan() -> void:
	if not _plan_active:
		return
	_plan_active = false
	_plan_mask = PackedByteArray()
	_plan_extends = -1
	plan_panel.visible = false
	if _placing != "":
		_refresh_placement()
	preview.queue_redraw()


## Planvinduet: kostnad og hva bygget gir med valgene; avkrysningene står fast (de typen ikke har, er grå)
func _update_plan_panel() -> void:
	if not _plan_active or _placing == "":
		return
	var t: Dictionary = _types[_placing]
	var allowed := int(t.get("options", 0))
	var o := plan_options()
	var missing := int(settlement.get_unavailable_options(_placing))   # v0.72
	for bit in plan_checks:
		var c: CheckBox = plan_checks[bit]
		var forced: bool = bit == OPT_FOUNDATION and ((o & OPT_STONE) != 0 or int(t["cost_stone"]) > 0)
		var blocked: bool = bit == OPT_PLANKS and (o & OPT_STONE) != 0   # M27: steinhus kles ikke
		c.disabled = (allowed & bit) == 0 or forced or blocked or _plan_extends >= 0   # v0.69: som bygget
		c.set_pressed_no_signal(((o & bit) != 0 or forced) and not blocked)
		var tip: String = PLAN_OPTIONS.filter(func(x): return int(x[0]) == bit)[0][2]
		c.visible = ((allowed & bit) != 0 or bit in [OPT_FOUNDATION, OPT_STONE, OPT_FLOORS, OPT_PLANKS, OPT_MANURE]) and \
			(missing & bit) == 0
		if bit == OPT_ROOF:   # M45: det andre taket
			var turf: bool = t.get("turf_roof", false)
			c.text = "Shingle roof" if turf else "Turf roof"
			tip = ("Shingles instead of turf: lasts 25 % longer, but the house uses 10 % more firewood. Costs a little timber." if turf
				else "Turf instead of shingles: snug (10 % less firewood), but lasts only 80 % as long. Cutting turf is work.")
		elif bit == OPT_UPGRADE:
			c.text = String(t.get("upgrade", "Upgrade"))
			tip = UPGRADE_TIPS.get(c.text, "")
		c.tooltip_text = tip if (allowed & bit) != 0 else "Not for %s." % String(t["name"]).to_lower()
	plan_title.text = "Plan %s" % t["name"]
	if _plan_extends >= 0:   # v0.69
		plan_title.text = "Extend %s" % String(t["name"]).to_lower()
	plan_text.text = "\n".join(plan_lines())


func plan_lines() -> Array[String]:
	var t: Dictionary = _types[_placing]
	var c: Dictionary = settlement.get_build_cost(_placing, _plan_size.x, _plan_size.y, plan_options(), _plan_mask)
	var lines: Array[String] = ["%s %d×%d" % [t["name"], _plan_size.x, _plan_size.y]]
	if not _plan_mask.is_empty():   # v0.68: tomt med vegger
		lines[0] += " (%d tiles, %s)" % [int(c.get("area", 0)), shape_name(_plan_size, _plan_mask)]
	if _plan_extends >= 0:   # v0.69
		var eb: Dictionary = settlement.get_buildings()[_plan_extends]
		lines.insert(0, "Extension to %s (%d×%d now). Built with the same options; becomes part of the building when finished." % [
			eb["name"], eb["w"], eb["h"]])
	var cost: Array[String] = []
	if int(c["timber"]) > 0:
		cost.append("%d timber" % c["timber"])
	if int(c["stone"]) > 0:
		cost.append("%d stone" % c["stone"])
	if int(c.get("planks", 0)) > 0:
		cost.append("%d planks" % c["planks"])
	lines.append("Costs: %s" % (", ".join(cost) if not cost.is_empty() else "nothing"))
	if int(c["work"]) > 0:
		lines.append("Work: %d" % c["work"])
	lines.append("")
	var gives: Array[String] = []
	if int(c["beds"]) > 0:
		gives.append("%d beds" % c["beds"])
	if int(c["store"]) > 0:
		gives.append("storage %d" % c["store"])
	if int(c["cows_capacity"]) > 0:
		gives.append("room for %d %s" % [c["cows_capacity"], String(ANIMAL_MANY.get(t.get("animal", "ku"), "Cows")).to_lower()])   # M31, M35
	if int(c["hay_capacity"]) > 0:
		gives.append("hayloft %d" % c["hay_capacity"])
	if int(c["slots"]) > 0:
		gives.append("%d workplaces" % c["slots"])
	if not gives.is_empty():
		lines.append(("Also gives: " if _plan_extends >= 0 else "Gives: ") + ", ".join(gives))
	if float(c["life_years"]) > 0.0:
		lines.append("Lasts: about %d years without maintenance" % roundi(float(c["life_years"])))
	if float(c["burn"]) > 0.0 and absf(float(c["burn"]) - 1.0) > 0.01:
		lines.append("Firewood: %s × as much as a one-storey house" % String.num(float(c["burn"]), 2))
	if int(c["manure_capacity"]) > 0:
		lines.append("Manure cellar: up to %d manure in winter, which gives fields and hay meadows %d %% more" % [
			c["manure_capacity"], roundi(float(c["manure_bonus"]) * 100.0)])
	var hzd: Dictionary = settlement.get_hazard(_plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y)
	var hz := hazard_text(hzd)
	if hz != "":
		lines.append(hz)
	var near := int(hzd.get("fire_near", 0))   # M47
	if near > 0 and _types.has(_placing) and int(_types[_placing].get("cost_timber", 0)) > 0:
		lines.append("Fire risk: %d wooden %s within 3 tiles – consider more distance, a well or stone walls" % [
			near, "building" if near == 1 else "buildings"])
	return lines


# ---- v0.68: tomt med vegger -------------------------------------------------------------------
## Typen merkes med vegger (åker, eng, linåker og hus med valgfri størrelse)
func wall_mode() -> bool:
	return _placing != "" and _types.has(_placing) and int(_types[_placing].get("shape", 0)) != 0


## Nærmeste hjørnepunkt (mellom fire ruter) til et punkt i dalen
func corner_at(p: Vector2) -> Vector2i:
	return Vector2i(roundi(p.x), roundi(p.y))


## Veggen fra a mot b: vannrett eller loddrett (den lengste retningen), høyst WALL_MAX ruter
func snap_wall(a: Vector2i, b: Vector2i) -> Vector2i:
	var d := b - a
	if absi(d.x) >= absi(d.y):
		return Vector2i(a.x + clampi(d.x, -WALL_MAX, WALL_MAX), a.y)
	return Vector2i(a.x, a.y + clampi(d.y, -WALL_MAX, WALL_MAX))


func wall_length(a: Vector2i, b: Vector2i) -> int:
	return absi(b.x - a.x) + absi(b.y - a.y)


## Setter opp en vegg (fra hjørne a til b). Lukker veggene en tomt, åpnes planen: true om den ble åpnet.
func add_wall(a: Vector2i, b: Vector2i) -> bool:
	b = snap_wall(a, b)
	if a == b:
		return false
	walls.append([a, b])
	var lot := enclosed_lot()
	if lot.is_empty():
		status.text = placement_status()
		preview.queue_redraw()
		return false
	var ok := open_plan(lot["position"], lot["size"], lot["mask"])
	if ok:
		walls.clear()
	preview.queue_redraw()
	return ok


func undo_wall() -> void:
	if walls.is_empty():
		return
	walls.pop_back()
	status.text = placement_status()
	preview.queue_redraw()


## Ruter som veggene lukker inne: {position, size, mask} for det største lukkede området, eller {} om
## veggene ikke lukker noe. Veggene stenger kantene mellom ruter; fylling fra utsiden finner resten.
func enclosed_lot() -> Dictionary:
	if walls.is_empty():
		return {}
	var h_block := {}   # Vector2i(x, y): kanten over ruta (x, y)
	var v_block := {}   # Vector2i(x, y): kanten til venstre for ruta (x, y)
	var lo := Vector2i(1 << 30, 1 << 30)
	var hi := Vector2i(-(1 << 30), -(1 << 30))
	for wl in walls:
		var a: Vector2i = wl[0]
		var b: Vector2i = wl[1]
		lo = Vector2i(mini(lo.x, mini(a.x, b.x)), mini(lo.y, mini(a.y, b.y)))
		hi = Vector2i(maxi(hi.x, maxi(a.x, b.x)), maxi(hi.y, maxi(a.y, b.y)))
		if a.y == b.y:
			for x in range(mini(a.x, b.x), maxi(a.x, b.x)):
				h_block[Vector2i(x, a.y)] = true
		else:
			for y in range(mini(a.y, b.y), maxi(a.y, b.y)):
				v_block[Vector2i(a.x, y)] = true
	# Rutene i boksen rundt veggene, med én rute utenfor på hver side
	var x0 := lo.x - 1
	var y0 := lo.y - 1
	var bw := hi.x - lo.x + 2
	var bh := hi.y - lo.y + 2
	var label := PackedInt32Array()
	label.resize(bw * bh)
	label.fill(-1)
	# v0.69: bygg er vegger også – en tomt kan lukkes mot siden av et hus eller kanten av en åker (påbygg)
	const BUILT := -2
	if settlement != null:
		for i in bw * bh:
			if settlement.get_building_at(x0 + i % bw, y0 + i / bw) >= 0:
				label[i] = BUILT
	var sizes: Array[int] = []
	var comp := 0
	for start in bw * bh:
		if label[start] != -1:
			continue
		var stack: Array[int] = [start]
		label[start] = comp
		var n := 0
		while not stack.is_empty():
			var i: int = stack.pop_back()
			n += 1
			var tx := i % bw
			var ty := i / bw
			var p := Vector2i(x0 + tx, y0 + ty)
			# naboer: venstre, høyre, opp, ned – stengt av en vegg på kanten mellom
			var steps := [[tx - 1, ty, v_block.has(p)], [tx + 1, ty, v_block.has(p + Vector2i(1, 0))],
				[tx, ty - 1, h_block.has(p)], [tx, ty + 1, h_block.has(p + Vector2i(0, 1))]]
			for st in steps:
				if st[2] or st[0] < 0 or st[1] < 0 or st[0] >= bw or st[1] >= bh:
					continue
				var j: int = st[1] * bw + st[0]
				if label[j] == -1:
					label[j] = comp
					stack.append(j)
		sizes.append(n)
		comp += 1
	# Området som når kanten av boksen er utsiden; det største av resten er tomta
	var outside := {BUILT: true, -1: true}
	for tx in bw:
		outside[label[tx]] = true
		outside[label[(bh - 1) * bw + tx]] = true
	for ty in bh:
		outside[label[ty * bw]] = true
		outside[label[ty * bw + bw - 1]] = true
	var best := -1
	for c in comp:
		if not outside.has(c) and (best < 0 or sizes[c] > sizes[best]):
			best = c
	if best < 0:
		return {}
	var a0 := Vector2i(bw, bh)
	var a1 := Vector2i(-1, -1)
	for i in bw * bh:
		if label[i] == best:
			a0 = Vector2i(mini(a0.x, i % bw), mini(a0.y, i / bw))
			a1 = Vector2i(maxi(a1.x, i % bw), maxi(a1.y, i / bw))
	var sz := a1 - a0 + Vector2i.ONE
	var mask := PackedByteArray()
	mask.resize(sz.x * sz.y)
	for y in sz.y:
		for x in sz.x:
			mask[y * sz.x + x] = 1 if label[(a0.y + y) * bw + a0.x + x] == best else 0
	return {"position": Vector2i(x0, y0) + a0, "size": sz, "mask": mask}


## «rektangel», «L-form», «T-form» eller «fri form» (for planvinduet)
func shape_name(sz: Vector2i, mask: PackedByteArray) -> String:
	if mask.is_empty() or mask.count(0) == 0:
		return "rectangle"
	var parts := settlement.get_roof_parts(sz.x, sz.y, mask) if settlement != null else []
	if parts.size() == 2:
		var m: Rect2i = parts[0]
		var w: Rect2i = parts[1]
		var vertical := w.position.y == m.end.y or w.end.y == m.position.y   # fløyen over eller under
		var flush := false
		if vertical:
			flush = w.position.x == m.position.x or w.end.x == m.end.x
		else:
			flush = w.position.y == m.position.y or w.end.y == m.end.y
		return "L shape" if flush else "T shape"
	return "free form"


func _draw_walls() -> void:
	var col := Color(1.0, 0.85, 0.35, 0.95)
	for wl in walls:
		preview.draw_line(Vector2(wl[0]), Vector2(wl[1]), col, 0.2)
		preview.draw_circle(Vector2(wl[0]), 0.16, col)
		preview.draw_circle(Vector2(wl[1]), 0.16, col)
	if _marking and not _rect_mark:
		var c := Color(0.6, 1.0, 0.6, 0.95)
		preview.draw_line(Vector2(_wall_from), Vector2(_wall_to), c, 0.2)
		preview.draw_circle(Vector2(_wall_from), 0.16, c)
		preview.draw_circle(Vector2(_wall_to), 0.16, c)
	else:
		preview.draw_circle(Vector2(corner_at(get_global_mouse_position())), 0.18, Color(1, 0.9, 0.5, 0.9))


func is_placing() -> bool:
	return _placing != ""


## Øvre venstre hjørne når musa er midt på bygget
func _placement_tile(p: Vector2) -> Vector2i:
	var sz := placement_size()
	return Vector2i(int(floor(p.x - sz.x * 0.5 + 0.5)), int(floor(p.y - sz.y * 0.5 + 0.5)))


## Plasserer valgt bygg med øvre venstre hjørne i tile (kommando, utføres ved neste tick).
## Blir i plasseringsmodus. false om plassen ikke er lovlig.
func place_at(tile: Vector2i) -> bool:
	var sz := placement_size()
	if settlement == null or _placing == "" or not settlement.can_place(_placing, tile.x, tile.y, sz.x, sz.y):
		return false
	settlement.place_building(_placing, tile.x, tile.y, sz.x, sz.y, plan_options())
	return true


## Hvorfor et bygg ikke kan stå her ("" om det kan)
func get_place_reason_text(type_id: String, tile: Vector2i) -> String:
	if settlement == null:
		return ""
	var sz := placement_size() if type_id == _placing else Vector2i(-1, -1)
	return settlement.get_place_reason(type_id, tile.x, tile.y, sz.x, sz.y)


## Ressurslinja står mellom vinduene til venstre og høyre (345 px hver vei): krymp skriften når linja er for lang
func _fit_resources() -> void:
	var room := get_viewport().get_visible_rect().size.x - 2.0 * 345.0
	var font := resources.get_theme_font("font")
	var size := resources.get_theme_font_size("font_size")
	var base := size
	if resources.has_meta("base_size"):
		base = int(resources.get_meta("base_size"))
	else:
		resources.set_meta("base_size", base)
	var fit := base
	while fit > 10 and font.get_string_size(resources.text, HORIZONTAL_ALIGNMENT_LEFT, -1, fit).x > room:
		fit -= 1
	if fit != size:
		resources.add_theme_font_size_override("font_size", fit)


## Dyrene går ikke gjennom hus: ruter med bygg som ikke er gåbare (setra er beite for sine egne kyr)
func _refresh_animals() -> void:
	if animals_layer == null:
		return
	var walk := {}
	for t in settlement.get_building_types():
		walk[t["id"]] = bool(t["walkable"]) or t["id"] == "seter"
	var blocked := {}
	var list: Array = buildings_layer._buildings
	for b in list:
		if b["state"] == "revet" or walk.get(b["type"], false):
			continue
		for y in range(int(b["y"]), int(b["y"]) + int(b["h"])):
			for x in range(int(b["x"]), int(b["x"]) + int(b["w"])):
				blocked[Vector2i(x, y)] = true
	var water := func(x: int, y: int) -> bool:
		return blocked.has(Vector2i(x, y)) or valley.get_value("ground", x, y) <= 2.0   # hav, innsjø, elv
	animals_layer.speed = speed
	animals_layer.refresh(list, int(buildings_layer._loose_cows), water)


func refresh_buildings() -> void:
	if settlement == null:
		return
	buildings_layer.refresh(settlement)
	if overlay.visible:
		markers.queue_redraw()   # v0.85: omrisset av tomtene følger byggene
	_refresh_animals()
	if build_bar.visible:
		refresh_build_availability()   # v0.72: et ferdig sagbruk eller steinbrudd låser opp bygg
	resources.text = resources_text()
	_fit_resources()
	if overview_panel.visible:
		_refresh_overview()
	_refresh_stats()   # v0.96 (bare når vinduet er åpent og det er et nytt punkt)
	_collect_events()
	warnings.text = warnings_text()
	warnings.modulate = COLOR_WARN if warnings.text != "" else Color.WHITE
	warnings.tooltip_text = "Click to go to the next person or place the warnings are about" if not warning_targets.is_empty() else ""
	warnings.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND if not warning_targets.is_empty() else Control.CURSOR_ARROW
	if _selected_building >= 0:
		_update_building_panel()
	if settlement.is_game_over() and not _game_over_shown:
		show_game_over()


## Hendelser fra simuleringen legges i varsellinja i EVENT_SECONDS sekunder
## Alle hendelser unntatt nye årstider går også i hendelsesloggen, med dato.
func _collect_events() -> void:
	var cal := settlement.get_calendar()
	var season: String = cal["season"]
	var date := "Year %d, %s day %d" % [cal["year"] + 1, season, cal["season_day"] + 1]
	var got := false
	for e in settlement.take_events():
		_events.append({"text": e["text"], "left": EVENT_SECONDS})
		var faces: Array = []   # M58: slik de så ut da det hendte
		for id in e.get("people", PackedInt32Array()):
			faces.append(settlement.get_look(id).merged({"name": settlement.get_person(id)["name"]}))
		if not faces.is_empty():
			_show_event_faces(faces)
		if sound != null:   # M41
			sound.on_event(int(e.get("kind", -1)))
		if int(e.get("kind", -1)) != 3:   # EventKind::NewSeason
			event_log.append({"date": date, "text": e["text"], "faces": faces})
			got = true
	while _events.size() > 4:
		_events.pop_front()
	while event_log.size() > LOG_MAX:
		event_log.pop_front()
	if got and log_panel != null and log_panel.visible:
		_fill_log()


## «Bygda har mistet 34: 20 av kulde, …» og hendelsene, nyeste først
func log_text() -> String:
	if settlement == null:
		return ""
	return log_head() + "\n\n" + _log_lines(event_log.size())


## Hendelsene fra nummer `from` − 1 og bakover
func _log_lines(from: int) -> String:
	if event_log.is_empty():
		return "No events yet."
	var lines: Array[String] = []
	for k in range(from - 1, -1, -1):
		lines.append("%s – %s" % [event_log[k]["date"], event_log[k]["text"]])
	return "\n".join(lines)


## M58: fyller loggen – de nyeste som rader, med portretter av dem det gjelder
func _fill_log() -> void:
	_log_text.text = log_head()
	for c in _log_rows.get_children():
		_log_rows.remove_child(c)
		c.queue_free()
	var first := maxi(0, event_log.size() - LOG_FACES)
	for k in range(event_log.size() - 1, first - 1, -1):
		var e: Dictionary = event_log[k]
		var row := HBoxContainer.new()
		for f in e["faces"]:
			row.add_child(_face_button(f))
		var text := Label.new()
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		text.text = "%s – %s" % [e["date"], e["text"]]
		row.add_child(text)
		_log_rows.add_child(row)
	_log_old.text = _log_lines(first) if first > 0 or event_log.is_empty() else ""


## M58: lite portrett fra en hendelse; klikk velger personen
func _face_button(look: Dictionary) -> Button:
	var b := PortraitPanel.face_button(portraits, look, look["name"])
	var id: int = look["id"]
	b.pressed.connect(func(): select_person(id))
	return b


func _show_event_faces(faces: Array) -> void:
	if _event_faces == null:
		return
	for f in faces:
		var b := _face_button(f)
		b.set_meta(&"until", Time.get_ticks_msec() + int(EVENT_SECONDS * 1000.0))
		_event_faces.add_child(b)
	while _event_faces.get_child_count() > 6:
		var old := _event_faces.get_child(0)
		_event_faces.remove_child(old)
		old.queue_free()


## Første linje i loggen: hvor mange bygda har mistet, og av hva
func log_head() -> String:
	var causes := {}
	var gone := 0
	for i in settlement.get_person_count():
		var p := settlement.get_person(i)
		if not p["dead"]:
			continue
		var c: String = p["death_cause"]
		causes[c] = causes.get(c, 0) + 1
		gone += 1
	var lines: Array[String] = []
	if gone == 0:
		lines.append("No one has died or moved away yet.")
	else:
		var parts: Array[String] = []
		for c in ["cold", "hunger", "hunger and cold", "old age", "avalanche", "landslide", "rockfall", "fire", "sickness", "drowning", "moved away"]:
			if causes.has(c):
				parts.append(("%d moved away" if c == "moved away" else "%d of " + c) % causes[c])
		lines.append("Gone from the settlement: %d (%s)" % [gone, ", ".join(parts)])
	return "\n".join(lines)


func show_log(on: bool) -> void:
	if log_panel == null:
		return
	log_panel.visible = on and settlement != null
	if log_panel.visible:
		_side_opened(log_panel)
		_fill_log()


## Hendelsespanelet (bygges i kode): overskrift, rullbar tekst og «Lukk»
func _make_log_panel() -> void:
	log_panel = PanelContainer.new()
	log_panel.visible = false
	log_panel.offset_left = 0.0
	log_panel.offset_right = 560.0
	log_panel.custom_minimum_size = Vector2(0, 520)
	var box := VBoxContainer.new()
	log_panel.add_child(box)
	var title := Label.new()
	title.text = "Events (since the settlement was opened)"
	box.add_child(title)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	_log_text = Label.new()
	_log_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_log_text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var list := VBoxContainer.new()
	list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	list.add_child(_log_text)
	_log_rows = VBoxContainer.new()
	list.add_child(_log_rows)
	_log_old = Label.new()
	_log_old.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	list.add_child(_log_old)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_log(false))
	box.add_child(close)
	$UI.add_child(log_panel)
	var open := Button.new()
	open.name = "LogButton"
	open.text = "Events"
	open.tooltip_text = "Events since the settlement was opened (H)"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_log(not log_panel.visible))
	windows_row.add_child(open)


const PRIORITY_NAMES := ["Off", "Low", "Normal", "High"]

## Livshistorie: omtrentlig vekt per enhet (kg), for «tonn båret»
const GOOD_KG := {"tommer": 150, "ved": 20, "korn": 25, "stein": 60, "hoy": 30, "ost": 5, "gras": 25, "fisk": 4,
	"mel": 25, "bord": 15, "myrmalm": 40, "jern": 10, "kjott": 10, "lin": 8, "klaer": 3, "ull": 5, "skinn": 5, "poteter": 25, "torrfisk": 2, "kull": 8, "tjaere": 30, "hund": 20}
const GOOD_TITLES := {"tommer": "logs of timber", "ved": "armfuls of firewood", "korn": "sacks of grain", "stein": "stones",
	"hoy": "loads of hay", "ost": "cheeses", "gras": "loads of grass", "fisk": "fish", "mel": "sacks of flour", "bord": "planks",
	"myrmalm": "baskets of bog ore", "jern": "iron", "kjott": "meat", "lin": "flax", "klaer": "clothes", "ull": "wool", "skinn": "hides", "poteter": "sacks of potatoes", "torrfisk": "stockfish", "kull": "baskets of charcoal", "tjaere": "barrels of tar", "hund": "dogs"}


## Livshistorien (bygges i kode): overskrift, rullbart innhold og «Lukk»
func _make_life_panel() -> void:
	life_panel = PanelContainer.new()
	life_panel.visible = false
	life_panel.offset_left = 0.0
	life_panel.offset_right = 560.0
	life_panel.custom_minimum_size = Vector2(0, 560)
	var box := VBoxContainer.new()
	life_panel.add_child(box)
	_life_title = Label.new()
	box.add_child(_life_title)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	_life_box = VBoxContainer.new()
	_life_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_life_box)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): life_panel.visible = false)
	box.add_child(close)
	$UI.add_child(life_panel)
	_dock_left(life_panel)
	UiDrag.make_draggable(life_panel)


## M58: portrettet øverst i personvinduet med beskrivelsen ved siden av; klikk åpner det store portrettet
func _make_portraits() -> void:
	portraits = PortraitCache.new()
	add_child(portraits)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	portrait_picture = TextureRect.new()
	portrait_picture.custom_minimum_size = Vector2(128, 160)
	portrait_picture.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	portrait_picture.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	portrait_picture.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND
	portrait_picture.mouse_filter = Control.MOUSE_FILTER_STOP
	portrait_picture.tooltip_text = "Larger portrait"
	portrait_picture.gui_input.connect(func(e: InputEvent):
		if e is InputEventMouseButton and e.pressed and e.button_index == MOUSE_BUTTON_LEFT:
			show_portrait(selected))
	row.add_child(portrait_picture)
	portrait_text = Label.new()
	portrait_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	portrait_text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	portrait_text.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	row.add_child(portrait_text)
	person_text.get_parent().add_child(row)
	person_text.get_parent().move_child(row, 0)
	portrait_panel = PortraitPanel.new()
	portrait_panel.portraits = portraits
	portrait_panel.person_chosen.connect(func(id): select_person(id); show_portrait(id))
	$UI.add_child(portrait_panel)
	portrait_panel.position = Vector2(700, 90)
	portrait_live = PortraitLive.new()
	portrait_picture.add_child(portrait_live)
	_event_faces = HBoxContainer.new()
	_event_faces.alignment = BoxContainer.ALIGNMENT_CENTER
	_event_faces.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_event_faces.anchor_left = 0.5
	_event_faces.anchor_right = 0.5
	_event_faces.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_event_faces.offset_top = 84.0
	$UI.add_child(_event_faces)
	$UI.move_child(_event_faces, 0)      # under vinduene


func show_portrait(id: int) -> void:
	portrait_panel.show_person(settlement, id)
	_follow_portrait()


## Det levende portrettet er i det store vinduet når det er åpent, ellers i personvinduet. Døde og utflyttede er stillbilder.
func _follow_portrait() -> void:
	var id: int = portrait_panel.person if portrait_panel.visible else selected
	var target := portrait_panel.picture if portrait_panel.visible else portrait_picture
	portrait_live.follow(target, settlement.get_look(id) if id >= 0 and settlement != null and not settlement.get_person(id)["dead"] else {})


func _clear_life_box() -> void:
	for c in _life_box.get_children():
		_life_box.remove_child(c)
		c.queue_free()


## Livshistorien til én person (også døde og utflyttede)
func show_life(id: int) -> void:
	if settlement == null or id < 0:
		return
	life_person = id
	_side_opened(life_panel)
	life_panel.visible = true
	_clear_life_box()
	var p := settlement.get_person(id)
	_life_title.text = "Life story – %s" % p["name"]
	var label := Label.new()
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	label.text = life_text(settlement.get_life(id), float(valley.get_info()["tile_m"]))
	_life_box.add_child(label)


## Teksten i livshistorien: arbeid, båret (med omtrentlig vekt), bygging, strekning og hendelser
static func life_text(life: Dictionary, tile_m: float) -> String:
	var out: Array[String] = []
	var work: Array = life.get("work", [])
	out.append("Work:")
	if work.is_empty():
		out.append("  nothing yet")
	for w in work:
		out.append("  %s: %d" % [w["text"], w["n"]])
	var hours := float(life.get("build_hours", 0.0))
	if hours >= 1.0:
		out.append("  Building work: %d hours" % roundi(hours))
	out.append("  Walked: %.1f km" % (float(life.get("walked_tiles", 0.0)) * tile_m / 1000.0))
	var carried: Dictionary = life.get("carried", {})
	if not carried.is_empty():
		out.append("")
		out.append("Carried:")
		var kg := 0.0
		for key in carried:
			out.append("  %d %s" % [carried[key], GOOD_TITLES.get(key, key)])
			kg += float(carried[key]) * float(GOOD_KG.get(key, 10))
		out.append("  In all about %s" % ("%.1f tonnes" % (kg / 1000.0) if kg >= 1000.0 else "%d kg" % roundi(kg)))
	out.append("")
	out.append("Events:")
	for e in life.get("events", []):
		out.append("  %s: %s" % [e["date"], e["text"]])
	return "\n".join(out)


## Gravplassen: én knapp per gravlagt (nyeste først) som åpner livshistorien
func show_graves(building_id: int) -> void:
	if settlement == null or building_id < 0:
		return
	var b: Dictionary = settlement.get_buildings()[building_id]
	life_person = -1
	_side_opened(life_panel)
	life_panel.visible = true
	_clear_life_box()
	var graves: Array = b.get("graves", [])
	_life_title.text = "The buried (%d)" % graves.size()
	for i in range(graves.size() - 1, -1, -1):
		var g: Dictionary = graves[i]
		var btn := Button.new()
		btn.text = "† %s, %d years, %s" % [g["name"], g["age"], g["cause"]]
		btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
		btn.focus_mode = Control.FOCUS_NONE
		var pid: int = g["id"]
		btn.custom_minimum_size.y = PortraitPanel.SMALL.y + 10   # M58: bleknet portrett
		btn.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
		for c in ["icon_normal_color", "icon_hover_color", "icon_pressed_color"]:
			btn.add_theme_color_override(c, Color(0.85, 0.85, 0.9, 0.6))
		portraits.show_in(btn, &"icon", settlement.get_look(pid), PortraitPanel.SMALL)
		btn.pressed.connect(func(): show_life(pid))
		_life_box.add_child(btn)


## M24: vinduet med arbeidsprioriteter – én rad per slag fellesarbeid, fire knapper (den valgte er trykket inn)
func _make_priority_panel() -> void:
	priority_panel = PanelContainer.new()
	priority_panel.visible = false
	priority_panel.offset_left = 0.0
	priority_panel.offset_right = 600.0
	var box := VBoxContainer.new()
	priority_panel.add_child(box)
	var title := Label.new()
	title.text = "Priorities for shared work"
	box.add_child(title)
	var help := Label.new()
	help.text = "High: people with a fixed job help too. Off: not done."
	help.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	help.add_theme_font_size_override("font_size", 13)
	box.add_child(help)
	_priority_grid = GridContainer.new()
	_priority_grid.columns = 5
	box.add_child(_priority_grid)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_priorities(false))
	box.add_child(close)
	$UI.add_child(priority_panel)
	var open := Button.new()
	open.name = "PriorityButton"
	open.text = "Priorities"
	open.tooltip_text = "What the shared work should put first (P)"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_priorities(not priority_panel.visible))
	windows_row.add_child(open)


func show_priorities(on: bool) -> void:
	if priority_panel == null:
		return
	priority_panel.visible = on and settlement != null
	if not priority_panel.visible:
		return
	_side_opened(priority_panel)
	var grid := _priority_grid
	if _priority_buttons.is_empty():
		for w in settlement.get_work_priorities():
			var name_label := Label.new()
			name_label.text = w["name"]
			name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			grid.add_child(name_label)
			var row: Array = []
			for p in 4:
				var b := Button.new()
				b.text = PRIORITY_NAMES[p]
				b.toggle_mode = true
				b.focus_mode = Control.FOCUS_NONE
				var kind: int = w["id"]
				b.pressed.connect(func(): set_work_priority(kind, p))
				grid.add_child(b)
				row.append(b)
			_priority_buttons.append(row)
	for w in settlement.get_work_priorities():
		_show_priority(int(w["id"]), int(w["priority"]))


func _show_priority(kind: int, priority: int) -> void:
	var row: Array = _priority_buttons[kind]
	for p in 4:
		row[p].set_pressed_no_signal(p == priority)
		row[p].modulate = Color(1, 1, 1) if p == priority else Color(1, 1, 1, 0.45)   # valgt tydelig, resten dempet
		row[p].add_theme_color_override("font_pressed_color", Color(1.0, 0.86, 0.35))


## M39: vinduet «Handel» – én rad per vare: lager, av/selg/kjøp, nivå og pris
func _make_trade_panel() -> void:
	trade_panel = PanelContainer.new()
	trade_panel.visible = false
	trade_panel.offset_right = 640.0
	var box := VBoxContainer.new()
	trade_panel.add_child(box)
	var title := Label.new()
	title.text = "Trade with the neighbouring land"
	box.add_child(title)
	_trade_head = Label.new()
	_trade_head.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_trade_head.add_theme_font_size_override("font_size", 13)
	box.add_child(_trade_head)
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(0, 380)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	_trade_grid = GridContainer.new()
	_trade_grid.columns = 7
	_trade_grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_trade_grid)
	var horse_row := HBoxContainer.new()   # M42: bestill hester
	box.add_child(horse_row)
	_horse_label = Label.new()
	_horse_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_horse_label.add_theme_font_size_override("font_size", 13)
	horse_row.add_child(_horse_label)
	_horse_spin = SpinBox.new()
	_horse_spin.min_value = 0
	_horse_spin.max_value = 20
	_horse_spin.custom_minimum_size = Vector2(90, 0)
	_horse_spin.value_changed.connect(func(v): set_horse_order(int(v)))
	horse_row.add_child(_horse_spin)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_trade(false))
	box.add_child(close)
	$UI.add_child(trade_panel)
	var open := Button.new()
	open.name = "TradeButton"
	open.text = "Trade"
	open.tooltip_text = "Trade with the neighbouring land: what the merchant should buy and sell"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_trade(not trade_panel.visible))
	windows_row2 = HBoxContainer.new()   # raden under: Prioriteter og Handel
	windows_row2.visible = windows_row.visible
	windows_row.get_parent().add_child(windows_row2)
	windows_row.get_parent().move_child(windows_row2, windows_row.get_index() + 1)
	var prio := windows_row.get_node_or_null("PriorityButton")
	if prio != null:
		prio.reparent(windows_row2)
	windows_row2.add_child(open)


## M40: vinduet «Tinget» – bygdeloven (fire knapper), klassene og oppslutningen
func _make_ting_panel() -> void:
	ting_panel = PanelContainer.new()
	ting_panel.visible = false
	ting_panel.offset_right = 520.0
	var box := VBoxContainer.new()
	ting_panel.add_child(box)
	var title := Label.new()
	title.text = "The assembly and the settlement law"
	box.add_child(title)
	var row := HBoxContainer.new()
	box.add_child(row)
	for i in 4:
		var b := Button.new()
		b.text = POLICY_NAMES[i]
		b.toggle_mode = true
		b.focus_mode = Control.FOCUS_NONE
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.tooltip_text = POLICY_HELP[i]
		b.pressed.connect(func(): set_policy(i))
		row.add_child(b)
		_policy_buttons.append(b)
	var hrow := HBoxContainer.new()   # M55: høytidene som sedvane
	box.add_child(hrow)
	for i in 3:
		var c := CheckBox.new()
		c.text = HOLIDAY_NAMES[i]
		c.tooltip_text = HOLIDAY_HELP[i]
		c.focus_mode = Control.FOCUS_NONE
		var bit := 1 << i
		c.toggled.connect(func(on: bool): set_holiday(bit, on))
		hrow.add_child(c)
		_holiday_checks.append(c)
	_heir_button = Button.new()   # M54: arveregelen
	_heir_button.focus_mode = Control.FOCUS_NONE
	_heir_button.tooltip_text = "Who inherits the farm: the eldest child, or (by old custom) the eldest son, if there is one."
	_heir_button.pressed.connect(func(): set_heir_rule(1 - settlement.get_heir_rule()) if settlement != null else null)
	box.add_child(_heir_button)
	_ting_text = Label.new()
	_ting_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_ting_text.custom_minimum_size = Vector2(480, 0)
	box.add_child(_ting_text)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_ting(false))
	box.add_child(close)
	$UI.add_child(ting_panel)
	var open := Button.new()
	open.name = "TingButton"
	open.text = "Assembly"
	open.tooltip_text = "The settlement law, the classes and the assembly"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_ting(not ting_panel.visible))
	windows_row2.add_child(open)


## M46: vinduet «Goals» – målene med hake og framdrift (tast O)
func _make_goals_panel() -> void:
	goals_panel = PanelContainer.new()
	goals_panel.visible = false
	goals_panel.offset_right = 460.0
	var box := VBoxContainer.new()
	goals_panel.add_child(box)
	var title := Label.new()
	title.text = "Goals"
	box.add_child(title)
	_goals_text = Label.new()
	_goals_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_goals_text.custom_minimum_size = Vector2(420, 0)
	box.add_child(_goals_text)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_goals(false))
	box.add_child(close)
	$UI.add_child(goals_panel)
	var open := Button.new()
	open.name = "GoalsButton"
	open.text = "Goals"
	open.tooltip_text = "The goals of the settlement (O)"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_goals(not goals_panel.visible))
	windows_row2.add_child(open)


## v0.96: statistikkvinduet – bygdas historie som grafer (tast T). [navn, nøkkel i get_history(), farge]
const STATS_SERIES := [
	["People", "people", Color(0.95, 0.85, 0.55)],
	["Food (days)", "food_days", Color(0.55, 0.85, 0.45)],
	["Firewood (days)", "firewood_days", Color(0.95, 0.55, 0.3)],
	["Mood", "mood", Color(0.6, 0.75, 1.0)],
	["Born (total)", "births", Color(0.85, 0.6, 0.95)],
	["Died (total)", "deaths", Color(0.8, 0.8, 0.8)],
	["Animals", "animals", Color(0.75, 0.6, 0.4)],
]


func _make_stats_panel() -> void:
	stats_panel = PanelContainer.new()
	stats_panel.visible = false
	stats_panel.offset_right = 620.0
	var box := VBoxContainer.new()
	stats_panel.add_child(box)
	var title := Label.new()
	title.text = "Statistics"
	box.add_child(title)
	var grid := GridContainer.new()
	grid.columns = 4
	box.add_child(grid)
	for i in STATS_SERIES.size():
		var c := CheckBox.new()
		c.text = STATS_SERIES[i][0]
		c.button_pressed = _stats_on[i]
		c.focus_mode = Control.FOCUS_NONE
		c.add_theme_color_override("font_color", STATS_SERIES[i][2])
		c.add_theme_color_override("font_pressed_color", STATS_SERIES[i][2])
		c.toggled.connect(func(on: bool):
			_stats_on[i] = on
			_stats_last_day = -1
			_refresh_stats())
		grid.add_child(c)
		_stats_checks.append(c)
	stats_graph = StatsGraph.new()
	box.add_child(stats_graph)
	_stats_text = Label.new()
	_stats_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_stats_text.custom_minimum_size = Vector2(580, 0)
	_stats_text.add_theme_font_size_override("font_size", 13)
	box.add_child(_stats_text)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_stats(false))
	box.add_child(close)
	$UI.add_child(stats_panel)
	var open := Button.new()
	open.name = "StatsButton"
	open.text = "Statistics"
	open.tooltip_text = "The history of the settlement as graphs: people, food, firewood, mood (T)"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_stats(not stats_panel.visible))
	windows_row2.add_child(open)


## v0.96: et klikk på varsellinja flytter kameraet til neste sted varslene gjelder
func _on_warnings_input(e: InputEvent) -> void:
	if e is InputEventMouseButton and e.pressed and e.button_index == MOUSE_BUTTON_LEFT:
		jump_to_warning()


func jump_to_warning() -> bool:
	if warning_targets.is_empty():
		return false
	_warning_next = _warning_next % warning_targets.size()
	camera.position = warning_targets[_warning_next]
	_warning_next += 1
	return true


func show_stats(on: bool) -> void:
	if stats_panel == null:
		return
	stats_panel.visible = on and settlement != null
	if not stats_panel.visible:
		return
	_side_opened(stats_panel)
	_stats_last_day = -1
	_refresh_stats()


## Grafene og en kort tekst om de siste årene (bare når det har kommet et nytt punkt)
func _refresh_stats() -> void:
	if stats_panel == null or not stats_panel.visible or settlement == null:
		return
	var h: Dictionary = settlement.get_history()
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	var last := days[days.size() - 1] if days.size() > 0 else -1
	if last == _stats_last_day:
		return
	_stats_last_day = last
	var series: Array = []
	for i in STATS_SERIES.size():
		if not _stats_on[i]:
			continue
		var vals := PackedFloat32Array()
		for v in h.get(STATS_SERIES[i][1], []):
			vals.append(maxf(0.0, float(v)) * (100.0 if STATS_SERIES[i][1] == "mood" else 1.0))
		series.append({"name": STATS_SERIES[i][0], "color": STATS_SERIES[i][2], "values": vals})
	stats_graph.set_data(days, series)
	_stats_text.text = stats_summary(h)


## Kort sammendrag: folketall nå og for et år siden, fødte og døde det siste året
static func stats_summary(h: Dictionary) -> String:
	var days: PackedInt32Array = h.get("day", PackedInt32Array())
	if days.size() == 0:
		return "The first point is recorded after 10 days."
	var n := days.size() - 1
	var back := n
	while back > 0 and days[n] - days[back - 1] <= 365:
		back -= 1
	var people: PackedInt32Array = h["people"]
	var births: PackedInt32Array = h["births"]
	var deaths: PackedInt32Array = h["deaths"]
	var lines: Array[String] = []
	lines.append("Now %d people%s. Born since the founding: %d, died: %d." % [people[n],
		" (%+d in the last year)" % (people[n] - people[back]) if back < n else "", births[n], deaths[n]])
	if back < n:
		lines.append("The last year: %d born, %d died." % [births[n] - births[back], deaths[n] - deaths[back]])
	lines.append("Each graph has its own scale; the numbers on the left belong to the first one. Point at a graph to read the values.")
	return "\n".join(lines)


## M50: bygdeboka – kapittelfaner med tekst, eksport til HTML og tekst
func _make_book_panel() -> void:
	book_panel = PanelContainer.new()
	book_panel.visible = false
	book_panel.anchor_left = 0.5
	book_panel.anchor_right = 0.5
	book_panel.anchor_top = 0.5
	book_panel.anchor_bottom = 0.5
	book_panel.offset_left = -400.0
	book_panel.offset_right = 400.0
	book_panel.offset_top = -320.0
	book_panel.offset_bottom = 320.0
	var box := VBoxContainer.new()
	book_panel.add_child(box)
	_book_title = Label.new()
	_book_title.text = "Village book"
	_book_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(_book_title)
	_book_tabs = TabContainer.new()
	_book_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	box.add_child(_book_tabs)
	var row := HBoxContainer.new()
	box.add_child(row)
	var export := Button.new()
	export.text = "Export (HTML and text)"
	export.focus_mode = Control.FOCUS_NONE
	export.pressed.connect(export_book_with_pictures)
	row.add_child(export)
	_book_status = Label.new()
	_book_status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_book_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	row.add_child(_book_status)
	var close := Button.new()
	close.text = "Close"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_book(false))
	row.add_child(close)
	$UI.add_child(book_panel)
	var open := Button.new()   # i bygdeoversikten
	open.name = "BookButton"
	open.text = "Village book"
	open.tooltip_text = "The story of the settlement: farms, families, years and the dead"
	open.focus_mode = Control.FOCUS_NONE
	open.pressed.connect(func(): show_book(true))
	$UI/Overview/VBox.add_child(open)


func book_title() -> String:
	var region: String = valley.get_info().get("region", "") if valley != null else ""
	return "The Village Book" + (" of the valley in " + region if region != "" else "")


func show_book(on: bool) -> void:
	if book_panel == null:
		return
	book_panel.visible = on and settlement != null
	if not book_panel.visible:
		return
	var region: String = valley.get_info().get("region", "") if valley != null else ""
	book = VillageBook.build(settlement, book_title(), "a valley in " + region if region != "" else "the valley")
	_book_title.text = "%s – year %d" % [book["title"], book["year"]]
	for c in _book_tabs.get_children():
		_book_tabs.remove_child(c)
		c.queue_free()
	for ch in book["chapters"]:
		var text := RichTextLabel.new()
		text.name = String(ch["title"])
		text.bbcode_enabled = true
		VillageBook.fill(text, ch, func(id: int) -> Texture2D: return _book_picture(text, id))
		text.selection_enabled = true
		_book_tabs.add_child(text)
	_book_status.text = ""


## M58: plass til portrettet i boka; fylles når det er tegnet (null uten skjerm)
func _book_picture(text: RichTextLabel, id: int) -> Texture2D:
	if DisplayServer.get_name() == "headless":
		return null
	var tex := ImageTexture.create_from_image(Image.create(BOOK_FACE.x, BOOK_FACE.y, false, Image.FORMAT_RGB8))
	portraits.ask(text, settlement.get_look(id), BOOK_FACE, func(t: Texture2D): tex.update(t.get_image()))
	return tex


## Portrettene i boka som PNG i base64, til HTML-fila
func _book_pictures() -> Dictionary:
	var people := {}
	for ch in book["chapters"]:
		for row in ch["faces"].values():
			for id in row:
				people[id] = settlement.get_look(id)
	var out := {}
	var drawn: Dictionary = await portraits.draw_all(people.values(), BOOK_FACE)
	for id in drawn:
		out[id] = Marshalls.raw_to_base64(drawn[id].get_image().save_png_to_buffer())
	return out


## Knappen: venter på portrettene og skriver boka med dem
func export_book_with_pictures() -> void:
	if book.is_empty():
		return
	var b := book
	_book_status.text = "Drawing the portraits …"
	var pictures: Dictionary = await _book_pictures()
	if book == b:
		export_book(pictures)


## Skriver boka til user://bygdebok/ (testene: user://test_bygdebok/); gir HTML-stien
func export_book(pictures := {}) -> String:
	if book.is_empty():
		return ""
	var dir := "user://test_bygdebok" if SaveGame.testing() else "user://bygdebok"
	var name := save_name.text.strip_edges() if save_name != null and save_name.text.strip_edges() != "" else "settlement"
	var path := VillageBook.export(book, name, dir, pictures)
	_book_status.text = ("Written to " + ProjectSettings.globalize_path(path)) if path != "" else "Could not write the book"
	return path


func show_goals(on: bool) -> void:
	if goals_panel == null:
		return
	goals_panel.visible = on and settlement != null
	if not goals_panel.visible:
		return
	_side_opened(goals_panel)
	_goals_text.text = Scenarios.goals_text(settlement.get_goals(), 24000)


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


func show_ting(on: bool) -> void:
	if ting_panel == null:
		return
	ting_panel.visible = on and settlement != null
	if not ting_panel.visible:
		return
	_side_opened(ting_panel)
	var pol: Dictionary = settlement.get_politics()
	_ting_text.text = ting_text(pol, int(settlement.get_calendar()["day"]))
	_show_policy(int(pol["policy"]))
	_heir_button.text = heir_rule_text(settlement.get_heir_rule())
	var hol_on := int(settlement.get_holidays().get("on", 7))
	for i in _holiday_checks.size():
		_holiday_checks[i].set_pressed_no_signal((hol_on & (1 << i)) != 0)


## M55: slå en høytid av eller på (sedvane i tinget)
func set_holiday(bit: int, on: bool) -> void:
	if settlement == null:
		return
	var bits := int(settlement.get_holidays().get("on", 7))
	settlement.set_holidays_on((bits | bit) if on else (bits & ~bit))


static func heir_rule_text(rule: int) -> String:   # M54
	return "Inheritance: %s (click to change)" % ("eldest son" if rule == 1 else "eldest child")


## M54: arveregelen (0 eldste barn, 1 eldste sønn)
func set_heir_rule(rule: int) -> void:
	if settlement == null:
		return
	settlement.set_heir_rule(rule)
	if _heir_button != null:
		_heir_button.text = heir_rule_text(settlement.get_heir_rule())


func _show_policy(k: int) -> void:
	for i in _policy_buttons.size():
		_policy_buttons[i].set_pressed_no_signal(i == k)
		_policy_buttons[i].modulate = Color(1, 1, 1) if i == k else Color(1, 1, 1, 0.45)


## M40: ny bygdelov (kommando, gjelder fra neste tick)
func set_policy(k: int) -> void:
	if settlement == null:
		return
	settlement.set_policy(k)
	_show_policy(k)


## M39: «Kjøpmannen kommer dag 110 (om 12 dager)» osv.
static func trade_head_text(t: Dictionary, today: int) -> String:
	var lines: Array[String] = []
	if int(t.get("post", -1)) < 0:
		lines.append("Build a trading post by the sea, and the merchant will come in summer (days 90–300).")
	else:
		var next := int(t["next_day"])
		lines.append("The merchant comes on day %d (in %d days) and trades up to %d goods each way." % [
			next + 1, posmod(next - today, 365), int(t["capacity"])])
	lines.append("Relations with the neighbouring land: %d of 100 – money: %.1f coins – visits: %d" % [
		roundi(float(t["relation"])), float(t["credit"]), int(t["visits"])])
	lines.append("Sell: everything above the level. Buy: up to the level, as far as the money goes. Glass, stoves and mowers are not made in the settlement.")
	return "\n".join(lines)


## M42: «Hester bestilt: …»
static func horse_order_text(t: Dictionary) -> String:
	var s := "Horses ordered: %d (%.0f coins each, coming with the merchant)" % [int(t.get("horse_order", 0)), float(t.get("horse_price", 0.0))]
	if not t.get("has_stall", false):
		s += " – build a stable first"
	return s


func show_trade(on: bool) -> void:
	if trade_panel == null:
		return
	trade_panel.visible = on and settlement != null
	if not trade_panel.visible:
		return
	_side_opened(trade_panel)
	var t: Dictionary = settlement.get_trade()
	if _trade_rows.is_empty():
		for h in ["Good", "In store", "", "", "", "Level", "Price (sell / buy)"]:
			var l := Label.new()
			l.text = h
			l.add_theme_font_size_override("font_size", 13)
			_trade_grid.add_child(l)
		for g in t["goods"]:
			var k: int = g["index"]
			var name_label := Label.new()
			name_label.text = g["name"]
			name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			_trade_grid.add_child(name_label)
			var stock := Label.new()
			_trade_grid.add_child(stock)
			var modes: Array = []
			for m in 3:
				var b := Button.new()
				b.text = TRADE_MODES[m]
				b.toggle_mode = true
				b.focus_mode = Control.FOCUS_NONE
				b.pressed.connect(func(): set_trade(k, m, -1))
				_trade_grid.add_child(b)
				modes.append(b)
			var level := SpinBox.new()
			level.min_value = 0
			level.max_value = 5000
			level.step = 10
			level.custom_minimum_size = Vector2(90, 0)
			level.value_changed.connect(func(v): set_trade(k, -1, int(v)))
			_trade_grid.add_child(level)
			var price := Label.new()
			_trade_grid.add_child(price)
			_trade_rows[k] = {"mode": modes, "level": level, "stock": stock, "price": price}
	_trade_head.text = trade_head_text(t, int(settlement.get_calendar()["day"]))
	_horse_label.text = horse_order_text(t)
	if not _horse_spin.get_line_edit().has_focus():
		_horse_spin.set_value_no_signal(int(t.get("horse_order", 0)))
	for g in t["goods"]:
		var row: Dictionary = _trade_rows[int(g["index"])]
		row["stock"].text = str(g["stock"])
		row["price"].text = "%.1f / %.1f" % [float(g["sell"]), float(g["buy"])]
		if not row["level"].get_line_edit().has_focus():
			row["level"].set_value_no_signal(int(g["level"]))
		_show_trade_mode(int(g["index"]), int(g["mode"]))


func _show_trade_mode(k: int, mode: int) -> void:
	var row: Array = _trade_rows[k]["mode"]
	for m in 3:
		row[m].set_pressed_no_signal(m == mode)
		row[m].modulate = Color(1, 1, 1) if m == mode else Color(1, 1, 1, 0.45)


## M42: hester kjøpmannen skal ha med neste gang (kommando)
func set_horse_order(n: int) -> void:
	if settlement != null:
		settlement.set_horse_order(n)


## M39: setter handelen for varen (mode -1 / level -1 = som før); kommando, gjelder fra neste tick
func set_trade(k: int, mode: int, level: int) -> void:
	if settlement == null:
		return
	var row: Dictionary = _trade_rows.get(k, {})
	if mode < 0:
		mode = 0
		if not row.is_empty():
			for m in 3:
				if row["mode"][m].button_pressed:
					mode = m
	if level < 0:
		level = int(row["level"].value) if not row.is_empty() else 0
	settlement.set_trade(k, mode, level)
	if not row.is_empty():
		_show_trade_mode(k, mode)


## Setter prioriteten (kommando, utføres neste tick) og viser valget straks
func set_work_priority(kind: int, priority: int) -> void:
	if settlement == null:
		return
	settlement.set_work_priority(kind, priority)
	if kind < _priority_buttons.size():
		_show_priority(kind, priority)


## «3 sulter, 2 fryser» og de siste hendelsene; "" når alt er rolig
const TREES_LOW := 40   # v0.94: «running out» i byggvinduet til tømmerhogsten


## v0.96: stedene varslene gjelder (folk som sulter eller fryser, uthogde hogster); et klikk på varsellinja går til neste
var warning_targets: Array[Vector2] = []
var _warning_next := 0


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


func warnings_text() -> String:
	if settlement == null:
		return ""
	var hungry := 0
	var cold := 0
	var ill := 0
	warning_targets.clear()
	var pos := settlement.get_positions()
	var needs := settlement.get_needs()
	for i in needs.size():
		var n: int = needs[i]
		hungry += 1 if n & 1 else 0
		cold += 1 if n & 2 else 0
		ill += 1 if n & 16 and not n & 12 else 0   # M51
		if n & 3 and not n & 12 and i < pos.size():
			warning_targets.append(pos[i])
	var parts: Array[String] = []
	var cal := settlement.get_calendar()   # M21: folk uten hus fryser i hjel om vinteren
	if int(cal["day"]) >= 150:
		var homeless: int = settlement.get_overview()["homeless"]
		if homeless > 0:
			parts.append("%d without a house – build log houses before winter" % homeless if int(cal["day"]) < 210
				else "%d without a house are freezing" % homeless)
	if hungry > 0 or cold > 0:
		var who: Array[String] = []
		if hungry > 0:
			who.append("%d starving" % hungry)
		if cold > 0:
			who.append("%d freezing" % cold)
		parts.append(", ".join(who))
	if ill > 0:   # M51
		parts.append("%d sick%s" % [ill, " – epidemic" if settlement.get_overview().get("epidemic", false) else ""])
	var ov := settlement.get_overview()
	parts.append_array(season_warnings(int(cal["day"]), float(ov["food_days"]), float(ov["firewood_days"])))   # v0.96
	var bare := 0   # v0.94: tømmerhogster uten trær igjen
	for b in settlement.get_buildings():
		if int(b.get("trees_left", -1)) == 0:
			bare += 1
			warning_targets.append(Vector2(b["x"] + b["w"] * 0.5, b["y"] + b["h"] * 0.5))
	if bare > 0:
		parts.append("%s no trees left to fell – build a new camp in the forest" % ("A woodcutter's camp has" if bare == 1
			else "%d woodcutter's camps have" % bare))
	for e in _events:
		parts.append(e["text"])
	return "   ·   ".join(parts)


func show_game_over() -> void:
	_game_over_shown = true
	game_over_panel.visible = true
	var lbl := game_over_panel.get_node_or_null("VBox/Text") as Label
	if lbl != null and settlement != null:   # M46: hvor lenge bygda levde og målene som ble nådd
		var reached: Array[String] = []
		for g in settlement.get_goals():
			if g["done"]:
				reached.append(String(g["name"]))
		var years := int(settlement.get_tick()) / 24000
		lbl.text = "The settlement is empty: everyone has died or moved away.\nIt lived for %d %s.\nGoals reached: %s" % [
			years, "year" if years == 1 else "years", ", ".join(reached) if reached.size() > 0 else "none"]
	set_speed(0)


func select_building(id: int) -> void:
	_selected_building = id
	buildings_layer.selected = id
	building_panel.visible = id >= 0
	if id >= 0 and selected >= 0:
		select_person(-1)
	_update_building_panel()
	buildings_layer.queue_redraw()


func _update_building_panel() -> void:
	if settlement == null or _selected_building < 0:
		return
	var bs: Array = settlement.get_buildings()
	if _selected_building >= bs.size():
		return
	var b: Dictionary = bs[_selected_building]
	if b["state"] == "revet":
		select_building(-1)
		return
	var reason := settlement.get_demolish_reason(_selected_building)
	demolish_button.disabled = reason != ""
	demolish_button.tooltip_text = reason
	demolish_button.text = "Cancel the site" if b["state"] == "tomt" else "Demolish"
	var can_buy: bool = b["state"] == "ferdig" and b["cows_capacity"] > 0 and not b.get("seter", false)   # M21
	var animal: String = b.get("animal", "ku")   # M31, M35: fjøset kjøper sin dyreart
	buy_cow_button.visible = can_buy
	graves_button.visible = b.get("graveyard", false) and b.get("graves", []).size() > 0   # livshistorie
	if can_buy:
		var why := settlement.get_buy_cow_reason(_selected_building)
		buy_cow_button.disabled = why != ""
		buy_cow_button.tooltip_text = why
		buy_cow_button.text = "Buy a %s (%d grain)%s" % [ANIMAL_ONE.get(animal, "cow"), int(_animal_prices.get(animal, _cow_price)),
			"" if why == "" else " – " + why.to_lower()]
	var lines: Array[String] = [b["name"], "Status: %s%s" % ["building site" if b["state"] == "tomt" else "finished",
		" (%d×%d)" % [b["w"], b["h"]]]]
	var chosen := option_names(int(b.get("options", 0)) & ~OPT_FOUNDATION)   # M25: grunnmur står i tilstanden
	if chosen != "":
		lines.append("Built with: " + chosen)
	_update_refit_button(b)
	_update_float_button(b)
	var fl := float_line(b, settlement.get_float_info())   # M56
	if fl != "":
		lines.append(fl)
	if int(b.get("refit", 0)) != 0:   # v0.86: ombygging
		lines.append(refit_line(b, _types.get(b["type"], {})))
	if b["state"] == "ferdig":
		lines.append_array(condition_lines(b))
	if b.get("manure_cellar", false):
		lines.append("Manure in the cellar: %d/%d" % [b["manure"], b["manure_capacity"]])
	if int(b.get("manure_need", 0)) > 0 and b["state"] == "ferdig":
		lines.append("Manured this year: %d/%d manure" % [b["fertilized"], b["manure_need"]])
	var hz := hazard_text(settlement.get_hazard(b["x"], b["y"], b["w"], b["h"]))   # M17
	if hz != "":
		lines.append(hz)
	if String(b.get("farm", "")) != "":   # M50: gårdsnavnet
		lines.append("Farm: %s" % b["farm"])
	lines.append_array(guard_lines(b))   # M19
	if b["timber_cost"] > 0:
		lines.append("Timber: %d/%d" % [b["timber_delivered"], b["timber_cost"]])
	if b["stone_cost"] > 0:
		lines.append("Stone: %d/%d" % [b["stone_delivered"], b["stone_cost"]])
	if int(b.get("planks_cost", 0)) > 0 and b["state"] == "tomt":   # M27
		lines.append("Planks: %d/%d" % [b["planks_delivered"], b["planks_cost"]])
	if b.get("fishery", false) and b["state"] == "ferdig":
		lines.append_array(fishery_lines(b, settlement.get_overview() if b.get("boat", false) else {}))
	if b.get("mill", false) and b["state"] == "ferdig":   # M26
		lines.append_array(mill_lines(b))
	if b.get("trade", false) and b["state"] == "ferdig":   # M39
		lines.append(trade_head_text(settlement.get_trade(), int(settlement.get_calendar()["day"])))
	if b.get("graveyard", false):   # M23
		lines.append_array(graveyard_lines(b))
	if int(b.get("trees_left", -1)) >= 0:   # v0.94: skogen rundt hogsten
		var left := int(b["trees_left"])
		var young := int(b.get("trees_young", 0))   # v0.95: ungskog som vokser opp
		lines.append("Trees in reach: %d%s" % [left, ("  – cut down: wait for the young trees or build a new camp" if young > 0
			else "  – cut down: build a new camp in the forest") if left == 0 else "  – running out" if left < TREES_LOW else ""])
		if young > 0:
			lines.append("Young trees growing: %d" % young)
	if b["quarry"]:
		var ore: bool = b.get("quarry_good", "stein") == "myrmalm"   # M28: malmgrop
		lines.append("%s: %d %%" % ["Ore richness" if ore else "Stone richness", roundi(b["quarry_richness"] * 100.0)])
		lines.append("%s in the stack: %d/%d" % ["Bog ore" if ore else "Stone", b["stone_stack"], b["quarry_capacity"]])
	if b["work_total"] > 0:
		lines.append("Work: %d/%d" % [b["work_done"], b["work_total"]])
	if b["unreachable"]:
		lines.append("Cannot be reached")
	lines.append_array(site_wait_lines(int(b.get("wait", 0))))
	if b["capacity"] > 0:
		var st: Dictionary = b["stock"]
		lines.append("In store: timber %d, firewood %d, grain %d, stone %d, hay %d, cheese %d, fish %d" % [st["tommer"], st["ved"],
			st["korn"], st["stein"], st["hoy"], st["ost"], st["fisk"]])
		lines.append("Space: %d/%d used" % [b["used"], b["capacity"]])
		var acc: PackedStringArray = b["accepts"]
		if not acc.is_empty():
			lines.append("Accepts: %s" % ", ".join(acc))
		var f: float = b["spoil_factor"]
		lines.append("Grain spoilage: %s" % ("none" if f <= 0.0 else "low" if f < 1.0 else "normal"))
	if b.get("seter", false):
		lines.append_array(seter_lines(b))
		if b.get("pastured", false):   # M52
			lines.append(predator_line(b))
	elif b["cows_capacity"] > 0:
		var animal_b: String = b.get("animal", "ku")   # M31, M35
		lines.append("%s: %d/%d" % [ANIMAL_MANY.get(animal_b, "Cows"), b["cows"], b["cows_capacity"]])
		if b["state"] == "ferdig":
			lines.append("Hay: %d/%d" % [b["hay"], b["hay_capacity"]])
			if int(b["cheese_capacity"]) > 0:
				lines.append("%s in the stack: %d/%d" % ["Wool" if animal_b == "sau" else "Cheese", b["cheese_stack"], b["cheese_capacity"]])
			if ANIMAL_NOTE.has(animal_b):
				lines.append(ANIMAL_NOTE[animal_b])
			if b["hungry_days"] > 0:
				lines.append("Starving: %d days" % b["hungry_days"])
			if b.get("pastured", false) and animal_b in ["ku", "sau", "geit"]:   # M52
				lines.append(predator_line(b))
	if b["hay_rack"]:
		lines.append_array(rack_lines(b, int(settlement.get_weather()["dry_streak"])))
	if b.get("fish_rack", false) and b["state"] == "ferdig":   # M48
		lines.append_array(stockfish_lines(b))
	if int(b.get("tar_need", 0)) > 0 and b["state"] == "ferdig":   # M49
		lines.append("Tarred roof (40 % longer life)" if int(b["tar"]) >= int(b["tar_need"])
			else "Roof waiting for tar: %d/%d" % [int(b["tar"]), int(b["tar_need"])])
	if b.get("boat", false) and b["state"] == "ferdig":
		lines.append("Boats tarred this year: 20 % more fish" if b.get("boat_tarred", false) else "Boats not tarred (1 tar from store on day 1 gives 20 % more fish)")
	if b.has("field") and b["meadow"]:
		lines.append_array(meadow_lines(b, int(settlement.get_calendar()["day"])))
	elif b.has("field"):
		var f: Array = Array(b["field"])
		lines.append("Frost-free: days %d–%d%s" % [b["sow_start"] + 1, b["frost_day"], "  (sowing time)" if b["sow_ok"] else ""])
		lines.append("Fallow %d, sown %d, ripe %d" % [f.count(0), f.count(1), f.count(2)])
		lines.append("%s: %d/%d" % ["Flax stack" if b.get("field_crop", "") == "lin" else "Grain stack", b["grain_stack"], b["stack_capacity"]])
	if b["timber_capacity"] > 0 and b["state"] == "ferdig":
		lines.append("Timber in: %d/%d" % [b["timber_in"], b["timber_capacity"]])
	if b["firewood_capacity"] > 0 and b["state"] == "ferdig":
		lines.append("Firewood: %d/%d" % [b["firewood"], b["firewood_capacity"]])
		if b["type"] in ["tommerhus", "vaningshus"] and b["household"] >= 0:
			lines.append("Heated: %s" % ("yes" if b["heated"] else "no"))
		if int(b.get("glass_need", 0)) > 0:   # M42
			lines.append_array(home_lines(b))
	if b.get("owner", -1) >= 0 and b["state"] == "ferdig":   # M54: odel
		lines.append(odel_line(b))
	if b.get("retire_house", false) and b["state"] == "ferdig" and int(b["household"]) < 0:
		lines.append("Empty – waiting for an old couple to hand over their farm")
	var hhs: Array = b.get("households", [])   # M21: hovedhusstanden og innerstene
	if not hhs.is_empty():
		var by_hh := {}
		for i in settlement.get_person_count():
			var member := settlement.get_person(i)
			if not member["dead"] and member["household"] in hhs:
				if not by_hh.has(member["household"]):
					by_hh[member["household"]] = []
				by_hh[member["household"]].append(member["first_name"])
		for k in hhs.size():
			var names: Array = by_hh.get(hhs[k], [])
			lines.append("%s: household %d (%s)" % ["Lives here" if k == 0 else "Lodger", hhs[k], ", ".join(names)])
		if b["beds"] > 0:
			lines.append("Beds: %d/%d in use" % [b["beds"] - b["beds_free"], b["beds"]])
	if b["slots"] > 0:
		var names: Array[String] = []
		for w in b["workers"]:
			names.append(w["name"])
		lines.append("Workers: %s" % (", ".join(names) if not names.is_empty() else "none"))
	building_title.text = lines[0]
	building_text.text = "\n".join(lines.slice(1))
	workers_row.visible = b["slots"] > 0
	$UI/Building/VBox/Actions/WorkersLabel.visible = workers_row.visible
	$UI/Building/VBox/Actions/Workers/Count.text = "%d working, %d wanted (of %d)" % [b["workers"].size(),
		b["workers_wanted"], b["slots"]]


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


func _change_workers(d: int) -> void:
	if settlement == null or _selected_building < 0:
		return
	var b: Dictionary = settlement.get_buildings()[_selected_building]
	settlement.set_workers(_selected_building, clampi(int(b["workers_wanted"]) + d, 0, int(b["slots"])))


func _draw_preview() -> void:
	if _placing == "" or settlement == null:
		return
	var sz := placement_size()
	var at := _preview_tile
	if _marking:   # M25: tomta som merkes
		var mr := _mark_rect()
		at = mr.position
		sz = mr.size
	elif _plan_active:
		at = _plan_tile
		sz = _plan_size
	if wall_mode() and not _plan_active and ((_marking and not _rect_mark) or not walls.is_empty()):
		_draw_walls()   # v0.68: veggene som er satt opp, og den som dras
		return
	var mask := _plan_mask if _plan_active else PackedByteArray()
	var ok := settlement.can_place(_placing, at.x, at.y, sz.x, sz.y, mask)
	var col := Color(0.3, 0.9, 0.3, 0.45) if ok else Color(0.95, 0.25, 0.2, 0.45)
	if _plan_active:   # planen: gull, ikke byggetomt ennå
		col = Color(0.95, 0.78, 0.3, 0.35)
	var r := Rect2(Vector2(at), Vector2(sz))
	if not mask.is_empty():   # v0.68: tomta rute for rute, og omrisset langs veggene
		for k in mask.size():
			if mask[k] != 0:
				preview.draw_rect(Rect2(Vector2(at.x + k % sz.x, at.y + k / sz.x), Vector2.ONE), col)
		for seg in buildings_layer.mask_outline(at, sz, mask):
			preview.draw_line(seg[0], seg[1], Color(col, 0.9), 0.12)
	else:
		preview.draw_rect(r, col)
		preview.draw_rect(r, Color(col, 0.9), false, 0.12)
	if wall_mode() and not _plan_active and not _marking:   # hjørnet en ny vegg starter i
		preview.draw_circle(Vector2(corner_at(get_global_mouse_position())), 0.18, Color(1, 0.9, 0.5, 0.9))
	var reach: int = _types[_placing].get("guard_reach", 0)   # M19: vollens vernområde
	if reach > 0:
		var area := r.grow(reach)
		preview.draw_rect(area, Color(0.4, 0.7, 1.0, 0.12))
		preview.draw_rect(area, Color(0.4, 0.7, 1.0, 0.7), false, 0.15)


## Nybyggere som bærer noe: stokk (tømmer), kløyvd ved eller en kornsekk ved siden av.
## Sultne får en rød ring, de som fryser en blå.
func _draw_carry() -> void:
	if settlement == null:
		return
	var pos := draw_pos if draw_pos.size() == settlement.get_person_count() else settlement.get_positions()
	var carry := settlement.get_carrying()
	var goods := settlement.get_carrying_goods()
	var needs := settlement.get_needs()
	for i in pos.size():
		if needs[i] & 4:
			continue
		if needs[i] & 1:
			carry_layer.draw_arc(pos[i], 0.95, 0, TAU, 16, COLOR_HUNGRY, 0.18)
		elif needs[i] & 2:
			carry_layer.draw_arc(pos[i], 0.95, 0, TAU, 16, COLOR_COLD, 0.18)
		if carry[i] <= 0:
			continue
		var p := pos[i] + Vector2(0.35, -0.55)
		match goods[i]:
			0:
				carry_layer.draw_line(p, p + Vector2(0.7, -0.15), COLOR_LOG, 0.22)
			1:
				for k in 2:
					carry_layer.draw_line(p + Vector2(0.1, -0.15 * k), p + Vector2(0.5, -0.15 * k - 0.05), COLOR_FIREWOOD, 0.13)
			3:
				carry_layer.draw_circle(p + Vector2(0.3, -0.1), 0.22, COLOR_STONE)
			4:
				carry_layer.draw_circle(p + Vector2(0.3, -0.1), 0.28, COLOR_HAY)
			5:
				carry_layer.draw_rect(Rect2(p + Vector2(0.12, -0.28), Vector2(0.36, 0.36)), COLOR_CHEESE)
			6:
				carry_layer.draw_circle(p + Vector2(0.3, -0.1), 0.28, COLOR_GRASS)
			_:
				carry_layer.draw_circle(p + Vector2(0.3, -0.1), 0.25, COLOR_GRAIN)


## Felte trær og ungskog som spirer og vokser (v0.95): oppdater objektbildet og teksturen
func _apply_object_changes() -> void:
	var changes := settlement.take_object_changes()
	if changes.is_empty() or _object_image == null:
		return
	var w := _object_image.get_width()
	for i in changes:
		_object_image.set_pixel(i % w, i / w, Color(settlement.get_object(i) / 255.0, 0, 0))
	(objects.texture as ImageTexture).update(_object_image)


## 0 = pause, ellers 1, 3 eller 10
func set_speed(mult: int) -> void:
	if mult > 0:
		_last_speed = mult
	speed = mult
	_update_clock()


## Klokka: legger opp tid × hastighet og kjører hele tick, med tak på etterslep og tick per frame
func advance(delta: float) -> void:
	if settlement == null:
		return
	_acc = minf(_acc + delta * speed * TICKS_PER_SECOND, MAX_BACKLOG_SECONDS * TICKS_PER_SECOND * speed)
	var n := mini(int(_acc), MAX_TICKS_PER_FRAME)
	if n > 0:
		settlement.step(n)
		_acc -= n
		ticked.emit(n)   # M38


func select_person(id: int) -> void:
	selected = id
	person_panel.visible = id >= 0
	if id < 0 and portrait_panel != null:
		portrait_panel.show_person(null, -1)
	if id >= 0 and _selected_building >= 0:
		select_building(-1)
	_update_person_panel()
	_rebuild_family_buttons()
	markers.queue_redraw()


## Posisjonene mellom forrige og siste tick (jevn gange på lav fart); store hopp tegnes uten mellomsteg
func smooth_positions(pos: PackedVector2Array) -> PackedVector2Array:
	var tick: int = settlement.get_tick()
	if tick != _pos_tick or _tick_cur.size() != pos.size():
		_tick_step = tick - _pos_tick if _tick_cur.size() == pos.size() else 0
		_tick_prev = _tick_cur if _tick_cur.size() == pos.size() else pos
		_tick_cur = pos
		_pos_tick = tick
	var out := pos
	if _tick_step == 1:
		var f := clampf(_acc, 0.0, 1.0)
		out = PackedVector2Array()
		out.resize(pos.size())
		for i in pos.size():
			var a: Vector2 = _tick_prev[i]
			out[i] = pos[i] if a.distance_squared_to(pos[i]) > 4.0 else a.lerp(pos[i], f)
	interp_pos = out
	return round_corners(out)


## Glir de tegnede posisjonene mot målet (avrundede hjørner); store hopp og pause tas straks
func round_corners(target: PackedVector2Array) -> PackedVector2Array:
	if _shown.size() != target.size():
		_shown = target.duplicate()
		return _shown
	var k := 1.0 - exp(-get_process_delta_time() * CORNER_RATE * maxf(speed, 1))
	for i in target.size():
		var s: Vector2 = _shown[i]
		var t: Vector2 = target[i]
		_shown[i] = t if s.distance_squared_to(t) > 4.0 else s.lerp(t, k)
	return _shown


## M58: hårfargen og hudtonen fra portrettet, og om hodet er bart: [Color(hår, hudtone), bar]
func _figure_of(id: int) -> Array:
	var look := settlement.get_look(id)
	if _rig_data.is_empty():
		_rig_data = JSON.parse_string(FileAccess.get_file_as_string(PortraitRig.RIG))
	var c := PortraitRig.colours(look, _rig_data)
	var hair: Color = (c["hair"] as Color).lerp(c["grey"], clampf(float(look["look"].get("grey", 0.0)), 0.0, 1.0))
	var light := Color(_rig_data["colours"]["skin_light"])
	var dark := Color(_rig_data["colours"]["skin_dark"])
	hair.a = clampf(inverse_lerp(light.g, dark.g, (c["skin"] as Color).g), 0.0, 1.0)
	return [hair, PortraitRig.wear(look, _rig_data)["headwear"] == ""]


func _update_settlers() -> void:
	var mm := settlers.multimesh
	var pos := settlement.get_positions()
	var sexes := settlement.get_sexes()
	var ages := settlement.get_ages()
	var needs := settlement.get_needs()
	var states := settlement.get_states()
	if mm.instance_count != pos.size():  # M6: nyfødte
		mm.instance_count = pos.size()
		for i in mini(_figures.size(), pos.size()):   # nytt antall tømmer fargene
			mm.set_instance_color(i, _figures[i][0])
	for i in range(_figures.size(), pos.size()):
		_figures.append(_figure_of(i))
		mm.set_instance_color(i, _figures[i][0])
	if pos.size() > 0:   # resten følger med alder, vær og årstid, én person per bilde
		_figure_next = (_figure_next + 1) % pos.size()
		_figures[_figure_next] = _figure_of(_figure_next)
		mm.set_instance_color(_figure_next, _figures[_figure_next][0])
	var old := _prev_pos.size()
	if old != pos.size():
		_prev_pos.resize(pos.size())
		_dir.resize(pos.size())
		_walked.resize(pos.size())
		for i in range(old, pos.size()):
			_prev_pos[i] = pos[i]
			_dir[i] = 2   # sør
			_walked[i] = 0.0
	_anim_time += get_process_delta_time()
	draw_pos = smooth_positions(pos)
	for i in pos.size():
		if needs[i] & 12:  # død (4) eller på langtur (8, M37): vises ikke
			mm.set_instance_transform_2d(i, Transform2D(Vector2.ZERO, Vector2.ZERO, pos[i]))
			continue
		var moved: Vector2 = pos[i] - _prev_pos[i]
		_prev_pos[i] = pos[i]
		if moved.length() > 0.02 and moved.length() < 8.0:   # store hopp (lasting, redning) snur ikke figuren
			_dir[i] = posmod(roundi(moved.angle() / (PI / 4.0)), 8)
			_walked[i] = fmod(_walked[i] + moved.length(), STRIDE * 4.0)
		var frame := 0
		var ill := needs[i] & 16 != 0   # M51: syk – står stille og er blek
		if ill:
			pass
		elif states[i] == 2:   # går
			frame = 1 + int(_walked[i] / STRIDE) % 4
		elif states[i] == 3:   # arbeider: veksler mellom arbeidsstilling og oppreist
			frame = 5 if fmod(_anim_time + i * 0.37, 1.2) < 0.7 else 0
		var age: float = ages[i]
		var row := sexes[i]
		if age < CHILD_AGE:
			row += 2
		elif age > ELDER_AGE:
			row += 4
		if age >= CHILD_AGE and _figures[i][1]:
			row += 6 if row < 2 else 4
		var k := 0.6 + 0.4 * minf(age, CHILD_AGE) / CHILD_AGE  # barn er mindre
		mm.set_instance_transform_2d(i, Transform2D(Vector2(k, 0), Vector2(0, k), draw_pos[i]))
		mm.set_instance_custom_data(i, Color(_dir[i] * 6 + frame, row, 1.0 if i == selected else 0.0, 1.0 if ill else 0.0))


func _update_clock() -> void:
	if settlement == null:
		return
	var cal := settlement.get_calendar()
	var fart := "pause" if speed == 0 else "%d×" % speed
	var season: String = cal["season"]
	var yk: String = settlement.get_year()["kind"]   # M18: «, uår» / «, godt år»
	var wx := settlement.get_weather()
	var hol: String = cal.get("holiday", "")   # M55
	clock.text = "%s%s, day %d – year %d%s   (%s)   %s" % ["%s – " % hol if hol != "" else "", season.capitalize(),
		cal["season_day"] + 1, cal["year"] + 1, "" if yk == "normal year" else ", " + yk, fart, weather_text(wx)]
	_update_snow(float(wx.get("snow_cm", 0.0)), 1.0 if wx.get("ice", false) else 0.0)
	if animals_layer != null:
		animals_layer.speed = speed


## v0.56: snødekket i bakkeshaderen (høyden ved opphavet er grunnlaget for mer snø i høyden)
func _update_snow(cm: float, ice := 0.0) -> void:
	var m := terrain.material as ShaderMaterial
	if m == null:
		return
	if not m.get_meta("snow_base_set", false):
		var o := settlement.get_origin()
		m.set_shader_parameter("snow_base_h", valley.get_value("height_m", o.x, o.y))
		m.set_meta("snow_base_set", true)
	m.set_shader_parameter("snow_cm", cm)
	m.set_shader_parameter("ice", ice)   # M57: is på innsjøer og elver


## «Rain   Forecast: 40 %, 35 %, 30 %» eller «Dry (3 days)   Forecast: …» (M10)
static func weather_text(wx: Dictionary) -> String:
	var w: String = wx["weather"]
	var now := w.capitalize()
	if w == "dry":
		now += " (%d %s)" % [wx["dry_streak"], "day" if wx["dry_streak"] == 1 else "days"]
	var pct: Array[String] = []
	for c in wx["rain_chance"]:
		pct.append("%d %%" % roundi(float(c) * 100.0))
	now += ", %+.0f °C" % float(wx.get("temperature", 0.0))   # v0.56
	var snow := float(wx.get("snow_cm", 0.0))
	if snow >= 1.0:
		now += ", snow %d cm" % roundi(snow)
	if wx.get("ice", false):   # M57: vintervei
		now += ", ice unsafe" if wx.get("ice_unsafe", false) else ", safe ice"
	if wx.get("sled", false):
		now += ", sled"
	return "%s   Forecast: %s" % [now, ", ".join(pct)]


## Kort stolpe for et behov i [0, 1]: «███████░░░ 70 %»
static func _bar(v: float) -> String:
	var n := clampi(roundi(v * 10.0), 0, 10)
	return "%s%s %d %%" % ["█".repeat(n), "░".repeat(10 - n), roundi(v * 100.0)]


## Teksten oppdateres jevnlig; familieknappene bare når en ny person velges
func _update_person_panel() -> void:
	if settlement == null or selected < 0:
		return
	var p := settlement.get_person(selected)
	p["mood_reasons"] = settlement.get_mood_reasons(selected)
	var t: Vector2i = p["target"]
	var text := "%s\n%s, %d years%s\nTraits: %s\nGenes: %s\nHousehold %d (%s)\n" % [
		p["name"], p["sex"], p["age"], ", pregnant" if p["pregnant"] else "",
		", ".join(p["traits"]) if p["traits"].size() > 0 else "none", genes_text(p), p["household"], p.get("class", "")]
	if p.get("retired", false):   # M54
		text += "Retired – has handed over the farm\n"
	if p["moved"]:
		text += "Moved away from the settlement"
	elif p["dead"]:
		text += "Died of %s" % p["death_cause"]
	else:
		text += "Hunger: %s\nWarmth: %s\nHealth: %s\nWork:   %s\nDoing:  %s%s" % [
			_bar(p["hunger"]), _bar(p["warmth"]), _bar(p["health"]), p["job"], p["task"],
			"  → (%d, %d)" % [t.x, t.y] if p["state"] != "idle" else ""]
		if p.get("packed", 0) > 0:   # v0.93
			text += "\nPacked food: %d meal%s" % [p["packed"], "" if p["packed"] == 1 else "s"]
		if p.has("skills"):   # M53
			text += "\n" + skills_text(p["skills"])
		if String(p.get("sick", "")) != "":   # M51
			text += "\n" + sick_line(p)
		text += "\n" + "\n".join(mood_lines(p))
	var first := text.find("\n")
	person_title.text = text.substr(0, first)
	var now := [selected, p["look_key"]]   # M58
	if _portrait_of != now:
		_portrait_of = now
		portrait_text.text = settlement.describe_look(selected)
		portraits.show_in(portrait_picture, &"texture", settlement.get_look(selected), Vector2i(128, 160))
		if portrait_panel.visible and portrait_panel.person == selected:
			show_portrait(selected)
	_follow_portrait()
	person_text.text = text.substr(first + 1)


## M53: «Skills: wood 34, farm 12, build 20» og «craft 5, catch 0, stock 8» på neste linje (skrifta har ikke søyletegn)
const SKILL_NAMES := ["Wood", "Farm", "Build", "Craft", "Catch", "Stock"]


static func skills_text(sk: PackedInt32Array) -> String:
	var parts: Array[String] = []
	for k in mini(sk.size(), SKILL_NAMES.size()):
		var lvl := sk[k]
		parts.append("%s %d" % [SKILL_NAMES[k], lvl])
	return "Skills: " + ", ".join(parts.slice(0, 3)) + "\n        " + ", ".join(parts.slice(3))


## M52: «Predators: wolf high, bear low – protection 30 %»
static func pressure_word(v: float) -> String:
	return "none" if v < 0.02 else ("low" if v < 0.15 else ("some" if v < 0.35 else "high"))


## M54: «The farm of X. Heir: Y (14 years)»
static func odel_line(b: Dictionary) -> String:
	var who := "The farm of %s" % b.get("owner_name", "?")
	if int(b.get("heir", -1)) < 0:
		return who + ". No heir in the settlement"
	return who + ". Heir: %s (%d years)" % [b["heir_name"], int(b["heir_age"])]


func predator_line(b: Dictionary) -> String:
	var pr: Dictionary = settlement.get_predators()
	return "Predators: wolf %s, bear %s – protection %d %%" % [pressure_word(pr["wolf"]), pressure_word(pr["bear"]),
		roundi(float(b.get("predator_guard", 0.0)) * 100.0)]


## M51: «Sick: pneumonia (day 4 of about 9)»
static func sick_line(p: Dictionary) -> String:
	var t := "Sick: %s (day %d of about %d)" % [p["sick"], p["sick_day"], p["sick_days"]]
	if p.get("healer_near", false):
		t += " – the herb hut helps"
	return t


func _rebuild_family_buttons() -> void:
	for c in family_box.get_children():
		c.queue_free()
	if settlement == null or selected < 0:
		return
	var p := settlement.get_person(selected)
	var relations := [["Partner", p["partner"]], ["Father", p["father"]], ["Mother", p["mother"]]]
	for c in p["children"]:
		relations.append(["Child", c])
	for c in p["siblings"]:
		relations.append(["Sibling", c])
	for r in relations:
		if r[1] == null:
			continue
		var b := Button.new()
		b.text = "%s: %s%s" % [r[0], r[1]["name"], gone_mark(r[1])]
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.focus_mode = Control.FOCUS_NONE
		var id: int = r[1]["id"]
		b.pressed.connect(func(): select_person(id))
		family_box.add_child(b)


func _update_overlay() -> void:
	var o: Array = OVERLAYS[overlay_pick.selected]
	var names := overlay_names(o)
	if o[1] == "":
		OverlayStyle.fill_legend(legend, o, names)
		overlay.visible = false
		return
	var fit := overlay_fit(o)
	var shown: Array = fit["o"]
	OverlayStyle.fill_legend(legend, shown, names)
	if fit["note"] != "":
		OverlayStyle.add_note(legend, fit["note"])
	if fit["flat"]:   # ingen variasjon: meldingen sier hva verdien er, kartet mørklegges ikke
		overlay.visible = false
		return
	overlay.texture = ImageTexture.create_from_image(valley.get_layer_preview(shown[1], shown[2], shown[3]))
	var m := OverlayStyle.material(shown, names)
	if o[1] in RESOURCE_LAYERS:
		_add_explored_mask(m)
	overlay.material = m
	overlay.visible = true


## v0.85: skalaen etter dalen. Gir {o: overlegget med lo/hi (og visningsvalg), note: tekst under skalaen, flat: bool}.
## Ressurslagene beholder full skala til dalen er utforsket (ellers ville skalaen røpe det ukjente).
func overlay_fit(o: Array) -> Dictionary:
	var shown: Array = o.duplicate()
	var res := {"o": shown, "note": "", "flat": false}
	if OverlayStyle.is_category(String(o[4])):
		return res
	var frac: bool = is_equal_approx(float(o[2]), 0.0) and is_equal_approx(float(o[3]), 1.0)
	var opts := {"frac": frac, "unit": OVERLAY_UNITS.get(o[1], "")}
	shown.append(opts)
	var resource: bool = o[1] in RESOURCE_LAYERS
	var known := 1.0
	if resource:
		known = float(settlement.get_overview().get("explored_share", 0.0)) if settlement != null else (1.0 if neighbour_known else 0.0)
		if known < 0.999:
			res["note"] = ("Not explored yet – build an explorer's hut to find out what is here." if known <= 0.0
				else "Shown only where an explorer has been (%d %% of the valley). Dark = not explored yet." % roundi(known * 100.0))
			return res
	var r: Dictionary = valley.get_layer_range(o[1])
	if r.is_empty():
		return res
	var mn := float(r["min"])
	var mx := float(r["max"])
	var span := float(o[3]) - float(o[2])
	if mx - mn <= 0.005 * span:
		res["flat"] = true
		var what: String = OverlayStyle.value_text(mn, opts)
		res["note"] = ("None in this valley." if absf(mx) <= 0.005 * span else "The same everywhere in this valley: %s." % what)
		return res
	var from_min: bool = o[1] in ["height_m", "grow_days"]   # skalaen fra dalens laveste verdi
	var top := float(r["p99"]) if float(r["p99"]) < 0.5 * mx else mx   # glisne lag (elver): 99-persentilen
	var base := mn if from_min else float(o[2])
	var step := OverlayStyle.nice_ceil((top - base) / 5.0)   # fem runde trinn over dalens verdier
	var lo := floorf(base / step) * step if from_min else float(o[2])
	var hi := ceilf(top / step - 1e-6) * step
	if frac:
		hi = minf(hi, 1.0)
	if hi <= lo:
		hi = lo + span * 0.01
	shown[2] = lo
	shown[3] = hi
	opts["more"] = top < mx - 1e-6
	res["note"] = "Scaled to this valley: %s to %s." % [OverlayStyle.value_text(mn, opts), OverlayStyle.value_text(mx, opts)]
	return res


## Navnene på kategoriene i et kodelag (tom for fargeskalaer)
func overlay_names(o: Array) -> PackedStringArray:
	match o[4]:
		"kat:ground": return valley.get_ground_names()
		"kat:vegetation": return valley.get_vegetation_names()
	return PackedStringArray()


## M22: masken for ressurslagene – kjent-kartet til bygda, eller helt ukjent før bosetting
func _add_explored_mask(m: ShaderMaterial) -> void:
	var cell := 10
	var img: Image = null
	if settlement != null:
		cell = settlement.get_explore_cell()
		img = settlement.get_explored_image()
	if img == null:
		img = Image.create(1, 1, false, Image.FORMAT_L8)
		img.fill(Color.WHITE if neighbour_known else Color.BLACK)   # M37: utforsket nabodal
		cell = maxi(valley.get_width(), valley.get_height())
	m.set_shader_parameter("use_mask", true)
	m.set_shader_parameter("explored", ImageTexture.create_from_image(img))
	m.set_shader_parameter("cells_uv", Vector2(float(valley.get_width()) / (img.get_width() * cell),
		float(valley.get_height()) / (img.get_height() * cell)))


## M37: bitsettet av nabodaler som finnes (retning i NEIGHBOUR_DIRS)
func neighbour_mask() -> int:
	var m := 0
	for d in neighbours:
		var k := NEIGHBOUR_DIRS.find(d)
		if k >= 0:
			m |= 1 << k
	return m


## M22: forekomster bygda kjenner (før bosetting: ingen; M37: i en utforsket nabodal de som ikke er skjulte)
func known_deposits() -> Array:
	var out := []
	if settlement == null:
		if neighbour_known:
			for d in valley.get_deposits():
				if not d.get("hidden", false):
					out.append(d)
		return out
	var all := valley.get_deposits()
	for i in settlement.get_known_deposits():
		out.append(all[i])
	return out


## M33: skjulte forekomster med spor (før bosetting: ingen)
func deposit_hints() -> Array:
	var out := []
	if settlement == null:
		return out
	var all := valley.get_deposits()
	for i in settlement.get_deposit_hints():
		out.append(all[i])
	return out


## M22: tile er utforsket (før bosetting: nei)
func tile_explored(x: int, y: int) -> bool:
	if settlement == null:
		return neighbour_known   # M37
	return settlement.is_explored(x, y)


func _update_info() -> void:
	var i := valley.get_info()
	var dep_text := ""
	for d in known_deposits():
		dep_text += "\n  %s (richness %.0f %%)" % [d["type"], d["richness"] * 100.0]
	for d in deposit_hints():   # M33
		dep_text += "\n  signs of %s (dig a test pit)" % String(d["type"]).to_lower()
	info.text = "Continent tile (%d, %d), %s\n%d × %d tiles of %.0f m\nKnown deposits:%s" % [
		i["cx"], i["cy"], i["region"], i["width"], i["height"], i["tile_m"],
		dep_text if dep_text != "" else " none"]
	if neighbour_known and settlement == null:   # M37
		info.text += "\nExplored by the explorer from the settlement"
	if settlement == null:
		info.text += "\n" + check_text(valley.get_check())


## Spillbarhet rundt midten av dalen (stein er ukjent før utforskingen, M22, og nevnes ikke)
func check_text(c: Dictionary) -> String:
	var lack: Array[String] = []
	if not c["farm_ok"]:
		lack.append("arable land")
	if not c["forest_ok"]:
		lack.append("forest")
	if not c["water_ok"]:
		lack.append("water")
	if lack.is_empty():
		return "Around the centre: soil, forest and water"
	return "Missing around the centre: " + ", ".join(lack)


## M22: når bygda har utforsket mer, tegnes overlegg, forekomster og infopanel på nytt
func _check_explored() -> void:
	# M33: et skjerp kan finne en forekomst uten at noe nytt blir utforsket
	var share: float = settlement.get_overview()["explored_share"] + settlement.get_known_deposits().size() * 10.0
	if share == _explored_share:
		return
	_explored_share = share
	_update_info()
	markers.queue_redraw()
	if overlay.visible and OVERLAYS[overlay_pick.selected][1] in RESOURCE_LAYERS:
		_update_overlay()


func _draw_markers() -> void:
	var font := ThemeDB.fallback_font
	if overlay.visible:   # v0.85: tomtene over overlegget, så man ser hvor det er ledig
		_draw_lot_outlines()
	for d in known_deposits():
		var p := Vector2(d["x"] + 0.5, d["y"] + 0.5)
		markers.draw_arc(p, d["radius"], 0, TAU, 32, Color(1, 0.6, 0.2, 0.9), 2.0)
		markers.draw_string(font, p + Vector2(d["radius"] + 3, 4), d["type"], HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1, 0.75, 0.4))
	for d in deposit_hints():   # M33: spor – stiplet ring med spørsmålstegn, ikke den nøyaktige forekomsten
		# Ringen er litt forskjøvet og større enn forekomsten: sporene viser bare omtrent hvor den er
		var p := Vector2(d["x"] + 0.5 + (int(d["x"]) % 7 - 3) * 1.5, d["y"] + 0.5 + (int(d["y"]) % 7 - 3) * 1.5)
		var r: float = d["radius"] + 9.0
		for k in 16:
			markers.draw_arc(p, r, TAU * k / 16.0, TAU * (k + 0.5) / 16.0, 4, Color(1, 0.85, 0.4, 0.8), 1.5)
		markers.draw_string(font, p + Vector2(-4, 6), "?", HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Color(1, 0.85, 0.4))
		markers.draw_string(font, p + Vector2(r + 3, 4), "signs of " + String(d["type"]).to_lower(), HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1, 0.85, 0.5))
	for e in valley.get_river_entries():
		var p := Vector2(e["x"] + 0.5, e["y"] + 0.5)
		markers.draw_circle(p, 6, Color(0.3, 0.6, 1.0))
	if _debug and settlement != null and selected >= 0:
		var path := settlement.get_path(selected)
		if path.size() >= 2:
			markers.draw_polyline(path, Color(1, 0.9, 0.3, 0.9), 0.3)
		var t: Vector2i = settlement.get_person(selected)["target"]
		if t.x >= 0:
			markers.draw_arc(Vector2(t) + Vector2(0.5, 0.5), 1.5, 0, TAU, 16, Color(1, 0.4, 0.2), 0.3)


## v0.85: omrisset av alle bygg og tomter (mørk kant under, lys strek over)
func _draw_lot_outlines() -> void:
	for b in buildings_layer.lots():
		var segs: Array = buildings_layer.mask_outline(Vector2i(int(b["x"]), int(b["y"])), Vector2i(int(b["w"]), int(b["h"])),
			b.get("mask", PackedByteArray()))
		var col := Color(1, 1, 1, 0.95) if b["state"] == "ferdig" else Color(1, 0.9, 0.4, 0.95)
		for s in segs:
			markers.draw_line(s[0], s[1], Color(0, 0, 0, 0.7), 0.32)
		for s in segs:
			markers.draw_line(s[0], s[1], col, 0.14)


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP and event.pressed:
			_zoom(1.15)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN and event.pressed:
			_zoom(1.0 / 1.15)
		elif event.button_index == MOUSE_BUTTON_RIGHT and event.pressed and _placing != "":
			if _plan_active or _marking:   # M25: forkast planen først, så avbryt
				_marking = false
				discard_plan()
				preview.queue_redraw()
			elif not walls.is_empty():   # v0.68: angre siste vegg
				undo_wall()
			else:
				cancel_placement()
		elif event.button_index == MOUSE_BUTTON_LEFT and not event.pressed and _marking:
			_end_mark(get_global_mouse_position())
		elif event.button_index in [MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			_dragging = event.pressed
		elif event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
			_left_click(get_global_mouse_position())
	elif event is InputEventMouseMotion:
		if _dragging:
			camera.position -= event.relative / camera.zoom
		if _marking and not _rect_mark:   # v0.68: veggen følger musa langs én akse
			var wt := snap_wall(_wall_from, corner_at(get_global_mouse_position()))
			if wt != _wall_to:
				_wall_to = wt
				status.text = placement_status()
				preview.queue_redraw()
		elif _placing != "" and wall_mode() and not _plan_active:
			preview.queue_redraw()   # hjørnemarkøren følger musa
		if _marking and _rect_mark:
			var mp := get_global_mouse_position()
			var to := Vector2i(int(floor(mp.x)), int(floor(mp.y)))
			if to != _mark_to:
				_mark_to = to
				var mr := _mark_rect()
				status.text = placement_status(settlement.get_place_reason(_placing, mr.position.x, mr.position.y,
					mr.size.x, mr.size.y))
				preview.queue_redraw()
		_show_hover()
	elif event is InputEventKey and event.pressed and not event.echo:
		if pause_panel.visible:
			if event.keycode == KEY_ESCAPE:
				show_pause_menu(false)
			return
		if _placing != "" and settlement != null and _placement_key(event.keycode):
			return
		match event.keycode:
			KEY_ESCAPE:
				if portrait_panel.visible:
					portrait_panel.show_person(null, -1)
				elif family_tree_panel.visible:
					show_family_tree(-1)
				elif _plan_active:
					discard_plan()
				elif _placing != "":
					cancel_placement()
				elif _settle_mode:
					_settle_mode = false
					status.text = ""
				elif overview_panel.visible:
					show_overview(false)
				elif stats_panel != null and stats_panel.visible:   # v0.96
					show_stats(false)
				elif log_panel.visible:
					show_log(false)
				elif priority_panel.visible:
					show_priorities(false)
				elif person_panel.visible:
					select_person(-1)
				elif building_panel.visible:
					select_building(-1)
				else:
					show_pause_menu(true)
			KEY_SPACE:
				set_speed(_last_speed if speed == 0 else 0)
			KEY_B:
				show_overview(not overview_panel.visible)
			KEY_H:
				show_log(not log_panel.visible)
			KEY_P:
				show_priorities(not priority_panel.visible)
			KEY_O:   # M46
				show_goals(not goals_panel.visible)
			KEY_T:   # v0.96
				show_stats(not stats_panel.visible)
			KEY_M:   # M41: lyd av/på
				status.text = "Sound is off." if SOUND_PLAYER.toggle_mute() else "Sound is on." 
			KEY_F1:
				_debug = not _debug
				markers.queue_redraw()
			KEY_G:
				if _debug and settlement != null:
					var p := get_global_mouse_position()
					settlement.command_all_go(int(p.x), int(p.y))


func _left_click(p: Vector2) -> void:
	if _settle_mode and home_dir != "":
		_settle_mode = false
		status.text = ""
		settle_requested.emit(Vector2i(int(p.x), int(p.y)))
	elif _settle_mode:
		settle_at(Vector2i(int(p.x), int(p.y)))
	elif settlement != null and _placing != "":
		_begin_mark(p)   # M25: slippes i _end_mark
	elif settlement != null:
		# Klikkradius i ruter: minst 1,5 rute, og minst ca. 6 piksler på skjermen
		var person := settlement.get_person_at(p.x, p.y, maxf(1.5, 6.0 / camera.zoom.x))
		if person >= 0:
			select_person(person)
			return
		var b := settlement.get_building_at(int(floor(p.x)), int(floor(p.y)))
		select_person(-1)
		select_building(b)


func _process(delta: float) -> void:
	var dir := Vector2(
		float(Input.is_key_pressed(KEY_D)) - float(Input.is_key_pressed(KEY_A)),
		float(Input.is_key_pressed(KEY_S)) - float(Input.is_key_pressed(KEY_W)))
	if dir != Vector2.ZERO:
		camera.position += dir.normalized() * 800.0 * delta / camera.zoom.x
	_update_edge_buttons()
	if settlement != null:
		advance(delta)
		_autosave()
		_update_settlers()
		_update_clock()
		_apply_object_changes()
		carry_layer.queue_redraw()
		if _placing != "" and not _marking and not _plan_active and walls.is_empty():
			var tile := _placement_tile(get_global_mouse_position())
			if tile != _preview_tile:
				_preview_tile = tile
				preview.queue_redraw()
				status.text = placement_status(get_place_reason_text(_placing, tile))
		for e in _events:
			e["left"] -= delta
		while not _events.is_empty() and _events[0]["left"] <= 0.0:
			_events.pop_front()
		for face in _event_faces.get_children():
			if Time.get_ticks_msec() > int(face.get_meta(&"until")):
				face.queue_free()
		_info_timer += delta
		if _info_timer > 0.25:
			_info_timer = 0.0
			refresh_buildings()
			_check_explored()
			if trade_panel != null and trade_panel.visible:   # M39: lager og priser endrer seg
				show_trade(true)
			if ting_panel != null and ting_panel.visible:   # M40
				show_ting(true)
			if goals_panel != null and goals_panel.visible:   # M46
				show_goals(true)
			if selected >= 0:
				_update_person_panel()
			if _debug:
				markers.queue_redraw()


## Dag 0 hvert år fra år 2: lagre til autolagring.sots
func _autosave() -> void:
	var cal := settlement.get_calendar()
	if cal["year"] < 1 or cal["day"] != 0 or cal["year"] == _autosaved_year or settlement.is_game_over():
		return
	_autosaved_year = cal["year"]
	if save_now(SaveGame.dir() + SaveGame.AUTOSAVE) != "":
		_events.append({"text": "Autosaved", "left": 4.0})


func _zoom(factor: float) -> void:
	var before := get_global_mouse_position()
	camera.zoom = (camera.zoom * factor).clamp(Vector2(0.3, 0.3), Vector2(48, 48))
	camera.position += before - get_global_mouse_position()
	_update_object_detail()


func _show_hover() -> void:
	var p := get_global_mouse_position()
	var x := int(p.x)
	var y := int(p.y)
	if x < 0 or y < 0 or x >= valley.get_width() or y >= valley.get_height():
		hover.text = ""
		return
	var ground: String = valley.get_ground_names()[int(valley.get_value("ground", x, y))]
	var veg: String = valley.get_vegetation_names()[int(valley.get_value("vegetation", x, y))]
	var dep := int(valley.get_value("deposit", x, y)) if tile_explored(x, y) else 0
	hover.text = "(%d, %d)  %s, %s   %.0f m\nslope %.2f   fertility %.2f   forest %.2f   growing season %.0f d%s" % [
		x, y, ground, veg, valley.get_value("height_m", x, y), valley.get_value("slope", x, y),
		valley.get_value("fertility", x, y), valley.get_value("tree_density", x, y),
		valley.get_value("grow_days", x, y),
		"   %s %.0f %%" % [valley.get_deposit_names()[dep], valley.get_value("deposit_richness", x, y) * 100.0] if dep > 0 else ""]


## «Styrke Aa, Helse aa (frisk) …» – uttrykt anlegg vises med egenskapen i parentes
func genes_text(p: Dictionary) -> String:
	var parts := []
	for g in p["genes"]:
		if str(g.get("phenotype", "")) != "":   # M32: utseende (rangert gen)
			parts.append("%s %s (%s)" % [g["name"], g["alleles"], g["phenotype"]])
		else:
			parts.append("%s %s%s" % [g["name"], g["alleles"], " (expressed)" if g["expressed"] else ""])
	return ", ".join(parts)


## Slektstre (M6): besteforeldre, foreldre, personen med partner og søsken, barn og barnebarn.
## id < 0 lukker panelet.
func show_family_tree(id: int) -> void:
	family_tree_panel.visible = id >= 0 and settlement != null
	for c in family_tree_rows.get_children():
		family_tree_rows.remove_child(c)
		c.queue_free()
	if not family_tree_panel.visible:
		return
	_side_opened(family_tree_panel)
	var t := settlement.get_family_tree(id)
	$UI/FamilyTree/VBox/Title.text = "Family tree – %s" % settlement.get_person(id)["name"]
	var rows := [["Grandparents", t["grandparents"]], ["Parents", t["parents"]],
		["", t["self"] + t["partner"] + t["siblings"]], ["Children", t["children"]], ["Grandchildren", t["grandchildren"]]]
	for r in rows:
		var row := HBoxContainer.new()
		row.alignment = BoxContainer.ALIGNMENT_CENTER
		var label := Label.new()
		label.text = r[0]
		label.custom_minimum_size = Vector2(110, 0)
		row.add_child(label)
		for ref in r[1]:
			var b := Button.new()
			b.text = "%s%s" % [ref["name"], gone_mark(ref)]
			b.focus_mode = Control.FOCUS_NONE
			b.vertical_icon_alignment = VERTICAL_ALIGNMENT_TOP   # M58
			b.icon_alignment = HORIZONTAL_ALIGNMENT_CENTER
			b.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
			b.add_theme_font_size_override("font_size", 13)
			portraits.show_in(b, &"icon", settlement.get_look(ref["id"]), PortraitPanel.SMALL)
			if ref["id"] == id:
				b.add_theme_color_override("font_color", Color(1.0, 0.85, 0.3))   # uten å farge portrettet
			elif ref["dead"]:
				b.modulate = Color(0.7, 0.7, 0.7)
			var pid: int = ref["id"]
			b.pressed.connect(func(): select_person(pid); show_family_tree(pid))
			row.add_child(b)
		family_tree_rows.add_child(row)


## Teksten i slektstreet (for tester): alle navn rad for rad
func family_tree_text() -> String:
	var lines := []
	for row in family_tree_rows.get_children():
		var parts := []
		for c in row.get_children():
			parts.append(c.text)
		lines.append(" ".join(parts))
	return "\n".join(lines)
