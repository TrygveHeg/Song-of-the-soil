class_name ResourceBar
extends PanelContainer
## M69: ressurslinja med ikoner og tall. Hver ting kan slås av og på i menyen til høyre; valget huskes i innstillingsfila.
## Varer bygda ikke har noe av, vises bare når de er blant de faste (ALWAYS).

const ITEMS_TEX := preload("res://assets/items_atlas.png")
const PEOPLE_TEX := preload("res://assets/people_atlas.png")
const LOW_DAYS := 30.0
const COLOR_LOW := Color(1.0, 0.45, 0.35)
const ICON := 22.0
const ANIMALS := ["cows", "sheep", "goats", "pigs", "horses"]
## [nøkkel, navn, vare i ikonatlaset (-1 = folk, -2 = mynt), gruppe, vises som standard]
const ENTRIES := [
	["people", "People", -1, 0, true],
	["food", "Food", BuildingsLayer.Item.CHEESE, 1, true],
	["korn", "Grain", BuildingsLayer.Item.GRAIN, 1, false],
	["poteter", "Potatoes", BuildingsLayer.Item.POTATO, 1, false],
	["mel", "Flour", BuildingsLayer.Item.FLOUR, 1, false],
	["ost", "Cheese", BuildingsLayer.Item.CHEESE, 1, false],
	["fisk", "Fish", BuildingsLayer.Item.FISH, 1, false],
	["torrfisk", "Stockfish", BuildingsLayer.Item.STOCKFISH, 1, false],
	["kjott", "Meat", BuildingsLayer.Item.MEAT, 1, false],
	["ved", "Firewood", BuildingsLayer.Item.FIREWOOD, 2, true],
	["kull", "Charcoal", BuildingsLayer.Item.CHARCOAL, 2, true],
	["tommer", "Timber", BuildingsLayer.Item.TIMBER, 3, true],
	["stein", "Stone", BuildingsLayer.Item.STONE, 3, true],
	["bord", "Planks", BuildingsLayer.Item.PLANKS, 3, true],
	["tjaere", "Tar", BuildingsLayer.Item.TAR, 3, true],
	["myrmalm", "Ore", BuildingsLayer.Item.ORE, 4, true],
	["jern", "Iron", BuildingsLayer.Item.IRON, 4, true],
	["redskap", "Hand tools", BuildingsLayer.Item.HAND_TOOLS, 4, true],
	["lin", "Flax", BuildingsLayer.Item.FLAX, 4, true],
	["ull", "Wool", BuildingsLayer.Item.WOOL, 4, true],
	["skinn", "Hides", BuildingsLayer.Item.HIDE, 4, true],
	["klaer", "Clothes", BuildingsLayer.Item.CLOTHES, 4, true],
	["cows", "Cows", BuildingsLayer.Item.COW, 5, true],
	["sheep", "Sheep", BuildingsLayer.Item.SHEEP, 5, true],
	["goats", "Goats", BuildingsLayer.Item.GOAT, 5, true],
	["pigs", "Pigs", BuildingsLayer.Item.PIG, 5, true],
	["horses", "Horses", BuildingsLayer.Item.HORSE, 5, true],
	["hoy", "Hay", BuildingsLayer.Item.HAY, 5, true],
	["vogn", "Carts", BuildingsLayer.Item.CART, 5, false],
	["klovsal", "Pack saddles", BuildingsLayer.Item.PACK_SADDLE, 5, false],
	["hestesko", "Horseshoes", BuildingsLayer.Item.HORSESHOES, 5, false],
	["money", "Coins", -2, 6, true],
]
const ALWAYS := ["people", "food", "ved", "tommer", "stein"]

var view: Node
var cells := {}        # nøkkel → {box, label}
var pick: MenuButton
var _row: HBoxContainer
var _seps := {}        # gruppe → strek foran gruppa
var _chosen := {}      # nøkkel → bool, lest fra innstillingene


static func create(owner_view: Node) -> ResourceBar:
	var bar := ResourceBar.new()
	bar.view = owner_view
	bar.name = "ResourceBar"
	bar.visible = false
	bar.set_anchors_preset(Control.PRESET_CENTER_TOP)
	bar.grow_horizontal = Control.GROW_DIRECTION_BOTH
	bar.offset_top = 2.0
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.08, 0.07, 0.05, 0.62)
	style.set_corner_radius_all(6)
	style.content_margin_left = 8.0
	style.content_margin_right = 4.0
	bar.add_theme_stylebox_override("panel", style)
	bar._row = HBoxContainer.new()
	bar._row.add_theme_constant_override("separation", 7)
	bar.add_child(bar._row)
	var group := 0
	for e in ENTRIES:
		if e[3] != group:
			group = e[3]
			var sep := ColorRect.new()
			sep.color = Color(1, 1, 1, 0.22)
			sep.custom_minimum_size = Vector2(1, 0)
			sep.mouse_filter = Control.MOUSE_FILTER_IGNORE
			bar._row.add_child(sep)
			bar._seps[group] = sep
		bar._add_cell(e)
	bar.pick = MenuButton.new()
	bar.pick.text = "..."
	bar.pick.tooltip_text = "Choose what is shown here"
	bar.pick.focus_mode = Control.FOCUS_NONE
	bar._row.add_child(bar.pick)
	var menu := bar.pick.get_popup()
	menu.hide_on_checkable_item_selection = false
	for i in ENTRIES.size():
		menu.add_check_item(ENTRIES[i][1], i)
		menu.set_item_checked(i, bar.shown(ENTRIES[i][0]))
	menu.id_pressed.connect(func(i): bar.set_shown(ENTRIES[i][0], not bar.shown(ENTRIES[i][0])))
	return bar


func _add_cell(e: Array) -> void:
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", 3)
	box.mouse_filter = Control.MOUSE_FILTER_STOP   # så forklaringen vises
	var icon := TextureRect.new()
	icon.custom_minimum_size = Vector2(ICON, ICON)
	icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	icon.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if e[2] == -2:   # mynten tegnes
		icon.draw.connect(func():
			icon.draw_circle(Vector2(ICON, ICON) / 2.0, ICON * 0.36, Color(0.55, 0.4, 0.12))
			icon.draw_circle(Vector2(ICON, ICON) / 2.0, ICON * 0.29, Color(0.92, 0.75, 0.32)))
	else:
		var tex := AtlasTexture.new()
		if e[2] == -1:
			tex.atlas = PEOPLE_TEX
			tex.region = Rect2(0, 0, 32, 32)
		else:
			tex.atlas = ITEMS_TEX
			tex.region = Rect2(e[2] * 64, 0 if e[0] in ANIMALS else 3 * 64, 64, 64)
		icon.texture = tex
	box.add_child(icon)
	var l := Label.new()
	l.add_theme_font_size_override("font_size", 15)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(l)
	_row.add_child(box)
	cells[e[0]] = {"box": box, "label": l}


static func _file() -> String:
	return "user://test_innstillinger.cfg" if SaveGame.testing() else "user://innstillinger.cfg"


func shown(key: String) -> bool:
	if _chosen.is_empty():
		var cfg := ConfigFile.new()
		cfg.load(_file())
		for e in ENTRIES:
			_chosen[e[0]] = bool(cfg.get_value("resource_bar", e[0], e[4]))
	return _chosen.get(key, false)


func set_shown(key: String, on: bool) -> void:
	shown(key)
	_chosen[key] = on
	var cfg := ConfigFile.new()
	cfg.load(_file())
	cfg.set_value("resource_bar", key, on)
	cfg.save(_file())
	for i in ENTRIES.size():
		if ENTRIES[i][0] == key:
			pick.get_popup().set_item_checked(i, on)
	refresh()


## «1240 · 85 d» for mat og ved, ellers tallet; skjult når bygda ikke har noe av det
func refresh() -> void:
	var s: SotsSettlement = view.settlement
	visible = s != null
	if s == null:
		return
	var st := s.get_stock_totals()
	var ov := s.get_overview()
	var used := {}
	for e in ENTRIES:
		var key: String = e[0]
		var n := 0
		var tip: String = e[1]
		var days := -1.0
		match key:
			"people":
				n = s.get_alive_count()
			"food":
				for k in ValleyView.FOOD_KEYS:
					n += int(st.get(k[0], 0))
					if int(st.get(k[0], 0)) > 0:
						tip += "\n%s: %d" % [String(k[1]).capitalize(), st[k[0]]]
				days = float(ov["food_days"])
			"money":
				n = int(ov.get("money", 0))
			_:
				n = int(ov[key]) if key in ANIMALS else int(st.get(key, 0))
		if key == "ved":
			days = float(ov["firewood_days"])
		var cell: Dictionary = cells[key]
		cell["box"].visible = shown(key) and (n > 0 or key in ALWAYS)
		if not cell["box"].visible:
			continue
		used[e[3]] = true
		var has_days := days >= 0.0 and days < 9999.0
		cell["label"].text = "%d · %d d" % [n, int(days)] if has_days else str(n)
		cell["label"].modulate = COLOR_LOW if has_days and days < LOW_DAYS else Color.WHITE
		cell["box"].tooltip_text = tip + ("\nLasts %d days" % int(days) if has_days else "")
	for g in _seps:
		_seps[g].visible = used.has(g)
	_fit.call_deferred()


## Linja står midt på mellom hovedpanelet til venstre og vinduene til høyre: krymp den når den er for lang
func _fit() -> void:
	if not is_inside_tree():
		return
	var w := get_combined_minimum_size().x
	offset_left = -w / 2.0
	offset_right = w / 2.0
	pivot_offset = Vector2(w / 2.0, 0)
	var side: float = maxf(345.0, view.get_node("UI/Panel").get_rect().end.x + 4.0)
	scale = Vector2.ONE * clampf((get_viewport().get_visible_rect().size.x - 2.0 * side) / maxf(1.0, w), 0.6, 1.0)
