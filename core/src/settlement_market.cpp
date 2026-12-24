// M62: handel med tettstedene på kontinentet. Sjøveien går med dampskipet til handelsbua ved havet (merchant_visit i
// settlement_trade.cpp); her er landeveien: en voksen laster ved bua, reiser til dalkanten, er borte noen dager og
// kommer hjem med det som ble kjøpt. Prisene avhenger av hva stedet trenger og har mye av.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

int Settlement::trade_partner(bool sea, bool usual) const {   // usual: det faste stedet, uansett valget nå (v1.05)
    const int want = usual ? -1 : sea ? partner_sea_ : partner_land_;
    int first = -1;
    for (size_t i = 0; i < v_->links.size(); ++i) {
        if (v_->links[i].sea != sea || !link_open(v_->links[i])) continue;
        if (v_->links[i].town == want) return static_cast<int>(i);
        const bool village = v_->links[i].info.kind == kTownSettlement;
        if (first < 0 || (!village && v_->links[first].info.kind == kTownSettlement)) first = static_cast<int>(i);   // M63: helst et tettsted
    }
    return first;
}

void Settlement::command_set_partner(int link) { commands_.push_back({CommandKind::SetPartner, link, 0, 0}); }

bool Settlement::land_post(const Building& b) const {
    if (!types_[b.type].trade) return false;
    const int r = p_.trade_sea_reach;
    for (int y = b.y - r; y < b.y + b.h + r; ++y)
        for (int x = b.x - r; x < b.x + b.w + r; ++x)
            if (v_->ocean.inside(x, y) && v_->ocean(x, y)) return false;
    return true;
}

int Settlement::trade_post_of(bool sea) const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].trade && land_post(b) != sea) return b.id;
    return -1;
}

const TownLink* Settlement::price_link() const {
    bool sea = trade_post_of(true) >= 0;
    if (!sea && trade_post_of(false) < 0) sea = trade_partner(false) < 0;   // ingen bu ennå: det bygda kan nå
    const int l = trade_partner(sea);
    return l >= 0 ? &v_->links[l] : nullptr;
}

float Settlement::town_price(Good g, bool selling, const TownLink* l) const {
    if (!l) return 1.f;
    const uint32_t b = 1u << gi(g);
    float f = (link_wants(*l) & b) ? p_.town_wants : (link_makes(*l) & b) ? p_.town_makes : 1.f;
    if (selling && (l->info.services & kServiceBank)) f *= p_.bank_bonus;
    return f;
}

void Settlement::note_town(const TownLink* l) {
    if (l) town_visits_[l->town] = day_number();
}

int Settlement::town_services() const {
    int s = 0;
    for (const TownLink& l : v_->links) {
        auto it = town_visits_.find(l.town);
        if (it != town_visits_.end() && day_number() - it->second <= p_.service_days) s |= l.info.services;
    }
    return s;
}

// Framkommelig rute på dalkanten i bygdas område, nærmest der veien til stedet går ut; helst en rute med vei
int Settlement::market_exit_tile(bool usual) const {
    const int k = trade_partner(false, usual);
    if (k < 0) return -1;
    const TownLink& l = v_->links[k];
    const int W = cost_.w, H = cost_.h;
    const float ex = l.exit_x * (W - 1), ey = l.exit_y * (H - 1);
    int best = -1;
    float best_d = 0;
    auto consider = [&](int x, int y) {
        if (!passable(x, y) || regions_(x, y) != home_region_) return;
        const float dx = x - ex, dy = y - ey;
        const float d = std::sqrt(dx * dx + dy * dy) - (track_(x, y) == kTrackRoad ? 60.f : 0.f);
        if (best < 0 || d < best_d) { best = y * W + x; best_d = d; }
    };
    for (int x = 0; x < W; ++x) { consider(x, 0); consider(x, H - 1); }
    for (int y = 0; y < H; ++y) { consider(0, y); consider(W - 1, y); }
    return best;
}

bool Settlement::market_road(bool usual) const {
    const int post = trade_post_of(false), exit = market_exit_tile(usual);
    if (post < 0 || exit < 0) return false;
    const Building& b = buildings_[post];
    const int a = road_component(b.x + b.w * 0.5f, b.y + b.h * 0.5f, p_.trade_road_reach + std::max(b.w, b.h) / 2 + 1);
    return a >= 0 && a == road_component(exit % cost_.w + 0.5f, exit / cost_.w + 0.5f, p_.cart_reach);
}

int Settlement::market_capacity(int* carts, int* packs) const {
    const int horses = std::min(p_.market_horses, horses_free());
    const int c = market_road() ? std::clamp(static_cast<int>(stock_in_stores(Good::Cart)) - vehicles_in_use(kVehicleCart), 0, horses) : 0;
    const int s = std::clamp(static_cast<int>(stock_in_stores(Good::PackSaddle)) - vehicles_in_use(kVehiclePack), 0, horses - c);
    if (carts) *carts = c;
    if (packs) *packs = s;
    return p_.market_foot + c * p_.market_cart + s * p_.market_pack;
}

int Settlement::market_capacity_full() const {
    const int horses = std::min(p_.market_horses, animals_total(Animal::Horse));
    const int c = std::clamp(static_cast<int>(stock_in_stores(Good::Cart)), 0, horses);
    const int s = std::clamp(static_cast<int>(stock_in_stores(Good::PackSaddle)), 0, horses - c);
    return p_.market_foot + c * p_.market_cart + s * p_.market_pack;
}

int Settlement::market_days() const {
    const int k = trade_partner(false);
    if (k < 0) return 0;
    return std::min(p_.market_days_max, static_cast<int>(std::lround(p_.market_days_base + p_.market_days_per_km * v_->links[k].cost)));
}

int Settlement::market_traveller() const {
    for (size_t i = 0; i < agents_.size(); ++i)
        if (agents_[i].job.kind == JobKind::Market) return static_cast<int>(i);
    return -1;
}

bool Settlement::on_market_trip(int id) const {
    const Job& j = agents_[id].job;
    return j.kind == JobKind::Market && j.stage >= 1;
}

// Verdt en tur: nok å selge, noe å kjøpe for pengene, eller hester bestilt og betalt
bool Settlement::market_wanted() const {
    const int k = trade_partner(false);
    if (k < 0) return false;
    if (order_waiting(v_->links[k])) return true;   // v1.06
    const std::vector<int> place = cargo_place(false);
    int64_t surplus = 0, waiting = 0;   // M73: båret til bua / fortsatt på lager
    bool errand = horse_order_ > 0 && trade_credit_ >= horse_buy_price();
    for (int g = 0; g < kGoodCount; ++g) {
        const Good good = static_cast<Good>(g);
        const int64_t stock = stock_in_stores(good);
        if (trade_mode_[g] == kTradeSell) {
            surplus += cargo_out_free(place, good);
            waiting += std::max<int64_t>(0, stock - trade_level_[g]);
        }
        if (trade_mode_[g] == kTradeBuy && stock + goods_coming(good) < trade_level_[g] &&
            trade_credit_ >= trade_buy_price(good, &v_->links[k]))
            errand = true;
    }
    if (surplus >= p_.market_min_goods) return true;
    // Et ærend alene: vent litt på varene som skal bæres til bua, så turen ikke går tom
    return errand && (waiting < p_.market_min_goods || day_number() >= market_next_ + p_.cargo_wait_days);
}

bool Settlement::job_market(int id) {
    if (day_number() < market_next_) return false;
    const int p = trade_post_of(false);
    if (p < 0 || market_traveller() >= 0) return false;
    if (pregnant(id) || sick(id) || !market_wanted()) return false;
    Agent& a = agents_[id];
    const Building& post = buildings_[p];
    const int tile = access_tile(post, a.x, a.y);
    if (tile < 0 || market_exit_tile() < 0 || region_at(a.x, a.y) != home_region_) {
        market_next_ = day_number() + 2;   // prøv igjen om litt
        return false;
    }
    a.job = Job{JobKind::Market, tile, post.id, -1, 0, 0};
    request_path(id, tile);
    return true;
}

void Settlement::arrive_market(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    const int k = trade_partner(false);
    if (j.stage == 0) {   // ved bua: lass på
        const int exit = market_exit_tile();
        if (buildings_[j.building].state != BuildingState::Done || k < 0 || exit < 0) { end_job(id); return; }
        int carts = 0, packs = 0;
        j.amount = market_capacity(&carts, &packs);
        j.vehicle = carts > 0 ? kVehicleCart : packs > 0 ? kVehiclePack : kVehicleNone;
        j.team = static_cast<uint8_t>(carts + 16 * packs);
        load_trip(id, v_->links[k], j.amount);   // M73: varene er med på reisen
        j.stage = 1;
        j.target = exit;
        request_path(id, exit);
    } else if (j.stage == 1) {   // ute av dalen
        j.stage = 2;
        a.state = AgentState::Working;
        j.ticks_left = static_cast<int>(std::lround(market_days() * ticks_per_day() / (j.vehicle ? p_.market_ride : 1.f)));
    } else {   // hjemme igjen
        const Trip* t = trip_of(id);
        const int sold = t ? t->sold : 0, bought = t ? t->bought : 0;
        if (t) {   // M73: lasset settes av ved bua, eller der hun står om bua er borte
            Building& post = buildings_[j.building];
            if (post.state == BuildingState::Done) for (int g = 0; g < kGoodCount; ++g) post.cargo_in[g] += t->load[g];
            else drop_load(static_cast<int>(a.y) * cost_.w + static_cast<int>(a.x), t->load);
            end_trip(id);
        }
        ++trade_visits_;
        events_.push_back({tick_, EventKind::MarketTrip, sold, bought});
        deliver_horses();
        maybe_epidemic();   // M51: smitten kan følge med hjem
        market_next_ = day_number() + p_.market_every_days;
        end_job(id);
    }
}

// M73: laster det stedet vil ha: oppdragene først, så varene satt til «selg»
void Settlement::load_trip(int id, const TownLink& l, int capacity) {
    Trip t;
    t.id = id;
    t.town = l.town;
    const std::vector<int> place = cargo_place(false);
    int left = capacity;
    auto load = [&](Good g, int64_t want) {
        const int n = cargo_take(place, g, static_cast<int>(std::min<int64_t>(want, left)));
        t.load[gi(g)] += n;
        left -= n;
    };
    for (const TownOrder& o : orders_)
        if (o.accepted && o.town == l.town) load(o.good, o.amount - o.done);
    std::array<int, kGoodCount> order{};   // det mest verdifulle først: lasset er lite
    for (int k = 0; k < kGoodCount; ++k) order[k] = k;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return goods_[a].value > goods_[b].value; });
    for (int k : order) {
        if (left <= 0) break;
        if (trade_mode_[k] != kTradeSell) continue;
        int64_t want = capacity;
        if (l.info.kind == kTownSettlement) {
            const VillageMarket* m = village_market(l);
            want = m ? m->demand[k] : 0;
        }
        if (want > 0) load(static_cast<Good>(k), want);
    }
    end_trip(id);
    trips_.push_back(t);
}

// M73: handelen gjøres mens hun er i tettstedet: hun selger det hun har med, og kjøper det hun har penger til og får hjem
void Settlement::settle_trip(int id) {
    Trip* t = trip_of(id);
    if (!t) return;
    const TownLink* l = link_of(t->town, false);
    const int capacity = agents_[id].job.amount;
    const Hold hold{{}, t};
    const auto [sold, sold_value] = sell_surplus(capacity, l, hold);
    int used = 0;
    for (int n : t->load) used += n;   // det stedet ikke ville ha, tas med hjem
    const auto [bought, bought_value] = buy_wanted(std::max(0, capacity - used), l, hold);
    t->sold = sold;
    t->bought = bought;
    grow_relation(sold_value + bought_value);
    note_town(l);
}

// Borte-tida er over: hjem fra dalkanten
void Settlement::finish_market(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    settle_trip(id);
    const int tile = access_tile(buildings_[j.building], a.x, a.y);
    j.stage = 3;
    if (tile < 0) {   // bua er borte eller stengt inne: handelen gjøres opp ved dalkanten
        arrive_market(id);
        return;
    }
    j.target = tile;
    request_path(id, tile);
}

}  // namespace sots
