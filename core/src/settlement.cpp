#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sots {

Settlement::Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, uint64_t seed,
                       const SettlementParams& p)
    : v_(std::move(v)), data_(data), p_(p), rng_(seed) {}

bool Settlement::passable(int x, int y) const { return cost_.inside(x, y) && !std::isinf(cost_(x, y)); }

int Settlement::region_at(float x, float y) const {
    int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    return regions_.inside(ix, iy) ? regions_(ix, iy) : -1;
}

bool Settlement::start(int origin_x, int origin_y) {
    const Valley& v = *v_;
    objects_ = v.objects.size() == static_cast<size_t>(v.w) * v.h ? v.objects : Grid<uint8_t>(v.w, v.h, 0);
    cost_ = build_cost(v, objects_, p_.cost);
    regions_ = label_regions(cost_);
    std::vector<int> sizes = region_sizes(regions_);
    float min_cost = kImpassable;
    for (size_t i = 0; i < cost_.size(); ++i) min_cost = std::min(min_cost, cost_[i]);
    if (std::isinf(min_cost)) return false;

    // Nærmeste egnede rute: ringer utover (Chebyshev), innenfor en ring laveste indeks
    ox_ = oy_ = -1;
    for (int r = 0; r <= p_.origin_search && ox_ < 0; ++r)
        for (int y = origin_y - r; y <= origin_y + r && ox_ < 0; ++y)
            for (int x = origin_x - r; x <= origin_x + r; ++x) {
                if (std::max(std::abs(x - origin_x), std::abs(y - origin_y)) != r) continue;
                if (!passable(x, y) || sizes[regions_(x, y)] < p_.min_region) continue;
                ox_ = x;
                oy_ = y;
                break;
            }
    if (ox_ < 0) return false;

    pf_ = std::make_unique<Pathfinder>(cost_, min_cost);
    founders_ = generate_founders(data_, p_.settler_count, 0, rng_);
    for (auto& h : founders_.households) { h.home_x = ox_; h.home_y = oy_; }
    const int home_region = regions_(ox_, oy_);
    agents_.assign(founders_.people.size(), Agent{});
    for (auto& a : agents_) {
        int px = ox_, py = oy_;
        for (int t = 0; t < 50; ++t) {
            int x = ox_ + rng_.integers(-5, 6), y = oy_ + rng_.integers(-5, 6);
            if (passable(x, y) && regions_(x, y) == home_region) { px = x; py = y; break; }
        }
        a.x = px + 0.5f;
        a.y = py + 0.5f;
        a.wait = rng_.integers(p_.idle_min, p_.idle_max);
    }
    tick_ = 0;
    return true;
}

void Settlement::command_all_go(int x, int y) { commands_.push_back({x, y}); }

void Settlement::set_idle(Agent& a) {
    a.state = AgentState::Idle;
    a.path.clear();
    a.path_i = 0;
    a.wait = rng_.integers(p_.idle_min, p_.idle_max);
}

void Settlement::update_idle(int id) {
    Agent& a = agents_[id];
    if (a.wait > 0) { --a.wait; return; }
    const Household& h = founders_.households[founders_.people[id].household];
    int region = region_at(a.x, a.y);
    for (int t = 0; t < p_.target_tries; ++t) {
        double ang = rng_.uniform() * 6.283185307179586;
        int r = rng_.integers(p_.wander_min, p_.wander_max);
        int x = h.home_x + static_cast<int>(std::lround(r * std::cos(ang)));
        int y = h.home_y + static_cast<int>(std::lround(r * std::sin(ang)));
        if (!passable(x, y) || regions_(x, y) != region) continue;
        a.tx = x;
        a.ty = y;
        a.state = AgentState::WaitingForPath;
        path_queue_.push_back(id);
        return;
    }
    a.wait = rng_.integers(p_.idle_min, p_.idle_max);
}

void Settlement::move(Agent& a) {
    float remaining = p_.speed;
    while (remaining > 0 && a.path_i < a.path.size()) {
        int ix = static_cast<int>(std::floor(a.x)), iy = static_cast<int>(std::floor(a.y));
        float c = cost_.inside(ix, iy) && !std::isinf(cost_(ix, iy)) ? cost_(ix, iy) : 1.f;
        int wp = a.path[a.path_i];
        float wx = wp % cost_.w + 0.5f, wy = wp / cost_.w + 0.5f;
        float dx = wx - a.x, dy = wy - a.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        float reach = remaining / c;
        if (reach >= dist) {
            a.x = wx;
            a.y = wy;
            remaining -= dist * c;
            ++a.path_i;
        } else {
            a.x += dx / dist * reach;
            a.y += dy / dist * reach;
            remaining = 0;
        }
    }
    if (a.path_i >= a.path.size()) set_idle(a);
}

void Settlement::process_paths() {
    int budget = p_.path_budget;
    while (budget > 0) {
        if (active_search_ < 0) {
            if (path_queue_.empty()) return;
            int id = path_queue_.front();
            path_queue_.pop_front();
            Agent& a = agents_[id];
            if (a.state != AgentState::WaitingForPath) continue;
            // Mål i et annet område (eller uframkommelig) kan ikke nås: ikke søk
            if (!passable(a.tx, a.ty) || regions_(a.tx, a.ty) != region_at(a.x, a.y)) { set_idle(a); continue; }
            pf_->begin(static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y)), a.tx, a.ty,
                       p_.max_expansions);
            active_search_ = id;
        }
        Agent& a = agents_[active_search_];
        Pathfinder::Status st = pf_->run(budget);
        if (st == Pathfinder::Status::Running) return;  // fortsetter neste tick
        if (st == Pathfinder::Status::Found && pf_->path().size() > 1) {
            a.path = pf_->path();
            a.path_i = 1;
            a.state = AgentState::Walking;
        } else {
            set_idle(a);
        }
        active_search_ = -1;
    }
}

void Settlement::step() {
    for (const Command& c : commands_) {
        active_search_ = -1;
        path_queue_.clear();
        for (size_t id = 0; id < agents_.size(); ++id) {
            Agent& a = agents_[id];
            a.path.clear();
            a.path_i = 0;
            a.tx = c.x;
            a.ty = c.y;
            a.state = AgentState::WaitingForPath;
            path_queue_.push_back(static_cast<int>(id));
        }
    }
    commands_.clear();
    for (size_t id = 0; id < agents_.size(); ++id) {
        Agent& a = agents_[id];
        if (a.state == AgentState::Idle) update_idle(static_cast<int>(id));
        else if (a.state == AgentState::Walking) move(a);
    }
    process_paths();
    ++tick_;
}

Calendar Settlement::calendar() const {
    int64_t in_year = tick_ % kTicksPerYear;
    return {static_cast<int>(in_year * 365 / kTicksPerYear), static_cast<int>(tick_ / kTicksPerYear)};
}

int Settlement::person_at(float x, float y, float radius) const {
    int best = -1;
    float best_d = radius * radius;
    for (size_t id = 0; id < agents_.size(); ++id) {
        float dx = agents_[id].x - x, dy = agents_[id].y - y, d = dx * dx + dy * dy;
        if (d <= best_d && (best < 0 || d < best_d)) { best = static_cast<int>(id); best_d = d; }
    }
    return best;
}

uint64_t Settlement::state_hash() const {
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&](const void* p, size_t n) {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; }
    };
    mix(&tick_, sizeof tick_);
    for (const Agent& a : agents_) {
        mix(&a.x, sizeof a.x);
        mix(&a.y, sizeof a.y);
        mix(&a.state, sizeof a.state);
        mix(&a.tx, sizeof a.tx);
        mix(&a.ty, sizeof a.ty);
    }
    return h;
}

}  // namespace sots
