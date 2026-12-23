// M39: handel med nabolandet. En kjøpmann seiler til handelsbua med jevne mellomrom om sommeren. Han kjøper
// overskuddet av varene spilleren har satt til «selg» og selger det som mangler av varene satt til «kjøp», så langt
// bygda har penger tilgode hos ham. Jo mer bygda handler, desto bedre blir forholdet til nabolandet og prisene.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

bool Settlement::trade_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].trade) return true;
    if (w < 0) w = types_[type].w;
    if (h < 0) h = types_[type].h;
    const int r = p_.trade_sea_reach;
    for (int yy = y - r; yy < y + h + r; ++yy)
        for (int xx = x - r; xx < x + w + r; ++xx)
            if (v_->ocean.inside(xx, yy) && v_->ocean(xx, yy)) return true;
    // M62: i innlandet ved en vei, når det finnes et tettsted å reise til
    if (trade_partner(false) < 0) return false;
    const int q = p_.trade_road_reach;
    for (int yy = y - q; yy < y + h + q; ++yy)
        for (int xx = x - q; xx < x + w + q; ++xx)
            if (track_at(xx, yy) == kTrackRoad) return true;
    return false;
}

int Settlement::trade_post() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].trade) return b.id;
    return -1;
}

float Settlement::trade_sell_price(Good g, const TownLink* l) const {
    return town_price(g, true, l) * goods_[gi(g)].value * (p_.trade_sell_base + p_.trade_sell_gain * trade_relation_);
}

float Settlement::trade_buy_price(Good g, const TownLink* l) const {
    return town_price(g, false, l) * goods_[gi(g)].value * (p_.trade_buy_base - p_.trade_buy_gain * trade_relation_);
}

bool Settlement::trade_season(int day) const {
    return day >= p_.trade_season_start && day <= p_.trade_season_end;
}

int Settlement::next_merchant_day() const {
    const int d = day_of_year();
    for (int k = 1; k <= 365; ++k) {
        const int day = (d + k) % 365;
        if (trade_season(day) && (day - p_.trade_season_start) % p_.trade_every_days == 0) return day;
    }
    return -1;
}

void Settlement::trade_day() {
    const int d = day_of_year();
    if (!trade_season(d) || (d - p_.trade_season_start) % p_.trade_every_days != 0) return;
    if (trade_post_of(true) < 0) return;
    merchant_visit();
}

// Det som er over nivået, så mye som får plass. Gir antallet og verdien (for forholdet).
std::pair<int, float> Settlement::sell_surplus(int capacity, const TownLink* l) {
    auto [sold, value] = deliver_orders(capacity, l);   // v1.06: oppdragene først
    int left = capacity - sold;
    for (int k = 0; k < kGoodCount && left > 0; ++k) {
        if (trade_mode_[k] != kTradeSell) continue;
        const Good g = static_cast<Good>(k);
        int64_t surplus = stock_in_stores(g) - trade_level_[k];
        if (l && l->info.kind == kTownSettlement) {   // M63: bygda kjøper bare det den trenger
            const VillageMarket* m = village_market(*l);
            surplus = std::min<int64_t>(surplus, m ? m->demand[k] : 0);
        }
        if (surplus <= 0) continue;
        const int n = take_from_stores(g, static_cast<int>(std::min<int64_t>(surplus, left)));
        trade_credit_ += n * trade_sell_price(g, l);
        trade_income_ += n * trade_sell_price(g, l);   // v0.99: statistikken
        sold_[k] += n;
        note_deal(l, g, n);   // M63
        value += n * goods_[k].value;
        sold += n;
        left -= n;
    }
    return {sold, value};
}

// Opp til nivået, så langt pengene rekker
std::pair<int, float> Settlement::buy_wanted(int capacity, const Building& post, const TownLink* l) {
    int bought = 0, left = capacity;
    float value = 0;
    for (int k = 0; k < kGoodCount && left > 0; ++k) {
        if (trade_mode_[k] != kTradeBuy) continue;
        const Good g = static_cast<Good>(k);
        const float price = trade_buy_price(g, l);
        int64_t need = trade_level_[k] - stock_in_stores(g);
        if (l && l->info.kind == kTownSettlement) {   // M63: ... og selger bare det den har til overs
            const VillageMarket* m = village_market(*l);
            need = std::min<int64_t>(need, m ? m->stock[k] : 0);
        }
        const int afford = price > 0 ? static_cast<int>(std::floor(trade_credit_ / price + 1e-4f)) : left;
        const int n = static_cast<int>(std::min<int64_t>({need, static_cast<int64_t>(left), static_cast<int64_t>(afford)}));
        if (n <= 0) continue;
        store_direct(g, n, post.x + 0.5f, post.y + 0.5f);
        trade_spent_ += std::min(trade_credit_, n * price);   // v0.99: statistikken
        bought_[k] += n;
        note_deal(l, g, -n);   // M63
        trade_credit_ = std::max(0.f, trade_credit_ - n * price);
        value += n * goods_[k].value;
        bought += n;
        left -= n;
    }
    return {bought, value};
}

void Settlement::grow_relation(float value) {
    const float court = (town_services() & kServiceCourt) ? p_.court_gain : 1.f;   // M62: avtalene tinglyses
    trade_relation_ = std::min(100.f, trade_relation_ + value * p_.trade_relation_gain * court);
}

// Skipet ved handelsbua: M39 kjøpmannen, M62 dampskipet fra havnebyen spilleren handler med
void Settlement::merchant_visit() {
    maybe_epidemic();   // M51
    int post = trade_post_of(true);
    if (post < 0) post = trade_post();
    const int k = trade_partner(true);
    const TownLink* l = k >= 0 ? &v_->links[k] : nullptr;
    const auto [sold, sold_value] = sell_surplus(p_.trade_capacity, l);
    const auto [bought, bought_value] = buy_wanted(p_.trade_capacity, buildings_[post], l);
    grow_relation(sold_value + bought_value);
    note_town(l);
    ++trade_visits_;
    events_.push_back({tick_, EventKind::MerchantCame, sold, bought});
    deliver_horses();   // M42
}

void Settlement::command_set_trade(int good, int mode, int level) {
    commands_.push_back({CommandKind::SetTrade, good, mode, level});
}

void Settlement::set_trade(int good, int mode, int level) {
    if (good < 0 || good >= kGoodCount || mode < kTradeOff || mode > kTradeBuy) return;
    if (static_cast<Good>(good) == Good::Grass) return;   // gras lagres aldri
    trade_mode_[good] = static_cast<uint8_t>(mode);
    trade_level_[good] = std::clamp(level, 0, 100000);
}

}  // namespace sots
