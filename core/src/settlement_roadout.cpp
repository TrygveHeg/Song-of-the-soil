// M73 fase C: veien ut av dalen. Et lag på 2–6 drar ut i sommerhalvåret og bygger landeveien videre fra dalkanten, rute for
// rute (én rute er 1 km). Traseen kommer fra kontinentet (road_gap i towns.cpp); ferdige ruter hentes av den som eier kontinentet.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
constexpr int kScale = 100;   // dagsverk i hundredeler i kommandoen
}

void Settlement::command_road_out(int town, int crew, const std::vector<RoadCell>& cells) {
    Command c{CommandKind::RoadOut, town, crew, 0};
    for (const RoadCell& q : cells) {
        c.tiles.push_back(q.cell);
        c.tiles.push_back(static_cast<int>(std::lround(q.days * kScale)));
        c.tiles.push_back(q.timber);
    }
    commands_.push_back(std::move(c));
}

void Settlement::command_stop_road_out() { commands_.push_back({CommandKind::RoadOut, -1, 0, 0}); }

void Settlement::order_road_out(int town, int crew, const std::vector<int>& packed) {
    if (town < 0 || packed.size() < 3) {   // stans: det som er bygd, ligger der. Laget går hjem
        road_out_.crew = 0;
        case_road_days_ = 0;   // M76
        return;
    }
    std::vector<RoadCell> cells;
    for (size_t i = 0; i + 2 < packed.size(); i += 3)
        cells.push_back({packed[i], std::max(1, packed[i + 1]) / static_cast<float>(kScale), std::max(0, packed[i + 2])});
    case_road_only_ = case_road_days_ > 0 && case_road_town_ == town && road_out_.town < 0;   // M76
    if (road_out_.town != town) { road_out_ = RoadOut{}; road_out_.town = town; }
    road_out_.crew = std::clamp(crew, p_.road_out_crew_min, p_.road_out_crew_max);
    set_road_out_cells(cells);
}

// Rutene som mangler, sett fra dalen. Arbeidet på den første ruta beholdes når den er den samme. Tomt = noen andre bygde resten
void Settlement::set_road_out_cells(const std::vector<RoadCell>& cells) {
    if (road_out_.town < 0) return;
    if (cells.empty()) { road_out_done(); return; }
    if (road_out_.cells.empty() || road_out_.cells[0].cell != cells[0].cell) { road_out_.done = 0; road_out_.paid = false; }
    road_out_.cells = cells;
}

void Settlement::road_out_done() {
    if (road_out_.town < 0) return;
    if (road_out_.built > 0) events_.push_back({tick_, EventKind::RoadOutDone, road_out_.town, road_out_.built});
    road_out_ = RoadOut{};
    case_road_days_ = 0;   // M76
    case_road_only_ = false;
}

float Settlement::road_out_days_left() const {
    float d = -road_out_.done;
    for (const RoadCell& c : road_out_.cells) d += c.days;
    return std::max(0.f, d);
}

int Settlement::road_out_crew() const {
    int n = 0;
    for (const Agent& a : agents_) n += a.job.kind == JobKind::RoadOut && a.job.stage < 2;
    return n;
}

// M76: mens husstandene gjør dagsverkene sine, kan flere være ute
int Settlement::road_out_wanted() const {
    if (road_out_.crew <= 0 || case_road_days_ <= 0) return road_out_.crew;
    return std::max(road_out_.crew, std::clamp(alive_count() / 10, p_.road_out_crew_min, p_.road_out_crew_max));
}

bool Settlement::road_out_carer(int id) const {   // eneste voksne hjemme hos små barn
    const Household& h = founders_.households[founders_.people[id].household];
    bool child = false, other = false;
    for (int m : h.members) {
        if (m == id || founders_.people[m].dead) continue;
        if (life_age(m) < p_.work_age_min) child = true;
        else other = true;
    }
    return child && !other;
}

// Hva laget venter på (RoadOutWait), 0 = arbeidet kan gå
int Settlement::road_out_wait() const {
    int w = 0;
    if (road_out_.town < 0 || road_out_.crew <= 0 || road_out_.cells.empty()) return kRoadOutStopped;
    const int day = day_of_year();
    if (day < p_.road_out_from || day > p_.road_out_to || snow_cm_ >= p_.sled_snow) w |= kRoadOutWinter;
    if (food_days_now() < p_.road_out_food_days) w |= kRoadOutFood;
    if (!road_out_.paid && stock_in_stores(Good::Timber) < road_out_.cells[0].timber) w |= kRoadOutTimber;
    return w;
}

// Dagsreiser fra et sted i dalen til dalkanten (halve tida på ferdig vei)
float Settlement::road_out_walk(float x, float y, int tile) const {
    const float dx = tile % cost_.w - x, dy = tile / cost_.w - y;
    return std::sqrt(dx * dx + dy * dy) * 1.2f / (p_.speed * static_cast<float>(ticks_per_day())) * (market_road() ? p_.road_cost : 1.f);
}

bool Settlement::job_road_out(int id) {
    if (road_out_.town < 0 || road_out_crew() >= road_out_wanted() || day_number() < road_out_retry_ || (road_out_wait() & ~kRoadOutWinter) != 0) return false;
    if (day_of_year() > p_.road_out_to) return false;
    if (!can_work(id) || pregnant(id) || sick(id) || road_out_carer(id)) return false;
    if (workplace_[id] >= 0) {   // folk uten arbeidsplass først
        for (size_t k = 0; k < agents_.size(); ++k) {
            const int q = static_cast<int>(k);
            if (workplace_[k] < 0 && !founders_.people[k].dead && can_work(q) && !pregnant(q) && !sick(q) && !road_out_carer(q) &&
                agents_[k].job.kind != JobKind::RoadOut) return false;
        }
    }
    int k = -1;
    for (size_t i = 0; i < links_.size(); ++i)
        if (!links_[i].sea && links_[i].town == road_out_.town) k = static_cast<int>(i);
    const int tile = k >= 0 ? exit_tile(links_[k]) : market_exit_tile();
    Agent& a = agents_[id];
    if (tile < 0 || region_at(a.x, a.y) != home_region_) { road_out_retry_ = day_number() + 5; return false; }
    // Framme når arbeidet kan ta til, og ikke så seint at turen er bortkastet
    const float there = day_of_year() + road_out_walk(a.x, a.y, tile);
    if (there < p_.road_out_from || there + 10 > p_.road_out_to) return false;
    a.job = Job{JobKind::RoadOut, tile, -1, -1, 0, 0};
    request_path(id, tile);
    return true;
}

void Settlement::arrive_road_out(int id) {
    Agent& a = agents_[id];
    if (a.job.stage == 2) { end_job(id); return; }   // hjemme igjen
    a.job.stage = 1;
    a.state = AgentState::Working;
    a.job.ticks_left = static_cast<int>(ticks_per_day());
}

// Veisøket rekker ikke alltid til en fjern dalkant: da er hun borte så lenge turen ville tatt (som handelsreisen)
void Settlement::road_out_no_path(int id) {
    Agent& a = agents_[id];
    a.path.clear();
    a.path_i = 0;
    a.job.stage = 1;
    a.job.amount = 1;   // på vei: ikke noe dagsverk
    a.state = AgentState::Working;
    a.job.ticks_left = std::max(1, static_cast<int>(road_out_walk(a.x, a.y, a.job.target) * ticks_per_day()));
}

// Et dagsverk er gjort: maten kommer fra bygda, og ruta er vei når alle dagsverkene er lagt ned
void Settlement::finish_road_out(int id) {
    Agent& a = agents_[id];
    float meals = hunger_rate(id) * static_cast<float>(ticks_per_day()) + road_out_.meal;
    for (Good f : kFoodGoods) {
        if (meals < 1.f) break;
        meals -= take_from_stores(f, static_cast<int>(meals));
    }
    road_out_.meal = std::min(meals, 1.f);
    const bool worked = a.job.amount == 0;
    a.job.amount = 0;
    if (worked && road_out_wait() == 0) {
        RoadCell& c = road_out_.cells[0];
        if (!road_out_.paid) { take_from_stores(Good::Timber, c.timber); road_out_.paid = true; }
        road_out_.done += 1.f;
        if (case_road_days_ > 0 && --case_road_days_ == 0 && case_road_only_) { case_road_only_ = false; road_out_.crew = 0; }   // M76
        if (road_out_.done >= c.days) {
            road_out_.done -= c.days;
            road_out_.paid = false;
            ++road_out_.built;
            road_built_out_.push_back(c.cell);
            road_out_.cells.erase(road_out_.cells.begin());
            if (road_out_.cells.empty()) road_out_done();
        }
    }
    // Venter på våren eller at snøen går der ute, men drar hjem til vinteren, og når maten eller tømmeret mangler
    if ((road_out_wait() & ~kRoadOutWinter) == 0 && day_of_year() <= p_.road_out_to) {
        a.job.ticks_left = static_cast<int>(ticks_per_day());
        return;
    }
    // Hjem: helst dit hun bor, ellers til et lager
    const int house = house_of(founders_.people[id].household);
    int tile = house >= 0 ? access_tile(buildings_[house], a.x, a.y) : -1;
    if (tile < 0)
        if (const int s = food_store(a.x, a.y).first; s >= 0) tile = access_tile(buildings_[s], a.x, a.y);
    if (tile < 0) { end_job(id); return; }
    a.job.stage = 2;
    a.job.target = tile;
    request_path(id, tile);
}

std::vector<int> Settlement::take_built_road() { return std::exchange(road_built_out_, {}); }

// Styreren vil ha vei videre når veien i dalen er ferdig og det er folk og mat til det
int Settlement::wants_road_out() const {
    if (case_road_days_ > 0 && road_out_.town < 0) return case_road_town_;   // M76: tinget har vedtatt det
    if (steward_ == kStewardOff || road_out_.town >= 0 || calendar().year < 1) return -1;
    const int day = day_of_year(), k = trade_partner(false, true);
    if (day < 40 || day > 120 || k < 0 || links_[k].road || links_[k].cost > p_.road_out_steward_km || trade_post_of(false) < 0 || !market_road(true)) return -1;
    int hands = 0;
    for (size_t i = 0; i < agents_.size(); ++i) hands += can_work(static_cast<int>(i)) && workplace_[i] < 0;
    return hands >= 6 && food_days_now() >= 2 * p_.road_out_food_days ? links_[k].town : -1;
}

}  // namespace sots
