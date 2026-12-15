// M42: glass, vedovn, slåmaskin og hester for penger. Glass og ovn lages ikke i bygda; kjøpmannen selger dem.
// Ligger de på lager, bærer folk dem til husene og setter dem inn (fellesarbeidet «Bygging»). Uten glass har huset
// glugger, uten ovn fyrer de på åpen grue med røyk i stua.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

int Settlement::glass_need(const Building& b) const {
    if (types_[b.type].housing <= 0) return 0;
    const int g = std::max(1, p_.glass_tiles);
    return std::max(1, (b.w * b.h * b.floors + g - 1) / g);
}

bool Settlement::house_smoky(int household) const {
    const int h = house_of(household);
    return h >= 0 && !buildings_[h].stove;
}

void Settlement::home_mood(int id, std::vector<MoodPart>& out) const {
    const int h = house_of(founders_.people[id].household);
    if (h < 0) return;
    const Building& b = buildings_[h];
    if (has_windows(b)) out.push_back({MoodReason::Windows, p_.mood_windows});
    if (!b.stove && cold() > 0 && household_heated(founders_.people[id].household))
        out.push_back({MoodReason::Smoke, p_.mood_smoke});
    if (types_[b.type].fine) out.push_back({MoodReason::FineHouse, p_.mood_fine});
}

int Settlement::mowers_in_use() const {
    const int64_t m = stock_in_stores(Good::Mower);
    if (m <= 0) return 0;
    return static_cast<int>(std::min<int64_t>({m, static_cast<int64_t>(animals_total(Animal::Horse)),
                                               static_cast<int64_t>(p_.mower_max)}));
}

// Første hus (i id-rekkefølge) som mangler glass eller ovn, og som noe på lager kan dekke
bool Settlement::job_install(int id) {
    Agent& a = agents_[id];
    for (Good g : {Good::Glass, Good::Stove}) {
        const int s = nearest_store(a.x, a.y, g, 0, true);
        if (s < 0) continue;
        Building& st = buildings_[s];
        const int avail = st.stock[gi(g)] - st.stock_reserved_out[gi(g)];
        if (avail <= 0) continue;
        for (Building& h : buildings_) {
            if (h.state != BuildingState::Done || types_[h.type].housing <= 0) continue;
            const int want = g == Good::Glass ? glass_need(h) - h.glass - h.glass_reserved
                                              : (h.stove || h.stove_reserved > 0 ? 0 : 1);
            if (want <= 0) continue;
            const int n = std::min({want, avail, goods_[gi(g)].carry});
            const int tile = store_tile(st, a.x, a.y);
            if (tile < 0 || access_tile(h, a.x, a.y) < 0) continue;
            st.stock_reserved_out[gi(g)] += n;
            (g == Good::Glass ? h.glass_reserved : h.stove_reserved) += n;
            a.job = Job{JobKind::Install, tile, s, h.id, 0, 0, n, g};
            request_path(id, tile);
            return true;
        }
    }
    return false;
}

float Settlement::horse_buy_price() const {
    return p_.horse_money * (p_.trade_buy_base - p_.trade_buy_gain * trade_relation_);
}

void Settlement::command_set_horse_order(int n) {
    commands_.push_back({CommandKind::SetHorseOrder, n});
}

// Kjøpmannen har med de bestilte hestene, så langt pengene rekker og det er plass i en stall
void Settlement::deliver_horses() {
    int n = 0;
    float paid = 0;
    const float price = horse_buy_price();
    while (horse_order_ > 0 && trade_credit_ + 1e-4f >= price) {
        Building* stall = nullptr;
        for (Building& b : buildings_)
            if (b.state == BuildingState::Done && types_[b.type].animal == Animal::Horse && b.cows < cows_capacity_of(b)) {
                stall = &b;
                break;
            }
        if (!stall) break;
        ++stall->cows;
        trade_credit_ = std::max(0.f, trade_credit_ - price);
        trade_relation_ = std::min(100.f, trade_relation_ + p_.horse_money * p_.trade_relation_gain);
        paid += price;
        --horse_order_;
        ++n;
    }
    if (n > 0) events_.push_back({tick_, EventKind::HorsesCame, n, static_cast<int>(std::lround(paid))});
}

}  // namespace sots
