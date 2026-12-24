#include "sots/buildings.hpp"

#include <algorithm>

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
        {"lager", "Stockpile", 6, 6, 0, 0, 0, true, 0, 40, 0},
        {"tommerhogst", "Woodcutter's camp", 2, 2, 6, 200, 4, false, 40, 0, 0},
        [] {
            BuildingType h{"tommerhus", "Log house", 3, 3, 20, 600, 0, false, 0, 0, 1};
            h.firewood_capacity = 20;
            h.beds = 8;
            return h;
        }(),
        [] {
            BuildingType a{"aker", "Field", 8, 8, 0, 0, 4, true, 0, 0, 0};
            a.field = true;
            a.crop_days = 80;
            a.sow_ticks = 20;
            a.harvest_ticks = 20;
            a.yield_per_tile = 16;
            a.stack_capacity = 200;
            return a;
        }(),
        [] {
            BuildingType v{"vedskjul", "Woodshed", 2, 2, 4, 150, 2, false, 0, 0, 0};
            v.firewood_per_timber = 4;
            v.chop_ticks = 120;
            v.timber_capacity = 4;
            v.firewood_capacity = 40;
            return v;
        }(),
        [] {
            BuildingType q{"steinbrudd", "Quarry", 3, 3, 8, 300, 4, false, 0, 0, 0};
            q.quarry = true;
            q.quarry_ticks = 120;
            q.stack_capacity = 30;
            return q;
        }(),
        [] {
            // Spilletest: hus som folk går rundt – de leverer og henter ved veggen (som før var de gåbare)
            BuildingType k{"kornlave", "Granary", 5, 4, 24, 800, 0, false, 0, 60, 0};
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
            BuildingType m{"slatteng", "Hay meadow", 8, 8, 0, 0, 4, true, 0, 0, 0};
            m.field = true;
            m.meadow = true;
            m.crop_days = 60;
            m.harvest_ticks = 20;
            m.yield_per_tile = 4;
            m.stack_capacity = 200;
            return m;
        }(),
        [] {
            BuildingType f{"fjos", "Cowshed", 4, 3, 20, 500, 2, false, 0, 0, 0};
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
            BuildingType b{"bro", "Bridge", 1, 4, 8, 100, 2, false, 0, 0, 0};   // M13: 2 tømmer og 25 arbeid per rute
            b.bridge = true;
            return b;
        }(),
        [] {
            BuildingType f{"fiskebu", "Fishing hut", 2, 2, 6, 150, 2, false, 0, 0, 0};   // M14
            f.fishery = true;
            f.fish_ticks = 60;
            f.stack_capacity = 20;
            return f;
        }(),
        [] {   // M19: voller av stein (ingen tømmer: forfaller ikke)
            BuildingType v{"flomvoll", "Flood bank", 1, 4, 0, 120, 2, false, 0, 0, 0};
            v.cost_stone = 4;
            v.min_w = 1; v.max_w = 2; v.min_h = 2; v.max_h = 12;
            v.guard = 1;
            v.guard_reach = 6;
            return v;
        }(),
        [] {
            BuildingType v{"skredvoll", "Slide wall", 1, 4, 0, 200, 2, false, 0, 0, 0};
            v.cost_stone = 6;
            v.min_w = 1; v.max_w = 2; v.min_h = 2; v.max_h = 10;
            v.guard = 2;
            v.guard_reach = 8;
            return v;
        }(),
        [] {   // M22: utforskerne leter etter ressurser i dalen
            BuildingType u{"utforskerbu", "Explorer's hut", 2, 2, 8, 200, 2, false, 0, 0, 0};
            u.explorer = true;
            return u;
        }(),
        [] {   // M23: gravplassen legges ut av bygda selv
            BuildingType g{"gravplass", "Graveyard", 5, 5, 0, 0, 0, true, 0, 0, 0};
            g.graveyard = true;
            g.auto_place = true;
            return g;
        }(),
        [] {   // M26: kvernhus ved en bekk med fall
            BuildingType k{"kvernhus", "Watermill", 2, 2, 6, 120, 2, false, 0, 0, 0};
            k.mill = true;
            k.mill_ticks = 120;
            k.mill_batch = 5;
            k.mill_yield = 6;
            k.mill_in_capacity = 20;
            k.stack_capacity = 30;
            return k;
        }(),
        [] {   // M27: sagbruk (oppgangssag) ved en bekk med fall
            BuildingType s{"sagbruk", "Sawmill", 3, 2, 10, 200, 2, false, 0, 0, 0};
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
            BuildingType q{"malmgrop", "Ore pit", 2, 2, 4, 150, 3, false, 0, 0, 0};
            q.quarry = true;
            q.quarry_good = Good::Ore;
            q.quarry_ticks = 60;
            q.stack_capacity = 20;
            return q;
        }(),
        [] {   // M28: blesterovn – 2 myrmalm blir 1 jern
            BuildingType o{"blesterovn", "Bloomery", 2, 2, 2, 200, 2, false, 0, 0, 0};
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
            o.mill_extra = Good::Charcoal;   // M49: 2 myrmalm + 2 kull → 1 jern
            o.mill_extra_n = 2;
            return o;
        }(),
        [] {   // M29: jegerbu i skog og fjell med vilt
            BuildingType j{"jegerbu", "Hunter's hut", 2, 2, 6, 150, 2, false, 0, 0, 0};
            j.fishery = true;
            j.hunt = true;
            j.fish_ticks = 100;
            j.stack_capacity = 20;
            return j;
        }(),
        [] {   // M30: linåker – sås og høstes som åkeren, gir lin
            BuildingType a{"linaker", "Flax field", 8, 8, 0, 0, 4, true, 0, 0, 0};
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
            BuildingType v{"vevstue", "Weaving house", 2, 2, 8, 200, 2, false, 0, 0, 0};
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
            BuildingType f{"sauefjos", "Sheep shed", 4, 3, 12, 300, 1, false, 0, 0, 0};
            f.cows_capacity = 12;
            f.sheep = true;
            f.animal = Animal::Sheep;
            f.hay_capacity = 40;
            f.stack_capacity = 30;
            return f;
        }(),
        [] {   // M33: skjerp – en grop som graves for å finne skjulte forekomster
            BuildingType s{"skjerp", "Test pit", 1, 1, 2, 120, 0, false, 0, 0, 0};
            s.prospect = 12;
            return s;
        }(),
        [] {   // M34: naust – båt ved sjøen, fisker i kystvannet og på banken utenfor
            BuildingType n{"naust", "Boathouse", 3, 2, 14, 300, 2, false, 0, 0, 0};
            n.fishery = true;
            n.boat = true;
            n.fish_ticks = 60;
            n.stack_capacity = 30;
            return n;
        }(),
        [] {   // M35: geitefjøs – geiter eter lite høy og gir litt ost
            BuildingType f{"geitefjos", "Goat shed", 3, 3, 10, 250, 1, false, 0, 0, 0};
            f.cows_capacity = 12;
            f.animal = Animal::Goat;
            f.hay_capacity = 40;
            f.milk_ticks = 40;
            f.stack_capacity = 20;
            return f;
        }(),
        [] {   // M35: grisehus – griser formerer seg raskt og slaktes om høsten
            BuildingType f{"grisehus", "Pigsty", 3, 2, 8, 200, 0, false, 0, 0, 0};
            f.cows_capacity = 10;
            f.animal = Animal::Pig;
            f.hay_capacity = 20;
            return f;
        }(),
        [] {   // M35: stall – hester gjør åkerarbeidet raskere
            BuildingType f{"stall", "Stable", 3, 3, 12, 300, 0, false, 0, 0, 0};
            f.cows_capacity = 4;
            f.animal = Animal::Horse;
            f.hay_capacity = 40;
            return f;
        }(),
        [] {   // M39: handelsbu – kjøpmannen fra nabolandet kommer hit om sommeren
            BuildingType t{"handelsbu", "Trading post", 3, 2, 14, 300, 0, false, 0, 0, 0};
            t.trade = true;
            return t;   // v1.05: ren tømmerbu, så daler uten sagbruk også kan handle
        }(),
        [] {   // M40: kirke – humør til dem som bor innen church_reach
            BuildingType t{"kirke", "Church", 5, 4, 40, 1500, 0, false, 0, 0, 0};
            t.cost_stone = 20;
            t.church = true;
            t.cost_planks = 30;   // M42
            return t;
        }(),
        [] {   // M42: våningshus – større, bordkledd hus med flere senger
            BuildingType h{"vaningshus", "Farmhouse", 4, 4, 24, 900, 0, false, 0, 0, 1};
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
        {"tommer", "Timber", 4, 1, 1.0f},
        {"ved", "Firewood", 2, 4, 0.5f},
        {"korn", "Grain", 1, 5, 1.0f},
        {"stein", "Stone", 3, 2, 0.5f},
        {"hoy", "Hay", 2, 4, 0.5f},
        {"ost", "Cheese", 1, 4, 3.0f},
        {"gras", "Grass", 2, 4, 0.0f},
        {"fisk", "Fish", 1, 4, 1.5f},   // M14
        {"mel", "Flour", 1, 5, 1.5f},     // M26
        {"bord", "Planks", 1, 6, 2.0f},   // M27
        {"myrmalm", "Bog ore", 3, 2, 1.0f},   // M28
        {"jern", "Iron", 2, 3, 8.0f},
        {"kjott", "Meat", 1, 4, 2.0f},       // M29
        {"lin", "Flax", 1, 5, 1.5f},           // M30
        {"klaer", "Clothes", 1, 4, 10.0f},
        {"ull", "Wool", 1, 5, 3.0f},   // M31
        {"skinn", "Hides", 1, 4, 4.0f},   // M35
        {"glass", "Glass", 1, 4, 4.0f},   // M42: kjøpes
        {"ovn", "Stove", 8, 1, 40.0f, 20, Freight::Cart},
        {"slamaskin", "Mower", 8, 1, 50.0f, 40, Freight::Cart},
        {"poteter", "Potatoes", 1, 5, 0.8f},   // M45
        {"torrfisk", "Stockfish", 1, 6, 8.f},   // M48
        {"kull", "Charcoal", 1, 6, 1.5f},   // M49
        {"tjaere", "Tar", 2, 2, 7.f},
        {"hund", "Herding dog", 4, 1, 15.f, 0, Freight::Walk},   // M52
        {"vogn", "Cart", 8, 1, 40.f, 40, Freight::Roll},   // M61
        {"klovsal", "Pack saddle", 2, 1, 15.f},
        {"hesterive", "Horse rake", 6, 1, 45.f, 30, Freight::Cart},   // M65: fra kjøpmannen
        {"stalplog", "Steel plough", 6, 1, 35.f, 20, Freight::Pack},
        {"treskeverk", "Threshing machine", 10, 1, 90.f, 80, Freight::Cart},
        {"redskap", "Hand tools", 1, 4, 6.f},   // M65: fra smia
        {"hestesko", "Horseshoes", 1, 4, 6.f},
    };
    return g;
}

int mask_area(int w, int h, const TileMask& mask) {
    if (mask.empty()) return w * h;
    int n = 0;
    for (uint8_t m : mask) n += m != 0;
    return n;
}

bool mask_has(int w, int h, const TileMask& mask, int dx, int dy) {
    if (dx < 0 || dy < 0 || dx >= w || dy >= h) return false;
    return mask.empty() || mask[static_cast<size_t>(dy) * w + dx] != 0;
}

TileMask normalize_mask(int w, int h, const TileMask& mask) {
    if (mask.size() != static_cast<size_t>(w) * h) return mask;
    for (uint8_t m : mask)
        if (!m) return mask;
    return {};
}

std::vector<TileRect> roof_parts(int w, int h, const TileMask& mask) {
    if (mask.empty() || mask_area(w, h, mask) == w * h) return {{0, 0, w, h}};
    if (mask.size() != static_cast<size_t>(w) * h) return {};
    auto full = [&](const TileRect& r) {
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                if (!mask_has(w, h, mask, x, y)) return false;
        return true;
    };
    const int area = mask_area(w, h, mask);
    std::vector<TileRect> best;
    int best_main = 0;
    // Hoveddelen R prøves i alle størrelser; resten må være én fløy W som ligger inntil R og innenfor R sin side
    for (int ry = 0; ry < h; ++ry)
        for (int rx = 0; rx < w; ++rx)
            for (int rh = 2; ry + rh <= h; ++rh)
                for (int rw = 2; rx + rw <= w; ++rw) {
                    const TileRect r{rx, ry, rw, rh};
                    if (rw * rh <= best_main || rw * rh >= area || !full(r)) continue;
                    // Resten: omsluttende rektangel
                    int x0 = w, y0 = h, x1 = -1, y1 = -1;
                    for (int y = 0; y < h; ++y)
                        for (int x = 0; x < w; ++x) {
                            if (!mask_has(w, h, mask, x, y)) continue;
                            if (x >= rx && x < rx + rw && y >= ry && y < ry + rh) continue;
                            x0 = std::min(x0, x); y0 = std::min(y0, y);
                            x1 = std::max(x1, x); y1 = std::max(y1, y);
                        }
                    const TileRect wing{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
                    if (wing.w < 2 || wing.h < 2 || wing.w * wing.h + rw * rh != area || !full(wing)) continue;
                    const bool below = wing.y == ry + rh, above = wing.y + wing.h == ry;
                    const bool right = wing.x == rx + rw, left = wing.x + wing.w == rx;
                    const bool along_x = wing.x >= rx && wing.x + wing.w <= rx + rw;
                    const bool along_y = wing.y >= ry && wing.y + wing.h <= ry + rh;
                    if (!(((below || above) && along_x) || ((right || left) && along_y))) continue;
                    best = {r, wing};
                    best_main = rw * rh;
                }
    return best;
}

int shape_problem(const BuildingType& t, int w, int h, const TileMask& mask) {
    if (mask.empty()) return 0;
    if (w <= 0 || h <= 0 || mask.size() != static_cast<size_t>(w) * h) return 1;
    if (mask_area(w, h, mask) == w * h) return 0;
    // Fotavtrykket er det minste rektangelet rundt tomta
    bool top = false, bottom = false, left = false, right = false;
    for (int k = 0; k < w; ++k) { top = top || mask[k]; bottom = bottom || mask[static_cast<size_t>(h - 1) * w + k]; }
    for (int k = 0; k < h; ++k) { left = left || mask[static_cast<size_t>(k) * w]; right = right || mask[static_cast<size_t>(k) * w + w - 1]; }
    if (!(top && bottom && left && right)) return 2;
    // Sammenhengende (fire naboer)
    std::vector<int> stack;
    std::vector<uint8_t> seen(mask.size(), 0);
    for (size_t i = 0; i < mask.size() && stack.empty(); ++i)
        if (mask[i]) { stack.push_back(static_cast<int>(i)); seen[i] = 1; }
    int reached = 0;
    while (!stack.empty()) {
        const int i = stack.back();
        stack.pop_back();
        ++reached;
        const int x = i % w, y = i / w;
        const int nx[4] = {x - 1, x + 1, x, x}, ny[4] = {y, y, y - 1, y + 1};
        for (int k = 0; k < 4; ++k) {
            if (!mask_has(w, h, mask, nx[k], ny[k])) continue;
            const size_t j = static_cast<size_t>(ny[k]) * w + nx[k];
            if (seen[j]) continue;
            seen[j] = 1;
            stack.push_back(static_cast<int>(j));
        }
    }
    if (reached != mask_area(w, h, mask)) return 3;
    switch (t.shape()) {
        case BuildingType::kShapeFree: return 0;
        case BuildingType::kShapeRoof: return roof_parts(w, h, mask).empty() ? 5 : 0;
        default: return 4;
    }
}

// v0.69: fotavtrykket til bygget b sammen med en ny tomt (x, y, w, h, mask)
void union_footprint(const Building& b, int x, int y, int w, int h, const TileMask* mask, int& ux, int& uy,
                            int& uw, int& uh, TileMask& um) {
    ux = std::min(b.x, x);
    uy = std::min(b.y, y);
    uw = std::max(b.x + b.w, x + w) - ux;
    uh = std::max(b.y + b.h, y + h) - uy;
    um.assign(static_cast<size_t>(uw) * uh, 0);
    for (int yy = uy; yy < uy + uh; ++yy)
        for (int xx = ux; xx < ux + uw; ++xx) {
            const bool in_new = xx >= x && yy >= y && xx < x + w && yy < y + h &&
                                (!mask || mask_has(w, h, *mask, xx - x, yy - y));
            um[static_cast<size_t>(yy - uy) * uw + xx - ux] = in_new || b.covers(xx, yy) ? 1 : 0;
        }
}

bool placement_ok(const Valley& v, const Grid<uint8_t>& objects, const GridI& occupied, const GridI& regions,
                  const std::vector<int>& region_sizes, int min_region, float max_slope,
                  const BuildingType& t, int x, int y, int w, int h, int home_region, const TileMask* mask) {
    if (x < 0 || y < 0 || x + w > v.w || y + h > v.h) return false;
    if (mask && shape_problem(t, w, h, *mask) != 0) return false;
    int region = -2;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            if (mask && !mask_has(w, h, *mask, xx - x, yy - y)) continue;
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
