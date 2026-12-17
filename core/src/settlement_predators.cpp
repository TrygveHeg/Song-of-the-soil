// M52: rovdyr. Ulv og bjørn har et trykk per dal (0..1), regnet fra dalen ved start uten tilfeldighet. Angrep trekkes én
// gang per dag fra predator_rng_ (egen sekvens): om sommeren for setrer og fjøs med dyr på beite, om vinteren (bare ulv)
// for fjøs uten folk i nærheten. Budeie, gjeterhund og ulvegrav verner; jegerne senker trykket, som vokser tilbake.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

namespace {
float clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
}  // namespace

// Utgangstrykket fra dalen: skog og vilt gir ulv (mest i Flatbygdene, nær riksgrensen), skog og fjell gir bjørn (mest i nord)
void Settlement::predator_base_from_valley() {
    double forest = 0, game = 0, height = 0;
    int n = 0;
    const Valley& v = *v_;
    for (int y = 0; y < v.h; y += 4)
        for (int x = 0; x < v.w; x += 4) {
            const size_t i = static_cast<size_t>(y) * v.w + x;
            if (v.ocean.d.size() > i && (v.ocean.d[i] || v.lake.d[i])) continue;
            forest += v.tree_density.d.size() > i ? v.tree_density.d[i] : 0.f;
            game += (v.elk.d.size() > i ? v.elk.d[i] : 0.f) + (v.reindeer.d.size() > i ? v.reindeer.d[i] : 0.f);
            height += v.height_m.d.size() > i ? v.height_m.d[i] : 0.f;
            ++n;
        }
    if (n == 0) { wolf_base_ = bear_base_ = 0; wolf_pressure_ = bear_pressure_ = 0; return; }
    const float f = static_cast<float>(forest / n), g = static_cast<float>(game / n), h = static_cast<float>(height / n);
    float rw = 0.5f, rb = 0.5f;
    switch (v.region) {
        case kFjordlandet: rw = 0.35f; rb = 0.5f; break;
        case kFlatbygdene: rw = 0.9f; rb = 0.6f; break;
        case kNordkysten: rw = 0.6f; rb = 0.9f; break;
        default: break;
    }
    wolf_base_ = clamp01(rw * (0.3f + 0.7f * f) * (0.5f + g));
    bear_base_ = clamp01(rb * (0.3f + 0.7f * f) * (0.6f + 0.4f * std::min(1.f, h / 800.f)));
    wolf_pressure_ = wolf_base_;
    bear_pressure_ = bear_base_;
}

// Dyr på beite om sommeren: setrer med kyr, sauefjøs og geitefjøs med dyr, fjøs med kyr som beiter hjemme
bool Settlement::pastured(const Building& b) const {
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || t.cows_capacity <= 0 || b.cows <= 0) return false;
    return t.seter || t.animal == Animal::Sheep || t.animal == Animal::Goat || t.animal == Animal::Cow;
}

// Vernet for et bygg uten hunder (budeie, folk i nærheten og ulvegrav); hundene fordeles i predator_day
float Settlement::predator_guard(const Building& b) const {
    const BuildingType& t = types_[b.type];
    float g = 0;
    if (t.seter && !b.workers.empty()) g += p_.guard_milkmaid;
    if (!t.seter && people_near(b, p_.wolf_winter_reach)) g += p_.guard_home;   // dyr som beiter hjemme, har folk rundt seg
    const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f, r2 = static_cast<float>(p_.wolf_trap_reach) * p_.wolf_trap_reach;
    for (const Building& o : buildings_) {
        if (o.state != BuildingState::Done || !types_[o.type].wolf_trap) continue;
        const float dx = o.x + o.w * 0.5f - cx, dy = o.y + o.h * 0.5f - cy;
        if (dx * dx + dy * dy <= r2) { g += p_.guard_trap; break; }
    }
    return g;
}

float Settlement::predator_protection(int building) const {
    const Building& b = buildings_[building];
    if (!pastured(b)) return 0;
    float g = predator_guard(b);
    int dogs = static_cast<int>(std::min<int64_t>(stock_in_stores(Good::Dog), 1 << 20));
    for (const Building& o : buildings_) {
        if (dogs <= 0) break;
        if (!pastured(o)) continue;
        --dogs;
        if (o.id == building) { g += p_.guard_dog; break; }
    }
    return std::min(g, p_.guard_max);
}

bool Settlement::people_near(const Building& b, int reach) const {
    const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f, r2 = static_cast<float>(reach) * reach;
    for (size_t i = 0; i < agents_.size(); ++i) {
        if (founders_.people[i].dead || away(static_cast<int>(i))) continue;
        const float dx = agents_[i].x - cx, dy = agents_[i].y - cy;
        if (dx * dx + dy * dy <= r2) return true;
    }
    return false;
}

// Rovdyret tar dyr fra bygget; gir antallet (dyretallet går aldri under 0)
int Settlement::predator_take(Building& b, bool bear) {
    const BuildingType& t = types_[b.type];
    const bool small = t.animal == Animal::Sheep || t.animal == Animal::Goat;
    int n = 0;
    if (bear) n = small ? 1 + static_cast<int>(predator_rng_.uniform() * 2.f) : 1;
    else n = small ? 1 + static_cast<int>(predator_rng_.uniform() * 3.f) : 1;
    n = std::min(n, b.cows);
    if (n <= 0) return 0;
    b.cows -= n;
    predator_taken_year_ += n;
    events_.push_back({tick_, EventKind::PredatorAttack, static_cast<int>(t.animal) * 2 + (bear ? 1 : 0), n});
    return n;
}

void Settlement::predator_day() {
    const int d = day_of_year();
    if (d == 0) predator_taken_year_ = 0;
    if (!p_.predators) return;
    // Trykket vokser tilbake mot det dalen gir
    auto regrow = [&](float& pr, float base) {
        if (pr < base) pr = std::min(base, pr + p_.predator_regrow);
        else if (pr > base) pr = std::max(base, pr - p_.predator_regrow);
    };
    regrow(wolf_pressure_, wolf_base_);
    regrow(bear_pressure_, bear_base_);
    // Jegerne: hver jegerdag senker trykket, og av og til felles et rovdyr
    int hunters = 0;
    int hut = -1;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].hunt && !b.workers.empty()) {
            hunters += static_cast<int>(b.workers.size());
            if (hut < 0) hut = b.id;
        }
    if (hunters > 0) {
        wolf_pressure_ = std::max(0.f, wolf_pressure_ - p_.hunt_predator * hunters);
        bear_pressure_ = std::max(0.f, bear_pressure_ - p_.hunt_predator * hunters);
        const float ub = predator_rng_.uniform(), uw = predator_rng_.uniform();
        const Building& h = buildings_[hut];
        const float hx = h.x + h.w * 0.5f, hy = h.y + h.h * 0.5f;
        if (ub < bear_pressure_ * p_.predator_kill_chance * hunters) {
            bear_pressure_ = std::max(0.f, bear_pressure_ - p_.predator_kill_drop);
            store_direct(Good::Hide, p_.bear_hides, hx, hy);
            store_direct(Good::Meat, p_.bear_meat, hx, hy);
            events_.push_back({tick_, EventKind::PredatorKilled, 1, 0});
        }
        if (uw < wolf_pressure_ * p_.predator_kill_chance * hunters) {
            wolf_pressure_ = std::max(0.f, wolf_pressure_ - p_.predator_kill_drop);
            store_direct(Good::Hide, p_.wolf_hides, hx, hy);
            events_.push_back({tick_, EventKind::PredatorKilled, 0, 0});
        }
    }
    // Angrep
    const bool summer = d >= p_.buforing_day && d < p_.heimforing_day;
    const bool winter = season() == Season::Winter;
    if (!summer && !winter) return;
    int dogs = static_cast<int>(std::min<int64_t>(stock_in_stores(Good::Dog), 1 << 20));
    for (Building& b : buildings_) {
        if (!pastured(b)) continue;
        const BuildingType& t = types_[b.type];
        float guard = predator_guard(b);
        if (dogs > 0) { --dogs; guard += p_.guard_dog; }
        guard = std::min(guard, p_.guard_max);
        if (summer) {
            const float uw = predator_rng_.uniform(), ub = predator_rng_.uniform();
            const bool small = t.animal == Animal::Sheep || t.animal == Animal::Goat;
            if (small && uw < wolf_pressure_ * p_.predator_summer * (1.f - guard)) predator_take(b, false);
            if (ub < bear_pressure_ * p_.predator_summer * (1.f - guard)) predator_take(b, true);
        } else if (!t.seter && !people_near(b, p_.wolf_winter_reach)) {
            const float uw = predator_rng_.uniform();
            if (uw < wolf_pressure_ * p_.predator_winter * (1.f - guard)) predator_take(b, false);
        }
    }
}

}  // namespace sots
