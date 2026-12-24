// M72: slekt og nabohjelp mellom bygdene. Folk flytter og gifter seg på tvers, og bygder i nød ber naboene om mat, ved eller
// tak over hodet. mingle() er det eneste stedet der noe går fra en bygd til en annen; det kjøres på hovedtråden hver tiende
// dag, sortert etter sted. Resten av fila er det hver bygd gjør selv: gå til dalkanten, bære hjelpen ut, ta imot.
#include <algorithm>
#include <cmath>
#include <set>
#include <unordered_map>

#include "sots/settlement.hpp"

namespace sots {

namespace {
constexpr int kWinterFrom = 210;

bool is_food(Good g) { return std::find(std::begin(kFoodGoods), std::end(kFoodGoods), g) != std::end(kFoodGoods); }
}  // namespace

// ---- Flyttepakken ----

bool Settlement::departing(int id) const {
    for (const Departure& d : departures_)
        if (std::find(d.ids.begin(), d.ids.end(), id) != d.ids.end()) return true;
    return false;
}

bool Settlement::can_move(const std::vector<int>& ids) const {
    if (ids.empty()) return false;
    auto with = [&](int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (int id : ids) {
        const Person& p = founders_.people[id];
        const JobKind k = agents_[id].job.kind;
        if (p.dead || sick(id) || away(id) || departing(id)) return false;
        if (k == JobKind::Market || k == JobKind::RoadOut || k == JobKind::Aid) return false;
        if (p.pregnant_until >= 0 && !with(p.pregnancy_father)) return false;
        for (int c : p.children) {   // små barn som ikke er med, må ha en annen voksen hjemme
            const Person& kid = founders_.people[c];
            if (kid.dead || with(c) || life_age(c) >= p_.work_age_min) continue;
            bool carer = false;
            for (int m : founders_.households[kid.household].members)
                carer = carer || (!founders_.people[m].dead && !with(m) && life_age(m) >= p_.work_age_min);
            if (!carer) return false;
        }
    }
    return true;
}

MovingGroup Settlement::take_out(const std::vector<int>& ids, int to) {
    std::vector<int> going = ids;   // de eldste først: foreldre får lavere id enn barna i den nye bygda
    std::sort(going.begin(), going.end(), [&](int a, int b) {
        const int64_t ta = founders_.people[a].birth_tick, tb = founders_.people[b].birth_tick;
        return ta != tb ? ta < tb : a < b;
    });
    std::unordered_map<int, int> index;
    for (int id : going) index.emplace(id, static_cast<int>(index.size()));
    auto remap = [&](int id) { auto it = index.find(id); return it == index.end() ? -1 : it->second; };
    MovingGroup g;
    g.from = place_;
    g.tick = tick_;
    const std::vector<uint8_t> line = founder_line();
    for (int id : going) {
        life(id, LifeKind::MovedTo, to);
        Person p = founders_.people[id];
        carry_kin(id, p);
        if (p.line_place < 0 && line[id]) p.line_place = place_;
        p.id = remap(id);
        p.mother = remap(p.mother);
        p.father = remap(p.father);
        p.partner = remap(p.partner);
        p.pregnancy_father = remap(p.pregnancy_father);
        std::vector<int> kids;
        for (int c : p.children) if (remap(c) >= 0) kids.push_back(remap(c));
        p.children = std::move(kids);
        remap_bonds(p.bonds, remap);   // M75: bare de som drar sammen, husker hverandre
        PersonLog lg = logs_[id];
        std::vector<LifeEvent> keep;
        for (LifeEvent e : lg.events) {
            if (e.kind == LifeKind::Workplace || e.kind == LifeKind::TookFarm || e.kind == LifeKind::Retired) continue;   // bygg i den gamle bygda
            if (life_about_person(e.kind) && (e.a = remap(e.a)) < 0) continue;
            keep.push_back(e);
        }
        lg.events = std::move(keep);
        Needs n = needs_[id];
        n.grief_for = remap(n.grief_for);
        n.mourn_for = -1;
        n.mourn_until = 0;
        n.packed = 0;
        g.people.push_back(std::move(p));
        g.logs.push_back(std::move(lg));
        g.needs.push_back(n);
        g.sick.push_back(static_cast<size_t>(id) < sick_.size() ? sick_[id] : Sickness{});
    }
    for (int id : going) {
        leave(id);
        founders_.people[id].moved_to = to;
        founders_.people[id].promised_to = 0;
    }
    return g;
}

// g.tick skal være klokka i den forrige bygda nå, så reisetida regnes med i alderen
std::vector<int> Settlement::take_in(MovingGroup g, int house, int tile) {
    std::vector<int> ids;
    if (g.people.empty()) return ids;
    const int64_t shift = tick_ - g.tick;
    const int days = static_cast<int>(shift / ticks_per_day());
    const int hid = new_household(ox_, oy_);
    if (house >= 0) {
        buildings_[house].household = hid;
        set_home(hid, buildings_[house]);
    }
    const int base = static_cast<int>(founders_.people.size());
    auto id_of = [&](int i) { return i >= 0 ? i + base : -1; };
    const int cx = tile >= 0 ? tile % cost_.w : ox_, cy = tile >= 0 ? tile / cost_.w : oy_;
    for (size_t i = 0; i < g.people.size(); ++i) {
        Person p = std::move(g.people[i]);
        p.mother = id_of(p.mother);
        p.father = id_of(p.father);
        p.partner = id_of(p.partner);
        p.pregnancy_father = id_of(p.pregnancy_father);
        for (int& c : p.children) c = id_of(c);
        remap_bonds(p.bonds, id_of);   // M75
        p.birth_tick += shift;
        if (p.pregnant_until >= 0) p.pregnant_until = std::max(tick_, p.pregnant_until + shift);
        p.household = hid;
        p.kaar = false;
        p.dead = false;
        p.moved_to = -1;
        int px = cx, py = cy;   // tett sammen, i ring utover fra der de kom inn
        for (int k = 0, left = static_cast<int>(i); k < 121; ++k) {
            const int r = static_cast<int>((std::sqrt(static_cast<float>(k)) + 1) / 2), side = 2 * r + 1;
            const int x = cx - r + (k * 7) % side, y = cy - r + (k * 3) % side;
            if (!passable(x, y) || regions_(x, y) != home_region_) continue;
            px = x;
            py = y;
            if (left-- <= 0) break;
        }
        const int id = add_person(std::move(p), px + 0.5f, py + 0.5f);
        PersonLog& lg = logs_[id];
        lg = std::move(g.logs[i]);
        for (LifeEvent& e : lg.events) {
            e.tick += shift;
            if (life_about_person(e.kind)) e.a = id_of(e.a);
        }
        needs_[id] = g.needs[i];
        needs_[id].grief_for = id_of(needs_[id].grief_for);
        needs_[id].hunger = std::min(needs_[id].hunger, p_.start_hunger_max);
        needs_[id].warmth = 1.f;
        sick_[id] = Sickness{};
        for (size_t k = 0; k < std::size(sick_[id].immune_until); ++k)
            sick_[id].immune_until[k] = g.sick[i].immune_until[k] > 0 ? std::max(0, g.sick[i].immune_until[k] + days) : g.sick[i].immune_until[k];
        life(id, LifeKind::MovedFrom, g.from);
        ids.push_back(id);
    }
    moved_in_year_ += static_cast<int>(ids.size());
    return ids;
}

// ---- Til dalkanten ----

bool Settlement::depart(const std::vector<int>& ids, int to, uint8_t why, int days, int tile) {
    if (!can_move(ids)) return false;
    Departure d;
    d.ids = ids;
    d.to = to;
    d.tile = tile;
    d.day = day_number();
    d.days = days;
    d.why = why;
    departures_.push_back(std::move(d));
    return true;
}

bool Settlement::job_depart(int id) {
    const Departure* d = nullptr;
    for (const Departure& o : departures_)
        if (std::find(o.ids.begin(), o.ids.end(), id) != o.ids.end()) d = &o;
    if (!d) return false;
    Agent& a = agents_[id];
    a.job = Job{JobKind::Depart, d->tile, -1, -1, 0, 0};
    const bool there = d->tile < 0 || a.need_cooldown > 0 || region_at(a.x, a.y) != regions_[d->tile] ||
                       std::hypot(d->tile % cost_.w + 0.5f - a.x, d->tile / cost_.w + 0.5f - a.y) < 3.f;
    if (!there) { request_path(id, d->tile); return true; }
    a.job.stage = 1;
    a.state = AgentState::Working;
    a.job.ticks_left = static_cast<int>(ticks_per_day()) / 4 + 1;
    return true;
}

// Følget drar når alle er framme ved dalkanten, eller når de har ventet lenge nok på hverandre
void Settlement::depart_day() {
    std::vector<Departure> going;
    for (size_t i = 0; i < departures_.size();) {
        Departure& d = departures_[i];
        d.ids.erase(std::remove_if(d.ids.begin(), d.ids.end(), [&](int id) { return founders_.people[id].dead; }), d.ids.end());
        const bool ready = std::all_of(d.ids.begin(), d.ids.end(), [&](int id) {
            return agents_[id].job.kind == JobKind::Depart && agents_[id].job.stage == 1;
        });
        if (!d.ids.empty() && !ready && day_number() < d.day + p_.kin_walk_days) { ++i; continue; }
        if (!d.ids.empty()) going.push_back(d);
        departures_.erase(departures_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    for (const Departure& d : going) {
        int first = d.ids[0];
        for (int id : d.ids) {
            const Person &p = founders_.people[id], &q = founders_.people[first];
            if (d.why == kMoveMarriage ? p.promised_to != 0 : p.birth_tick < q.birth_tick) first = id;
        }
        Convoy c;
        c.from = place_;
        c.to = d.to;
        c.why = d.why;
        c.sick = epidemic_active();
        c.arrive = tick_ + d.days * ticks_per_day();
        c.people = take_out(d.ids, d.to);
        convoys_.push_back(std::move(c));
        events_.push_back({tick_, d.why == kMoveMarriage ? EventKind::MarriedOut : EventKind::LeftForNeighbour, first, d.to});
    }
}

int Settlement::free_houses() const {
    int n = 0;
    for (const Building& b : buildings_)
        n += b.state == BuildingState::Done && types_[b.type].housing > 0 && !types_[b.type].retire_house && b.household < 0;
    return n;
}

// Eier: den eldste voksne i en husstand som har et eget hus (ikke innerst, ikke hjemmeboende)
bool Settlement::owns_house(int id) const {
    const int h = founders_.people[id].household, b = house_of(h);
    if (b < 0 || buildings_[b].household != h) return false;
    for (int m : founders_.households[h].members)
        if (!founders_.people[m].dead && founders_.people[m].birth_tick < founders_.people[id].birth_tick) return false;
    return true;
}

// ---- Naboforholdet ----

void Settlement::set_neighbour(int place, const std::string& name, int town) {
    Neighbour& n = neighbours_[place];
    n.name = name;
    n.town = town;
}

void Settlement::change_goodwill(int place, float d) {
    auto it = neighbours_.find(place);
    if (it != neighbours_.end()) it->second.goodwill = std::clamp(it->second.goodwill + d, -100.f, 100.f);
}

bool Settlement::has_neighbour() const {
    return std::any_of(neighbours_.begin(), neighbours_.end(), [](const auto& n) { return n.second.alive; });
}

int Settlement::help_surplus(Good g) const {
    if (g == Good::Firewood)
        return static_cast<int>(std::max(0.0, static_cast<double>(stock_in_stores(g)) - p_.help_keep_days * firewood_per_day(true)));
    if (!is_food(g)) return 0;
    double food = 0;
    for (Good f : kFoodGoods) food += static_cast<double>(stock_in_stores(f));
    const double extra = food - p_.help_keep_days * grain_per_day();
    return static_cast<int>(std::clamp(extra, 0.0, static_cast<double>(stock_in_stores(g))));
}

int Settlement::help_need() const {
    if (alive_count() == 0) return 0;
    if (food_days_now() < p_.help_need_days) return 1;
    const int day = day_of_year();
    const float per_day = firewood_per_day(true);
    if (day >= 150 && per_day > 0 && static_cast<float>(goods_in_world(Good::Firewood)) < p_.help_need_days * per_day) return 2;
    return 0;
}

int Settlement::help_amount(int need) const {
    return static_cast<int>(std::ceil(p_.help_amount_days * (need == 2 ? firewood_per_day(true) : grain_per_day())));
}

int Settlement::help_problem(int place) const {
    const auto it = neighbours_.find(place);
    if (it == neighbours_.end()) return 1;
    if (!it->second.alive) return 4;
    if (ask_place_ >= 0) return 5;
    if (help_need() == 0) return 2;
    return day_number() - it->second.asked_day < p_.help_every_player ? 3 : 0;
}

// ---- Hjelpen bæres ut ----

void Settlement::promise_help(const HelpPromise& p) {
    promises_.push_back(p);
    events_.push_back({tick_, EventKind::HelpGiven, p.to, p.left});
}

bool Settlement::job_aid(int id) {
    if (promises_.empty()) return false;
    promises_.erase(std::remove_if(promises_.begin(), promises_.end(), [&](const HelpPromise& p) {
        if (day_number() <= p.until && p.left > 0) return false;
        return std::none_of(agents_.begin(), agents_.end(), [&](const Agent& a) {   // et avbrutt lass skal tilbake hit
            return a.job.kind == JobKind::Aid && a.job.stage <= 1 && a.job.dest_building == p.to && a.job.good == p.good;
        });
    }), promises_.end());
    if (!can_work(id) || pregnant(id) || sick(id) || road_out_carer(id)) return false;
    int crew = 0;
    for (const Agent& a : agents_) crew += a.job.kind == JobKind::Aid;
    if (crew >= p_.help_crew) return false;
    Agent& a = agents_[id];
    if (region_at(a.x, a.y) != home_region_) return false;
    for (HelpPromise& p : promises_) {
        if (p.left <= 0 || day_number() > p.until) continue;
        if (is_food(p.good) && food_days_now() < p_.help_need_days) continue;   // egne folk først
        const int s = nearest_store(a.x, a.y, p.good, 0, true);
        if (s < 0) continue;
        const Building& st = buildings_[s];
        TownLink l;
        l.exit_x = p.exit_x;
        l.exit_y = p.exit_y;
        const int site = p.sea ? ship_site() : -1;
        if (p.sea && site < 0) continue;
        const int exit = p.sea ? access_tile(buildings_[site], a.x, a.y) : exit_tile(l), from = access_tile(st, a.x, a.y);
        if (exit < 0 || from < 0) continue;
        // Redskapen som i M73: slede på snø, vogn når veien er sammenhengende helt fram, ellers kløv eller til fots
        uint8_t vehicle = kVehicleNone;
        int room = p_.market_foot;
        if (horses_free() > 0 && snow_cm_ < p_.horse_start_snow) {
            const int c = road_component(st.x + st.w * 0.5f, st.y + st.h * 0.5f, p_.cart_reach + std::max(st.w, st.h) / 2);
            const bool road = c >= 0 && c == road_component(exit % cost_.w + 0.5f, exit / cost_.w + 0.5f, p_.cart_reach) && (p.sea || p.road);
            if (snow_cm_ >= p_.sled_snow) { vehicle = kVehicleSled; room = p_.market_cart; }
            else if (road && stock_in_stores(Good::Cart) > vehicles_in_use(kVehicleCart)) { vehicle = kVehicleCart; room = p_.market_cart; }
            else if (stock_in_stores(Good::PackSaddle) > vehicles_in_use(kVehiclePack)) { vehicle = kVehiclePack; room = p_.market_pack; }
        }
        const int k = gi(p.good), n = std::min({room / load_of(p.good), p.left, st.stock[k] - st.stock_reserved_out[k]});
        if (n <= 0) continue;
        buildings_[s].stock_reserved_out[k] += n;
        p.left -= n;
        a.job = Job{JobKind::Aid, from, s, p.to, 0, 0, n, p.good};
        a.job.vehicle = vehicle;
        request_path(id, from);
        return true;
    }
    return false;
}

void Settlement::arrive_aid(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    if (j.stage == 3) { end_job(id); return; }
    if (j.stage == 1) { aid_leaves(id, 0.f); return; }
    const HelpPromise* p = nullptr;
    for (const HelpPromise& o : promises_) if (o.to == j.dest_building && o.good == j.good) { p = &o; break; }
    TownLink l;
    if (p) { l.exit_x = p->exit_x; l.exit_y = p->exit_y; }
    const int site = p && p->sea ? ship_site() : -1;
    const int exit = !p ? -1 : p->sea ? (site < 0 ? -1 : access_tile(buildings_[site], a.x, a.y)) : exit_tile(l);
    Building& s = buildings_[j.building];
    if (exit < 0 || s.state != BuildingState::Done || s.stock[gi(j.good)] < j.amount) { release_job(a); end_job(id); return; }
    s.stock_reserved_out[gi(j.good)] -= j.amount;
    s.stock[gi(j.good)] -= j.amount;
    a.carry = j.amount;
    a.carry_good = j.good;
    j.stage = 1;
    j.target = exit;
    request_path(id, exit);
}

// Ute av dalen: varene er på reise, og hun er hjemme igjen når hun har gått begge veier
void Settlement::aid_leaves(int id, float extra_days) {
    Agent& a = agents_[id];
    Job& j = a.job;
    a.path.clear();
    a.path_i = 0;
    int days = 0;
    for (const HelpPromise& o : promises_) if (o.to == j.dest_building && o.good == j.good) { days = o.days; break; }
    if (days <= 0) {
        const auto it = neighbours_.find(j.dest_building);
        days = std::max(1, it == neighbours_.end() ? 0 : it->second.days);
    }
    const float ride = j.vehicle != kVehicleNone ? p_.market_ride * std::max(0.1f, horse_speed()) : 1.f;
    const int64_t one_way = std::max<int64_t>(1, std::llround((days / ride + extra_days) * ticks_per_day()));
    Convoy c;
    c.from = place_;
    c.to = j.dest_building;
    c.arrive = tick_ + one_way;
    c.goods[gi(j.good)] = a.carry;
    if (j.good == Good::Grain)   // M76: det som er sendt, skal betales tilbake
        for (GrainLoan& l : loans_)
            if (l.place == j.dest_building && l.promised && !l.late) l.sent = std::min(l.amount, l.sent + a.carry);
    consumed_[gi(j.good)] += a.carry;   // føres som produsert hos mottakeren (gift_in)
    a.carry = 0;
    convoys_.push_back(std::move(c));
    j.stage = 2;
    a.state = AgentState::Working;
    j.ticks_left = static_cast<int>(2 * one_way);
}

void Settlement::finish_aid(int id) {
    Agent& a = agents_[id];
    const int house = house_of(founders_.people[id].household);
    int tile = house >= 0 ? access_tile(buildings_[house], a.x, a.y) : -1;
    if (tile < 0)
        if (const int s = food_store(a.x, a.y).first; s >= 0) tile = access_tile(buildings_[s], a.x, a.y);
    if (tile < 0) { end_job(id); return; }
    a.job.stage = 3;
    a.job.target = tile;
    request_path(id, tile);
}

// Gaven settes av ved handelsbua, ellers på nærmeste lager; det det ikke er plass til, blir liggende i bygda til noen bærer det inn
void Settlement::gift_in(const Goods& goods, int from) {
    const int post = trade_post();
    int total = 0;
    float value = 0;
    Goods rest{};
    for (int k = 0; k < kGoodCount; ++k) {
        int n = goods[k];
        if (n <= 0) continue;
        total += n;
        value += n * goods_[k].value;
        produced_[k] += n;
        shipped_in_[k] += n;
        if (post >= 0) { buildings_[post].cargo_in[k] += n; continue; }
        const int w = std::max(1, goods_[k].weight);
        while (n > 0) {
            const int s = nearest_store(ox_ + 0.5f, oy_ + 0.5f, static_cast<Good>(k), w, false);
            if (s < 0) break;
            const int m = std::min(n, store_free(buildings_[s]) / w);
            if (m <= 0) break;
            buildings_[s].stock[k] += m;
            n -= m;
        }
        rest[k] = n;
    }
    if (total == 0) return;
    if (load_sum(rest) > 0) {
        const int origin = oy_ * cost_.w + ox_, tile = stand_tile(origin);
        drop_load(tile >= 0 ? tile : origin, rest);
    }
    change_goodwill(from, std::min(p_.goodwill_help, value / 5.f));
    events_.push_back({tick_, EventKind::HelpCame, from, total});
}

// ---- Møtet mellom bygdene ----

struct Mingler {
    struct Way { bool sea = false, road = false; float cost = 0, exit_x = 0.5f, exit_y = 0.5f; };
    std::vector<MingleParty*> p;           // etter sted
    std::vector<std::vector<int>> near;    // indekser i p
    std::vector<int> incoming;             // husstander på vei hit som trenger et hus

    explicit Mingler(std::vector<MingleParty>& parties) {
        for (MingleParty& q : parties) if (q.s && q.place >= 0) p.push_back(&q);
        std::sort(p.begin(), p.end(), [](const MingleParty* a, const MingleParty* b) { return a->place < b->place; });
        near.resize(p.size());
        for (size_t i = 0; i < p.size(); ++i)
            for (size_t j = 0; j < p.size(); ++j)
                if (i != j && (knows(*p[i], *p[j]) || knows(*p[j], *p[i]))) near[i].push_back(static_cast<int>(j));
        incoming.assign(p.size(), 0);
        auto expect = [&](int place, uint8_t why) {
            const int j = index(place);
            if (j >= 0 && why != kMoveMarriage) ++incoming[j];
        };
        for (const MingleParty* q : p) {
            for (const Departure& d : q->s->departures_) expect(d.to, d.why);
            for (const Convoy& c : q->s->convoys_) if (!c.people.people.empty()) expect(c.to, c.why);
        }
    }

    static bool knows(const MingleParty& a, const MingleParty& b) {
        if (a.player && b.player) return true;
        if (std::find(a.neighbours.begin(), a.neighbours.end(), b.place) != a.neighbours.end()) return true;
        if (b.town < 0) return false;
        for (const TownLink& l : a.s->links_) if (l.town == b.town) return true;
        return false;
    }
    int index(int place) const {
        for (size_t i = 0; i < p.size(); ++i) if (p[i]->place == place) return static_cast<int>(i);
        return -1;
    }
    Settlement& s(int i) const { return *p[i]->s; }
    bool alive(int i) const { return s(i).alive_count() > 0; }
    static bool winter(const Settlement& q) { return q.day_of_year() >= kWinterFrom; }

    // Veien fra i til j: den billigste lenka en av dem har, ellers anslått etter avstanden
    Way way(int i, int j) const {
        const MingleParty &a = *p[i], &b = *p[j];
        const float dx = static_cast<float>(b.x - a.x), dy = static_cast<float>(b.y - a.y), most = std::max({std::abs(dx), std::abs(dy), 1.f});
        Way w;
        w.exit_x = 0.5f + 0.5f * dx / most;
        w.exit_y = 0.5f + 0.5f * dy / most;
        bool found = false;
        auto look = [&](const std::vector<TownLink>& links, int town, bool mine) {
            if (town < 0) return;
            for (const TownLink& l : links) {
                if (l.town != town || (found && l.cost >= w.cost)) continue;
                found = true;
                w.sea = l.sea;
                w.road = l.road;
                w.cost = l.cost;
                if (mine && !l.sea) { w.exit_x = l.exit_x; w.exit_y = l.exit_y; }
            }
        };
        look(a.s->links_, b.town, true);
        if (!found) look(b.s->links_, a.town, false);
        if (!found) {
            const float km = std::sqrt(dx * dx + dy * dy);
            w.cost = km * a.s->p_.kin_own_cost;
            w.sea = km > 8.f && a.s->has_harbour() && b.s->has_harbour();
        }
        return w;
    }
    int days(int i, const Way& w) const {
        const SettlementParams& q = s(i).p_;
        return std::min(q.market_days_max, static_cast<int>(std::lround(q.market_days_base + q.market_days_per_km * w.cost)));
    }
    int exit(int i, const Way& w) const {
        const Settlement& q = s(i);
        if (w.sea) {
            const int site = q.ship_site();
            return site < 0 ? -1 : q.access_tile(q.buildings_[site], q.ox_ + 0.5f, q.oy_ + 0.5f);
        }
        TownLink l;
        l.exit_x = w.exit_x;
        l.exit_y = w.exit_y;
        return q.exit_tile(l);
    }
    // Der de kommer inn i dalen: dalkanten eller havna, eller bygda når det er for langt å gå
    int entry(int i, int from) const {
        if (from < 0) return -1;
        const Settlement& q = s(i);
        const int t = exit(i, way(i, from));
        if (t < 0 || q.regions_[t] != q.home_region_) return -1;
        return std::hypot(t % q.cost_.w - q.ox_, t / q.cost_.w - q.oy_) > q.p_.kin_walk_max ? -1 : t;
    }
    bool send(int i, int j, const std::vector<int>& ids, uint8_t why) {
        const Way w = way(i, j);
        if (!s(i).depart(ids, p[j]->place, why, days(i, w), exit(i, w))) return false;
        if (why != kMoveMarriage) ++incoming[j];
        return true;
    }
    static std::vector<int> living(const Settlement& q, int household) {
        std::vector<int> out;
        for (int m : q.founders_.households[household].members) if (!q.founders_.people[m].dead) out.push_back(m);
        return out;
    }

    void meet() {
        for (size_t i = 0; i < p.size(); ++i) {
            Settlement& q = s(static_cast<int>(i));
            const int today = q.day_number();
            const float fade = q.kin_day_ < 0 ? 0.f : q.p_.goodwill_fade * static_cast<float>(today - q.kin_day_) / 365.f;
            q.kin_day_ = today;
            for (auto& [place, n] : q.neighbours_) {
                n.goodwill = n.goodwill > 0 ? std::max(0.f, n.goodwill - fade) : std::min(0.f, n.goodwill + fade);
                n.alive = false;   // de som er her, settes under
            }
            for (int j : near[i]) {
                q.set_neighbour(p[j]->place, p[j]->name, p[j]->town);
                Neighbour& n = q.neighbours_[p[j]->place];
                n.alive = alive(j);
                n.epidemic = n.alive && s(j).epidemic_active();   // M76
                n.hungry = n.alive && s(j).food_days_now() < q.params().case_short_days ? s(j).help_amount(1) : 0;
                n.days = days(static_cast<int>(i), way(static_cast<int>(i), j));
            }
        }
        share_goodwill();
    }
    void share_goodwill() {
        for (size_t i = 0; i < p.size(); ++i)
            for (int j : near[i]) {
                const auto& them = s(j).neighbours_;
                const auto it = them.find(p[i]->place);
                s(static_cast<int>(i)).neighbours_[p[j]->place].theirs = it == them.end() ? 0.f : it->second.goodwill;
            }
    }

    // Den nærmeste levende bygda, regnet fra stedet
    int nearest(int place_index) const {
        int best = -1;
        float best_d = 0;
        for (size_t j = 0; j < p.size(); ++j) {
            if (!alive(static_cast<int>(j))) continue;
            const float d = place_index < 0 ? 0.f : std::hypot(static_cast<float>(p[j]->x - p[place_index]->x), static_cast<float>(p[j]->y - p[place_index]->y));
            if (best < 0 || d < best_d) { best = static_cast<int>(j); best_d = d; }
        }
        return best;
    }

    void deliver() {
        for (size_t i = 0; i < p.size(); ++i) {
            Settlement& from = s(static_cast<int>(i));
            const bool stopped = !alive(static_cast<int>(i));   // en tom bygd har ingen klokke som går
            std::map<int, Goods> gifts;
            for (size_t c = 0; c < from.convoys_.size();) {
                if (!stopped && from.convoys_[c].arrive > from.tick_) { ++c; continue; }
                int to = index(from.convoys_[c].to);
                if (to < 0 || !alive(to)) to = stopped ? nearest(static_cast<int>(i)) : static_cast<int>(i);   // bygda er borte: de snur
                if (to < 0) { ++c; continue; }
                Convoy q = std::move(from.convoys_[c]);
                from.convoys_.erase(from.convoys_.begin() + static_cast<std::ptrdiff_t>(c));
                for (int k = 0; k < kGoodCount; ++k) if (q.goods[k] > 0) gifts[to][k] += q.goods[k];
                if (!q.people.people.empty()) welcome(static_cast<int>(i), to, std::move(q));
            }
            for (const auto& [to, goods] : gifts) s(to).gift_in(goods, p[i]->place);
        }
    }
    void welcome(int from, int to, Convoy c) {
        Settlement& q = s(to);
        const bool wedding = c.why == kMoveMarriage;
        c.people.tick = std::max(c.people.tick, s(from).tick_);
        if (!wedding) incoming[to] = std::max(0, incoming[to] - 1);
        const std::vector<int> ids = q.take_in(std::move(c.people), wedding ? -1 : q.free_house(), from == to ? -1 : entry(to, from));
        int head = ids[0];   // eldste først
        for (int id : ids) if (q.founders_.people[id].promised_to != 0) head = id;
        q.events_.push_back({q.tick_, wedding ? EventKind::MarriedIn : EventKind::NeighboursCame, head, p[from]->place});
        if (wedding) wed(q, head);
        if (c.sick && from != to) {   // smitten følger med, som når skipet kommer
            const int64_t today = q.tick_ / q.ticks_per_day();
            if (today != q.epidemic_check_day_) { q.epidemic_check_day_ = today; q.maybe_epidemic(); }
        }
    }
    static void wed(Settlement& q, int id) {
        Person& a = q.founders_.people[id];
        const uint64_t me = q.kin_id(id), other = a.promised_to;
        a.promised_to = 0;
        if (other == 0) return;
        for (Person& b : q.founders_.people) {
            if (b.dead || b.promised_to != me || q.kin_id(b.id) != other) continue;
            b.promised_to = 0;
            if (b.sex == a.sex || !q.unmarried(b.id)) return;
            const int w = a.sex == Sex::Female ? a.id : b.id, m = w == a.id ? b.id : a.id;
            q.marry(w, m);
            return;
        }
    }
    // Døde den ene, eller kom de aldri fram til hverandre, løses løftet
    void free_promises() {
        std::set<uint64_t> alive_ids;
        for (const MingleParty* q : p) {
            for (const Person& a : q->s->founders_.people) if (!a.dead && a.promised_to != 0) alive_ids.insert(q->s->kin_id(a.id));
            for (const Convoy& c : q->s->convoys_)
                for (const Person& a : c.people.people) if (a.promised_to != 0) alive_ids.insert(a.uid);
        }
        for (const MingleParty* q : p) {
            for (Person& a : q->s->founders_.people)
                if (a.promised_to != 0 && !alive_ids.count(a.promised_to)) a.promised_to = 0;
        }
    }

    // ---- Hjelp ----

    static Good best_gift(const Settlement& giver, int need) {
        if (need == 2) return Good::Firewood;
        Good best = Good::Grain;
        for (Good f : kFoodGoods) if (giver.help_surplus(f) > giver.help_surplus(best)) best = f;
        return best;
    }
    bool reachable(int i, int j) const { return !way(i, j).sea || (s(i).has_harbour() && s(j).has_harbour()); }
    void promise(int giver, int to, Good g, int amount) {
        const Way w = way(giver, to);
        Settlement& q = s(giver);
        HelpPromise h;
        h.to = p[to]->place;
        h.good = g;
        h.left = amount;
        h.until = q.day_number() + q.p_.help_until;
        h.days = days(giver, w);
        h.town = p[to]->town;
        h.exit_x = w.exit_x;
        h.exit_y = w.exit_y;
        h.sea = w.sea;
        h.road = w.road;
        q.promise_help(h);
    }
    // M76: kornlånene. Først blir lånet et løfte som bæres ut. Ved forfall sender låntakeren kornet tilbake med rentene, så langt
    // de har mat selv; det som mangler, får vente ett år
    void loans() {
        for (size_t i = 0; i < p.size(); ++i) {
            const int me = static_cast<int>(i);
            Settlement& q = s(me);
            for (size_t k = 0; k < q.loans_.size();) {
                GrainLoan& l = q.loans_[k];
                const int j = index(l.place);
                bool over = j < 0 || !alive(j);
                if (!over && !l.promised) {
                    const int n = static_cast<int>(std::min<int64_t>(l.amount, q.stock_in_stores(Good::Grain)));
                    over = n <= 0 || !reachable(me, j);
                    if (!over) {
                        l.amount = n;
                        l.promised = true;
                        promise(me, j, Good::Grain, n);
                    }
                } else if (!over && q.day_number() >= l.due) {
                    const int owed = l.late ? l.sent : static_cast<int>(std::ceil(static_cast<float>(l.sent) * (1.f + q.p_.case_loan_interest)));
                    Settlement& b = s(j);
                    const double spare = static_cast<double>(b.stock_in_stores(Good::Grain)) - b.p_.help_need_days * b.grain_per_day();
                    const int n = b.take_from_stores(Good::Grain, static_cast<int>(std::clamp(spare, 0.0, static_cast<double>(owed))));
                    if (n > 0) {
                        Convoy c;
                        c.from = p[j]->place;
                        c.to = p[i]->place;
                        c.arrive = b.tick_ + static_cast<int64_t>(days(j, way(j, me))) * b.ticks_per_day();
                        c.goods[gi(Good::Grain)] = n;
                        b.convoys_.push_back(std::move(c));
                    }
                    over = l.late || n >= owed;
                    l.sent = owed - n;
                    l.late = true;
                    l.due += 365;
                }
                if (over) q.loans_.erase(q.loans_.begin() + static_cast<std::ptrdiff_t>(k));
                else ++k;
            }
        }
    }
    void answers() {
        for (size_t i = 0; i < p.size(); ++i) {
            Settlement& q = s(static_cast<int>(i));
            for (size_t k = 0; k < q.asks_.size();) {
                const NeighbourAsk a = q.asks_[k];
                const int j = index(a.place);
                const bool gone = j < 0 || !alive(j) || !alive(static_cast<int>(i));
                if (!gone && !a.accepted && q.day_number() <= a.until) { ++k; continue; }
                q.asks_.erase(q.asks_.begin() + static_cast<std::ptrdiff_t>(k));
                if (gone) continue;
                if (!a.accepted) { s(j).change_goodwill(p[i]->place, -q.p_.goodwill_no); continue; }
                if (a.kind == AskKind::Refugees) {
                    refuge(j, static_cast<int>(i), a.household);
                } else {
                    const int n = static_cast<int>(std::min<int64_t>(a.amount, q.stock_in_stores(a.good)));
                    if (n > 0 && reachable(static_cast<int>(i), j)) promise(static_cast<int>(i), j, a.good, n);
                }
            }
        }
    }
    void ask(int to, int from, AskKind kind, Good g, int amount, int household) {
        Settlement& q = s(to);
        NeighbourAsk a;
        a.id = q.next_ask_++;
        a.place = p[from]->place;
        a.kind = kind;
        a.good = g;
        a.amount = amount;
        a.household = household;
        a.until = q.day_number() + q.p_.help_answer_days;
        q.asks_.push_back(a);
        q.events_.push_back({q.tick_, kind == AskKind::Goods ? EventKind::HelpAsked : EventKind::RefugeesAsk, a.place,
                             kind == AskKind::Goods ? gi(g) : amount});
    }
    void help() {
        for (size_t at = 0; at < p.size(); ++at) {
            const int i = static_cast<int>(at);
            Settlement& q = s(i);
            if (!alive(i)) continue;
            if (p[i]->player) {   // spilleren ber selv
                if (q.ask_place_ < 0) continue;
                const int j = index(q.ask_place_), need = q.help_need();
                const int place = std::exchange(q.ask_place_, -1);
                q.neighbours_[place].asked_day = q.day_number();
                int n = 0;
                Good g = Good::Grain;
                if (j >= 0 && alive(j) && need != 0 && reachable(j, i)) {
                    g = best_gift(s(j), need);
                    const float liking = std::clamp((s(j).neighbours_[p[i]->place].goodwill + 20.f) / 60.f, 0.f, 1.f);
                    n = static_cast<int>(static_cast<float>(std::min(s(j).help_surplus(g) / 2, q.help_amount(need))) * liking);
                }
                if (n >= q.p_.help_min) promise(j, i, g, n);
                else q.events_.push_back({q.tick_, EventKind::HelpRefused, place, 0});
                continue;
            }
            const int need = q.help_need();
            if (need == 0 || q.day_number() - q.help_day_ < q.p_.help_every) continue;
            int best = -1, best_n = 0;
            Good best_g = Good::Grain;
            for (int j : near[i]) {   // den med mest å avse, så den med best forhold
                if (!alive(j) || !reachable(j, i)) continue;
                const Good g = best_gift(s(j), need);
                const int n = std::min(s(j).help_surplus(g) / 2, q.help_amount(need));
                if (n < q.p_.help_min) continue;
                if (p[j]->player && !s(j).asks_.empty()) continue;   // én forespørsel om gangen
                const float like = q.neighbours_[p[j]->place].goodwill;
                if (best >= 0 && (n < best_n || (n == best_n && like <= q.neighbours_[p[best]->place].goodwill))) continue;
                best = j;
                best_n = n;
                best_g = g;
            }
            if (best < 0) continue;
            q.help_day_ = q.day_number();
            if (p[best]->player) ask(best, i, AskKind::Goods, best_g, best_n, -1);
            else if (s(best).neighbours_[p[i]->place].goodwill >= s(best).p_.goodwill_least) promise(best, i, best_g, best_n);
            else q.change_goodwill(p[best]->place, -q.p_.goodwill_no);
        }
    }

    // ---- Flyktninger ----

    std::vector<int> refugee_households(int i, int household) const {
        const Settlement& q = s(i);
        std::vector<int> out;
        for (const Household& h : q.founders_.households) {
            if (household >= 0 && h.id != household) continue;
            const std::vector<int> ids = living(q, h.id);
            if (!ids.empty() && q.can_move(ids)) out.push_back(h.id);
        }
        return out;
    }
    void refuge(int i, int j, int household) {   // fra i til j
        bool went = false;
        for (int h : refugee_households(i, household)) went = send(i, j, living(s(i), h), kMoveRefugee) || went;
        if (went) s(i).change_goodwill(p[j]->place, s(i).p_.goodwill_refugees);
    }
    int beds(int j) const {
        const Settlement& q = s(j);
        int n = 0;
        for (const Building& b : q.buildings_)
            if (b.state == BuildingState::Done && q.types_[b.type].housing > 0 && !q.types_[b.type].retire_house) n += std::max(0, q.house_beds_free(b));
        return n;
    }
    void refugees() {
        for (size_t at = 0; at < p.size(); ++at) {
            const int i = static_cast<int>(at);
            Settlement& q = s(i);
            if (p[i]->player || !alive(i) || !q.departures_.empty() || q.day_number() - q.refugee_day_ < q.p_.help_every) continue;
            int household = -2;
            if (q.alive_count() <= q.p_.refugee_few) household = -1;
            else
                for (const Household& h : q.founders_.households)
                    if (h.burned_until > q.tick_ && q.house_of(h.id) < 0 && q.can_move(living(q, h.id))) { household = h.id; break; }
            if (household == -2) continue;
            int n = 0;
            for (int h : refugee_households(i, household)) n += static_cast<int>(living(q, h).size());
            if (n == 0) continue;
            q.refugee_day_ = q.day_number();
            int to = -1;
            for (int j : near[i])
                if (to < 0 && !p[j]->player && alive(j) && s(j).alive_count() > s(j).p_.refugee_few && beds(j) >= n &&
                    s(j).neighbours_[p[i]->place].goodwill >= s(j).p_.goodwill_least) to = j;
            if (to >= 0) { refuge(i, to, household); continue; }
            for (int j : near[i])
                if (p[j]->player && alive(j) && s(j).asks_.empty()) { ask(j, i, AskKind::Refugees, Good::Grain, n, household); break; }
        }
    }

    // ---- Flytting ----

    void unhappy() {
        for (size_t at = 0; at < p.size(); ++at) {
            const int i = static_cast<int>(at);
            Settlement& q = s(i);
            if (!alive(i) || winter(q)) continue;
            for (size_t h = 0; h < q.founders_.households.size(); ++h) {
                if (!q.founders_.households[h].leaving) continue;
                const std::vector<int> ids = living(q, static_cast<int>(h));
                if (!q.can_move(ids)) continue;
                int to = -1;
                float best = 0;
                for (int j : near[i]) {
                    if (!alive(j) || s(j).free_houses() <= incoming[j]) continue;
                    const float mood = s(j).overview().mood_avg;
                    if (to < 0 || mood > best) { to = j; best = mood; }
                }
                if (to < 0) { q.emigrate(static_cast<int>(h)); continue; }
                if (!send(i, to, ids, kMoveUnhappy)) continue;
                q.founders_.households[h].leaving = false;
                q.founders_.households[h].unhappy_days = 0;
            }
        }
    }
    void crowded() {
        for (size_t at = 0; at < p.size(); ++at) {
            const int j = static_cast<int>(at);
            Settlement& to = s(j);
            if (!alive(j) || !to.arrival_allowed() || to.free_houses() <= incoming[j] || near[j].empty()) continue;
            if (to.kin_rng_.uniform() >= to.p_.kin_move) continue;
            bool found = false;
            for (int i : near[j]) {
                Settlement& q = s(i);
                if (found || p[i]->player || winter(q)) continue;
                int leaving = 0;
                for (const Departure& d : q.departures_) leaving += static_cast<int>(d.ids.size());
                for (const Household& h : q.founders_.households) {
                    const std::vector<int> ids = living(q, h.id);
                    if (ids.empty() || q.alive_count() - leaving - static_cast<int>(ids.size()) < q.p_.kin_keep) continue;
                    const int b = q.house_of(h.id);
                    if (b >= 0 && q.buildings_[b].household == h.id) continue;   // har eget hus
                    if (std::any_of(ids.begin(), ids.end(), [&](int m) { return q.founders_.people[m].kaar || q.founders_.people[m].promised_to != 0; })) continue;
                    if (std::none_of(ids.begin(), ids.end(), [&](int m) { return q.can_work(m); })) continue;
                    if (send(i, j, ids, kMoveCrowded)) { found = true; break; }
                }
            }
        }
    }

    // ---- Giftermål ----

    struct Single { int i, id; int64_t age; Lineage kin; };   // age i tick, så bygder med ulik klokke kan sammenlignes
    static bool free_to_wed(const Settlement& q, int id) {
        const Person& a = q.founders_.people[id];
        return q.unmarried(id) && a.promised_to == 0 && !a.kaar && q.life_age(id) >= q.p_.pair_age_min && !q.departing(id);
    }
    static std::vector<int> with_kids(const Settlement& q, int id) {
        std::vector<int> ids{id};
        const Person& a = q.founders_.people[id];
        for (int c : a.children) {
            const Person& k = q.founders_.people[c];
            if (!k.dead && k.household == a.household && q.life_age(c) < q.p_.work_age_min) ids.push_back(c);
        }
        return ids;
    }
    void marriages() {
        std::vector<Single> women, men;
        for (size_t at = 0; at < p.size(); ++at) {
            const int i = static_cast<int>(at);
            Settlement& q = s(i);
            if (!alive(i) || winter(q) || near[i].empty()) continue;
            for (const Person& a : q.founders_.people) {
                if (a.dead || !free_to_wed(q, a.id)) continue;
                (a.sex == Sex::Female ? women : men).push_back({i, a.id, q.tick_ - a.birth_tick, q.lineage(a.id)});
            }
        }
        for (const Single& w : women) {
            Settlement& hers = s(w.i);
            if (hers.kin_rng_.uniform() >= hers.p_.kin_marry) continue;
            const int64_t gap = static_cast<int64_t>(hers.p_.pair_age_gap) * kTicksPerLifeYear;
            int best = -1;
            int64_t best_d = 0;
            for (size_t k = 0; k < men.size(); ++k) {   // etter sted og id: ved likhet vinner den første
                const Single& m = men[k];
                if (m.i == w.i || std::find(near[w.i].begin(), near[w.i].end(), m.i) == near[w.i].end()) continue;
                const int64_t d = std::abs(m.age - w.age);
                if (d > gap || (best >= 0 && d >= best_d) || sots::close_kin(w.kin, m.kin)) continue;
                if (s(m.i).founders_.people[m.id].promised_to != 0) continue;
                best = static_cast<int>(k);
                best_d = d;
            }
            if (best < 0) continue;
            const Single m = men[best];
            Settlement& his = s(m.i);
            // Den uten eget hus flytter; har begge eller ingen, flytter kvinnen til mannens bygd
            bool she = !(hers.owns_house(w.id) && !his.owns_house(m.id));
            const std::vector<int> her_group = with_kids(hers, w.id), his_group = with_kids(his, m.id);
            const bool she_can = hers.can_move(her_group), he_can = his.can_move(his_group);
            if (she ? !she_can : !he_can) she = !she;
            if (she ? !she_can : !he_can) continue;
            hers.founders_.people[w.id].promised_to = his.kin_id(m.id);
            his.founders_.people[m.id].promised_to = hers.kin_id(w.id);
            if (she) send(w.i, m.i, her_group, kMoveMarriage);
            else send(m.i, w.i, his_group, kMoveMarriage);
            hers.change_goodwill(p[m.i]->place, hers.p_.goodwill_marry);
            his.change_goodwill(p[w.i]->place, his.p_.goodwill_marry);
        }
    }

    void run() {
        meet();
        deliver();
        free_promises();
        answers();
        loans();   // M76
        help();
        refugees();
        unhappy();
        crowded();
        marriages();
        share_goodwill();
    }
};

void mingle(std::vector<MingleParty>& parties) { Mingler(parties).run(); }

}  // namespace sots
