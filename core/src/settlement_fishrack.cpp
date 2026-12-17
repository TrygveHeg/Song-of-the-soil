// M48: tørrfisk. Fisk henges på hjellen fra seint på vinteren til tidlig vår, tørker i stockfish_days dager
// (regn teller mindre), og tas ned som 1 tørrfisk per 2 fisk. Fisk som ikke er tørr nok på dag rack_rot_day,
// råtner. Ingen tilfeldighet.
#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

namespace {
float dist2c(float ax, float ay, const Building& b) {
    const float dx = b.x + b.w * 0.5f - ax, dy = b.y + b.h * 0.5f - ay;
    return dx * dx + dy * dy;
}
}  // namespace

int Settlement::rack_capacity(const Building& b) const {
    return types_[b.type].fish_rack ? p_.fish_rack_per_tile * b.area() : 0;
}

bool Settlement::hang_season() const {
    const int d = day_of_year();
    return d >= p_.hang_from_day || d <= p_.hang_until_day;
}

// Andelen ruter innen rack_open_reach rundt tomta uten trær og bygg (hjellen må stå på vind)
float Settlement::rack_open_share(int x, int y, int w, int h) const {
    const int r = p_.rack_open_reach, W = v_->w, H = v_->h;
    int open = 0, all = 0;
    for (int yy = y - r; yy < y + h + r; ++yy)
        for (int xx = x - r; xx < x + w + r; ++xx) {
            if (xx < 0 || yy < 0 || xx >= W || yy >= H || (xx >= x && xx < x + w && yy >= y && yy < y + h)) continue;
            ++all;
            const size_t i = static_cast<size_t>(yy) * W + xx;
            if (is_tree(objects_[i]) || occupied_[i] >= 0) continue;
            ++open;
        }
    return all > 0 ? static_cast<float>(open) / all : 0.f;
}

bool Settlement::fish_rack_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].fish_rack) return true;
    if (w < 0) w = types_[type].w;
    if (h < 0) h = types_[type].h;
    return rack_open_share(x, y, w, h) >= p_.rack_open;
}

// Daglig: tørking (regn teller mindre) og råte for fisk som ikke er tørr nok når sommeren kommer
void Settlement::fish_rack_day() {
    const float step = weather_ == Weather::Rain ? p_.stockfish_rain : 1.f;
    const bool rot_day = day_of_year() == p_.rack_rot_day;
    for (Building& b : buildings_) {
        if (b.state != BuildingState::Done || !types_[b.type].fish_rack || b.rack_fish <= 0) continue;
        b.rack_dry = std::min(static_cast<float>(p_.stockfish_days), b.rack_dry + step);
        if (rot_day && b.rack_dry < p_.rack_rot_share * p_.stockfish_days) {
            const int n = b.rack_fish - b.rack_out;   // det som er på vei ned, er alt tatt
            if (n > 0) {
                lost_[gi(Good::Fish)] += n;
                b.rack_fish -= n;
                events_.push_back({tick_, EventKind::FishRotted, b.id, n});
            }
            if (b.rack_fish <= 0) b.rack_dry = 0;
        }
    }
}

bool Settlement::rack_ready(const Building& b) const {
    return b.rack_fish > 0 && b.rack_dry >= static_cast<float>(p_.stockfish_days);
}

// Fisk fra et lager eller en fangstbu (fisk, ikke kjøtt) til hjellen med plass, i hengesesongen
bool Settlement::job_hang_fish(int id) {
    if (!hang_season()) return false;
    Agent& a = agents_[id];
    const int g = gi(Good::Fish), carry = goods_[g].carry;
    int rack = -1;
    float rack_d = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || !types_[b.type].fish_rack || b.unreachable_until > tick_) continue;
        if (rack_ready(b)) continue;   // tørr fisk henger: ta den ned først, ikke bland inn fersk
        if (b.rack_fish + b.rack_in >= rack_capacity(b)) continue;
        const float d = dist2c(a.x, a.y, b);
        if (rack < 0 || d < rack_d) { rack = b.id; rack_d = d; }
    }
    if (rack < 0) return false;
    int src = -1;
    float src_d = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        const BuildingType& t = types_[b.type];
        int avail = 0;
        if (is_store(b)) avail = b.stock[g] - b.stock_reserved_out[g];
        else if (t.fishery && t.catch_good() == Good::Fish) avail = b.fish_stack - b.fish_stack_reserved;
        if (avail <= 0) continue;
        const float d = dist2c(a.x, a.y, b);
        if (src < 0 || d < src_d) { src = b.id; src_d = d; }
    }
    if (src < 0) return false;
    // Maten må rekke uten fisken som henges (fisk på hjellen kan ikke spises)
    double food = 0;
    for (Good fg : kFoodGoods) food += static_cast<double>(goods_in_world(fg));
    for (const Building& b : buildings_) food -= b.rack_fish + b.rack_in;
    if (food < p_.rack_food_days * grain_per_day()) return false;
    Building& s = buildings_[src];
    Building& r = buildings_[rack];
    const bool store = is_store(s);
    const int avail = store ? s.stock[g] - s.stock_reserved_out[g] : s.fish_stack - s.fish_stack_reserved;
    const int n = std::min({carry, avail, rack_capacity(r) - r.rack_fish - r.rack_in});
    const int tile = n > 0 ? (store ? store_tile(s, a.x, a.y) : access_tile(s, a.x, a.y)) : -1;
    if (tile < 0 || access_tile(r, a.x, a.y) < 0) return false;
    (store ? s.stock_reserved_out[g] : s.fish_stack_reserved) += n;
    r.rack_in += n;
    a.job = Job{JobKind::HangFish, tile, src, rack, 0, 0, n, Good::Fish};
    request_path(id, tile);
    return true;
}

// Tørr fisk ned fra hjellen: 2 fisk blir 1 tørrfisk, som bæres til lager
bool Settlement::job_take_down_fish(int id) {
    Agent& a = agents_[id];
    const int carry = goods_[gi(Good::Stockfish)].carry;
    if (nearest_store(a.x, a.y, Good::Stockfish, goods_[gi(Good::Stockfish)].weight, false) < 0) return false;
    int rack = -1;
    float rack_d = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || !types_[b.type].fish_rack || b.unreachable_until > tick_) continue;
        if (!rack_ready(b) || b.rack_fish - b.rack_out <= 0) continue;
        const float d = dist2c(a.x, a.y, b);
        if (rack < 0 || d < rack_d) { rack = b.id; rack_d = d; }
    }
    if (rack < 0) return false;
    Building& r = buildings_[rack];
    const int n = std::min(2 * carry, r.rack_fish - r.rack_out);
    const int tile = access_tile(r, a.x, a.y);
    if (tile < 0) return false;
    r.rack_out += n;
    a.job = Job{JobKind::TakeDownFish, tile, rack, rack, 0, 0, n, Good::Fish};
    request_path(id, tile);
    return true;
}

void Settlement::arrive_fish_rack(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    const int g = gi(Good::Fish);
    if (j.kind == JobKind::HangFish && j.stage == 0) {   // ved kilden: ta fisken og gå til hjellen
        Building& s = buildings_[j.building];
        if (is_store(s)) { s.stock_reserved_out[g] -= j.amount; s.stock[g] -= j.amount; }
        else { s.fish_stack_reserved -= j.amount; s.fish_stack -= j.amount; }
        a.carry = j.amount;
        a.carry_good = Good::Fish;
        const int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
        if (tile < 0) {
            buildings_[j.dest_building].rack_in -= j.amount;
            j = Job{};
            if (!job_deliver(id)) end_job(id);
            return;
        }
        j.stage = 1;
        j.target = tile;
        request_path(id, tile);
        return;
    }
    Building& r = buildings_[j.dest_building];
    if (j.kind == JobKind::HangFish) {   // ved hjellen: heng fisken (snittet tørking blandes med den ferske)
        r.rack_in -= j.amount;
        const int old = r.rack_fish;
        r.rack_fish += a.carry;
        r.rack_dry = r.rack_fish > 0 ? r.rack_dry * old / r.rack_fish : 0.f;
        a.carry = 0;
        end_job(id);
        return;
    }
    // TakeDownFish: ta fisken ned og bær tørrfisken til lager
    r.rack_out -= j.amount;
    const int n = std::min(j.amount, r.rack_fish);
    r.rack_fish -= n;
    if (r.rack_fish <= 0) r.rack_dry = 0;
    const int dried = n / 2;
    consumed_[g] += 2 * dried;
    lost_[g] += n % 2;   // en odde siste fisk blir ikke til noe
    produced_[gi(Good::Stockfish)] += dried;
    a.carry = dried;
    a.carry_good = Good::Stockfish;
    j = Job{};
    if (dried <= 0 || !job_deliver(id)) end_job(id);
}

void Settlement::release_fish_rack(const Job& j) {
    const int g = gi(Good::Fish);
    if (j.kind == JobKind::HangFish) {
        if (j.stage == 0) {
            Building& s = buildings_[j.building];
            if (is_store(s)) s.stock_reserved_out[g] -= j.amount;
            else s.fish_stack_reserved -= j.amount;
        }
        buildings_[j.dest_building].rack_in -= j.amount;
    } else if (j.kind == JobKind::TakeDownFish) {
        buildings_[j.dest_building].rack_out -= j.amount;
    }
}

void Settlement::rebuild_fish_rack_reservations() {
    for (Building& b : buildings_) b.rack_in = b.rack_out = 0;
    for (const Agent& a : agents_) {
        if (a.state == AgentState::Dead) continue;
        const Job& j = a.job;
        if (j.dest_building < 0 || j.dest_building >= static_cast<int>(buildings_.size())) continue;
        if (j.kind == JobKind::HangFish) buildings_[j.dest_building].rack_in += j.amount;
        else if (j.kind == JobKind::TakeDownFish) buildings_[j.dest_building].rack_out += j.amount;
    }
}

void Settlement::debug_set_fish_rack(int building, int fish, float dry) {
    Building& b = buildings_[building];
    produced_[gi(Good::Fish)] += fish - b.rack_fish;
    b.rack_fish = fish;
    b.rack_dry = dry;
}

}  // namespace sots
