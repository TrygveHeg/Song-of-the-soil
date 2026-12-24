// M54: odel og kår. Garden går til eldste barn (eller eldste sønn) når arvingen er gift og bor hjemme og en av foreldrene
// er gammel nok; foreldrene blir kårfolk i en kårstue i nærheten eller som innerster i huset. Dør alle i husstanden, går
// huset til arvingens husstand om den bor i bygda uten eget hus. Ingen tilfeldighet.
#include "sots/settlement.hpp"

#include <algorithm>

namespace sots {

// Husstandens hode: eldste voksne medlem som ikke har flyttet (også døde, for arv ved dødsfall)
int Settlement::household_head(int household) const {
    int head = -1;
    for (int m : founders_.households[household].members) {
        const Person& p = founders_.people[m];
        if (p.dead && p.death_cause == DeathCause::MovedAway) continue;
        if (head < 0 || p.birth_tick < founders_.people[head].birth_tick) head = m;
    }
    return head;
}

// Arvingen: eldste levende barn av hodet eller partneren som bor i bygda (eldste sønn først etter gammel skikk)
int Settlement::heir_of(int household) const {
    const int head = household_head(household);
    if (head < 0) return -1;
    std::vector<int> kids = founders_.people[head].children;
    const int partner = founders_.people[head].partner;
    if (partner >= 0)
        for (int c : founders_.people[partner].children)
            if (std::find(kids.begin(), kids.end(), c) == kids.end()) kids.push_back(c);
    int best = -1;
    for (int c : kids) {
        const Person& k = founders_.people[c];
        if (k.dead || away(c)) continue;
        if (best < 0) { best = c; continue; }
        const Person& b = founders_.people[best];
        const bool son = k.sex == Sex::Male, best_son = b.sex == Sex::Male;
        if (heir_rule_ == kHeirEldestSon && son != best_son) {
            if (son) best = c;
            continue;
        }
        if (k.birth_tick < b.birth_tick || (k.birth_tick == b.birth_tick && c < best)) best = c;
    }
    return best;
}

bool Settlement::is_kaar_house(const Building& b) const {
    return b.state == BuildingState::Done && types_[b.type].retire_house;
}

int Settlement::new_household(int x, int y) {
    const int id = static_cast<int>(founders_.households.size());
    founders_.households.push_back(Household{id, {}, x, y});
    return id;
}

void Settlement::set_home(int household, const Building& b) {
    const int home = access_tile(b, b.x + b.w * 0.5f, b.y + b.h * 0.5f, -1);
    if (home >= 0) {
        founders_.households[household].home_x = home % cost_.w;
        founders_.households[household].home_y = home / cost_.w;
    }
}

void Settlement::odel_day() {
    for (size_t bi = 0; bi < buildings_.size(); ++bi) {
        Building& b = buildings_[bi];
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.housing <= 0 || t.seter || t.retire_house || b.household < 0) continue;
        const int h = b.household;
        const int head = household_head(h);
        if (head < 0 || founders_.people[head].dead) continue;
        const int partner = founders_.people[head].partner;
        const bool old = life_age(head) >= p_.retire_age ||
                         (partner >= 0 && !founders_.people[partner].dead && life_age(partner) >= p_.retire_age);
        if (!old) continue;
        const int heir = heir_of(h);
        if (heir < 0) continue;
        const Person& hp = founders_.people[heir];
        if (hp.household != h || hp.partner < 0 || founders_.people[hp.partner].dead || founders_.people[hp.partner].household != h)
            continue;
        // Skiftet: arvingen, ektefellen og barna deres blir en ny husstand som eier huset
        const int nh = new_household(founders_.households[h].home_x, founders_.households[h].home_y);
        std::vector<int> movers{heir, hp.partner};
        for (int c : founders_.people[heir].children)
            if (!founders_.people[c].dead && founders_.people[c].household == h) movers.push_back(c);
        for (int c : founders_.people[hp.partner].children)
            if (!founders_.people[c].dead && founders_.people[c].household == h &&
                std::find(movers.begin(), movers.end(), c) == movers.end()) movers.push_back(c);
        for (int m : movers) move_to_household(m, nh);
        buildings_[bi].household = nh;
        // Foreldrene blir kårfolk: til en ledig kårstue innen kaar_reach, ellers innerster i huset
        int stue = -1;
        const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f, r2 = static_cast<float>(p_.kaar_reach) * p_.kaar_reach;
        for (const Building& o : buildings_) {
            if (!is_kaar_house(o) || o.household >= 0) continue;
            const float dx = o.x + o.w * 0.5f - cx, dy = o.y + o.h * 0.5f - cy;
            if (dx * dx + dy * dy <= r2) { stue = o.id; break; }
        }
        if (stue >= 0) {
            buildings_[stue].household = h;
            set_home(h, buildings_[stue]);
        } else {
            buildings_[bi].lodgers.push_back(h);
        }
        for (int m : {head, partner})
            if (m >= 0 && !founders_.people[m].dead && founders_.people[m].household == h) {
                founders_.people[m].kaar = true;
                life(m, LifeKind::Retired, stue);
            }
        life(heir, LifeKind::TookFarm, static_cast<int>(bi));
        events_.push_back({tick_, EventKind::FarmTaken, static_cast<int>(bi), heir});
        bonds_heir(heir);   // M75
    }
}

// Alle i husstanden er døde: arvingens husstand tar over om den bor i bygda uten eget hus. Gir true når huset gikk videre.
bool Settlement::inherit_house(Building& b, int household) {
    const int heir = heir_of(household);
    if (heir < 0) return false;
    const int hh = founders_.people[heir].household;
    if (hh == household) return false;
    for (const Building& o : buildings_)
        if (o.state == BuildingState::Done && o.household == hh && !types_[o.type].retire_house) return false;   // har eget hus
    for (Building& o : buildings_) {
        auto it = std::find(o.lodgers.begin(), o.lodgers.end(), hh);
        if (it != o.lodgers.end()) o.lodgers.erase(it);
        if (o.household == hh) o.household = -1;   // fra kårstua eller et annet hus
    }
    b.household = hh;
    set_home(hh, b);
    life(heir, LifeKind::TookFarm, b.id);
    events_.push_back({tick_, EventKind::FarmTaken, b.id, heir});
    bonds_heir(heir);   // M75
    return true;
}

bool Settlement::kaar_can_work_at(int person, const BuildingType& t) const {
    return !founders_.people[person].kaar || skill_of_building(t) == kSkillHusbandry;   // kårfolk steller dyr, ikke mer
}

}  // namespace sots
