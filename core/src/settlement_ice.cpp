// M57: vintervei – is på innsjøer, små elver og myr etter en kuldeperiode, usikker is i starten og før isgangen,
// og slede når det er nok snø og hest i stallen.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

bool Settlement::iced_water(int tile) const {
    if (tile < 0 || tile >= v_->w * v_->h || v_->ocean[tile]) return false;
    return v_->lake[tile] || (v_->river[tile] && v_->flow[tile] <= p_.ice_max_flow);
}

float Settlement::tile_cost_now(size_t i) const {
    const float c = tile_cost(*v_, objects_, i, p_.cost);
    if (track_.size() && track_[i] == kTrackRoad) return with_track(i, c);   // M61: veien (og bruene) er lik hele året
    if (!ice_) return with_track(i, c);
    if (iced_water(static_cast<int>(i))) return p_.cost.base * (ice_unsafe_ ? p_.ice_unsafe_cost : p_.ice_cost);
    // Frossen myr er som vanlig mark; steinblokker og bratte ruter stenger fortsatt
    if (v_->ground[i] == kGBog && !std::isinf(c)) return with_track(i, std::min(c, p_.cost.base + p_.cost.forest_per_density * v_->tree_density[i]));
    return with_track(i, c);
}

// Kostnadskartet med eller uten is: islagt vann og frossen myr blir gåbare, usikker is unngås. Områdene merkes på nytt
// (som ved bro), og ved isgang reddes de som står på isen (relabel_regions → rescue_agents).
void Settlement::apply_ice() {
    const int N = v_->w * v_->h;
    for (int i = 0; i < N; ++i) {
        if (!iced_water(i) && v_->ground[i] != kGBog) continue;
        if (occupied_[i] >= 0) {   // bygg og ferdige broer beholder kostnaden; ei brotomt er fortsatt vann (eller is)
            const Building& b = buildings_[occupied_[i]];
            const BuildingType& t = types_[b.type];
            if (!t.walkable && !(t.bridge && b.state == BuildingState::Site)) continue;
        }
        cost_[i] = tile_cost_now(static_cast<size_t>(i));
    }
    if (ice_) {   // heuristikken i veisøket må ikke overvurdere (et lastet spill får den samme verdien)
        min_cost_ = std::min(min_cost_, p_.cost.base * p_.ice_cost);
        if (pf_) pf_->set_min_cost(min_cost_);
    }
    relabel_regions();
    if (ice_ || home_region_ < 0) return;
    // Isgang: stokker og døde som lå på isen, havner på land i bygdas område
    std::vector<int> wet;
    for (const auto& [tile, n] : ground_)
        if (n > 0 && iced_water(tile) && !passable(tile % v_->w, tile / v_->w)) wet.push_back(tile);
    for (int tile : wet) {
        const int dest = nearest_home_tile(tile % v_->w, tile / v_->w);
        if (dest < 0) continue;
        const int n = ground_[tile];
        ground_.erase(tile);
        ground_[dest] += n;
    }
    for (Corpse& c : corpses_) {
        const int x = static_cast<int>(std::floor(c.x)), y = static_cast<int>(std::floor(c.y));
        if (c.state != CorpseState::Lying || passable(x, y) || !cost_.inside(x, y) || !iced_water(y * v_->w + x)) continue;
        const int dest = nearest_home_tile(x, y);
        if (dest < 0) continue;
        c.x = dest % v_->w + 0.5f;
        c.y = dest / v_->w + 0.5f;
    }
}

// v0.98: områdene slik de blir når isen går (bygg og ferdige broer som i apply_ice), og bygdas område der. Om vinteren
// kan man legge ut bygg på den andre bredden; planen advarer når tomta bare nås over isen
bool Settlement::reachable_after_thaw(int x, int y, int w, int h) const {
    if (!ice_) return true;
    if (!thaw_valid_) {
        GridF c = cost_;
        const int N = v_->w * v_->h;
        for (int i = 0; i < N; ++i) {
            if (!iced_water(i) && v_->ground[i] != kGBog) continue;
            if (occupied_[i] >= 0) {
                const Building& b = buildings_[occupied_[i]];
                const BuildingType& t = types_[b.type];
                if (!t.walkable && !(t.bridge && b.state == BuildingState::Site)) continue;
            }
            c[i] = ground_cost(static_cast<size_t>(i));
        }
        thaw_regions_ = label_regions(c);
        thaw_home_ = village_region(thaw_regions_, nullptr);
        if (thaw_home_ < 0 && thaw_regions_.inside(ox_, oy_)) thaw_home_ = thaw_regions_(ox_, oy_);
        thaw_valid_ = true;
    }
    if (thaw_home_ < 0) return true;
    for (int yy = y - 1; yy <= y + h; ++yy)   // tomta eller ruta rett utenfor den
        for (int xx = x - 1; xx <= x + w; ++xx)
            if (thaw_regions_.inside(xx, yy) && thaw_regions_(xx, yy) == thaw_home_) return true;
    return false;
}

void Settlement::ice_day() {
    const float t = temperature();
    cold_streak_ = t <= p_.ice_freeze_temp ? cold_streak_ + 1 : 0;
    warm_streak_ = t > p_.ice_thaw_temp ? warm_streak_ + 1 : 0;
    if (!ice_) {
        if (cold_streak_ < p_.ice_freeze_days) return;
        ice_ = true;
        ice_unsafe_ = true;
        ice_days_ = 0;
        ice_warned_ = false;
        apply_ice();
        return;
    }
    if (warm_streak_ >= p_.ice_thaw_days) {   // isgang
        ice_ = false;
        ice_unsafe_ = false;
        ice_days_ = 0;
        apply_ice();
        return;
    }
    ++ice_days_;
    // Varselet: milde dager i vente – hvor mange dager på rad over isgangsgrensen fra i dag
    int ahead = 0;
    while (ahead < p_.ice_unsafe_days && temperature(ahead + 1) > p_.ice_thaw_temp) ++ahead;
    const int to_break = warm_streak_ + ahead >= p_.ice_thaw_days ? p_.ice_thaw_days - warm_streak_ : -1;
    if (to_break >= 0 && to_break <= p_.ice_warn_days && !ice_warned_) {
        ice_warned_ = true;
        events_.push_back({tick_, EventKind::IceBreaking, to_break, 0});
    }
    const bool unsafe = ice_days_ < p_.ice_unsafe_days || warm_streak_ > 0 || to_break >= 0;
    if (unsafe != ice_unsafe_) {
        ice_unsafe_ = unsafe;
        apply_ice();
        if (!unsafe) events_.push_back({tick_, EventKind::IceSafe, 0, 0});
    }
    if (!ice_unsafe_) return;
    // Usikker is: hver som står på isen, kan gå gjennom (trekkes bare for dem som står der, i id-rekkefølge)
    for (int id = 0; id < static_cast<int>(agents_.size()); ++id) {
        const Agent& a = agents_[id];
        if (a.state == AgentState::Dead || founders_.people[id].dead) continue;
        const int x = static_cast<int>(std::floor(a.x)), y = static_cast<int>(std::floor(a.y));
        if (x < 0 || y < 0 || x >= v_->w || y >= v_->h || !iced_water(y * v_->w + x)) continue;
        if (ice_rng_.uniform() < p_.ice_drown) kill(id, DeathCause::Drowned);
    }
}

void Settlement::debug_set_ice(bool on, int days) {
    ice_ = on;
    ice_days_ = on ? days : 0;
    ice_unsafe_ = on && days < p_.ice_unsafe_days;
    cold_streak_ = warm_streak_ = 0;
    ice_warned_ = false;
    apply_ice();
}

bool Settlement::sled_on() const {
    return snow_cm_ >= p_.sled_snow && animals_total(Animal::Horse) > 0;
}

// Med slede bærer (kjører) folk dobbelt så mye tømmer, ved og stein – én hest per sled_per_horse bærere
int Settlement::carry_of(Good g) const {
    const int base = goods_[gi(g)].carry;
    if ((g != Good::Timber && g != Good::Firewood && g != Good::Stone) || !sled_on()) return base;
    int users = 0;
    for (const Agent& a : agents_)
        if (a.job.vehicle == kVehicleNone && a.carry_good != Good::Grass /* M65: hesterive */ && a.carry > goods_[gi(a.carry_good)].carry) ++users;
    return users < animals_total(Animal::Horse) * p_.sled_per_horse ? base * 2 : base;
}

}  // namespace sots
