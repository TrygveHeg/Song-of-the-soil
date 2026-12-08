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
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seed") p.seed = std::stoull(next());
        else if (a == "--shape") p.shape = next();
        else if (a == "--lofoten") p.lofoten = next() == "ja" ? 1 : 0;
        else if (a == "--out") out = next();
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

    size_t land = 0, lakes = 0, rivers = 0;
    float top = 0;
    for (size_t i = 0; i < w.height.size(); ++i) {
        land += w.land[i]; lakes += w.lakes[i]; rivers += w.river[i];
        top = std::fmax(top, w.elev_m[i]);
    }
    std::printf("seed %llu: grunnform \"%s\", øygruppe %s, spesialformer:", static_cast<unsigned long long>(p.seed),
                w.shape.c_str(), w.lofoten ? "ja" : "nei");
    for (auto& f : w.features) std::printf(" [%s]", f.c_str());
    std::printf("\n  %.1f s, land %.0f %%, høyeste topp %.0f moh, innsjøruter %zu, elveruter %zu\n", sec,
                100.0 * land / w.height.size(), top, lakes, rivers);
    std::printf("  bilder skrevet til %s_*.ppm\n", base.c_str());
    return 0;
}
