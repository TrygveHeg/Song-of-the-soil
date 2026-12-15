// Naturfarer (M17): flomfare og rasfare per dalrute, regnet ut fra dalens lag uten tilfeldighet.
// Flom: lave ruter nær elv og innsjø – faren faller med høyden over vannet (store elver stiger mer).
// Ras: utløsningsruter (bratt, snørikt, lite skog) og løpet ned langs bratteste fall til skredet stopper.
// M36: stormflo (lav mark ved havet), jordskred (bratte løsmasser) og steinskred (bratt berg), på samme vis.
#include <algorithm>
#include <cmath>
#include <deque>

#include "sots/valley.hpp"

namespace sots {

void compute_hazards(Valley& v, const HazardParams& p) {
    const int W = v.w, H = v.h;
    const size_t N = static_cast<size_t>(W) * H;
    v.flood_risk = GridF(W, H, 0.f);
    v.avalanche_risk = GridF(W, H, 0.f);
    v.surge_risk = GridF(W, H, 0.f);   // M36
    v.slide_risk = GridF(W, H, 0.f);
    v.rock_risk = GridF(W, H, 0.f);
    if (N == 0 || v.height_m.size() != N) return;
    auto water = [&](size_t i) { return v.lake[i] || v.river[i] || v.ocean[i]; };

    // ---- Flom: bredde-først fra elver og innsjøer (ikke hav), høyst flood_reach ruter ut ----
    {
        std::vector<int> dist(N, -1);
        std::vector<float> level(N, 0.f), rise(N, 0.f);
        std::vector<int> reach(N, 0);
        std::deque<int> q;
        for (size_t i = 0; i < N; ++i) {
            const bool river = v.river[i] && !v.lake[i] && v.flow.size() == N && v.flow[i] >= p.flood_min_flow;
            if (!v.lake[i] && !river) continue;
            dist[i] = 0;
            level[i] = v.height_m[i];
            reach[i] = v.lake[i] ? p.flood_lake_reach : p.flood_reach;
            rise[i] = v.lake[i] ? p.flood_lake_rise
                                : p.flood_rise_min + (p.flood_rise_max - p.flood_rise_min) *
                                                         std::min(1.f, v.flow[i] / p.flood_flow_ref);
            q.push_back(static_cast<int>(i));
        }
        while (!q.empty()) {
            const int i = q.front();
            q.pop_front();
            if (dist[i] >= reach[i]) continue;
            const int x = i % W, y = i / W;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                    const int j = ny * W + nx;
                    if (dist[j] >= 0 || water(j)) continue;
                    dist[j] = dist[i] + 1;
                    level[j] = level[i];
                    rise[j] = rise[i];
                    reach[j] = reach[i];
                    q.push_back(j);
                }
        }
        for (size_t i = 0; i < N; ++i) {
            if (dist[i] <= 0) continue;
            const float dh = v.height_m[i] - level[i];
            const float t = static_cast<float>(dist[i]) / static_cast<float>(reach[i] + 1);
            v.flood_risk[i] = std::clamp(1.f - dh / rise[i], 0.f, 1.f) * (1.f - t * t);
        }
    }

    // ---- Ras: fra hver utløsningsrute langs bratteste fall; faren samler seg i løpene ----
    if (v.slope.size() == N && v.snow.size() == N) {
        std::vector<float> load(N, 0.f);
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                const size_t i = static_cast<size_t>(y) * W + x;
                if (water(i) || v.slope[i] < p.release_slope || v.slope[i] > p.release_max_slope || v.snow[i] < p.release_snow) continue;
                if (v.tree_density.size() == N && v.tree_density[i] > p.release_max_trees) continue;
                const float strength = std::min(1.f, v.snow[i] / p.full_snow);
                int cx = x, cy = y, flat = 0;
                for (int step = 0; step < p.max_run; ++step) {
                    const size_t c = static_cast<size_t>(cy) * W + cx;
                    load[c] += strength;
                    int bx = -1, by = -1;
                    float bh = v.height_m[c];
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int nx = cx + dx, ny = cy + dy;
                            if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                            const float hh = v.height_m[static_cast<size_t>(ny) * W + nx];
                            if (hh < bh) { bh = hh; bx = nx; by = ny; }
                        }
                    if (bx < 0 || water(static_cast<size_t>(by) * W + bx)) break;
                    cx = bx;
                    cy = by;
                    if (v.slope[static_cast<size_t>(cy) * W + cx] < p.runout_slope && ++flat > p.runout_tiles) break;
                }
            }
        for (size_t i = 0; i < N; ++i)
            if (load[i] > 0.f) v.avalanche_risk[i] = 1.f - std::exp(-p.load_scale * load[i]);
        // Skredet er bredere enn én rute: naboene får en del av faren
        const GridF core = v.avalanche_risk;
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                float m = 0.f;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) m = std::max(m, core(x + dx, y + dy));
                const size_t i = static_cast<size_t>(y) * W + x;
                if (!water(i)) v.avalanche_risk[i] = std::max(core[i], p.spread * m);
            }
    }

    // ---- M36: stormflo – bredde-først fra havet, lav mark nær sjøen ----
    {
        std::vector<int> dist(N, -1);
        std::vector<float> level(N, 0.f);
        std::deque<int> q;
        for (size_t i = 0; i < N; ++i)
            if (v.ocean[i]) { dist[i] = 0; level[i] = v.height_m[i]; q.push_back(static_cast<int>(i)); }
        while (!q.empty()) {
            const int i = q.front();
            q.pop_front();
            if (dist[i] >= p.surge_reach) continue;
            const int x = i % W, y = i / W;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                    const int j = ny * W + nx;
                    if (dist[j] >= 0 || v.ocean[j]) continue;
                    dist[j] = dist[i] + 1;
                    level[j] = level[i];
                    q.push_back(j);
                }
        }
        for (size_t i = 0; i < N; ++i) {
            if (dist[i] <= 0 || v.lake[i]) continue;
            const float dh = v.height_m[i] - level[i];
            const float t = static_cast<float>(dist[i]) / static_cast<float>(p.surge_reach + 1);
            v.surge_risk[i] = std::clamp(1.f - dh / p.surge_rise, 0.f, 1.f) * (1.f - t * t);
        }
    }

    // ---- M36: jordskred og steinskred – fra løsneområdene langs bratteste fall (som snøskred) ----
    if (v.slope.size() == N && v.ground.size() == N) {
        auto run = [&](std::vector<float>& load, int x, int y, float strength, int max_steps, bool fading) {
            int cx = x, cy = y, flat = 0;
            for (int step = 0; step < max_steps; ++step) {
                const size_t c = static_cast<size_t>(cy) * W + cx;
                load[c] += fading ? strength * (1.f - static_cast<float>(step) / max_steps) : strength;
                int bx = -1, by = -1;
                float bh = v.height_m[c];
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = cx + dx, ny = cy + dy;
                        if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                        const float hh = v.height_m[static_cast<size_t>(ny) * W + nx];
                        if (hh < bh) { bh = hh; bx = nx; by = ny; }
                    }
                if (bx < 0 || water(static_cast<size_t>(by) * W + bx)) break;
                cx = bx;
                cy = by;
                if (v.slope[static_cast<size_t>(cy) * W + cx] < p.runout_slope && ++flat > p.runout_tiles / 2) break;
            }
        };
        std::vector<float> slide(N, 0.f), rock(N, 0.f);
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                const size_t i = static_cast<size_t>(y) * W + x;
                if (water(i)) continue;
                const uint8_t g = v.ground[i];
                const bool loose = g == kGMoraine || g == kGClay || g == kGThinSoil;
                const float trees = v.tree_density.size() == N ? v.tree_density[i] : 0.f;
                if (loose && v.slope[i] >= p.slide_slope && v.slope[i] <= p.slide_max_slope && trees <= p.slide_max_trees)
                    run(slide, x, y, 1.f - trees / std::max(1e-3f, p.slide_max_trees) * 0.5f, p.slide_run, false);
                if (g == kGRock && v.slope[i] >= p.rock_slope) run(rock, x, y, 1.f, p.rock_run, true);
            }
        auto finish = [&](const std::vector<float>& load, float scale, GridF& out) {
            for (size_t i = 0; i < N; ++i)
                if (load[i] > 0.f) out[i] = 1.f - std::exp(-scale * load[i]);
            const GridF core = out;
            for (int y = 1; y < H - 1; ++y)
                for (int x = 1; x < W - 1; ++x) {
                    float m = 0.f;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) m = std::max(m, core(x + dx, y + dy));
                    const size_t i = static_cast<size_t>(y) * W + x;
                    if (!water(i)) out[i] = std::max(core[i], p.spread * m);
                }
        };
        finish(slide, p.slide_load_scale, v.slide_risk);
        finish(rock, p.rock_load_scale, v.rock_risk);
    }
}

}  // namespace sots
