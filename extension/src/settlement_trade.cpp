// SotsSettlement – handel og de andre bygdene: kjøpmann, oppdrag, last, skip, datterbygder, naboer, styrer og veien ut av dalen
#include "settlement_shared.h"

namespace godot {

// M63: PC-styrt bygd: grunnlegges på det beste stedet i dalen og styres av bygdestyreren. Kan kjøres i en egen tråd
bool SotsSettlement::found_village(const Ref<SotsValley>& valley, const Dictionary& data, int64_t seed) {
    ERR_FAIL_COND_V_MSG(valley.is_null(), false, "SotsSettlement: mangler dal");
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    if (!parse_data(data, pd, types, goods)) return false;
    const auto origins = sots::village_origins(*valley->get_shared());
    for (size_t i = 0; i < origins.size() && i < 25; ++i) {
        auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, types, static_cast<uint64_t>(seed), sots::SettlementParams(), goods);
        if (!sim->start(origins[i].first, origins[i].second)) continue;
        sim->set_steward(sots::kStewardVillage);
        sim_ = std::move(sim);
        return true;
    }
    return false;
}

void SotsSettlement::set_place(int place) { if (ready()) sim_->set_place(place); }

// ---- M72: slekt og nabohjelp ----

void SotsSettlement::mingle(const Array& parties) {
    std::vector<sots::MingleParty> ps;
    for (int i = 0; i < parties.size(); ++i) {
        const Dictionary d = parties[i];
        const Ref<SotsSettlement> s = d.get("settlement", Variant());
        if (s.is_null() || !s->ready()) continue;
        sots::MingleParty p;
        p.s = s->sim_.get();
        p.place = s->sim_->place();
        p.x = int(d.get("x", 0));
        p.y = int(d.get("y", 0));
        p.town = int(d.get("town", -1));
        p.name = String(d.get("name", "")).utf8().get_data();
        p.player = bool(d.get("player", false));
        ps.push_back(std::move(p));
    }
    sots::mingle(ps);
}

String SotsSettlement::place_name(int place) const {
    if (!ready() || place < 0) return String();
    const auto it = sim_->neighbours().find(place);
    return it == sim_->neighbours().end() || it->second.name.empty() ? String("another settlement") : gstr(it->second.name);
}

Array SotsSettlement::get_neighbours() const {
    Array out;
    if (!ready()) return out;
    const sots::SettlementParams& p = sim_->params();
    for (const auto& [place, n] : sim_->neighbours()) {
        if (n.days <= 0) continue;   // M77: bare navnet er kjent, de er ikke naboer
        Dictionary d;
        d["place"] = place;
        d["name"] = gstr(n.name);
        d["town"] = n.town;
        d["goodwill"] = n.goodwill;
        d["theirs"] = n.theirs;
        d["days"] = n.days;
        d["alive"] = n.alive;
        String why;
        switch (sim_->help_problem(place)) {
            case 0: break;
            case 2: why = "You have food and firewood enough. You can ask when either is running out."; break;
            case 3: why = String("You asked them not long ago. Wait %d days.") %
                          Array::make(std::max(1, n.asked_day + p.help_every_player - sim_->day_number_now())); break;
            case 5: why = "Word has been sent. They answer within ten days."; break;
            default: why = "No one lives there any more."; break;
        }
        d["reason"] = why;
        out.push_back(d);
    }
    return out;
}

Array SotsSettlement::get_asks() const {
    Array out;
    if (!ready()) return out;
    const sots::Overview o = sim_->overview();
    int beds = 0;
    for (const sots::Building& b : sim_->buildings())
        if (b.state == sots::BuildingState::Done && sim_->building_types()[b.type].housing > 0 && !sim_->building_types()[b.type].retire_house)
            beds += std::max(0, sim_->house_beds_free(b));
    for (const sots::NeighbourAsk& a : sim_->asks()) {
        Dictionary d;
        const auto it = sim_->neighbours().find(a.place);
        d["id"] = a.id;
        d["place"] = a.place;
        d["name"] = place_name(a.place);
        d["refugees"] = a.kind == sots::AskKind::Refugees;
        d["everyone"] = a.kind == sots::AskKind::Refugees && a.household < 0;
        d["good"] = good_name(static_cast<int>(a.good));
        d["firewood"] = a.good == sots::Good::Firewood;
        d["amount"] = a.amount;
        d["left"] = a.until - sim_->day_number_now();
        d["accepted"] = a.accepted;
        d["stock"] = static_cast<int>(sim_->stock_in_stores(a.good));
        d["enough_for"] = a.good == sots::Good::Firewood ? static_cast<int>(o.firewood_days) : static_cast<int>(o.food_days);
        d["free_beds"] = beds;
        d["days"] = it == sim_->neighbours().end() ? 0 : it->second.days;
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::answer_ask(int id, bool accept) { if (ready()) sim_->command_answer_ask(id, accept); }
void SotsSettlement::ask_help(int place) { if (ready()) sim_->command_ask_help(place); }
int SotsSettlement::get_help_need() const { return ready() ? sim_->help_need() : 0; }
void SotsSettlement::change_goodwill(int place, float d) { if (ready()) sim_->change_goodwill(place, d); }

int SotsSettlement::count_from(int place) const {
    int n = 0;
    if (ready() && place >= 0)
        for (const sots::Person& p : sim_->people()) n += !p.dead && p.came_from == place;
    return n;
}

int SotsSettlement::debug_move_to(const Ref<SotsSettlement>& other, int min_people) {
    if (!ready() || other.is_null() || !other->ready()) return -1;
    for (const sots::Household& h : sim_->households()) {
        std::vector<int> ids;
        for (int id : h.members) if (!sim_->people()[id].dead) ids.push_back(id);
        if (static_cast<int>(ids.size()) < min_people || !sim_->can_move(ids)) continue;
        other->sim_->take_in(sim_->take_out(ids, other->sim_->place()), -1);
        return *std::min_element(ids.begin(), ids.end(), [&](int a, int b) { return sim_->people()[a].birth_tick < sim_->people()[b].birth_tick; });
    }
    return -1;
}

void SotsSettlement::debug_ask(int place, bool refugees, int amount) {
    if (!ready()) return;
    sots::NeighbourAsk a;
    a.id = 1000 + static_cast<int>(sim_->asks().size());
    a.place = place;
    a.kind = refugees ? sots::AskKind::Refugees : sots::AskKind::Goods;
    a.amount = amount;
    a.until = sim_->day_number_now() + sim_->params().help_answer_days;
    sim_->debug_ask(a);
}

int SotsSettlement::get_place() const { return ready() ? sim_->place() : -1; }
void SotsSettlement::set_steward(int mode) { if (ready()) sim_->command_set_steward(mode); }
int SotsSettlement::get_steward() const { return ready() ? sim_->steward() : 0; }

Dictionary SotsSettlement::get_village_summary() const {
    Dictionary d;
    if (!ready()) return d;
    const sots::Overview o = sim_->overview();
    d["people"] = sim_->alive_count();
    d["year"] = sim_->calendar().year + 1;
    d["profile"] = String::utf8(sots::steward_profile_name(sim_->steward_profile()));
    d["houses"] = o.houses;
    d["food_days"] = o.food_days;
    d["firewood_days"] = o.firewood_days;
    const sots::VillageMarket m = sim_->market_state();
    PackedStringArray wants, makes;
    for (int g = 0; g < sots::kGoodCount; ++g) {
        if (m.wants >> g & 1) wants.push_back(gstr(sim_->goods()[g].name));
        if (m.makes >> g & 1) makes.push_back(gstr(sim_->goods()[g].name));
    }
    d["wants"] = wants;
    d["makes"] = makes;
    return d;
}

void SotsSettlement::set_village_market(int town, const Ref<SotsSettlement>& village) {
    if (!ready()) return;
    const auto& links = sim_->town_links();   // bare bygdene denne har vei eller skipslei til
    if (std::none_of(links.begin(), links.end(), [&](const sots::TownLink& l) { return l.town == town; })) return;
    sim_->set_village_market(town, village.is_valid() && village->ready() ? village->sim_->market_state() : sots::VillageMarket());
}

Array SotsSettlement::take_village_deals() {   // [Vector3i(tettsted, vare, antall)]
    Array a;
    if (ready()) for (const sots::VillageDeal& q : sim_->take_village_deals()) a.push_back(Vector3i(q.town, sots::gi(q.good), q.n));
    return a;
}

void SotsSettlement::village_trade(int good, int n) {
    if (ready() && good >= 0 && good < sots::kGoodCount) sim_->village_trade(static_cast<sots::Good>(good), n);
}

// M38: datterbygd – nybyggerne (hele husstander) og startlageret kommer fra morbygda. Dalen prøves først med en
// vanlig oppstart, så ingen flytter ut om bygda ikke kan ligge der.
bool SotsSettlement::found_daughter(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed,
                                    const Ref<SotsSettlement>& mother, bool by_sea, int family) {
    ERR_FAIL_COND_V_MSG(valley.is_null() || mother.is_null() || !mother->ready(), false, "SotsSettlement: mangler dal eller morbygd");
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    if (!parse_data(data, pd, types, goods)) return false;
    {
        sots::PeopleData pd2 = pd;
        sots::Settlement probe(valley->get_shared(), pd2, types, static_cast<uint64_t>(seed), sots::SettlementParams(), goods);
        if (!probe.start(x, y)) return false;
    }
    auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, std::move(types), static_cast<uint64_t>(seed),
                                                  sots::SettlementParams(), std::move(goods));
    sots::Settlement& m = *mother->sim_;
    sots::Founders f = m.send_settlers(m.params().daughter_settlers, family >= 0 ? 0 : m.params().daughter_keep, family);   // M77: slekta bryter opp
    if (f.people.empty()) return false;
    int adults = 0;
    for (const sots::Person& q : f.people) adults += -q.birth_tick >= static_cast<int64_t>(m.params().work_age_min) * sots::kTicksPerLifeYear;
    // M73: over land bærer de varene selv, og kjerra trenger landevei gjennom begge dalene
    const sots::Goods got = m.take_daughter_goods(static_cast<int>(f.people.size()), adults, by_sea, !m.valley().road.empty() && !valley->get_shared()->road.empty());
    sim->set_start_founders(std::move(f));
    sim->set_start_goods(got);
    sim->set_start_cows(0);
    if (!sim->start(x, y)) return false;   // skjer ikke: prøvd over
    sim_ = std::move(sim);
    apply_goals(data);   // M46
    return true;
}

String SotsSettlement::get_daughter_reason(bool known_by_land, bool by_sea) const {   // M38
    if (!ready()) return String::utf8("no settlement");
    switch (sim_->daughter_problem(known_by_land, by_sea)) {
        case 0: return "";
        case 1: return String::utf8("the settlement needs at least ") + String::num_int64(sim_->params().daughter_min_mother) + " inhabitants";
        case 2: return String::utf8("the valley is unknown – send the explorer on a long trip, or build a boathouse and choose a valley by the sea");
        default: return String::utf8("the sea route needs a finished boathouse in the settlement");
    }
}

int SotsSettlement::ship_to(const Ref<SotsSettlement>& other) {   // M38
    if (!ready() || other.is_null() || !other->ready()) return 0;
    return sots::ship_between(*sim_, *other->sim_);
}

void SotsSettlement::plan_ship(const Ref<SotsSettlement>& other) {   // M73: ship_plan_days før avgang
    if (!ready() || other.is_null() || !other->ready()) return;
    const sots::SettlementParams& p = sim_->params();
    sots::plan_ship(*sim_, *other->sim_, p.ship_capacity, p.ship_min);
}

int SotsSettlement::get_ship_plan_days() const { return ready() ? sim_->params().ship_plan_days : 8; }

// M73: driftekaren. {} uten bestilling; days til han er ved dalkanten, x/y når han er i dalen, animals = arten per dyr
Dictionary SotsSettlement::get_drover() const {
    Dictionary d;
    if (!ready() || sim_->drover_days_left() < 0) return d;
    d["days"] = sim_->drover_days_left();
    const int tile = sim_->drover_tile();
    if (tile >= 0) d["pos"] = Vector2(tile % sim_->cost().w + 0.5f, tile / sim_->cost().w + 0.5f);
    const sots::Drove& dr = sim_->drove();
    if (tile >= 0) {
        const int next = dr.path[std::min(dr.path.size() - 1, static_cast<size_t>(dr.progress) + 3)];
        d["to"] = Vector2(next % sim_->cost().w + 0.5f, next / sim_->cost().w + 0.5f);
        PackedInt32Array kinds;
        for (int b : dr.barns) kinds.push_back(static_cast<int>(sim_->building_types()[sim_->buildings()[b].type].animal));
        d["animals"] = kinds;
    }
    return d;
}

bool SotsSettlement::has_harbour() const { return ready() && sim_->has_harbour(); }
int SotsSettlement::get_ship_every_days() const { return ready() ? sim_->params().ship_every_days : 10; }

void SotsSettlement::debug_add_cargo(int building, int good, int n, bool out) {
    if (ready() && good >= 0 && good < sots::kGoodCount) sim_->debug_add_cargo(building, static_cast<sots::Good>(good), n, out);
}

Vector2i SotsSettlement::get_road_break(bool sea, int missing) const {
    const int i = ready() ? sim_->road_break(sea, missing) : -1;
    return i < 0 ? Vector2i(-1, -1) : Vector2i(i % sim_->cost().w, i / sim_->cost().w);
}

PackedInt32Array SotsSettlement::get_near_roads() const {
    PackedInt32Array a;
    if (ready()) for (int id : sim_->near_roads()) a.push_back(id);
    return a;
}

String SotsSettlement::get_heavy_reason(int bits) const { return heavy_reason(bits); }

// M73: lass som står igjen ute i dalen: {x, y, goods: {vareindeks: antall}}
Array SotsSettlement::get_dropped() const {
    Array a;
    if (!ready()) return a;
    for (const sots::Dropped& p : sim_->dropped()) {
        Dictionary d, g;
        d["x"] = p.tile % sim_->cost().w;
        d["y"] = p.tile / sim_->cost().w;
        for (int k = 0; k < sots::kGoodCount; ++k)
            if (p.load[k] > 0) g[k] = p.load[k];
        d["goods"] = g;
        a.push_back(d);
    }
    return a;
}

void SotsSettlement::update_links(const Ref<SotsWorld>& world, int x, int y) {
    if (!ready() || world.is_null() || !world->is_generated()) return;
    sim_->set_links(sots::town_links(world->world(), x, y));
    if (sim_->road_out().town >= 0) sim_->set_road_out_cells(sots::road_gap(world->world(), x, y, sim_->road_out().town));
}

void SotsSettlement::order_road_out(const Ref<SotsWorld>& world, int x, int y, int town, int crew) {
    if (!ready() || world.is_null() || !world->is_generated()) return;
    const std::vector<sots::RoadCell> gap = sots::road_gap(world->world(), x, y, town);
    if (!gap.empty()) sim_->command_road_out(town, crew, gap);
}

void SotsSettlement::stop_road_out() { if (ready()) sim_->command_stop_road_out(); }

PackedInt32Array SotsSettlement::take_built_road() {
    PackedInt32Array a;
    if (ready()) for (int c : sim_->take_built_road()) a.push_back(c);
    return a;
}

int SotsSettlement::wants_road_out() const { return ready() ? sim_->wants_road_out() : -1; }

Dictionary SotsSettlement::get_road_out() const {
    Dictionary d;
    if (!ready() || sim_->road_out().town < 0) return d;
    const sots::RoadOut& o = sim_->road_out();
    d["town"] = o.town;
    d["name"] = town_name_of(*sim_, o.town);
    d["crew"] = o.crew;
    d["out"] = sim_->road_out_crew();
    d["built"] = o.built;
    d["left"] = static_cast<int64_t>(o.cells.size());
    d["days_left"] = sim_->road_out_days_left();
    d["timber"] = o.cells.empty() || o.paid ? 0 : o.cells[0].timber;
    d["wait"] = sim_->road_out_wait();   // 1 stanset, 2 vinter, 4 mat, 8 tømmer
    return d;
}

void SotsSettlement::answer_order(int id, bool accept) { if (ready()) sim_->command_answer_order(id, accept); }
void SotsSettlement::debug_set_money(double coins) { if (ready()) sim_->debug_set_money(static_cast<float>(coins)); }
bool SotsSettlement::debug_offer_order() { return ready() && sim_->offer_order(); }

Dictionary SotsSettlement::get_trade() const {
    Dictionary d;
    if (!ready()) return d;
    d["relation"] = sim_->trade_relation();
    d["credit"] = sim_->trade_credit();
    d["visits"] = sim_->trade_visits();
    d["post"] = sim_->trade_post();
    d["next_day"] = sim_->next_merchant_day();
    d["horse_order"] = sim_->horse_order();          // M42
    d["horse_price"] = sim_->horse_buy_price();
    d["horses"] = sim_->animals_total(sots::Animal::Horse);
    {
        bool stall = false;
        for (const sots::Building& b : sim_->buildings())
            stall = stall || (b.state == sots::BuildingState::Done &&
                              sim_->building_types()[b.type].animal == sots::Animal::Horse);
        d["has_stall"] = stall;
    }
    d["capacity"] = sim_->ship_capacity();
    d["every_days"] = sim_->ship_every();   // M70
    d["quay"] = sim_->quay();
    // M62: tettstedene bygda kan handle med
    const sots::TownLink* link = sim_->price_link();
    const int land = sim_->trade_partner(false), sea = sim_->trade_partner(true);
    Array partners;
    for (size_t i = 0; i < sim_->town_links().size(); ++i) {
        const sots::TownLink& l = sim_->town_links()[i];
        if (!sim_->link_open(l)) continue;   // M63: bygda er ikke grunnlagt, eller er forlatt
        sots::Town info = l.info;
        info.wants = sim_->link_wants(l);
        info.makes = sim_->link_makes(l);
        Dictionary r = town_dict(info);
        r["index"] = static_cast<int64_t>(i);
        r["town"] = l.town;
        r["sea"] = l.sea;
        r["road"] = l.road;
        r["km"] = l.cost;
        r["chosen"] = static_cast<int>(i) == (l.sea ? sea : land);
        partners.push_back(r);
    }
    d["partners"] = partners;
    d["price_town"] = link ? gstr(link->info.name) : String();
    d["sea_post"] = sim_->trade_post_of(true);
    d["land_post"] = sim_->trade_post_of(false);
    if (sim_->trade_post_of(false) >= 0) {
        const sots::Settlement::Team team = sim_->market_team();
        d["trip_capacity"] = sim_->team_room(team);   // M73: i plassenheter
        d["trip_carts"] = team.carts;
        d["trip_packs"] = team.packs;
        d["trip_sleds"] = team.sleds;
        d["trip_leads"] = team.leads;
        d["trip_days"] = sim_->market_days();
        d["trip_road"] = sim_->market_road();
        d["trip_in"] = std::max(0, sim_->next_market_day() - sim_->day_number());
        d["traveller"] = sim_->market_traveller();
    }
    d["services"] = sim_->town_services();
    Array orders;   // M66
    for (const sots::TownOrder& o : sim_->orders()) {
        Dictionary r;
        r["id"] = o.id;
        r["town"] = town_name_of(*sim_, o.town);
        r["sea"] = o.sea;
        r["accepted"] = o.accepted;
        r["good"] = gstr(sim_->goods()[static_cast<int>(o.good)].name);
        r["amount"] = o.amount;
        r["done"] = o.done;
        r["days"] = o.days;
        r["left"] = o.due - sim_->day_number();
        r["pay"] = o.pay;
        r["stock"] = static_cast<int64_t>(sim_->stock_in_stores(o.good));
        orders.push_back(r);
    }
    d["orders"] = orders;
    d["orders_done"] = sim_->orders_done();
    d["income"] = sim_->trade_income();   // v0.99: penger inn og ut fra grunnleggelsen
    d["spent"] = sim_->trade_spent();
    Array goods;
    for (int k = 0; k < sots::kGoodCount; ++k) {
        const sots::Good g = static_cast<sots::Good>(k);
        if (g == sots::Good::Grass) continue;
        Dictionary r;
        r["index"] = k;
        r["id"] = gstr(sim_->goods()[k].id);
        r["name"] = gstr(sim_->goods()[k].name);
        r["mode"] = sim_->trade_mode(g);
        r["level"] = sim_->trade_level(g);
        r["stock"] = static_cast<int64_t>(sim_->stock_in_stores(g));
        r["value"] = sim_->goods()[k].value;
        r["sell"] = sim_->trade_sell_price(g, link);
        r["buy"] = sim_->trade_buy_price(g, link);
        r["shop"] = std::find(std::begin(sots::kShopGoods), std::end(sots::kShopGoods), g) != std::end(sots::kShopGoods);   // M65
        r["wanted"] = link && (sim_->link_wants(*link) >> k & 1);   // M62
        r["plenty"] = link && (sim_->link_makes(*link) >> k & 1);
        r["sold_total"] = sim_->trade_sold(g);       // v0.99: fra grunnleggelsen
        r["bought_total"] = sim_->trade_bought(g);
        r["made_total"] = sim_->made(g);
        r["load"] = sim_->goods()[k].load > 0 ? sim_->goods()[k].load : sim_->goods()[k].weight;   // M73
        r["heavy"] = sim_->is_heavy(g);
        if (sim_->is_heavy(g)) {
            // Det som mangler for å få varen hjem, for hver vei bygda handler (HeavyMissing-biter, 0 = alt er klart)
            if (sim_->trade_post_of(true) >= 0) r["missing_sea"] = sim_->heavy_missing(g, sea >= 0 ? &sim_->town_links()[sea] : nullptr, true);
            if (sim_->trade_post_of(false) >= 0) r["missing_land"] = sim_->heavy_missing(g, land >= 0 ? &sim_->town_links()[land] : nullptr, false);
        }
        goods.push_back(r);
    }
    d["goods"] = goods;
    return d;
}

void SotsSettlement::set_trade(int good, int mode, int level) {   // M39: kommando, gjelder fra neste tick
    if (ready()) sim_->command_set_trade(good, mode, level);
}

void SotsSettlement::set_horse_order(int n) {   // M42: kommando
    if (ready()) sim_->command_set_horse_order(n);
}

void SotsSettlement::debug_add_goods(int good, int n) {   // M42: bare tester og skjermbilder (som et skip)
    if (ready() && good >= 0 && good < sots::kGoodCount) sim_->receive_ship(static_cast<sots::Good>(good), n);
}

// Ruta på dalkanten der veien til det valgte tettstedet går ut, (-1, -1) uten et slikt sted
Vector2i SotsSettlement::get_market_exit() const {
    const int t = ready() ? sim_->market_exit_tile() : -1;
    return t < 0 ? Vector2i(-1, -1) : Vector2i(t % sim_->valley().w, t / sim_->valley().w);
}

void SotsSettlement::set_trade_partner(int link) { if (ready()) sim_->command_set_partner(link); }

}  // namespace godot
