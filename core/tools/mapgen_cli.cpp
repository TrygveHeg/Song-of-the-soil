// sots_mapgen: genererer et kontinent og skriver lagene som bilder.
// Bruk: sots_mapgen [--seed N] [--shape "rett kyst"] [--lofoten ja|nei] [--out mappe]
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "sots/render.hpp"
#include "sots/valley.hpp"
#include "sots/world.hpp"

using namespace sots;

static void write_ppm(const std::string& path, int w, int h, const std::vector<unsigned char>& rgb) {
    std::ofstream f(path, std::ios::binary);
    f << "P6\n" << w << " " << h << "\n255\n";
    f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
}

int main(int argc, char** argv) {
    GenParams p;
    std::string out = "ut";
    int vx = -1, vy = -1;  // --valley X Y: lag dalkart for kontinentruta (X, Y)
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seed") p.seed = std::stoull(next());
        else if (a == "--shape") p.shape = next();
        else if (a == "--lofoten") p.lofoten = next() == "ja" ? 1 : 0;
        else if (a == "--out") out = next();
        else if (a == "--valley") { vx = std::stoi(next()); vy = std::stoi(next()); }
        else if (a == "--valley-start") { vx = -2; vy = std::stoi(next()); }  // dal ved startsted nr. N (1..)
        else if (a == "--help") { std::printf("sots_mapgen [--seed N] [--shape navn] [--lofoten ja|nei] [--out mappe]\n"); return 0; }
    }
    std::filesystem::create_directories(out);
    auto t0 = std::chrono::steady_clock::now();
    World w = generate(p);
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    std::string base = out + "/seed" + std::to_string(p.seed);
    write_ppm(base + "_terreng.ppm", w.w, w.h, render_terrain(w));
    write_ppm(base + "_hoyde.ppm", w.w, w.h, render_gray(w, w.elev_m, 0, 2000));
    write_ppm(base + "_nedbor.ppm", w.w, w.h, render_gray(w, w.precip, 0, 1));
    write_ppm(base + "_vekstsesong.ppm", w.w, w.h, render_gray(w, w.grow_days, 0, 200));

    write_ppm(base + "_fruktbarhet.ppm", w.w, w.h, render_gray(w, w.fertility, 0, 1));
    write_ppm(base + "_dyrkbarhet.ppm", w.w, w.h, render_gray(w, w.farmable, 0, 1));
    write_ppm(base + "_skog.ppm", w.w, w.h, render_gray(w, w.forest_density, 0, 1));
    write_ppm(base + "_fiske.ppm", w.w, w.h, render_gray(w, w.fish, 0, 1));
    write_ppm(base + "_vannkraft.ppm", w.w, w.h, render_gray(w, w.hydro, 0, 1));
    GridF reg(w.w, w.h);
    for (size_t i = 0; i < reg.size(); ++i) reg[i] = w.region[i];
    write_ppm(base + "_regioner.ppm", w.w, w.h, render_gray(w, reg, 0, 4));

    WorldStats st = compute_stats(w);
    std::printf("seed %llu: grunnform \"%s\", øygruppe %s, spesialformer:", static_cast<unsigned long long>(p.seed),
                w.shape.c_str(), w.lofoten ? "ja" : "nei");
    for (auto& f : w.features) std::printf(" [%s]", f.c_str());
    std::printf("\n  %.2f s, land innenfor grensen %.0f %%, høyeste topp %.0f moh, innsjøruter %d, elveruter %d\n", sec,
                100.0 * st.land_share_playable, st.top_m, st.lake_cells, st.river_cells);
    const char* rn[3] = {"Fjordlandet", "Flatbygdene", "Nordkysten"};
    for (int r = 0; r < 3; ++r)
        std::printf("  %-12s andel %.2f  dyrkbarhet %.3f\n", rn[r], st.region_share[r], st.region_farmable[r]);
    std::printf("  Flatbygdene kystruter: %d\n", st.flatbygdene_coast_cells);
    for (auto& f : w.fish_features)
        std::printf("  %-18s (%3d,%3d) r=%.1f kvalitet %.2f  %s\n", f.type.c_str(), f.x, f.y, f.radius, f.quality, f.season.c_str());
    for (auto& s : w.starts)
        std::printf("  startsted (%3d,%3d) score %.3f  %s\n", s.x, s.y, s.score, region_names()[s.region].c_str());
    std::printf("  bilder skrevet til %s_*.ppm\n", base.c_str());

    if (vx == -2 && vy >= 1 && vy <= static_cast<int>(w.starts.size())) { int k = vy - 1; vx = w.starts[k].x; vy = w.starts[k].y; }
    if (vx >= 0) {
        auto t1 = std::chrono::steady_clock::now();
        Valley v = generate_valley(w, vx, vy);
        double vs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
        std::string vb = base + "_dal" + std::to_string(vx) + "_" + std::to_string(vy);
        write_ppm(vb + ".ppm", v.w, v.h, render_valley(v));
        size_t cnt[kGroundCount] = {0};
        float hmin = 1e9f, hmax = -1e9f;
        for (size_t i = 0; i < v.ground.size(); ++i) {
            ++cnt[v.ground[i]];
            if (!v.ocean[i]) { hmin = std::fmin(hmin, v.height_m[i]); hmax = std::fmax(hmax, v.height_m[i]); }
        }
        std::printf("\ndal (%d,%d) i %s: %d×%d ruter à %.0f m, %.2f s, høyde %.0f–%.0f moh\n", vx, vy,
                    region_names()[v.region].c_str(), v.w, v.h, v.tile_m, vs, hmin, hmax);
        for (int g = 0; g < kGroundCount; ++g)
            if (cnt[g]) std::printf("  %-13s %5.1f %%\n", ground_names()[g].c_str(), 100.0 * cnt[g] / v.ground.size());
        for (auto& e : v.river_entries) std::printf("  elv inn ved (%d,%d), vannføring %.0f\n", e.x, e.y, e.flow);
        for (auto& dp : v.deposits)
            std::printf("  forekomst %-12s (%d,%d) r=%.0f rikhet %.2f\n", deposit_names()[dp.type].c_str(), dp.x, dp.y, dp.radius, dp.richness);
        std::printf("  bilde: %s.ppm\n", vb.c_str());
    }
    return 0;
}
