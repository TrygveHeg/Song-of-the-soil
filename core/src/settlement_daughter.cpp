// M38: datterbygder og skipsfart mellom bygdene. Hver bygd er sin egen Settlement; det som går mellom dem
// (nybyggere, varer) flyttes her, mellom to tick, og føres i regnskapet som brukt hos den ene og produsert
// hos den andre.
#include "sots/settlement.hpp"

#include <algorithm>
#include <unordered_map>

namespace sots {

int Settlement::take_from_stores(Good g, int n) {
    const int k = gi(g);
    int taken = 0;
    for (Building& s : buildings_) {   // lagrene i id-rekkefølge; det reserverte blir liggende
        if (taken >= n) break;
        if (s.state != BuildingState::Done) continue;
        const int m = std::min(n - taken, s.stock[k] - s.stock_reserved_out[k]);
        if (m <= 0) continue;
        s.stock[k] -= m;
        taken += m;
    }
    consumed_[k] += taken;
    return taken;
}

bool Settlement::has_harbour() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && (types_[b.type].boat || types_[b.type].quay)) return true;   // M70: også kai
    return false;
}

int Settlement::daughter_problem(bool known_by_land, bool by_sea) const {
    if (alive_count() < p_.daughter_min_mother) return 1;
    if (known_by_land) return 0;
    if (!by_sea) return 2;
    return has_harbour() ? 0 : 3;
}

// Hele husstander, nyeste først, til minst min_people er med; de som blir igjen er minst keep. En husstand med en
// gravid kvinne som venter barn med en som ikke blir med, blir igjen (barnet trenger farens gener).
// Slekta bryter opp (family >= 0): husstandene med noen av slekta først. Blir det ingen voksne igjen, drar alle.
std::vector<int> Settlement::pick_settlers(int min_people, int keep, int family) const {
    const int alive = alive_count();
    std::vector<int> going, order;
    for (int h = static_cast<int>(founders_.households.size()) - 1; h >= 0; --h) order.push_back(h);
    const std::vector<uint8_t> fam = family >= 0 ? family_line(family) : std::vector<uint8_t>();
    if (family >= 0)
        std::stable_partition(order.begin(), order.end(), [&](int h) {
            const auto& m = founders_.households[h].members;
            return std::any_of(m.begin(), m.end(), [&](int id) { return !founders_.people[id].dead && fam[id]; });
        });
    int workers = 0;   // v1.14.1: to voksne og fire unger rekker ikke både åker, hus og ved
    for (int h : order) {
        if (static_cast<int>(going.size()) >= min_people && workers >= p_.daughter_adults) break;
        std::vector<int> members;
        int adults = 0;
        for (int m : founders_.households[h].members)
            if (!founders_.people[m].dead) {
                members.push_back(m);
                adults += can_work(m);
            }
        if (adults == 0) continue;
        if (alive - static_cast<int>(going.size() + members.size()) < keep) continue;
        bool stuck = false;
        for (int m : members) {
            const Person& p = founders_.people[m];
            if (p.pregnant_until >= 0 &&
                std::find(members.begin(), members.end(), p.pregnancy_father) == members.end()) stuck = true;
        }
        if (stuck) continue;
        going.insert(going.end(), members.begin(), members.end());
        workers += adults;
    }
    if (static_cast<int>(going.size()) < min_people) return {};
    if (family >= 0) {
        if (std::none_of(going.begin(), going.end(), [&](int id) { return fam[id]; })) return {};
        std::vector<uint8_t> with(founders_.people.size(), 0);
        for (int id : going) with[id] = 1;
        bool adult = false;
        for (const Person& p : founders_.people) adult = adult || (!p.dead && !with[p.id] && can_work(p.id));
        if (!adult) {
            going.clear();
            for (int h : order)
                for (int m : founders_.households[h].members)
                    if (!founders_.people[m].dead) going.push_back(m);
        }
    }
    return going;
}

Founders Settlement::send_settlers(int min_people, int keep, int family) {
    Founders out;
    const std::vector<int> going = pick_settlers(min_people, keep, family);
    if (going.empty()) return out;
    std::unordered_map<int, int> new_id, new_household;
    for (int id : going) new_id[id] = static_cast<int>(new_id.size());
    auto remap = [&](int id) { auto it = new_id.find(id); return it == new_id.end() ? -1 : it->second; };
    out.people.resize(going.size());
    const std::vector<uint8_t> line = founder_line(), fam = family_line(family_);
    for (int id : going) {
        Person p = founders_.people[id];
        carry_kin(id, p);   // SPEK-M72: slekta kjennes igjen også når foreldrene ikke er med
        mark_line(id, p, line, fam);
        const int h = p.household;
        if (!new_household.count(h)) {
            new_household[h] = static_cast<int>(out.households.size());
            Household hh;
            hh.id = new_household[h];
            out.households.push_back(hh);
        }
        p.id = remap(id);
        p.household = new_household[h];
        p.mother = remap(p.mother);
        p.father = remap(p.father);
        p.partner = remap(p.partner);
        std::vector<int> kids;
        for (int c : p.children)
            if (remap(c) >= 0) kids.push_back(remap(c));
        p.children = kids;
        remap_bonds(p.bonds, remap);   // M75
        p.birth_tick -= tick_;   // den nye bygda begynner på tick 0
        if (p.pregnant_until >= 0) {
            p.pregnant_until -= tick_;
            p.pregnancy_father = remap(p.pregnancy_father);
        }
        out.households[p.household].members.push_back(p.id);
        out.people[p.id] = p;
    }
    for (int id : going) leave(id);
    events_.push_back({tick_, EventKind::SettlersLeft, static_cast<int>(going.size()), 0});
    ++daughters_sent_;   // M46
    return out;
}

void Settlement::set_start_founders(Founders f) {
    given_founders_ = std::make_unique<Founders>(std::move(f));
}

void Settlement::receive_ship(Good g, int n) {
    if (n <= 0) return;
    float x = static_cast<float>(ox_), y = static_cast<float>(oy_);
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].boat) { x = b.x + 0.5f; y = b.y + 0.5f; break; }
    store_direct(g, n, x, y);
    shipped_in_[gi(g)] += n;   // v0.99: ikke laget i bygda
    events_.push_back({tick_, EventKind::ShipArrived, gi(g), n});
    const int64_t today = tick_ / ticks_per_day();   // M51: ett skip om dagen kan ta med farsott
    if (today != epidemic_check_day_) { epidemic_check_day_ = today; maybe_epidemic(); }
}

int Settlement::daughter_room(int adults, bool road) const {
    const int horses = horses_free();
    const int carts = road ? std::min<int>(horses, static_cast<int>(stock_in_stores(Good::Cart)) - vehicles_in_use(kVehicleCart)) : 0;
    const int packs = std::min<int>(horses - std::max(0, carts), static_cast<int>(stock_in_stores(Good::PackSaddle)) - vehicles_in_use(kVehiclePack));
    return adults * p_.daughter_load_adult + std::max(0, carts) * p_.daughter_load_cart + std::max(0, packs) * p_.daughter_load_pack;
}

Goods Settlement::take_daughter_goods(int people, int adults, bool by_sea, bool road) {
    Goods got{};
    int room = by_sea ? 1 << 20 : daughter_room(adults, road);
    auto take = [&](Good g, int want) {
        const int n = take_from_stores(g, std::min(want, room / load_of(g)));
        got[gi(g)] += n;
        room -= n * load_of(g);
        return n;
    };
    int food = p_.daughter_goods[gi(Good::Grain)];
    if (!by_sea) food = std::min(food, people * p_.daughter_food);   // resten av lasset må bli ved og tømmer til de første husene
    food -= take(Good::Grain, food);
    for (Good f : kFoodGoods) if (f != Good::Grain && food > 0) food -= take(f, food);
    // Den første hogsten koster tømmer: uten noe med seg får de aldri mer, og de fryser i hjel
    const int first = take(Good::Timber, std::min(p_.daughter_goods[gi(Good::Timber)], p_.daughter_first_timber));
    take(Good::Firewood, p_.daughter_goods[gi(Good::Firewood)]);
    take(Good::Timber, p_.daughter_goods[gi(Good::Timber)] - first);
    return got;
}

int Settlement::ship_site() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && !b.merged && types_[b.type].boat) return b.id;
    return quay();
}

int Settlement::ship_planned(Good g, int not_place) const {
    int n = 0;
    for (const ShipPlan& s : ships_) if (s.place != not_place) n += s.goods[gi(g)];
    return n;
}

int Settlement::ship_loaded(Good g) const {
    const int s = ship_site();
    return s < 0 ? 0 : ship_held(buildings_[s], gi(g), false);
}

// Planen for ett skip, høyst det det er plass til ved havna sammen med de andre planene
void Settlement::set_ship_plan(int place, const Goods& goods) {
    ship_gone(place);
    const int site = ship_site();
    if (site < 0) return;
    int room = cargo_room(buildings_[site]) * 3 / 4;
    for (const ShipPlan& s : ships_) room -= load_sum(s.goods);
    ShipPlan plan;
    plan.place = place;
    auto add = [&](Good g) {
        const int n = std::clamp(room / load_of(g), 0, goods[gi(g)]);
        plan.goods[gi(g)] = n;
        room -= n * load_of(g);
    };
    for (Good g : kFoodGoods) add(g);
    for (int k = 0; k < kGoodCount; ++k)
        if (std::find(std::begin(kFoodGoods), std::end(kFoodGoods), static_cast<Good>(k)) == std::end(kFoodGoods)) add(static_cast<Good>(k));
    ship_plan_day_ = day_number();
    if (load_sum(plan.goods) > 0) ships_.push_back(plan);
}

void Settlement::ship_gone(int place) {
    ships_.erase(std::remove_if(ships_.begin(), ships_.end(), [&](const ShipPlan& s) { return s.place == place; }), ships_.end());
}

int Settlement::load_ship(int place, Good g, int n) {
    const int s = ship_site();
    if (s < 0) return 0;
    Building& b = buildings_[s];
    for (ShipPlan& plan : ships_) {
        if (plan.place != place) continue;
        const int m = std::clamp(std::min(plan.goods[gi(g)], b.cargo_out[gi(g)] - b.cargo_out_reserved[gi(g)]), 0, std::max(0, n));
        plan.goods[gi(g)] -= m;
        b.cargo_out[gi(g)] -= m;
        consumed_[gi(g)] += m;
        return m;
    }
    return 0;
}

void Settlement::land_ship(Good g, int n) {
    const int s = ship_site();
    if (s < 0 || n <= 0) return;
    buildings_[s].cargo_in[gi(g)] += n;
    produced_[gi(g)] += n;
    shipped_in_[gi(g)] += n;
    events_.push_back({tick_, EventKind::ShipArrived, gi(g), n});
    const int64_t today = tick_ / ticks_per_day();
    if (today != epidemic_check_day_) { epidemic_check_day_ = today; maybe_epidemic(); }
}

// Varene som bør gå fra a til b: for hver vare (mat først) halve forskjellen i lager per innbygger, minst ship_min,
// til sammen høyst capacity
std::vector<std::pair<Good, int>> ship_plan(const Settlement& a, const Settlement& b, int capacity, int min_amount) {
    static constexpr Good kShipGoods[] = {Good::Grain, Good::Flour, Good::Fish, Good::Meat, Good::Cheese, Good::Stockfish,
                                          Good::Potato, Good::Firewood, Good::Timber, Good::Planks, Good::Stone, Good::Iron, Good::Clothes};
    std::vector<std::pair<Good, int>> out;
    const int64_t pa = a.alive_count(), pb = b.alive_count();
    if (pa == 0 || pb == 0 || !a.has_harbour() || !b.has_harbour()) return out;
    int left = capacity;
    for (Good g : kShipGoods) {
        if (left <= 0) break;
        const int64_t sa = std::max<int64_t>(0, a.stock_in_stores(g) + a.ship_loaded(g) - a.ship_planned(g, b.place()));
        const int64_t sb = b.stock_in_stores(g) + b.goods_coming(g);
        const int64_t move = (sa * pb - sb * pa) / (pa + pb);
        if (move < min_amount) continue;
        const int n = static_cast<int>(std::min<int64_t>(move, left));
        out.push_back({g, n});
        left -= n;
    }
    return out;
}

// M73: åtte dager før avgang bestemmes lasten, og folk bærer den til naustet
void plan_ship(Settlement& from, const Settlement& to, int capacity, int min_amount) {
    Goods goods{};
    for (auto [g, n] : ship_plan(from, to, capacity, min_amount)) goods[gi(g)] = n;
    from.set_ship_plan(to.place(), goods);
}

// Skipet tar det som ligger der, og setter det i land så langt det er plass ved havna der borte
int ship_between(Settlement& from, Settlement& to) {
    int total = 0;
    const int site = to.ship_site();
    if (from.ship_site() < 0 || site < 0) { from.ship_gone(to.place()); return 0; }
    for (int k = 0; k < kGoodCount; ++k) {
        const Good g = static_cast<Good>(k);
        const int got = from.load_ship(to.place(), g, to.cargo_free(to.buildings()[site]) / to.load_of(g));
        if (got <= 0) continue;
        from.note_ship_sent(g, got);
        to.land_ship(g, got);
        total += got;
    }
    from.ship_gone(to.place());
    return total;
}

void Settlement::note_ship_sent(Good g, int n) {
    events_.push_back({tick_, EventKind::ShipSent, gi(g), n});
}

}  // namespace sots
