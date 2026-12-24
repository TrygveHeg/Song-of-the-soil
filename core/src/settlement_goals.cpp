// M46: frivillige mål. De endrer ingenting i simuleringen; goals_day merker dem som nådd (hendelse 49).
#include "sots/settlement.hpp"

#include <algorithm>
#include <functional>

namespace sots {

GoalKind goal_kind_from(const std::string& s) {
    static const char* names[] = {"winters", "alive", "built", "generation", "trade_relation", "daughters",
                                  "winter_stock", "fine_house", "survived"};
    for (int i = 0; i < static_cast<int>(GoalKind::Count); ++i)
        if (s == names[i]) return static_cast<GoalKind>(i);
    return GoalKind::Count;
}

void Settlement::set_goals(std::vector<Goal> g) {
    for (Goal& n : g)
        for (const Goal& o : goals_)
            if (o.id == n.id) n.done = o.done;
    goals_ = std::move(g);
}

int Settlement::generation_max() const {
    const auto& ppl = founders_.people;
    std::vector<int> gen(ppl.size(), 0);
    // Foreldre har alltid lavere id enn barna (fødsler legges til bak), så én gang fremover holder.
    for (size_t i = 0; i < ppl.size(); ++i) {
        int g = 0;
        for (int par : {ppl[i].mother, ppl[i].father})
            if (par >= 0 && par < static_cast<int>(i)) g = std::max(g, gen[par]);
        gen[i] = g + 1;
    }
    int best = 0;
    for (size_t i = 0; i < ppl.size(); ++i)
        if (!ppl[i].dead) best = std::max(best, gen[i]);
    return best;
}

int Settlement::goal_value(const Goal& g) const {
    switch (g.kind) {
        case GoalKind::Winters: return chapter_years();   // M77: fra spilleren tok over
        case GoalKind::Alive: return alive_count();
        case GoalKind::Built:
            for (const Building& b : buildings_)
                if (b.type == g.type && b.state == BuildingState::Done) return 1;
            return 0;
        case GoalKind::Generation: return generation_max();
        case GoalKind::TradeRelation: return static_cast<int>(trade_relation_);
        case GoalKind::Daughters: return daughters_sent_;
        case GoalKind::WinterStock: return std::max(0, winter_days_);
        case GoalKind::FineHouse:
            for (const Building& b : buildings_)
                if (b.state == BuildingState::Done && b.type >= 0 && types_[b.type].fine && has_windows(b) && b.stove) return 1;
            return 0;
        case GoalKind::Survived:   // M59: dager siden katastrofen (0 før den kom)
            return disaster_struck_ < 0 || alive_count() == 0 ? 0
                 : static_cast<int>((tick_ - disaster_struck_) / static_cast<int64_t>(ticks_per_day()));
        default: return 0;
    }
}

bool Settlement::goal_met(const Goal& g) const {
    const int target = (g.kind == GoalKind::Built || g.kind == GoalKind::FineHouse) ? 1 : g.target;
    return goal_value(g) >= std::max(1, target);
}

float Settlement::goal_progress(const Goal& g) const {
    if (g.done >= 0) return 1.f;
    const int target = (g.kind == GoalKind::Built || g.kind == GoalKind::FineHouse) ? 1 : std::max(1, g.target);
    return std::clamp(static_cast<float>(goal_value(g)) / target, 0.f, 1.f);
}

void Settlement::goals_day() {
    if (goals_.empty()) return;
    if (day_of_year() == p_.goal_winter_day) {
        bool want = false;
        for (const Goal& g : goals_) want |= g.kind == GoalKind::WinterStock && g.done < 0;
        if (want) {
            const Overview o = overview();
            // -1 = ingenting brukes: rekker så lenge det skal
            const float food = o.food_days < 0 ? 1e6f : o.food_days, wood = o.firewood_days < 0 ? 1e6f : o.firewood_days;
            winter_days_ = static_cast<int>(std::min(food, wood));
        }
    }
    for (size_t i = 0; i < goals_.size(); ++i) {
        Goal& g = goals_[i];
        if (g.done >= 0 || g.kind == GoalKind::Count) continue;
        if (!goal_met(g)) continue;
        g.done = tick_;
        events_.push_back({tick_, EventKind::GoalReached, static_cast<int>(i), 0});
    }
    winter_days_ = -1;
}

}  // namespace sots
