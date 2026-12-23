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
int64_t Settlement::stock_in_stores(Good g) const {
    int64_t n = 0;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done) n += b.stock[gi(g)] - b.stock_reserved_out[gi(g)];
    return n;
}

namespace {
// Tar hele enheter av varen fra lagrene så lenge acc >= 1 (M28 verktøy, M30 klær)
void wear_out(std::vector<Building>& buildings, Good g, float& acc, std::array<int64_t, kGoodCount>& consumed) {
    const int k = gi(g);
    for (Building& b : buildings) {
        if (acc < 1.f) break;
        if (b.state != BuildingState::Done) continue;
        while (acc >= 1.f && b.stock[k] - b.stock_reserved_out[k] > 0) {
            --b.stock[k];
            ++consumed[k];
            acc -= 1.f;
        }
    }
    acc = std::min(acc, 1.f);   // uten varen på lager slites ikke mer
}
}  // namespace

// M30: klær slites på kalde dager av alle som bor i bygda
void Settlement::clothes_day() {
    if (clothes_on_ && cold() > 0) {
        clothes_wear_acc_ += alive_count() * p_.clothes_wear;
        wear_out(buildings_, Good::Clothes, clothes_wear_acc_, consumed_);
    }
    const bool on = stock_in_stores(Good::Clothes) > 0;
    if (on != clothes_on_) events_.push_back({tick_, on ? EventKind::ClothesOn : EventKind::ClothesOff, 0, 0});
    clothes_on_ = on;
}

// M61: vogner og kløvsaler slites av å være i bruk
void Settlement::vehicle_day() {
    cart_wear_acc_ += vehicles_in_use(kVehicleCart) * p_.cart_wear;
    pack_wear_acc_ += vehicles_in_use(kVehiclePack) * p_.pack_wear;
    wear_out(buildings_, Good::Cart, cart_wear_acc_, consumed_);
    wear_out(buildings_, Good::PackSaddle, pack_wear_acc_, consumed_);
}

void Settlement::tools_day() {
    if (tools_on_) {
        int adults = 0;
        for (const Person& p : founders_.people)
            if (!p.dead && life_age(p.id) >= p_.work_age_min) ++adults;
        tool_wear_acc_ += adults * p_.tool_wear * (has_done(&BuildingType::smithy) ? p_.smithy_wear : 1.f);   // M45: smie
        wear_out(buildings_, fine_tools_ ? Good::HandTools : Good::Iron, tool_wear_acc_, consumed_);   // M65: smidd verktøy først
    }
    fine_tools_ = stock_in_stores(Good::HandTools) > 0;
    const bool on = fine_tools_ || stock_in_stores(Good::Iron) > 0;
    if (on != tools_on_) events_.push_back({tick_, on ? EventKind::ToolsOn : EventKind::ToolsOff, 0, 0});
    tools_on_ = on;
}

// M65: hesteskoene slites av hestene som går med dem
void Settlement::shoe_day() {
    shoe_wear_acc_ += horses_shod() * p_.shoe_wear;
    wear_out(buildings_, Good::Horseshoes, shoe_wear_acc_, consumed_);
}

bool Settlement::smith_wants(Good g) const {
    if (trade_mode_[gi(g)] == kTradeSell) return true;
    const int64_t have = goods_in_world(g);
    if (g == Good::Horseshoes) return have < animals_total(Animal::Horse);
    int adults = 0;
    for (const Person& p : founders_.people)
        if (!p.dead && life_age(p.id) >= p_.work_age_min) ++adults;
    return have < std::max(p_.tools_least, (adults + p_.tools_per - 1) / p_.tools_per);
}

bool Settlement::job_mill(int id, Building& b) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || mill_stopped(b)) return false;
    const int ex = mill_extra_of(b);   // M49: kull i blesterovnen
    // M61: vognmakeren og salmakeren lager ikke mer enn én per hest (og én på lager), utenom det som selges
    if ((t.mill_out == Good::Cart || t.mill_out == Good::PackSaddle) && trade_mode_[gi(t.mill_out)] != kTradeSell &&
        goods_in_world(t.mill_out) + b.grind_reserved >= std::max(1, animals_total(Animal::Horse)))
        return false;
    // M65: smeden velger hva hun lager når stakken er tom: verktøy til bygda har nok, så hestesko
    if (t.mill_two && b.grind_reserved == 0) {
        if (b.mill_stack == 0) b.mill_out_good = smith_wants(t.mill_out) || !smith_wants(t.mill_out2) ? t.mill_out : t.mill_out2;
        if (!smith_wants(b.mill_out_good)) return false;
    }
    // 1. Male/sage: nok inne som ikke er under arbeid, og plass i stakken
    if (b.mill_in_stock - b.grind_reserved * t.mill_batch >= t.mill_batch &&
        b.mill_extra_stock - b.grind_reserved * ex >= ex &&
        b.mill_stack + (b.grind_reserved + 1) * mill_yield_of(b) <= t.stack_capacity) {
        const int tile = access_tile(b, a.x, a.y);
        if (tile >= 0) {
            ++b.grind_reserved;
            a.job = Job{JobKind::Grind, tile, b.id, -1, 0, 1};
            request_path(id, tile);
            return true;
        }
    }
    // 2. Hente varen fra nærmeste lager (en full bør, eller det som får plass). M49: tilleggsvaren (kull) hentes
    //    når den ligger etter hovedvaren i forholdet batch : ex
    const int room = t.mill_in_capacity - b.mill_in_stock - b.mill_in_reserved;
    if (ex > 0) {
        const int ex_room = ex * std::max(1, t.mill_in_capacity / std::max(1, t.mill_batch)) - b.mill_extra_stock - b.mill_extra_reserved;
        const bool behind = static_cast<int64_t>(b.mill_extra_stock + b.mill_extra_reserved) * t.mill_batch <
                            static_cast<int64_t>(b.mill_in_stock + b.mill_in_reserved) * ex;
        if (ex_room > 0 && (behind || room <= 0) &&
            fetch_to_mill(id, b, t.mill_extra, ex_room, &Building::mill_extra_reserved))
            return true;
    }
    if (room <= 0) return false;
    // M31: tom vevstue velger på nytt – lin om det finnes på lager, ellers ull
    if (t.mill_alt && b.mill_in_stock == 0 && b.mill_in_reserved == 0 && b.grind_reserved == 0)
        b.mill_in_good = stock_in_stores(t.mill_in) > 0 ? t.mill_in
                       : stock_in_stores(t.mill_in2) > 0 ? t.mill_in2
                       : t.mill_alt3 && stock_in_stores(t.mill_in3) > 0 ? t.mill_in3 : t.mill_in;   // M35: skinn sist
    return fetch_to_mill(id, b, b.mill_in_good, room, &Building::mill_in_reserved);
}

bool Settlement::fetch_to_mill(int id, Building& b, Good want, int room, int Building::*reserved) {
    Agent& a = agents_[id];
    const int g = gi(want);
    const int s = nearest_store(a.x, a.y, want, 0, true);
    if (s < 0) return false;
    Building& st = buildings_[s];
    const Haul haul = haul_for(want, st.x + st.w * 0.5f, st.y + st.h * 0.5f, b.x + b.w * 0.5f, b.y + b.h * 0.5f);   // M61
    const int n = std::min({haul.vehicle ? haul.carry : goods_[g].carry, room, st.stock[g] - st.stock_reserved_out[g]});
    const int tile = n > 0 ? store_tile(st, a.x, a.y) : -1;
    if (tile < 0 || access_tile(b, a.x, a.y) < 0) return false;
    st.stock_reserved_out[g] += n;
    b.*reserved += n;
    a.job = Job{JobKind::FetchToMill, tile, s, b.id, 0, 0, n, want};
    if (n > goods_[g].carry) a.job.vehicle = haul.vehicle;
    request_path(id, tile);
    return true;
}

}  // namespace sots
