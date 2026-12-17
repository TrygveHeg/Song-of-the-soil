class_name PortraitCache
extends Node
## M58: portretter til vinduene. show_in(mål, egenskap, person, størrelse) setter teksturen når den er klar: straks om den
## finnes, ellers etter tur, høyst ett nytt bilde om gangen. Nøkkelen er look_key fra kjernen, så bildet tegnes bare på nytt
## når personen ser annerledes ut. Uten skjerm (headless) tegnes ingenting.

const MOST := 400

var drawn := 0                               # antall tegnede bilder (for tester)
var _stage: PortraitStage
var _textures: Dictionary = {}               # nøkkel -> Texture2D, eldst først
var _queue: Array[Dictionary] = []
var _busy := false


static func key_of(person: Dictionary, size: Vector2i) -> String:
	return "%d:%d:%dx%d" % [person["id"], person["key"], size.x, size.y]


func show_in(target: Control, property: StringName, person: Dictionary, size: Vector2i) -> void:
	var key := key_of(person, size)
	if target.get_meta(&"portrait", "") == key:
		return
	target.set_meta(&"portrait", key)
	if _textures.has(key):
		target.set(property, _textures[key])
		return
	_queue.append({"key": key, "person": person, "size": size, "target": weakref(target), "property": property})


func waiting() -> int:
	return _queue.size() + (1 if _busy else 0)


func _process(_delta: float) -> void:
	if _busy or _queue.is_empty() or DisplayServer.get_name() == "headless":
		return
	# Hopp over dem som ikke lenger vises eller har fått et nytt ønske
	while not _queue.is_empty():
		var job: Dictionary = _queue.pop_front()
		var target: Control = job["target"].get_ref()
		if target == null or target.is_queued_for_deletion() or target.get_meta(&"portrait", "") != job["key"]:
			continue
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
			target = job["target"].get_ref()
		if target != null and target.get_meta(&"portrait", "") == job["key"]:
			target.set(job["property"], _textures[job["key"]])
		return
