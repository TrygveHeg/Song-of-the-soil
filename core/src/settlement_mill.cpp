// Song Of The Soil - vannkraft: kvernhus (M26, korn → mel) og sagbruk (M27, tømmer → bord). Står ved en bekk med
// fall; arbeiderne henter varen fra lageret, og vasshjulet gjør jobben.
// Vannkraften i en elverute er vannføring × helning; kvernhuset får den sterkeste elveruta innen 1 rute.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"
#include "sots/valley.hpp"

namespace sots {

float Settlement::waterpower_at(int x, int y) const {
    if (x < 0 || y < 0 || x >= v_->w || y >= v_->h) return 0.f;
    const size_t i = static_cast<size_t>(y) * v_->w + x;
    if (!v_->river[i]) return 0.f;
    return v_->flow[i] * v_->slope[i];
}

float Settlement::mill_power(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return 0.f;
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    float best = 0.f;
    for (int yy = y - 1; yy <= y + h; ++yy)
        for (int xx = x - 1; xx <= x + w; ++xx) best = std::max(best, waterpower_at(xx, yy));
    return best;
}

bool Settlement::mill_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].mill || !types_[type].mill_water) return true;
    return mill_power(type, x, y, w, h) >= p_.mill_min_power;
}

bool Settlement::mill_frozen() const { return season() == Season::Winter; }

bool Settlement::mill_stopped(const Building& b) const { return types_[b.type].mill_water && mill_frozen(); }

// M28: jernverktøy. Verktøyet slites av alle voksne; hele jern tas fra lagrene. Finnes det jern på lager, har bygda verktøy.
int64_t Settlement::iron_in_stores() const {
    int64_t n = 0;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done) n += b.stock[gi(Good::Iron)] - b.stock_reserved_out[gi(Good::Iron)];
    return n;
}

void Settlement::tools_day() {
    if (tools_on_) {
        int adults = 0;
        for (const Person& p : founders_.people)
            if (!p.dead && life_age(p.id) >= p_.work_age_min) ++adults;
        tool_wear_acc_ += adults * p_.tool_wear;
        for (Building& b : buildings_) {
            if (tool_wear_acc_ < 1.f) break;
            if (b.state != BuildingState::Done) continue;
            const int k = gi(Good::Iron);
            while (tool_wear_acc_ >= 1.f && b.stock[k] - b.stock_reserved_out[k] > 0) {
                --b.stock[k];
                ++consumed_[k];
                tool_wear_acc_ -= 1.f;
            }
        }
        tool_wear_acc_ = std::min(tool_wear_acc_, 1.f);   // uten jern på lager slites ikke mer
    }
    const bool on = iron_in_stores() > 0;
    if (on != tools_on_) events_.push_back({tick_, on ? EventKind::ToolsOn : EventKind::ToolsOff, 0, 0});
    tools_on_ = on;
}

bool Settlement::job_mill(int id, Building& b) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || mill_stopped(b)) return false;
    // 1. Male/sage: nok inne som ikke er under arbeid, og plass i stakken
    if (b.mill_in_stock - b.grind_reserved * t.mill_batch >= t.mill_batch &&
        b.mill_stack + (b.grind_reserved + 1) * t.mill_yield <= t.stack_capacity) {
        const int tile = access_tile(b, a.x, a.y);
        if (tile >= 0) {
            ++b.grind_reserved;
            a.job = Job{JobKind::Grind, tile, b.id, -1, 0, 1};
            request_path(id, tile);
            return true;
        }
    }
    // 2. Hente varen fra nærmeste lager (en full bør, eller det som får plass)
    const int room = t.mill_in_capacity - b.mill_in_stock - b.mill_in_reserved;
    if (room <= 0) return false;
    const int g = gi(t.mill_in);
    const int s = nearest_store(a.x, a.y, t.mill_in, 0, true);
    if (s < 0) return false;
    Building& st = buildings_[s];
    const int n = std::min({goods_[g].carry, room, st.stock[g] - st.stock_reserved_out[g]});
    const int tile = n > 0 ? store_tile(st, a.x, a.y) : -1;
    if (tile < 0 || access_tile(b, a.x, a.y) < 0) return false;
    st.stock_reserved_out[g] += n;
    b.mill_in_reserved += n;
    a.job = Job{JobKind::FetchToMill, tile, s, b.id, 0, 0, n, t.mill_in};
    request_path(id, tile);
    return true;
}

}  // namespace sots
