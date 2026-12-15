#include "sots/buildings.hpp"

#include "sots/objects.hpp"
#include "sots/valley.hpp"

namespace sots {

namespace {
// M11: størrelsesgrenser (bredde og dybde); typer som ikke står her, har fast størrelse
std::vector<BuildingType> with_sizes(std::vector<BuildingType> v) {
    struct Range { const char* id; int min_w, max_w, min_h, max_h; };
    static const Range ranges[] = {
        {"lager", 4, 10, 4, 10}, {"tommerhus", 3, 6, 3, 5}, {"aker", 4, 12, 4, 12}, {"linaker", 4, 12, 4, 12}, {"vedskjul", 2, 3, 2, 3},
        {"kornlave", 4, 8, 3, 6}, {"stabbur", 2, 3, 2, 3}, {"slatteng", 4, 12, 4, 12}, {"fjos", 3, 6, 3, 5},
        {"hesje", 1, 1, 2, 8}, {"seter", 3, 5, 3, 4}, {"bro", 1, 2, 2, 16},
        {"vaningshus", 4, 7, 4, 6},   // M42
    };
    for (BuildingType& t : v) {
        t.min_w = t.max_w = t.w;
        t.min_h = t.max_h = t.h;
        for (const Range& r : ranges)
            if (t.id == r.id) { t.min_w = r.min_w; t.max_w = r.max_w; t.min_h = r.min_h; t.max_h = r.max_h; }
        // M25: byggevalg (som i buildings.json); de andre får bare grunnmur
        struct Opt { const char* id; int options; };
        static const Opt opts[] = {
            {"tommerhus", kOptFoundation | kOptStone | kOptFloors | kOptPlanks}, {"vedskjul", kOptFoundation | kOptStone},
            {"kornlave", kOptStone | kOptFloors}, {"stabbur", kOptStone | kOptFloors},
            {"fjos", kOptFoundation | kOptStone | kOptFloors | kOptManure}, {"fiskebu", kOptFoundation | kOptStone},
            {"utforskerbu", kOptFoundation | kOptStone},
            {"kvernhus", kOptFoundation | kOptStone}, {"sagbruk", kOptFoundation | kOptStone}, {"jegerbu", kOptFoundation | kOptStone},
            {"vevstue", kOptFoundation | kOptStone}, {"naust", kOptFoundation | kOptStone},
            {"geitefjos", kOptFoundation | kOptStone}, {"grisehus", kOptFoundation | kOptStone}, {"stall", kOptFoundation | kOptStone},
            {"handelsbu", kOptFoundation | kOptStone}, {"kirke", kOptFoundation | kOptStone},
            {"vaningshus", kOptFoundation | kOptFloors},   // M42: alltid bordkledd
        };
        for (const Opt& o : opts)
            if (t.id == o.id) t.options = o.options;
    }
    return v;
}
}  // namespace

const std::vector<BuildingType>& default_building_types() {
    static const std::vector<BuildingType> t = with_sizes({
        {"lager", "Lager", 6, 6, 0, 0, 0, true, 0, 40, 0},
        {"tommerhogst", "Tømmerhogst", 2, 2, 6, 200, 4, false, 40, 0, 0},
        [] {
            BuildingType h{"tommerhus", "Tømmerhus", 3, 3, 20, 600, 0, false, 0, 0, 1};
            h.firewood_capacity = 20;
            h.beds = 8;
            return h;
        }(),
        [] {
            BuildingType a{"aker", "Åker", 8, 8, 0, 0, 4, true, 0, 0, 0};
            a.field = true;
            a.crop_days = 80;
            a.sow_ticks = 20;
            a.harvest_ticks = 20;
            a.yield_per_tile = 16;
            a.stack_capacity = 200;
            return a;
        }(),
        [] {
            BuildingType v{"vedskjul", "Vedskjul", 2, 2, 4, 150, 2, false, 0, 0, 0};
            v.firewood_per_timber = 4;
            v.chop_ticks = 120;
            v.timber_capacity = 4;
            v.firewood_capacity = 40;
            return v;
        }(),
        [] {
            BuildingType q{"steinbrudd", "Steinbrudd", 3, 3, 8, 300, 4, false, 0, 0, 0};
            q.quarry = true;
            q.quarry_ticks = 120;
            q.stack_capacity = 30;
            return q;
        }(),
        [] {
            // Spilletest: hus som folk går rundt – de leverer og henter ved veggen (som før var de gåbare)
            BuildingType k{"kornlave", "Kornlåve", 5, 4, 24, 800, 0, false, 0, 60, 0};
            k.cost_stone = 12;
            k.accepts = {Good::Grain, Good::Hay, Good::Flour};   // M9: høyet ligger i låven; M26: mel
            k.spoil_factor = 0.2f;
            return k;
        }(),
        [] {
            BuildingType s{"stabbur", "Stabbur", 2, 2, 10, 400, 0, false, 0, 60, 0};
            s.cost_stone = 6;
            s.accepts = {Good::Grain, Good::Flour, Good::Meat};   // M29: kjøtt i stabburet
            s.spoil_factor = 0.f;
            return s;
        }(),
        [] {
            BuildingType m{"slatteng", "Slåtteng", 8, 8, 0, 0, 4, true, 0, 0, 0};
            m.field = true;
            m.meadow = true;
            m.crop_days = 60;
            m.harvest_ticks = 20;
            m.yield_per_tile = 4;
            m.stack_capacity = 200;
            return m;
        }(),
        [] {
            BuildingType f{"fjos", "Fjøs", 4, 3, 20, 500, 2, false, 0, 0, 0};
            f.cows_capacity = 6;
            f.hay_capacity = 60;
            f.milk_ticks = 60;
            f.stack_capacity = 20;
            return f;
        }(),
        [] {
            BuildingType r{"hesje", "Hesje", 1, 4, 2, 40, 0, false, 0, 0, 0};
            r.hay_rack = true;
            r.hay_capacity = 40;
            return r;
        }(),
        [] {
            BuildingType s{"seter", "Seter", 3, 3, 12, 400, 2, false, 0, 0, 0};   // M12
            s.seter = true;
            s.cows_capacity = 8;
            s.milk_ticks = 60;
            s.stack_capacity = 30;
            return s;
        }(),
        [] {
            BuildingType b{"bro", "Bro", 1, 4, 8, 100, 2, false, 0, 0, 0};   // M13: 2 tømmer og 25 arbeid per rute
            b.bridge = true;
            return b;
        }(),
        [] {
            BuildingType f{"fiskebu", "Fiskebu", 2, 2, 6, 150, 2, false, 0, 0, 0};   // M14
            f.fishery = true;
            f.fish_ticks = 60;
            f.stack_capacity = 20;
            return f;
        }(),
        [] {   // M19: voller av stein (ingen tømmer: forfaller ikke)
            BuildingType v{"flomvoll", "Flomvoll", 1, 4, 0, 120, 2, false, 0, 0, 0};
            v.cost_stone = 4;
            v.min_w = 1; v.max_w = 2; v.min_h = 2; v.max_h = 12;
            v.guard = 1;
            v.guard_reach = 6;
            return v;
        }(),
        [] {
            BuildingType v{"skredvoll", "Skredvoll", 1, 4, 0, 200, 2, false, 0, 0, 0};
            v.cost_stone = 6;
            v.min_w = 1; v.max_w = 2; v.min_h = 2; v.max_h = 10;
            v.guard = 2;
            v.guard_reach = 8;
            return v;
        }(),
        [] {   // M22: utforskerne leter etter ressurser i dalen
            BuildingType u{"utforskerbu", "Utforskerbu", 2, 2, 8, 200, 2, false, 0, 0, 0};
            u.explorer = true;
            return u;
        }(),
        [] {   // M23: gravplassen legges ut av bygda selv
            BuildingType g{"gravplass", "Gravplass", 5, 5, 0, 0, 0, true, 0, 0, 0};
            g.graveyard = true;
            g.auto_place = true;
            return g;
        }(),
        [] {   // M26: kvernhus ved en bekk med fall
            BuildingType k{"kvernhus", "Kvernhus", 2, 2, 6, 120, 2, false, 0, 0, 0};
            k.mill = true;
            k.mill_ticks = 120;
            k.mill_batch = 5;
            k.mill_yield = 6;
            k.mill_in_capacity = 20;
            k.stack_capacity = 30;
            return k;
        }(),
        [] {   // M27: sagbruk (oppgangssag) ved en bekk med fall
            BuildingType s{"sagbruk", "Sagbruk", 3, 2, 10, 200, 2, false, 0, 0, 0};
            s.mill = true;
            s.mill_in = Good::Timber;
            s.mill_out = Good::Planks;
            s.mill_ticks = 90;
            s.mill_batch = 1;
            s.mill_yield = 4;
            s.mill_in_capacity = 6;
            s.stack_capacity = 40;
            return s;
        }(),
        [] {   // M28: malmgrop i myr (eller på en funnet myrmalmforekomst)
            BuildingType q{"malmgrop", "Malmgrop", 2, 2, 4, 150, 3, false, 0, 0, 0};
            q.quarry = true;
            q.quarry_good = Good::Ore;
            q.quarry_ticks = 60;
            q.stack_capacity = 20;
            return q;
        }(),
        [] {   // M28: blesterovn – 2 myrmalm blir 1 jern
            BuildingType o{"blesterovn", "Blesterovn", 2, 2, 2, 200, 2, false, 0, 0, 0};
            o.cost_stone = 6;
            o.mill = true;
            o.mill_water = false;
            o.mill_in = Good::Ore;
            o.mill_out = Good::Iron;
            o.mill_ticks = 200;
            o.mill_batch = 2;
            o.mill_yield = 1;
            o.mill_in_capacity = 8;
            o.stack_capacity = 20;
            return o;
        }(),
        [] {   // M29: jegerbu i skog og fjell med vilt
            BuildingType j{"jegerbu", "Jegerbu", 2, 2, 6, 150, 2, false, 0, 0, 0};
            j.fishery = true;
            j.hunt = true;
            j.fish_ticks = 100;
            j.stack_capacity = 20;
            return j;
        }(),
        [] {   // M30: linåker – sås og høstes som åkeren, gir lin
            BuildingType a{"linaker", "Linåker", 8, 8, 0, 0, 4, true, 0, 0, 0};
            a.field = true;
            a.field_crop = Good::Flax;
            a.crop_days = 80;
            a.sow_ticks = 20;
            a.harvest_ticks = 20;
            a.yield_per_tile = 6;
            a.stack_capacity = 200;
            return a;
        }(),
        [] {   // M30: vevstue – 3 lin blir 1 klær
            BuildingType v{"vevstue", "Vevstue", 2, 2, 8, 200, 2, false, 0, 0, 0};
            v.mill = true;
            v.mill_water = false;
            v.mill_in = Good::Flax;
            v.mill_out = Good::Clothes;
            v.mill_ticks = 150;
            v.mill_batch = 3;
            v.mill_yield = 1;
            v.mill_in_capacity = 9;
            v.stack_capacity = 20;
            v.mill_alt = true;   // M31: ull når det ikke er lin
            v.mill_in2 = Good::Wool;
            v.mill_alt3 = true;   // M35: skinn når det verken er lin eller ull
            v.mill_in3 = Good::Hide;
            return v;
        }(),
        [] {   // M31: sauefjøs – sauer som eter lite høy, lammer og klippes for ull
            BuildingType f{"sauefjos", "Sauefjøs", 4, 3, 12, 300, 1, false, 0, 0, 0};
            f.cows_capacity = 12;
            f.sheep = true;
            f.animal = Animal::Sheep;
            f.hay_capacity = 40;
            f.stack_capacity = 30;
            return f;
        }(),
        [] {   // M33: skjerp – en grop som graves for å finne skjulte forekomster
            BuildingType s{"skjerp", "Skjerp", 1, 1, 2, 120, 0, false, 0, 0, 0};
            s.prospect = 12;
            return s;
        }(),
        [] {   // M34: naust – båt ved sjøen, fisker i kystvannet og på banken utenfor
            BuildingType n{"naust", "Naust", 3, 2, 14, 300, 2, false, 0, 0, 0};
            n.fishery = true;
            n.boat = true;
            n.fish_ticks = 60;
            n.stack_capacity = 30;
            return n;
        }(),
        [] {   // M35: geitefjøs – geiter eter lite høy og gir litt ost
            BuildingType f{"geitefjos", "Geitefjøs", 3, 3, 10, 250, 1, false, 0, 0, 0};
            f.cows_capacity = 12;
            f.animal = Animal::Goat;
            f.hay_capacity = 40;
            f.milk_ticks = 40;
            f.stack_capacity = 20;
            return f;
        }(),
        [] {   // M35: grisehus – griser formerer seg raskt og slaktes om høsten
            BuildingType f{"grisehus", "Grisehus", 3, 2, 8, 200, 0, false, 0, 0, 0};
            f.cows_capacity = 10;
            f.animal = Animal::Pig;
            f.hay_capacity = 20;
            return f;
        }(),
        [] {   // M35: stall – hester gjør åkerarbeidet raskere
            BuildingType f{"stall", "Stall", 3, 3, 12, 300, 0, false, 0, 0, 0};
            f.cows_capacity = 4;
            f.animal = Animal::Horse;
            f.hay_capacity = 40;
            return f;
        }(),
        [] {   // M39: handelsbu – kjøpmannen fra nabolandet kommer hit om sommeren
            BuildingType t{"handelsbu", "Handelsbu", 3, 2, 10, 300, 0, false, 0, 0, 0};
            t.trade = true;
            t.cost_planks = 8;   // M42
            return t;
        }(),
        [] {   // M40: kirke – humør til dem som bor innen church_reach
            BuildingType t{"kirke", "Kirke", 5, 4, 40, 1500, 0, false, 0, 0, 0};
            t.cost_stone = 20;
            t.church = true;
            t.cost_planks = 30;   // M42
            return t;
        }(),
        [] {   // M42: våningshus – større, bordkledd hus med flere senger
            BuildingType h{"vaningshus", "Våningshus", 4, 4, 24, 900, 0, false, 0, 0, 1};
            h.firewood_capacity = 24;
            h.beds = 12;
            h.fine = true;
            return h;
        }(),
    });
    return t;
}

const std::vector<GoodType>& default_goods() {
    static const std::vector<GoodType> g = {
        {"tommer", "Tømmer", 4, 1, 1.0f},
        {"ved", "Ved", 2, 4, 0.5f},
        {"korn", "Korn", 1, 5, 1.0f},
        {"stein", "Stein", 3, 2, 0.5f},
        {"hoy", "Høy", 2, 4, 0.5f},
        {"ost", "Ost", 1, 4, 3.0f},
        {"gras", "Gras", 2, 4, 0.0f},
        {"fisk", "Fisk", 1, 4, 1.5f},   // M14
        {"mel", "Mel", 1, 5, 1.5f},     // M26
        {"bord", "Bord", 1, 6, 2.0f},   // M27
        {"myrmalm", "Myrmalm", 3, 2, 1.0f},   // M28
        {"jern", "Jern", 2, 3, 8.0f},
        {"kjott", "Kjøtt", 1, 4, 2.0f},       // M29
        {"lin", "Lin", 1, 5, 1.5f},           // M30
        {"klaer", "Klær", 1, 4, 10.0f},
        {"ull", "Ull", 1, 5, 3.0f},   // M31
        {"skinn", "Skinn", 1, 4, 4.0f},   // M35
        {"glass", "Glass", 1, 4, 4.0f},   // M42: kjøpes
        {"ovn", "Vedovn", 8, 1, 40.0f},
        {"slamaskin", "Slåmaskin", 8, 1, 50.0f},
    };
    return g;
}

bool placement_ok(const Valley& v, const Grid<uint8_t>& objects, const GridI& occupied, const GridI& regions,
                  const std::vector<int>& region_sizes, int min_region, float max_slope,
                  const BuildingType& t, int x, int y, int w, int h, int home_region) {
    if (x < 0 || y < 0 || x + w > v.w || y + h > v.h) return false;
    int region = -2;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            size_t i = static_cast<size_t>(yy) * v.w + xx;
            if (v.ocean[i] || v.lake[i] || v.river[i]) return false;
            uint8_t g = v.ground[i];
            if (g == kGOcean || g == kGLake || g == kGRiver || g == kGIce) return false;
            // M8: et steinbrudd kan stå over steinblokker (de ryddes); blokkene har ingen region
            const bool boulder = object_kind(objects[i]) == kOBoulder;
            if (boulder && !t.quarry) return false;
            if (v.slope[i] > max_slope) return false;
            if (occupied[i] >= 0) return false;
            if (boulder) continue;
            int r = regions[i];
            if (r < 0) return false;
            if (region == -2) region = r;
            else if (r != region) return false;
        }
    // M13: bygdas område er alltid stort nok (ny merking gir ekte størrelser, der bygg ikke teller)
    return region >= 0 && (region == home_region || region_sizes[region] >= min_region);
}

}  // namespace sots
