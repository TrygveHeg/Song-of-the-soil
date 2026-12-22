// Uår (M18): hvert år er godt, vanlig eller et uår. Karakteren trekkes dag 0 fra en egen generator (det første
// året er alltid vanlig) og endrer såstart, frostdag og avling for åker og slåtteng.
#include "sots/settlement.hpp"

namespace sots {

void Settlement::year_day() {
    if (tick_ < kTicksPerYear) {   // første året (M46: scenariet kan bestemme det)
        year_kind_ = p_.forced_first_year >= 0 ? static_cast<YearKind>(p_.forced_first_year) : YearKind::Normal;
    } else {
        const double u = year_rng_.uniform();
        year_kind_ = u < p_.good_year_chance ? YearKind::Good
                   : u < p_.good_year_chance + p_.bad_year_chance ? YearKind::Bad
                                                                   : YearKind::Normal;
    }
    if (famine_left_ > 0) {   // M59: årene uten sommer
        year_kind_ = YearKind::Bad;
        --famine_left_;
    }
    if (year_kind_ != YearKind::Normal)
        events_.push_back({tick_, EventKind::YearOmen, static_cast<int>(year_kind_), 0});
}

int Settlement::sow_start_day() const {
    return p_.field_start_day + (year_kind_ == YearKind::Bad ? p_.bad_spring_delay : 0);
}

int Settlement::frost_day_of(const Building& b) const {
    const int shift = year_kind_ == YearKind::Bad ? p_.bad_frost_shift
                    : year_kind_ == YearKind::Good ? p_.good_frost_shift
                                                   : 0;
    return b.frost_day + shift;
}

float Settlement::year_yield() const {
    const float y = year_kind_ == YearKind::Bad ? p_.bad_yield : year_kind_ == YearKind::Good ? p_.good_yield : 1.f;
    return famine_now() ? y * p_.famine_yield : y;   // M59
}

}  // namespace sots
