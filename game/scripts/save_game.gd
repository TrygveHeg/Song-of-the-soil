class_name SaveGame
## Lagringsfiler (M7). Én zstd-komprimert fil per lagring i user://saves/. Filen har to verdier: først et
## lite hode (versjon, kontinentets seed og valg, dalens rute, tick, tidspunkt) som lista leser, så
## bosettingens bytes fra C++.

const DIR := "user://saves/"
## Testskript (godot --script) lagrer aldri i spillerens mappe: der går alt til TEST_DIR, også stier som peker på DIR
const TEST_DIR := "user://test_saves/"
const AUTOSAVE := "autolagring.sots"
const VERSION := 1


## Kjører vi som testskript? (spillet har en SceneTree uten skript som hovedløkke)
static func testing() -> bool:
	var ml := Engine.get_main_loop()
	return ml != null and ml.get_script() != null


## Mappen lagringene ligger i (testskript: TEST_DIR)
static func dir() -> String:
	return TEST_DIR if testing() else DIR


## Stien som faktisk brukes: i testskript flyttes stier i spillerens mappe til testmappa
static func real_path(path: String) -> String:
	if testing() and path.begins_with(DIR):
		return TEST_DIR + path.substr(DIR.length())
	return path


## info: {seed, options, valley_x, valley_y, tick, settlement: PackedByteArray}
static func save(path: String, info: Dictionary) -> Error:
	path = real_path(path)
	DirAccess.make_dir_recursive_absolute(dir())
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
		"built_roads": info.get("built_roads", PackedInt32Array()),   # M73: landeveien bygdene har bygd (kontinentruter)
		"family": info.get("family", {}),   # M77: slektsboka
		"extra_towns": info.get("extra_towns", []),   # M77: bygdene spilleren har forlatt [{x, y, name}]
	}
	f.store_var(head)
	f.store_var(info.get("settlement", PackedByteArray()))
	f.store_var(info.get("villages", []))   # M38: de andre bygdene [{valley_x, valley_y, settlement}]
	f.store_var(info.get("log", []))        # v1.15: meldingene i bygda (de andre har sine i «villages»)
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
	path = real_path(path)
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
	if f.get_position() < f.get_length():   # v1.15
		var log = f.get_var()
		if log is Array:
			head["log"] = log
	return head


## Alle lagringer, nyeste først: {path, name, saved_at, tick, …}
static func list() -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for file in DirAccess.get_files_at(dir()):
		if not file.ends_with(".sots"):
			continue
		var path := dir() + file
		var head := _read_head(FileAccess.open_compressed(path, FileAccess.READ, FileAccess.COMPRESSION_ZSTD))
		if head.is_empty():
			continue
		head["path"] = path
		head["name"] = "Autosave" if file == AUTOSAVE else file.get_basename()
		out.append(head)
	out.sort_custom(func(a, b): return a["saved_at"] > b["saved_at"])
	return out


## Nyeste lagring, eller {} om det ikke finnes noen
static func latest() -> Dictionary:
	var all := list()
	return all[0] if not all.is_empty() else {}


## Filnavn for en manuell lagring: navnet spilleren ga (tegn som ikke kan stå i filnavn fjernes), ellers dato og tid
## («2026-12-09 14.03.22.sots»). Samme navn igjen skriver over lagringen.
static func new_path(name := "") -> String:
	var clean := ""
	for ch in name.strip_edges():
		if not ch in "/\\:*?\"<>|":
			clean += ch
	clean = clean.strip_edges().left(60)
	if clean == "" or clean + ".sots" == AUTOSAVE:
		clean = Time.get_datetime_string_from_system(false, true).replace(":", ".")
	return dir() + clean + ".sots"


## Sletter en lagring (ikke autolagringen)
static func remove(path: String) -> bool:
	path = real_path(path)
	if path.get_file() == AUTOSAVE or not path.begins_with(dir()):
		return false
	return DirAccess.remove_absolute(path) == OK


## «Vår, dag 3 – år 2» fra tick (samme kalender som simuleringen: 24 000 tick per år, 365 dager)
static func describe(info: Dictionary) -> String:
	var tick: int = info.get("tick", 0)
	var year := tick / 24000
	var day := int(float(tick % 24000) * 365.0 / 24000.0)
	return "%s – year %d, day %d (%s)" % [info.get("name", ""), year + 1, day + 1, info.get("saved_at", "")]
