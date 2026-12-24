// M55: høytider – jul, sankthans og slåttegilde. Fridager med bare det nødvendige arbeidet, humør, juleøl og fattig jul.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

double Settlement::food_days_now() const {
    double food = 0;
    for (Good g : kFoodGoods) food += static_cast<double>(goods_in_world(g));
    const double per_day = grain_per_day();
    return per_day > 0 ? food / per_day : 1e9;
}

int Settlement::adults_count() const {
    int n = 0;
    for (const Person& p : founders_.people)
        if (!p.dead && life_age(p.id) >= p_.work_age_min) ++n;
    return n;
}

int Settlement::households_living() const {
    int n = 0;
    for (const Household& h : founders_.households)
        if (living_members(h.id) > 0) ++n;
    return n;
}

// All slått er i hus: minst én ferdig slåtteng, ingen ruter som vokser eller står modne, ikke noe gras på enga,
// og hesjene er tømt
bool Settlement::haymaking_done() const {
    bool any = false;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done) continue;
        const BuildingType& t = types_[b.type];
        if (t.meadow) {
            any = true;
            if (b.grain_stack > 0) return false;
            for (FieldTile f : b.field)
                if (f == FieldTile::Sown || f == FieldTile::Ripe) return false;
        } else if (t.hay_rack && b.hay > 0) {
            return false;
        }
    }
    return any;
}

void Settlement::start_holiday(int kind) {
    holiday_today_ = static_cast<uint8_t>(kind + 1);
    events_.push_back({tick_, EventKind::HolidayStarted, kind, 0});
}

void Settlement::holiday_day() {
    const int d = day_of_year();
    const int year = static_cast<int>(tick_ / kTicksPerYear);
    const bool was = holiday_today_ != 0;
    holiday_today_ = 0;
    // Humøret fra forrige høytid: holdes en stund, så synker det 1 per dag mot 0
    if (holiday_mood_hold_ > 0) --holiday_mood_hold_;
    else if (holiday_mood_ > 0) --holiday_mood_;
    else if (holiday_mood_ < 0) ++holiday_mood_;
    (void)was;

    // Jul: juleølet brygges dag 255 (2 korn per voksen); julen er dag 262–268
    if (holidays_on_ & kHolidayYule) {
        if (d == p_.yule_ale_day) {
            const int want = p_.yule_ale_grain * adults_count();
            const int got = take_from_stores(Good::Grain, want);
            yule_ale_ = got >= want;
            if (!yule_ale_ && got > 0) store_direct(Good::Grain, got, static_cast<float>(ox_), static_cast<float>(oy_));   // ikke nok: kornet tilbake
        }
        if (d >= p_.yule_first && d <= p_.yule_last) {
            if (d == p_.yule_first) {
                yule_poor_ = !yule_ale_ || food_days_now() < p_.yule_food_days;
                if (yule_poor_) {
                    events_.push_back({tick_, EventKind::PoorHoliday, kHolidayKindYule, 0});
                    holiday_mood_ = -p_.mood_poor_yule;
                    holiday_mood_hold_ = p_.poor_yule_days;
                }
            }
            if (!yule_poor_) {
                if (d == p_.yule_first) { start_holiday(kHolidayKindYule); bonds_yule(); }
                else holiday_today_ = 1 + kHolidayKindYule;
                holiday_mood_ = p_.mood_yule;
                holiday_mood_hold_ = 0;
            }
        }
        if (d == p_.yule_last + 1) yule_ale_ = false;
    }
    // Sankthans: én dag fri med bål ved vannet
    if ((holidays_on_ & kHolidayMidsummer) && d == p_.midsummer_day) {
        start_holiday(kHolidayKindMidsummer);
        holiday_mood_ = std::max(holiday_mood_, p_.mood_midsummer);
        holiday_mood_hold_ = 0;
    }
    // Slåttegilde: første tørre dag etter at all slått er i hus (tidligst dag 130), 1 ost eller kjøtt per husstand
    if ((holidays_on_ & kHolidayHayFeast) && feast_year_ != year && d >= p_.hay_feast_first && d < p_.hay_feast_last &&
        weather_ == Weather::Dry && haymaking_done()) {
        feast_year_ = year;
        const int want = households_living();
        int got = take_from_stores(Good::Cheese, want);
        if (got < want) got += take_from_stores(Good::Meat, want - got);
        if (got >= want) {
            start_holiday(kHolidayKindHayFeast);
            holiday_mood_ = std::max(holiday_mood_, p_.mood_hay_feast);
            holiday_mood_hold_ = 0;
        } else if (got > 0) {
            store_direct(Good::Cheese, got, static_cast<float>(ox_), static_cast<float>(oy_));   // for lite til gildet: maten tilbake (som ost)
        }
    }
}

// Fridag: bare mat (behovene går før), ved, dyrestell, brann og gravferd
bool Settlement::holiday_job(int id) {
    if (workplace_[id] >= 0) {
        Building& wp = buildings_[workplace_[id]];
        const BuildingType& t = types_[wp.type];
        if (t.cows_capacity > 0 && job_barn(id, wp)) return true;
        if (t.firewood_per_timber > 0 && job_chopper(id, wp)) return true;
    }
    return try_work(id, WorkKind::Bury) || try_work(id, WorkKind::Firewood);
}

// Bålet ved sankthans: nærmeste landrute ved vann fra opphavet (innen 40 ruter), ellers opphavet
std::pair<int, int> Settlement::bonfire_spot() const {
    const Valley& v = *v_;
    auto wet = [&](int x, int y) {
        const size_t i = static_cast<size_t>(y) * v.w + x;
        return v.ocean[i] || v.lake[i] || v.river[i];
    };
    for (int r = 0; r <= 40; ++r)
        for (int y = oy_ - r; y <= oy_ + r; ++y)
            for (int x = ox_ - r; x <= ox_ + r; ++x) {
                if (std::max(std::abs(x - ox_), std::abs(y - oy_)) != r) continue;
                if (x < 1 || y < 1 || x >= v.w - 1 || y >= v.h - 1) continue;
                if (wet(x, y) || occupied_[static_cast<size_t>(y) * v.w + x] >= 0) continue;
                if (wet(x + 1, y) || wet(x - 1, y) || wet(x, y + 1) || wet(x, y - 1)) return {x, y};
            }
    return {ox_, oy_};
}

}  // namespace sots
