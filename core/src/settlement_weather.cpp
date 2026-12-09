// Vær (M10): én trekning per dag fra en Markov-kjede med to tilstander (tørt/vått) og egen generator,
// og varsel for de neste dagene fra samme kjede.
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

}  // namespace sots
