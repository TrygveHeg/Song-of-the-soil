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

}  // namespace sots
