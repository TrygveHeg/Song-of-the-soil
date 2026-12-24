// v1.06: oppdrag fra tettstedene, bygda som vokser i trinn, gjestgiveriet og høstmarkedet.
// Oppdragene trekkes fra egen generator (order_rng_), så ingen annen tilfeldighet endres. PC-styrte bygder får ingen.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

const char* rank_name(int rank) {
    static const char* kNames[] = {"New settlement", "Hamlet", "Village", "Parish", "Market village"};
    return kNames[std::clamp(rank, 0, static_cast<int>(kRankMarket))];
}

// ---- Oppdrag ----

void Settlement::order_day() {
    if (!p_.orders || steward_ == kStewardVillage) return;
    const int today = day_number();
    for (size_t i = 0; i < orders_.size();) {
        TownOrder& o = orders_[i];
        if (o.accepted && today > o.due) {   // fristen gikk ut: det som er levert, er betalt, men forholdet lider
            trade_relation_ = std::max(0.f, trade_relation_ - p_.order_fail_relation);
            events_.push_back({tick_, EventKind::OrderFailed, o.town, static_cast<int>(o.good)});
        } else if (o.accepted || today <= o.due) {
            ++i;
            continue;
        }
        orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    if (rank_ < kRankHamlet || trade_post() < 0 || today % p_.order_every_days != 0) return;
    if (static_cast<int>(orders_.size()) < p_.order_max) offer_order();
}

// Et tettsted bygda kan nå fra handelsbua si, ber om noe bygda lager selv (helst det stedet mangler)
bool Settlement::offer_order() {
    std::vector<int> from;
    auto asked = [&](int town) {
        return std::any_of(orders_.begin(), orders_.end(), [&](const TownOrder& o) { return o.town == town; });
    };
    // Ingen havneby innen rekkevidde: kjøpmannen selv ber om varen (town = -1)
    if (trade_post_of(true) >= 0 && trade_partner(true) < 0 && !asked(-1)) from.push_back(-1);
    for (size_t i = 0; i < v_->links.size(); ++i) {
        const TownLink& l = v_->links[i];
        if (l.info.kind == kTownSettlement || trade_post_of(l.sea) < 0) continue;
        if (asked(l.town)) continue;
        from.push_back(static_cast<int>(i));
    }
    if (from.empty()) return false;
    const int pick = from[order_rng_.integers(0, static_cast<int>(from.size()))];
    const TownLink* l = pick >= 0 ? &v_->links[pick] : nullptr;
    const bool sea = !l || l->sea;
    std::vector<int> pool;
    for (int k = 0; k < kGoodCount; ++k) {
        const Good g = static_cast<Good>(k);
        if (g == Good::Grass || goods_[k].value <= 0 || made(g) <= 0) continue;
        if (std::find(std::begin(kShopGoods), std::end(kShopGoods), g) != std::end(kShopGoods)) continue;
        for (int n = (l && (l->info.wants >> k & 1)) ? 3 : 1; n > 0; --n) pool.push_back(k);
    }
    if (pool.empty()) return false;
    const int k = pool[order_rng_.integers(0, static_cast<int>(pool.size()))];
    const float coins = (p_.order_coins + p_.order_coins_person * alive_count()) * static_cast<float>(0.7 + 0.6 * order_rng_.uniform());
    TownOrder o;
    o.id = next_order_++;
    o.town = l ? l->town : -1;
    o.sea = sea;
    o.good = static_cast<Good>(k);
    o.amount = std::clamp(static_cast<int>(coins / goods_[k].value) / 5 * 5, 5, sea ? p_.order_max_goods * 3 / 2 : p_.order_max_goods);
    o.pay = goods_[k].value * p_.order_pay;
    o.days = p_.order_days + order_rng_.integers(0, p_.order_days / 2 + 1);
    if (sea) {   // skipet går bare om sommeren: minst to anløp før fristen
        o.days = std::max(o.days, (next_merchant_day() - day_of_year() + 365) % 365 + ship_every());
        o.amount = std::clamp(o.amount, 5, std::max(5, ship_capacity() / load_of(o.good) / 5 * 5));   // M73: får plass på ett skip
    } else {       // ikke mer enn bygda rekker å frakte på halvparten av tida, slik den reiser nå
        const int trips = o.days / 2 / (p_.market_every_days + market_days());
        o.amount = std::clamp(o.amount, 5, std::max(5, market_capacity() * trips / load_of(o.good) / 5 * 5));
    }
    o.due = day_number() + p_.order_answer_days;   // til den er godtatt: så lenge tilbudet står
    orders_.push_back(o);
    events_.push_back({tick_, EventKind::OrderOffered, o.town, k});
    return true;
}

void Settlement::command_answer_order(int id, bool accept) { commands_.push_back({CommandKind::AnswerOrder, id, accept ? 1 : 0, 0}); }

// Godtatt: fristen løper, og bygda handler med det tettstedet fra nå av. Avslått: ingen følger
void Settlement::answer_order(int id, bool accept) {
    for (size_t i = 0; i < orders_.size(); ++i) {
        TownOrder& o = orders_[i];
        if (o.id != id || o.accepted) continue;
        if (!accept) { orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(i)); return; }
        o.accepted = true;
        o.due = day_number() + o.days;
        (o.sea ? partner_sea_ : partner_land_) = o.town;
        return;
    }
}

// Varene bestilt av stedet handelen går til, lastes først – uansett hva varen er satt til. Gir antallet og verdien
std::pair<int, float> Settlement::deliver_orders(Space& room, const TownLink* l, const Hold& from) {
    const int town = l ? l->town : -1;
    int sold = 0;
    float value = 0;
    for (size_t i = 0; i < orders_.size();) {
        TownOrder& o = orders_[i];
        if (!o.accepted || o.town != town) { ++i; continue; }
        const int k = static_cast<int>(o.good), n = hold_sell(from, o.good, std::min(fits(room, o.good), o.amount - o.done));
        o.done += n;
        sold += n;
        fill(room, o.good, n);
        sold_[k] += n;
        trade_credit_ += n * o.pay;
        trade_income_ += n * o.pay;
        value += n * goods_[k].value;
        if (o.done < o.amount) { ++i; continue; }
        trade_relation_ = std::min(100.f, trade_relation_ + p_.order_relation);
        ++orders_done_;
        events_.push_back({tick_, EventKind::OrderDone, o.town, static_cast<int>(std::lround(o.amount * o.pay))});
        orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    return {sold, value};
}

bool Settlement::order_waiting(const TownLink& l) const {
    for (const TownOrder& o : orders_)
        if (o.accepted && o.town == l.town &&
            cargo_out_free(cargo_place(false), o.good) * load_of(o.good) >= std::min(p_.market_min_goods, (o.amount - o.done) * load_of(o.good))) return true;   // M73
    return false;
}

// ---- Bygda i trinn ----

std::vector<RankNeed> Settlement::rank_needs(int rank) const {
    auto built = [&](const char* id) {
        const int t = type_index(id);
        int n = 0;
        for (const Building& b : buildings_) n += b.type == t && b.state == BuildingState::Done && !b.merged;
        return n;
    };
    auto homes = [&] {
        int n = 0;
        for (const Building& b : buildings_) n += b.state == BuildingState::Done && !b.merged && types_[b.type].housing > 0;
        return n;
    };
    auto one = [&](const char* text, const char* id) { return RankNeed{text, std::min(1, built(id)), 1}; };
    switch (rank) {
        case kRankHamlet: return {{"Houses", homes(), 6}, {"Winters", static_cast<int>(tick_ / kTicksPerYear), 1}};
        case kRankVillage: return {{"People", alive_count(), 60}, one("Trading post", "handelsbu"), one("Herb hut", "urtebu")};
        case kRankParish: return {{"People", alive_count(), 70}, one("Church", "kirke"), one("Schoolhouse", "skolestue")};
        case kRankMarket:
            return {{"People", alive_count(), 85}, one("Inn", "gjestgiveri"), one("Smithy", "smie"),
                    {"Relations", static_cast<int>(trade_relation_), 40}};
        default: return {};
    }
}

// Ett trinn om dagen, og aldri ned igjen
void Settlement::rank_day() {
    if (rank_ >= kRankMarket || alive_count() == 0) return;
    for (const RankNeed& n : rank_needs(rank_ + 1))
        if (n.have < n.need) return;
    ++rank_;
    events_.push_back({tick_, EventKind::RankReached, rank_, 0});
}

// Reisende tar inn på gjestgiveriet i sommerhalvåret: de betaler for seg, spiser av maten og har nytt å fortelle
void Settlement::inn_day() {
    const int d = day_of_year();
    if (d == 0) inn_guests_year_ = 0;
    if (!trade_season(d) || d % p_.inn_every_days != 0 || !has_done(&BuildingType::inn) || alive_count() == 0) return;
    const int guests = order_rng_.integers(1, p_.inn_guests + 1);
    int fed = 0;
    int64_t food = 0;
    for (Good f : kFoodGoods) food += stock_in_stores(f);
    if (food < 5 * static_cast<int64_t>(alive_count())) return;   // knapt med mat: de får ikke servering
    for (Good f : kFoodGoods) fed += take_from_stores(f, guests - fed);
    trade_credit_ += fed * p_.inn_pay;
    trade_income_ += fed * p_.inn_pay;
    inn_guests_year_ += fed;
    inn_news_until_ = day_number() + 2 * p_.inn_every_days;
}

// Høstmarkedet i bygda: folk fra hele distriktet kjøper det som er satt til salgs, til bedre pris
void Settlement::fair_day() {
    if (rank_ < kRankMarket || day_of_year() != p_.fair_day || trade_post() < 0) return;
    const float before = trade_credit_;
    int sold = 0, left = p_.fair_capacity;
    for (int k = 0; k < kGoodCount && left > 0; ++k) {
        if (trade_mode_[k] != kTradeSell) continue;
        const Good g = static_cast<Good>(k);
        const int64_t surplus = stock_in_stores(g) - trade_level_[k];
        if (surplus <= 0) continue;
        const int n = take_from_stores(g, static_cast<int>(std::min<int64_t>(surplus, left)));
        const float pay = n * trade_sell_price(g, nullptr) * p_.fair_price;
        trade_credit_ += pay;
        trade_income_ += pay;
        sold_[k] += n;
        sold += n;
        left -= n;
    }
    events_.push_back({tick_, EventKind::FairHeld, sold, static_cast<int>(std::lround(trade_credit_ - before))});
}

}  // namespace sots
