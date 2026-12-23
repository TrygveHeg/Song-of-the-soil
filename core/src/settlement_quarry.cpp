// Song Of The Soil - steinbrudd (M8): plassering på steingrunn, bryting på stedet, stakken bæres til lager.
// M28: malmgropa er et brudd for myrmalm (i myr, eller på en utforsket myrmalmforekomst).
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"
#include "sots/valley.hpp"

namespace sots {

float Settlement::ore_at(int x, int y) const {
    if (x < 0 || y < 0 || x >= v_->w || y >= v_->h) return 0.f;
    const size_t i = static_cast<size_t>(y) * v_->w + x;
    float r = v_->ground.size() > i && v_->ground[i] == kGBog ? p_.bog_ore : 0.f;
    if (v_->deposit.size() > i && v_->deposit_richness.size() > i && v_->deposit[i] == kDIron && deposit_known(deposit_at(x, y))) r = std::max(r, v_->deposit_richness[i]);   // M33
    return r;
}

float Settlement::quarry_stone(int type, int x, int y) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return 0.f;
    const BuildingType& t = types_[type];
    if (x < 0 || y < 0 || x + t.w > v_->w || y + t.h > v_->h) return 0.f;
    const bool ore = t.quarry_good == Good::Ore;
    double sum = 0;
    for (int yy = y; yy < y + t.h; ++yy)
        for (int xx = x; xx < x + t.w; ++xx) sum += ore ? ore_at(xx, yy) : v_->stone[static_cast<size_t>(yy) * v_->w + xx];
    return static_cast<float>(sum / (t.w * t.h));
}

bool Settlement::quarry_ok(int type, int x, int y) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].quarry) return true;
    return quarry_stone(type, x, y) >= (types_[type].quarry_good == Good::Ore ? p_.ore_min : p_.quarry_min_stone);
}

FishingWater Settlement::fishing_water(int type, int x, int y, int w, int h) const {
    FishingWater f;
    if (type < 0 || type >= static_cast<int>(types_.size())) return f;
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    const Valley& v = *v_;
    if (t.hunt) {   // M29: vilt (elg + rein, høyst 1) på utforskede landruter innen hunt_radius
        const int hr = p_.hunt_radius;
        double sum = 0;
        for (int yy = std::max(0, y - hr); yy < std::min(v.h, y + h + hr); ++yy)
            for (int xx = std::max(0, x - hr); xx < std::min(v.w, x + w + hr); ++xx) {
                const size_t i = static_cast<size_t>(yy) * v.w + xx;
                if (v.ocean[i] || v.lake[i] || v.river[i]) continue;
                const float game = std::min(1.f, v.elk[i] + v.reindeer[i]);
                if (game <= 0.f || !explored(xx, yy)) continue;
                sum += game;
                ++f.count;
            }
        if (f.count > 0) f.richness = static_cast<float>(sum / f.count);
        return f;
    }
    const int r = p_.fish_radius;
    double sum = 0;
    int sea = 0;
    for (int yy = std::max(0, y - r); yy < std::min(v.h, y + h + r); ++yy)
        for (int xx = std::max(0, x - r); xx < std::min(v.w, x + w + r); ++xx) {
            const size_t i = static_cast<size_t>(yy) * v.w + xx;
            if (!(v.ocean[i] || v.lake[i] || v.river[i]) || v.fish[i] <= 0.f) continue;
            sum += v.fish[i];
            ++f.count;
            sea += v.ocean[i] ? 1 : -1;
        }
    if (f.count > 0) f.richness = static_cast<float>(sum / f.count);
    f.sea = sea > 0;
    return f;
}

bool Settlement::fishery_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].fishery) return true;
    const FishingWater f = fishing_water(type, x, y, w, h);
    if (types_[type].hunt) return f.count >= p_.hunt_min_tiles && f.richness >= p_.hunt_min;   // M29
    if (types_[type].boat && !f.sea) return false;   // M34: naustet står ved sjøen
    return f.count >= p_.fish_min_tiles && f.richness >= p_.fish_min;
}

Settlement::StackRef Settlement::stack_of(Building& b) {
    const BuildingType& t = types_[b.type];
    if (t.hay_rack) return {Good::Hay, &b.hay, &b.hay_reserved_out};   // M10: tørt høy fra hesja (gras → høy)
    if (t.field) return {t.crop_good(), &b.grain_stack, &b.stack_reserved};
    if (t.quarry) return {t.quarry_good, &b.stone_stack, &b.stone_stack_reserved};   // M28: stein eller myrmalm
    if (t.fishery) return {t.catch_good(), &b.fish_stack, &b.fish_stack_reserved};   // M14, M29: kjøtt
    if (t.mill) return {b.mill_out_good, &b.mill_stack, &b.mill_stack_reserved};   // M26: mel, M27: bord
    if (t.cows_capacity > 0) return {t.stack_good(), &b.cheese_stack, &b.cheese_stack_reserved};   // M31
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

bool Settlement::fishing_frozen(const Building& b) const {
    return !types_[b.type].hunt && !b.fish_sea && ice_;   // M29: jakt går hele året; M57: isen på vannet
}

// M34: båtene – skreisesong, fangst per tur og funn av banken
bool Settlement::skrei_season() const { return v_->skrei_quality > 0.f && day_of_year() >= p_.skrei_start_day; }

int Settlement::boat_catch() const {
    float n = 1.f;
    if (bank_found_) n += p_.bank_catch * v_->bank_quality;
    if (skrei_season()) n += p_.skrei_catch * v_->skrei_quality;
    return std::max(1, static_cast<int>(std::lround(n)));
}

void Settlement::boat_trip(Building& b) {
    const int cap = types_[b.type].stack_capacity;
    // M49: tjærebredde båter tar boat_tar_catch ganger så mye (brøkdelen samles opp)
    b.boat_acc += boat_catch() * (b.boat_tarred ? p_.boat_tar_catch : 1.f);
    const int whole = static_cast<int>(b.boat_acc);
    b.boat_acc -= whole;
    const int n = std::max(1, std::min(whole, cap - b.fish_stack - b.fish_reserved));
    b.fish_stack += n;
    produced_[gi(Good::Fish)] += n;
    ++boat_trips_;
    if (!bank_found_ && v_->bank_quality > 0.f && boat_trips_ >= p_.bank_search_trips) {
        bank_found_ = true;
        events_.push_back({tick_, EventKind::BankFound, static_cast<int>(std::lround(v_->bank_quality * 100)), 0});
    }
    const int year = static_cast<int>(tick_ / kTicksPerYear);
    if (skrei_season() && skrei_year_ != year) {
        skrei_year_ = year;
        events_.push_back({tick_, EventKind::SkreiArrived, b.id, 0});
    }
}

// M29: viltet ved jegerbuene vokser tilbake mot det området gir
void Settlement::hunt_day() {
    for (Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].hunt)
            b.fish_richness += (b.game_base - b.fish_richness) * p_.hunt_regrow;
}

bool Settlement::job_fishery(int id, Building& b) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || fishing_frozen(b) || b.fish_stack + b.fish_reserved >= t.stack_capacity) return false;
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    ++b.fish_reserved;
    a.job = Job{JobKind::Fish, tile, b.id, -1, 0, 1};
    request_path(id, tile);
    return true;
}

bool Settlement::site_needs_stone() const {
    for (const Building& b : buildings_)
        if (site_open(b) && b.stone_delivered + b.stone_reserved < cost_stone(b)) return true;
    return false;
}

bool Settlement::job_from_stack(int id, bool stone_only) {
    Agent& a = agents_[id];
    int best = -1;
    float best_d = 0;
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        const bool stone_quarry = t.quarry && t.quarry_good == Good::Stone;
        if (!(stone_quarry || ((t.fishery || t.mill || t.quarry) && !stone_only)) || b.state != BuildingState::Done ||
            b.unreachable_until > tick_)
            continue;
        const StackRef st = stack_of(b);
        // Fulle bører mens noen arbeider; står stakken stille, tas resten også (ellers blir det liggende igjen)
        const int avail = *st.stack - *st.reserved;
        const bool idle = t.quarry ? b.workers.empty() && b.quarry_reserved == 0
                          : t.mill   ? b.grind_reserved == 0 && (b.workers.empty() || mill_stopped(b))   // M26
                                     : b.fish_reserved == 0 && (b.workers.empty() || fishing_frozen(b));
        if (avail < (idle || t.mill_two /* M65: smeden lager små partier */ ? 1 : goods_[gi(st.good)].carry)) continue;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    const StackRef st = stack_of(b);
    const int carry = carry_of(st.good), weight = goods_[gi(st.good)].weight;   // M57: slede
    int n = std::min(carry, *st.stack - *st.reserved);
    const int s = nearest_store(a.x, a.y, st.good, n * weight, false);
    if (s < 0) return false;
    {   // M45: låvebro – med hest bæres (kjøres) dobbelt så mye inn
        const int more = std::min(bridge_carry(buildings_[s], carry), *st.stack - *st.reserved);
        if (more > n && store_free(buildings_[s]) >= more * weight) n = more;
    }
    const Building& to = buildings_[s];
    const Haul haul = haul_for(st.good, b.x + b.w * 0.5f, b.y + b.h * 0.5f, to.x + to.w * 0.5f, to.y + to.h * 0.5f);   // M61
    bool hauled = false;
    if (haul.vehicle != kVehicleNone) {
        const int more = std::min({haul.carry, *st.stack - *st.reserved, store_free(to) / std::max(1, weight)});
        if (more > n) { n = more; hauled = true; }
    }
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    *st.reserved += n;
    buildings_[s].stock_reserved_in += n * weight;  // plassen holdes til hun er fremme
    a.job = Job{JobKind::HaulFromStack, tile, b.id, s, 0, 0, n};
    if (hauled) a.job.vehicle = haul.vehicle;
    request_path(id, tile);
    return true;
}

}  // namespace sots
