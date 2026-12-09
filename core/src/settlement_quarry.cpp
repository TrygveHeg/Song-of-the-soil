// Song Of The Soil - steinbrudd (M8): plassering på steingrunn, bryting på stedet, stakken bæres til lager.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"
#include "sots/valley.hpp"

namespace sots {

float Settlement::quarry_stone(int type, int x, int y) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return 0.f;
    const BuildingType& t = types_[type];
    if (x < 0 || y < 0 || x + t.w > v_->w || y + t.h > v_->h) return 0.f;
    double sum = 0;
    for (int yy = y; yy < y + t.h; ++yy)
        for (int xx = x; xx < x + t.w; ++xx) sum += v_->stone[static_cast<size_t>(yy) * v_->w + xx];
    return static_cast<float>(sum / (t.w * t.h));
}

bool Settlement::quarry_ok(int type, int x, int y) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].quarry) return true;
    return quarry_stone(type, x, y) >= p_.quarry_min_stone;
}

Settlement::StackRef Settlement::stack_of(Building& b) {
    const BuildingType& t = types_[b.type];
    if (t.hay_rack) return {Good::Hay, &b.hay, &b.hay_reserved_out};   // M10: tørt høy fra hesja (gras → høy)
    if (t.field) return {t.crop_good(), &b.grain_stack, &b.stack_reserved};
    if (t.quarry) return {Good::Stone, &b.stone_stack, &b.stone_stack_reserved};
    if (t.cows_capacity > 0) return {Good::Cheese, &b.cheese_stack, &b.cheese_stack_reserved};
    return {Good::Firewood, &b.firewood, &b.firewood_reserved_out};
}

bool Settlement::job_quarry(int id, Building& b) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || b.stone_stack + b.quarry_reserved >= t.stack_capacity) return false;
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    ++b.quarry_reserved;
    a.job = Job{JobKind::Quarry, tile, b.id, -1, 0, 1};
    request_path(id, tile);
    return true;
}

bool Settlement::job_from_quarry(int id) {
    Agent& a = agents_[id];
    const int carry = goods_[gi(Good::Stone)].carry, weight = goods_[gi(Good::Stone)].weight;
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.quarry || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        // Fulle bører mens noen bryter; står bruddet stille, tas resten også (ellers blir én stein liggende)
        const int avail = b.stone_stack - b.stone_stack_reserved;
        const bool idle = b.workers.empty() && b.quarry_reserved == 0;
        if (avail < (idle ? 1 : carry)) continue;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    const int n = std::min(carry, b.stone_stack - b.stone_stack_reserved);
    const int s = nearest_store(a.x, a.y, Good::Stone, n * weight, false);
    if (s < 0) return false;
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    b.stone_stack_reserved += n;
    buildings_[s].stock_reserved_in += n * weight;  // plassen holdes til hun er fremme
    a.job = Job{JobKind::HaulFromStack, tile, b.id, s, 0, 0, n};
    request_path(id, tile);
    return true;
}

}  // namespace sots
