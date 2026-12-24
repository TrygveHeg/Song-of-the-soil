// M73: last ved handelsbua, kaia og naustet. En vare finnes alltid ett sted: på et lager, i lasten ved bua eller kaia,
// hos en som bærer den, eller på reise. Lasten ligger utenfor `stock`: ingen bruker den før den er båret til et lager.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

bool Settlement::cargo_site(const Building& b) const {
    if (b.state != BuildingState::Done || b.merged || b.type < 0) return false;
    const BuildingType& t = types_[b.type];
    return t.trade || t.quay || t.boat;
}

int Settlement::cargo_room(const Building& b) const { return types_[b.type].quay ? p_.cargo_room_quay : p_.cargo_room; }

int Settlement::load_of(Good g) const { return std::max(1, goods_[gi(g)].load > 0 ? goods_[gi(g)].load : goods_[gi(g)].weight); }

int Settlement::load_sum(const Goods& goods) const {
    int n = 0;
    for (int k = 0; k < kGoodCount; ++k) n += goods[k] * load_of(static_cast<Good>(k));
    return n;
}

int Settlement::cargo_free(const Building& b) const {
    return std::max(0, cargo_room(b) - load_sum(b.cargo_in) - load_sum(b.cargo_out) - load_sum(b.cargo_coming));
}

// Handelsstedet: byggene der skipet (sjø) eller den reisende (land) laster. Det første er der varene bæres til.
// Skipet bruker kaia når den finnes; bua innen cargo_near ruter er samme sted.
std::vector<int> Settlement::cargo_place(bool sea) const {
    std::vector<int> out;
    int post = trade_post_of(sea);
    if (sea && post < 0) post = trade_post();
    if (post < 0) return out;
    const int q = sea ? quay() : -1;
    if (q >= 0) {
        out.push_back(q);
        const Building &a = buildings_[q], &b = buildings_[post];
        const float dx = a.x + a.w * 0.5f - b.x - b.w * 0.5f, dy = a.y + a.h * 0.5f - b.y - b.h * 0.5f;
        if (dx * dx + dy * dy > static_cast<float>(p_.cargo_near) * p_.cargo_near) return out;
    }
    out.push_back(post);
    return out;
}

int Settlement::cargo_out_free(const std::vector<int>& place, Good g) const {
    int n = 0;
    for (int b : place) n += std::max(0, buildings_[b].cargo_out[gi(g)] - buildings_[b].cargo_out_reserved[gi(g)] - ship_held(buildings_[b], gi(g), false));
    return n;
}

// Lasten som venter på et av bygdas egne skip: den selges ikke og bæres ikke tilbake
int Settlement::ship_held(const Building& b, int good, bool coming) const {
    if (ships_.empty() || b.id != ship_site()) return 0;
    return std::min(b.cargo_out[good] + (coming ? b.cargo_coming[good] : 0), ship_planned(static_cast<Good>(good)));
}

bool Settlement::trading_site(int building) const {
    for (const bool sea : {true, false})
        for (int b : cargo_place(sea)) if (b == building) return true;
    return false;
}

// Bort fra lasten uten bokføring: den som kaller, fører varene videre
int Settlement::cargo_take(const std::vector<int>& place, Good g, int n) {
    int taken = 0;
    for (int id : place) {
        Building& b = buildings_[id];
        const int m = std::min(n - taken, b.cargo_out[gi(g)] - b.cargo_out_reserved[gi(g)] - ship_held(b, gi(g), false));
        if (m <= 0) continue;
        b.cargo_out[gi(g)] -= m;
        taken += m;
    }
    return taken;
}

// Kjøpt, men ikke på lager ennå: i lasten, på reise, mistet underveis eller på noens rygg
int64_t Settlement::goods_coming(Good g) const {
    const int k = gi(g);
    int64_t n = 0;
    for (const Building& b : buildings_) n += b.cargo_in[k];
    for (const Trip& t : trips_) n += t.load[k];
    for (const Dropped& d : dropped_) n += d.load[k];
    for (const Agent& a : agents_)
        if (a.carry_good == g && a.job.kind == JobKind::Deliver) n += a.carry;
    return n;
}

int64_t Settlement::cargo_out_total(Good g) const {
    int64_t n = 0;
    for (const Building& b : buildings_) n += b.cargo_out[gi(g)];
    return n;
}

int64_t Settlement::cargo_total(Good g) const {
    const int k = gi(g);
    int64_t n = 0;
    for (const Building& b : buildings_) n += b.cargo_in[k] + b.cargo_out[k];
    for (const Trip& t : trips_) n += t.load[k];
    for (const Dropped& d : dropped_) n += d.load[k];
    return n;
}

bool Settlement::food_short() const { return food_days_now() < p_.cargo_food_days; }

// Det som skal ligge klart ved handelsstedet, per vare (det som ligger der og er på vei, regnes med)
Goods Settlement::cargo_target(bool sea, const std::vector<int>& place) const {
    Goods want{};
    if (place.empty()) return want;
    const int k = trade_partner(sea);
    if (!sea && k < 0) return want;
    if (sea) {   // skipet kommer bare om sommeren: ingen vits i å fylle kaia i november
        const int next = next_merchant_day();
        if (next < 0 || (next - day_of_year() + 365) % 365 > p_.cargo_lead_days) {
            for (int g = 0; g < kGoodCount; ++g)
                for (int b : place) want[g] += buildings_[b].cargo_out[g] + buildings_[b].cargo_coming[g] - ship_held(buildings_[b], g, true);
            return want;
        }
    }
    const TownLink* l = k >= 0 ? &links_[k] : nullptr;
    const int capacity = sea ? ship_capacity() : market_capacity_full();
    int room = (cargo_room(buildings_[place[0]]) - load_sum(buildings_[place[0]].cargo_in)) * 3 / 4;   // litt plass til det som kommer
    const bool hungry = food_short();
    Goods fetching{};   // på vei til lageret for å hentes: fortsatt på lager
    for (const Agent& a : agents_)
        if (a.job.kind == JobKind::CargoOut && a.job.stage == 0) fetching[gi(a.job.good)] += a.job.amount;
    auto add = [&](int g, int64_t n) {
        const int load = load_of(static_cast<Good>(g));
        const int m = static_cast<int>(std::min<int64_t>(n, room / load));
        if (m <= 0) return;
        want[g] += m;
        room -= m * load;
    };
    auto have = [&](int g) {
        int n = 0;
        for (int b : place) n += buildings_[b].cargo_out[g] + buildings_[b].cargo_coming[g] - ship_held(buildings_[b], g, true);
        return n;
    };
    if (place[0] == ship_site())   // plassen bygdas egne skip trenger
        for (const ShipPlan& s : ships_) room -= load_sum(s.goods);
    auto food = [&](int g) {
        return std::find(std::begin(kFoodGoods), std::end(kFoodGoods), static_cast<Good>(g)) != std::end(kFoodGoods);
    };
    for (const TownOrder& o : orders_) {   // oppdragene først, uansett hva varen er satt til
        const int g = gi(o.good);
        if (!o.accepted || o.town != (l ? l->town : -1) || (hungry && food(g))) continue;
        add(g, std::min<int64_t>(o.amount - o.done, have(g) + stock_in_stores(o.good) - fetching[g]));
    }
    // Så et utvalg av alt som er til salgs: like stor plass til hver vare først, resten av plassen i vareliste-rekkefølge.
    // Hva kjøperen vil ha, avgjøres når varene lastes – partneren kan skifte mens de ligger her
    std::array<int64_t, kGoodCount> can{};
    int kinds = 0;
    for (int g = 0; g < kGoodCount; ++g) {
        if (trade_mode_[g] != kTradeSell || (hungry && food(g))) continue;
        can[g] = have(g) + std::max<int64_t>(0, stock_in_stores(static_cast<Good>(g)) - fetching[g] - trade_level_[g]) - want[g];
        kinds += can[g] > 0;
    }
    if (kinds == 0) return want;
    const int share = std::max(1, std::min(room, capacity * kinds) / kinds);
    for (const bool rest : {false, true})
        for (int g = 0; g < kGoodCount; ++g) {
            const int load = load_of(static_cast<Good>(g));
            const int full = std::max(1, capacity / load);
            const int64_t most = rest ? full - want[g] : std::min(full, std::max(1, share / load));
            if (can[g] <= 0 || most <= 0) continue;
            const int before = want[g];
            add(g, std::min(can[g], most));
            can[g] -= want[g] - before;
        }
    return want;
}

// ---- Arbeidet ----

// Fra lasten til et lager. food_only: når maten er knapp, går maten foran alt annet
bool Settlement::job_cargo_in(int id, bool food_only) {
    Agent& a = agents_[id];
    auto start = [&](int src, int drop, bool back, Good g, int avail) {
        const int k = gi(g), weight = goods_[k].weight;
        const float sx = src >= 0 ? buildings_[src].x + buildings_[src].w * 0.5f : dropped_[drop].tile % cost_.w + 0.5f;
        const float sy = src >= 0 ? buildings_[src].y + buildings_[src].h * 0.5f : dropped_[drop].tile / cost_.w + 0.5f;
        const Lot lot = src >= 0 ? lot_of(buildings_[src]) : Lot{dropped_[drop].tile % cost_.w, dropped_[drop].tile / cost_.w, 1, 1};
        const bool heavy = is_heavy(g);   // store ting må kjøres, og bare dit det går vei (eller på sledeføre)
        const auto [hs, hh] = heavy ? heavy_store(g, lot, false) : std::pair<int, Haul>{-1, {}};
        const int s = heavy ? hs : nearest_store(sx, sy, g, weight, false);
        if (s < 0) return false;
        const Building& to = buildings_[s];
        const Haul haul = heavy ? hh : haul_for(g, sx, sy, to.x + to.w * 0.5f, to.y + to.h * 0.5f);
        const int n = std::min({haul.carry, avail, store_free(to) / std::max(1, weight)});
        const int tile = src >= 0 ? access_tile(buildings_[src], a.x, a.y) : dropped_[drop].tile;
        if (n <= 0 || tile < 0) return false;
        if (src < 0) dropped_[drop].reserved[k] += n;
        else (back ? buildings_[src].cargo_out_reserved : buildings_[src].cargo_in_reserved)[k] += n;
        buildings_[s].stock_reserved_in += n * weight;
        a.job = Job{JobKind::CargoIn, tile, src, s, 0, 0, n, g};
        a.job.team = back ? kCargoBack : kCargoLanded;
        if (heavy || n > goods_[k].carry) a.job.vehicle = haul.vehicle;
        request_path(id, tile);
        return true;
    };
    auto from_site = [&](int src, Good g) {
        const Building& b = buildings_[src];
        const int avail = b.cargo_in[gi(g)] - b.cargo_in_reserved[gi(g)];
        return avail > 0 && start(src, -1, false, g, avail);
    };
    const float x = a.x, y = a.y;
    std::vector<std::pair<float, int>> near;   // nærmest først, lik avstand etter id
    for (const Building& b : buildings_)
        if (cargo_site(b) && b.unreachable_until <= tick_ && load_sum(b.cargo_in) > 0)
            near.push_back({(b.x - x) * (b.x - x) + (b.y - y) * (b.y - y), b.id});
    std::sort(near.begin(), near.end());
    for (const auto& [d, src] : near) {
        for (Good g : kFoodGoods) if (from_site(src, g)) return true;
        if (food_only) continue;
        for (int k = 0; k < kGoodCount; ++k) if (from_site(src, static_cast<Good>(k))) return true;
    }
    for (size_t i = 0; i < dropped_.size(); ++i) {   // lass som ble stående igjen
        if (tile_unreachable(dropped_[i].tile)) continue;
        for (int k = 0; k < kGoodCount; ++k) {
            const int avail = dropped_[i].load[k] - dropped_[i].reserved[k];
            const Good g = static_cast<Good>(k);
            if (food_only && std::find(std::begin(kFoodGoods), std::end(kFoodGoods), g) == std::end(kFoodGoods)) continue;
            if (avail > 0 && start(-1, static_cast<int>(i), false, g, avail)) return true;
        }
    }
    // Tilbake til lageret: varer som ikke skal selges lenger, og mat når det er knapt
    const bool hungry = food_short();
    for (const Building& b : buildings_) {
        if (!cargo_site(b) || b.unreachable_until > tick_ || load_sum(b.cargo_out) == 0) continue;
        for (int k = 0; k < kGoodCount; ++k) {
            const Good g = static_cast<Good>(k);
            const int avail = b.cargo_out[k] - b.cargo_out_reserved[k] - ship_held(b, k, false);
            if (avail <= 0) continue;
            const bool food = std::find(std::begin(kFoodGoods), std::end(kFoodGoods), g) != std::end(kFoodGoods);
            if (food_only && !food) continue;
            const bool ordered = std::any_of(orders_.begin(), orders_.end(), [&](const TownOrder& o) { return o.accepted && o.good == g; });
            const bool next_ship = b.id == ship_site() && day_number() <= ship_plan_day_ + p_.ship_every_days + 1;   // blir med neste gang
            if ((hungry && food) || (!next_ship && ((trade_mode_[k] != kTradeSell && !ordered) || !trading_site(b.id))))
                if (start(b.id, -1, true, g, avail)) return true;
        }
    }
    return false;
}

bool Settlement::cargo_due() const {
    if (!ships_.empty()) return true;
    if (trade_post_of(false) >= 0 && day_number() + 3 >= market_next_) return true;
    if (trade_post_of(true) >= 0) {
        const int next = next_merchant_day();
        if (next >= 0 && (next - day_of_year() + 365) % 365 <= p_.cargo_due_days) return true;
    }
    for (const Building& b : buildings_)
        if (load_sum(b.cargo_in) > 0) return true;
    return !dropped_.empty();
}

// Fra lagrene til handelsstedet: det som skal selges, og oppdragene
bool Settlement::job_cargo_out(int id) {
    Agent& a = agents_[id];
    bool selling = false;
    for (int k = 0; k < kGoodCount && !selling; ++k) selling = trade_mode_[k] == kTradeSell;
    for (const TownOrder& o : orders_) selling = selling || o.accepted;
    const int own = ships_.empty() ? -1 : ship_site();   // M73: bygdas egne skip først
    if (!selling && own < 0) return false;
    for (const int run : {0, 1, 2}) {
        const bool ours = run == 0, sea = run == 1;
        if (ours ? own < 0 : (!selling || trade_post_of(sea) < 0)) continue;
        const std::vector<int> place = ours ? std::vector<int>{own} : cargo_place(sea);
        if (place.empty()) continue;
        Building& to = buildings_[place[0]];
        if (to.unreachable_until > tick_) continue;
        Goods want{};
        if (!ours) want = cargo_target(sea, place);
        else for (const ShipPlan& s : ships_) for (int k = 0; k < kGoodCount; ++k) want[k] += s.goods[k];
        const bool soon = ours || (sea && (next_merchant_day() - day_of_year() + 365) % 365 <= 3);
        for (int k = 0; k < kGoodCount; ++k) {
            if (want[k] == 0) continue;
            int need = want[k];
            for (int b : place)
                need -= buildings_[b].cargo_out[k] + buildings_[b].cargo_coming[k] - (ours ? 0 : ship_held(buildings_[b], k, true));
            // Halvfulle bører er bortkastet: vent til det er en halv bør, men ta restene hver femte dag og når skipet snart er her
            if (need <= 0 || (need * 2 < goods_[k].carry && day_number() % 5 != 0 && !soon)) continue;
            const Good g = static_cast<Good>(k);
            const int full = std::min(need, goods_[k].carry);
            int src = -1, src_n = 0;
            float src_d = 0;
            for (const Building& b : buildings_) {
                if (b.state != BuildingState::Done || !is_store(b) || b.unreachable_until > tick_) continue;
                const int n = std::min(full, b.stock[k] - b.stock_reserved_out[k]);
                if (n <= 0) continue;
                const float dx = static_cast<float>(to.x - b.x), dy = static_cast<float>(to.y - b.y), d = dx * dx + dy * dy;
                if (src < 0 || n > src_n || (n == src_n && d < src_d)) { src = b.id; src_n = n; src_d = d; }
            }
            if (src < 0) continue;
            Building& s = buildings_[src];
            const bool heavy = is_heavy(g);
            const Haul haul = heavy ? heavy_haul(g, lot_of(s), lot_of(to))
                                    : haul_for(g, s.x + s.w * 0.5f, s.y + s.h * 0.5f, to.x + to.w * 0.5f, to.y + to.h * 0.5f);
            const int n = std::min({haul.carry, need, s.stock[k] - s.stock_reserved_out[k]});
            const int tile = store_tile(s, a.x, a.y);
            if (n <= 0 || tile < 0 || access_tile(to, a.x, a.y) < 0) continue;
            s.stock_reserved_out[k] += n;
            to.cargo_coming[k] += n;
            a.job = Job{JobKind::CargoOut, tile, src, to.id, 0, 0, n, g};
            if (heavy || n > goods_[k].carry) a.job.vehicle = haul.vehicle;
            request_path(id, tile);
            return true;
        }
    }
    return false;
}

void Settlement::arrive_cargo(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    const int k = gi(j.good), n = j.amount;
    const uint8_t vehicle = j.vehicle;
    if (j.kind == JobKind::CargoIn) {
        if (j.building >= 0) {
            Building& b = buildings_[j.building];
            const bool back = j.team == kCargoBack;
            (back ? b.cargo_out_reserved : b.cargo_in_reserved)[k] -= n;
            (back ? b.cargo_out : b.cargo_in)[k] -= n;
        } else {
            const int i = dropped_at(j.target);
            dropped_[i].reserved[k] -= n;
            dropped_[i].load[k] -= n;
            if (load_sum(dropped_[i].load) == 0) dropped_.erase(dropped_.begin() + i);
        }
        const int store = j.dest_building;
        buildings_[store].stock_reserved_in -= n * goods_[k].weight;   // leveringen reserverer på nytt
        a.carry = n;
        a.carry_good = j.good;
        j = Job{};
        if (!(is_heavy(a.carry_good) && deliver_to(id, store)) && !job_deliver(id)) end_job(id);
        else a.job.vehicle = vehicle;
        return;
    }
    Building& to = buildings_[j.dest_building];
    if (j.stage == 0) {   // ved lageret
        Building& s = buildings_[j.building];
        s.stock_reserved_out[k] -= n;
        s.stock[k] -= n;
        a.carry = n;
        a.carry_good = j.good;
        j.stage = 1;
        const int tile = access_tile(to, a.x, a.y);
        if (tile >= 0) {
            j.target = tile;
            request_path(id, tile);
            return;
        }
        to.cargo_coming[k] -= n;   // stengt inne: tilbake på lager
        j = Job{};
        if (!job_deliver(id)) end_job(id);
        return;
    }
    to.cargo_coming[k] -= n;
    to.cargo_out[k] += a.carry;
    a.carry = 0;
    end_job(id);
}

void Settlement::release_cargo(const Job& j) {
    const int k = gi(j.good);
    if (j.kind == JobKind::CargoOut) {
        if (j.stage == 0) buildings_[j.building].stock_reserved_out[k] -= j.amount;
        buildings_[j.dest_building].cargo_coming[k] -= j.amount;
        return;
    }
    buildings_[j.dest_building].stock_reserved_in -= j.amount * goods_[k].weight;
    if (j.building >= 0) {
        Building& b = buildings_[j.building];
        (j.team == kCargoBack ? b.cargo_out_reserved : b.cargo_in_reserved)[k] -= j.amount;
    } else if (const int i = dropped_at(j.target); i >= 0) {
        dropped_[i].reserved[k] -= j.amount;
    }
}

// Reservasjonene av lasten regnes om fra jobbene etter lasting
void Settlement::rebuild_cargo_reservations() {
    for (Building& b : buildings_) b.cargo_in_reserved = b.cargo_out_reserved = b.cargo_coming = Goods{};
    for (Dropped& d : dropped_) d.reserved = Goods{};
    for (const Agent& a : agents_) {
        const Job& j = a.job;
        if (a.state == AgentState::Dead) continue;
        const int k = gi(j.good);
        if (j.kind == JobKind::CargoOut) buildings_[j.dest_building].cargo_coming[k] += j.amount;
        if (j.kind != JobKind::CargoIn) continue;
        if (j.building >= 0) {
            Building& b = buildings_[j.building];
            (j.team == kCargoBack ? b.cargo_out_reserved : b.cargo_in_reserved)[k] += j.amount;
        } else if (const int i = dropped_at(j.target); i >= 0) {
            dropped_[i].reserved[k] += j.amount;
        }
    }
}

// ---- Lass som blir stående ----

int Settlement::dropped_at(int tile) const {
    for (size_t i = 0; i < dropped_.size(); ++i)
        if (dropped_[i].tile == tile) return static_cast<int>(i);
    return -1;
}

void Settlement::drop_load(int tile, const Goods& load) {
    if (load_sum(load) == 0) return;
    int i = dropped_at(tile);
    if (i < 0) { dropped_.push_back({tile, {}, {}}); i = static_cast<int>(dropped_.size()) - 1; }
    for (int k = 0; k < kGoodCount; ++k) dropped_[i].load[k] += load[k];
}

// ---- Reisen ----

Trip* Settlement::trip_of(int id) {
    for (Trip& t : trips_) if (t.id == id) return &t;
    return nullptr;
}

const Trip* Settlement::trip_of(int id) const {
    for (const Trip& t : trips_) if (t.id == id) return &t;
    return nullptr;
}

void Settlement::end_trip(int id) {
    trips_.erase(std::remove_if(trips_.begin(), trips_.end(), [&](const Trip& t) { return t.id == id; }), trips_.end());
}

// Reisen brytes av (dødsfall, bua er borte): lasset blir stående der den reisende er
void Settlement::abandon_trip(int id) {
    const Trip* t = trip_of(id);
    if (!t) return;
    const Agent& a = agents_[id];
    drop_load(static_cast<int>(std::floor(a.y)) * cost_.w + static_cast<int>(std::floor(a.x)), t->load);
    end_trip(id);
}

const TownLink* Settlement::link_of(int town, bool sea) const {
    for (const TownLink& l : links_)
        if (l.town == town && l.sea == sea) return &l;
    return nullptr;
}

// Bygget er borte: lasten til de nærmeste lagrene med plass som kan nås; resten er tapt
void Settlement::spill_cargo(Building& b) {
    for (int k = 0; k < kGoodCount; ++k) {
        int n = b.cargo_in[k] + b.cargo_out[k];
        const Good g = static_cast<Good>(k);
        const int w = std::max(1, goods_[k].weight);
        while (n > 0) {
            const int s = nearest_store(b.x + b.w * 0.5f, b.y + b.h * 0.5f, g, w, false);
            if (s < 0) break;
            const int m = std::min(n, store_free(buildings_[s]) / w);
            if (m <= 0) break;
            buildings_[s].stock[k] += m;
            n -= m;
        }
        lost_[k] += n;
    }
    b.cargo_in = b.cargo_out = b.cargo_in_reserved = b.cargo_out_reserved = b.cargo_coming = Goods{};
}

void Settlement::debug_add_cargo(int building, Good g, int n, bool out) {
    (out ? buildings_[building].cargo_out : buildings_[building].cargo_in)[gi(g)] += n;
    produced_[gi(g)] += n;
}

}  // namespace sots
