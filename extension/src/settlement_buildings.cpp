// SotsSettlement – byggene: valg, plassering, kostnad, ombygging, åker og jord, og alt byggvinduet viser
#include "settlement_shared.h"

namespace godot {

String SotsSettlement::farm_name_of(int building) const {
    if (!ready() || building < 0 || building >= static_cast<int>(sim_->buildings().size())) return String();
    const sots::Building& b = sim_->buildings()[building];
    if (b.farm_name < 0) return String();
    const int cat = b.farm_name / 16, idx = b.farm_name % 16;
    String name;
    if (cat < static_cast<int>(farm_names_.size()) && idx < farm_names_[cat].size()) name = farm_names_[cat][idx];
    else name = String("Farm ") + String::num_int64(b.farm_name);
    if (b.farm_prefix > 0 && b.farm_prefix < farm_prefixes_.size()) name = farm_prefixes_[b.farm_prefix] + String(" ") + name;
    return name;
}

void SotsSettlement::demolish(int building_id) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_demolish(building_id);
}

String SotsSettlement::get_demolish_reason(int building_id) const {
    if (!ready()) return String::utf8("No settlement");
    return String::utf8(sim_->demolish_block_reason(building_id).c_str());
}

void SotsSettlement::buy_cow(int building_id) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_buy_cow(building_id);
}

// v0.86: valgene som kan legges til et ferdig bygg, med det de koster
Array SotsSettlement::get_refit_options(int building_id) const {
    Array out;
    if (!ready() || building_id < 0 || building_id >= static_cast<int>(sim_->buildings().size())) return out;
    const sots::Building& b = sim_->buildings()[building_id];
    const int allowed = sim_->refit_allowed(b);
    for (int bit = 1; bit < (1 << 25); bit <<= 1) {
        if (!(allowed & bit)) continue;
        const sots::BuildCost c = sim_->refit_cost(b, bit);
        Dictionary d;
        d["bit"] = bit;
        d["timber"] = c.timber;
        d["stone"] = c.stone;
        d["planks"] = c.planks;
        d["work"] = c.work;
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::refit(int building_id, int bits) {
    if (ready()) sim_->command_refit(building_id, bits);
}

void SotsSettlement::cancel_refit(int building_id) {
    if (ready()) sim_->command_cancel_refit(building_id);
}

String SotsSettlement::get_buy_cow_reason(int building_id) const {
    if (!ready()) return String::utf8("No settlement");
    const bool valid = building_id >= 0 && building_id < static_cast<int>(sim_->buildings().size());
    const sots::BuildingType* bt = valid ? &sim_->building_types()[sim_->buildings()[building_id].type] : nullptr;
    const int k = bt ? static_cast<int>(bt->animal) : 0;   // M31, M35: dyrearten
    switch (sim_->buy_cow_problem(building_id)) {
        case 0: return String();
        case 2: return String::utf8(kBarnNames[k]) + String::utf8(" is full");
        case 3: return String::utf8("Not enough grain in store (needs ") +
                       String::num_int64(bt ? sim_->animal_price(*bt) : sim_->params().cow_price) + ")";
        case 4: return String::utf8("No ") + String::utf8(kAnimalMany[k]) + String::utf8(" for sale in winter");
        default: return String::utf8("Only a finished cowshed can buy cows");
    }
}

int SotsSettlement::get_loose_cows() const { return ready() ? sim_->loose_cows() : 0; }

// Bare for tester og skjermbilder: byggetomt → ferdig
void SotsSettlement::debug_finish_building(int id) {
    if (ready() && id >= 0 && id < static_cast<int>(sim_->buildings().size())) sim_->debug_finish_building(id);
}

static const char* const kCropKeys[] = {"grain", "potatoes", "flax", "fallow", "rotate", "own"};   // M74: CropKind

void SotsSettlement::set_crop(int id, const String& crop) {
    if (!ready()) return;
    for (int k = 0; k <= sots::kCropOwn; ++k)
        if (crop == String(kCropKeys[k])) { sim_->command_set_crop(id, static_cast<uint8_t>(k)); return; }
    ERR_FAIL_MSG("SotsSettlement: ukjent vekst");
}

void SotsSettlement::debug_ripen(int id, bool on) { if (ready() && id >= 0 && id < static_cast<int>(sim_->buildings().size())) sim_->debug_ripen(id, on); }
void SotsSettlement::debug_set_soil(int id, float soil) { if (ready()) sim_->debug_set_soil(id, soil); }

Ref<Image> SotsSettlement::get_soil_image(float lo, float hi) const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const int w = sim_->valley().w, h = sim_->valley().h;
    PackedByteArray bytes;
    bool any = false;
    for (const sots::Building& b : sim_->buildings()) {
        const sots::BuildingType& t = sim_->building_types()[b.type];
        if (b.state != sots::BuildingState::Done || !t.field || t.meadow) continue;
        if (!any) { bytes.resize(static_cast<int64_t>(w) * h * 4); bytes.fill(0); any = true; }
        const uint8_t v = static_cast<uint8_t>(std::lround(255.f * std::clamp((b.soil - lo) / std::max(0.01f, hi - lo), 0.f, 1.f)));
        uint8_t* out = bytes.ptrw();
        for (int y = b.y; y < b.y + b.h; ++y)
            for (int x = b.x; x < b.x + b.w; ++x)
                if (b.covers(x, y)) {
                    uint8_t* p = out + (static_cast<int64_t>(y) * w + x) * 4;
                    p[0] = p[1] = p[2] = v;
                    p[3] = 255;
                }
    }
    return any ? Image::create_from_data(w, h, false, Image::FORMAT_RGBA8, bytes) : Ref<Image>();
}

void SotsSettlement::set_float_logs(int id, bool on) {   // M56
    if (ready()) sim_->command_set_float(id, on);
}

String SotsSettlement::building_label(int id) const {
    if (id < 0 || id >= static_cast<int>(sim_->buildings().size())) return String();
    const sots::Building& b = sim_->buildings()[id];
    return gstr(sim_->building_types()[b.type].name) + " " + String::num_int64(id + 1);
}

Array SotsSettlement::get_building_types() const {
    Array out;
    if (!ready()) return out;
    for (const sots::BuildingType& t : sim_->building_types()) {
        Dictionary d;
        d["id"] = gstr(t.id);
        d["name"] = gstr(t.name);
        d["w"] = t.w;
        d["h"] = t.h;
        d["min_w"] = t.lo_w();   // M11
        d["max_w"] = t.hi_w();
        d["min_h"] = t.lo_h();
        d["max_h"] = t.hi_h();
        d["cost_timber"] = t.cost_timber;
        d["cost_stone"] = t.cost_stone;
        d["slots"] = t.slots;
        d["field"] = t.field;
        d["walkable"] = t.walkable;
        d["meadow"] = t.meadow;
        d["cows_capacity"] = t.cows_capacity;
        d["hay_rack"] = t.hay_rack;   // M10
        d["foundation_ok"] = t.foundation_ok();   // M11
        d["options"] = t.allowed_options();       // M25: bitsett
        d["seter"] = t.seter;                     // M12
        d["bridge"] = t.bridge;                   // M13
        d["quay"] = t.quay;                       // M70
        d["fishery"] = t.fishery;                 // M14
        d["hunt"] = t.hunt;                       // M29
        d["sheep"] = t.sheep;                     // M31
        d["animal"] = kAnimalKeys[static_cast<int>(t.animal)];   // M35
        d["field_crop"] = kGoodKeys[static_cast<int>(t.field_crop)];   // M30
        d["mill"] = t.mill;                       // M26
        d["mill_water"] = t.mill_water;           // M28
        d["quarry_good"] = kGoodKeys[static_cast<int>(t.quarry_good)];
        d["explorer"] = t.explorer;               // M22
        d["prospect"] = t.prospect;               // M33
        d["boat"] = t.boat;                       // M34
        d["trade"] = t.trade;                     // M39
        d["church"] = t.church;                   // M40
        d["smithy"] = t.smithy;                   // M45
        d["school"] = t.school;
        d["thing_hall"] = t.thing_hall;
        d["well"] = t.well;   // M47
        d["fish_rack"] = t.fish_rack;   // M48
        d["pine"] = t.pine;             // M49
        d["inn"] = t.inn;               // M67
        d["healer"] = t.healer;         // M51
        d["wolf_trap"] = t.wolf_trap;   // M52
        d["retire_house"] = t.retire_house;   // M54
        d["floats"] = t.floats;               // M56
        d["boom"] = t.boom;
        d["cost_planks"] = t.cost_planks;         // M42
        d["fine"] = t.fine;
        d["turf_roof"] = t.turf_roof;   // M45
        d["upgrade"] = String::utf8(t.upgrade.c_str());
        d["graveyard"] = t.graveyard;             // M23
        d["auto"] = t.auto_place;                 // M23: legges ut av bygda selv
        d["guard"] = t.guard == 1 ? "flom" : t.guard == 2 ? "ras" : "";   // M19
        d["guard_reach"] = t.guard_reach;
        d["shape"] = t.shape();   // v0.68: 0 rektangel, 1 rektangel/L/T (tak), 2 fri form
        out.push_back(d);
    }
    return out;
}

namespace {
sots::TileMask to_mask(const PackedByteArray& a) {
    sots::TileMask m(static_cast<size_t>(a.size()));
    for (int64_t i = 0; i < a.size(); ++i) m[static_cast<size_t>(i)] = a[i] != 0 ? 1 : 0;
    return m;
}
}  // namespace

bool SotsSettlement::can_place(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask) const {
    if (!ready()) return false;
    int t = sim_->type_index(utf8(type_id));
    const sots::TileMask m = to_mask(mask);
    return t >= 0 && sim_->can_place(t, x, y, w, h, m.empty() ? nullptr : &m);
}

void SotsSettlement::place_building(const String& type_id, int x, int y, int w, int h, int options, const PackedByteArray& mask) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    int t = sim_->type_index(utf8(type_id));
    ERR_FAIL_COND_MSG(t < 0, "SotsSettlement: ukjent byggtype");
    sim_->command_place(t, x, y, w, h, options, to_mask(mask));
}

bool SotsSettlement::is_type_available(const String& type_id) const {
    return ready() && sim_->type_available(sim_->type_index(utf8(type_id)));
}

int SotsSettlement::get_unavailable_options(const String& type_id) const {
    return ready() ? sim_->unavailable_options(sim_->type_index(utf8(type_id))) : 0;
}

int SotsSettlement::get_extension_target(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask, bool big) const {
    if (!ready()) return -1;
    const int t = sim_->type_index(utf8(type_id));
    const sots::TileMask m = to_mask(mask);
    return t < 0 ? -1 : sim_->extension_target(t, x, y, w, h, m.empty() ? nullptr : &m, big);
}

int SotsSettlement::get_tile_problem(const String& type_id, int x, int y) const {
    return ready() ? sim_->tile_problem(sim_->type_index(utf8(type_id)), x, y) : static_cast<int>(sots::kTileOutside);
}

Array SotsSettlement::get_roof_parts(int w, int h, const PackedByteArray& mask) const {
    Array out;
    for (const sots::TileRect& r : sots::roof_parts(w, h, to_mask(mask))) out.push_back(Rect2i(r.x, r.y, r.w, r.h));
    return out;
}

Dictionary SotsSettlement::get_hazard(int x, int y, int w, int h) const {
    Dictionary d;
    const sots::Settlement::Hazard hz = ready() ? sim_->hazard_at(x, y, w, h) : sots::Settlement::Hazard{};
    d["flood"] = hz.flood;
    d["avalanche"] = hz.avalanche;
    d["surge"] = hz.surge;   // M36
    d["slide"] = hz.slide;
    d["rock"] = hz.rock;
    d["fire_near"] = ready() ? sim_->fire_risk_near(x, y, w, h) : 0;   // M47: brennbare bygg innen 3 ruter
    d["ice_only"] = ready() && !sim_->reachable_after_thaw(x, y, w, h);   // v0.98: bare over isen
    return d;
}

Dictionary SotsSettlement::get_build_cost(const String& type_id, int w, int h, int options, const PackedByteArray& mask) const {
    Dictionary d;
    if (!ready()) return d;
    const int t = sim_->type_index(utf8(type_id));
    if (t < 0) return d;
    const sots::TileMask m = to_mask(mask);
    const sots::BuildCost c = sim_->build_cost(t, w, h, options, m);
    d["timber"] = c.timber;
    d["stone"] = c.stone;
    d["planks"] = c.planks;   // M27
    d["work"] = c.work;
    // M25: det bygget gir med disse valgene (planvinduet)
    const sots::Building b = sim_->plan_building(t, w, h, options, m);
    d["area"] = b.area();   // v0.68
    const sots::BuildingType& bt = sim_->building_types()[t];
    const sots::SettlementParams& p = sim_->params();
    d["options"] = b.options();
    d["beds"] = sim_->beds_of(b);
    d["store"] = sim_->is_store(b) ? sim_->store_capacity(b) : 0;
    d["hay_capacity"] = bt.hay_rack ? 0 : sim_->hay_capacity_of(b);
    d["cows_capacity"] = sim_->cows_capacity_of(b);
    d["slots"] = sim_->slots_of(b);
    d["life_years"] = bt.cost_timber > 0 ? sim_->life_years(b) : 0.f;
    d["burn"] = bt.housing > 0 ? sim_->burn_factor(b) : 0.f;   // M25 etasjer, M27 bordkledning
    d["manure_capacity"] = sim_->manure_capacity_of(b);
    d["manure_bonus"] = p.manure_bonus;
    return d;
}

void SotsSettlement::set_workers(int building_id, int n) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_set_workers(building_id, n);
}

Array SotsSettlement::get_buildings() const {
    Array out;
    if (!ready()) return out;
    for (const sots::Building& b : sim_->buildings()) {
        const sots::BuildingType& t = sim_->building_types()[b.type];
        Dictionary d;
        d["id"] = b.id;
        d["type"] = gstr(t.id);
        d["name"] = building_label(b.id);
        d["x"] = b.x;
        d["y"] = b.y;
        d["w"] = b.w;   // M11: byggets egen størrelse
        d["h"] = b.h;
        {   // v0.68: tomtas form (tom = hele rektangelet) og takdelene
            PackedByteArray mask;
            for (uint8_t m : b.mask) mask.push_back(m);
            d["mask"] = mask;
            Array parts;
            if (!b.mask.empty())
                for (const sots::TileRect& r : sots::roof_parts(b.w, b.h, b.mask)) parts.push_back(Rect2i(r.x, r.y, r.w, r.h));
            d["roof_parts"] = parts;
            d["extends"] = b.extends;   // v0.69: påbygg til dette bygget
            d["merged"] = b.merged;
        }
        d["state"] = b.state == sots::BuildingState::Done ? "ferdig" : b.state == sots::BuildingState::Removed ? "revet" : "tomt";
        d["timber_delivered"] = b.timber_delivered;
        d["timber_cost"] = sim_->cost_timber(b);   // M11: byggets egen kostnad
        d["stone_delivered"] = b.stone_delivered;
        d["stone_cost"] = sim_->cost_stone(b);
        d["planks_delivered"] = b.planks_delivered;   // M27
        d["planks_cost"] = sim_->cost_planks(b);
        d["planks"] = b.planks;
        d["stone_stack"] = b.stone_stack;
        d["quarry"] = t.quarry;
        d["quarry_good"] = kGoodKeys[static_cast<int>(t.quarry_good)];   // M28
        d["quarry_richness"] = b.quarry_richness;
        d["trees_left"] = b.state == sots::BuildingState::Done ? sim_->trees_in_reach(b) : -1;   // v0.94
        d["trees_young"] = b.state == sots::BuildingState::Done ? sim_->young_trees_in_reach(b) : -1;   // v0.95
        d["quarry_capacity"] = t.quarry ? t.stack_capacity : 0;
        d["meadow"] = t.meadow;   // M9
        d["cows"] = b.cows;
        d["ordered"] = sim_->ordered_animals(b.id);   // M73
        d["cows_capacity"] = sim_->cows_capacity_of(b);
        d["hay"] = b.hay;
        d["hay_capacity"] = sim_->hay_capacity_of(b);
        d["cheese_stack"] = b.cheese_stack;
        d["cheese_capacity"] = t.cows_capacity > 0 ? sim_->stack_capacity_of(b) : 0;
        d["hungry_days"] = b.hungry_days;
        d["hay_rack"] = t.hay_rack;   // M10: hesje (hay = gras på hesja)
        d["dryness"] = b.dryness;
        d["foundation"] = b.foundation;   // M11
        d["options"] = b.options();       // M25
        d["refit"] = b.refit;             // v0.86: ombygging
        if (b.refit != 0) {
            PackedInt32Array need, got;
            for (int k = 0; k < 3; ++k) { need.push_back(b.refit_need[k]); got.push_back(b.refit_got[k]); }
            d["refit_need"] = need;
            d["refit_got"] = got;
            d["refit_progress"] = static_cast<double>(b.refit_done) / std::max(1, b.refit_units);
        }
        d["stone_walls"] = b.stone_walls;
        d["floors"] = b.floors;
        d["manure_cellar"] = b.manure_cellar;
        d["manure"] = b.manure;
        d["manure_capacity"] = sim_->manure_capacity_of(b);
        d["fertilized"] = b.fertilized;
        d["manure_need"] = t.field ? sim_->manure_need(b) : 0;
        d["condition"] = b.condition;
        d["fire"] = b.fire;   // M47: 0 = ingen brann, 1 = nedbrent
        d["fire_water"] = b.fire_water >= 0;
        d["farm"] = farm_name_of(b.id);   // M50
        if (t.fish_rack) {   // M48: hjell
            d["rack_fish"] = b.rack_fish;
            d["rack_capacity"] = sim_->rack_capacity(b);
            d["rack_dry"] = b.rack_dry;
            d["rack_days"] = sim_->params().stockfish_days;
            d["rack_ready"] = sim_->rack_ready(b);
            d["hang_season"] = sim_->hang_season();
        }
        d["repairing"] = b.repairing;
        d["pastured"] = sim_->pastured(b);   // M52: dyr på beite, og vernet mot rovdyr
        d["predator_guard"] = sim_->predator_protection(b.id);
        d["seter"] = t.seter;   // M12
        d["bridge"] = t.bridge;   // M13
        if (t.quay) {             // M70: der skipet ligger, og retningen ut fra land
            const auto berth = sim_->berth(b);
            static const Vector2i kOut[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            d["quay"] = true;
            d["berth"] = Vector2(berth.x, berth.y);
            d["berth_out"] = kOut[berth.side & 3];
        }
        if (sim_->cargo_site(b)) {   // M73: lasten som venter, og plassen
            Dictionary in, out_goods;
            for (int g = 0; g < sots::kGoodCount; ++g) {
                if (b.cargo_in[g] > 0) in[kGoodKeys[g]] = b.cargo_in[g];
                if (b.cargo_out[g] > 0) out_goods[kGoodKeys[g]] = b.cargo_out[g];
            }
            d["cargo_in"] = in;
            d["cargo_out"] = out_goods;
            d["cargo_missing"] = heavy_reason(sim_->heavy_waiting(b));
            d["cargo_room"] = sim_->cargo_room(b);
            d["cargo_free"] = sim_->cargo_free(b);
        }
        d["fishery"] = t.fishery;   // M14
        d["explorer"] = t.explorer;   // M22
        d["prospect"] = t.prospect;   // M33
        d["boat"] = t.boat;           // M34
        d["trade"] = t.trade;         // M39
        d["church"] = t.church;       // M40
        d["smithy"] = t.smithy;       // M45
        d["school"] = t.school;
        d["thing_hall"] = t.thing_hall;
        d["well"] = t.well;   // M47
        d["fish_rack"] = t.fish_rack;   // M48
        d["pine"] = t.pine;             // M49
        d["inn"] = t.inn;               // M67
        d["healer"] = t.healer;         // M51
        d["wolf_trap"] = t.wolf_trap;   // M52
        d["retire_house"] = t.retire_house;   // M54
        d["floats"] = t.floats;               // M56
        d["boom"] = t.boom;
        d["fine"] = t.fine;           // M42
        d["turf"] = sim_->turf(b);    // M45: torvtak
        d["store_food"] = !t.capacity_per_tile && sim_->is_store(b);   // jordkjeller
        d["glass"] = b.glass;
        d["glass_need"] = sim_->glass_need(b);
        d["windows"] = t.housing > 0 && sim_->has_windows(b);
        {   // v0.70: sammenbygd med (hus ↔ fjøs), og varme fra dyra
            Array joined;
            for (int id : sim_->joined_with(b)) joined.push_back(id);
            d["joined"] = joined;
            d["warm_animals"] = t.housing > 0 && sim_->warm_from_animals(b);
        }
        d["stove"] = b.stove;
        if (t.boat) {   // båten: ute når en fisker er i arbeid; retning mot sjøen fra naustet (bare visning)
            bool out = false;
            for (const sots::Agent& a : sim_->agents())
                out = out || (a.job.kind == sots::JobKind::Fish && a.job.building == b.id && a.state == sots::AgentState::Working);
            d["boat_out"] = out;
            const sots::Valley& v = sim_->valley();
            const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
            float sx = 0.f, sy = 0.f;
            const int r = sim_->params().fish_radius + 2;
            for (int yy = std::max(0, b.y - r); yy < std::min(v.h, b.y + b.h + r); ++yy)
                for (int xx = std::max(0, b.x - r); xx < std::min(v.w, b.x + b.w + r); ++xx)
                    if (v.ocean(xx, yy)) { sx += xx + 0.5f - cx; sy += yy + 0.5f - cy; }
            const float len = std::sqrt(sx * sx + sy * sy);
            d["sea_dir"] = len > 0.f ? Vector2(sx / len, sy / len) : Vector2(1, 0);
        }
        d["graveyard"] = t.graveyard;   // M23
        if (t.graveyard) {   // de gravlagte, eldste grav først
            Array graves;
            for (int pid : b.graves) {
                const sots::Person& p = sim_->people()[pid];
                Dictionary g;
                g["id"] = pid;
                g["name"] = gstr(p.first_name + " " + p.patronym);
                g["age"] = static_cast<int>((p.death_tick - p.birth_tick) / sots::kTicksPerLifeYear);
                g["year"] = static_cast<int>(p.death_tick / sots::kTicksPerYear);
                g["cause"] = String::utf8(kDeathCauses[static_cast<int>(p.death_cause)]);
                graves.push_back(g);
            }
            d["graves"] = graves;
            d["graves_capacity"] = b.w * b.h;
        }
        d["guard"] = t.guard == 1 ? "flom" : t.guard == 2 ? "ras" : "";   // M19
        d["guard_reach"] = t.guard_reach;
        {   // M19: vernet av en voll (et punkt i fotavtrykket)
            bool gf = false, ga = false;
            for (int yy = b.y; yy < b.y + b.h; ++yy)
                for (int xx = b.x; xx < b.x + b.w; ++xx) {
                    gf = gf || sim_->guarded(xx, yy, 1);
                    ga = ga || sim_->guarded(xx, yy, 2);
                }
            d["guarded_flood"] = t.guard == 0 && gf;
            d["guarded_avalanche"] = t.guard == 0 && ga;
        }
        d["fish_stack"] = b.fish_stack;
        d["fish_capacity"] = t.fishery ? t.stack_capacity : 0;
        d["fish_richness"] = b.fish_richness;
        d["fish_sea"] = b.fish_sea;
        d["hunt"] = t.hunt;            // M29
        d["sheep"] = t.sheep;          // M31
        d["animal"] = kAnimalKeys[static_cast<int>(t.animal)];   // M35
        d["field_crop"] = kGoodKeys[static_cast<int>(t.field && !t.meadow ? sim_->crop_type_of(b).field_crop : t.field_crop)];   // M30, M74: det som vokser nå
        d["game_base"] = b.game_base;
        d["mill"] = t.mill;   // M26
        d["mill_in"] = kGoodKeys[static_cast<int>(t.mill ? b.mill_in_good : t.mill_in)];    // M27, M31: varen som er inne
        d["mill_out"] = kGoodKeys[static_cast<int>(t.mill ? b.mill_out_good : t.mill_out)];
        d["mill_power"] = b.mill_power;
        d["mill_speed"] = t.mill ? std::clamp(b.mill_power / sim_->params().mill_power_ref, sim_->params().mill_slowest, 1.f) : 0.f;
        d["mill_in_stock"] = b.mill_in_stock;
        d["mill_in_capacity"] = t.mill_in_capacity;
        d["mill_stack"] = b.mill_stack;
        d["mill_capacity"] = t.mill ? t.stack_capacity : 0;
        d["mill_extra"] = kGoodKeys[static_cast<int>(t.mill_extra)];   // M49
        d["mill_extra_n"] = t.mill ? sim_->mill_extra_of(b) : 0;
        d["mill_extra_stock"] = b.mill_extra_stock;
        d["mill_tended"] = t.mill_tended;
        d["kiln_unattended"] = b.kiln_idle_from >= 0;
        d["tar"] = b.tar;
        d["tar_need"] = sim_->tar_need(b);
        d["boat_tarred"] = b.boat_tarred;
        d["mill_frozen"] = t.mill && sim_->mill_stopped(b);   // M28: blesterovnen stopper ikke
        d["mill_water"] = t.mill && t.mill_water;
        if (t.mill && t.mill_water) {   // retningen til den sterkeste elveruta inntil kvernhuset (der vasshjulet sitter)
            float best = 0.f;
            Vector2 dir(1, 0);
            for (int yy = b.y - 1; yy <= b.y + b.h; ++yy)
                for (int xx = b.x - 1; xx <= b.x + b.w; ++xx) {
                    const float pw = sim_->waterpower_at(xx, yy);
                    if (pw > best) {
                        best = pw;
                        dir = Vector2(xx + 0.5f - (b.x + b.w * 0.5f), yy + 0.5f - (b.y + b.h * 0.5f));
                    }
                }
            d["mill_dir"] = dir;
        }
        d["grazed"] = b.grazed;
        d["ready"] = sim_->hay_ready(b);
        PackedStringArray accepts;
        for (sots::Good g : t.accepts) accepts.push_back(kGoodKeys[static_cast<int>(g)]);
        d["accepts"] = accepts;
        d["spoil_factor"] = t.spoil_factor;
        d["work_done"] = b.work_done;
        d["work_total"] = sim_->work_of(b);
        Array workers;
        for (int w : b.workers) workers.push_back(person_ref(w));
        d["workers"] = workers;
        d["workers_wanted"] = b.workers_wanted;
        d["slots"] = sim_->slots_of(b);
        Dictionary stock;
        for (int g = 0; g < sots::kGoodCount; ++g) stock[kGoodKeys[g]] = b.stock[g];
        d["stock"] = stock;
        d["capacity"] = sim_->store_capacity(b);
        d["used"] = sim_->is_store(b) ? sim_->store_capacity(b) - sim_->store_free(b) - b.stock_reserved_in : 0;
        d["household"] = b.household;
        {   // M21: hovedhusstanden først, så innerstene
            Array hh;
            if (b.household >= 0) hh.push_back(b.household);
            for (int h : b.lodgers) hh.push_back(h);
            d["households"] = hh;
        }
        if (b.household >= 0 && sim_->building_types()[b.type].housing > 0 && !sim_->is_kaar_house(b)) {   // M54: odel
            const int owner = sim_->household_head(b.household), heir = sim_->heir_of(b.household);
            d["owner"] = owner;
            d["owner_name"] = owner >= 0 ? gstr(sim_->people()[owner].first_name + " " + sim_->people()[owner].patronym) : String();
            d["heir"] = heir;
            d["heir_name"] = heir >= 0 ? gstr(sim_->people()[heir].first_name + " " + sim_->people()[heir].patronym) : String();
            d["heir_age"] = heir >= 0 ? sim_->life_age(heir) : 0;
        }
        d["retire_house"] = sim_->building_types()[b.type].retire_house;
        if (sim_->building_types()[b.type].floats) {   // M56
            d["float_logs"] = b.float_logs;
            d["float_ok"] = sim_->float_ok(b);
        }
        d["boom"] = sim_->building_types()[b.type].boom;
        d["beds"] = sim_->building_types()[b.type].housing > 0 ? sim_->beds_of(b) : 0;
        d["beds_free"] = sim_->building_types()[b.type].housing > 0 ? sim_->house_beds_free(b) : 0;
        d["unreachable"] = sim_->unreachable(b);
        d["wait"] = sim_->site_wait(b.id);   // bitsett: hva tomta venter på (Settlement::SiteWait)
        d["firewood"] = b.firewood;
        d["firewood_capacity"] = sim_->firewood_capacity_of(b);
        d["heated"] = t.housing > 0 && b.household >= 0 && sim_->household_heated(b.household);
        d["burning"] = static_cast<bool>(d["heated"]) && sim_->cold() > 0.f;   // ild i ovnen bare når det er kaldt
        d["timber_in"] = b.timber_in;
        d["timber_capacity"] = sim_->timber_capacity_of(b);
        if (t.field) {
            PackedByteArray field;
            PackedFloat32Array growth;  // 0..1 for sådde ruter
            const int day = sim_->day_of_year();
            for (size_t k = 0; k < b.field.size(); ++k) {
                field.push_back(static_cast<uint8_t>(b.field[k]));
                growth.push_back(b.field[k] == sots::FieldTile::Sown
                                     ? std::clamp(static_cast<float>(day - b.sow_day[k]) / sim_->crop_type_of(b).crop_days, 0.f, 1.f)
                                     : b.field[k] == sots::FieldTile::Ripe ? 1.f : 0.f);
            }
            d["field"] = field;
            d["growth"] = growth;
            d["frost_day"] = sim_->frost_day_of(b);   // M18: årets frost og vår
            d["sow_start"] = sim_->sow_start_day();
            d["crop_days"] = sim_->crop_type_of(b).crop_days;
            d["stack_good"] = kGoodKeys[static_cast<int>(b.grain_stack > 0 ? b.stack_good : sim_->crop_type_of(b).crop_good())];   // M74: tom stakk: det som vokser
            if (!t.meadow) {   // M74
                d["soil"] = b.soil;
                d["soil_yield"] = sim_->soil_factor(b);
                d["crop"] = kCropKeys[b.crop];
                d["crop_plan"] = kCropKeys[b.crop_plan == sots::kCropOwn ? sots::crop_of_good(t.field_crop) : b.crop_plan];
                d["crop_last"] = b.crop_last <= sots::kCropFallow ? String(kCropKeys[b.crop_last]) : String();
                d["crop_years"] = b.crop_years;
                PackedStringArray can;
                for (uint8_t k = 0; k <= sots::kCropFallow; ++k)
                    if (sim_->crop_ok(b, k)) can.push_back(kCropKeys[k]);
                d["crop_options"] = can;
            }
            d["day"] = sim_->day_of_year();
            d["sow_ok"] = b.state == sots::BuildingState::Done && sim_->sow_allowed(b);
            d["grain_stack"] = b.grain_stack;
            d["stack_capacity"] = sim_->stack_capacity_of(b);
        }
        out.push_back(d);
    }
    return out;
}

int SotsSettlement::get_building_at(int x, int y) const { return ready() ? sim_->building_at(x, y) : -1; }

Array SotsSettlement::get_ground_items() const {
    Array out;
    if (!ready()) return out;
    const int w = sim_->cost().w;
    for (auto& [i, c] : sim_->ground_items()) {
        Dictionary d;
        d["x"] = i % w;
        d["y"] = i / w;
        d["count"] = c;
        out.push_back(d);
    }
    return out;
}

String SotsSettlement::get_place_reason(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask) const {
    if (!ready()) return "no settlement";
    int t = sim_->type_index(utf8(type_id));
    if (t < 0) return String::utf8("unknown building type");
    const sots::TileMask m = to_mask(mask);
    if (sim_->can_place(t, x, y, w, h, m.empty() ? nullptr : &m)) return String();
    const sots::BuildingType& bt = sim_->building_types()[t];
    if (w < 0) w = bt.w;
    if (h < 0) h = bt.h;
    switch (sots::shape_problem(bt, w, h, m)) {   // v0.68
        case 1: case 2: return String::utf8("invalid plot");
        case 3: return String::utf8("the plot must be connected");
        case 4: return String::utf8("must be a rectangle");
        case 5: return String::utf8("the roof needs a rectangle, L or T (the wing at least 2 tiles wide)");
        default: break;
    }
    if (!bt.size_ok(w, h)) {   // v1.14.2: si hva som er for stort eller lite
        if (bt.min_w == bt.max_w && bt.min_h == bt.max_h) return String::utf8("invalid size");
        const int least = std::min(bt.min_w, bt.min_h), most = std::max(bt.max_w, bt.max_h);
        if (std::min(w, h) < least) return String::utf8("too small: %d×%d tiles, it must be at least %d×%d") % Array::make(w, h, bt.min_w, bt.min_h);
        if (std::max(w, h) > most || (w > bt.min_w && h > bt.min_h))
            return String::utf8("too big: %d×%d tiles, it can be at most %d×%d") % Array::make(w, h, bt.max_w, bt.max_h);
        return String::utf8("invalid size");
    }
    if (x < 0 || y < 0 || x + w > sim_->cost().w || y + h > sim_->cost().h) return String::utf8("outside the map");
    switch (sim_->bridge_problem(t, x, y, w, h)) {   // M13
        case 1: return String::utf8("a bridge must stand on water");
        case 2: return String::utf8("both ends must reach land");
        case 3: return String::utf8("neither end reaches the settlement");
        case 10: return String::utf8("the quay must run from the shore out into the sea, on free ground");   // M70
        case 11: return String::utf8("the outer end needs open sea, with room for the steamship across it");
        case 12: return String::utf8("the inner end must reach land in the settlement");
        case 13: return String::utf8("more of the quay must stand in the sea");
        default: break;
    }
    if (!sim_->seter_ok(t, x, y, w, h)) {   // M12
        const int ox = sim_->origin_x(), oy = sim_->origin_y();
        const int dx = ox < x ? x - ox : ox > x + w - 1 ? ox - (x + w - 1) : 0;
        const int dy = oy < y ? y - oy : oy > y + h - 1 ? oy - (y + h - 1) : 0;
        if (std::max(dx, dy) < sim_->params().seter_min_dist)
            return String::utf8("too close to the settlement (the seter must be at least %d tiles away)") % Array::make(sim_->params().seter_min_dist);
        return String::utf8("cannot be reached from the settlement");
    }
    if (!sim_->field_ok(t, x, y, w, h, m.empty() ? nullptr : &m)) return String::utf8("growing season too short");
    if (!sim_->guard_ok(t, x, y, w, h))   // M19
        return String::utf8(bt.guard == 1 ? "no flood or storm surge risk here" : "no slide risk here");
    if (!sim_->fishery_ok(t, x, y, w, h))   // M14
        return String::utf8(bt.hunt ? "too little game here (%d %%) – elk and reindeer in explored land" : "too little fishing water here (%d %%)") %
               Array::make(static_cast<int>(std::lround(sim_->fishing_water(t, x, y, w, h).richness * 100)));
    if (!sim_->mill_ok(t, x, y, w, h)) {   // M26
        const float pw = sim_->mill_power(t, x, y, w, h);
        if (pw <= 0.f) return String::utf8("must stand next to a stream or river");
        return String::utf8("too little fall in the stream here (%d %% of what is needed)") %
               Array::make(static_cast<int>(std::lround(pw / sim_->params().mill_min_power * 100)));
    }
    if (!sim_->trade_ok(t, x, y, w, h)) return String::utf8("the trading post must stand by the sea, or right beside a road inland");   // M39, M62
    for (int yy = y; yy < y + h; ++yy)   // M61
        for (int xx = x; xx < x + w; ++xx)
            if (sim_->track_at(xx, yy) == sots::kTrackRoad) return String::utf8("a road runs here – remove it first");
    if (!sim_->boom_ok(t, x, y, w, h))   // M56
        return String::utf8("the log boom must stand on the bank of a river big enough for log driving");
    if (!sim_->pine_ok(t, x, y, w, h))   // M49
        return String::utf8("the tar kiln needs pine forest around it (") +
               String::num_int64(std::lround(sim_->pine_share(x, y, w < 0 ? sim_->building_types()[t].w : w,
                                                               h < 0 ? sim_->building_types()[t].h : h) * 100.f)) +
               String::utf8(" % pine, needs 40 %)");
    if (!sim_->fish_rack_ok(t, x, y, w, h))   // M48
        return String::utf8("the drying rack needs open, windy ground (no forest or buildings close by)");
    if (!sim_->quarry_ok(t, x, y))
        return String::utf8(bt.quarry_good == sots::Good::Ore ? "too little bog ore here (%d %%) – dig in a bog or on a found deposit"
                                                              : "too little stone here (%d %%)") % Array::make(static_cast<int>(std::lround(sim_->quarry_stone(t, x, y) * 100)));
    static const char* kWhy[] = {"", "outside the map", "another building stands there", "a road runs here – remove it first",
                                 "there is water in the plot", "there is a glacier in the plot", "a boulder lies in the plot",
                                 "the ground is too steep", "people cannot walk there"};   // TileProblem
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            if (!m.empty() && !sots::mask_has(w, h, m, xx - x, yy - y)) continue;
            const int why = sim_->tile_problem(t, xx, yy);
            if (why != sots::kTileFree) return String::utf8(kWhy[why]);
        }
    return String::utf8("cannot be built here");
}

}  // namespace godot
