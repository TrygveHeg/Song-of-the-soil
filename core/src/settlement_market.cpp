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
    for (size_t i = 0; i < links_.size(); ++i) {
        if (links_[i].sea != sea || !link_open(links_[i])) continue;
        if (links_[i].town == want) return static_cast<int>(i);
        const bool village = links_[i].info.kind == kTownSettlement;
        if (first < 0 || (!village && links_[first].info.kind == kTownSettlement)) first = static_cast<int>(i);   // M63: helst et tettsted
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
    return l >= 0 ? &links_[l] : nullptr;
}

float Settlement::town_price(Good g, bool selling, const TownLink* l) const {
    if (!l) return 1.f;
    const uint32_t b = 1u << gi(g);
    float f = (link_wants(*l) & b) ? p_.town_wants : (link_makes(*l) & b) ? p_.town_makes : 1.f;
    if (selling && (l->info.services & kServiceBank)) f *= p_.bank_bonus;
    if (l->info.kind == kTownSettlement)   // M72: gode naboer gir bedre pris begge veier
        for (const auto& [p, n] : neighbours_)
            if (n.town == l->town && n.theirs >= p_.goodwill_friend) f *= selling ? 1.f + p_.goodwill_price : 1.f - p_.goodwill_price;
    return f;
}

void Settlement::note_town(const TownLink* l) {
    if (l) town_visits_[l->town] = day_number();
}

int Settlement::town_services() const {
    int s = 0;
    for (const TownLink& l : links_) {
        auto it = town_visits_.find(l.town);
        if (it != town_visits_.end() && day_number() - it->second <= p_.service_days) s |= l.info.services;
    }
    return s;
}

// Framkommelig rute på dalkanten i bygdas område, nærmest der veien til stedet går ut; helst en rute med vei
int Settlement::market_exit_tile(bool usual) const {
    const int k = trade_partner(false, usual);
    return k < 0 ? -1 : exit_tile(links_[k]);
}

int Settlement::exit_tile(const TownLink& l) const {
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

int Settlement::market_days() const {
    const int k = trade_partner(false);
    if (k < 0) return 0;
    return std::min(p_.market_days_max, static_cast<int>(std::lround(p_.market_days_base + p_.market_days_per_km * links_[k].cost)));
}

int Settlement::market_traveller() const {
    for (size_t i = 0; i < agents_.size(); ++i)
        if (agents_[i].job.kind == JobKind::Market) return static_cast<int>(i);
    return -1;
}

bool Settlement::on_market_trip(int id) const {
    const Job& j = agents_[id].job;
    return ((j.kind == JobKind::Market || j.kind == JobKind::Aid) && j.stage >= 1) || j.kind == JobKind::RoadOut;   // M73: laget får maten sin fra bygda (finish_road_out)
}

// Verdt en tur: nok å selge, noe å kjøpe for pengene, eller hester bestilt og betalt
bool Settlement::market_wanted() const {
    if (case_on(kCaseEpidemic, kCaseA)) return false;   // M76: handelen er stengt
    const int k = trade_partner(false);
    if (k < 0) return false;
    if (order_waiting(links_[k])) return true;   // v1.06
    const std::vector<int> place = cargo_place(false);
    int64_t surplus = 0, waiting = 0;   // M73: båret til bua / fortsatt på lager
    bool errand = horse_order_ > 0 && trade_credit_ >= horse_buy_price();
    for (int g = 0; g < kGoodCount; ++g) {
        const Good good = static_cast<Good>(g);
        const int64_t stock = stock_in_stores(good);
        if (trade_mode_[g] == kTradeSell) {
            surplus += cargo_out_free(place, good) * load_of(good);
            waiting += std::max<int64_t>(0, stock - trade_level_[g]) * load_of(good);
        }
        if (trade_mode_[g] == kTradeBuy && stock + goods_coming(good) < trade_level_[g] &&
            trade_credit_ >= trade_buy_price(good, &links_[k]) && heavy_missing(good, &links_[k], false) == 0)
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
    if (!can_work(id) || pregnant(id) || sick(id) || !market_wanted()) return false;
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
        const Team team = market_team();
        j.amount = team_room(team);
        j.vehicle = team.carts > 0 ? kVehicleCart : team.sleds > 0 ? kVehicleSled : team.packs > 0 ? kVehiclePack : team.leads > 0 ? kVehicleLead : kVehicleNone;
        load_trip(id, links_[k], team);   // M73: varene er med på reisen
        j.stage = 1;
        j.target = exit;
        request_path(id, exit);
    } else if (j.stage == 1) {   // ute av dalen
        j.stage = 2;
        a.state = AgentState::Working;
        j.ticks_left = static_cast<int>(std::lround(market_days() * ticks_per_day() / (j.vehicle ? p_.market_ride * std::max(0.1f, horse_speed()) : 1.f)));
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
void Settlement::load_trip(int id, const TownLink& l, const Team& team) {
    Trip t;
    t.carts = team.carts; t.packs = team.packs; t.sleds = team.sleds; t.leads = team.leads;
    t.id = id;
    t.town = l.town;
    const std::vector<int> place = cargo_place(false);
    Space room = team_space(team, false);
    auto load = [&](Good g, int64_t want) {
        const int n = cargo_take(place, g, static_cast<int>(std::min<int64_t>(want, fits(room, g))));
        t.load[gi(g)] += n;
        fill(room, g, n);
    };
    for (const TownOrder& o : orders_)
        if (o.accepted && o.town == l.town) load(o.good, o.amount - o.done);
    std::array<int, kGoodCount> order{};   // det mest verdifulle først: lasset er lite
    for (int k = 0; k < kGoodCount; ++k) order[k] = k;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return goods_[a].value > goods_[b].value; });
    for (int k : order) {
        if (trade_mode_[k] != kTradeSell) continue;
        int64_t want = 1 << 20;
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
    const Hold hold{{}, t};
    Space all{0, 0, 0, 1 << 28, 0};   // alt hun selger, har hun med
    const auto [sold, sold_value] = sell_surplus(all, l, hold);
    Space room = team_space({t->carts, t->packs, t->sleds, t->leads}, true);
    for (int g = 0; g < kGoodCount; ++g)   // det stedet ikke ville ha, tas med hjem
        fill(room, static_cast<Good>(g), std::min(t->load[g], fits(room, static_cast<Good>(g))));
    const auto [bought, bought_value] = buy_wanted(room, l, hold);
    t->sold = sold;
    t->bought = bought;
    grow_relation(sold_value + bought_value);
    note_town(l);
}

// Borte-tida er over: hjem fra dalkanten
void Settlement::finish_market(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    if (j.vehicle != kVehicleNone && snow_cm_ >= p_.horse_start_snow) {   // M73: snøen er for dyp for hesten – venter der ute
        j.ticks_left = static_cast<int>(ticks_per_day());
        return;
    }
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
