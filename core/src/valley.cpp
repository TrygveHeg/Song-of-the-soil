// Dalkart (M2). Se docs/designdokument.md, kapittel «Dalkartet».
#include "sots/pathfinding.hpp"
#include "sots/valley.hpp"

#include "sots/objects.hpp"

#include <algorithm>
#include <cmath>

#include "sots/hydrology.hpp"
#include "sots/noise.hpp"
#include "sots/rng.hpp"
#include "world_internal.hpp"

namespace sots {

const std::vector<std::string>& ground_names() {
    static const std::vector<std::string> n = {"sea", "lake", "river", "bedrock", "thin soil", "moraine",
                                               "clay", "river plain", "bog", "beach", "glacier"};
    return n;
}
const std::vector<std::string>& vegetation_names() {
    static const std::vector<std::string> n = {"none", "broadleaf forest", "conifer forest", "birch forest", "meadow",
                                               "heath", "bog plants", "glacier"};
    return n;
}
const std::vector<std::string>& deposit_names() {
    static const std::vector<std::string> n = {"none", "bog ore", "copper", "soapstone", "slate", "limestone"};
    return n;
}

namespace {

template <class F>
void for_tiles(int w, int h, F&& f) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) f(x, y, static_cast<size_t>(y) * w + x);
}

// Catmull-Rom-interpolasjon i et kontinentlag. (u, v) i kontinentkoordinater,
// der rute (x, y) dekker [x, x+1) og har sentrum i x + 0.5.
float sample(const GridF& g, double u, double v) {
    double fx = u - 0.5, fy = v - 0.5;
    int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
    double tx = fx - x0, ty = fy - y0;
    auto at = [&](int x, int y) {
        x = std::clamp(x, 0, g.w - 1);
        y = std::clamp(y, 0, g.h - 1);
        return static_cast<double>(g(x, y));
    };
    auto cr = [](double p0, double p1, double p2, double p3, double t) {
        return p1 + 0.5 * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
    };
    double row[4];
    for (int j = 0; j < 4; ++j)
        row[j] = cr(at(x0 - 1, y0 - 1 + j), at(x0, y0 - 1 + j), at(x0 + 1, y0 - 1 + j), at(x0 + 2, y0 - 1 + j), tx);
    return static_cast<float>(cr(row[0], row[1], row[2], row[3], ty));
}

// Bilineær interpolasjon (for lag der Catmull-Rom kan svinge over, f.eks. masker)
float sample_lin(const GridF& g, double u, double v) {
    double fx = u - 0.5, fy = v - 0.5;
    int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
    double tx = fx - x0, ty = fy - y0;
    auto at = [&](int x, int y) {
        return static_cast<double>(g(std::clamp(x, 0, g.w - 1), std::clamp(y, 0, g.h - 1)));
    };
    double a = at(x0, y0) * (1 - tx) + at(x0 + 1, y0) * tx;
    double b = at(x0, y0 + 1) * (1 - tx) + at(x0 + 1, y0 + 1) * tx;
    return static_cast<float>(a * (1 - ty) + b * ty);
}

GridF to_float(const GridB& m) {
    GridF f(m.w, m.h);
    for (size_t i = 0; i < m.size(); ++i) f[i] = m[i] ? 1.f : 0.f;
    return f;
}

uint64_t mix_seed(uint64_t s, int cx, int cy) {
    uint64_t z = s ^ (static_cast<uint64_t>(cx) * 0x9E3779B97F4A7C15ULL) ^ (static_cast<uint64_t>(cy) * 0xC2B2AE3D27D4EB4FULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

}  // namespace

// M62: landeveien gjennom dalen. Hvert stykke av en kontinentvei i de 3×3 rutene går fra der den kommer inn over
// kanten til der den går ut (midt mellom rutene, så naboene møtes), med A* over dalrutene.
static void lay_country_road(Valley& v, const World& w) {
    if (w.roads.empty()) return;
    const int N = v.w, S = 3;
    const float per = static_cast<float>(N) / S;
    auto inside = [&](int c) { return std::abs(c % w.w - v.cx) <= 1 && std::abs(c / w.w - v.cy) <= 1; };
    auto point = [&](float x, float y) {   // kontinentposisjon → dalrute
        return std::pair<int, int>{std::clamp(static_cast<int>((x - (v.cx - 1)) * per), 0, N - 1),
                                   std::clamp(static_cast<int>((y - (v.cy - 1)) * per), 0, N - 1)};
    };
    auto centre = [&](int c) { return std::pair<float, float>{c % w.w + 0.5f, c / w.w + 0.5f}; };
    struct Piece { std::pair<int, int> a, b; };
    std::vector<Piece> pieces;
    for (const TownRoute& r : w.roads) {
        const int n = static_cast<int>(r.cells.size());
        for (int i = 0; i < n; ++i) {
            if (!inside(r.cells[i]) || (i > 0 && inside(r.cells[i - 1]))) continue;
            int j = i;
            while (j + 1 < n && inside(r.cells[j + 1])) ++j;
            auto end = [&](int in, int out) {
                auto p = centre(r.cells[in]);
                if (out >= 0 && out < n) {
                    const auto q = centre(r.cells[out]);
                    p = {(p.first + q.first) * 0.5f, (p.second + q.second) * 0.5f};
                }
                return point(p.first, p.second);
            };
            const Piece pc{end(i, i - 1), end(j, j + 1)};
            bool known = pc.a == pc.b;
            for (const Piece& o : pieces) known = known || (o.a == pc.a && o.b == pc.b) || (o.a == pc.b && o.b == pc.a);
            if (!known) pieces.push_back(pc);
        }
    }
    if (pieces.empty()) return;
    GridF cost(N, N);
    for (size_t i = 0; i < cost.size(); ++i) {
        const float s = v.slope[i];
        float c = 1.f + 10.f * s + (s > 0.6f ? 30.f * (s - 0.6f) : 0.f) + (v.ground[i] == kGBog ? 1.f : 0.f);
        if (v.ocean[i]) c = kImpassable;
        else if (v.lake[i]) c = 40.f;
        else if (v.river[i]) c = 6.f + std::min(20.f, v.flow[i] * 0.2f);
        cost[i] = c;
    }
    auto dry = [&](std::pair<int, int> p) {   // nærmeste rute på land langs kanten eller innover
        for (int r = 0; r < N / 3; ++r)
            for (int y = p.second - r; y <= p.second + r; ++y)
                for (int x = p.first - r; x <= p.first + r; ++x) {
                    if (std::max(std::abs(x - p.first), std::abs(y - p.second)) != r || !cost.inside(x, y)) continue;
                    const size_t i = static_cast<size_t>(y) * N + x;
                    if (!v.ocean[i] && !v.lake[i]) return std::pair<int, int>{x, y};
                }
        return p;
    };
    Pathfinder pf(cost, 0.5f);
    GridB on(N, N, 0);
    for (const Piece& pc : pieces) {
        const auto a = dry(pc.a), b = dry(pc.b);
        pf.begin(a.first, a.second, b.first, b.second, N * N);
        int budget = N * N;
        if (pf.run(budget) != Pathfinder::Status::Found) continue;
        for (int i : pf.path()) {
            if (on[i]) continue;
            on[i] = 1;
            v.road.push_back(i);
            cost[i] = 0.5f;   // det neste stykket følger veien som alt ligger der
        }
    }
}

Valley generate_valley(const World& w, int cx, int cy, const ValleyParams& p) {
    const int N = p.tiles, S = p.size_cells;
    const double d = static_cast<double>(S) / N;          // kontinentenheter per dalrute
    const double u0 = cx + 0.5 - S * 0.5, v0 = cy + 0.5 - S * 0.5;
    const float cell_area = static_cast<float>(d * d);    // dalrutens areal i kontinentruter

    Valley v;
    v.w = v.h = N;
    v.cx = cx;
    v.cy = cy;
    v.tile_m = p.tile_m;
    v.seed = mix_seed(w.seed, cx, cy);
    v.region = 0;
    if (w.region.size()) {  // regionen til midtruta, eller nærmeste landrute i 3×3
        int best = 99;
        for (int dy = -S / 2; dy <= S / 2; ++dy)
            for (int dx = -S / 2; dx <= S / 2; ++dx) {
                int x = std::clamp(cx + dx, 0, w.w - 1), y = std::clamp(cy + dy, 0, w.h - 1);
                int dist = std::abs(dx) + std::abs(dy);
                if (w.region(x, y) != kRegOcean && dist < best) { best = dist; v.region = w.region(x, y); }
            }
    }
    Pcg32 rng(v.seed);
    Noise nz(rng);

    auto U = [&](int x) { return u0 + (x + 0.5) * d; };
    auto V = [&](int y) { return v0 + (y + 0.5) * d; };

    // Kontinentlag som trengs som flyttall
    const GridF bogf = to_float(w.bog);
    const GridF lakesf = to_float(w.lakes);

    // ---- 1. Høyde: kontinenthøyde + detaljer skalert etter lokalt relieff ------------
    GridF h(N, N), hc(N, N), cflow(N, N), knolls(N, N);
    for_tiles(N, N, [&](int x, int y, size_t i) {
        double u = U(x), vv = V(y);
        float base = sample(w.height, u, vv) * kHeightScaleM;
        float rel = clampf(sample_lin(w.slope, u, vv), 0.f, 0.8f);
        float rf = sample_lin(w.flow, u, vv);
        float damp = 1.f - 0.75f * smoothstep(40.f, 400.f, rf);  // flatere dalbunn langs store elver
        double fx = x, fy = y;
        float big = static_cast<float>(nz.fbm(fx / 300.0, fy / 300.0, 4));
        float mid = static_cast<float>(nz.fbm(fx / 60.0 + 50, fy / 60.0, 4));
        float knoll = static_cast<float>(nz.ridged(fx / 45.0 + 90, fy / 45.0, 3));  // avslepne berg (rundsva)
        float small = static_cast<float>(nz.fbm(fx / 7.0 + 200, fy / 7.0, 2));
        float amp_big = 30.f + 150.f * rel, amp_mid = 6.f + 30.f * rel, amp_knoll = 4.f + 10.f * rel;
        float detail = damp * (amp_big * big + amp_mid * mid) + amp_knoll * (knoll - 0.5f) + 0.8f * small;
        // Under havet: mindre detaljer, så kystlinjen følger kontinentet
        if (base < 0) detail *= 0.5f;
        h[i] = base + detail;
        // Innsjøer på kontinentet blir forsenkninger her, med vannflate omtrent som på kontinentet
        float lakef = sample_lin(lakesf, u, vv);
        if (lakef > 0.45f) {
            float surface = sample_lin(w.filled, u, vv) * kHeightScaleM;
            h[i] = std::min(h[i], surface - 2.f - 10.f * smoothstep(0.45f, 0.9f, lakef));
        }
        hc[i] = base;
        cflow[i] = rf;
        knolls[i] = knoll;
    });

    // ---- 1a. Utløp: der kontinentets vann renner ut av dalen (pluss havet) ------------
    // Bare disse kantrutene får drenere ut; resten av kartkanten er «tett», slik at
    // vannet følger løpet kontinentet tilsier i stedet for å renne ut nærmeste kant.
    GridB outlet(N, N, 0);
    auto border_tiles_toward = [&](int ccx, int ccy, int ndx, int ndy, int& best) {
        // Kantruter som ligger i kontinentrute (ccx, ccy) på siden som vender mot (ndx, ndy)
        float bh = 1e30f;
        best = -1;
        for (int t = 0; t < N; ++t) {
            int cand[4][2] = {{t, 0}, {t, N - 1}, {0, t}, {N - 1, t}};
            for (auto& c : cand) {
                int x = c[0], y = c[1];
                if (static_cast<int>(std::floor(U(x))) != ccx || static_cast<int>(std::floor(V(y))) != ccy) continue;
                bool side = (ndx < 0 && x == 0) || (ndx > 0 && x == N - 1) || (ndy < 0 && y == 0) || (ndy > 0 && y == N - 1);
                if (!side) continue;
                size_t i = static_cast<size_t>(y) * N + x;
                if (h[i] < bh) { bh = h[i]; best = static_cast<int>(i); }
            }
        }
    };
    for (int dy = -S / 2; dy <= S / 2; ++dy)
        for (int dx = -S / 2; dx <= S / 2; ++dx) {
            int ccx = cx + dx, ccy = cy + dy;
            if (!w.height.inside(ccx, ccy) || w.ocean(ccx, ccy)) continue;
            int r = w.receiver[static_cast<size_t>(ccy) * w.w + ccx];
            int rx = r < 0 ? ccx : r % w.w, ry = r < 0 ? ccy : r / w.w;
            bool leaves = r < 0 || std::abs(rx - cx) > S / 2 || std::abs(ry - cy) > S / 2;
            if (!leaves || r < 0) continue;
            if (w.ocean(rx, ry)) continue;  // renner i havet: havet er utløpet
            int best;
            border_tiles_toward(ccx, ccy, rx - ccx, ry - ccy, best);
            if (best >= 0) outlet[best] = 1;
        }
    auto seeds_for = [&](const GridB& oc) {
        GridB s2 = oc;
        bool any = false;
        for (size_t i = 0; i < s2.size(); ++i) { s2[i] = s2[i] || outlet[i]; any = any || s2[i]; }
        if (!any) {  // ingen utløp funnet: la hele kanten drenere
            for (int t = 0; t < N; ++t) s2(t, 0) = s2(t, N - 1) = s2(0, t) = s2(N - 1, t) = 1;
        }
        return s2;
    };

    // ---- 1b. Elveerosjon i full oppløsning: bekker graver daler og drenerer groper ----
    for (int it = 0; it < 5; ++it) {
        GridB oc = ocean_mask(h);
        GridF Fe = priority_flood_from(h, seeds_for(oc), 1e-4f);
        FlowDir fe = d8(Fe, oc);
        GridF ones(N, N, 1.f);
        GridF A = accumulate(Fe, fe.rec, ones);
        for (size_t i = 0; i < h.size(); ++i) {
            if (oc[i] || fe.rec[i] < 0) continue;
            float drop = std::max(Fe[i] - Fe[fe.rec[i]], 0.f);
            // Bare i renner (A ≥ 4) og dempet i bratte lier, ellers graver D8 rette parallelle striper
            if (A[i] < 4.f) continue;
            float e = 0.045f * std::sqrt(A[i]) * std::min(fe.slope[i], 0.6f) * (1.f - smoothstep(0.6f, 2.0f, fe.slope[i]));
            // Groper fylles delvis (sedimenter), slik at de ikke blir egne innsjøer
            float fill = std::max(Fe[i] - h[i], 0.f) * 0.3f;
            h[i] = h[i] - std::min(e, 0.8f * drop + 0.5f) + fill;
        }
    }

    {   // Myk utjevning av erosjonsrester
        GridF sm = box_blur(h, 3);
        for (size_t i = 0; i < h.size(); ++i) h[i] = 0.6f * h[i] + 0.4f * sm[i];
    }

    // ---- 2. Vann: hav, innløp fra utsiden, fylling, avrenning --------------------------
    v.ocean = ocean_mask(h);
    GridF weight(N, N);
    GridF precip(N, N);
    for_tiles(N, N, [&](int x, int y, size_t i) {
        precip[i] = sample_lin(w.precip, U(x), V(y));
        weight[i] = v.ocean[i] ? 0.f : precip[i] * cell_area;
    });
    // Elver fra kontinentruter utenfor dalen som renner inn i den
    for (int dy = -(S / 2 + 1); dy <= S / 2 + 1; ++dy)
        for (int dx = -(S / 2 + 1); dx <= S / 2 + 1; ++dx) {
            if (std::max(std::abs(dx), std::abs(dy)) != S / 2 + 1) continue;  // bare ringen utenfor
            int nx = cx + dx, ny = cy + dy;
            if (!w.height.inside(nx, ny) || w.ocean(nx, ny)) continue;
            int r = w.receiver[static_cast<size_t>(ny) * w.w + nx];
            if (r < 0) continue;
            int rx = r % w.w, ry = r / w.w;
            if (std::abs(rx - cx) > S / 2 || std::abs(ry - cy) > S / 2) continue;  // renner ikke inn
            float inflow = w.flow(nx, ny);
            // Laveste kantrute nær grensen mot naboruta
            double ncu = nx + 0.5, ncv = ny + 0.5;
            int best = -1;
            float bh = 1e30f;
            auto consider = [&](int x, int y) {
                double du = U(x) - ncu, dv = V(y) - ncv;
                if (std::max(std::fabs(du), std::fabs(dv)) > 0.75) return;  // ruta grenser mot naboen
                size_t i = static_cast<size_t>(y) * N + x;
                if (!v.ocean[i] && h[i] < bh) { bh = h[i]; best = static_cast<int>(i); }
            };
            for (int t = 0; t < N; ++t) { consider(t, 0); consider(t, N - 1); consider(0, t); consider(N - 1, t); }
            if (best >= 0) {
                weight[best] += inflow;
                v.river_entries.push_back({best % N, best / N, inflow});
            }
        }
    GridF F = priority_flood_from(h, seeds_for(v.ocean), 1e-4f);
    FlowDir fd = d8(F, v.ocean);
    v.flow = accumulate(F, fd.rec, weight);

    // Innsjøer: forsenkninger dypere enn 1,5 m og minst 150 ruter (ca. 0,15 ha)
    v.lake = GridB(N, N, 0);
    for (size_t i = 0; i < h.size(); ++i) v.lake[i] = !v.ocean[i] && F[i] - h[i] > 1.0f;
    v.lake = detail::open_cross(v.lake);
    remove_small_regions(v.lake, 150);

    // Elver og bekker: stemples som skiver med bredde etter vannføring, og graves ned
    v.river = GridB(N, N, 0);
    std::vector<std::pair<int, float>> stamps;
    for (size_t i = 0; i < h.size(); ++i)
        if (!v.ocean[i] && !v.lake[i] && v.flow[i] > 0.3f) {
            float width_m = 1.5f + 1.2f * std::sqrt(v.flow[i]);
            stamps.push_back({static_cast<int>(i), 0.5f * width_m / p.tile_m});
        }
    for (auto& [i, rad] : stamps) {
        int x0 = i % N, y0 = i / N, R = static_cast<int>(std::ceil(rad));
        float bed = F[i] - (rad > 1.f ? 1.5f : 0.5f);
        for (int yy = std::max(0, y0 - R); yy <= std::min(N - 1, y0 + R); ++yy)
            for (int xx = std::max(0, x0 - R); xx <= std::min(N - 1, x0 + R); ++xx) {
                if ((xx - x0) * (xx - x0) + (yy - y0) * (yy - y0) > rad * rad + 0.25f) continue;
                size_t j = static_cast<size_t>(yy) * N + xx;
                if (v.ocean[j] || v.lake[j]) continue;
                v.river[j] = 1;
                if (rad > 1.f) h[j] = std::min(h[j], bed);  // små bekker graves ikke ned
            }
    }
    for (size_t i = 0; i < h.size(); ++i)
        if (v.lake[i]) h[i] = F[i];  // flat vannflate
    v.height_m = h;

    // ---- 3. Helning og klima ------------------------------------------------------------
    v.slope = GridF(N, N);
    auto hz = [&](int x, int y) { return v.ocean(x, y) ? 0.f : h(x, y); };
    for_tiles(N, N, [&](int x, int y, size_t i) {
        float gx = x == 0 ? hz(1, y) - hz(0, y) : x == N - 1 ? hz(x, y) - hz(x - 1, y) : 0.5f * (hz(x + 1, y) - hz(x - 1, y));
        float gy = y == 0 ? hz(x, 1) - hz(x, 0) : y == N - 1 ? hz(x, y) - hz(x, y - 1) : 0.5f * (hz(x, y + 1) - hz(x, y - 1));
        v.slope[i] = std::hypot(gx, gy) / p.tile_m;
    });
    v.t_summer = GridF(N, N);
    v.t_winter = GridF(N, N);
    v.grow_days = GridF(N, N);
    v.snow = GridF(N, N, 0.f);
    v.precip = precip;
    for_tiles(N, N, [&](int x, int y, size_t i) {
        // Kontinenttemperaturen gjelder kontinenthøyden; korriger for lokal høydeforskjell (6,5 °C/km)
        float dz = (std::max(h[i], 0.f) - std::max(hc[i], 0.f)) / 1000.f;
        float ts = sample_lin(w.t_summer, U(x), V(y)) - 6.5f * dz;
        float tw = sample_lin(w.t_winter, U(x), V(y)) - 10.0f * dz;   // v0.85: 1 °C per 100 m om vinteren
        v.t_summer[i] = ts;
        v.t_winter[i] = tw;
        float mean = 0.5f * (ts + tw), amp = std::max(0.5f * (ts - tw), 0.1f);
        auto frac_above = [&](float th) { return std::acos(clampf((th - mean) / amp, -1, 1)) / 3.14159265f; };
        v.grow_days[i] = 365.f * frac_above(5.f);
        float frost = 12.f * (1 - frac_above(0.f));
        if (!v.ocean[i]) v.snow[i] = (0.35f + 0.65f * precip[i]) * std::pow(frost / 12.f, 1.3f);
    });

    // ---- 4. Geologi (fra kontinentet, med uregelmessige grenser) -----------------------
    v.geology = Grid<uint8_t>(N, N);
    for_tiles(N, N, [&](int x, int y, size_t i) {
        double gu = U(x) + 0.35 * nz.fbm(x / 120.0 + 300, y / 120.0, 3);
        double gv = V(y) + 0.35 * nz.fbm(x / 120.0 + 400, y / 120.0, 3);
        int gx = std::clamp(static_cast<int>(std::floor(gu)), 0, w.w - 1);
        int gy = std::clamp(static_cast<int>(std::floor(gv)), 0, w.h - 1);
        v.geology[i] = w.geology(gx, gy);
    });

    // ---- 5. Grunntype og jordsmonn --------------------------------------------------
    GridB big_water(N, N);
    for (size_t i = 0; i < h.size(); ++i) big_water[i] = v.lake[i] || (v.river[i] && v.flow[i] > 40.f);
    GridF dist_bigwater = distance_transform([&] {
        GridB m(N, N);
        for (size_t i = 0; i < m.size(); ++i) m[i] = !big_water[i];
        return m;
    }());
    GridF dist_ocean = distance_transform([&] {
        GridB m(N, N);
        for (size_t i = 0; i < m.size(); ++i) m[i] = !v.ocean[i];
        return m;
    }());
    // Helningen jevnet over 5 × 5 ruter til jord og berg: smale bekkefar (én til to ruter) gir ellers tynne, skrå
    // striper av bart berg nedover liene; store stup og bratte lier er fortsatt berg
    const GridF slope_soft = box_blur(v.slope, 5);
    v.ground = Grid<uint8_t>(N, N, kGMoraine);
    v.soil_depth = GridF(N, N, 0.f);
    v.fertility = GridF(N, N, 0.f);
    for_tiles(N, N, [&](int x, int y, size_t i) {
        if (v.ocean[i]) { v.ground[i] = kGOcean; return; }
        if (v.lake[i]) { v.ground[i] = kGLake; return; }
        if (v.river[i]) { v.ground[i] = kGRiver; return; }
        double fx = x, fy = y;
        float s = slope_soft[i];
        // Jorddybde: arv fra kontinentet, tynnere i bratt terreng og på knausene, flekkvis variasjon
        float sd_cont = sample_lin(w.soil_depth, U(x), V(y));
        float sd = clampf(0.30f + 0.6f * sd_cont - 2.0f * s - 0.9f * (knolls[i] - 0.55f)
                              + 0.45f * static_cast<float>(nz.fbm(fx / 40.0 + 500, fy / 40.0, 4))
                              - 0.45f * smoothstep(800.f, 1400.f, h[i]), 0, 1);
        v.soil_depth[i] = sd;
        uint8_t g;
        if (v.t_summer[i] < 5.5f && precip[i] > 0.5f) g = kGIce;
        else if (dist_ocean[i] < 4 && h[i] < 4.f && s < 0.15f) g = kGBeach;
        // Strandsonen: de nærmeste rutene mot havet er alltid strand (slakt) eller svaberg (bratt), ikke eng
        else if (dist_ocean[i] < 2.5f && h[i] < 12.f) g = s < 0.3f ? kGBeach : kGRock;
        else if (sd < 0.15f || s > 0.75f) g = kGRock;
        else if (dist_bigwater[i] < 8.f + 25.f * smoothstep(40.f, 1500.f, cflow[i]) &&
                 s < 0.08f && h[i] < hc[i] + 40.f)
            g = kGAlluvium;
        else {
            float bogfrac = sample_lin(bogf, U(x), V(y));
            float nb = static_cast<float>(nz.fbm(fx / 50.0 + 600, fy / 50.0, 4));
            float marine = 120.f + 90.f * static_cast<float>(nz.fbm(fx / 400.0 + 700, fy / 400.0, 2));
            if (s < 0.04f && nb > 0.22f - 0.55f * bogfrac - 0.25f * (precip[i] - 0.5f)) g = kGBog;
            else if (h[i] < marine && s < 0.10f && h[i] > 2.f) g = kGClay;
            else if (sd < 0.35f) g = kGThinSoil;
            else g = kGMoraine;
        }
        v.ground[i] = g;
        float f = 0;
        switch (g) {
            case kGAlluvium: f = 0.9f; break;
            case kGClay: f = 0.75f; break;
            case kGMoraine: f = 0.4f + 0.35f * sd; break;
            case kGThinSoil: f = 0.15f; break;
            case kGBog: f = 0.1f; break;
            case kGBeach: f = 0.05f; break;
            default: f = 0; break;
        }
        if (v.geology[i] == 4) f = std::min(1.f, f + 0.1f);  // kalkstein
        v.fertility[i] = f * smoothstep(60.f, 140.f, v.grow_days[i]) * (1 - smoothstep(0.15f, 0.35f, s));
    });

    // ---- 6. Vegetasjon og skog ---------------------------------------------------------
    v.vegetation = Grid<uint8_t>(N, N, kVNone);
    v.tree_density = GridF(N, N, 0.f);
    for_tiles(N, N, [&](int x, int y, size_t i) {
        uint8_t g = v.ground[i];
        if (g == kGOcean || g == kGLake || g == kGRiver || g == kGBeach) return;
        if (g == kGIce) { v.vegetation[i] = kVGlacier; return; }
        if (g == kGBog) { v.vegetation[i] = kVBogPlants; return; }
        double fx = x, fy = y;
        float ts = v.t_summer[i];
        float n1 = static_cast<float>(nz.fbm(fx / 30.0 + 800, fy / 30.0, 4));
        float cont_forest = sample_lin(w.forest_density, U(x), V(y));
        uint8_t veg;
        if (ts < 8.f) veg = kVHeath;
        else if (ts < 10.f) veg = kVBirch;
        else if (ts < 13.f || v.soil_depth[i] < 0.35f) veg = kVConifer;
        else veg = kVDeciduous;
        if (g == kGRock) veg = ts < 10.f ? kVHeath : kVNone;
        // Naturlige enger i lysninger på god jord
        if (veg != kVHeath && v.fertility[i] > 0.5f && n1 < -0.4f) veg = kVMeadow;
        v.vegetation[i] = veg;
        if (veg == kVDeciduous || veg == kVConifer || veg == kVBirch) {
            float dens = clampf(0.45f + 0.9f * n1 + 0.3f * v.soil_depth[i], 0, 1) * (0.45f + 0.55f * std::min(1.f, cont_forest * 1.5f));
            v.tree_density[i] = veg == kVBirch ? 0.6f * dens : dens;
            if (v.tree_density[i] < 0.08f) { v.vegetation[i] = kVMeadow; v.tree_density[i] = 0; }
        }
    });

    // ---- 7. Ressurser ---------------------------------------------------------------
    v.stone = GridF(N, N, 0.f);
    v.peat = GridF(N, N, 0.f);
    v.fish = GridF(N, N, 0.f);
    v.reindeer = GridF(N, N, 0.f);
    v.elk = GridF(N, N, 0.f);
    v.deposit = Grid<uint8_t>(N, N, kDNone);
    v.deposit_richness = GridF(N, N, 0.f);
    for_tiles(N, N, [&](int x, int y, size_t i) {
        uint8_t g = v.ground[i], geo = v.geology[i];
        if (g == kGRock || g == kGThinSoil)
            v.stone[i] = clampf((g == kGRock ? 0.8f : 0.4f) + ((geo == 0 || geo == 1) ? 0.2f : 0.f), 0, 1);
        if (g == kGBog) v.peat[i] = clampf(0.5f + 0.5f * static_cast<float>(nz.fbm(x / 25.0 + 900, y / 25.0, 3)), 0.2f, 1.f);
        if (v.ocean[i]) v.fish[i] = std::max(0.15f, sample_lin(w.fish, U(x), V(y)));   // M34: litt kystfisk i alt hav
        else if (v.lake[i]) v.fish[i] = 0.25f;  // ferskvann (åpent designspørsmål for Flatbygdene)
        else if (v.river[i] && v.flow[i] > 40.f) v.fish[i] = 0.15f + sample_lin(w.salmon, U(x), V(y));
        uint8_t veg = v.vegetation[i];
        if (veg == kVHeath || veg == kVBirch) v.reindeer[i] = sample_lin(w.reindeer, U(x), V(y));
        if (veg == kVConifer || veg == kVDeciduous || veg == kVBogPlants || veg == kVBirch)
            v.elk[i] = sample_lin(w.elk, U(x), V(y));
    });
    // Forekomster. Antallet følger forholdene i selve dalen (hvor mye myr, hvilke bergarter)
    // med et tillegg fra kontinentets malmverdier. Plasseres blant egnede ruter, med avstand.
    const int ore_to_dep[5] = {kDIron, kDCopper, kDSoapstone, kDSlate, kDLime};
    const float base_count[5] = {1.5f, 0.8f, 0.8f, 1.0f, 1.0f};  // forventet antall når forholdene er gode
    for (int k = 0; k < 5; ++k) {
        auto ok = [&](size_t i) {
            uint8_t g = v.ground[i], geo = v.geology[i];
            switch (ore_to_dep[k]) {
                case kDIron: return g == kGBog;
                case kDCopper: return (g == kGRock || g == kGThinSoil) && geo == 3;
                case kDSoapstone: return (g == kGRock || g == kGThinSoil) && (geo == 2 || geo == 3);
                case kDSlate: return v.slope[i] > 0.2f && geo == 2 && g != kGRiver && g != kGLake && g != kGOcean;
                case kDLime: return (g == kGThinSoil || g == kGMoraine || g == kGRock) && geo == 4;
            }
            return false;
        };
        std::vector<int> cand;
        for (size_t i = 0; i < v.ground.size(); ++i)
            if (ok(i)) cand.push_back(static_cast<int>(i));
        if (cand.size() < 50) continue;
        float frac = static_cast<float>(cand.size()) / (N * N);
        float cont = 0;
        if (k < static_cast<int>(w.ore.size()))
            for (int dy = -S / 2; dy <= S / 2; ++dy)
                for (int dx = -S / 2; dx <= S / 2; ++dx)
                    if (w.height.inside(cx + dx, cy + dy)) cont += w.ore[k](cx + dx, cy + dy);
        float expected = base_count[k] * std::min(1.f, frac * 10.f) + cont / (S * S) * 6.f;
        int n = std::min(4, static_cast<int>(std::floor(expected + rng.uniform())));
        int placed = 0;
        for (int tries = 0; placed < n && tries < 60; ++tries) {
            int i0 = cand[rng.integers(0, static_cast<int>(cand.size()))];
            int x = i0 % N, y = i0 / N;
            bool clash = false;
            for (auto& dp : v.deposits)
                clash = clash || (dp.x - x) * (dp.x - x) + (dp.y - y) * (dp.y - y) < 60 * 60;
            if (clash) continue;
            float rad = static_cast<float>(rng.uniform(6, 20));
            float rich = static_cast<float>(rng.uniform(0.4, 1.0));
            int R = static_cast<int>(rad);
            for (int yy = std::max(0, y - R); yy <= std::min(N - 1, y + R); ++yy)
                for (int xx = std::max(0, x - R); xx <= std::min(N - 1, x + R); ++xx) {
                    size_t j = static_cast<size_t>(yy) * N + xx;
                    float dd = std::hypot(static_cast<float>(xx - x), static_cast<float>(yy - y)) / rad;
                    if (dd > 1 || !ok(j)) continue;
                    float r = rich * (1 - dd * dd);
                    if (r > v.deposit_richness[j]) { v.deposit[j] = static_cast<uint8_t>(ore_to_dep[k]); v.deposit_richness[j] = r; }
                }
            v.deposits.push_back({static_cast<uint8_t>(ore_to_dep[k]), x, y, rad, rich});
            ++placed;
        }
    }
    // M34: havet utenfor dalen (ingen tilfeldighet): beste fiskebank og skreifelt fra kontinentets fiskeplasser,
    // med kvaliteten som faller lineært til 0 ved 80 (bank) eller 40 (skrei) kontinentruter fra feltets kant
    {
        bool sea = false;
        for (size_t i = 0; i < v.ocean.size() && !sea; ++i) sea = v.ocean[i] != 0;
        constexpr float kBankReach = 80.f, kSkreiReach = 40.f;   // båtene seiler langt etter banken
        if (sea) {
            float best_bank = 0.f;
            for (const FishFeature& f : w.fish_features) {
                const float dist = std::hypot(static_cast<float>(f.x - cx), static_cast<float>(f.y - cy));
                const bool bank = f.type == "fishing bank";
                const float q = f.quality * std::max(0.f, 1.f - std::max(0.f, dist - f.radius) / (bank ? kBankReach : kSkreiReach));
                if (bank) {
                    if (q > best_bank) { best_bank = q; v.bank_dx = f.x - cx; v.bank_dy = f.y - cy; }
                } else {
                    v.skrei_quality = std::max(v.skrei_quality, q);
                }
            }
            v.bank_quality = best_bank;
        }
    }
    // M33: omtrent halvparten av forekomstene ligger skjult (fast for dalen, ingen tilfeldighet trekkes)
    for (size_t k = 0; k < v.deposits.size(); ++k) {
        uint64_t h = v.seed ^ (0x9E3779B97F4A7C15ull * (k + 1));
        h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
        h ^= h >> 31;
        v.deposits[k].hidden = (h >> 33) & 1;
    }
    generate_objects(v);  // egen RNG: endrer ikke lagene over
    compute_hazards(v);   // M17: flom- og rasfare (uten tilfeldighet)
    lay_country_road(v, w);   // M62 (uten tilfeldighet)
    v.links = town_links(w, cx, cy);
    return v;
}

// ----------------------------------------------------------------------------
// Visning
// ----------------------------------------------------------------------------
std::vector<unsigned char> render_valley(const Valley& v) {
    const int N = v.w;
    std::vector<unsigned char> rgb(static_cast<size_t>(N) * v.h * 3);
    const float az = 315.f * 3.14159265f / 180.f, alt = 40.f * 3.14159265f / 180.f;
    static const float kGroundRgb[kGroundCount][3] = {
        {38, 70, 108}, {70, 120, 160}, {70, 125, 170}, {128, 124, 118}, {150, 146, 110}, {150, 150, 95},
        {165, 150, 105}, {165, 165, 95}, {125, 115, 78}, {205, 195, 155}, {235, 240, 245}};
    static const float kVegRgb[kVegCount][3] = {
        {0, 0, 0}, {62, 105, 50}, {36, 70, 42}, {95, 125, 70}, {150, 165, 90}, {135, 125, 95}, {120, 112, 75}, {235, 240, 245}};
    static const float kDepRgb[kDepositCount][3] = {
        {0, 0, 0}, {180, 80, 40}, {40, 160, 140}, {200, 195, 170}, {80, 95, 130}, {240, 240, 230}};
    auto hz = [&](int x, int y) { return v.ocean(x, y) ? 0.f : v.height_m(x, y); };
    for (int y = 0; y < v.h; ++y)
        for (int x = 0; x < N; ++x) {
            size_t i = static_cast<size_t>(y) * N + x;
            float c[3];
            uint8_t g = v.ground[i];
            if (g == kGOcean) {
                float dd = std::fmin(-v.height_m[i] / 200.f, 1.f);
                c[0] = 60 * (1 - dd) + 20 * dd; c[1] = 105 * (1 - dd) + 40 * dd; c[2] = 150 * (1 - dd) + 75 * dd;
            } else {
                for (int k = 0; k < 3; ++k) c[k] = kGroundRgb[g][k];
                uint8_t veg = v.vegetation[i];
                if (veg != kVNone) {
                    float t = (veg == kVDeciduous || veg == kVConifer || veg == kVBirch) ? 0.35f + 0.65f * v.tree_density[i] : 0.8f;
                    for (int k = 0; k < 3; ++k) c[k] = c[k] * (1 - t) + kVegRgb[veg][k] * t;
                }
                if (v.deposit[i] != kDNone) {
                    float t = 0.4f + 0.5f * v.deposit_richness[i];
                    for (int k = 0; k < 3; ++k) c[k] = c[k] * (1 - t) + kDepRgb[v.deposit[i]][k] * t;
                }
                if (g != kGLake && g != kGRiver) {
                    // Skyggelegging (sterk overdrivelse, siden 3 m-ruter er nesten flate)
                    int xl = std::max(0, x - 1), xr = std::min(N - 1, x + 1), yu = std::max(0, y - 1), yd = std::min(v.h - 1, y + 1);
                    float gx = (hz(xr, y) - hz(xl, y)) / (2 * v.tile_m) * 2.5f, gy = (hz(x, yd) - hz(x, yu)) / (2 * v.tile_m) * 2.5f;
                    float sl = 1.5707963f - std::atan(std::hypot(gx, gy));
                    float as = std::atan2(-gx, gy);
                    float hs = std::sin(alt) * std::sin(sl) + std::cos(alt) * std::cos(sl) * std::cos(az - as);
                    float s = 0.45f + 0.75f * std::fmax(0.f, std::fmin(1.f, hs));
                    for (float& k : c) k *= s;
                }
            }
            for (int k = 0; k < 3; ++k) rgb[i * 3 + k] = static_cast<unsigned char>(std::fmax(0.f, std::fmin(255.f, c[k])));
        }
    return rgb;
}

ValleyCheck check_valley(const Valley& v, int x, int y, const ValleyCheckParams& p) {
    ValleyCheck c;
    if (x < 0) x = v.w / 2;
    if (y < 0) y = v.h / 2;
    const int r = p.radius, rw = std::max(p.radius, p.water_radius);
    for (int yy = std::max(0, y - rw); yy <= std::min(v.h - 1, y + rw); ++yy) {
        for (int xx = std::max(0, x - rw); xx <= std::min(v.w - 1, x + rw); ++xx) {
            const int dx = xx - x, dy = yy - y, d2 = dx * dx + dy * dy;
            if (d2 > rw * rw) continue;
            const size_t i = static_cast<size_t>(yy) * v.w + xx;
            const bool wet = v.ocean.d[i] || v.lake.d[i] || v.river.d[i];
            if (wet && d2 <= p.water_radius * p.water_radius) ++c.water;
            if (wet || d2 > r * r) continue;
            ++c.land;
            const uint8_t g = v.ground.d[i];
            if (g != kGRock && g != kGBog && g != kGBeach && g != kGIce && v.fertility.d[i] >= p.farm_fert &&
                v.slope.d[i] <= p.farm_slope)
                ++c.farm;
            if (v.tree_density.d[i] >= p.forest_min) ++c.forest;
            if (v.stone.d[i] >= p.stone_min) ++c.stone;
        }
    }
    auto miss = [&](bool lack, const char* name) {
        if (!lack) return;
        if (!c.missing.empty()) c.missing += ", ";
        c.missing += name;
    };
    miss(c.farm < p.min_farm, "arable land");
    miss(c.forest < p.min_forest, "forest");
    miss(c.water < p.min_water, "water");
    miss(c.stone < p.min_stone, "stone");
    c.ok = c.missing.empty();
    return c;
}

}  // namespace sots
