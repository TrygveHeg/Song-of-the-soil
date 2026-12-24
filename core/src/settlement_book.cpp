// M50: bygdebok – en varig krønike over det som skjer i bygda, og gårdsnavn på husene.
// Krøniken lagres, men hashes ikke (den endrer ingenting i simuleringen). Ingen tilfeldighet.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

// Hendelsene som kommer med i krøniken (resten er bare meldinger i spillet)
bool Settlement::chronicle_kind(EventKind k) {
    switch (k) {
        case EventKind::Death: case EventKind::Birth: case EventKind::Marriage:
        case EventKind::Emigrated: case EventKind::Immigrated:
        case EventKind::SpringFlood: case EventKind::RainFlood: case EventKind::Avalanche:
        case EventKind::StormSurge: case EventKind::Landslide: case EventKind::Rockfall:
        case EventKind::YearOmen: case EventKind::BuildingCollapsed: case EventKind::GraveyardMade:
        case EventKind::Discovery: case EventKind::BankFound: case EventKind::NeighbourExplored:
        case EventKind::SettlersLeft: case EventKind::MerchantCame: case EventKind::HorsesCame:
        case EventKind::PolicySet: case EventKind::TingHeld: case EventKind::PolicyRepealed:
        case EventKind::GoalReached: case EventKind::BurnedDown:
        case EventKind::Founded: case EventKind::BuildingDone:
        case EventKind::EpidemicStarted: case EventKind::EpidemicEnded:
        case EventKind::PoorHoliday:   // M55
        case EventKind::RoadDone: case EventKind::MarketTrip:   // M61, M62: bare den første
        case EventKind::PredatorAttack: case EventKind::PredatorKilled: case EventKind::FarmTaken:
        case EventKind::Disaster:   // M59
        case EventKind::RemainsFound:   // v1.05
        case EventKind::OrderDone: case EventKind::RankReached: case EventKind::FairHeld:   // v1.06
        case EventKind::RoadOutDone:   // M73
        case EventKind::MarriedIn: case EventKind::MarriedOut: case EventKind::NeighboursCame:   // M72
        case EventKind::LeftForNeighbour: case EventKind::HelpGiven: case EventKind::HelpCame:
        case EventKind::Quarrel: case EventKind::Reconciled:   // M75
        case EventKind::CaseDecided:   // M76
        case EventKind::HandedOver:   // M77
            return true;
        default:
            return false;
    }
}

bool Settlement::chronicle_protected(EventKind k) {
    return k == EventKind::Founded || k == EventKind::Death || k == EventKind::GoalReached || k == EventKind::Disaster ||
           k == EventKind::HandedOver;
}

void Settlement::chronicle_add(const Event& e) {
    chronicle_.push_back(e);
    const size_t cap = static_cast<size_t>(std::max(10, p_.chronicle_cap));
    if (chronicle_.size() <= cap) return;
    // Over taket: de eldste vanlige hendelsene kuttes (en tiendedel ekstra, så det ikke skjer hver gang)
    size_t cut = chronicle_.size() - cap + cap / 10;
    std::vector<Event> kept;
    kept.reserve(chronicle_.size());
    for (const Event& c : chronicle_) {
        if (cut > 0 && !chronicle_protected(c.kind)) { --cut; continue; }
        kept.push_back(c);
    }
    chronicle_.swap(kept);
}

// Nye hendelser i events_ siden sist (kalles etter hvert step, i take_events og etter start)
void Settlement::chronicle_collect() {
    if (chronicle_seen_ > events_.size()) chronicle_seen_ = 0;
    for (size_t i = chronicle_seen_; i < events_.size(); ++i) {
        const Event& e = events_[i];
        if (!chronicle_kind(e.kind)) continue;
        if (e.kind == EventKind::Death && e.b == static_cast<int>(DeathCause::MovedAway)) continue;   // står som Emigrated
        if (e.kind == EventKind::MerchantCame) {   // første besøk og hvert tiende; a = besøkets nummer
            if (!(trade_visits_ == 1 || trade_visits_ % 10 == 0)) continue;
            chronicle_add({e.tick, e.kind, trade_visits_, e.b});
            continue;
        }
        if (e.kind == EventKind::RoadDone || e.kind == EventKind::MarketTrip) {
            bool known = false;
            for (const Event& o : chronicle_) known = known || o.kind == e.kind;
            if (known) continue;
        }
        chronicle_add(e);
    }
    chronicle_seen_ = events_.size();
}

// Gårdens slag etter terrenget: 0 ved vann, 1 i li, 2 høyt, 3 flatt, 4 ellers
int Settlement::farm_category(int x, int y, int w, int h) const {
    const Valley& v = *v_;
    const int W = v.w, H = v.h;
    for (int yy = std::max(0, y - 5); yy < std::min(H, y + h + 5); ++yy)
        for (int xx = std::max(0, x - 5); xx < std::min(W, x + w + 5); ++xx) {
            const size_t i = static_cast<size_t>(yy) * W + xx;
            if (v.ocean[i] || v.lake[i] || v.river[i]) return 0;
        }
    float slope = 0;
    int n = 0;
    for (int yy = std::max(0, y - 2); yy < std::min(H, y + h + 2); ++yy)
        for (int xx = std::max(0, x - 2); xx < std::min(W, x + w + 2); ++xx) {
            slope += v.slope(xx, yy);
            ++n;
        }
    slope = n > 0 ? slope / n : 0.f;
    if (slope >= 0.25f) return 1;
    const int cx = std::clamp(x + w / 2, 0, W - 1), cy = std::clamp(y + h / 2, 0, H - 1);
    if (v.height_m(cx, cy) - v.height_m(ox_, oy_) > 40.f) return 2;
    if (slope < 0.06f) return 3;
    return 4;
}

// Gårdsnavn: slaget etter terrenget, navnet etter rutas plass; finnes alle navnene i slaget, får huset et
// forledd etter beliggenheten i forhold til gården med samme navn (Øvre/Nedre, Søndre/Nordre, Vestre/Østre)
void Settlement::name_farm(Building& b) {
    if (b.farm_name >= 0) return;
    const int cat = farm_category(b.x, b.y, b.w, b.h);
    const int count = std::max(1, std::min(16, data_.farm_counts[cat]));
    auto used = [&](int name, int prefix) {
        for (const Building& o : buildings_)
            if (o.id != b.id && o.state != BuildingState::Removed && o.farm_name == name && o.farm_prefix == prefix) return true;
        return false;
    };
    const uint32_t hsh = static_cast<uint32_t>(b.x) * 73856093u ^ static_cast<uint32_t>(b.y) * 19349663u;
    const int start = static_cast<int>(hsh % static_cast<uint32_t>(count));
    for (int k = 0; k < count; ++k) {
        const int name = cat * 16 + (start + k) % count;
        if (!used(name, 0)) { b.farm_name = name; b.farm_prefix = 0; return; }
    }
    // Alle navnene i slaget er tatt: forledd etter beliggenheten i forhold til gården som har navnet
    for (int k = 0; k < count; ++k) {
        const int name = cat * 16 + (start + k) % count;
        const Building* twin = nullptr;
        for (const Building& o : buildings_)
            if (o.id != b.id && o.farm_name == name && o.farm_prefix == 0) twin = &o;
        std::vector<int> order;
        if (twin) {
            const Valley& v = *v_;
            const float dh = v.height_m(std::clamp(b.x, 0, v.w - 1), std::clamp(b.y, 0, v.h - 1)) -
                             v.height_m(std::clamp(twin->x, 0, v.w - 1), std::clamp(twin->y, 0, v.h - 1));
            if (dh > 3.f) order.push_back(1);
            else if (dh < -3.f) order.push_back(2);
            order.push_back(b.y > twin->y ? 3 : 4);
            order.push_back(b.x < twin->x ? 5 : 6);
        }
        for (int p = 1; p <= 6; ++p) order.push_back(p);
        for (int p : order)
            if (!used(name, p)) { b.farm_name = name; b.farm_prefix = p; return; }
    }
    b.farm_name = cat * 16 + start;   // alt er tatt: samme navn igjen
    b.farm_prefix = 0;
}

// v0.96: statistikken. Leser bare tilstanden (endrer ingenting), så forløpet er det samme med og uten.
namespace {
const char* const kHistStatNames[] = {
    "people", "adults", "children", "elders", "men", "women", "homeless", "households", "houses", "beds", "mood", "sick",
    "grieving", "unhappy", "births", "deaths", "moved_in", "moved_out", "died_hunger", "died_cold", "died_old_age",
    "died_sickness", "died_accident", "food", "food_days", "grain", "potatoes", "flour", "cheese", "fish", "meat", "stockfish",
    "food_per_day", "firewood", "firewood_days", "firewood_per_day", "timber", "stone", "planks", "ore", "iron", "charcoal",
    "tar", "flax", "clothes", "wool", "hides", "cows", "sheep", "goats", "pigs", "horses", "animals", "hay", "hay_days",
    "buildings", "worn", "explored", "money", "temperature", "snow", "workers", "births_year", "deaths_year",
    "moved_in_year", "moved_out_year",
    "made_grain", "made_potatoes", "made_flax", "made_hay", "made_cheese", "made_fish", "made_meat", "made_timber",
    "made_firewood", "made_stone", "made_planks", "made_iron", "made_clothes", "made_wool", "sold", "bought", "income", "spent"};
static_assert(sizeof(kHistStatNames) / sizeof(kHistStatNames[0]) == kHistStats, "et navn per HistStat");
}  // namespace

const char* hist_stat_name(int i) { return i >= 0 && i < kHistStats ? kHistStatNames[i] : ""; }

void Settlement::history_day() {
    const int day = day_number();
    if (day % 10 != 0 && day_of_year() != 364) return;
    if (!history_.empty() && history_.back().day == day) return;
    using S = HistStat;
    const Overview o = overview();
    HistoryPoint h;
    h.day = day;
    h[S::People] = static_cast<float>(alive_count());
    h[S::Adults] = static_cast<float>(o.adults);
    h[S::Children] = static_cast<float>(o.children);
    h[S::Elders] = static_cast<float>(o.elders);
    std::vector<char> living_household(founders_.households.size(), 0);
    for (const Person& p : founders_.people) {
        if (p.dead) {   // dødsårsakene fra grunnleggelsen (utflyttede teller ikke)
            switch (p.death_cause) {
                case DeathCause::Hunger: case DeathCause::Both: h[S::DiedHunger] += 1; break;
                case DeathCause::Cold: h[S::DiedCold] += 1; break;
                case DeathCause::OldAge: h[S::DiedOldAge] += 1; break;
                case DeathCause::Sickness: h[S::DiedSickness] += 1; break;
                case DeathCause::Avalanche: case DeathCause::Landslide: case DeathCause::Rockfall: case DeathCause::Fire:
                case DeathCause::Drowned: h[S::DiedAccident] += 1; break;
                default: break;
            }
            continue;
        }
        h[p.sex == Sex::Female ? S::Women : S::Men] += 1;
        if (p.household >= 0 && static_cast<size_t>(p.household) < living_household.size()) living_household[p.household] = 1;
        if (static_cast<size_t>(p.id) < sick_.size() && sick_[p.id].kind != kSickNone) h[S::Sick] += 1;
        if (static_cast<size_t>(p.id) < workplace_.size() && workplace_[p.id] >= 0) h[S::Workers] += 1;
    }
    for (char c : living_household) h[S::Households] += c;
    h[S::Homeless] = static_cast<float>(o.homeless);
    h[S::Houses] = static_cast<float>(o.houses);
    h[S::Beds] = static_cast<float>(o.beds);
    h[S::Mood] = o.mood_avg;
    h[S::Grieving] = static_cast<float>(o.grieving);
    h[S::Unhappy] = static_cast<float>(o.unhappy_households);
    // Fra grunnleggelsen: forrige punkt i samme år teller med årets tall, et nytt år legger til hele årets
    const HistoryPoint* prev = history_.empty() ? nullptr : &history_.back();
    const bool same_year = prev && static_cast<int>(prev->day) / 365 == day / 365;
    auto total = [&](S tot, S year, int now) {
        h[year] = static_cast<float>(now);
        h[tot] = (prev ? (same_year ? (*prev)[tot] - (*prev)[year] : (*prev)[tot]) : 0.f) + static_cast<float>(now);
    };
    total(S::Births, S::BirthsYear, o.births_year);
    total(S::Deaths, S::DeathsYear, o.deaths_year);
    total(S::MovedIn, S::MovedInYear, o.moved_in_year);
    total(S::MovedOut, S::MovedOutYear, o.moved_out_year);
    float food = 0;
    for (Good f : kFoodGoods) food += static_cast<float>(stock_in_stores(f));
    h[S::Food] = food;
    h[S::FoodDays] = o.food_days;
    h[S::Grain] = static_cast<float>(stock_in_stores(Good::Grain));
    h[S::Potatoes] = static_cast<float>(stock_in_stores(Good::Potato));
    h[S::Flour] = static_cast<float>(stock_in_stores(Good::Flour));
    h[S::Cheese] = static_cast<float>(stock_in_stores(Good::Cheese));
    h[S::Fish] = static_cast<float>(stock_in_stores(Good::Fish));
    h[S::Meat] = static_cast<float>(stock_in_stores(Good::Meat));
    h[S::Stockfish] = static_cast<float>(stock_in_stores(Good::Stockfish));
    h[S::FoodPerDay] = o.grain_per_day;
    h[S::Firewood] = static_cast<float>(o.firewood);
    h[S::FirewoodDays] = o.firewood_days;
    h[S::FirewoodPerDay] = o.firewood_per_day;
    h[S::Timber] = static_cast<float>(stock_in_stores(Good::Timber));
    h[S::Stone] = static_cast<float>(o.stone);
    h[S::Planks] = static_cast<float>(stock_in_stores(Good::Planks));
    h[S::Ore] = static_cast<float>(stock_in_stores(Good::Ore));
    h[S::Iron] = static_cast<float>(stock_in_stores(Good::Iron));
    h[S::Charcoal] = static_cast<float>(stock_in_stores(Good::Charcoal));
    h[S::Tar] = static_cast<float>(stock_in_stores(Good::Tar));
    h[S::Flax] = static_cast<float>(stock_in_stores(Good::Flax));
    h[S::Clothes] = static_cast<float>(stock_in_stores(Good::Clothes));
    h[S::Wool] = static_cast<float>(stock_in_stores(Good::Wool));
    h[S::Hides] = static_cast<float>(stock_in_stores(Good::Hide));
    h[S::Cows] = static_cast<float>(o.cows);
    h[S::Sheep] = static_cast<float>(o.sheep);
    h[S::Goats] = static_cast<float>(o.goats);
    h[S::Pigs] = static_cast<float>(o.pigs);
    h[S::Horses] = static_cast<float>(o.horses);
    h[S::Animals] = static_cast<float>(o.cows + o.sheep + o.goats + o.pigs + o.horses);
    h[S::Hay] = static_cast<float>(o.hay);
    h[S::HayDays] = o.hay_days;
    for (const Building& b : buildings_) h[S::Buildings] += b.state == BuildingState::Done && !b.merged;
    h[S::Worn] = static_cast<float>(o.worn);
    h[S::Explored] = o.explored_share;
    h[S::Money] = trade_credit_;
    h[S::Temperature] = temperature(0);
    h[S::Snow] = snow_cm_;
    // v0.99: laget i bygda og handelen fra grunnleggelsen
    const std::pair<S, Good> made[] = {{S::MadeGrain, Good::Grain}, {S::MadePotatoes, Good::Potato}, {S::MadeFlax, Good::Flax},
        {S::MadeHay, Good::Hay}, {S::MadeCheese, Good::Cheese}, {S::MadeFish, Good::Fish}, {S::MadeMeat, Good::Meat},
        {S::MadeTimber, Good::Timber}, {S::MadeFirewood, Good::Firewood}, {S::MadeStone, Good::Stone},
        {S::MadePlanks, Good::Planks}, {S::MadeIron, Good::Iron}, {S::MadeClothes, Good::Clothes}, {S::MadeWool, Good::Wool}};
    for (const auto& [stat, g] : made) h[stat] = static_cast<float>(this->made(g));
    for (int g = 0; g < kGoodCount; ++g) { h[S::Sold] += static_cast<float>(sold_[g]); h[S::Bought] += static_cast<float>(bought_[g]); }
    h[S::Income] = trade_income_;
    h[S::Spent] = trade_spent_;
    history_.push_back(h);
    if (history_.size() > static_cast<size_t>(p_.history_cap)) {   // lang historie: hvert annet punkt av den eldste halvdelen
        std::vector<HistoryPoint> thin;
        const size_t half = history_.size() / 2;
        for (size_t i = 0; i < history_.size(); ++i)
            if (i >= half || i % 2 == 0 || history_[i].day % 365 == 364) thin.push_back(history_[i]);   // årsslutt blir
        history_.swap(thin);
    }
}

}  // namespace sots
