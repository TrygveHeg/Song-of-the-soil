// Lagring og lasting av en bosetting (M7). All endrbar tilstand skrives felt for felt i fast rekkefølge,
// også rutenett som endres underveis, så en lastet bosetting er bit-lik den som ble lagret. Pågående
// veisøk lagres ikke: den som søkte, legges først i køen og søker på nytt.
#include <cmath>

#include "sots/serialize.hpp"
#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

namespace {

constexpr char kMagic[4] = {'S', 'O', 'T', 'S'};
constexpr uint32_t kSaveVersion = 74;  // M77: kapitlet i slektsboka; 73: M76: saker på tinget; 72: M75: vennskap og uvennskap; 71: M74: jorda og veksten per åker; 70: M72: naboene, flyttingen og hjelpen; 69: M73: driftekaren og skipsplanene; 68: M73: veien ut av dalen; 67: M73: hestene på reisen og varslene om store ting; 66: M73: lasten, reisene og lassene; 65: M73: vannet i snøen; 64: SPEK-M72 fase 0: slektslinja og stedet; 63: v1.06: oppdrag og trinn; 62: v1.05: omveien hun kom; 61: M65: smia og kjøpmannens redskap; 60: M63: bygdestyreren og handelen med andre bygder
// 58: M59: slutten og katastrofen
// 57: v0.97: statistikken med mange tall; v0.99: handelen og det som er laget
// 38: M46 mål og scenario
// 37: v0.68: tomtas form (maske); v0.69: påbygg; M45: byggevalg
                                       // 33:  // M8: stein, steinbrudd, svinn; M9: kyr, høy, ost; M10: vær, gras, hesjer;
                                       // M11: størrelse, grunnmur, tilstand og vedlikehold; M12: beite (seter bruker fjøsets felt); M13: bro; M14: fisk; M15: humør og sorg;
                                       // M16: flytting (generator, årstall, misfornøyde dager); M17: farenes generator;
                                       // M18: årets karakter; M21: innerster; M22: kjent-kartet; M23: lik og graver; M25: byggevalg og møkk;
                                       // M26: mel og kvernhus; M27: bord, sagbruk og bordkledning (versjon 12–17 kan fortsatt lastes, med 8–9 varer)

// thread_local: M63 lagrer og laster bygdene i hver sin tråd
thread_local int g_file_goods = kGoodCount;
thread_local int g_save_goods = kGoodCount;   // antall varer i fila som skrives (25 når testen skriver versjon 55)
thread_local uint32_t g_file_version = 0;     // M45: versjonen som lastes (personfelt)   // M26: antall varer i fila som lastes (8 før versjon 17, 9 i versjon 17)

void put_goods(ByteWriter& w, const Goods& g) {
    for (int k = 0; k < g_save_goods; ++k) w.i32(g[k]);
}
Goods get_goods(ByteReader& r) {
    Goods g{};
    for (int k = 0; k < g_file_goods; ++k) g[k] = r.i32();
    return g;
}

template <class T>
void put_grid(ByteWriter& w, const Grid<T>& g) {
    w.i32(g.w);
    w.i32(g.h);
    w.pod_vec(g.d);
}
template <class T>
Grid<T> get_grid(ByteReader& r) {
    Grid<T> g;
    g.w = r.i32();
    g.h = r.i32();
    g.d = r.pod_vec<T>();
    if (static_cast<int64_t>(g.w) * g.h != static_cast<int64_t>(g.d.size())) r.fail();
    return g;
}

void put_ints(ByteWriter& w, const std::vector<int>& v) { w.pod_vec(v); }
std::vector<int> get_ints(ByteReader& r) { return r.pod_vec<int>(); }

void put_job(ByteWriter& w, const Job& j) {
    w.u8(static_cast<uint8_t>(j.kind));
    w.i32(j.target);
    w.i32(j.building);
    w.i32(j.dest_building);
    w.i32(j.ticks_left);
    w.i32(j.stage);
    w.i32(j.amount);
    w.u8(static_cast<uint8_t>(j.good));
    if (g_save_goods > 25) { w.u8(j.vehicle); w.u8(j.team); }   // M61 (versjon 59)
}
Job get_job(ByteReader& r) {
    Job j;
    j.kind = static_cast<JobKind>(r.u8());
    j.target = r.i32();
    j.building = r.i32();
    j.dest_building = r.i32();
    j.ticks_left = r.i32();
    j.stage = r.i32();
    j.amount = r.i32();
    const uint8_t g = r.u8();
    if (g >= kGoodCount) r.fail();
    j.good = static_cast<Good>(g < kGoodCount ? g : 0);
    if (g_file_version >= 59) { j.vehicle = r.u8(); j.team = r.u8(); }   // M61
    return j;
}

void put_building(ByteWriter& w, const Building& b) {
    w.i32(b.id); w.i32(b.type); w.i32(b.x); w.i32(b.y);
    w.i32(b.w); w.i32(b.h); w.u8(b.foundation ? 1 : 0);   // M11
    w.f32(b.condition); w.u8(b.repairing ? 1 : 0); w.i32(b.repair_reserved); w.u8(b.decay_warned ? 1 : 0);
    w.f32(b.grazed);   // M12
    w.u8(static_cast<uint8_t>(b.state));
    w.i32(b.timber_delivered); w.i32(b.timber_reserved); w.i32(b.work_done); w.i32(b.workers_wanted);
    put_ints(w, b.workers);
    put_goods(w, b.stock);
    put_goods(w, b.stock_reserved_out);
    w.i32(b.stock_reserved_in);
    w.i32(b.household);
    w.i64(b.unreachable_until);
    w.pod_vec(b.field);
    w.pod_vec(b.sow_day);
    w.pod_vec(b.reserved_tile);
    w.i32(b.frost_day); w.i32(b.grain_stack); w.i32(b.stack_reserved);
    w.i32(b.firewood); w.i32(b.firewood_reserved_in); w.i32(b.firewood_reserved_out);
    w.i32(b.timber_in); w.i32(b.timber_reserved_in); w.i32(b.chop_reserved);
    w.i32(b.stone_delivered); w.i32(b.stone_reserved);
    w.i32(b.stone_stack); w.i32(b.stone_stack_reserved); w.i32(b.quarry_reserved);
    w.f32(b.quarry_richness); w.f32(b.spoil_acc);
    w.i32(b.fish_stack); w.i32(b.fish_stack_reserved); w.i32(b.fish_reserved);   // M14
    w.f32(b.fish_richness); w.u8(b.fish_sea ? 1 : 0);
    w.f32(b.burn_acc);
    w.i64(b.last_burn_tick);
    w.i32(b.cows); w.i32(b.hay); w.i32(b.hay_reserved_in);   // M9: fjøs
    w.f32(b.hay_acc); w.f32(b.milk_acc);
    w.i32(b.milk_ready); w.i32(b.milk_reserved); w.i32(b.cheese_stack); w.i32(b.cheese_stack_reserved); w.i32(b.hungry_days);
    w.i32(b.hay_reserved_out); w.f32(b.dryness); w.f32(b.rot_acc); w.u8(b.rot_reported ? 1 : 0);   // M10: hesje
    put_ints(w, b.lodgers);   // M21 (versjon 13)
    put_ints(w, b.graves);    // M23 (versjon 15)
    w.i32(b.graves_reserved);
    w.u8(b.stone_walls ? 1 : 0); w.u8(b.manure_cellar ? 1 : 0); w.i32(b.floors);   // M25 (versjon 16)
    w.i32(b.manure); w.i32(b.manure_reserved); w.f32(b.manure_acc);
    w.i32(b.fertilized); w.i32(b.fertilize_reserved);
    w.i32(b.mill_in_stock); w.i32(b.mill_in_reserved); w.i32(b.grind_reserved);   // M26 (versjon 17)
    w.i32(b.mill_stack); w.i32(b.mill_stack_reserved); w.f32(b.mill_power);
    w.u8(b.planks ? 1 : 0); w.i32(b.planks_delivered); w.i32(b.planks_reserved);   // M27 (versjon 18)
    w.f32(b.game_base);   // M29 (versjon 20)
    w.u8(static_cast<uint8_t>(b.mill_in_good));   // M31 (versjon 22)
    if (g_save_goods > 25) w.u8(static_cast<uint8_t>(b.mill_out_good));   // M65 (versjon 61)
    w.i32(b.glass); w.i32(b.glass_reserved); w.u8(b.stove ? 1 : 0); w.i32(b.stove_reserved);   // M42 (versjon 32)
    w.pod_vec(b.mask);   // v0.68 (versjon 34)
    w.i32(b.extends); w.u8(b.merged ? 1 : 0);   // v0.69 (versjon 35)
    w.i32(b.extra);   // M45 (versjon 36)
    w.f32(b.thresh_acc);   // M45 (versjon 37)
    w.f32(b.fire); w.i32(b.fire_ticks); w.i32(b.fire_water);   // M47 (versjon 39)
    w.i32(b.rack_fish); w.f32(b.rack_dry);   // M48 (versjon 40)
    w.i32(b.mill_extra_stock); w.i32(b.mill_extra_reserved); w.i32(b.kiln_left); w.i64(b.kiln_idle_from);   // M49 (versjon 41)
    w.i32(b.tar); w.i32(b.tar_reserved); w.u8(b.boat_tarred ? 1 : 0); w.f32(b.boat_acc);
    w.i32(b.farm_name); w.i32(b.farm_prefix);   // M50 (versjon 42)
    w.u8(b.float_logs ? 1 : 0);   // M56 (versjon 49)
    w.i32(b.refit);   // v0.86 (versjon 47)
    for (int k = 0; k < 3; ++k) { w.i32(b.refit_need[k]); w.i32(b.refit_got[k]); w.i32(b.refit_reserved[k]); }
    w.i32(b.refit_units); w.i32(b.refit_work); w.i32(b.refit_done); w.i32(b.refit_working);
    if (g_save_goods == kGoodCount) { put_goods(w, b.cargo_in); put_goods(w, b.cargo_out); }   // M73 (versjon 66)
    if (g_save_goods == kGoodCount) {   // M74 (versjon 71)
        w.f32(b.soil); w.u8(b.crop); w.u8(b.crop_plan); w.u8(b.crop_last);
        w.i32(b.crop_years); w.i32(b.crop_year); w.i32(b.harvested); w.u8(b.soil_told ? 1 : 0);
        w.u8(static_cast<uint8_t>(b.stack_good));
    }
}
Building get_building(ByteReader& r) {
    Building b;
    b.id = r.i32(); b.type = r.i32(); b.x = r.i32(); b.y = r.i32();
    b.w = r.i32(); b.h = r.i32();
    b.foundation = r.u8() != 0;
    b.condition = r.f32(); b.repairing = r.u8() != 0; b.repair_reserved = r.i32(); b.decay_warned = r.u8() != 0;
    b.grazed = r.f32();
    if (b.w <= 0 || b.h <= 0) r.fail();
    b.state = static_cast<BuildingState>(r.u8());
    b.timber_delivered = r.i32(); b.timber_reserved = r.i32(); b.work_done = r.i32(); b.workers_wanted = r.i32();
    b.workers = get_ints(r);
    b.stock = get_goods(r);
    b.stock_reserved_out = get_goods(r);
    b.stock_reserved_in = r.i32();
    b.household = r.i32();
    b.unreachable_until = r.i64();
    b.field = r.pod_vec<FieldTile>();
    b.sow_day = r.pod_vec<int16_t>();
    b.reserved_tile = r.pod_vec<uint8_t>();
    b.frost_day = r.i32(); b.grain_stack = r.i32(); b.stack_reserved = r.i32();
    b.firewood = r.i32(); b.firewood_reserved_in = r.i32(); b.firewood_reserved_out = r.i32();
    b.timber_in = r.i32(); b.timber_reserved_in = r.i32(); b.chop_reserved = r.i32();
    b.stone_delivered = r.i32(); b.stone_reserved = r.i32();
    b.stone_stack = r.i32(); b.stone_stack_reserved = r.i32(); b.quarry_reserved = r.i32();
    b.quarry_richness = r.f32(); b.spoil_acc = r.f32();
    b.fish_stack = r.i32(); b.fish_stack_reserved = r.i32(); b.fish_reserved = r.i32();   // M14
    b.fish_richness = r.f32(); b.fish_sea = r.u8() != 0;
    b.burn_acc = r.f32();
    b.last_burn_tick = r.i64();
    b.cows = r.i32(); b.hay = r.i32(); b.hay_reserved_in = r.i32();
    b.hay_acc = r.f32(); b.milk_acc = r.f32();
    b.milk_ready = r.i32(); b.milk_reserved = r.i32(); b.cheese_stack = r.i32(); b.cheese_stack_reserved = r.i32();
    b.hungry_days = r.i32();
    b.hay_reserved_out = r.i32(); b.dryness = r.f32(); b.rot_acc = r.f32();
    const uint8_t rot = r.u8();
    if (rot > 1) r.fail();
    b.rot_reported = rot == 1;
    return b;
}

void put_person(ByteWriter& w, const Person& p) {
    w.i32(p.id);
    w.str(p.first_name);
    w.str(p.patronym);
    w.u8(static_cast<uint8_t>(p.sex));
    w.i64(p.birth_tick);
    put_ints(w, p.traits);
    w.i32(p.household); w.i32(p.mother); w.i32(p.father); w.i32(p.partner);
    put_ints(w, p.children);
    w.u64(p.genome.genes.size());
    for (const auto& g : p.genome.genes) { w.u8(g[0]); w.u8(g[1]); }
    w.u8(p.dead);
    w.i64(p.death_tick);
    w.u8(static_cast<uint8_t>(p.death_cause));
    w.i64(p.pregnant_until);
    w.i32(p.pregnancy_father);
    w.i64(p.childhood_hunger_ticks);
    w.u8(p.stunted);
    w.i32(p.school_days);   // M45 (versjon 37)
    for (int k = 0; k < kSkillCount; ++k) { w.u8(p.skills[k]); w.i32(p.skill_xp[k]); }   // M53 (versjon 45)
    w.u8(p.came_of_age ? 1 : 0);
    w.u8(p.kaar ? 1 : 0);   // M54 (versjon 46)
    w.u32(static_cast<uint32_t>(p.genome.looks.size()));   // M58 (versjon 51)
    for (const auto& a : p.genome.looks) { w.f32(a[0]); w.f32(a[1]); }
    w.u32(p.marks);   // M58 (versjon 52)
    if (g_save_goods == kGoodCount) {   // versjon 64 (ikke i det gamle formatet testen skriver)
        w.u64(p.uid);
        for (uint64_t k : p.kin) w.u64(k);
        w.i32(p.came_from); w.i32(p.moved_to); w.i32(p.line_place);
        w.u64(p.promised_to);   // versjon 70
        w.u8(static_cast<uint8_t>(p.bonds.size()));   // M75 (versjon 72)
        for (const Bond& b : p.bonds) { w.i32(b.other); w.u8(static_cast<uint8_t>(b.value)); w.u8(b.cause); }
    }
}
Person get_person(ByteReader& r) {
    Person p;
    p.id = r.i32();
    p.first_name = r.str();
    p.patronym = r.str();
    p.sex = static_cast<Sex>(r.u8());
    p.birth_tick = r.i64();
    p.traits = get_ints(r);
    p.household = r.i32(); p.mother = r.i32(); p.father = r.i32(); p.partner = r.i32();
    p.children = get_ints(r);
    uint64_t genes = r.u64();
    if (genes > r.left() / 2) { r.fail(); return p; }
    p.genome.genes.resize(genes);
    for (auto& g : p.genome.genes) { g[0] = r.u8(); g[1] = r.u8(); }
    p.dead = r.u8() != 0;
    p.death_tick = r.i64();
    p.death_cause = static_cast<DeathCause>(r.u8());
    p.pregnant_until = r.i64();
    p.pregnancy_father = r.i32();
    p.childhood_hunger_ticks = r.i64();
    p.stunted = r.u8() != 0;
    if (g_file_version >= 37) p.school_days = r.i32();
    if (g_file_version >= 45) {   // M53 (eldre lagringer: alle får grunnlaget sitt neste dag)
        for (int k = 0; k < kSkillCount; ++k) {
            p.skills[k] = std::min<uint8_t>(r.u8(), 100);
            p.skill_xp[k] = static_cast<uint16_t>(std::clamp(r.i32(), 0, 1000));
        }
        p.came_of_age = r.u8() != 0;
    }
    if (g_file_version >= 46) p.kaar = r.u8() != 0;   // M54
    if (g_file_version >= 51) {   // M58
        const uint32_t n = r.u32();
        if (n > 256) { r.fail(); return p; }
        p.genome.looks.resize(n);
        for (auto& a : p.genome.looks)
            for (float& v : a) {
                v = r.f32();
                if (!(v >= -0.5f && v <= 1.5f)) { r.fail(); return p; }
            }
    }
    if (g_file_version >= 52) p.marks = static_cast<uint16_t>(r.u32() & kMarkAll);
    if (g_file_version >= 64) {
        p.uid = r.u64();
        for (uint64_t& k : p.kin) k = r.u64();
        p.came_from = r.i32(); p.moved_to = r.i32(); p.line_place = r.i32();
        if (g_file_version >= 70) p.promised_to = r.u64();
        if (g_file_version >= 72) {   // M75
            const int n = r.u8();
            if (n > kBondMax) { r.fail(); return p; }
            for (int i = 0; i < n; ++i) {
                Bond b;
                b.other = r.i32();
                b.value = static_cast<int8_t>(r.u8());
                b.cause = r.u8();
                p.bonds.push_back(b);
            }
        }
    }
    return p;
}

void put_agent(ByteWriter& w, const Agent& a) {
    w.f32(a.x); w.f32(a.y);
    w.u8(static_cast<uint8_t>(a.state));
    w.i32(a.tx); w.i32(a.ty);
    put_ints(w, a.path);
    w.u64(a.path_i);
    w.i32(a.wait); w.i32(a.need_cooldown); w.i32(a.carry);
    w.u8(static_cast<uint8_t>(a.carry_good));
    put_job(w, a.job);
    if (g_save_goods == kGoodCount) w.f32(a.detour);   // v1.05 (ikke i det gamle formatet testen skriver)
}
Agent get_agent(ByteReader& r) {
    Agent a;
    a.x = r.f32(); a.y = r.f32();
    a.state = static_cast<AgentState>(r.u8());
    a.tx = r.i32(); a.ty = r.i32();
    a.path = get_ints(r);
    a.path_i = static_cast<size_t>(r.u64());
    a.wait = r.i32(); a.need_cooldown = r.i32(); a.carry = r.i32();
    a.carry_good = static_cast<Good>(r.u8());
    a.job = get_job(r);
    if (g_file_version >= 62) a.detour = std::clamp(r.f32(), 1.f, 10.f);
    return a;
}

// M72: folk på reise
void put_log(ByteWriter& w, const PersonLog& lg) {
    w.u8(static_cast<uint8_t>(kJobKindCount));
    for (int32_t v : lg.done) w.i32(v);
    w.u8(static_cast<uint8_t>(kGoodCount));
    for (int32_t v : lg.carried) w.i32(v);
    w.i32(lg.build_ticks);
    w.f32(lg.walked);
    w.u32(static_cast<uint32_t>(lg.events.size()));
    for (const LifeEvent& e : lg.events) { w.i64(e.tick); w.u8(static_cast<uint8_t>(e.kind)); w.i32(e.a); }
}
PersonLog get_log(ByteReader& r) {
    PersonLog lg;
    const int kinds = r.u8();
    for (int k = 0; k < kinds; ++k) { const int32_t v = r.i32(); if (k < kJobKindCount) lg.done[k] = v; }
    const int goods = r.u8();
    for (int k = 0; k < goods; ++k) { const int32_t v = r.i32(); if (k < kGoodCount) lg.carried[k] = v; }
    lg.build_ticks = r.i32();
    lg.walked = r.f32();
    const uint32_t n = r.u32();
    if (n > r.left() / 13) { r.fail(); return lg; }
    for (uint32_t k = 0; k < n; ++k) {
        LifeEvent e;
        e.tick = r.i64(); e.kind = static_cast<LifeKind>(r.u8()); e.a = r.i32();
        lg.events.push_back(e);
    }
    return lg;
}
void put_group(ByteWriter& w, const MovingGroup& g) {
    w.i32(g.from); w.i64(g.tick);
    w.u32(static_cast<uint32_t>(g.people.size()));
    for (size_t i = 0; i < g.people.size(); ++i) {
        put_person(w, g.people[i]);
        put_log(w, g.logs[i]);
        const Needs& n = g.needs[i];
        w.f32(n.hunger); w.f32(n.warmth); w.f32(n.health); w.f32(n.mood); w.f32(n.grief); w.i32(n.grief_for);
        for (int d : g.sick[i].immune_until) w.i32(d);
    }
}
MovingGroup get_group(ByteReader& r) {
    MovingGroup g;
    g.from = r.i32(); g.tick = r.i64();
    const uint32_t n = r.u32();
    if (n > r.left() / 32) { r.fail(); return g; }
    const int size = static_cast<int>(n);
    for (uint32_t i = 0; i < n && r.ok(); ++i) {
        Person p = get_person(r);
        for (int v : {p.mother, p.father, p.partner, p.pregnancy_father}) if (v < -1 || v >= size) r.fail();
        for (int c : p.children) if (c < 0 || c >= size) r.fail();
        g.people.push_back(std::move(p));
        g.logs.push_back(get_log(r));
        Needs nd;
        nd.hunger = r.f32(); nd.warmth = r.f32(); nd.health = r.f32(); nd.mood = r.f32(); nd.grief = r.f32(); nd.grief_for = r.i32();
        g.needs.push_back(nd);
        Sickness s;
        for (int& d : s.immune_until) d = r.i32();
        g.sick.push_back(s);
    }
    return g;
}

template <class K, class V>
void put_map(ByteWriter& w, const std::map<K, V>& m) {
    w.u64(m.size());
    for (const auto& [k, v] : m) { w.i64(k); w.i64(v); }
}
template <class K, class V>
std::map<K, V> get_map(ByteReader& r) {
    std::map<K, V> m;
    uint64_t n = r.u64();
    if (n > r.left() / 16) { r.fail(); return m; }
    for (uint64_t i = 0; i < n; ++i) {
        K k = static_cast<K>(r.i64());
        m[k] = static_cast<V>(r.i64());
    }
    return m;
}

template <class T, class F>
void put_list(ByteWriter& w, const std::vector<T>& v, F put) {
    w.u64(v.size());
    for (const T& x : v) put(w, x);
}
template <class T, class F>
std::vector<T> get_list(ByteReader& r, F get, size_t min_bytes) {
    std::vector<T> v;
    uint64_t n = r.u64();
    if (n > r.left() / min_bytes) { r.fail(); return v; }
    for (uint64_t i = 0; i < n && r.ok(); ++i) v.push_back(get(r));
    return v;
}

}  // namespace

std::vector<uint8_t> Settlement::save(uint32_t as_version) const {
    const bool v55 = as_version == 55;
    g_save_goods = v55 ? 25 : kGoodCount;
    ByteWriter w;
    w.raw(kMagic, 4);
    w.u32(v55 ? 55u : kSaveVersion);
    w.i32(v_->w);
    w.i32(v_->h);
    w.u64(types_.size());
    w.i64(tick_);
    w.u64(rng_.raw_state());
    w.u64(rng_.raw_inc());
    w.i32(ox_); w.i32(oy_); w.i32(home_region_);
    w.f32(base_cold_); w.f32(min_cost_);
    w.i32(last_day_);
    w.i32(births_year_);
    w.i32(grain_spoiled_year_);
    w.i32(deaths_year_);
    w.i32(loose_cows_); w.i32(loose_hungry_days_); w.i32(calves_year_); w.i32(cows_died_year_);   // M9
    // M10: vær og værets generator
    w.u64(weather_rng_.raw_state()); w.u64(weather_rng_.raw_inc());
    w.u8(static_cast<uint8_t>(weather_)); w.i32(dry_streak_); w.i32(wet_streak_); w.f32(wetness_);
    // M16: flyttingens generator og årstall
    w.u64(migrate_rng_.raw_state()); w.u64(migrate_rng_.raw_inc());
    w.i32(moved_in_year_); w.i32(moved_out_year_);
    w.u64(hazard_rng_.raw_state()); w.u64(hazard_rng_.raw_inc());   // M17
    w.u64(year_rng_.raw_state()); w.u64(year_rng_.raw_inc()); w.u8(static_cast<uint8_t>(year_kind_));   // M18
    put_grid(w, objects_);
    put_grid(w, cost_);
    put_grid(w, regions_);
    put_grid(w, occupied_);
    put_ints(w, region_sizes_);
    put_list(w, buildings_, put_building);
    put_map(w, ground_);
    for (int g = 0; g < g_save_goods; ++g) { w.i64(produced_[g]); w.i64(consumed_[g]); w.i64(lost_[g]); }
    put_list(w, founders_.people, put_person);
    put_list(w, founders_.households, [](ByteWriter& bw, const Household& h) {
        bw.i32(h.id);
        put_ints(bw, h.members);
        bw.i32(h.home_x);
        bw.i32(h.home_y);
        bw.i32(h.unhappy_days);   // M16
        bw.i64(h.burned_until);   // M47 (versjon 39)
    });
    put_list(w, agents_, put_agent);
    put_list(w, needs_, [](ByteWriter& bw, const Needs& n) {
        bw.f32(n.hunger); bw.f32(n.warmth); bw.f32(n.health);
        bw.f32(n.mood); bw.f32(n.grief); bw.i32(n.grief_for);   // M15
        bw.i32(n.mourn_for); bw.i64(n.mourn_until);              // M23
        bw.i32(n.packed);   // v0.93 (versjon 53)
    });
    put_ints(w, workplace_);
    w.pod_vec(std::vector<int>(tree_reserved_.begin(), tree_reserved_.end()));
    put_map(w, ground_reserved_);
    put_map(w, unreachable_tiles_);
    // Stikø: den som søkte nå, først (søket startes på nytt etter lasting)
    std::vector<int> queue;
    if (active_search_ >= 0) queue.push_back(active_search_);
    queue.insert(queue.end(), path_queue_.begin(), path_queue_.end());
    put_ints(w, queue);
    put_list(w, commands_, [](ByteWriter& bw, const Command& c) {
        bw.u8(static_cast<uint8_t>(c.kind)); bw.i32(c.a); bw.i32(c.b); bw.i32(c.c); bw.i32(c.d); bw.i32(c.e); bw.i32(c.f);
        put_ints(bw, c.tiles);   // versjon 68: veien som er bestilt i samme øyeblikk som det lagres
    });
    put_list(w, events_, [](ByteWriter& bw, const Event& e) {
        bw.i64(e.tick); bw.u8(static_cast<uint8_t>(e.kind)); bw.i32(e.a); bw.i32(e.b);
    });
    put_grid(w, explored_);   // M22 (versjon 14)
    put_list(w, corpses_, [](ByteWriter& bw, const Corpse& c) {   // M23 (versjon 15)
        bw.i32(c.person); bw.f32(c.x); bw.f32(c.y); bw.u8(static_cast<uint8_t>(c.state)); bw.f32(c.rot);
        bw.i32(c.carrier); bw.i32(c.grave); bw.u8(c.rot_warned ? 1 : 0); bw.i64(c.unreachable_until);
    });
    for (uint8_t pr : work_priority_) w.u8(pr);   // M24 (versjon 15)
    w.u8(tools_on_ ? 1 : 0); w.f32(tool_wear_acc_);   // M28 (versjon 19)
    w.u8(clothes_on_ ? 1 : 0); w.f32(clothes_wear_acc_);   // M30 (versjon 21)
    w.f32(snow_cm_);   // v0.56 (versjon 23)
    w.u64(gene_rng_.raw_state()); w.u64(gene_rng_.raw_inc());   // M32 (versjon 24)
    w.u64(fire_rng_.raw_state()); w.u64(fire_rng_.raw_inc());   // M47 (versjon 39)
    put_list(w, chronicle_, [](ByteWriter& bw, const Event& e) {   // M50 (versjon 42)
        bw.i64(e.tick); bw.u8(static_cast<uint8_t>(e.kind)); bw.i32(e.a); bw.i32(e.b);
    });
    w.u64(sick_rng_.raw_state()); w.u64(sick_rng_.raw_inc());   // M51 (versjon 43)
    if (g_save_goods == kGoodCount) { w.u64(bond_rng_.raw_state()); w.u64(bond_rng_.raw_inc()); }   // M75 (versjon 72)
    w.i64(epidemic_until_); w.i32(last_epidemic_year_); w.i64(epidemic_check_day_); w.i32(epidemic_deaths_);
    put_list(w, sick_, [](ByteWriter& bw, const Sickness& k) {
        bw.u8(k.kind); bw.f32(k.progress); bw.f32(k.length); bw.f32(k.severity);
        for (int d : k.immune_until) bw.i32(d);
    });
    w.u64(predator_rng_.raw_state()); w.u64(predator_rng_.raw_inc());   // M52 (versjon 44)
    w.f32(wolf_pressure_); w.f32(bear_pressure_); w.f32(wolf_base_); w.f32(bear_base_); w.i32(predator_taken_year_);
    w.u8(heir_rule_);   // M54 (versjon 46)
    w.u8(holidays_on_); w.u8(holiday_today_); w.i32(holiday_mood_); w.i32(holiday_mood_hold_);   // M55 (versjon 48)
    w.u8(yule_ale_ ? 1 : 0); w.u8(yule_poor_ ? 1 : 0); w.i32(feast_year_);
    w.u8(float_season_ ? 1 : 0); w.i32(float_arrived_); w.i32(float_lost_);   // M56 (versjon 49)
    w.u64(floating_.size());
    for (const FloatGroup& g : floating_) { w.i32(g.tile); w.i32(g.count); w.f32(g.lost_acc); }
    w.u8(ice_ ? 1 : 0); w.u8(ice_unsafe_ ? 1 : 0); w.u8(ice_warned_ ? 1 : 0);   // M57 (versjon 50)
    w.i32(ice_days_); w.i32(cold_streak_); w.i32(warm_streak_);
    w.u64(ice_rng_.raw_state()); w.u64(ice_rng_.raw_inc());
    w.u64(look_rng_.raw_state()); w.u64(look_rng_.raw_inc());   // M58 (versjon 51)
    w.u64(regrow_.size());   // v0.95 (versjon 54)
    for (const Regrow& g : regrow_) { w.i32(g.tile); w.i32(g.day); w.u8(g.kind); w.u8(g.stage); w.u8(g.max_size); }
    if (!v55) {   // v0.99 (versjon 57): handelen og varene som kom med skip
        w.u8(static_cast<uint8_t>(g_save_goods));
        for (int g = 0; g < g_save_goods; ++g) { w.i64(sold_[g]); w.i64(bought_[g]); w.i64(shipped_in_[g]); }
        w.f32(trade_income_); w.f32(trade_spent_);
        // M59 (versjon 58): slutten og katastrofen
        w.u8(static_cast<uint8_t>(ending_mode_)); w.u8(ending_ack_);
        w.i32(founder_count_); w.i32(peak_alive_);
        w.i32(family_); w.i64(chapter_from_); w.i32(chapter_people_); w.i32(chapter_generations_);   // M77 (versjon 74)
        w.i32(disaster_kind_); w.i64(disaster_tick_); w.i64(disaster_struck_); w.i64(disaster_until_);
        w.i32(famine_left_);
        w.u64(disaster_rng_.raw_state()); w.u64(disaster_rng_.raw_inc());
        // M60–M62 (versjon 59): bare rutene med slitasje eller vei
        uint32_t used = 0;
        for (size_t i = 0; i < track_.size(); ++i) used += track_[i] != 0 || wear_[i] != 0;
        w.u32(used);
        for (size_t i = 0; i < track_.size(); ++i)
            if (track_[i] != 0 || wear_[i] != 0) { w.i32(static_cast<int32_t>(i)); w.u8(track_[i]); w.i32(wear_[i]); }
        w.u32(static_cast<uint32_t>(road_plan_.size()));
        for (const auto& [i, t] : road_plan_) { w.i32(i); w.i32(t); }
        w.i32(road_built_); w.f32(cart_wear_acc_); w.f32(pack_wear_acc_);
        w.i32(partner_land_); w.i32(partner_sea_); w.i32(market_next_);
        w.u32(static_cast<uint32_t>(town_visits_.size()));
        for (const auto& [t, d] : town_visits_) { w.i32(t); w.i32(d); }
        w.u8(fine_tools_ ? 1 : 0); w.f32(shoe_wear_acc_);   // M65 (versjon 61)
        put_list(w, orders_, [](ByteWriter& bw, const TownOrder& o) {   // v1.06 (versjon 63)
            bw.i32(o.id); bw.i32(o.town); bw.u8(o.sea ? 1 : 0); bw.u8(o.accepted ? 1 : 0); bw.i32(gi(o.good));
            bw.i32(o.amount); bw.i32(o.done); bw.i32(o.days); bw.i32(o.due); bw.f32(o.pay);
        });
        w.i32(next_order_); w.i32(orders_done_); w.u8(rank_); w.i32(inn_guests_year_); w.i32(inn_news_until_);
        w.u64(order_rng_.raw_state()); w.u64(order_rng_.raw_inc());
        w.i32(place_);   // versjon 64
        w.f32(swe_);     // M73 (versjon 65)
        put_list(w, trips_, [](ByteWriter& bw, const Trip& t) {   // M73 (versjon 66)
            bw.i32(t.id); bw.i32(t.town); put_goods(bw, t.load); bw.i32(t.sold); bw.i32(t.bought);
            bw.i32(t.carts); bw.i32(t.packs); bw.i32(t.sleds); bw.i32(t.leads);   // versjon 67
        });
        w.u32(heavy_warned_);
        put_list(w, dropped_, [](ByteWriter& bw, const Dropped& d) { bw.i32(d.tile); put_goods(bw, d.load); });
        w.i32(road_out_.town); w.i32(road_out_.crew); w.f32(road_out_.done); w.f32(road_out_.meal);   // versjon 68
        w.u8(road_out_.paid ? 1 : 0); w.i32(road_out_.built);
        put_list(w, road_out_.cells, [](ByteWriter& bw, const RoadCell& c) { bw.i32(c.cell); bw.f32(c.days); bw.i32(c.timber); });
        put_ints(w, road_built_out_);
        put_ints(w, animal_orders_); w.i32(animals_due_);   // versjon 69
        put_ints(w, drove_.barns); put_ints(w, drove_.path); w.f32(drove_.progress);
        put_list(w, ships_, [](ByteWriter& bw, const ShipPlan& s) { bw.i32(s.place); put_goods(bw, s.goods); });
        w.i32(ship_plan_day_);
        w.u32(static_cast<uint32_t>(neighbours_.size()));   // M72 (versjon 70)
        for (const auto& [p, n] : neighbours_) {
            w.i32(p); w.str(n.name); w.i32(n.town); w.f32(n.goodwill); w.f32(n.theirs); w.i32(n.asked_day); w.i32(n.days); w.u8(n.alive ? 1 : 0);
            w.u8(n.epidemic ? 1 : 0); w.i32(n.hungry);   // versjon 73
        }
        put_list(w, departures_, [](ByteWriter& bw, const Departure& d) {
            put_ints(bw, d.ids); bw.i32(d.to); bw.i32(d.tile); bw.i32(d.day); bw.i32(d.days); bw.u8(d.why);
        });
        put_list(w, convoys_, [](ByteWriter& bw, const Convoy& c) {
            bw.i32(c.from); bw.i32(c.to); bw.i64(c.arrive); put_goods(bw, c.goods); put_group(bw, c.people); bw.u8(c.why); bw.u8(c.sick ? 1 : 0);
        });
        put_list(w, asks_, [](ByteWriter& bw, const NeighbourAsk& a) {
            bw.i32(a.id); bw.i32(a.place); bw.u8(static_cast<uint8_t>(a.kind)); bw.u8(static_cast<uint8_t>(a.good));
            bw.i32(a.amount); bw.i32(a.until); bw.u8(a.accepted ? 1 : 0); bw.i32(a.household);
        });
        put_list(w, promises_, [](ByteWriter& bw, const HelpPromise& p) {
            bw.i32(p.to); bw.u8(static_cast<uint8_t>(p.good)); bw.i32(p.left); bw.i32(p.until); bw.i32(p.days); bw.i32(p.town);
            bw.f32(p.exit_x); bw.f32(p.exit_y); bw.u8(p.sea ? 1 : 0); bw.u8(p.road ? 1 : 0);
        });
        w.i32(next_ask_); w.i32(ask_place_); w.i32(help_day_); w.i32(refugee_day_); w.i32(kin_day_);
        w.u64(kin_rng_.raw_state()); w.u64(kin_rng_.raw_inc());
        {
            std::vector<int> leaving;
            for (const Household& h : founders_.households) if (h.leaving) leaving.push_back(h.id);
            put_ints(w, leaving);
        }
        w.u8(static_cast<uint8_t>(policy2_));   // M76 (versjon 73)
        for (int32_t v : {case_kind_, case_choice_, case_a_, case_b_, case_losers_until_, case_house_, case_sibling_, case_road_days_, case_road_town_}) w.i32(v);
        w.u8(case_road_only_ ? 1 : 0); w.u8(case_rumour_ ? 1 : 0);
        for (int k = 0; k < kCaseKinds; ++k) { w.i32(case_effect_[k]); w.i32(case_until_[k]); w.i32(case_raised_[k]); }
        put_ints(w, case_losers_);
        put_list(w, loans_, [](ByteWriter& bw, const GrainLoan& l) {
            bw.i32(l.place); bw.i32(l.amount); bw.i32(l.sent); bw.i32(l.due); bw.u8(l.promised ? 1 : 0); bw.u8(l.late ? 1 : 0);
        });
        w.u64(case_rng_.raw_state()); w.u64(case_rng_.raw_inc());
        w.u8(steward_); w.u8(steward_profile_);   // M63 (versjon 60)
        w.u32(static_cast<uint32_t>(steward_failed_.size()));
        for (int d : steward_failed_) w.i32(d);
        w.u32(static_cast<uint32_t>(village_markets_.size()));
        for (const auto& [t, m] : village_markets_) {
            w.i32(t); w.u8(m.alive); w.u32(m.wants); w.u32(m.makes);
            for (int k = 0; k < kGoodCount; ++k) { w.i32(m.stock[k]); w.i32(m.demand[k]); }
        }
        w.u32(static_cast<uint32_t>(village_deals_.size()));
        for (const VillageDeal& q : village_deals_) { w.i32(q.town); w.i32(gi(q.good)); w.i32(q.n); }
    }
    w.u64(history_.size());   // v0.96 (versjon 55); v0.97 (versjon 56): antallet tall, så tallene
    if (v55) {   // versjon 55: fjorten faste tall
        using S = HistStat;
        for (const HistoryPoint& h : history_) {
            w.i32(h.day);
            for (S k : {S::People, S::Homeless, S::Food, S::Firewood, S::Animals, S::Births, S::Deaths, S::BirthsYear, S::DeathsYear})
                w.i32(static_cast<int32_t>(h[k]));
            for (S k : {S::FoodDays, S::FirewoodDays, S::HayDays, S::Mood}) w.f32(h[k]);
        }
    } else {
        w.u32(static_cast<uint32_t>(kHistStats));
        for (const HistoryPoint& h : history_) {
            w.i32(h.day);
            for (float v : h.v) w.f32(v);
        }
    }
    // Livshistorie (versjon 25): JobKind-tellere, varer, bygging, strekning og hendelser per person
    w.u32(static_cast<uint32_t>(logs_.size()));
    for (const PersonLog& lg : logs_) {
        w.u8(static_cast<uint8_t>(kJobKindCount));
        for (int32_t v : lg.done) w.i32(v);
        w.u8(static_cast<uint8_t>(g_save_goods));
        for (int k = 0; k < g_save_goods; ++k) w.i32(lg.carried[k]);
        w.i32(lg.build_ticks);
        w.f32(lg.walked);
        w.u32(static_cast<uint32_t>(lg.events.size()));
        for (const LifeEvent& e : lg.events) { w.i64(e.tick); w.u8(static_cast<uint8_t>(e.kind)); w.i32(e.a); }
    }
    w.u32(static_cast<uint32_t>(deposit_found_.size()));   // M33 (versjon 26)
    for (uint8_t f : deposit_found_) w.u8(f);
    w.i32(boat_trips_); w.u8(bank_found_ ? 1 : 0); w.i32(skrei_year_);   // M34 (versjon 27)
    w.i32(hunt_meat_count_);   // M35 (versjon 28)
    w.u8(neighbour_dirs_); w.u8(neighbours_explored_);   // M37 (versjon 29)
    w.u8(static_cast<uint8_t>(g_save_goods));   // M39 (versjon 30): handel
    for (int k = 0; k < g_save_goods; ++k) { w.u8(trade_mode_[k]); w.i32(trade_level_[k]); }
    w.f32(trade_credit_); w.f32(trade_relation_); w.i32(trade_visits_);
    w.u8(static_cast<uint8_t>(policy_));   // M40 (versjon 31)
    w.i32(horse_order_);   // M42 (versjon 32)
    w.u64(valley_fingerprint(*v_));   // feilliste (versjon 33): dalen bygda ble lagret i
    w.str(scenario_id_);   // M46 (versjon 38)
    w.i32(daughters_sent_);
    w.u32(static_cast<uint32_t>(goals_.size()));
    for (const Goal& g : goals_) { w.str(g.id); w.u8(static_cast<uint8_t>(g.kind)); w.i32(g.target); w.i32(g.type); w.i64(g.done); }
    return w.take();
}

std::unique_ptr<Settlement> Settlement::load(std::shared_ptr<const Valley> v, const PeopleData& data,
                                             std::vector<BuildingType> types, const SettlementParams& p,
                                             const uint8_t* bytes, size_t n, std::string* error,
                                             std::vector<GoodType> goods) {
    auto fail = [&](const std::string& msg) -> std::unique_ptr<Settlement> {
        if (error) *error = msg;
        return nullptr;
    };
    if (!v || bytes == nullptr || n < 8 || std::memcmp(bytes, kMagic, 4) != 0) return fail("not a save file");
    ByteReader r(bytes + 4, n - 4);
    const uint32_t version = r.u32();
    if (version != kSaveVersion && (version < 12 || version > kSaveVersion)) return fail("different version (" + std::to_string(version) + ")");
    g_file_version = version;
    g_file_goods = version >= 61 ? kGoodCount : version >= 59 ? 27 : version >= 44 ? 25 : version >= 41 ? 24 : version >= 40 ? 22 : version >= 37 ? 21 : version >= 32 ? 20 : version >= 28 ? 17 : version >= 22 ? 16 : version >= 21 ? 15 : version >= 20 ? 13 : version >= 19 ? 12 : version >= 18 ? 10 : version >= 17 ? 9 : 8;   // M29: kjøtt i 20   // M26 mel 17, M27 bord 18, M28 malm/jern 19
    const int w = r.i32(), h = r.i32();
    const uint64_t ntypes = r.u64();
    if (!r.ok()) return fail("the file is damaged");
    if (w != v->w || h != v->h) return fail("the save belongs to another valley");
    // Nye byggtyper legges alltid sist (M22: utforskerbu), så eldre lagringer med færre typer kan lastes
    if (ntypes > types.size()) return fail("the building types have changed since the save");

    auto s = std::make_unique<Settlement>(v, data, std::move(types), 0, p, std::move(goods));
    s->tick_ = r.i64();
    const uint64_t st = r.u64(), inc = r.u64();
    s->rng_.set_raw(st, inc);
    s->kin_rng_ = Pcg32(st, kKinSeq);   // M72: eldre lagringer; versjon 70 har den lenger ned
    s->ox_ = r.i32(); s->oy_ = r.i32(); s->home_region_ = r.i32();
    s->base_cold_ = r.f32(); s->min_cost_ = r.f32();
    s->last_day_ = r.i32();
    s->births_year_ = r.i32();
    s->grain_spoiled_year_ = r.i32();
    s->deaths_year_ = r.i32();
    s->loose_cows_ = r.i32(); s->loose_hungry_days_ = r.i32(); s->calves_year_ = r.i32(); s->cows_died_year_ = r.i32();
    if (s->loose_cows_ < 0 || s->loose_hungry_days_ < 0) return fail("invalid cows");
    {
        const uint64_t ws = r.u64(), wi = r.u64();
        s->weather_rng_.set_raw(ws, wi);
        const uint8_t wt = r.u8();
        s->weather_ = static_cast<Weather>(wt <= 2 ? wt : 0);
        s->dry_streak_ = r.i32(); s->wet_streak_ = r.i32(); s->wetness_ = r.f32();
        if (wt > 2 || s->dry_streak_ < 0 || s->wet_streak_ < 0) return fail("invalid weather");
    }
    {   // M16
        const uint64_t ms = r.u64(), mi = r.u64();
        s->migrate_rng_.set_raw(ms, mi);
        s->moved_in_year_ = r.i32(); s->moved_out_year_ = r.i32();
        if (s->moved_in_year_ < 0 || s->moved_out_year_ < 0) return fail("the file is damaged");
        const uint64_t hs = r.u64(), hi = r.u64();   // M17
        s->hazard_rng_.set_raw(hs, hi);
        const uint64_t ys = r.u64(), yi = r.u64();   // M18
        s->year_rng_.set_raw(ys, yi);
        const uint8_t yk = r.u8();
        if (yk > 2) return fail("the file is damaged");
        s->year_kind_ = static_cast<YearKind>(yk);
    }
    s->objects_ = get_grid<uint8_t>(r);
    s->cost_ = get_grid<float>(r);
    s->regions_ = get_grid<int32_t>(r);
    s->occupied_ = get_grid<int32_t>(r);
    s->region_sizes_ = get_ints(r);
    s->buildings_ = get_list<Building>(r, [&](ByteReader& br) {
        Building b = get_building(br);
        if (version >= 13) b.lodgers = get_ints(br);   // M21
        if (version >= 15) {   // M23
            b.graves = get_ints(br);
            b.graves_reserved = br.i32();
        }
        if (version >= 16) {   // M25
            b.stone_walls = br.u8() != 0;
            b.manure_cellar = br.u8() != 0;
            b.floors = br.i32();
            if (b.floors < 1 || b.floors > 2) br.fail();
            b.manure = br.i32(); b.manure_reserved = br.i32(); b.manure_acc = br.f32();
            b.fertilized = br.i32(); b.fertilize_reserved = br.i32();
        }
        if (version >= 17) {   // M26
            b.mill_in_stock = br.i32(); b.mill_in_reserved = br.i32(); b.grind_reserved = br.i32();
            b.mill_stack = br.i32(); b.mill_stack_reserved = br.i32(); b.mill_power = br.f32();
            if (b.mill_in_stock < 0 || b.mill_stack < 0) br.fail();
        }
        if (version >= 18) {   // M27
            b.planks = br.u8() != 0;
            b.planks_delivered = br.i32(); b.planks_reserved = br.i32();
            if (b.planks_delivered < 0 || b.planks_reserved < 0) br.fail();
        }
        b.game_base = version >= 20 ? br.f32() : b.fish_richness;   // M29
        if (version >= 22) {   // M31
            const int g = br.u8();
            if (g >= kGoodCount) br.fail();
            else b.mill_in_good = static_cast<Good>(g);
        }
        if (version >= 61) {   // M65
            const int g = br.u8();
            if (g >= kGoodCount) br.fail();
            else b.mill_out_good = static_cast<Good>(g);
        }
        if (version >= 32) {   // M42
            b.glass = br.i32(); b.glass_reserved = br.i32(); b.stove = br.u8() != 0; b.stove_reserved = br.i32();
            if (b.glass < 0 || b.glass_reserved < 0 || b.stove_reserved < 0) br.fail();
        }
        if (version >= 34) {   // v0.68
            b.mask = br.pod_vec<uint8_t>();
            if (!b.mask.empty() && b.mask.size() != static_cast<size_t>(b.w) * b.h) br.fail();
        }
        if (version >= 35) {   // v0.69
            b.extends = br.i32();
            b.merged = br.u8() != 0;
        }
        if (version >= 36) b.extra = br.i32() & kOptExtra;   // M45
        if (version >= 37) b.thresh_acc = br.f32();
        if (version >= 39) {   // M47
            b.fire = br.f32(); b.fire_ticks = br.i32(); b.fire_water = br.i32();
            if (!(b.fire >= 0.f && b.fire <= 2.f)) br.fail();
        }
        if (version >= 40) {   // M48
            b.rack_fish = br.i32(); b.rack_dry = br.f32();
            if (b.rack_fish < 0 || !(b.rack_dry >= 0.f && b.rack_dry < 1e6f)) br.fail();
        }
        if (version >= 41) {   // M49
            b.mill_extra_stock = br.i32(); b.mill_extra_reserved = br.i32(); b.kiln_left = br.i32(); b.kiln_idle_from = br.i64();
            b.tar = br.i32(); b.tar_reserved = br.i32(); b.boat_tarred = br.u8() != 0; b.boat_acc = br.f32();
            if (b.mill_extra_stock < 0 || b.mill_extra_reserved < 0 || b.tar < 0 || b.tar_reserved < 0 ||
                !(b.boat_acc >= 0.f && b.boat_acc < 10.f)) br.fail();
        }
        if (version >= 42) {   // M50
            b.farm_name = br.i32(); b.farm_prefix = br.i32();
            if (b.farm_name < -1 || b.farm_name >= 5 * 16 || b.farm_prefix < 0 || b.farm_prefix > 6) br.fail();
        }
        if (version >= 49) b.float_logs = br.u8() != 0;   // M56
        if (version >= 47) {   // v0.86: ombygging
            b.refit = br.i32();
            for (int k = 0; k < 3; ++k) { b.refit_need[k] = br.i32(); b.refit_got[k] = br.i32(); b.refit_reserved[k] = br.i32(); }
            b.refit_units = br.i32(); b.refit_work = br.i32(); b.refit_done = br.i32(); b.refit_working = br.i32();
            if (b.refit < 0 || b.refit_units < 0 || b.refit_work < 0 || b.refit_done < 0 || b.refit_working < 0) br.fail();
            for (int k = 0; k < 3; ++k)
                if (b.refit_need[k] < 0 || b.refit_got[k] < 0 || b.refit_reserved[k] < 0) br.fail();
        }
        if (version >= 66) { b.cargo_in = get_goods(br); b.cargo_out = get_goods(br); }   // M73
        if (version >= 71) {   // M74
            b.soil = br.f32(); b.crop = br.u8(); b.crop_plan = br.u8(); b.crop_last = br.u8();
            b.crop_years = br.i32(); b.crop_year = br.i32(); b.harvested = br.i32(); b.soil_told = br.u8() != 0;
            const uint8_t sg = br.u8();
            if (!(b.soil >= 0.f && b.soil <= 1.f) || b.crop > kCropFallow || b.crop_plan > kCropOwn ||
                (b.crop_last > kCropFallow && b.crop_last != 255) || b.harvested < 0 || sg >= kGoodCount) br.fail();
            else b.stack_good = static_cast<Good>(sg);
        }
        return b;
    }, 64);
    s->ground_ = get_map<int, int>(r);
    for (int g = 0; g < g_file_goods; ++g) { s->produced_[g] = r.i64(); s->consumed_[g] = r.i64(); s->lost_[g] = r.i64(); }
    s->founders_.people = get_list<Person>(r, get_person, 32);
    s->founders_.households = get_list<Household>(r, [](ByteReader& br) {
        Household hh;
        hh.id = br.i32();
        hh.members = get_ints(br);
        hh.home_x = br.i32();
        hh.home_y = br.i32();
        hh.unhappy_days = br.i32();   // M16
        if (g_file_version >= 39) hh.burned_until = br.i64();   // M47
        return hh;
    }, 24);
    s->agents_ = get_list<Agent>(r, get_agent, 32);
    s->needs_ = get_list<Needs>(r, [&](ByteReader& br) {
        Needs nd;
        nd.hunger = br.f32(); nd.warmth = br.f32(); nd.health = br.f32();
        nd.mood = br.f32(); nd.grief = br.f32(); nd.grief_for = br.i32();   // M15
        if (version >= 15) { nd.mourn_for = br.i32(); nd.mourn_until = br.i64(); }   // M23
        if (version >= 53) nd.packed = std::clamp(br.i32(), 0, 9);   // v0.93: niste
        return nd;
    }, 24);
    s->workplace_ = get_ints(r);
    for (int t : get_ints(r)) s->tree_reserved_.insert(t);
    s->ground_reserved_ = get_map<int, int>(r);
    s->unreachable_tiles_ = get_map<int, int64_t>(r);
    for (int q : get_ints(r)) s->path_queue_.push_back(q);
    s->commands_ = get_list<Command>(r, [](ByteReader& br) {
        Command c;
        c.kind = static_cast<CommandKind>(br.u8()); c.a = br.i32(); c.b = br.i32(); c.c = br.i32();
        c.d = br.i32(); c.e = br.i32(); c.f = br.i32();
        if (g_file_version >= 68) c.tiles = get_ints(br);
        return c;
    }, 13);
    s->events_ = get_list<Event>(r, [](ByteReader& br) {
        Event e;
        e.tick = br.i64(); e.kind = static_cast<EventKind>(br.u8()); e.a = br.i32(); e.b = br.i32();
        return e;
    }, 17);
    if (version >= 14) s->explored_ = get_grid<uint8_t>(r);   // M22
    else s->init_explored();
    if (version >= 15)   // M23
        s->corpses_ = get_list<Corpse>(r, [](ByteReader& br) {
            Corpse c;
            c.person = br.i32(); c.x = br.f32(); c.y = br.f32();
            const uint8_t st = br.u8();
            if (st > 4) br.fail();
            c.state = static_cast<CorpseState>(st <= 4 ? st : 0);
            c.rot = br.f32(); c.carrier = br.i32(); c.grave = br.i32(); c.rot_warned = br.u8() != 0;
            c.unreachable_until = br.i64();
            return c;
        }, 34);
    if (version >= 15)   // M24
        for (uint8_t& pr : s->work_priority_) {
            pr = r.u8();
            if (pr > kPriorityHigh) r.fail();
        }
    if (version >= 19) {   // M28
        s->tools_on_ = r.u8() != 0;
        s->tool_wear_acc_ = r.f32();
    }
    if (version >= 21) {   // M30
        s->clothes_on_ = r.u8() != 0;
        s->clothes_wear_acc_ = r.f32();
    }
    if (version >= 23) {   // v0.56: snødekke
        s->snow_cm_ = r.f32();
        if (!(s->snow_cm_ >= 0.f && s->snow_cm_ < 1e5f)) r.fail();
        s->swe_ = 2.5f * s->snow_cm_;   // M73: eldre lagringer; versjon 65 har tallet lenger ned
    }
    if (version >= 24) {   // M32: mutasjonenes generator (eldre lagringer beholder den fra seed)
        const uint64_t gs = r.u64(), gi2 = r.u64();
        s->gene_rng_.set_raw(gs, gi2);
    }
    if (version >= 39) {   // M47: brannens generator
        const uint64_t fs = r.u64(), fi = r.u64();
        s->fire_rng_.set_raw(fs, fi);
    }
    if (version >= 42)   // M50: krøniken (eldre lagringer: tom)
        s->chronicle_ = get_list<Event>(r, [](ByteReader& br) {
            Event e;
            e.tick = br.i64(); e.kind = static_cast<EventKind>(br.u8()); e.a = br.i32(); e.b = br.i32();
            return e;
        }, 17);
    if (version >= 43) {   // M51: sykdom (eldre lagringer: alle friske)
        const uint64_t ss = r.u64(), si = r.u64();
        s->sick_rng_.set_raw(ss, si);
        if (version >= 72) { const uint64_t bs = r.u64(), bi = r.u64(); s->bond_rng_.set_raw(bs, bi); }   // M75
        s->epidemic_until_ = r.i64(); s->last_epidemic_year_ = r.i32(); s->epidemic_check_day_ = r.i64();
        s->epidemic_deaths_ = r.i32();
        s->sick_ = get_list<Sickness>(r, [](ByteReader& br) {
            Sickness k;
            k.kind = br.u8(); k.progress = br.f32(); k.length = br.f32(); k.severity = br.f32();
            for (int& d : k.immune_until) d = br.i32();
            if (k.kind >= kSickKinds) br.fail();
            return k;
        }, 33);
    } else {
        s->sick_.assign(s->founders_.people.size(), Sickness{});
    }
    if (version >= 44) {   // M52: rovdyr (eldre lagringer: trykket regnes fra dalen)
        const uint64_t ps = r.u64(), pi = r.u64();
        s->predator_rng_.set_raw(ps, pi);
        s->wolf_pressure_ = r.f32(); s->bear_pressure_ = r.f32(); s->wolf_base_ = r.f32(); s->bear_base_ = r.f32();
        s->predator_taken_year_ = r.i32();
        for (float f : {s->wolf_pressure_, s->bear_pressure_, s->wolf_base_, s->bear_base_})
            if (!(f >= 0.f && f <= 1.f)) r.fail();
    } else {
        s->predator_base_from_valley();
    }
    if (version >= 46) s->heir_rule_ = r.u8() == kHeirEldestSon ? kHeirEldestSon : kHeirEldestChild;   // M54
    if (version >= 48) {   // M55
        s->holidays_on_ = r.u8() & kHolidayAll;
        s->holiday_today_ = r.u8();
        s->holiday_mood_ = r.i32();
        s->holiday_mood_hold_ = r.i32();
        s->yule_ale_ = r.u8() != 0;
        s->yule_poor_ = r.u8() != 0;
        s->feast_year_ = r.i32();
        if (s->holiday_today_ > 3 || s->holiday_mood_ < -100 || s->holiday_mood_ > 100 || s->holiday_mood_hold_ < 0)
            return fail("bad holidays");
    }
    if (version >= 49) {   // M56: fløting
        s->float_season_ = r.u8() != 0;
        s->float_arrived_ = r.i32();
        s->float_lost_ = r.i32();
        const uint64_t n = r.u64();
        if (n > r.left() / 12) return fail("bad floating");
        const int cells = s->v_->w * s->v_->h;
        for (uint64_t k = 0; k < n && r.ok(); ++k) {
            FloatGroup g;
            g.tile = r.i32(); g.count = r.i32(); g.lost_acc = r.f32();
            if (g.tile < 0 || g.tile >= cells || g.count < 0 || !(g.lost_acc >= 0.f && g.lost_acc < 2.f)) return fail("bad floating");
            s->floating_.push_back(g);
        }
    }
    if (version >= 50) {   // M57: isen (kostnadskartet er lagret med isen)
        s->ice_ = r.u8() != 0; s->ice_unsafe_ = r.u8() != 0; s->ice_warned_ = r.u8() != 0;
        s->ice_days_ = r.i32(); s->cold_streak_ = r.i32(); s->warm_streak_ = r.i32();
        const uint64_t is = r.u64(), ii = r.u64();
        s->ice_rng_.set_raw(is, ii);
        if (s->ice_days_ < 0 || s->cold_streak_ < 0 || s->warm_streak_ < 0) return fail("bad ice");
    }
    if (version >= 51) {   // M58: utseendets generator
        const uint64_t ls = r.u64(), li = r.u64();
        s->look_rng_.set_raw(ls, li);
    }
    if (version >= 54) {   // v0.95: skogen som vokser
        const uint64_t n = r.u64();
        if (n > s->objects_.size()) return fail("the file is damaged");
        for (uint64_t k = 0; k < n; ++k) {
            Regrow g;
            g.tile = r.i32(); g.day = r.i32(); g.kind = r.u8(); g.stage = r.u8(); g.max_size = r.u8();
            if (g.tile < 0 || static_cast<size_t>(g.tile) >= s->objects_.size() || g.stage > 1 || g.kind < kODeciduous ||
                g.kind > kOBirch || g.max_size > 15) return fail("the file is damaged");
            s->regrow_.push_back(g);
        }
    }
    if (version >= 57) {   // v0.99: handelen (eldre lagringer: fra null)
        const int goods = r.u8();
        if (goods > kGoodCount) return fail("the file is damaged");
        for (int g = 0; g < goods; ++g) { s->sold_[g] = r.i64(); s->bought_[g] = r.i64(); s->shipped_in_[g] = r.i64(); }
        s->trade_income_ = r.f32(); s->trade_spent_ = r.f32();
    }
    if (version >= 58) {   // M59
        const int mode = r.u8();
        if (mode > static_cast<int>(EndMode::Years)) return fail("the file is damaged");
        s->ending_mode_ = static_cast<EndMode>(mode);
        s->ending_ack_ = r.u8();
        s->founder_count_ = r.i32(); s->peak_alive_ = r.i32();
        if (version >= 74) { s->family_ = r.i32(); s->chapter_from_ = r.i64(); s->chapter_people_ = r.i32(); s->chapter_generations_ = r.i32(); }
        s->disaster_kind_ = r.i32(); s->disaster_tick_ = r.i64(); s->disaster_struck_ = r.i64(); s->disaster_until_ = r.i64();
        s->famine_left_ = r.i32();
        const uint64_t ds = r.u64(), di = r.u64();
        s->disaster_rng_.set_raw(ds, di);
        if (s->disaster_kind_ < -1 || s->disaster_kind_ >= kDisasterKinds) return fail("the file is damaged");
    }
    s->track_ = Grid<uint8_t>(w, h, 0);   // M60
    s->wear_ = Grid<uint16_t>(w, h, 0);
    if (version >= 59) {
        const int cells = w * h;
        const uint32_t used = r.u32();
        if (used > static_cast<uint32_t>(cells)) return fail("the file is damaged");
        for (uint32_t k = 0; k < used; ++k) {
            const int i = r.i32(), t = r.u8(), wr = r.i32();
            if (i < 0 || i >= cells || t > kTrackRoad || wr < 0 || wr > 65535) return fail("the file is damaged");
            s->track_[i] = static_cast<uint8_t>(t);
            s->wear_[i] = static_cast<uint16_t>(wr);
        }
        const uint32_t plan = r.u32();
        if (plan > static_cast<uint32_t>(cells)) return fail("the file is damaged");
        for (uint32_t k = 0; k < plan; ++k) {
            const int i = r.i32(), t = r.i32();
            if (i < 0 || i >= cells) return fail("the file is damaged");
            s->road_plan_[i] = t;
        }
        s->road_built_ = r.i32(); s->cart_wear_acc_ = r.f32(); s->pack_wear_acc_ = r.f32();
        s->partner_land_ = r.i32(); s->partner_sea_ = r.i32(); s->market_next_ = r.i32();
        const uint32_t visits = r.u32();
        if (visits > 10000) return fail("the file is damaged");
        for (uint32_t k = 0; k < visits; ++k) { const int t = r.i32(); s->town_visits_[t] = r.i32(); }
    }
    if (version >= 61) { s->fine_tools_ = r.u8() != 0; s->shoe_wear_acc_ = r.f32(); }   // M65
    if (version >= 63) {   // v1.06 (eldre lagringer: ingen oppdrag, og trinnene nås én om dagen)
        s->orders_ = get_list<TownOrder>(r, [](ByteReader& br) {
            TownOrder o;
            o.id = br.i32(); o.town = br.i32(); o.sea = br.u8() != 0; o.accepted = br.u8() != 0;
            const int g = br.i32();
            if (g < 0 || g >= kGoodCount) br.fail();
            else o.good = static_cast<Good>(g);
            o.amount = br.i32(); o.done = br.i32(); o.days = br.i32(); o.due = br.i32(); o.pay = br.f32();
            return o;
        }, 34);
        s->next_order_ = r.i32(); s->orders_done_ = r.i32(); s->rank_ = std::min<uint8_t>(r.u8(), kRankMarket);
        s->inn_guests_year_ = r.i32(); s->inn_news_until_ = r.i32();
        const uint64_t os = r.u64(), oi = r.u64();
        s->order_rng_.set_raw(os, oi);
        if (version >= 64) s->place_ = r.i32();
        if (version >= 65) {   // M73
            s->swe_ = r.f32();
            if (!(s->swe_ >= 0.f && s->swe_ < 1e6f)) r.fail();
        }
        if (version >= 66) {
            s->trips_ = get_list<Trip>(r, [](ByteReader& br) {
                Trip t;
                t.id = br.i32(); t.town = br.i32(); t.load = get_goods(br); t.sold = br.i32(); t.bought = br.i32();
                if (g_file_version >= 67) { t.carts = br.i32(); t.packs = br.i32(); t.sleds = br.i32(); t.leads = br.i32(); }
                return t;
            }, 16);
            if (version >= 67) s->heavy_warned_ = r.u32();
            s->dropped_ = get_list<Dropped>(r, [](ByteReader& br) {
                Dropped d;
                d.tile = br.i32(); d.load = get_goods(br);
                return d;
            }, 4);
            if (version >= 68) {
                RoadOut& o = s->road_out_;
                o.town = r.i32(); o.crew = r.i32(); o.done = r.f32(); o.meal = r.f32(); o.paid = r.u8() != 0; o.built = r.i32();
                o.cells = get_list<RoadCell>(r, [](ByteReader& br) {
                    RoadCell c;
                    c.cell = br.i32(); c.days = br.f32(); c.timber = br.i32();
                    return c;
                }, 12);
                s->road_built_out_ = get_ints(r);
            }
            if (version >= 69) {
                s->animal_orders_ = get_ints(r); s->animals_due_ = r.i32();
                s->drove_.barns = get_ints(r); s->drove_.path = get_ints(r); s->drove_.progress = r.f32();
                s->ships_ = get_list<ShipPlan>(r, [](ByteReader& br) {
                    ShipPlan p;
                    p.place = br.i32(); p.goods = get_goods(br);
                    return p;
                }, 4);
                s->ship_plan_day_ = r.i32();
                if (version >= 70) {   // M72
                    const uint32_t nb = r.u32();
                    if (nb > 10000) return fail("the file is damaged");
                    for (uint32_t k = 0; k < nb && r.ok(); ++k) {
                        Neighbour& q = s->neighbours_[r.i32()];
                        q.name = r.str(); q.town = r.i32(); q.goodwill = r.f32(); q.theirs = r.f32(); q.asked_day = r.i32(); q.days = r.i32(); q.alive = r.u8() != 0;
                        if (version >= 73) { q.epidemic = r.u8() != 0; q.hungry = r.i32(); }
                    }
                    s->departures_ = get_list<Departure>(r, [](ByteReader& br) {
                        Departure d;
                        d.ids = get_ints(br); d.to = br.i32(); d.tile = br.i32(); d.day = br.i32(); d.days = br.i32(); d.why = br.u8();
                        return d;
                    }, 25);
                    s->convoys_ = get_list<Convoy>(r, [](ByteReader& br) {
                        Convoy c;
                        c.from = br.i32(); c.to = br.i32(); c.arrive = br.i64(); c.goods = get_goods(br); c.people = get_group(br); c.why = br.u8(); c.sick = br.u8() != 0;
                        return c;
                    }, 32);
                    auto good = [](ByteReader& br) {
                        const int g = br.u8();
                        if (g >= kGoodCount) { br.fail(); return Good::Grain; }
                        return static_cast<Good>(g);
                    };
                    s->asks_ = get_list<NeighbourAsk>(r, [&](ByteReader& br) {
                        NeighbourAsk a;
                        a.id = br.i32(); a.place = br.i32(); a.kind = br.u8() == 1 ? AskKind::Refugees : AskKind::Goods; a.good = good(br);
                        a.amount = br.i32(); a.until = br.i32(); a.accepted = br.u8() != 0; a.household = br.i32();
                        return a;
                    }, 23);
                    s->promises_ = get_list<HelpPromise>(r, [&](ByteReader& br) {
                        HelpPromise p;
                        p.to = br.i32(); p.good = good(br); p.left = br.i32(); p.until = br.i32(); p.days = br.i32(); p.town = br.i32();
                        p.exit_x = br.f32(); p.exit_y = br.f32(); p.sea = br.u8() != 0; p.road = br.u8() != 0;
                        return p;
                    }, 31);
                    s->next_ask_ = r.i32(); s->ask_place_ = r.i32(); s->help_day_ = r.i32(); s->refugee_day_ = r.i32(); s->kin_day_ = r.i32();
                    const uint64_t ks = r.u64(), ki = r.u64();
                    s->kin_rng_.set_raw(ks, ki);
                    for (int h : get_ints(r)) {
                        if (h < 0 || h >= static_cast<int>(s->founders_.households.size())) return fail("the file is damaged");
                        s->founders_.households[h].leaving = true;
                    }
                    if (version >= 73) {   // M76
                        const int pol = r.u8();
                        for (int32_t* v : {&s->case_kind_, &s->case_choice_, &s->case_a_, &s->case_b_, &s->case_losers_until_, &s->case_house_,
                                           &s->case_sibling_, &s->case_road_days_, &s->case_road_town_}) *v = r.i32();
                        s->case_road_only_ = r.u8() != 0; s->case_rumour_ = r.u8() != 0;
                        for (int k = 0; k < kCaseKinds; ++k) { s->case_effect_[k] = r.i32(); s->case_until_[k] = r.i32(); s->case_raised_[k] = r.i32(); }
                        s->case_losers_ = get_ints(r);
                        s->loans_ = get_list<GrainLoan>(r, [](ByteReader& br) {
                            GrainLoan l;
                            l.place = br.i32(); l.amount = br.i32(); l.sent = br.i32(); l.due = br.i32(); l.promised = br.u8() != 0; l.late = br.u8() != 0;
                            return l;
                        }, 18);
                        const uint64_t cs = r.u64(), ci = r.u64();
                        s->case_rng_.set_raw(cs, ci);
                        if (pol > static_cast<int>(Policy::ChurchDuty) || s->case_kind_ < 0 || s->case_kind_ >= kCaseKinds || s->case_choice_ < 0 || s->case_choice_ > kCaseB ||
                            s->case_house_ >= static_cast<int>(s->buildings_.size()) || s->case_sibling_ >= static_cast<int>(s->agents_.size()) ||
                            (s->case_kind_ == kCaseInheritance && s->case_a_ >= static_cast<int>(s->founders_.households.size()))) return fail("the file is damaged");
                        s->policy2_ = static_cast<Policy>(pol);
                    }
                    for (const Departure& d : s->departures_) {
                        if (d.tile >= static_cast<int>(s->cost_.size())) return fail("the file is damaged");
                        for (int i : d.ids) if (i < 0 || i >= static_cast<int>(s->agents_.size())) return fail("the file is damaged");
                    }
                }
                for (const std::vector<int>* list : {&s->animal_orders_, &s->drove_.barns})
                    for (int b : *list) if (b < 0 || b >= static_cast<int>(s->buildings_.size())) return fail("the file is damaged");
                for (int t : s->drove_.path) if (t < 0 || t >= static_cast<int>(s->cost_.size())) return fail("the file is damaged");
                if (!(s->drove_.progress >= 0.f)) return fail("the file is damaged");
            }
            for (const Trip& t : s->trips_) if (t.id < 0 || t.id >= static_cast<int>(s->agents_.size())) return fail("the file is damaged");
            if (version < 67)   // M62: team = vogner + 16 × kløvhester
                for (Trip& t : s->trips_) { const uint8_t team = s->agents_[t.id].job.team; t.carts = team & 15; t.packs = team >> 4; }
            for (const Dropped& d : s->dropped_) if (d.tile < 0 || d.tile >= static_cast<int>(s->cost_.size())) return fail("the file is damaged");
        }
    }
    if (version >= 60) {   // M63
        s->steward_ = r.u8(); s->steward_profile_ = r.u8();
        const uint32_t types_n = r.u32();
        if (types_n > 1000 || s->steward_ > kStewardVillage || s->steward_profile_ > kProfileLivestock) return fail("the file is damaged");
        for (uint32_t k = 0; k < types_n; ++k) s->steward_failed_.push_back(r.i32());
        const uint32_t markets = r.u32();
        if (markets > 10000) return fail("the file is damaged");
        for (uint32_t k = 0; k < markets; ++k) {
            VillageMarket& m = s->village_markets_[r.i32()];
            m.alive = r.u8() != 0; m.wants = r.u32(); m.makes = r.u32();
            for (int g = 0; g < g_file_goods; ++g) { m.stock[g] = r.i32(); m.demand[g] = r.i32(); }
        }
        const uint32_t deals = r.u32();
        if (deals > 100000) return fail("the file is damaged");
        for (uint32_t k = 0; k < deals; ++k) {
            VillageDeal q;
            q.town = r.i32();
            const int g = r.i32();
            q.n = r.i32();
            if (g < 0 || g >= kGoodCount) return fail("the file is damaged");
            q.good = static_cast<Good>(g);
            s->village_deals_.push_back(q);
        }
    }
    if (version >= 55) {   // v0.96: statistikken (eldre lagringer: begynner på nytt)
        const uint64_t n = r.u64();
        if (n > 100000) return fail("the file is damaged");
        s->history_.reserve(n);
        using S = HistStat;
        const uint32_t stats = version >= 56 ? r.u32() : 0;   // v0.97: nye tall sist; eldre lagringer gir 0 for dem
        if (stats > 4096) return fail("the file is damaged");
        for (uint64_t k = 0; k < n; ++k) {
            HistoryPoint h;
            h[S::FoodDays] = h[S::FirewoodDays] = h[S::HayDays] = -1.f;
            for (int i = kHistFirstCumulative; i < kHistStats; ++i) h.v[i] = NAN;   // v0.99: ukjent i eldre lagringer
            if (version >= 56) {
                h.day = r.i32();
                for (uint32_t i = 0; i < stats; ++i) {
                    const float v = r.f32();
                    if (i < static_cast<uint32_t>(kHistStats)) h.v[i] = v;
                }
            } else {   // versjon 55: de første fjorten tallene
                h.day = r.i32(); h[S::People] = static_cast<float>(r.i32()); h[S::Homeless] = static_cast<float>(r.i32());
                h[S::Food] = static_cast<float>(r.i32()); h[S::Firewood] = static_cast<float>(r.i32());
                h[S::Animals] = static_cast<float>(r.i32()); h[S::Births] = static_cast<float>(r.i32());
                h[S::Deaths] = static_cast<float>(r.i32()); h[S::BirthsYear] = static_cast<float>(r.i32());
                h[S::DeathsYear] = static_cast<float>(r.i32()); h[S::FoodDays] = r.f32(); h[S::FirewoodDays] = r.f32();
                h[S::HayDays] = r.f32(); h[S::Mood] = r.f32();
            }
            s->history_.push_back(h);
        }
    }
    s->fill_looks(true);   // M58: eldre lagringer får et fast utseende per person
    if (version < 58) {   // M59: grunnleggerne er dem før det første barnet født i dalen; flest folk fra historikken
        const auto& ppl = s->founders_.people;
        int n = 0;
        while (n < static_cast<int>(ppl.size()) && !(ppl[n].mother >= 0 && ppl[n].birth_tick >= 0)) ++n;
        s->founder_count_ = n;
        int peak = s->alive_count();
        for (const HistoryPoint& h : s->history_) peak = std::max(peak, static_cast<int>(h[HistStat::People]));
        s->peak_alive_ = peak;
    }
    s->chronicle_seen_ = s->events_.size();   // hendelsene som venter, er alt i krøniken
    if (version < 42) {   // M50: eldre bygder får gårdsnavn på husene og en krønike som begynner med grunnleggelsen
        s->chronicle_.push_back({0, EventKind::Founded, static_cast<int>(s->founders_.people.size()),
                                 static_cast<int>(s->founders_.households.size())});
        for (Building& b : s->buildings_)
            if (b.state == BuildingState::Done && s->types_[b.type].housing > 0 && !s->types_[b.type].seter) s->name_farm(b);
    }
    s->logs_.assign(s->founders_.people.size(), PersonLog{});
    if (version >= 25) {   // livshistorie (eldre lagringer: tom historie)
        const uint32_t n = r.u32();
        if (n != s->logs_.size()) return fail("the file is damaged");
        for (PersonLog& lg : s->logs_) {
            const int jk = r.u8();
            for (int k = 0; k < jk; ++k) { const int32_t v = r.i32(); if (k < kJobKindCount) lg.done[k] = v; }
            const int gk = r.u8();
            for (int k = 0; k < gk; ++k) { const int32_t v = r.i32(); if (k < kGoodCount) lg.carried[k] = v; }
            lg.build_ticks = r.i32();
            lg.walked = r.f32();
            const uint32_t ne = r.u32();
            if (ne > 100000) return fail("the file is damaged");
            lg.events.resize(ne);
            for (LifeEvent& e : lg.events) {
                e.tick = r.i64();
                e.kind = static_cast<LifeKind>(r.u8());
                e.a = r.i32();
            }
        }
    }
    s->deposit_found_.assign(s->v_->deposits.size(), 0);
    if (version >= 26) {   // M33: funne skjulte forekomster
        const uint32_t n = r.u32();
        if (n != s->deposit_found_.size()) return fail("the file is damaged");
        for (uint8_t& f : s->deposit_found_) f = r.u8();
    } else {   // eldre lagringer: det som alt var kjent, er funnet
        for (size_t i = 0; i < s->deposit_found_.size(); ++i)
            s->deposit_found_[i] = s->explored(s->v_->deposits[i].x, s->v_->deposits[i].y) ? 1 : 0;
    }
    if (version >= 27) {   // M34: båtene
        s->boat_trips_ = r.i32();
        s->bank_found_ = r.u8() != 0;
        s->skrei_year_ = r.i32();
    }
    if (version >= 28) s->hunt_meat_count_ = r.i32();   // M35
    if (version >= 29) {   // M37: nabodalene
        s->neighbour_dirs_ = r.u8();
        s->neighbours_explored_ = r.u8();
    }
    if (version >= 30) {   // M39: handel
        const int n = r.u8();
        if (n > kGoodCount) return fail("the file is damaged");
        for (int k = 0; k < n; ++k) { s->trade_mode_[k] = r.u8(); s->trade_level_[k] = r.i32(); }
        s->trade_credit_ = r.f32();
        s->trade_relation_ = r.f32();
        s->trade_visits_ = r.i32();
    }
    if (version >= 31) {   // M40: bygdeloven
        const int pol = r.u8();
        if (pol > static_cast<int>(Policy::ChurchDuty)) return fail("the file is damaged");
        s->policy_ = static_cast<Policy>(pol);
    }
    if (version >= 32) {   // M42
        s->horse_order_ = r.i32();
        if (s->horse_order_ < 0 || s->horse_order_ > 20) return fail("the file is damaged");
    }
    bool stale_valley = false;   // feilliste: lagret i en dal som nå lages annerledes
    if (version >= 33) stale_valley = r.u64() != valley_fingerprint(*v);
    if (version >= 38) {   // M46
        s->scenario_id_ = r.str();
        s->daughters_sent_ = r.i32();
        const uint32_t n = r.u32();
        if (n > 1000) return fail("the file is damaged");
        for (uint32_t i = 0; i < n && r.ok(); ++i) {
            Goal g;
            g.id = r.str();
            const int k = r.u8();
            if (k >= static_cast<int>(GoalKind::Count)) return fail("the file is damaged");
            g.kind = static_cast<GoalKind>(k);
            g.target = r.i32(); g.type = r.i32(); g.done = r.i64();
            s->goals_.push_back(std::move(g));
        }
    }
    if (version < 22)   // M31: eldre lagringer har typens vare inne
        for (Building& b : s->buildings_)
            if (b.type >= 0 && b.type < static_cast<int>(s->types_.size())) b.mill_in_good = s->types_[b.type].mill_in;
    if (version < 71)   // M74: åkrene beholder veksten sin, og jorda er uthvilt
        for (Building& b : s->buildings_)
            if (b.type >= 0 && b.type < static_cast<int>(s->types_.size()) && s->types_[b.type].field) {
                b.crop = crop_of_good(s->types_[b.type].field_crop);
                b.stack_good = s->types_[b.type].crop_good();
            }
    if (version < 61)   // M65
        for (Building& b : s->buildings_)
            if (b.type >= 0 && b.type < static_cast<int>(s->types_.size())) b.mill_out_good = s->types_[b.type].mill_out;
    if (!r.ok() || r.left() != 0) return fail("the file is damaged");
    // Samsvar mellom listene og rutenettene
    const size_t people = s->founders_.people.size();
    const bool sizes_ok = s->agents_.size() == people && s->needs_.size() == people && s->sick_.size() == people && s->workplace_.size() == people &&
                          s->objects_.w == w && s->objects_.h == h && s->cost_.w == w && s->cost_.h == h &&
                          s->regions_.w == w && s->regions_.h == h && s->occupied_.w == w && s->occupied_.h == h;
    if (!sizes_ok) return fail("the file is damaged");
    for (const Person& p : s->founders_.people)   // M75
        for (const Bond& b : p.bonds)
            if (b.other < 0 || b.other >= static_cast<int>(people)) return fail("the file is damaged");
    for (const Building& b : s->buildings_)
        if (b.type < 0 || b.type >= static_cast<int>(s->types_.size())) return fail("the file is damaged");
    for (const Building& b : s->buildings_)
        for (int h : b.lodgers)
            if (h < 0 || h >= static_cast<int>(s->founders_.households.size()) || b.household < 0) return fail("the file is damaged");
    for (const Person& pr : s->founders_.people)
        if (pr.household < 0 || pr.household >= static_cast<int>(s->founders_.households.size())) return fail("the file is damaged");
    for (const Corpse& c : s->corpses_)   // M23
        if (c.person < 0 || c.person >= static_cast<int>(people) || c.carrier >= static_cast<int>(people) ||
            c.grave >= static_cast<int>(s->buildings_.size())) return fail("the file is damaged");
    for (const Needs& nd : s->needs_)
        if (nd.mourn_for >= static_cast<int>(s->corpses_.size())) return fail("the file is damaged");
    s->t_short_ = trait_index(s->data_, "kortlivet");
    s->t_frugal_ = trait_index(s->data_, "noysom");
    s->t_healthy_ = trait_index(s->data_, "frisk");
    s->t_strong_ = trait_index(s->data_, "sterk");
    s->t_handy_ = trait_index(s->data_, "flink_med_hendene");
    s->t_sickly_ = trait_index(s->data_, "sykelig");      // M32
    s->t_enduring_ = trait_index(s->data_, "utholdende");
    s->t_stubborn_ = trait_index(s->data_, "trassig");
    if (version < 33)   // eldre lagringer: trær i vann viser at dalen er laget med en annen generator
        for (size_t i = 0; i < s->objects_.size() && !stale_valley; ++i)
            stale_valley = s->objects_[i] != 0 && (v->ocean[i] || v->lake[i] || v->river[i]);
    if (stale_valley) s->rebase_valley();
    if (version < 54) s->seed_regrowth_from_valley();   // v0.95: skogen som er hogd, begynner å vokse til
    s->rebuild_young();
    s->block_footprints();   // spilletest: kornlåve og stabbur var gåbare før
    s->rebuild_fish_rack_reservations();   // M48
    s->rebuild_cargo_reservations();       // M73
    s->compute_float_receivers();          // M56
    s->pf_ = std::make_unique<Pathfinder>(s->cost_, s->min_cost_);
    s->active_search_ = -1;
    for (const Agent& a : s->agents_)   // M61: rutene noen bygger vei på
        if (a.job.kind == JobKind::BuildRoad) s->road_reserved_.insert(a.job.target);
    if (version < 59 && !v->road.empty()) {   // M62: landeveien legges i eldre bygder, der det er ledig
        s->lay_valley_road();
        s->relabel_regions();
    }
    s->init_hazards();   // M17: farelagene hører til dalen
    {   // M22: kjent-kartet må passe dalen
        const int c = s->p_.explore_cell, cw = (w + c - 1) / c, ch = (h + c - 1) / c;
        if (s->explored_.w != cw || s->explored_.h != ch) return fail("the file is damaged");
        s->explore_blocked_.assign(static_cast<size_t>(cw) * ch, 0);
    }
    return s;
}

}  // namespace sots
