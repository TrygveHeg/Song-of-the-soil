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

// ---- M70: kaia ----

int Settlement::quay_side(int x, int y, int w, int h, int self) const {
    const Valley& v = *v_;
    if (x < 0 || y < 0 || x + w > v.w || y + h > v.h) return 10;
    int sea = 0;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            const int i = yy * v.w + xx, o = occupied_[i];
            if (o >= 0 && o != self) return 10;
            if (v.ocean[i]) { ++sea; continue; }
            if (o == self && self >= 0) continue;
            if (!passable(xx, yy) || track_at(xx, yy) == kTrackRoad || v.river[i] || v.lake[i]) return 10;   // strand
        }
    if (sea < p_.quay_sea_share * w * h) return 13;
    const auto open = [&](int x0, int y0, int x1, int y1) {   // åpent hav, uten andre kaier
        if (x0 < 0 || y0 < 0 || x1 >= v.w || y1 >= v.h) return false;
        for (int yy = y0; yy <= y1; ++yy)
            for (int xx = x0; xx <= x1; ++xx)
                if (!v.ocean(xx, yy) || (occupied_(xx, yy) >= 0 && occupied_(xx, yy) != self)) return false;
        return true;
    };
    const int out = p_.quay_ship_out, wide = p_.quay_ship_side, cx = x + w / 2, cy = y + h / 2;
    int why = 11;
    for (int side = 0; side < 4; ++side) {
        if (side < 2 ? w < h : h < w) continue;   // skipet ligger ved en kortside
        const bool sea_ok = side == 0   ? open(x + w - 1, y, x + w - 1, y + h - 1) && open(x + w, cy - wide, x + w + out - 1, cy + wide)
                            : side == 1 ? open(x, y, x, y + h - 1) && open(x - out, cy - wide, x - 1, cy + wide)
                            : side == 2 ? open(x, y + h - 1, x + w - 1, y + h - 1) && open(cx - wide, y + h, cx + wide, y + h + out - 1)
                                        : open(x, y, x + w - 1, y) && open(cx - wide, y - out, cx + wide, y - 1);
        if (!sea_ok) continue;
        why = 12;
        for (int k = 0; k < (side < 2 ? h : w); ++k) {   // ruta innenfor den andre enden
            const int lx = side == 0 ? x - 1 : side == 1 ? x + w : x + k;
            const int ly = side == 2 ? y - 1 : side == 3 ? y + h : y + k;
            if (passable(lx, ly) && !v.ocean(lx, ly) && (self >= 0 || regions_(lx, ly) == home_region_)) return side;
        }
    }
    return why;
}

int Settlement::quay() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].quay) return b.id;
    return -1;
}

Settlement::Berth Settlement::berth(const Building& b) const {
    Berth r;
    const int side = quay_side(b.x, b.y, b.w, b.h, b.id);
    if (side >= 10) return r;
    const float off = 1.7f;   // halve skipsbredden og litt klaring
    r.side = side;
    r.x = side == 0 ? b.x + b.w + off : side == 1 ? b.x - off : b.x + b.w * 0.5f;
    r.y = side == 2 ? b.y + b.h + off : side == 3 ? b.y - off : b.y + b.h * 0.5f;
    return r;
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
        if (trade_season(day) && (day - p_.trade_season_start) % ship_every() == 0) return day;
    }
    return -1;
}

void Settlement::trade_day() {
    const int d = day_of_year();
    if (!trade_season(d) || (d - p_.trade_season_start) % ship_every() != 0) return;
    if (trade_post_of(true) < 0 || case_on(kCaseEpidemic, kCaseA)) return;   // M76: handelen er stengt
    merchant_visit();
}

// M73: det som selges, er båret til handelsstedet på forhånd (eller er med på reisen)
int Settlement::hold_free(const Hold& h, Good g) const { return h.trip ? h.trip->load[gi(g)] : cargo_out_free(h.place, g); }

int Settlement::hold_sell(const Hold& h, Good g, int n) {
    if (n <= 0) return 0;
    int taken = 0;
    if (h.trip) {
        taken = std::min(n, h.trip->load[gi(g)]);
        h.trip->load[gi(g)] -= taken;
    } else {
        taken = cargo_take(h.place, g, n);
    }
    consumed_[gi(g)] += taken;
    return taken;
}

int Settlement::hold_land(const Hold& h, Good g, int n) {
    int landed = 0;
    if (h.trip) {
        h.trip->load[gi(g)] += n;
        landed = n;
    }
    for (int id : h.place) {
        const int m = std::min(n - landed, cargo_free(buildings_[id]) / load_of(g));
        if (m <= 0) continue;
        buildings_[id].cargo_in[gi(g)] += m;
        landed += m;
    }
    produced_[gi(g)] += landed;
    return landed;
}

// Varene som er satt til «selg», så mye som får plass. Gir antallet og verdien (for forholdet).
std::pair<int, float> Settlement::sell_surplus(Space& room, const TownLink* l, const Hold& from) {
    auto [sold, value] = deliver_orders(room, l, from);   // v1.06: oppdragene først
    for (int k = 0; k < kGoodCount; ++k) {
        if (trade_mode_[k] != kTradeSell) continue;
        const Good g = static_cast<Good>(k);
        int64_t surplus = hold_free(from, g);
        if (l && l->info.kind == kTownSettlement) {   // M63: bygda kjøper bare det den trenger
            const VillageMarket* m = village_market(*l);
            surplus = std::min<int64_t>(surplus, m ? m->demand[k] : 0);
        }
        if (surplus <= 0) continue;
        const int n = hold_sell(from, g, static_cast<int>(std::min<int64_t>(surplus, fits(room, g))));
        fill(room, g, n);
        trade_credit_ += n * trade_sell_price(g, l);
        trade_income_ += n * trade_sell_price(g, l);   // v0.99: statistikken
        sold_[k] += n;
        note_deal(l, g, n);   // M63
        value += n * goods_[k].value;
        sold += n;
    }
    return {sold, value};
}

// Opp til nivået, så langt pengene rekker
std::pair<int, float> Settlement::buy_wanted(Space& room, const TownLink* l, const Hold& to) {
    int bought = 0;
    float value = 0;
    for (int k = 0; k < kGoodCount; ++k) {
        if (trade_mode_[k] != kTradeBuy) continue;
        const Good g = static_cast<Good>(k);
        const int left = fits(room, g);
        if (left <= 0 || heavy_missing(g, l, !to.trip) != 0) continue;   // M73: store ting kjøpes bare når de kan kjøres hjem
        const float price = trade_buy_price(g, l);
        int64_t need = trade_level_[k] - stock_in_stores(g) - goods_coming(g);
        if (l && l->info.kind == kTownSettlement) {   // M63: ... og selger bare det den har til overs
            const VillageMarket* m = village_market(*l);
            need = std::min<int64_t>(need, m ? m->stock[k] : 0);
        }
        const int afford = price > 0 ? static_cast<int>(std::floor(trade_credit_ / price + 1e-4f)) : left;
        const int wish = static_cast<int>(std::min<int64_t>({need, static_cast<int64_t>(left), static_cast<int64_t>(afford)}));
        const int n = wish > 0 ? hold_land(to, g, wish) : 0;   // M73: man betaler bare for det som kom i land
        if (n <= 0) continue;
        trade_spent_ += std::min(trade_credit_, n * price);   // v0.99: statistikken
        bought_[k] += n;
        note_deal(l, g, -n);   // M63
        trade_credit_ = std::max(0.f, trade_credit_ - n * price);
        value += n * goods_[k].value;
        bought += n;
        fill(room, g, n);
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
    const int k = trade_partner(true);
    const TownLink* l = k >= 0 ? &links_[k] : nullptr;
    const Hold hold{cargo_place(true), nullptr};
    Space out = ship_space(), in = out;
    const auto [sold, sold_value] = sell_surplus(out, l, hold);
    const auto [bought, bought_value] = buy_wanted(in, l, hold);
    grow_relation(sold_value + bought_value);
    note_town(l);
    ++trade_visits_;
    events_.push_back({tick_, EventKind::MerchantCame, sold, bought});
    if (bought > 0) events_.push_back({tick_, EventKind::CargoLanded, hold.place[0], bought});
    if (quay() >= 0) deliver_horses();   // M42, M73: hester settes bare i land ved en kai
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
