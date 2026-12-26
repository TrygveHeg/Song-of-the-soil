class_name BuildPlanner
extends RefCounted
## Bygging i dalvisningen: byggelinja (kategorier og knapper), plassering med størrelse og snuing (M11), byggeplanen
## der tomta merkes og valgene velges før «Build» (M25), tomt med vegger (v0.68) og påbygg (v0.69).
## valley_view eier planleggeren (view.planner) og sender musa, tastene og tegningen av forhåndsvisningen hit.

var view: ValleyView

var _placing := ""                 # byggtype som plasseres, "" = ingen
var types := {}                    # id → byggtypen (get_building_types), også byggvinduet bruker den
var _preview_tile := Vector2i(-1, -1)
var _place_w := 0                  # M11: valgt bredde og dybde (typens grenser), snudd og grunnmur
var _place_d := 0
var _place_turned := false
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
const ROAD_CATEGORY := 3           # M61: «Travel and protection»
const WALL_MAX := 40               # lengste vegg i ruter
# v1.14.2: ønsker som sendes med valgene når tomta legges ut (kPlaceJoin/kPlaceSeparate i buildings.hpp)
const PLACE_JOIN := 1 << 29
const PLACE_SEPARATE := 1 << 30
const SNAP_PIXELS := 14.0          # så nær en løs veggende på skjermen festes veggen til den
var _plan_near := -1               # bygget planen kan slås sammen med (-1 = ingen)
var _left_out := 0                 # ruter veggene lukket inne, men som ikke kan dyrkes (vann, stein, vei …)
var _bad_lot := {}                 # {position, size, mask}: veggene er lukket, men tomta går ikke (tegnes rød)
var join_check: CheckBox
## v0.98: tomta nås bare over isen (planvinduet)
const ICE_ONLY_TEXT := "Only reachable over the ice – after the thaw no one can get there. Build a bridge first"
var plan_checks := {}              # valg-bit → CheckBox
var _build_category := 0
var _build_tab_group := ButtonGroup.new()

func _init(owner_view: ValleyView) -> void:
	view = owner_view


## Høyre knapp: forkast planen, så angre siste vegg, så avbryt. Venstre slipp avslutter merkingen.
## true når hendelsen gjaldt byggingen.
func mouse_button(event: InputEventMouseButton) -> bool:
	if event.button_index == MOUSE_BUTTON_RIGHT and event.pressed and _placing != "":
		if _plan_active or _marking:   # M25: forkast planen først, så avbryt
			_marking = false
			discard_plan()
			view.preview.queue_redraw()
		elif not walls.is_empty():   # v0.68: angre siste vegg
			undo_wall()
		else:
			cancel_placement()
		return true
	if event.button_index == MOUSE_BUTTON_LEFT and not event.pressed and _marking:
		_end_mark(view.get_global_mouse_position())
		return true
	return false


## Musa flyttet: veggen eller rektangelet som merkes følger den
func mouse_moved() -> void:
	if _marking and not _rect_mark:   # v0.68: veggen følger musa langs én akse
		var wt := snap_end(_wall_from, view.get_global_mouse_position())
		if wt != _wall_to:
			_wall_to = wt
			view.status.text = placement_status()
			view.preview.queue_redraw()
	elif _placing != "" and wall_mode() and not _plan_active:
		view.preview.queue_redraw()   # hjørnemarkøren følger musa
	if _marking and _rect_mark:
		var mp := view.get_global_mouse_position()
		var to := Vector2i(int(floor(mp.x)), int(floor(mp.y)))
		if to != _mark_to:
			_mark_to = to
			var mr := _mark_rect()
			view.status.text = placement_status(view.settlement.get_place_reason(_placing, mr.position.x, mr.position.y,
				mr.size.x, mr.size.y))
			view.preview.queue_redraw()


## Tastene mens et bygg plasseres (se _placement_key); true når tasten er brukt
func key(keycode: Key) -> bool:
	return _placing != "" and view.settlement != null and _placement_key(keycode)


## Esc: forkast planen, ellers avbryt plasseringen
func escape() -> void:
	if _plan_active:
		discard_plan()
	else:
		cancel_placement()


## Hver frame: forhåndsvisningen følger musa (ikke mens tomta merkes, planen er åpen eller vegger står)
func process() -> void:
	if _placing != "" and not _marking and not _plan_active and walls.is_empty():
		var tile := _placement_tile(view.get_global_mouse_position())
		if tile != _preview_tile:
			_preview_tile = tile
			view.preview.queue_redraw()
			view.status.text = placement_status(get_place_reason_text(_placing, tile))


func _build_menu() -> void:
	types.clear()
	for c in view.build_menu.get_children() + view.build_tabs.get_children():
		c.get_parent().remove_child(c)
		c.queue_free()
	for k in BuildCatalog.BUILD_CATEGORIES.size():
		var tab := Button.new()
		tab.text = BuildCatalog.BUILD_CATEGORIES[k][0]
		tab.toggle_mode = true
		tab.button_group = _build_tab_group
		tab.focus_mode = Control.FOCUS_NONE
		tab.custom_minimum_size = Vector2(150, 0)
		tab.add_theme_color_override("font_pressed_color", Color(1.0, 0.84, 0.45))
		tab.add_theme_color_override("font_hover_pressed_color", Color(1.0, 0.88, 0.55))
		tab.pressed.connect(func(): show_build_category(k))
		view.build_tabs.add_child(tab)
	var hint := Label.new()
	hint.text = "  Right-click cancels placing"
	hint.theme_type_variation = &"SectionLabel"
	hint.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	view.build_tabs.add_child(hint)
	for t in view.settlement.get_building_types():
		types[t["id"]] = t
		if t.get("auto", false):   # M23: gravplassen legges ut av bygda selv
			continue
		var b := Button.new()
		b.text = "%s\n%s" % [t["name"], BuildCatalog.button_cost_text(t)]
		b.add_theme_font_size_override("font_size", 13)
		b.custom_minimum_size = Vector2(158, 52)
		b.focus_mode = Control.FOCUS_NONE
		b.clip_text = true
		var size := "%d×%d" % [t["w"], t["h"]]
		if t["min_w"] != t["max_w"] or t["min_h"] != t["max_h"]:
			size += " (adjustable)"
		b.tooltip_text = "%s – %s\n%s\nCost: %s" % [t["name"], size, BuildCatalog.BUILD_HELP.get(t["id"], ""), BuildCatalog.type_cost_text(t)]
		var id: String = t["id"]
		b.set_meta("type_id", id)
		b.set_meta("category", BuildCatalog.category_of(id))
		b.pressed.connect(func(): begin_placement(id))
		view.build_menu.add_child(b)
	for t in [["road", "Road\nonly work", "Drag from where the road starts to where it ends. People walk twice as fast on a road, and carts need one. A road over a river needs a bridge first."],
			["remove", "Remove road\n ", "Drag over a road, or a planned road, to remove it."]]:   # M61
		var b := Button.new()
		b.text = t[1]
		b.tooltip_text = t[2]
		b.add_theme_font_size_override("font_size", 13)
		b.custom_minimum_size = Vector2(158, 52)
		b.focus_mode = Control.FOCUS_NONE
		b.set_meta("tool", t[0])
		b.set_meta("category", ROAD_CATEGORY)
		b.pressed.connect(func(): view.road_tool.begin(t[0]))
		view.build_menu.add_child(b)
	view.build_bar.visible = true
	show_build_category(_build_category)


func show_build_category(k: int) -> void:
	_build_category = k
	for i in view.build_tabs.get_child_count():
		var tab := view.build_tabs.get_child(i)
		if tab is Button:
			tab.set_pressed_no_signal(i == k)
	refresh_build_availability()


## v0.72: bygg som krever stein eller bord bygda ikke kan skaffe ennå, vises ikke i byggemenyen
func refresh_build_availability() -> void:
	if view.settlement == null:
		return
	for b in view.build_menu.get_children():
		b.visible = int(b.get_meta("category", 0)) == _build_category and \
			(b.has_meta("tool") or view.settlement.is_type_available(String(b.get_meta("type_id", ""))))


func begin_placement(type_id: String) -> void:
	if view.settlement == null or not types.has(type_id):
		return
	view.road_tool.cancel()   # M61
	_placing = type_id
	var t: Dictionary = types[type_id]
	_place_w = t["w"]
	_place_d = t["h"]
	_place_turned = false
	discard_plan()
	_marking = false
	walls.clear()
	_bad_lot = {}
	_refresh_placement()


## Valgt fotavtrykk (bredde × dybde, snudd om R er trykket)
func placement_size() -> Vector2i:
	return Vector2i(_place_d, _place_w) if _place_turned else Vector2i(_place_w, _place_d)


func placement_foundation() -> bool:
	return (plan_options() & BuildCatalog.OPT_FOUNDATION) != 0


## M11: Q/E bredde, Z/C dybde (innenfor typens grenser), R snu, F grunnmur (bare der den kan velges)
func _placement_key(key: Key) -> bool:
	var t: Dictionary = types[_placing]
	# Snudd bygg: Q/E og Z/C gjelder fortsatt bredde og dybde slik de står på skjermen
	if _place_turned:
		key = {KEY_Q: KEY_Z, KEY_E: KEY_C, KEY_Z: KEY_Q, KEY_C: KEY_E}.get(key, key)
	match key:
		KEY_Q: _place_w = maxi(_place_w - 1, t["min_w"])
		KEY_E: _place_w = mini(_place_w + 1, t["max_w"])
		KEY_Z: _place_d = maxi(_place_d - 1, t["min_h"])
		KEY_C: _place_d = mini(_place_d + 1, t["max_h"])
		KEY_R: _place_turned = not _place_turned
		KEY_F: set_plan_option(BuildCatalog.OPT_FOUNDATION, not placement_foundation())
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
func placement_status(reason := "") -> String:
	var t: Dictionary = types[_placing]
	var sz := placement_size()
	if _plan_active:   # M25
		return "Plan %s %d×%d: choose on the right and press Build (Enter). Esc discards." % [
			t["name"], _plan_size.x, _plan_size.y]
	if _marking:
		sz = _mark_rect().size
	var c: Dictionary = view.settlement.get_build_cost(_placing, sz.x, sz.y, plan_options())
	var parts: Array[String] = ["%d timber" % c["timber"]]
	if c["stone"] > 0:
		parts.append("%d stone" % c["stone"])
	if int(c.get("planks", 0)) > 0:   # M42
		parts.append("%d planks" % c["planks"])
	var drag := int(t["min_w"]) != int(t["max_w"]) or int(t["min_h"]) != int(t["max_h"])
	var how := "drag to mark" if drag else "click to mark"
	if wall_mode():   # v0.68
		if _marking and not _rect_mark:
			return "Wall: %d tiles. Release to put it up." % wall_length(_wall_from, _wall_to)
		if not walls.is_empty() and reason == "":
			return "%s: %d %s – close the plot with more walls. Right-click undoes the last wall." % [
				t["name"], walls.size(), "wall" if walls.size() == 1 else "walls"]
	if reason != "":   # v1.14.2: grunnen først – linja har ikke plass til alt
		return "%s %d×%d (%s): %s." % [t["name"], sz.x, sz.y, ", ".join(parts), reason]
	var text := "%s %d×%d: %s – %s the plot, R turns" % [t["name"], sz.x, sz.y, ", ".join(parts), how]
	if wall_mode():
		text = "%s: drag one side at a time, or click for %d×%d (%s). Shift: rectangle" % [t["name"], sz.x, sz.y, ", ".join(parts)]
	var hz := InfoText.hazard_text(view.settlement.get_hazard(_preview_tile.x, _preview_tile.y, sz.x, sz.y))   # M17
	if hz != "":
		text += ". " + hz
	return text + ". Esc cancels."


func _refresh_placement() -> void:
	_preview_tile = Vector2i(-1000000, -1000000)   # tvinger ny sjekk av plassen i _process
	view.status.text = placement_status()
	view.preview.queue_redraw()


func cancel_placement() -> void:
	discard_plan()
	_marking = false
	walls.clear()
	_bad_lot = {}
	_placing = ""
	view.status.text = ""
	view.preview.queue_redraw()


func _make_plan_panel() -> void:
	var box: VBoxContainer = view.get_node("UI/Plan/VBox/Actions/Options")
	for opt in BuildCatalog.PLAN_OPTIONS:
		var c := CheckBox.new()
		c.text = opt[1]
		c.tooltip_text = opt[2]
		c.focus_mode = Control.FOCUS_NONE
		var bit: int = opt[0]
		c.toggled.connect(func(on: bool): set_plan_option(bit, on))
		box.add_child(c)
		plan_checks[bit] = c
	join_check = CheckBox.new()   # v1.14.2
	join_check.focus_mode = Control.FOCUS_NONE
	join_check.toggled.connect(set_plan_join)
	box.add_child(join_check)
	box.move_child(join_check, 0)
	view.plan_build_button.pressed.connect(confirm_plan)
	view.plan_discard_button.pressed.connect(discard_plan)
	view.get_node("UI/Plan/VBox/Header/Close").pressed.connect(discard_plan)


## Valgene for byggtypen som plasseres (bare de typen har)
func plan_options() -> int:
	if _placing == "" or not types.has(_placing):
		return 0
	if _plan_active and _plan_extends >= 0 and view.settlement != null:   # v0.69: påbygget bygges som bygget
		return int(view.settlement.get_buildings()[_plan_extends].get("options", 0))
	var o := int(_plan_options.get(_placing, 0)) & int(types[_placing].get("options", 0))
	if view.settlement != null:   # v0.72: valg bygda ikke kan skaffe materialene til
		o &= ~int(view.settlement.get_unavailable_options(_placing))
	return o


func set_plan_option(bit: int, on: bool) -> void:
	if _placing == "" or (int(types[_placing].get("options", 0)) & bit) == 0:
		return
	var o := int(_plan_options.get(_placing, 0))
	_plan_options[_placing] = o | bit if on else o & ~bit
	_update_plan_panel()
	if not _plan_active:
		_refresh_placement()


## v1.14.2: planen blir en del av nabobygget, eller et eget bygg
func set_plan_join(on: bool) -> void:
	if not _plan_active or _plan_near < 0:
		return
	_plan_extends = _plan_near if on else -1
	_update_plan_panel()


## Tomta er stor nok (og ikke for stor) til å være et eget bygg
func _alone_ok(sz: Vector2i) -> bool:
	var t: Dictionary = types[_placing]
	var fits := func(a: int, b: int) -> bool:
		return a >= int(t["min_w"]) and a <= int(t["max_w"]) and b >= int(t["min_h"]) and b <= int(t["max_h"])
	return fits.call(sz.x, sz.y) or fits.call(sz.y, sz.x)


## Merket tomt: venstre knapp ned i _mark_from, musa i _mark_to. Størrelsen holdes innenfor typens grenser
## (begge retninger), og tomta vokser fra startruta mot musa.
func _mark_rect() -> Rect2i:
	var t: Dictionary = types[_placing]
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
	_wall_from = snap_start(p)
	_wall_to = _wall_from
	view.preview.queue_redraw()


## Slipp: et klikk på stedet bruker valgt størrelse midt under musa; et drag merker rektangelet
## (eller, med vegger, setter opp en vegg)
func _end_mark(p: Vector2) -> void:
	if not _marking:
		return
	_marking = false
	_mark_to = Vector2i(int(floor(p.x)), int(floor(p.y)))
	if not _rect_mark:   # v0.68
		var to := snap_end(_wall_from, p)
		if to != _wall_from:
			add_wall(_reach_building(_wall_from, _wall_from - to) if not _on_wall(_wall_from) else _wall_from, to)
			return
		if not walls.is_empty():   # et klikk midt i veggarbeidet gjør ingenting
			view.preview.queue_redraw()
			return
	var r := Rect2i(_placement_tile(p), placement_size())
	var drawn := _mark_to != _mark_from
	if drawn:
		r = _mark_rect()
		# Neste klikk bruker samme størrelse
		var t: Dictionary = types[_placing]
		_place_turned = not (r.size.x >= int(t["min_w"]) and r.size.x <= int(t["max_w"]) and
			r.size.y >= int(t["min_h"]) and r.size.y <= int(t["max_h"]))
		_place_w = r.size.y if _place_turned else r.size.x
		_place_d = r.size.x if _place_turned else r.size.y
	open_plan(r.position, r.size, PackedByteArray(), drawn)


## Åpner planvinduet for en merket tomt; false (og grunnen i statuslinja) om bygget ikke kan stå der.
## mask = tomtas form rad for rad (tom = hele rektangelet). drawn = spilleren har tegnet tomta selv: ligger den inntil
## et bygg av samme slag, foreslås den som en utvidelse (v1.14.2)
func open_plan(tile: Vector2i, sz: Vector2i, mask := PackedByteArray(), drawn := false) -> bool:
	if view.settlement == null or _placing == "":
		return false
	if not mask.is_empty() and mask.count(0) == 0:
		mask = PackedByteArray()
	var reason := view.settlement.get_place_reason(_placing, tile.x, tile.y, sz.x, sz.y, mask)
	if not view.settlement.can_place(_placing, tile.x, tile.y, sz.x, sz.y, mask):
		_preview_tile = tile
		view.status.text = placement_status(reason if reason != "" else "cannot stand here")
		view.preview.queue_redraw()
		return false
	_plan_active = true
	_plan_tile = tile
	_plan_size = sz
	_plan_mask = mask
	var near := view.settlement.get_extension_target(_placing, tile.x, tile.y, sz.x, sz.y, mask)
	_plan_near = near if near >= 0 else view.settlement.get_extension_target(_placing, tile.x, tile.y, sz.x, sz.y, mask, true)
	_plan_extends = _plan_near if near >= 0 or drawn or not _alone_ok(sz) else -1
	_left_out = 0
	_bad_lot = {}
	view.select_person(-1)
	view.select_building(-1)
	view.plan_panel.visible = true
	_update_plan_panel()
	view.status.text = placement_status()
	view.preview.queue_redraw()
	return true


func is_planning() -> bool:
	return _plan_active


## «Bygg»: planen blir en byggetomt med valgene (kommando, utføres neste tick); man kan merke neste tomt straks
func confirm_plan() -> bool:
	if not _plan_active or view.settlement == null:
		return false
	var ok := view.settlement.can_place(_placing, _plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y, _plan_mask)
	if ok:
		view.settlement.place_building(_placing, _plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y,
			plan_options() | (PLACE_JOIN if _plan_extends >= 0 else PLACE_SEPARATE if _plan_near >= 0 else 0), _plan_mask)
	discard_plan()
	view.status.text = ("The building site is laid out. " if ok else "The place is no longer free. ") + placement_status()
	return ok


func discard_plan() -> void:
	if not _plan_active:
		return
	_plan_active = false
	_plan_mask = PackedByteArray()
	_plan_extends = -1
	_plan_near = -1
	_left_out = 0
	view.plan_panel.visible = false
	if _placing != "":
		_refresh_placement()
	view.preview.queue_redraw()


## Planvinduet: kostnad og hva bygget gir med valgene; avkrysningene står fast (de typen ikke har, er grå)
func _update_plan_panel() -> void:
	if not _plan_active or _placing == "":
		return
	var t: Dictionary = types[_placing]
	var allowed := int(t.get("options", 0))
	var o := plan_options()
	var missing := int(view.settlement.get_unavailable_options(_placing))   # v0.72
	for bit in plan_checks:
		var c: CheckBox = plan_checks[bit]
		var forced: bool = bit == BuildCatalog.OPT_FOUNDATION and ((o & BuildCatalog.OPT_STONE) != 0 or int(t["cost_stone"]) > 0)
		var blocked: bool = bit == BuildCatalog.OPT_PLANKS and (o & BuildCatalog.OPT_STONE) != 0   # M27: steinhus kles ikke
		c.disabled = (allowed & bit) == 0 or forced or blocked or _plan_extends >= 0   # v0.69: som bygget
		c.set_pressed_no_signal(((o & bit) != 0 or forced) and not blocked)
		var tip: String = BuildCatalog.PLAN_OPTIONS.filter(func(x): return int(x[0]) == bit)[0][2]
		c.visible = ((allowed & bit) != 0 or bit in [BuildCatalog.OPT_FOUNDATION, BuildCatalog.OPT_STONE, BuildCatalog.OPT_FLOORS, BuildCatalog.OPT_PLANKS, BuildCatalog.OPT_MANURE]) and \
			(missing & bit) == 0
		if bit == BuildCatalog.OPT_ROOF:   # M45: det andre taket
			var turf: bool = t.get("turf_roof", false)
			c.text = "Shingle roof" if turf else "Turf roof"
			tip = ("Shingles instead of turf: lasts 25 % longer, but the house uses 10 % more firewood. Costs a little timber." if turf
				else "Turf instead of shingles: snug (10 % less firewood), but lasts only 80 % as long. Cutting turf is work.")
		elif bit == BuildCatalog.OPT_UPGRADE:
			c.text = String(t.get("upgrade", "Upgrade"))
			tip = BuildCatalog.UPGRADE_TIPS.get(c.text, "")
		c.tooltip_text = tip if (allowed & bit) != 0 else "Not for %s." % String(t["name"]).to_lower()
	join_check.visible = _plan_near >= 0   # v1.14.2
	if _plan_near >= 0:
		join_check.text = "Join the %s next to it" % String(t["name"]).to_lower()
		join_check.set_pressed_no_signal(_plan_extends >= 0)
		join_check.disabled = not _alone_ok(_plan_size)
		join_check.tooltip_text = "Too small to stand alone." if join_check.disabled else \
			"On: the two become one, with the same crop and the same workers. Off: a separate %s." % String(t["name"]).to_lower()
	view.plan_title.text = "Plan %s" % t["name"]
	if _plan_extends >= 0:   # v0.69
		view.plan_title.text = "Extend %s" % String(t["name"]).to_lower()
	view.plan_text.text = "\n".join(plan_lines())


func plan_lines() -> Array[String]:
	var t: Dictionary = types[_placing]
	var c: Dictionary = view.settlement.get_build_cost(_placing, _plan_size.x, _plan_size.y, plan_options(), _plan_mask)
	var lines: Array[String] = ["%s %d×%d" % [t["name"], _plan_size.x, _plan_size.y]]
	if not _plan_mask.is_empty():   # v0.68: tomt med vegger
		lines[0] += " (%d tiles, %s)" % [int(c.get("area", 0)), shape_name(_plan_size, _plan_mask)]
	if _left_out > 0:   # v1.14.2
		lines.append("%d %s left out (water, boulders, steep ground, roads or buildings)" % [_left_out, "tile is" if _left_out == 1 else "tiles are"])
	if _plan_extends >= 0:   # v0.69
		var eb: Dictionary = view.settlement.get_buildings()[_plan_extends]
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
		gives.append("room for %d %s" % [c["cows_capacity"], String(InfoText.ANIMAL_MANY.get(t.get("animal", "ku"), "Cows")).to_lower()])   # M31, M35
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
	var hzd: Dictionary = view.settlement.get_hazard(_plan_tile.x, _plan_tile.y, _plan_size.x, _plan_size.y)
	var hz := InfoText.hazard_text(hzd)
	if hz != "":
		lines.append(hz)
	if hzd.get("ice_only", false):   # v0.98
		lines.append(ICE_ONLY_TEXT)
	var near := int(hzd.get("fire_near", 0))   # M47
	if near > 0 and types.has(_placing) and int(types[_placing].get("cost_timber", 0)) > 0:
		lines.append("Fire risk: %d wooden %s within 3 tiles – consider more distance, a well or stone walls" % [
			near, "building" if near == 1 else "buildings"])
	return lines


# ---- v0.68: tomt med vegger -------------------------------------------------------------------
## Typen merkes med vegger (åker, eng, linåker og hus med valgfri størrelse)
func wall_mode() -> bool:
	return _placing != "" and types.has(_placing) and int(types[_placing].get("shape", 0)) != 0


## Nærmeste hjørnepunkt (mellom fire ruter) til et punkt i dalen
func corner_at(p: Vector2) -> Vector2i:
	return Vector2i(roundi(p.x), roundi(p.y))


## Veggen fra a mot b: vannrett eller loddrett (den lengste retningen), høyst WALL_MAX ruter
func snap_wall(a: Vector2i, b: Vector2i) -> Vector2i:
	var d := b - a
	if absi(d.x) >= absi(d.y):
		return Vector2i(a.x + clampi(d.x, -WALL_MAX, WALL_MAX), a.y)
	return Vector2i(a.x, a.y + clampi(d.y, -WALL_MAX, WALL_MAX))


## v1.14.2: løse veggender – hjørner bare én vegg når, og som ikke ligger på en annen vegg
func loose_ends() -> Array[Vector2i]:
	var out: Array[Vector2i] = []
	for i in walls.size():
		for e: Vector2i in walls[i]:
			var free := true
			for j in walls.size():
				if j != i and _touches(walls[j], e):
					free = false
			if free:
				out.append(e)
	return out


static func _touches(wl: Array, e: Vector2i) -> bool:
	var a: Vector2i = wl[0]
	var b: Vector2i = wl[1]
	return e.x >= mini(a.x, b.x) and e.x <= maxi(a.x, b.x) and e.y >= mini(a.y, b.y) and e.y <= maxi(a.y, b.y)


func _on_wall(e: Vector2i) -> bool:
	return walls.any(func(wl): return _touches(wl, e))


## Hvor mange ruter en vegg kan bomme med og likevel feste seg
func _snap_tiles() -> int:
	return clampi(ceili(SNAP_PIXELS / maxf(0.01, view.camera.zoom.x)), 1, 3)


## Hjørnet en vegg begynner i: den nærmeste løse veggenden når musa er nær nok, ellers nærmeste hjørne
func snap_start(p: Vector2) -> Vector2i:
	var at := corner_at(p)
	var best := at
	var best_d := _snap_tiles() + 0.5
	for e in loose_ends():
		var d := p.distance_to(Vector2(e))
		if d < best_d:
			best = e
			best_d = d
	return best


## Hjørnet en vegg fra a slutter i: på linje med en løs veggende i nærheten, så neste vegg kan lukke tomta,
## eller helt inntil et bygg rett foran
func snap_end(a: Vector2i, p: Vector2) -> Vector2i:
	var b := snap_wall(a, corner_at(p))
	if a == b:
		return b
	var along := 0 if a.y == b.y else 1
	var best := _snap_tiles() + 1
	var to := b
	for e in loose_ends():
		var d := absi(e[along] - b[along])
		if e[along] != a[along] and d < best:
			best = d
			to[along] = e[along]
	return to if best <= _snap_tiles() else _reach_building(b, b - a)


## Hjørnet flyttet fram til et bygg som er høyst noen få ruter unna i retningen dir (ellers uendret)
func _reach_building(at: Vector2i, dir: Vector2i) -> Vector2i:
	var step := Vector2i(signi(dir.x), signi(dir.y))
	if view.settlement == null or step == Vector2i.ZERO:
		return at
	var side := Vector2i(step.y, step.x).abs()   # de to rutene på hver side av vegglinja
	for k in _snap_tiles() + 1:
		var c := at + step * k
		var ahead := c + Vector2i(mini(step.x, 0), mini(step.y, 0))
		if view.settlement.get_building_at(ahead.x, ahead.y) >= 0 or view.settlement.get_building_at(ahead.x - side.x, ahead.y - side.y) >= 0:
			return c
	return at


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
		view.status.text = placement_status()
		view.preview.queue_redraw()
		return false
	var left_out := 0
	if int(types[_placing].get("shape", 0)) == 2:   # v1.14.2: åker og eng går rundt det som ikke kan dyrkes
		var whole: int = lot["mask"].count(1)
		var free := _usable_part(lot)
		if not free.is_empty():
			lot = free
			left_out = whole - int(lot["mask"].count(1))
	var ok := open_plan(lot["position"], lot["size"], lot["mask"], true)
	if ok:
		walls.clear()
		_left_out = left_out
		_update_plan_panel()
	else:   # lukket, men ikke lov: vis tomta i rødt og si hvorfor
		_bad_lot = lot
		var why := view.settlement.get_place_reason(_placing, lot["position"].x, lot["position"].y, lot["size"].x, lot["size"].y, lot["mask"])
		view.notice("The plot is closed, but it cannot be used: %s. Right-click undoes the last wall" % why)
	view.preview.queue_redraw()
	return ok


func undo_wall() -> void:
	if walls.is_empty():
		return
	walls.pop_back()
	_bad_lot = {}
	view.status.text = placement_status()
	view.preview.queue_redraw()


## v1.14.2: den største sammenhengende delen av tomta som kan bygges på ({} = ingenting)
func _usable_part(lot: Dictionary) -> Dictionary:
	var at: Vector2i = lot["position"]
	var sz: Vector2i = lot["size"]
	var mask: PackedByteArray = lot["mask"]
	var left := PackedByteArray()
	left.resize(mask.size())
	for k in mask.size():
		left[k] = 1 if mask[k] != 0 and view.settlement.get_tile_problem(_placing, at.x + k % sz.x, at.y + k / sz.x) == 0 else 0
	var best: Array[int] = []
	for start in left.size():
		if left[start] != 1:
			continue
		var part: Array[int] = [start]
		left[start] = 2
		var i := 0
		while i < part.size():
			var x := part[i] % sz.x
			var y := part[i] / sz.x
			i += 1
			for n in [Vector2i(x - 1, y), Vector2i(x + 1, y), Vector2i(x, y - 1), Vector2i(x, y + 1)]:
				if n.x >= 0 and n.y >= 0 and n.x < sz.x and n.y < sz.y and left[n.y * sz.x + n.x] == 1:
					left[n.y * sz.x + n.x] = 2
					part.append(n.y * sz.x + n.x)
		if part.size() > best.size():
			best = part
	if best.is_empty():
		return {}
	var lo := sz
	var hi := Vector2i.ZERO
	for k in best:
		lo = lo.min(Vector2i(k % sz.x, k / sz.x))
		hi = hi.max(Vector2i(k % sz.x, k / sz.x))
	var size := hi - lo + Vector2i.ONE
	var out := PackedByteArray()
	out.resize(size.x * size.y)
	for k in best:
		out[(k / sz.x - lo.y) * size.x + k % sz.x - lo.x] = 1
	return {"position": at + lo, "size": size, "mask": out}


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
	if view.settlement != null:
		for i in bw * bh:
			if view.settlement.get_building_at(x0 + i % bw, y0 + i / bw) >= 0:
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
	var parts := view.settlement.get_roof_parts(sz.x, sz.y, mask) if view.settlement != null else []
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
	if not _bad_lot.is_empty():   # v1.14.2
		var sz: Vector2i = _bad_lot["size"]
		for k in _bad_lot["mask"].size():
			if _bad_lot["mask"][k] != 0:
				view.preview.draw_rect(Rect2(Vector2(_bad_lot["position"]) + Vector2(k % sz.x, k / sz.x), Vector2.ONE), Color(0.95, 0.25, 0.2, 0.4))
	for wl in walls:
		view.preview.draw_line(Vector2(wl[0]), Vector2(wl[1]), col, 0.2)
		view.preview.draw_circle(Vector2(wl[0]), 0.16, col)
		view.preview.draw_circle(Vector2(wl[1]), 0.16, col)
	if _marking and not _rect_mark:
		var c := Color(0.6, 1.0, 0.6, 0.95)
		view.preview.draw_line(Vector2(_wall_from), Vector2(_wall_to), c, 0.2)
		view.preview.draw_circle(Vector2(_wall_from), 0.16, c)
		view.preview.draw_circle(Vector2(_wall_to), 0.16, c)
	else:
		view.preview.draw_circle(Vector2(snap_start(view.get_global_mouse_position())), 0.18, Color(1, 0.9, 0.5, 0.9))
	for e in loose_ends():   # v1.14.2: her mangler det en vegg
		view.preview.draw_arc(Vector2(e), 0.45, 0, TAU, 20, Color(1.0, 0.95, 0.6, 0.9), 0.1)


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
	if view.settlement == null or _placing == "" or not view.settlement.can_place(_placing, tile.x, tile.y, sz.x, sz.y):
		return false
	view.settlement.place_building(_placing, tile.x, tile.y, sz.x, sz.y, plan_options())
	return true


## Hvorfor et bygg ikke kan stå her ("" om det kan)
func get_place_reason_text(type_id: String, tile: Vector2i) -> String:
	if view.settlement == null:
		return ""
	var sz := placement_size() if type_id == _placing else Vector2i(-1, -1)
	return view.settlement.get_place_reason(type_id, tile.x, tile.y, sz.x, sz.y)


func _draw_preview() -> void:
	if _placing == "" or view.settlement == null:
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
	var ok := view.settlement.can_place(_placing, at.x, at.y, sz.x, sz.y, mask)
	var col := Color(0.3, 0.9, 0.3, 0.45) if ok else Color(0.95, 0.25, 0.2, 0.45)
	if _plan_active:   # planen: gull, ikke byggetomt ennå
		col = Color(0.95, 0.78, 0.3, 0.35)
	var r := Rect2(Vector2(at), Vector2(sz))
	if not mask.is_empty():   # v0.68: tomta rute for rute, og omrisset langs veggene
		for k in mask.size():
			if mask[k] != 0:
				view.preview.draw_rect(Rect2(Vector2(at.x + k % sz.x, at.y + k / sz.x), Vector2.ONE), col)
		for seg in view.buildings_layer.mask_outline(at, sz, mask):
			view.preview.draw_line(seg[0], seg[1], Color(col, 0.9), 0.12)
	else:
		view.preview.draw_rect(r, col)
		view.preview.draw_rect(r, Color(col, 0.9), false, 0.12)
	if wall_mode() and not _plan_active and not _marking:   # hjørnet en ny vegg starter i
		view.preview.draw_circle(Vector2(corner_at(view.get_global_mouse_position())), 0.18, Color(1, 0.9, 0.5, 0.9))
	var reach: int = types[_placing].get("guard_reach", 0)   # M19: vollens vernområde
	if reach > 0:
		var area := r.grow(reach)
		view.preview.draw_rect(area, Color(0.4, 0.7, 1.0, 0.12))
		view.preview.draw_rect(area, Color(0.4, 0.7, 1.0, 0.7), false, 0.15)
