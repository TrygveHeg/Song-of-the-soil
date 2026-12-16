// Enkle tester uten rammeverk. Kjør: ctest eller ./sots_tests
#include <cmath>
#include <cstdio>

#include "sots/hydrology.hpp"
#include "sots/noise.hpp"
#include "sots/rng.hpp"
#include "sots/valley.hpp"
#include "sots/world.hpp"

using namespace sots;

static int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) { std::printf("FEIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

static void test_rng_deterministic() {
    Pcg32 a(123), b(123), c(124);
    bool same = true, diff = false;
    for (int i = 0; i < 100; ++i) {
        uint32_t x = a.next_u32(), y = b.next_u32(), z = c.next_u32();
        same = same && x == y;
        diff = diff || x != z;
    }
    CHECK(same);
    CHECK(diff);
    Pcg32 r(7);
    for (int i = 0; i < 1000; ++i) {
        double u = r.uniform();
        CHECK(u >= 0 && u < 1);
        int k = r.integers(3, 7);
        CHECK(k >= 3 && k < 7);
    }
}

static void test_noise_range() {
    Pcg32 r(1);
    Noise n(r);
    double lo = 1e9, hi = -1e9;
    for (int i = 0; i < 10000; ++i) {
        double v = n.fbm(i * 0.137, i * 0.071);
        lo = std::fmin(lo, v);
        hi = std::fmax(hi, v);
    }
    CHECK(lo > -1.5 && hi < 1.5);
    CHECK(hi - lo > 0.5);  // ikke konstant
}

static void test_flood_drains() {
    // En skål med en grop i midten: etter fylling skal alt drenere til kanten.
    GridF h(16, 16, 0.f);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) h(x, y) = 1.0f + 0.01f * (std::abs(x - 8) + std::abs(y - 8));
    h(8, 8) = 0.5f;  // grop
    for (int x = 0; x < 16; ++x) h(x, 0) = -1.f;  // hav langs nordkanten
    GridB ocean = ocean_mask(h);
    CHECK(ocean(5, 0) == 1);
    CHECK(ocean(5, 5) == 0);
    GridF F = priority_flood(h, ocean);
    CHECK(F(8, 8) > h(8, 8));  // gropa er fylt
    FlowDir fd = d8(F, ocean);
    auto out = outlets(fd.rec);
    for (int y = 1; y < 15; ++y)
        for (int x = 1; x < 15; ++x) {
            int o = out[y * 16 + x];
            int ox = o % 16, oy = o / 16;
            CHECK(ocean(ox, oy) || ox == 0 || oy == 0 || ox == 15 || oy == 15);
        }
    GridF wgt(16, 16, 1.f);
    GridF A = accumulate(F, fd.rec, wgt);
    float total_out = 0;
    for (size_t i = 0; i < A.size(); ++i)
        if (fd.rec[i] < 0) total_out += A[i];
    CHECK(std::fabs(total_out - 256.f) < 1e-3f);  // alt vann kommer fram
}

static void test_distance() {
    GridB m(9, 9, 1);
    m(4, 4) = 0;
    GridF d = distance_transform(m);
    CHECK(std::fabs(d(4, 4)) < 1e-6f);
    CHECK(std::fabs(d(7, 4) - 3.f) < 1e-4f);
    CHECK(std::fabs(d(7, 8) - 5.f) < 1e-4f);
}

static void test_world_small() {
    GenParams p;
    p.seed = 42;
    p.width = 96;
    p.height = 134;
    p.erosion_iters = 4;
    World a = generate(p), b = generate(p);
    CHECK(a.height.d == b.height.d);  // deterministisk
    size_t land = 0, ocean_west = 0, ocean_east = 0;
    for (int y = 0; y < a.h; ++y) {
        ocean_west += a.ocean(0, y);
        ocean_east += a.ocean(a.w - 1, y);
        for (int x = 0; x < a.w; ++x) land += a.land(x, y);
    }
    CHECK(land > a.height.size() / 3);
    CHECK(ocean_west > ocean_east);  // hav i vest, land i øst
}

// Grunnformer utenfra (shapes.json): en kopi av de innebygde gir samme kart, en endret form et annet
static void test_shape_data() {
    for (auto& s : builtin_shapes()) CHECK(shape_problem(s).empty());
    ShapeDef bad{"feil", {{0, .1f}}, {{0, .1f}, {1, .1f}}, {}, {}};
    CHECK(!shape_problem(bad).empty());
    bad.west = {{.5f, .1f}, {.2f, .1f}};
    CHECK(!shape_problem(bad).empty());
    GenParams p;
    p.seed = 7;
    p.width = 96;
    p.height = 134;
    p.erosion_iters = 2;
    World a = generate(p);
    std::vector<ShapeDef> shapes = builtin_shapes();
    std::vector<FeatureDef> feats = builtin_features();
    p.shape_defs = &shapes;
    p.feature_defs = &feats;
    World b = generate(p);
    CHECK(a.height.d == b.height.d && a.shape == b.shape && a.features == b.features);
    for (auto& s : shapes) for (auto& pt : s.west) pt.second += 0.1f;   // kysten lenger øst
    for (auto& f : feats) f.probability = 1.0f;                         // alle spesialformer
    World c = generate(p);
    CHECK(c.shape == a.shape && c.features.size() == feats.size());
    size_t land_a = 0, land_c = 0;
    for (size_t i = 0; i < a.land.d.size(); ++i) { land_a += a.land.d[i]; land_c += c.land.d[i]; }
    CHECK(land_c < land_a);
    std::printf("grunnformer: %zu innebygde, land %zu -> %zu med kysten flyttet\n", shapes.size(), land_a, land_c);
}

// Startstedene: jord, skog, vann og stein nær midten av dalen (designdokumentet, spillbarhetskontroller)
static void test_start_valleys() {
    int total = 0, good = 0;
    for (uint64_t seed : {42ull, 7ull, 1234ull}) {
        GenParams p;
        p.seed = seed;
        World w = generate(p);
        for (auto& s : w.starts) {
            Valley v = generate_valley(w, s.x, s.y);
            ValleyCheck c = check_valley(v);
            ++total;
            good += c.ok;
            std::printf("  seed %llu start (%d, %d) region %d: jord %d, skog %d, vann %d, stein %d, land %d %s\n",
                        static_cast<unsigned long long>(seed), s.x, s.y, s.region, c.farm, c.forest, c.water, c.stone,
                        c.land, c.ok ? "ok" : ("mangler " + c.missing).c_str());
        }
    }
    std::printf("startdaler: %d av %d spillbare\n", good, total);
    CHECK(good == total);
}

// Spillbarhetskontrollene fra designdokumentet, på kart i full størrelse for flere seeds.
static void test_playability() {
    for (uint64_t seed : {42ull, 7ull, 1234ull}) {
        GenParams p;
        p.seed = seed;
        World w = generate(p);
        WorldStats st = compute_stats(w);
        CHECK(st.flatbygdene_coast_cells == 0);                      // Flatbygdene har ingen kyst
        CHECK(st.region_farmable[1] > st.region_farmable[0]);        // ... og mer dyrkbar jord enn
        CHECK(st.region_farmable[1] > st.region_farmable[2]);        //     Fjordlandet og Nordkysten
        int per_region[5] = {0, 0, 0, 0, 0};
        for (auto& s : w.starts) {
            CHECK(w.playable(s.x, s.y));                             // startsteder innenfor grensen
            CHECK(w.land(s.x, s.y));
            ++per_region[s.region];
        }
        CHECK(per_region[kFjordlandet] >= 2);
        CHECK(per_region[kFlatbygdene] >= 2);
        CHECK(per_region[kNordkysten] >= 2);
        int banks = 0, skrei = 0;
        for (auto& f : w.fish_features) {
            CHECK(w.ocean(f.x, f.y) && w.playable(f.x, f.y));
            (f.type == "fishing bank" ? banks : skrei)++;
        }
        CHECK(banks >= 9 && banks <= 14);
        CHECK(skrei >= 1 && skrei <= 5);
        if (failures) std::printf("  (seed %llu)\n", static_cast<unsigned long long>(seed));
    }
}

// Dalkart: deterministisk, riktig størrelse, arver kontinentet og har variasjon.
static void test_valley() {
    GenParams p;
    p.seed = 42;
    World w = generate(p);
    auto s = w.starts[0];
    Valley a = generate_valley(w, s.x, s.y), b = generate_valley(w, s.x, s.y);
    CHECK(a.w == 1000 && a.h == 1000);
    CHECK(a.height_m.d == b.height_m.d);  // deterministisk
    CHECK(a.ground.d == b.ground.d);
    // Høyden i midten skal ligge nær kontinentets høyde (± relieffet)
    float hc = w.height(s.x, s.y) * kHeightScaleM, hm = a.height_m(500, 500);
    CHECK(std::fabs(hm - hc) < 250.f);
    // Flere grunntyper og vegetasjonstyper
    int kinds = 0, vegs = 0;
    std::vector<int> gc(kGroundCount, 0), vc(kVegCount, 0);
    for (size_t i = 0; i < a.ground.size(); ++i) { ++gc[a.ground[i]]; ++vc[a.vegetation[i]]; }
    for (int c : gc) kinds += c > 1000;
    for (int c : vc) vegs += c > 1000;
    CHECK(kinds >= 3);
    CHECK(vegs >= 3);
    // Vann renner inn fra utsiden og fortsetter gjennom dalen (vannføringen tapes ikke)
    for (auto& e : a.river_entries) CHECK(a.flow(e.x, e.y) >= e.flow * 0.99f);
    // De fleste startstedsdaler skal ha minst én forekomst (myrmalm, kobber osv.)
    int with_dep = 0, deps = 0, hidden = 0;
    for (auto& st : w.starts) {
        const Valley sv = generate_valley(w, st.x, st.y);
        with_dep += !sv.deposits.empty();
        for (const DepositSite& d : sv.deposits) { ++deps; hidden += d.hidden; }   // M33: omtrent halvparten skjult
        int sea = 0;
        for (size_t i = 0; i < sv.ocean.size(); ++i) sea += sv.ocean[i] != 0;
        std::printf("  start (%d, %d): hav %d ruter, fiskebank %.2f, skrei %.2f\n", st.x, st.y, sea, sv.bank_quality, sv.skrei_quality);   // M34
    }
    CHECK(with_dep * 2 >= static_cast<int>(w.starts.size()));
    std::printf("forekomster i startdalene: %d, skjult %d\n", deps, hidden);
    CHECK(deps == 0 || (hidden > 0 && hidden < deps));
    // Ulike ruter gir ulike daler
    Valley c = generate_valley(w, w.starts[1].x, w.starts[1].y);
    CHECK(c.height_m.d != a.height_m.d);
}

int main() {
    test_rng_deterministic();
    test_noise_range();
    test_flood_drains();
    test_distance();
    test_world_small();
    test_shape_data();
    test_playability();
    test_valley();
    test_start_valleys();
    if (failures) { std::printf("%d feil\n", failures); return 1; }
    std::printf("Alle tester OK\n");
    return 0;
}
