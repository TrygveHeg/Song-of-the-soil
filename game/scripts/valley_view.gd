class_name ValleyView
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
## Delt opp (des. 2026): byggelinja og byggeplanen er i build_planner.gd (view.planner), byggevalgene i build_catalog.gd,
## tekstene i bygg- og personvinduet i info_text.gd og vinduene (logg, livshistorie, prioriteter, handel, ting, mål
## og bygdebok) i scripts/windows/. Statistikken er i stats_window.gd.

signal closed
signal to_main_menu
signal load_requested(info: Dictionary)  # kartvisningen åpner lagringen (kan være en annen dal)
signal to_map   # bygda holdes i live (pauset og skjult) mens kontinentkartet vises
signal to_neighbour(dir: Vector2i, cam: Vector2)   # M20: nabodalen i retning dir; cam = kameraets posisjon her
signal home_requested                              # M20: tilbake til bygda som venter
signal settle_requested(tile: Vector2i)            # M20: «Bosett» mens bygda venter (kartvisningen spør først)
signal town_requested(town: int)                   # M73: vis tettstedet på kontinentkartet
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
	["Soil (fields)", "soil", 0.4, 1.0, "gronn"],   # M74: hvor sliten åkerjorda er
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
const COLOR_SLED := Color(0.42, 0.29, 0.17)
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
var _survey: SotsSettlement = null   # v1.14.2: finner plassen til startlageret mens spilleren velger stedet
var settle_rect := Rect2i()          # rammen som vises; tom = ingen plass her
var _settle_tile := Vector2i(-1, -1)
var _debug := false
var _info_timer := 0.0
var _dragging := false
var _selected_building := -1
var planner := BuildPlanner.new(self)   # byggelinja, plassering og byggeplanen (build_planner.gd)
var road_tool := RoadTool.new(self)      # M61: bygge og fjerne vei (road_tool.gd)
var _track_image: Image                  # M60: stier og veier per rute (R8), til bakkeshaderen
var _track_tex: ImageTexture
var market_exit := Vector2i(-1, -1)     # M62: der veien til tettstedet forlater dalen
var market_town := ""
var _object_image: Image
var _events: Array = []            # [{text, left}] siste hendelser, nyeste sist
var _ending_seen := ""             # M59: slutten som alt er vist (siden kommer ikke igjen for den)
var place := -1                    # SPEK-M72: kontinentruta (y * verdensbredde + x), settes av kartvisningen
var foreign := ""                  # M63: navnet på den PC-styrte bygda spilleren er på besøk i ("" = egen bygd)
var daughter := false             # M64: datterbygd (ingen innføring der)
var guide: Guide                   # M64: innføringen for nye spillere (guide.gd)
var guide_check: CheckBox          # … av og på i pausemenyen
var family_host: Node = null         # M77: kartvisningen, som vet hvor slekta bor (null i tester uten kart)
var foreign_save := Callable()     # M63: på besøk lagres spillerens egne bygder (fra kartvisningen)
var world_meta := {}               # {seed, options} fra kartvisningen, lagres med bygda
var scenario := {}                 # M46: scenariet for den første bygda ({} = fri bygd)
var ending := ""                   # M59: slutten spilleren valgte (endless/goals/line/years; "" = endeløs)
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
var road_gap := Callable()                         # M73: (tettsted) -> veien som mangler på kontinentet (fra kartvisningen)
var start_zoom := Vector2(0.8, 0.8)
var edge_buttons := {}                      # retning → Button
var home_button: Button
var buy_cow_button: Button                   # M21
var crop_pick: OptionButton                  # M74: veksten på åkeren
var _soil_day := -1                          # dagen jordoverlegget sist ble tegnet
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
var life_panel: LifeWindow              # livshistorie for én person (eller lista over graver)
var _cow_price := 60
var _sheep_price := 20   # M31
var _animal_prices := {"ku": 60, "sau": 20, "geit": 15, "gris": 25, "hest": 80}   # M35: pris i korn per dyreart
const LOG_MAX := 2000                       # hendelsesloggen: så mange hendelser huskes
const LOG_SAVED := 500                      # v1.15: så mange av dem lagres med bygda, og de siste LOG_SAVED_FACES med portretter
const LOG_SAVED_FACES := 200
var event_log: Array[Dictionary] = []       # meldingene, eldste først (feltene står i message_help.gd)
var _case_seen := {}                        # M76: saken på tinget slik den sto sist, for forklaringen av vedtaket
var news_box: VBoxContainer                 # v1.15: de siste meldingene øverst på skjermen, som kan klikkes
var advice_panel: AdviceWindow         # v1.15: rådene (N), windows/advice_window.gd
var log_panel: LogWindow               # hendelsesloggen (H), windows/log_window.gd
var priority_panel: PriorityWindow     # M24: arbeidsprioriteter (P)
var trade_panel: TradeWindow           # M39: handel med nabolandet
var windows_row2: HBoxContainer      # M39: andre knapperad (Prioriteter, Handel, Tinget)
var ting_panel: TingWindow             # M40: bygdeloven og tinget
var goals_panel: GoalsWindow           # M46: målene (O)
var book_panel: BookWindow             # M50: bygdeboka
var stats_panel: StatsWindow          # v0.96: statistikken (T); v0.97: eget vindu med faner (stats_window.gd)
var stats_graph: StatsGraph           # den første grafen i oversikten (testene)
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
var death_spirits: DeathSpirits   # M71: ånden og kameraet når noen dør
var follow_check: CheckBox
var _in_background := false       # M38: en annen bygd vises
var map_life: MapLife           # M68: smed, hest i åkeren, dampskip og marked
var resource_bar: ResourceBar   # M69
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
var game_over_panel: EndingWindow   # M59: ettermælet (UI/GameOver)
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
	if foreign != "":   # M63: bare dalvisningen lukkes
		closed.emit()
	elif settlement != null and not settlement.is_game_over():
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
	settle_button.pressed.connect(begin_settle)
	preview.draw.connect(_draw_settle)
	$UI/Panel/VBox/Speed/Pause.pressed.connect(func(): set_speed(0))
	$UI/Panel/VBox/Speed/X1.pressed.connect(func(): set_speed(1))
	$UI/Panel/VBox/Speed/X3.pressed.connect(func(): set_speed(3))
	$UI/Panel/VBox/Speed/X10.pressed.connect(func(): set_speed(10))
	$UI/Building/VBox/Actions/Workers/Minus.pressed.connect(func(): _change_workers(-1))
	$UI/Building/VBox/Actions/Workers/Plus.pressed.connect(func(): _change_workers(1))
	$UI/Building/VBox/Header/Close.pressed.connect(func(): select_building(-1))
	$UI/Person/VBox/Header/Close.pressed.connect(func(): select_person(-1))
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
	var report := Button.new()   # rapportvinduet (bug_report.gd)
	report.text = "Report a bug or an idea (Ctrl+B)"
	report.pressed.connect(func(): get_node("/root/BugReport").open())
	$UI/Pause/VBox.add_child(report)
	$UI/Pause/VBox.move_child(report, $UI/Pause/VBox/MainMenu.get_index())
	$UI/Pause/VBox/MainMenu.pressed.connect(func(): confirm_leave(func(): to_main_menu.emit()))
	confirm.confirmed.connect(func():
		var action := _pending_leave
		_pending_leave = Callable()
		if action.is_valid():
			action.call())
	$UI/Person/VBox/Actions/Tree.pressed.connect(func(): show_family_tree(selected))
	$UI/FamilyTree/VBox/Close.pressed.connect(func(): show_family_tree(-1))
	carry_layer.draw.connect(_draw_carry)
	preview.draw.connect(road_tool.draw)
	preview.draw.connect(planner._draw_preview)
	# Knappene skal ikke ta tastaturfokus: ellers spiser de mellomrom (pause) og Esc
	for b in find_children("*", "BaseButton", true, false):
		(b as BaseButton).focus_mode = Control.FOCUS_NONE
	add_to_group("valley_views")   # bug_report.gd finner dalen spilleren ser på
	camera.make_current()
	terrain.texture = ImageTexture.create_from_image(valley.get_terrain_image())
	terrain.material = terrain_material(valley)
	set_object_image(valley.get_object_image())
	set_track_image(valley.get_road_image())   # M62: landeveien
	camera.position = Vector2(valley.get_width(), valley.get_height()) * 0.5
	buildings_layer.map_size = Vector2(valley.get_width(), valley.get_height())   # M10: værsløret
	animals_layer = ANIMALS_LAYER.new()
	add_child(animals_layer)
	sound = SOUND_PLAYER.new()   # M41
	sound.view = self
	add_child(sound)
	move_child(animals_layer, buildings_layer.get_index() + 1)
	map_life = MapLife.create(self)
	add_child(map_life)
	death_spirits = DeathSpirits.create(self)
	add_child(death_spirits)
	resource_bar = ResourceBar.create(self)
	$UI.add_child(resource_bar)
	$UI.move_child(resource_bar, resources.get_index())
	# Feilliste: folk og dyr går under trekronene – trærne tegnes over dem, men under overlegg og markører
	move_child(objects, carry_layer.get_index())
	move_child(map_life, objects.get_index())   # over folk, under trærne
	add_child(buildings_layer.shelters)   # v1.14.2: folk går inn under taket på lagrene
	move_child(buildings_layer.shelters, map_life.get_index())
	move_child(overlay, objects.get_index())
	move_child(markers, overlay.get_index())
	overlay.visible = false   # ingen overlegg valgt: ellers fikk alle bygg hvitt omriss fra start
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
	crop_pick = OptionButton.new()   # M74
	crop_pick.visible = false
	crop_pick.focus_mode = Control.FOCUS_NONE
	crop_pick.tooltip_text = "What to grow here. A change counts from the next sowing. The same crop year after year tires the soil; fallow, another crop and manure rest it."
	for k in InfoText.CROP_NAMES:
		crop_pick.add_item("Crop: " + InfoText.CROP_NAMES[k])
	crop_pick.item_selected.connect(func(i): set_crop(_selected_building, InfoText.CROP_NAMES.keys()[i]))
	$UI/Building/VBox/Actions.add_child(crop_pick)
	$UI/Building/VBox/Actions.move_child(crop_pick, $UI/Building/VBox/Actions/Gap.get_index())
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
	graves_button.pressed.connect(func(): life_panel.show_graves(_selected_building))
	$UI/Building/VBox/Actions.add_child(graves_button)
	$UI/Building/VBox/Actions.move_child(graves_button, $UI/Building/VBox/Actions/Gap.get_index())
	var life_button := Button.new()   # livshistorie i personvinduet
	life_button.name = "Life"
	life_button.text = "Life story"
	life_button.focus_mode = Control.FOCUS_NONE
	life_button.pressed.connect(func(): life_panel.show_life(selected))
	$UI/Person/VBox/Actions.add_child(life_button)
	_make_windows()
	warnings.mouse_filter = Control.MOUSE_FILTER_STOP   # v0.96: klikk går til stedet
	warnings.gui_input.connect(_on_warnings_input)
	_make_portraits()     # M58
	_make_demolish_dialog()
	planner._make_plan_panel()
	for p in [overview_panel, advice_panel, log_panel, priority_panel, family_tree_panel, trade_panel, ting_panel, goals_panel]:
		_dock_left(p)
	for p in [$UI/Panel, $UI/Person, $UI/Building, $UI/GameOver, $UI/FamilyTree, $UI/Pause, $UI/Overview, advice_panel, log_panel,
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


## M60: stiene og veiene i bakkeshaderen
func set_track_image(img: Image) -> void:
	_track_image = img
	_track_tex = ImageTexture.create_from_image(img)
	(terrain.material as ShaderMaterial).set_shader_parameter("track_map", _track_tex)


## M62: skiltet på dalkanten mot tettstedet som er valgt
func _refresh_market_exit() -> void:
	var at := settlement.get_market_exit()
	var town := ""
	if at.x >= 0:
		town = TradeWindow._chosen(settlement.get_trade(), false).get("name", "")
	if at != market_exit or town != market_town:
		market_exit = at
		market_town = town
		markers.queue_redraw()


func _apply_track_changes() -> void:
	var changes := settlement.take_track_changes()
	if changes.is_empty() or _track_image == null:
		return
	var w := _track_image.get_width()
	for i in changes:
		_track_image.set_pixel(i % w, i / w, Color(settlement.get_track(i % w, i / w) / 255.0, 0, 0))
	_track_tex.update(_track_image)


## Sprites når én rute er minst 4 piksler, ellers flat farge
func _update_object_detail() -> void:
	(objects.material as ShaderMaterial).set_shader_parameter("detail", 1.0 if camera.zoom.x >= 4.0 else 0.0)


## v1.14.2: «Settle» – en ramme følger musa og viser hvor det første lageret blir liggende
func begin_settle() -> void:
	_settle_mode = true
	if _survey == null:
		_survey = SotsSettlement.new()
		_survey.survey(valley, PeopleData.load_all())
	_settle_tile = Vector2i(-1, -1)
	update_settle(get_global_mouse_position())


func end_settle() -> void:
	_settle_mode = false
	settle_rect = Rect2i()
	preview.queue_redraw()


func update_settle(p: Vector2) -> void:
	var tile := Vector2i(int(floor(p.x)), int(floor(p.y)))
	if tile == _settle_tile:
		return
	_settle_tile = tile
	settle_rect = _survey.survey_at(tile.x, tile.y)
	status.text = "Left-click to settle. The frame is your first stockpile (%d×%d)." % [settle_rect.size.x, settle_rect.size.y] \
		if settle_rect.has_area() else "Cannot settle here: too little connected land nearby."
	preview.queue_redraw()


func _draw_settle() -> void:
	if not _settle_mode:
		return
	if not settle_rect.has_area():
		preview.draw_rect(Rect2(Vector2(_settle_tile) - Vector2(2.5, 2.5), Vector2(6, 6)), Color(0.95, 0.25, 0.2, 0.45))
		return
	var r := Rect2(settle_rect)
	var line := maxf(0.15, 2.0 / camera.zoom.x)   # minst to piksler, også langt ute
	preview.draw_rect(r, Color(0.95, 0.78, 0.3, 0.35))
	preview.draw_rect(r, Color(1.0, 0.86, 0.4, 0.95), false, line)


## v1.14.2: en beskjed øverst på skjermen, som for hendelsene (ikke i loggen)
func notice(text: String) -> void:
	_events = _events.filter(func(e): return e["text"] != text)
	_events.append({"text": text, "left": EVENT_SECONDS})
	warnings.text = warnings_text()


## Starter en bosetting ved ruta (eller nærmeste egnede rute). false om det ikke går.
func settle_at(tile: Vector2i) -> bool:
	var s := SotsSettlement.new()
	var data := PeopleData.load_all()
	if not scenario.is_empty():   # M46: folk, varer, første år og målene
		data["scenario"] = scenario
		data["goals"] = Scenarios.goals_for(scenario)
	if ending != "":   # M59
		data["ending"] = ending
	if not s.start(valley, tile.x, tile.y, data, int(valley.get_info()["seed"])):
		status.text = "Cannot settle here: too little connected land nearby."
		return false
	_begin(s)
	status.text = "The settlement was founded at (%d, %d)." % [s.get_origin().x, s.get_origin().y]
	return true


## M38: datterbygd – nybyggerne og startlageret kommer fra morbygda (mother). false om det ikke går.
func found_daughter_at(tile: Vector2i, mother: SotsSettlement, family := -1) -> bool:
	var s := SotsSettlement.new()
	var by_sea := mother.has_harbour() and has_sea()   # M73: over land har de bare med det de kan bære
	if not s.found_daughter(valley, tile.x, tile.y, PeopleData.load_all(), int(valley.get_info()["seed"]), mother, by_sea, family):
		status.text = "Cannot found a daughter settlement here: too little connected land, or too few people in the mother settlement."
		return false
	daughter = true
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
	_in_background = true
	_collect_events()
	_in_background = false


## M63: på besøk i en PC-styrt bygd: man ser alt, men bestemmer ikke noe
func visit(s: SotsSettlement, village: String) -> void:
	foreign = village
	_begin(s)
	s.take_events()
	s.take_object_changes()
	_autosaved_year = int(s.get_calendar()["year"])
	_saved_tick = s.get_tick()
	build_bar.visible = false
	for w in [priority_panel, trade_panel, ting_panel, goals_panel]:
		w.visible = false
	windows_row2.visible = false
	$UI/Pause/VBox/EndHere.visible = false
	for c in $UI/Building/VBox/Actions.get_children():
		if c != graves_button:
			c.visible = false
	camera.position = Vector2(s.get_origin())
	camera.zoom = Vector2(6, 6)
	_update_object_detail()
	status.text = "Visiting %s – its headman gives the orders." % village


## M77: spilleren tar over en bygd fra styreren, slik den er
func take_over(s: SotsSettlement) -> void:
	s.take_events()
	s.take_object_changes()
	_begin(s)
	restore_log([])   # v1.15
	_autosaved_year = int(s.get_calendar()["year"])


## M77: bygda er blitt hovedbygda
func chapter_begun() -> void:
	_ending_seen = ""
	_saved_tick = -1
	game_over_panel.visible = false
	set_speed(0)
	status.text = "A new chapter begins. The settlement is yours to lead."
	_collect_events()


## M77: hvor slekta kan fortsette herfra; uten en slutt først etter ti år
func family_options() -> Array:
	return family_host.family_options(self) if family_host != null and settlement != null and foreign == "" else []


func family_may_leave() -> bool:
	return settlement != null and int(settlement.get_legacy()["years"]) >= FamilyStory.FROM_YEARS and not family_options().is_empty()


## M63: beskjed om noe utenfor dalen (varsellinja og hendelsesloggen)
func add_news(text: String) -> void:
	var cal := settlement.get_calendar()
	var entry := {"date": "Year %d, %s day %d" % [cal["year"] + 1, cal["season"], cal["season_day"] + 1], "text": text, "faces": [], "kind": -1, "tick": settlement.get_tick()}
	_events.append({"text": text, "left": EVENT_SECONDS, "entry": entry})
	event_log.append(entry)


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
	restore_log([])   # v1.15: fra krøniken, til kartvisningen gir historikken i lagringen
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
	if foreign != "":   # M63
		_saved_tick = settlement.get_tick()
		return foreign_save.call(path) if foreign_save.is_valid() else ""
	var i := valley.get_info()
	var info := {
		"seed": world_meta.get("seed", 0), "options": world_meta.get("options", {}),
		"valley_x": i["cx"], "valley_y": i["cy"], "tick": settlement.get_tick(),
		"settlement": settlement.save_state(), "log": saved_log(),
	}
	if world_meta.has("world"):   # M73
		info["built_roads"] = world_meta["world"].get_built_roads()
	if family_host != null:   # M77
		info.merge(family_host.save_head())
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
	guide_check.set_pressed_no_signal(Guide.enabled())
	follow_check.set_pressed_no_signal(DeathSpirits.follow())
	$UI/Pause/VBox/Save.disabled = settlement == null
	$UI/Pause/VBox/CarryOn.visible = on and family_may_leave()   # M77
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
	if place >= 0:
		s.set_place(place)
	_ending_seen = ""   # M59
	if foreign == "":
		settlement.set_neighbour_dirs(neighbour_mask())   # M37: utforskeren kan dra dit
	settled.emit()   # M38
	_explored_share = -1.0
	end_settle()
	_survey = null
	settle_button.visible = false
	clock.visible = true
	speed_row.visible = true
	set_object_image(s.get_object_image())
	set_track_image(s.get_track_image())
	s.take_track_changes()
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
	planner._build_menu()
	warnings.visible = true   # M69: resource_bar viser seg selv; teksten i «resources» leses bare av testene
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
		food, InfoText.days_text(ov["food_days"]), st["korn"], st["poteter"], st["mel"], st["ost"], st["fisk"], st["kjott"]]
	if int(st.get("torrfisk", 0)) > 0:   # M48
		fd += ", stockfish %d" % st["torrfisk"]
	groups.append(fd + ")")
	var fuel := "Firewood: %d%s" % [st["ved"], InfoText.days_text(ov["firewood_days"])]
	if int(st.get("kull", 0)) > 0:   # M49
		fuel += "  Charcoal: %d" % st["kull"]
	groups.append(fuel)
	var mat := "Timber: %d  Stone: %d  Planks: %d" % [st["tommer"], st["stein"], st["bord"]]
	if int(st.get("tjaere", 0)) > 0:
		mat += "  Tar: %d" % st["tjaere"]
	groups.append(mat)
	var craft: Array[String] = []   # M28, M30, M31, M35
	for pair in [["myrmalm", "Ore"], ["jern", "Iron"], ["redskap", "Tools"], ["lin", "Flax"], ["klaer", "Clothes"], ["ull", "Wool"], ["skinn", "Hides"]]:
		if int(st.get(pair[0], 0)) > 0:
			craft.append("%s: %d" % [pair[1], st[pair[0]]])
	if not craft.is_empty():
		groups.append("  ".join(craft))
	var animals := "Cows: %d  Hay: %d" % [ov["cows"], st["hoy"]]
	for pair in [["sheep", "Sheep"], ["goats", "Goats"], ["pigs", "Pigs"], ["horses", "Horses"]]:
		if int(ov.get(pair[0], 0)) > 0:
			animals += "  %s: %d" % [pair[1], ov[pair[0]]]
	for pair in [["vogn", "Carts"], ["klovsal", "Pack saddles"], ["hestesko", "Horseshoes"]]:   # M61
		if int(st.get(pair[0], 0)) > 0:
			animals += "  %s: %d" % [pair[1], st[pair[0]]]
	groups.append(animals)
	return "   |   ".join(groups)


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
	for p in [overview_panel, advice_panel, log_panel, priority_panel, family_tree_panel, life_panel, trade_panel, ting_panel, goals_panel]:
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
		"Buried: %d, unburied: %d%s%s" % [o["buried"], o["unburied"],
			" (%d rotting)" % o["rotting"] if int(o["rotting"]) > 0 else "",
			", missing: %d" % o["missing"] if int(o.get("missing", 0)) > 0 else ""],
		InfoText.home_text(o),
		InfoText.equipment_text(o),
		InfoText.clothes_text(o),
	]
	var food_lines: Array[String] = [
		"Food: %d in all, %.1f eaten per day%s" % [food, o["grain_per_day"], InfoText.days_long(o["food_days"])],
		"Grain: %d" % o["grain"],
		"Flour: %d" % o["flour"],
		"Potatoes: %d" % int(st.get("poteter", 0)),
		"Cheese: %d" % o["cheese"],
		"Fish: %d" % o["fish"],
		"Stockfish: %d" % int(st.get("torrfisk", 0)),
		"Meat: %d" % o["meat"],
		"Spoiled this year: %d grain" % o["spoiled_year"],
		InfoText.year_text(settlement.get_year()),
	]
	var materials: Array[String] = [
		"Firewood: %d, %s per winter day%s" % [o["firewood"], InfoText.amount_text(o["firewood_per_day"]), InfoText.days_long(o["firewood_days"])],
		"Timber: %d" % int(st.get("tommer", 0)),
		"Stone: %d" % o["stone"],
		"Planks: %d" % o["planks"],
		"Charcoal: %d, tar: %d" % [int(st.get("kull", 0)), int(st.get("tjaere", 0))],
		"Bog ore: %d, iron: %d" % [o["ore"], o["iron"]],
		InfoText.tools_text(o),
		"Flax: %d, clothes: %d" % [o["flax"], o["clothes"]],
		"Wool: %d, hides: %d" % [o.get("wool", 0), o.get("hides", 0)],
		"Worn buildings: %d (under 50 %%)" % o["worn"],
	]
	var animals: Array[String] = [
		"Cows: %d (%d at the seter, %d without a cowshed)" % [o["cows"], o["cows_seter"], o["loose_cows"]],
		"Hay: %d stored, %d drying, %s per winter day%s" % [o["hay"], o["hay_drying"], InfoText.amount_text(o["hay_per_day"]),
			InfoText.days_long(o["hay_days"])],
		"Sheep: %d, wool: %d" % [o.get("sheep", 0), o.get("wool", 0)],
		"Goats: %d, pigs: %d, horses: %d, hides: %d" % [o.get("goats", 0), o.get("pigs", 0), o.get("horses", 0), o.get("hides", 0)],
		InfoText.horse_text(o),
		InfoText.vehicle_text(o),   # M61
		"Calves this year: %d, cows died this year: %d" % [o["calves_year"], o["cows_died_year"]],
		"Animals taken by predators this year: %d" % o.get("predator_taken_year", 0),   # M52
	]
	var land: Array[String] = [
		InfoText.road_text(o),   # M61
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
		["Food", "%d%s" % [food, InfoText.days_long(o["food_days"])] + ((" (" + ", ".join(parts) + ")") if parts.size() > 0 else ""), food_lines],
		["Fuel and materials", "firewood %d%s" % [int(o["firewood"]), InfoText.days_long(o["firewood_days"])], materials],
		["Animals", "%d cows, hay%s" % [int(o["cows"]), InfoText.days_long(o["hay_days"])], animals],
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


## M74: valget av vekst i byggvinduet til en åker
func _update_crop_pick(b: Dictionary) -> void:
	crop_pick.visible = b["state"] == "ferdig" and b.has("crop_plan")
	if not crop_pick.visible or crop_pick.get_popup().visible:
		return
	var keys: Array = InfoText.CROP_NAMES.keys()
	for i in keys.size():
		var ok: bool = keys[i] == "rotate" or keys[i] in b["crop_options"]
		crop_pick.set_item_disabled(i, not ok)
		crop_pick.get_popup().set_item_tooltip(i, "" if ok else "The summer is too short for this crop here")
	crop_pick.select(keys.find(b["crop_plan"]))


func set_crop(id: int, crop: String) -> void:
	if settlement == null or id < 0:
		return
	settlement.set_crop(id, crop)   # kommando: gjelder fra neste tick
	status.text = "%s – %s" % [InfoText.CROP_NAMES[crop], "the settlement changes the crop each year, and rests the field when the soil is tired" if crop == "rotate"
		else "from the next sowing"]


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
	var t: Dictionary = planner.types.get(b["type"], {})
	for o in settlement.get_refit_options(_selected_building):
		var bit := int(o["bit"])
		pop.add_item("%s (%s)" % [BuildCatalog.option_label(bit, t), BuildCatalog.cost_text(o)], _refit_bits.size())
		var tip := ""
		for opt in BuildCatalog.PLAN_OPTIONS:
			if int(opt[0]) == bit:
				tip = opt[2]
		if bit == BuildCatalog.OPT_UPGRADE:
			tip = BuildCatalog.UPGRADE_TIPS.get(String(t.get("upgrade", "")), tip)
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
	animals_layer.drover = settlement.get_drover()   # M73


func refresh_buildings() -> void:
	if settlement == null:
		return
	buildings_layer.refresh(settlement)
	if overlay.visible:
		markers.queue_redraw()   # v0.85: omrisset av tomtene følger byggene
	if OVERLAYS[overlay_pick.selected][1] == "soil" and settlement != null and int(settlement.get_calendar()["day"]) != _soil_day:   # M74
		_soil_day = int(settlement.get_calendar()["day"])
		_update_overlay()
	_refresh_animals()
	if build_bar.visible:
		planner.refresh_build_availability()   # v0.72: et ferdig sagbruk eller steinbrudd låser opp bygg
	resources.text = resources_text()
	resource_bar.refresh()
	map_life.refresh()
	if overview_panel.visible:
		_refresh_overview()
	_refresh_stats()   # v0.96 (bare når vinduet er åpent og det er et nytt punkt)
	_collect_events()
	warnings.text = warnings_text()
	warnings.modulate = COLOR_WARN if warnings.text != "" else Color.WHITE
	warnings.tooltip_text = "Click to go to the next person or place the warnings are about" if not warning_targets.is_empty() else ""
	warnings.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND if not warning_targets.is_empty() else Control.CURSOR_ARROW
	_refresh_news()
	if advice_panel.visible or Time.get_ticks_msec() > _advice_at:   # v1.15: tallet på knappen, omtrent hvert annet sekund
		_advice_at = Time.get_ticks_msec() + 2000
		advice_panel.refresh()
	if _selected_building >= 0:
		_update_building_panel()
	_check_ending()   # M59


## Hendelser fra simuleringen legges i varsellinja i EVENT_SECONDS sekunder
## Alle hendelser unntatt nye årstider går også i hendelsesloggen, med dato.
func _collect_events() -> void:
	var cal := settlement.get_calendar()
	var season: String = cal["season"]
	var date := "Year %d, %s day %d" % [cal["year"] + 1, season, cal["season_day"] + 1]
	var got := false
	var matter := settlement.get_case()
	if not matter.is_empty():
		_case_seen = matter
	for e in settlement.take_events():
		var shown := {"text": e["text"], "left": EVENT_SECONDS}
		_events.append(shown)
		var faces: Array = []   # M58: slik de så ut da det hendte
		for id in e.get("people", PackedInt32Array()):
			faces.append(settlement.get_look(id).merged({"name": settlement.get_person(id)["name"]}))
		if not faces.is_empty():
			_show_event_faces(faces)
		if sound != null:   # M41
			sound.on_event(int(e.get("kind", -1)))
		map_life.on_event(int(e.get("kind", -1)))
		if int(e.get("kind", -1)) == 0 and not _in_background:   # M71: EventKind::Death
			death_spirits.on_death(int(e["people"][0]), int(e["tick"]))
		if int(e.get("kind", -1)) != 3:   # EventKind::NewSeason
			shown["entry"] = _log_entry(e, date, faces)
			event_log.append(shown["entry"])
			got = true
	while _events.size() > 4:
		_events.pop_front()
	while event_log.size() > LOG_MAX:
		event_log.pop_front()
	if got and log_panel != null and log_panel.visible:
		log_panel.refresh()


## v1.15: meldingen slik den står i historikken, med det forklaringen trenger
func _log_entry(e: Dictionary, date: String, faces: Array) -> Dictionary:
	var kind := int(e["kind"])
	var entry := {"date": date, "text": e["text"], "faces": faces, "kind": kind, "a": int(e["a"]), "b": int(e["b"]), "tick": int(e["tick"])}
	for k in ["pos", "building"]:
		if e.has(k):
			entry[k] = e[k]
	if kind == 0 or kind == 71:   # en død, eller funn av en savnet: stedet, men aldri der en savnet ligger
		if settlement.get_person(int(e["a"])).get("missing", false) and kind == 0:
			entry["variant"] = "missing"
		else:
			entry["pos"] = settlement.get_positions()[int(e["a"] if kind == 0 else e["b"])]
	if kind == MessageHelp.K_CASE_RAISED:
		entry["case"] = _case_seen
	elif kind == MessageHelp.K_CASE_DECIDED and not _case_seen.is_empty() and _case_seen["id"] == SotsSettlement.case_id(int(e["a"])):
		entry["case"] = _case_seen
		entry["by"] = "you" if int(_case_seen["choice"]) != 0 else "vote"
	return entry


## v1.15: historikken slik den lagres (portrettene som person og alder; de lages på nytt ved lasting)
func saved_log() -> Array:
	var out: Array = []
	var from := maxi(0, event_log.size() - LOG_SAVED)
	for k in range(from, event_log.size()):
		var e := event_log[k].duplicate()
		e["faces"] = e["faces"].map(func(f): return [f["id"], f["age"]]) if k >= event_log.size() - LOG_SAVED_FACES else []
		out.append(e)
	return out


## Legger historikken fra lagringen på plass; uten en (eldre lagringer) fylles den fra krøniken
func restore_log(saved: Array) -> void:
	event_log.clear()
	if saved.is_empty():
		event_log.assign(MessageHelp.log_from_chronicle(settlement, LOG_SAVED))
	for e in saved:
		if not (e is Dictionary and e.has("date") and e.has("text")):
			continue
		var faces: Array = []
		for f in e.get("faces", []):
			if int(f[0]) < settlement.get_person_count():
				faces.append(settlement.get_look_at_age(int(f[0]), float(f[1])).merged({"name": settlement.get_person(int(f[0]))["name"]}))
		event_log.append(e.merged({"faces": faces}, true))
	if log_panel.visible:
		log_panel.refresh()


const NEWS_WIDTH := 640.0   # lengre meldinger brytes
var _advice_at := 0


## v1.15: meldingene øverst på skjermen, nyeste øverst. Et klikk forklarer meldingen i «Events»
func _refresh_news() -> void:
	var list := _events.filter(func(e): return e.has("entry"))
	list.reverse()
	var now := list.map(func(e): return e["text"])
	if news_box.get_meta(&"shown", []) == now:
		return
	news_box.set_meta(&"shown", now)
	for c in news_box.get_children():
		news_box.remove_child(c)
		c.queue_free()
	for e in list:
		var entry: Dictionary = e["entry"]
		var b := Button.new()
		b.text = e["text"]
		b.tooltip_text = "Click to see what this means"
		b.focus_mode = Control.FOCUS_NONE
		b.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
		b.add_theme_color_override("font_color", MessageHelp.TONE_COLORS[MessageHelp.tone(entry)])
		if b.get_combined_minimum_size().x > NEWS_WIDTH:
			b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			b.custom_minimum_size.x = NEWS_WIDTH
		b.pressed.connect(func(): log_panel.open_at(entry))
		news_box.add_child(b)


## v1.15: fra en melding eller et råd til stedet det gjelder (og bygget, om det fortsatt står)
func look_at_place(pos: Vector2, building := -1) -> void:
	camera.position = pos
	if building >= 0 and settlement.get_buildings()[building]["state"] != "revet":
		select_building(building)
	markers.queue_redraw()


func build_from_advice(type_id: String) -> void:
	planner.show_build_category(BuildCatalog.category_of(type_id))
	planner.begin_placement(type_id)


## Vinduet en melding eller et råd viser til (nøklene i MessageHelp.OPEN_TEXT)
func open_window(key: String) -> void:
	match key:
		"ting": show_ting(true)
		"trade": show_trade(true)
		"goals": show_goals(true)
		"priorities": show_priorities(true)
		"advice": show_advice(true)
		"overview": show_overview(true)


func show_advice(on: bool) -> void:
	advice_panel.set_open(on)


func _show_event_faces(faces: Array) -> void:
	if _event_faces == null:
		return
	for f in faces:
		var b := log_panel.face_button(f)
		b.set_meta(&"until", Time.get_ticks_msec() + int(EVENT_SECONDS * 1000.0))
		_event_faces.add_child(b)
	while _event_faces.get_child_count() > 6:
		var old := _event_faces.get_child(0)
		_event_faces.remove_child(old)
		old.queue_free()


func show_log(on: bool) -> void:
	log_panel.set_open(on)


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
	news_box = VBoxContainer.new()   # v1.15
	news_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	news_box.add_theme_constant_override("separation", 2)
	var area := VBoxContainer.new()   # meldingene med portrettene under, under varsellinja
	area.mouse_filter = Control.MOUSE_FILTER_IGNORE
	area.anchor_left = 0.5
	area.anchor_right = 0.5
	area.grow_horizontal = Control.GROW_DIRECTION_BOTH
	area.offset_top = 84.0
	area.add_child(news_box)
	area.add_child(_event_faces)
	$UI.add_child(area)
	$UI.move_child(area, 0)      # under vinduene


func show_portrait(id: int) -> void:
	portrait_panel.show_person(settlement, id)
	_follow_portrait()


## Det levende portrettet er i det store vinduet når det er åpent, ellers i personvinduet. Døde og utflyttede er stillbilder.
func _follow_portrait() -> void:
	var id: int = portrait_panel.person if portrait_panel.visible else selected
	var target := portrait_panel.picture if portrait_panel.visible else portrait_picture
	portrait_live.follow(target, settlement.get_look(id) if id >= 0 and settlement != null and not settlement.get_person(id)["dead"] else {})


func show_priorities(on: bool) -> void:
	priority_panel.set_open(on and foreign == "")


## Vinduene (scripts/windows/) og knappene som åpner dem: «Events» i første rad, resten i rad to (M39)
func _make_windows() -> void:
	advice_panel = AdviceWindow.create(self)   # v1.15
	log_panel = LogWindow.create(self)
	priority_panel = PriorityWindow.create(self)
	trade_panel = TradeWindow.create(self)
	ting_panel = TingWindow.create(self)
	goals_panel = GoalsWindow.create(self)
	for w in [advice_panel, log_panel, priority_panel, trade_panel, ting_panel, goals_panel]:
		$UI.add_child(w)
	log_panel.add_open_button(windows_row, "LogButton", "Events", "Everything that has happened, and what it means (H)")
	advice_panel.open_button = advice_panel.add_open_button(windows_row, "AdviceButton", "Advice", "What the settlement should do now (N)")
	windows_row2 = HBoxContainer.new()
	windows_row2.visible = windows_row.visible
	windows_row.get_parent().add_child(windows_row2)
	windows_row.get_parent().move_child(windows_row2, windows_row.get_index() + 1)
	priority_panel.add_open_button(windows_row2, "PriorityButton", "Priorities", "What the shared work should put first (P)")
	trade_panel.add_open_button(windows_row2, "TradeButton", "Trade", "Trade with the neighbouring land: what the merchant should buy and sell")
	ting_panel.add_open_button(windows_row2, "TingButton", "Assembly", "The settlement law, the classes and the assembly")
	goals_panel.add_open_button(windows_row2, "GoalsButton", "Goals", "The stage and the goals of the settlement (O)")
	_make_stats_panel()   # v0.96
	book_panel = BookWindow.create(self)
	$UI.add_child(book_panel)
	var open := Button.new()   # bygdeboka åpnes fra bygdeoversikten
	open.name = "BookButton"
	open.text = "Village book"
	open.tooltip_text = "The story of the settlement: farms, families, years and the dead"
	open.focus_mode = Control.FOCUS_NONE
	open.pressed.connect(func(): show_book(true))
	$UI/Overview/VBox.add_child(open)
	life_panel = LifeWindow.create(self)
	$UI.add_child(life_panel)
	game_over_panel = EndingWindow.create(self)   # M59: øverst
	$UI.add_child(game_over_panel)
	var end_here := Button.new()
	end_here.name = "EndHere"
	end_here.text = "End here – see the legacy"
	end_here.pressed.connect(func():
		show_pause_menu(false)
		show_ending("closed"))
	$UI/Pause/VBox.add_child(end_here)
	$UI/Pause/VBox.move_child(end_here, $UI/Pause/VBox/MainMenu.get_index() + 1)
	var carry := Button.new()   # M77
	carry.name = "CarryOn"
	carry.text = "Carry the family on"
	carry.tooltip_text = "Move the family to another settlement or a new valley. A headman takes over here."
	carry.visible = false
	carry.pressed.connect(func():
		show_pause_menu(false)
		show_ending("leaving"))
	$UI/Pause/VBox.add_child(carry)
	$UI/Pause/VBox.move_child(carry, end_here.get_index())
	guide = Guide.create(self)   # M64
	$UI.add_child(guide)
	$UI.move_child(guide, 0)     # under de andre vinduene
	UiDrag.make_draggable(guide)
	guide_check = CheckBox.new()
	guide_check.text = "Show tips for new players"
	guide_check.toggled.connect(func(on: bool): guide.turn(on))
	$UI/Pause/VBox.add_child(guide_check)
	$UI/Pause/VBox.move_child(guide_check, $UI/Pause/VBox/MainMenu.get_index())
	follow_check = CheckBox.new()
	follow_check.text = "Move the camera to deaths"
	follow_check.toggled.connect(func(on: bool): DeathSpirits.set_follow(on))
	$UI/Pause/VBox.add_child(follow_check)
	$UI/Pause/VBox.move_child(follow_check, $UI/Pause/VBox/MainMenu.get_index())
	_dock_left(life_panel)
	UiDrag.make_draggable(life_panel)


func _make_stats_panel() -> void:
	stats_panel = StatsWindow.create(self)
	stats_graph = stats_panel.graphs["people"]
	$UI.add_child(stats_panel)
	var open := Button.new()
	open.name = "StatsButton"
	open.text = "Statistics"
	open.tooltip_text = "Graphs and numbers about the settlement: people, deaths, food, materials, animals, work and weather (T)"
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
	if stats_panel.visible:
		stats_panel.refresh(true)


func _refresh_stats() -> void:
	if stats_panel != null:
		stats_panel.refresh()


func show_book(on: bool) -> void:
	book_panel.set_open(on)


func show_goals(on: bool) -> void:
	goals_panel.set_open(on and foreign == "")


func show_ting(on: bool) -> void:
	ting_panel.set_open(on and foreign == "")


func show_trade(on: bool) -> void:
	trade_panel.set_open(on and foreign == "")


const TREES_LOW := 40   # v0.94: «running out» i byggvinduet til tømmerhogsten


## v0.96: stedene varslene gjelder (folk som sulter eller fryser, uthogde hogster); et klikk på varsellinja går til neste
var warning_targets: Array[Vector2] = []
var _warning_next := 0


## «3 sulter, 2 fryser» og de siste hendelsene; "" når alt er rolig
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
	var matter := settlement.get_case()   # M76
	if not matter.is_empty() and int(matter["choice"]) == 0:
		parts.append("the assembly waits for your choice (%d days)" % int(matter["days"]))
	var ov := settlement.get_overview()
	parts.append_array(InfoText.season_warnings(int(cal["day"]), float(ov["food_days"]), float(ov["firewood_days"])))   # v0.96
	var bare := 0   # v0.94: tømmerhogster uten trær igjen
	var unharvested := 0   # v1.14.1: modent korn uten folk
	var timber_room := 0   # v0.97: plass til stokker i lagrene (vektenheter)
	for b in settlement.get_buildings():
		if int(b.get("trees_left", -1)) == 0:
			bare += 1
			warning_targets.append(Vector2(b["x"] + b["w"] * 0.5, b["y"] + b["h"] * 0.5))
		if b["state"] == "ferdig" and not b.get("meadow", false) and b["workers"].is_empty() and b.get("field", PackedByteArray()).count(2) >= RIPE_WARN:
			unharvested += 1
			warning_targets.append(Vector2(b["x"] + b["w"] * 0.5, b["y"] + b["h"] * 0.5))
		var acc: PackedStringArray = b.get("accepts", PackedStringArray())
		if b["state"] == "ferdig" and int(b.get("capacity", 0)) > 0 and int(b.get("beds", 0)) == 0 and (acc.is_empty() or acc.has("tommer")):   # ikke jordkjeller
			timber_room += maxi(0, int(b["capacity"]) - int(b["used"]))
	parts.append_array(ground_logs_warning(timber_room))
	if bare > 0:
		parts.append("%s no trees left to fell – build a new camp in the forest" % ("A woodcutter's camp has" if bare == 1
			else "%d woodcutter's camps have" % bare))
	if unharvested > 0:
		parts.append("ripe crops and nobody to harvest – give the %s workers before the frost" % ("field" if unharvested == 1 else "%d fields" % unharvested))
	for e in _events:
		if not e.has("entry"):   # v1.15: meldingene fra bygda står i news_box
			parts.append(e["text"])
	return "   ·   ".join(parts)


# v0.97: stokker blir liggende på bakken når lagrene er fulle (vedskjulene henter bare dem som ligger nær).
# Varselet kommer når det ligger minst GROUND_LOGS_WARN stokker og det ikke er plass til én stokk til.
const GROUND_LOGS_WARN := 20
const RIPE_WARN := 8   # så mange modne ruter uten arbeidere gir varsel


func ground_logs_warning(timber_room: int) -> Array[String]:
	var out: Array[String] = []
	if settlement == null or timber_room >= 4:
		return out
	var total := 0
	var biggest := {}
	for g in settlement.get_ground_items():
		total += int(g["count"])
		if biggest.is_empty() or int(g["count"]) > int(biggest["count"]):
			biggest = g
	if total < GROUND_LOGS_WARN:
		return out
	warning_targets.append(Vector2(biggest["x"] + 0.5, biggest["y"] + 0.5))
	out.append("%d logs lie on the ground – the stores are full: build a stockpile" % total)
	return out


## M59: ettermælet for bygda nå (alle borte, eller siden fra pausemenyen)
func show_game_over() -> void:
	if settlement == null:
		return
	var st := String(settlement.get_ending().get("state", "none"))
	show_ending(st if st != "none" else ("extinct" if settlement.get_alive_count() == 0 else "closed"))


## M59: slutten spilleren valgte er nådd, eller bygda er borte: ettermælet vises én gang per slutt
func _check_ending() -> void:
	if settlement == null or foreign != "":
		return
	var st := String(settlement.get_ending().get("state", "none"))
	if st == "none" or st == _ending_seen:
		return
	_ending_seen = st
	show_ending(st)


func show_ending(st: String) -> void:
	if game_over_panel == null:
		return
	game_over_panel.open(st)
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
		buy_cow_button.text = "Buy a %s (%d grain)%s" % [InfoText.ANIMAL_ONE.get(animal, "cow"), int(_animal_prices.get(animal, _cow_price)),
			"" if why == "" else " – " + why.to_lower()]
	var lines: Array[String] = [b["name"], "Status: %s%s" % ["building site" if b["state"] == "tomt" else "finished",
		" (%d×%d)" % [b["w"], b["h"]]]]
	var chosen := BuildCatalog.option_names(int(b.get("options", 0)) & ~BuildCatalog.OPT_FOUNDATION)   # M25: grunnmur står i tilstanden
	if chosen != "":
		lines.append("Built with: " + chosen)
	_update_refit_button(b)
	_update_float_button(b)
	_update_crop_pick(b)
	var fl := InfoText.float_line(b, settlement.get_float_info())   # M56
	if fl != "":
		lines.append(fl)
	if int(b.get("refit", 0)) != 0:   # v0.86: ombygging
		lines.append(InfoText.refit_line(b, planner.types.get(b["type"], {})))
	if b["state"] == "ferdig":
		lines.append_array(InfoText.condition_lines(b))
	if b.get("manure_cellar", false):
		lines.append("Manure in the cellar: %d/%d" % [b["manure"], b["manure_capacity"]])
	if int(b.get("manure_need", 0)) > 0 and b["state"] == "ferdig":
		lines.append("Manured this year: %d/%d manure" % [b["fertilized"], b["manure_need"]])
	var hz := InfoText.hazard_text(settlement.get_hazard(b["x"], b["y"], b["w"], b["h"]))   # M17
	if hz != "":
		lines.append(hz)
	if String(b.get("farm", "")) != "":   # M50: gårdsnavnet
		lines.append("Farm: %s" % b["farm"])
	lines.append_array(InfoText.guard_lines(b))   # M19
	if b["timber_cost"] > 0:
		lines.append("Timber: %d/%d" % [b["timber_delivered"], b["timber_cost"]])
	if b["stone_cost"] > 0:
		lines.append("Stone: %d/%d" % [b["stone_delivered"], b["stone_cost"]])
	if int(b.get("planks_cost", 0)) > 0 and b["state"] == "tomt":   # M27
		lines.append("Planks: %d/%d" % [b["planks_delivered"], b["planks_cost"]])
	if b.get("fishery", false) and b["state"] == "ferdig":
		lines.append_array(InfoText.fishery_lines(b, settlement.get_overview() if b.get("boat", false) else {}))
	if b.get("mill", false) and b["state"] == "ferdig":   # M26
		lines.append_array(InfoText.mill_lines(b))
	if b.get("trade", false) and b["state"] == "ferdig":   # M39
		lines.append(TradeWindow.head_text(settlement.get_trade(), int(settlement.get_calendar()["day"])))
	lines.append_array(InfoText.cargo_lines(b))   # M73
	if not b.get("cargo_out", {}).is_empty():
		lines.append(InfoText.cargo_wait_text(b, settlement.get_trade(), int(settlement.get_calendar()["day"])))
	if b.get("graveyard", false):   # M23
		lines.append_array(InfoText.graveyard_lines(b))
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
	lines.append_array(InfoText.site_wait_lines(int(b.get("wait", 0))))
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
		lines.append_array(InfoText.seter_lines(b))
		if b.get("pastured", false):   # M52
			lines.append(predator_line(b))
	elif b["cows_capacity"] > 0:
		var animal_b: String = b.get("animal", "ku")   # M31, M35
		lines.append("%s: %d/%d" % [InfoText.ANIMAL_MANY.get(animal_b, "Cows"), b["cows"], b["cows_capacity"]])
		if int(b.get("ordered", 0)) > 0:   # M73
			lines.append(InfoText.drover_text(int(b["ordered"]), settlement.get_drover()))
		if b["state"] == "ferdig":
			lines.append("Hay: %d/%d" % [b["hay"], b["hay_capacity"]])
			if int(b["cheese_capacity"]) > 0:
				lines.append("%s in the stack: %d/%d" % ["Wool" if animal_b == "sau" else "Cheese", b["cheese_stack"], b["cheese_capacity"]])
			if InfoText.ANIMAL_NOTE.has(animal_b):
				lines.append(InfoText.ANIMAL_NOTE[animal_b])
			if b["hungry_days"] > 0:
				lines.append("Starving: %d days" % b["hungry_days"])
			if b.get("pastured", false) and animal_b in ["ku", "sau", "geit"]:   # M52
				lines.append(predator_line(b))
	if b["hay_rack"]:
		lines.append_array(InfoText.rack_lines(b, int(settlement.get_weather()["dry_streak"])))
	if b.get("fish_rack", false) and b["state"] == "ferdig":   # M48
		lines.append_array(InfoText.stockfish_lines(b))
	if int(b.get("tar_need", 0)) > 0 and b["state"] == "ferdig":   # M49
		lines.append("Tarred roof (40 % longer life)" if int(b["tar"]) >= int(b["tar_need"])
			else "Roof waiting for tar: %d/%d" % [int(b["tar"]), int(b["tar_need"])])
	if b.get("boat", false) and b["state"] == "ferdig":
		lines.append("Boats tarred this year: 20 % more fish" if b.get("boat_tarred", false) else "Boats not tarred (1 tar from store on day 1 gives 20 % more fish)")
	if b.has("field") and b["meadow"]:
		lines.append_array(InfoText.meadow_lines(b, int(settlement.get_calendar()["day"])))
	elif b.has("field"):
		var f: Array = Array(b["field"])
		lines.append("Frost-free: days %d–%d%s" % [b["sow_start"] + 1, b["frost_day"], "  (sowing time)" if b["sow_ok"] else ""])
		lines.append("Fallow %d, sown %d, ripe %d" % [f.count(0), f.count(1), f.count(2)])
		lines.append_array(InfoText.soil_lines(b, int(settlement.get_calendar()["day"])))   # M74
		lines.append("%s: %d/%d" % [{"lin": "Flax stack", "poteter": "Potato stack"}.get(b.get("stack_good", ""), "Grain stack"), b["grain_stack"], b["stack_capacity"]])
	if b["timber_capacity"] > 0 and b["state"] == "ferdig":
		lines.append("Timber in: %d/%d" % [b["timber_in"], b["timber_capacity"]])
	if b["firewood_capacity"] > 0 and b["state"] == "ferdig":
		lines.append("Firewood: %d/%d" % [b["firewood"], b["firewood_capacity"]])
		if b["type"] in ["tommerhus", "vaningshus"] and b["household"] >= 0:
			lines.append("Heated: %s" % ("yes" if b["heated"] else "no"))
		if int(b.get("glass_need", 0)) > 0:   # M42
			lines.append_array(InfoText.home_lines(b))
	if b.get("owner", -1) >= 0 and b["state"] == "ferdig":   # M54: odel
		lines.append(InfoText.odel_line(b))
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
	if foreign != "":   # M63: på besøk
		for c in $UI/Building/VBox/Actions.get_children():
			if c != graves_button:
				c.visible = false


func _change_workers(d: int) -> void:
	if settlement == null or _selected_building < 0:
		return
	var b: Dictionary = settlement.get_buildings()[_selected_building]
	settlement.set_workers(_selected_building, clampi(int(b["workers_wanted"]) + d, 0, int(b["slots"])))


## Nybyggere som bærer noe: stokk (tømmer), kløyvd ved eller en kornsekk ved siden av.
## Sultne får en rød ring, de som fryser en blå.
func _draw_carry() -> void:
	if settlement == null:
		return
	var pos := draw_pos if draw_pos.size() == settlement.get_person_count() else settlement.get_positions()
	var carry := settlement.get_carrying()
	var goods := settlement.get_carrying_goods()
	var needs := settlement.get_needs()
	var vehicles := settlement.get_vehicles()   # M61
	for d in settlement.get_dropped():   # M73: lass som står igjen ute
		var k := 0
		for g in d["goods"]:
			carry_layer.draw_texture_rect_region(buildings_layer.ITEMS, Rect2(d["x"] + 0.35 * k, d["y"] + 0.2 * (k % 2), 1.0, 1.0),
				Rect2(BuildingsLayer.item_of_good(g) * 64, 2 * 64, 64, 64))
			k += 1
	for i in pos.size():
		if needs[i] & 12:   # død, eller borte på langtur eller i tettstedet
			continue
		if vehicles[i] > 0:
			_draw_team(pos[i], (_dir[i] if i < _dir.size() else 0) * PI / 4.0, vehicles[i], goods[i], carry[i])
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


## M61: hesten som leies, med lasset på ryggen eller i vogna bak
func _draw_team(p: Vector2, angle: float, vehicle: int, good: int, n: int) -> void:
	var items: Texture2D = buildings_layer.ITEMS
	carry_layer.draw_set_transform(p, angle)
	carry_layer.draw_texture_rect_region(items, Rect2(-2.0, -0.9, 1.8, 1.8), Rect2(BuildingsLayer.Item.HORSE * 64, 0, 64, 64))
	var load_at := Rect2(-1.6, -0.45, 0.9, 0.9)
	if vehicle == 4:   # M73: hesten trekker ei ny vogn hjem
		if n > 0:
			carry_layer.draw_texture_rect_region(items, Rect2(-3.5, -0.9, 1.8, 1.8), Rect2(BuildingsLayer.Item.CART * 64, 0, 64, 64))
		n = 0
	elif vehicle == 3:   # M73: slede – to meier, tverrtrær og draget fram til hesten
		for y in [-0.45, 0.45]:
			carry_layer.draw_line(Vector2(-3.6, y), Vector2(-1.9, y), COLOR_SLED, 0.14)
			carry_layer.draw_line(Vector2(-1.9, y), Vector2(-1.2, y * 0.6), COLOR_SLED, 0.09)
		for x in [-3.3, -2.75, -2.2]:
			carry_layer.draw_line(Vector2(x, -0.5), Vector2(x, 0.5), COLOR_SLED.lightened(0.15), 0.16)
		load_at = Rect2(-3.35, -0.55, 1.1, 1.1)
	if vehicle == 2:
		carry_layer.draw_texture_rect_region(items, Rect2(-3.5, -0.9, 1.8, 1.8), Rect2(BuildingsLayer.Item.CART * 64, 0, 64, 64))
		load_at = Rect2(-3.35, -0.55, 1.1, 1.1)
	if n > 0:
		carry_layer.draw_texture_rect_region(items, load_at, Rect2(BuildingsLayer.item_of_good(good) * 64, 2 * 64, 64, 64))
	carry_layer.draw_set_transform(Vector2.ZERO)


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
	elif settlement.flush_commands():   # v1.14.2: ordrene virker straks, også på pause (før ventet de på neste tick)
		refresh_buildings()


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
		cal["season_day"] + 1, cal["year"] + 1, "" if yk == "normal year" else ", " + yk, fart, InfoText.weather_text(wx)]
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
	if p.get("came_from", "") != "":   # M72
		text += "Moved here from %s in year %d\n" % [p["came_from"], p["came_year"]]
	text += InfoText.bonds_text(p)   # M75
	if p["moved"]:
		text += "Moved to " + String(p["moved_to"]) if p.get("moved_to", "") != "" else "Moved away from the settlement"
	elif p["dead"]:
		text += "Missing – never came home" if p.get("missing", false) else "Died of %s" % p["death_cause"]
	else:
		text += "Hunger: %s\nWarmth: %s\nHealth: %s\nWork:   %s\nDoing:  %s%s" % [
			InfoText.bar(p["hunger"]), InfoText.bar(p["warmth"]), InfoText.bar(p["health"]), p["job"], p["task"],
			"  → (%d, %d)" % [t.x, t.y] if p["state"] != "idle" else ""]
		if p.get("packed", 0) > 0:   # v0.93
			text += "\nPacked food: %d meal%s" % [p["packed"], "" if p["packed"] == 1 else "s"]
		if p.has("skills"):   # M53
			text += "\n" + InfoText.skills_text(p["skills"])
		if String(p.get("sick", "")) != "":   # M51
			text += "\n" + InfoText.sick_line(p)
		text += "\n" + "\n".join(InfoText.mood_lines(p))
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


func predator_line(b: Dictionary) -> String:
	var pr: Dictionary = settlement.get_predators()
	return "Predators: wolf %s, bear %s – protection %d %%" % [InfoText.pressure_word(pr["wolf"]), InfoText.pressure_word(pr["bear"]),
		roundi(float(b.get("predator_guard", 0.0)) * 100.0)]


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
		b.text = "%s: %s%s" % [r[0], r[1]["name"], InfoText.gone_mark(r[1])]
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
	if o[1] == "soil":   # M74: hører til bygda, ikke dalen
		OverlayStyle.fill_legend(legend, o + [{"frac": true, "unit": ""}], names)
		var img: Image = settlement.get_soil_image(o[2], o[3]) if settlement != null else null
		OverlayStyle.add_note(legend, "The soil in your fields. Worn soil gives less." if img != null else "No fields yet.")
		overlay.visible = img != null
		if img != null:
			overlay.texture = ImageTexture.create_from_image(img)
			overlay.material = OverlayStyle.material(o, names)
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
	if settlement != null and market_exit.x >= 0:   # M62
		var at := Vector2(market_exit) + Vector2(0.5, 0.5)
		var text := "Road to %s" % market_town
		var size := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, 12)
		var where := (at + Vector2(8, 4)).clamp(Vector2(4, 16), Vector2(valley.get_width() - size.x - 4, valley.get_height() - 6))
		markers.draw_circle(at, 5, Color(0.15, 0.10, 0.05, 0.8))
		markers.draw_circle(at, 3.5, Color(0.93, 0.80, 0.50))
		markers.draw_string_outline(font, where, text, HORIZONTAL_ALIGNMENT_LEFT, -1, 12, 4, Color(0, 0, 0, 0.8))
		markers.draw_string(font, where, text, HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1, 0.9, 0.65))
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
		elif road_tool.mouse_button(event) or planner.mouse_button(event):
			pass
		elif event.button_index in [MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			_dragging = event.pressed
		elif event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
			_left_click(get_global_mouse_position())
	elif event is InputEventMouseMotion:
		if _dragging:
			camera.position -= event.relative / camera.zoom
		planner.mouse_moved()
		road_tool.mouse_moved()
		_show_hover()
	elif event is InputEventKey and event.pressed and not event.echo:
		if pause_panel.visible:
			if event.keycode == KEY_ESCAPE:
				show_pause_menu(false)
			return
		if planner.key(event.keycode):
			return
		match event.keycode:
			KEY_ESCAPE:
				if portrait_panel.visible:
					portrait_panel.show_person(null, -1)
				elif family_tree_panel.visible:
					show_family_tree(-1)
				elif road_tool.active():
					road_tool.cancel()
				elif planner.is_placing():
					planner.escape()
				elif _settle_mode:
					end_settle()
					status.text = ""
				elif overview_panel.visible:
					show_overview(false)
				elif stats_panel != null and stats_panel.visible:   # v0.96
					show_stats(false)
				elif log_panel.visible:
					show_log(false)
				elif advice_panel.visible:
					show_advice(false)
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
			KEY_N:   # v1.15
				show_advice(not advice_panel.visible)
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
		end_settle()
		status.text = ""
		settle_requested.emit(Vector2i(int(p.x), int(p.y)))
	elif _settle_mode:
		settle_at(Vector2i(int(p.x), int(p.y)))
	elif settlement != null and road_tool.active():
		road_tool.press(p)   # M61: slippes i road_tool.mouse_button
	elif settlement != null and planner.is_placing():
		planner._begin_mark(p)   # M25: slippes i _end_mark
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
	if settlement == null:   # M64: rådet om hvor man bør slå seg ned
		if _settle_mode:
			update_settle(get_global_mouse_position())
		_info_timer += delta
		if _info_timer > 0.25:
			_info_timer = 0.0
			guide.refresh()
	if settlement != null:
		advance(delta)
		_autosave()
		_update_settlers()
		_update_clock()
		_apply_object_changes()
		_apply_track_changes()
		carry_layer.queue_redraw()
		map_life.update_life(draw_pos if draw_pos.size() == settlement.get_person_count() else settlement.get_positions(), _dir, delta)
		death_spirits.update(delta)
		planner.process()
		road_tool.process()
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
			road_tool.refresh()   # M61: planen
			_refresh_market_exit()
			refresh_buildings()
			guide.refresh()   # M64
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
			b.text = "%s%s" % [ref["name"], InfoText.gone_mark(ref)]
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
