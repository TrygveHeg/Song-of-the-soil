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
## Autolagring dag 0 hvert år fra år 2. «Riv» i byggpanelet; «Bygda» (B) viser folk, hus, mat og ved i dager.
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
	["Ingen", "", 0.0, 1.0, ""],
	["Grunntype", "ground", 0.0, 10.0, "kat:ground"],
	["Vegetasjon", "vegetation", 0.0, 7.0, "kat:vegetation"],
	["Høyde (moh)", "height_m", 0.0, 1500.0, "hoyde"],
	["Helning", "slope", 0.0, 1.0, "helning"],
	["Fruktbarhet", "fertility", 0.0, 1.0, "gronn"],
	["Jorddybde", "soil_depth", 0.0, 1.0, "mengde"],
	["Skogtetthet", "tree_density", 0.0, 1.0, "gronn"],
	["Vekstsesong (dager)", "grow_days", 0.0, 200.0, "gronn"],
	["Snømengde", "snow", 0.0, 1.0, "vann"],
	["Vannføring", "flow", 0.0, 50.0, "vann"],
	["Stein", "stone", 0.0, 1.0, "mengde"],
	["Torv", "peat", 0.0, 1.0, "mengde"],
	["Forekomster (rikhet)", "deposit_richness", 0.0, 1.0, "mengde"],
	["Fisk", "fish", 0.0, 1.0, "mengde"],
	["Rein", "reindeer", 0.0, 1.0, "mengde"],
	["Elg", "elk", 0.0, 1.0, "mengde"],
	["Flomfare", "flood_risk", 0.0, 1.0, "fare"],      # M17
	["Rasfare", "avalanche_risk", 0.0, 1.0, "fare"],
	["Stormflofare", "surge_risk", 0.0, 1.0, "fare"],   # M36
	["Jordskredfare", "slide_risk", 0.0, 1.0, "fare"],
	["Steinskredfare", "rock_risk", 0.0, 1.0, "fare"],
	["Vannkraft", "waterpower", 0.0, 0.5, "mengde"],     # M26: fall × vannføring i bekker og elver
]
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
var last_load_error := ""
var _saved_tick := -1              # tick ved siste lagring
var _autosaved_year := -1
var _speed_before_pause := 1
var _pending_leave := Callable()
const UiDrag := preload("res://scripts/ui_drag.gd")   # flyttbare vinduer
const EDGE_MARGIN := 25.0                   # M20: kantknappene vises når man ser så nær kanten (ruter)
const NEIGHBOUR_TEXT := {
	Vector2i(0, -1): "▲ Nabodalen i nord", Vector2i(0, 1): "▼ Nabodalen i sør",
	Vector2i(-1, 0): "◀ Nabodalen i vest", Vector2i(1, 0): "▶ Nabodalen i øst",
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
var graves_button: Button                     # livshistorie: de gravlagte på gravplassen
var life_panel: PanelContainer                # livshistorie for én person (eller lista over graver)
var _life_title: Label
var _life_box: VBoxContainer
var life_person := -1                         # den som vises (-1 = lista over graver)
var _cow_price := 60
var _sheep_price := 20   # M31
var _animal_prices := {"ku": 60, "sau": 20, "geit": 15, "gris": 25, "hest": 80}   # M35: pris i korn per dyreart
## M35: dyreartene i fjøsene – entall, flertall og når de får unger
const ANIMAL_ONE := {"ku": "ku", "sau": "sau", "geit": "geit", "gris": "gris", "hest": "hest"}
const ANIMAL_MANY := {"ku": "Kyr", "sau": "Sauer", "geit": "Geiter", "gris": "Griser", "hest": "Hester"}
const ANIMAL_NOTE := {"sau": "Lammer dag 61, klippes dag 71", "geit": "Kje dag 61, melkes som kyr (halvparten)",
	"gris": "Smågriser dag 61, slaktes ned til to dag 196", "hest": "Føll dag 61; hver hest gjør såing og skurd 10 % raskere"}
const LOG_MAX := 2000                       # hendelsesloggen: så mange hendelser huskes
var event_log: Array[Dictionary] = []       # {date, text}, eldste først (siden bygda ble åpnet)
var log_panel: PanelContainer
var priority_panel: PanelContainer   # M24: arbeidsprioriteter
var _priority_buttons: Array = []    # per slag: [Av, Lav, Vanlig, Høy]
var _priority_grid: GridContainer
var trade_panel: PanelContainer      # M39: handel med nabolandet
var windows_row2: HBoxContainer      # M39: andre knapperad (Prioriteter, Handel, Tinget)
var ting_panel: PanelContainer       # M40: bygdeloven og tinget
var _ting_text: Label
var _policy_buttons: Array = []
const POLICY_NAMES := ["Ingen lov", "Dugnad", "Fattigkasse", "Kirkeplikt"]
const POLICY_HELP := [
	"Ingen lov: ingen virkning.",
	"Dugnad: bygging, reparasjon og rydding går 15 % raskere, men alle får −4 i humør.",
	"Fattigkasse: husmenn får +8 i humør, bønder −3.",
	"Kirkeplikt: kirken gir +12 i stedet for +8, men de som bor for langt unna kirken, får −4.",
]
var _trade_grid: GridContainer
var _trade_head: Label
var _horse_label: Label   # M42
var _horse_spin: SpinBox
var _trade_rows := {}                # vareindeks → {mode: [Av, Selg, Kjøp], level: SpinBox, stock: Label, price: Label}
const TRADE_MODES := ["Av", "Selg", "Kjøp"]
var _log_text: Label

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
	overlay_pick.item_selected.connect(func(_i): _update_overlay())
	legend = VBoxContainer.new()
	legend.visible = false
	overlay_pick.get_parent().add_child(legend)
	overlay_pick.get_parent().move_child(legend, overlay_pick.get_index() + 1)
	$UI/Panel/VBox/Back.pressed.connect(leave_to_map)
	markers.draw.connect(_draw_markers)
	settle_button.pressed.connect(func():
		_settle_mode = true
		status.text = "Venstreklikk der bygda skal ligge.")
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
	save_name.placeholder_text = "Navn på lagringen (tomt = dato og tid)"
	save_name.select_all_on_focus = true
	$UI/Pause/VBox.add_child(save_name)
	$UI/Pause/VBox.move_child(save_name, $UI/Pause/VBox/Save.get_index())
	save_name.text_submitted.connect(func(_t): $UI/Pause/VBox/Save.pressed.emit())
	$UI/Pause/VBox/Save.pressed.connect(func():
		var path := save_now(SaveGame.new_path(save_name.text))
		save_name.release_focus()
		pause_note.text = "Lagret som «%s»." % path.get_file().get_basename() if path != "" else "Lagring mislyktes.")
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
	graves_button = Button.new()   # livshistorie: gravplassen viser de gravlagte
	graves_button.text = "De gravlagte …"
	graves_button.visible = false
	graves_button.focus_mode = Control.FOCUS_NONE
	graves_button.pressed.connect(func(): show_graves(_selected_building))
	$UI/Building/VBox/Actions.add_child(graves_button)
	$UI/Building/VBox/Actions.move_child(graves_button, $UI/Building/VBox/Actions/Gap.get_index())
	var life_button := Button.new()   # livshistorie i personvinduet
	life_button.name = "Life"
	life_button.text = "Livshistorie"
	life_button.focus_mode = Control.FOCUS_NONE
	life_button.pressed.connect(func(): show_life(selected))
	$UI/Person/VBox/Actions.add_child(life_button)
	_make_log_panel()
	_make_priority_panel()
	_make_trade_panel()   # M39
	_make_ting_panel()    # M40
	_make_life_panel()
	_make_demolish_dialog()
	_make_plan_panel()
	for p in [overview_panel, log_panel, priority_panel, family_tree_panel, trade_panel, ting_panel]:
		_dock_left(p)
	for p in [$UI/Panel, $UI/Person, $UI/Building, $UI/GameOver, $UI/FamilyTree, $UI/Pause, $UI/Overview, log_panel,
			priority_panel, plan_panel, trade_panel, ting_panel]:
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
		home_button.text = ("Til den andre bygda (%s)" if settlement != null else "Tilbake til bygda (%s)") % text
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
	for pair in [["ground_map", "ground"], ["veg_map", "vegetation"], ["density_map", "tree_density"], ["height_map", "height_m"]]:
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
	if not s.start(valley, tile.x, tile.y, PeopleData.load_all(), int(valley.get_info()["seed"])):
		status.text = "Kan ikke bosette her: for lite sammenhengende land i nærheten."
		return false
	_begin(s)
	status.text = "Bygda er grunnlagt ved (%d, %d)." % [s.get_origin().x, s.get_origin().y]
	return true


## M38: datterbygd – nybyggerne og startlageret kommer fra morbygda (mother). false om det ikke går.
func found_daughter_at(tile: Vector2i, mother: SotsSettlement) -> bool:
	var s := SotsSettlement.new()
	if not s.found_daughter(valley, tile.x, tile.y, PeopleData.load_all(), int(valley.get_info()["seed"]), mother):
		status.text = "Kan ikke grunnlegge datterbygd her: for lite sammenhengende land, eller for få i morbygda."
		return false
	_begin(s)
	status.text = "Datterbygda er grunnlagt ved (%d, %d)." % [s.get_origin().x, s.get_origin().y]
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
		status.text = "Kunne ikke laste: %s." % last_load_error
		return false
	_begin(s)
	_saved_tick = s.get_tick()
	_autosaved_year = int(s.get_calendar()["year"])
	set_speed(0)
	status.text = "Bygda er lastet."
	if s.was_rebased():   # lagret med en eldre dalgenerator: trær og veier er lagt på nytt etter dalen
		status.text = "Bygda er lastet. Dalen lages nå litt annerledes enn da bygda ble lagret, så trær og veier er lagt på nytt."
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
	pause_note.text = "Ingen lagringer ennå." if saves.is_empty() else ""
	for e in saves:
		var row := HBoxContainer.new()
		var b := Button.new()
		b.text = SaveGame.describe(e)
		b.focus_mode = Control.FOCUS_NONE
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.pressed.connect(func(): confirm_leave(func(): load_requested.emit(e)))
		row.add_child(b)
		if e["name"] != "Autolagring":   # slett: første klikk spør, andre sletter
			var del := Button.new()
			del.text = "Slett"
			del.focus_mode = Control.FOCUS_NONE
			del.pressed.connect(func():
				if del.text == "Slett":
					del.text = "Sikker?"
					return
				SaveGame.remove(e["path"])
				_show_load_list()
				pause_note.text = "«%s» er slettet." % e["name"])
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
	var quad := QuadMesh.new()
	quad.size = Vector2(PERSON_SIZE, -PERSON_SIZE)   # negativ høyde: bildets øverste rad er nord (QuadMesh har Y opp)
	mm.mesh = quad
	mm.instance_count = s.get_person_count()
	settlers.multimesh = mm
	var sm := ShaderMaterial.new()
	sm.shader = PEOPLE_SHADER
	sm.set_shader_parameter("atlas", PEOPLE_ATLAS)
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
	var text := "Tømmer: %d   Ved: %d%s   Stein: %d   Bord: %d   Korn: %d%s   Mel: %d   Høy: %d   Ost: %d   Fisk: %d   Kjøtt: %d   Kyr: %d   Folk: %d" % [
		st["tommer"], st["ved"], _days(ov["firewood_days"]), st["stein"], st["bord"], st["korn"], _days(ov["food_days"]), st["mel"],
		st["hoy"], st["ost"], st["fisk"], st["kjott"], ov["cows"], settlement.get_alive_count()]
	# M28: malm og jern, M30: lin og klær – først når bygda har noe (linja er lang)
	if int(st.get("poteter", 0)) > 0:   # M45
		text += "   Poteter: %d" % st["poteter"]
	if int(ov.get("ore", 0)) > 0 or int(ov.get("iron", 0)) > 0:
		text += "   Malm: %d   Jern: %d" % [st["myrmalm"], st["jern"]]
	if int(ov.get("flax", 0)) > 0 or int(ov.get("clothes", 0)) > 0:
		text += "   Lin: %d   Klær: %d" % [st["lin"], st["klaer"]]
	if int(ov.get("sheep", 0)) > 0 or int(ov.get("wool", 0)) > 0:   # M31
		text += "   Sauer: %d   Ull: %d" % [ov["sheep"], st["ull"]]
	# M35: geiter, griser, hester og skinn når bygda har noen
	for pair in [["goats", "Geiter"], ["pigs", "Griser"], ["horses", "Hester"]]:
		if int(ov.get(pair[0], 0)) > 0:
			text += "   %s: %d" % [pair[1], ov[pair[0]]]
	if int(ov.get("hides", 0)) > 0:
		text += "   Skinn: %d" % st["skinn"]
	return text


## « (12 dager)», tom når forbruket er 0
## Små mengder med to desimaler, så et lite forbruk ikke vises som 0
static func amount_text(v: float) -> String:
	return "%.2f" % v if v > 0.0 and v < 0.95 else "%.1f" % v


static func _days(d: float) -> String:
	return "" if d < 0.0 else " (%d dager)" % floori(d)


## Vinduene «Bygda», «Hendelser», «Prioriteter» og slektstreet står inntil hovedpanelet (venstre kant), ett om gangen
func _dock_left(panel: Control) -> void:
	var w := panel.offset_right - panel.offset_left
	panel.set_anchors_preset(Control.PRESET_TOP_LEFT)
	panel.offset_left = 346.0
	panel.offset_top = 84.0   # under ressurslinja og varslene
	panel.offset_right = 346.0 + w
	panel.offset_bottom = 136.0


func _side_opened(panel: Control) -> void:
	for p in [overview_panel, log_panel, priority_panel, family_tree_panel, life_panel, trade_panel, ting_panel]:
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
		$UI/Overview/VBox/Inset/Text.text = overview_text()


func overview_text() -> String:
	if settlement == null:
		return ""
	var o: Dictionary = settlement.get_overview()
	var lines: Array[String] = [
		"Folk: %d voksne, %d barn, %d gamle" % [o["adults"], o["children"], o["elders"]],
		"Hus: %d, senger %d (%d brukt)" % [o["houses"], o["beds"], o["beds_used"]],
		"Husløse: %d" % o["homeless"],
		"Mat: %d korn, %.1f per dag%s" % [o["grain"], o["grain_per_day"], _days_long(o["food_days"])],
		"Ved: %d, %s per vinterdag%s" % [o["firewood"], amount_text(o["firewood_per_day"]), _days_long(o["firewood_days"])],
		"Stein: %d" % o["stone"],
		"Kyr: %d (%d på setra, %d uten fjøs)" % [o["cows"], o["cows_seter"], o["loose_cows"]],
		"Høy: %d i hus, %d tørker, %s per vinterdag%s" % [o["hay"], o["hay_drying"], amount_text(o["hay_per_day"]),
			_days_long(o["hay_days"])],
		"Ost: %d" % o["cheese"],
		"Fisk: %d" % o["fish"],
		"Kjøtt: %d" % o["meat"],
		"Mel: %d" % o["flour"],
		"Bord: %d" % o["planks"],
		"Myrmalm: %d, jern: %d" % [o["ore"], o["iron"]],
		tools_text(o),
		"Lin: %d, klær: %d" % [o["flax"], o["clothes"]],
		"Sauer: %d, ull: %d" % [o.get("sheep", 0), o.get("wool", 0)],
		"Geiter: %d, griser: %d, hester: %d, skinn: %d" % [o.get("goats", 0), o.get("pigs", 0), o.get("horses", 0), o.get("hides", 0)],
		horse_text(o),
		home_text(o),
		clothes_text(o),
		"Utforsket: %.0f %% av dalen, %d av %d nabodaler" % [float(o["explored_share"]) * 100.0,
			int(o.get("neighbours_explored", 0)), int(o.get("neighbours", 0))],
		("Naust: skipet seiler til de andre bygdene med naust hver %d. dag" % settlement.get_ship_every_days())
			if settlement.has_harbour() else "Uten naust går ikke skipet mellom bygdene",
		"Gravlagte: %d, ubegravde: %d%s" % [o["buried"], o["unburied"],
			" (%d råtner)" % o["rotting"] if int(o["rotting"]) > 0 else ""],
		"Kalver i år: %d, døde kyr i år: %d" % [o["calves_year"], o["cows_died_year"]],
		"Svinn i år: %d korn" % o["spoiled_year"],
		"Slitte bygg: %d (under 50 %%)" % o["worn"],
		"Humør: %d %% i snitt, %d i sorg" % [roundi(float(o["mood_avg"]) * 100.0), o["grieving"]],
		"Misfornøyde husstander: %d" % o["unhappy_households"],
		"I fareområder: %d bygg (flom), %d (ras), %d (stormflo), %d (jordskred), %d (steinskred)" % [o["flood_exposed"],
			o["avalanche_exposed"], o.get("surge_exposed", 0), o.get("slide_exposed", 0), o.get("rock_exposed", 0)],
		year_text(settlement.get_year()),
		"I år: %d fødsler, %d dødsfall, %d innflyttet, %d utflyttet" % [o["births_year"], o["deaths_year"],
			o["moved_in_year"], o["moved_out_year"]],
	]
	return "\n".join(lines)


## « – holder i 85 dager», eller « – ikke i bruk ennå» når forbruket er 0
static func _days_long(d: float) -> String:
	return " – ikke i bruk ennå" if d < 0.0 else " – holder i %d dager" % floori(d)


## Slåttenga i byggpanelet (dag = årets dag, 0-basert). Før modningsdagen vokser graset; etter er brakkruter slått.
static func meadow_lines(b: Dictionary, day: int) -> Array[String]:
	var f: Array = Array(b["field"])
	var ripe: int = b["sow_start"] + b["crop_days"]
	var out: Array[String] = []
	if day < ripe:
		out.append("Graset vokser – modent dag %d, frost dag %d" % [ripe + 1, b["frost_day"]])
	else:
		out.append("Modent gras %d, slått %d (frost dag %d)" % [f.count(2), f.count(0), b["frost_day"]])
	out.append("Gras i stakken: %d/%d" % [b["grain_stack"], b["stack_capacity"]])
	var grazed: float = b.get("grazed", 0.0)
	if grazed > 0.0:
		out.append("Beitet: %d %% (kyr hjemme spiser av enga)" % floori(grazed * 100.0 + 0.5))
	return out


## Fiskebua i byggpanelet (M14): fiskevannet (hav fisker hele året, ferskvann islegges om vinteren) og stakken
static func fishery_lines(b: Dictionary, o: Dictionary = {}) -> Array[String]:
	if b.get("hunt", false):   # M29: jegerbu
		var hunt: Array[String] = ["Vilt: %d %% (fullt: %d %%)" % [roundi(float(b["fish_richness"]) * 100.0),
			roundi(float(b.get("game_base", 0.0)) * 100.0)]]
		hunt.append("Kjøtt i stakken: %d/%d" % [b["fish_stack"], b["fish_capacity"]])
		return hunt
	var water := "hav" if b["fish_sea"] else "ferskvann, islagt om vinteren"
	var out: Array[String] = ["Fiskevann: %d %% (%s)" % [roundi(float(b["fish_richness"]) * 100.0), water]]
	out.append("Fisk i stakken: %d/%d" % [b["fish_stack"], b["fish_capacity"]])
	if b.get("boat", false):   # M34: naustet
		out.append_array(boat_lines(o))
	return out


## M34: båtene i naustvinduet – banken, skreien og fangsten per tur
static func boat_lines(o: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var bank := float(o.get("bank_quality", 0.0))
	var skrei := float(o.get("skrei_quality", 0.0))
	if o.get("bank_found", false):
		out.append("Fiskebank: funnet (kvalitet %d %%)" % roundi(bank * 100.0))
	elif bank > 0.0:
		out.append("Fiskebank: ikke funnet ennå (båtene leter, %d turer)" % int(o.get("boat_trips", 0)))
	else:
		out.append("Fiskebank: ingen innen rekkevidde")
	if skrei > 0.0:
		out.append("Skrei: %s (kvalitet %d %%)" % ["sesong nå" if o.get("skrei_season", false) else "februar–april", roundi(skrei * 100.0)])
	out.append("Fangst per tur: %d fisk" % int(o.get("boat_catch", 1)))
	return out


## M35: hestene i «Bygda»
static func horse_text(o: Dictionary) -> String:
	var bonus := float(o.get("horse_bonus", 0.0))
	if bonus <= 0.0:
		return "Hester: ingen (hester i stall gjør såing og skurd raskere)"
	return "Hester: såing og skurd går %d %% raskere" % roundi(bonus * 100.0)


## M42: vinduer og ildsted i huset
static func home_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	if b.get("windows", false):
		out.append("Vinduer: glass (lyst, 15 % mindre ved)")
	else:
		out.append("Vinduer: glugger – glass %d/%d (kjøpes av kjøpmannen)" % [int(b.get("glass", 0)), int(b.get("glass_need", 0))])
	out.append("Ildsted: vedovn (30 % mindre ved, ingen røyk)" if b.get("stove", false)
		else "Ildsted: åpen grue – røyk i stua (vedovn kjøpes av kjøpmannen)")
	if b.get("store_food", false):   # M45: jordkjeller
		out.append("Jordkjeller: %d av %d (mat, halvt kornsvinn)" % [int(b.get("used", 0)), int(b.get("capacity", 0))])
	if b.get("warm_animals", false):   # v0.70
		out.append("Sammenbygd med fjøset: varmen fra dyra sparer 15 % ved")
	elif not b.get("joined", []).is_empty():
		out.append("Sammenbygd med fjøset (uten dyr nå)")
	return out


## M42: glass, ovn og slåmaskin i «Bygda»
static func home_text(o: Dictionary) -> String:
	var s := "Hus med glass: %d av %d, med vedovn: %d" % [int(o.get("houses_windows", 0)), int(o.get("houses_done", 0)),
		int(o.get("houses_stove", 0))]
	if int(o.get("mowers", 0)) > 0:
		s += " – slåmaskiner i bruk: %d" % int(o["mowers"])
	return s


## M28: «Jernverktøy: ja …» / «nei …» i «Bygda»
static func tools_text(o: Dictionary) -> String:
	if o.get("tools", false):
		return "Jernverktøy: ja – arbeidet går 25 %% raskere, slites %s jern om dagen" % amount_text(float(o["iron_per_day"]))
	return "Jernverktøy: nei (jern på lager gir 25 % raskere arbeid)"


## M30: «Klær: ja …» / «nei …» i «Bygda»
static func clothes_text(o: Dictionary) -> String:
	if o.get("clothes_on", false):
		return "Klær: ja – folk fryser 30 %% saktere, slites %s klær per kald dag" % amount_text(float(o["clothes_per_day"]))
	return "Klær: nei (klær på lager gjør at folk fryser 30 % saktere)"


const GOOD_NAMES := {"korn": "Korn", "mel": "Mel", "tommer": "Tømmer", "bord": "Bord", "myrmalm": "Myrmalm", "jern": "Jern", "lin": "Lin", "klaer": "Klær", "ull": "Ull", "skinn": "Skinn", "glass": "Glass", "ovn": "Vedovn", "slamaskin": "Slåmaskin", "poteter": "Poteter"}

## Kvernhus (M26), sagbruk (M27) og blesterovn (M28) i byggpanelet: kraften og farten, varen inne og det ferdige i stakken
static func mill_lines(b: Dictionary) -> Array[String]:
	var in_key: String = b.get("mill_in", "korn")
	var out_key: String = b.get("mill_out", "mel")
	var out: Array[String] = []
	if b.get("mill_water", true):
		var verb := "sager" if out_key == "bord" else "maler"
		out.append("Vannkraft: %.2f (%s med %d %% fart)%s" % [float(b["mill_power"]), verb,
			roundi(float(b["mill_speed"]) * 100.0), ", bekken er frosset" if b["mill_frozen"] else ""])
	out.append("%s inne: %d/%d" % [GOOD_NAMES.get(in_key, in_key), b["mill_in_stock"], b["mill_in_capacity"]])
	out.append("%s i stakken: %d/%d" % [GOOD_NAMES.get(out_key, out_key), b["mill_stack"], b["mill_capacity"]])
	return out


## Humøret i personpanelet (M15): godt fra 80 %, trist under 30 %, ellers nøytralt; grunnene på egen linje
static func mood_lines(p: Dictionary) -> Array[String]:
	var pct := roundi(float(p["mood"]) * 100.0)
	var word := "godt" if pct >= 80 else ("trist" if pct < 30 else "nøytralt")
	var out: Array[String] = ["Humør: %d %% (%s)" % [pct, word]]
	var reasons: Array = Array(p["mood_reasons"])
	if reasons.size() > 0:
		out.append("  " + ", ".join(reasons))
	# M16: husstanden flytter etter en periode med trist snitthumør
	if int(p.get("leave_in_days", -1)) >= 0:
		out.append("Husstanden er misfornøyd: flytter om %d dager" % p["leave_in_days"])
	return out


## M16: «†» for døde, «(flyttet)» for utflyttede
static func gone_mark(ref: Dictionary) -> String:
	if not ref["dead"]:
		return ""
	return " (flyttet)" if ref.get("moved", false) else " †"


## Setra i byggpanelet (M12): kyrne er der fra buføring til heimføring (dag 61–150 vist fra 1)
static func seter_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = ["Kyr: %d/%d (på setra dag 61–150)" % [b["cows"], b["cows_capacity"]]]
	out.append("Ost i stakken: %d/%d" % [b["cheese_stack"], b["cheese_capacity"]])
	return out


## Hesja i byggpanelet (M10): gras, tørrhet og om høyet kan tas inn (tørt og de siste tre dagene tørre)
static func rack_lines(b: Dictionary, dry_streak: int) -> Array[String]:
	var out: Array[String] = ["Gras: %d/%d" % [b["hay"], b["hay_capacity"]]]
	if b["hay"] > 0:
		out.append("Tørrhet: %d %%" % floori(float(b["dryness"]) * 100.0 + 0.5))
		out.append("Kan tas inn: %s (%d av 3 tørre dager)" % ["ja" if b["ready"] else "nei", mini(dry_streak, 3)])
	return out


## Tilstanden i byggpanelet (M11), for ferdige tømmerbygg
static func condition_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	if b["timber_cost"] <= 0:
		return out
	out.append("Tilstand: %d %% (%s)" % [floori(float(b["condition"]) * 100.0 + 0.5),
		"steinvegger" if b.get("stone_walls", false) else "grunnmur" if b["foundation"] else "uten grunnmur – råtner"])
	if b["repairing"]:
		out.append("Repareres")
	return out


## Riv valgt bygg (kommando, utføres neste tick)
var _demolish_dialog: ConfirmationDialog


func _make_demolish_dialog() -> void:
	_demolish_dialog = ConfirmationDialog.new()
	_demolish_dialog.title = "Rive?"
	_demolish_dialog.ok_button_text = "Riv"
	_demolish_dialog.cancel_button_text = "Avbryt"
	_demolish_dialog.confirmed.connect(_on_demolish)
	$UI.add_child(_demolish_dialog)


## «Riv» spør først (det er lett å bomme med musa)
func _ask_demolish() -> void:
	if settlement == null or _selected_building < 0 or settlement.get_demolish_reason(_selected_building) != "":
		return
	var b: Dictionary = settlement.get_buildings()[_selected_building]
	_demolish_dialog.dialog_text = ("Avbryte tomta til %s?" if b["state"] == "tomt" else "Rive %s?") % b["name"]
	_demolish_dialog.popup_centered()


func _on_demolish() -> void:
	if settlement == null or _selected_building < 0:
		return
	if settlement.get_demolish_reason(_selected_building) != "":
		return
	settlement.demolish(_selected_building)
	status.text = "Bygget rives."


## Én knapp per byggtype, i to kolonner (M22: 17 typer). Størrelsen vises når bygget plasseres.
## Byggelinja nederst til venstre: kategorier øverst, faste knapper (navn og kostnad) under
const BUILD_CATEGORIES := [
	["Bolig og lager", ["lager", "tommerhus", "vaningshus", "vedskjul", "kornlave", "stabbur", "kirke", "skolestue", "tingstue"]],
	["Mat og dyr", ["aker", "potetaker", "linaker", "slatteng", "hesje", "fjos", "sauefjos", "geitefjos", "grisehus", "stall", "seter", "fiskebu", "naust", "jegerbu", "kvernhus"]],
	["Råvarer", ["tommerhogst", "steinbrudd", "sagbruk", "malmgrop", "blesterovn", "smie", "vevstue", "utforskerbu", "skjerp"]],
	["Ferdsel og vern", ["bro", "flomvoll", "skredvoll", "handelsbu"]],
]
const BUILD_HELP := {
	"lager": "Lagrer tømmer, ved, korn, stein og mat.",
	"tommerhus": "Laftet hus for en husholdning (og innerster), bare av tømmer. Trenger ved om vinteren. Glass og vedovn fra kjøpmannen gjør det lysere og varmere.",
	"vaningshus": "Større, bordkledd hus med flere senger. Trenger bord fra sagbruket. Fint hus: +4 i humør, og det holder bedre på varmen.",
	"vedskjul": "Hugger ved av tømmer.",
	"kornlave": "Lager for korn, mel og høy, med lite svinn. Trenger stein.",
	"stabbur": "Lager for korn og mel på steinstolper, uten svinn. Trenger stein.",
	"aker": "Korn: såes om våren, høstes før frosten.",
	"potetaker": "Poteter: modner fortere enn korn (55 dager) og gir 20 per rute. Godt år og uår slår bare halvt inn.",
	"smie": "Smeden steller jernverktøyet, så det slites halvparten så fort. Trenger stein.",
	"skolestue": "Barn som bor innen 40 ruter i et halvt år, blir flinke med hendene når de blir voksne. Trenger bord.",
	"tingstue": "Tinget holdes inne: lovene får 15 prosentpoeng mer oppslutning. Trenger bord.",
	"linaker": "Lin: såes og høstes som korn, men gir lin til vevstua (6 per rute mot 16 korn).",
	"vevstue": "Vever 3 lin (eller ull, eller skinn) til 1 klær. Klær på lager gjør at folk fryser 30 % saktere; klærne slites om vinteren.",
	"slatteng": "Gras til høy: slås om sommeren og henges på hesjer.",
	"hesje": "Graset tørker til høy på hesja.",
	"fjos": "Kyr gir ost; trenger høy om vinteren.",
	"sauefjos": "Sauer kjøpes for korn, eter lite høy og gir ull om sommeren (til klær i vevstua).",
	"geitefjos": "Geiter kjøpes for korn, eter lite høy og gir litt ost.",
	"grisehus": "Griser kjøpes for korn og får mange smågriser; om høsten slaktes de til kjøtt.",
	"stall": "Hester kjøpes for korn og eter som ei ku. Hver hest gjør såing og skurd 10 % raskere.",
	"seter": "Sommerbeite i utmarka, mer melk.",
	"fiskebu": "Fiske ved hav, innsjø eller elv. Ferskvann fryser om vinteren.",
	"kirke": "Folk som bor innen 60 ruter, blir gladere (+8). Med bygdeloven kirkeplikt gir den +12. Trenger bord fra sagbruket.",
	"handelsbu": "Ved sjøen. Om sommeren kommer kjøpmannen fra nabolandet hit; vinduet «Handel» sier hva han skal kjøpe og selge. Trenger litt bord.",
	"naust": "Båter ved sjøen. Etter noen turer finner båtene fiskebanken utenfor kysten og får mer fisk; om vinteren kommer skreien.",
	"jegerbu": "Jakter elg og rein i utforsket skog og fjell og gir kjøtt, som ikke råtner. Viltet tar slutt der det jaktes hardt.",
	"kvernhus": "Maler 5 korn til 6 mel ved en bekk med fall (se overlegget Vannkraft). Mel råtner ikke. Står om vinteren.",
	"tommerhogst": "Feller trær i nærheten og gir tømmer.",
	"malmgrop": "Graver myrmalm i myr. En funnet myrmalmforekomst (utforskeren eller et skjerp) gir mye mer.",
	"blesterovn": "Blester 2 myrmalm til 1 jern. Jern på lager gir jernverktøy: alt arbeid går 25 % raskere, og verktøyet slites.",
	"sagbruk": "Sager 1 tømmer til 4 bord ved en bekk med fall (se overlegget Vannkraft). Bord trengs til bordkledde hus. Står om vinteren.",
	"steinbrudd": "Bryter stein der det er steingrunn.",
	"utforskerbu": "Utforskere leter etter ressurser i ukjent land. Noen forekomster ligger under jorda og gir bare spor (?).",
	"skjerp": "En grop som graves der utforskeren så spor (?). Ferdig skjerp finner skjulte forekomster innen 12 ruter.",
	"bro": "Tømmerbro over vann.",
	"flomvoll": "Steinvoll som demper flom- og stormflofaren rundt seg.",
	"skredvoll": "Steinvoll som demper faren for snøskred, jordskred og steinskred rundt seg.",
}
var _build_category := 0
var _build_tab_group := ButtonGroup.new()


static func _cost_text(t: Dictionary) -> String:
	var cost := []
	if t["cost_timber"] > 0:
		cost.append("%d tømmer" % t["cost_timber"])
	if t.get("cost_stone", 0) > 0:
		cost.append("%d stein" % t["cost_stone"])
	var planks: int = int(t.get("cost_planks", 0))   # M42: bord – våningshuset er bordkledd (én per rute)
	if t.get("fine", false):
		planks += int(t["w"]) * int(t["h"])
	if planks > 0:
		cost.append("%d bord" % planks)
	return ", ".join(cost) if not cost.is_empty() else "gratis"


## Kostnaden på byggeknappen: tømmer og stein på én linje, bord på neste (M42), så ingenting kuttes
static func _button_cost_text(t: Dictionary) -> String:
	var parts := _cost_text(t).split(", ")
	var first: Array[String] = []
	var rest: Array[String] = []
	for x in parts:
		(rest if x.ends_with(" bord") else first).append(x)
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
	hint.text = "  Høyreklikk avbryter plassering"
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
			size += " (kan endres)"
		b.tooltip_text = "%s – %s\n%s\nKostnad: %s" % [t["name"], size, BUILD_HELP.get(t["id"], ""), _cost_text(t)]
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
		parts.append("våren %d dager sein" % delay)
	var fs: int = y["frost_shift"]
	if fs < 0:
		parts.append("frost %d dager tidlig" % -fs)
	elif fs > 0:
		parts.append("frost %d dager sein" % fs)
	if not is_equal_approx(float(y["yield"]), 1.0):
		parts.append("avling %d %%" % roundi(float(y["yield"]) * 100.0))
	return "Året: %s%s" % [y["kind"], "" if parts.is_empty() else " (" + ", ".join(parts) + ")"]


## M19: «Verner mot flom innen 6 ruter» for voller, «Vernet av flomvoll» for bygg i vernet område
## Hva en byggetomt venter på, med råd (bitsettet fra Settlement::site_wait)
static func site_wait_lines(w: int) -> Array[String]:
	var out: Array[String] = []
	if w == 0:
		return out
	if w & 1:
		out.append("Venter på: veien hit (ingen kommer fram – bygg bro eller flytt tomta)")
	if w & 8:
		out.append("Venter på: stein – bygg et steinbrudd og sett folk der")
	elif w & 4:
		out.append("Venter på: stein – ingen på lager (sett folk på steinbruddet, og ha plass til stein på et lager)")
	if w & 2:
		out.append("Venter på: tømmer – ingen på lager (sett folk på tømmerhogsten)")
	if w & 512:
		out.append("Venter på: bord – bygg et sagbruk ved en bekk med fall og sett folk der")
	elif w & 256:
		out.append("Venter på: bord – ingen på lager (sett folk på sagbruket, og ha tømmer på lager)")
	if w & 16:
		out.append("Venter på: at varene bæres hit")
	if w & 32:
		out.append("Venter på: rydding av trær på tomta")
	if w & 128:
		out.append("Venter på: byggearbeid")
	if w & 64:
		out.append("Ingen ledige folk: alle har arbeidsplass, så tomta får bare hjelp når arbeidsplassene er tomme for arbeid")
	return out


static func guard_lines(b: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var g: String = b.get("guard", "")
	if g != "":
		out.append("Verner mot %s innen %d ruter" % ["flom" if g == "flom" else "skred", b["guard_reach"]])
	if b.get("guarded_flood", false):
		out.append("Vernet av flomvoll")
	if b.get("guarded_avalanche", false):
		out.append("Vernet av skredvoll")
	return out


## M17: «Flomfare 60 %, rasfare 30 %» for fare over 5 %, ellers ""
static func hazard_text(hz: Dictionary) -> String:
	var parts: Array[String] = []
	if float(hz.get("flood", 0.0)) > 0.05:
		parts.append("flomfare %d %%" % roundi(float(hz["flood"]) * 100.0))
	if float(hz.get("avalanche", 0.0)) > 0.05:
		parts.append("rasfare %d %%" % roundi(float(hz["avalanche"]) * 100.0))
	for pair in [["surge", "stormflofare"], ["slide", "jordskredfare"], ["rock", "steinskredfare"]]:   # M36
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
		return "Planlegg %s %d×%d: velg til høyre og trykk Bygg (Enter). Esc forkaster." % [
			t["name"], _plan_size.x, _plan_size.y]
	if _marking:
		sz = _mark_rect().size
	var c: Dictionary = settlement.get_build_cost(_placing, sz.x, sz.y, plan_options())
	var parts: Array[String] = ["%d tømmer" % c["timber"]]
	if c["stone"] > 0:
		parts.append("%d stein" % c["stone"])
	if int(c.get("planks", 0)) > 0:   # M42
		parts.append("%d bord" % c["planks"])
	var drag := int(t["min_w"]) != int(t["max_w"]) or int(t["min_h"]) != int(t["max_h"])
	var how := "dra for å merke" if drag else "klikk for å merke"
	if wall_mode():   # v0.68
		how = "dra vegger rundt tomta (Shift: rektangel, høyreklikk angrer en vegg) eller klikk for å merke"
		if _marking and not _rect_mark:
			return "Vegg: %d ruter. Slipp for å sette den opp." % wall_length(_wall_from, _wall_to)
		if not walls.is_empty() and reason == "":
			return "%s: %d %s – lukk tomta med flere vegger. Høyreklikk angrer siste vegg." % [
				t["name"], walls.size(), "vegg" if walls.size() == 1 else "vegger"]
	var text := "%s %d×%d: %s – %s tomta, R snur" % [t["name"], sz.x, sz.y, ", ".join(parts), how]
	var hz := hazard_text(settlement.get_hazard(_preview_tile.x, _preview_tile.y, sz.x, sz.y))   # M17
	if hz != "":
		text += ". " + hz
	if reason == "":
		return text + ". Esc avbryter."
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
const PLAN_OPTIONS := [
	[OPT_FOUNDATION, "Grunnmur", "Bygget står på stein: holder dobbelt så lenge, og flom gjør halv skade."],
	[OPT_STONE, "Steinvegger", "Vegger av stein i stedet for tømmer: lite tømmer, mye stein og mer arbeid. Grunnmur følger med, og bygget holder tre ganger så lenge."],
	[OPT_FLOORS, "To etasjer", "Dobbelt så mange senger eller dobbel lagerplass (høyloft i fjøset), for 1,7 × materialer og 1,8 × arbeid. Et hus bruker mer ved."],
	[OPT_PLANKS, "Bordkledning", "Bord fra sagbruket utenpå tømmerveggene: huset holder 1,5 × så lenge og bruker 30 % mindre ved. Ikke for steinhus."],
	[OPT_MANURE, "Møkkakjeller", "Kyrne gir møkk om vinteren. Om våren bærer åkerfolket den ut, og gjødslet åker og slåtteng gir 30 % mer."],
	[OPT_MANURE_PIT, "Gjødselkum", "Dobbelt så mye plass til møkk i kjelleren (6 stein)."],
	[OPT_CELLAR, "Jordkjeller", "Et lite matlager i huset (40): kornet råtner halvparten så fort, og familien spiser hjemme. Koster stein og arbeid."],
	[OPT_GALLERY, "Svalgang", "Svalgang langs huset: +2 i humør for dem som bor der. Koster bord."],
	[OPT_FIREPLACE, "Peis", "Peis av stein i stua: halv røykstraff så lenge huset ikke har vedovn (6 stein)."],
	[OPT_LOFT, "Kove", "Et lite loftsrom: to senger til (4 tømmer)."],
	[OPT_PRIVY, "Utedo", "+1 i humør for dem som bor der (2 tømmer)."],
	[OPT_ROOF, "Bytt tak", ""],
	[OPT_FENCE, "Steingjerde", "Gjerde av stein rundt (stein etter omkretsen): 10 % mer avling, og kyrne beiter ikke enga."],
	[OPT_DRAIN, "Grøfting", "Myr og leire får bedre jord (+25 % fruktbarhet), og regnflom tar ikke avlingen. Mye arbeid."],
	[OPT_CLEAR, "Steinrydding", "Steinen ryddes bort: den havner på lager (én stein per fire ruter), og avlingen blir 5 % større."],
	[OPT_GRAIN_RACK, "Kornhesje", "Kornet tørker på hesjer: kornet i åkerstakken råtner bare 30 % så fort."],
	[OPT_HAYLOFT, "Høyloft", "Gras fra slåtten kan bæres rett inn og blir høy (80 % av det som henger på en hesje), også om vinteren."],
	[OPT_BRIDGE, "Låvebro", "Kjørebro opp til låven: med hest i bygda bærer folk dobbelt så mye inn hit."],
	[OPT_CALVING, "Kalvingsbinge", "30 % flere kalver og lam, og halvparten så mange dyr dør av sult (4 tømmer)."],
	[OPT_THRESHING, "Treskelåve", "Om vinteren treskes kornet inne: 0,2 % mer korn per dag (6 tømmer)."],
	[OPT_DRYING, "Tørkeloft", "Kornet kan skjæres når det er 90 % modent og tørke inne, så frosten tar mindre (8 tømmer)."],
	[OPT_UPGRADE, "Oppgradering", ""],
	[OPT_DECOR, "Pynt og rosemaling", "+1 i humør for husstander innen 12 ruter (høyst +3 i alt). Koster bord og arbeid."],
	[OPT_QUICK, "Rask byggemåte", "Halv arbeidstid, men bygget holder bare halvparten så lenge."],
]
## M45: oppgraderingene (navnet står i byggtypen)
const UPGRADE_TIPS := {
	"Ysteri": "30 % mer ost av melka.",
	"Loftsbod": "50 % mer plass i stabburet.",
	"Tak over": "Tak over lagerplassen: kornet råtner 40 % saktere.",
	"Sagkrakk": "Én ved mer per tømmer.",
	"Vevstol nr. 2": "Vevstua vever dobbelt så fort.",
	"Dobbel kvern": "Kvernhuset maler 60 % raskere.",
	"Oppgangssag": "Dobbelt så mange bord per stokk.",
	"To båter": "Dobbelt så mange arbeidsplasser i naustet.",
	"Tårn og klokke": "Kirka når 50 % lenger, og gir +1 i humør til.",
}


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
		status.text = placement_status(reason if reason != "" else "kan ikke stå her")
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
	status.text = ("Byggetomta er lagt ut. " if ok else "Plassen er ikke ledig lenger. ") + placement_status()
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
			c.text = "Spontak" if turf else "Torvtak"
			tip = ("Spon i stedet for torv: varer 25 % lenger, men huset bruker 10 % mer ved. Koster litt tømmer." if turf
				else "Torv i stedet for spon: lunt (10 % mindre ved), men varer bare 80 % så lenge. Torvskjæring er arbeid.")
		elif bit == OPT_UPGRADE:
			c.text = String(t.get("upgrade", "Oppgradering"))
			tip = UPGRADE_TIPS.get(c.text, "")
		c.tooltip_text = tip if (allowed & bit) != 0 else "Ikke for %s." % String(t["name"]).to_lower()
	plan_title.text = "Planlegg %s" % t["name"]
	if _plan_extends >= 0:   # v0.69
		plan_title.text = "Bygg på %s" % String(t["name"]).to_lower()
	plan_text.text = "\n".join(plan_lines())


func plan_lines() -> Array[String]:
	var t: Dictionary = _types[_placing]
	var c: Dictionary = settlement.get_build_cost(_placing, _plan_size.x, _plan_size.y, plan_options(), _plan_mask)
	var lines: Array[String] = ["%s %d×%d" % [t["name"], _plan_size.x, _plan_size.y]]
	if not _plan_mask.is_empty():   # v0.68: tomt med vegger
		lines[0] += " (%d ruter, %s)" % [int(c.get("area", 0)), shape_name(_plan_size, _plan_mask)]
	if _plan_extends >= 0:   # v0.69
		var eb: Dictionary = settlement.get_buildings()[_plan_extends]
		lines.insert(0, "Påbygg til %s (%d×%d nå). Bygges med samme valg; blir en del av bygget når det er ferdig." % [
			eb["name"], eb["w"], eb["h"]])
	var cost: Array[String] = []
	if int(c["timber"]) > 0:
		cost.append("%d tømmer" % c["timber"])
	if int(c["stone"]) > 0:
		cost.append("%d stein" % c["stone"])
	if int(c.get("planks", 0)) > 0:
		cost.append("%d bord" % c["planks"])
	lines.append("Koster: %s" % (", ".join(cost) if not cost.is_empty() else "ingenting"))
	if int(c["work"]) > 0:
		lines.append("Arbeid: %d" % c["work"])
	lines.append("")
	var gives: Array[String] = []
	if int(c["beds"]) > 0:
		gives.append("%d senger" % c["beds"])
	if int(c["store"]) > 0:
		gives.append("lagerplass %d" % c["store"])
	if int(c["cows_capacity"]) > 0:
		gives.append("plass til %d %s" % [c["cows_capacity"], String(ANIMAL_MANY.get(t.get("animal", "ku"), "Kyr")).to_lower()])   # M31, M35
	if int(c["hay_capacity"]) > 0:
		gives.append("høyloft %d" % c["hay_capacity"])
	if int(c["slots"]) > 0:
		gives.append("%d arbeidsplasser" % c["slots"])
	if not gives.is_empty():
		lines.append(("Gir i tillegg: " if _plan_extends >= 0 else "Gir: ") + ", ".join(gives))
	if float(c["life_years"]) > 0.0:
		lines.append("Holder: om lag %d år uten vedlikehold" % roundi(float(c["life_years"])))
	if float(c["burn"]) > 0.0 and absf(float(c["burn"]) - 1.0) > 0.01:
		lines.append("Ved: %s × så mye som ett hus i én etasje" % String.num(float(c["burn"]), 2).replace(".", ","))
	if int(c["manure_capacity"]) > 0:
		lines.append("Møkkakjeller: opptil %d møkk om vinteren, gjødsel som gir åker og slåtteng %d %% mer" % [
			c["manure_capacity"], roundi(float(c["manure_bonus"]) * 100.0)])
	var hz := hazard_text(settlement.get_hazard(_plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y))
	if hz != "":
		lines.append(hz)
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
		return "rektangel"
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
		return "L-form" if flush else "T-form"
	return "fri form"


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
	_refresh_animals()
	if build_bar.visible:
		refresh_build_availability()   # v0.72: et ferdig sagbruk eller steinbrudd låser opp bygg
	resources.text = resources_text()
	_fit_resources()
	if overview_panel.visible:
		$UI/Overview/VBox/Inset/Text.text = overview_text()
	_collect_events()
	warnings.text = warnings_text()
	warnings.modulate = COLOR_WARN if warnings.text != "" else Color.WHITE
	if _selected_building >= 0:
		_update_building_panel()
	if settlement.is_game_over() and not _game_over_shown:
		show_game_over()


## Hendelser fra simuleringen legges i varsellinja i EVENT_SECONDS sekunder
## Alle hendelser unntatt nye årstider går også i hendelsesloggen, med dato.
func _collect_events() -> void:
	var cal := settlement.get_calendar()
	var season: String = cal["season"]
	var date := "År %d, %s dag %d" % [cal["year"] + 1, season, cal["season_day"] + 1]
	var got := false
	for e in settlement.take_events():
		_events.append({"text": e["text"], "left": EVENT_SECONDS})
		if sound != null:   # M41
			sound.on_event(int(e.get("kind", -1)))
		if int(e.get("kind", -1)) != 3:   # EventKind::NewSeason
			event_log.append({"date": date, "text": e["text"]})
			got = true
	while _events.size() > 4:
		_events.pop_front()
	while event_log.size() > LOG_MAX:
		event_log.pop_front()
	if got and log_panel != null and log_panel.visible:
		_log_text.text = log_text()


## «Bygda har mistet 34: 20 av kulde, …» og hendelsene, nyeste først
func log_text() -> String:
	if settlement == null:
		return ""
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
		lines.append("Ingen har dødd eller flyttet ennå.")
	else:
		var parts: Array[String] = []
		for c in ["kulde", "sult", "sult og kulde", "alderdom", "snøskred", "flyttet"]:
			if causes.has(c):
				parts.append(("%d flyttet" if c == "flyttet" else "%d av " + c) % causes[c])
		lines.append("Borte fra bygda: %d (%s)" % [gone, ", ".join(parts)])
	lines.append("")
	if event_log.is_empty():
		lines.append("Ingen hendelser ennå.")
	for k in range(event_log.size() - 1, -1, -1):
		lines.append("%s – %s" % [event_log[k]["date"], event_log[k]["text"]])
	return "\n".join(lines)


func show_log(on: bool) -> void:
	if log_panel == null:
		return
	log_panel.visible = on and settlement != null
	if log_panel.visible:
		_side_opened(log_panel)
		_log_text.text = log_text()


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
	title.text = "Hendelser (siden bygda ble åpnet)"
	box.add_child(title)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	_log_text = Label.new()
	_log_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_log_text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_log_text)
	var close := Button.new()
	close.text = "Lukk"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_log(false))
	box.add_child(close)
	$UI.add_child(log_panel)
	var open := Button.new()
	open.name = "LogButton"
	open.text = "Hendelser"
	open.tooltip_text = "Hendelser siden bygda ble åpnet (H)"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_log(not log_panel.visible))
	windows_row.add_child(open)


const PRIORITY_NAMES := ["Av", "Lav", "Vanlig", "Høy"]

## Livshistorie: omtrentlig vekt per enhet (kg), for «tonn båret»
const GOOD_KG := {"tommer": 150, "ved": 20, "korn": 25, "stein": 60, "hoy": 30, "ost": 5, "gras": 25, "fisk": 4,
	"mel": 25, "bord": 15, "myrmalm": 40, "jern": 10, "kjott": 10, "lin": 8, "klaer": 3, "ull": 5, "skinn": 5, "poteter": 25}
const GOOD_TITLES := {"tommer": "stokker tømmer", "ved": "favner ved", "korn": "sekker korn", "stein": "stein",
	"hoy": "bører høy", "ost": "oster", "gras": "bører gras", "fisk": "fisk", "mel": "sekker mel", "bord": "bord",
	"myrmalm": "kurver myrmalm", "jern": "jern", "kjott": "kjøtt", "lin": "lin", "klaer": "klær", "ull": "ull", "skinn": "skinn", "poteter": "sekker poteter"}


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
	close.text = "Lukk"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): life_panel.visible = false)
	box.add_child(close)
	$UI.add_child(life_panel)
	_dock_left(life_panel)
	UiDrag.make_draggable(life_panel)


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
	_life_title.text = "Livshistorie – %s" % p["name"]
	var label := Label.new()
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	label.text = life_text(settlement.get_life(id), float(valley.get_info()["tile_m"]))
	_life_box.add_child(label)


## Teksten i livshistorien: arbeid, båret (med omtrentlig vekt), bygging, strekning og hendelser
static func life_text(life: Dictionary, tile_m: float) -> String:
	var out: Array[String] = []
	var work: Array = life.get("work", [])
	out.append("Arbeid:")
	if work.is_empty():
		out.append("  ingenting ennå")
	for w in work:
		out.append("  %s: %d" % [w["text"], w["n"]])
	var hours := float(life.get("build_hours", 0.0))
	if hours >= 1.0:
		out.append("  Byggearbeid: %d timer" % roundi(hours))
	out.append("  Gått: %.1f km" % (float(life.get("walked_tiles", 0.0)) * tile_m / 1000.0))
	var carried: Dictionary = life.get("carried", {})
	if not carried.is_empty():
		out.append("")
		out.append("Båret:")
		var kg := 0.0
		for key in carried:
			out.append("  %d %s" % [carried[key], GOOD_TITLES.get(key, key)])
			kg += float(carried[key]) * float(GOOD_KG.get(key, 10))
		out.append("  I alt omtrent %s" % ("%.1f tonn" % (kg / 1000.0) if kg >= 1000.0 else "%d kg" % roundi(kg)))
	out.append("")
	out.append("Hendelser:")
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
	_life_title.text = "De gravlagte (%d)" % graves.size()
	for i in range(graves.size() - 1, -1, -1):
		var g: Dictionary = graves[i]
		var btn := Button.new()
		btn.text = "† %s, %d år, %s" % [g["name"], g["age"], g["cause"]]
		btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
		btn.focus_mode = Control.FOCUS_NONE
		var pid: int = g["id"]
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
	title.text = "Prioriteter for fellesarbeid"
	box.add_child(title)
	var help := Label.new()
	help.text = "Høy: også folk med fast arbeid hjelper til. Av: gjøres ikke."
	help.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	help.add_theme_font_size_override("font_size", 13)
	box.add_child(help)
	_priority_grid = GridContainer.new()
	_priority_grid.columns = 5
	box.add_child(_priority_grid)
	var close := Button.new()
	close.text = "Lukk"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_priorities(false))
	box.add_child(close)
	$UI.add_child(priority_panel)
	var open := Button.new()
	open.name = "PriorityButton"
	open.text = "Prioriteter"
	open.tooltip_text = "Hva fellesarbeidet skal prioritere (P)"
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
	title.text = "Handel med nabolandet"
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
	close.text = "Lukk"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_trade(false))
	box.add_child(close)
	$UI.add_child(trade_panel)
	var open := Button.new()
	open.name = "TradeButton"
	open.text = "Handel"
	open.tooltip_text = "Handel med nabolandet: hva kjøpmannen skal kjøpe og selge"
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
	title.text = "Tinget og bygdeloven"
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
	_ting_text = Label.new()
	_ting_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_ting_text.custom_minimum_size = Vector2(480, 0)
	box.add_child(_ting_text)
	var close := Button.new()
	close.text = "Lukk"
	close.focus_mode = Control.FOCUS_NONE
	close.pressed.connect(func(): show_ting(false))
	box.add_child(close)
	$UI.add_child(ting_panel)
	var open := Button.new()
	open.name = "TingButton"
	open.text = "Tinget"
	open.tooltip_text = "Bygdeloven, klassene og tinget"
	open.focus_mode = Control.FOCUS_NONE
	open.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	open.pressed.connect(func(): show_ting(not ting_panel.visible))
	windows_row2.add_child(open)


## M40: teksten i tingvinduet
static func ting_text(pol: Dictionary, today: int) -> String:
	var k := int(pol.get("policy", 0))
	var lines: Array[String] = [POLICY_HELP[k]]
	lines.append("")
	lines.append("Bønder (eget hus): %d personer i %d husstander" % [int(pol["farmers"]), int(pol["farmer_households"])])
	lines.append("Husmenn (innerst eller uten hus): %d personer i %d husstander" % [int(pol["cottars"]), int(pol["cottar_households"])])
	lines.append("Kirke: %s" % ("ja – gir humør til dem som bor innen 60 ruter" if pol["church"] else "nei"))
	if k != 0:
		var ting := int(pol["ting_day"])
		lines.append("")
		lines.append("Tinget holdes dag %d (om %d dager). Nå ville %d %% av husstandene stemt for loven; under 50 %% oppheves den." % [
			ting + 1, posmod(ting - today, 365), int(pol["support"])])
		lines.append("En husstand stemmer for om den tjener på loven, eller om den er fornøyd (humør minst 70).")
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
		lines.append("Bygg en handelsbu ved sjøen, så kommer kjøpmannen om sommeren (dag 90–300).")
	else:
		var next := int(t["next_day"])
		lines.append("Kjøpmannen kommer dag %d (om %d dager) og handler inntil %d varer hver vei." % [
			next + 1, posmod(next - today, 365), int(t["capacity"])])
	lines.append("Forhold til nabolandet: %d av 100 – penger: %.1f daler – besøk: %d" % [
		roundi(float(t["relation"])), float(t["credit"]), int(t["visits"])])
	lines.append("Selg: alt over nivået. Kjøp: opp til nivået, så langt pengene rekker. Glass, ovn og slåmaskin lages ikke i bygda.")
	return "\n".join(lines)


## M42: «Hester bestilt: …»
static func horse_order_text(t: Dictionary) -> String:
	var s := "Hester bestilt: %d (%.0f daler stykket, kommer med kjøpmannen)" % [int(t.get("horse_order", 0)), float(t.get("horse_price", 0.0))]
	if not t.get("has_stall", false):
		s += " – bygg en stall først"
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
		for h in ["Vare", "Lager", "", "", "", "Nivå", "Pris (selg / kjøp)"]:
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
func warnings_text() -> String:
	if settlement == null:
		return ""
	var hungry := 0
	var cold := 0
	for n in settlement.get_needs():
		hungry += 1 if n & 1 else 0
		cold += 1 if n & 2 else 0
	var parts: Array[String] = []
	var cal := settlement.get_calendar()   # M21: folk uten hus fryser i hjel om vinteren
	if int(cal["day"]) >= 150:
		var homeless: int = settlement.get_overview()["homeless"]
		if homeless > 0:
			parts.append("%d uten hus – bygg tømmerhus før vinteren" % homeless if int(cal["day"]) < 210
				else "%d uten hus fryser" % homeless)
	if hungry > 0 or cold > 0:
		var who: Array[String] = []
		if hungry > 0:
			who.append("%d sulter" % hungry)
		if cold > 0:
			who.append("%d fryser" % cold)
		parts.append(", ".join(who))
	for e in _events:
		parts.append(e["text"])
	return "   ·   ".join(parts)


func show_game_over() -> void:
	_game_over_shown = true
	game_over_panel.visible = true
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
	demolish_button.text = "Avbryt tomta" if b["state"] == "tomt" else "Riv"
	var can_buy: bool = b["state"] == "ferdig" and b["cows_capacity"] > 0 and not b.get("seter", false)   # M21
	var animal: String = b.get("animal", "ku")   # M31, M35: fjøset kjøper sin dyreart
	buy_cow_button.visible = can_buy
	graves_button.visible = b.get("graveyard", false) and b.get("graves", []).size() > 0   # livshistorie
	if can_buy:
		var why := settlement.get_buy_cow_reason(_selected_building)
		buy_cow_button.disabled = why != ""
		buy_cow_button.tooltip_text = why
		buy_cow_button.text = "Kjøp %s (%d korn)%s" % [ANIMAL_ONE.get(animal, "ku"), int(_animal_prices.get(animal, _cow_price)),
			"" if why == "" else " – " + why.to_lower()]
	var lines: Array[String] = [b["name"], "Status: %s%s" % ["byggetomt" if b["state"] == "tomt" else "ferdig",
		" (%d×%d)" % [b["w"], b["h"]]]]
	var chosen := option_names(int(b.get("options", 0)) & ~OPT_FOUNDATION)   # M25: grunnmur står i tilstanden
	if chosen != "":
		lines.append("Bygd med: " + chosen)
	if b["state"] == "ferdig":
		lines.append_array(condition_lines(b))
	if b.get("manure_cellar", false):
		lines.append("Møkk i kjelleren: %d/%d" % [b["manure"], b["manure_capacity"]])
	if int(b.get("manure_need", 0)) > 0 and b["state"] == "ferdig":
		lines.append("Gjødslet i år: %d/%d møkk" % [b["fertilized"], b["manure_need"]])
	var hz := hazard_text(settlement.get_hazard(b["x"], b["y"], b["w"], b["h"]))   # M17
	if hz != "":
		lines.append(hz)
	lines.append_array(guard_lines(b))   # M19
	if b["timber_cost"] > 0:
		lines.append("Tømmer: %d/%d" % [b["timber_delivered"], b["timber_cost"]])
	if b["stone_cost"] > 0:
		lines.append("Stein: %d/%d" % [b["stone_delivered"], b["stone_cost"]])
	if int(b.get("planks_cost", 0)) > 0 and b["state"] == "tomt":   # M27
		lines.append("Bord: %d/%d" % [b["planks_delivered"], b["planks_cost"]])
	if b.get("fishery", false) and b["state"] == "ferdig":
		lines.append_array(fishery_lines(b, settlement.get_overview() if b.get("boat", false) else {}))
	if b.get("mill", false) and b["state"] == "ferdig":   # M26
		lines.append_array(mill_lines(b))
	if b.get("trade", false) and b["state"] == "ferdig":   # M39
		lines.append(trade_head_text(settlement.get_trade(), int(settlement.get_calendar()["day"])))
	if b.get("graveyard", false):   # M23
		lines.append_array(graveyard_lines(b))
	if b["quarry"]:
		var ore: bool = b.get("quarry_good", "stein") == "myrmalm"   # M28: malmgrop
		lines.append("%s: %d %%" % ["Malmrikhet" if ore else "Steinrikhet", roundi(b["quarry_richness"] * 100.0)])
		lines.append("%s i stakken: %d/%d" % ["Myrmalm" if ore else "Stein", b["stone_stack"], b["quarry_capacity"]])
	if b["work_total"] > 0:
		lines.append("Arbeid: %d/%d" % [b["work_done"], b["work_total"]])
	if b["unreachable"]:
		lines.append("Kan ikke nås")
	lines.append_array(site_wait_lines(int(b.get("wait", 0))))
	if b["capacity"] > 0:
		var st: Dictionary = b["stock"]
		lines.append("Lager: tømmer %d, ved %d, korn %d, stein %d, høy %d, ost %d, fisk %d" % [st["tommer"], st["ved"],
			st["korn"], st["stein"], st["hoy"], st["ost"], st["fisk"]])
		lines.append("Plass: %d/%d brukt" % [b["used"], b["capacity"]])
		var acc: PackedStringArray = b["accepts"]
		if not acc.is_empty():
			lines.append("Tar imot: %s" % ", ".join(acc))
		var f: float = b["spoil_factor"]
		lines.append("Svinn på korn: %s" % ("ingen" if f <= 0.0 else "lite" if f < 1.0 else "vanlig"))
	if b.get("seter", false):
		lines.append_array(seter_lines(b))
	elif b["cows_capacity"] > 0:
		var animal_b: String = b.get("animal", "ku")   # M31, M35
		lines.append("%s: %d/%d" % [ANIMAL_MANY.get(animal_b, "Kyr"), b["cows"], b["cows_capacity"]])
		if b["state"] == "ferdig":
			lines.append("Høy: %d/%d" % [b["hay"], b["hay_capacity"]])
			if int(b["cheese_capacity"]) > 0:
				lines.append("%s i stakken: %d/%d" % ["Ull" if animal_b == "sau" else "Ost", b["cheese_stack"], b["cheese_capacity"]])
			if ANIMAL_NOTE.has(animal_b):
				lines.append(ANIMAL_NOTE[animal_b])
			if b["hungry_days"] > 0:
				lines.append("Sulter: %d dager" % b["hungry_days"])
	if b["hay_rack"]:
		lines.append_array(rack_lines(b, int(settlement.get_weather()["dry_streak"])))
	if b.has("field") and b["meadow"]:
		lines.append_array(meadow_lines(b, int(settlement.get_calendar()["day"])))
	elif b.has("field"):
		var f: Array = Array(b["field"])
		lines.append("Frostfri: dag %d–%d%s" % [b["sow_start"] + 1, b["frost_day"], "  (såtid)" if b["sow_ok"] else ""])
		lines.append("Brakk %d, sådd %d, moden %d" % [f.count(0), f.count(1), f.count(2)])
		lines.append("%s: %d/%d" % ["Linstakk" if b.get("field_crop", "") == "lin" else "Kornstakk", b["grain_stack"], b["stack_capacity"]])
	if b["timber_capacity"] > 0 and b["state"] == "ferdig":
		lines.append("Tømmer inn: %d/%d" % [b["timber_in"], b["timber_capacity"]])
	if b["firewood_capacity"] > 0 and b["state"] == "ferdig":
		lines.append("Ved: %d/%d" % [b["firewood"], b["firewood_capacity"]])
		if b["type"] in ["tommerhus", "vaningshus"] and b["household"] >= 0:
			lines.append("Oppvarmet: %s" % ("ja" if b["heated"] else "nei"))
		if int(b.get("glass_need", 0)) > 0:   # M42
			lines.append_array(home_lines(b))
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
			lines.append("%s: husholdning %d (%s)" % ["Bor her" if k == 0 else "Innerst", hhs[k], ", ".join(names)])
		if b["beds"] > 0:
			lines.append("Senger: %d/%d brukt" % [b["beds"] - b["beds_free"], b["beds"]])
	if b["slots"] > 0:
		var names: Array[String] = []
		for w in b["workers"]:
			names.append(w["name"])
		lines.append("Arbeidere: %s" % (", ".join(names) if not names.is_empty() else "ingen"))
	building_title.text = lines[0]
	building_text.text = "\n".join(lines.slice(1))
	workers_row.visible = b["slots"] > 0
	$UI/Building/VBox/Actions/WorkersLabel.visible = workers_row.visible
	$UI/Building/VBox/Actions/Workers/Count.text = "%d i arbeid, %d ønsket (av %d)" % [b["workers"].size(),
		b["workers_wanted"], b["slots"]]


## M23: gravplassen – hvor mange graver som er brukt, og de gravlagte (nyeste først, høyst 10)
static func graveyard_lines(b: Dictionary) -> Array[String]:
	var graves: Array = b.get("graves", [])
	var out: Array[String] = ["Graver: %d/%d" % [graves.size(), b.get("graves_capacity", 0)]]
	var shown := 0
	for i in range(graves.size() - 1, -1, -1):
		var g: Dictionary = graves[i]
		out.append("  † %s, %d år, %s" % [g["name"], g["age"], g["cause"]])
		shown += 1
		if shown == 10 and i > 0:
			out.append("  … og %d til" % i)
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


## Felte trær: oppdater objektbildet og teksturen
func _apply_object_changes() -> void:
	var changes := settlement.take_object_changes()
	if changes.is_empty() or _object_image == null:
		return
	var w := _object_image.get_width()
	for i in changes:
		_object_image.set_pixel(i % w, i / w, Color(0, 0, 0))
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


func _update_settlers() -> void:
	var mm := settlers.multimesh
	var pos := settlement.get_positions()
	var sexes := settlement.get_sexes()
	var ages := settlement.get_ages()
	var needs := settlement.get_needs()
	var states := settlement.get_states()
	if mm.instance_count != pos.size():  # M6: nyfødte
		mm.instance_count = pos.size()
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
		if states[i] == 2:   # går
			frame = 1 + int(_walked[i] / STRIDE) % 4
		elif states[i] == 3:   # arbeider: veksler mellom arbeidsstilling og oppreist
			frame = 5 if fmod(_anim_time + i * 0.37, 1.2) < 0.7 else 0
		var age: float = ages[i]
		var row := sexes[i]
		if age < CHILD_AGE:
			row += 2
		elif age > ELDER_AGE:
			row += 4
		var k := 0.6 + 0.4 * minf(age, CHILD_AGE) / CHILD_AGE  # barn er mindre
		mm.set_instance_transform_2d(i, Transform2D(Vector2(k, 0), Vector2(0, k), draw_pos[i]))
		mm.set_instance_custom_data(i, Color(_dir[i] * 6 + frame, row, 1.0 if i == selected else 0.0, 0.0))


func _update_clock() -> void:
	if settlement == null:
		return
	var cal := settlement.get_calendar()
	var fart := "pause" if speed == 0 else "%d×" % speed
	var season: String = cal["season"]
	var yk: String = settlement.get_year()["kind"]   # M18: «, uår» / «, godt år»
	var wx := settlement.get_weather()
	clock.text = "%s, dag %d – år %d%s   (%s)   %s" % [season.capitalize(), cal["season_day"] + 1, cal["year"] + 1,
		"" if yk == "vanlig år" else ", " + yk, fart, weather_text(wx)]
	_update_snow(float(wx.get("snow_cm", 0.0)))
	if animals_layer != null:
		animals_layer.speed = speed


## v0.56: snødekket i bakkeshaderen (høyden ved opphavet er grunnlaget for mer snø i høyden)
func _update_snow(cm: float) -> void:
	var m := terrain.material as ShaderMaterial
	if m == null:
		return
	if not m.get_meta("snow_base_set", false):
		var o := settlement.get_origin()
		m.set_shader_parameter("snow_base_h", valley.get_value("height_m", o.x, o.y))
		m.set_meta("snow_base_set", true)
	m.set_shader_parameter("snow_cm", cm)


## «Regn   Varsel: 40 %, 35 %, 30 %» eller «Tørt (3 dager)   Varsel: …» (M10)
static func weather_text(wx: Dictionary) -> String:
	var w: String = wx["weather"]
	var now := w.capitalize()
	if w == "tørt":
		now += " (%d %s)" % [wx["dry_streak"], "dag" if wx["dry_streak"] == 1 else "dager"]
	var pct: Array[String] = []
	for c in wx["rain_chance"]:
		pct.append("%d %%" % roundi(float(c) * 100.0))
	now += ", %+.0f °C" % float(wx.get("temperature", 0.0))   # v0.56
	var snow := float(wx.get("snow_cm", 0.0))
	if snow >= 1.0:
		now += ", snø %d cm" % roundi(snow)
	return "%s   Varsel: %s" % [now, ", ".join(pct)]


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
	var text := "%s\n%s, %d år%s\nEgenskaper: %s\nGener: %s\nHusholdning %d (%s)\n" % [
		p["name"], p["sex"], p["age"], ", gravid" if p["pregnant"] else "",
		", ".join(p["traits"]) if p["traits"].size() > 0 else "ingen", genes_text(p), p["household"], p.get("class", "")]
	if p["moved"]:
		text += "Flyttet fra bygda"
	elif p["dead"]:
		text += "Død av %s" % p["death_cause"]
	else:
		text += "Sult:  %s\nVarme: %s\nHelse: %s\nArbeid: %s\nGjør: %s%s" % [
			_bar(p["hunger"]), _bar(p["warmth"]), _bar(p["health"]), p["job"], p["task"],
			"  → (%d, %d)" % [t.x, t.y] if p["state"] != "ledig" else ""]
		text += "\n" + "\n".join(mood_lines(p))
	var first := text.find("\n")
	person_title.text = text.substr(0, first)
	person_text.text = text.substr(first + 1)


func _rebuild_family_buttons() -> void:
	for c in family_box.get_children():
		c.queue_free()
	if settlement == null or selected < 0:
		return
	var p := settlement.get_person(selected)
	var relations := [["Partner", p["partner"]], ["Far", p["father"]], ["Mor", p["mother"]]]
	for c in p["children"]:
		relations.append(["Barn", c])
	for c in p["siblings"]:
		relations.append(["Søsken", c])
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
	OverlayStyle.fill_legend(legend, o, names)
	if o[1] == "":
		overlay.visible = false
		return
	overlay.texture = ImageTexture.create_from_image(valley.get_layer_preview(o[1], o[2], o[3]))
	var m := OverlayStyle.material(o, names)
	if o[1] in RESOURCE_LAYERS:
		_add_explored_mask(m)
	overlay.material = m
	overlay.visible = true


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
		dep_text += "\n  %s (rikhet %.0f %%)" % [d["type"], d["richness"] * 100.0]
	for d in deposit_hints():   # M33
		dep_text += "\n  spor av %s (grav et skjerp)" % String(d["type"]).to_lower()
	info.text = "Kontinentrute (%d, %d), %s\n%d × %d ruter à %.0f m\nKjente forekomster:%s" % [
		i["cx"], i["cy"], i["region"], i["width"], i["height"], i["tile_m"],
		dep_text if dep_text != "" else " ingen"]
	if neighbour_known and settlement == null:   # M37
		info.text += "\nUtforsket av utforskeren fra bygda"
	if settlement == null:
		info.text += "\n" + check_text(valley.get_check())


## Spillbarhet rundt midten av dalen (stein er ukjent før utforskingen, M22, og nevnes ikke)
func check_text(c: Dictionary) -> String:
	var lack: Array[String] = []
	if not c["farm_ok"]:
		lack.append("dyrkbar jord")
	if not c["forest_ok"]:
		lack.append("skog")
	if not c["water_ok"]:
		lack.append("vann")
	if lack.is_empty():
		return "Rundt midten: jord, skog og vann"
	return "Rundt midten mangler: " + ", ".join(lack)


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
		markers.draw_string(font, p + Vector2(r + 3, 4), "spor av " + String(d["type"]).to_lower(), HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1, 0.85, 0.5))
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
				if family_tree_panel.visible:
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
			KEY_M:   # M41: lyd av/på
				status.text = "Lyden er av." if SOUND_PLAYER.toggle_mute() else "Lyden er på." 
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
		_info_timer += delta
		if _info_timer > 0.25:
			_info_timer = 0.0
			refresh_buildings()
			_check_explored()
			if trade_panel != null and trade_panel.visible:   # M39: lager og priser endrer seg
				show_trade(true)
			if ting_panel != null and ting_panel.visible:   # M40
				show_ting(true)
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
		_events.append({"text": "Autolagret", "left": 4.0})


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
	hover.text = "(%d, %d)  %s, %s   %.0f moh\nhelning %.2f   fruktbarhet %.2f   skog %.2f   vekstsesong %.0f d%s" % [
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
			parts.append("%s %s%s" % [g["name"], g["alleles"], " (uttrykt)" if g["expressed"] else ""])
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
	$UI/FamilyTree/VBox/Title.text = "Slektstre – %s" % settlement.get_person(id)["name"]
	var rows := [["Besteforeldre", t["grandparents"]], ["Foreldre", t["parents"]],
		["", t["self"] + t["partner"] + t["siblings"]], ["Barn", t["children"]], ["Barnebarn", t["grandchildren"]]]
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
			if ref["id"] == id:
				b.modulate = Color(1.0, 0.9, 0.3)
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
