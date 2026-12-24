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
Founders Settlement::send_settlers(int min_people, int keep) {
    Founders out;
    const int alive = alive_count();
    std::vector<int> going;
    for (int h = static_cast<int>(founders_.households.size()) - 1; h >= 0 && static_cast<int>(going.size()) < min_people; --h) {
        std::vector<int> members;
        bool adult = false;
        for (int m : founders_.households[h].members)
            if (!founders_.people[m].dead) {
                members.push_back(m);
                adult = adult || can_work(m);
            }
        if (members.empty() || !adult) continue;
        if (alive - static_cast<int>(going.size() + members.size()) < keep) continue;
        bool stuck = false;
        for (int m : members) {
            const Person& p = founders_.people[m];
            if (p.pregnant_until >= 0 &&
                std::find(members.begin(), members.end(), p.pregnancy_father) == members.end()) stuck = true;
        }
        if (stuck) continue;
        going.insert(going.end(), members.begin(), members.end());
    }
    if (static_cast<int>(going.size()) < min_people) return out;
    std::unordered_map<int, int> new_id, new_household;
    for (int id : going) new_id[id] = static_cast<int>(new_id.size());
    auto remap = [&](int id) { auto it = new_id.find(id); return it == new_id.end() ? -1 : it->second; };
    out.people.resize(going.size());
    const std::vector<uint8_t> line = founder_line();
    for (int id : going) {
        Person p = founders_.people[id];
        carry_kin(id, p);   // SPEK-M72: slekta kjennes igjen også når foreldrene ikke er med
        if (p.line_place < 0 && line[id]) p.line_place = place_;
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
        const int64_t sa = a.stock_in_stores(g), sb = b.stock_in_stores(g);
        const int64_t move = (sa * pb - sb * pa) / (pa + pb);
        if (move < min_amount) continue;
        const int n = static_cast<int>(std::min<int64_t>(move, left));
        out.push_back({g, n});
        left -= n;
    }
    return out;
}

int ship_between(Settlement& from, Settlement& to, int capacity, int min_amount) {
    int total = 0;
    for (auto [g, n] : ship_plan(from, to, capacity, min_amount)) {
        const int got = from.take_from_stores(g, n);
        if (got <= 0) continue;
        from.note_ship_sent(g, got);
        to.receive_ship(g, got);
        total += got;
    }
    return total;
}

void Settlement::note_ship_sent(Good g, int n) {
    events_.push_back({tick_, EventKind::ShipSent, gi(g), n});
}

}  // namespace sots
