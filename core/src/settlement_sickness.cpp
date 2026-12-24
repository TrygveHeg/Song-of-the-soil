// M51: sykdom og farsott. Smitte trekkes én gang per dag fra sick_rng_ (egen sekvens), så sykdommen
// endrer ingen annen tilfeldighet direkte. Den syke arbeider ikke og kommer seg ikke; helsen synker med alvoret.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

namespace {
float centre_dist2(const Building& b, float x, float y) {
    const float dx = b.x + b.w * 0.5f - x, dy = b.y + b.h * 0.5f - y;
    return dx * dx + dy * dy;
}
}  // namespace

int Settlement::sick_count() const {
    int n = 0;
    for (size_t i = 0; i < sick_.size(); ++i) n += !founders_.people[i].dead && sick_[i].kind != kSickNone;
    return n;
}

int Settlement::sick_deaths_year() const {
    const int64_t from = tick_ / kTicksPerYear * kTicksPerYear;
    int n = 0;
    for (const Person& p : founders_.people)
        n += p.dead && p.death_cause == DeathCause::Sickness && p.death_tick >= from;
    return n;
}

bool Settlement::healer_near(int person) const {
    const int h = house_of(founders_.people[person].household);
    float x = static_cast<float>(ox_), y = static_cast<float>(oy_);
    if (h >= 0) { x = buildings_[h].x + buildings_[h].w * 0.5f; y = buildings_[h].y + buildings_[h].h * 0.5f; }
    const float r2 = static_cast<float>(p_.healer_reach) * p_.healer_reach;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].healer && centre_dist2(b, x, y) <= r2) return true;
    return false;
}

// Dagens smittesjanse for en frisk person (uten farsott og immunitet)
float Settlement::infection_chance(int id) const {
    const Person& pr = founders_.people[id];
    const bool winter = season() == Season::Winter;
    float p = winter ? p_.sick_base_winter : p_.sick_base;
    const int hb = house_of(pr.household);
    float hx = static_cast<float>(ox_), hy = static_cast<float>(oy_);
    if (hb < 0) {
        p *= p_.sick_homeless;
    } else {
        const Building& b = buildings_[hb];
        hx = b.x + b.w * 0.5f; hy = b.y + b.h * 0.5f;
        int living = 0;
        for (const Household& h : founders_.households)
            if (house_of(h.id) == hb) living += living_members(h.id);
        const int beds = std::max(1, beds_of(b));
        const float ratio = static_cast<float>(living) / beds;
        if (ratio > 1.f) p *= 1.f + p_.sick_crowd * (ratio - 1.f);
    }
    if (needs_[id].warmth < 0.5f) p *= p_.sick_cold;
    float extra = 0;
    for (int m : founders_.households[pr.household].members)
        if (m != id && !founders_.people[m].dead && sick(m)) extra += p_.sick_household;
    const float cr2 = static_cast<float>(p_.sick_corpse_reach) * p_.sick_corpse_reach;
    for (const Corpse& c : corpses_) {
        if (c.state != CorpseState::Lying && c.state != CorpseState::Carried) continue;
        const float dx = c.x - hx, dy = c.y - hy;
        if (dx * dx + dy * dy <= cr2) extra += p_.sick_corpse;
    }
    p += extra;
    if (has_trait(id, t_healthy_)) p *= p_.sick_healthy;
    if (has_trait(id, t_sickly_)) p *= p_.sick_sickly;
    const int age = life_age(id);
    if (age < 5 || age > 60) p *= p_.sick_age;
    return std::min(p, 1.f);
}

void Settlement::debug_make_sick(int person, int kind, float days, float severity) {
    Sickness& k = sick_[person];
    k.kind = static_cast<uint8_t>(std::clamp(kind, 0, kSickKinds - 1));
    k.progress = 0; k.length = days; k.severity = severity;
}

void Settlement::maybe_epidemic() {
    if (!p_.sickness || epidemic_active() || case_on(kCaseEpidemic, kCaseA)) return;   // M76: ingen smitte utenfra
    const int year = static_cast<int>(tick_ / kTicksPerYear);
    if (year - last_epidemic_year_ < p_.epidemic_min_years || alive_count() < p_.epidemic_min_people) return;
    if (sick_rng_.uniform() >= p_.epidemic_chance * (case_on(kCaseEpidemic, kCaseB) ? p_.case_epidemic_risk : 1.f)) return;
    epidemic_until_ = tick_ + static_cast<int64_t>(p_.epidemic_days) * ticks_per_day();
    last_epidemic_year_ = year;
    epidemic_deaths_ = 0;
    events_.push_back({tick_, EventKind::EpidemicStarted, p_.epidemic_days, 0});
}

void Settlement::sickness_day() {
    const bool doctor = (town_services() & kServiceDoctor) != 0;   // M62
    if (sick_.size() < founders_.people.size()) sick_.resize(founders_.people.size());
    if (epidemic_until_ >= 0 && tick_ >= epidemic_until_) {
        events_.push_back({tick_, EventKind::EpidemicEnded, epidemic_deaths_, 0});
        epidemic_until_ = -1;
    }
    if (!p_.sickness) return;
    const int today = static_cast<int>(tick_ / ticks_per_day());
    const Season se = season();
    const bool epidemic = epidemic_active();
    // Forløpet for dem som er syke
    for (size_t i = 0; i < sick_.size(); ++i) {
        const int id = static_cast<int>(i);
        Sickness& k = sick_[i];
        if (k.kind == kSickNone || founders_.people[i].dead || away(id)) continue;
        const bool healer = healer_near(id);
        float loss = k.severity * p_.sick_health * (healer ? p_.healer_severity : 1.f) *
                     (doctor ? p_.town_doctor : 1.f);   // M62: distriktslegen
        if (k.kind == kSickPneumonia) loss *= p_.sick_pneumonia;
        if (k.kind == kSickEpidemic) loss *= p_.sick_epidemic * (plague_now() ? p_.plague_severity : 1.f);   // M59
        if (k.kind == kSickDysentery) loss *= p_.sick_dysentery;
        if (has_trait(id, t_sickly_)) loss *= p_.sickly_factor;
        Needs& n = needs_[i];
        n.health -= loss;
        if (n.health <= 0.f) {
            n.health = 0.f;
            const uint8_t kind = k.kind;
            k.kind = kSickNone;
            if (kind == kSickEpidemic) ++epidemic_deaths_;
            kill(id, DeathCause::Sickness);
            continue;
        }
        k.progress += healer ? p_.healer_speed : 1.f;
        if (k.progress >= k.length) {
            k.immune_until[k.kind] = today + p_.sick_immune_days;
            if (k.kind == kSickEpidemic && k.severity >= 0.35f) mark(id, kMarkPox);   // M58: kopparr etter et tydelig tilfelle
            k.kind = kSickNone;
            k.progress = k.length = k.severity = 0;
        }
    }
    // Ny smitte: ett trekk per frisk person, tre til når smitten slår til
    for (size_t i = 0; i < sick_.size(); ++i) {
        const int id = static_cast<int>(i);
        Sickness& k = sick_[i];
        if (k.kind != kSickNone || founders_.people[i].dead || away(id)) continue;
        float p = infection_chance(id);
        if (epidemic) p = std::min(1.f, p * p_.epidemic_factor * (plague_now() ? p_.plague_spread : 1.f));
        if (sick_rng_.uniform() >= p) continue;
        const float pick = sick_rng_.uniform();
        uint8_t kind = kSickCold;
        if (epidemic) {
            kind = kSickEpidemic;
        } else if (se == Season::Summer) {
            const int hb = house_of(founders_.people[i].household);
            bool well = false;
            if (hb >= 0) {
                const Building& h = buildings_[hb];
                const float hx = h.x + h.w * 0.5f, hy = h.y + h.h * 0.5f, r2 = static_cast<float>(p_.well_reach) * p_.well_reach;
                for (const Building& b : buildings_)
                    if (b.state == BuildingState::Done && types_[b.type].well && centre_dist2(b, hx, hy) <= r2) { well = true; break; }
            }
            kind = !well && pick < 0.5f ? kSickDysentery : pick < 0.9f ? kSickCold : kSickPneumonia;
        } else {
            kind = pick < (se == Season::Winter ? 0.75f : 0.85f) ? kSickCold : kSickPneumonia;
        }
        const float len = sick_rng_.uniform(), sev = sick_rng_.uniform();
        if (k.immune_until[kind] > today) continue;
        k.kind = kind;
        k.progress = 0;
        k.length = p_.sick_min_days + len * (p_.sick_max_days - p_.sick_min_days);
        k.severity = 0.2f + 0.8f * sev * sev;   // de fleste tilfellene er milde
    }
}

}  // namespace sots
