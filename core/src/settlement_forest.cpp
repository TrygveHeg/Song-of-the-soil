// Skogen vokser igjen (v0.95): et felt tre blir en stubbe, spirer etter en tid og vokser ett trinn om gangen til
// full størrelse. Ingen tilfeldighet: ventetid og full størrelse kommer fra en fast hash av ruta og felletidspunktet,
// så ingen annen generator berøres. Alt skjer i fast rekkefølge (lista i den rekkefølgen trærne ble felt).
#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"
#include "sots/valley.hpp"

namespace sots {

namespace {

uint32_t forest_hash(uint32_t a, uint32_t b) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
    return h;
}

}  // namespace

int Settlement::day_number() const { return static_cast<int>(tick_ * 365 / kTicksPerYear); }

// Ruta kan få ungskog: dalen har skog av et slag der, og ingen bygg, åker eller tomt står på den
bool Settlement::regrow_ok(int tile) const {
    return occupied_[tile] < 0 && track_[tile] < kTrackPath && objects_[tile] == 0 && !std::isinf(cost_[tile]) && v_->tree_density[tile] > 0;
}

void Settlement::add_stump(int tile, uint8_t old_object) {
    if (!p_.regrow || !is_tree(old_object)) return;
    const ObjectKind kind = object_kind(old_object);
    const uint32_t h = forest_hash(static_cast<uint32_t>(tile), static_cast<uint32_t>(day_number()));
    Regrow r;
    r.tile = tile;
    r.day = day_number() + p_.regrow_sprout_days + static_cast<int>(h % static_cast<uint32_t>(std::max(1, p_.regrow_sprout_spread)));
    r.kind = static_cast<uint8_t>(kind);
    r.stage = 0;
    const int top = kind == kOBirch ? 10 : 15;   // som i dalgeneratoren: bjørka blir mindre
    r.max_size = static_cast<uint8_t>(std::max(p_.fell_min_size, top - static_cast<int>((h >> 12) % 5)));
    regrow_.push_back(r);
}

void Settlement::forest_day() {
    if (!p_.regrow || regrow_.empty()) return;
    const int today = day_number();
    const int grow = std::max(1, static_cast<int>(p_.regrow_grow_days / (case_on(kCaseForest, kCaseA) ? p_.case_forest_grow : 1.f)));   // M76
    size_t keep = 0;
    for (size_t k = 0; k < regrow_.size(); ++k) {
        Regrow r = regrow_[k];
        bool alive = true;
        if (r.day <= today) {
            const size_t i = static_cast<size_t>(r.tile);
            if (r.stage == 0) {   // stubben spirer, eller ruta er tatt
                if (regrow_ok(r.tile)) {
                    objects_[i] = make_object(static_cast<ObjectKind>(r.kind), 0);
                    if (young_.size() == objects_.size()) young_[i] = 1;
                    object_changes_.push_back(r.tile);
                    cost_[i] = tile_cost_now(i);
                    r.stage = 1;
                    r.day = today + grow;
                } else {
                    alive = false;
                }
            } else if (!is_tree(objects_[i]) || object_kind(objects_[i]) != r.kind) {
                alive = false;   // felt eller ryddet (fellingen har lagt inn en ny stubbe)
                if (young_.size() == objects_.size()) young_[i] = 0;
            } else {
                const int size = object_size(objects_[i]) + 1;
                objects_[i] = make_object(static_cast<ObjectKind>(r.kind), size);
                object_changes_.push_back(r.tile);
                if (size >= p_.fell_min_size && young_.size() == objects_.size()) young_[i] = 0;
                if (size >= r.max_size) alive = false;
                else r.day = today + grow;
            }
        }
        if (alive) regrow_[keep++] = r;
    }
    regrow_.resize(keep);
}

void Settlement::rebuild_young() {
    young_.assign(objects_.size(), 0);
    for (const Regrow& r : regrow_)
        if (r.stage == 1 && is_tree(objects_[r.tile]) && object_kind(objects_[r.tile]) == r.kind &&
            object_size(objects_[r.tile]) < p_.fell_min_size)
            young_[r.tile] = 1;
}

// Eldre lagringer (før v0.95): der dalen hadde trær som nå er borte, begynner skogen å vokse til
void Settlement::seed_regrowth_from_valley() {
    if (!p_.regrow || v_->objects.size() != objects_.size()) return;
    for (size_t i = 0; i < objects_.size(); ++i)
        if (is_tree(v_->objects[i]) && regrow_ok(static_cast<int>(i))) add_stump(static_cast<int>(i), v_->objects[i]);
}

int Settlement::young_trees_in_reach(const Building& b) const {
    const BuildingType& t = types_[b.type];
    if (t.radius <= 0) return -1;
    const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f, R = static_cast<float>(t.radius) + 0.5f;
    int n = 0;
    for (const Regrow& r : regrow_) {
        const int x = r.tile % cost_.w, y = r.tile / cost_.w;
        if (std::max(std::fabs(x + 0.5f - cx), std::fabs(y + 0.5f - cy)) > R) continue;
        if (r.stage == 0 || young_tree(r.tile)) ++n;
    }
    return n;
}

}  // namespace sots
