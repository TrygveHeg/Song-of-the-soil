// Åker (M5): plassering etter vekstsesong, såing, modning, høsting, frost og korn fra stakken.
// Rutene i en åker gås gjennom i fast rekkefølge (rad for rad), så forløpet er deterministisk.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
float dist2(float ax, float ay, int tile, int w) {
    float dx = tile % w + 0.5f - ax, dy = tile / w + 0.5f - ay;
    return dx * dx + dy * dy;
}

float mean_grow_days(const Valley& v, const BuildingType& t, int x, int y) {
    double sum = 0;
    for (int yy = y; yy < y + t.h; ++yy)
        for (int xx = x; xx < x + t.w; ++xx) sum += v.grow_days(xx, yy);
    return static_cast<float>(sum / (t.w * t.h));
}
}  // namespace

bool Settlement::field_ok(int type, int x, int y) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return false;
    const BuildingType& t = types_[type];
    if (!t.field) return true;
    if (x < 0 || y < 0 || x + t.w > v_->w || y + t.h > v_->h) return false;
    return mean_grow_days(*v_, t, x, y) >= t.crop_days + p_.field_margin_days;
}

int Settlement::field_frost_day(int type, int x, int y) const {
    const BuildingType& t = types_[type];
    float gd = std::min(mean_grow_days(*v_, t, x, y), static_cast<float>(p_.field_max_grow));
    return p_.field_start_day + static_cast<int>(gd);
}

bool Settlement::sow_allowed(const Building& b) const {
    const int d = day_of_year();
    return d >= p_.field_start_day && d + types_[b.type].crop_days < b.frost_day;
}

void Settlement::field_day_tick() {
    const int d = day_of_year();
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.field || b.state != BuildingState::Done) continue;
        if (d >= b.frost_day) {
            // Frosten tar alt som står; den som sår eller høster en rute, får ingenting når hun er ferdig
            int lost = 0;
            for (FieldTile& f : b.field)
                if (f != FieldTile::Fallow) {
                    f = FieldTile::Fallow;
                    ++lost;
                }
            if (lost > 0) events_.push_back({tick_, EventKind::FrostLoss, b.id, lost});
            continue;
        }
        for (size_t k = 0; k < b.field.size(); ++k)
            if (b.field[k] == FieldTile::Sown && d >= b.sow_day[k] + t.crop_days) b.field[k] = FieldTile::Ripe;
    }
}

bool Settlement::job_farmer(int id, Building& b) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done) return false;
    // 1. Høste nærmeste modne rute (om stakken har plass), 2. så nærmeste brakkrute (om det rekker å modnes)
    for (int pass = 0; pass < 2; ++pass) {
        const FieldTile want = pass == 0 ? FieldTile::Ripe : FieldTile::Fallow;
        if (pass == 0 && b.grain_stack >= t.stack_capacity) continue;
        if (pass == 1 && !sow_allowed(b)) continue;
        int best = -1;
        float best_d = 0;
        for (int k = 0; k < t.w * t.h; ++k) {
            if (b.field[k] != want || b.reserved_tile[k]) continue;
            int tile = (b.y + k / t.w) * cost_.w + b.x + k % t.w;
            if (!passable(tile % cost_.w, tile / cost_.w)) continue;
            float d = dist2(a.x, a.y, tile, cost_.w);
            if (best < 0 || d < best_d) { best = k; best_d = d; }
        }
        if (best < 0) continue;
        b.reserved_tile[best] = 1;
        int tile = (b.y + best / t.w) * cost_.w + b.x + best % t.w;
        a.job = Job{pass == 0 ? JobKind::Harvest : JobKind::Sow, tile, b.id, -1, 0, 1};
        request_path(id, tile);
        return true;
    }
    return false;
}

bool Settlement::job_from_field(int id) {
    Agent& a = agents_[id];
    const int carry = goods_[gi(Good::Grain)].carry, weight = goods_[gi(Good::Grain)].weight;
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.field || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.grain_stack - b.stack_reserved <= 0) continue;
        float dx = b.x + t.w * 0.5f - a.x, dy = b.y + t.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    const int n = std::min(carry, b.grain_stack - b.stack_reserved);
    if (nearest_store(a.x, a.y, Good::Grain, n * weight, false) < 0) return false;
    int tile = store_tile(b, a.x, a.y);
    if (tile < 0) return false;
    b.stack_reserved += n;
    a.job = Job{JobKind::HaulFromStack, tile, b.id, -1, 0, 0, n};
    request_path(id, tile);
    return true;
}

}  // namespace sots
