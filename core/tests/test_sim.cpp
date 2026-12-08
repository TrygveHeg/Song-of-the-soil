// Tester for M3 (objekter, veifinning, personer, bosetting). Kjør: ctest eller ./sots_sim_tests
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <queue>
#include <vector>

#include "sots/objects.hpp"
#include "sots/pathfinding.hpp"
#include "sots/people.hpp"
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

// ---- A* --------------------------------------------------------------------------
static float edge_cost(const GridF& c, int a, int b, bool diag) {
    return (diag ? 1.41421356f : 1.f) * (c[a] + c[b]) * 0.5f;
}
static bool can_step(const GridF& c, int x, int y, int dx, int dy) {
    int nx = x + dx, ny = y + dy;
    if (!c.inside(nx, ny) || std::isinf(c(nx, ny))) return false;
    if (dx != 0 && dy != 0 && (std::isinf(c(x + dx, y)) || std::isinf(c(x, y + dy)))) return false;
    return true;
}
// Referanse: enkel Dijkstra med samme kantregler. Returnerer -1 om målet ikke nås.
static double dijkstra(const GridF& c, int sx, int sy, int tx, int ty) {
    if (std::isinf(c(sx, sy)) || std::isinf(c(tx, ty))) return -1;
    std::vector<double> dist(c.size(), 1e30);
    using E = std::pair<double, int>;
    std::priority_queue<E, std::vector<E>, std::greater<E>> q;
    int s = sy * c.w + sx, t = ty * c.w + tx;
    dist[s] = 0; q.push({0, s});
    while (!q.empty()) {
        auto [d, i] = q.top(); q.pop();
        if (d > dist[i]) continue;
        if (i == t) return d;
        int x = i % c.w, y = i / c.w;
        for (auto& nb : kNeighbours) {
            if (!can_step(c, x, y, nb.dx, nb.dy)) continue;
            int j = (y + nb.dy) * c.w + x + nb.dx;
            double nd = d + edge_cost(c, i, j, nb.dx != 0 && nb.dy != 0);
            if (nd < dist[j]) { dist[j] = nd; q.push({nd, j}); }
        }
    }
    return -1;
}
// Stien er sammenhengende, unngår uframkommelige ruter og skjærer ikke hjørner
static bool path_valid(const GridF& c, const std::vector<int>& path) {
    for (size_t k = 0; k < path.size(); ++k) {
        if (std::isinf(c[path[k]])) return false;
        if (k == 0) continue;
        int ax = path[k - 1] % c.w, ay = path[k - 1] / c.w, bx = path[k] % c.w, by = path[k] / c.w;
        int dx = bx - ax, dy = by - ay;
        if (std::abs(dx) > 1 || std::abs(dy) > 1 || (dx == 0 && dy == 0)) return false;
        if (!can_step(c, ax, ay, dx, dy)) return false;
    }
    return true;
}
static Pathfinder::Status run_all(Pathfinder& pf, int budget_per_call = 1 << 30) {
    Pathfinder::Status st;
    do { int b = budget_per_call; st = pf.run(b); } while (st == Pathfinder::Status::Running);
    return st;
}

static void test_astar() {
    // Rett fram uten hindre
    Valley v = make_test_valley(64, 64);
    GridF c = build_cost(v, v.objects);
    Pathfinder pf(c, 1.1f);
    pf.begin(2, 3, 60, 40);
    CHECK(run_all(pf) == Pathfinder::Status::Found);
    CHECK(pf.path().front() == 3 * 64 + 2 && pf.path().back() == 40 * 64 + 60);
    float oct = (58 - 37) + 37 * 1.41421356f;
    CHECK(std::fabs(pf.path_cost() - oct * 1.1f) < 1e-3f);
    CHECK(path_valid(c, pf.path()));

    // Tilfeldige hindre: samme kostnad som Dijkstra, NotFound nøyaktig når Dijkstra ikke når fram
    Valley r = make_test_valley(64, 64);
    Pcg32 rng(3);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            if (rng.uniform() < 0.25) set_lake(r, x, y);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            if (!r.lake(x, y)) { r.vegetation(x, y) = kVNone; r.slope(x, y) = static_cast<float>(rng.uniform(0, 0.3)); }
    GridF rc = build_cost(r, r.objects);
    Pathfinder rp(rc, 1.0f);
    int found = 0;
    for (int k = 0; k < 20; ++k) {
        int sx = rng.integers(0, 64), sy = rng.integers(0, 64), tx = rng.integers(0, 64), ty = rng.integers(0, 64);
        double ref = dijkstra(rc, sx, sy, tx, ty);
        rp.begin(sx, sy, tx, ty);
        auto st = run_all(rp);
        if (ref < 0) { CHECK(st == Pathfinder::Status::NotFound); continue; }
        CHECK(st == Pathfinder::Status::Found);
        if (st != Pathfinder::Status::Found) continue;
        ++found;
        CHECK(std::fabs(rp.path_cost() - ref) < 1e-3);
        CHECK(path_valid(rc, rp.path()));
        // Fortsettelse over mange små budsjetter gir samme sti
        std::vector<int> whole = rp.path();
        rp.begin(sx, sy, tx, ty);
        CHECK(run_all(rp, 50) == Pathfinder::Status::Found);
        CHECK(rp.path() == whole);
    }
    CHECK(found >= 5);

    // Mål i innsjø: NotFound uten å utvide noe
    Valley l = make_test_valley(32, 32);
    set_lake(l, 20, 20);
    GridF lc = build_cost(l, l.objects);
    Pathfinder lp(lc, 1.1f);
    lp.begin(1, 1, 20, 20);
    int budget = 100;
    CHECK(lp.run(budget) == Pathfinder::Status::NotFound);
    CHECK(budget == 100);

    // Mål bak lukket vegg: NotFound, ikke heng
    Valley w = make_test_valley(32, 32);
    for (int y = 0; y < 32; ++y) set_lake(w, 16, y);
    GridF wc = build_cost(w, w.objects);
    Pathfinder wp(wc, 1.1f);
    wp.begin(2, 2, 30, 30);
    CHECK(run_all(wp) == Pathfinder::Status::NotFound);
    wp.begin(2, 2, 30, 30, 100);  // tak på utvidelser
    CHECK(run_all(wp) == Pathfinder::Status::NotFound);

    // Vadested: dyp elv med ett grunt sted – stien går gjennom det
    Valley f = make_test_valley(40, 40);
    for (int y = 0; y < 40; ++y) set_river(f, 20, y, y == 35 ? 10.f : 80.f);
    GridF fc = build_cost(f, f.objects);
    Pathfinder fp(fc, 1.1f);
    fp.begin(5, 5, 35, 5);
    CHECK(run_all(fp) == Pathfinder::Status::Found);
    bool through = false;
    for (int i : fp.path()) through = through || i == 35 * 40 + 20;
    CHECK(through);
}

// ---- Personer --------------------------------------------------------------------
static PeopleData test_people_data() {
    PeopleData d;
    const char* m[] = {"Olav", "Sigurd", "Bjørn", "Harald", "Eirik", "Torstein", "Halvard", "Arne", "Gunnar", "Ivar",
                       "Kjetil", "Ragnar", "Sverre", "Trond", "Ulv", "Asbjørn", "Einar", "Finn", "Håkon", "Leiv"};
    const char* f[] = {"Ingrid", "Ragnhild", "Gudrun", "Sigrid", "Astrid", "Tora", "Gunnhild", "Åse", "Helga", "Ingeborg",
                       "Kari", "Liv", "Ragna", "Signe", "Solveig", "Tone", "Turid", "Unn", "Vigdis", "Ylva"};
    for (auto n : m) d.male.push_back({n, ""});
    for (auto n : f) d.female.push_back(n);
    d.trait_count = 7;
    d.gene_allele_counts = {2, 2, 2, 2, 2};
    return d;
}

static double age_years(const Person& p, int64_t now) { return static_cast<double>(now - p.birth_tick) / kTicksPerYear; }

static void test_people() {
    CHECK(patronym({"Olav", ""}, Sex::Male) == "Olavsson");
    CHECK(patronym({"Olav", ""}, Sex::Female) == "Olavsdotter");
    CHECK(patronym({"Torkjells", ""}, Sex::Male) == "Torkjellsson");
    CHECK(patronym({"Sigurd", "Sigurdar"}, Sex::Male) == "Sigurdarson");

    PeopleData d = test_people_data();
    Pcg32 rng(11);
    Founders f = generate_founders(d, 50, 0, rng);
    CHECK(f.people.size() == 50);
    CHECK(f.households.size() >= 10 && f.households.size() <= 14);
    std::vector<int> member_count(50, 0);
    for (auto& h : f.households)
        for (int id : h.members) {
            CHECK(id >= 0 && id < 50);
            ++member_count[id];
            CHECK(f.people[id].household == h.id);
        }
    for (int c : member_count) CHECK(c == 1);
    for (size_t k = 0; k < f.people.size(); ++k) {
        const Person& p = f.people[k];
        CHECK(p.id == static_cast<int>(k));
        CHECK(!p.first_name.empty() && !p.patronym.empty());
        if (p.partner >= 0) {
            CHECK(f.people[p.partner].partner == p.id);
            CHECK(f.people[p.partner].sex != p.sex);
        }
        if (p.father >= 0 || p.mother >= 0) {  // barn
            CHECK(p.father >= 0 && p.mother >= 0);
            const Person& fa = f.people[p.father];
            const Person& mo = f.people[p.mother];
            CHECK(fa.household == p.household && mo.household == p.household);
            CHECK(std::find(fa.children.begin(), fa.children.end(), p.id) != fa.children.end());
            CHECK(std::find(mo.children.begin(), mo.children.end(), p.id) != mo.children.end());
            MaleName fn{fa.first_name, ""};
            for (auto& mn : d.male) if (mn.name == fa.first_name) fn = mn;
            CHECK(p.patronym == patronym(fn, p.sex));
            double a = age_years(p, 0);
            CHECK(a >= 0 && a <= 16);
            CHECK(age_years(mo, 0) - a >= 16);
        } else {
            double a = std::floor(age_years(p, 0));  // fylte år
            CHECK(a >= 18 && a <= 70);
        }
        CHECK(p.traits.size() >= 2 && p.traits.size() <= 3);
        std::set<int> ts(p.traits.begin(), p.traits.end());
        CHECK(ts.size() == p.traits.size());
        for (int t : p.traits) CHECK(t >= 0 && t < 7);
        CHECK(p.genome.genes.size() == 5);
        for (auto& g : p.genome.genes) CHECK(g[0] < 2 && g[1] < 2);
    }
    // Samme seed gir samme folk
    Pcg32 rng2(11);
    Founders g = generate_founders(d, 50, 0, rng2);
    bool same = g.people.size() == f.people.size();
    for (size_t k = 0; same && k < f.people.size(); ++k) {
        const Person &a = f.people[k], &b = g.people[k];
        same = a.first_name == b.first_name && a.patronym == b.patronym && a.birth_tick == b.birth_tick &&
               a.traits == b.traits && a.genome.genes == b.genome.genes && a.partner == b.partner;
    }
    CHECK(same);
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
    test_astar();
    test_people();
    if (failures) { std::printf("%d feil\n", failures); return 1; }
    std::printf("Alle M3-tester OK\n");
    return 0;
}
