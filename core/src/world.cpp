// Kontinentgenerator, trinn 1–5. Se prototype/mapgen.py for referansen.
#include "sots/world.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>

#include "sots/hydrology.hpp"
#include "sots/noise.hpp"
#include "sots/rng.hpp"
#include "world_internal.hpp"

namespace sots {

// ----------------------------------------------------------------------------
// Data
// ----------------------------------------------------------------------------
const std::vector<ShapeDef>& builtin_shapes() {
    static const std::vector<ShapeDef> s = {
        {"rett kyst", {{0, .13f}, {.3f, .16f}, {.6f, .12f}, {1, .14f}}, {{0, .07f}, {.5f, .09f}, {1, .06f}}, {}, {}},
        {"diagonal", {{0, .42f}, {.35f, .29f}, {.7f, .13f}, {1, .03f}}, {{0, .24f}, {.4f, .14f}, {.75f, .05f}, {1, .02f}}, {}, {}},
        {"stor bukt", {{0, .12f}, {.5f, .14f}, {1, .12f}}, {{0, .08f}, {1, .07f}}, {}, {{0.f, .48f, .38f, .60f, .065f}}},
        {"sørvesthalvøy", {{0, .14f}, {.5f, .20f}, {.75f, .27f}, {1, .28f}}, {{0, .10f}, {.6f, .07f}, {1, .05f}},
         {{.34f, .62f, .02f, .74f, .075f}}, {}},
        {"nordkapp", {{0, .26f}, {.45f, .14f}, {1, .15f}},
         {{0, .28f}, {.28f, .26f}, {.40f, .06f}, {.48f, .02f}, {.58f, .05f}, {.70f, .24f}, {1, .22f}}, {}, {}},
        {"smal midje", {{0, .10f}, {.28f, .15f}, {.50f, .36f}, {.72f, .15f}, {1, .10f}}, {{0, .07f}, {1, .08f}}, {}, {}},
    };
    return s;
}

const std::vector<FeatureDef>& builtin_features() {
    static const std::vector<FeatureDef> f = {
        {"skjærgård", 0.5f}, {"store innsjøer", 0.6f}, {"høyfjellsvidde", 0.5f}};
    return f;
}

std::string shape_problem(const ShapeDef& s) {
    if (s.name.empty()) return "grunnformen mangler navn";
    for (auto* line : {&s.west, &s.north}) {
        const char* side = line == &s.west ? "west" : "north";
        if (line->size() < 2) return s.name + ": " + side + " trenger minst to punkter";
        for (size_t i = 0; i < line->size(); ++i) {
            auto [a, b] = (*line)[i];
            if (a < 0 || a > 1 || b < 0 || b > 1) return s.name + ": " + side + " har punkter utenfor 0..1";
            if (i > 0 && a <= (*line)[i - 1].first) return s.name + ": " + side + " må ha stigende første tall";
        }
    }
    for (auto* caps : {&s.add, &s.cut})
        for (auto& c : *caps)
            if (!(c.r > 0)) return s.name + ": en halvøy eller bukt har radius 0 eller mindre";
    return "";
}

// ----------------------------------------------------------------------------
// Hjelpere
// ----------------------------------------------------------------------------
namespace {

// Monoton kubisk interpolasjon (PCHIP, samme endepunktregel som scipy).
class Pchip {
public:
    Pchip(std::vector<double> x, std::vector<double> y) : x_(std::move(x)), y_(std::move(y)) {
        size_t n = x_.size();
        d_.assign(n, 0.0);
        std::vector<double> hk(n - 1), mk(n - 1);
        for (size_t k = 0; k + 1 < n; ++k) {
            hk[k] = x_[k + 1] - x_[k];
            mk[k] = (y_[k + 1] - y_[k]) / hk[k];
        }
        if (n == 2) { d_[0] = d_[1] = mk[0]; return; }
        for (size_t k = 1; k + 1 < n; ++k) {
            if (mk[k - 1] * mk[k] <= 0) { d_[k] = 0; continue; }
            double w1 = 2 * hk[k] + hk[k - 1], w2 = hk[k] + 2 * hk[k - 1];
            d_[k] = (w1 + w2) / (w1 / mk[k - 1] + w2 / mk[k]);
        }
        auto edge = [](double h0, double h1, double m0, double m1) {
            double d = ((2 * h0 + h1) * m0 - h0 * m1) / (h0 + h1);
            if ((d > 0) != (m0 > 0) || m0 == 0) return 0.0;
            if ((m0 > 0) != (m1 > 0) && std::fabs(d) > 3 * std::fabs(m0)) return 3 * m0;
            return d;
        };
        d_[0] = edge(hk[0], hk[1], mk[0], mk[1]);
        d_[n - 1] = edge(hk[n - 2], hk[n - 3], mk[n - 2], mk[n - 3]);
    }
    double operator()(double t) const {
        t = std::clamp(t, x_.front(), x_.back());
        size_t k = 0;
        while (k + 2 < x_.size() && t > x_[k + 1]) ++k;
        double h = x_[k + 1] - x_[k], s = (t - x_[k]) / h;
        double h00 = (1 + 2 * s) * (1 - s) * (1 - s), h10 = s * (1 - s) * (1 - s);
        double h01 = s * s * (3 - 2 * s), h11 = s * s * (s - 1);
        return h00 * y_[k] + h10 * h * d_[k] + h01 * y_[k + 1] + h11 * h * d_[k + 1];
    }

private:
    std::vector<double> x_, y_, d_;
};

Pchip make_curve(const std::vector<std::pair<float, float>>& pts, Pcg32& rng, double jitter) {
    std::vector<double> a, b;
    for (auto& p : pts) { a.push_back(p.first); b.push_back(p.second + rng.normal(0, jitter)); }
    return Pchip(a, b);
}

float capsule_dist(float x, float y, const Capsule& c, float asp) {
    float px = x, py = y * asp, ax = c.x0, ay = c.y0 * asp, bx = c.x1, by = c.y1 * asp;
    float vx = bx - ax, vy = by - ay;
    float t = clampf(((px - ax) * vx + (py - ay) * vy) / std::max(vx * vx + vy * vy, 1e-9f), 0, 1);
    return std::hypot(px - (ax + t * vx), py - (ay + t * vy));
}

template <class F>
void for_cells(int w, int h, F&& f) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) f(x, y, static_cast<size_t>(y) * w + x);
}

bool has(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

float median(const GridF& g) { return percentile(g, 50.f); }

// Binær åpning (erosjon så dilasjon) med kors-struktur, som scipy sin standard.
GridB binary_open_cross(const GridB& m) {
    auto op = [&](const GridB& in, bool erode) {
        GridB out(in.w, in.h, 0);
        static const int dx[5] = {0, 1, -1, 0, 0}, dy[5] = {0, 0, 0, 1, -1};
        for_cells(in.w, in.h, [&](int x, int y, size_t i) {
            bool v = erode;
            for (int k = 0; k < 5; ++k) {
                int nx = x + dx[k], ny = y + dy[k];
                bool nb = in.inside(nx, ny) ? in(nx, ny) != 0 : false;
                v = erode ? (v && nb) : (v || nb);
            }
            out[i] = v ? 1 : 0;
        });
        return out;
    };
    return op(op(m, true), false);
}

struct Climate { GridF precip, maritime, t_winter, t_summer; };

// Vestavind krysser kartet kolonne for kolonne.
Climate climate(const GridF& h, const GridB& ocean) {
    int W = h.w, H = h.h;
    GridF land_h(W, H);
    for (size_t i = 0; i < h.size(); ++i) land_h[i] = ocean[i] ? 0.f : std::max(h[i], 0.f);
    GridF hs = gaussian_blur(land_h, 2.0f);
    std::vector<float> moist(H, 1.f), mari(H, 1.f), prev(H);
    GridF precip(W, H, 0.f), maritime(W, H, 0.f);
    for (int y = 0; y < H; ++y) prev[y] = hs(0, y);
    for (int x = 0; x < W; ++x)
        for (int y = 0; y < H; ++y) {
            float cur = hs(x, y);
            bool sea = ocean(x, y);
            float rise = std::max(cur - prev[y], 0.f);
            float rain = sea ? moist[y] * 0.01f : moist[y] * (0.010f + 2.5f * rise + 0.035f * cur);
            rain = std::min(rain, moist[y] * 0.18f);
            precip(x, y) = rain;
            moist[y] -= rain;
            moist[y] = sea ? std::min(1.f, moist[y] + 0.06f) : moist[y] + 0.004f * (1 - moist[y]);
            mari[y] = sea ? std::min(1.f, mari[y] + 0.08f)
                          : mari[y] * std::exp(-1.f / 90.f) * std::exp(-5.f * rise);
            maritime(x, y) = mari[y];
            prev[y] = cur;
        }
    precip = gaussian_blur(precip, 1.5f);
    GridB land(W, H);
    for (size_t i = 0; i < land.size(); ++i) land[i] = !ocean[i];
    float p99 = std::max(percentile(precip, 99.f, &land), 1e-9f);
    for (size_t i = 0; i < precip.size(); ++i) {
        float p = clampf(precip[i] / p99, 0.f, 1.2f);
        precip[i] = ocean[i] ? p : 0.15f + 0.85f * std::pow(p, 0.6f);
    }
    maritime = gaussian_blur(maritime, 2.0f);
    Climate c{precip, maritime, GridF(W, H), GridF(W, H)};
    // v0.85 vinter: havet (Golfstrømmen) varmer kysten om vinteren etter avstanden til havet, også bak kystfjellene
    // og langs nord- og østkysten; 1 °C kaldere per 100 m
    const GridF dist_sea = distance_transform(land);
    for_cells(W, H, [&](int, int y, size_t i) {
        float north = 1.f - static_cast<float>(y) / H;
        float elev_km = std::max(h[i], 0.f) * kHeightScaleM / 1000.f;
        float cont = 1.f - c.maritime[i];
        float sea_w = 0.9f * std::exp(-dist_sea[i] / 40.f);
        float cont_w = 1.f - std::max(c.maritime[i], sea_w);
        c.t_winter[i] = 4.0f - 8.0f * north - 10.0f * elev_km - 9.0f * cont_w;
        c.t_summer[i] = 17.0f - 4.0f * north - 7.0f * north * north - 6.5f * elev_km + 1.5f * cont;
    });
    return c;
}

// Øygruppe av Lofoten-typen, laget ved erosjon av en fjellrygg (se mapgen.py).
GridF lofoten_chain(Pcg32& rng, const Noise& nz, int W, int H, float ax, float ay, float ex, float ey,
                    std::vector<IslandCut>& cuts_out) {
    float asp = static_cast<float>(H) / W;
    float dx = ex - ax, dy = (ey - ay) * asp, seg = std::hypot(dx, dy);
    float ux = dx / seg, uy = dy / seg;
    GridF along(W, H), across(W, H), bend(W, H), width(W, H), field(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = static_cast<double>(x) / W, yn = static_cast<double>(y) / H;
        float px = static_cast<float>(xn + 0.012 * nz.fbm(xn * 14 + 910, yn * 14 * asp, 4));
        float py = static_cast<float>(yn * asp + 0.012 * nz.fbm(xn * 14 + 930, yn * 14 * asp + 5, 4));
        float rx = px - ax, ry = py - ay * asp;
        along[i] = rx * ux + ry * uy;
        across[i] = -rx * uy + ry * ux;
        float t = along[i] / seg;
        width[i] = 0.078f * (1.15f - 0.55f * clampf(t, 0, 1)) * (1 + 0.35f * static_cast<float>(nz.fbm(t * 4 + 7.7, 1.3, 3)));
        bend[i] = 0.020f * static_cast<float>(nz.fbm(t * 2.5 + 3.1, 9.1, 2));
        float endcap = smoothstep(1.08f, 0.92f, t) * smoothstep(-0.12f, 0.02f, t);
        field[i] = (1 - std::fabs(across[i] - bend[i]) / std::max(width[i], 1e-3f)) * endcap - (1 - endcap)
                   + 0.25f * static_cast<float>(nz.fbm(xn * 32 + 900, yn * 32 * asp, 4));
    });
    int n_cut = rng.integers(3, 7);
    std::vector<float> cuts;
    while (static_cast<int>(cuts.size()) < n_cut) {
        float tc = static_cast<float>(rng.uniform(0.10, 0.95));
        bool ok = true;
        for (float c : cuts) ok = ok && std::fabs(tc - c) > 0.08f;
        if (ok) cuts.push_back(tc);
    }
    std::sort(cuts.begin(), cuts.end());
    for (float tc : cuts) {
        float ang = static_cast<float>(rng.uniform(-0.55, 0.55));
        float wc = static_cast<float>(rng.uniform(0.006, 0.020));
        bool through = rng.uniform() < 0.7;
        float side = rng.integers(0, 2) ? 1.f : -1.f;
        float reach = through ? 0.f : static_cast<float>(rng.uniform(0.2, 0.8));
        for_cells(W, H, [&](int x, int y, size_t i) {
            double xn = static_cast<double>(x) / W, yn = static_cast<double>(y) / H;
            float da = (along[i] - tc * seg) * std::cos(ang) + (across[i] - bend[i]) * std::sin(ang);
            float wob = 1 + 0.4f * static_cast<float>(nz.fbm(xn * 20 + 1000 + tc * 50, yn * 20 * asp, 3));
            float c = std::exp(-std::pow(da / (wc * wob), 2.f));
            if (!through)
                c *= smoothstep(-reach, -reach + 0.3f, side * (across[i] - bend[i]) / std::max(width[i], 1e-3f));
            field[i] -= 2.0f * c;
        });
        cuts_out.push_back({tc, through, wc});
    }
    // Holmer og skjær langs kantene
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = static_cast<double>(x) / W, yn = static_cast<double>(y) / H;
        float f = field[i];
        if (f < 0 && f > -0.45f && nz.fbm(xn * 60 + 1100, yn * 60 * asp, 3) > 0.30 + 0.5 * (-f)) field[i] = 0.05f;
    });
    return field;
}

}  // namespace

// ----------------------------------------------------------------------------
// Generator
// ----------------------------------------------------------------------------
World generate(const GenParams& p) {
    const int W = p.width, H = p.height;
    const float asp = static_cast<float>(H) / W;
    Pcg32 rng(p.seed);
    World wd;
    wd.w = W;
    wd.h = H;
    wd.seed = p.seed;

    // Valg fra seed (samme rekkefølge som prototypen)
    const auto& shapes = p.shape_defs && !p.shape_defs->empty() ? *p.shape_defs : builtin_shapes();
    const auto& feature_defs = p.feature_defs ? *p.feature_defs : builtin_features();
    const ShapeDef* shape = &shapes[0];
    if (p.shape.empty()) {
        shape = &shapes[rng.integers(0, static_cast<int>(shapes.size()))];
    } else {
        for (auto& s : shapes) if (s.name == p.shape) shape = &s;
    }
    wd.lofoten = p.lofoten < 0 ? rng.uniform() < 0.6 : p.lofoten == 1;
    if (p.features_set) {
        wd.features = p.features;
    } else {
        for (auto& f : feature_defs) if (rng.uniform() < f.probability) wd.features.push_back(f.name);
    }
    wd.shape = shape->name;
    Noise nz(rng);

    auto XN = [&](int x) { return static_cast<double>(x) / W; };
    auto YN = [&](int y) { return static_cast<double>(y) / H; };

    // ---- 1. Høyde -----------------------------------------------------------
    GridF wx(W, H), wy(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        wx[i] = static_cast<float>(xn + 0.07 * nz.fbm(xn * 3 + 5, yn * 3 * asp, 5));
        wy[i] = static_cast<float>(yn + 0.06 * nz.fbm(xn * 3 + 50, yn * 3 * asp + 7, 5));
    });
    Pchip fx = make_curve(shape->west, rng, 0.015);
    Pchip fy = make_curve(shape->north, rng, 0.012);
    float lof_y = static_cast<float>(rng.uniform(0.20, 0.30));
    auto bump = [&](float y) { return wd.lofoten ? 0.17f * std::exp(-std::pow((y - lof_y) / 0.075f, 2.f)) : 0.f; };

    GridF cont(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        float cx = static_cast<float>(fx(clampf(wy[i], 0, 1))) + bump(wy[i])
                   + 0.035f * static_cast<float>(nz.fbm(wy[i] * 5 + 21, 0.3, 4));
        float cy = static_cast<float>(fy(clampf(wx[i], 0, 1))) + 0.030f * static_cast<float>(nz.fbm(wx[i] * 5 + 41, 0.7, 4));
        float c = std::min((wx[i] - cx) / 0.22f, (wy[i] - cy) / 0.18f);
        for (auto& a : shape->add) c = std::max(c, (a.r - capsule_dist(wx[i], wy[i], a, asp)) / 0.12f);
        for (auto& k : shape->cut) c = std::min(c, (capsule_dist(wx[i], wy[i], k, asp) - k.r) / 0.10f);
        c = std::min(c, 1.0f);
        cont[i] = c + 0.13f * static_cast<float>(nz.fbm(xn * 9 + 11, yn * 9 * asp + 3, 6, 2.0, 0.55));
    });

    GridF chain;
    if (wd.lofoten) {
        float y0 = lof_y - 0.08f;
        float x0 = static_cast<float>(fx(y0)) + bump(y0) + 0.02f;
        y0 = std::max(y0, static_cast<float>(fy(x0)) + 0.05f);
        x0 = static_cast<float>(fx(y0)) + bump(y0) + 0.02f;
        float ex = std::max(0.05f, x0 - static_cast<float>(rng.uniform(0.22, 0.30)));
        float ey = lof_y + static_cast<float>(rng.uniform(0.0, 0.05));
        chain = lofoten_chain(rng, nz, W, H, x0, y0, ex, ey, wd.island_cuts);
        for (size_t i = 0; i < cont.size(); ++i) cont[i] = std::max(cont[i], chain[i] * 0.9f);
    }

    GridF h(W, H);
    wd.spine_x = GridF(W, H);
    wd.belt = GridF(W, H);
    wd.alpine = GridF(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        float sx = std::max(static_cast<float>(fx(clampf(wy[i], 0, 1))), 0.08f) + 0.19f
                   + 0.05f * static_cast<float>(nz.fbm(3.3, yn * 2.5, 3));
        wd.spine_x[i] = sx;
        float spine = std::exp(-std::pow((wx[i] - sx) / (wx[i] < sx ? 0.08f : 0.22f), 2.f));
        float ridge = static_cast<float>(nz.ridged(xn * 6, yn * 6 * asp, 6));
        float alp = smoothstep(0.44f, 0.24f, wy[i]);
        float edge_n = static_cast<float>(nz.fbm(xn * 5 + 1270, yn * 5 * asp, 4));
        float west_belt = 1 - smoothstep(0.45f, 1.15f, (sx - wx[i]) / 0.12f + 0.30f * edge_n);
        float east_d = clampf((wx[i] - sx - 0.03f) / 0.30f + 0.12f * edge_n, 0, 1);
        float east_belt = std::pow(1 - east_d, 1.7f);
        float belt = wx[i] < sx ? west_belt : clampf(east_belt, 0, 1);
        float domes = std::pow(0.5f + 0.5f * static_cast<float>(nz.fbm(xn * 7 + 1200, yn * 7 * asp, 4, 2.0, 0.45)), 2.f);
        float roll = static_cast<float>(nz.fbm(xn * 3.5 + 1250, yn * 3.5 * asp, 3));
        float plateau = belt * (0.24f + 0.10f * domes + 0.05f * roll);
        float alpine = 0.55f * spine * (0.35f + 0.65f * ridge);
        float mountains = alp * alpine + (1 - alp) * plateau;
        float detail = static_cast<float>(nz.fbm(xn * 10 + 100, yn * 10 * asp, 5));
        float east = smoothstep(0.0f, 0.25f, wx[i] - sx);
        float v = 0.18f * cont[i] + mountains * smoothstep(-0.05f, 0.25f, cont[i]) + 0.10f * detail * (1 - 0.55f * east)
                  + 0.03f - 0.05f * smoothstep(0.55f, 1.0f, static_cast<float>(xn));
        if (wd.lofoten) v += 0.50f * smoothstep(0.0f, 0.7f, chain[i]) * (0.30f + 0.70f * ridge);
        if (cont[i] < 0) v += cont[i] * 0.6f;
        h[i] = v - 0.06f;
        wd.belt[i] = belt;
        wd.alpine[i] = alp;
    });
    {
        GridB pos(W, H);
        for (size_t i = 0; i < h.size(); ++i) pos[i] = h[i] > 0;
        float top = std::max(percentile(h, 99.9f, &pos), 1e-6f);
        for (size_t i = 0; i < h.size(); ++i) {
            float v = h[i] > 0 ? std::pow(h[i] / top, 1.35f) : h[i] * 2.0f;
            h[i] = clampf(v, -0.6f, 1.05f);
        }
    }
    if (has(wd.features, "skjærgård")) {
        float s0 = static_cast<float>(rng.uniform(0.30, 0.62));
        for_cells(W, H, [&](int x, int y, size_t i) {
            double xn = XN(x), yn = YN(y);
            float span = smoothstep(s0 - 0.04f, s0, static_cast<float>(yn)) * (1 - smoothstep(s0 + 0.28f, s0 + 0.32f, static_cast<float>(yn)));
            float off = clampf(-cont[i] / 0.35f, 0, 1);
            float islet = static_cast<float>(nz.fbm(xn * 55 + 1500, yn * 55 * asp, 4) + 0.15 * nz.fbm(xn * 120 + 1550, yn * 120 * asp, 2));
            float thr = -0.06f + 0.60f * std::pow(off, 0.8f);
            bool band = cont[i] < 0 && off < 1 && span > 0.3f;
            if (band && islet > thr) {
                h[i] = 0.012f + 0.035f * smoothstep(thr, thr + 0.35f, islet);
            } else if (cont[i] < 0) {
                float shelf = -0.03f - 0.25f * off;
                float w = span * (1 - smoothstep(0.7f, 1.0f, off));
                h[i] = std::max(h[i], h[i] * (1 - w) + shelf * w);
            }
        });
    }
    wd.height_initial = h;
    wd.playable = GridB(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        double bx = 0.87 + 0.035 * nz.fbm(yn * 4 + 61, 0.2, 4);
        double by = 0.92 + 0.03 * nz.fbm(xn * 4 + 71, 0.4, 4);
        wd.playable[i] = (xn < bx && yn < by) ? 1 : 0;
    });

    // ---- 2. Klima (første runde, styrer erosjonen) ----------------------------
    GridB ocean = ocean_mask(h);
    Climate cl = climate(h, ocean);

    // ---- 3. Erosjon: istid + elver -------------------------------------------
    for (int it = 0; it < p.erosion_iters; ++it) {
        ocean = ocean_mask(h);
        GridF F = priority_flood(h, ocean);
        FlowDir fd = d8(F, ocean);
        GridF ice_src(W, H), wat_src(W, H);
        for (size_t i = 0; i < h.size(); ++i) {
            bool land = !ocean[i];
            ice_src[i] = land ? cl.precip[i] * smoothstep(-4.f, 2.f, -(cl.t_summer[i] - 8.f) + 6.f) : 0.f;
            wat_src[i] = land ? cl.precip[i] : 0.f;
        }
        GridF A_ice = accumulate(F, fd.rec, ice_src);
        GridF glacial(W, H);
        for (size_t i = 0; i < h.size(); ++i) glacial[i] = 0.022f * std::sqrt(A_ice[i]) * std::min(fd.slope[i], 0.08f);
        glacial = gaussian_blur(glacial, 1.6f);
        GridF A_w = accumulate(F, fd.rec, wat_src);
        for (size_t i = 0; i < h.size(); ++i) {
            if (ocean[i]) continue;
            float g = glacial[i] * 1.6f;
            float fl = 0.004f * std::sqrt(A_w[i]) * std::min(fd.slope[i], 0.1f);
            float floor = g > fl ? -0.35f : 0.002f;
            h[i] = std::max(h[i] - (g + fl), std::min(h[i], floor));
        }
        if (it % 3 == 2) {
            GridF sm = box_blur(h, 3);
            for (size_t i = 0; i < h.size(); ++i)
                if (!ocean[i] && std::fabs(h[i] - sm[i]) > 0.05f) h[i] = 0.7f * h[i] + 0.3f * sm[i];
        }
    }

    // ---- 3b. Fjorder ---------------------------------------------------------
    {
        ocean = ocean_mask(h);
        GridB land(W, H), wl(W, H);
        for (size_t i = 0; i < h.size(); ++i) land[i] = !ocean[i];
        GridF F = priority_flood(h, ocean);
        FlowDir fd = d8(F, ocean);
        auto out = outlets(fd.rec);
        GridF ice_src(W, H);
        for (size_t i = 0; i < h.size(); ++i) {
            ice_src[i] = land[i] ? cl.precip[i] * smoothstep(0.15f, 0.5f, h[i]) : 0.f;
            int o = out[i];
            wl[i] = land[i] && (static_cast<float>(o % W) / W) < wd.spine_x[o];
        }
        GridF A_ice = accumulate(F, fd.rec, ice_src);
        GridF dist_coast = distance_transform(land);
        float thr = percentile(A_ice, 92.f, &wl);
        GridF carve(W, H, 0.f);
        for (size_t i = 0; i < h.size(); ++i) {
            if (!(wl[i] && A_ice[i] > thr)) continue;
            float strength = 0.35f + 0.65f * smoothstep(thr, thr * 10, A_ice[i]);
            carve[i] = 0.55f * strength * (1 - smoothstep(30.f, 80.f, dist_coast[i]));
        }
        carve = gaussian_blur(grey_dilate3(carve), 0.7f);
        for (size_t i = 0; i < h.size(); ++i) h[i] -= carve[i];
        wd.fjord_carve = carve;
    }

    // ---- 3c. Platåvann og spesialformasjoner i innlandet -------------------
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        float plat = (1 - wd.alpine[i]) * smoothstep(0.4f, 0.8f, wd.belt[i]) * (h[i] > 0.3f ? 1.f : 0.f);
        float pits = smoothstep(0.20f, 0.50f, static_cast<float>(nz.fbm(xn * 28 + 1800, yn * 28 * asp, 3)));
        h[i] -= 0.02f * pits * plat;
    });
    float sx_med = median(wd.spine_x);
    if (has(wd.features, "høyfjellsvidde")) {
        float vx = sx_med + static_cast<float>(rng.uniform(0.05, 0.10));
        float vy = static_cast<float>(rng.uniform(0.45, 0.70));
        GridB oc = ocean_mask(h);
        for_cells(W, H, [&](int x, int y, size_t i) {
            double xn = XN(x), yn = YN(y);
            float r = std::sqrt(std::pow((xn - vx) / 0.11f, 2.f) + std::pow((yn - vy) / 0.12f, 2.f))
                      + 0.25f * static_cast<float>(nz.fbm(xn * 6 + 1600, yn * 6 * asp, 3));
            float m = 1 - smoothstep(0.30f, 1.30f, r);
            float plat = 0.56f + 0.04f * static_cast<float>(nz.fbm(xn * 3 + 1650, yn * 3 * asp, 2));
            float bumps = 0.012f * static_cast<float>(nz.fbm(xn * 60 + 1700, yn * 60 * asp, 3));
            if (!oc[i]) h[i] = h[i] * (1 - m) + (plat + bumps) * m;
        });
    }
    if (has(wd.features, "store innsjøer")) {
        int n = rng.integers(1, 4);
        for (int k = 0; k < n; ++k) {
            float lo = sx_med + 0.14f;
            float cx = static_cast<float>(rng.uniform(lo, std::max(lo + 0.02f, 0.70f)));
            float cy = static_cast<float>(rng.uniform(0.32, 0.80));
            float Ll = static_cast<float>(rng.uniform(0.08, 0.15));
            float ww = static_cast<float>(rng.uniform(0.020, 0.032));
            float ang = static_cast<float>(rng.uniform(-0.5, 0.5));
            for_cells(W, H, [&](int x, int y, size_t i) {
                float dx = static_cast<float>(XN(x)) - cx, dy = (static_cast<float>(YN(y)) - cy) * asp;
                float al = dx * std::sin(ang) + dy * std::cos(ang);
                float ac = dx * std::cos(ang) - dy * std::sin(ang);
                h[i] -= 0.12f * std::exp(-std::pow(al / Ll, 2.f) - std::pow(ac / ww, 2.f));
            });
        }
    }
    wd.height = h;

    // ---- 4. Vann --------------------------------------------------------------
    wd.ocean = ocean_mask(h);
    wd.land = GridB(W, H);
    for (size_t i = 0; i < h.size(); ++i) wd.land[i] = !wd.ocean[i];
    cl = climate(h, wd.ocean);
    GridF F = priority_flood(h, wd.ocean);
    wd.lakes = GridB(W, H);
    for (size_t i = 0; i < h.size(); ++i) wd.lakes[i] = wd.land[i] && (F[i] - h[i]) > 0.004f;
    wd.lakes = binary_open_cross(wd.lakes);
    remove_small_regions(wd.lakes, 6);
    FlowDir fd = d8(F, wd.ocean);
    wd.receiver = fd.rec;
    wd.filled = F;
    GridF wsrc(W, H);
    for (size_t i = 0; i < h.size(); ++i) wsrc[i] = wd.land[i] ? cl.precip[i] : 0.f;
    wd.flow = accumulate(F, fd.rec, wsrc);
    wd.river = GridB(W, H);
    for (size_t i = 0; i < h.size(); ++i) wd.river[i] = wd.land[i] && !wd.lakes[i] && wd.flow[i] > 40.f;
    wd.slope = GridF(W, H);
    wd.depth = GridF(W, H);
    auto hz = [&](int x, int y) { return wd.ocean(x, y) ? 0.f : h(x, y); };
    for_cells(W, H, [&](int x, int y, size_t i) {
        // Sentraldifferanser, ensidig ved kanten (som numpy.gradient)
        float gx = x == 0 ? hz(1, y) - hz(0, y) : x == W - 1 ? hz(x, y) - hz(x - 1, y) : 0.5f * (hz(x + 1, y) - hz(x - 1, y));
        float gy = y == 0 ? hz(x, 1) - hz(x, 0) : y == H - 1 ? hz(x, y) - hz(x, y - 1) : 0.5f * (hz(x, y + 1) - hz(x, y - 1));
        wd.slope[i] = std::hypot(gx, gy) * kHeightScaleM / 1000.f;
        wd.depth[i] = wd.ocean[i] ? -h[i] : 0.f;
    });

    // ---- 5. Klima og sesong ---------------------------------------------------
    wd.precip = cl.precip;
    wd.maritime = cl.maritime;
    wd.t_winter = cl.t_winter;
    wd.t_summer = cl.t_summer;
    wd.grow_days = GridF(W, H);
    wd.frost_months = GridF(W, H);
    wd.snow = GridF(W, H, 0.f);
    wd.elev_m = GridF(W, H);
    for (size_t i = 0; i < h.size(); ++i) {
        float mean = 0.5f * (cl.t_winter[i] + cl.t_summer[i]);
        float amp = std::max(0.5f * (cl.t_summer[i] - cl.t_winter[i]), 0.1f);
        auto frac_above = [&](float th) { return std::acos(clampf((th - mean) / amp, -1, 1)) / 3.14159265f; };
        wd.grow_days[i] = 365.f * frac_above(5.f);
        wd.frost_months[i] = 12.f * (1 - frac_above(0.f));
        if (wd.land[i]) wd.snow[i] = (0.35f + 0.65f * cl.precip[i]) * std::pow(wd.frost_months[i] / 12.f, 1.3f);
        wd.elev_m[i] = std::max(h[i], 0.f) * kHeightScaleM;
    }
    float s99 = std::max(percentile(wd.snow, 99.f, &wd.land), 1e-6f);
    for (auto& v : wd.snow.d) v /= s99;

    // ---- 6–10. Jordsmonn, vegetasjon, geologi, fiske, regioner, startsteder ----
    detail::finish_world(wd, rng, nz, F, wd.lofoten ? &chain : nullptr, lof_y);
    place_towns(wd);   // M62: egen generator, sist
    return wd;
}

}  // namespace sots
