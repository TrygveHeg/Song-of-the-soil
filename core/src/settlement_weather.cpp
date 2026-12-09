// Vær og høyonn (M10): én trekning per dag fra en Markov-kjede med to tilstander (tørt/vått) og egen
// generator, varsel for de neste dagene fra samme kjede, og hesjene: henging av slått gras.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
float base_chance(const SettlementParams& p, float wetness) {
    return std::clamp(p.rain_base + p.rain_per_precip * wetness, 0.f, 1.f);
}
}  // namespace

void Settlement::weather_day() {
    const float p = base_chance(p_, wetness_), r = p_.rain_persist;
    const float chance = wet() ? p + r * (1 - p) : p * (1 - r);
    const bool w = weather_rng_.uniform() < chance;
    weather_ = !w ? Weather::Dry : season() == Season::Winter ? Weather::Snow : Weather::Rain;
    if (w) {
        ++wet_streak_;
        dry_streak_ = 0;
    } else {
        ++dry_streak_;
        wet_streak_ = 0;
    }
}

// P(vått om k dager) = p + (i dag − p) × r^k, der «i dag» er 1 når det er vått og 0 når det er tørt
float Settlement::rain_chance(int days_ahead) const {
    const float p = base_chance(p_, wetness_), r = p_.rain_persist;
    return p + ((wet() ? 1.f : 0.f) - p) * std::pow(r, static_cast<float>(std::max(1, days_ahead)));
}

// ---- Hesjer --------------------------------------------------------------------------
int Settlement::rack_for(float mx, float my, int n) const {
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.hay_rack || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.hay + b.hay_reserved_in + n > t.hay_capacity) continue;
        if (b.hay > 0 && b.dryness >= p_.dry_mix_max) continue;   // vått gras blandes ikke inn i nesten tørt
        float dx = b.x + t.w * 0.5f - mx, dy = b.y + t.h * 0.5f - my, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    return best;
}

bool Settlement::start_hang(int id, Building& m) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[m.type];
    const int avail = m.grain_stack - m.stack_reserved;
    if (avail <= 0) return false;
    const int r = rack_for(m.x + t.w * 0.5f, m.y + t.h * 0.5f, 1);   // nærmest slåttenga: én hesje fylles først
    if (r < 0) return false;
    Building& rack = buildings_[r];
    const int space = types_[rack.type].hay_capacity - rack.hay - rack.hay_reserved_in;
    const int n = std::min({goods_[gi(Good::Grass)].carry, avail, space});
    const int tile = store_tile(m, a.x, a.y);
    if (n <= 0 || tile < 0 || access_tile(rack, a.x, a.y) < 0) return false;
    m.stack_reserved += n;
    rack.hay_reserved_in += n;
    a.job = Job{JobKind::HangHay, tile, m.id, r, 0, 0, n, Good::Grass};
    request_path(id, tile);
    return true;
}

bool Settlement::job_hang(int id, Building& m) {
    if (m.state != BuildingState::Done || m.unreachable_until > tick_) return false;
    return start_hang(id, m);
}

bool Settlement::deliver_grass(int id) {
    Agent& a = agents_[id];
    if (season() != Season::Winter) {
        // 1. Nærmeste hesje med plass til alt hun bærer
        const int r = rack_for(a.x, a.y, a.carry);
        const int tile = r >= 0 ? access_tile(buildings_[r], a.x, a.y) : -1;
        if (tile >= 0) {
            buildings_[r].hay_reserved_in += a.carry;
            a.job = Job{JobKind::HangHay, tile, -1, r, 0, 1, a.carry, Good::Grass};
            request_path(id, tile);
            return true;
        }
        // 2. Nærmeste slåttengstakk
        int best = -1;
        float best_d = 0;
        for (const Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (!t.meadow || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
            float dx = b.x + t.w * 0.5f - a.x, dy = b.y + t.h * 0.5f - a.y, d = dx * dx + dy * dy;
            if (best < 0 || d < best_d) { best = b.id; best_d = d; }
        }
        const int mt = best >= 0 ? store_tile(buildings_[best], a.x, a.y) : -1;
        if (mt >= 0) {
            a.job = Job{JobKind::HangHay, mt, -1, best, 0, 1, a.carry, Good::Grass};
            request_path(id, mt);
            return true;
        }
    }
    // 3. Ingen steder å henge det, eller vinter: graset er tapt
    lost_[gi(Good::Grass)] += a.carry;
    a.carry = 0;
    return false;
}

void Settlement::debug_set_rack(int building, int grass, float dryness) {
    Building& b = buildings_[building];
    produced_[gi(Good::Grass)] += grass - b.hay;
    b.hay = grass;
    b.dryness = dryness;
}

void Settlement::debug_carry(int person, Good g, int n) {
    Agent& a = agents_[person];
    a.carry = n;
    a.carry_good = g;
    produced_[gi(g)] += n;
}

}  // namespace sots
