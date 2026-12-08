// Tester for M3 (objekter, veifinning, personer, bosetting). Kjør: ctest eller ./sots_sim_tests
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "sots/objects.hpp"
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
    if (failures) { std::printf("%d feil\n", failures); return 1; }
    std::printf("Alle M3-tester OK\n");
    return 0;
}
