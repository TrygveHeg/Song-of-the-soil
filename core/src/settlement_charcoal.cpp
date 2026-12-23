// M49: kolmile og tjære. Kull er tilleggsvaren i blesterovnen, mila må passes mens den brenner,
// tjærebrenneriet krever furuskog, tjære smøres på tak (lengre levetid) og på båtene (bedre fangst).
// Ingen tilfeldighet.
#include <algorithm>

#include "sots/settlement.hpp"
#include "sots/valley.hpp"

namespace sots {

int Settlement::mill_extra_of(const Building& b) const {
    const BuildingType& t = types_[b.type];
    if (t.mill_extra_n <= 0) return 0;
    if (t.mill_out == Good::Iron && !p_.iron_needs_charcoal) return 0;
    return t.mill_extra_n;
}

// Andelen barskog blant landrutene innen tar_reach ruter fra tomta
float Settlement::pine_share(int x, int y, int w, int h) const {
    const int r = p_.tar_reach, W = v_->w, H = v_->h;
    int pine = 0, land = 0;
    for (int yy = std::max(0, y - r); yy < std::min(H, y + h + r); ++yy)
        for (int xx = std::max(0, x - r); xx < std::min(W, x + w + r); ++xx) {
            const size_t i = static_cast<size_t>(yy) * W + xx;
            if (v_->ocean[i] || v_->lake[i] || v_->river[i]) continue;
            ++land;
            pine += v_->vegetation[i] == kVConifer;
        }
    return land > 0 ? static_cast<float>(pine) / land : 0.f;
}

bool Settlement::pine_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].pine) return true;
    if (w < 0) w = types_[type].w;
    if (h < 0) h = types_[type].h;
    return pine_share(x, y, w, h) >= p_.tar_pine;
}

int Settlement::tar_need(const Building& b) const {
    if (!b.opt(kOptTar)) return 0;
    return (b.area() + p_.tar_tiles - 1) / p_.tar_tiles;
}

// Mila brenner uten kølbrenner: etter en halv dag er halve batchen tapt og brenningen over
void Settlement::kiln_tick() {
    if (tick_ % 11 != 0) return;
    for (Building& b : buildings_) {
        if (b.kiln_idle_from < 0 || b.state != BuildingState::Done) continue;
        if (b.grind_reserved > 0) continue;   // noen er på vei
        if (tick_ - b.kiln_idle_from <= p_.kiln_idle_ticks) continue;
        const BuildingType& t = types_[b.type];
        b.kiln_idle_from = -1;
        b.kiln_left = 0;
        if (b.mill_in_stock < t.mill_batch) continue;
        b.mill_in_stock -= t.mill_batch;
        consumed_[gi(b.mill_in_good)] += t.mill_batch;
        const int half = mill_yield_of(b) / 2;
        const int put = std::min(half, std::max(0, t.stack_capacity - b.mill_stack));
        b.mill_stack += put;
        produced_[gi(b.mill_out_good)] += put;
        events_.push_back({tick_, EventKind::KilnRuined, b.id, 0});
    }
}

// Dag 0: hvert naust smører båtene med én tjære fra lageret, om det finnes
void Settlement::tar_day() {
    for (Building& b : buildings_) {
        if (b.state != BuildingState::Done || !types_[b.type].boat) continue;
        b.boat_tarred = take_from_stores(Good::Tar, 1) > 0;
    }
}

}  // namespace sots
