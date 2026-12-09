// Behov og årstider (M5): kalender og kulde.
#include "sots/settlement.hpp"

namespace sots {

int Settlement::day_of_year() const { return static_cast<int>(tick_ % kTicksPerYear * 365 / kTicksPerYear); }

Season Settlement::season() const {
    int d = day_of_year();
    return d < 60 ? Season::Spring : d < 150 ? Season::Summer : d < 210 ? Season::Autumn : Season::Winter;
}

float Settlement::cold() const {
    int d = day_of_year();
    if (d >= 210) return base_cold_;
    if (d >= 180) return base_cold_ * 0.5f;
    return 0.f;
}

}  // namespace sots
