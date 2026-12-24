// M73 fase B: store ting krever hest og vogn på sammenhengende vei, eller slede på snø. Plassen på en reise måles i `load`.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

bool Settlement::is_heavy(Good g) const {
    const Freight f = goods_[gi(g)].freight;
    return f == Freight::Pack || f == Freight::Cart || f == Freight::Roll;
}

// Full fart til 1 m snø, så jevnt ned til 0 ved 2 m
float Settlement::horse_speed() const {
    return std::clamp((p_.horse_stop_snow - snow_cm_) / (p_.horse_stop_snow - p_.horse_slow_snow), 0.f, 1.f);
}

bool Settlement::sled_on() const {
    return snow_cm_ >= p_.sled_snow && snow_cm_ < p_.horse_start_snow && animals_total(Animal::Horse) > 0;
}

Settlement::Lot Settlement::lot_of(const Building& b) const { return {b.x, b.y, b.w, b.h}; }

// Veinettene innen heavy_reach ruter fra fotavtrykket: det siste stykket kan store ting bæres
std::vector<int> Settlement::roads_near(const Lot& a) const {
    std::vector<int> out;
    if (track_.size() == 0) return out;
    label_roads();
    const int r = p_.heavy_reach;
    for (int y = std::max(0, a.y - r); y < std::min(track_.h, a.y + a.h + r); ++y)
        for (int x = std::max(0, a.x - r); x < std::min(track_.w, a.x + a.w + r); ++x)
            if (const int c = road_comp_(x, y); c >= 0 && std::find(out.begin(), out.end(), c) == out.end()) out.push_back(c);
    return out;
}

bool Settlement::share_road(const Lot& a, const Lot& b) const {
    const std::vector<int> near_a = roads_near(a), near_b = roads_near(b);
    return std::any_of(near_a.begin(), near_a.end(), [&](int c) { return std::find(near_b.begin(), near_b.end(), c) != near_b.end(); });
}

// Redskapen for en stor ting mellom to steder i dalen; carry 0 = går ikke. owned: regn med alt bygda eier, også det som er ute
Settlement::Haul Settlement::heavy_haul(Good g, const Lot& a, const Lot& b, bool owned) const {
    const Haul none{kVehicleNone, 0};
    const Freight f = goods_[gi(g)].freight;
    if (snow_cm_ >= p_.horse_start_snow || (owned ? animals_total(Animal::Horse) : horses_free()) <= 0) return none;
    auto have = [&](Good vehicle, uint8_t kind) { return stock_in_stores(vehicle) - (owned ? 0 : vehicles_in_use(kind)) > 0; };
    const int big = std::max(1, p_.market_cart / load_of(g));
    if (snow_cm_ >= p_.sled_snow) return ice_unsafe_ && !owned ? none : Haul{kVehicleSled, big};   // tunge lass aldri på usikker is
    if (f == Freight::Pack && have(Good::PackSaddle, kVehiclePack)) return {kVehiclePack, std::max(1, p_.market_pack / load_of(g))};
    if (f != Freight::Roll && !have(Good::Cart, kVehicleCart)) return none;
    if (!share_road(a, b)) return none;
    return f == Freight::Roll ? Haul{kVehicleLead, 1} : Haul{kVehicleCart, big};
}

// Nærmeste lager med plass som den store tingen kan kjøres til
std::pair<int, Settlement::Haul> Settlement::heavy_store(Good g, const Lot& from, bool owned) const {
    int best = -1;
    Haul haul{kVehicleNone, 0};
    float best_d = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || !is_store(b) || !store_takes(b, g) || b.unreachable_until > tick_) continue;
        if (store_free(b) < goods_[gi(g)].weight) continue;
        const float dx = b.x + b.w * 0.5f - from.x - from.w * 0.5f, dy = b.y + b.h * 0.5f - from.y - from.h * 0.5f, d = dx * dx + dy * dy;
        if (best >= 0 && d >= best_d) continue;
        const Haul h = heavy_haul(g, from, lot_of(b), owned);
        if (h.carry <= 0) continue;
        best = b.id;
        best_d = d;
        haul = h;
    }
    return {best, haul};
}

// Hva som mangler for å få en stor ting herfra og til et lager i dalen (HeavyMissing-biter)
int Settlement::heavy_missing_home(Good g, const Lot& from) const {
    if (!is_heavy(g)) return 0;
    int m = 0;
    const Freight f = goods_[gi(g)].freight;
    if (animals_total(Animal::Horse) <= 0) m |= kMissHorse;
    if (snow_cm_ >= p_.horse_start_snow) m |= kMissDeepSnow;
    bool room = false, road = false;
    const bool snow = snow_cm_ >= p_.sled_snow, saddle = f == Freight::Pack && stock_in_stores(Good::PackSaddle) > 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || !is_store(b) || !store_takes(b, g) || store_free(b) < goods_[gi(g)].weight) continue;
        room = true;
        if (snow || saddle || share_road(from, lot_of(b))) { road = true; break; }
    }
    if (!room) m |= kMissRoom;
    else if (!road) m |= kMissStoreRoad;
    if (!snow && !saddle && f != Freight::Roll && stock_in_stores(Good::Cart) <= 0) m |= kMissVehicle;
    return m;
}

// Hva som mangler for å kjøpe varen hos stedet og få den hjem. 0 = alt er på plass (eller varen kan bæres)
int Settlement::heavy_missing(Good g, const TownLink* l, bool sea) const {
    if (!is_heavy(g)) return 0;
    const std::vector<int> place = cargo_place(sea);
    if (place.empty()) return kMissStoreRoad;
    int m = heavy_missing_home(g, lot_of(buildings_[place[0]]));
    if (sea) return quay() < 0 ? m | kMissQuay : m;
    const bool saddle = goods_[gi(g)].freight == Freight::Pack && stock_in_stores(Good::PackSaddle) > 0;
    if (snow_cm_ >= p_.sled_snow || saddle) return m;
    if (!market_road()) m |= kMissValleyRoad;
    if (!l || !l->road) m |= kMissTownRoad;
    return m;
}

// M73 fase E: lageret veien mangler til, eller enden av veinettet ved bua som er nærmest dalkanten
int Settlement::road_break(bool sea, int missing) const {
    const std::vector<int> place = cargo_place(sea);
    if (place.empty()) return -1;
    const Building& a = buildings_[place[0]];
    const int at = (a.y + a.h / 2) * cost_.w + a.x + a.w / 2;
    if (missing & kMissStoreRoad) {
        int best = at;
        float best_d = 0;
        for (const Building& b : buildings_) {
            if (b.state != BuildingState::Done || b.merged || !is_store(b)) continue;
            const float d = std::hypot(b.x - a.x, b.y - a.y);
            if (best == at || d < best_d) { best = (b.y + b.h / 2) * cost_.w + b.x + b.w / 2; best_d = d; }
        }
        return best;
    }
    if (!(missing & kMissValleyRoad)) return -1;
    const int exit = market_exit_tile();
    const std::vector<int> near = roads_near(lot_of(a));
    if (exit < 0 || near.empty()) return at;
    int best = at;
    float best_d = std::hypot(at % cost_.w - exit % cost_.w, at / cost_.w - exit / cost_.w);
    for (int i = 0; i < static_cast<int>(road_comp_.size()); ++i) {
        if (road_comp_[i] < 0 || std::find(near.begin(), near.end(), road_comp_[i]) == near.end()) continue;
        const float d = std::hypot(i % cost_.w - exit % cost_.w, i / cost_.w - exit / cost_.w);
        if (d < best_d) { best = i; best_d = d; }
    }
    return best;
}

int Settlement::heavy_waiting(const Building& b) const {
    int m = 0;
    for (int k = 0; k < kGoodCount; ++k)
        if (b.cargo_in[k] > 0) m |= heavy_missing_home(static_cast<Good>(k), lot_of(b));
    return m;
}

std::vector<int> Settlement::near_roads() const {
    std::vector<int> out;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || b.merged) continue;
        if (!is_store(b) && !cargo_site(b) && types_[b.type].housing <= 0) continue;
        if (!roads_near(lot_of(b)).empty()) out.push_back(b.id);
    }
    return out;
}

// ---- Plassen på en reise ----

int Settlement::fits(const Space& s, Good g) const {
    const int n = load_of(g);
    switch (goods_[gi(g)].freight) {
        case Freight::Walk: return 1 << 20;
        case Freight::Roll: return s.lead + s.flat / n;
        case Freight::Cart: return s.cart / n + s.flat / n;
        case Freight::Pack: return s.pack / n + s.cart / n + s.flat / n;
        default: return s.foot / n + s.pack / n + s.cart / n + s.flat / n;
    }
}

// Småvarer på ryggen først, så på kløvhestene, så i vogna: de store tingene trenger vogna
void Settlement::fill(Space& s, Good g, int count) const {
    const int n = load_of(g);
    const Freight f = goods_[gi(g)].freight;
    if (f == Freight::Walk) return;
    if (f == Freight::Roll) {
        const int m = std::min(count, s.lead);
        s.lead -= m;
        s.flat -= (count - m) * n;
        return;
    }
    auto put = [&](int& part) {
        const int m = std::min(count, part / n);
        part -= m * n;
        count -= m;
    };
    if (f == Freight::Hand) put(s.foot);
    if (f != Freight::Cart) put(s.pack);
    put(s.cart);
    put(s.flat);
}

// Skipet tar alt når det ligger ved en kai; ellers ros varene i land i båt
Settlement::Space Settlement::ship_space() const {
    Space s;
    (quay() >= 0 ? s.flat : s.foot) = ship_capacity();
    return s;
}

// Følget som kan dra nå. owned: med alle hestene og redskapen hjemme
Settlement::Team Settlement::market_team(bool owned) const {
    Team t;
    if (snow_cm_ >= p_.horse_start_snow) return t;
    int horses = std::min(p_.market_horses, owned ? animals_total(Animal::Horse) : horses_free());
    if (horses <= 0) return t;
    if (snow_cm_ >= p_.sled_snow) { t.sleds = horses; return t; }
    auto have = [&](Good g, uint8_t kind) { return static_cast<int>(stock_in_stores(g)) - (owned ? 0 : vehicles_in_use(kind)); };
    const int k = trade_partner(false);
    const bool road = k >= 0 && links_[k].road && market_road();
    if (road) t.carts = std::clamp(have(Good::Cart, kVehicleCart), 0, horses);
    t.packs = std::clamp(have(Good::PackSaddle, kVehiclePack), 0, horses - t.carts);
    // En ledig hest går med for å trekke ei ny vogn hjem
    const int c = gi(Good::Cart);
    if (road && t.packs == 0 && horses > t.carts && trade_mode_[c] == kTradeBuy &&
        stock_in_stores(Good::Cart) + goods_coming(Good::Cart) < trade_level_[c] && trade_credit_ >= trade_buy_price(Good::Cart, &links_[k]))
        t.leads = 1;
    return t;
}

int Settlement::team_room(const Team& t) const {
    return p_.market_foot + (t.carts + t.sleds) * p_.market_cart + t.packs * p_.market_pack;
}

// home: plassen på hjemveien. Har det tint mens sleden er borte, tar den ikke med store ting
Settlement::Space Settlement::team_space(const Team& t, bool home) const {
    Space s;
    s.foot = p_.market_foot;
    s.pack = t.packs * p_.market_pack;
    s.cart = t.carts * p_.market_cart;
    s.lead = t.packs + t.leads;
    (home && snow_cm_ < p_.sled_snow ? s.foot : s.flat) += t.sleds * p_.market_cart;
    return s;
}

// ---- Dyp snø ----

// Over horse_stop_snow kommer ikke hesten fram: lasset settes igjen der det står, og folk går hjem
void Settlement::deep_snow_day() {
    if (snow_cm_ < p_.horse_stop_snow) return;
    for (size_t i = 0; i < agents_.size(); ++i) {
        Agent& a = agents_[i];
        if (a.state == AgentState::Dead || a.job.vehicle == kVehicleNone) continue;
        if ((a.job.kind == JobKind::Market || a.job.kind == JobKind::Aid) && a.job.stage == 2) continue;   // utenfor dalen: venter der til føret er bedre
        if (a.job.kind == JobKind::Market) market_next_ = day_number() + p_.market_every_days;
        release_job(a);   // reisen legger lasset fra seg selv
        if (a.carry > 0) {
            Goods load{};
            load[gi(a.carry_good)] = a.carry;
            drop_load(static_cast<int>(std::floor(a.y)) * cost_.w + static_cast<int>(std::floor(a.x)), load);
            a.carry = 0;
        }
        end_job(static_cast<int>(i));
    }
}

// Store ting som er kommet, men ikke kan kjøres til noe lager: si fra én gang per vare
void Settlement::heavy_day() {
    for (int k = 0; k < kGoodCount; ++k) {
        const Good g = static_cast<Good>(k);
        if (!is_heavy(g)) continue;
        int missing = 0;
        for (const Building& b : buildings_)
            if (b.cargo_in[k] > 0) missing |= heavy_missing_home(g, lot_of(b));
        for (const Dropped& d : dropped_)
            if (d.load[k] > 0) missing |= heavy_missing_home(g, {d.tile % cost_.w, d.tile / cost_.w, 1, 1});
        const uint32_t bit = 1u << k;
        if (missing == 0) { heavy_warned_ &= ~bit; continue; }
        if (heavy_warned_ & bit) continue;
        heavy_warned_ |= bit;
        events_.push_back({tick_, EventKind::HeavyWaiting, k, missing});
    }
}

}  // namespace sots
