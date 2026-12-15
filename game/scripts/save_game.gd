class_name SaveGame
## Lagringsfiler (M7). Én zstd-komprimert fil per lagring i user://saves/. Filen har to verdier: først et
## lite hode (versjon, kontinentets seed og valg, dalens rute, tick, tidspunkt) som lista leser, så
## bosettingens bytes fra C++.

const DIR := "user://saves/"
const AUTOSAVE := "autolagring.sots"
const VERSION := 1


## info: {seed, options, valley_x, valley_y, tick, settlement: PackedByteArray}
static func save(path: String, info: Dictionary) -> Error:
	DirAccess.make_dir_recursive_absolute(DIR)
	var f := FileAccess.open_compressed(path, FileAccess.WRITE, FileAccess.COMPRESSION_ZSTD)
	if f == null:
		return FileAccess.get_open_error()
	var head := {
		"version": VERSION,
		"seed": int(info.get("seed", 0)),
		"options": info.get("options", {}),
		"valley_x": int(info.get("valley_x", 0)),
		"valley_y": int(info.get("valley_y", 0)),
		"tick": int(info.get("tick", 0)),
		"saved_at": Time.get_datetime_string_from_system(false, true),
	}
	f.store_var(head)
	f.store_var(info.get("settlement", PackedByteArray()))
	f.store_var(info.get("villages", []))   # M38: de andre bygdene [{valley_x, valley_y, settlement}]
	f.close()
	return OK


## Hodet alene ({} om filen ikke er en lagring av riktig versjon)
static func _read_head(f: FileAccess) -> Dictionary:
	if f == null or f.get_length() == 0:
		return {}
	var head = f.get_var()
	if not head is Dictionary or head.get("version", -1) != VERSION:
		return {}
	return head


## Hodet og bosettingens bytes; {} ved feil
static func read(path: String) -> Dictionary:
	var f := FileAccess.open_compressed(path, FileAccess.READ, FileAccess.COMPRESSION_ZSTD)
	var head := _read_head(f)
	if head.is_empty():
		return {}
	var bytes = f.get_var()
	if not bytes is PackedByteArray or bytes.is_empty():
		return {}
	head["settlement"] = bytes
	head["path"] = path
	if f.get_position() < f.get_length():   # M38 (eldre lagringer har bare én bygd)
		var extra = f.get_var()
		if extra is Array:
			head["villages"] = extra
	return head


## Alle lagringer, nyeste først: {path, name, saved_at, tick, …}
static func list() -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for file in DirAccess.get_files_at(DIR):
		if not file.ends_with(".sots"):
			continue
		var path := DIR + file
		var head := _read_head(FileAccess.open_compressed(path, FileAccess.READ, FileAccess.COMPRESSION_ZSTD))
		if head.is_empty():
			continue
		head["path"] = path
		head["name"] = "Autolagring" if file == AUTOSAVE else file.get_basename()
		out.append(head)
	out.sort_custom(func(a, b): return a["saved_at"] > b["saved_at"])
	return out


## Nyeste lagring, eller {} om det ikke finnes noen
static func latest() -> Dictionary:
	var all := list()
	return all[0] if not all.is_empty() else {}


## Filnavn for en manuell lagring: «2026-12-09 14.03.22.sots»
static func new_path() -> String:
	return DIR + Time.get_datetime_string_from_system(false, true).replace(":", ".") + ".sots"


## «Vår, dag 3 – år 2» fra tick (samme kalender som simuleringen: 24 000 tick per år, 365 dager)
static func describe(info: Dictionary) -> String:
	var tick: int = info.get("tick", 0)
	var year := tick / 24000
	var day := int(float(tick % 24000) * 365.0 / 24000.0)
	return "%s – år %d, dag %d (%s)" % [info.get("name", ""), year + 1, day + 1, info.get("saved_at", "")]
