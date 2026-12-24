// Innflytting og utflytting (M16): husholdninger med trist snitthumør lenge flytter fra bygda; et ledig hus i en
// bygd med godt humør og mat trekker nye familier. Én gang per dag fra new_day, etter mood_day. Utflytting
// trekker ingen tilfeldighet; innflytting bruker sin egen generator og trekker bare når vilkårene holder.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
int hundredths(float x) { return static_cast<int>(std::lround(x * 100.f)); }
}  // namespace

int Settlement::household_mood(int household) const {
    if (household < 0 || household >= static_cast<int>(founders_.households.size())) return -1;
    int sum = 0, n = 0;
    for (int m : founders_.households[household].members) {
        if (founders_.people[m].dead) continue;
        sum += hundredths(needs_[m].mood);
        ++n;
    }
    if (n == 0) return -1;
    return static_cast<int>(std::lround(static_cast<double>(sum) / n));
}

int Settlement::free_house() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].housing > 0 && !types_[b.type].retire_house && b.household < 0) return b.id;
    return -1;
}

bool Settlement::arrival_allowed() const {
    if (day_of_year() > p_.arrive_last_day || free_house() < 0) return false;
    int sum = 0, n = 0;
    for (const Person& p : founders_.people) {
        if (p.dead) continue;
        sum += hundredths(needs_[p.id].mood);
        ++n;
    }
    if (n == 0 || sum < hundredths(p_.arrive_mood) * n) return false;
    double food = 0;
    for (Good g : kFoodGoods) food += static_cast<double>(goods_in_world(g));   // M29: også kjøtt
    return food >= p_.arrive_food_days * grain_per_day();
}

void Settlement::leave(int id) {
    if (founders_.people[id].dead) return;
    remove_person(id, DeathCause::MovedAway);
    ++moved_out_year_;
    vacate_if_empty(founders_.people[id].household);
}

namespace {
// Eldste levende i lista (lavest fødselstick, så lavest id)
int eldest(const std::vector<Person>& people, const std::vector<int>& ids) {
    int best = -1;
    for (int id : ids)
        if (best < 0 || people[id].birth_tick < people[best].birth_tick) best = id;
    return best;
}
}  // namespace

void Settlement::emigrate(int household) {
    std::vector<int> going;
    for (int m : founders_.households[household].members)
        if (!founders_.people[m].dead) going.push_back(m);
    const int head = eldest(founders_.people, going);
    for (int m : going) {
        life(m, LifeKind::Emigrated);   // livshistorie
        leave(m);
    }
    founders_.households[household].unhappy_days = 0;
    founders_.households[household].leaving = false;
    events_.push_back({tick_, EventKind::Emigrated, head, static_cast<int>(going.size())});
}

void Settlement::migrate_day() {
    // 1. Utflytting, i husholdnings-id-rekkefølge
    const int sad = hundredths(p_.leave_mood);
    for (size_t h = 0; h < founders_.households.size(); ++h) {
        const int mood = household_mood(static_cast<int>(h));
        Household& hh = founders_.households[h];
        if (mood < 0) { hh.unhappy_days = 0; hh.leaving = false; continue; }
        hh.unhappy_days = mood < sad ? hh.unhappy_days + 1 : 0;
        hh.leaving = hh.unhappy_days >= p_.leave_days && has_neighbour();   // M72: til en nabobygd ved neste møte
        if (hh.unhappy_days < p_.leave_days || hh.leaving) continue;
        emigrate(static_cast<int>(h));
    }
    // 2. Innflytting: høyst én husholdning per dag
    if (!arrival_allowed()) return;
    if (migrate_rng_.uniform() >= p_.arrive_per_day * (rank_ >= kRankHamlet ? p_.hamlet_arrive : 1.f) * (has_neighbour() ? p_.kin_strangers : 1.f)) return;   // v1.06
    immigrate(free_house());
}

int Settlement::immigrate(int house) {
    if (house < 0 || house >= static_cast<int>(buildings_.size())) return -1;
    std::vector<Person> group = generate_newcomers(data_, tick_, migrate_rng_);
    if (group.empty()) return -1;
    const int hid = static_cast<int>(founders_.households.size());
    Building& b = buildings_[house];
    Household h{hid, {}, b.x + b.w / 2, b.y + b.h / 2};
    const int home = access_tile(b, b.x + b.w * 0.5f, b.y + b.h * 0.5f, -1);
    if (home >= 0) { h.home_x = home % cost_.w; h.home_y = home / cost_.w; }
    founders_.households.push_back(h);
    b.household = hid;
    const int base = static_cast<int>(founders_.people.size());
    auto shift = [&](int i) { return i >= 0 ? i + base : -1; };
    std::vector<int> ids;
    for (Person& p : group) {
        p.mother = shift(p.mother);
        p.father = shift(p.father);
        p.partner = shift(p.partner);
        for (int& c : p.children) c = shift(c);
        p.household = hid;
        // Kommer til opphavet, som grunnleggerne
        int px = ox_, py = oy_;
        for (int t = 0; t < 50; ++t) {
            const int x = ox_ + migrate_rng_.integers(-5, 6), y = oy_ + migrate_rng_.integers(-5, 6);
            if (passable(x, y) && regions_(x, y) == home_region_) { px = x; py = y; break; }
        }
        const int id = add_person(std::move(p), px + 0.5f, py + 0.5f);
        agents_[id].wait = migrate_rng_.integers(p_.idle_min, p_.idle_max);
        needs_[id].hunger = static_cast<float>(migrate_rng_.uniform()) * p_.start_hunger_max;
        needs_[id].mood = 0.6f;
        life(id, LifeKind::Immigrated);   // livshistorie
        ids.push_back(id);
    }
    moved_in_year_ += static_cast<int>(ids.size());
    fill_looks(false);   // M58
    events_.push_back({tick_, EventKind::Immigrated, eldest(founders_.people, ids), static_cast<int>(ids.size())});
    return hid;
}

}  // namespace sots
