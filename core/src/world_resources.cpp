// Kontinentgenerator, trinn 6–10. Referanse: prototype/mapgen.py (trinn 6–10 og make_fish).
#include <algorithm>
#include <cmath>

#include "sots/hydrology.hpp"
#include "world_internal.hpp"

namespace sots {

const std::vector<std::string>& biome_names() {
    static const std::vector<std::string> n = {"sea", "lake", "glacier", "bare mountain", "mountain birch", "conifer forest",
                                               "broadleaf/mixed forest", "bog", "meadow/farmland", "bare rock", "beach"};
    return n;
}
const std::vector<std::string>& region_names() {
    static const std::vector<std::string> n = {"sea", "Fjordland", "Lowlands", "North Coast", "neighbouring land"};
    return n;
}
const std::vector<std::string>& rock_names() {
    static const std::vector<std::string> n = {"gneiss", "granite", "slate", "greenstone", "limestone", "sandstone"};
    return n;
}
const std::vector<std::string>& ore_names() {
    static const std::vector<std::string> n = {"iron (bog ore)", "copper", "soapstone", "slate (roofing)", "lime"};
    return n;
}

namespace detail {

GridB dilate_cross(const GridB& m, int iterations) {
    GridB cur = m;
    for (int it = 0; it < iterations; ++it) {
        GridB out = cur;
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x) {
                if (cur(x, y)) continue;
                if ((x > 0 && cur(x - 1, y)) || (x + 1 < m.w && cur(x + 1, y)) || (y > 0 && cur(x, y - 1)) ||
                    (y + 1 < m.h && cur(x, y + 1)))
                    out(x, y) = 1;
            }
        cur = std::move(out);
    }
    return cur;
}

GridB erode_cross(const GridB& m, int iterations) {
    GridB cur = m;
    for (int it = 0; it < iterations; ++it) {
        GridB out = cur;
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x) {
                if (!cur(x, y)) continue;
                bool keep = x > 0 && cur(x - 1, y) && x + 1 < m.w && cur(x + 1, y) && y > 0 && cur(x, y - 1) &&
                            y + 1 < m.h && cur(x, y + 1);
                if (!keep) out(x, y) = 0;
            }
        cur = std::move(out);
    }
    return cur;
}

GridB open_cross(const GridB& m) { return dilate_cross(erode_cross(m, 1), 1); }

namespace {

template <class F>
void for_cells(int w, int h, F&& f) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) f(x, y, static_cast<size_t>(y) * w + x);
}

GridF as_float(const GridB& m) {
    GridF f(m.w, m.h);
    for (size_t i = 0; i < m.size(); ++i) f[i] = m[i] ? 1.f : 0.f;
    return f;
}

static inline int reflect(int i, int n) {
    while (i < 0 || i >= n) {
        if (i < 0) i = -i - 1;
        if (i >= n) i = 2 * n - i - 1;
    }
    return i;
}

// Median i et size×size-vindu for små heltallskoder (0..15), speilende kant.
Grid<uint8_t> median_codes(const Grid<uint8_t>& g, int size) {
    Grid<uint8_t> out(g.w, g.h);
    int r = size / 2, half = size * size / 2;
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            int count[16] = {0};
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx) ++count[g(reflect(x + dx, g.w), reflect(y + dy, g.h)) & 15];
            int acc = 0, v = 0;
            for (; v < 16; ++v) { acc += count[v]; if (acc > half) break; }
            out(x, y) = static_cast<uint8_t>(v);
        }
    return out;
}

}  // namespace

void finish_world(World& w, Pcg32& rng, const Noise& nz, const GridF& F, const GridF* chain, float lof_y) {
    const int W = w.w, H = w.h;
    const float asp = static_cast<float>(H) / W;
    const GridF& h = w.height;
    auto XN = [&](int x) { return static_cast<double>(x) / W; };
    auto YN = [&](int y) { return static_cast<double>(y) / H; };

    // ---- 6. Jordsmonn ---------------------------------------------------------
    float amax = 0;
    for (float v : w.flow.d) amax = std::max(amax, v);
    GridF flat(W, H), river_str(W, H), allu_src(W, H), clay_src(W, H, 0.f);
    w.soil_depth = GridF(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        flat[i] = 1 - smoothstep(0.02f, 0.18f, w.slope[i]);
        river_str[i] = clampf(std::log1p(w.flow[i]) / std::log1p(amax), 0, 1);
        allu_src[i] = ((w.river[i] || w.lakes[i]) ? 1.f : 0.f) * river_str[i] * flat[i];
        float marine_limit = 0.10f + 0.04f * static_cast<float>(nz.fbm(xn * 4, yn * 4 * asp + 30, 3));
        clay_src[i] = (w.land[i] && h[i] < marine_limit && flat[i] > 0.5f) ? 1.f : 0.f;
        w.soil_depth[i] = flat[i] * (1 - smoothstep(0.35f, 0.8f, h[i])) *
                          (0.5f + 0.5f * static_cast<float>(nz.fbm(xn * 18, yn * 18 * asp + 70, 3)) + 0.25f);
    });
    GridF alluvium = gaussian_blur(allu_src, 2.5f);
    float almax = 1e-6f;
    for (float v : alluvium.d) almax = std::max(almax, v);
    for (auto& v : alluvium.d) v = clampf(v / almax * 1.6f, 0, 1);
    GridF clay = gaussian_blur(clay_src, 1.5f);
    w.bog = GridB(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        float wet = w.precip[i] * (1 - river_str[i]) * flat[i];
        w.bog[i] = w.land[i] && !w.lakes[i] && flat[i] > 0.85f && wet > 0.35f && h[i] > 0.03f && h[i] < 0.45f &&
                   nz.fbm(xn * 14 + 200, yn * 14 * asp, 3) > 0.0;
    });
    w.bog = open_cross(w.bog);
    w.fertility = GridF(W, H);
    w.bare_rock = GridB(W, H);
    for (size_t i = 0; i < h.size(); ++i) {
        float f = clampf(0.45f * w.soil_depth[i] + 0.45f * alluvium[i] + 0.35f * clay[i], 0, 1);
        if (w.bog[i]) f = 0.15f;
        w.fertility[i] = (w.land[i] && !w.lakes[i]) ? f : 0.f;
        w.bare_rock[i] = w.land[i] && (w.slope[i] > 0.35f || w.soil_depth[i] < 0.08f);
    }

    // ---- 7. Vegetasjon ----------------------------------------------------------
    GridB near_ocean = dilate_cross(w.ocean, 1);
    GridF forest_noise(W, H);
    w.biome = Grid<uint8_t>(W, H, kOcean);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        forest_noise[i] = static_cast<float>(nz.fbm(xn * 20 + 300, yn * 20 * asp, 4));
        if (!w.land[i]) return;
        float ts = w.t_summer[i];
        uint8_t b = kMeadow;
        if (ts >= 11.5f) b = kMixedForest;
        if (ts < 13.0f && ts >= 10.0f) b = kConifer;
        if (ts < 10.0f) b = kMountainBirch;
        if (ts < 8.0f) b = kBareMountain;
        if (ts < 5.5f && w.precip[i] > 0.5f) b = kGlacier;
        if (w.fertility[i] > 0.55f && forest_noise[i] < -0.05f && ts > 10) b = kMeadow;
        if (w.bare_rock[i] && b >= kMountainBirch && w.slope[i] > 0.5f) b = kBareRock;
        if (w.bog[i]) b = kBog;
        if (near_ocean[i] && h[i] < 0.02f) b = kBeach;
        if (w.lakes[i]) b = kLake;
        w.biome[i] = b;
    });
    w.forest_density = GridF(W, H, 0.f);
    for (size_t i = 0; i < h.size(); ++i) {
        uint8_t b = w.biome[i];
        if (b != kMountainBirch && b != kConifer && b != kMixedForest) continue;
        float d = clampf(0.55f + 0.45f * forest_noise[i] + 0.3f * w.soil_depth[i], 0, 1);
        w.forest_density[i] = b == kMountainBirch ? d * 0.5f : d;
    }

    // ---- 8. Geologi ---------------------------------------------------------------
    const int nprov = 46;
    const std::vector<double> rock_p = {0.34, 0.20, 0.20, 0.12, 0.07, 0.07};
    std::vector<float> px(nprov), py(nprov);
    std::vector<uint8_t> ptype(nprov);
    for (auto& v : px) v = static_cast<float>(rng.uniform(0, W));
    for (auto& v : py) v = static_cast<float>(rng.uniform(0, H));
    for (auto& v : ptype) v = static_cast<uint8_t>(rng.weighted_index(rock_p));
    w.geology = Grid<uint8_t>(W, H);
    for_cells(W, H, [&](int x, int y, size_t i) {
        double xn = XN(x), yn = YN(y);
        float gx = x + 18.f * static_cast<float>(nz.fbm(xn * 5 + 400, yn * 5 * asp, 3));
        float gy = y + 18.f * static_cast<float>(nz.fbm(xn * 5 + 500, yn * 5 * asp, 3));
        int best = 0;
        float bd = 1e30f;
        for (int k = 0; k < nprov; ++k) {
            float d = (gx - px[k]) * (gx - px[k]) + (gy - py[k]) * (gy - py[k]);
            if (d < bd) { bd = d; best = k; }
        }
        w.geology[i] = ptype[best];
    });
    auto blobs = [&](int x, int y, double freq, double off, float thr) {
        double n = nz.fbm(XN(x) * freq + off, YN(y) * freq * asp + off * 0.5, 4);
        return smoothstep(thr, thr + 0.15f, static_cast<float>(n));
    };
    w.ore.assign(ore_names().size(), GridF(W, H, 0.f));
    w.stone = GridF(W, H, 0.f);
    for_cells(W, H, [&](int x, int y, size_t i) {
        bool onland = w.land[i] && !w.lakes[i];
        uint8_t g = w.geology[i];
        if (w.bog[i]) w.ore[0][i] = blobs(x, y, 16, 600, 0.05f);
        if (onland && g == 3) w.ore[1][i] = blobs(x, y, 12, 700, 0.15f);
        if (onland && (g == 2 || g == 3)) w.ore[2][i] = blobs(x, y, 14, 800, 0.25f);
        if (onland && g == 2 && w.slope[i] > 0.1f) w.ore[3][i] = blobs(x, y, 10, 900, 0.05f);
        if (onland && g == 4) w.ore[4][i] = blobs(x, y, 8, 950, -0.1f);
        if (onland)
            w.stone[i] = clampf((1 - w.soil_depth[i]) * ((g == 0 || g == 1) ? 1.f : 0.f) * 0.8f +
                                    0.2f * (w.slope[i] > 0.15f ? 1.f : 0.f), 0, 1);
        if (onland && g == 4 && w.fertility[i] > 0.1f) w.fertility[i] = clampf(w.fertility[i] + 0.15f, 0, 1);
    });

    // ---- 9. Fiske, vilt, vannkraft --------------------------------------------------
    {
        GridB pocean(W, H), priver(W, H);
        for (size_t i = 0; i < h.size(); ++i) {
            pocean[i] = w.ocean[i] && w.playable[i];
            priver[i] = w.river[i] && w.playable[i];
        }
        GridF dist_land = distance_transform(pocean);
        auto north = [&](int y) { float n = 1.f - static_cast<float>(YN(y)); return n * n; };
        float north_max = north(0);
        w.fish_coast = GridF(W, H, 0.f);
        GridF fjord_src(W, H, 0.f);
        for_cells(W, H, [&](int, int y, size_t i) {
            if (!pocean[i]) return;
            w.fish_coast[i] = smoothstep(0.3f, 0.0f, w.depth[i]) * std::exp(-dist_land[i] / 10.f) * (0.25f + 0.35f * north(y));
            fjord_src[i] = w.fjord_carve[i] > 0.05f ? 0.3f : 0.f;
        });
        w.fish_fjord = gaussian_blur(fjord_src, 1.0f);
        for (size_t i = 0; i < h.size(); ++i) if (!pocean[i]) w.fish_fjord[i] = 0.f;

        auto place = [&](int n, const GridB& cand, const GridF& weight, float rmin, float rmax, float qlo, float qhi,
                         const std::string& kind, float min_sep, const std::string& season) {
            GridF layer(W, H, 0.f);
            std::vector<int> idx;
            std::vector<double> cum;
            double sum = 0;
            for (size_t i = 0; i < cand.size(); ++i)
                if (cand[i]) { idx.push_back(static_cast<int>(i)); sum += weight[i]; cum.push_back(sum); }
            if (idx.empty()) return layer;
            int placed = 0;
            for (int tries = 0; tries < n * 30 && placed < n; ++tries) {
                double r0 = rng.uniform() * sum;
                size_t k = std::lower_bound(cum.begin(), cum.end(), r0) - cum.begin();
                if (k >= idx.size()) k = idx.size() - 1;
                int x = idx[k] % W, y = idx[k] / W;
                bool clash = false;
                for (auto& f : w.fish_features)
                    clash = clash || (f.x - x) * (f.x - x) + (f.y - y) * (f.y - y) < min_sep * min_sep;
                if (clash) continue;
                float r = static_cast<float>(rng.uniform(rmin, rmax));
                float q = clampf(static_cast<float>(rng.uniform(qlo, qhi)) * (0.75f + 0.25f * north(y) / std::max(north_max, 1e-6f) + 0.1f), 0, 1);
                int rad = static_cast<int>(r * 3) + 1;
                for (int yy = std::max(0, y - rad); yy < std::min(H, y + rad + 1); ++yy)
                    for (int xx = std::max(0, x - rad); xx < std::min(W, x + rad + 1); ++xx) {
                        float d2 = static_cast<float>((xx - x) * (xx - x) + (yy - y) * (yy - y));
                        layer(xx, yy) = std::max(layer(xx, yy), q * std::exp(-d2 / (r * r)));
                    }
                w.fish_features.push_back({kind, x, y, r, q, season});
                ++placed;
            }
            for (size_t i = 0; i < layer.size(); ++i) if (!pocean[i]) layer[i] = 0.f;
            return layer;
        };

        GridB bank_cand(W, H);
        GridF bank_w(W, H);
        for_cells(W, H, [&](int, int y, size_t i) {
            bank_cand[i] = pocean[i] && w.depth[i] > 0.03f && w.depth[i] < 0.35f && dist_land[i] > 6 && dist_land[i] < 45;
            bank_w[i] = 0.3f + 1.5f * north(y);
        });
        int n_banks = rng.integers(9, 15);
        w.fish_banks = place(n_banks, bank_cand, bank_w, 4, 11, 0.35f, 1.0f, "fishing bank", 22, "all year");

        GridB skrei_cand(W, H);
        GridF skrei_w(W, H);
        GridF near_chain_d;
        if (chain) {
            GridB not_chain(W, H);
            for (size_t i = 0; i < h.size(); ++i) not_chain[i] = (*chain)[i] < 0;
            near_chain_d = distance_transform(not_chain);
        }
        for_cells(W, H, [&](int, int y, size_t i) {
            bool base = pocean[i] && YN(y) < 0.17 && dist_land[i] >= 2 && dist_land[i] < 12 && w.depth[i] < 0.2f;
            float wt = 0.2f + north(y);
            if (chain) {
                bool nc = near_chain_d[i] < 14;
                base = base || (pocean[i] && nc && dist_land[i] >= 2 && w.depth[i] < 0.25f);
                if (nc) wt += 3.0f;
            }
            skrei_cand[i] = base;
            skrei_w[i] = wt;
        });
        int n_skrei = rng.integers(3, 6);
        w.fish_skrei = place(n_skrei, skrei_cand, skrei_w, 3, 7, 0.75f, 1.0f, "spawning ground (skrei)", 25, "winter (Feb–Apr)");

        GridB mouth = dilate_cross(pocean, 18);
        w.salmon = GridF(W, H, 0.f);
        w.fish = GridF(W, H, 0.f);
        for (size_t i = 0; i < h.size(); ++i) {
            if (mouth[i] && priver[i] && !pocean[i]) w.salmon[i] = clampf(std::log1p(w.flow[i]) / 8.f, 0, 1) * 0.5f;
            w.fish[i] = std::max({w.fish_coast[i], w.fish_fjord[i], w.fish_banks[i], w.fish_skrei[i]});
        }
    }
    {
        GridF wetland = gaussian_blur(as_float([&] {
            GridB m(W, H);
            for (size_t i = 0; i < h.size(); ++i) m[i] = w.bog[i] || w.lakes[i] || w.river[i];
            return m;
        }()), 3.0f);
        w.reindeer = GridF(W, H, 0.f);
        w.elk = GridF(W, H, 0.f);
        w.peat = GridF(W, H, 0.f);
        for_cells(W, H, [&](int x, int y, size_t i) {
            uint8_t b = w.biome[i];
            if (b == kBareMountain || b == kMountainBirch)
                w.reindeer[i] = smoothstep(0.1f, 0.4f, 1 - w.slope[i]) * blobs(x, y, 5, 1100, -0.3f);
            if ((b == kConifer || b == kMixedForest || b == kBog) && wetland[i] > 0.05f)
                w.elk[i] = 0.5f + 0.5f * blobs(x, y, 6, 1200, -0.2f);
            if (w.bog[i]) w.peat[i] = 1.f;
        });
        // Vannkraft: vannføring × fall over 8 ruter nedstrøms
        std::vector<int32_t> cur(h.size());
        for (size_t i = 0; i < cur.size(); ++i) cur[i] = static_cast<int32_t>(i);
        for (int k = 0; k < 8; ++k)
            for (auto& c : cur) if (w.receiver[c] >= 0) c = w.receiver[c];
        w.hydro = GridF(W, H, 0.f);
        GridB stream(W, H);
        for (size_t i = 0; i < h.size(); ++i) {
            stream[i] = w.land[i] && !w.lakes[i] && w.flow[i] > 12;
            if (stream[i]) w.hydro[i] = std::sqrt(w.flow[i]) * std::max(F[i] - F[cur[i]], 0.f) * kHeightScaleM;
        }
        float p98 = std::max(percentile(w.hydro, 98.f, &stream), 1e-6f);
        for (auto& v : w.hydro.d) v = clampf(v / p98, 0, 1);
    }

    // ---- 10. Regioner og startsteder ---------------------------------------------
    auto out = outlets(w.receiver);
    Grid<uint8_t> region(W, H, kRegOcean);
    for_cells(W, H, [&](int x, int y, size_t i) {
        if (!w.land[i]) return;
        int o = out[i];
        bool west = (static_cast<float>(o % W) / W) < w.spine_x[o];
        region[i] = west ? kFjordlandet : kFlatbygdene;
        if (YN(y) < 0.24 + 0.05 * nz.fbm(XN(x) * 4 + 1300, 0.5, 3)) region[i] = kNordkysten;
    });
    region = median_codes(region, 9);
    GridB coastal = dilate_cross(w.ocean, 6);
    for_cells(W, H, [&](int, int y, size_t i) {
        if (!w.land[i]) { region[i] = kRegOcean; return; }
        if (region[i] == kFlatbygdene && coastal[i]) region[i] = YN(y) < 0.35 ? kNordkysten : kFjordlandet;
        if (chain && (*chain)[i] > -0.15f) region[i] = lof_y < 0.36f ? kNordkysten : kFjordlandet;
        if (!w.playable[i]) region[i] = kNabolandet;
    });
    w.region = region;

    w.farmable = GridF(W, H, 0.f);
    GridB onland(W, H), water(W, H);
    GridB ocean_inner = erode_cross(w.ocean, 2);
    for (size_t i = 0; i < h.size(); ++i) {
        onland[i] = w.land[i] && !w.lakes[i];
        if (onland[i] && w.slope[i] < 0.25f) w.farmable[i] = w.fertility[i] * smoothstep(60.f, 140.f, w.grow_days[i]);
        water[i] = w.lakes[i] || w.river[i] || (w.ocean[i] && !ocean_inner[i]);
    }
    const int k = 7;
    GridF n_farm = box_blur(w.farmable, 2 * k + 1), n_forest = box_blur(w.forest_density, 2 * k + 1);
    GridF n_water = box_blur(as_float(water), 2 * k + 1), n_stone = box_blur(w.stone, 2 * k + 1);
    // Dalen dekker bare 3×3 ruter: vannet må ligge høyst to ruter unna for å finnes i eller like ved startdalen
    GridF near_water = box_blur(as_float(water), 5);
    GridF score(W, H, -1.f);
    for (size_t i = 0; i < h.size(); ++i) {
        bool ok = onland[i] && w.playable[i] && w.slope[i] < 0.2f && n_farm[i] > 0.08f && n_forest[i] > 0.1f &&
                  n_water[i] > 0.02f && near_water[i] > 0.f && n_stone[i] > 0.03f;
        if (ok)
            score[i] = 1.4f * n_farm[i] + 0.6f * n_forest[i] + 0.5f * std::min(n_water[i] * 4, 1.f) + 0.3f * n_stone[i];
    }
    const int plan[8] = {kFjordlandet, kFlatbygdene, kNordkysten, kFjordlandet, kFlatbygdene, kNordkysten, 0, 0};
    for (int want : plan) {
        int bi = -1;
        float bs = 0;
        for (size_t i = 0; i < score.size(); ++i)
            if ((want == 0 || region[i] == want) && score[i] > bs) { bs = score[i]; bi = static_cast<int>(i); }
        if (bi < 0) continue;
        int x = bi % W, y = bi / W;
        w.starts.push_back({x, y, bs, region[bi]});
        for (int yy = std::max(0, y - 40); yy < std::min(H, y + 41); ++yy)
            for (int xx = std::max(0, x - 40); xx < std::min(W, x + 41); ++xx)
                if ((xx - x) * (xx - x) + (yy - y) * (yy - y) < 40 * 40) score(xx, yy) = -1.f;
    }
}

}  // namespace detail

WorldStats compute_stats(const World& w) {
    WorldStats s;
    GridB coast = detail::dilate_cross(w.ocean, 1);
    size_t pland = 0, playable = 0;
    size_t rc[3] = {0, 0, 0};
    double rf[3] = {0, 0, 0};
    for (size_t i = 0; i < w.height.size(); ++i) {
        playable += w.playable[i];
        if (w.land[i] && w.playable[i]) ++pland;
        if (w.region.size() && w.region[i] == kFlatbygdene && coast[i]) ++s.flatbygdene_coast_cells;
        s.top_m = std::max(s.top_m, w.elev_m[i]);
        s.lake_cells += w.lakes[i];
        s.river_cells += w.river[i];
        if (w.region.size()) {
            int r = w.region[i];
            if (r >= kFjordlandet && r <= kNordkysten) { ++rc[r - 1]; rf[r - 1] += w.farmable[i]; }
        }
    }
    s.land_share_playable = playable ? static_cast<float>(pland) / playable : 0.f;
    for (int r = 0; r < 3; ++r) {
        s.region_share[r] = pland ? static_cast<float>(rc[r]) / pland : 0.f;
        s.region_farmable[r] = rc[r] ? static_cast<float>(rf[r] / rc[r]) : 0.f;
    }
    return s;
}

}  // namespace sots
