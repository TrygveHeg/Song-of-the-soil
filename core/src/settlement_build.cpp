// Riving av bygg og byggetomter (M7). Bygget blir stående i lista med tilstand Removed, så id-ene ikke
// forskyves. Jobber mot bygget slippes, fotavtrykket blir ledig, og tømmer legges på bakken:
// alt levert tømmer fra en tomt, halve kostnaden fra et ferdig bygg (resten regnes som tapt).
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

void Settlement::command_demolish(int building) { commands_.push_back({CommandKind::Demolish, building, 0, 0}); }

std::string Settlement::demolish_block_reason(int id) const {
    if (id < 0 || id >= static_cast<int>(buildings_.size()) || buildings_[id].state == BuildingState::Removed)
        return "Does not exist";
    const Building& b = buildings_[id];
    const BuildingType& t = types_[b.type];
    if (t.graveyard) return "The graveyard cannot be demolished";   // M23
    if (is_store(b)) {   // M45: også jordkjelleren
        for (int g = 0; g < kGoodCount; ++g)
            if (b.stock[g] > 0) return t.capacity_per_tile > 0 ? "Empty the store first" : "Empty the root cellar first";
    }
    if (t.field && b.grain_stack > 0) return t.meadow ? "The hay meadow has hay in the stack" : "The field has grain in the stack";
    if (t.firewood_per_timber > 0 && (b.firewood > 0 || b.timber_in > 0)) return "The woodshed holds firewood or timber";
    if (t.quarry && b.stone_stack > 0)
        return t.quarry_good == Good::Ore ? "The ore pit has bog ore in the stack" : "The quarry has stone in the stack";
    if (t.fishery && b.fish_stack > 0) return t.hunt ? "The hunter's hut has meat in the stack" : "The fishing hut has fish in the stack";   // M14, M29
    if (t.mill && (b.mill_stack > 0 || b.mill_in_stock > 0))   // M26/M27
        return t.mill_out == Good::Planks ? "The sawmill holds timber or planks"
             : t.mill_out == Good::Iron   ? "The bloomery holds bog ore or iron"
             : t.smithy                    ? "The smithy holds iron or finished work"   // M65
             : t.mill_out == Good::Cart    ? "The cartwright holds planks or a cart"
             : t.mill_out == Good::PackSaddle ? "The saddler holds hides or pack saddles"
             : t.mill_out == Good::Clothes ? "The weaving house holds flax, wool or clothes"
                                          : "The watermill holds grain or flour";
    if (t.cows_capacity > 0 && b.cheese_stack > 0)
        return t.sheep ? "The sheep shed has wool in the stack" : t.seter ? "The seter has cheese in the stack"
             : t.animal == Animal::Goat ? "The goat shed has cheese in the stack" : "The cowshed has cheese in the stack";
    if (t.hay_rack && b.hay > 0) return "The hesje holds hay";
    if (cargo_site(b) && load_sum(b.cargo_in) + load_sum(b.cargo_out) > 0)   // M73
        return t.quay ? "Goods are waiting on the quay" : t.boat ? "Goods are waiting at the boathouse" : "Goods are waiting at the trading post";
    return "";
}

void Settlement::demolish(int id) {
    if (!demolish_block_reason(id).empty()) return;
    remove_building(id, false);
}

// M11: et bygg som faller sammen, rives uten sjekk; alt som er igjen i det, er tapt, og ingenting kommer tilbake
void Settlement::collapse(int id) {
    if (id < 0 || id >= static_cast<int>(buildings_.size()) || buildings_[id].state == BuildingState::Removed) return;
    remove_building(id, true);
    events_.push_back({tick_, EventKind::BuildingCollapsed, id, 0});
}

void Settlement::remove_building(int id, bool collapsed, bool burned) {
    Building& b = buildings_[id];
    const BuildingType& t = types_[b.type];
    // 1. Jobber mot bygget slippes; det som bæres, beholdes (leveres senere)
    for (size_t k = 0; k < agents_.size(); ++k) {
        Agent& a = agents_[k];
        if (a.state == AgentState::Dead || (a.job.building != id && a.job.dest_building != id)) continue;
        if (active_search_ == static_cast<int>(k)) active_search_ = -1;
        release_job(a);
        set_idle(a);
        a.wait = 0;
    }
    spill_cargo(b);   // M73: lasten til nærmeste lager
    // 2. Arbeidere mister arbeidsplassen
    for (int w : b.workers) workplace_[w] = -1;
    b.workers.clear();
    b.workers_wanted = 0;
    // 3. Hus: husholdningen blir husløs; ved i huset går tapt
    const bool had_people = b.household >= 0;   // M21: alle husstander i huset blir husløse
    b.household = -1;
    b.lodgers.clear();
    lost_[gi(Good::Firewood)] += b.firewood;
    b.firewood = 0;
    // M9: fjøs: kyrne blir løse, høyet inne går tapt, melka er borte
    loose_cows_ += b.cows;
    b.cows = 0;
    lost_[gi(t.hay_rack ? Good::Grass : Good::Hay)] += b.hay;
    b.hay = b.hay_reserved_in = b.hay_reserved_out = 0;
    b.hay_acc = b.milk_acc = 0;
    b.milk_ready = b.milk_reserved = b.hungry_days = 0;
    // M11: det som ellers hindrer riving (bare ved sammenfall), er tapt, ført på riktig vare
    for (int g = 0; g < kGoodCount; ++g) lost_[g] += b.stock[g];
    b.stock = {};
    lost_[gi(b.stack_good)] += b.grain_stack;   // M74
    lost_[gi(Good::Timber)] += b.timber_in;
    lost_[gi(t.quarry ? t.quarry_good : Good::Stone)] += b.stone_stack;   // M28
    lost_[gi(t.catch_good())] += b.fish_stack;   // M14, M29
    lost_[gi(Good::Fish)] += b.rack_fish;   // M48
    if (t.mill) lost_[gi(t.mill_extra)] += b.mill_extra_stock;   // M49
    b.mill_extra_stock = b.mill_extra_reserved = 0;
    b.kiln_left = 0;
    b.kiln_idle_from = -1;
    b.rack_fish = 0;
    b.rack_dry = 0;
    b.fish_stack = b.fish_stack_reserved = b.fish_reserved = 0;
    if (t.mill) {   // M26/M27
        lost_[gi(b.mill_in_good)] += b.mill_in_stock;   // M31
        lost_[gi(b.mill_out_good)] += b.mill_stack;
    }
    b.mill_in_stock = b.mill_in_reserved = b.grind_reserved = b.mill_stack = b.mill_stack_reserved = 0;
    lost_[gi(t.stack_good())] += b.cheese_stack;   // M31
    b.grain_stack = b.stack_reserved = b.timber_in = b.timber_reserved_in = b.chop_reserved = 0;
    b.stone_stack = b.stone_stack_reserved = b.quarry_reserved = b.cheese_stack = b.cheese_stack_reserved = 0;
    b.firewood_reserved_in = b.firewood_reserved_out = 0;
    b.repairing = false;
    b.repair_reserved = 0;
    // 4. Fotavtrykket blir ledig
    int region = -1;
    for (int yy = b.y - 1; yy <= b.y + b.h && region < 0; ++yy)
        for (int xx = b.x - 1; xx <= b.x + b.w; ++xx) {
            const bool inside = b.covers(xx, yy);
            if (!inside && regions_.inside(xx, yy) && regions_(xx, yy) >= 0) { region = regions_(xx, yy); break; }
        }
    for (int yy = b.y; yy < b.y + b.h; ++yy)
        for (int xx = b.x; xx < b.x + b.w; ++xx) {
            const size_t i = static_cast<size_t>(yy) * v_->w + xx;
            if (occupied_[i] != b.id) continue;   // v0.68: ruter utenfor tomta
            occupied_[i] = -1;
            if (!t.walkable) {
                cost_[i] = tile_cost_now(i);
                regions_[i] = std::isinf(cost_[i]) ? -1 : region;
            }
        }
    // M13: en ferdig bro er borte – vannet deler områdene igjen, og folk på feil side reddes hjem
    if (t.bridge && b.state == BuildingState::Done) {
        relabel_regions();
        displace_ground(b.x, b.y, b.w, b.h, home_region_);   // tømmer på broa havner på land, ikke i vannet
    }
    // 5. Tømmer på bakken midt i fotavtrykket. M45: gjenbruk – med grunnmur kommer tre firedeler tilbake
    const double reuse = b.foundation ? p_.reuse_foundation : p_.reuse_plain;
    // M11: ferdig bygg: halve kostnaden × tilstanden (et råttent bygg gir lite); sammenfall: ingenting
    const int back = b.state == BuildingState::Site ? b.timber_delivered
                     : collapsed                     ? 0
                                                     : static_cast<int>(std::floor(cost_timber(b) * reuse * b.condition));
    lost_[gi(Good::Timber)] += b.timber_delivered - back;
    b.timber_delivered = 0;
    b.timber_reserved = 0;
    // M8: stein tilbake (levert på tomt, halve kostnaden for ferdig bygg) til nærmeste lager med plass
    // målt fra byggets midte; det som ikke får plass, og resten, er tapt. Steinen flyttes, den lages ikke.
    // M47: nedbrent: grunnmuren står igjen og gir stein tilbake som ved riving
    const int stone_back = b.state == BuildingState::Site     ? b.stone_delivered
                           : collapsed && !(burned && b.foundation) ? 0
                                                               : std::min(b.stone_delivered, static_cast<int>(cost_stone(b) * reuse));
    int stone_lost = b.stone_delivered - stone_back;
    if (stone_back > 0) {
        const int w = goods_[gi(Good::Stone)].weight;
        const int s = nearest_store(b.x + b.w * 0.5f, b.y + b.h * 0.5f, Good::Stone, w, false);
        const int fit = s >= 0 ? std::min(stone_back, store_free(buildings_[s]) / w) : 0;
        if (fit > 0) buildings_[s].stock[gi(Good::Stone)] += fit;
        stone_lost += stone_back - fit;
    }
    lost_[gi(Good::Stone)] += stone_lost;
    b.stone_delivered = 0;
    b.stone_reserved = 0;
    // M27: bord på en tomt går tilbake til lager (det som får plass); bord i et ferdig hus er spikret fast og tapt
    int planks_lost = b.planks_delivered;
    if (b.state == BuildingState::Site && b.planks_delivered > 0) {
        const int w = goods_[gi(Good::Planks)].weight;
        const int s = nearest_store(b.x + b.w * 0.5f, b.y + b.h * 0.5f, Good::Planks, w, false);
        const int fit = s >= 0 ? std::min(b.planks_delivered, store_free(buildings_[s]) / w) : 0;
        if (fit > 0) buildings_[s].stock[gi(Good::Planks)] += fit;
        planks_lost -= fit;
    }
    lost_[gi(Good::Planks)] += planks_lost;
    b.planks_delivered = 0;
    b.planks_reserved = 0;
    b.stock_reserved_in = 0;
    b.stock_reserved_out = {};
    if (back > 0) {
        int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
        if (!passable(cx, cy) || t.bridge) {
            // M13: tømmer fra en bro legges på land, helst i bygdas område (aldri i vannet)
            int tile = t.bridge ? access_tile(b, cx + 0.5f, cy + 0.5f, home_region_) : -1;
            if (tile < 0) tile = access_tile(b, cx + 0.5f, cy + 0.5f, -1);
            if (tile >= 0) { cx = tile % cost_.w; cy = tile / cost_.w; }
        }
        ground_[cy * cost_.w + cx] += back;
    }
    b.state = BuildingState::Removed;
    // 6. Den husløse husholdningen får neste ledige hus
    if (had_people) house_homeless();
}

}  // namespace sots
