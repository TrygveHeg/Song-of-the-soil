// M73 fase D: dyr som kjøpes for korn, kommer med en driftekar. Han er ved dalkanten noen dager etter bestillingen og
// driver dyra til fjøset; de er framme etter drover_days dager, eller senere når dalen er lang. Kornet betales når han er framme; er fjøset fullt eller kornet brukt opp, tar han dyret med igjen.
// Dette virker uten handelsbu: en ny bygd kan trenge ei ku.
#include <algorithm>
#include <array>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

int Settlement::ordered_animals(int building) const {
    return static_cast<int>(std::count(animal_orders_.begin(), animal_orders_.end(), building) +
                            std::count(drove_.barns.begin(), drove_.barns.end(), building));
}

int Settlement::drover_days_left() const {
    if (!drove_.barns.empty())
        return static_cast<int>(std::ceil(std::max(0.f, static_cast<float>(drove_.path.size()) - drove_.progress) * walk_day()));
    if (animal_orders_.empty()) return -1;
    return std::max({1, animals_due_ - day_number(), drover_walk(animal_orders_.front())});
}

// Dager per rute for driftekaren
float Settlement::walk_day() const { return 365.f / (p_.drover_speed * static_cast<float>(kTicksPerYear)); }

// Omtrent hvor mange dager han går i dalen: luftlinja fra kanten og litt til for svingene
int Settlement::drover_walk(int building) const {
    const int in = drover_entry(building);
    if (in < 0) return 0;
    const Building& b = buildings_[building];
    return static_cast<int>(std::ceil(std::hypot(in % cost_.w - b.x, in / cost_.w - b.y) * 1.15f * walk_day()));
}

// Korn som alt er lovt bort for dyr som er på vei
int64_t Settlement::ordered_grain() const {
    int64_t n = 0;
    for (const std::vector<int>* list : {&animal_orders_, &drove_.barns})
        for (int b : *list) n += animal_price(types_[buildings_[b].type]);
    return n;
}

// Inn der den faste handelsveien går ut, eller ved kanten nærmest fjøset når det er mye kortere. -1 når ingen kant kan nås
int Settlement::drover_entry(int building) const {
    const Building& b = buildings_[building];
    int best = -1, best_d = 0;
    auto consider = [&](int x, int y) {
        if (!passable(x, y) || regions_(x, y) != home_region_) return;
        const int d = (x - b.x) * (x - b.x) + (y - b.y) * (y - b.y);
        if (best < 0 || d < best_d) { best = y * cost_.w + x; best_d = d; }
    };
    for (int x = 0; x < cost_.w; ++x) { consider(x, 0); consider(x, cost_.h - 1); }
    for (int y = 0; y < cost_.h; ++y) { consider(0, y); consider(cost_.w - 1, y); }
    if (const int e = market_exit_tile(true); e >= 0)
        if (best < 0 || std::hypot(e % cost_.w - b.x, e / cost_.w - b.y) < std::sqrt(static_cast<float>(best_d)) + p_.drover_detour) return e;
    return best;
}

// Kalles hver dag. Han går inn med alt som er bestilt når det er så langt igjen som veien gjennom dalen tar,
// men tidligst fire dager etter bestillingen
void Settlement::drover_day() {
    if (animal_orders_.empty() || !drove_.barns.empty() || day_number() < animals_due_ - std::max(0, p_.drover_days - 4)) return;
    if (day_number() < animals_due_ - drover_walk(animal_orders_.front())) return;
    drove_ = Drove{};
    drove_.barns.swap(animal_orders_);
    const Building& b = buildings_[drove_.barns.front()];
    const int in = drover_entry(b.id);
    const int door = in < 0 ? -1 : access_tile(b, static_cast<float>(in % cost_.w), static_cast<float>(in / cost_.w));
    if (door < 0) return;   // ingen vei å finne: han står ved fjøset med en gang
    Pathfinder pf(cost_, min_cost_);
    pf.begin(in % cost_.w, in / cost_.w, door % cost_.w, door / cost_.w, static_cast<int>(cost_.size()));
    int budget = static_cast<int>(cost_.size()) + 1;
    if (pf.run(budget) == Pathfinder::Status::Found) drove_.path = pf.path();
}

void Settlement::drover_tick() {
    if (drove_.barns.empty()) return;
    drove_.progress += p_.drover_speed;
    if (drove_.progress + 1.f >= static_cast<float>(drove_.path.size())) deliver_drove();
}

int Settlement::drover_tile() const {
    if (drove_.barns.empty() || drove_.path.empty()) return -1;
    return drove_.path[std::min(drove_.path.size() - 1, static_cast<size_t>(drove_.progress))];
}

void Settlement::deliver_drove() {
    std::array<int, 8> came{}, back{};
    const int grain = gi(Good::Grain);
    for (int id : drove_.barns) {
        Building& b = buildings_[id];
        const BuildingType& t = types_[b.type];
        const int kind = static_cast<int>(t.animal), price = animal_price(t);
        const bool room = b.state == BuildingState::Done && b.cows < cows_capacity_of(b);
        int64_t have = 0;
        for (const Building& s : buildings_)
            if (s.state == BuildingState::Done) have += std::max(0, s.stock[grain] - s.stock_reserved_out[grain]);
        if (!room || have < price) { ++back[kind]; continue; }
        take_from_stores(Good::Grain, price);
        ++b.cows;
        ++came[kind];
    }
    for (int k = 0; k < static_cast<int>(came.size()); ++k) {
        if (came[k] > 0) events_.push_back({tick_, EventKind::AnimalsCame, k, came[k]});
        if (back[k] > 0) events_.push_back({tick_, EventKind::AnimalsCame, k, -back[k]});
    }
    drove_ = Drove{};
}

}  // namespace sots
