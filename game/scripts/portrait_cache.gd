class_name PortraitCache
extends Node
## M58: portretter til vinduene. show_in(mål, egenskap, person, størrelse) setter teksturen når den er klar: straks om den
## finnes, ellers etter tur, høyst ett nytt bilde om gangen. Nøkkelen er look_key fra kjernen, så bildet tegnes bare på nytt
## når personen ser annerledes ut. Det som er rullet ut av syne, venter til det vises. Uten skjerm (headless) tegnes ingenting.

const MOST := 600

var drawn := 0                               # antall tegnede bilder (for tester)
var _stage: PortraitStage
var _textures: Dictionary = {}               # nøkkel -> Texture2D, eldst først
var _queue: Array[Dictionary] = []           # {key, person, size, owner: WeakRef eller null, done: Callable(Texture2D)}
var _busy := false


static func key_of(person: Dictionary, size: Vector2i) -> String:
	return "%d:%d:%dx%d" % [person["id"], person["key"], size.x, size.y]


func show_in(target: Control, property: StringName, person: Dictionary, size: Vector2i) -> void:
	var key := key_of(person, size)
	if target.get_meta(&"portrait", "") == key:
		return
	target.set_meta(&"portrait", key)
	var ref: WeakRef = weakref(target)
	ask(target, person, size, func(tex: Texture2D):
		var t: Control = ref.get_ref()
		if t != null and t.get_meta(&"portrait", "") == key:      # ikke om målet har fått et nytt ønske
			t.set(property, tex))


## done(Texture2D) når bildet er klart. owner = kontrollen det skal vises i (null: tegnes uansett)
func ask(owner_: Control, person: Dictionary, size: Vector2i, done: Callable) -> void:
	var key := key_of(person, size)
	if _textures.has(key):
		done.call(_textures[key])
		return
	_queue.append({"key": key, "person": person, "size": size, "owner": weakref(owner_) if owner_ != null else null, "done": done})


## Venter til alle personene er tegnet i størrelsen og gir dem som nøkkel -> Texture2D (tom uten skjerm)
func draw_all(people: Array, size: Vector2i) -> Dictionary:
	var out := {}
	if DisplayServer.get_name() == "headless":
		return out
	for p in people:
		ask(null, p, size, func(tex: Texture2D): out[int(p["id"])] = tex)
	while out.size() < people.size():
		await get_tree().process_frame
	return out


## Antall bilder som kan tegnes nå (det som er ute av syne, regnes ikke med)
func waiting() -> int:
	var n := 1 if _busy else 0
	for job in _queue:
		if _wanted(job) > 0:
			n += 1
	return n


# 1 = skal tegnes, 0 = ute av syne nå, −1 = ingen vil ha det lenger
func _wanted(job: Dictionary) -> int:
	if job["owner"] == null:
		return 1
	var c: Control = job["owner"].get_ref()
	if c == null or c.is_queued_for_deletion():
		return -1
	if not c.is_inside_tree() or not c.is_visible_in_tree():
		return 0
	var p := c.get_parent()
	while p != null:
		if p is ScrollContainer and not p.get_global_rect().intersects(c.get_global_rect()):
			return 0
		p = p.get_parent()
	return 1


func _process(_delta: float) -> void:
	if _busy or _queue.is_empty() or DisplayServer.get_name() == "headless":
		return
	var k := 0
	while k < _queue.size():
		var job: Dictionary = _queue[k]
		var wanted := _wanted(job)
		if wanted < 0:
			_queue.remove_at(k)
			continue
		if wanted == 0:
			k += 1
			continue
		_queue.remove_at(k)
		if not _textures.has(job["key"]):
			_busy = true
			if _stage == null:
				_stage = PortraitStage.new()
				add_child(_stage)
			var img: Image = await _stage.render(job["person"], job["size"])
			_busy = false
			drawn += 1
			_textures[job["key"]] = ImageTexture.create_from_image(img)
			if _textures.size() > MOST:
				_textures.erase(_textures.keys()[0])
		if job["done"].is_valid():
			job["done"].call(_textures[job["key"]])
		return
