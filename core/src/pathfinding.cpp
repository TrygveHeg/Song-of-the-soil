#include "sots/pathfinding.hpp"

#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/valley.hpp"

namespace sots {

float tile_cost(const Valley& v, const Grid<uint8_t>& objects, size_t i, const CostParams& p) {
    uint8_t g = v.ground[i];
    if (v.ocean[i] || v.lake[i] || g == kGOcean || g == kGLake) return kImpassable;
    if (object_kind(objects[i]) == kOBoulder) return kImpassable;
    float s = v.slope[i];
    if (s > p.slope_max) return kImpassable;
    float c;
    if (v.river[i] || g == kGRiver) {
        if (v.flow[i] > p.wade_max_flow) return kImpassable;
        c = p.wade;
    } else {
        switch (g) {
            case kGBog: c = p.bog; break;
            case kGBeach: c = p.beach; break;
            case kGIce: c = p.glacier; break;
            default: c = p.base; break;
        }
        uint8_t veg = v.vegetation[i];
        if (veg == kVMeadow || veg == kVHeath) c = std::max(c, p.meadow_heath);
    }
    c += p.slope_factor * s + p.forest_per_density * v.tree_density[i];
    if (is_tree(objects[i])) c += p.tree;
    return c;
}

GridF build_cost(const Valley& v, const Grid<uint8_t>& objects, const CostParams& p) {
    GridF c(v.w, v.h);
    for (size_t i = 0; i < c.size(); ++i) c[i] = tile_cost(v, objects, i, p);
    return c;
}

GridI label_regions(const GridF& cost) {
    GridI r(cost.w, cost.h, -1);
    std::vector<int> stack;
    int next = 0;
    for (size_t s = 0; s < cost.size(); ++s) {
        if (r[s] != -1 || std::isinf(cost[s])) continue;
        r[s] = next;
        stack.push_back(static_cast<int>(s));
        while (!stack.empty()) {
            int i = stack.back();
            stack.pop_back();
            int x = i % cost.w, y = i / cost.w;
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = x + dx[k], ny = y + dy[k];
                if (!cost.inside(nx, ny)) continue;
                size_t j = static_cast<size_t>(ny) * cost.w + nx;
                if (r[j] != -1 || std::isinf(cost[j])) continue;
                r[j] = next;
                stack.push_back(static_cast<int>(j));
            }
        }
        ++next;
    }
    return r;
}

std::vector<int> region_sizes(const GridI& regions) {
    std::vector<int> n;
    for (size_t i = 0; i < regions.size(); ++i) {
        int k = regions[i];
        if (k < 0) continue;
        if (static_cast<size_t>(k) >= n.size()) n.resize(k + 1, 0);
        ++n[k];
    }
    return n;
}


// ---- A* ---------------------------------------------------------------------------
namespace {
// Min-haug på (f, indeks)
struct NodeGreater {
    template <class N>
    bool operator()(const N& a, const N& b) const { return a.f != b.f ? a.f > b.f : a.i > b.i; }
};
}  // namespace

Pathfinder::Pathfinder(const GridF& cost, float min_cost)
    : cost_(cost), hmin_(min_cost), g_(cost.size(), 0.f), parent_(cost.size(), -1),
      seen_(cost.size(), 0), closed_(cost.size(), 0) {}

float Pathfinder::heuristic(int i) const {
    int dx = std::abs(i % cost_.w - tx_), dy = std::abs(i / cost_.w - ty_);
    int lo = std::min(dx, dy), hi = std::max(dx, dy);
    return hmin_ * ((hi - lo) + 1.41421356f * lo);
}

void Pathfinder::begin(int sx, int sy, int tx, int ty, int max_expansions) {
    if (++gen_ == 0) {  // stempelet har gått rundt: nullstill
        std::fill(seen_.begin(), seen_.end(), 0);
        std::fill(closed_.begin(), closed_.end(), 0);
        gen_ = 1;
    }
    heap_.clear();
    path_.clear();
    path_cost_ = 0;
    expanded_ = 0;
    max_expansions_ = max_expansions;
    tx_ = tx;
    ty_ = ty;
    if (!cost_.inside(sx, sy) || !cost_.inside(tx, ty) || std::isinf(cost_(sx, sy)) || std::isinf(cost_(tx, ty))) {
        status_ = Status::NotFound;
        return;
    }
    start_ = sy * cost_.w + sx;
    goal_ = ty * cost_.w + tx;
    g_[start_] = 0;
    parent_[start_] = -1;
    seen_[start_] = gen_;
    heap_.push_back({heuristic(start_), 0.f, start_});
    status_ = Status::Running;
}

void Pathfinder::finish_path() {
    for (int i = goal_; i != -1; i = parent_[i]) path_.push_back(i);
    std::reverse(path_.begin(), path_.end());
    path_cost_ = g_[goal_];
    status_ = Status::Found;
}

Pathfinder::Status Pathfinder::run(int& budget) {
    const int W = cost_.w;
    while (status_ == Status::Running && budget > 0) {
        if (heap_.empty()) { status_ = Status::NotFound; break; }
        std::pop_heap(heap_.begin(), heap_.end(), NodeGreater{});
        Node n = heap_.back();
        heap_.pop_back();
        if (closed_[n.i] == gen_ || n.g != g_[n.i]) continue;  // utdatert oppføring
        if (n.i == goal_) { finish_path(); break; }
        closed_[n.i] = gen_;
        --budget;
        if (++expanded_ > max_expansions_) { status_ = Status::NotFound; break; }
        int x = n.i % W, y = n.i / W;
        for (const Nb& nb : kNeighbours) {
            int nx = x + nb.dx, ny = y + nb.dy;
            if (!cost_.inside(nx, ny)) continue;
            int j = ny * W + nx;
            if (std::isinf(cost_[j]) || closed_[j] == gen_) continue;
            bool diag = nb.dx != 0 && nb.dy != 0;
            if (diag && (std::isinf(cost_(x + nb.dx, y)) || std::isinf(cost_(x, y + nb.dy)))) continue;
            float g = n.g + (diag ? 1.41421356f : 1.f) * (cost_[n.i] + cost_[j]) * 0.5f;
            if (seen_[j] == gen_ && g >= g_[j]) continue;
            seen_[j] = gen_;
            g_[j] = g;
            parent_[j] = n.i;
            heap_.push_back({g + heuristic(j), g, j});
            std::push_heap(heap_.begin(), heap_.end(), NodeGreater{});
        }
    }
    return status_;
}

}  // namespace sots
