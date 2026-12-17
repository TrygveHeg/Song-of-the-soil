// Naturfarer (M17): vårflom, regnflom og snøskred. Farelagene kommer fra dalen (compute_hazards); her trekkes
// når det skjer, med egen generator, og bare når dalen har slik fare og vilkårene holder. Én gang per dag fra
// new_day, etter field_day_tick. Alt i bygg- og person-id-rekkefølge, så forløpet er deterministisk.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
bool any_risk(const GridF& g) {
    for (size_t i = 0; i < g.size(); ++i)
        if (g[i] > 0.f) return true;
    return false;
}
}  // namespace

void Settlement::init_hazards() {
    const size_t n = static_cast<size_t>(cost_.w) * cost_.h;
    has_flood_ = v_->flood_risk.size() == n && n > 0 && any_risk(v_->flood_risk);
    has_avalanche_ = v_->avalanche_risk.size() == n && n > 0 && any_risk(v_->avalanche_risk);
    has_surge_ = v_->surge_risk.size() == n && n > 0 && any_risk(v_->surge_risk);   // M36
    has_slide_ = v_->slide_risk.size() == n && n > 0 && any_risk(v_->slide_risk);
    has_rock_ = v_->rock_risk.size() == n && n > 0 && any_risk(v_->rock_risk);
}

const GridF& Settlement::risk_grid(int kind) const {
    switch (kind) {
        case 1: return v_->flood_risk;
        case 3: return v_->surge_risk;
        case 4: return v_->slide_risk;
        case 5: return v_->rock_risk;
        default: return v_->avalanche_risk;
    }
}

bool Settlement::guarded(int x, int y, int kind) const {
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done) continue;
        const BuildingType& t = types_[b.type];
        if (t.guard != kind) continue;
        const int dx = x < b.x ? b.x - x : x > b.x + b.w - 1 ? x - (b.x + b.w - 1) : 0;
        const int dy = y < b.y ? b.y - y : y > b.y + b.h - 1 ? y - (b.y + b.h - 1) : 0;
        if (std::max(dx, dy) <= t.guard_reach) return true;
    }
    return false;
}

float Settlement::risk_at(int x, int y, int kind) const {
    const GridF& g = risk_grid(kind);
    if (g.size() != static_cast<size_t>(cost_.w) * cost_.h || !g.inside(x, y)) return 0.f;
    const float r = g(x, y);
    if (r <= 0.f) return 0.f;
    return guarded(x, y, guard_kind(kind)) ? r * p_.guard_factor : r;
}

bool Settlement::guard_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || types_[type].guard == 0) return true;
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    for (int kind = 1; kind <= 5; ++kind) {   // M36: flomvoll mot flom og stormflo, skredvoll mot alle skred
        if (guard_kind(kind) != t.guard) continue;
        const GridF& g = risk_grid(kind);
        if (g.size() != static_cast<size_t>(cost_.w) * cost_.h) continue;
        for (int yy = y; yy < y + h; ++yy)
            for (int xx = x; xx < x + w; ++xx)
                if (g.inside(xx, yy) && g(xx, yy) > 0.05f) return true;
    }
    return false;
}

Settlement::Hazard Settlement::hazard_at(int x, int y, int w, int h) const {
    Hazard hz;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            if (!cost_.inside(xx, yy)) continue;
            hz.flood = std::max(hz.flood, risk_at(xx, yy, 1));
            hz.avalanche = std::max(hz.avalanche, risk_at(xx, yy, 2));
            hz.surge = std::max(hz.surge, risk_at(xx, yy, 3));   // M36
            hz.slide = std::max(hz.slide, risk_at(xx, yy, 4));
            hz.rock = std::max(hz.rock, risk_at(xx, yy, 5));
        }
    return hz;
}

void Settlement::hazard_day() {
    const int d = day_of_year();
    if (has_flood_) {
        const bool spring = d >= p_.flood_spring_first && d <= p_.flood_spring_last;
        const bool rain = !spring && season() != Season::Winter && weather_ == Weather::Rain &&
                          wet_streak_ >= p_.flood_rain_streak;
        if (spring || rain) {
            const float chance = spring ? p_.flood_spring_per_day : p_.flood_rain_per_day;
            if (hazard_rng_.uniform() < chance) {
                const float s = p_.flood_min_strength +
                                (1.f - p_.flood_min_strength) * static_cast<float>(hazard_rng_.uniform());
                flood(s, spring);
            }
        }
    }
    if (has_avalanche_ && season() == Season::Winter && weather_ == Weather::Snow &&
        wet_streak_ >= p_.avalanche_streak && hazard_rng_.uniform() < p_.avalanche_per_day)
        avalanche();
    // M36: stormflo i høst- og vinterstormer, jordskred etter lange regnperioder, steinskred i teleløsningen
    const Season se = season();
    if (has_surge_ && (se == Season::Autumn || se == Season::Winter) && weather_ == Weather::Rain &&
        wet_streak_ >= p_.surge_streak && hazard_rng_.uniform() < p_.surge_per_day) {
        const float s = p_.flood_min_strength + (1.f - p_.flood_min_strength) * static_cast<float>(hazard_rng_.uniform());
        flood(s, false, 3);
    }
    if (has_slide_ && se != Season::Winter && weather_ == Weather::Rain && wet_streak_ >= p_.slide_streak &&
        hazard_rng_.uniform() < p_.slide_per_day)
        avalanche(4);
    if (has_rock_ && se == Season::Spring && temperature(0) > 0.f && temperature(-1) <= 0.f &&
        hazard_rng_.uniform() < p_.rock_per_day)
        avalanche(5);
}

void Settlement::flood(float strength, bool spring, int kind) {
    if (risk_grid(kind).size() != static_cast<size_t>(cost_.w) * cost_.h) return;
    const float thr = 1.f - strength;
    auto wet = [&](int x, int y) {   // M19: vernet av flomvoll – faren × guard_factor
        const float r = risk_at(x, y, kind);   // M36: stormflo har sitt eget lag
        return r > 0.f && r >= thr;
    };
    int hit = 0, crop = 0;
    for (size_t id = 0; id < buildings_.size(); ++id) {
        Building& b = buildings_[id];
        if (b.state != BuildingState::Done) continue;
        const BuildingType& t = types_[b.type];
        int n = 0;
        for (int k = 0; k < b.w * b.h; ++k) {
            const int x = b.x + k % b.w, y = b.y + k / b.w;
            if (!b.covers(x, y) || !wet(x, y)) continue;
            ++n;
            // Åker og slåtteng: avlingen på ruta er tapt (som ved frost)
            if (t.field && !(kind != 3 && b.opt(kOptDrain)) && k < static_cast<int>(b.field.size()) &&   // M45: grøftet
                (b.field[k] == FieldTile::Sown || b.field[k] == FieldTile::Ripe)) {
                b.field[k] = FieldTile::Fallow;
                ++crop;
            }
        }
        if (n == 0) continue;
        const float share = static_cast<float>(n) / static_cast<float>(b.area());
        // Hesje: graset under vann er tapt (det noen er på vei for å hente, blir igjen)
        if (t.hay_rack && b.hay > 0) {
            const int free = std::max(0, b.hay - b.hay_reserved_out);
            const int gone = std::min(free, static_cast<int>(std::lround(b.hay * share)));
            b.hay -= gone;
            lost_[gi(Good::Grass)] += gone;
        }
        if (cost_timber(b) <= 0) continue;
        b.condition -= p_.flood_damage * share * (b.foundation ? 0.5f : 1.f);
        ++hit;
        if (b.condition <= 0.f) {
            b.condition = 0.f;
            collapse(static_cast<int>(id));
        } else if (b.condition < p_.repair_at) {
            b.repairing = true;
        }
    }
    // Stokker på bakken under vann skylles bort, utenom dem noen er på vei for å hente
    for (auto it = ground_.begin(); it != ground_.end();) {
        const int tile = it->first;
        if (!wet(tile % cost_.w, tile / cost_.w)) { ++it; continue; }
        const auto r = ground_reserved_.find(tile);
        const int keep = r != ground_reserved_.end() ? std::min(it->second, r->second) : 0;
        lost_[gi(Good::Timber)] += it->second - keep;
        if (keep > 0) {
            it->second = keep;
            ++it;
        } else {
            it = ground_.erase(it);
        }
    }
    events_.push_back({tick_, kind == 3 ? EventKind::StormSurge : spring ? EventKind::SpringFlood : EventKind::RainFlood, hit, crop});
}

void Settlement::avalanche(int kind) {
    if (risk_grid(kind).size() != static_cast<size_t>(cost_.w) * cost_.h) return;
    const float hit_chance = kind == 4 ? p_.slide_hit : kind == 5 ? p_.rock_hit : p_.avalanche_hit;   // M36
    int taken = 0, dead = 0;
    for (size_t id = 0; id < buildings_.size(); ++id) {
        const Building& b = buildings_[id];
        if (b.state != BuildingState::Done || types_[b.type].guard == 2 || types_[b.type].graveyard) continue;   // M19, M23
        const Hazard hz = hazard_at(b.x, b.y, b.w, b.h);
        const float r = kind == 4 ? hz.slide : kind == 5 ? hz.rock : hz.avalanche;
        if (r <= 0.f || hazard_rng_.uniform() >= r * hit_chance) continue;
        collapse(static_cast<int>(id));
        ++taken;
    }
    for (size_t id = 0; id < agents_.size(); ++id) {
        if (founders_.people[id].dead) continue;
        const int x = static_cast<int>(std::floor(agents_[id].x)), y = static_cast<int>(std::floor(agents_[id].y));
        const float r = risk_at(x, y, kind);
        if (r <= 0.f) continue;
        if (hazard_rng_.uniform() >= r * hit_chance) {
            if (look_rng_.uniform() < r * 0.5f) mark(static_cast<int>(id), kMarkScar);   // M58: slapp unna med et arr
            continue;
        }
        kill(static_cast<int>(id), kind == 4 ? DeathCause::Landslide : kind == 5 ? DeathCause::Rockfall : DeathCause::Avalanche);
        ++dead;
    }
    const EventKind ek = kind == 4 ? EventKind::Landslide : kind == 5 ? EventKind::Rockfall : EventKind::Avalanche;
    if (taken > 0 || dead > 0 || kind != 2) events_.push_back({tick_, ek, taken, dead});   // M36: jord- og steinskred meldes alltid
}

}  // namespace sots
