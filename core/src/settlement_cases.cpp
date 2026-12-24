// M76: saker på tinget. Én sak i året kan reises dag case_day, når vilkårene for den finnes i bygda. Spilleren velger fram til
// tinget (ting_day); uten valg avgjør flertallet av husstandene. PC-styrte bygder får ingen saker. Tekstene ligger i
// game/data/cases.json; vilkårene og virkningene er faste slag her.
#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

const char* case_id(int kind) {
    static const char* ids[kCaseKinds] = {"", "inheritance", "grazing", "epidemic", "forest", "road", "poor", "school", "grain_loan"};
    return kind > 0 && kind < kCaseKinds ? ids[kind] : "";
}

bool Settlement::case_on(int kind, int choice) const {
    return case_effect_[kind] == choice && day_number() < case_until_[kind];
}

bool Settlement::summer_help(int id) const {
    if (!case_on(kCaseSchool, kCaseB) || season() != Season::Summer) return false;
    const int age = life_age(id);
    return age >= p_.case_child_age && age < p_.work_age_min && !founders_.people[id].dead && !sick(id);
}

// ---- Vilkårene ----

// Hjemmeboende søsken over 18 i husstanden, arvingen først
std::vector<int> Settlement::grown_at_home(int household) const {
    std::vector<int> out;
    const int head = household_head(household);
    if (head < 0 || founders_.people[head].dead) return out;
    const int partner = founders_.people[head].partner;
    for (int m : founders_.households[household].members) {
        const Person& p = founders_.people[m];
        if (p.dead || departing(m) || p.promised_to != 0 || life_age(m) < p_.case_sibling_age) continue;
        if (p.mother == head || p.father == head || (partner >= 0 && (p.mother == partner || p.father == partner))) out.push_back(m);
    }
    std::sort(out.begin(), out.end(), [&](int a, int b) {
        const Person &x = founders_.people[a], &y = founders_.people[b];
        if (heir_rule_ == kHeirEldestSon && x.sex != y.sex) return x.sex == Sex::Male;
        return x.birth_tick != y.birth_tick ? x.birth_tick < y.birth_tick : a < b;
    });
    return out;
}

int Settlement::case_sibling() const {
    if (case_kind_ != kCaseInheritance || case_a_ < 0) return -1;
    const std::vector<int> kids = grown_at_home(case_a_);
    return kids.size() < 2 ? -1 : kids[1];
}

bool Settlement::is_farm(const Building& b) const {
    const BuildingType& t = types_[b.type];
    return b.state == BuildingState::Done && t.housing > 0 && !t.seter && !t.retire_house && b.household >= 0;
}

int Settlement::house_type() const {
    for (size_t i = 0; i < types_.size(); ++i)
        if (types_[i].id == "tommerhus") return static_cast<int>(i);
    return -1;
}

int Settlement::homeless_people() const {
    int n = 0;
    for (const Household& h : founders_.households)
        if (house_of(h.id) < 0) n += living_members(h.id);
    return n;
}

// Kan saken reises nå? a og b er det den gjelder (husstanden og arvingen, tettstedet, nabobygda og kornet)
bool Settlement::case_possible(int kind, int& a, int& b) const {
    a = b = -1;
    auto any = [&](auto test) { return std::any_of(buildings_.begin(), buildings_.end(), [&](const Building& o) { return o.state == BuildingState::Done && test(o, types_[o.type]); }); };
    switch (kind) {
        case kCaseInheritance: {
            if (case_house_ >= 0 && buildings_[case_house_].state == BuildingState::Site) return false;
            const int t = house_type();
            if (t < 0 || stock_in_stores(Good::Timber) < p_.case_timber) return false;
            for (const Building& o : buildings_) {
                if (!is_farm(o)) continue;
                const std::vector<int> kids = grown_at_home(o.household);
                if (kids.size() < 2) continue;
                std::array<int, 4> at{};
                if (!steward_site(t, -1, -1, nullptr, 0, at)) return false;
                a = o.household;
                b = kids[0];
                return true;
            }
            return false;
        }
        case kCaseGrazing: {
            const bool cows = loose_cows_ > 0 || any([](const Building& o, const BuildingType& t) {
                return t.cows_capacity > 0 && !t.seter && t.animal == Animal::Cow && o.cows > 0;
            });
            const bool meadow = any([](const Building& o, const BuildingType& t) { return t.meadow && !o.opt(kOptFence); });
            return cows && meadow && static_cast<float>(goods_in_world(Good::Hay)) < hay_need_per_day() * p_.case_winter_days;
        }
        case kCaseEpidemic: {
            const int year = static_cast<int>(tick_ / kTicksPerYear);
            if (!p_.sickness || epidemic_active() || year - last_epidemic_year_ < p_.epidemic_min_years || alive_count() < p_.epidemic_min_people) return false;
            for (const auto& [place, n] : neighbours_)
                if (n.alive && n.epidemic) { a = place; return true; }
            return case_rumour_ && (trade_post_of(true) >= 0 || trade_post_of(false) >= 0);   // rykter fra havna eller tettstedet
        }
        case kCaseForest:
            return any([&](const Building& o, const BuildingType& t) { return t.radius > 0 && trees_in_reach(o) < p_.case_forest_trees; });
        case kCaseRoad: {
            const int k = trade_partner(false, true);
            if (road_out_.town >= 0 || trade_post_of(false) < 0 || k < 0 || links_[k].road || links_[k].cost > p_.road_out_steward_km) return false;
            a = links_[k].town;
            return true;
        }
        case kCasePoor:
            return homeless_people() >= p_.case_homeless && std::any_of(buildings_.begin(), buildings_.end(), [&](const Building& o) { return is_farm(o); });
        case kCaseSchool:
            if (!has_done(&BuildingType::school)) return false;
            return std::any_of(founders_.people.begin(), founders_.people.end(), [&](const Person& p) {
                return !p.dead && life_age(p.id) >= p_.case_child_age && life_age(p.id) < p_.work_age_min;
            });
        case kCaseGrainLoan:
            if (!loans_.empty() || !asks_.empty()) return false;   // en forespørsel om det samme venter alt
            for (const auto& [place, n] : neighbours_) {
                const int give = std::min(help_surplus(Good::Grain) / 2, static_cast<int>(n.hungry));
                if (n.alive && n.hungry > 0 && give >= p_.help_min) { a = place; b = give; return true; }
            }
            return false;
        default: return false;
    }
}

// ---- Stemmene: hver husstand mener det den tjener på ----

bool Settlement::case_votes_a(int h) const {
    const bool farmer = household_class(h) == HouseholdClass::Farmer;
    int children = 0, schoolkids = 0, adults = 0;
    bool frail = false, cowhand = false, haymaker = false, fieldhand = false, feller = false, kin = false;
    for (int m : founders_.households[h].members) {
        const Person& p = founders_.people[m];
        if (p.dead) continue;
        const int age = life_age(m);
        children += age < p_.work_age_min;
        schoolkids += age >= p_.case_child_age && age < p_.work_age_min;
        adults += can_work(m);
        frail = frail || age < 5 || age > p_.work_age_max || sick(m);
        kin = kin || (case_a_ >= 0 && p.came_from == case_a_);
        if (workplace_[m] >= 0) {
            const BuildingType& t = types_[buildings_[workplace_[m]].type];
            cowhand = cowhand || (t.cows_capacity > 0 && t.animal == Animal::Cow);
            haymaker = haymaker || t.meadow;
            fieldhand = fieldhand || t.field || t.meadow;
            feller = feller || t.radius > 0;
        }
    }
    switch (case_kind_) {
        case kCaseInheritance:   // gammel skikk for dem med gard; husmenn, og bønder med flere barn hjemme, vil ha hjelp fra bygda
            return h == case_a_ || (farmer && children < 2 && grown_at_home(h).size() < 2);
        case kCaseGrazing: return haymaker || (!cowhand && farmer && children == 0);        // barnefamilier og fjøsfolk vil ha osten
        case kCaseEpidemic: return frail || kin;
        case kCaseForest: return farmer && !feller;                                   // husløse og hoggere trenger tømmeret nå
        case kCaseRoad: return adults >= 2 && children <= adults;
        case kCasePoor: {
            const int house = farmer ? house_of(h) : -1;
            return house < 0 || house_beds_free(buildings_[house]) < 0;               // en full gard får ingen flere
        }
        case kCaseSchool: return !fieldhand && (schoolkids > 0 ? adults > schoolkids && food_days_now() >= p_.case_food_days : children > 0 || farmer);   // åkerfolk trenger hjelp
        case kCaseGrainLoan: return kin || food_days_now() >= 2 * p_.case_food_days || (farmer && household_mood(h) >= p_.ting_content);
        default: return false;
    }
}

std::pair<int, int> Settlement::case_votes() const {
    int a = 0, b = 0;
    if (case_kind_ != kCaseNone)
        for (const Household& h : founders_.households)
            if (living_members(h.id) > 0) ++(case_votes_a(h.id) ? a : b);
    return {a, b};
}

// ---- Avgjørelsen ----

void Settlement::command_decide_case(int choice) { commands_.push_back({CommandKind::DecideCase, choice, 0, 0}); }

void Settlement::raise_case(int kind, int a, int b) {
    case_kind_ = kind;
    case_raised_[kind] = static_cast<int>(tick_ / kTicksPerYear) + 1;
    case_choice_ = 0;
    case_a_ = a;
    case_b_ = b;
    events_.push_back({tick_, EventKind::CaseRaised, kind, a});
}

void Settlement::case_day() {
    const int day = day_of_year();
    if (day == p_.ting_day && case_kind_ != kCaseNone) decide_case();
    if (day != p_.case_day || !p_.cases || (steward_ == kStewardVillage && !debug_cases_) || alive_count() == 0 || case_kind_ != kCaseNone) return;
    case_rumour_ = case_rng_.uniform() < p_.case_rumour;   // trekkes alltid, så rekken ikke avhenger av bygda
    const double pick = case_rng_.uniform();
    struct Option { int kind, a, b; };
    std::vector<Option> can;
    for (int k = 1; k < kCaseKinds; ++k) {
        Option o{k, -1, -1};
        const bool rested = case_raised_[k] == 0 || static_cast<int>(tick_ / kTicksPerYear) + 1 - case_raised_[k] > p_.case_rest_years;
        if (rested && case_possible(k, o.a, o.b)) can.push_back(o);
    }
    if (can.empty()) return;
    const Option o = can[std::min(can.size() - 1, static_cast<size_t>(pick * static_cast<double>(can.size())))];
    raise_case(o.kind, o.a, o.b);
}

void Settlement::decide_case() {
    const auto [a, b] = case_votes();
    const int majority = a > b ? kCaseA : kCaseB, kind = case_kind_;
    const int choice = case_choice_ != 0 ? case_choice_ : majority;
    case_losers_.clear();
    bonds_case();
    if (choice != majority && a != b) {   // spilleren gikk mot flertallet
        for (const Household& h : founders_.households)
            if (living_members(h.id) > 0 && case_votes_a(h.id) == (majority == kCaseA)) case_losers_.push_back(h.id);
        case_losers_until_ = day_number() + p_.case_mood_days;
    }
    case_effect_[kind] = choice;
    case_until_[kind] = day_number() + (kind == kCaseEpidemic ? p_.case_closed_days : kind == kCasePoor ? 365 - p_.ting_day : 365);
    if (kind == kCaseInheritance) {
        if (choice == kCaseA) case_farm_to_heir();
        else case_house_for_sibling();
    } else if (kind == kCaseRoad && choice == kCaseA) {
        int homes = 0;
        for (const Household& h : founders_.households) homes += living_members(h.id) > 0;
        case_road_days_ = p_.case_road_work * homes;
        case_road_town_ = case_a_;
    } else if (kind == kCaseGrainLoan && choice == kCaseA) {
        GrainLoan l;
        l.place = case_a_;
        l.amount = case_b_;
        l.due = day_number() + 365 - p_.ting_day + p_.case_loan_due;   // neste høst
        loans_.push_back(l);
    } else if (kind == kCasePoor && choice == kCaseA) {
        house_homeless();
    }
    events_.push_back({tick_, EventKind::CaseDecided, kind, choice});
    case_kind_ = kCaseNone;
    case_choice_ = 0;
    case_a_ = case_b_ = -1;
}

// Uenighet på tinget: kjente fra husstander som mente hver sitt, blir litt dårligere likt
void Settlement::bonds_case() {
    std::vector<uint8_t> for_a(founders_.households.size(), 0);
    for (const Household& h : founders_.households) for_a[h.id] = living_members(h.id) > 0 && case_votes_a(h.id);
    std::vector<std::pair<int, int>> split;
    for (const Person& p : founders_.people)
        if (!p.dead)
            for (const Bond& k : p.bonds)
                if (k.other > p.id && !founders_.people[k.other].dead && for_a[p.household] != for_a[founders_.people[k.other].household])
                    split.push_back({p.id, k.other});
    for (auto [a, b] : split) bond_add(a, b, p_.bond_case, kBondCase);
}

int Settlement::case_mood(int household) const {
    int m = 0;
    if (day_number() < case_losers_until_ && std::binary_search(case_losers_.begin(), case_losers_.end(), household)) m += p_.mood_case_lost;
    if (case_on(kCasePoor, kCaseA) && household_class(household) == HouseholdClass::Farmer) m += p_.mood_case_poor;
    return m;
}

// ---- Arvestriden ----

void Settlement::case_farm_to_heir() {
    if (case_a_ < 0) return;
    const std::vector<int> kids = grown_at_home(case_a_);
    if (kids.size() < 2) return;
    for (size_t i = 0; i < buildings_.size(); ++i)
        if (is_farm(buildings_[i]) && buildings_[i].household == case_a_) {
            hand_over_farm(static_cast<int>(i), kids[0]);   // gir naget (bonds_heir)
            return;
        }
}

void Settlement::case_house_for_sibling() {
    if (case_a_ < 0) return;
    const std::vector<int> kids = grown_at_home(case_a_);
    const int t = house_type();
    std::array<int, 4> at{};
    if (kids.size() < 2 || t < 0 || !steward_site(t, -1, -1, nullptr, 0, at)) return;
    const size_t before = buildings_.size();
    if (!place_building(t, at[0], at[1], at[2], at[3]) || buildings_.size() == before) return;
    Building& b = buildings_.back();
    const int n = take_from_stores(Good::Timber, std::min(p_.case_timber, cost_timber(b)));
    consumed_[gi(Good::Timber)] -= n;   // ikke brukt opp: det ligger på tomta
    b.timber_delivered += n;
    case_house_ = b.id;
    case_sibling_ = kids[1];
}

// Huset bygda ga tømmer til, er ferdig: det er søskenets, med ektefelle og barn
void Settlement::case_house_done(Building& b) {
    if (b.id != case_house_) return;
    const int who = case_sibling_;
    case_house_ = case_sibling_ = -1;
    if (who < 0 || b.household >= 0 || founders_.people[who].dead || departing(who)) return;
    const int old = founders_.people[who].household;
    if (household_head(old) == who)   // har alt fått egen gard
        for (const Building& o : buildings_) if (is_farm(o) && o.household == old) return;
    const int nh = new_household(founders_.households[old].home_x, founders_.households[old].home_y);
    b.household = nh;
    set_home(nh, b);
    for (int m : family_of(who)) move_to_household(m, nh);
}

// Hun selv, ektefellen og barna deres som bor i samme husstand
std::vector<int> Settlement::family_of(int id) const {
    const int h = founders_.people[id].household, partner = founders_.people[id].partner;
    std::vector<int> out{id};
    auto add = [&](int m) {
        if (m >= 0 && !founders_.people[m].dead && founders_.people[m].household == h && std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
    };
    add(partner);
    for (int c : founders_.people[id].children) add(c);
    if (partner >= 0)
        for (int c : founders_.people[partner].children) add(c);
    return out;
}

}  // namespace sots
