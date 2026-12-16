class_name Words
extends RefCounted
## Engelske visningsnavn for nøkler som kommer fra kartgeneratoren og som må beholdes som de er
## (grunnformer og spesialformer i shapes.json og world.cpp er en del av seed-kontrakten og lagringene).

const SHAPES := {
	"rett kyst": "straight coast",
	"diagonal": "diagonal coast",
	"stor bukt": "great bay",
	"sørvesthalvøy": "southwest peninsula",
	"nordkapp": "north cape",
	"smal midje": "narrow waist",
}

const FEATURES := {
	"skjærgård": "skerries",
	"store innsjøer": "great lakes",
	"høyfjellsvidde": "high plateau",
}


## Grunnformens navn på engelsk (ukjente navn vises som de er)
static func shape(key: String) -> String:
	return SHAPES.get(key, key)


static func feature(key: String) -> String:
	return FEATURES.get(key, key)


## Liste med spesialformer på engelsk
static func features(keys: Array) -> Array:
	var out := []
	for k in keys:
		out.append(feature(String(k)))
	return out
