// Navn og småfunksjoner som deles av bindingsfilene for SotsSettlement (settlement_*.cpp)
#pragma once
#include "sots_settlement.h"

#include "town_dict.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/core/class_db.hpp>
#include "sots/world.hpp"   // M32: regionnavn for genfrekvensene

namespace godot {

// M25/M45: navnene på byggevalgene i buildings.json
inline int option_bit(const String& n) {
    static const char* names[] = {"grunnmur", "stein", "etasjer", "mokkakjeller", "bord", "kjeller", "tak", "steingjerde",
                                  "grofting", "steinrydding", "hoyloft", "lavebro", "rask", "svalgang", "peis", "kove",
                                  "utedo", "oppgradering", "kalving", "gjodselkum", "treske", "torkeloft", "kornhesje", "pynt", "tjaerebredd"};
    for (int k = 0; k < 25; ++k)
        if (n == names[k]) return 1 << k;
    return 0;
}

inline std::string utf8(const String& s) { return s.utf8().get_data(); }
inline String gstr(const std::string& s) { return String::utf8(s.c_str()); }
inline const char* const kStateNames[] = {"idle", "waiting for a path", "walking", "working", "dead"};
inline const char* const kSeasonNames[] = {"spring", "summer", "autumn", "winter"};
inline const int kSeasonStart[] = {0, 60, 150, 210};
inline const char* const kSeasonEvents[] = {"Spring has come", "Summer has come", "Autumn has come", "Winter has come"};
// M37: nabodalenes retninger (som kNeighbourDx/Dy)
inline const char* const kDirNames[] = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
inline const char* const kDeathCauses[] = {"", "hunger", "cold", "hunger and cold", "old age", "moved away", "avalanche", "landslide", "rockfall", "fire", "sickness", "drowning"};   // M57: gjennom isen   // M36, M47   // M16: flyttet, M17: snøskred
inline const char* const kGoodKeys[] = {"tommer", "ved", "korn", "stein", "hoy", "ost", "gras", "fisk", "mel", "bord", "myrmalm", "jern", "kjott", "lin", "klaer", "ull", "skinn", "glass", "ovn", "slamaskin", "poteter", "torrfisk", "kull", "tjaere", "hund", "vogn", "klovsal", "hesterive", "stalplog", "treskeverk", "redskap", "hestesko"};
// M35: dyreartene (sots::Animal): nøkkel, entall, flertall, unge (entall/flertall), bygg
inline const char* const kAnimalKeys[] = {"ku", "sau", "geit", "gris", "hest"};
inline const char* const kAnimalOne[] = {"a cow", "a sheep", "a goat", "a pig", "a horse"};
inline const char* const kAnimalMany[] = {"cows", "sheep", "goats", "pigs", "horses"};
inline const char* const kYoungOne[] = {"A calf", "A lamb", "A kid", "A piglet", "A foal"};
inline const char* const kYoungMany[] = {" calves", " lambs", " kids", " piglets", " foals"};
inline const char* const kBarnNames[] = {"The cowshed", "The sheep shed", "The goat shed", "The pigsty", "The stable"};
static_assert(sizeof(kGoodKeys) / sizeof(kGoodKeys[0]) == sots::kGoodCount, "én nøkkel per vare");
// Varselgrenser for varsellinja og fargene: sulten/fryser før helsen faller
constexpr float kHungryAt = 0.9f, kFreezingAt = 0.25f;

inline int read_int(const Dictionary& d, const char* key, int def) { return d.get(key, def); }

// Navnet på stedet med denne tettsted-id-en
inline String town_name_of(const sots::Settlement& s, int town) {
    if (town < 0) return String("The merchant");
    for (const sots::TownLink& l : s.town_links())
        if (l.town == town) return gstr(l.info.name);
    return String("The town");
}

// M73: hva som mangler for å flytte en stor ting (HeavyMissing-biter), som en setning uten stor forbokstav
inline String heavy_reason(int bits) {
    static const std::pair<int, const char*> kWhy[] = {
        {sots::kMissDeepSnow, "the snow is too deep for horses"}, {sots::kMissHorse, "no horse"},
        {sots::kMissVehicle, "no cart"}, {sots::kMissRoom, "no store with room"},
        {sots::kMissStoreRoad, "no road from here to a store (or snow for a sled)"},
        {sots::kMissValleyRoad, "no road from the trading post to the edge of the valley"},
        {sots::kMissTownRoad, "no road on to the town"}, {sots::kMissQuay, "no quay"}};
    String s;
    for (const auto& w : kWhy)
        if (bits & w.first) s += (s.is_empty() ? String() : String(", ")) + String::utf8(w.second);
    return s;
}

// M76: titlene og utfallene fra res://data/cases.json, for hendelsesloggen (lest én gang)
struct CaseTexts {
    std::string title[sots::kCaseKinds], question[sots::kCaseKinds], done[sots::kCaseKinds][3];   // v1.14.2: done sier hva vedtaket fører til
};
inline const CaseTexts& case_texts() {
    static const CaseTexts t = [] {
        CaseTexts x;
        const String path = "res://data/cases.json";
        if (!FileAccess::file_exists(path)) return x;
        const Variant root = JSON::parse_string(FileAccess::get_file_as_string(path));
        if (root.get_type() != Variant::ARRAY) return x;
        const Array list = root;
        for (int i = 0; i < list.size(); ++i) {
            const Dictionary c = list[i];
            const std::string id = utf8(c.get("id", ""));
            for (int k = 1; k < sots::kCaseKinds; ++k) {
                if (id != sots::case_id(k)) continue;
                x.title[k] = utf8(c.get("title", ""));
                x.question[k] = utf8(c.get("question", ""));
                x.done[k][1] = utf8(Dictionary(c.get("a", Dictionary())).get("done", ""));
                x.done[k][2] = utf8(Dictionary(c.get("b", Dictionary())).get("done", ""));
            }
        }
        return x;
    }();
    return t;
}

}  // namespace godot
