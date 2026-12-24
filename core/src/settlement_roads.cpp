// M60–M61: stier der folk går mye, veier spilleren bygger, og hest med kløvsal eller vogn.
// En rutes slitasje (wear_) vokser når folk går der på en jobb og gror bort litt hver dag; over grensene blir den
// tråkk og sti, som er billigere i veisøket. Vei legges av arbeidsfolk rute for rute etter road_plan_.
#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

float Settlement::with_track(size_t i, float c) const {
    if (track_.size() == 0) return c;
    switch (track_[i]) {
        case kTrackRoad: return p_.road_cost + 0.5f * v_->slope[i];   // også der veien går på bru
        case kTrackPath: return std::max(p_.track_min_cost, c * p_.path_factor);
        default: break;
    }
    // Glidende: allerede litt slitt mark er lettere å gå på, så turene samler seg om de samme rutene
    if (wear_[i] == 0) return c;
    const float t = std::min(1.f, static_cast<float>(wear_[i]) / p_.path_on);
    return std::max(std::min(c, p_.track_min_cost), c * (1.f - (1.f - p_.path_factor) * t));
}

float Settlement::ground_cost(size_t i) const { return with_track(i, tile_cost(*v_, objects_, i, p_.cost)); }

std::vector<int> Settlement::take_track_changes() {
    std::vector<int> out;
    out.swap(track_changes_);
    return out;
}

void Settlement::set_track(int tile, uint8_t level) {
    if (track_[tile] == level) return;
    if (track_[tile] == kTrackRoad || level == kTrackRoad) road_comp_ok_ = false;
    track_[tile] = level;
    track_changes_.push_back(tile);
    if (occupied_[tile] < 0) cost_[tile] = tile_cost_now(tile);
    if (level != kTrackNone) lower_min_cost();
}

// Heuristikken regner ikke lavere enn stien: på vei kan ruta bli litt lengre enn den aller beste, men søkene er raske
void Settlement::lower_min_cost() {
    if (min_cost_ <= p_.track_min_cost) return;
    min_cost_ = p_.track_min_cost;
    if (pf_) pf_->set_min_cost(min_cost_);
}

void Settlement::tread(int tile) {
    if (!p_.tracks || track_[tile] == kTrackRoad || occupied_[tile] >= 0) return;
    if (v_->lake[tile] || v_->river[tile] || v_->ocean[tile]) return;
    const int w = std::min(p_.wear_cap, wear_[tile] + p_.tread_wear);
    wear_[tile] = static_cast<uint16_t>(w);
    if (track_[tile] < kTrackPath && w >= p_.path_on) set_track(tile, kTrackPath);
    else if (track_[tile] < kTrackTrodden && w >= p_.trodden_on) set_track(tile, kTrackTrodden);
    cost_[tile] = tile_cost_now(tile);
    lower_min_cost();
}

void Settlement::track_day() {
    for (size_t i = 0; i < wear_.size(); ++i) {
        if (wear_[i] == 0) continue;
        const int w = std::max(0, wear_[i] - std::max(1, wear_[i] / p_.wear_decay));
        wear_[i] = static_cast<uint16_t>(w);
        const uint8_t t = track_[i];
        if (t == kTrackRoad) continue;
        if (t == kTrackPath && w < p_.path_off) set_track(static_cast<int>(i), w < p_.trodden_off ? kTrackNone : kTrackTrodden);
        else if (t == kTrackTrodden && w < p_.trodden_off) set_track(static_cast<int>(i), kTrackNone);
        if (occupied_[i] < 0) cost_[i] = tile_cost_now(static_cast<int>(i));
    }
}

// M62: landeveien gjennom dalen ligger der når bygda grunnlegges (eller når en eldre lagring lastes). Trær og steiner er
// ryddet; der bygda alt har noe, hopper veien over ruta.
void Settlement::lay_valley_road() {
    for (int i : v_->road) {
        if (i < 0 || static_cast<size_t>(i) >= track_.size() || occupied_[i] >= 0) continue;
        if (objects_[i] != 0) {
            objects_[i] = 0;
            object_changes_.push_back(i);
        }
        set_track(i, kTrackRoad);
        cost_[i] = tile_cost_now(i);
    }
}

bool Settlement::road_ok(int i) const {
    if (i < 0 || static_cast<size_t>(i) >= track_.size() || track_[i] == kTrackRoad || occupied_[i] >= 0) return false;
    return !std::isinf(tile_cost(*v_, objects_, i, p_.cost));   // uten is: vei legges ikke på vannet
}

int Settlement::road_tile_work(int i) const {
    return p_.road_ticks + (is_tree(objects_[i]) ? p_.road_tree_ticks : 0) + (v_->ground[i] == kGBog ? p_.road_bog_ticks : 0) +
           static_cast<int>(std::lround(p_.road_ticks * 2.f * v_->slope[i]));
}

int Settlement::road_work(const std::vector<int>& tiles) const {
    int n = 0;
    for (int i : tiles)
        if (road_ok(i)) n += road_tile_work(i);
    return n;
}

int Settlement::road_tiles() const {
    int n = 0;
    for (uint8_t t : track_.d) n += t == kTrackRoad;
    return n;
}

// Traseen: helst flatt, tørt og åpent, og langs vei og sti som finnes. Søket går i et utsnitt rundt endepunktene.
std::vector<int> Settlement::road_route(int ax, int ay, int bx, int by) const {
    std::vector<int> out;
    if (!cost_.inside(ax, ay) || !cost_.inside(bx, by) || std::max(std::abs(ax - bx), std::abs(ay - by)) > p_.road_max) return out;
    const int m = 60;
    const int x0 = std::max(0, std::min(ax, bx) - m), x1 = std::min(cost_.w - 1, std::max(ax, bx) + m);
    const int y0 = std::max(0, std::min(ay, by) - m), y1 = std::min(cost_.h - 1, std::max(ay, by) + m);
    GridF c(x1 - x0 + 1, y1 - y0 + 1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const int i = y * cost_.w + x;
            float v = kImpassable;
            const int o = occupied_[i];
            if (track_[i] == kTrackRoad) {
                v = 0.4f;
            } else if (o >= 0) {
                if (types_[buildings_[o].type].bridge && buildings_[o].state == BuildingState::Done) v = 0.5f;
            } else if (road_ok(i)) {
                v = 1.f + 12.f * v_->slope[i] + (v_->ground[i] == kGBog ? 1.5f : 0.f) + (is_tree(objects_[i]) ? 0.4f : 0.f) +
                    (v_->river[i] ? 4.f : 0.f) - (track_[i] == kTrackPath ? 0.3f : 0.f);
            }
            c(x - x0, y - y0) = v;
        }
    // Endene på et bygg (eller vann) flyttes til nærmeste rute det går an å legge vei på: folk drar gjerne fra lageret
    const auto snap = [&](int& x, int& y) {
        const int sx = x, sy = y;
        for (int r = 0; r <= p_.road_snap; ++r) {
            int best = -1;
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != r || !c.inside(sx + dx, sy + dy)) continue;
                    if (c(sx + dx, sy + dy) >= kImpassable) continue;
                    const int d = dx * dx + dy * dy;
                    if (best < 0 || d < best) { best = d; x = sx + dx; y = sy + dy; }
                }
            if (best >= 0) return true;
        }
        return false;
    };
    ax -= x0; ay -= y0; bx -= x0; by -= y0;
    if (!snap(ax, ay) || !snap(bx, by)) return out;
    Pathfinder pf(c, 0.4f);
    pf.begin(ax, ay, bx, by, static_cast<int>(c.size()));
    int budget = static_cast<int>(c.size()) + 1;
    if (pf.run(budget) != Pathfinder::Status::Found) return out;
    for (int k : pf.path()) out.push_back((k / c.w + y0) * cost_.w + k % c.w + x0);
    return out;
}

void Settlement::command_build_road(std::vector<int> tiles) {
    Command c{CommandKind::BuildRoad, 0, 0, 0};
    c.tiles = std::move(tiles);
    commands_.push_back(std::move(c));
}

void Settlement::command_remove_road(int x, int y, int w, int h) { commands_.push_back({CommandKind::RemoveRoad, x, y, w, h}); }

void Settlement::build_road(const std::vector<int>& tiles) {
    for (int i : tiles)
        if (road_ok(i)) road_plan_.emplace(i, road_tile_work(i));
}

void Settlement::remove_road(int x, int y, int w, int h) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            if (!track_.inside(xx, yy)) continue;
            const int i = yy * cost_.w + xx;
            road_plan_.erase(i);
            if (track_[i] != kTrackRoad || std::isinf(tile_cost(*v_, objects_, i, p_.cost))) continue;   // bruer blir stående
            wear_[i] = static_cast<uint16_t>(p_.path_on);   // veifaret blir sti og gror igjen om ingen går der
            set_track(i, kTrackPath);
        }
}

// Fellesarbeid (under «Bygging»): den nærmeste planlagte ruta
// next: hun er ferdig med én rute og tar den neste bare når hun står langt ute
bool Settlement::job_road(int id, bool next) {
    if (road_plan_.empty()) return false;
    Agent& a = agents_[id];
    const int region = region_at(a.x, a.y);
    int best = -1;
    float best_d = 0;
    for (auto it = road_plan_.begin(); it != road_plan_.end();) {
        const int i = it->first;
        if (!road_ok(i)) { it = road_plan_.erase(it); continue; }   // et bygg er lagt der siden
        ++it;
        if (road_reserved_.count(i) || regions_[i] != region || tile_unreachable(i)) continue;
        const float dx = i % cost_.w + 0.5f - a.x, dy = i / cost_.w + 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = i; best_d = d; }
    }
    if (best < 0) return false;
    const Building* home = nullptr;   // avstanden regnes fra bygda, ikke fra der hun står
    const int hh = founders_.people[id].household, house = hh >= 0 ? house_of(hh) : -1;
    if (house >= 0) home = &buildings_[house];
    const float fx = best % cost_.w - (home ? home->x : ox_), fy = best / cost_.w - (home ? home->y : oy_);
    const bool far = fx * fx + fy * fy > p_.road_far * p_.road_far;
    if (next && (!far || best_d > 40.f * 40.f)) return false;
    if (far && static_cast<int>(road_reserved_.size()) >= p_.road_far_crew) return false;
    road_reserved_.insert(best);
    a.job = Job{JobKind::BuildRoad, best, -1, -1, 0, 1};
    request_path(id, best);
    return true;
}

void Settlement::finish_road(int id) {
    const int i = agents_[id].job.target;
    road_reserved_.erase(i);
    if (road_plan_.erase(i) == 0 || !road_ok(i)) return;   // avlyst mens arbeidet pågikk
    if (is_tree(objects_[i])) {
        const int n = timber_yield(object_size(objects_[i]));
        produced_[gi(Good::Timber)] += n;
        ground_[i] += n;
        if (young_.size()) young_[i] = 0;
        tree_reserved_.erase(i);
    }
    if (objects_[i] != 0) remove_object(static_cast<size_t>(i));
    set_track(i, kTrackRoad);
    ++road_built_;
    if (road_plan_.empty()) {
        events_.push_back({tick_, EventKind::RoadDone, road_built_, 0});
        road_built_ = 0;
    }
}

// Veinettene: sammenhengende veiruter (åtte naboer) og ferdige bruer
void Settlement::label_roads() const {
    if (road_comp_ok_ && road_comp_.size() == track_.size()) return;
    const int W = track_.w;
    road_comp_ = GridI(W, track_.h, -1);
    auto on = [&](int i) {
        if (track_[i] == kTrackRoad) return true;
        const int o = occupied_[i];
        return o >= 0 && types_[buildings_[o].type].bridge && buildings_[o].state == BuildingState::Done;
    };
    std::vector<int> stack;
    int next = 0;
    for (size_t s = 0; s < track_.size(); ++s) {
        if (road_comp_[s] >= 0 || !on(static_cast<int>(s))) continue;
        road_comp_[s] = next;
        stack.push_back(static_cast<int>(s));
        while (!stack.empty()) {
            const int i = stack.back();
            stack.pop_back();
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = i % W + dx, y = i / W + dy;
                    if (!track_.inside(x, y) || road_comp_(x, y) >= 0 || !on(y * W + x)) continue;
                    road_comp_(x, y) = next;
                    stack.push_back(y * W + x);
                }
        }
        ++next;
    }
    road_comp_ok_ = true;
}

int Settlement::road_component(float x, float y, int reach) const {
    if (track_.size() == 0) return -1;
    label_roads();
    const int cx = static_cast<int>(std::floor(x)), cy = static_cast<int>(std::floor(y));
    int best = -1, best_d = 0;
    for (int yy = cy - reach; yy <= cy + reach; ++yy)
        for (int xx = cx - reach; xx <= cx + reach; ++xx) {
            if (!track_.inside(xx, yy) || road_comp_(xx, yy) < 0) continue;
            const int d = (xx - cx) * (xx - cx) + (yy - cy) * (yy - cy);
            if (best < 0 || d < best_d) { best = road_comp_(xx, yy); best_d = d; }
        }
    return best;
}

// Følget til tettstedet kan ha flere hester og redskaper: de står i reisen
int Settlement::vehicles_in_use(uint8_t vehicle) const {
    int n = 0;
    for (const Agent& a : agents_) n += a.job.kind != JobKind::Market && a.job.vehicle == vehicle;
    for (const Trip& t : trips_)
        n += vehicle == kVehicleCart ? t.carts : vehicle == kVehiclePack ? t.packs : vehicle == kVehicleSled ? t.sleds : vehicle == kVehicleLead ? t.leads : 0;
    return n;
}

int Settlement::horses_free() const {
    int used = 0;
    for (const uint8_t v : {kVehiclePack, kVehicleCart, kVehicleSled, kVehicleLead}) used += vehicles_in_use(v);
    return std::max(0, animals_total(Animal::Horse) - used);
}

Settlement::Haul Settlement::haul_for(Good g, float x0, float y0, float x1, float y1) const {
    const int base = goods_[gi(g)].carry;
    const Haul h{kVehicleNone, base};
    if (animals_total(Animal::Horse) <= 0 || snow_cm_ >= p_.horse_start_snow) return h;
    // M57, M73: på snø kjøres det med slede, uten vei. Bygda lager sledene selv, én hest per slede
    if (snow_cm_ >= p_.sled_snow) return horses_free() > 0 ? Haul{kVehicleSled, base * p_.cart_carry} : h;
    const int64_t carts = stock_in_stores(Good::Cart), packs = stock_in_stores(Good::PackSaddle);
    if ((carts <= 0 && packs <= 0) || horses_free() <= 0) return h;
    if (carts > vehicles_in_use(kVehicleCart)) {
        const int a = road_component(x0, y0, p_.cart_reach);
        if (a >= 0 && a == road_component(x1, y1, p_.cart_reach)) return {kVehicleCart, base * p_.cart_carry};
    }
    if (h.carry < base * p_.pack_carry && packs > vehicles_in_use(kVehiclePack)) return {kVehiclePack, base * p_.pack_carry};
    return h;
}

void Settlement::debug_set_track(int x, int y, int level) {
    if (!track_.inside(x, y)) return;
    const int i = y * cost_.w + x;
    if (occupied_[i] >= 0) return;
    if (level == kTrackRoad && objects_[i] != 0) remove_object(i);
    wear_[i] = static_cast<uint16_t>(level == kTrackPath ? p_.path_on : level == kTrackTrodden ? p_.trodden_on : 0);
    set_track(i, static_cast<uint8_t>(level));
}

}  // namespace sots
