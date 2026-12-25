// Behov og årstider (M5): kalender og kulde, sult/varme/helse, spising, varme seg, død og hendelser.
// Alt i person-id-rekkefølge, så forløpet er deterministisk.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

int Settlement::day_of_year() const { return static_cast<int>(tick_ % kTicksPerYear * 365 / kTicksPerYear); }

Season Settlement::season() const {
    int d = day_of_year();
    return d < 60 ? Season::Spring : d < 150 ? Season::Summer : d < 210 ? Season::Autumn : Season::Winter;
}

float Settlement::cold() const {
    int d = day_of_year();
    if (d >= 210) return base_cold_;
    if (d >= 180) return base_cold_ * 0.5f;
    return 0.f;
}

int Settlement::alive_count() const {
    int n = 0;
    for (const Person& p : founders_.people) n += !p.dead;
    return n;
}

std::vector<Event> Settlement::take_events() {
    chronicle_collect();   // M50: krøniken får hendelsene før de forsvinner
    std::vector<Event> out;
    out.swap(events_);
    chronicle_seen_ = 0;
    return out;
}

// ---- M15: humør --------------------------------------------------------------------------
namespace {
int food_kinds_in(const Settlement& s) {
    int k = 0;
    for (Good g : kFoodGoods) k += s.goods_in_world(g) > 0;
    return k;
}
int hundredths(float x) { return static_cast<int>(std::lround(x * 100.f)); }
}  // namespace

Settlement::MoodContext Settlement::mood_context() const {
    MoodContext c;
    c.kinds = food_kinds_in(*this);
    c.rot = std::min(p_.rot_mood_max, p_.rot_mood * rotting_corpses());   // M23
    c.news = (town_services() & kServicePost) || inn_news();   // M62
    for (Good g : kFoodGoods) c.food += static_cast<double>(goods_in_world(g));
    c.per_day = grain_per_day();
    return c;
}

std::vector<MoodPart> Settlement::mood_parts(int id, const MoodContext& c) const {
    std::vector<MoodPart> out;
    const Needs& n = needs_[id];
    const bool housed = house_of(founders_.people[id].household) >= 0;
    out.push_back({housed ? MoodReason::House : MoodReason::NoHouse, housed ? 10 : -10});
    if (n.hunger >= p_.mood_hungry) out.push_back({MoodReason::Hungry, -20});
    if (n.warmth < p_.warm_up_at) out.push_back({MoodReason::Cold, -20});
    if (c.kinds >= 2) out.push_back({MoodReason::Variety, c.kinds >= 3 ? 10 : 5});
    if (n.grief > 0.f) out.push_back({MoodReason::Grief, -hundredths(n.grief)});
    if (c.rot > 0) out.push_back({MoodReason::Corpses, -c.rot});
    politics_mood(id, out);   // M40: kirke og bygdelov
    home_mood(id, out);       // M42: vinduer, røyk og fint hus
    if (c.news) out.push_back({MoodReason::News, p_.mood_news});   // M62
    if (founders_.households[founders_.people[id].household].burned_until > tick_)   // M47: huset brant
        out.push_back({MoodReason::Fire, p_.mood_fire});
    if (founders_.people[id].kaar) {   // M54: kår
        const int hb = house_of(founders_.people[id].household);
        if (hb >= 0 && buildings_[hb].household == founders_.people[id].household && types_[buildings_[hb].type].retire_house) {
            if (c.food >= p_.kaar_food_days * c.per_day) out.push_back({MoodReason::Kaar, p_.mood_kaar});
        } else {
            out.push_back({MoodReason::Kaar, -p_.mood_kaar});
        }
    }
    if (holiday_mood_ != 0) out.push_back({MoodReason::Holiday, holiday_mood_});   // M55
    for (int m : founders_.households[founders_.people[id].household].members)   // M51: syke i husstanden
        if (!founders_.people[m].dead && sick(m)) { out.push_back({MoodReason::Sickness, p_.mood_sick}); break; }
    bonds_mood(id, out);   // M75
    if (const int cm = case_mood(founders_.people[id].household); cm != 0) out.push_back({MoodReason::Case, cm});   // M76
    return out;
}

// M15: levende nær familie får sorg; har en slektning flere roller, gjelder den største andelen
void Settlement::give_grief(int dead) {
    const Person& p = founders_.people[dead];
    for (const Person& o : founders_.people) {
        if (o.dead || o.id == dead) continue;
        float share = 0.f;
        if (o.id == p.partner || o.partner == dead) share = std::max(share, p_.grief_partner);
        if (o.id == p.mother || o.id == p.father) share = std::max(share, p_.grief_lost_child);
        if (o.mother == dead || o.father == dead) share = std::max(share, p_.grief_lost_parent);
        if ((p.mother >= 0 && o.mother == p.mother) || (p.father >= 0 && o.father == p.father))
            share = std::max(share, p_.grief_sibling);
        if (share <= 0.f) continue;
        Needs& n = needs_[o.id];
        n.grief = std::min(1.f, n.grief + share);
        n.grief_for = dead;
    }
}

int Settlement::mood_target(int id) const {
    int t = 60;
    for (const MoodPart& m : mood_parts(id)) t += m.value;
    return std::clamp(t, 0, 100);
}

void Settlement::mood_day() {
    const MoodContext c = mood_context();   // det som er likt for alle, regnes én gang per dag
    const int rate = hundredths(p_.mood_rate);
    for (size_t id = 0; id < needs_.size(); ++id) {
        if (founders_.people[id].dead) continue;
        Needs& n = needs_[id];
        n.grief = std::max(0.f, n.grief - p_.grief_decay);
        int t = 60;
        for (const MoodPart& m : mood_parts(static_cast<int>(id), c)) t += m.value;   // alle grunnene som vises, gjelder
        t = std::clamp(t, 0, 100);
        const int m = hundredths(n.mood);
        n.mood = static_cast<float>(m + std::clamp(t - m, -rate, rate)) / 100.f;
    }
}

int Settlement::house_of(int household) const {
    if (household < 0) return -1;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done) continue;
        if (b.household == household) return b.id;
        for (int h : b.lodgers)
            if (h == household) return b.id;   // M21: innerst
    }
    return -1;
}


int Settlement::reservation_count() const {
    int n = static_cast<int>(tree_reserved_.size());
    for (auto& [tile, c] : ground_reserved_) n += c;
    return n;
}

void Settlement::kill(int id, DeathCause cause) {
    if (founders_.people[id].dead) return;
    remove_person(id, cause);
    events_.push_back({tick_, EventKind::Death, id, static_cast<int>(cause)});
    {   // livshistorie: den døde og den nærmeste familien
        const Person& p = founders_.people[id];
        life(id, LifeKind::Died, static_cast<int>(cause));
        auto lost = [&](int k) { if (k >= 0 && !founders_.people[k].dead) life(k, LifeKind::LostKin, id); };
        if (p.partner >= 0 && !founders_.people[p.partner].dead) life(p.partner, LifeKind::Widowed, id);
        lost(p.mother);
        lost(p.father);
        for (int c : p.children) lost(c);
        for (int s : siblings(id)) lost(s);
    }
    ++deaths_year_;
    give_grief(id);   // M15
    add_corpse(id);   // M23
    vacate_if_empty(founders_.people[id].household);
}

void Settlement::remove_person(int id, DeathCause cause) {
    Person& p = founders_.people[id];
    if (p.dead) return;
    Agent& a = agents_[id];
    if (active_search_ == id) active_search_ = -1;
    release_job(a);
    // Tømmer legges på bakken; ved og korn går tapt (føres i regnskapet)
    if (a.carry > 0 && a.carry_good != Good::Timber) {
        lost_[gi(a.carry_good)] += a.carry;
        a.carry = 0;
    }
    drop_carry(a);
    if (workplace_[id] >= 0) {
        std::vector<int>& w = buildings_[workplace_[id]].workers;
        w.erase(std::remove(w.begin(), w.end(), id), w.end());
        workplace_[id] = -1;
    }
    a.state = AgentState::Dead;
    a.path.clear();
    a.path_i = 0;
    p.dead = true;
    p.death_tick = tick_;
    p.death_cause = cause;
    bonds_forget(id);   // M75
}

float Settlement::hunger_rate(int id) const {
    float r = 1.f / (p_.hunger_days * static_cast<float>(ticks_per_day()));
    if (life_age(id) < p_.work_age_min) r *= p_.child_hunger_factor;
    if (has_trait(id, t_frugal_)) r *= p_.frugal_factor;
    if (holiday_today_ == 1 + kHolidayKindYule) r *= p_.yule_eat;   // M55: julemat
    return r;
}

float Settlement::grain_per_day() const {
    // Ett måltid (1 korn) tar sulten fra eat_at til 0
    double sum = 0;
    for (const Person& p : founders_.people)
        if (!p.dead) sum += hunger_rate(p.id);
    return static_cast<float>(sum * ticks_per_day() / p_.eat_at);
}

float Settlement::firewood_per_day(bool winter) const {
    const float c = winter ? base_cold_ : cold();  // vinter: full kulde (også i senhøsten, når cold() er halv)
    float houses = 0;   // M11: store hus brenner mer (arealfaktoren)
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].housing > 0 && b.household >= 0) houses += area_factor(b);
    return houses * p_.burn_per_cold * c;
}

// v1.14.1: ved som ligger i et hus, brennes der. Bare veden i skjul, lager og på vei kan deles ut, og den går til husene
// som har minst igjen. Et snitt over alle husene sa «nok i flere år» mens et nytt hus sto uten
float Settlement::firewood_days_now() const {
    std::vector<std::pair<double, double>> homes;   // (dager huset har ved til, ved per dag)
    int64_t loose = goods_in_world(Good::Firewood);
    const double rate = p_.burn_per_cold * base_cold_;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || types_[b.type].housing <= 0) continue;
        loose -= b.firewood;
        if (b.household < 0) continue;
        const double r = rate * area_factor(b);
        if (r > 0) homes.push_back({b.firewood / r, r});
    }
    if (homes.empty()) return -1.f;
    std::sort(homes.begin(), homes.end());
    double left = static_cast<double>(std::max<int64_t>(0, loose)), sum = 0, days = homes[0].first;
    for (size_t i = 0; i < homes.size(); ++i) {   // fyll opp husene med minst til de når det neste
        sum += homes[i].second;
        const double next = i + 1 < homes.size() ? homes[i + 1].first : 1e9, need = (next - days) * sum;
        if (need >= left) return static_cast<float>(days + left / sum);
        left -= need;
        days = next;
    }
    return static_cast<float>(days);
}

Overview Settlement::overview() const {
    Overview o;
    for (const Person& p : founders_.people) {
        if (p.dead) continue;
        const int age = life_age(p.id);
        if (age < p_.work_age_min) ++o.children;
        else if (age > p_.work_age_max) ++o.elders;
        else ++o.adults;
        if (house_of(p.household) < 0) ++o.homeless;
        else ++o.beds_used;
    }
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].housing > 0) {
            ++o.houses;
            o.beds += beds_of(b);
        }
    o.grain = static_cast<int>(goods_in_world(Good::Grain));
    o.firewood = static_cast<int>(goods_in_world(Good::Firewood));
    o.grain_per_day = grain_per_day();
    o.firewood_per_day = firewood_per_day(true);
    o.cheese = static_cast<int>(goods_in_world(Good::Cheese));
    o.fish = static_cast<int>(goods_in_world(Good::Fish));
    o.meat = static_cast<int>(goods_in_world(Good::Meat));   // M29
    o.flax = static_cast<int>(goods_in_world(Good::Flax));   // M30
    o.clothes = static_cast<int>(goods_in_world(Good::Clothes));
    o.wool = static_cast<int>(goods_in_world(Good::Wool));   // M31
    o.sheep = sheep_total();
    o.goats = animals_total(Animal::Goat);   // M35
    o.pigs = animals_total(Animal::Pig);
    o.horses = animals_total(Animal::Horse);
    o.hides = static_cast<int>(goods_in_world(Good::Hide));
    o.horse_bonus = horse_bonus();
    o.clothes_on = clothes_on_;
    if (clothes_on_) o.clothes_per_day = alive_count() * p_.clothes_wear;
    o.flour = static_cast<int>(goods_in_world(Good::Flour));   // M26
    o.planks = static_cast<int>(goods_in_world(Good::Planks));   // M27
    o.ore = static_cast<int>(goods_in_world(Good::Ore));   // M28
    o.iron = static_cast<int>(goods_in_world(Good::Iron));
    o.tools = tools_on_;
    if (tools_on_) {
        int adults = 0;
        for (const Person& p : founders_.people)
            if (!p.dead && life_age(p.id) >= p_.work_age_min) ++adults;
        o.iron_per_day = adults * p_.tool_wear * (has_done(&BuildingType::smithy) ? p_.smithy_wear : 1.f);   // M65: smia var glemt her
    }
    if (o.grain_per_day > 0) {   // all mat (M45: også poteter)
        double food = 0;
        for (Good g : kFoodGoods) food += goods_in_world(g);
        o.food_days = static_cast<float>(food / o.grain_per_day);
    }
    o.firewood_days = firewood_days_now();
    o.births_year = births_year_;
    o.deaths_year = deaths_year_;
    // Stein som kan brukes: i lager og i steinbruddenes stakker, ikke det som er bygd inn eller ligger på tomter
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done)
            o.stone += b.stock[gi(Good::Stone)] + (types_[b.type].quarry_good == Good::Stone ? b.stone_stack : 0);
    o.spoiled_year = grain_spoiled_year_;
    o.cows = cows_total();
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].seter) o.cows_seter += b.cows;   // M12
    o.loose_cows = loose_cows_;
    o.explored_share = explored_share();   // M22
    for (const Corpse& c : corpses_) {     // M23
        o.unburied += c.state == CorpseState::Lying || c.state == CorpseState::Carried;
        o.rotting += c.state == CorpseState::Lying && c.rot >= p_.corpse_rot_days;
        o.buried += c.state == CorpseState::Buried;
        o.missing += c.state == CorpseState::Missing;
    }
    o.hay = static_cast<int>(goods_in_world(Good::Hay));
    o.hay_drying = static_cast<int>(goods_in_world(Good::Grass));
    for (const Building& b : buildings_) o.worn += b.state == BuildingState::Done && b.condition < 0.5f;   // M11
    {   // M15
        double sum = 0;
        int n = 0;
        for (size_t id = 0; id < needs_.size(); ++id) {
            if (founders_.people[id].dead) continue;
            sum += needs_[id].mood;
            ++n;
            o.grieving += needs_[id].grief > 0.05f;
        }
        if (n > 0) o.mood_avg = static_cast<float>(sum / n);
    }
    o.moved_in_year = moved_in_year_;   // M16
    o.moved_out_year = moved_out_year_;
    for (const Household& h : founders_.households) o.unhappy_households += h.unhappy_days > 0;
    o.year_kind = static_cast<int>(year_kind_);   // M18
    for (const Building& b : buildings_) {   // M17
        if (b.state != BuildingState::Done || types_[b.type].guard != 0) continue;   // M19: vollene teller ikke
        const Hazard hz = hazard_at(b.x, b.y, b.w, b.h);
        o.flood_exposed += hz.flood > 0.1f;
        o.surge_exposed += hz.surge > 0.1f;   // M36
        o.slide_exposed += hz.slide > 0.1f;
        o.rock_exposed += hz.rock > 0.1f;
        o.avalanche_exposed += hz.avalanche > 0.1f;
    }
    o.hay_per_day = hay_need_per_day();   // M31, M35: alle dyr etter hvor mye de eter
    if (o.hay_per_day > 0) o.hay_days = o.hay / o.hay_per_day;
    o.calves_year = calves_year_;
    o.cows_died_year = cows_died_year_;
    return o;
}

void Settlement::spoil_day() {
    const int g = gi(Good::Grain);
    for (Building& b : buildings_) {
        if (b.state != BuildingState::Done) continue;
        const BuildingType& t = types_[b.type];
        int* stock;
        int avail;
        float factor;
        if (is_store(b) && store_takes(b, Good::Grain)) {   // M45: også jordkjeller
            stock = &b.stock[g];
            avail = b.stock[g] - b.stock_reserved_out[g];   // det noen er på vei for å hente, røres ikke
            factor = spoil_of(b);
        } else if (t.field && b.stack_good == Good::Grain) {   // slåttengas høy svinner ikke
            stock = &b.grain_stack;
            avail = b.grain_stack - b.stack_reserved;
            factor = b.opt(kOptGrainRack) ? p_.grain_rack_spoil : 1.f;   // M45: kornhesje
        } else {
            continue;
        }
        if (avail <= 0 || factor <= 0) continue;
        b.spoil_acc += avail * p_.grain_spoil_per_day * factor;
        const int n = std::min(avail, static_cast<int>(b.spoil_acc));
        if (n <= 0) continue;
        b.spoil_acc -= n;
        *stock -= n;
        lost_[g] += n;
        grain_spoiled_year_ += n;
    }
}

void Settlement::new_day() {
    thaw_valid_ = false;   // v0.98: nye hus og lagre kan flytte bygdas område uten is
    if (day_of_year() == 0) births_year_ = deaths_year_ = grain_spoiled_year_ = calves_year_ = cows_died_year_ = 0;
    if (day_of_year() == 0) moved_in_year_ = moved_out_year_ = 0;
    disaster_day();   // M59: før uåret (årene uten sommer)
    if (day_of_year() == 0) year_day();   // M18: før været og åkrene
    weather_day();
    ice_day();     // M57: etter været (dagens temperatur)
    deep_snow_day();   // M73
    heavy_day();
    if (p_.holidays) holiday_day();   // M55: etter været (slåttegildet krever en tørr dag)
    hay_day();
    spoil_day();
    barn_day();
    field_day_tick();
    crop_day();    // M74
    hazard_day();  // M17
    fire_day();    // M47
    sickness_day();   // M51
    predator_day();   // M52
    fish_rack_day();   // M48
    float_day();       // M56
    forest_day();      // v0.95
    if (day_of_year() == 0) tar_day();   // M49
    old_age_day();
    pair_day();
    odel_day();    // M54
    pregnancy_day();
    decay_day();   // M11
    mood_day();    // M15
    migrate_day(); // M16
    depart_day();  // M72
    goals_day();   // M46
    house_homeless();   // M21: husløse inn der det er senger
    corpse_day();  // M23
    tools_day();   // M28
    hunt_day();    // M29
    clothes_day(); // M30
    trade_day();   // M39
    drover_day();  // M73
    order_day();   // v1.06
    inn_day();
    fair_day();
    rank_day();
    track_day();   // M60
    vehicle_day(); // M61
    shoe_day();   // M65
    case_day();    // M76: saken avgjøres før det stemmes over lovene
    ting_day();    // M40
    school_day();  // M45
    skills_day();  // M53
    bond_day();    // M75
    steward_day(); // M63
    peak_alive_ = std::max(peak_alive_, alive_count());   // M59
    history_day(); // v0.96: sist, bare lesing
    const int d = day_of_year();
    if (d == 0 || d == 60 || d == 150 || d == 210)
        events_.push_back({tick_, EventKind::NewSeason, static_cast<int>(season()), 0});
}

void Settlement::update_needs() {
    const float tpd = static_cast<float>(ticks_per_day());
    const float c = cold();
    std::vector<char> heated(founders_.households.size(), 0), smoky(founders_.households.size(), 0);
    if (c > 0)
        for (const Household& h : founders_.households) {
            heated[h.id] = household_heated(h.id);
            if (heated[h.id] && house_smoky(h.id)) {   // M42: åpen grue (M45: 2 = med peis)
                const int hb = house_of(h.id);
                smoky[h.id] = hb >= 0 && buildings_[hb].opt(kOptFireplace) ? 2 : 1;
            }
        }
    for (size_t id = 0; id < needs_.size(); ++id) {
        if (founders_.people[id].dead) continue;
        Needs& n = needs_[id];
        Agent& a = agents_[id];
        if (a.need_cooldown > 0) --a.need_cooldown;
        if (away(static_cast<int>(id)) || on_market_trip(static_cast<int>(id))) continue;   // M62: handelsreisen har alt med   // M37: på langtur lever han av det han finner
        const bool child = life_age(static_cast<int>(id)) < p_.work_age_min;
        n.hunger = std::min(1.f, n.hunger + hunger_rate(static_cast<int>(id)));
        if (n.packed > 0 && n.hunger >= p_.pack_eat_at) {   // v0.93: niste (allerede ført som spist)
            --n.packed;
            n.hunger = 0;
        }
        if (child && n.hunger >= 0.9f) {  // sult i oppveksten: sterk og frisk kommer ikke til uttrykk
            Person& pr = founders_.people[id];
            if (!pr.stunted && ++pr.childhood_hunger_ticks >= static_cast<int64_t>(p_.childhood_hunger_days * tpd)) {
                pr.stunted = true;
                pr.traits.erase(std::remove_if(pr.traits.begin(), pr.traits.end(),
                                               [&](int t) { return t == t_strong_ || t == t_healthy_; }),
                                pr.traits.end());
            }
        }
        if (c <= 0) n.warmth += 1.f / (p_.warm_mild_days * tpd);
        else if (a.job.kind == JobKind::WarmUp && a.state == AgentState::Working) n.warmth += 1.f / (p_.warm_up_days * tpd);
        else n.warmth -= c * (clothes_on_ ? p_.clothes_cold : 1.f) /   // M30: klær
                          ((heated[founders_.people[id].household] ? p_.cold_heated_days : p_.cold_out_days) * tpd);
        n.warmth = std::clamp(n.warmth, 0.f, 1.f);
        const bool starving = n.hunger >= 1.f, freezing = n.warmth <= 0.f;
        const bool sickly = has_trait(static_cast<int>(id), t_sickly_);   // M32: arvelig svakhet
        const float frail = (has_trait(static_cast<int>(id), t_healthy_) ? p_.healthy_factor : 1.f) *
                            (sickly ? p_.sickly_factor : 1.f);
        if (starving) n.health -= frail / (p_.starve_days * tpd);
        if (freezing) {
            n.health -= frail / (p_.freeze_days * tpd);
            if (n.health < 0.5f) mark(static_cast<int>(id), kMarkFrost);   // M58: frostskadd nese
        }
        if (n.hunger < 0.8f && n.warmth > 0.3f && !sick(static_cast<int>(id)))   // M51: syke kommer seg ikke
            n.health += (sickly ? p_.sickly_heal : 1.f) * (smoky[founders_.people[id].household] == 1   ? p_.smoke_heal
                                    : smoky[founders_.people[id].household] == 2 ? 1.f - (1.f - p_.smoke_heal) * p_.fireplace_smoke
                                                                                 : 1.f) /
                        (p_.heal_days * tpd);
        n.health = std::min(n.health, 1.f);
        if (n.health <= 0.f) {
            n.health = 0.f;
            kill(static_cast<int>(id), starving && freezing ? DeathCause::Both : starving ? DeathCause::Hunger : DeathCause::Cold);
        }
    }
}

void Settlement::pack_meal(int id, Building& st, int meals) {
    if (!can_work(id) && !summer_help(id)) return;   // barn og gamle er aldri langt hjemmefra
    const int w = workplace_[id];
    const int want = std::max(meals, w >= 0 && types_[buildings_[w].type].explorer ? p_.pack_meals_explorer : p_.pack_meals);
    Needs& n = needs_[id];
    if (n.packed >= want) return;
    int64_t food = 0;   // i knappe tider spares maten til dem som er sultne nå
    for (Good f : kFoodGoods) food += stock_in_stores(f);
    for (Good f : kFoodGoods)
        while (n.packed < want && food > alive_count() && st.stock[gi(f)] - st.stock_reserved_out[gi(f)] > 0) {
            --st.stock[gi(f)];
            ++consumed_[gi(f)];
            ++n.packed;
            --food;
        }
}

// v0.93: langt hjemmefra går hun for å spise før: grensen senkes med sulten hjemveien koster (rett linje til lageret
// med en forsiktig gangfart), og nista hun har med, gir henne lenger tid
float Settlement::eat_threshold(int id, int store) const {
    if (store < 0 || p_.eat_far_tiles_per_day <= 0) return p_.eat_at;
    const Building& st = buildings_[store];
    const Agent& a = agents_[id];
    const float dx = st.x + st.w * 0.5f - a.x, dy = st.y + st.h * 0.5f - a.y;
    const float days = std::sqrt(dx * dx + dy * dy) / far_tiles_per_day(id);
    const float per_day = hunger_rate(id) * static_cast<float>(ticks_per_day());
    const float t = p_.eat_far_margin + needs_[id].packed * p_.pack_eat_at - days * per_day;
    return std::clamp(t, p_.eat_early_min, p_.eat_at);
}

bool Settlement::time_to_eat(int id, bool poll) const {
    const float h = needs_[id].hunger;
    if (h >= p_.eat_at) return true;
    if (h < p_.eat_early_min || p_.eat_far_tiles_per_day <= 0) return false;
    if (poll && (tick_ + id) % p_.eat_far_poll != 0) return false;   // vandring og venting: ikke hvert tick
    const Agent& a = agents_[id];
    return h >= eat_threshold(id, food_store(a.x, a.y).first);
}

bool Settlement::needs_urgent(int id) const {
    const Agent& a = agents_[id];
    if (a.need_cooldown > 0) return false;
    if (time_to_eat(id, true) && food_store(a.x, a.y).first >= 0) return true;
    return time_to_warm(id, true);
}

// v0.94: varmetapet ute per dag. Fra dag 180 regnes full vinterkulde, for den kommer dag 210
float Settlement::warmth_loss_per_day(int id) const {
    const float c = day_of_year() >= 180 ? base_cold_ : cold();
    const bool heated = household_heated(founders_.people[id].household);
    return c * (clothes_on_ ? p_.clothes_cold : 1.f) / (heated ? p_.cold_heated_days : p_.cold_out_days);
}

float Settlement::warm_threshold(int id, int house) const {
    if (house < 0 || p_.eat_far_tiles_per_day <= 0) return p_.warm_up_at;
    const Building& b = buildings_[house];
    const Agent& a = agents_[id];
    const float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y;
    const float days = std::sqrt(dx * dx + dy * dy) / far_tiles_per_day(id);
    return std::clamp(p_.warm_far_margin + days * warmth_loss_per_day(id), p_.warm_up_at, p_.warm_up_done - 0.05f);
}

bool Settlement::time_to_warm(int id, bool poll) const {
    const float w = needs_[id].warmth;
    if (cold() <= 0 || w >= p_.warm_up_done - 0.05f) return false;
    const int hh = founders_.people[id].household;
    if (!household_heated(hh)) return false;
    if (w <= p_.warm_up_at) return true;
    if (p_.eat_far_tiles_per_day <= 0 || (poll && (tick_ + id) % p_.eat_far_poll != 0)) return false;
    const Agent& a = agents_[id];
    return w <= warm_threshold(id, warm_house(id, a.x, a.y, house_of(hh)));
}

// v1.05: eat_far_tiles_per_day tåler små omveier; kom hun hit en lang vei rundt, er veien hjem like lang
float Settlement::far_tiles_per_day(int id) const {
    if (p_.path_tiles_per_day <= 0) return p_.eat_far_tiles_per_day;
    return std::min(p_.eat_far_tiles_per_day, p_.path_tiles_per_day / std::max(1.f, agents_[id].detour));
}

bool Settlement::food_for_pack() const {   // som i pack_meal: ellers spiste hun om igjen uten å få niste
    int64_t food = 0;
    for (Good f : kFoodGoods) food += stock_in_stores(f);
    return food > alive_count();
}

// v1.05: veien til jobben er funnet og er mye lengre enn luftlinja: rekker maten og varmen fram, og like lang omvei hjem?
Settlement::TripCheck Settlement::check_path(int id, int path_tiles) const {
    const Agent& a = agents_[id];
    const Job& j = a.job;
    if (p_.path_tiles_per_day <= 0 || a.carry > 0 || path_tiles <= p_.detour_min) return TripCheck::Ok;
    if (j.kind == JobKind::None || j.kind == JobKind::Eat || j.kind == JobKind::WarmUp || j.kind == JobKind::FightFire ||
        j.kind == JobKind::Market || j.kind == JobKind::RoadOut || j.kind == JobKind::Aid || j.kind == JobKind::Depart || j.kind == JobKind::Mourn || j.kind == JobKind::HaulFirewood || j.kind == JobKind::BuildRoad)
        return TripCheck::Ok;
    auto dist = [](float x0, float y0, float x1, float y1) { return std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)); };
    const float px = a.tx + 0.5f, py = a.ty + 0.5f;
    const float f = path_tiles / std::max(5.f, dist(a.x, a.y, px, py));
    if (f < p_.detour_check && j.kind != JobKind::Explore) return TripCheck::Ok;
    TripCheck r = TripCheck::Ok;
    auto days_to = [&](const Building& b) {
        return (path_tiles + f * dist(px, py, b.x + b.w * 0.5f, b.y + b.h * 0.5f)) / p_.path_tiles_per_day;
    };
    if (p_.eat_far_tiles_per_day > 0) {
        const int s = food_store(px, py).first;
        if (s >= 0) {
            const float used = days_to(buildings_[s]) * hunger_rate(id) * static_cast<float>(ticks_per_day());
            const int w = workplace_[id];
            const int meals = w >= 0 && types_[buildings_[w].type].explorer ? p_.pack_meals_explorer : p_.pack_meals;
            if (used > p_.eat_far_margin - 0.05f + meals * p_.pack_eat_at) return TripCheck::Never;
            if (needs_[id].hunger + used > p_.eat_far_margin + needs_[id].packed * p_.pack_eat_at &&
                (needs_[id].hunger >= p_.eat_early_min || (needs_[id].packed < meals && food_for_pack()))) r = TripCheck::Prepare;
        }
    }
    const int hh = founders_.people[id].household;
    if (p_.warm_trip && cold() > 0 && household_heated(hh)) {
        const int house = warm_house(id, px, py, house_of(hh));
        if (house >= 0) {
            const float need = p_.warm_far_margin + days_to(buildings_[house]) * warmth_loss_per_day(id);
            if (need > p_.warm_up_done - 0.05f) return TripCheck::Never;
            if (needs_[id].warmth < need) r = TripCheck::Prepare;
        }
    }
    return r;
}

// v1.05: en jobb som ikke lar seg gjøre selv for den som er varm og mett, slippes, så hun prøver den neste. Før ble den
// valgt om igjen hver gang: ett lik langt ute om vinteren gjorde hele bygda ledig, og ingen bar ved til husene.
// Holder det å varme seg eller spise først, beholdes jobben (update_idle ordner det).
bool Settlement::feasible(int id, bool found) {
    if (!found) return false;
    Agent& a = agents_[id];
    if (a.carry > 0 || p_.path_tiles_per_day <= 0) return true;
    bool never = false;
    if (trip_too_cold(id)) {
        Needs& n = needs_[id];
        const float w = n.warmth;
        n.warmth = p_.warm_up_done - 0.05f;
        never = w >= n.warmth || trip_too_cold(id);
        n.warmth = w;
    }
    if (!never && a.job.kind != JobKind::BuildRoad && trip_too_hungry(id))
        never = needs_[id].hunger < p_.eat_early_min && needs_[id].packed >= p_.pack_meals;
    if (!never) return true;
    release_job(a);
    a.job = Job{};
    a.state = AgentState::Idle;
    a.path.clear();
    a.path_i = 0;
    if (!path_queue_.empty() && path_queue_.back() == id) path_queue_.pop_back();
    return false;
}

// v0.94: rekker varmen turen jobben hun nettopp har valgt gir? Fra der hun står til målet, videre til bygget
// varene skal til, og hjem. Bare i kulde og med fyrt hus (uten fyrt hus hjelper det ikke å bli hjemme)
bool Settlement::trip_too_cold(int id) const {
    if (!p_.warm_trip || p_.eat_far_tiles_per_day <= 0 || cold() <= 0) return false;
    const int hh = founders_.people[id].household;
    if (!household_heated(hh)) return false;
    const int house = house_of(hh);
    if (house < 0) return false;
    const Agent& a = agents_[id];
    const Job& j = a.job;
    if (j.kind == JobKind::None || j.kind == JobKind::WarmUp || j.kind == JobKind::FightFire || j.kind == JobKind::Aid)   // M72: dest_building er et sted
        return false;
    auto dist = [](float x0, float y0, float x1, float y1) { return std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)); };
    float px = a.tx + 0.5f, py = a.ty + 0.5f;
    float tiles = dist(a.x, a.y, px, py);
    if (j.dest_building >= 0 && j.dest_building < static_cast<int>(buildings_.size()) && j.kind != JobKind::Explore &&
        j.kind != JobKind::Bury && j.kind != JobKind::Mourn) {
        const Building& d = buildings_[j.dest_building];
        const float dx = d.x + d.w * 0.5f, dy = d.y + d.h * 0.5f;
        tiles += dist(px, py, dx, dy);
        px = dx;
        py = dy;
    }
    const Building& h = buildings_[warm_house(id, px, py, house)];   // hjem, eller nærmeste fyrte hus der turen ender
    tiles += dist(px, py, h.x + h.w * 0.5f, h.y + h.h * 0.5f);
    const float need = p_.warm_far_margin + tiles / p_.eat_far_tiles_per_day * warmth_loss_per_day(id);
    return needs_[id].warmth < need;
}

std::pair<int, Good> Settlement::food_store(float x, float y) const {
    auto d2 = [&](int b) {
        const float dx = buildings_[b].x + buildings_[b].w * 0.5f - x, dy = buildings_[b].y + buildings_[b].h * 0.5f - y;
        return dx * dx + dy * dy;
    };
    // Nærmeste lager med mat; lik avstand: korn, så mel (M26), ost (M9) og fisk (M14)
    std::pair<int, Good> best{-1, Good::Grain};
    for (Good f : kFoodGoods) {
        const int st = nearest_store(x, y, f, 0, true);
        if (st >= 0 && (best.first < 0 || d2(st) < d2(best.first))) best = {st, f};
    }
    return best;
}

bool Settlement::job_needs(int id) {
    Agent& a = agents_[id];
    if (a.need_cooldown > 0) return false;
    // 1. Spis: nærmeste lager med korn eller ost som ikke er reservert (v0.93: tidligere langt hjemmefra)
    if (time_to_eat(id) && job_eat(id)) return true;
    // 2. Varm deg: gå til husets dør og bli der til varmen er tilbake (v0.94: tidligere langt hjemmefra)
    if (time_to_warm(id)) return job_warm_up(id);
    return false;
}

bool Settlement::job_eat(int id) {
    Agent& a = agents_[id];
    {
        const auto [s, food] = food_store(a.x, a.y);
        int tile = s >= 0 ? store_tile(buildings_[s], a.x, a.y) : -1;
        if (tile >= 0) {
            ++buildings_[s].stock_reserved_out[gi(food)];
            a.job = Job{JobKind::Eat, tile, s, -1, 0, 0};
            a.job.good = food;
            a.tx = tile % cost_.w;   // målet for turkontrollen
            a.ty = tile / cost_.w;
            // v0.94: rekker ikke varmen turen til lageret, varmer hun seg først (sulten har ennå noen dager å gå på)
            if (needs_[id].hunger < 1.f && needs_[id].warmth < p_.warm_up_done - 0.05f && trip_too_cold(id)) {
                release_job(a);
                a.job = Job{};
                if (job_warm_up(id)) return true;
                ++buildings_[s].stock_reserved_out[gi(food)];
                a.job = Job{JobKind::Eat, tile, s, -1, 0, 0};
                a.job.good = food;
            }
            request_path(id, tile);
            return true;
        }
    }
    return false;
}

// M63: rekker maten turen jobben gir – dit, og derfra til nærmeste mat? Bare lange turer (trip_food_min ruter) sjekkes
bool Settlement::trip_too_hungry(int id) const {
    if (p_.eat_far_tiles_per_day <= 0 || p_.trip_food_min <= 0) return false;
    const Agent& a = agents_[id];
    const JobKind k = a.job.kind;
    if (k == JobKind::None || k == JobKind::Eat || k == JobKind::WarmUp || k == JobKind::Explore || k == JobKind::Market || k == JobKind::RoadOut || k == JobKind::Aid || k == JobKind::Depart ||
        k == JobKind::FightFire) return false;
    auto dist = [](float x0, float y0, float x1, float y1) { return std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)); };
    const float px = a.tx + 0.5f, py = a.ty + 0.5f;
    float tiles = dist(a.x, a.y, px, py);
    if (tiles < p_.trip_food_min) return false;
    const int s = food_store(px, py).first;
    if (s < 0) return false;
    tiles += dist(px, py, buildings_[s].x + buildings_[s].w * 0.5f, buildings_[s].y + buildings_[s].h * 0.5f);
    // M73: veiarbeideren følger veien hun selv har lagt og går minst dobbelt så fort som den forsiktige gangfarten
    const float speed = p_.eat_far_tiles_per_day * (k == JobKind::BuildRoad ? 2.f : 1.f);
    const float need = needs_[id].hunger + tiles / speed * hunger_rate(id) * static_cast<float>(ticks_per_day());
    return need > p_.eat_far_margin + needs_[id].packed * p_.pack_eat_at;
}

bool Settlement::job_warm_up(int id) {
    Agent& a = agents_[id];
    const int hh = founders_.people[id].household;
    if (cold() <= 0 || !household_heated(hh)) return false;
    int house = warm_house(id, a.x, a.y, house_of(hh));
    int tile = house >= 0 ? access_tile(buildings_[house], a.x, a.y) : -1;
    if (tile < 0) {   // naboens dør kan ikke nås: hjem
        house = house_of(hh);
        tile = house >= 0 ? access_tile(buildings_[house], a.x, a.y) : -1;
    }
    if (tile < 0) return false;
    a.job = Job{JobKind::WarmUp, tile, -1, house, 0, 1};
    request_path(id, tile);
    return true;
}

}  // namespace sots
