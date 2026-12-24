// Familier (M6): alder i leveår, graviditet, fødsel og arv. Daglige trekk skjer i new_day() i
// person-id-rekkefølge med bosettingens Pcg32, så forløpet er deterministisk.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

int Settlement::life_age(int id) const {
    return static_cast<int>((tick_ - founders_.people[id].birth_tick) / kTicksPerLifeYear);
}

void Settlement::debug_set_age(int id, double life_years) {
    founders_.people[id].birth_tick = tick_ - static_cast<int64_t>(life_years * kTicksPerLifeYear);
}

std::vector<int> Settlement::siblings(int id) const {
    std::vector<int> out;
    const Person& p = founders_.people[id];
    for (const Person& o : founders_.people) {
        if (o.id == id) continue;
        if ((p.mother >= 0 && o.mother == p.mother) || (p.father >= 0 && o.father == p.father)) out.push_back(o.id);
    }
    return out;
}

int Settlement::beds_free(int household) const {
    const int house = house_of(household);
    return house < 0 ? -1 : house_beds_free(buildings_[house]);
}

int Settlement::add_person(Person p, float x, float y) {
    p.id = static_cast<int>(founders_.people.size());
    founders_.households[p.household].members.push_back(p.id);
    founders_.people.push_back(std::move(p));
    Agent a;
    a.x = x;
    a.y = y;
    agents_.push_back(a);
    logs_.emplace_back();   // livshistorie
    needs_.push_back(Needs{0.f, 1.f, 1.f});
    sick_.push_back(Sickness{});   // M51
    workplace_.push_back(-1);
    return static_cast<int>(founders_.people.size()) - 1;
}

double Settlement::per_day(float per_life_year) const {
    const double days = static_cast<double>(kTicksPerLifeYear) / ticks_per_day();
    const double p = std::clamp(static_cast<double>(per_life_year), 0.0, 1.0);
    if (p >= 1.0) return per_life_year >= 2.f ? 1.0 : 1.0 - std::pow(1e-9, 1.0 / days);
    return 1.0 - std::pow(1.0 - p, 1.0 / days);
}

void Settlement::pregnancy_day() {
    const double chance = per_day(p_.fertility_per_year);
    for (Person& p : founders_.people) {
        if (p.dead || p.sex != Sex::Female || p.pregnant_until >= 0) continue;
        const int age = life_age(p.id);
        if (age < p_.fertile_min || age > p_.fertile_max) continue;
        if (p.partner < 0) continue;
        const Person& f = founders_.people[p.partner];
        if (f.dead || f.household != p.household) continue;
        if (beds_free(p.household) <= 0) continue;
        const Needs& n = needs_[p.id];
        if (n.hunger >= p_.eat_at || n.health < p_.birth_health_min) continue;
        if (rng_.uniform() >= chance) continue;
        p.pregnant_until = tick_ + static_cast<int64_t>(p_.pregnancy_life_years * kTicksPerLifeYear);
        p.pregnancy_father = p.partner;
    }
}

void Settlement::births_tick() {
    const size_t n = founders_.people.size();  // barn født nå er ikke med i løkka
    for (size_t id = 0; id < n; ++id) {
        Person& p = founders_.people[id];
        if (p.pregnant_until < 0) continue;
        if (p.dead) { p.pregnant_until = -1; p.pregnancy_father = -1; continue; }  // barnet dør med mor
        if (tick_ >= p.pregnant_until) give_birth(static_cast<int>(id));
    }
}

std::string Settlement::child_first_name(int mother, Sex sex) {
    std::vector<std::string> taken;
    for (int c : founders_.people[mother].children)
        if (!founders_.people[c].dead) taken.push_back(founders_.people[c].first_name);
    std::string name;
    for (int k = 0; k < 20; ++k) {  // høyst 20 forsøk; deretter godtas et navn et søsken har
        name = sex == Sex::Male ? data_.male[rng_.integers(0, static_cast<int>(data_.male.size()))].name
                                : data_.female[rng_.integers(0, static_cast<int>(data_.female.size()))];
        if (std::find(taken.begin(), taken.end(), name) == taken.end()) break;
    }
    return name;
}

void Settlement::give_birth(int mother) {
    const int father = founders_.people[mother].pregnancy_father;
    founders_.people[mother].pregnant_until = -1;
    founders_.people[mother].pregnancy_father = -1;
    Person c;
    c.sex = rng_.uniform() < 0.5 ? Sex::Male : Sex::Female;
    c.first_name = child_first_name(mother, c.sex);
    const Person& f = founders_.people[father];
    MaleName fm{f.first_name, ""};
    for (const MaleName& m : data_.male)
        if (m.name == f.first_name) { fm = m; break; }
    c.patronym = patronym(fm, c.sex);
    c.birth_tick = tick_;
    c.household = founders_.people[mother].household;
    c.mother = mother;
    c.father = father;
    c.line_place = founders_.people[mother].line_place >= 0 ? founders_.people[mother].line_place : f.line_place;   // M72
    c.genome = inherit_genome(founders_.people[mother].genome, f.genome, rng_);
    mutate_genome(data_, c.genome, p_.mutation_rate, gene_rng_);   // M32
    c.traits = traits_from_genome(data_, c.genome, rng_);
    inherit_looks(c.genome, founders_.people[mother].genome, f.genome, p_.look_mutation, look_rng_);   // M58
    const Agent& ma = agents_[mother];
    const int id = add_person(std::move(c), ma.x, ma.y);  // ugyldiggjør referanser til people
    founders_.people[mother].children.push_back(id);
    founders_.people[father].children.push_back(id);
    events_.push_back({tick_, EventKind::Birth, mother, id});
    life(id, LifeKind::Born, mother);
    life(mother, LifeKind::Child, id);
    life(father, LifeKind::Child, id);
    ++births_year_;
}

// ---- Partnere --------------------------------------------------------------------------
uint64_t Settlement::kin_id(int id) const {
    const Person& p = founders_.people[id];
    return p.uid != 0 ? p.uid : (static_cast<uint64_t>(static_cast<uint32_t>(place_)) << 32) | static_cast<uint32_t>(id + 1);
}

// Foreldrene finnes i bygda når indeksen er kjent, ellers i det hen hadde med seg da hen flyttet
Lineage Settlement::lineage(int id) const {
    auto parents = [&](int person, uint64_t out[2], int index[2]) {
        const Person& p = founders_.people[person];
        index[0] = p.mother;
        index[1] = p.father;
        for (int k = 0; k < 2; ++k) out[k] = index[k] >= 0 ? kin_id(index[k]) : p.kin[k];
    };
    Lineage l;
    l.self = kin_id(id);
    int index[2];
    parents(id, l.parent, index);
    const Person& p = founders_.people[id];
    for (int k = 0; k < 2; ++k) {
        l.grand[2 * k] = p.kin[2 + 2 * k];
        l.grand[2 * k + 1] = p.kin[3 + 2 * k];
        if (index[k] < 0) continue;
        uint64_t g[2];
        int none[2];
        parents(index[k], g, none);
        for (int j = 0; j < 2; ++j)
            if (g[j] != 0) l.grand[2 * k + j] = g[j];
    }
    return l;
}

// Fyller slektsfeltene hos en som flytter (p er kopien som er med på reisen)
void Settlement::carry_kin(int id, Person& p) const {
    const Lineage l = lineage(id);
    p.uid = l.self;
    p.kin = {l.parent[0], l.parent[1], l.grand[0], l.grand[1], l.grand[2], l.grand[3]};
    p.came_from = place_;
}

bool Settlement::close_kin(int a, int b) const { return sots::close_kin(lineage(a), lineage(b)); }

bool Settlement::unmarried(int id) const {
    const Person& p = founders_.people[id];
    return !p.dead && (p.partner < 0 || founders_.people[p.partner].dead);
}

void Settlement::move_to_household(int person, int household) {
    Person& p = founders_.people[person];
    const int old = p.household;
    if (old == household) return;
    auto& m = founders_.households[old].members;
    m.erase(std::remove(m.begin(), m.end(), person), m.end());
    founders_.households[household].members.push_back(person);
    p.household = household;
    vacate_if_empty(old);
}

void Settlement::pair_day() {
    const double chance = per_day(p_.pair_per_year) * (holiday_today_ != 0 ? p_.holiday_pair : 1.f);   // M55
    const int64_t gap = static_cast<int64_t>(p_.pair_age_gap) * kTicksPerLifeYear;
    for (size_t wi = 0; wi < founders_.people.size(); ++wi) {
        const Person& w = founders_.people[wi];
        if (w.sex != Sex::Female || !unmarried(w.id) || life_age(w.id) < p_.pair_age_min) continue;
        if (w.promised_to != 0 || departing(w.id)) continue;   // M72
        if (rng_.uniform() >= chance) continue;
        int best = -1;
        int64_t best_d = 0;
        int best_v = 0;   // M75: det beste forholdet først, så den nærmeste i alder
        for (const Person& m : founders_.people) {
            if (m.sex != Sex::Male || !unmarried(m.id) || life_age(m.id) < p_.pair_age_min) continue;
            if (m.promised_to != 0 || departing(m.id)) continue;
            const int64_t d = std::abs(m.birth_tick - w.birth_tick);
            if (d > gap || close_kin(w.id, m.id)) continue;
            const int v = bond(w.id, m.id);
            if (v <= p_.bond_foe) continue;   // uvenner gifter seg aldri
            if (best < 0 || v > best_v || (v == best_v && d < best_d)) { best = m.id; best_d = d; best_v = v; }
        }
        if (best >= 0) marry(w.id, best);
    }
}

void Settlement::marry(int woman, int man) {
    founders_.people[woman].partner = man;
    founders_.people[man].partner = woman;
    events_.push_back({tick_, EventKind::Marriage, woman, man});
    life(woman, LifeKind::Married, man);
    life(man, LifeKind::Married, woman);
    const int hw = founders_.people[woman].household, hm = founders_.people[man].household;
    // Barn under arbeidsalder følger sin forelder (hennes og hans fra tidligere ekteskap)
    auto young = [&](int parent, int household) {
        std::vector<int> out;
        for (int c : founders_.people[parent].children) {
            const Person& k = founders_.people[c];
            if (!k.dead && k.household == household && life_age(c) < p_.work_age_min) out.push_back(c);
        }
        return out;
    };
    const std::vector<int> kids = young(woman, hw), his_kids = young(man, hm);
    // 1. Ledig hus: ny husholdning der
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.housing <= 0 || t.retire_house || b.household >= 0) continue;   // M54
        const int id = static_cast<int>(founders_.households.size());
        Household h{id, {}, b.x + b.w / 2, b.y + b.h / 2};
        const int home = access_tile(b, b.x + b.w * 0.5f, b.y + b.h * 0.5f, -1);
        if (home >= 0) { h.home_x = home % cost_.w; h.home_y = home / cost_.w; }
        founders_.households.push_back(h);
        b.household = id;
        move_to_household(woman, id);
        move_to_household(man, id);
        for (int c : kids) move_to_household(c, id);
        for (int c : his_kids) move_to_household(c, id);
        return;
    }
    // 2. Inn hos den som har hus (mannens husholdning om begge eller ingen har)
    if (hw == hm) return;
    if (house_of(hm) >= 0 || house_of(hw) < 0) {
        move_to_household(woman, hm);
        for (int c : kids) move_to_household(c, hm);
    } else {
        move_to_household(man, hw);
        for (int c : his_kids) move_to_household(c, hw);
    }
}

// ---- Alderdom --------------------------------------------------------------------------
bool Settlement::has_trait(int id, int trait) const {
    if (trait < 0) return false;
    const auto& t = founders_.people[id].traits;
    return std::find(t.begin(), t.end(), trait) != t.end();
}

void Settlement::old_age_day() {
    const size_t n = founders_.people.size();
    for (size_t id = 0; id < n; ++id) {
        const Person& p = founders_.people[id];
        if (p.dead) continue;
        int age = life_age(static_cast<int>(id));
        if (has_trait(static_cast<int>(id), t_short_)) age += p_.short_lived_years;
        if (age < p_.old_age_start) continue;
        const float per_year = std::min(1.f, p_.old_age_base * std::exp((age - 50) / p_.old_age_scale));
        if (rng_.uniform() < per_day(per_year)) kill(static_cast<int>(id), DeathCause::OldAge);
    }
}

// M45: barn som bor nær en ferdig skolestue, samler skoledager; etter et halvt år blir de flinke med hendene
// når de er voksne (om de ikke er det fra før)
void Settlement::school_day() {
    const int need = static_cast<int>(p_.school_years * kTicksPerYear / ticks_per_day());
    const bool any = has_done(&BuildingType::school);
    const bool summer = case_on(kCaseSchool, kCaseB) && season() == Season::Summer;   // M76: barna arbeider
    const int step = case_on(kCaseSchool, kCaseA) ? 2 : 1;                              // M76: full skole
    const float r2 = static_cast<float>(p_.school_reach) * p_.school_reach;
    for (Person& p : founders_.people) {
        if (p.dead) continue;
        const bool child = life_age(p.id) < p_.work_age_min;
        if (child && any && p.school_days < need && !(summer && life_age(p.id) >= p_.case_child_age)) {
            const int h = house_of(p.household);
            if (h < 0) continue;
            const float hx = buildings_[h].x + buildings_[h].w * 0.5f, hy = buildings_[h].y + buildings_[h].h * 0.5f;
            for (const Building& b : buildings_) {
                if (b.state != BuildingState::Done || !types_[b.type].school) continue;
                const float dx = b.x + b.w * 0.5f - hx, dy = b.y + b.h * 0.5f - hy;
                if (dx * dx + dy * dy <= r2) { p.school_days += step; break; }
            }
        } else if (!child && p.school_days >= need && t_handy_ >= 0 && !has_trait(p.id, t_handy_)) {
            p.traits.push_back(t_handy_);
        }
    }
}

}  // namespace sots
