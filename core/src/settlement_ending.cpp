// M59: slutten spilleren valgte, ettermælet og katastrofen i scenariet «Dark Times Ahead».
// Katastrofen planlegges i start() fra disaster_rng_ (egen sekvens), bare når scenariet har den, så annen
// tilfeldighet er uendret. Spilleren får ikke vite hva eller når før den kommer.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>
#include <deque>

namespace sots {

namespace {
std::vector<int> generations_of(const std::vector<Person>& ppl) {
    std::vector<int> gen(ppl.size(), 0);
    // Foreldre har alltid lavere id enn barna (fødsler legges til bak), så én gang fremover holder
    for (size_t i = 0; i < ppl.size(); ++i) {
        int g = 0;
        for (int par : {ppl[i].mother, ppl[i].father})
            if (par >= 0 && par < static_cast<int>(i)) g = std::max(g, gen[par]);
        gen[i] = g + 1;
    }
    return gen;
}
}  // namespace

int Settlement::generations_ever() const {
    const auto gen = generations_of(founders_.people);
    int best = 0;
    for (int g : gen) best = std::max(best, g);
    return best;
}

std::vector<uint8_t> Settlement::founder_line() const {
    const auto& ppl = founders_.people;
    std::vector<uint8_t> line(ppl.size(), 0);
    for (size_t i = 0; i < ppl.size(); ++i) {
        const Person& p = ppl[i];
        line[i] = static_cast<int>(i) < founder_count_ || (place_ >= 0 && p.line_place == place_) ||   // M72: kommet hjem igjen
                  (p.mother >= 0 && p.mother < static_cast<int>(i) && line[p.mother]) ||
                  (p.father >= 0 && p.father < static_cast<int>(i) && line[p.father]);
    }
    return line;
}

// M77: slekta som kom til landet på stedet family; barna arver den fra begge foreldrene
std::vector<uint8_t> Settlement::family_line(int family) const {
    if (family < 0 || family == place_) return founder_line();
    const auto& ppl = founders_.people;
    std::vector<uint8_t> line(ppl.size(), 0);
    for (size_t i = 0; i < ppl.size(); ++i) {
        const int self = static_cast<int>(i), m = ppl[i].mother, f = ppl[i].father;
        line[i] = ppl[i].line_place == family || (m >= 0 && m < self && line[m]) || (f >= 0 && f < self && line[f]);
    }
    return line;
}

int Settlement::family_alive(int family) const {
    const std::vector<uint8_t> line = family_line(family);
    int n = 0;
    for (size_t i = 0; i < line.size(); ++i) n += line[i] && !founders_.people[i].dead;
    return n;
}

int Settlement::family_head(int family) const {
    const std::vector<uint8_t> line = family_line(family);
    int best = -1;
    for (size_t i = 0; i < line.size(); ++i)
        if (line[i] && !founders_.people[i].dead && (best < 0 || founders_.people[i].birth_tick < founders_.people[best].birth_tick)) best = static_cast<int>(i);
    return best;
}

// Den som flytter, husker slekta si: spillerens slekt først, ellers grunnleggerne av bygda de forlater
void Settlement::mark_line(int id, Person& p, const std::vector<uint8_t>& line, const std::vector<uint8_t>& fam) const {
    if (family_ >= 0 && fam[id]) p.line_place = family_;
    else if (p.line_place < 0 && line[id]) p.line_place = place_;
}

void Settlement::begin_chapter(int family, EndMode mode, int from, const std::string& from_name) {
    if (from >= 0 && !from_name.empty()) set_neighbour(from, from_name, neighbours_.count(from) ? neighbours_[from].town : -1);
    steward_ = kStewardOff;
    family_ = family == place_ ? -1 : family;
    chapter_from_ = tick_;
    chapter_people_ = tick_ > 0 ? alive_count() : 0;
    chapter_generations_ = tick_ > 0 ? generations_ever() : 0;
    peak_alive_ = alive_count();
    daughters_sent_ = 0;
    for (Goal& g : goals_) {   // egne mål; det bygda alt har, er nådd uten å gi poeng
        g.done = -1;
        if (g.kind != GoalKind::Count && g.kind != GoalKind::WinterStock && goal_met(g)) g.done = tick_;
    }
    ending_mode_ = mode;
    ending_ack_ = 0;
    ending_ack_ = static_cast<uint8_t>(ending_state());
    events_.push_back({tick_, EventKind::HandedOver, from, 1});
    chronicle_collect();
}

void Settlement::hand_over(int to, const std::string& to_name) {
    if (to >= 0 && !to_name.empty()) set_neighbour(to, to_name, neighbours_.count(to) ? neighbours_[to].town : -1);
    set_steward(kStewardVillage);
    ending_mode_ = EndMode::Endless;
    ending_ack_ = 0;
    // Spørsmål som ventet på spilleren, faller bort uten følger
    asks_.erase(std::remove_if(asks_.begin(), asks_.end(), [](const NeighbourAsk& a) { return !a.accepted; }), asks_.end());
    orders_.clear();
    ask_place_ = -1;
    case_kind_ = case_choice_ = 0;
    case_a_ = case_b_ = -1;
    events_.push_back({tick_, EventKind::HandedOver, to, 0});
    chronicle_collect();
}

int Settlement::founder_line_alive() const {
    const std::vector<uint8_t> line = founder_line();
    int n = 0;
    for (size_t i = 0; i < line.size(); ++i) n += line[i] && !founders_.people[i].dead;
    return n;
}

EndState Settlement::ending_state() const {
    if (founders_.people.empty()) return EndState::None;
    if (alive_count() == 0) {
        // Den siste som forsvant: flyttet den ut, ble dalen forlatt
        const Person* last = nullptr;
        for (const Person& p : founders_.people)
            if (p.dead && (!last || p.death_tick >= last->death_tick)) last = &p;
        return last && last->death_cause == DeathCause::MovedAway ? EndState::Abandoned : EndState::Extinct;
    }
    EndState st = EndState::None;
    switch (ending_mode_) {
        case EndMode::Goals: {
            bool all = !goals_.empty();
            for (const Goal& g : goals_) all &= g.done >= 0;
            if (all) st = EndState::GoalsDone;
            break;
        }
        case EndMode::Line:
            if (founder_count_ > 0 && family_alive(family_) == 0) st = EndState::LineEnded;
            break;
        case EndMode::Years:
            if (chapter_years() >= p_.ending_years) st = EndState::YearsDone;
            break;
        default: break;
    }
    return static_cast<uint8_t>(st) == ending_ack_ ? EndState::None : st;
}

Legacy Settlement::legacy() const {
    Legacy l;
    l.years = chapter_years();   // M77: bare dette kapitlet
    l.alive = alive_count();
    l.peak = std::max(peak_alive_, l.alive);
    for (const Person& p : founders_.people) {
        if (chapter_from_ > 0 && p.dead && p.death_tick < chapter_from_) continue;
        if (p.mother >= 0 && p.birth_tick >= chapter_from_ && p.came_from < 0) ++l.born;   // M72: ikke de som flyttet hit
        if (p.dead && p.death_cause == DeathCause::MovedAway) ++l.moved_away;
        else if (p.dead) ++l.died;
        if (disaster_struck_ >= 0 && p.dead && p.death_cause != DeathCause::MovedAway && p.death_tick >= disaster_struck_ &&
            p.death_tick < disaster_struck_ + kTicksPerYear)
            ++l.disaster_deaths;
    }
    l.generations = generations_ever();
    for (const Building& b : buildings_) l.farms += b.state == BuildingState::Done && b.farm_name >= 0;
    l.goals_total = static_cast<int>(goals_.size());
    for (const Goal& g : goals_) l.goals_done += goal_scored(g);
    l.line_alive = family_alive(family_);
    l.disaster = disaster_struck_kind();
    l.disaster_survived = disaster_struck_ >= 0 && l.alive > 0 && tick_ >= disaster_struck_ + kTicksPerYear;
    l.score = l.years * 10 + std::max(0, l.peak - chapter_people_) * 5 + std::max(0, l.generations - chapter_generations_) * 50 + l.born * 2 + l.goals_done * 100 +
              (l.disaster_survived ? 250 : 0);
    return l;
}

// I start(): år, slag og dag. Bare slag dalen kan ha (flom og ras krever farelagene); brannen avgjøres når den kommer.
void Settlement::plan_disaster() {
    disaster_kind_ = -1;
    disaster_tick_ = disaster_struck_ = disaster_until_ = -1;
    famine_left_ = 0;
    if (!p_.disaster) return;
    std::vector<int> kinds = {static_cast<int>(DisasterKind::Plague), static_cast<int>(DisasterKind::Famine),
                              static_cast<int>(DisasterKind::Fire)};
    {   // flom og ras bare der de kan treffe bygda (vann eller bratte lier i nærheten)
        const std::vector<float> f = great_flood_zone(), sl = great_slide_zone();
        auto near = [&](const std::vector<float>& z, bool flood) {
            const int r = 120, w = cost_.w;
            for (int y = std::max(0, oy_ - r); y < std::min(cost_.h, oy_ + r); ++y)
                for (int x = std::max(0, ox_ - r); x < std::min(w, ox_ + r); ++x) {
                    const float v = z[static_cast<size_t>(y) * w + x];
                    if (flood ? !std::isnan(v) && !(v_->ocean(x, y) || v_->lake(x, y) || v_->river(x, y)) : v > 0.f) return true;
                }
            return false;
        };
        if (near(f, true)) kinds.push_back(static_cast<int>(DisasterKind::Flood));
        if (near(sl, false)) kinds.push_back(static_cast<int>(DisasterKind::Slide));
    }
    std::sort(kinds.begin(), kinds.end());
    const int first = std::max(1, p_.disaster_first_year), last = std::max(first, p_.disaster_last_year);
    const int year = disaster_rng_.integers(first, last + 1);
    disaster_kind_ = kinds[disaster_rng_.integers(0, static_cast<int>(kinds.size()))];
    int day = 0;
    switch (static_cast<DisasterKind>(disaster_kind_)) {
        case DisasterKind::Plague: day = disaster_rng_.integers(150, 300); break;   // høst og vinter
        case DisasterKind::Flood:
            day = disaster_rng_.integers(p_.flood_spring_first, p_.flood_spring_last + 1);   // vårflommen som aldri stoppet
            break;
        case DisasterKind::Slide: day = disaster_rng_.integers(20, 50); break;   // teleløsning og vårløsning
        case DisasterKind::Famine: day = 0; break;                              // våren som aldri kom
        case DisasterKind::Fire: day = disaster_rng_.integers(80, 140); break;  // tørr sommer
    }
    disaster_tick_ = static_cast<int64_t>(year) * kTicksPerYear + static_cast<int64_t>(day * ticks_per_day());
}

void Settlement::debug_disaster(int kind, int64_t at_tick) {
    disaster_kind_ = std::clamp(kind, 0, kDisasterKinds - 1);
    disaster_tick_ = at_tick < 0 ? tick_ : at_tick;
    disaster_struck_ = disaster_until_ = -1;
    famine_left_ = 0;
}

void Settlement::disaster_day() {
    if (disaster_kind_ < 0 || disaster_struck_ >= 0 || tick_ < disaster_tick_ || alive_count() == 0) return;
    strike_disaster();
}

// Antall ferdige bygg (utenom voller og gravplass) som har en rute i sonen
int Settlement::buildings_in_zone(const std::vector<float>& z, bool flood) const {
    const int w = v_->w;
    int n = 0;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || types_[b.type].guard != 0 || types_[b.type].graveyard) continue;
        bool in = false;
        for (int k = 0; k < b.w * b.h && !in; ++k) {
            const int x = b.x + k % b.w, y = b.y + k / b.w;
            if (!b.covers(x, y)) continue;
            const float v = z[static_cast<size_t>(y) * w + x];
            in = flood ? !std::isnan(v) && !(v_->ocean(x, y) || v_->lake(x, y) || v_->river(x, y)) : v > 0.f;
        }
        n += in;
    }
    return n;
}

void Settlement::strike_disaster() {
    const int year = static_cast<int>(tick_ / kTicksPerYear);
    const int64_t tpd = static_cast<int64_t>(ticks_per_day());
    // Flom og ras som ikke ville truffet et eneste bygg: det andre av dem, ellers farsotten (katastrofen skal merkes)
    if (disaster_kind_ == static_cast<int>(DisasterKind::Flood) || disaster_kind_ == static_cast<int>(DisasterKind::Slide)) {
        const bool fl_ok = buildings_in_zone(great_flood_zone(), true) > 0;
        const bool sl_ok = buildings_in_zone(great_slide_zone(), false) > 0;
        const bool want_flood = disaster_kind_ == static_cast<int>(DisasterKind::Flood);
        if (want_flood ? !fl_ok : !sl_ok)
            disaster_kind_ = static_cast<int>(want_flood ? (sl_ok ? DisasterKind::Slide : DisasterKind::Plague)
                                                         : (fl_ok ? DisasterKind::Flood : DisasterKind::Plague));
    }
    if (disaster_kind_ == static_cast<int>(DisasterKind::Fire)) {   // husene som kan brenne: ferdige tømmerhus
        std::vector<int> houses;
        for (size_t i = 0; i < buildings_.size(); ++i) {
            const Building& b = buildings_[i];
            if (b.state == BuildingState::Done && types_[b.type].housing > 0 && !types_[b.type].seter &&
                cost_timber(b) > 0 && b.fire <= 0.f)
                houses.push_back(static_cast<int>(i));
        }
        if (houses.size() < 2) {
            disaster_kind_ = static_cast<int>(DisasterKind::Plague);   // for få hus: farsotten kommer i stedet
        } else {
            disaster_struck_ = tick_;
            disaster_until_ = tick_ + 30 * tpd;
            events_.push_back({tick_, EventKind::Disaster, disaster_kind_, 0});
            for (int k = 0; k < p_.disaster_fires && !houses.empty(); ++k) {
                const int pick = disaster_rng_.integers(0, static_cast<int>(houses.size()));
                ignite(houses[pick]);
                houses.erase(houses.begin() + pick);
            }
            return;
        }
    }
    disaster_struck_ = tick_;
    events_.push_back({tick_, EventKind::Disaster, disaster_kind_, 0});
    switch (static_cast<DisasterKind>(disaster_kind_)) {
        case DisasterKind::Plague:
            disaster_until_ = tick_ + p_.plague_days * tpd;
            if (p_.sickness) {
                epidemic_until_ = disaster_until_;
                last_epidemic_year_ = year;
                epidemic_deaths_ = 0;   // farsotten meldes som katastrofen (ikke «kom med fremmede»)
            }
            break;
        case DisasterKind::Flood:
            disaster_until_ = tick_ + 10 * tpd;
            great_flood();
            break;
        case DisasterKind::Slide:
            disaster_until_ = tick_ + 10 * tpd;
            great_slide();
            break;
        case DisasterKind::Famine:
            disaster_until_ = tick_ + static_cast<int64_t>(p_.famine_years) * kTicksPerYear;
            famine_left_ = p_.famine_years;   // year_day (rett etter) gjør årene til uår
            break;
        case DisasterKind::Fire: break;
    }
}

// Vannstanden storflommen når: bredde først fra store elver, innsjøer og havet. Hver rute får vannstanden til
// vannet som nådde den først (så vannflaten følger dalen nedover), og blir våt når den ligger under den.
std::vector<float> Settlement::great_flood_zone() const {
    const Valley& v = *v_;
    const int w = v.w, h = v.h;
    std::vector<float> level(static_cast<size_t>(w) * h, NAN);
    std::vector<int> dist(level.size(), -1);
    std::deque<int> q;
    for (int i = 0; i < w * h; ++i) {
        const int x = i % w, y = i / w;
        float rise = 0.f;
        if (v.ocean(x, y)) rise = p_.great_surge_rise;
        else if (v.lake(x, y) || (v.river(x, y) && v.flow(x, y) >= p_.float_min_flow)) rise = p_.great_flood_rise;
        else continue;
        level[i] = v.height_m(x, y) + rise;
        dist[i] = 0;
        q.push_back(i);
    }
    while (!q.empty()) {
        const int i = q.front();
        q.pop_front();
        if (dist[i] >= p_.great_flood_reach) continue;
        const int x = i % w, y = i / w;
        const int nx[4] = {x - 1, x + 1, x, x}, ny[4] = {y, y, y - 1, y + 1};
        for (int k = 0; k < 4; ++k) {
            if (nx[k] < 0 || ny[k] < 0 || nx[k] >= w || ny[k] >= h) continue;
            const int j = ny[k] * w + nx[k];
            if (dist[j] >= 0) continue;
            float lv = level[i];
            if (!guarded_flood_cache_.empty() && guarded_flood_cache_[j]) lv -= p_.great_flood_guard_m;
            if (v.height_m(nx[k], ny[k]) > lv) continue;
            level[j] = level[i];
            dist[j] = dist[i] + 1;
            q.push_back(j);
        }
    }
    return level;
}

void Settlement::great_flood() {
    const int w = v_->w;
    guarded_flood_cache_.assign(static_cast<size_t>(w) * v_->h, 0);   // flomvollene senker vannet bak seg
    for (int i = 0; i < w * v_->h; ++i) guarded_flood_cache_[i] = guarded(i % w, i / w, 1);
    const std::vector<float> lv = great_flood_zone();
    guarded_flood_cache_.clear();
    auto wet = [&](int x, int y) {
        const size_t i = static_cast<size_t>(y) * w + x;
        return !std::isnan(lv[i]) && !(v_->ocean(x, y) || v_->lake(x, y) || v_->river(x, y));
    };
    int hit = 0, crop = 0, drowned = 0;
    for (size_t id = 0; id < buildings_.size(); ++id) {
        Building& b = buildings_[id];
        if (b.state != BuildingState::Done) continue;
        const BuildingType& t = types_[b.type];
        int n = 0;
        for (int k = 0; k < b.w * b.h; ++k) {
            const int x = b.x + k % b.w, y = b.y + k / b.w;
            if (!b.covers(x, y) || !wet(x, y)) continue;
            ++n;
            if (t.field && k < static_cast<int>(b.field.size()) && (b.field[k] == FieldTile::Sown || b.field[k] == FieldTile::Ripe)) {
                b.field[k] = FieldTile::Fallow;
                ++crop;
            }
        }
        if (n == 0) continue;
        const float share = static_cast<float>(n) / static_cast<float>(b.area());
        if (t.hay_rack && b.hay > 0) {
            const int free = std::max(0, b.hay - b.hay_reserved_out);
            const int gone = std::min(free, static_cast<int>(std::lround(b.hay * share)));
            b.hay -= gone;
            lost_[gi(Good::Grass)] += gone;
        }
        if (cost_timber(b) <= 0 || t.guard != 0 || t.bridge) continue;
        b.condition -= p_.great_flood_damage * share * (b.foundation ? 0.6f : 1.f);
        ++hit;
        if (b.condition <= 0.f) {
            b.condition = 0.f;
            collapse(static_cast<int>(id));
        } else if (b.condition < p_.repair_at) {
            b.repairing = true;
        }
    }
    for (auto it = ground_.begin(); it != ground_.end();) {
        const int tile = it->first;
        if (!wet(tile % cost_.w, tile / cost_.w)) { ++it; continue; }
        const auto r = ground_reserved_.find(tile);
        const int keep = r != ground_reserved_.end() ? std::min(it->second, r->second) : 0;
        lost_[gi(Good::Timber)] += it->second - keep;
        if (keep > 0) { it->second = keep; ++it; } else { it = ground_.erase(it); }
    }
    for (size_t id = 0; id < agents_.size(); ++id) {
        if (founders_.people[id].dead || away(static_cast<int>(id))) continue;
        const int x = static_cast<int>(std::floor(agents_[id].x)), y = static_cast<int>(std::floor(agents_[id].y));
        if (x < 0 || y < 0 || x >= w || y >= v_->h || std::isnan(lv[static_cast<size_t>(y) * w + x])) continue;
        if (disaster_rng_.uniform() < p_.great_flood_drown) { kill(static_cast<int>(id), DeathCause::Drowned); ++drowned; }
    }
    events_.push_back({tick_, EventKind::SpringFlood, hit, crop});
}

// Treffsjansen for det store raset: kildene er rutene med skredfare (alle slag) og de bratte liene nær bygda,
// og raset løper nedover (til ruter som ikke ligger høyere) great_slide_runout ruter, med avtagende kraft
std::vector<float> Settlement::great_slide_zone() const {
    const Valley& v = *v_;
    const int w = v.w, h = v.h;
    std::vector<float> hit(static_cast<size_t>(w) * h, 0.f);
    std::vector<int> dist(hit.size(), -1);
    std::deque<int> q;
    const auto risk = [&](const GridF& g, int x, int y) { return g.size() == hit.size() && g(x, y) > 0.f; };
    const int near2 = p_.great_slide_near * p_.great_slide_near;
    for (int i = 0; i < w * h; ++i) {
        const int x = i % w, y = i / w;
        if (v.ocean(x, y) || v.lake(x, y)) continue;
        const int dx = x - ox_, dy = y - oy_;
        const bool steep = dx * dx + dy * dy <= near2 && v.slope(x, y) >= p_.great_slide_slope;
        if (!steep && !risk(v.avalanche_risk, x, y) && !risk(v.slide_risk, x, y) && !risk(v.rock_risk, x, y)) continue;
        hit[i] = p_.great_slide_hit;
        dist[i] = 0;
        q.push_back(i);
    }
    const int run = std::max(1, p_.great_slide_runout);
    while (!q.empty()) {
        const int i = q.front();
        q.pop_front();
        if (dist[i] >= run) continue;
        const int x = i % w, y = i / w;
        const int nx[4] = {x - 1, x + 1, x, x}, ny[4] = {y, y, y - 1, y + 1};
        for (int k = 0; k < 4; ++k) {
            if (nx[k] < 0 || ny[k] < 0 || nx[k] >= w || ny[k] >= h) continue;
            const int j = ny[k] * w + nx[k];
            if (dist[j] >= 0 || v.ocean(nx[k], ny[k]) || v.lake(nx[k], ny[k])) continue;
            if (v.height_m(nx[k], ny[k]) > v.height_m(x, y) + 0.5f) continue;   // bare nedover (og flatt)
            dist[j] = dist[i] + 1;
            hit[j] = p_.great_slide_hit * (1.f - 0.67f * static_cast<float>(dist[j]) / run);
            q.push_back(j);
        }
    }
    return hit;
}

void Settlement::great_slide() {
    const std::vector<float> z = great_slide_zone();
    const int w = v_->w;
    const DeathCause cause = season() == Season::Winter || (has_avalanche_ && !has_slide_ && !has_rock_) ? DeathCause::Avalanche
                                                                                                       : DeathCause::Landslide;
    auto chance = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= v_->h) return 0.f;
        const float c = z[static_cast<size_t>(y) * w + x];
        return c > 0.f && guarded(x, y, 2) ? c * p_.guard_factor : c;
    };
    int taken = 0, dead = 0;
    for (size_t id = 0; id < buildings_.size(); ++id) {
        const Building& b = buildings_[id];
        if (b.state != BuildingState::Done || types_[b.type].guard == 2 || types_[b.type].graveyard) continue;
        float c = 0.f;
        for (int k = 0; k < b.w * b.h; ++k)
            if (b.covers(b.x + k % b.w, b.y + k / b.w)) c = std::max(c, chance(b.x + k % b.w, b.y + k / b.w));
        if (c <= 0.f || disaster_rng_.uniform() >= c) continue;
        collapse(static_cast<int>(id));
        ++taken;
    }
    for (size_t id = 0; id < agents_.size(); ++id) {
        if (founders_.people[id].dead || away(static_cast<int>(id))) continue;
        const float c = p_.great_slide_people *
                        chance(static_cast<int>(std::floor(agents_[id].x)), static_cast<int>(std::floor(agents_[id].y)));
        if (c <= 0.f) continue;
        if (disaster_rng_.uniform() >= c) {
            if (disaster_rng_.uniform() < 0.5f) mark(static_cast<int>(id), kMarkScar);   // slapp unna med et arr
            continue;
        }
        kill(static_cast<int>(id), cause);
        ++dead;
    }
    events_.push_back({tick_, cause == DeathCause::Avalanche ? EventKind::Avalanche : EventKind::Landslide, taken, dead});
}

}  // namespace sots
