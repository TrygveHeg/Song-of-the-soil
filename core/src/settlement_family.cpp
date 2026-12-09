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
    if (house < 0) return -1;
    int used = 0;
    for (int m : founders_.households[household].members) {
        const Person& p = founders_.people[m];
        if (p.dead) continue;
        used += 1 + (p.pregnant_until >= 0);
    }
    return types_[buildings_[house].type].beds - used;
}

int Settlement::add_person(Person p, float x, float y) {
    p.id = static_cast<int>(founders_.people.size());
    founders_.households[p.household].members.push_back(p.id);
    founders_.people.push_back(std::move(p));
    Agent a;
    a.x = x;
    a.y = y;
    agents_.push_back(a);
    needs_.push_back(Needs{0.f, 1.f, 1.f});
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
    c.genome = inherit_genome(founders_.people[mother].genome, f.genome, rng_);
    c.traits = traits_from_genome(data_, c.genome, rng_);
    const Agent& ma = agents_[mother];
    const int id = add_person(std::move(c), ma.x, ma.y);  // ugyldiggjør referanser til people
    founders_.people[mother].children.push_back(id);
    founders_.people[father].children.push_back(id);
    events_.push_back({tick_, EventKind::Birth, mother, id});
}

}  // namespace sots
