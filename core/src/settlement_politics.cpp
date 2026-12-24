// M40: klasser, kirke og bygdelov (lett utgave). Klassen følger av boligen: eget hus = bonde, innerst eller uten
// hus = husmann. Kirken gir humør til dem som bor nær den. Bygda kan ha én lov om gangen; tinget dag ting_day
// hvert år opphever den om færre enn halvparten av husstandene stemmer for.
#include "sots/settlement.hpp"

#include <algorithm>
#include <utility>

namespace sots {

const char* policy_name(Policy p) {
    switch (p) {
        case Policy::Dugnad: return "dugnad";
        case Policy::PoorRelief: return "poor relief";
        case Policy::ChurchDuty: return "church duty";
        default: return "none";
    }
}

HouseholdClass Settlement::household_class(int household) const {
    if (household < 0) return HouseholdClass::Cottar;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && b.household == household) return HouseholdClass::Farmer;
    return HouseholdClass::Cottar;
}

// Kirke innen church_reach fra husstandens hus (uten hus: fra opphavet). M45: tårn og klokke når lenger og gir 2
int Settlement::church_level(int household) const {
    const int house = house_of(household);
    const float hx = house >= 0 ? buildings_[house].x + buildings_[house].w * 0.5f : static_cast<float>(ox_);
    const float hy = house >= 0 ? buildings_[house].y + buildings_[house].h * 0.5f : static_cast<float>(oy_);
    int level = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || !types_[b.type].church) continue;
        const float r = p_.church_reach * (rank_ >= kRankParish ? p_.parish_reach : 1.f) * upgraded(b, types_[b.type].upgrade_reach);
        const float dx = b.x + b.w * 0.5f - hx, dy = b.y + b.h * 0.5f - hy;
        if (dx * dx + dy * dy <= r * r) level = std::max(level, b.opt(kOptUpgrade) ? 2 : 1);
    }
    return level;
}

bool Settlement::has_church() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].church) return true;
    return false;
}

// Humørdelene fra kirken og loven for en person (legges til i mood_parts)
void Settlement::politics_mood(int id, std::vector<MoodPart>& out) const {
    const int h = founders_.people[id].household;
    const bool church = has_church();
    if (church) {
        if (const int lv = church_level(h); lv > 0)
            out.push_back({MoodReason::Church, (has_policy(Policy::ChurchDuty) ? p_.mood_church_duty : p_.mood_church) +
                                                   (lv == 2 ? p_.mood_tower : 0)});
        else if (has_policy(Policy::ChurchDuty))
            out.push_back({MoodReason::Church, p_.mood_far_church});
    }
    int pol = 0;
    for (Policy p : {policy_, policy2_}) pol += policy_mood(household_class(h), p);
    if (pol != 0) out.push_back({MoodReason::Policy, pol});
}

int Settlement::policy_mood(HouseholdClass c, Policy p) const {
    switch (p) {
        case Policy::Dugnad: return p_.mood_dugnad;
        case Policy::PoorRelief: return c == HouseholdClass::Cottar ? p_.mood_relief_cottar : p_.mood_relief_farmer;
        default: return 0;
    }
}

// Husstanden stemmer for loven om den tjener på den, eller om den er fornøyd
bool Settlement::votes_for(int household, Policy p) const {
    if (p == Policy::None) return true;
    const int mood = household_mood(household);
    if (mood < 0) return false;
    int gain = policy_mood(household_class(household), p);
    if (p == Policy::ChurchDuty && has_church())
        gain += near_church(household) ? p_.mood_church_duty - p_.mood_church : p_.mood_far_church;
    return gain > 0 || mood >= p_.ting_content;
}

// Andel av husstandene (med noen i live) som ville stemt for loven nå (0–100)
int Settlement::policy_support(Policy p) const {
    int yes = 0, n = 0;
    for (size_t h = 0; h < founders_.households.size(); ++h) {
        if (household_mood(static_cast<int>(h)) < 0) continue;
        ++n;
        yes += votes_for(static_cast<int>(h), p) ? 1 : 0;
    }
    const int base = n > 0 ? yes * 100 / n : 0;
    return n > 0 && has_done(&BuildingType::thing_hall) ? std::min(100, base + p_.thing_hall_support) : base;   // M45
}

void Settlement::ting_day() {
    if (day_of_year() != p_.ting_day) return;
    if (!has_done(&BuildingType::thing_hall)) policy2_ = Policy::None;   // M76: to lover krever tingstue
    for (Policy p : {policy_, policy2_}) {
        if (p == Policy::None) continue;
        const int support = policy_support(p);
        if (support * 2 < 100) {
            events_.push_back({tick_, EventKind::PolicyRepealed, static_cast<int>(p), support});
            if (policy_ == p) policy_ = std::exchange(policy2_, Policy::None);
            else policy2_ = Policy::None;
        } else
            events_.push_back({tick_, EventKind::TingHeld, static_cast<int>(p), support});
    }
}

void Settlement::command_set_policy(int policy) {
    commands_.push_back({CommandKind::SetPolicy, policy, 0, 0});
}

// Uten tingstue erstatter den nye loven den gamle. Med tingstue kan to gjelde (M76): velges en lov som gjelder, slås den av,
// og en tredje tar plassen til den eldste
void Settlement::set_policy(int policy) {
    if (policy < 0 || policy > static_cast<int>(Policy::ChurchDuty)) return;
    const Policy p = static_cast<Policy>(policy);
    if (p == Policy::None) { policy_ = policy2_ = Policy::None; return; }
    const bool hall = has_done(&BuildingType::thing_hall);
    if (has_policy(p)) {
        if (!hall) return;
        if (policy_ == p) policy_ = policy2_;
        policy2_ = Policy::None;
        return;
    }
    if (!hall || policy_ == Policy::None) {
        policy_ = p;
        policy2_ = Policy::None;
    } else {
        if (policy2_ != Policy::None) policy_ = policy2_;
        policy2_ = p;
    }
    events_.push_back({tick_, EventKind::PolicySet, policy, 0});
}

}  // namespace sots
