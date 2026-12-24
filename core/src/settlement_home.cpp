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
    return std::max(1, (b.area() * b.floors + g - 1) / g);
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
    if (!b.stove && cold() > 0 && household_heated(founders_.people[id].household)) {
        const int v = b.opt(kOptFireplace) ? static_cast<int>(p_.mood_smoke * p_.fireplace_smoke) : p_.mood_smoke;
        if (v != 0) out.push_back({MoodReason::Smoke, v});
    }
    if (types_[b.type].fine) out.push_back({MoodReason::FineHouse, p_.mood_fine});
    if (b.opt(kOptGallery)) out.push_back({MoodReason::Gallery, p_.mood_gallery});
    if (b.opt(kOptPrivy)) out.push_back({MoodReason::Privy, p_.mood_privy});
    // Pynt og rosemaling: ferdige pyntede bygg innen rekkevidde fra hjemmet
    int decor = 0;
    const int cx = b.x + b.w / 2, cy = b.y + b.h / 2, r = p_.decor_reach;
    for (const Building& o : buildings_) {
        if (o.state != BuildingState::Done || !o.opt(kOptDecor)) continue;
        const int dx = std::abs(o.x + o.w / 2 - cx), dy = std::abs(o.y + o.h / 2 - cy);
        if (dx <= r && dy <= r && ++decor >= p_.decor_max) break;
    }
    if (decor > 0) out.push_back({MoodReason::Decor, decor});
}

int Settlement::implements_in_use(Good g, int most) const {
    const int64_t m = stock_in_stores(g);
    if (m <= 0) return 0;
    return static_cast<int>(std::min<int64_t>({m, static_cast<int64_t>(animals_total(Animal::Horse)), static_cast<int64_t>(most)}));
}

int Settlement::mowers_in_use() const { return implements_in_use(Good::Mower, p_.mower_max); }

int Settlement::horses_shod() const { return implements_in_use(Good::Horseshoes, 1 << 20); }

// M65: hesteriva samler graset i store lass, for rake_carriers bærere per rive
int Settlement::grass_carry() const {
    const int base = goods_[gi(Good::Grass)].carry, rakes = rakes_in_use();
    if (rakes <= 0) return base;
    int users = 0;
    for (const Agent& a : agents_) users += a.job.kind == JobKind::HangHay && a.job.amount > base;
    return users < rakes * p_.rake_carriers ? base * p_.rake_carry : base;
}

// Første hus (i id-rekkefølge) som mangler glass eller ovn, og som noe på lager kan dekke
bool Settlement::job_install(int id) {
    Agent& a = agents_[id];
    for (Good g : {Good::Glass, Good::Stove}) {
        const bool heavy = is_heavy(g);   // M73: ovnen må kjøres fram; glass kan bæres overalt
        const int nearest = nearest_store(a.x, a.y, g, 0, true);
        if (nearest < 0) continue;
        for (Building& h : buildings_) {
            if (h.state != BuildingState::Done || types_[h.type].housing <= 0) continue;
            const int want = g == Good::Glass ? glass_need(h) - h.glass - h.glass_reserved
                                              : (h.stove || h.stove_reserved > 0 ? 0 : 1);
            if (want <= 0) continue;
            int s = nearest;
            Haul haul;
            if (heavy) {   // det første lageret som har en ovn og vei (eller sledeføre) til huset
                s = -1;
                for (const Building& b : buildings_) {
                    if (b.state != BuildingState::Done || !is_store(b) || b.unreachable_until > tick_ ||
                        b.stock[gi(g)] - b.stock_reserved_out[gi(g)] <= 0) continue;
                    haul = heavy_haul(g, lot_of(b), lot_of(h));
                    if (haul.carry > 0) { s = b.id; break; }
                }
                if (s < 0) continue;
            }
            Building& st = buildings_[s];
            const int n = std::min({want, st.stock[gi(g)] - st.stock_reserved_out[gi(g)], goods_[gi(g)].carry});
            const int tile = store_tile(st, a.x, a.y);
            if (n <= 0 || tile < 0 || access_tile(h, a.x, a.y) < 0) continue;
            st.stock_reserved_out[gi(g)] += n;
            (g == Good::Glass ? h.glass_reserved : h.stove_reserved) += n;
            a.job = Job{JobKind::Install, tile, s, h.id, 0, 0, n, g};
            if (heavy) a.job.vehicle = haul.vehicle;
            request_path(id, tile);
            return true;
        }
    }
    // M49: tjære til tak med tjærebredd
    const int s = nearest_store(a.x, a.y, Good::Tar, 0, true);
    if (s < 0) return false;
    Building& st = buildings_[s];
    const int avail = st.stock[gi(Good::Tar)] - st.stock_reserved_out[gi(Good::Tar)];
    for (Building& h : buildings_) {
        if (avail <= 0) break;
        if (h.state != BuildingState::Done) continue;
        const int want = tar_need(h) - h.tar - h.tar_reserved;
        if (want <= 0) continue;
        const int n = std::min({want, avail, goods_[gi(Good::Tar)].carry});
        const int tile = store_tile(st, a.x, a.y);
        if (tile < 0 || access_tile(h, a.x, a.y) < 0) continue;
        st.stock_reserved_out[gi(Good::Tar)] += n;
        h.tar_reserved += n;
        a.job = Job{JobKind::Install, tile, s, h.id, 0, 0, n, Good::Tar};
        request_path(id, tile);
        return true;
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
        trade_spent_ += std::min(trade_credit_, price);   // v0.99: statistikken
        trade_credit_ = std::max(0.f, trade_credit_ - price);
        trade_relation_ = std::min(100.f, trade_relation_ + p_.horse_money * p_.trade_relation_gain);
        paid += price;
        --horse_order_;
        ++n;
    }
    if (n > 0) events_.push_back({tick_, EventKind::HorsesCame, n, static_cast<int>(std::lround(paid))});
}

}  // namespace sots
