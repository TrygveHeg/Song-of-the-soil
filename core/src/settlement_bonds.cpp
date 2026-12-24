// Vennskap og uvennskap (M75). Forholdene er gjensidige: samme verdi hos begge. De vokser av arbeid og naboskap, og faller
// bare av noe som har hendt. Regnes hver bond_every-te dag, og bare for arbeidskamerater og nabohus.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
Bond* find_bond(Person& p, int other) {
    for (Bond& b : p.bonds) if (b.other == other) return &b;
    return nullptr;
}
// Plassen i lista når den er full: det svakeste forholdet som må vike for et nytt med denne styrken (-1 = ingen)
int weakest_for(const Person& p, int strength, uint8_t cause, int friend_at) {
    int at = -1, least = 1000;
    for (size_t i = 0; i < p.bonds.size(); ++i) {
        const int v = std::abs(static_cast<int>(p.bonds[i].value));
        // En arbeidskamerat går foran en nabo man ennå ikke er blitt venn med
        const bool yields = v < strength || (cause == kBondWork && p.bonds[i].cause == kBondNeighbour && v < friend_at);
        if (yields && v < least) { at = static_cast<int>(i); least = v; }
    }
    return at;
}
bool by_event(uint8_t cause) { return cause > kBondNeighbour; }
}  // namespace

int Settlement::bond(int a, int b) const {
    for (const Bond& k : founders_.people[a].bonds) if (k.other == b) return k.value;
    return 0;
}

void Settlement::bond_drop(int a, int b) {
    auto drop = [&](int who, int other) {
        auto& l = founders_.people[who].bonds;
        l.erase(std::remove_if(l.begin(), l.end(), [&](const Bond& k) { return k.other == other; }), l.end());
    };
    drop(a, b);
    drop(b, a);
}

void Settlement::bonds_forget(int id) {
    for (const Bond& k : founders_.people[id].bonds) {
        auto& l = founders_.people[k.other].bonds;
        l.erase(std::remove_if(l.begin(), l.end(), [&](const Bond& o) { return o.other == id; }), l.end());
    }
    if (founders_.people[id].death_cause == DeathCause::MovedAway) founders_.people[id].bonds.clear();
}

void Settlement::bond_add(int a, int b, int delta, uint8_t cause) {
    if (!p_.bonds || a == b || a < 0 || b < 0 || delta == 0) return;
    Person &pa = founders_.people[a], &pb = founders_.people[b];
    if (pa.dead || pb.dead) return;
    const Bond* k = find_bond(pa, b);
    const int old = k ? k->value : 0, now = std::clamp(old + delta, -100, 100);
    if (now == 0) { bond_drop(a, b); return; }
    if (!k) {   // nytt forhold: begge må ha plass, ellers glemmer de det svakeste
        int out[2] = {-1, -1};
        const Person* both[2] = {&pa, &pb};
        for (int i = 0; i < 2; ++i) {
            if (static_cast<int>(both[i]->bonds.size()) < kBondMax) continue;
            const int at = weakest_for(*both[i], std::abs(now), cause, p_.bond_friend);
            if (at < 0) return;
            out[i] = both[i]->bonds[at].other;
        }
        for (int i = 0; i < 2; ++i) if (out[i] >= 0) bond_drop(both[i]->id, out[i]);
        pa.bonds.push_back({b, 0, cause});
        pb.bonds.push_back({a, 0, cause});
    }
    for (Bond* o : {find_bond(pa, b), find_bond(pb, a)}) {
        o->value = static_cast<int8_t>(now);
        // Grunnen: det som hendte, blir stående foran det daglige så lenge forholdet peker samme vei
        if (by_event(cause) ? (delta > 0) == (now > 0) : (!by_event(o->cause) || (old < 0) != (now < 0))) o->cause = cause;
    }
    auto note = [&](LifeKind kind) {   // bare når det er noe nytt mellom de to
        auto told = [&](int who, int other) {
            const auto& ev = logs_[who].events;
            for (size_t i = ev.size(); i-- > 0;)
                if ((ev[i].kind == LifeKind::Friend || ev[i].kind == LifeKind::Foe) && ev[i].a == other) return ev[i].kind == kind;
            return false;
        };
        if (!told(a, b)) life(a, kind, b);
        if (!told(b, a)) life(b, kind, a);
    };
    if (old < p_.bond_friend && now >= p_.bond_friend) note(LifeKind::Friend);
    if (old > p_.bond_foe && now <= p_.bond_foe) {
        note(LifeKind::Foe);
        if (cause != kBondQuarrel) events_.push_back({tick_, EventKind::Quarrel, a, b});
    }
}

int Settlement::house_gap(int ha, int hb) const {   // ruter mellom to hus (0 = vegg i vegg)
    const Building &a = buildings_[ha], &b = buildings_[hb];
    const int dx = std::max({0, a.x - (b.x + b.w), b.x - (a.x + a.w)}), dy = std::max({0, a.y - (b.y + b.h), b.y - (a.y + a.h)});
    return std::max(dx, dy);
}

std::vector<int> Settlement::household_adults(int household) const {
    std::vector<int> out;
    for (int m : founders_.households[household].members)
        if (!founders_.people[m].dead && life_age(m) >= p_.work_age_min) out.push_back(m);
    return out;
}

void Settlement::bond_day() {
    if (p_.bonds && day_number() % std::max(1, p_.bond_every) == 0) bond_step(day_number() / std::max(1, p_.bond_every));
}

void Settlement::bond_step(int64_t step) {
    auto grows = [&](int a, int b) {   // familien er noe annet enn venner, og nag gror ikke igjen av seg selv
        const Person &pa = founders_.people[a], &pb = founders_.people[b];
        return pa.household != pb.household && pa.partner != b && bond(a, b) >= 0 && !close_kin(a, b);
    };
    // Arbeidskamerater
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done) continue;
        for (size_t i = 0; i < b.workers.size(); ++i)
            for (size_t j = i + 1; j < b.workers.size(); ++j)
                if (grows(b.workers[i], b.workers[j])) bond_add(b.workers[i], b.workers[j], 1, kBondWork);
    }
    // Naboer
    if (step % std::max(1, p_.bond_neighbour_steps) == 0) {
        struct Home { int house, household; std::vector<int> adults; };
        std::vector<Home> homes;
        for (const Building& b : buildings_) {
            if (b.state != BuildingState::Done || types_[b.type].housing <= 0 || types_[b.type].seter) continue;
            if (b.household >= 0) homes.push_back({b.id, b.household, household_adults(b.household)});
            for (int h : b.lodgers) homes.push_back({b.id, h, household_adults(h)});
        }
        auto full = [&](int id) { return static_cast<int>(founders_.people[id].bonds.size()) >= kBondMax; };
        for (size_t i = 0; i < homes.size(); ++i)
            for (size_t j = i + 1; j < homes.size(); ++j) {
                if (homes[i].household == homes[j].household) continue;
                if (homes[i].house != homes[j].house && house_gap(homes[i].house, homes[j].house) > p_.bond_reach) continue;
                quarrel(homes[i].adults, homes[j].adults);
                for (int a : homes[i].adults)
                    for (int b : homes[j].adults) {
                        if (bond(a, b) == 0 && (full(a) || full(b))) continue;   // en ny nabo slår aldri ut noen
                        if (grows(a, b)) bond_add(a, b, 1, kBondNeighbour);
                    }
            }
    }
    bond_fade(step);
}

// Alt går mot 0 med tida
void Settlement::bond_fade(int64_t step) {
    const int every = std::max(1, p_.bond_fade_steps);
    if (step % every != 0) return;
    std::vector<std::pair<int, int>> gone;
    for (Person& p : founders_.people) {
        if (p.dead) continue;
        for (Bond& k : p.bonds) {
            if (k.other < p.id) continue;   // hvert par én gang
            int64_t slow = k.value < p_.bond_deep ? 2 : 1;
            if (has_trait(p.id, t_stubborn_) || has_trait(k.other, t_stubborn_)) slow *= 2;
            if (step / every % slow != 0) continue;
            k.value = static_cast<int8_t>(k.value - (k.value > 0 ? 1 : -1));
            if (Bond* o = find_bond(founders_.people[k.other], p.id)) o->value = k.value;
            if (k.value == 0) gone.push_back({p.id, k.other});
        }
    }
    for (auto [a, b] : gone) bond_drop(a, b);
}

// Tilfeldig krangel mellom to nabohusstander: de med mest nag fra før, ellers to tilfeldige voksne
void Settlement::quarrel(const std::vector<int>& as, const std::vector<int>& bs) {
    if (as.empty() || bs.empty()) return;
    const double base = p_.quarrel_per_year * p_.bond_every * p_.bond_neighbour_steps / 365.0;
    const double u = bond_rng_.uniform();
    if (u >= base * p_.quarrel_stubborn * p_.quarrel_grudge) return;
    int a = as[static_cast<size_t>(bond_rng_.uniform() * as.size()) % as.size()];
    int b = bs[static_cast<size_t>(bond_rng_.uniform() * bs.size()) % bs.size()], worst = 0;
    for (int x : as)
        for (int y : bs)
            if (const int v = bond(x, y); v < worst) { worst = v; a = x; b = y; }
    const double chance = base * (has_trait(a, t_stubborn_) || has_trait(b, t_stubborn_) ? p_.quarrel_stubborn : 1.f) *
                          (worst <= p_.bond_grudge ? p_.quarrel_grudge : 1.f);
    if (u >= chance) return;
    // Et ekte vennskap tåler en krangel; mellom andre er det nag med en gang
    const int v = bond(a, b);
    bond_add(a, b, p_.bond_quarrel - (v < p_.bond_friend ? std::max(v, 0) : 0), kBondQuarrel);
    events_.push_back({tick_, EventKind::Quarrel, a, b});
}

bool Settlement::reconcile(int a, int b, float chance) {
    if (!p_.bonds || bond(a, b) > p_.bond_grudge || bond_rng_.uniform() >= chance) return false;
    bond_drop(a, b);
    events_.push_back({tick_, EventKind::Reconciled, a, b});
    return true;
}

void Settlement::bonds_yule() {
    std::vector<std::pair<int, int>> grudges;
    for (const Person& p : founders_.people)
        if (!p.dead)
            for (const Bond& k : p.bonds)
                if (k.other > p.id && k.value <= p_.bond_grudge) grudges.push_back({p.id, k.other});
    for (auto [a, b] : grudges) reconcile(a, b, p_.reconcile);
}

// Garden gikk til én: søsken uten egen gard får nag til arvingen
void Settlement::bonds_heir(int heir) {
    const Person& h = founders_.people[heir];
    std::vector<int> passed;
    for (const Person& o : founders_.people) {
        if (o.dead || o.id == heir) continue;
        if (!((h.mother >= 0 && o.mother == h.mother) || (h.father >= 0 && o.father == h.father))) continue;
        const int house = house_of(o.household), head = household_head(o.household);
        const bool own = house >= 0 && buildings_[house].household == o.household && head >= 0 &&
                         (head == o.id || founders_.people[head].partner == o.id);
        if (!own) passed.push_back(o.id);
    }
    for (int o : passed) bond_add(heir, o, p_.bond_heir, kBondHeir);
}

void Settlement::bonds_fire_out(int building) {
    const Building& b = buildings_[building];
    std::vector<int> heads;
    if (b.household >= 0) heads.push_back(household_head(b.household));
    for (int h : b.lodgers) heads.push_back(household_head(h));
    for (size_t id = 0; id < agents_.size(); ++id) {
        const Job& j = agents_[id].job;
        if (j.kind != JobKind::FightFire || j.dest_building != building || j.stage == 0) continue;
        for (int h : heads)
            if (h >= 0 && founders_.people[id].household != founders_.people[h].household)
                bond_add(h, static_cast<int>(id), p_.bond_fire, kBondFire);
    }
}

void Settlement::bonds_fire_spread(int from, int to) {
    const int a = buildings_[from].household, b = buildings_[to].household;
    if (a < 0 || b < 0 || a == b) return;
    bond_add(household_head(a), household_head(b), p_.bond_spread, kBondSpread);
}

// Følget: de etterlatte i husstanden husker hvem som kom, og ved samme båre kan nag ta slutt
void Settlement::bonds_funeral(int dead, const std::vector<int>& present) {
    if (!p_.bonds) return;
    const int hh = founders_.people[dead].household;
    if (hh >= 0)
        for (int m : household_adults(hh))
            for (int f : present)
                if (founders_.people[f].household != hh && life_age(f) >= p_.work_age_min && !close_kin(m, f))
                    bond_add(m, f, p_.bond_funeral, kBondFuneral);
    for (size_t i = 0; i < present.size(); ++i)
        for (size_t j = i + 1; j < present.size(); ++j) reconcile(present[i], present[j], p_.reconcile);
}

void Settlement::bonds_mood(int id, std::vector<MoodPart>& out) const {
    if (!p_.bonds) return;
    bool friends = false, feud = false;
    int home = -2;
    for (const Bond& k : founders_.people[id].bonds) {
        if (k.value >= p_.bond_friend) friends = true;
        if (k.value > p_.bond_foe || feud) continue;
        if (workplace_[id] >= 0 && workplace_[id] == workplace_[k.other]) { feud = true; continue; }
        if (home == -2) home = house_of(founders_.people[id].household);
        const int other = house_of(founders_.people[k.other].household);
        feud = home >= 0 && other >= 0 && house_gap(home, other) <= p_.bond_reach;
    }
    if (friends) out.push_back({MoodReason::Friends, p_.mood_friends});
    if (feud) out.push_back({MoodReason::Feud, p_.mood_feud});
}

}  // namespace sots
