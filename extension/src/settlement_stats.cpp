// SotsSettlement – oversikten, historikken, målene, trinnene, tinget, rovdyrene og slutten
#include "settlement_shared.h"

namespace godot {

Array SotsSettlement::get_goals() const {
    Array out;
    if (!ready()) return out;
    static const char* kinds[] = {"winters", "alive", "built", "generation", "trade_relation", "daughters", "winter_stock", "fine_house"};
    for (const sots::Goal& g : sim_->goals()) {
        Dictionary d;
        const String id = String::utf8(g.id.c_str());
        d["id"] = id;
        d["name"] = goal_names_.get(id, id);
        d["kind"] = kinds[static_cast<int>(g.kind)];
        d["target"] = g.target;
        d["value"] = sim_->goal_value(g);
        d["done"] = g.done >= 0;
        d["tick"] = g.done;
        d["progress"] = sim_->goal_progress(g);
        out.append(d);
    }
    return out;
}

String SotsSettlement::get_scenario_id() const { return ready() ? String::utf8(sim_->scenario_id().c_str()) : String(); }
void SotsSettlement::debug_set_rank(int r) { if (ready()) sim_->debug_set_rank(r); }

Dictionary SotsSettlement::get_rank() const {
    Dictionary d;
    if (!ready()) return d;
    const int r = sim_->rank();
    d["rank"] = r;
    d["name"] = String(sots::rank_name(r));
    d["next"] = r < sots::kRankMarket ? String(sots::rank_name(r + 1)) : String();
    Array needs;
    for (const sots::RankNeed& n : sim_->rank_needs(r + 1)) {
        Dictionary q;
        q["what"] = String(n.what);
        q["have"] = n.have;
        q["need"] = n.need;
        needs.push_back(q);
    }
    d["needs"] = needs;
    d["guests"] = sim_->inn_guests_year();
    return d;
}

// M40: bygdeloven, klassene og tinget
// M52: rovdyrtrykket i dalen (0..1) og utgangsverdien, dyr tatt i år, hunder på lager
Dictionary SotsSettlement::get_predators() const {
    Dictionary d;
    if (!ready()) return d;
    d["wolf"] = sim_->wolf_pressure();
    d["bear"] = sim_->bear_pressure();
    d["wolf_base"] = sim_->wolf_base();
    d["bear_base"] = sim_->bear_base();
    d["taken_year"] = sim_->predator_taken_year();
    d["dogs"] = static_cast<int64_t>(sim_->stock_in_stores(sots::Good::Dog));
    return d;
}

Dictionary SotsSettlement::get_case() const {
    Dictionary d;
    if (!ready() || sim_->case_kind() == sots::kCaseNone) return d;
    const int kind = sim_->case_kind(), a = sim_->case_subject(), b = sim_->case_other();
    auto name = [&](int id) {
        if (id < 0 || id >= get_person_count()) return String("someone");
        const sots::Person& p = sim_->people()[id];
        return gstr(p.first_name + " " + p.patronym);
    };
    const auto [va, vb] = sim_->case_votes();
    d["id"] = String(sots::case_id(kind));
    d["choice"] = sim_->case_choice();
    d["votes_a"] = va;
    d["votes_b"] = vb;
    d["days"] = std::max(0, sim_->params().ting_day - static_cast<int>(sim_->day_of_year()));
    if (kind == sots::kCaseInheritance) {
        d["head"] = name(a >= 0 ? sim_->household_head(a) : -1);
        d["heir"] = name(b);
        d["sibling"] = name(sim_->case_sibling());
    } else if (kind == sots::kCaseEpidemic) {
        d["sick_place"] = a >= 0 ? place_name(a) : String("A town along the trade route");
    } else if (kind == sots::kCaseRoad) {
        d["town"] = town_name_of(*sim_, a);
    } else if (kind == sots::kCasePoor) {
        d["homeless"] = sim_->homeless_people();
    } else if (kind == sots::kCaseGrainLoan) {
        d["place"] = place_name(a);
        d["amount"] = b;
    }
    return d;
}

String SotsSettlement::case_id(int kind) { return String(sots::case_id(kind)); }

Array SotsSettlement::get_case_effects() const {
    Array out;
    if (!ready()) return out;
    for (int k = 1; k < sots::kCaseKinds; ++k) {
        const int c = sim_->case_effect(k);
        if (c == 0 || !sim_->case_on(k, c)) continue;
        Dictionary d;
        d["id"] = String(sots::case_id(k));
        d["choice"] = c;
        d["days"] = sim_->case_until(k) - static_cast<int>(sim_->day_number_now());
        d["road_days"] = k == sots::kCaseRoad ? sim_->case_road_days() : 0;
        out.push_back(d);
    }
    return out;
}

Array SotsSettlement::get_loans() const {
    Array out;
    if (!ready()) return out;
    for (const sots::GrainLoan& l : sim_->loans()) {
        Dictionary d;
        d["name"] = place_name(l.place);
        d["amount"] = l.amount;
        d["sent"] = l.sent;
        d["days"] = l.due - static_cast<int>(sim_->day_number_now());
        d["late"] = l.late;
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::decide_case(int choice) { if (ready()) sim_->command_decide_case(choice); }
void SotsSettlement::debug_raise_case(int kind, int a, int b) { if (ready() && kind > 0 && kind < sots::kCaseKinds) sim_->debug_raise_case(kind, a, b); }
void SotsSettlement::debug_cases_in_villages() { if (ready()) sim_->debug_cases_in_villages(); }
void SotsSettlement::debug_decide_case() { if (ready()) sim_->debug_decide_case(); }

Dictionary SotsSettlement::get_politics() const {
    Dictionary d;
    if (!ready()) return d;
    d["policy"] = static_cast<int>(sim_->policy());
    d["policy_name"] = String::utf8(sots::policy_name(sim_->policy()));
    d["support"] = sim_->policy_support(sim_->policy());
    d["policy2"] = static_cast<int>(sim_->policy2());   // M76: med tingstue kan to lover gjelde
    d["policy2_name"] = String::utf8(sots::policy_name(sim_->policy2()));
    d["support2"] = sim_->policy_support(sim_->policy2());
    d["hall"] = std::any_of(sim_->buildings().begin(), sim_->buildings().end(), [&](const sots::Building& b) {
        return b.state == sots::BuildingState::Done && sim_->building_types()[b.type].thing_hall;
    });
    d["ting_day"] = sim_->params().ting_day;
    d["church"] = sim_->has_church();
    int farmers = 0, cottars = 0, farmer_hh = 0, cottar_hh = 0;
    for (size_t h = 0; h < sim_->households().size(); ++h) {
        int alive = 0;
        for (int m : sim_->households()[h].members) alive += sim_->people()[m].dead ? 0 : 1;
        if (alive == 0) continue;
        if (sim_->household_class(static_cast<int>(h)) == sots::HouseholdClass::Farmer) { farmers += alive; ++farmer_hh; }
        else { cottars += alive; ++cottar_hh; }
    }
    d["farmers"] = farmers;
    d["cottars"] = cottars;
    d["farmer_households"] = farmer_hh;
    d["cottar_households"] = cottar_hh;
    return d;
}

void SotsSettlement::set_policy(int policy) {   // M40: kommando, gjelder fra neste tick
    if (ready()) sim_->command_set_policy(policy);
}

Dictionary SotsSettlement::get_overview() const {
    Dictionary d;
    if (!ready()) return d;
    const sots::Overview o = sim_->overview();
    d["adults"] = o.adults;
    d["children"] = o.children;
    d["elders"] = o.elders;
    d["houses"] = o.houses;
    d["beds"] = o.beds;
    d["beds_used"] = o.beds_used;
    d["homeless"] = o.homeless;
    d["grain"] = o.grain;
    d["firewood"] = o.firewood;
    d["grain_per_day"] = o.grain_per_day;
    d["firewood_per_day"] = o.firewood_per_day;
    d["food_days"] = o.food_days;
    d["firewood_days"] = o.firewood_days;
    d["births_year"] = o.births_year;
    d["deaths_year"] = o.deaths_year;
    d["sick"] = sim_->sick_count();                       // M51
    d["sick_deaths_year"] = sim_->sick_deaths_year();
    d["epidemic"] = sim_->epidemic_active();
    d["predator_taken_year"] = sim_->predator_taken_year();   // M52
    d["stone"] = o.stone;
    d["spoiled_year"] = o.spoiled_year;
    d["cows"] = o.cows;                   // M9
    d["loose_cows"] = o.loose_cows;
    d["hay"] = o.hay;
    d["cheese"] = o.cheese;
    d["fish"] = o.fish;   // M14
    d["flour"] = o.flour;   // M26
    d["planks"] = o.planks;   // M27
    d["ore"] = o.ore;         // M28
    d["meat"] = o.meat;       // M29
    d["bank_found"] = sim_->bank_found();   // M34
    d["bank_quality"] = sim_->valley().bank_quality;
    d["skrei_quality"] = sim_->valley().skrei_quality;
    d["skrei_season"] = sim_->skrei_season();
    d["boat_trips"] = sim_->boat_trips();
    d["boat_catch"] = sim_->boat_catch();
    d["flax"] = o.flax;       // M30
    d["clothes"] = o.clothes;
    d["clothes_on"] = o.clothes_on;
    d["sheep"] = o.sheep;     // M31
    d["goats"] = o.goats;     // M35
    d["pigs"] = o.pigs;
    d["horses"] = o.horses;
    d["hides"] = o.hides;
    d["horse_bonus"] = o.horse_bonus;
    d["wool"] = o.wool;
    d["clothes_per_day"] = o.clothes_per_day;
    d["iron"] = o.iron;
    d["tools"] = o.tools;
    d["iron_per_day"] = o.iron_per_day;
    d["explored_share"] = o.explored_share;   // M22
    {   // M37: nabodaler (finnes / utforsket)
        int n = 0, e = 0;
        for (int k = 0; k < 8; ++k) {
            n += (sim_->neighbour_dirs() >> k) & 1;
            e += (sim_->neighbours_explored() >> k) & 1;
        }
        d["neighbours"] = n;
        d["neighbours_explored"] = e;
    }
    {   // M39: handel
        d["trade_relation"] = sim_->trade_relation();
        d["trade_post"] = sim_->trade_post() >= 0;
    }
    {   // M42: glass og ovn i husene, slåmaskiner, penger
        int houses = 0, windows = 0, stoves = 0;
        for (const sots::Building& b : sim_->buildings()) {
            if (b.state != sots::BuildingState::Done || sim_->building_types()[b.type].housing <= 0) continue;
            ++houses;
            windows += sim_->has_windows(b);
            stoves += b.stove;
        }
        d["houses_done"] = houses;
        d["houses_windows"] = windows;
        d["houses_stove"] = stoves;
        d["mowers"] = sim_->mowers_in_use();
        d["rakes"] = sim_->rakes_in_use();   // M65
        d["ploughs"] = sim_->ploughs_in_use();
        d["thresher"] = sim_->threshing();
        d["shod"] = sim_->horses_shod();
        d["fine_tools"] = sim_->fine_tools();
        d["money"] = sim_->trade_credit();
        d["roads"] = sim_->road_tiles();   // M61
        d["road_plan"] = static_cast<int64_t>(sim_->road_plan().size());
        d["carts"] = static_cast<int64_t>(sim_->stock_in_stores(sots::Good::Cart));
        d["pack_saddles"] = static_cast<int64_t>(sim_->stock_in_stores(sots::Good::PackSaddle));
        d["carts_used"] = sim_->vehicles_in_use(sots::kVehicleCart);
        d["pack_used"] = sim_->vehicles_in_use(sots::kVehiclePack);
        d["sled"] = sim_->sled_on();   // M73
        d["horse_speed"] = sim_->horse_speed();
        d["town_services"] = sim_->town_services();   // M62
    }
    d["missing"] = o.missing;   // v1.05
    d["unburied"] = o.unburied;   // M23
    d["rotting"] = o.rotting;
    d["buried"] = o.buried;
    d["hay_per_day"] = o.hay_per_day;
    d["hay_days"] = o.hay_days;
    d["calves_year"] = o.calves_year;
    d["cows_died_year"] = o.cows_died_year;
    d["hay_drying"] = o.hay_drying;       // M10
    d["worn"] = o.worn;                   // M11
    d["cows_seter"] = o.cows_seter;       // M12
    d["mood_avg"] = o.mood_avg;           // M15
    d["grieving"] = o.grieving;
    d["moved_in_year"] = o.moved_in_year;   // M16
    d["moved_out_year"] = o.moved_out_year;
    d["unhappy_households"] = o.unhappy_households;
    d["year_kind"] = o.year_kind;                   // M18
    d["cow_price"] = sim_->params().cow_price;      // M21
    d["sheep_price"] = sim_->params().sheep_price;  // M31
    d["goat_price"] = sim_->params().goat_price;    // M35
    d["pig_price"] = sim_->params().pig_price;
    d["horse_price"] = sim_->params().horse_price;
    d["flood_exposed"] = o.flood_exposed;           // M17
    d["avalanche_exposed"] = o.avalanche_exposed;
    d["surge_exposed"] = o.surge_exposed;           // M36
    d["slide_exposed"] = o.slide_exposed;
    d["rock_exposed"] = o.rock_exposed;
    return d;
}

int SotsSettlement::get_stock_total() const { return ready() ? sim_->stock_total() : 0; }

Dictionary SotsSettlement::get_stock_totals() const {
    Dictionary d;
    sots::Goods g = ready() ? sim_->stock_totals() : sots::Goods{};
    for (int k = 0; k < sots::kGoodCount; ++k) d[kGoodKeys[k]] = g[k];
    return d;
}

// v0.96: statistikken – kolonner (PackedInt32Array/PackedFloat32Array) i stedet for én ordbok per punkt
Dictionary SotsSettlement::get_history() const {
    Dictionary d;
    if (!ready()) return d;
    // v0.97: én kolonne per tall (nøklene fra sots::hist_stat_name), og "day"
    const auto& hist = sim_->history();
    PackedInt32Array day;
    std::vector<PackedFloat32Array> cols(sots::kHistStats);
    for (const sots::HistoryPoint& h : hist) {
        day.push_back(h.day);
        for (int i = 0; i < sots::kHistStats; ++i) cols[i].push_back(h.v[i]);
    }
    d["day"] = day;
    for (int i = 0; i < sots::kHistStats; ++i) d[String(sots::hist_stat_name(i))] = cols[i];
    return d;
}

// ---- M59: slutten og katastrofen ---------------------------------------------------------
namespace {
const char* kEndModes[] = {"endless", "goals", "line", "years"};
const char* kEndStates[] = {"none", "extinct", "abandoned", "goals", "line", "years"};
const char* kDisasterKeys[] = {"plague", "flood", "slide", "famine", "fire"};
const char* kDisasterNames[] = {"The Great Sickness", "The Great Flood", "The Great Slide", "The Years Without Summer",
                                "The Great Fire"};
}  // namespace

Dictionary SotsSettlement::get_ending() const {
    Dictionary d;
    if (!ready()) return d;
    d["mode"] = kEndModes[static_cast<int>(sim_->ending_mode())];
    d["state"] = kEndStates[static_cast<int>(sim_->ending_state())];
    return d;
}

void SotsSettlement::set_ending_mode(const String& mode) {
    if (!ready()) return;
    for (int i = 0; i < 4; ++i)
        if (mode == kEndModes[i]) sim_->set_ending_mode(static_cast<sots::EndMode>(i));
}

// M77: spilleren tar over bygda (eller har nettopp grunnlagt den) og begynner et nytt kapittel. family = slektas første sted
void SotsSettlement::begin_chapter(const Dictionary& data, int family, const String& mode, int from, const String& from_name) {
    if (!ready()) return;
    apply_goals(data);
    sots::EndMode m = sots::EndMode::Endless;
    for (int i = 0; i < 4; ++i) if (mode == kEndModes[i]) m = static_cast<sots::EndMode>(i);
    sim_->begin_chapter(family, m, from, from_name.utf8().get_data());
}

void SotsSettlement::hand_over(int to, const String& to_name) { if (ready()) sim_->hand_over(to, to_name.utf8().get_data()); }

// {alive, head (navnet på den eldste), head_id}
Dictionary SotsSettlement::get_family(int family) const {
    Dictionary d;
    if (!ready()) return d;
    const int head = sim_->family_head(family);
    d["alive"] = sim_->family_alive(family);
    d["head_id"] = head;
    d["head"] = head < 0 ? String() : gstr(sim_->people()[head].first_name + " " + sim_->people()[head].patronym);
    return d;
}

int SotsSettlement::get_family_movers(int family) const {
    return ready() ? static_cast<int>(sim_->pick_settlers(sim_->params().daughter_settlers, 0, family).size()) : 0;
}

void SotsSettlement::keep_playing() {
    if (ready()) sim_->keep_playing();
}

Dictionary SotsSettlement::get_legacy() const {
    Dictionary d;
    if (!ready()) return d;
    const sots::Legacy l = sim_->legacy();
    d["years"] = l.years; d["peak"] = l.peak; d["born"] = l.born; d["died"] = l.died; d["moved_away"] = l.moved_away;
    d["generations"] = l.generations; d["farms"] = l.farms; d["goals_done"] = l.goals_done; d["goals_total"] = l.goals_total;
    d["line_alive"] = l.line_alive; d["alive"] = l.alive; d["founders"] = sim_->founder_count();
    d["family"] = sim_->family();   // M77
    d["disaster"] = l.disaster >= 0 ? String(kDisasterNames[l.disaster]) : String();
    d["disaster_deaths"] = l.disaster_deaths; d["disaster_survived"] = l.disaster_survived; d["score"] = l.score;
    return d;
}

Dictionary SotsSettlement::get_disaster() const {
    Dictionary d;
    if (!ready() || sim_->disaster_struck_kind() < 0) return d;
    const int k = sim_->disaster_struck_kind();
    d["kind"] = kDisasterKeys[k];
    d["name"] = kDisasterNames[k];
    d["tick"] = sim_->disaster_struck_tick();
    d["year"] = static_cast<int>(sim_->disaster_struck_tick() / sots::kTicksPerYear) + 1;
    return d;
}

void SotsSettlement::debug_disaster(int kind, int64_t at_tick) {
    if (ready()) sim_->debug_disaster(kind, at_tick);
}

int SotsSettlement::debug_disaster_planned() const { return ready() ? sim_->debug_disaster_planned() : -1; }

}  // namespace godot
