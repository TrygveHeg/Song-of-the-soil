// Forfall og vedlikehold (M11). Ferdige tømmerbygg mister tilstand hver dag, raskt uten grunnmur og sakte med.
// Under repair_at bærer arbeidsfolk tømmer til bygget til det er helt igjen; ved 0 faller det sammen.
#include <algorithm>

#include "sots/settlement.hpp"

namespace sots {

namespace {
float dist2(float ax, float ay, int tile, int w) {
    float dx = tile % w + 0.5f - ax, dy = tile / w + 0.5f - ay;
    return dx * dx + dy * dy;
}
}  // namespace

float Settlement::restore_of(const Building& b) const {
    const int c = cost_timber(b);
    return c > 0 ? 2.f / static_cast<float>(c) : 1.f;
}

void Settlement::decay_day() {
    for (size_t k = 0; k < buildings_.size(); ++k) {
        Building& b = buildings_[k];
        if (b.state != BuildingState::Done || cost_timber(b) <= 0) continue;
        const float life = b.foundation ? p_.life_founded_years : p_.life_bare_years;
        b.condition -= 1.f / (life * 365.f);
        if (b.condition <= 0.f) {
            b.condition = 0.f;
            collapse(static_cast<int>(k));
            continue;
        }
        if (b.condition < p_.repair_at) b.repairing = true;
        if (b.condition < p_.decay_warn) {
            if (!b.decay_warned) events_.push_back({tick_, EventKind::BuildingDecaying, b.id, 0});
            b.decay_warned = true;
        } else {
            b.decay_warned = false;
        }
    }
}

// Nærmeste bygg under vedlikehold som ikke allerede får nok tømmer, og nærmeste lager med tømmer
bool Settlement::job_repair(int id) {
    Agent& a = agents_[id];
    const int s = nearest_store(a.x, a.y, Good::Timber, 0, true);
    if (s < 0) return false;
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || !b.repairing || b.unreachable_until > tick_) continue;
        if (b.condition + static_cast<float>(b.repair_reserved) * restore_of(b) >= 1.f) continue;
        const float d = dist2(a.x, a.y, (b.y + b.h / 2) * cost_.w + b.x + b.w / 2, cost_.w);
        if (best >= 0 && d >= best_d) continue;
        if (access_tile(b, a.x, a.y) < 0) continue;
        best = b.id;
        best_d = d;
    }
    if (best < 0) return false;
    const int tile = store_tile(buildings_[s], a.x, a.y);
    if (tile < 0) return false;
    ++buildings_[s].stock_reserved_out[gi(Good::Timber)];
    ++buildings_[best].repair_reserved;
    a.job = Job{JobKind::Repair, tile, s, best, 0, 0};
    request_path(id, tile);
    return true;
}

}  // namespace sots
