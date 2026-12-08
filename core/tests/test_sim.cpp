// Tester for M3 (objekter, veifinning, personer, bosetting). Kjør: ctest eller ./sots_sim_tests
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "sots/objects.hpp"
#include "sots/pathfinding.hpp"
#include "sots/rng.hpp"
#include "sots/valley.hpp"
#include "sots/world.hpp"

using namespace sots;

static int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) { std::printf("FEIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

template <class T>
static uint64_t fnv(const std::vector<T>& v) {
    uint64_t h = 1469598103934665603ULL;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(v.data());
    for (size_t i = 0; i < v.size() * sizeof(T); ++i) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}

// Felles dal for testene: seed 42, første startsted
static const World& world42() {
    static World w = [] { GenParams p; p.seed = 42; return generate(p); }();
    return w;
}
static const Valley& valley42() {
    static Valley v = generate_valley(world42(), world42().starts[0].x, world42().starts[0].y);
    return v;
}

// Dalens eksisterende lag skal ikke endres av M3 (objektene bruker egen RNG)
static constexpr uint64_t kValleyChecksum = 0x10d660b8d460c1dbULL;

static void test_valley_unchanged() {
    const Valley& a = valley42();
    uint64_t sum = fnv(a.height_m.d) ^ fnv(a.ground.d) ^ fnv(a.vegetation.d) ^ fnv(a.tree_density.d);
    if (sum != kValleyChecksum) std::printf("dal-sjekksum: 0x%016llxULL\n", static_cast<unsigned long long>(sum));
    CHECK(sum == kValleyChecksum);
}


// Lite syntetisk dalkart: flat morene med eng, ingen vann, ingen objekter
static Valley make_test_valley(int w, int h) {
    Valley v;
    v.w = w; v.h = h; v.seed = 99;
    v.height_m = GridF(w, h, 100.f); v.slope = GridF(w, h, 0.f); v.flow = GridF(w, h, 0.f);
    v.ocean = GridB(w, h, 0); v.lake = GridB(w, h, 0); v.river = GridB(w, h, 0);
    v.t_summer = GridF(w, h, 14.f); v.t_winter = GridF(w, h, -4.f); v.grow_days = GridF(w, h, 150.f);
    v.precip = GridF(w, h, 1.f); v.snow = GridF(w, h, 0.f);
    v.ground = Grid<uint8_t>(w, h, kGMoraine); v.soil_depth = GridF(w, h, 0.5f);
    v.fertility = GridF(w, h, 0.5f); v.vegetation = Grid<uint8_t>(w, h, kVMeadow);
    v.tree_density = GridF(w, h, 0.f); v.geology = Grid<uint8_t>(w, h, 0);
    v.deposit = Grid<uint8_t>(w, h, kDNone); v.deposit_richness = GridF(w, h, 0.f);
    v.stone = GridF(w, h, 0.f); v.peat = GridF(w, h, 0.f); v.fish = GridF(w, h, 0.f);
    v.reindeer = GridF(w, h, 0.f); v.elk = GridF(w, h, 0.f); v.objects = Grid<uint8_t>(w, h, 0);
    return v;
}
static void set_lake(Valley& v, int x, int y) { v.lake(x, y) = 1; v.ground(x, y) = kGLake; v.vegetation(x, y) = kVNone; }
static void set_river(Valley& v, int x, int y, float flow) { v.river(x, y) = 1; v.ground(x, y) = kGRiver; v.vegetation(x, y) = kVNone; v.flow(x, y) = flow; }

static float cost_at(const Valley& v, int x, int y) { return tile_cost(v, v.objects, static_cast<size_t>(y) * v.w + x, CostParams{}); }

static void test_cost() {
    Valley v = make_test_valley(32, 32);
    v.vegetation(1, 1) = kVNone;
    CHECK(std::fabs(cost_at(v, 1, 1) - 1.0f) < 1e-5f);              // fri mark
    v.ground(2, 1) = kGBog; v.vegetation(2, 1) = kVBogPlants;
    CHECK(std::fabs(cost_at(v, 2, 1) - 2.0f) < 1e-5f);              // myr
    v.vegetation(3, 1) = kVNone; v.objects(3, 1) = make_object(kOConifer, 5);
    CHECK(std::fabs(cost_at(v, 3, 1) - 1.5f) < 1e-5f);              // tre i ruta
    v.vegetation(4, 1) = kVNone; v.slope(4, 1) = 0.5f;
    CHECK(std::fabs(cost_at(v, 4, 1) - 3.0f) < 1e-5f);              // helning
    CHECK(std::fabs(cost_at(v, 5, 1) - 1.1f) < 1e-5f);              // eng
    set_lake(v, 1, 2);
    CHECK(std::isinf(cost_at(v, 1, 2)));
    v.ocean(2, 2) = 1; v.ground(2, 2) = kGOcean;
    CHECK(std::isinf(cost_at(v, 2, 2)));
    v.objects(3, 2) = make_object(kOBoulder, 3);
    CHECK(std::isinf(cost_at(v, 3, 2)));
    v.slope(4, 2) = 1.3f;
    CHECK(std::isinf(cost_at(v, 4, 2)));
    set_river(v, 5, 2, 50.f);
    CHECK(std::isinf(cost_at(v, 5, 2)));                            // dyp elv
    set_river(v, 6, 2, 10.f);
    CHECK(std::fabs(cost_at(v, 6, 2) - 4.0f) < 1e-5f);              // vadested
    // Sammenhengende områder: innsjøvegg deler kartet, grunn elv gjør det ikke
    Valley a = make_test_valley(32, 32), b = make_test_valley(32, 32);
    for (int y = 0; y < 32; ++y) { set_lake(a, 16, y); set_river(b, 16, y, 10.f); }
    GridI ra = label_regions(build_cost(a, a.objects)), rb = label_regions(build_cost(b, b.objects));
    CHECK(region_sizes(ra).size() == 2);
    CHECK(ra(16, 5) == -1);
    CHECK(ra(0, 0) != ra(31, 31));
    CHECK(region_sizes(rb).size() == 1);
    CHECK(rb(0, 0) == rb(31, 31));
}

static void test_objects() {
    const Valley& a = valley42();
    CHECK(a.objects.w == 1000 && a.objects.h == 1000);
    Valley b = generate_valley(world42(), world42().starts[0].x, world42().starts[0].y);
    CHECK(a.objects.d == b.objects.d);  // deterministisk
    double dens_sum = 0, stone_sum = 0;
    long trees = 0, boulders = 0;
    bool bad_place = false, bad_kind = false, birch_too_big = false;
    for (size_t i = 0; i < a.objects.size(); ++i) {
        dens_sum += a.tree_density[i];
        stone_sum += a.stone[i];
        uint8_t o = a.objects[i];
        if (o == 0) continue;
        uint8_t g = a.ground[i];
        if (g == kGOcean || g == kGLake || g == kGRiver || g == kGBeach || g == kGIce) bad_place = true;
        if (is_tree(o)) {
            ++trees;
            if (a.tree_density[i] <= 0) bad_place = true;
            uint8_t veg = a.vegetation[i];
            ObjectKind want = veg == kVDeciduous ? kODeciduous : veg == kVConifer ? kOConifer : veg == kVBirch ? kOBirch : kONone;
            if (object_kind(o) != want) bad_kind = true;
            if (object_kind(o) == kOBirch && object_size(o) > 10) birch_too_big = true;
        } else if (object_kind(o) == kOBoulder) {
            ++boulders;
        }
    }
    CHECK(!bad_place);
    CHECK(!bad_kind);
    CHECK(!birch_too_big);
    double expect = 0.5 * dens_sum;
    std::printf("trær %ld (forventet %.0f), steinblokker %ld\n", trees, expect, boulders);
    CHECK(trees > 0.9 * expect && trees < 1.1 * expect);
    if (stone_sum > 1000) CHECK(boulders > 0);
    CHECK(object_names().size() == kObjectKindCount);
}

int main() {
    test_valley_unchanged();
    test_objects();
    test_cost();
    if (failures) { std::printf("%d feil\n", failures); return 1; }
    std::printf("Alle M3-tester OK\n");
    return 0;
}
