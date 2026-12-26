// Tester for M3 (objekter, veifinning, personer, bosetting). Kjør: ctest eller ./sots_sim_tests
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <memory>
#include <set>
#include <queue>
#include <vector>

#include "sots/buildings.hpp"
#include "sots/objects.hpp"
#include "sots/pathfinding.hpp"
#include "sots/people.hpp"
#include "sots/rng.hpp"
#include "sots/settlement.hpp"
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
static constexpr uint64_t kValleyChecksum = 0x1c8625ed318e4ca6ULL;   // v0.85: vinterklimaet
static constexpr double kValleyHeight = 421.21, kValleyTrees = 0.5603;
static const std::vector<double> kValleyGround{0, 0, 3.3, 59.5, 198.3, 731.9, 0, 0, 7.0}, kValleyVeg{62.7, 0, 919.2, 0, 11.0, 0, 7.0};

static void test_valley_unchanged() {
    const Valley& a = valley42();
    uint64_t sum = fnv(a.height_m.d) ^ fnv(a.ground.d) ^ fnv(a.vegetation.d) ^ fnv(a.tree_density.d);
    if (sum != kValleyChecksum) std::printf("dal-sjekksum: 0x%016llxULL\n", static_cast<unsigned long long>(sum));
#ifdef __MINGW32__   // pow/exp/sin rundes ulikt i hvert standardbibliotek: bit for bit bare der summen er laget
    CHECK(sum == kValleyChecksum);
#endif
    // Alle systemer: samme dal, med litt slingring. Andelene er promille av rutene per bakke- og vegetasjonsslag
    double height = 0, trees = 0;
    std::vector<double> ground(kValleyGround.size()), veg(kValleyVeg.size());
    for (size_t i = 0; i < a.height_m.d.size(); ++i) {
        height += a.height_m.d[i];
        trees += a.tree_density.d[i];
        if (a.ground.d[i] < ground.size()) ground[a.ground.d[i]] += 1;
        if (a.vegetation.d[i] < veg.size()) veg[a.vegetation.d[i]] += 1;
    }
    const double n = static_cast<double>(a.height_m.d.size());
    std::printf("dal: snitthøyde %.2f, trær %.4f, bakke", height / n, trees / n);
    for (double g : ground) std::printf(" %.1f", 1000 * g / n);
    std::printf(", vegetasjon");
    for (double g : veg) std::printf(" %.1f", 1000 * g / n);
    std::printf("\n");
    CHECK(std::abs(height / n - kValleyHeight) < 2.0 && std::abs(trees / n - kValleyTrees) < 0.01);
    for (size_t i = 0; i < ground.size(); ++i) CHECK(std::abs(1000 * ground[i] / n - kValleyGround[i]) < 5.0);
    for (size_t i = 0; i < veg.size(); ++i) CHECK(std::abs(1000 * veg[i] / n - kValleyVeg[i]) < 5.0);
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
    d.trait_ids = {"sterk", "utholdende", "flink_med_hendene", "noysom", "frisk", "kortlivet", "trassig"};
    d.gene_allele_counts = {2, 2, 2, 2, 2};
    d.gene_trait = {0, 4, 5, 2, 6};  // styrke, helse, levealder, handlag, gemytt
    return d;
}

static double age_years(const Person& p, int64_t now) { return static_cast<double>(now - p.birth_tick) / kTicksPerLifeYear; }

// Ingen i samme husstand har samme fornavn (grunnleggere og nykommere), for mange seeds
static void test_unique_names() {
    PeopleData d = test_people_data();
    int households = 0;
    for (uint64_t seed = 1; seed <= 200; ++seed) {
        Pcg32 rng(seed, 3);
        Founders f = generate_founders(d, 50, 0, rng);
        for (auto& h : f.households) {
            ++households;
            for (size_t a = 0; a < h.members.size(); ++a)
                for (size_t b = a + 1; b < h.members.size(); ++b)
                    CHECK(f.people[h.members[a]].first_name != f.people[h.members[b]].first_name);
        }
        std::vector<Person> nc = generate_newcomers(d, 0, rng);
        for (size_t a = 0; a < nc.size(); ++a)
            for (size_t b = a + 1; b < nc.size(); ++b) CHECK(nc[a].first_name != nc[b].first_name);
    }
    std::printf("navn: ingen like fornavn i %d husstander\n", households);
}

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
            CHECK(age_years(fa, 0) - a >= 16);  // far var også voksen da barnet ble født
        } else {
            double a = std::floor(age_years(p, 0));  // fylte år
            CHECK(a >= 18 && a <= 70);
        }
        CHECK(p.traits.size() <= 7);  // M6: egenskaper fra genomet (0–7)
        std::set<int> ts(p.traits.begin(), p.traits.end());
        CHECK(ts.size() == p.traits.size());
        for (int t : p.traits) CHECK(t >= 0 && t < 7);
        CHECK(p.genome.genes.size() == 5);
        for (auto& g : p.genome.genes) CHECK(g[0] < 2 && g[1] < 2);
    }
    // Foreldre er minst 16 år eldre enn barna, for mange seeds
    for (uint64_t seed = 1; seed <= 40; ++seed) {
        Pcg32 rs(seed);
        Founders fs = generate_founders(d, 50, 0, rs);
        for (const Person& c : fs.people) {
            if (c.father < 0) continue;
            CHECK(age_years(fs.people[c.father], 0) - age_years(c, 0) >= 16);
            CHECK(age_years(fs.people[c.mother], 0) - age_years(c, 0) >= 16);
        }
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

// ---- Bosetting --------------------------------------------------------------------
static std::shared_ptr<const Valley> share(Valley v) { return std::make_shared<const Valley>(std::move(v)); }

static bool on_impassable(const Settlement& s) {
    for (auto& a : s.agents()) {
        int x = static_cast<int>(std::floor(a.x)), y = static_cast<int>(std::floor(a.y));
        if (!s.cost().inside(x, y) || std::isinf(s.cost()(x, y))) return true;
    }
    return false;
}

static void test_settlement_basic() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(200, 200)), d, 5);
    CHECK(s.start(100, 100));
    CHECK(s.agents().size() == 50 && s.people().size() == 50);
    for (auto& a : s.agents()) CHECK(std::fabs(a.x - 100.5f) <= 5.5f && std::fabs(a.y - 100.5f) <= 5.5f);
    std::vector<bool> walked(50, false);
    bool bad = false;
    for (int t = 0; t < 2000; ++t) {
        s.step();
        for (size_t k = 0; k < 50; ++k) walked[k] = walked[k] || s.agents()[k].state == AgentState::Walking;
        bad = bad || on_impassable(s);
    }
    CHECK(!bad);
    CHECK(std::count(walked.begin(), walked.end(), true) >= 40);
    CHECK(s.tick() == 2000);
    // person_at
    const Agent& a0 = s.agents()[0];
    CHECK(s.person_at(a0.x, a0.y, 0.01f) == 0 || std::hypot(s.agents()[s.person_at(a0.x, a0.y, 0.01f)].x - a0.x, s.agents()[s.person_at(a0.x, a0.y, 0.01f)].y - a0.y) < 0.01f);
    CHECK(s.person_at(-500.f, -500.f, 2.f) == -1);
}

static void test_settlement_origin() {
    PeopleData d = test_people_data();
    // Klikk på innsjø: nærmeste land 3 ruter unna
    Valley v = make_test_valley(200, 200);
    for (int y = 98; y <= 102; ++y)
        for (int x = 98; x <= 102; ++x) set_lake(v, x, y);
    Settlement s(share(v), d, 1);
    CHECK(s.start(100, 100));
    CHECK(std::max(std::abs(s.origin_x() - 100), std::abs(s.origin_y() - 100)) == 3);
    CHECK(!std::isinf(s.cost()(s.origin_x(), s.origin_y())));
    // Holme på 20×20 langt ute i vannet: for lite område, og fastlandet er for langt unna
    Valley h = make_test_valley(300, 300);
    for (int y = 70; y < 230; ++y)
        for (int x = 70; x < 230; ++x)
            if (x < 140 || x >= 160 || y < 140 || y >= 160) set_lake(h, x, y);
    Settlement si(share(h), d, 1);
    CHECK(!si.start(150, 150));
}

static Valley lakes_and_trees(int n, uint64_t seed) {
    Valley v = make_test_valley(n, n);
    Pcg32 r(seed);
    for (int k = 0; k < 30; ++k) {
        int cx = r.integers(0, n), cy = r.integers(0, n), rad = r.integers(2, 8);
        for (int y = cy - rad; y <= cy + rad; ++y)
            for (int x = cx - rad; x <= cx + rad; ++x)
                if (v.lake.inside(x, y) && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= rad * rad &&
                    std::abs(x - n / 2) + std::abs(y - n / 2) > 12)
                    set_lake(v, x, y);
    }
    for (size_t i = 0; i < v.objects.size(); ++i)
        if (!v.lake[i] && r.uniform() < 0.2) v.objects[i] = make_object(kOConifer, 4);
    return v;
}

// Nærmeste lovlige plass for et bygg, ring for ring rundt (x0, y0); {-1, -1} om ingen innen 60
static std::pair<int, int> find_place(const Settlement& s, int type, int x0, int y0) {
    for (int r = 0; r <= 60; ++r)
        for (int y = y0 - r; y <= y0 + r; ++y)
            for (int x = x0 - r; x <= x0 + r; ++x)
                if (std::max(std::abs(x - x0), std::abs(y - y0)) == r && s.can_place(type, x, y)) return {x, y};
    return {-1, -1};
}

// Samme kommandoer til alle: tømmerhogst ved tick 200, arbeidere ved tick 300, hus ved tick 1500
// (husene kommer etter hoggstene, ellers kan husene ta alt starttømmeret)
static void work_commands(std::vector<Settlement*> ss, int t, int ox, int oy, int huts, int houses, int workers) {
    if (t == 200)
        for (Settlement* s : ss) {
            int hut = s->type_index("tommerhogst");
            for (int k = 0; k < huts; ++k) {
                auto [x, y] = find_place(*s, hut, ox + 15 - 30 * k, oy + 15);
                if (x >= 0) s->command_place(hut, x, y);
                s->step();  // plasseringen utføres før neste søk
            }
        }
    if (t == 1500)
        for (Settlement* s : ss) {
            int house = s->type_index("tommerhus");
            for (int k = 0; k < houses; ++k) {
                auto [x, y] = find_place(*s, house, ox - 12 + 8 * k, oy - 12);
                if (x >= 0) s->command_place(house, x, y);
                s->step();
            }
        }
    if (t == 300)
        for (Settlement* s : ss)
            for (const Building& b : s->buildings())
                if (s->building_types()[b.type].slots > 0) s->command_set_workers(b.id, workers);
}

static void test_settlement_determinism() {
    PeopleData d = test_people_data();
    auto v = share(lakes_and_trees(200, 8));
    Settlement a(v, d, 77), b(v, d, 77), c(v, d, 78);
    CHECK(a.start(100, 100) && b.start(100, 100) && c.start(100, 100));
    for (int t = 0; t < 10000; ++t) {
        if (t == 500) { a.command_all_go(150, 150); b.command_all_go(150, 150); c.command_all_go(150, 150); }
        work_commands({&a, &b, &c}, t, 100, 100, 1, 1, 2);
        a.step(); b.step(); c.step();
    }
    std::printf("determinisme: %d bygg, felt %lld\n", static_cast<int>(a.buildings().size()), static_cast<long long>(a.timber_felled()));
    CHECK(a.buildings().size() >= 3);
    CHECK(a.timber_felled() > 0);
    CHECK(a.state_hash() == b.state_hash());
    CHECK(a.state_hash() != c.state_hash());
    // Hashen dekker bygg: endrer vi bare et bygg, endres hashen
    Settlement e(v, d, 77), f(v, d, 77);
    CHECK(e.start(100, 100) && f.start(100, 100));
    int house = e.type_index("tommerhus");
    auto [hx, hy] = find_place(e, house, 112, 100);
    e.command_place(house, hx, hy);
    f.command_place(house, hx, hy);
    e.step();
    f.step();
    CHECK(e.state_hash() == f.state_hash());
    e.debug_finish_building(e.building_at(hx, hy));
    CHECK(e.state_hash() != f.state_hash());
}

static void test_settlement_unreachable_goal() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(200, 200);
    for (int y = 160; y < 180; ++y)
        for (int x = 160; x < 180; ++x) set_lake(v, x, y);
    Settlement s(share(v), d, 3);
    CHECK(s.start(50, 50));
    for (int t = 0; t < 10; ++t) s.step();
    s.command_all_go(170, 170);  // midt i innsjøen
    for (int t = 0; t < 200; ++t) s.step();
    // Ingen henger igjen i «venter på vei», og ingen har gått ut i vannet
    for (auto& a : s.agents()) CHECK(a.state != AgentState::WaitingForPath);
    CHECK(!on_impassable(s));
}

static void test_settlement_little_land() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(400, 400);
    for (int y = 0; y < 400; ++y)
        for (int x = 0; x < 400; ++x)
            if (x < 140 || x >= 260 || y < 140 || y >= 260) { v.ocean(x, y) = 1; v.ground(x, y) = kGOcean; v.vegetation(x, y) = kVNone; }
    Settlement s(share(v), d, 4);
    CHECK(s.start(200, 200));
    bool bad = false;
    for (int t = 0; t < 5000; ++t) { s.step(); bad = bad || on_impassable(s); }
    CHECK(!bad);
}

static void test_calendar() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(120, 120)), d, 1);
    CHECK(s.start(60, 60));
    for (int t = 0; t < 12000; ++t) s.step();
    CHECK(s.calendar().day == 182 && s.calendar().year == 0);
    for (int t = 0; t < 12000; ++t) s.step();
    CHECK(s.calendar().day == 0 && s.calendar().year == 1);
}

static void test_settlement_performance() {
#ifdef NDEBUG
    // To identiske bosettinger i takt (deterministisk = samme arbeid per tick). Laveste tid per tick
    // filtrerer bort at operativsystemet avbryter prosessen; kravet gjelder simuleringens eget arbeid.
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    Settlement s1(v, d, 42), s2(v, d, 42);
    CHECK(s1.start(500, 500) && s2.start(500, 500));
    // Mål: nærmeste framkommelige rute i motsatt hjørne
    int gx = -1, gy = -1;
    for (int r = 0; r < 300 && gx < 0; ++r)
        for (int k = 0; k <= r && gx < 0; ++k)
            for (auto [x, y] : {std::pair{990 - k, 990 - r}, std::pair{990 - r, 990 - k}})
                if (!std::isinf(s1.cost()(x, y))) { gx = x; gy = y; break; }
    auto timed = [](Settlement& s) {
        auto t0 = std::chrono::steady_clock::now();
        s.step();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    double total = 0, worst = 0;
    int worst_t = -1;
    for (int t = 0; t < 10000; ++t) {
        if (t == 100) { s1.command_all_go(gx, gy); s2.command_all_go(gx, gy); }
        double ms = std::min(timed(s1), timed(s2));
        total += ms;
        if (ms > worst) { worst = ms; worst_t = t; }
    }
    CHECK(s1.state_hash() == s2.state_hash());
    std::printf("ytelse: snitt %.3f ms, maks %.3f ms per tick (tick %d)\n", total / 10000, worst, worst_t);
    CHECK(total / 10000 < 1.0);
    CHECK(worst < 4.0);
#endif
}

// ---- M4: bygg -----------------------------------------------------------------------
static bool contains(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }

static void test_placement() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(120, 120);
    for (int y = 20; y <= 25; ++y)
        for (int x = 20; x <= 25; ++x) set_lake(v, x, y);
    v.objects(40, 40) = make_object(kOBoulder, 3);
    for (int y = 80; y <= 82; ++y)
        for (int x = 80; x <= 82; ++x) v.slope(x, y) = 0.4f;
    v.objects(90, 30) = make_object(kOConifer, 5);
    v.objects(91, 31) = make_object(kOConifer, 9);
    v.objects(60, 60) = make_object(kODeciduous, 4);  // på startlageret
    Settlement s(share(v), d, 1);
    CHECK(s.start(60, 60));
    const int store = s.type_index("lager"), house = s.type_index("tommerhus");
    CHECK(store >= 0 && house >= 0 && s.type_index("tommerhogst") >= 0 && s.type_index("finnes-ikke") == -1);

    // Startlageret: ferdig, 30 tømmer, ryddet, og ryddingen står i endringslista
    CHECK(s.buildings().size() == 1);
    const Building& b0 = s.buildings()[0];
    CHECK(b0.type == store && b0.state == BuildingState::Done && b0.stock[0] == 30);
    CHECK(s.objects()(60, 60) == 0);
    std::vector<int> ch = s.take_object_changes();
    CHECK(contains(ch, 60 * 120 + 60));
    CHECK(s.take_object_changes().empty());
    CHECK(!std::isinf(s.cost()(b0.x + 1, b0.y + 1)));  // lageret er gangbart

    CHECK(!s.can_place(house, 21, 21));    // innsjø
    CHECK(!s.can_place(house, 39, 39));    // steinblokk
    CHECK(!s.can_place(house, 79, 79));    // for bratt
    CHECK(!s.can_place(house, 118, 118));  // utenfor kartet
    CHECK(!s.can_place(house, b0.x + 1, b0.y + 1));  // oppå lageret
    CHECK(s.can_place(house, 90, 30));     // trær på tomta er lov

    s.command_place(house, 90, 30);
    s.command_place(house, 100, 100);
    s.command_place(house, 100, 100);      // samme sted to ganger: bare ett bygg
    s.step();
    CHECK(s.buildings().size() == 3);
    int hid = s.building_at(91, 31);
    CHECK(hid >= 0 && s.buildings()[hid].type == house && s.buildings()[hid].state == BuildingState::Site);
    CHECK(std::isinf(s.cost()(90, 30)) && std::isinf(s.cost()(92, 32)));
    CHECK(s.building_at(101, 101) >= 0 && s.building_at(103, 103) == -1);

    // Et bygg oppå en nybygger: hun flyttes til en framkommelig rute
    int who = -1, wx = 0, wy = 0;
    for (size_t k = 0; k < s.agents().size() && who < 0; ++k) {
        int ax = static_cast<int>(std::floor(s.agents()[k].x)), ay = static_cast<int>(std::floor(s.agents()[k].y));
        if (s.building_at(ax, ay) < 0 && s.can_place(house, ax - 1, ay - 1)) { who = static_cast<int>(k); wx = ax; wy = ay; }
    }
    CHECK(who >= 0);
    if (who >= 0) {
        s.command_place(house, wx - 1, wy - 1);
        s.step();
        const Agent& a = s.agents()[who];
        CHECK(!std::isinf(s.cost()(static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y)))));
    }
}

static void test_timber_accounting_start() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(120, 120)), d, 1);
    CHECK(s.start(60, 60));
    CHECK(s.timber_in_world() == 30);
    CHECK(s.timber_felled() == 0);
    CHECK(s.stock_total() == 30);
    CHECK(s.ground_items().empty());
    for (size_t k = 0; k < s.agents().size(); ++k) CHECK(s.carrying(static_cast<int>(k)) == 0);
    CHECK(Settlement::timber_yield(0) == 1 && Settlement::timber_yield(7) == 1);
    CHECK(Settlement::timber_yield(8) == 2 && Settlement::timber_yield(11) == 2);
    CHECK(Settlement::timber_yield(12) == 3 && Settlement::timber_yield(15) == 3);
}

static Valley forest_valley(int n, double share, int size, uint64_t seed) {
    Valley v = make_test_valley(n, n);
    Pcg32 r(seed);
    for (size_t i = 0; i < v.objects.size(); ++i)
        if (r.uniform() < share) v.objects[i] = make_object(kOConifer, size);
    return v;
}
static int count_trees(const Grid<uint8_t>& o) {
    int n = 0;
    for (size_t i = 0; i < o.size(); ++i) n += is_tree(o[i]);
    return n;
}

static void test_woodcutting() {
    PeopleData d = test_people_data();
    Settlement s(share(forest_valley(160, 0.3, 8, 21)), d, 2);
    CHECK(s.start(60, 60));
    const int hut = s.type_index("tommerhogst");
    Grid<uint8_t> before = s.objects();
    int hx = 100, hy = 100;
    while (!s.can_place(hut, hx, hy)) ++hx;
    s.command_place(hut, hx, hy);
    s.step();
    int id = s.building_at(hx, hy);
    CHECK(id >= 0);
    s.debug_finish_building(id);
    s.command_set_workers(id, 2);
    bool books_ok = true, double_fell = false;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        books_ok = books_ok && s.timber_in_world() == 30 + s.timber_felled();
        std::set<int> felling;
        for (auto& a : s.agents())
            if (a.job.kind == JobKind::Fell && a.state == AgentState::Working) {
                if (felling.count(a.job.target)) double_fell = true;
                felling.insert(a.job.target);
            }
    }
    CHECK(books_ok);
    CHECK(!double_fell);
    int workers = 0;
    bool bad_worker = false;
    for (size_t k = 0; k < s.people().size(); ++k)
        if (s.workplace(static_cast<int>(k)) == id) { ++workers; bad_worker = bad_worker || !s.can_work(static_cast<int>(k)); }
    CHECK(workers == 2);
    CHECK(!bad_worker);
    CHECK(s.buildings()[id].workers.size() == 2);
    // Trær felt, og bare innenfor radius 40 fra bua
    int felled = 0;
    bool outside = false;
    const float cx = hx + 1.0f, cy = hy + 1.0f;
    for (int y = 0; y < 160; ++y)
        for (int x = 0; x < 160; ++x)
            if (is_tree(before(x, y)) && !is_tree(s.objects()(x, y))) {
                ++felled;
                if (std::max(std::fabs(x + 0.5f - cx), std::fabs(y + 0.5f - cy)) > 40.5f) outside = true;
            }
    std::printf("hogst: %d trær felt, lager %d, på bakken %d\n", felled, s.stock_total(), static_cast<int>(s.timber_felled() - (s.stock_total() - 30)));
    CHECK(felled >= 5);
    CHECK(!outside);
    CHECK(s.stock_total() > 30);
    CHECK(count_trees(s.objects()) < count_trees(before));
    for (auto& [i, c] : s.ground_items()) CHECK(c > 0);
    // Ta alle av jobben: ingen arbeidsplass innen kort tid, regnskapet holder
    s.command_set_workers(id, 0);
    for (int t = 0; t < 45; ++t) { s.step(); books_ok = books_ok && s.timber_in_world() == 30 + s.timber_felled(); }
    CHECK(books_ok);
    for (size_t k = 0; k < s.people().size(); ++k) CHECK(s.workplace(static_cast<int>(k)) != id);
    CHECK(s.buildings()[id].workers.empty());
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

static int chebyshev_to_rect(int x, int y, int bx, int by, int w, int h) {
    int dx = x < bx ? bx - x : (x >= bx + w ? x - (bx + w - 1) : 0);
    int dy = y < by ? by - y : (y >= by + h ? y - (by + h - 1) : 0);
    return std::max(dx, dy);
}

static void test_construction() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    const int hx = 75, hy = 60;
    v.objects(hx, hy) = make_object(kOConifer, 8);      // 2 tømmer
    v.objects(hx + 2, hy + 1) = make_object(kOConifer, 4);  // 1 tømmer (midt på siden)
    v.objects(hx + 1, hy + 1) = make_object(kOConifer, 4);  // midt i huset: må felles fra ringen
    Settlement s(share(std::move(v)), d, 3);
    CHECK(s.start(60, 60));
    const int house = s.type_index("tommerhus"), hut = s.type_index("tommerhogst");
    CHECK(s.can_place(house, hx, hy));
    s.command_place(house, hx, hy);
    int ux = 60, uy = 75;
    while (!s.can_place(hut, ux, uy)) ++ux;
    s.command_place(hut, ux, uy);
    s.step();
    const int hid = s.building_at(hx, hy), uid = s.building_at(ux, uy);
    CHECK(hid >= 0 && uid >= 0 && hid != uid);
    if (hid < 0 || uid < 0) return;
    s.command_set_workers(uid, 2);
    bool books_ok = true, over = false;
    int t = 0;
    for (; t < 6000; ++t) {
        s.step();
        books_ok = books_ok && s.timber_in_world() == 30 + s.timber_felled();
        for (const Building& b : s.buildings()) {
            const BuildingType& ty = s.building_types()[b.type];
            if (b.state == BuildingState::Site && b.timber_delivered + b.timber_reserved > ty.cost_timber) over = true;
        }
        if (s.buildings()[hid].state == BuildingState::Done && s.buildings()[uid].state == BuildingState::Done) break;
    }
    std::printf("bygging: ferdig etter %d tick, felt %lld\n", t, static_cast<long long>(s.timber_felled()));
    CHECK(books_ok);
    CHECK(!over);
    const Building& h = s.buildings()[hid];
    CHECK(h.state == BuildingState::Done);
    CHECK(s.buildings()[uid].state == BuildingState::Done);
    CHECK(h.timber_delivered == 20);
    CHECK(s.timber_felled() == 4);
    for (int y = hy; y < hy + 3; ++y)
        for (int x = hx; x < hx + 3; ++x) CHECK(!is_tree(s.objects()(x, y)));
    for (auto& [i, c] : s.ground_items()) CHECK(chebyshev_to_rect(i % 160, i / 160, hx, hy, 3, 3) > 0);
    CHECK(h.household >= 0);
    if (h.household >= 0) {
        const Household& hh = s.households()[h.household];
        CHECK(chebyshev_to_rect(hh.home_x, hh.home_y, hx, hy, 3, 3) == 1);
        for (const Household& o : s.households()) if (o.id < hh.id) CHECK(o.home_x != hh.home_x || o.home_y != hh.home_y);
    }
    // Ferdig tømmerhogst får arbeidere uten test-kroken
    for (int k = 0; k < 100; ++k) s.step();
    CHECK(s.buildings()[uid].workers.size() == 2);
}

// M4-tester med et lite lager uten mat: ingen varer ved start, og ingen blir sultne
static SettlementParams no_needs_params() {
    SettlementParams p;
    p.start_goods = {0, 0, 0};
    p.hunger_days = 1e9f;
    p.sickness = false;   // M51: syke arbeider ikke
    p.predators = false;  // M52
    p.holidays = false;   // M55: fridager stopper arbeidet
    p.tracks = false;   // M60: stiene endrer hvor lenge turene tar; de har egne tester
    p.drover_days = 0;  // M73: kjøpte dyr står i fjøset straks (driftekaren har egen test)
    return p;
}

static void test_empty_store() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 40, 900};
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 4, p);
    CHECK(s.start(60, 60));
    const int house = s.type_index("tommerhus");
    CHECK(s.can_place(house, 75, 60));
    s.command_place(house, 75, 60);
    bool hauled = false;
    for (int t = 0; t < 2000; ++t) {
        s.step();
        for (auto& a : s.agents()) hauled = hauled || a.job.kind == JobKind::HaulToSite;
    }
    const int hid = s.building_at(75, 60);
    CHECK(hid >= 0);
    if (hid < 0) return;
    CHECK(s.buildings()[hid].state == BuildingState::Site);
    CHECK(s.buildings()[hid].timber_delivered == 0);
    CHECK(!hauled);
    CHECK(s.tick() == 2000);
}

static void test_full_store() {
    PeopleData d = test_people_data();
    std::vector<BuildingType> types = default_building_types();
    for (BuildingType& t : types)
        if (t.id == "lager") { t.w = 2; t.h = 2; t.capacity_per_tile = 4; }  // 16 vektenheter: plass til 4 tømmer
    SettlementParams p = no_needs_params();
    Settlement s(share(forest_valley(160, 0.3, 4, 21)), d, types, 5, p);
    CHECK(s.start(60, 60));
    const int hut = s.type_index("tommerhogst");
    int hx = 100, hy = 100;
    while (!s.can_place(hut, hx, hy)) ++hx;
    s.command_place(hut, hx, hy);
    s.step();
    const int id = s.building_at(hx, hy);
    CHECK(id >= 0);
    if (id < 0) return;
    s.debug_finish_building(id);
    s.command_set_workers(id, 4);
    bool books_ok = true, spinning = false;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        books_ok = books_ok && s.timber_in_world() == s.timber_felled();
        if (t >= 2500)
            for (auto& a : s.agents())
                spinning = spinning || a.job.kind == JobKind::PickupGround || a.job.kind == JobKind::Deliver;
    }
    int ground = 0;
    for (auto& [i, c] : s.ground_items()) ground += c;
    std::printf("fullt lager: lager %d, bakken %d, felt %lld\n", s.stock_total(), ground, static_cast<long long>(s.timber_felled()));
    CHECK(books_ok);
    CHECK(s.stock_total() == 4);
    CHECK(s.timber_felled() > 4);
    CHECK(ground == s.timber_felled() - 4);
    CHECK(!spinning);
}

static void test_blocked_path() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(170, 160)), d, 6);
    CHECK(s.start(20, 80));
    s.command_all_go(150, 80);
    const int house = s.type_index("tommerhus");
    std::vector<char> done(s.agents().size(), 0);
    bool on_inf = false;
    for (int t = 0; t < 3000; ++t) {
        if (t == 30) {
            int x = 34;
            while (!s.can_place(house, x, 79)) ++x;
            s.command_place(house, x, 79);
        }
        s.step();
        for (size_t k = 0; k < s.agents().size(); ++k) {
            const Agent& a = s.agents()[k];
            if (std::isinf(s.cost()(static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y))))) on_inf = true;
            if (t > 31 && a.state == AgentState::Idle) done[k] = 1;
        }
    }
    CHECK(!on_inf);
    for (char c : done) CHECK(c);
}

static void test_unreachable_site() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    for (int y = 100; y < 113; ++y)
        for (int x = 100; x < 113; ++x)
            if (x < 103 || x >= 110 || y < 103 || y >= 110) set_lake(v, x, y);  // holme 7×7
    SettlementParams p;
    p.min_region = 1;
    Settlement s(share(std::move(v)), d, default_building_types(), 7, p);
    CHECK(s.start(60, 60));
    const int house = s.type_index("tommerhus");
    CHECK(s.can_place(house, 105, 105));
    s.command_place(house, 105, 105);
    s.step();
    const int sid = s.building_at(105, 105);
    CHECK(sid >= 0);
    if (sid < 0) return;
    int jobs = 0, first_marked = -1;
    std::vector<char> had(s.agents().size(), 0);
    for (int t = 0; t < 4000; ++t) {
        s.step();
        if (first_marked < 0 && s.unreachable(s.buildings()[sid])) first_marked = t;
        for (size_t k = 0; k < s.agents().size(); ++k) {
            const Job& j = s.agents()[k].job;
            char now = j.kind != JobKind::None && j.dest_building == sid;
            if (now && !had[k]) ++jobs;
            had[k] = now;
        }
    }
    std::printf("utilgjengelig tomt: merket ved tick %d, %d jobber mot den\n", first_marked, jobs);
    CHECK(first_marked >= 0 && first_marked < 100);
    CHECK(jobs <= 4000 / 2000 + 2);
    CHECK(s.buildings()[sid].state == BuildingState::Site);
}

static void test_work_performance() {
#ifdef NDEBUG
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    Settlement s1(v, d, 42), s2(v, d, 42);
    CHECK(s1.start(500, 500) && s2.start(500, 500));
    auto timed = [](Settlement& s) {
        auto t0 = std::chrono::steady_clock::now();
        s.step();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    double total = 0, worst = 0;
    int worst_t = -1;
    for (int t = 0; t < 10000; ++t) {
        work_commands({&s1, &s2}, t, s1.origin_x(), s1.origin_y(), 2, 2, 4);
        double ms = std::min(timed(s1), timed(s2));
        total += ms;
        if (ms > worst) { worst = ms; worst_t = t; }
    }
    int done = 0;
    for (const Building& b : s1.buildings()) done += b.state == BuildingState::Done;
    CHECK(s1.state_hash() == s2.state_hash());
    std::printf("ytelse med arbeid: snitt %.3f ms, maks %.3f ms (tick %d), %d/%d bygg ferdige, felt %lld\n", total / 10000, worst,
                worst_t, done, static_cast<int>(s1.buildings().size()), static_cast<long long>(s1.timber_felled()));
    CHECK(s1.buildings().size() == 5);
    CHECK(total / 10000 < 1.0);
    CHECK(worst < 4.0);
#endif
}

// Ytelse med mange folk: 300 nybyggere med fire tømmerhogster og seks hus (PORTING punkt 10)
static void test_crowd_performance() {
#ifdef NDEBUG
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    SettlementParams sp;
    sp.settler_count = 300;
    Settlement s(v, d, 42, sp);
    CHECK(s.start(500, 500));
    double total = 0, worst = 0;
    int worst_t = -1;
    const int n = 6000;
    for (int t = 0; t < n; ++t) {
        work_commands({&s}, t, s.origin_x(), s.origin_y(), 4, 6, 4);
        auto t0 = std::chrono::steady_clock::now();
        s.step();
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        total += ms;
        if (ms > worst) { worst = ms; worst_t = t; }
    }
    std::printf("ytelse med %d folk: snitt %.3f ms, maks %.3f ms (tick %d)\n", static_cast<int>(s.agents().size()), total / n,
                worst, worst_t);
    CHECK(total / n < 2.0);
#endif
}

// I1: en tømmerhogger feller det siste treet på en lagertomt → lageret blir ferdig
static void test_store_finished_by_woodcutter() {
    PeopleData d = test_people_data();
    Settlement s(share(forest_valley(160, 0.02, 4, 31)), d, 8);
    CHECK(s.start(60, 60));
    const int hut = s.type_index("tommerhogst"), store = s.type_index("lager");
    int hx = 100, hy = 100;
    while (!s.can_place(hut, hx, hy)) ++hx;
    s.command_place(hut, hx, hy);
    s.step();
    const int id = s.building_at(hx, hy);
    s.debug_finish_building(id);
    s.command_set_workers(id, 1);
    int sid = -1;
    for (int t = 0; t < 4000 && sid < 0; ++t) {
        s.step();
        for (const Agent& a : s.agents()) {
            if (sid >= 0 || a.job.kind != JobKind::Fell) continue;
            int tx = a.job.target % 160, ty = a.job.target / 160;
            for (int oy = 0; oy < 6 && sid < 0; ++oy)
                for (int ox = 0; ox < 6 && sid < 0; ++ox) {
                    int x = tx - ox, y = ty - oy, trees = 0;
                    if (!s.can_place(store, x, y)) continue;
                    for (int yy = y; yy < y + 6; ++yy)
                        for (int xx = x; xx < x + 6; ++xx) trees += is_tree(s.objects()(xx, yy));
                    if (trees != 1) continue;
                    s.command_place(store, x, y);
                    s.step();
                    sid = s.building_at(x, y);
                }
        }
    }
    CHECK(sid >= 0);
    if (sid < 0) return;
    for (int t = 0; t < 3000 && s.buildings()[sid].state != BuildingState::Done; ++t) s.step();
    CHECK(s.buildings()[sid].state == BuildingState::Done);
}

// I2: stokker under et nytt bygg flyttes ut, så de kan hentes
static void test_logs_moved_out_of_building() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    std::vector<BuildingType> types = default_building_types();
    for (BuildingType& t : types)
        if (t.id == "lager") { t.w = 2; t.h = 2; t.capacity_per_tile = 4; }  // fullt fort: stokker blir liggende
    Settlement s(share(forest_valley(160, 0.3, 4, 21)), d, types, 9, p);
    CHECK(s.start(60, 60));
    const int hut = s.type_index("tommerhogst"), house = s.type_index("tommerhus");
    int hx = 100, hy = 100;
    while (!s.can_place(hut, hx, hy)) ++hx;
    s.command_place(hut, hx, hy);
    s.step();
    const int id = s.building_at(hx, hy);
    s.debug_finish_building(id);
    s.command_set_workers(id, 4);
    for (int t = 0; t < 1500; ++t) s.step();
    int hid = -1, bx = 0, by = 0;
    for (auto& [tile, c] : s.ground_items()) {
        int px = tile % 160, py = tile / 160;
        for (int oy = 0; oy < 3 && hid < 0; ++oy)
            for (int ox = 0; ox < 3 && hid < 0; ++ox)
                if (s.can_place(house, px - ox, py - oy)) {
                    bx = px - ox;
                    by = py - oy;
                    s.command_place(house, bx, by);
                    s.step();
                    hid = s.building_at(bx, by);
                }
        if (hid >= 0) break;
    }
    CHECK(hid >= 0);
    if (hid < 0) return;
    CHECK(s.timber_in_world() == s.timber_felled());
    for (auto& [tile, c] : s.ground_items())
        CHECK(chebyshev_to_rect(tile % 160, tile / 160, bx, by, 3, 3) > 0);
}

// I3: en nybygger som skyves ut av et nytt bygg, havner i samme område, og byggingen stopper ikke
static void test_displaced_stays_in_region() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    // L-formet vann: ruta på skrå nordvest for huset (74, 59) ligger i et annet område
    for (int x = 75; x < 160; ++x) set_lake(v, x, 59);
    for (int y = 60; y < 160; ++y) set_lake(v, 74, y);
    SettlementParams p;
    p.min_region = 1000;  // sørøst-området er 85 × 100 ruter
    Settlement s(share(std::move(v)), d, default_building_types(), 10, p);
    CHECK(s.start(110, 100));
    const int house = s.type_index("tommerhus");
    CHECK(s.can_place(house, 75, 60));
    s.command_all_go(75, 60);
    bool there = false;
    for (int t = 0; t < 3000 && !there; ++t) {
        s.step();
        for (const Agent& a : s.agents())
            there = there || (static_cast<int>(std::floor(a.x)) == 75 && static_cast<int>(std::floor(a.y)) == 60);
    }
    CHECK(there);
    s.command_place(house, 75, 60);
    s.step();
    const int hid = s.building_at(75, 60);
    CHECK(hid >= 0);
    if (hid < 0) return;
    for (const Agent& a : s.agents()) CHECK(a.x >= 75.0f && a.y >= 60.0f);  // ingen over vannet
    for (int t = 0; t < 6000 && s.buildings()[hid].state != BuildingState::Done; ++t) s.step();
    CHECK(s.buildings()[hid].state == BuildingState::Done);
}

// ---- M5: kalender, behov, åker, ved ---------------------------------------------------
static int64_t tick_for_day(int day) { return (static_cast<int64_t>(day) * kTicksPerYear + 364) / 365; }

static void test_seasons() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(120, 120);
    v.t_winter = GridF(120, 120, -10.f);
    Settlement s(share(v), d, 1);
    CHECK(s.start(60, 60));
    CHECK(s.season() == Season::Spring && s.day_of_year() == 0 && s.cold() == 0.f);
    CHECK(std::fabs(s.base_cold() - 1.f) < 1e-5f);
    struct Case { int day; Season season; float cold; };
    const Case cases[] = {{59, Season::Spring, 0}, {60, Season::Summer, 0}, {149, Season::Summer, 0},
                          {150, Season::Autumn, 0}, {179, Season::Autumn, 0}, {180, Season::Autumn, 0.5f},
                          {209, Season::Autumn, 0.5f}, {210, Season::Winter, 1}, {364, Season::Winter, 1}};
    for (const Case& c : cases) {
        s.debug_set_tick(tick_for_day(c.day));
        CHECK(s.day_of_year() == c.day);
        CHECK(s.season() == c.season);
        CHECK(std::fabs(s.cold() - c.cold) < 1e-5f);
    }
    s.debug_set_tick(kTicksPerYear + tick_for_day(0));
    CHECK(s.day_of_year() == 0 && s.season() == Season::Spring && s.calendar().year == 1);
    CHECK(std::fabs(s.ticks_per_day() - 24000.0 / 365) < 1e-9);
    // Mild dal: ingen kulde
    Valley m = make_test_valley(120, 120);
    m.t_winter = GridF(120, 120, 2.f);
    Settlement w(share(m), d, 1);
    CHECK(w.start(60, 60));
    for (int day = 0; day < 365; day += 5) {
        w.debug_set_tick(tick_for_day(day));
        CHECK(w.cold() == 0.f);
    }
}

// Varer og vektet lager: tømmer 4, ved 2, korn 1 per enhet; 40 enheter per rute
static std::vector<BuildingType> small_store_types() {
    std::vector<BuildingType> types = default_building_types();
    for (BuildingType& t : types)
        if (t.id == "lager") { t.w = 2; t.h = 2; }  // 4 ruter × 40 = 160 enheter
    return types;
}

static void test_goods_store() {
    PeopleData d = test_people_data();
    CHECK(default_goods().size() == kGoodCount);
    CHECK(default_goods()[0].id == "tommer" && default_goods()[0].weight == 4 && default_goods()[0].carry == 1);
    CHECK(default_goods()[1].id == "ved" && default_goods()[1].weight == 2 && default_goods()[1].carry == 4);
    CHECK(default_goods()[2].id == "korn" && default_goods()[2].weight == 1 && default_goods()[2].carry == 5);
    Settlement s(share(make_test_valley(120, 120)), d, 1);
    CHECK(s.start(60, 60));
    CHECK((s.stock_totals() == Goods{30, 40, 900}));
    CHECK(s.stock_total() == 30);
    CHECK(s.books_ok());
    const Building& b0 = s.buildings()[0];
    CHECK(s.store_free(b0) == 1440 - (30 * 4 + 40 * 2 + 900));
    for (int g = 0; g < kGoodCount; ++g) CHECK(s.goods_in_world(static_cast<Good>(g)) == s.stock_totals()[g]);

    // Lager fullt av tømmer: tømmerhoggerne kan ikke levere, stokkene blir på bakken
    SettlementParams p = no_needs_params();
    p.start_goods = {40, 0, 0};
    Settlement f(share(forest_valley(160, 0.3, 4, 21)), d, small_store_types(), 5, p);
    CHECK(f.start(60, 60));
    CHECK(f.store_free(f.buildings()[0]) == 0);
    const int hut = f.type_index("tommerhogst");
    int hx = 100, hy = 100;
    while (!f.can_place(hut, hx, hy)) ++hx;
    f.command_place(hut, hx, hy);
    f.step();
    const int id = f.building_at(hx, hy);
    f.debug_finish_building(id);
    f.command_set_workers(id, 2);
    bool books = true;
    for (int t = 0; t < 1500; ++t) { f.step(); books = books && f.books_ok(); }
    CHECK(books);
    CHECK(f.stock_totals()[0] == 40);
    CHECK(f.timber_felled() > 0);
    CHECK(f.goods_in_world(Good::Timber) == 40 + f.timber_felled());

    // Lager nesten fullt av korn: 10 enheter ledig gir plass til 2 tømmer (reservert inn teller med)
    p.start_goods = {0, 0, 150};
    p.grain_spoil_per_day = 0;  // M8: eksakte kornmengder
    Settlement g(share(forest_valley(160, 0.3, 4, 21)), d, small_store_types(), 5, p);
    CHECK(g.start(60, 60));
    CHECK(g.store_free(g.buildings()[0]) == 10);
    g.command_place(hut, hx, hy);
    g.step();
    g.debug_finish_building(g.building_at(hx, hy));
    g.command_set_workers(g.building_at(hx, hy), 4);
    bool over = false;
    books = true;
    for (int t = 0; t < 2000; ++t) {
        g.step();
        books = books && g.books_ok();
        over = over || g.store_free(g.buildings()[0]) < 0;
    }
    std::printf("vektet lager: tømmer %d, korn %d, ledig %d\n", g.stock_totals()[0], g.stock_totals()[2], g.store_free(g.buildings()[0]));
    CHECK(books);
    CHECK(!over);
    CHECK(g.stock_totals()[0] == 2 && g.stock_totals()[2] == 150);
    CHECK(g.store_free(g.buildings()[0]) == 2);
}

// Spising: sultne går til lageret og spiser ett korn hver
static void test_eating() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 11);
    CHECK(s.start(80, 80));
    for (int t = 0; t < 50; ++t) s.step();
    const int grain0 = s.stock_totals()[gi(Good::Grain)];
    for (size_t k = 0; k < s.people().size(); ++k) s.debug_set_needs(static_cast<int>(k), Needs{0.7f, 1.f, 1.f});
    // Den som spiser tidlig blir sulten igjen etter 4 dager (≈ 263 tick): tell hvem som har spist minst én gang
    std::vector<char> ate(s.people().size(), 0);
    bool books = true;
    int t = 0;
    for (; t < 600; ++t) {
        s.step();
        books = books && s.books_ok();
        for (size_t k = 0; k < ate.size(); ++k) ate[k] = ate[k] || s.needs()[k].hunger < 0.1f;
        if (std::count(ate.begin(), ate.end(), 1) == 50) break;
    }
    std::printf("spising: alle har spist etter %d tick, %lld korn spist\n", t, static_cast<long long>(s.consumed(Good::Grain)));
    CHECK(t < 600);
    CHECK(books);
    CHECK(s.alive_count() == 50);
    CHECK(s.consumed(Good::Grain) >= 50);
    CHECK(s.stock_totals()[gi(Good::Grain)] == grain0 - s.consumed(Good::Grain));
}

// Et spisesøk som mislykkes stenger ikke lageret for de andre, og hun prøver ikke igjen hvert tick
static void test_eat_path_fails() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.job_max_expansions = 3;  // alle søk lenger enn et par ruter mislykkes
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 15, p);
    CHECK(s.start(80, 80));
    for (int t = 0; t < 300; ++t) s.step();  // de vandrer ut fra lageret
    for (size_t k = 0; k < s.people().size(); ++k) s.debug_set_needs(static_cast<int>(k), Needs{0.7f, 1.f, 1.f});
    int starts = 0;
    std::vector<char> was(s.agents().size(), 0);
    for (int t = 0; t < 400; ++t) {
        s.step();
        for (size_t k = 0; k < was.size(); ++k) {
            char now = s.agents()[k].job.kind == JobKind::Eat;
            if (now && !was[k]) ++starts;
            was[k] = now;
        }
    }
    std::printf("mislykket spisesøk: %d forsøk på 400 tick\n", starts);
    CHECK(!s.unreachable(s.buildings()[0]));
    CHECK(starts <= 50 * 4);
}

// Sult: uten korn dør alle av sult etter (1 − startsult) × hunger_days + starve_days dager
// M5-tester av sult og kulde: alle sulter og fryser like fort (M6-faktorer for barn og egenskaper av)
static SettlementParams uniform_needs(SettlementParams p) {
    p.child_hunger_factor = 1.f;
    p.frugal_factor = 1.f;
    p.healthy_factor = 1.f;
    p.fertility_per_year = 0.f;
    p.old_age_base = 0.f;
    p.sickness = false;   // M51: dødsårsakene skal være sult og kulde
    p.holidays = false;   // M55: julemat og juleøl
    return p;
}

static void test_starvation() {
    PeopleData d = test_people_data();
    SettlementParams p = uniform_needs(SettlementParams{});
    p.start_goods = {30, 40, 0};
    const int earliest = static_cast<int>(p.hunger_days * (1 - p.start_hunger_max) + p.starve_days) - 1;
    const int latest = static_cast<int>(p.hunger_days + p.starve_days) + 2;
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 12, p);
    CHECK(s.start(80, 80));
    int first = -1, last = -1, deaths = 0;
    bool hunger_only = true;
    while (s.tick() < tick_for_day(latest + 5) && !s.game_over()) {
        s.step();
        for (const Event& e : s.take_events())
            if (e.kind == EventKind::Death) {
                ++deaths;
                if (first < 0) first = s.day_of_year();
                last = s.day_of_year();
                hunger_only = hunger_only && s.people()[e.a].death_cause == DeathCause::Hunger;
            }
    }
    std::printf("sult: første død dag %d, siste dag %d, %d døde\n", first, last, deaths);
    CHECK(s.game_over());
    CHECK(s.alive_count() == 0);
    CHECK(deaths == 50);
    CHECK(first >= earliest);
    CHECK(last < latest);
    CHECK(hunger_only);
    for (const Person& pr : s.people()) CHECK(pr.dead && pr.death_tick >= 0);
    for (const Agent& a : s.agents()) CHECK(a.state == AgentState::Dead);
    CHECK(s.books_ok());
}

// Kulde: en kald dal uten hus dreper alle i begynnelsen av vinteren
static void test_freezing() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, -10.f);
    Settlement s(share(v), d, 13, uniform_needs(SettlementParams{}));
    CHECK(s.start(80, 80));
    s.debug_set_tick(tick_for_day(205));
    // Kulden dreper; den som også har gått sulten i 10 dager, dør av «sult og kulde»
    int cold = 0, both = 0, other = 0;
    while (s.day_of_year() < 230 && !s.game_over()) {
        s.step();
        for (const Event& e : s.take_events())
            if (e.kind == EventKind::Death) {
                DeathCause c = s.people()[e.a].death_cause;
                (c == DeathCause::Cold ? cold : c == DeathCause::Both ? both : other) += 1;
            }
    }
    std::printf("kulde: alle døde innen dag %d (%d kulde, %d sult og kulde)\n", s.day_of_year(), cold, both);
    CHECK(s.game_over());
    CHECK(other == 0);
    CHECK(cold > both);
    CHECK(s.books_ok());
}

// Død midt i en jobb: ingen reservasjon lekker, ingen arbeidsplass holdes, regnskapet stemmer
static void test_death_mid_job() {
    PeopleData d = test_people_data();
    Settlement s(share(forest_valley(160, 0.2, 8, 41)), d, 14);
    CHECK(s.start(60, 60));
    const int hut = s.type_index("tommerhogst"), house = s.type_index("tommerhus");
    auto [hx, hy] = find_place(s, hut, 80, 80);
    s.command_place(hut, hx, hy);
    auto [ux, uy] = find_place(s, house, 70, 50);
    s.command_place(house, ux, uy);
    s.step();
    const int id = s.building_at(hx, hy);
    s.debug_finish_building(id);
    s.command_set_workers(id, 4);
    for (int t = 0; t < 700; ++t) s.step();
    std::set<int> kinds;
    for (const Agent& a : s.agents()) kinds.insert(static_cast<int>(a.job.kind));
    std::printf("død midt i jobb: %d ulike jobber, %d reservasjoner\n", static_cast<int>(kinds.size()), s.reservation_count());
    CHECK(kinds.size() >= 3);
    for (size_t k = 0; k < s.people().size(); ++k) {
        s.kill(static_cast<int>(k), DeathCause::Cold);
        CHECK(s.books_ok());
    }
    s.step();
    CHECK(s.game_over());
    CHECK(s.books_ok());
    CHECK(s.reservation_count() == 0);
    for (const Building& b : s.buildings()) {
        CHECK(b.timber_reserved == 0 && b.stock_reserved_in == 0);
        for (int g = 0; g < kGoodCount; ++g) CHECK(b.stock_reserved_out[g] == 0);
        CHECK(b.workers.empty());
    }
    for (size_t k = 0; k < s.people().size(); ++k) CHECK(s.workplace(static_cast<int>(k)) == -1);
    for (int t = 0; t < 100; ++t) s.step();  // døde gjør ingenting
    CHECK(s.reservation_count() == 0);
}

// ---- M5: åker ----------------------------------------------------------------------
static int count_tiles(const Building& b, FieldTile t) { return static_cast<int>(std::count(b.field.begin(), b.field.end(), t)); }
static int count_reserved(const Building& b) { return static_cast<int>(std::count(b.reserved_tile.begin(), b.reserved_tile.end(), 1)); }

// Ferdig åker med n arbeidere nær (x0, y0); returnerer bygg-id
static int make_field(Settlement& s, int x0, int y0, int workers) {
    const int aker = s.type_index("aker");
    auto [x, y] = find_place(s, aker, x0, y0);
    if (x < 0) return -1;
    s.command_place(aker, x, y);
    s.step();
    const int id = s.building_at(x, y);
    s.debug_finish_building(id);
    s.command_set_workers(id, workers);
    return id;
}

static void test_field_cycle() {
    PeopleData d = test_people_data();
    SettlementParams no_spoil;
    no_spoil.grain_spoil_per_day = 0;  // M8: regnestykket under teller ikke svinn
    Settlement s(share(make_test_valley(160, 160)), d, 16, no_spoil);  // grow_days 150, fertilitet 0,5
    CHECK(s.start(80, 80));
    const int fid = make_field(s, 95, 80, 4);
    CHECK(fid >= 0);
    if (fid < 0) return;
    const Building& f = s.buildings()[fid];
    CHECK(f.field.size() == 64 && f.frost_day == 170);
    const int grain0 = s.stock_totals()[gi(Good::Grain)];
    bool books = true, early = false, all_sown_by_36 = false;
    while (s.day_of_year() < 20 + 80 + 15) {
        s.step();
        books = books && s.books_ok();
        if (s.day_of_year() < 20) early = early || count_tiles(f, FieldTile::Fallow) != 64;
        if (s.day_of_year() == 36) all_sown_by_36 = count_tiles(f, FieldTile::Sown) == 64;
    }
    const int grain = s.stock_totals()[gi(Good::Grain)];
    std::printf("åker: høstet %lld korn, stakk %d, lager %d → %d, spist %lld, brakk %d\n", static_cast<long long>(s.produced(Good::Grain)),
                f.grain_stack, grain0, grain, static_cast<long long>(s.consumed(Good::Grain)), count_tiles(f, FieldTile::Fallow));
    CHECK(books);
    CHECK(!early);
    CHECK(all_sown_by_36);
    CHECK(count_tiles(f, FieldTile::Fallow) >= 48);
    CHECK(s.produced(Good::Grain) >= 64 * 8 * 3 / 4);
    CHECK(grain - grain0 >= 64 * 8 * 8 / 10 - s.consumed(Good::Grain) - f.grain_stack);
    CHECK(s.workplace(f.workers.empty() ? 0 : f.workers[0]) == fid);
}

// Frost: det som ikke er høstet på frostdagen går tapt; ingen reservasjon lekker
static void test_field_frost() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    v.grow_days = GridF(160, 160, 95.f);  // frostdag 115: så dag 20–34
    std::vector<BuildingType> types = default_building_types();
    for (BuildingType& t : types)
        if (t.id == "aker") t.harvest_ticks = 200;  // treg høsting: frosten tar noe
    Settlement s(share(v), d, types, 17);
    CHECK(s.start(80, 80));
    const int fid = make_field(s, 95, 80, 1);
    CHECK(fid >= 0);
    if (fid < 0) return;
    const Building& f = s.buildings()[fid];
    CHECK(f.frost_day == 115);
    bool books = true, late_sow = false;
    int sown_max = 0, frost_events = 0, frost_tiles = 0, harvesting_at_frost = 0;
    while (s.day_of_year() < 125) {
        const int before = s.day_of_year();
        s.step();
        books = books && s.books_ok();
        sown_max = std::max(sown_max, 64 - count_tiles(f, FieldTile::Fallow));
        if (before == 114 && s.day_of_year() == 115)
            for (const Agent& a : s.agents()) harvesting_at_frost += a.job.kind == JobKind::Harvest;
        // Ingen rute sås så sent at den ikke rekker å modnes (dag + 80 < 115)
        for (size_t k = 0; k < f.field.size(); ++k)
            late_sow = late_sow || (f.field[k] != FieldTile::Fallow && f.sow_day[k] >= 35);
        for (const Event& e : s.take_events())
            if (e.kind == EventKind::FrostLoss) { ++frost_events; frost_tiles += e.b; CHECK(e.a == fid); }
    }
    std::printf("frost: høyst %d sådd, %lld høstet korn, frosten tok %d ruter, %d høstet da frosten kom\n", sown_max,
                static_cast<long long>(s.produced(Good::Grain)), frost_tiles, harvesting_at_frost);
    CHECK(books);
    CHECK(!late_sow);
    CHECK(frost_events == 1 && frost_tiles > 0);
    CHECK(count_tiles(f, FieldTile::Sown) == 0 && count_tiles(f, FieldTile::Ripe) == 0);
    CHECK(count_reserved(f) == 0);
    CHECK(s.produced(Good::Grain) > 0);
}

static void test_field_placement() {
    PeopleData d = test_people_data();
    for (float gd : {85.f, 95.f}) {
        Valley v = make_test_valley(120, 120);
        v.grow_days = GridF(120, 120, gd);
        Settlement s(share(v), d, 1);
        CHECK(s.start(60, 60));
        const int aker = s.type_index("aker");
        CHECK(aker >= 0);
        CHECK(s.can_place(aker, 80, 80) == (gd >= 90.f));
        CHECK(s.field_ok(aker, 80, 80) == (gd >= 90.f));
        CHECK(s.can_place(s.type_index("tommerhus"), 80, 80));  // bare åkeren krever vekstsesong
    }
}

// Arbeidsplasser får folk selv om alle er opptatt med arbeidsfolk-jobber (jobben avbrytes)
static void test_assign_busy_labourers() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {300, 0, 200};  // nok tømmer til at alle bærer hele tiden
    Settlement s(share(forest_valley(160, 0.05, 4, 51)), d, default_building_types(), 22, p);
    CHECK(s.start(80, 80));
    int adults = 0;
    for (size_t k = 0; k < s.people().size(); ++k) adults += s.can_work(static_cast<int>(k));
    // Mange tomter: alle arbeidsføre er opptatt med å bære og bygge
    const int house = s.type_index("tommerhus");
    for (int k = 0; k < 6; ++k) {
        auto [x, y] = find_place(s, house, 60 + 6 * k, 60);
        s.command_place(house, x, y);
        s.step();
    }
    for (int t = 0; t < 300; ++t) s.step();
    const int fid = make_field(s, 95, 95, 4);
    for (int t = 0; t < 60; ++t) s.step();
    std::printf("travle arbeidsfolk: %d arbeidsføre, åkeren har %d arbeidere\n", adults, static_cast<int>(s.buildings()[fid].workers.size()));
    CHECK(s.buildings()[fid].workers.size() == 4);
    CHECK(s.books_ok());
    CHECK(s.reservation_count() >= 0);
}

// Åkerarbeidere uten noe å gjøre (vinter) tar arbeidsfolk-jobber og beholder plassen
static void test_field_workers_idle_in_winter() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);  // mild vinter: ingen fryser i hjel under testen
    Settlement s(share(v), d, 18);
    CHECK(s.start(80, 80));
    s.debug_set_tick(tick_for_day(250));
    const int fid = make_field(s, 95, 80, 4);
    const int house = s.type_index("tommerhus");
    auto [hx, hy] = find_place(s, house, 70, 95);
    s.command_place(house, hx, hy);
    bool labour = false;
    for (int t = 0; t < 1500; ++t) {
        s.step();
        for (int w : s.buildings()[fid].workers) {
            JobKind k = s.agents()[w].job.kind;
            labour = labour || k == JobKind::HaulToSite || k == JobKind::Build;
        }
    }
    CHECK(labour);
    CHECK(s.buildings()[fid].workers.size() == 4);
}

// ---- M5: vedskjul og oppvarming ------------------------------------------------------
// Ferdig bygg av typen id nær (x0, y0) med n arbeidere; returnerer bygg-id
static int make_done(Settlement& s, const char* id, int x0, int y0, int workers) {
    const int type = s.type_index(id);
    auto [x, y] = find_place(s, type, x0, y0);
    if (x < 0) return -1;
    s.command_place(type, x, y);
    s.step();
    const int b = s.building_at(x, y);
    s.debug_finish_building(b);
    if (workers > 0) s.command_set_workers(b, workers);
    return b;
}

static void test_firewood() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {40, 40, 900};
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 19, p);
    CHECK(s.start(80, 80));
    const int shed = make_done(s, "vedskjul", 92, 80, 2);
    CHECK(shed >= 0);
    if (shed < 0) return;
    CHECK(s.buildings()[shed].workers.empty());  // arbeidere fordeles ved neste assign
    bool books = true, over = false;
    int store_wood_max = 0;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        books = books && s.books_ok();
        const Building& b = s.buildings()[shed];
        over = over || b.firewood > s.building_types()[b.type].firewood_capacity || b.timber_in > s.building_types()[b.type].timber_capacity;
        store_wood_max = std::max(store_wood_max, s.stock_totals()[gi(Good::Firewood)]);
    }
    std::printf("vedskjul: hugget %lld ved av %lld tømmer, lager ved høyst %d, skjulet %d ved / %d tømmer\n",
                static_cast<long long>(s.produced(Good::Firewood)), static_cast<long long>(s.consumed(Good::Timber)), store_wood_max,
                s.buildings()[shed].firewood, s.buildings()[shed].timber_in);
    CHECK(books);
    CHECK(!over);
    CHECK(s.buildings()[shed].workers.size() == 2);
    CHECK(s.consumed(Good::Timber) >= 8);
    CHECK(s.produced(Good::Firewood) == 4 * s.consumed(Good::Timber));
    CHECK(store_wood_max > 40);  // ved fra skjulet er båret til lageret
}

// v0.97: fullt lager uten tømmer, stokker på bakken: vedskjulet henter dem fra bakken (før ble veden borte)
static void test_firewood_from_ground() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 40, 3000};   // lageret er fullt av korn: stokkene får ikke plass
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 19, p);
    CHECK(s.start(80, 80));
    const int shed = make_done(s, "vedskjul", 92, 80, 2);
    CHECK(shed >= 0);
    if (shed < 0) return;
    s.debug_drop_timber(100, 84, 12);
    s.debug_drop_timber(70, 90, 12);
    bool books = true, from_ground = false;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        books = books && s.books_ok();
        for (const Agent& a : s.agents())
            from_ground = from_ground || (a.job.kind == JobKind::FetchTimber && a.job.building < 0);
    }
    int ground = 0;
    for (auto& [tile, n] : s.ground_items()) ground += n;
    std::printf("vedskjul fra bakken: hugget %lld ved av %lld tømmer, %d stokker igjen på bakken\n",
                static_cast<long long>(s.produced(Good::Firewood)), static_cast<long long>(s.consumed(Good::Timber)), ground);
    CHECK(books && from_ground);
    CHECK(s.consumed(Good::Timber) >= 8 && ground < 24);
    CHECK(s.reservation_count() >= 0);
}

// Første husholdning uten hus (lavest id) og dens medlemmer
static std::vector<int> members(const Settlement& s, int household) { return s.households()[household].members; }

static void test_heating() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, -10.f);  // kulde 1: huset brenner burn_per_cold ved per dag
    Settlement s(share(v), d, 20);
    CHECK(s.start(80, 80));
    const int house = make_done(s, "tommerhus", 92, 72, 0);
    CHECK(house >= 0);
    if (house < 0) return;
    const int hh = s.buildings()[house].household;
    CHECK(hh == 0);
    s.debug_set_tick(tick_for_day(205));
    bool books = true;
    int64_t burned_215 = -1, burned_235 = -1;
    int wood_max = 0;
    while (s.day_of_year() < 260) {
        s.step();
        books = books && s.books_ok();
        wood_max = std::max(wood_max, s.buildings()[house].firewood);
        if (s.day_of_year() == 215 && burned_215 < 0) burned_215 = s.consumed(Good::Firewood);
        if (s.day_of_year() == 235 && burned_235 < 0) burned_235 = s.consumed(Good::Firewood);
    }
    int alive_hh = 0, alive_other = 0;   // M21: alive_other = levende uten hus (innerster i huset teller ikke)
    for (const Person& pr : s.people())
        if (pr.household == hh) alive_hh += !pr.dead;
        else if (s.house_of(pr.household) < 0) alive_other += !pr.dead;
    std::printf("oppvarming: brent %lld ved på 20 dager, høyst %d ved i huset, %d/%d i huset lever, %d andre lever\n",
                static_cast<long long>(burned_235 - burned_215), wood_max, alive_hh, static_cast<int>(members(s, hh).size()), alive_other);
    CHECK(books);
    CHECK(wood_max > 0 && wood_max <= 20);
    CHECK(std::llabs(burned_235 - burned_215 - std::llround(20 * SettlementParams().burn_per_cold)) <= 1);
    CHECK(alive_hh == static_cast<int>(members(s, hh).size()));
    CHECK(alive_other == 0);
    CHECK(s.household_heated(hh));
}

static void test_vacant_house() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 21);
    CHECK(s.start(80, 80));
    const int a = make_done(s, "tommerhus", 92, 72, 0), b = make_done(s, "tommerhus", 92, 86, 0);
    CHECK(a >= 0 && b >= 0);
    if (a < 0 || b < 0) return;
    CHECK(s.buildings()[a].household == 0 && s.buildings()[b].household == 1);
    // Hele husholdning 0 dør: hus a går til neste husholdning uten hus (2)
    for (int id : members(s, 0)) s.kill(id, DeathCause::Cold);
    CHECK(s.buildings()[a].household == 2);
    // Alle unntatt husholdning 2 dør: hus b blir stående tomt
    for (const Person& pr : s.people())
        if (pr.household != 2) s.kill(pr.id, DeathCause::Hunger);
    CHECK(s.buildings()[b].household == -1);
    CHECK(s.buildings()[a].household == 2);
    s.debug_set_tick(tick_for_day(200));  // høst: ved bæres til husene
    s.command_set_priority(WorkKind::Bury, kPriorityOff);   // M24: de få som er igjen skal bære ved, ikke begrave 45
    bool to_empty = false;
    for (int t = 0; t < 2000; ++t) {
        s.step();
        for (const Agent& ag : s.agents()) to_empty = to_empty || (ag.job.kind == JobKind::HaulFirewood && ag.job.dest_building == b);
    }
    std::printf("tomt hus: hus a %d ved, hus b %d ved\n", s.buildings()[a].firewood, s.buildings()[b].firewood);
    CHECK(!to_empty);
    CHECK(s.buildings()[b].firewood == 0);
    CHECK(s.buildings()[a].firewood > 0);
    CHECK(s.books_ok());
}

// ---- M5: determinisme, ytelse og et helt år --------------------------------------------
// state_hash dekker behov, døde, ønsket antall arbeidere og åkerruter – ikke bare posisjoner
static void test_hash_m5() {
    PeopleData d = test_people_data();
    auto v = share(make_test_valley(160, 160));
    // Like bosettinger med et ferdig vedskjul og en åker; change endrer bare e
    auto differs = [&](auto change) {
        Settlement e(v, d, 30), f(v, d, 30);
        CHECK(e.start(80, 80) && f.start(80, 80));
        int shed = -1, field = -1;
        for (Settlement* s : {&e, &f}) {
            shed = make_done(*s, "vedskjul", 92, 80, 0);
            field = make_field(*s, 95, 95, 0);
        }
        while (e.tick() % 20 != 7) { e.step(); f.step(); }  // ikke et tick der arbeidere fordeles
        CHECK(e.state_hash() == f.state_hash());
        change(e, shed, field);
        e.step();
        f.step();
        return e.state_hash() != f.state_hash();
    };
    CHECK(differs([](Settlement& s, int, int) { Needs n = s.needs()[3]; n.hunger += 0.01f; s.debug_set_needs(3, n); }));
    CHECK(differs([](Settlement& s, int, int) { s.kill(4, DeathCause::Hunger); }));
    CHECK(differs([](Settlement& s, int shed, int) { s.command_set_workers(shed, 1); }));
}

// Samme kommandoer til alle: tømmerhogst, åkrer og vedskjul ved tick 100, arbeidere ved tick 200, hus ved tick 1500
static void m5_commands(std::vector<Settlement*> ss, int t, int ox, int oy, int huts, int fields, int sheds, int houses) {
    auto place = [](Settlement* s, const char* id, int x0, int y0) {
        const int type = s->type_index(id);
        auto [x, y] = find_place(*s, type, x0, y0);
        if (x >= 0) s->command_place(type, x, y);
        s->step();  // plasseringen utføres før neste søk
    };
    if (t == 100)
        for (Settlement* s : ss) {
            for (int k = 0; k < huts; ++k) place(s, "tommerhogst", ox + 25 - 50 * k, oy + 25);
            for (int k = 0; k < fields; ++k) place(s, "aker", ox - 30 + 11 * k, oy + 12);
            for (int k = 0; k < sheds; ++k) place(s, "vedskjul", ox + 8 + 4 * k, oy - 8);
        }
    if (t == 200)
        for (Settlement* s : ss)
            for (const Building& b : s->buildings())
                if (s->building_types()[b.type].slots > 0) s->command_set_workers(b.id, s->building_types()[b.type].slots);
    if (t == 1500)
        for (Settlement* s : ss)
            for (int k = 0; k < houses; ++k) place(s, "tommerhus", ox - 20 + 5 * (k % 8), oy - 14 - 5 * (k / 8));
}

static void test_m5_determinism() {
    PeopleData d = test_people_data();
    auto v = share(lakes_and_trees(200, 8));
    Settlement a(v, d, 77), b(v, d, 77), c(v, d, 78);
    CHECK(a.start(100, 100) && b.start(100, 100) && c.start(100, 100));
    for (int t = 0; t < 10000; ++t) {
        m5_commands({&a, &b, &c}, t, 100, 100, 1, 2, 1, 2);
        a.step(); b.step(); c.step();
    }
    int fields = 0;
    for (const Building& bb : a.buildings()) fields += a.building_types()[bb.type].field;
    std::printf("M5-determinisme: %d bygg (%d åkrer), korn høstet %lld, ved hugget %lld, %d lever\n",
                static_cast<int>(a.buildings().size()), fields, static_cast<long long>(a.produced(Good::Grain)),
                static_cast<long long>(a.produced(Good::Firewood)), a.alive_count());
    CHECK(fields == 2);
    CHECK(a.produced(Good::Grain) > 0);
    CHECK(a.state_hash() == b.state_hash());
    CHECK(a.state_hash() != c.state_hash());
}

static void test_m5_performance() {
#ifdef NDEBUG
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    Settlement s1(v, d, 42), s2(v, d, 42);
    CHECK(s1.start(500, 500) && s2.start(500, 500));
    auto timed = [](Settlement& s) {
        auto t0 = std::chrono::steady_clock::now();
        s.step();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    double total = 0, worst = 0;
    int worst_t = -1;
    for (int t = 0; t < 10000; ++t) {
        m5_commands({&s1, &s2}, t, s1.origin_x(), s1.origin_y(), 1, 3, 1, 4);
        double ms = std::min(timed(s1), timed(s2));
        total += ms;
        if (ms > worst) { worst = ms; worst_t = t; }
    }
    CHECK(s1.state_hash() == s2.state_hash());
    std::printf("M5-ytelse: snitt %.3f ms, maks %.3f ms (tick %d), %d bygg, korn %lld, %d lever\n", total / 10000, worst, worst_t,
                static_cast<int>(s1.buildings().size()), static_cast<long long>(s1.produced(Good::Grain)), s1.alive_count());
    CHECK(s1.buildings().size() == 1 + 1 + 3 + 1 + 4);
    CHECK(total / 10000 < 1.0);
    CHECK(worst < 4.0);
#endif
}

// Et helt år i startdalen: med åkrer, vedskjul og hus overlever de fleste; uten dør mange
static void test_year_balance() {
#ifdef NDEBUG
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    double share_alive[2] = {0, 0};
    for (int run = 0; run < 2; ++run) {
        Settlement s(v, d, 42);
        CHECK(s.start(500, 500));
        const int houses = run == 0 ? static_cast<int>(s.households().size()) : 0;
        bool books = true;
        for (int t = 0; t < kTicksPerYear; ++t) {
            if (run == 0) m5_commands({&s}, t, s.origin_x(), s.origin_y(), 2, 4, 1, houses);
            s.step();
            if (t % 100 == 0) books = books && s.books_ok();
        }
        int done = 0;
        for (const Building& b : s.buildings()) done += b.state == BuildingState::Done;
        share_alive[run] = s.alive_count() / 50.0;
        std::printf("år %s: %d/50 lever, kulde %.2f, bygg %d/%d ferdige, korn høstet %lld spist %lld, ved hugget %lld brent %lld, lager %d/%d/%d\n",
                    run == 0 ? "med åker og hus" : "uten", s.alive_count(), s.base_cold(), done, static_cast<int>(s.buildings().size()),
                    static_cast<long long>(s.produced(Good::Grain)), static_cast<long long>(s.consumed(Good::Grain)),
                    static_cast<long long>(s.produced(Good::Firewood)), static_cast<long long>(s.consumed(Good::Firewood)),
                    s.stock_totals()[0], s.stock_totals()[1], s.stock_totals()[2]);
        CHECK(books);
    }
    CHECK(share_alive[0] >= 0.6);
    CHECK(share_alive[1] < 0.4);
#endif
}
// Gjennomgang: henting fra kornstakk reserverer plass i lageret, så ingen blir stående med korn
static void test_stack_haul_reserves_store() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 0, 1400};  // bare 40 enheter ledig i lageret
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 16, p);
    CHECK(s.start(80, 80));
    make_field(s, 95, 80, 4);
    int stuck_max = 0;
    while (s.day_of_year() < 200) {
        s.step();
        int stuck = 0;
        for (const Agent& a : s.agents())
            if (a.carry > 0 && a.carry_good == Good::Grain && a.job.kind != JobKind::Deliver) ++stuck;
        stuck_max = std::max(stuck_max, stuck);
        if (!s.books_ok()) { CHECK(s.books_ok()); break; }
    }
    CHECK(stuck_max <= 1);
}

// Gjennomgang: åker bak en innsjø merkes «Kan ikke nås», og arbeiderne slutter å prøve
static void test_field_unreachable() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(200, 160);
    for (int y = 0; y < 160; ++y) set_lake(v, 100, y);
    Settlement s(share(v), d, 16);
    CHECK(s.start(60, 80));
    const int aker = s.type_index("aker");
    CHECK(s.can_place(aker, 130, 80));
    s.command_place(aker, 130, 80);
    s.step();
    const int fid = s.building_at(130, 80);
    s.debug_finish_building(fid);
    s.command_set_workers(fid, 4);
    s.debug_set_tick(tick_for_day(25));
    bool marked = false;
    for (int t = 0; t < 1000 && !marked; ++t) {
        s.step();
        marked = s.unreachable(s.buildings()[fid]);
    }
    CHECK(marked);
    int sow_jobs = 0;
    for (int t = 0; t < 500; ++t) {
        s.step();
        for (int w : s.buildings()[fid].workers) sow_jobs += s.agents()[w].job.kind == JobKind::Sow;
    }
    CHECK(sow_jobs == 0);
}
// M6: grunnleggernes alder regnes i leveår (4 per spillår)
static void test_life_years() {
    PeopleData d = test_people_data();
    bool old = false;  // eldre-husholdninger trekkes tilfeldig, så se på ti bosettinger
    for (uint64_t seed = 1; seed <= 10; ++seed) {
        Pcg32 rng(seed);
        Founders f = generate_founders(d, 50, 0, rng);
        for (const Person& p : f.people) {
            double a = age_years(p, 0);
            CHECK(a >= 0 && a < 71);
            old = old || a >= 55;
        }
    }
    CHECK(old);
}

// M6: genstyrte egenskaper er uttrykt ved «aa»; egenskaper uten gen trekkes med 20 %
static void test_traits_from_genes() {
    PeopleData d = test_people_data();
    Pcg32 rng(9);
    int endurance = 0;
    const int n = 2000;
    for (int k = 0; k < n; ++k) {
        Genome g;
        for (int i = 0; i < 5; ++i) g.genes.push_back({static_cast<uint8_t>(rng.integers(0, 2)), static_cast<uint8_t>(rng.integers(0, 2))});
        std::vector<int> t = traits_from_genome(d, g, rng);
        for (int i = 0; i < 5; ++i) {
            bool has = std::find(t.begin(), t.end(), d.gene_trait[i]) != t.end();
            CHECK(has == gene_expressed(g, i));
        }
        endurance += std::find(t.begin(), t.end(), 1) != t.end();
        CHECK(std::is_sorted(t.begin(), t.end()));
    }
    CHECK(endurance >= n * 0.15 && endurance <= n * 0.25);
    CHECK(trait_index(d, "kortlivet") == 5);
    CHECK(trait_index(d, "finnes_ikke") == -1);
}

// M6: barnet får ett allel fra mor og ett fra far for hvert gen
static void test_inherit_genome() {
    Genome mo, fa;
    for (int i = 0; i < 5; ++i) {
        mo.genes.push_back(i % 2 ? std::array<uint8_t, 2>{1, 1} : std::array<uint8_t, 2>{0, 0});
        fa.genes.push_back(i % 2 ? std::array<uint8_t, 2>{0, 0} : std::array<uint8_t, 2>{1, 1});
    }
    Pcg32 rng(3);
    Genome c = inherit_genome(mo, fa, rng);
    CHECK(c.genes.size() == 5);
    CHECK((c.genes[0] == std::array<uint8_t, 2>{0, 1}));
    CHECK((c.genes[1] == std::array<uint8_t, 2>{1, 0}));
}
// ---- M6: graviditet og fødsel ----------------------------------------------------------
struct BirthSetup { int mother = -1, father = -1, house = -1; };

// Dal uten kulde: familietester går over flere år uten at noen fryser
static std::shared_ptr<const Valley> mild_valley(int w = 160, int h = 160) {
    Valley v = make_test_valley(w, h);
    v.t_winter = GridF(w, h, 2.f);
    return share(v);
}

// Bosetting der husholdning 0 (et par) har et ferdig hus; mor 25 år, far 27 år
static void keep_only(Settlement& s, std::vector<int> keep);
// M21: bare husholdning 0 lever videre, så ingen innerster deler sengene i huset
static BirthSetup birth_setup(Settlement& s, bool with_house = true) {
    BirthSetup b;
    std::vector<int> hh0;
    for (const Person& p : s.people())
        if (p.household == 0) hh0.push_back(p.id);
    keep_only(s, hh0);
    for (const Person& p : s.people())
        if (p.household == 0 && p.sex == Sex::Female && p.partner >= 0) { b.mother = p.id; b.father = p.partner; }
    if (b.mother < 0) return b;
    s.debug_set_age(b.mother, 25.5);
    s.debug_set_age(b.father, 27.5);
    if (with_house) b.house = make_done(s, "tommerhus", 92, 72, 0);
    return b;
}

static SettlementParams fertile_params() {
    SettlementParams p = no_needs_params();
    p.fertility_per_year = 50.f;  // praktisk talt sikker graviditet hver dag
    p.pair_per_year = 0.f;
    return p;
}

static std::vector<BuildingType> roomy_types(int beds) {
    std::vector<BuildingType> t = default_building_types();
    for (auto& b : t)
        if (b.housing > 0) b.beds = beds;
    return t;
}

static bool run_until_pregnant(Settlement& s, int m, int max_ticks) {
    for (int t = 0; t < max_ticks && !s.pregnant(m); ++t) s.step();
    return s.pregnant(m);
}

static void test_birth() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, roomy_types(30), 31, fertile_params());
    CHECK(s.start(80, 80));
    BirthSetup b = birth_setup(s);
    CHECK(b.mother >= 0 && b.house >= 0);
    if (b.mother < 0 || b.house < 0) return;
    CHECK(s.buildings()[b.house].household == 0);
    CHECK(run_until_pregnant(s, b.mother, 400));
    const size_t before = s.people().size();
    s.take_events();
    bool born = false;
    for (int t = 0; t < static_cast<int>(0.75 * kTicksPerLifeYear) + 10; ++t) {
        s.step();
        CHECK(s.books_ok());
        if (s.people().size() > before) { born = true; break; }
    }
    CHECK(born);
    if (!born) return;
    const Person& c = s.people().back();
    CHECK(c.mother == b.mother && c.father == b.father);
    CHECK(c.household == 0);
    CHECK(c.patronym == patronym(MaleName{s.people()[b.father].first_name, ""}, c.sex));
    CHECK(c.genome.genes.size() == 5);
    CHECK(s.agents().size() == s.people().size() && s.needs().size() == s.people().size());
    CHECK(s.life_age(c.id) == 0);
    const auto& mc = s.people()[b.mother].children;
    CHECK(std::find(mc.begin(), mc.end(), c.id) != mc.end());
    bool ev = false;
    for (const Event& e : s.take_events()) ev = ev || (e.kind == EventKind::Birth && e.a == b.mother && e.b == c.id);
    CHECK(ev);
    CHECK(!s.pregnant(b.mother));
}

static void test_no_birth_without_bed() {
    PeopleData d = test_people_data();
    {   // uten hus
        Settlement s(mild_valley(), d, roomy_types(30), 31, fertile_params());
        CHECK(s.start(80, 80));
        BirthSetup b = birth_setup(s, false);
        CHECK(!run_until_pregnant(s, b.mother, 2000));
        CHECK(s.beds_free(0) == -1);
    }
    {   // hus med 2 senger: paret fyller dem (barn i husholdningen drepes først)
        Settlement s(mild_valley(), d, roomy_types(2), 31, fertile_params());
        CHECK(s.start(80, 80));
        BirthSetup b = birth_setup(s);
        for (const Person& p : s.people())
            if (p.household == 0 && p.id != b.mother && p.id != b.father) s.kill(p.id, DeathCause::Hunger);
        CHECK(s.beds_free(0) == 0);
        CHECK(!run_until_pregnant(s, b.mother, 2000));
    }
}

static void test_beds_free() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, roomy_types(8), 31, fertile_params());
    CHECK(s.start(80, 80));
    BirthSetup b = birth_setup(s);
    int alive = 0;
    for (const Person& p : s.people()) alive += p.household == 0 && !p.dead;
    CHECK(s.beds_free(0) == 8 - alive);
    if (alive < 8 && run_until_pregnant(s, b.mother, 400)) CHECK(s.beds_free(0) == 8 - alive - 1);
}

static void test_mother_dies_pregnant() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, roomy_types(30), 31, fertile_params());
    CHECK(s.start(80, 80));
    BirthSetup b = birth_setup(s);
    CHECK(run_until_pregnant(s, b.mother, 400));
    s.kill(b.mother, DeathCause::Hunger);
    const size_t before = s.people().size();
    for (int t = 0; t < kTicksPerLifeYear; ++t) s.step();
    CHECK(s.people().size() == before);
    CHECK(s.books_ok());
}

static void test_father_dead_birth() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, roomy_types(30), 31, fertile_params());
    CHECK(s.start(80, 80));
    BirthSetup b = birth_setup(s);
    CHECK(run_until_pregnant(s, b.mother, 400));
    s.kill(b.father, DeathCause::Cold);
    const size_t before = s.people().size();
    for (int t = 0; t < kTicksPerLifeYear && s.people().size() == before; ++t) s.step();
    CHECK(s.people().size() == before + 1);
    if (s.people().size() == before + 1) {
        const Person& c = s.people().back();
        CHECK(c.father == b.father);
        CHECK(c.patronym == patronym(MaleName{s.people()[b.father].first_name, ""}, c.sex));
    }
}

static void test_single_name_list() {
    PeopleData d = test_people_data();
    d.male = {{"Olav", ""}};
    d.female = {"Ingrid"};
    Settlement s(mild_valley(), d, roomy_types(30), 31, fertile_params());
    CHECK(s.start(80, 80));
    BirthSetup b = birth_setup(s);
    const size_t before = s.people().size();
    for (int t = 0; t < 4 * kTicksPerLifeYear && s.people().size() < before + 3; ++t) s.step();
    CHECK(s.people().size() >= before + 3);
}
// ---- M6: partnere og flytting ----------------------------------------------------------
static SettlementParams pairing_params() {
    SettlementParams p = no_needs_params();
    p.pair_per_year = 1000.f;  // gifter seg første dag det finnes en kandidat
    p.fertility_per_year = 0.f;
    return p;
}

// Drep alle unntatt keep
static void keep_only(Settlement& s, std::vector<int> keep) {
    for (const Person& p : s.people())
        if (!p.dead && std::find(keep.begin(), keep.end(), p.id) == keep.end()) s.kill(p.id, DeathCause::Hunger);
}

// Mor i husholdning 0 og far i husholdning 1 (ulike, ubeslektede grunnleggere)
static std::pair<int, int> woman_and_man(const Settlement& s) {
    int w = -1, m = -1;
    for (const Person& p : s.people()) {
        if (w < 0 && p.household == 0 && p.sex == Sex::Female && p.partner >= 0) w = p.id;
        if (m < 0 && p.household == 1 && p.sex == Sex::Male) m = p.id;
    }
    return {w, m};
}

static bool married(const Settlement& s, int a, int b) {
    return s.people()[a].partner == b && s.people()[b].partner == a;
}

static void test_marriage() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 41, pairing_params());
    CHECK(s.start(80, 80));
    auto [w, m] = woman_and_man(s);
    CHECK(w >= 0 && m >= 0);
    if (w < 0 || m < 0) return;
    keep_only(s, {w, m});
    s.debug_set_age(w, 25);
    s.debug_set_age(m, 28);
    CHECK(s.unmarried(w) && s.unmarried(m));
    s.take_events();
    for (int t = 0; t < 200 && !married(s, w, m); ++t) {
        s.step();
        CHECK(s.books_ok());
    }
    CHECK(married(s, w, m));
    CHECK(s.people()[w].household == s.people()[m].household);
    CHECK(s.people()[w].household == 1);  // ingen hus: hun flytter til ham
    const auto& mem = s.households()[1].members;
    CHECK(std::find(mem.begin(), mem.end(), w) != mem.end());
    const auto& old = s.households()[0].members;
    CHECK(std::find(old.begin(), old.end(), w) == old.end());
    bool ev = false;
    for (const Event& e : s.take_events()) ev = ev || (e.kind == EventKind::Marriage && e.a == w && e.b == m);
    CHECK(ev);
}

static void test_marriage_vacant_house() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 41, pairing_params());
    CHECK(s.start(80, 80));
    auto [w, m] = woman_and_man(s);
    keep_only(s, {w, m});
    s.debug_set_age(w, 25);
    s.debug_set_age(m, 28);
    const int h1 = make_done(s, "tommerhus", 92, 72, 0), h2 = make_done(s, "tommerhus", 92, 86, 0),
              h3 = make_done(s, "tommerhus", 66, 72, 0);
    CHECK(h1 >= 0 && h2 >= 0 && h3 >= 0);
    if (h3 < 0) return;
    CHECK(s.buildings()[h3].household == -1);
    const int new_h = static_cast<int>(s.households().size());
    for (int t = 0; t < 200 && !married(s, w, m); ++t) s.step();
    CHECK(married(s, w, m));
    CHECK(s.people()[w].household == new_h && s.people()[m].household == new_h);
    // M21: hun og han bodde i h1 (han som innerst); de nygifte tar det første ledige huset, og h1 blir ledig
    const int nh = s.house_of(new_h);
    CHECK(nh == h2 || nh == h3);
    for (int h : {h1, h2, h3})
        if (h != nh) CHECK(s.buildings()[h].household == -1 && s.buildings()[h].lodgers.empty());
}

// Slektsregelen på et lite tre: besteforeldre 0+1, barna 2 og 3 (søsken), 2+4 får 6, 3+5 får 7 (søskenbarn)
static void test_kin_rules() {
    std::vector<Person> ps(8);
    for (int i = 0; i < 8; ++i) ps[i].id = i;
    auto child = [&](int c, int f, int m) { ps[c].father = f; ps[c].mother = m; };
    child(2, 0, 1);
    child(3, 0, 1);
    child(6, 2, 4);
    child(7, 3, 5);
    CHECK(close_kin(ps, 2, 3));                       // søsken
    CHECK(close_kin(ps, 0, 2) && close_kin(ps, 2, 0)); // forelder
    CHECK(close_kin(ps, 0, 6) && close_kin(ps, 6, 1)); // besteforelder
    CHECK(close_kin(ps, 3, 6) && close_kin(ps, 6, 3)); // onkel/tante og nevø/niese
    CHECK(close_kin(ps, 2, 7) && close_kin(ps, 7, 2));
    CHECK(!close_kin(ps, 6, 7));                      // søskenbarn kan gifte seg
    CHECK(!close_kin(ps, 4, 5) && !close_kin(ps, 4, 3)); // inngiftede er ikke slekt
}

static void test_no_close_kin() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 41, pairing_params());
    CHECK(s.start(80, 80));
    int bro = -1, sis = -1, mother = -1;
    for (const Household& h : s.households()) {
        int b = -1, g = -1;
        for (int id : h.members) {
            const Person& p = s.people()[id];
            if (p.mother < 0) continue;
            if (p.sex == Sex::Male && b < 0) b = id;
            if (p.sex == Sex::Female && g < 0) g = id;
        }
        if (b >= 0 && g >= 0) { bro = b; sis = g; mother = s.people()[b].mother; break; }
    }
    CHECK(bro >= 0);
    if (bro < 0) return;
    CHECK(s.close_kin(bro, sis) && s.close_kin(sis, bro));
    CHECK(s.close_kin(mother, bro) && s.close_kin(bro, mother));
    auto [w, m] = woman_and_man(s);
    CHECK(!s.close_kin(w, m));
    // SPEK-M72: slektslinja gir samme svar som regelen på indeksene, også med tre ledd og søskenbarn
    const int n = static_cast<int>(s.people().size());
    for (int k = 0; k < n; ++k) {   // lager flere ledd: de siste ti får foreldre blant de andre barna
        if (k < n - 10) continue;
        auto pick = [&](int from, Sex sex) {
            for (int i = 0; i < n - 10; ++i)
                if (s.people()[(from + i) % (n - 10)].sex == sex) return (from + i) % (n - 10);
            return -1;
        };
        s.debug_person(k).mother = pick(k * 7, Sex::Female);
        s.debug_person(k).father = pick(k * 5 + 3, Sex::Male);
    }
    int kin = 0;
    for (int a = 0; a < n; ++a)
        for (int b = 0; b < n; ++b) {
            CHECK(s.close_kin(a, b) == close_kin(s.people(), a, b));
            kin += a < b && s.close_kin(a, b);
        }
    CHECK(kin > 20);
    // Bror og søster som eneste ugifte voksne: gifter seg aldri
    keep_only(s, {bro, sis});
    s.debug_set_age(bro, 22);
    s.debug_set_age(sis, 20);
    for (int t = 0; t < 2000; ++t) s.step();
    CHECK(s.people()[bro].partner < 0 && s.people()[sis].partner < 0);
}

static void test_children_follow_mother() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 41, pairing_params());
    CHECK(s.start(80, 80));
    // Familie med minst to barn; mor blir enke
    int mother = -1, small = -1, big = -1;
    for (const Household& h : s.households()) {
        std::vector<int> kids;
        int mo = -1;
        for (int id : h.members) {
            const Person& p = s.people()[id];
            if (p.mother >= 0) kids.push_back(id);
            else if (p.sex == Sex::Female && p.partner >= 0) mo = id;
        }
        if (mo >= 0 && kids.size() >= 2) { mother = mo; small = kids[0]; big = kids[1]; break; }
    }
    CHECK(mother >= 0);
    if (mother < 0) return;
    int man = -1;
    for (const Person& p : s.people())
        if (p.sex == Sex::Male && p.household != s.people()[mother].household && p.partner >= 0) { man = p.id; break; }
    keep_only(s, {mother, small, big, man});
    s.debug_set_age(mother, 34);
    s.debug_set_age(man, 36);
    s.debug_set_age(small, 5);
    s.debug_set_age(big, 16);
    CHECK(s.unmarried(mother));  // enke: partneren er død
    for (int t = 0; t < 200 && !married(s, mother, man); ++t) s.step();
    CHECK(married(s, mother, man));
    CHECK(s.people()[small].household == s.people()[mother].household);
    CHECK(s.people()[big].household != s.people()[mother].household);
}
// ---- M6: alderdom og egenskapenes virkning ---------------------------------------------
static SettlementParams calm_params(int count = 50) {
    SettlementParams p = no_needs_params();
    p.settler_count = count;
    p.fertility_per_year = 0.f;
    p.pair_per_year = 0.f;
    p.leave_days = 1 << 30;   // M16: husløse etterlatte i sorg ville ellers flytte før de dør av alder
    return p;
}

static int old_age_deaths(const Settlement& s) {
    int n = 0;
    for (const Person& p : s.people()) n += p.dead && p.death_cause == DeathCause::OldAge;
    return n;
}

static void test_old_age() {
    PeopleData d = test_people_data();
    for (double age : {80.0, 40.0}) {
        Settlement s(mild_valley(), d, default_building_types(), 51, calm_params(50));
        CHECK(s.start(80, 80));
        const int n = static_cast<int>(s.people().size());
        for (int i = 0; i < n; ++i) {
            s.debug_set_traits(i, {});
            s.debug_set_age(i, age);
        }
        for (int t = 0; t < 2 * kTicksPerLifeYear; ++t) s.step();
        if (age > 50) CHECK(old_age_deaths(s) >= n * 3 / 4);
        else CHECK(old_age_deaths(s) == 0);
        CHECK(s.books_ok());
    }
}

static void test_short_lived() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 52, calm_params(50));
    CHECK(s.start(80, 80));
    const int n = static_cast<int>(s.people().size()), shortl = trait_index(d, "kortlivet");
    for (int i = 0; i < n; ++i) {
        s.debug_set_traits(i, i % 2 ? std::vector<int>{} : std::vector<int>{shortl});
        s.debug_set_age(i, 65);
    }
    for (int t = 0; t < 3 * kTicksPerLifeYear; ++t) s.step();
    int dead_short = 0, dead_normal = 0;
    for (int i = 0; i < n; ++i) (i % 2 ? dead_normal : dead_short) += s.people()[i].dead;
    std::printf("kortlivet: %d/%d døde, ellers %d/%d\n", dead_short, (n + 1) / 2, dead_normal, n / 2);
    CHECK(dead_short > dead_normal);
}

static void test_frugal_hunger() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 0, 0};
    p.fertility_per_year = 0.f;
    p.pair_per_year = 0.f;
    Settlement s(mild_valley(), d, default_building_types(), 53, p);
    CHECK(s.start(80, 80));
    const int normal = 0, frugal = 1, child = 2;
    s.debug_set_traits(normal, {});
    s.debug_set_traits(frugal, {trait_index(d, "noysom")});
    s.debug_set_traits(child, {});
    s.debug_set_age(normal, 30);
    s.debug_set_age(frugal, 30);
    s.debug_set_age(child, 5);
    for (int id : {normal, frugal, child}) s.debug_set_needs(id, Needs{0.f, 1.f, 1.f});
    for (int t = 0; t < 1000; ++t) s.step();
    const float hn = s.needs()[normal].hunger, hf = s.needs()[frugal].hunger, hc = s.needs()[child].hunger;
    CHECK(hn > 0.3f);
    CHECK(std::abs(hf / hn - 0.8f) < 0.02f);
    CHECK(std::abs(hc / hn - 0.5f) < 0.02f);
}

static void test_stunted() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 54, calm_params());
    CHECK(s.start(80, 80));
    const int kid = 3, strong = trait_index(d, "sterk"), healthy = trait_index(d, "frisk");
    s.debug_set_traits(kid, {strong, healthy});
    s.debug_set_age(kid, 5);
    const Genome before = s.people()[kid].genome;
    const int ticks = static_cast<int>(21 * s.ticks_per_day());
    for (int t = 0; t < ticks; ++t) {
        s.debug_set_needs(kid, Needs{0.95f, 1.f, 1.f});
        s.step();
    }
    CHECK(s.people()[kid].stunted);
    CHECK(s.people()[kid].traits.empty());
    CHECK(s.people()[kid].genome.genes == before.genes);
}

static void test_old_lose_work() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 55, calm_params());
    CHECK(s.start(80, 80));
    const int hut = make_done(s, "tommerhogst", 95, 80, 4);
    for (int t = 0; t < 60; ++t) s.step();
    CHECK(!s.buildings()[hut].workers.empty());
    const int w = s.buildings()[hut].workers.front();
    s.debug_set_age(w, 61);
    // Barn på 14 år: aldri arbeid
    std::vector<int> kids;
    for (const Person& p : s.people())
        if (p.mother >= 0 && p.id != w) { s.debug_set_age(p.id, 14); kids.push_back(p.id); }
    for (int t = 0; t < 200; ++t) s.step();
    CHECK(s.workplace(w) == -1);
    for (int k : kids) CHECK(s.workplace(k) == -1);
}

static void test_strong_fells_faster() {
    PeopleData d = test_people_data();
    for (bool strong : {false, true}) {
        Settlement s(share(forest_valley(160, 0.3, 8, 21)), d, default_building_types(), 56, calm_params());
        CHECK(s.start(60, 60));
        const int n = static_cast<int>(s.people().size());
        for (int i = 0; i < n; ++i) s.debug_set_traits(i, strong ? std::vector<int>{trait_index(d, "sterk")} : std::vector<int>{});
        make_done(s, "tommerhogst", 100, 100, 4);
        bool seen = false;
        for (int t = 0; t < 3000 && !seen; ++t) {
            std::vector<int> before(n);
            for (int i = 0; i < n; ++i) before[i] = s.agents()[i].state == AgentState::Working;
            s.step();
            for (int i = 0; i < n && !seen; ++i) {
                const Agent& a = s.agents()[i];
                if (a.job.kind != JobKind::Fell || a.state != AgentState::Working || before[i]) continue;
                const int base = SettlementParams{}.fell_base + SettlementParams{}.fell_per_size * object_size(s.objects()[a.job.target]);
                const int expect = strong ? std::max(1, static_cast<int>(std::lround(base * 0.8))) : base;
                CHECK(a.job.ticks_left == expect || a.job.ticks_left == expect - 1);  // ett tick kan alt være brukt
                seen = true;
            }
        }
        CHECK(seen);
    }
}
// ---- M6: determinisme, ytelse og vekst over generasjoner --------------------------------
// Rikelig mat og ingen kulde (behovene er slått av), mange hus: bygda vokser til husene er fulle
static std::unique_ptr<Settlement> growth_settlement(uint64_t seed, int houses, bool sickness = false) {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    p.sickness = sickness;   // M51
    p.life_bare_years = 1e6f;   // M11: husene står i ti år uten tømmer til vedlikehold
    auto s = std::make_unique<Settlement>(mild_valley(200, 200), d, default_building_types(), seed, p);
    if (!s->start(100, 100)) return nullptr;
    for (int k = 0; k < houses; ++k) make_done(*s, "tommerhus", 100 + (k % 6) * 5 - 12, 100 + (k / 6) * 5 - 15, 0);
    return s;
}

static void test_m6_determinism() {
    auto a = growth_settlement(61, 15), b = growth_settlement(61, 15);
    CHECK(a && b);
    if (!a || !b) return;
    bool same = true;
    for (int t = 0; t < 3 * kTicksPerYear && same; ++t) {
        a->step();
        b->step();
        if (t % 500 == 0) same = a->state_hash() == b->state_hash();
    }
    CHECK(same);
    std::printf("M6-determinisme: %zu personer etter 3 år\n", a->people().size());
    CHECK(a->people().size() > 50);
}

static bool founder_grandchild(const Settlement& s, const Person& p, int founders) {
    for (int par : {p.mother, p.father}) {
        if (par < 0) continue;
        const Person& q = s.people()[par];
        for (int g : {q.mother, q.father})
            if (g >= 0 && g < founders) return true;
    }
    return false;
}

static void test_m6_growth_performance() {
    auto sp = growth_settlement(62, 30);
    CHECK(sp != nullptr);
    if (!sp) return;
    Settlement& s = *sp;
    const int founders = static_cast<int>(s.people().size());
    int births = 0, marriages = 0, peak = 0;
    double max_ms = 0, sum_ms = 0;
    int64_t steps = 0;
    int max_tick = -1, slow = 0;
    bool books = true;
    for (int t = 0; t < 10 * kTicksPerYear; ++t) {
        auto t0 = std::chrono::steady_clock::now();
        s.step();
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (ms > max_ms) { max_ms = ms; max_tick = t; }
        slow += ms >= 4.0;
        sum_ms += ms;
        ++steps;
        if (t % 50 == 0) books = books && s.books_ok();
        for (const Event& e : s.take_events()) {
            births += e.kind == EventKind::Birth;
            marriages += e.kind == EventKind::Marriage;
        }
        peak = std::max(peak, s.alive_count());
    }
    int old_age = 0, third = 0;
    for (const Person& p : s.people()) {
        old_age += p.dead && p.death_cause == DeathCause::OldAge;
        third += founder_grandchild(s, p, founders);
    }
    std::printf("M6-vekst: %d fødsler, %d bryllup, %d døde av alderdom, %d lever (topp %d), %d barnebarn av grunnleggere; "
                "snitt %.3f ms, maks %.3f ms (tick %d), %d tick over 4 ms\n", births, marriages, old_age, s.alive_count(), peak,
                third, sum_ms / steps, max_ms, max_tick, slow);
    CHECK(books);
    CHECK(peak >= 150 || births >= 100);
    CHECK(third > 0);
    CHECK(old_age > 0);
    // Veggklokke over 240 000 tick: enkeltstående spisser fra OS-et (ulik tick hver kjøring) tolereres
    CHECK(slow <= 3);
    CHECK(sum_ms / steps < 1.0);
}
// Gjennomgang: en som blir for gammel mens hun bærer korn eller ved, leverer lasten likevel
static void test_aged_out_delivers() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 71, calm_params());
    CHECK(s.start(80, 80));
    const int fid = make_field(s, 95, 80, 4);
    CHECK(fid >= 0);
    int who = -1;
    while (who < 0 && s.day_of_year() < 250) {
        s.step();
        for (int w : s.buildings()[fid].workers) {
            const Agent& a = s.agents()[w];
            if (a.carry > 0 && a.carry_good == Good::Grain) { who = w; break; }
        }
    }
    CHECK(who >= 0);
    if (who < 0) return;
    s.debug_set_age(who, 61);
    for (int t = 0; t < 1500 && s.agents()[who].carry > 0; ++t) s.step();
    CHECK(s.workplace(who) == -1);
    CHECK(s.agents()[who].carry == 0);
    CHECK(s.books_ok());
}

// Gjennomgang: en enkemanns barn under 15 følger ham når han gifter seg igjen (ledig hus / hennes hus)
static void test_widower_children_follow() {
    PeopleData d = test_people_data();
    for (int variant = 0; variant < 2; ++variant) {
        Settlement s(mild_valley(), d, default_building_types(), 41, pairing_params());
        CHECK(s.start(80, 80));
        int father = -1, kid = -1;
        for (const Household& h : s.households()) {
            if (h.id == 0) continue;
            int f = -1, k = -1;
            for (int id : h.members) {
                const Person& p = s.people()[id];
                if (p.mother >= 0 && k < 0) k = id;
                if (p.mother < 0 && p.sex == Sex::Male && p.partner >= 0) f = id;
            }
            if (f >= 0 && k >= 0) { father = f; kid = k; }
        }
        auto [w, m] = woman_and_man(s);
        (void)m;
        CHECK(father >= 0 && w >= 0);
        if (father < 0 || w < 0) return;
        keep_only(s, {father, kid, w});
        s.debug_set_age(father, 34);
        s.debug_set_age(w, 32);
        s.debug_set_age(kid, 5);
        // 0: tre hus (begge har hus, ett ledig); 1: ett hus, og det får hennes husholdning (0, lavest id)
        make_done(s, "tommerhus", 92, 72, 0);
        if (variant == 0) { make_done(s, "tommerhus", 92, 86, 0); make_done(s, "tommerhus", 66, 72, 0); }
        for (int t = 0; t < 200 && !married(s, w, father); ++t) s.step();
        CHECK(married(s, w, father));
        CHECK(s.people()[kid].household == s.people()[father].household);
        if (variant == 1) CHECK(s.house_of(s.people()[father].household) >= 0);   // M21: begge hadde hus (innerst)
    }
}
// M7: mange grunnleggere (PORTING M3 #7) – generatoren skal ikke henge
static void test_many_founders() {
    PeopleData d = test_people_data();
    for (int count : {100, 120, 200})
        for (uint64_t seed = 1; seed <= 5; ++seed) {
            Pcg32 rng(seed);
            Founders f = generate_founders(d, count, 0, rng);
            CHECK(static_cast<int>(f.people.size()) == count);
            for (const Person& p : f.people) {
                CHECK(p.household >= 0 && p.household < static_cast<int>(f.households.size()));
                if (p.mother >= 0) CHECK(f.people[p.mother].household == p.household);
            }
        }
}
// ---- M7: lagring og lasting -----------------------------------------------------------
static std::unique_ptr<Settlement> load_bytes(std::shared_ptr<const Valley> v, const std::vector<uint8_t>& b,
                                              std::string* err) {
    return Settlement::load(std::move(v), test_people_data(), default_building_types(), SettlementParams{},
                            b.data(), b.size(), err);
}

// Bygd med bygg og åker midt i et år (bæring, gravide, bryllup)
static void busy_settlement(Settlement& s, int until_tick) {
    for (int t = 0; t < until_tick; ++t) {
        m5_commands({&s}, t, 100, 100, 1, 2, 1, 6);
        s.step();
    }
}

static void test_save_roundtrip() {
    PeopleData d = test_people_data();
    auto v = share(lakes_and_trees(200, 8));
    Settlement s(v, d, 81);
    CHECK(s.start(100, 100));
    busy_settlement(s, tick_for_day(120));
    std::vector<uint8_t> bytes = s.save();
    CHECK(bytes.size() > 100);
    std::string err;
    auto l = load_bytes(v, bytes, &err);
    CHECK(l != nullptr);
    if (!l) { std::printf("lasting feilet: %s\n", err.c_str()); return; }
    CHECK(l->state_hash() == s.state_hash());
    CHECK(l->tick() == s.tick());
    CHECK(l->people().size() == s.people().size());
    CHECK(l->households().size() == s.households().size());
    CHECK(l->buildings().size() == s.buildings().size());
    CHECK(l->books_ok());
    CHECK(l->save() == bytes);  // lagret på nytt gir samme bytes
    int carrying = 0;
    for (const Agent& a : l->agents()) carrying += a.carry > 0;
    std::printf("lagring: %zu bytes, %zu personer, %d bærer\n", bytes.size(), l->people().size(), carrying);
}

static void test_save_continue() {
    PeopleData d = test_people_data();
    auto v = share(lakes_and_trees(200, 8));
    Settlement s(v, d, 82);
    CHECK(s.start(100, 100));
    busy_settlement(s, 3000);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto a = load_bytes(v, bytes, &err), b = load_bytes(v, bytes, &err);
    CHECK(a && b);
    if (!a || !b) return;
    bool same = true;
    for (int t = 0; t < 2000 && same; ++t) {
        a->step();
        b->step();
        if (t % 100 == 0) same = a->state_hash() == b->state_hash();
        if (!a->books_ok()) { CHECK(a->books_ok()); break; }
    }
    CHECK(same);
}

static void test_save_bad_input() {
    PeopleData d = test_people_data();
    auto v = share(lakes_and_trees(200, 8));
    Settlement s(v, d, 83);
    CHECK(s.start(100, 100));
    std::vector<uint8_t> good = s.save();
    std::vector<std::vector<uint8_t>> bad = {{}, {'X', 'X', 'X', 'X', 1, 0, 0, 0}};
    std::vector<uint8_t> ver = good;
    ver[4] = 99;  // en versjon som ikke finnes
    bad.push_back(ver);
    bad.push_back(std::vector<uint8_t>(good.begin(), good.begin() + static_cast<long>(good.size() / 2)));
    for (const auto& b : bad) {
        std::string err;
        auto l = load_bytes(v, b, &err);
        CHECK(l == nullptr);
        CHECK(!err.empty());
    }
    // Annen dalstørrelse
    std::string err;
    auto l = load_bytes(share(make_test_valley(50, 50)), good, &err);
    CHECK(l == nullptr && !err.empty());
}

static void test_save_mid_search() {
    PeopleData d = test_people_data();
    auto v = share(lakes_and_trees(200, 8));
    Settlement s(v, d, 84);
    CHECK(s.start(100, 100));
    s.command_all_go(160, 160);
    s.step();
    std::string err;
    auto l = load_bytes(v, s.save(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    for (int t = 0; t < 300; ++t) l->step();
    int waiting = 0;
    for (const Agent& a : l->agents()) waiting += a.state == AgentState::WaitingForPath;
    CHECK(waiting == 0);
}
// ---- M7: rive bygg ----------------------------------------------------------------------
static int ground_total(const Settlement& s) {
    int n = 0;
    for (auto& [i, c] : s.ground_items()) n += c;
    return n;
}

static void test_demolish_site() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params();
    p.start_goods = {30, 0, 0};
    Settlement s(mild_valley(), d, default_building_types(), 91, p);
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus");
    auto [x, y] = find_place(s, house, 95, 80);
    s.command_place(house, x, y);
    s.step();
    const int id = s.building_at(x, y);
    CHECK(id >= 0);
    // Vent til det er levert noe tømmer
    for (int t = 0; t < 3000 && s.buildings()[id].timber_delivered < 6; ++t) s.step();
    const int delivered = s.buildings()[id].timber_delivered;
    CHECK(delivered > 0);
    CHECK(s.demolish_block_reason(id).empty());
    const int before = ground_total(s);
    s.command_demolish(id);
    s.step();
    CHECK(s.buildings()[id].state == BuildingState::Removed);
    CHECK(ground_total(s) >= before + delivered - 1);  // en stokk kan alt være plukket opp samme tick
    CHECK(s.books_ok());
    CHECK(s.building_at(x, y) == -1);
    CHECK(s.passable(x + 1, y + 1));
    CHECK(s.can_place(house, x, y) || s.ground_items().size() > 0);
    for (const Agent& a : s.agents()) CHECK(a.job.building != id && a.job.dest_building != id);
    for (int t = 0; t < 500; ++t) {
        s.step();
        if (!s.books_ok()) { CHECK(s.books_ok()); break; }
    }
    CHECK(s.demolish_block_reason(id) == "Does not exist");
}

static void test_demolish_house() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 92, calm_params());
    CHECK(s.start(80, 80));
    const int a = make_done(s, "tommerhus", 92, 72, 0);
    const int hh = s.buildings()[a].household;
    CHECK(hh >= 0);
    const int before = ground_total(s);
    s.command_demolish(a);
    s.step();
    CHECK(s.buildings()[a].state == BuildingState::Removed);
    CHECK(s.house_of(hh) == -1);
    CHECK(ground_total(s) == before + 10);
    CHECK(s.books_ok());
    // Et nytt hus går til den husløse husholdningen med lavest id
    const int b = make_done(s, "tommerhus", 92, 86, 0);
    CHECK(s.buildings()[b].household == hh);
}

static void test_demolish_blocked() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params();
    p.start_goods = {0, 0, 100};
    Settlement s(mild_valley(), d, default_building_types(), 93, p);
    CHECK(s.start(80, 80));
    const int store = 0;
    CHECK(s.buildings()[store].stock[gi(Good::Grain)] == 100);
    CHECK(s.demolish_block_reason(store) == "Empty the store first");
    s.command_demolish(store);
    s.step();
    CHECK(s.buildings()[store].state == BuildingState::Done);
    CHECK(s.demolish_block_reason(-1) == "Does not exist");
}

static void test_demolish_busy() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params();
    p.start_goods = {40, 0, 0};
    Settlement s(mild_valley(), d, default_building_types(), 94, p);
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus");
    auto [x, y] = find_place(s, house, 95, 80);
    s.command_place(house, x, y);
    s.step();
    const int id = s.building_at(x, y);
    // Vent til noen er på vei med tømmer til tomta
    bool busy = false;
    for (int t = 0; t < 2000 && !busy; ++t) {
        s.step();
        for (const Agent& a : s.agents()) busy = busy || (a.job.dest_building == id && a.job.kind == JobKind::HaulToSite);
    }
    CHECK(busy);
    s.command_demolish(id);
    s.step();
    for (const Agent& a : s.agents()) CHECK(a.job.building != id && a.job.dest_building != id);
    CHECK(s.buildings()[0].stock_reserved_out[gi(Good::Timber)] == 0 || s.reservation_count() >= 0);
    for (int t = 0; t < 500; ++t) {
        s.step();
        if (!s.books_ok()) { CHECK(s.books_ok()); break; }
    }
    // Ingen reservasjon i lageret peker lenger mot noe
    int out = s.buildings()[0].stock_reserved_out[gi(Good::Timber)];
    int haulers = 0;
    for (const Agent& a : s.agents()) haulers += a.job.kind == JobKind::HaulToSite && a.job.stage == 0;
    CHECK(out == haulers);
}

static void test_demolish_winter_house() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, -10.f);
    SettlementParams p = calm_params();
    p.start_goods = {0, 200, 0};
    Settlement s(share(v), d, default_building_types(), 95, p);
    CHECK(s.start(80, 80));
    // Alle unntatt husholdning 0 og 1 dør; to hus, husholdning 0 i det ene; det andre til husholdning 1
    for (const Person& pr : s.people())
        if (pr.household > 1) s.kill(pr.id, DeathCause::Hunger);
    const int a = make_done(s, "tommerhus", 92, 72, 0), b = make_done(s, "tommerhus", 92, 86, 0);
    CHECK(s.buildings()[a].household == 0 && s.house_of(1) == a && s.buildings()[b].household == -1);   // M21: innerst
    for (const Person& pr : s.people())
        if (pr.household == 1) s.kill(pr.id, DeathCause::Hunger);
    CHECK(s.buildings()[b].household == -1);  // ledig
    s.debug_set_tick(tick_for_day(220));
    s.command_demolish(a);
    s.step();
    CHECK(s.buildings()[b].household == 0);
    const int alive = s.alive_count();
    for (int t = 0; t < static_cast<int>(3 * s.ticks_per_day()); ++t) s.step();
    CHECK(s.alive_count() == alive);
}
// ---- M7: bygdeoversikt og balanse over to vintre ----------------------------------------
static void test_overview() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {30, 40, 900};
    Settlement s(mild_valley(), d, default_building_types(), 101, p);
    CHECK(s.start(80, 80));
    Overview o = s.overview();
    CHECK(o.adults + o.children + o.elders == 50);
    CHECK(o.grain == 900 && o.firewood == 40);
    CHECK(o.grain_per_day > 0);
    CHECK(std::abs(o.food_days - 900 / o.grain_per_day) < 1.f);
    CHECK(o.houses == 0 && o.beds == 0);
    CHECK(o.homeless == 50);
    CHECK(o.firewood_per_day == 0 && o.firewood_days == -1);  // mild dal: ingen kulde, ingen hus
    const int house = make_done(s, "tommerhus", 92, 72, 0);
    CHECK(house >= 0);
    o = s.overview();
    CHECK(o.houses == 1 && o.beds == 8);
    CHECK(o.beds_used > 0 && o.homeless == 50 - o.beds_used);
    for (const Person& pr : s.people()) s.kill(pr.id, DeathCause::Hunger);
    o = s.overview();
    CHECK(o.grain_per_day == 0 && o.food_days == -1);
    CHECK(o.deaths_year == 50);
}

static void test_balance_two_winters() {
#ifdef NDEBUG
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    double after1[2] = {0, 0}, after2[2] = {0, 0};
    for (int run = 0; run < 2; ++run) {
        Settlement s(v, d, 42);
        CHECK(s.start(500, 500));
        const int houses = static_cast<int>(s.households().size());
        bool books = true;
        for (int t = 0; t < 2 * kTicksPerYear; ++t) {
            m5_commands({&s}, t, s.origin_x(), s.origin_y(), 2, run == 0 ? 2 : 0, 1, houses);
            s.step();
            if (t % 100 == 0) books = books && s.books_ok();
            if (t == kTicksPerYear - 1) {
                int founders_alive = 0;
                for (int i = 0; i < 50; ++i) founders_alive += !s.people()[i].dead;
                after1[run] = founders_alive / 50.0;
            }
        }
        int founders_alive = 0;
        for (int i = 0; i < 50; ++i) founders_alive += !s.people()[i].dead;
        after2[run] = founders_alive / 50.0;
        Overview o = s.overview();
        int moved = 0;   // M16
        for (const Person& pr : s.people()) moved += pr.death_cause == DeathCause::MovedAway;
        std::printf("to vintre %s: grunnleggere i live %.0f %% etter år 1, %.0f %% etter år 2; %d lever i alt, "
                    "korn %d (%.0f dager), ved %d, høstet %lld; utflyttet %d, innflyttet i år %d, humør %.2f\n",
                    run == 0 ? "med åker" : "uten åker",
                    after1[run] * 100, after2[run] * 100, s.alive_count(), o.grain, o.food_days, o.firewood,
                    static_cast<long long>(s.produced(Good::Grain)), moved, o.moved_in_year, o.mood_avg);
        CHECK(books);
    }
    CHECK(after1[0] >= 0.9 && after2[0] >= 0.9);
    CHECK(after1[1] >= 0.9);
    CHECK(after2[1] < 0.5);
#endif
}
// Gjennomgang: «ved per vinterdag» i senhøsten (dag 180–209, halv kulde) skal vise full vinterkulde
static void test_overview_late_autumn() {
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    Settlement s(v, d, 42);
    CHECK(s.start(500, 500));
    CHECK(s.base_cold() > 0);
    int house = -1;
    for (int r = 6; r < 40 && house < 0; ++r) house = make_done(s, "tommerhus", s.origin_x() + r, s.origin_y() - r, 0);
    CHECK(house >= 0);
    while (s.day_of_year() < 190) s.step();
    const Overview o = s.overview();
    CHECK(o.houses == 1);
    const float full = SettlementParams().burn_per_cold * s.base_cold();
    std::printf("senhøst: dag %d, kulde nå %.2f, ved per vinterdag %.3f (full %.3f)\n", s.day_of_year(), s.cold(),
                o.firewood_per_day, full);
    CHECK(std::abs(o.firewood_per_day - full) < 1e-4f);
}
// M8: stein som vare og de nye byggtypene
static void test_stone_good_and_types() {
    const auto& g = default_goods();
    CHECK(g.size() >= 6 && g[gi(Good::Stone)].id == "stein" && g[3].weight == 3 && g[3].carry == 2);
    const auto& t = default_building_types();
    CHECK(t.size() >= 10);
    CHECK(t[5].id == "steinbrudd" && t[5].quarry && t[5].quarry_ticks == 120 && t[5].stack_capacity == 30);
    CHECK(t[5].w == 3 && t[5].h == 3 && t[5].cost_timber == 8 && t[5].work == 300 && t[5].slots == 4);
    CHECK(t[6].id == "kornlave" && t[6].w == 5 && t[6].h == 4 && t[6].cost_timber == 24 && t[6].cost_stone == 12);
    CHECK(t[6].capacity_per_tile == 60 && t[6].takes(Good::Grain) && !t[6].takes(Good::Stone) && !t[6].takes(Good::Timber));
    CHECK(std::abs(t[6].spoil_factor - 0.2f) < 1e-6f);
    CHECK(t[7].id == "stabbur" && t[7].cost_stone == 6 && t[7].spoil_factor == 0.f && t[7].takes(Good::Grain));
    CHECK(t[0].takes(Good::Stone) && t[0].takes(Good::Grain) && t[0].spoil_factor == 1.f);
    CHECK(SettlementParams().grain_spoil_per_day == 0.0005f && SettlementParams().quarry_min_stone == 0.2f);
}

// M9: høy og ost, slåtteng og fjøs
static void test_goods_m9() {
    const auto& g = default_goods();
    CHECK(g.size() >= 6 && kGoodCount >= 6);   // M10: gras som 7. vare
    CHECK(g[gi(Good::Hay)].id == "hoy" && g[4].name == "Hay" && g[4].weight == 2 && g[4].carry == 4);
    CHECK(g[gi(Good::Cheese)].id == "ost" && g[5].name == "Cheese" && g[5].weight == 1 && g[5].carry == 4);
    const auto& t = default_building_types();
    CHECK(t.size() >= 10);   // M10: hesje som 11. type
    const BuildingType& m = t[8];
    CHECK(m.id == "slatteng" && m.name == "Hay meadow" && m.w == 8 && m.h == 8 && m.field && m.meadow && m.slots == 4);
    CHECK(m.crop_good() == Good::Grass && m.crop_days == 60 && m.harvest_ticks == 20 && m.yield_per_tile == 4 &&
          m.stack_capacity == 200 && m.cost_timber == 0);
    const BuildingType& f = t[9];
    CHECK(f.id == "fjos" && f.name == "Cowshed" && f.w == 4 && f.h == 3 && f.cost_timber == 20 && f.work == 500 && f.slots == 2);
    CHECK(f.cows_capacity == 6 && f.hay_capacity == 60 && f.milk_ticks == 60 && f.stack_capacity == 20 && !f.walkable);
    CHECK(t[3].crop_good() == Good::Grain && !t[3].meadow);
    CHECK(t[6].takes(Good::Hay) && t[6].takes(Good::Grain) && !t[6].takes(Good::Timber));
    CHECK(!t[7].takes(Good::Hay));
    const SettlementParams p;
    CHECK(p.start_cows == 4 && p.hay_per_cow_day == 0.5f && p.cheese_per_cow_day == 0.12f && p.cow_starve_days == 15);
    CHECK((p.start_goods == Goods{30, 40, 900, 0, 0, 0}));
}

// M9: slåtteng modnes én gang i året (dag 80), sås aldri og står brakk etter slåtten
// Kjør til dagen d er behandlet (new_day kjøres i første tick etter dagskiftet)
static void run_to_day(Settlement& s, int d) {
    while (s.day_of_year() != d) s.step();
    s.step();
}

static void test_meadow_ripens_once() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.graze_per_cow_day = 0.f;   // M12: testen måler avlingen per rute, ikke beitet
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 16, p);  // grow_days 150, fertilitet 0,5
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 0);
    CHECK(m >= 0);
    if (m < 0) return;
    run_to_day(s, 79);
    CHECK(count_tiles(s.buildings()[m], FieldTile::Fallow) == 64);
    run_to_day(s, 80);
    CHECK(count_tiles(s.buildings()[m], FieldTile::Ripe) == 64);
    s.command_set_workers(m, 4);
    int t = 0;
    while (t < 3000 && count_tiles(s.buildings()[m], FieldTile::Fallow) < 64) { s.step(); ++t; }
    CHECK(count_tiles(s.buildings()[m], FieldTile::Fallow) == 64);
    const int64_t hay = s.produced(Good::Grass);   // M10: slått gras er gras til det har tørket
    std::printf("slåtteng: %lld høy fra 64 ruter på %d tick\n", static_cast<long long>(hay), t);
    CHECK(hay == 64 * 2);
    run_to_day(s, 90);
    const int late = make_done(s, "slatteng", 95, 100, 4);  // ferdig etter dag 80: ikke høy før neste år
    CHECK(late >= 0);
    if (late < 0) return;
    bool fallow = true;
    while (s.day_of_year() < 200) {
        s.step();
        fallow = fallow && count_tiles(s.buildings()[late], FieldTile::Fallow) == 64 &&
                 count_tiles(s.buildings()[m], FieldTile::Fallow) == 64;
    }
    CHECK(fallow);
    CHECK(s.produced(Good::Grass) == hay);
    CHECK(s.produced(Good::Grain) == 0);
    CHECK(s.books_ok());
}

// Slåtteng: aldri sådd, graset bæres aldri til lager (M10: uten hesjer blir det i stakken), svinner ikke, og riving stoppes av høy i stakken
static void test_meadow_hay() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.grain_spoil_per_day = 0.5f;
    p.hunger_days = 100000;   // kornet svinner bort; ingen skal sulte i hjel i testen
    Settlement s(share(make_test_valley(160, 160)), d, 16, p);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    CHECK(m >= 0);
    if (m < 0) return;
    bool sown = false, books = true, reason = false;
    while (s.day_of_year() < 150) {
        s.step();
        sown = sown || count_tiles(s.buildings()[m], FieldTile::Sown) > 0;
        if (s.tick() % 100 == 0) books = books && s.books_ok();
        if (s.buildings()[m].grain_stack > 0) reason = reason || s.demolish_block_reason(m) == "The hay meadow has hay in the stack";
    }
    std::printf("slåtteng: %d gras i stakken, %lld tapt\n", s.buildings()[m].grain_stack, static_cast<long long>(s.lost(Good::Grass)));
    CHECK(!sown && books && reason);
    CHECK(s.buildings()[m].grain_stack > 0 && s.stock_totals()[gi(Good::Grass)] == 0 && s.stock_totals()[gi(Good::Hay)] == 0);
    CHECK(s.lost(Good::Grass) < s.produced(Good::Grass));   // M10: stakken på bakken kan råtne i regnvær
    CHECK(s.produced(Good::Grain) == 0);
}

// M9: fjøs og kyr. Mild dal (ingen kulde) og ingen sult, så bare kyrne og høyet teller.
static SettlementParams barn_params() {
    SettlementParams p;
    p.hunger_days = 100000;
    p.grain_spoil_per_day = 0;
    p.slaughter_day = -1;   // M35: fjøstestene gjelder vinterfôringen uten høstslakt
    p.predators = false;    // M52: rovdyr tar ikke dyr i fjøstestene
    p.holidays = false;     // M55
    p.drover_days = 0;      // M73
    return p;
}

static int barn_at(Settlement& s, int workers) { return make_done(s, "fjos", s.origin_x() + 14, s.origin_y(), workers); }

static int count_events(const std::vector<Event>& ev, EventKind k) {
    int n = 0;
    for (const Event& e : ev) n += e.kind == k;
    return n;
}

static void test_barn_takes_loose_cows() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    CHECK(s.loose_cows() == 4 && s.cows_total() == 4);
    const int b = barn_at(s, 0);
    CHECK(b >= 0);
    if (b < 0) return;
    run_to_day(s, s.day_of_year() + 1);
    CHECK(s.buildings()[b].cows == 4 && s.loose_cows() == 0 && s.cows_total() == 4);
    SettlementParams p = barn_params();
    p.start_cows = 8;
    Settlement s2(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s2.start(80, 80));
    const int b2 = barn_at(s2, 0);
    run_to_day(s2, s2.day_of_year() + 1);
    CHECK(s2.buildings()[b2].cows == 6 && s2.loose_cows() == 2 && s2.cows_total() == 8);
}

// Uten fjøs sulter kyrne hver vinterdag: én dør hver 15. dag fra dag 210
static void test_loose_cows_starve() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    run_to_day(s, 223);
    CHECK(s.loose_cows() == 4);
    run_to_day(s, 269);
    CHECK(s.loose_cows() == 0 && s.cows_died_year() == 4);
    CHECK(count_events(s.take_events(), EventKind::CowDied) == 4);
    CHECK(s.books_ok());
}

static void test_barn_feeds_in_winter() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 0);
    run_to_day(s, 209);
    s.debug_set_hay(b, 60);
    run_to_day(s, 219);  // dag 210–219: 6 kyr (2 kalver dag 60) × 0,5 × 10 dager
    CHECK(s.buildings()[b].hay == 30 && s.buildings()[b].hungry_days == 0 && s.consumed(Good::Hay) == 30);
    CHECK(s.buildings()[b].cows == 6 && s.books_ok());
    Settlement h(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(h.start(80, 80));
    const int hb = barn_at(h, 0);
    run_to_day(h, 223);
    CHECK(h.buildings()[hb].cows == 6 && h.buildings()[hb].hungry_days == 14);
    run_to_day(h, 224);
    CHECK(h.buildings()[hb].cows == 5 && h.buildings()[hb].hungry_days == 0 && h.cows_died_year() == 1);
}

// Utenom vinteren eter kyrne ikke høy og sulter ikke; sultedagene nullstilles når vinteren er over
static void test_barn_no_food_outside_winter() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.cow_starve_days = 1000;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 0);
    run_to_day(s, 100);
    run_to_day(s, 130);
    CHECK(s.buildings()[b].cows == 6 && s.buildings()[b].hungry_days == 0 && s.consumed(Good::Hay) == 0);
    run_to_day(s, 364);
    CHECK(s.buildings()[b].hungry_days == 155 && s.buildings()[b].cows == 6);
    run_to_day(s, 0);
    CHECK(s.buildings()[b].hungry_days == 0);
}

static void test_barn_makes_cheese() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 2);
    run_to_day(s, 41);
    std::printf("fjøs: %lld ost på 40 dager, %d i lager, %d i stakken\n", static_cast<long long>(s.produced(Good::Cheese)),
                s.stock_totals()[gi(Good::Cheese)], s.buildings()[b].cheese_stack);
    CHECK(s.produced(Good::Cheese) >= 14);   // 6 kyr × 0,12 × 40 dager ≈ 29, minus oppstart
    CHECK(s.stock_totals()[gi(Good::Cheese)] > 0);
    CHECK(s.books_ok());
}

// Fjøsarbeiderne henter høy før de yster: seks kyr sulter ikke når lageret har høy
static void test_barn_fetches_hay_first() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.start_cows = 6;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 2);
    run_to_day(s, 180);
    s.debug_add(0, Good::Hay, 120);
    run_to_day(s, 209);
    CHECK(s.buildings()[b].hay == 60);
    bool fed = true;
    while (s.day_of_year() < 240) {
        s.step();
        fed = fed && s.buildings()[b].hungry_days == 0;
    }
    CHECK(fed && s.buildings()[b].cows == 6);
    CHECK(s.books_ok());
}

// M10: fjøset henter aldri rått gras fra slåttengas stakk
static void test_barn_fetch_from_meadow() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", s.origin_x() - 14, s.origin_y(), 4);
    const int b = barn_at(s, 2);
    CHECK(m >= 0 && b >= 0);
    if (m < 0 || b < 0) return;
    bool from_meadow = false, books = true;
    while (s.day_of_year() < 150) {
        s.step();
        for (const Agent& a : s.agents()) from_meadow = from_meadow || (a.job.kind == JobKind::FetchHay && a.job.building == m);
        if (s.tick() % 100 == 0) books = books && s.books_ok() && s.buildings()[m].grain_stack >= 0;
    }
    CHECK(!from_meadow && books);
    CHECK(s.buildings()[b].hay == 0 && s.buildings()[m].grain_stack > 0);
}

static void test_barn_calves() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 0);
    run_to_day(s, 59);
    CHECK(s.buildings()[b].cows == 4);
    run_to_day(s, 60);
    CHECK(s.buildings()[b].cows == 6 && s.calves_year() == 2);
    CHECK(count_events(s.take_events(), EventKind::Calves) == 1);
    SettlementParams p = barn_params();
    p.start_cows = 6;
    Settlement full(mild_valley(), d, default_building_types(), 21, p);
    CHECK(full.start(80, 80));
    const int fb = barn_at(full, 0);
    run_to_day(full, 60);  // gjennomgang: fullt fjøs – kalvene blir løse kyr
    CHECK(full.buildings()[fb].cows == 6 && full.calves_year() == 3 && full.loose_cows() == 3);
    const int second = make_done(full, "fjos", full.origin_x() - 14, full.origin_y(), 0);
    CHECK(second >= 0);
    run_to_day(full, 62);   // de løse flytter inn i det nye fjøset
    CHECK(full.buildings()[second].cows == 3 && full.loose_cows() == 0 && full.cows_total() == 9);
    CHECK(full.books_ok());
}

// Riving: kyrne blir løse, høyet i fjøset er tapt, høy på vei leveres til lager; ost i stakken stopper riving
static void test_barn_demolish() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 2);
    bool reason = false;
    while (s.day_of_year() < 30) {
        s.step();
        if (s.buildings()[b].cheese_stack > 0) reason = reason || s.demolish_block_reason(b) == "The cowshed has cheese in the stack";
    }
    CHECK(reason);
    s.command_set_workers(b, 0);   // ingen ost til lageret blir fullt; oststakken bæres bort
    run_to_day(s, 190);
    CHECK(s.buildings()[b].cheese_stack == 0);
    s.command_set_workers(b, 2);
    s.debug_add(0, Good::Hay, 200);
    bool carrying = false;
    for (int t = 0; t < 4000 && !carrying; ++t) {
        s.step();
        for (const Agent& a : s.agents()) carrying = carrying || (a.job.kind == JobKind::FetchHay && a.job.stage == 1);
    }
    CHECK(carrying && s.demolish_block_reason(b).empty());
    CHECK(make_done(s, "lager", s.origin_x() - 12, s.origin_y() + 12, 0) >= 0);  // startlageret er overfylt av testen
    const int hay = s.buildings()[b].hay;
    const int64_t lost = s.lost(Good::Hay);
    s.command_demolish(b);
    s.step();
    CHECK(s.buildings()[b].state == BuildingState::Removed);
    CHECK(s.loose_cows() == 6 && s.lost(Good::Hay) == lost + hay);
    for (int t = 0; t < 1000; ++t) s.step();
    int held = 0;
    for (const Agent& a : s.agents()) held += a.carry_good == Good::Hay ? a.carry : 0;
    CHECK(held == 0 && s.books_ok());
}

static void test_cheese_stack_drains() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 2);
    for (int t = 0; t < 6000 && s.buildings()[b].cheese_stack < 3; ++t) s.step();
    s.command_set_workers(b, 0);
    for (int t = 0; t < 1500 && s.buildings()[b].cheese_stack > 0; ++t) s.step();
    CHECK(s.buildings()[b].cheese_stack == 0);
    CHECK(s.demolish_block_reason(b).empty());
}

// M9: ost er mat. Bare ost i bygda: ingen sulter i hjel.
static void test_eat_cheese() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {30, 40, 0, 0, 0, 200};
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int alive = s.alive_count();
    run_to_day(s, 60);
    int starved = 0;
    for (const Event& e : s.take_events())
        starved += e.kind == EventKind::Death && (e.b == static_cast<int>(DeathCause::Hunger) || e.b == static_cast<int>(DeathCause::Both));
    std::printf("ost som mat: %lld spist, %d av %d lever, %d sultet\n", static_cast<long long>(s.consumed(Good::Cheese)),
                s.alive_count(), alive, starved);
    CHECK(starved == 0 && s.consumed(Good::Cheese) > 0 && s.consumed(Good::Grain) == 0);
    CHECK(s.books_ok());
}

// Korn og ost i samme lager: lik avstand gir korn
static void test_eat_grain_on_tie() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {30, 40, 900, 0, 0, 100};
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    run_to_day(s, 30);
    CHECK(s.consumed(Good::Grain) > 0 && s.consumed(Good::Cheese) == 0);
}

static void test_overview_m9() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21);
    CHECK(s.start(80, 80));
    Overview o = s.overview();
    CHECK(o.cows == 4 && o.loose_cows == 4 && o.hay == 0 && o.cheese == 0 && o.hay_per_day == 2.f && o.hay_days == 0.f);
    CHECK(o.calves_year == 0 && o.cows_died_year == 0);
    s.debug_add(0, Good::Cheese, 100);
    s.debug_add(0, Good::Hay, 20);
    o = s.overview();
    CHECK(o.cheese == 100 && o.hay == 20 && o.hay_days == 10.f);
    CHECK(std::abs(o.food_days - (o.grain + 100) / o.grain_per_day) < 1e-3f);
}

// Hvor mange kyr fôrer én slåtteng i dalen ved frø 42?
static void test_meadow_feeds() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.graze_per_cow_day = 0;   // M12: måler slåttenga alene (beitet har egne tester)
    Settlement s(std::make_shared<const Valley>(valley42()), d, default_building_types(), 42, p);
    CHECK(s.start(500, 500));
    const int m = make_done(s, "slatteng", s.origin_x() + 12, s.origin_y() + 12, 4);
    CHECK(m >= 0);
    run_to_day(s, 200);
    const double per_cow = 155 * SettlementParams().hay_per_cow_day;
    std::printf("slåtteng: %lld gras, fôrer %.1f kyr en vinter\n", static_cast<long long>(s.produced(Good::Grass)),
                s.produced(Good::Grass) / per_cow);
    CHECK(s.produced(Good::Grass) >= 1.4 * per_cow);   // M9: ≈ 1,5 kyr uten beite (med beite ≈ 1,2)
}

// M8: kornlåve og stabbur tar bare korn
static void test_store_accepts() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {30, 40, 900, 0};
    Settlement s(mild_valley(), d, default_building_types(), 7, p);
    CHECK(s.start(80, 80));
    const int barn = make_done(s, "kornlave", 70, 70, 0);
    const int bur = make_done(s, "stabbur", 90, 92, 0);
    CHECK(barn >= 0 && bur >= 0);
    const Building& bb = s.buildings()[barn];
    const float bx = bb.x + 2.5f, by = bb.y + 2.f;   // midt i kornlåven
    for (Good g : {Good::Timber, Good::Firewood, Good::Stone}) {
        const int st = s.nearest_store(bx, by, g, 1, false);
        CHECK(st != barn && st != bur);
    }
    CHECK(s.nearest_store(bx, by, Good::Grain, 1, false) == barn);
    // Spilletest: kornlåve og stabbur er hus folk går rundt; de leverer fra en rute langs veggen
    for (int id : {barn, bur}) {
        const Building& b = s.buildings()[id];
        bool closed = true;
        for (int y = b.y; y < b.y + b.h; ++y)
            for (int x = b.x; x < b.x + b.w; ++x) closed = closed && !s.passable(x, y);
        const int tile = s.store_tile(b, b.x - 3.f, b.y + 1.f);
        const int tx = tile % s.valley().w, ty = tile / s.valley().w;
        const bool outside = tx < b.x || tx >= b.x + b.w || ty < b.y || ty >= b.y + b.h;
        CHECK(closed && tile >= 0 && outside && s.passable(tx, ty));
    }
}
// Spilletest: korn flyttes fra lagerplassen til kornlåven, der det råtner mindre
static void test_restock_granary() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {30, 40, 400, 0};
    Settlement s(mild_valley(), d, default_building_types(), 7, p);
    CHECK(s.start(80, 80));
    const int barn = make_done(s, "kornlave", s.origin_x() - 14, s.origin_y(), 0);
    CHECK(barn >= 0);
    if (barn < 0) return;
    const int g = gi(Good::Grain);
    bool books = true;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        if (t % 100 == 0) books = books && s.books_ok();
    }
    int in_stores = 0;
    for (const Building& b : s.buildings())
        if (b.id != barn && b.state == BuildingState::Done) in_stores += b.stock[g];
    const int in_barn = s.buildings()[barn].stock[g];
    std::printf("kornlåve: %d korn i låven, %d igjen på andre lager\n", in_barn, in_stores);
    CHECK(books && in_barn > 250 && in_barn > 4 * in_stores);
}

// M8: bygg som koster stein. Plasserer type ved (x0, y0) (nærmeste lovlige plass) og gir id-en.
static int place_site(Settlement& s, const char* id, int x0, int y0) {
    const int type = s.type_index(id);
    auto [x, y] = find_place(s, type, x0, y0);
    if (x < 0) return -1;
    s.command_place(type, x, y);
    s.step();
    return s.building_at(x, y);
}

static bool run_until_done(Settlement& s, int b, int max_ticks, bool* books) {
    for (int t = 0; t < max_ticks && s.buildings()[b].state != BuildingState::Done; ++t) {
        s.step();
        if (t % 100 == 0) *books = *books && s.books_ok();
    }
    return s.buildings()[b].state == BuildingState::Done;
}

static void test_build_with_stone() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {60, 0, 900, 20};
    Settlement s(mild_valley(), d, default_building_types(), 11, p);
    CHECK(s.start(80, 80));
    const int barn = place_site(s, "kornlave", 70, 66);
    CHECK(barn >= 0);
    bool books = true;
    CHECK(run_until_done(s, barn, 8000, &books));
    CHECK(books);
    CHECK(s.buildings()[barn].stone_delivered == 12 && s.buildings()[barn].timber_delivered == 24);
    CHECK(s.stock_totals()[gi(Good::Stone)] == 8);
}

static void test_build_waits_for_stone() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {60, 0, 900, 0};
    Settlement s(mild_valley(), d, default_building_types(), 11, p);
    CHECK(s.start(80, 80));
    const int barn = place_site(s, "kornlave", 70, 66);
    CHECK(barn >= 0);
    for (int t = 0; t < 6000; ++t) s.step();
    const Building& b = s.buildings()[barn];
    CHECK(b.state == BuildingState::Site && b.timber_delivered == 24 && b.stone_delivered == 0 && b.work_done == 0);
}

// Gjennomgang: riving med stein levert og stein på vei
static void test_demolish_stone_site() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {60, 0, 900, 20};
    Settlement s(mild_valley(), d, default_building_types(), 11, p);
    CHECK(s.start(80, 80));
    const int barn = place_site(s, "kornlave", 70, 66);
    CHECK(barn >= 0);
    int t = 0;
    while (t < 6000 && !(s.buildings()[barn].stone_delivered > 0 && s.buildings()[barn].stone_reserved > 0)) { s.step(); ++t; }
    CHECK(s.buildings()[barn].stone_delivered > 0 && s.buildings()[barn].stone_reserved > 0);
    s.command_demolish(barn);
    s.step();
    CHECK(s.buildings()[barn].state == BuildingState::Removed);
    CHECK(s.buildings()[barn].stone_reserved == 0 && s.buildings()[barn].stone_delivered == 0);
    for (const Agent& a : s.agents()) CHECK(a.job.dest_building != barn && a.job.building != barn);
    for (int k = 0; k < 500; ++k) s.step();
    CHECK(s.books_ok());
    CHECK(s.goods_in_world(Good::Stone) == 20);   // all steinen tilbake (lageret har plass)
    CHECK(s.stock_totals()[gi(Good::Stone)] == 20);
}

static void test_demolish_stabbur() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {40, 0, 900, 20};
    Settlement s(mild_valley(), d, default_building_types(), 11, p);
    CHECK(s.start(80, 80));
    const int bur = place_site(s, "stabbur", 92, 90);
    CHECK(bur >= 0);
    bool books = true;
    CHECK(run_until_done(s, bur, 8000, &books));
    CHECK(s.stock_totals()[gi(Good::Stone)] == 14);
    const int64_t timber = s.goods_in_world(Good::Timber);
    s.command_demolish(bur);
    s.step();
    CHECK(s.buildings()[bur].state == BuildingState::Removed);
    CHECK(s.stock_totals()[gi(Good::Stone)] == 18);           // M45: stabburet har grunnmur – tre firedeler av steinen
    CHECK(s.goods_in_world(Good::Timber) == timber - 10 + 7); // og av tømmeret (avrundet ned)
    CHECK(s.books_ok() && books);
}
// M8: steinbrudd. Alle lovlige steinbruddplasser innen 60 ruter fra opphavet (hvert 3. punkt).
static std::vector<std::pair<int, int>> quarry_spots(const Settlement& s) {
    std::vector<std::pair<int, int>> out;
    const int q = s.type_index("steinbrudd");
    for (int y = s.origin_y() - 60; y <= s.origin_y() + 60; y += 3)
        for (int x = s.origin_x() - 60; x <= s.origin_x() + 60; x += 3)
            if (s.can_place(q, x, y)) out.push_back({x, y});
    return out;
}

static void test_quarry_place() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    const int q = s.type_index("steinbrudd"), bur = s.type_index("stabbur");
    auto spots = quarry_spots(s);
    std::printf("steinbrudd: %zu lovlige plasser innen 60 ruter\n", spots.size());
    CHECK(!spots.empty());
    for (auto [x, y] : spots) CHECK(s.quarry_stone(q, x, y) >= 0.2f);
    // En plass der et stabbur kan stå, men det er for lite stein: steinbrudd nektes
    bool found = false;
    for (int y = s.origin_y() - 30; y <= s.origin_y() + 30 && !found; ++y)
        for (int x = s.origin_x() - 30; x <= s.origin_x() + 30 && !found; ++x)
            if (s.can_place(bur, x, y) && s.can_place(bur, x + 1, y + 1) && s.quarry_stone(q, x, y) < 0.2f) {
                found = true;
                CHECK(!s.can_place(q, x, y) && !s.quarry_ok(q, x, y));
            }
    CHECK(found);
}

static int quarry_at(Settlement& s, int x, int y, int workers) {
    const int q = s.type_index("steinbrudd");
    s.command_place(q, x, y);
    s.step();
    const int b = s.building_at(x, y);
    s.debug_finish_building(b);
    if (workers > 0) s.command_set_workers(b, workers);
    return b;
}

static void test_quarry_produces() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    auto spots = quarry_spots(s);
    CHECK(!spots.empty());
    const int b = quarry_at(s, spots[0].first, spots[0].second, 4);
    bool books = true, max_ok = true;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        if (t % 100 == 0) books = books && s.books_ok();
        max_ok = max_ok && s.buildings()[b].stone_stack <= 30;
    }
    std::printf("steinbrudd: rikhet %.2f, %d stein i lager, %d i stakken\n", s.buildings()[b].quarry_richness,
                s.stock_totals()[gi(Good::Stone)], s.buildings()[b].stone_stack);
    CHECK(books && max_ok);
    CHECK(s.stock_totals()[gi(Good::Stone)] > 0);
    if (s.buildings()[b].stone_stack > 0) CHECK(s.demolish_block_reason(b) == "The quarry has stone in the stack");
}

static void test_quarry_rate() {
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    Settlement probe(v, d, 42);
    CHECK(probe.start(500, 500));
    const int q = probe.type_index("steinbrudd");
    auto spots = quarry_spots(probe);
    CHECK(!spots.empty());
    auto lo = spots[0], hi = spots[0];
    for (auto sp : spots) {
        if (probe.quarry_stone(q, sp.first, sp.second) < probe.quarry_stone(q, lo.first, lo.second)) lo = sp;
        if (probe.quarry_stone(q, sp.first, sp.second) > probe.quarry_stone(q, hi.first, hi.second)) hi = sp;
    }
    const float rlo = probe.quarry_stone(q, lo.first, lo.second), rhi = probe.quarry_stone(q, hi.first, hi.second);
    int64_t made[2] = {0, 0};
    for (int k = 0; k < 2; ++k) {
        Settlement s(v, d, 42);
        CHECK(s.start(500, 500));
        auto sp = k == 0 ? lo : hi;
        quarry_at(s, sp.first, sp.second, 2);
        for (int t = 0; t < 4000; ++t) s.step();
        made[k] = s.goods_in_world(Good::Stone);
    }
    std::printf("steinbrudd: rikhet %.2f gir %lld stein, rikhet %.2f gir %lld\n", rlo, static_cast<long long>(made[0]), rhi,
                static_cast<long long>(made[1]));
    CHECK(rhi - rlo > 0.1f);
    CHECK(made[1] > made[0]);
}

static void test_quarry_full_stack() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 0, 0, 0};
    p.hunger_days = 100000;  // ingen mat (lageret rives), men ingen skal sulte i hjel i testen
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42, p);
    CHECK(s.start(500, 500));
    s.command_demolish(0);  // ingen lager: steinen blir liggende i stakken
    s.step();
    CHECK(s.buildings()[0].state == BuildingState::Removed);
    auto spots = quarry_spots(s);
    CHECK(!spots.empty());
    const int b = quarry_at(s, spots[0].first, spots[0].second, 4);
    int t = 0;
    while (t < 8000 && s.buildings()[b].stone_stack < 30) { s.step(); ++t; }

    CHECK(s.buildings()[b].stone_stack == 30);
    bool quiet = true;
    for (int k = 0; k < 300; ++k) {
        s.step();
        for (const Agent& a : s.agents()) quiet = quiet && a.job.kind != JobKind::Quarry;
    }
    CHECK(quiet && s.buildings()[b].stone_stack == 30 && s.buildings()[b].quarry_reserved == 0);
    CHECK(s.books_ok());
}


// Steinbryterne bærer selv når stakken er full, og en tomt som venter på stein får den før rydding og annet
static void test_quarry_workers_haul() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    auto spots = quarry_spots(s);
    CHECK(!spots.empty());
    const int b = quarry_at(s, spots[0].first, spots[0].second, 4);
    const int bur = s.type_index("stabbur");
    auto [x, y] = find_place(s, bur, 510, 500);
    s.command_place(bur, x, y);
    s.step();
    const int site = s.building_at(x, y);
    CHECK(site >= 0);
    bool own = false;
    int t = 0;
    for (; t < 8000 && s.buildings()[site].stone_delivered < s.cost_stone(s.buildings()[site]); ++t) {
        s.step();
        for (size_t i = 0; i < s.agents().size(); ++i)
            own = own || (s.workplace(static_cast<int>(i)) == b && s.agents()[i].job.kind == JobKind::HaulFromStack);
    }
    std::printf("steinbrudd: steinbryterne bar selv %s, tomta fikk steinen etter %d tick\n", own ? "ja" : "nei", t);
    CHECK(s.buildings()[site].stone_delivered >= s.cost_stone(s.buildings()[site]));
    CHECK(s.books_ok());
}

// Gjennomgang: lageret steinen skal til, rives mens den er på vei; steinen bæres til det neste lageret
static void test_quarry_store_demolished() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 0, 0, 0};   // startlageret er tomt og kan rives
    p.hunger_days = 100000;
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42, p);
    CHECK(s.start(500, 500));
    auto spots = quarry_spots(s);
    CHECK(!spots.empty());
    quarry_at(s, spots[0].first, spots[0].second, 4);
    bool hit = false;
    for (int t = 0; t < 6000 && !hit; ++t) {
        s.step();
        bool bound = false;
        for (const Agent& a : s.agents()) bound = bound || (a.job.kind == JobKind::HaulFromStack && a.job.dest_building == 0);
        if (bound && s.stock_totals()[gi(Good::Stone)] == 0) {
            s.command_demolish(0);
            s.step();
            hit = s.buildings()[0].state == BuildingState::Removed;
        }
    }
    CHECK(hit);
    CHECK(s.books_ok());
    const int store = make_done(s, "lager", s.origin_x() + 12, s.origin_y() + 12, 0);
    CHECK(store >= 0);
    for (int t = 0; t < 3000; ++t) s.step();
    int carrying = 0;
    for (const Agent& a : s.agents()) carrying += a.carry_good == Good::Stone ? a.carry : 0;
    std::printf("steinbrudd: lageret revet underveis; %d stein i det nye lageret, %d bæres\n",
                s.buildings()[store].stock[gi(Good::Stone)], carrying);
    CHECK(s.books_ok());
    CHECK(s.buildings()[store].stock[gi(Good::Stone)] > 0);
}

// Gjennomgang: en stakk med oddetall stein må kunne tømmes når ingen bryter mer, ellers kan bruddet aldri rives
static void test_quarry_stack_drains() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {0, 0, 0, 0};
    p.hunger_days = 100000;
    p.tracks = false;
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42, p);
    CHECK(s.start(500, 500));
    s.command_demolish(0);  // ingen lager mens stakken fylles
    s.step();
    auto spots = quarry_spots(s);
    CHECK(!spots.empty());
    const int b = quarry_at(s, spots[0].first, spots[0].second, 4);
    int t = 0;
    while (t < 8000 && s.buildings()[b].stone_stack < 7) { s.step(); ++t; }
    s.command_set_workers(b, 0);
    for (int k = 0; k < 600; ++k) s.step();  // den som bryter, gjør ferdig
    const int left = s.buildings()[b].stone_stack;
    std::printf("steinbrudd: %d stein i stakken uten arbeidere\n", left);
    CHECK(left % 2 == 1);
    const int store = make_done(s, "lager", s.origin_x() + 12, s.origin_y() + 12, 0);
    CHECK(store >= 0);
    for (int k = 0; k < 4000 && s.buildings()[b].stone_stack > 0; ++k) s.step();
    CHECK(s.buildings()[b].stone_stack == 0);
    CHECK(s.demolish_block_reason(b).empty());
    CHECK(s.books_ok());
}

// Gjennomgang: «Bygda» viser stein som kan brukes, ikke stein som er bygd inn i ferdige bygg
static void test_overview_stone_usable() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {40, 0, 900, 20};
    Settlement s(mild_valley(), d, default_building_types(), 11, p);
    CHECK(s.start(80, 80));
    const int bur = place_site(s, "stabbur", 92, 90);
    CHECK(bur >= 0);
    bool books = true;
    CHECK(run_until_done(s, bur, 8000, &books));
    CHECK(s.overview().stone == s.stock_totals()[gi(Good::Stone)]);
}

static void test_quarry_clears_boulders() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    const int q = s.type_index("steinbrudd");
    int px = -1, py = -1;
    for (int y = s.origin_y() - 60; y <= s.origin_y() + 60 && px < 0; ++y)
        for (int x = s.origin_x() - 60; x <= s.origin_x() + 60 && px < 0; ++x) {
            if (!s.can_place(q, x, y)) continue;
            for (int yy = y; yy < y + 3; ++yy)
                for (int xx = x; xx < x + 3; ++xx)
                    if (object_kind(s.objects()(xx, yy)) == kOBoulder) { px = x; py = y; }
        }
    std::printf("steinbrudd over blokk: (%d, %d)\n", px, py);
    CHECK(px >= 0);
    if (px < 0) return;
    s.command_place(q, px, py);
    s.step();
    const int b = s.building_at(px, py);
    bool books = true;
    CHECK(run_until_done(s, b, 12000, &books));
    for (int yy = py; yy < py + 3; ++yy)
        for (int xx = px; xx < px + 3; ++xx) CHECK(object_kind(s.objects()(xx, yy)) != kOBoulder);
    CHECK(books);
}
// M8: kornsvinn. Ingen spiser (sulten står stille), all mat i lagrene.
static SettlementParams spoil_params(int grain) {
    SettlementParams p;
    p.start_goods = {0, 0, grain, 0};
    p.hunger_days = 100000;
    return p;
}

static void run_days(Settlement& s, int days) {
    const int target = s.day_of_year() + days;
    while (s.day_of_year() < target) s.step();
}

static void test_spoil_store() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, spoil_params(1000));
    CHECK(s.start(80, 80));
    run_days(s, 100);
    const int lost = 1000 - s.stock_totals()[gi(Good::Grain)];
    std::printf("svinn: %d av 1000 korn på 100 dager i lageret (spoiled_year %d)\n", lost, s.overview().spoiled_year);
    CHECK(lost >= 46 && lost <= 52);
    CHECK(s.overview().spoiled_year == lost);
    CHECK(s.books_ok());
}

static void test_spoil_storehouses() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, spoil_params(1000));
    CHECK(s.start(80, 80));
    const int barn = make_done(s, "kornlave", 66, 66, 0);
    const int bur = make_done(s, "stabbur", 94, 94, 0);
    CHECK(barn >= 0 && bur >= 0);
    s.debug_move_stock(0, barn, Good::Grain, 600);
    s.debug_move_stock(0, bur, Good::Grain, 200);
    s.command_set_priority(WorkKind::Haul, kPriorityOff);   // kornet skal ligge der det er (ingen flytting til låven)
    run_days(s, 100);
    const int in_store = s.buildings()[0].stock[gi(Good::Grain)], in_barn = s.buildings()[barn].stock[gi(Good::Grain)];
    const int in_bur = s.buildings()[bur].stock[gi(Good::Grain)];
    std::printf("svinn: lager 200 → %d, kornlåve 600 → %d, stabbur 200 → %d\n", in_store, in_barn, in_bur);
    CHECK(200 - in_store >= 8 && 200 - in_store <= 11);
    CHECK(600 - in_barn >= 4 && 600 - in_barn <= 7);
    CHECK(in_bur == 200);
    CHECK(s.books_ok());
}

// Gjennomgang: korn som er reservert for henting (spising, bæring) råtner ikke
static void test_spoil_skips_reserved() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, spoil_params(1000));
    CHECK(s.start(80, 80));
    s.debug_reserve_out(0, Good::Grain, 1000);
    run_days(s, 50);
    CHECK(s.buildings()[0].stock[gi(Good::Grain)] == 1000);
    CHECK(s.overview().spoiled_year == 0);
}

static void test_spoil_resets_year() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, spoil_params(1000));
    CHECK(s.start(80, 80));
    while (s.day_of_year() < 364) s.step();
    const int before = s.overview().spoiled_year;
    while (s.day_of_year() != 1) s.step();
    std::printf("svinn: %d i år 1, %d etter nyttår\n", before, s.overview().spoiled_year);
    CHECK(before > 100);
    CHECK(s.overview().spoiled_year < 5);
    CHECK(s.overview().stone == 0);
}
// M8: lagring med steinbrudd i drift, halvt levert kornlåve og påbegynt svinn
static void test_save_quarry_roundtrip() {
    PeopleData d = test_people_data();
    auto v = std::make_shared<const Valley>(valley42());
    Settlement s(v, d, 42);
    CHECK(s.start(500, 500));
    auto spots = quarry_spots(s);
    CHECK(!spots.empty());
    const int q = quarry_at(s, spots[0].first, spots[0].second, 4);
    const int barn = place_site(s, "kornlave", s.origin_x() - 15, s.origin_y() + 10);
    CHECK(barn >= 0);
    for (int t = 0; t < 3000; ++t) s.step();
    const Building& b = s.buildings()[barn];
    std::printf("lagring M8: kornlåve tømmer %d stein %d (res %d), steinbrudd stakk %d, svinn %.2f\n", b.timber_delivered,
                b.stone_delivered, b.stone_reserved, s.buildings()[q].stone_stack, s.buildings()[0].spoil_acc);
    CHECK(b.state == BuildingState::Site);
    CHECK(s.buildings()[0].spoil_acc > 0);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = load_bytes(v, bytes, &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash());
    CHECK(l->save() == bytes);
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    // Lagringer fra M7 (versjon 1) avvises
    std::vector<uint8_t> old = bytes;
    old[4] = 1; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (1)");
}

// M9: lagring midt i vinteren: ett fjøs sulter, ett yster (ost i stakken), slåtteng og løse kyr
static void test_save_barn_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.start_cows = 14;   // 6 + 6 i fjøs, 2 løse
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int fed = barn_at(s, 2);
    const int hungry = make_done(s, "fjos", s.origin_x() - 14, s.origin_y(), 0);
    const int m = make_done(s, "slatteng", s.origin_x(), s.origin_y() + 14, 2);
    CHECK(fed >= 0 && hungry >= 0 && m >= 0);
    run_to_day(s, 205);
    s.debug_set_hay(fed, 60);
    run_to_day(s, 215);
    for (int t = 0; t < 3000 && s.buildings()[fed].cheese_stack == 0; ++t) s.step();
    std::printf("lagring M9: sulter %d dager, ost i stakken %d, løse kyr %d, høy %d\n", s.buildings()[hungry].hungry_days,
                s.buildings()[fed].cheese_stack, s.loose_cows(), s.buildings()[fed].hay);
    CHECK(s.buildings()[hungry].hungry_days > 0 && s.buildings()[fed].cheese_stack > 0 && s.loose_cows() > 0);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);  // samme parametre
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash());
    CHECK(l->save() == bytes);
    CHECK(l->loose_cows() == s.loose_cows() && l->cows_died_year() == s.cows_died_year() && l->calves_year() == s.calves_year());
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    CHECK(l->overview().cows == s.overview().cows);
    // Lagringer fra M8 (versjon 2) avvises
    std::vector<uint8_t> old = bytes;
    old[4] = 2; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (2)");
}

// ---- M10: vær ---------------------------------------------------------------------------
// Testdal med jevn nedbør og mild vinter (ingen frost å dø av)
static std::shared_ptr<const Valley> precip_valley(float precip) {
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);
    v.precip = GridF(160, 160, precip);
    return share(v);
}

// Kjør til neste dag er behandlet (været trekkes i første tick etter dagskiftet)
static void next_day(Settlement& s) {
    const int d0 = s.day_of_year();
    while (s.day_of_year() == d0) s.step();
    s.step();
}

// Andel våte dager over tre år; sjekker samtidig snø på kuldegrader og regn ellers (v0.56), og at snøen
// bare smelter på plussgrader
static double wet_share(float precip) {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(4);
    Settlement s(precip_valley(precip), d, default_building_types(), 61, p);
    CHECK(s.start(80, 80));
    int wet = 0, n = 0;
    bool melt_ok = true;
    for (int i = 0; i < 3 * 365; ++i) {
        const float before = s.snow_water();
        next_day(s);
        ++n;
        const float t = s.temperature();
        if (s.snow_water() < before) melt_ok = melt_ok && t > 0;
        if (!s.wet()) { CHECK(s.weather() == Weather::Dry); continue; }
        ++wet;
        CHECK(s.weather() == (t <= p.snow_temp ? Weather::Snow : Weather::Rain));
    }
    CHECK(melt_ok);
    return static_cast<double>(wet) / n;
}

// v0.56: snøen legger seg om vinteren og ligger til den smelter på plussgrader; mer snø smelter senere
// M73 fase 0: millimeter nedbør, smelting og regn på snø
static void test_snow_depth() {
    PeopleData d = test_people_data();
    std::shared_ptr<const Valley> vp;
    auto make = [&](float winter, float summer) {   // samme temperatur hele året, uten støy
        Valley v = make_test_valley(160, 160);
        v.t_winter = GridF(160, 160, winter);
        v.t_summer = GridF(160, 160, summer);
        v.precip = GridF(160, 160, 0.4f);
        SettlementParams p = calm_params(4);
        p.hunger_days = 100000;
        p.temp_noise = p.temp_noise_daily = 0;
        vp = share(v);
        auto s = std::make_unique<Settlement>(vp, d, default_building_types(), 61, p);
        CHECK(s->start(80, 80));
        return s;
    };
    auto force = [](Settlement& s, Weather w) { s.debug_set_weather(w); next_day(s); };
    // 1 cm per mm ved 0 °C, 1,5 ved −10 og 2 ved −20 og kaldere (før setningen: 5 % av det over tettpakket)
    const float w = 0.4f, mm = (300 + 300 * w + 2900 * w * w) / 365.f / (0.12f + 0.33f * w);
    for (auto [t, k] : {std::pair<float, float>{0.f, 1.f}, {-10.f, 1.5f}, {-20.f, 2.f}, {-35.f, 2.f}}) {
        auto s = make(t, t);
        s->debug_set_snow(0);
        force(*s, Weather::Snow);
        CHECK(std::fabs(s->snow_water() - mm) < 0.01f);
        const float fresh = mm * k, settled = fresh - 0.05f * (fresh - 0.25f * mm);
        CHECK(std::fabs(s->snow_cm() - settled) < 0.05f);
    }
    // Regn på snø tar mer enn samme temperatur uten regn, og regn ved plussgrader legger ingen snø
    auto wet = make(3.f, 3.f), dry = make(3.f, 3.f);
    for (Settlement* s : {wet.get(), dry.get()}) s->debug_set_snow(60);
    force(*wet, Weather::Rain);
    force(*dry, Weather::Dry);
    CHECK(wet->snow_cm() < dry->snow_cm() - 1 && wet->snow_water() < dry->snow_water() && dry->snow_cm() < 60);
    for (int i = 0; i < 60; ++i) {
        force(*wet, Weather::Rain);
        CHECK(wet->snow_cm() >= 0 && wet->snow_water() >= 0);
    }
    CHECK(wet->snow_cm() == 0 && wet->snow_water() == 0);
    // Årsnedbøren stemmer omtrent, og nedbøren er 0 på tørre dager
    auto y = make(-8.f, 15.f);
    double sum = 0;
    for (int i = 0; i < 365 * 12; ++i) {
        next_day(*y);
        CHECK(y->wet() == (y->precip_mm() > 0) || y->precip_mm() == 0);
        sum += y->precip_mm();
    }
    const double year = sum / 12, want = 300 + 300 * w + 2900 * w * w;
    std::printf("nedbør: %.0f mm i året (ventet %.0f)\n", year, want);
    CHECK(std::fabs(year - want) < 0.15 * want);
    // Lagring midt i vinteren
    y->debug_set_snow(80);
    next_day(*y);
    const auto bytes = y->save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), y->params(), bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == y->state_hash() && l->snow_water() == y->snow_water());
}

static void test_snow_cover() {
    PeopleData d = test_people_data();
    auto run = [&](float per_day, float* max_cm, int* melt_day) {
        Valley v = make_test_valley(160, 160);
        v.t_winter = GridF(160, 160, -8.f);
        v.precip = GridF(160, 160, 1.5f);
        SettlementParams p = calm_params(4);
        p.hunger_days = 100000;
        p.precip_mm_base *= per_day; p.precip_mm_linear *= per_day; p.precip_mm_square *= per_day;
        Settlement s(share(v), d, default_building_types(), 61, p);
        CHECK(s.start(80, 80));
        *max_cm = 0;
        *melt_day = -1;
        for (int i = 0; i < 365 + 120; ++i) {
            next_day(s);
            *max_cm = std::max(*max_cm, s.snow_cm());
            if (i > 365 && *melt_day < 0 && s.snow_cm() <= 0) *melt_day = s.day_of_year();
        }
        std::printf("snø med %.1f ganger nedbøren: mest %.0f cm, borte dag %d i år 2\n", per_day, *max_cm, *melt_day);
    };
    float max_a, max_b;
    int melt_a, melt_b;
    run(0.3f, &max_a, &melt_a);
    run(0.6f, &max_b, &melt_b);
    CHECK(max_a > 30 && max_b > max_a && melt_a > 0 && melt_b > melt_a);
}

static void test_weather_share() {
    const double dry = wet_share(0.2f), wetv = wet_share(1.0f);
    std::printf("  vær: våte dager %.3f (nedbør 0,2) og %.3f (nedbør 1,0)\n", dry, wetv);
    CHECK(dry >= 0.12 && dry <= 0.26);
    CHECK(wetv >= 0.38 && wetv <= 0.52);
    CHECK(wetv - dry >= 0.15);
}

static void test_weather_persist() {
    PeopleData d = test_people_data();
    Settlement s(precip_valley(1.0f), d, default_building_types(), 62, calm_params(4));
    CHECK(s.start(80, 80));
    int ww = 0, w = 0, dw = 0, dd = 0;
    bool prev = s.wet();
    for (int i = 0; i < 3 * 365; ++i) {
        next_day(s);
        if (prev) { ++w; ww += s.wet(); }
        else { ++dd; dw += s.wet(); }
        prev = s.wet();
    }
    CHECK(w > 0 && dd > 0);
    const double pww = static_cast<double>(ww) / w, pdw = static_cast<double>(dw) / dd;
    std::printf("  vær: P(vått|vått) %.3f, P(vått|tørt) %.3f\n", pww, pdw);
    CHECK(pww > pdw + 0.2);
}

static void test_weather_forecast() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(4);
    Settlement s(precip_valley(0.6f), d, default_building_types(), 63, p);
    CHECK(s.start(80, 80));
    CHECK(std::fabs(s.wetness() - 0.6f) < 1e-4f);
    CHECK(!s.wet());   // dag 0 er tørr
    const float pr = p.rain_base + p.rain_per_precip * s.wetness(), r = p.rain_persist;
    bool seen_wet = false, seen_dry = false;
    for (int i = 0; i < 120; ++i) {
        next_day(s);
        const float want1 = s.wet() ? pr + r * (1 - pr) : pr * (1 - r);
        CHECK(std::fabs(s.rain_chance(1) - want1) < 1e-4f);
        CHECK(std::fabs(s.rain_chance(3) - pr) < std::fabs(s.rain_chance(1) - pr));
        CHECK(s.rain_chance(2) >= 0.f && s.rain_chance(2) <= 1.f);
        (s.wet() ? seen_wet : seen_dry) = true;
    }
    CHECK(seen_wet && seen_dry);
}

// Været har egen generator: alt annet går likt om det regner hele tiden eller aldri
static void test_weather_independent() {
    PeopleData d = test_people_data();
    SettlementParams p0 = pairing_params(), p1 = pairing_params();
    p0.rain_base = p0.rain_per_precip = 0.f;
    p1.rain_base = 1.f;
    Settlement a(mild_valley(), d, default_building_types(), 64, p0);
    Settlement b(mild_valley(), d, default_building_types(), 64, p1);
    CHECK(a.start(80, 80));
    CHECK(b.start(80, 80));
    for (int t = 0; t < kTicksPerYear; ++t) { a.step(); b.step(); }
    int wet_a = 0, wet_b = 0;
    next_day(a); next_day(b);
    wet_a += a.wet(); wet_b += b.wet();
    CHECK(wet_a == 0 && wet_b == 1);
    CHECK(a.rng_state() == b.rng_state());
    CHECK(a.people().size() == b.people().size());
    for (size_t i = 0; i < a.people().size() && i < b.people().size(); ++i) {
        const Person &x = a.people()[i], &y = b.people()[i];
        CHECK(x.dead == y.dead && x.partner == y.partner && x.children == y.children);
    }
}

static void test_weather_streaks() {
    PeopleData d = test_people_data();
    Settlement s(precip_valley(0.6f), d, default_building_types(), 65, calm_params(4));
    CHECK(s.start(80, 80));
    int dry = 1, wet = 0;   // dag 0 er tørr
    CHECK(s.dry_streak() == 1 && s.wet_streak() == 0);
    for (int i = 0; i < 300; ++i) {
        next_day(s);
        if (s.wet()) { ++wet; dry = 0; }
        else { ++dry; wet = 0; }
        CHECK(s.dry_streak() == dry && s.wet_streak() == wet);
    }
}

// ---- M10: gras og hesjer ----------------------------------------------------------------
static void test_rack_type() {
    const auto& g = default_goods();
    CHECK(g.size() == 32 && kGoodCount == 32);   // M14: fisk, M26: mel, M27: bord, M28: myrmalm og jern, M29: kjøtt, M30: lin og klær sist
    CHECK(g[gi(Good::Grass)].id == "gras" && g[6].name == "Grass" && g[6].weight == 2 && g[6].carry == 4);
    const auto& t = default_building_types();
    CHECK(t.size() == 34);   // M29: jegerbu, M30: linåker og vevstue sist; M12: seter etter hesja, M13: bro etter setra, M14: fiskebu, M19: voller, M26: kvernhus, M27: sagbruk, M28: malmgrop og blesterovn sist
    const BuildingType& h = t[10];
    CHECK(h.id == "hesje" && h.name == "Hesje" && h.w == 1 && h.h == 4 && h.cost_timber == 2 && h.work == 40);
    CHECK(h.hay_rack && h.hay_capacity == 40 && !h.walkable && h.slots == 0 && h.cows_capacity == 0);
    CHECK(t[8].crop_good() == Good::Grass && t[3].crop_good() == Good::Grain);
    for (const BuildingType& b : t) CHECK(!b.takes(Good::Grass));
    CHECK(SettlementParams().dry_mix_max == 0.3f);
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    CHECK(s.nearest_store(80, 80, Good::Grass, 0, false) == -1);
    CHECK(s.nearest_store(80, 80, Good::Hay, 0, false) >= 0);
}

static int rack_grass(const Settlement& s) {
    int n = 0;
    for (const Building& b : s.buildings())
        if (b.state == BuildingState::Done && s.building_types()[b.type].hay_rack) n += b.hay;
    return n;
}

// Slått gras henges på hesjer, aldri i lager; den nærmeste hesja fylles først
static void test_hang_grass() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    const int r1 = make_done(s, "hesje", 104, 80, 0);
    const int r2 = make_done(s, "hesje", 108, 80, 0);
    CHECK(m >= 0 && r1 >= 0 && r2 >= 0);
    if (m < 0 || r1 < 0 || r2 < 0) return;
    bool order = true, books = true;
    while (s.day_of_year() < 90) {
        s.step();
        const Building &a = s.buildings()[r1], &b = s.buildings()[r2];
        if (b.hay + b.hay_reserved_in > 0 && a.hay + a.hay_reserved_in < 40 && a.dryness < 0.3f) order = false;
        if (s.tick() % 100 == 0) books = books && s.books_ok();
    }
    std::printf("hesjer: %d gras på hesjer (%d og %d), %d i stakken, %lld slått\n", rack_grass(s), s.buildings()[r1].hay,
                s.buildings()[r2].hay, s.buildings()[m].grain_stack, static_cast<long long>(s.produced(Good::Grass)));
    CHECK(s.produced(Good::Grass) > 0 && rack_grass(s) > 0);
    CHECK(s.buildings()[r1].hay == 40 && s.buildings()[r2].hay > 0);
    CHECK(s.stock_totals()[gi(Good::Grass)] == 0 && s.stock_totals()[gi(Good::Hay)] == 0);
    CHECK(s.produced(Good::Hay) == 0);
    CHECK(order && books && s.books_ok());
}

// Review Focus 1: hesja rives mens en bærer gras til den – graset havner på ei annen hesje eller i stakken
static void test_grass_never_stored() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    const int r1 = make_done(s, "hesje", 104, 80, 0);
    CHECK(m >= 0 && r1 >= 0);
    if (m < 0 || r1 < 0) return;
    int carrier = -1;
    while (carrier < 0 && s.day_of_year() < 100) {
        s.step();
        for (size_t k = 0; k < s.agents().size(); ++k) {
            const Agent& a = s.agents()[k];
            if (a.job.kind == JobKind::HangHay && a.job.stage == 1 && a.job.dest_building == r1 && a.carry > 0 &&
                s.buildings()[r1].hay == 0)
                carrier = static_cast<int>(k);
        }
    }
    CHECK(carrier >= 0);
    if (carrier < 0) return;
    const int r2 = make_done(s, "hesje", 108, 80, 0);
    CHECK(r2 >= 0);
    CHECK(s.demolish_block_reason(r1).empty());
    s.command_demolish(r1);
    bool redirected = false;
    for (int t = 0; t < 2000 && s.agents()[carrier].carry > 0; ++t) {
        s.step();
        const Agent& a = s.agents()[carrier];
        if (a.carry > 0 && a.job.kind == JobKind::HangHay && (a.job.dest_building == r2 || a.job.dest_building == m))
            redirected = true;
    }
    CHECK(s.buildings()[r1].state == BuildingState::Removed);
    CHECK(redirected && s.agents()[carrier].carry == 0);
    CHECK(s.lost(Good::Grass) == 0 && s.stock_totals()[gi(Good::Grass)] == 0 && s.books_ok());
    CHECK(s.goods_in_world(Good::Grass) == s.produced(Good::Grass) - s.consumed(Good::Grass));

    // Uten hesjer: graset legges i slåttengstakken; uten slåtteng er det tapt
    Settlement u(share(make_test_valley(160, 160)), d, 16);
    CHECK(u.start(80, 80));
    const int um = make_done(u, "slatteng", 95, 80, 0);
    CHECK(um >= 0);
    if (um < 0) return;
    u.debug_carry(3, Good::Grass, 4);
    for (int t = 0; t < 2000 && u.agents()[3].carry > 0; ++t) u.step();
    CHECK(u.agents()[3].carry == 0 && u.buildings()[um].grain_stack == 4 && u.lost(Good::Grass) == 0 && u.books_ok());
    Settlement w(share(make_test_valley(160, 160)), d, 16);
    CHECK(w.start(80, 80));
    w.debug_carry(3, Good::Grass, 4);
    for (int t = 0; t < 200 && w.agents()[3].carry > 0; ++t) w.step();
    CHECK(w.agents()[3].carry == 0 && w.lost(Good::Grass) == 4 && w.stock_totals()[gi(Good::Grass)] == 0 && w.books_ok());
}

// Nesten tørre hesjer får ikke nytt vått gras; ellers blir tørrheten et snitt vektet etter mengde
static void test_rack_mix() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    const int dry = make_done(s, "hesje", 104, 80, 0);
    const int wet = make_done(s, "hesje", 108, 80, 0);
    CHECK(m >= 0 && dry >= 0 && wet >= 0);
    if (m < 0 || dry < 0 || wet < 0) return;
    run_to_day(s, 80);   // graset er modent; hesjene settes nå (M10: ellers tørker de i vær fra dag 0)
    s.debug_set_rack(dry, 10, 0.5f);
    s.debug_set_rack(wet, 10, 0.2f);
    // Første gang det henges gras på den våte hesja (uten dagskifte i samme tick): vektet snitt
    bool hung = false;
    while (!hung && s.day_of_year() < 100) {
        const int h0 = s.buildings()[wet].hay, d0 = s.day_of_year();
        const float dry0 = s.buildings()[wet].dryness;
        s.step();
        const Building& b = s.buildings()[wet];
        if (b.hay > h0 && s.day_of_year() == d0) {
            hung = true;
            std::printf("hesjer: tørrhet %.3f med %d gras\n", b.dryness, b.hay);
            CHECK(std::fabs(b.dryness - dry0 * h0 / b.hay) < 1e-4f);
        }
    }
    const Building& a = s.buildings()[dry];
    CHECK(hung && a.hay == 10 && a.hay_reserved_in == 0 && a.dryness >= 0.3f);
    CHECK(s.books_ok());
}

// ---- M10: tørking, inn i løa, råte og vinter ---------------------------------------------
// Tving været de neste n dagene og kjør gjennom dem
static void force_days(Settlement& s, Weather w, int n) {
    for (int i = 0; i < n; ++i) {
        s.debug_set_weather(w);
        next_day(s);
    }
}

static void test_drying() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 71, calm_params(4));
    CHECK(s.start(80, 80));
    const int r = make_done(s, "hesje", 95, 80, 0);
    CHECK(r >= 0);
    if (r < 0) return;
    s.debug_set_rack(r, 40, 0.f);
    force_days(s, Weather::Dry, 13);
    CHECK(s.buildings()[r].dryness < 1.f && !s.hay_ready(s.buildings()[r]));
    CHECK(std::fabs(s.buildings()[r].dryness - 13.f / 14.f) < 1e-4f);
    force_days(s, Weather::Dry, 1);
    CHECK(s.buildings()[r].dryness == 1.f && s.dry_streak() >= 3 && s.hay_ready(s.buildings()[r]));

    // Én våt dag: tørrheten faller 0,035, og høyet er ikke klart før etter tre nye tørre dager
    Settlement u(mild_valley(), d, default_building_types(), 72, calm_params(4));
    CHECK(u.start(80, 80));
    const int ur = make_done(u, "hesje", 95, 80, 0);
    CHECK(ur >= 0);
    if (ur < 0) return;
    u.debug_set_rack(ur, 40, 1.f);
    force_days(u, Weather::Rain, 1);
    CHECK(u.wet() && std::fabs(u.buildings()[ur].dryness - 0.965f) < 1e-5f && !u.hay_ready(u.buildings()[ur]));
    force_days(u, Weather::Dry, 2);
    CHECK(u.buildings()[ur].dryness == 1.f && !u.hay_ready(u.buildings()[ur]));
    force_days(u, Weather::Dry, 1);
    CHECK(u.hay_ready(u.buildings()[ur]));
    CHECK(u.books_ok());
}

// Klart høy bæres inn (gras brukt, høy laget); fjøset henter fra klar hesje, aldri fra uklar
static void test_hay_in() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 73, calm_params(8));
    CHECK(s.start(80, 80));
    const int r = make_done(s, "hesje", 95, 80, 0);
    CHECK(r >= 0);
    if (r < 0) return;
    s.debug_set_rack(r, 40, 1.f);
    const int64_t grass0 = s.consumed(Good::Grass), hay0 = s.produced(Good::Hay);
    force_days(s, Weather::Dry, 3);
    for (int t = 0; t < 3000 && s.buildings()[r].hay > 0; ++t) s.step();
    CHECK(s.buildings()[r].hay == 0 && s.buildings()[r].hay_reserved_out == 0 && s.buildings()[r].dryness == 0.f);
    CHECK(s.consumed(Good::Grass) - grass0 == 40 && s.produced(Good::Hay) - hay0 == 40);
    for (int t = 0; t < 1000; ++t) s.step();
    CHECK(s.stock_totals()[gi(Good::Hay)] == 40 && s.books_ok());

    Settlement b(mild_valley(), d, default_building_types(), 74, calm_params(4));
    CHECK(b.start(80, 80));
    const int ready = make_done(b, "hesje", 95, 80, 0);
    const int wet = make_done(b, "hesje", 65, 80, 0);
    const int barn = barn_at(b, 2);
    CHECK(ready >= 0 && wet >= 0 && barn >= 0);
    if (ready < 0 || wet < 0 || barn < 0) return;
    b.debug_set_rack(ready, 40, 1.f);
    b.debug_set_rack(wet, 40, 0.5f);
    bool from_ready = false, from_wet = false;
    for (int i = 0; i < 6; ++i) {
        b.debug_set_weather(Weather::Dry);
        const int d0 = b.day_of_year();
        for (bool crossed = false; !crossed;) {   // til dagen etter er behandlet
            crossed = b.day_of_year() != d0;
            b.step();
            for (const Agent& a : b.agents()) {
                from_ready = from_ready || (a.job.kind == JobKind::FetchHay && a.job.building == ready);
                from_wet = from_wet || (a.job.kind == JobKind::FetchHay && a.job.building == wet) ||
                           (a.job.kind == JobKind::HaulFromStack && a.job.building == wet);
            }
        }
    }
    std::printf("hesjer: fjøset har %d høy, klar hesje %d, uklar %d\n", b.buildings()[barn].hay, b.buildings()[ready].hay,
                b.buildings()[wet].hay);
    CHECK(from_ready && !from_wet && b.buildings()[barn].hay > 0 && b.buildings()[wet].hay == 40);
    CHECK(b.books_ok());
}

// Review Focus 2: høy som en bærer har reservert, råtner ikke i et regnvær
static void test_reserved_hay_safe() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(8);
    p.rot_after = 0;   // råte fra første våte dag
    Settlement s(mild_valley(), d, default_building_types(), 75, p);
    CHECK(s.start(80, 80));
    const int r = make_done(s, "hesje", 150, 80, 0);   // langt unna: bæreren er på vei over et dagskifte
    CHECK(r >= 0);
    if (r < 0) return;
    s.debug_set_rack(r, 40, 1.f);
    force_days(s, Weather::Dry, 2);
    s.debug_set_weather(Weather::Dry);
    while (s.buildings()[r].hay_reserved_out == 0 && s.day_of_year() < 30) s.step();
    CHECK(s.buildings()[r].hay_reserved_out > 0);
    bool safe = true, rotted_reserved = false;
    for (int i = 0; i < 4; ++i) s.debug_set_weather(Weather::Rain);
    for (int t = 0; t < 4 * 70; ++t) {
        const int64_t lost0 = s.lost(Good::Grass);
        const int reserved0 = s.buildings()[r].hay_reserved_out;
        s.step();
        const Building& b = s.buildings()[r];
        safe = safe && b.hay >= b.hay_reserved_out;
        if (s.lost(Good::Grass) > lost0 && reserved0 > 0) rotted_reserved = true;
    }
    std::printf("hesjer: %lld råtnet, %lld høy inn\n", static_cast<long long>(s.lost(Good::Grass)),
                static_cast<long long>(s.produced(Good::Hay)));
    CHECK(safe && rotted_reserved);
    CHECK(s.lost(Good::Grass) + s.produced(Good::Hay) + s.buildings()[r].hay == 40);
    CHECK(s.books_ok());
}

static void test_rot() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 76, calm_params(4));
    CHECK(s.start(80, 80));
    const int r = make_done(s, "hesje", 95, 80, 0);
    const int m = make_done(s, "slatteng", 100, 80, 0);
    CHECK(r >= 0 && m >= 0);
    if (r < 0 || m < 0) return;
    s.debug_set_rack(r, 40, 0.2f);
    s.debug_set_rack(m, 50, 0.f);   // gras i slåttengas stakk
    s.take_events();
    std::vector<int> rack, ground;
    for (int i = 0; i < 8; ++i) {
        force_days(s, Weather::Rain, 1);
        rack.push_back(s.buildings()[r].hay);
        ground.push_back(s.buildings()[m].grain_stack);
    }
    std::printf("råte: hesje");
    for (int h : rack) std::printf(" %d", h);
    std::printf(", stakk");
    for (int h : ground) std::printf(" %d", h);
    std::printf("\n");
    CHECK(rack[3] == 40 && rack[4] == 38 && rack[7] == 33);   // 5 % per dag fra 5. våte dag
    CHECK(ground[0] == 45 && ground[7] < ground[6] && ground[6] < ground[0]);
    const std::vector<Event> ev = s.take_events();
    CHECK(count_events(ev, EventKind::HayRotted) == 2);
    for (const Event& e : ev)
        if (e.kind == EventKind::HayRotted) CHECK((e.a == r && e.b == 2) || (e.a == m && e.b == 5));
    CHECK(s.lost(Good::Grass) == (40 - rack[7]) + (50 - ground[7]) && s.books_ok());
    // Første tørre dag nullstiller: neste regnperiode gir ny hendelse
    force_days(s, Weather::Dry, 1);
    force_days(s, Weather::Rain, 1);
    CHECK(count_events(s.take_events(), EventKind::HayRotted) == 1);   // bare stakken (hesja råtner fra 5. dag)
}

// Review Focus 3: vinteren kommer midt i henginga – alt gras ute og i hendene er tapt
static void test_winter_loses_grass() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 77, calm_params(8));
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    const int r1 = make_done(s, "hesje", 104, 80, 0);
    const int r2 = make_done(s, "hesje", 108, 80, 0);
    CHECK(m >= 0 && r1 >= 0 && r2 >= 0);
    if (m < 0 || r1 < 0 || r2 < 0) return;
    run_to_day(s, 209);
    s.debug_set_rack(r1, 30, 0.f);
    s.debug_set_rack(m, 200, 0.f);
    int carrier = 0;   // en levende som ikke er slåttekar (M12: beitet endrer forløpet, så hvem som lever, varierer)
    while (s.people()[carrier].dead || s.workplace(carrier) == m) ++carrier;
    s.debug_carry(carrier, Good::Grass, 4);   // hun bærer gras uten jobb
    int hanging = 0;
    while (s.day_of_year() == 209) {
        s.step();
        hanging = 0;
        for (const Agent& a : s.agents()) hanging += a.job.kind == JobKind::HangHay;
    }
    CHECK(hanging > 0);
    s.take_events();
    s.step();   // dag 210 behandles
    int carried = 0;
    hanging = 0;
    for (const Agent& a : s.agents()) {
        hanging += a.job.kind == JobKind::HangHay;
        carried += a.carry_good == Good::Grass ? a.carry : 0;
    }
    const Building &a = s.buildings()[r1], &b = s.buildings()[r2], &mm = s.buildings()[m];
    CHECK(hanging == 0 && carried == 0);
    CHECK(a.hay == 0 && b.hay == 0 && mm.grain_stack == 0);
    CHECK(a.hay_reserved_in == 0 && b.hay_reserved_in == 0 && mm.stack_reserved == 0);
    CHECK(s.goods_in_world(Good::Grass) == 0 && s.lost(Good::Grass) > 0);
    CHECK(count_events(s.take_events(), EventKind::HayLost) >= 2);
    CHECK(s.books_ok());
    for (int t = 0; t < 500; ++t) s.step();
    CHECK(s.goods_in_world(Good::Grass) == 0 && s.books_ok());
}

// Review Focus 5: et år ved frø 42 med to slåttenger og fire hesjer – mesteparten av høyet kommer i hus
static void test_hay_season_42() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    const int ox = s.origin_x(), oy = s.origin_y();
    const int m1 = make_done(s, "slatteng", ox + 12, oy + 12, 4);
    const int m2 = make_done(s, "slatteng", ox - 20, oy + 12, 4);
    const int lave = make_done(s, "kornlave", ox, oy - 12, 0);
    int racks = 0;
    for (int k = 0; k < 2; ++k) {
        racks += make_done(s, "hesje", ox + 22 + 2 * k, oy + 12, 0) >= 0;
        racks += make_done(s, "hesje", ox - 10 + 2 * k, oy + 12, 0) >= 0;
    }
    CHECK(m1 >= 0 && m2 >= 0 && lave >= 0 && racks == 4);
    int wet = 0;
    while (s.day_of_year() < 364) {
        const int d0 = s.day_of_year();
        s.step();
        if (s.day_of_year() != d0) {
            s.step();
            wet += s.wet() && s.season() != Season::Winter;
        }
    }
    const double share = s.produced(Good::Grass) > 0 ? static_cast<double>(s.produced(Good::Hay)) / s.produced(Good::Grass) : 0;
    std::printf("høyonn frø 42: %lld gras slått, %lld høy i hus (%.0f %%), %lld råtnet/tapt, %d våte dager utenom vinteren\n",
                static_cast<long long>(s.produced(Good::Grass)), static_cast<long long>(s.produced(Good::Hay)), share * 100,
                static_cast<long long>(s.lost(Good::Grass)), wet);
    CHECK(s.produced(Good::Grass) > 0 && share >= 0.6);
    CHECK(s.books_ok());
}

// ---- M10: lagring versjon 4 og oversikt -------------------------------------------------
// Review Focus 4: lagre midt i en regnperiode med halvtørre hesjer gir samme vær og samme forløp
static void test_save_weather_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 81, p);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    const int r1 = make_done(s, "hesje", 104, 80, 0);
    const int r2 = make_done(s, "hesje", 108, 80, 0);
    CHECK(m >= 0 && r1 >= 0 && r2 >= 0);
    if (m < 0 || r1 < 0 || r2 < 0) return;
    run_to_day(s, 82);
    auto half_dry = [&] {
        for (int r : {r1, r2}) {
            const Building& b = s.buildings()[r];
            if (b.hay > 0 && b.dryness > 0.f && b.dryness < 1.f) return true;
        }
        return false;
    };
    while (s.day_of_year() < 200 && !(s.wet() && half_dry())) next_day(s);
    for (int t = 0; t < 20; ++t) s.step();   // midt på dagen, med jobber i gang
    std::printf("lagring M10: dag %d, %s, %d våte dager på rad, hesjer %d (%.2f) og %d (%.2f)\n", s.day_of_year(),
                s.wet() ? "vått" : "tørt", s.wet_streak(), s.buildings()[r1].hay, s.buildings()[r1].dryness,
                s.buildings()[r2].hay, s.buildings()[r2].dryness);
    CHECK(s.wet() && half_dry());
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    CHECK(l->weather() == s.weather() && l->dry_streak() == s.dry_streak() && l->wet_streak() == s.wet_streak());
    CHECK(l->wetness() == s.wetness() && l->rain_chance(1) == s.rain_chance(1) && l->rain_chance(3) == s.rain_chance(3));
    for (int r : {r1, r2}) {
        const Building &a = s.buildings()[r], &b = l->buildings()[r];
        CHECK(a.hay == b.hay && a.dryness == b.dryness && a.rot_acc == b.rot_acc && a.hay_reserved_out == b.hay_reserved_out &&
              a.rot_reported == b.rot_reported);
    }
    bool same = true;
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
        same = same && s.weather() == l->weather();
    }
    CHECK(same && l->state_hash() == s.state_hash());
    CHECK(l->produced(Good::Hay) == s.produced(Good::Hay) && l->lost(Good::Grass) == s.lost(Good::Grass));
    // Lagringer fra M9 (versjon 3) avvises
    std::vector<uint8_t> old = bytes;
    old[4] = 3; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (3)");
}

static void test_overview_m10() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 82, calm_params(4));
    CHECK(s.start(80, 80));
    const int r = make_done(s, "hesje", 95, 80, 0);
    CHECK(r >= 0);
    if (r < 0) return;
    Overview o = s.overview();
    CHECK(o.hay == 0 && o.hay_drying == 0);
    s.debug_set_rack(r, 30, 0.4f);
    s.debug_add(0, Good::Hay, 20);
    o = s.overview();
    CHECK(o.hay == 20 && o.hay_drying == 30);
    CHECK(o.hay_drying == s.goods_in_world(Good::Grass) && o.hay == s.goods_in_world(Good::Hay));
}

// Review Focus 5: i en våt dal (nedbør 1,0, p ≈ 0,45) kan høyet berges med nok hesjer
static void test_hay_season_wet() {
    PeopleData d = test_people_data();
    Settlement s(precip_valley(1.0f), d, default_building_types(), 43, calm_params(50));
    CHECK(s.start(80, 80));
    const int m1 = make_done(s, "slatteng", 92, 70, 4);
    const int m2 = make_done(s, "slatteng", 92, 90, 4);
    const int lave = make_done(s, "kornlave", 70, 70, 0);
    int racks = 0;
    for (int k = 0; k < 6; ++k) {
        racks += make_done(s, "hesje", 104 + 2 * k, 70, 0) >= 0;
        racks += make_done(s, "hesje", 104 + 2 * k, 90, 0) >= 0;
    }
    CHECK(m1 >= 0 && m2 >= 0 && lave >= 0 && racks == 12);
    int wet = 0;
    while (s.day_of_year() < 364) {
        const int d0 = s.day_of_year();
        s.step();
        if (s.day_of_year() != d0) {
            s.step();
            wet += s.wet() && s.season() != Season::Winter;
        }
    }
    const double share = s.produced(Good::Grass) > 0 ? static_cast<double>(s.produced(Good::Hay)) / s.produced(Good::Grass) : 0;
    std::printf("høyonn våt dal: %lld gras slått, %lld høy i hus (%.0f %%), %lld råtnet/tapt, %d våte dager utenom vinteren\n",
                static_cast<long long>(s.produced(Good::Grass)), static_cast<long long>(s.produced(Good::Hay)), share * 100,
                static_cast<long long>(s.lost(Good::Grass)), wet);
    CHECK(s.produced(Good::Grass) > 0 && share >= 0.4);
    CHECK(s.books_ok());
}

// ---- M11: størrelse per bygg ------------------------------------------------------------
static std::pair<int, int> find_place_sized(const Settlement& s, int type, int x0, int y0, int w, int h) {
    for (int r = 0; r <= 60; ++r)
        for (int y = y0 - r; y <= y0 + r; ++y)
            for (int x = x0 - r; x <= x0 + r; ++x)
                if (std::max(std::abs(x - x0), std::abs(y - y0)) == r && s.can_place(type, x, y, w, h)) return {x, y};
    return {-1, -1};
}

// Plasser et bygg i valgt størrelse (og grunnmur) og gjør det ferdig; -1 om det ikke fant plass
static int make_sized(Settlement& s, const char* id, int x0, int y0, int w, int h, int workers, int foundation = 0) {
    const int type = s.type_index(id);
    auto [x, y] = find_place_sized(s, type, x0, y0, w, h);
    if (x < 0) return -1;
    s.command_place(type, x, y, w, h, foundation);
    s.step();
    const int b = s.building_at(x, y);
    if (b < 0) return -1;
    s.debug_finish_building(b);
    if (workers > 0) s.command_set_workers(b, workers);
    return b;
}

static void test_size_rules() {
    const auto& t = default_building_types();
    auto find = [&](const char* id) -> const BuildingType& {
        for (const BuildingType& b : t)
            if (b.id == id) return b;
        return t[0];
    };
    const BuildingType &lager = find("lager"), &hus = find("tommerhus"), &hesje = find("hesje"), &hogst = find("tommerhogst");
    CHECK(lager.min_w == 4 && lager.max_w == 10 && lager.min_h == 4 && lager.max_h == 10);
    CHECK(hus.min_w == 3 && hus.max_w == 6 && hus.min_h == 3 && hus.max_h == 5);
    CHECK(hesje.min_w == 1 && hesje.max_w == 1 && hesje.min_h == 2 && hesje.max_h == 8);
    CHECK(hesje.size_ok(1, 8) && hesje.size_ok(4, 1) && !hesje.size_ok(2, 2) && !hesje.size_ok(1, 9));
    CHECK(hus.size_ok(5, 6) && !hus.size_ok(6, 6));   // snudd 5×6 er 6×5
    CHECK(hogst.size_ok(2, 2) && !hogst.size_ok(3, 2));
    CHECK(find("kornlave").min_w == 4 && find("kornlave").max_w == 8 && find("kornlave").min_h == 3 && find("kornlave").max_h == 6);
    CHECK(find("aker").max_w == 24 && find("slatteng").min_h == 4 && find("fjos").max_w == 6 && find("stabbur").max_h == 3);
    CHECK(find("steinbrudd").size_ok(3, 3) && !find("steinbrudd").size_ok(4, 3));
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    CHECK(!s.can_place(s.type_index("lager"), 100, 100, 11, 6));
    CHECK(s.can_place(s.type_index("lager"), 100, 100, 10, 6));
    CHECK(s.can_place(s.type_index("hesje"), 100, 100, 4, 1) && !s.can_place(s.type_index("hesje"), 100, 100, 2, 2));
}

static void test_size_scaling() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 91, calm_params(4));
    CHECK(s.start(80, 80));
    const int store = make_sized(s, "lager", 100, 60, 8, 8, 0);
    const int house = make_sized(s, "tommerhus", 60, 60, 4, 4, 0);
    const int field = make_sized(s, "aker", 100, 100, 12, 12, 0);
    const int barn = make_sized(s, "fjos", 60, 100, 3, 3, 0);
    const int rack = make_sized(s, "hesje", 120, 80, 1, 8, 0);
    CHECK(store >= 0 && house >= 0 && field >= 0 && barn >= 0 && rack >= 0);
    if (store < 0 || house < 0 || field < 0 || barn < 0 || rack < 0) return;
    const Building &st = s.buildings()[store], &h = s.buildings()[house], &f = s.buildings()[field], &b = s.buildings()[barn];
    CHECK(st.w == 8 && st.h == 8 && s.store_capacity(st) == 2560);
    CHECK(h.w == 4 && h.h == 4 && s.beds_of(h) == 14 && s.firewood_capacity_of(h) == 36);
    CHECK(s.scaled(h, 20) == 36 && s.scaled(h, 600) == 1067 && s.scaled(h, 0) == 0);
    CHECK(f.field.size() == 144 && s.slots_of(f) == 9 && s.stack_capacity_of(f) == 450);
    CHECK(s.cows_capacity_of(b) == 5 && s.hay_capacity_of(b) == 45 && s.stack_capacity_of(b) == 15 && s.scaled(b, 20) == 15);
    CHECK(s.hay_capacity_of(s.buildings()[rack]) == 80);
    // Standardstørrelse: dagens tall
    const int h2 = make_done(s, "tommerhus", 40, 80, 0);
    CHECK(h2 >= 0);
    if (h2 < 0) return;
    CHECK(s.beds_of(s.buildings()[h2]) == 8 && s.firewood_capacity_of(s.buildings()[h2]) == 20 && s.area_factor(s.buildings()[h2]) == 1.f);
    CHECK(s.slots_of(s.buildings()[0]) == 0 && s.store_capacity(s.buildings()[0]) == 1440);
}

static void test_default_size_unchanged() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    for (const char* id : {"tommerhus", "fjos", "hesje", "aker"}) {
        const int type = s.type_index(id);
        auto [x, y] = find_place(s, type, 100, 100);
        s.command_place(type, x, y);
        s.step();
        const int b = s.building_at(x, y);
        CHECK(b >= 0);
        if (b < 0) continue;
        const BuildingType& t = s.building_types()[type];
        CHECK(s.buildings()[b].w == t.w && s.buildings()[b].h == t.h && s.scaled(s.buildings()[b], t.cost_timber) == t.cost_timber);
    }
}

// Review Focus 4: gras henges på en snudd hesje (4×1)
static void test_turned_rack_hang() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 95, 80, 4);
    const int r = make_sized(s, "hesje", 95, 90, 4, 1, 0);
    CHECK(m >= 0 && r >= 0);
    if (m < 0 || r < 0) return;
    CHECK(s.buildings()[r].w == 4 && s.buildings()[r].h == 1);
    while (s.day_of_year() < 86) s.step();
    std::printf("snudd hesje: %d gras\n", s.buildings()[r].hay);
    CHECK(s.buildings()[r].hay > 0 && s.books_ok());
}

// Review Focus 3: et hus på dobbelt areal brenner dobbelt så mye ved
static void test_house_burn_scales() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods[gi(Good::Firewood)] = 0;   // ingen påfyll: bare husenes egen ved
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 92, p);
    CHECK(s.start(80, 80));
    const int a = make_sized(s, "tommerhus", 60, 60, 3, 3, 0);
    const int b = make_sized(s, "tommerhus", 100, 60, 6, 3, 0);
    CHECK(a >= 0 && b >= 0 && s.buildings()[a].household >= 0 && s.buildings()[b].household >= 0);
    if (a < 0 || b < 0) return;
    s.debug_set_firewood(a, 20);   // fylt før kulden, ellers fryser husfolket i hjel i senhøsten
    s.debug_set_firewood(b, 20);
    run_to_day(s, 209);
    CHECK(std::fabs(s.overview().firewood_per_day - 3 * p.burn_per_cold * s.base_cold()) < 1e-4f);
    run_to_day(s, 310);
    const int ba = 20 - s.buildings()[a].firewood, bb = 20 - s.buildings()[b].firewood;
    std::printf("ved: 3×3 brant %d, 6×3 brant %d\n", ba, bb);
    CHECK(ba > 0 && std::abs(bb - 2 * ba) <= 1 && s.books_ok());
}

static void test_workers_clamped() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, 16);
    CHECK(s.start(80, 80));
    const int f = make_sized(s, "aker", 100, 100, 4, 4, 4);
    CHECK(f >= 0);
    if (f < 0) return;
    for (int t = 0; t < 100; ++t) s.step();
    CHECK(s.slots_of(s.buildings()[f]) == 1 && s.buildings()[f].workers_wanted == 1 && s.buildings()[f].workers.size() <= 1);
}

// ---- M11 oppgave 2: grunnmur ----------------------------------------------------------
static void test_foundation_cost() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus");
    const BuildCost with = s.build_cost(house, 3, 3, true), bare = s.build_cost(house, 3, 3, false);
    CHECK(with.timber == 20 && with.stone == 5 && with.work == 645);
    CHECK(bare.timber == 20 && bare.stone == 0 && bare.work == 600);
    const BuildCost big = s.build_cost(house, 6, 3, true);
    CHECK(big.timber == 40 && big.stone == 9 && big.work == 1290);
    for (const char* id : {"tommerhus", "vedskjul", "tommerhogst", "steinbrudd", "fjos"})
        CHECK(s.building_types()[s.type_index(id)].foundation_ok());
    for (const char* id : {"lager", "aker", "slatteng", "hesje", "kornlave", "stabbur"})
        CHECK(!s.building_types()[s.type_index(id)].foundation_ok());
    const int barn = make_sized(s, "kornlave", 70, 66, 5, 4, 0);
    CHECK(barn >= 0 && s.buildings()[barn].foundation && s.cost_stone(s.buildings()[barn]) == 12);
    const int h = make_sized(s, "tommerhus", 95, 80, 3, 3, 0, true);
    CHECK(h >= 0 && s.buildings()[h].foundation && s.cost_stone(s.buildings()[h]) == 5 &&
          s.work_of(s.buildings()[h]) == 645 && s.cost_timber(s.buildings()[h]) == 20);
}

static void test_foundation_waits_for_stone() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {60, 0, 900, 0};
    Settlement s(mild_valley(), d, default_building_types(), 11, p);
    CHECK(s.start(80, 80));
    const int type = s.type_index("tommerhus");
    auto [x, y] = find_place_sized(s, type, 70, 66, 3, 3);
    s.command_place(type, x, y, 3, 3, true);
    s.step();
    const int h = s.building_at(x, y);
    CHECK(h >= 0);
    if (h < 0) return;
    for (int t = 0; t < 6000; ++t) s.step();
    CHECK(s.buildings()[h].state == BuildingState::Site && s.buildings()[h].stone_delivered == 0 &&
          s.buildings()[h].work_done == 0);
    s.debug_add(0, Good::Stone, 10);
    bool books = true;
    CHECK(run_until_done(s, h, 12000, &books));
    CHECK(books && s.buildings()[h].stone_delivered == 5 && s.buildings()[h].timber_delivered == 20);
}

static void test_foundation_ignored() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int field = make_sized(s, "aker", 100, 100, 8, 8, 0, true);
    CHECK(field >= 0 && !s.buildings()[field].foundation && s.cost_stone(s.buildings()[field]) == 0);
    const int rack = make_sized(s, "hesje", 60, 100, 1, 4, 0, true);
    CHECK(rack >= 0 && !s.buildings()[rack].foundation);
}

static void test_demolish_refund_scaled() {
    PeopleData d = test_people_data();
    {
        Settlement s(mild_valley(), d, default_building_types(), 92, calm_params(10));
        CHECK(s.start(80, 80));
        const int h = make_sized(s, "tommerhus", 95, 80, 6, 3, 0);
        CHECK(h >= 0 && s.cost_timber(s.buildings()[h]) == 40);
        const int before = ground_total(s);
        s.command_demolish(h);
        s.step();
        CHECK(s.buildings()[h].state == BuildingState::Removed && ground_total(s) == before + 20);
    }
    {
        SettlementParams p = calm_params(10);
        p.start_goods = {60, 0, 900, 20};
        Settlement s(mild_valley(), d, default_building_types(), 92, p);
        CHECK(s.start(80, 80));
        const int type = s.type_index("tommerhus");
        auto [x, y] = find_place_sized(s, type, 95, 80, 6, 3);
        s.command_place(type, x, y, 6, 3, true);
        s.step();
        const int h = s.building_at(x, y);
        CHECK(h >= 0);
        if (h < 0) return;
        bool books = true;
        CHECK(run_until_done(s, h, 20000, &books));
        CHECK(books && s.buildings()[h].stone_delivered == 9);
        const int stone = s.stock_totals()[gi(Good::Stone)];
        s.command_demolish(h);
        s.step();
        std::printf("grunnmur: stein i lager %d → %d\n", stone, s.stock_totals()[gi(Good::Stone)]);
        CHECK(s.stock_totals()[gi(Good::Stone)] == stone + 6 && s.books_ok());   // M45: gjenbruk – 3/4 med grunnmur
    }
}

// ---- M11 oppgave 3: forfall, vedlikehold og sammenfall ----------------------------------
static int count_events(std::vector<Event> ev, EventKind k, int a) {
    int n = 0;
    for (const Event& e : ev) n += e.kind == k && e.a == a;
    return n;
}

static void test_decay_rates() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int bare = make_sized(s, "tommerhus", 95, 80, 3, 3, 0);
    const int founded = make_sized(s, "tommerhus", 60, 80, 3, 3, 0, true);
    const int field = make_done(s, "aker", 100, 100, 0);
    CHECK(bare >= 0 && founded >= 0 && field >= 0);
    if (bare < 0 || founded < 0 || field < 0) return;
    CHECK(s.buildings()[bare].condition == 1.f);
    for (int k = 0; k < 365; ++k) next_day(s);
    const float cb = s.buildings()[bare].condition, cf = s.buildings()[founded].condition;
    std::printf("forfall: uten grunnmur %.4f, med %.4f etter ett år\n", cb, cf);
    CHECK(std::fabs(cb - 0.75f) < 0.005f && std::fabs(cf - 0.98f) < 0.001f);
    CHECK(s.buildings()[0].condition == 1.f && s.buildings()[field].condition == 1.f);
}

static void test_decay_warning() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int h = make_done(s, "tommerhus", 95, 80, 0);
    CHECK(h >= 0);
    if (h < 0) return;
    s.take_events();
    s.debug_set_condition(h, 0.2505f);
    next_day(s);
    CHECK(count_events(s.take_events(), EventKind::BuildingDecaying, h) == 1);
    next_day(s);
    CHECK(count_events(s.take_events(), EventKind::BuildingDecaying, h) == 0);
    CHECK(s.buildings()[h].repairing);
}

static void test_repair() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {30, 0, 0};
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int h = make_done(s, "tommerhus", 95, 80, 0);
    CHECK(h >= 0);
    if (h < 0) return;
    const int64_t used = s.consumed(Good::Timber);
    s.debug_set_condition(h, 0.5f);
    int days = 0;
    next_day(s);
    CHECK(s.buildings()[h].repairing);
    for (int t = 0; t < 60 * 66 && s.buildings()[h].repairing; ++t) { s.step(); days = t / 66; }
    const int64_t n = s.consumed(Good::Timber) - used;
    std::printf("vedlikehold: tilstand %.3f etter %d dager, %lld tømmer\n", s.buildings()[h].condition, days,
                static_cast<long long>(n));
    // 5 stokker à 0,1; forfallet underveis kan kreve én til
    CHECK(s.buildings()[h].condition >= 1.f && (n == 5 || n == 6));
    CHECK(!s.buildings()[h].repairing && s.buildings()[h].repair_reserved == 0 && s.books_ok());
}

// Review Focus 2: reparatøren får en arbeidsplass mens hun bærer tømmeret
static void test_repair_interrupted() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(3);
    p.start_goods = {30, 0, 0};
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int h = make_done(s, "tommerhus", 95, 80, 0);
    const int field = make_sized(s, "aker", 60, 100, 12, 12, 0);
    CHECK(h >= 0 && field >= 0);
    if (h < 0 || field < 0) return;
    s.debug_set_condition(h, 0.5f);
    next_day(s);
    int who = -1;
    for (int t = 0; t < 3000 && who < 0; ++t) {
        s.step();
        for (size_t k = 0; k < s.agents().size(); ++k) {
            const Agent& a = s.agents()[k];
            if (a.job.kind == JobKind::Repair && a.job.stage == 1 && a.carry == 1) who = static_cast<int>(k);
        }
    }
    CHECK(who >= 0);
    if (who < 0) return;
    const int ground = ground_total(s);
    s.command_set_workers(field, 9);
    for (int t = 0; t < 40 && s.workplace(who) != field; ++t) s.step();
    // Jobben er sluppet, hun beholder stokken, og byggets reservasjon stemmer med jobbene som er igjen
    int pending = 0;
    for (const Agent& a : s.agents()) pending += a.job.kind == JobKind::Repair && a.job.dest_building == h;
    CHECK(s.workplace(who) == field && s.agents()[who].job.kind != JobKind::Repair && s.agents()[who].carry == 1);
    CHECK(s.buildings()[h].repair_reserved == pending);
    for (int t = 0; t < 600 && s.agents()[who].carry > 0; ++t) s.step();
    CHECK(s.agents()[who].carry == 0 && ground_total(s) == ground && s.books_ok());   // levert til lager, ikke sluppet
    s.command_set_workers(field, 0);
    for (int k = 0; k < 30 && s.buildings()[h].condition < 0.9f; ++k) next_day(s);
    CHECK(s.buildings()[h].condition >= 0.9f && s.books_ok());
}

static void test_collapse() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int barn = make_done(s, "kornlave", 95, 80, 0);
    const int fjos = make_done(s, "fjos", 60, 80, 0);
    const int house = make_done(s, "tommerhus", 80, 100, 0);
    CHECK(barn >= 0 && fjos >= 0 && house >= 0);
    if (barn < 0 || fjos < 0 || house < 0) return;
    next_day(s);   // kyrne flytter inn
    s.debug_add(barn, Good::Grain, 50);
    s.debug_set_hay(fjos, 20);
    const int cows = s.buildings()[fjos].cows, loose = s.loose_cows();
    CHECK(cows > 0 && s.buildings()[house].household >= 0);
    const int64_t lost_grain = s.lost(Good::Grain), lost_hay = s.lost(Good::Hay);
    s.take_events();
    s.debug_set_condition(barn, 0.00001f);   // kornlåven har grunnmur og forfaller sakte
    s.debug_set_condition(fjos, 0.00001f);
    s.debug_set_condition(house, 0.00001f);
    next_day(s);
    const std::vector<Event> ev = s.take_events();
    CHECK(s.buildings()[barn].state == BuildingState::Removed && s.buildings()[fjos].state == BuildingState::Removed &&
          s.buildings()[house].state == BuildingState::Removed);
    CHECK(count_events(ev, EventKind::BuildingCollapsed, barn) == 1 && count_events(ev, EventKind::BuildingCollapsed, fjos) == 1);
    CHECK(s.lost(Good::Grain) - lost_grain >= 50 && s.lost(Good::Hay) - lost_hay >= 15);
    CHECK(s.loose_cows() == loose + cows && s.buildings()[house].household == -1 && s.books_ok());
}

// Review Focus 1: et lager faller mens noen bærer til det og noen henter fra det
static void test_collapse_with_jobs() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {0, 0, 0, 1440 / 3};   // startlageret er fullt av stein
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int barn = make_done(s, "kornlave", s.origin_x() + 4, s.origin_y() + 4, 0);
    const int bur = make_done(s, "stabbur", s.origin_x() + 30, s.origin_y() + 30, 0);
    CHECK(barn >= 0 && bur >= 0);
    if (barn < 0 || bur < 0) return;
    s.debug_add(barn, Good::Grain, 200);
    for (int k = 0; k < 4; ++k) s.debug_carry(k, Good::Grain, 3);
    for (int k = 4; k < 10; ++k) {
        Needs n = s.needs()[k];
        n.hunger = 1.f;
        s.debug_set_needs(k, n);
    }
    bool to = false, from = false;
    for (int t = 0; t < 400 && !(to && from); ++t) {
        s.step();
        to = from = false;
        for (const Agent& a : s.agents()) {
            to = to || (a.job.dest_building == barn && a.carry > 0);
            from = from || (a.job.building == barn && a.job.kind == JobKind::Eat);
        }
    }
    CHECK(to && from);
    s.collapse(barn);
    for (const Agent& a : s.agents()) CHECK(a.job.building != barn && a.job.dest_building != barn);
    for (const Building& b : s.buildings()) {
        if (b.state != BuildingState::Done) continue;
        int in = 0;
        Goods out{};
        for (const Agent& a : s.agents()) {
            if (a.job.kind == JobKind::Deliver && a.job.dest_building == b.id) in += a.job.amount;
            if (a.job.kind == JobKind::Eat && a.job.building == b.id) ++out[gi(a.job.good)];
        }
        CHECK(b.stock_reserved_in == in);
        CHECK(b.stock_reserved_out[gi(Good::Grain)] == out[gi(Good::Grain)]);
    }
    CHECK(s.books_ok());
    for (int t = 0; t < 3000; ++t) {
        s.step();
        if (!s.books_ok()) { CHECK(s.books_ok()); break; }
    }
    std::printf("sammenfall: stabburet fikk %d korn\n", s.buildings()[bur].stock[gi(Good::Grain)]);
    CHECK(s.buildings()[bur].stock[gi(Good::Grain)] > 0);
}

static void test_demolish_refund_condition() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 92, calm_params(10));
    CHECK(s.start(80, 80));
    const int h = make_done(s, "tommerhus", 95, 80, 0);
    CHECK(h >= 0);
    if (h < 0) return;
    s.debug_set_condition(h, 0.5f);
    const int before = ground_total(s);
    s.command_demolish(h);
    s.step();
    CHECK(s.buildings()[h].state == BuildingState::Removed && ground_total(s) == before + 5);
    // Gjennomgang: ⌊27/2 × 0,75⌋ = 10 (ikke ⌊27/2⌋ × 0,75 = 9)
    const int odd = make_sized(s, "tommerhus", 60, 80, 4, 3, 0);
    CHECK(odd >= 0 && s.cost_timber(s.buildings()[odd]) == 27);
    if (odd < 0) return;
    s.debug_set_condition(odd, 0.75f);
    const int before2 = ground_total(s);
    s.command_demolish(odd);
    s.step();
    CHECK(ground_total(s) == before2 + 10);
}

// ---- M11 oppgave 4: lagring og oversikt -------------------------------------------------
static void test_save_m11_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_goods = {40, 0, 900, 20};
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 83, p);
    CHECK(s.start(80, 80));
    const int big = make_sized(s, "tommerhus", 95, 80, 4, 4, 0, true);
    const int bare = make_sized(s, "tommerhus", 60, 80, 3, 3, 0);
    const int store = make_sized(s, "lager", 100, 100, 8, 5, 0);
    const int house = s.type_index("tommerhus");
    auto [x, y] = find_place_sized(s, house, 60, 100, 5, 3);
    s.command_place(house, x, y, 5, 3, true);
    s.step();
    const int site = s.building_at(x, y);
    CHECK(big >= 0 && bare >= 0 && store >= 0 && site >= 0);
    if (big < 0 || bare < 0 || store < 0 || site < 0) return;
    s.debug_set_condition(bare, 0.5f);
    next_day(s);
    bool busy = false;
    for (int t = 0; t < 2000 && !busy; ++t) {
        s.step();
        for (const Agent& a : s.agents()) busy = busy || (a.job.kind == JobKind::Repair && a.job.stage == 1);
    }
    CHECK(busy && s.buildings()[bare].repairing && s.buildings()[site].foundation);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    for (int b : {big, bare, store, site}) {
        const Building &a = s.buildings()[b], &c = l->buildings()[b];
        CHECK(a.w == c.w && a.h == c.h && a.foundation == c.foundation && a.condition == c.condition &&
              a.repairing == c.repairing && a.repair_reserved == c.repair_reserved && a.decay_warned == c.decay_warned);
    }
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    // Tilstanden er med i hashen
    const uint64_t h0 = s.state_hash();
    s.debug_set_condition(big, 0.9f);
    CHECK(s.state_hash() != h0);
    // Lagringer fra M10 (versjon 4) avvises
    std::vector<uint8_t> old = bytes;
    old[4] = 4; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (4)");
}

static void test_overview_m11() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int a = make_done(s, "tommerhus", 95, 80, 0);
    const int b = make_done(s, "tommerhus", 60, 80, 0);
    const int c = make_done(s, "vedskjul", 80, 100, 0);
    CHECK(a >= 0 && b >= 0 && c >= 0);
    if (a < 0 || b < 0 || c < 0) return;
    CHECK(s.overview().worn == 0);
    s.debug_set_condition(a, 0.4f);
    s.debug_set_condition(b, 0.49f);
    s.debug_set_condition(c, 0.5f);
    CHECK(s.overview().worn == 2);
}

// ---- M12 oppgave 1: byggtypen seter ------------------------------------------------------
static void test_seter_type() {
    const auto& types = default_building_types();
    const BuildingType* t = nullptr;
    for (const BuildingType& b : types)
        if (b.id == "seter") t = &b;
    CHECK(t != nullptr);
    if (!t) return;
    CHECK(t->seter && t->w == 3 && t->h == 3 && t->cost_timber == 12 && t->work == 400 && t->slots == 2);
    CHECK(t->cows_capacity == 8 && t->stack_capacity == 30 && t->milk_ticks == 60 && t->hay_capacity == 0);
    CHECK(t->foundation_ok() && t->size_ok(5, 4) && !t->size_ok(6, 3));
    for (const BuildingType& b : types)
        if (b.id != "seter") CHECK(!b.seter);
}

static void test_seter_placement() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(260, 260);
    for (int y = 0; y < 260; ++y) v.lake(170, y) = v.lake(171, y) = 1;   // vann deler dalen: x ≥ 172 er et annet område
    Settlement s(share(std::move(v)), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int seter = s.type_index("seter"), barn = s.type_index("fjos");
    const int ox = s.origin_x(), oy = s.origin_y();
    // Nærmeste rute 59 ruter unna (til høyre for opphavet): for nær; 60: lov
    CHECK(!s.seter_ok(seter, ox + 59, oy) && !s.can_place(seter, ox + 59, oy));
    CHECK(s.seter_ok(seter, ox + 60, oy) && s.can_place(seter, ox + 60, oy));
    // Til venstre: fotavtrykket må være helt 60 unna (x + w - 1 <= ox - 60)
    CHECK(!s.seter_ok(seter, ox - 61, oy) && s.seter_ok(seter, ox - 62, oy));
    CHECK(s.seter_ok(barn, ox + 5, oy));   // andre typer påvirkes ikke
    CHECK(!s.seter_ok(seter, 180, oy));     // langt nok unna, men ikke i bygdas område
    const int b = make_done(s, "seter", ox - 70, oy, 0);
    CHECK(b >= 0);
    if (b < 0) return;
    CHECK(s.demolish_block_reason(b).empty());
}

// ---- M15 oppgave 1: humør og mål ----------------------------------------------------------
// Første levende person i en husholdning med eller uten hus
static int person_with_house(const Settlement& s, bool housed) {
    for (const Person& p : s.people())
        if (!p.dead && (s.house_of(p.household) >= 0) == housed) return p.id;
    return -1;
}

static void test_mood_target() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21);
    CHECK(s.start(80, 80));
    const int house = make_done(s, "tommerhus", 90, 80, 0);
    CHECK(house >= 0);
    const int in = person_with_house(s, true), out = person_with_house(s, false);
    CHECK(in >= 0 && out >= 0);
    if (in < 0 || out < 0) return;
    CHECK(s.mood_target(out) == 50 && s.mood_target(in) == 70);   // bare korn
    s.debug_add(0, Good::Cheese, 10);
    CHECK(s.mood_target(in) == 75);                                 // to matvarer
    s.debug_add(0, Good::Fish, 10);
    CHECK(s.mood_target(in) == 80);                                 // tre matvarer
    Needs n = s.needs()[in];
    n.hunger = 0.85f;
    s.debug_set_needs(in, n);
    CHECK(s.mood_target(in) == 60);
    n.hunger = 0.7f;   // vanlig sult før måltidet trekker ikke
    n.warmth = 0.4f;
    s.debug_set_needs(in, n);
    CHECK(s.mood_target(in) == 60);
    n.warmth = 1.f;
    n.grief = 0.3f;
    s.debug_set_needs(in, n);
    CHECK(s.mood_target(in) == 50);
    n.grief = 1.f;
    s.debug_set_needs(in, n);
    CHECK(s.mood_target(in) == 0);   // klemt
    const Overview o = s.overview();
    CHECK(o.mood_avg > 0.5f && o.mood_avg < 0.7f && o.grieving == 1);
}

static void test_mood_moves() {
    PeopleData d = test_people_data();
    for (int frozen = 0; frozen < 2; ++frozen) {
        SettlementParams p;
        if (frozen) p.mood_rate = 0.f;
        Settlement s(mild_valley(), d, default_building_types(), 21, p);
        CHECK(s.start(80, 80));
        const int id = person_with_house(s, false);
        CHECK(std::abs(s.needs()[id].mood - 0.6f) < 1e-4f);
        next_day(s);
        CHECK(std::abs(s.needs()[id].mood - (frozen ? 0.6f : 0.5f)) < 1e-4f);
        for (int k = 0; k < 4; ++k) next_day(s);
        CHECK(std::abs(s.needs()[id].mood - (frozen ? 0.6f : 0.5f)) < 1e-4f);   // stopper ved målet
    }
}

// ---- M15 oppgave 2: sorg -------------------------------------------------------------------
static void test_grief() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.mood_rate = 0.f;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    // Et barn med begge foreldre i live og minst ett søsken
    int child = -1, sib = -1;
    for (const Person& c : s.people()) {
        if (c.mother < 0 || c.father < 0) continue;
        for (const Person& o : s.people())
            if (o.id != c.id && (o.mother == c.mother || o.father == c.father)) { child = c.id; sib = o.id; }
        if (child >= 0) break;
    }
    CHECK(child >= 0 && sib >= 0);
    if (child < 0) return;
    const int mother = s.people()[child].mother, father = s.people()[child].father;
    const int stranger = [&] {   // grunnlegger uten kjente foreldre, ikke i familien
        for (const Person& o : s.people())
            if (o.mother < 0 && o.household != s.people()[child].household) return o.id;
        return -1;
    }();
    CHECK(stranger >= 0);
    s.kill(child, DeathCause::Hunger);
    CHECK(std::abs(s.needs()[mother].grief - 0.5f) < 1e-4f && std::abs(s.needs()[father].grief - 0.5f) < 1e-4f);
    CHECK(std::abs(s.needs()[sib].grief - 0.2f) < 1e-4f && s.needs()[sib].grief_for == child);
    CHECK(s.needs()[stranger].grief == 0.f);   // grunnleggere uten foreldre er ikke søsken
    // Moren dør: faren (partner) får mer sorg (klemt til 1), søsknet (hennes barn) får 0,3; det døde barnet ingenting
    s.kill(mother, DeathCause::Hunger);
    CHECK(std::abs(s.needs()[father].grief - 1.f) < 1e-4f && s.needs()[father].grief_for == mother);
    CHECK(std::abs(s.needs()[sib].grief - 0.5f) < 1e-4f);
    CHECK(s.needs()[child].grief == 0.f);
    // Faren dør: hans døde partner får ingenting; sorgen avtar 0,01 per dag
    const float sib_before = s.needs()[sib].grief, mother_before = s.needs()[mother].grief;
    s.kill(father, DeathCause::Hunger);
    CHECK(s.needs()[mother].grief == mother_before && s.needs()[mother].grief_for == child);   // død: ingen ny sorg
    CHECK(std::abs(s.needs()[sib].grief - std::min(1.f, sib_before + 0.3f)) < 1e-4f);
    const float g = s.needs()[sib].grief;
    next_day(s);
    CHECK(std::abs(s.needs()[sib].grief - (g - 0.01f)) < 1e-4f);
}

// ---- M14 oppgave 1: varen fisk som mat ----------------------------------------------------
static void test_fish_good() {
    const auto& g = default_goods();
    CHECK(g.size() == 32 && g[gi(Good::Fish)].id == "fisk" && g[7].name == "Fish" && g[7].weight == 1 && g[7].carry == 4);
}

// Bare fisk i bygda: ingen sulter i hjel, fisken spises
static void test_eat_fish() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {30, 40, 0, 0, 0, 0, 0, 200};
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    run_to_day(s, 60);
    int starved = 0;
    for (const Event& e : s.take_events())
        starved += e.kind == EventKind::Death && (e.b == static_cast<int>(DeathCause::Hunger) || e.b == static_cast<int>(DeathCause::Both));
    CHECK(starved == 0 && s.consumed(Good::Fish) > 0 && s.consumed(Good::Grain) == 0);
    CHECK(s.books_ok());
}

// Ost og fisk i samme lager: lik avstand gir ost; oversikten teller fisk som mat
static void test_eat_fish_order() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.start_goods = {30, 40, 0, 0, 0, 100, 0, 100};
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    Overview o = s.overview();
    CHECK(o.fish == 100 && std::abs(o.food_days - (100 + 100) / o.grain_per_day) < 1e-3f);
    run_to_day(s, 20);
    CHECK(s.consumed(Good::Cheese) > 0 && s.consumed(Good::Fish) == 0);
}

// ---- M14 oppgave 2: byggtypen fiskebu og plassering ---------------------------------------
static void test_fishery_type() {
    const auto& types = default_building_types();
    CHECK(types.size() == 34 && types[13].id == "fiskebu");
    const BuildingType& t = types[13];
    CHECK(t.fishery && t.w == 2 && t.h == 2 && t.cost_timber == 6 && t.work == 150 && t.slots == 2);
    CHECK(t.fish_ticks == 60 && t.stack_capacity == 20 && !t.walkable && t.foundation_ok() && !t.size_ok(3, 2));
    for (const BuildingType& b : types)
        if (b.id != "fiskebu" && b.id != "jegerbu" && b.id != "naust") CHECK(!b.fishery);
}

// Dal 160×160: hav langs venstre kant (x 0–3, fisk 0,6), innsjø 8×8 ved (100, 80), dam på 3 ruter ved (40, 120)
static Valley fish_valley() {
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);   // mild vinter: ingen fryser i hjel uten ved
    for (int y = 0; y < 160; ++y)
        for (int x = 0; x <= 3; ++x) { v.ocean(x, y) = 1; v.ground(x, y) = kGOcean; v.vegetation(x, y) = kVNone; v.fish(x, y) = 0.6f; }
    for (int y = 80; y < 88; ++y)
        for (int x = 100; x < 108; ++x) { set_lake(v, x, y); v.fish(x, y) = 0.25f; }
    for (int x = 40; x <= 42; ++x) { set_lake(v, x, 120); v.fish(x, 120) = 0.25f; }
    return v;
}

static void test_fishery_placement() {
    PeopleData d = test_people_data();
    Settlement s(share(fish_valley()), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int fb = s.type_index("fiskebu"), barn = s.type_index("fjos");
    CHECK(fb >= 0);
    // Ved innsjøen: 2 ruter unna, ferskvann 0,25
    const FishingWater lake = s.fishing_water(fb, 97, 82);
    CHECK(lake.count >= 4 && std::abs(lake.richness - 0.25f) < 1e-4f && !lake.sea);
    CHECK(s.fishery_ok(fb, 97, 82) && s.can_place(fb, 97, 82));
    // Ved havet
    const FishingWater sea = s.fishing_water(fb, 6, 50);
    CHECK(sea.count >= 4 && std::abs(sea.richness - 0.6f) < 1e-4f && sea.sea);
    CHECK(s.can_place(fb, 6, 50));
    // Langt fra vann og ved en dam på 3 ruter: nei
    CHECK(s.fishing_water(fb, 60, 60).count == 0 && !s.fishery_ok(fb, 60, 60) && !s.can_place(fb, 60, 60));
    CHECK(s.fishing_water(fb, 40, 123).count == 3 && !s.fishery_ok(fb, 40, 123));
    CHECK(s.fishery_ok(barn, 60, 60));   // andre typer påvirkes ikke
    // Plassert bu husker fiskevannet
    s.command_place(fb, 97, 82);
    s.step();
    const int b = s.building_at(97, 82);
    CHECK(b >= 0 && std::abs(s.buildings()[b].fish_richness - 0.25f) < 1e-4f && !s.buildings()[b].fish_sea);
}

// ---- M14 oppgave 3: fiske og henting -------------------------------------------------------
static int fishery_at(Settlement& s, int x, int y) { return make_done(s, "fiskebu", x, y, 2); }

static void test_fishing() {
    PeopleData d = test_people_data();
    Settlement s(share(fish_valley()), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int b = fishery_at(s, 97, 82);
    CHECK(b >= 0);
    if (b < 0) return;
    bool blocked = false;
    for (int t = 0; t < 1500; ++t) {
        s.step();
        if (s.buildings()[b].fish_stack > 0 && !blocked) {
            blocked = true;
            CHECK(s.demolish_block_reason(b) == "The fishing hut has fish in the stack");
        }
    }
    std::printf("fiskebu ved innsjø: %lld fisk på %d dager, %d i lager\n", static_cast<long long>(s.produced(Good::Fish)),
                static_cast<int>(1500 / 65.75), s.stock_totals()[gi(Good::Fish)]);
    CHECK(blocked && s.produced(Good::Fish) >= 4);
    CHECK(s.stock_totals()[gi(Good::Fish)] > 0 || s.consumed(Good::Fish) > 0);
    CHECK(s.books_ok());
}

// Ferskvann islegges om vinteren (resten i stakken hentes); havet fisker hele året
static void test_fish_winter() {
    PeopleData d = test_people_data();
    SettlementParams fp = calm_params(10);
    fp.ice_thaw_days = 1 << 20;   // M57: isen som legges i testen, ligger
    for (int sea = 0; sea < 2; ++sea) {
        Settlement s(share(fish_valley()), d, default_building_types(), 5, fp);
        CHECK(s.start(80, 80));
        const int b = sea ? fishery_at(s, 6, 80) : fishery_at(s, 97, 82);
        CHECK(b >= 0);
        if (b < 0) return;
        CHECK(s.buildings()[b].fish_sea == (sea == 1));
        run_to_day(s, 212);
        s.debug_set_ice(true, 10);   // M57: islegginga følger temperaturen; her legges isen straks
        const long long p0 = s.produced(Good::Fish);
        run_to_day(s, 222);
        const long long p1 = s.produced(Good::Fish);
        std::printf("vinter, %s: %lld fisk før, %lld på ti vinterdager, %d i stakken\n", sea ? "hav" : "ferskvann", p0,
                    p1 - p0, s.buildings()[b].fish_stack);
        CHECK(p0 > 0);
        if (sea) CHECK(p1 - p0 >= 3);
        else CHECK(p1 - p0 <= 2 && s.buildings()[b].fish_stack == 0);   // bare fangster som var i gang
        CHECK(s.books_ok());
    }
}

static void test_fishery_collapse() {
    PeopleData d = test_people_data();
    Settlement s(share(fish_valley()), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int b = fishery_at(s, 97, 82);
    CHECK(b >= 0);
    if (b < 0) return;
    for (int t = 0; t < 3000 && !(s.buildings()[b].fish_stack >= 1 && s.buildings()[b].fish_reserved > 0); ++t) s.step();
    CHECK(s.buildings()[b].fish_stack >= 1 && s.buildings()[b].fish_reserved > 0);
    const long long lost0 = s.lost(Good::Fish);
    const int stack = s.buildings()[b].fish_stack;
    s.collapse(b);
    CHECK(s.lost(Good::Fish) == lost0 + stack);
    const Building& o = s.buildings()[b];
    CHECK(o.fish_stack == 0 && o.fish_stack_reserved == 0 && o.fish_reserved == 0);
    for (const Agent& a : s.agents()) CHECK(a.job.building != b && a.job.dest_building != b);
    for (int t = 0; t < 500; ++t) s.step();
    CHECK(s.books_ok());
}

// ---- M26: kvernhus ------------------------------------------------------------------------
static void test_mill_type() {
    const auto& types = default_building_types();
    const BuildingType& t = types[18];
    CHECK(t.id == "kvernhus" && t.mill && t.w == 2 && t.h == 2 && t.cost_timber == 6 && t.slots == 2);
    CHECK(t.mill_ticks == 120 && t.mill_batch == 5 && t.mill_yield == 6 && t.mill_in_capacity == 20 && t.stack_capacity == 30);
    for (const BuildingType& b : types)
        if (b.id != "kvernhus" && b.id != "sagbruk" && b.id != "blesterovn" && b.id != "vevstue") CHECK(!b.mill);
    const auto& g = default_goods();
    CHECK(g[gi(Good::Flour)].id == "mel" && g[gi(Good::Flour)].carry == 5);
    for (const BuildingType& b : types)
        if (b.id == "stabbur" || b.id == "kornlave") CHECK(b.takes(Good::Flour));
}

// Dal 160×160: bekk med fall langs x = 120 (kraft 5 × 0,1 = 0,5), slak elv langs x = 40 (kraft 0,05)
static Valley mill_valley() {
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);
    for (int y = 20; y < 140; ++y) {
        set_river(v, 120, y, 5.f); v.slope(120, y) = 0.1f;
        set_river(v, 40, y, 5.f); v.slope(40, y) = 0.01f;
    }
    return v;
}

static SettlementParams mill_params() {
    SettlementParams p = calm_params(10);
    p.start_goods = {30, 40, 300};
    return p;
}

static void test_mill_placement() {
    PeopleData d = test_people_data();
    Settlement s(share(mill_valley()), d, default_building_types(), 5, mill_params());
    CHECK(s.start(80, 80));
    const int k = s.type_index("kvernhus"), barn = s.type_index("fjos");
    CHECK(k >= 0);
    CHECK(std::abs(s.waterpower_at(120, 80) - 0.5f) < 1e-4f && s.waterpower_at(119, 80) == 0.f);
    CHECK(std::abs(s.mill_power(k, 118, 80) - 0.5f) < 1e-4f && s.mill_ok(k, 118, 80) && s.can_place(k, 118, 80));
    CHECK(s.mill_power(k, 110, 80) == 0.f && !s.mill_ok(k, 110, 80) && !s.can_place(k, 110, 80));   // langt fra bekken
    CHECK(!s.mill_ok(k, 38, 80) && !s.can_place(k, 38, 80));   // for lite fall
    CHECK(s.mill_ok(barn, 110, 80));   // andre typer påvirkes ikke
    s.command_place(k, 118, 80);
    s.step();
    const int b = s.building_at(118, 80);
    CHECK(b >= 0 && std::abs(s.buildings()[b].mill_power - 0.5f) < 1e-4f);
}

// Kvernhus ved bekken med to møllere
static int mill_at(Settlement& s) { return make_done(s, "kvernhus", 118, 80, 2); }

static void test_milling() {
    PeopleData d = test_people_data();
    Settlement s(share(mill_valley()), d, default_building_types(), 5, mill_params());
    CHECK(s.start(80, 80));
    const int b = mill_at(s);
    CHECK(b >= 0);
    if (b < 0) return;
    bool blocked = false;
    for (int t = 0; t < 2000; ++t) {
        s.step();
        if (!blocked && s.buildings()[b].mill_in_stock > 0) {
            blocked = true;
            CHECK(s.demolish_block_reason(b) == "The watermill holds grain or flour");
        }
        if (t % 100 == 0) CHECK(s.books_ok());
    }
    const long long flour = s.produced(Good::Flour), grain = s.consumed(Good::Grain);
    std::printf("kvernhus (kraft 0,5): %lld korn malt til %lld mel på 2000 tick, %d mel i lager\n", grain, flour,
                s.stock_totals()[gi(Good::Flour)]);
    CHECK(blocked && flour >= 18 && flour * 5 == grain * 6);
    CHECK(s.stock_totals()[gi(Good::Flour)] > 0);
    CHECK(s.overview().flour == s.goods_in_world(Good::Flour));
    CHECK(s.books_ok());
}

// Full kraft maler dobbelt så fort som kraft 0,5; bekken fryser om vinteren
static void test_mill_power_and_winter() {
    PeopleData d = test_people_data();
    Valley strong = mill_valley();
    for (int y = 20; y < 140; ++y) strong.slope(120, y) = 0.4f;   // kraft 2: full fart
    long long made[2] = {0, 0};
    for (int k = 0; k < 2; ++k) {
        // Bygda grunnlegges ved bekken, så malingen (ikke bæringen fra lageret) bestemmer farten
        Settlement s(share(k ? strong : mill_valley()), d, default_building_types(), 5, mill_params());
        CHECK(s.start(108, 80));
        const int b = mill_at(s);
        CHECK(b >= 0);
        if (b < 0) return;
        for (int t = 0; t < 3000; ++t) s.step();
        made[k] = s.produced(Good::Flour);
    }
    std::printf("kvernhus: %lld mel ved kraft 0,5, %lld ved full kraft\n", made[0], made[1]);
    CHECK(made[1] > made[0] * 3 / 2);
    Settlement s(share(mill_valley()), d, default_building_types(), 5, mill_params());
    CHECK(s.start(80, 80));
    const int b = mill_at(s);
    if (b < 0) return;
    run_to_day(s, 212);
    const long long p0 = s.produced(Good::Flour);
    run_to_day(s, 230);
    CHECK(p0 > 0 && s.produced(Good::Flour) - p0 <= 6);   // bare en omgang som var i gang
    CHECK(s.books_ok());
}

// Folk spiser mel når det er det som finnes, og mel råtner ikke
static void test_eat_flour() {
    PeopleData d = test_people_data();
    SettlementParams p = mill_params();
    p.hunger_days = 2.f;
    p.start_goods = {30, 40, 0, 0, 0, 0, 0, 0, 200};   // bare mel
    Settlement s(share(mill_valley()), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    for (int t = 0; t < 1500; ++t) s.step();
    CHECK(s.consumed(Good::Flour) > 0 && s.alive_count() == 10);
    CHECK(s.books_ok());
}

// Kvernhus langt fra lageret: møllerne spiser når de henter korn, og ingen sulter (fra prøvespilling: en møller
// gikk sulten fram og tilbake mellom lager og bekk og døde)
static void test_miller_eats() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.hunger_days = 30.f;
    p.start_goods = {30, 40, 400};
    Settlement s(share(mill_valley()), d, default_building_types(), 5, p);
    CHECK(s.start(60, 80));
    const int b = mill_at(s);
    CHECK(b >= 0);
    if (b < 0) return;
    float worst = 0.f;
    for (int t = 0; t < 6000; ++t) {
        s.step();
        for (int w : s.buildings()[b].workers) worst = std::max(worst, s.needs()[w].hunger);
    }
    std::printf("møllere 58 ruter fra lageret: høyeste sult %.2f, %lld mel, %d i live\n", worst,
                static_cast<long long>(s.produced(Good::Flour)), s.alive_count());
    CHECK(s.alive_count() == 10 && worst < 0.9f && s.produced(Good::Flour) > 0 && s.books_ok());
}

static void test_mill_save() {
    PeopleData d = test_people_data();
    auto v = share(mill_valley());
    const SettlementParams p = mill_params();
    Settlement s(v, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int b = mill_at(s);
    if (b < 0) return;
    for (int t = 0; t < 900; ++t) s.step();
    CHECK(s.produced(Good::Flour) > 0);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    CHECK(l->buildings()[b].mill_power == s.buildings()[b].mill_power && l->buildings()[b].mill_stack == s.buildings()[b].mill_stack);
    for (int t = 0; t < 1500; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash() && l->books_ok());
}

// ---- M27: sagbruk og bordkledning ---------------------------------------------------------
static void test_sawmill_type() {
    const auto& types = default_building_types();
    const BuildingType& t = types[19];
    CHECK(types.size() == 34 && t.id == "sagbruk" && t.mill && t.w == 3 && t.h == 2 && t.cost_timber == 10 && t.slots == 2);
    CHECK(t.mill_in == Good::Timber && t.mill_out == Good::Planks && t.mill_batch == 1 && t.mill_yield == 4);
    CHECK(types[18].mill_in == Good::Grain && types[18].mill_out == Good::Flour);
    const auto& g = default_goods();
    CHECK(g[gi(Good::Planks)].id == "bord" && g[gi(Good::Planks)].carry == 6 && g[gi(Good::Planks)].weight == 1);
    for (const BuildingType& b : types)
        if (b.id != "tommerhus") CHECK(!(b.allowed_options() & kOptPlanks));
}

static SettlementParams saw_params() {
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 300};
    return p;
}

static void test_sawing() {
    PeopleData d = test_people_data();
    Settlement s(share(mill_valley()), d, default_building_types(), 5, saw_params());
    CHECK(s.start(80, 80));
    const int k = s.type_index("sagbruk");
    CHECK(k >= 0 && s.mill_ok(k, 117, 80) && !s.mill_ok(k, 110, 80));
    const int b = make_done(s, "sagbruk", 117, 80, 2);
    CHECK(b >= 0);
    if (b < 0) return;
    bool blocked = false;
    for (int t = 0; t < 2500; ++t) {
        s.step();
        if (!blocked && s.buildings()[b].mill_in_stock > 0) {
            blocked = true;
            CHECK(s.demolish_block_reason(b) == "The sawmill holds timber or planks");
        }
        if (t % 50 == 0) CHECK(s.books_ok());
    }
    const long long planks = s.produced(Good::Planks);
    std::printf("sagbruk (kraft 0,5): %lld bord på 2500 tick, %d i stakken\n", planks, s.buildings()[b].mill_stack);
    CHECK(blocked && planks >= 12 && planks % 4 == 0 && s.produced(Good::Flour) == 0 && s.books_ok());
}

static void test_plank_option() {
    PeopleData d = test_people_data();
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 5, calm_params(4));
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus");
    const BuildCost c = s.build_cost(house, 3, 3, kOptPlanks);
    CHECK(c.timber == 20 && c.stone == 0 && c.planks == 9 && c.work == 618);
    CHECK(s.build_cost(house, 3, 3, kOptPlanks | kOptFloors).planks == 18);
    CHECK(s.build_cost(house, 3, 3, kOptPlanks | kOptStone).planks == 0);   // steinhus kles ikke
    CHECK(s.build_cost(s.type_index("fjos"), 4, 3, kOptPlanks).planks == 0);
    const Building plain = s.plan_building(house, 3, 3, 0), clad = s.plan_building(house, 3, 3, kOptPlanks);
    CHECK(clad.planks && !plain.planks && clad.options() == kOptPlanks);
    CHECK(std::abs(s.burn_factor(clad) - 0.7f) < 1e-5f && s.burn_factor(plain) == 1.f);
    CHECK(std::abs(s.life_years(clad) - 1.5f * s.life_years(plain)) < 1e-3f);
    const Building both = s.plan_building(house, 3, 3, kOptPlanks | kOptFloors);
    CHECK(std::abs(s.burn_factor(both) - 0.7f * 1.5f) < 1e-5f);
}

// Hus med bordkledning: venter på bord uten sagbruk, bygges når bordene finnes; riving av tomta gir bordene tilbake
static void test_plank_site() {
    PeopleData d = test_people_data();
    {
        Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 5, calm_params(6));
        CHECK(s.start(80, 80));
        const int house = s.type_index("tommerhus");
        auto [x, y] = find_place(s, house, 88, 80);
        s.command_place(house, x, y, 3, 3, kOptPlanks);
        s.step();
        const int b = s.building_at(x, y);
        CHECK(b >= 0);
        if (b < 0) return;
        CHECK(s.buildings()[b].planks);
        for (int t = 0; t < 400; ++t) s.step();
        const int w = s.site_wait(b);
        CHECK((w & Settlement::kWaitPlankStock) && (w & Settlement::kWaitNoSawmill));
        CHECK(s.buildings()[b].state == BuildingState::Site);
    }
    SettlementParams p = calm_params(6);
    p.start_goods = {60, 40, 900, 0, 0, 0, 0, 0, 0, 20};
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus");
    auto [x, y] = find_place(s, house, 88, 80);
    s.command_place(house, x, y, 3, 3, kOptPlanks);
    s.step();
    const int b = s.building_at(x, y);
    std::printf("bordkledd hus: tomt %d ved %d,%d\n", b, x, y);
    CHECK(b >= 0);
    if (b < 0) return;
    int t = 0;
    for (; t < 6000 && s.buildings()[b].state != BuildingState::Done; ++t) {
        s.step();
        if (t % 100 == 0) CHECK(s.books_ok());
    }
    std::printf("bordkledd hus: ferdig etter %d tick, %d bord inne\n", t, s.buildings()[b].planks_delivered);
    CHECK(s.buildings()[b].state == BuildingState::Done && s.buildings()[b].planks_delivered == 9 && s.books_ok());
    // Ny tomt som får noen bord og så rives: bordene går tilbake til lageret
    auto [x2, y2] = find_place(s, house, 72, 80);
    s.command_place(house, x2, y2, 3, 3, kOptPlanks);
    s.step();
    const int b2 = s.building_at(x2, y2);
    CHECK(b2 >= 0);
    if (b2 < 0) return;
    for (int k = 0; k < 3000 && s.buildings()[b2].planks_delivered == 0; ++k) s.step();
    const long long lost = s.lost(Good::Planks);
    CHECK(s.buildings()[b2].planks_delivered > 0);
    s.command_demolish(b2);
    s.step();
    CHECK(s.lost(Good::Planks) == lost && s.books_ok());
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(share(make_test_valley(160, 160)), test_people_data(), default_building_types(), p, bytes.data(),
                              bytes.size(), &err);
    CHECK(l != nullptr && l->state_hash() == s.state_hash() && l->save() == bytes);
    if (l) CHECK(l->buildings()[b].planks && l->buildings()[b].planks_delivered == 9);
}

// ---- M28: myrmalm, blesterovn og jernverktøy ----------------------------------------------
static void test_ore_types() {
    const auto& types = default_building_types();
    CHECK(types.size() == 34 && types[20].id == "malmgrop" && types[21].id == "blesterovn");
    const BuildingType& m = types[20];
    const BuildingType& o = types[21];
    CHECK(m.quarry && m.quarry_good == Good::Ore && m.w == 2 && m.h == 2 && m.slots == 3);
    CHECK(o.mill && !o.mill_water && o.mill_in == Good::Ore && o.mill_out == Good::Iron && o.mill_batch == 2 && o.mill_yield == 1);
    CHECK(o.cost_stone == 6 && types[18].mill_water && types[19].mill_water);
    for (const BuildingType& b : types)
        if (b.quarry && b.id != "malmgrop") CHECK(b.quarry_good == Good::Stone);
    const auto& g = default_goods();
    CHECK(g[gi(Good::Ore)].id == "myrmalm" && g[gi(Good::Ore)].weight == 3 && g[gi(Good::Iron)].id == "jern");
}

// Dal 160×160: myr ved (100..111, 76..87), en myrmalmforekomst midt i myra (kjent) og en langt unna (ukjent)
static Valley ore_valley() {
    Valley v = make_test_valley(160, 160);
    for (int y = 76; y < 88; ++y)
        for (int x = 100; x < 112; ++x) {
            v.ground(x, y) = kGBog;
            v.vegetation(x, y) = kVBogPlants;
        }
    for (int y = 140; y < 152; ++y)
        for (int x = 140; x < 152; ++x) {
            v.ground(x, y) = kGBog;
            v.vegetation(x, y) = kVBogPlants;
        }
    for (int y = 80; y < 84; ++y)
        for (int x = 106; x < 110; ++x) { v.deposit(x, y) = kDIron; v.deposit_richness(x, y) = 0.8f; }
    for (int y = 144; y < 148; ++y)
        for (int x = 144; x < 148; ++x) { v.deposit(x, y) = kDIron; v.deposit_richness(x, y) = 0.8f; }
    v.deposits.push_back({kDIron, 108, 82, 3.f, 0.8f});
    v.deposits.push_back({kDIron, 146, 146, 3.f, 0.8f});
    return v;
}

static void test_ore_placement() {
    PeopleData d = test_people_data();
    Settlement s(share(ore_valley()), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int m = s.type_index("malmgrop"), o = s.type_index("blesterovn");
    CHECK(std::abs(s.ore_at(101, 77) - 0.25f) < 1e-5f && s.ore_at(90, 80) == 0.f);
    CHECK(std::abs(s.ore_at(107, 81) - 0.8f) < 1e-5f);     // kjent forekomst
    CHECK(std::abs(s.ore_at(145, 145) - 0.25f) < 1e-5f);   // ukjent forekomst teller som vanlig myr
    CHECK(std::abs(s.quarry_stone(m, 101, 77) - 0.25f) < 1e-5f && s.quarry_ok(m, 101, 77));
    CHECK(std::abs(s.quarry_stone(m, 106, 80) - 0.8f) < 1e-5f);
    CHECK(!s.quarry_ok(m, 90, 80));
    CHECK(s.mill_ok(o, 90, 80) && s.can_place(o, 90, 80));   // ovnen trenger ingen bekk
}

static void test_ore_and_iron() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 300, 20};
    p.iron_needs_charcoal = false;   // M49: kull testes i test_m49
    Settlement s(share(ore_valley()), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int pit = make_done(s, "malmgrop", 106, 80, 3);
    const int oven = make_done(s, "blesterovn", 92, 80, 2);
    CHECK(pit >= 0 && oven >= 0);
    if (pit < 0 || oven < 0) return;
    CHECK(std::abs(s.buildings()[pit].quarry_richness - 0.8f) < 1e-4f);
    CHECK(!s.mill_stopped(s.buildings()[oven]));
    bool blocked = false;
    for (int t = 0; t < 6000; ++t) {
        s.step();
        if (!blocked && s.buildings()[oven].mill_in_stock > 0) {
            blocked = true;
            CHECK(s.demolish_block_reason(oven) == "The bloomery holds bog ore or iron");
        }
        if (t % 100 == 0) CHECK(s.books_ok());
    }
    const long long ore = s.produced(Good::Ore), iron = s.produced(Good::Iron);
    std::printf("myrmalm og jern: %lld myrmalm, %lld jern på 6000 tick, verktøy %s\n", ore, iron, s.tools_on() ? "ja" : "nei");
    CHECK(ore >= 20 && iron >= 5 && s.consumed(Good::Ore) == iron * 2 && s.produced(Good::Stone) == 0 && s.books_ok());
    CHECK(s.tools_on());
}

// Stein fra et steinbrudd på 1500 tick, med eller uten jern på lager
static long long stone_with_iron(int iron) {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.mood_rate = 0.f;
    p.start_goods = {40, 40, 900, 0, 0, 0, 0, 0, 0, 0, 0, iron};
    Valley v = make_test_valley(160, 160);
    for (int y = 70; y < 90; ++y)
        for (int x = 95; x < 110; ++x) v.stone(x, y) = 1.f;
    Settlement s(share(std::move(v)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int q = make_done(s, "steinbrudd", 98, 78, 4);
    CHECK(q >= 0);
    for (int t = 0; t < 1500; ++t) s.step();   // kort nok til at stakken ikke blir full (bæringen begrenser da)
    CHECK(s.books_ok() && (iron == 0) != s.tools_on());
    return s.produced(Good::Stone);
}

static void test_tools_speed() {
    const long long plain = stone_with_iron(0), tools = stone_with_iron(50);
    std::printf("jernverktøy: %lld stein uten, %lld med\n", plain, tools);
    CHECK(tools * 100 >= plain * 112);
}

static void test_tools_wear() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(50);
    p.start_goods = {40, 40, 900, 0, 0, 0, 0, 0, 0, 0, 0, 3};
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    CHECK(!s.tools_on());
    next_day(s);
    CHECK(s.tools_on());
    int on = 0, off = 0, days = 1;
    for (const Event& e : s.take_events()) on += e.kind == EventKind::ToolsOn;
    for (; days < 200 && s.tools_on(); ++days) {
        next_day(s);
        for (const Event& e : s.take_events()) off += e.kind == EventKind::ToolsOff;
    }
    const int adults = s.overview().adults;
    std::printf("slitasje: 3 jern brukt opp etter %d dager (%d voksne)\n", days, adults);
    CHECK(on == 1 && off == 1 && !s.tools_on() && s.consumed(Good::Iron) == 3 && s.books_ok());
    const int expect = static_cast<int>(3.f / (adults * p.tool_wear));
    CHECK(days >= expect - 3 && days <= expect + 3);
    // Lagring: verktøyet og slitasjen følger med
    SettlementParams p2 = p;
    p2.start_goods[gi(Good::Iron)] = 5;
    Settlement s2(share(make_test_valley(160, 160)), d, default_building_types(), 5, p2);
    CHECK(s2.start(80, 80));
    for (int k = 0; k < 7; ++k) next_day(s2);
    const std::vector<uint8_t> bytes = s2.save();
    std::string err;
    auto l = Settlement::load(share(make_test_valley(160, 160)), test_people_data(), default_building_types(), p2, bytes.data(),
                              bytes.size(), &err);
    CHECK(l != nullptr && l->tools_on() && l->state_hash() == s2.state_hash() && l->save() == bytes);
    if (!l) return;
    for (int k = 0; k < 20; ++k) {
        next_day(s2);
        next_day(*l);
    }
    CHECK(l->state_hash() == s2.state_hash());
}

// ---- M29: jakt -----------------------------------------------------------------------------
static void test_hunt_type() {
    const auto& types = default_building_types();
    const BuildingType& j = types[22];
    CHECK(types.size() == 34 && j.id == "jegerbu" && j.fishery && j.hunt && j.catch_good() == Good::Meat);
    CHECK(j.fish_ticks == 100 && j.stack_capacity == 20 && j.slots == 2);
    CHECK(types[13].catch_good() == Good::Fish);
    const auto& g = default_goods();
    CHECK(g[gi(Good::Meat)].id == "kjott" && g[gi(Good::Meat)].name == "Meat" && g[gi(Good::Meat)].carry == 4);
    CHECK(types[7].takes(Good::Meat) && !types[6].takes(Good::Meat));   // stabbur, ikke kornlåve
    CHECK(std::size(kFoodGoods) == 7 && kFoodGoods[4] == Good::Meat && kFoodGoods[5] == Good::Potato);
}

// Dal 160×160: elgskog (0,8) i øst (x 95..135), ellers ikke vilt; ukjent land langt i sør
static Valley hunt_valley() {
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);
    for (int y = 0; y < 160; ++y)
        for (int x = 95; x < 136; ++x) v.elk(x, y) = 0.8f;
    return v;
}

static void test_hunt_placement() {
    PeopleData d = test_people_data();
    Settlement s(share(hunt_valley()), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int j = s.type_index("jegerbu");
    const FishingWater f = s.fishing_water(j, 110, 80);
    CHECK(f.count > 200 && std::abs(f.richness - 0.8f) < 1e-4f && !f.sea);
    CHECK(s.fishery_ok(j, 110, 80) && s.can_place(j, 110, 80));
    CHECK(!s.fishery_ok(j, 60, 80));                      // ingen vilt i vest
    CHECK(s.fishing_water(j, 110, 150).count == 0);       // ukjent land teller ikke
    CHECK(!s.fishery_ok(j, 110, 150));
}

static void test_hunting() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 300};
    Settlement s(share(hunt_valley()), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int a = make_done(s, "jegerbu", 108, 80, 2);
    const int b = make_done(s, "jegerbu", 112, 90, 0);   // nabo uten jegere: viltet jaktes ned der også
    CHECK(a >= 0 && b >= 0);
    if (a < 0 || b < 0) return;
    CHECK(std::abs(s.buildings()[a].game_base - 0.8f) < 1e-4f);
    bool blocked = false;
    for (int t = 0; t < 4000; ++t) {
        s.step();
        if (!blocked && s.buildings()[a].fish_stack > 0) {
            blocked = true;
            CHECK(s.demolish_block_reason(a) == "The hunter's hut has meat in the stack");
        }
        if (t % 100 == 0) CHECK(s.books_ok());
    }
    const long long meat = s.produced(Good::Meat);
    const float ra = s.buildings()[a].fish_richness, rb = s.buildings()[b].fish_richness;
    std::printf("jakt: %lld kjøtt på 4000 tick, vilt %.2f og %.2f (fra 0,80)\n", meat, ra, rb);
    CHECK(meat >= 20 && s.produced(Good::Fish) == 0 && s.books_ok());
    CHECK(s.produced(Good::Hide) == meat / 3);   // M35: ett skinn per tredje kjøtt fra jakt
    CHECK(ra < 0.75f && std::abs(ra - rb) < 0.05f);
    CHECK(s.overview().meat > 0 && s.overview().food_days > 0);
    // Uten jegere vokser viltet tilbake
    s.command_set_workers(a, 0);
    for (int k = 0; k < 120; ++k) next_day(s);
    std::printf("jakt: vilt %.2f etter 120 dager uten jakt\n", s.buildings()[a].fish_richness);
    CHECK(s.buildings()[a].fish_richness > 0.75f && s.buildings()[a].fish_richness <= 0.8f + 1e-4f);
    // Lagring: viltet følger med
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(share(hunt_valley()), test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->state_hash() == s.state_hash() && l->save() == bytes);
    if (l) CHECK(l->buildings()[a].game_base == s.buildings()[a].game_base);
}

// Sultne folk spiser kjøtt når det er den eneste maten
static void test_eat_meat() {
    PeopleData d = test_people_data();
    SettlementParams p = mill_params();
    p.hunger_days = 2.f;
    p.start_goods = {30, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 200};   // bare kjøtt
    Settlement s(share(hunt_valley()), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    for (int t = 0; t < 1500; ++t) s.step();
    std::printf("kjøtt som mat: %lld spist, %d i live\n", static_cast<long long>(s.consumed(Good::Meat)), s.alive_count());
    CHECK(s.consumed(Good::Meat) > 0 && s.alive_count() == 10 && s.books_ok());
}

// ---- M30: lin og klær ------------------------------------------------------------------------
static void test_flax_types() {
    const auto& types = default_building_types();
    CHECK(types.size() == 34 && types[23].id == "linaker" && types[24].id == "vevstue");
    const BuildingType& f = types[23];
    const BuildingType& v = types[24];
    CHECK(f.field && !f.meadow && f.field_crop == Good::Flax && f.crop_good() == Good::Flax && f.yield_per_tile == 6);
    CHECK(types[2].crop_good() == Good::Grain);
    CHECK(v.mill && !v.mill_water && v.mill_in == Good::Flax && v.mill_out == Good::Clothes && v.mill_batch == 3 && v.mill_yield == 1);
    const auto& g = default_goods();
    CHECK(g[gi(Good::Flax)].id == "lin" && g[gi(Good::Clothes)].id == "klaer" && g[gi(Good::Clothes)].name == "Clothes");
}

static void test_flax_harvest() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 16);
    CHECK(s.start(80, 80));
    const int f = make_done(s, "linaker", 95, 80, 4);
    CHECK(f >= 0);
    s.debug_set_tick(tick_for_day(19));
    s.step();
    s.debug_set_year(YearKind::Normal);
    while (s.day_of_year() < 160) s.step();
    std::printf("linåker: %lld lin, %lld korn\n", static_cast<long long>(s.produced(Good::Flax)),
                static_cast<long long>(s.produced(Good::Grain)));
    CHECK(s.produced(Good::Flax) >= 150 && s.produced(Good::Grain) == 0 && s.books_ok());
}

static void test_weaving() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 300, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30};
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int v = make_done(s, "vevstue", 92, 80, 2);
    CHECK(v >= 0);
    if (v < 0) return;
    bool blocked = false;
    for (int t = 0; t < 2500; ++t) {
        s.step();
        if (!blocked && s.buildings()[v].mill_in_stock > 0) {
            blocked = true;
            CHECK(s.demolish_block_reason(v) == "The weaving house holds flax, wool or clothes");
        }
        if (t % 100 == 0) CHECK(s.books_ok());
    }
    const long long clothes = s.produced(Good::Clothes);
    std::printf("vevstue: %lld klær av %lld lin\n", clothes, static_cast<long long>(s.consumed(Good::Flax)));
    CHECK(clothes >= 6 && s.consumed(Good::Flax) == clothes * 3 && s.books_ok());
    CHECK(s.clothes_on());
}

// ---- M31: sau og ull ---------------------------------------------------------------------
static void test_sheep_types() {
    const auto& t = default_building_types();
    const auto& g = default_goods();
    CHECK(t.size() == 34 && t[25].id == "sauefjos" && t[25].sheep && t[25].cows_capacity == 12 && t[25].hay_capacity == 40);
    CHECK(g[gi(Good::Wool)].id == "ull" && g[gi(Good::Wool)].name == "Wool");
    CHECK(t[24].id == "vevstue" && t[24].mill_alt && t[24].mill_in2 == Good::Wool && t[24].mill_in == Good::Flax);
}

static int fold_with_sheep(Settlement& s, int n) {
    const int f = make_done(s, "sauefjos", s.origin_x() - 14, s.origin_y(), 0);
    if (f < 0) return -1;
    for (int i = 0; i < n; ++i) { s.command_buy_cow(f); s.step(); }
    return f;
}

// Sauer kjøpes for 20 korn, går ikke inn med kyrne, lammer dag 60 og klippes dag 70
static void test_sheep_fold() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int64_t grain0 = s.consumed(Good::Grain);
    const int f = fold_with_sheep(s, 5);
    CHECK(f >= 0);
    if (f < 0) return;
    CHECK(s.buildings()[f].cows == 5 && s.consumed(Good::Grain) - grain0 >= 5 * p.sheep_price);
    run_to_day(s, s.day_of_year() + 1);
    CHECK(s.buildings()[f].cows == 5 && s.loose_cows() == 4 && s.sheep_total() == 5 && s.cows_total() == 4);   // kyrne blir løse
    s.take_events();
    run_to_day(s, 61);
    CHECK(s.buildings()[f].cows == 9);   // 4 lam av 5 søyer
    run_to_day(s, 71);
    std::printf("sauefjøs: %d sauer, %lld ull klippet\n", s.buildings()[f].cows, static_cast<long long>(s.produced(Good::Wool)));
    CHECK(s.produced(Good::Wool) == 18 && s.books_ok());
    const auto ev = s.take_events();
    CHECK(count_events(ev, EventKind::Calves) >= 1 && count_events(ev, EventKind::Sheared) == 1);
    CHECK(s.overview().sheep == 9);
    // Fullt sauefjøs: plass til 12
    while (s.buy_cow_problem(f) == 0) { s.command_buy_cow(f); s.step(); }
    CHECK(s.buildings()[f].cows == 12 && s.buy_cow_problem(f) == 2);
}

// Om vinteren eter en sau en femdel av ei ku; uten høy sulter de og dør, uten å telle som kyr
static void test_sheep_winter() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.start_goods = {40, 40, 900};
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int f = fold_with_sheep(s, 10);
    CHECK(f >= 0);
    if (f < 0) return;
    run_to_day(s, 61);
    const int sheep = s.buildings()[f].cows;
    CHECK(sheep == 12);   // 8 lam, men bare plass til 2
    run_to_day(s, 209);
    s.debug_set_hay(f, 40);
    const int64_t hay0 = s.consumed(Good::Hay);
    run_to_day(s, 219);   // 12 sauer × 0,1 × 10 dager
    const int64_t ate = s.consumed(Good::Hay) - hay0;
    std::printf("sauer om vinteren: %lld høy på 10 dager\n", static_cast<long long>(ate));
    CHECK(ate >= 11 && ate <= 12 && s.buildings()[f].hungry_days == 0);
    s.debug_set_hay(f, 0);
    run_to_day(s, 236);
    CHECK(s.buildings()[f].cows == sheep - 1 && s.sheep_total() == sheep - 1 && s.books_ok());   // de løse kyrne sulter også
}

// Vevstua vever ull når det ikke er lin, og tar lin først når begge finnes
static void test_weave_wool() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 300, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30};
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int v = make_done(s, "vevstue", 92, 80, 2);
    CHECK(v >= 0);
    if (v < 0) return;
    for (int t = 0; t < 2500; ++t) {
        s.step();
        if (t % 100 == 0) CHECK(s.books_ok());
    }
    const long long clothes = s.produced(Good::Clothes);
    std::printf("vevstue: %lld klær av %lld ull\n", clothes, static_cast<long long>(s.consumed(Good::Wool)));
    CHECK(clothes >= 6 && s.consumed(Good::Wool) == clothes * 3 && s.consumed(Good::Flax) == 0 && s.books_ok());
    // Lagring midt i arbeidet gir samme tilstand
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(mild_valley(), d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s.state_hash() && l->buildings()[v].mill_in_good == s.buildings()[v].mill_in_good);
    // Med både lin og ull tar hun lin
    p.start_goods = {40, 40, 300, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30, 0, 30};
    Settlement b(mild_valley(), d, default_building_types(), 5, p);
    CHECK(b.start(80, 80));
    const int bv = make_done(b, "vevstue", 92, 80, 2);
    for (int t = 0; t < 1200; ++t) b.step();
    CHECK(b.consumed(Good::Flax) == 30 && b.buildings()[bv].mill_in_good == Good::Wool);   // all linen først, så ulla
    CHECK(b.produced(Good::Clothes) * 3 == b.consumed(Good::Flax) + b.consumed(Good::Wool) && b.books_ok());
}

// Snittvarme for folk uten hus etter fem kalde dager, med eller uten klær på lager
static float warmth_with_clothes(int clothes) {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.settler_count = 10;
    p.start_goods = {40, 40, 900, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, clothes};
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, -8.f);
    Settlement s(share(std::move(v)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    s.debug_set_tick(tick_for_day(230));
    next_day(s);
    CHECK((clothes > 0) == s.clothes_on());
    for (int k = 0; k < 5; ++k) next_day(s);
    float sum = 0;
    int n = 0;
    for (const Person& pr : s.people())
        if (!pr.dead) { sum += s.needs()[pr.id].warmth; ++n; }
    return n > 0 ? sum / n : 0.f;
}

static void test_clothes_warmth() {
    const float without = warmth_with_clothes(0), with = warmth_with_clothes(50);
    std::printf("klær: snittvarme %.2f uten, %.2f med etter fem kalde dager\n", without, with);
    CHECK(with > without + 0.03f);
}

static void test_clothes_wear() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(50);
    p.cold_out_days = p.cold_heated_days = 1e9f;   // ingen fryser i hjel: bare slitasjen måles
    p.start_goods = {40, 40, 900, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5};
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    for (int k = 0; k < 30; ++k) next_day(s);   // vår: ingen slitasje
    CHECK(s.clothes_on() && s.consumed(Good::Clothes) == 0);
    s.debug_set_tick(tick_for_day(215));
    int days = 0, off = 0;
    s.take_events();
    for (; days < 100 && s.clothes_on(); ++days) {
        next_day(s);
        for (const Event& e : s.take_events()) off += e.kind == EventKind::ClothesOff;
    }
    std::printf("klær: 5 klær slitt ut etter %d kalde dager (%d personer)\n", days, s.alive_count());
    const int expect = static_cast<int>(5.f / (s.alive_count() * p.clothes_wear));
    CHECK(!s.clothes_on() && off == 1 && s.consumed(Good::Clothes) == 5 && s.books_ok());
    CHECK(days >= expect - 3 && days <= expect + 3);
    // Lagring
    SettlementParams p2 = p;
    p2.start_goods[gi(Good::Clothes)] = 20;
    Settlement s2(share(make_test_valley(160, 160)), d, default_building_types(), 5, p2);
    CHECK(s2.start(80, 80));
    s2.debug_set_tick(tick_for_day(215));
    for (int k = 0; k < 7; ++k) next_day(s2);
    const std::vector<uint8_t> bytes = s2.save();
    std::string err;
    auto l = Settlement::load(share(make_test_valley(160, 160)), test_people_data(), default_building_types(), p2, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->clothes_on() && l->state_hash() == s2.state_hash() && l->save() == bytes);
    if (!l) return;
    for (int k = 0; k < 10; ++k) {
        next_day(s2);
        next_day(*l);
    }
    CHECK(l->state_hash() == s2.state_hash());
}

// ---- M15 oppgave 3: arbeidstempo -----------------------------------------------------------
static void set_all_moods(Settlement& s, float mood) {
    for (const Person& p : s.people()) {
        Needs n = s.needs()[p.id];
        n.mood = mood;
        s.debug_set_needs(p.id, n);
    }
}

// Fisk fra ei fiskebu ved innsjøen på 3000 tick med fast humør for alle
static long long fish_with_mood(float mood, int stubborn = -1) {   // 0 ingen trassige, 1 alle
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.mood_rate = 0.f;
    Settlement s(share(fish_valley()), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    CHECK(make_done(s, "fiskebu", 97, 82, 2) >= 0);
    set_all_moods(s, mood);
    if (stubborn >= 0)
        for (const Person& q : s.people()) s.debug_set_traits(q.id, stubborn ? std::vector<int>{6} : std::vector<int>{});
    for (int t = 0; t < 3000; ++t) s.step();
    return s.produced(Good::Fish);
}

static void test_mood_work_speed() {
    const long long sad = fish_with_mood(0.2f, 0), neutral = fish_with_mood(0.6f, 0), happy = fish_with_mood(0.9f, 0);
    std::printf("humør og arbeid: trist %lld, nøytral %lld, glad %lld fisk\n", sad, neutral, happy);
    CHECK(sad * 100 <= neutral * 85 && happy * 100 >= neutral * 108);
    // SPEK-M72 0.3: den trassige gir ikke opp; godt humør virker som før
    CHECK(fish_with_mood(0.2f, 1) == neutral && fish_with_mood(0.9f, 1) == happy);
    // Glade byggere gjør huset ferdig uten feil
    PeopleData d = test_people_data();
    SettlementParams p;
    p.mood_rate = 0.f;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    set_all_moods(s, 0.9f);
    s.command_place(s.type_index("tommerhus"), 90, 80);
    s.step();
    const int h = s.building_at(90, 80);
    CHECK(h >= 0);
    for (int t = 0; t < 6000 && h >= 0 && s.buildings()[h].state != BuildingState::Done; ++t) s.step();
    CHECK(h >= 0 && s.buildings()[h].state == BuildingState::Done && s.books_ok());
}

// ---- M13 oppgave 1: byggtypen bro og plassering ------------------------------------------
static void test_bridge_type() {
    const auto& types = default_building_types();
    const BuildingType* t = nullptr;
    for (const BuildingType& b : types)
        if (b.id == "bro") t = &b;
    CHECK(t != nullptr);
    if (!t) return;
    CHECK(t->bridge && t->w == 1 && t->h == 4 && t->cost_timber == 8 && t->work == 100 && !t->walkable);
    CHECK(t->foundation_ok() && t->size_ok(2, 16) && t->size_ok(16, 2) && t->size_ok(1, 2) && !t->size_ok(1, 17));
    CHECK(!t->size_ok(3, 4));
    for (const BuildingType& b : types)
        if (b.id != "bro") CHECK(!b.bridge);
}

// Dal 120×80 med ei elv (x 60–62) som deler den; hav øverst i elva, små vann på begge sider.
// Hver side er under 5000 ruter, så testene bruker river_params (min_region 2000).
static Valley river_valley(float flow) {
    Valley v = make_test_valley(120, 80);
    for (int y = 0; y < 80; ++y)
        for (int x = 60; x <= 62; ++x) set_river(v, x, y, flow);
    for (int y = 0; y < 5; ++y)
        for (int x = 60; x <= 62; ++x) { v.river(x, y) = 0; v.ocean(x, y) = 1; v.ground(x, y) = kGOcean; }
    set_lake(v, 90, 40); set_lake(v, 91, 40);                 // på andre siden
    set_lake(v, 20, 60); set_lake(v, 21, 60);                 // hjemme
    for (int y = 65; y <= 66; ++y)
        for (int x = 39; x <= 42; ++x) set_lake(v, x, y);    // 4×2: bare loddrett bro med bredde 2 når land
    return v;
}

static SettlementParams river_params() {
    SettlementParams p = calm_params(10);
    p.min_region = 2000;
    return p;
}

static void test_bridge_placement() {
    PeopleData d = test_people_data();
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, river_params());
    CHECK(s.start(30, 40));
    const int bro = s.type_index("bro"), barn = s.type_index("fjos");
    CHECK(bro >= 0);
    CHECK(s.bridge_ok(bro, 60, 40, 3, 1) && s.can_place(bro, 60, 40, 3, 1));   // over elva, land i begge ender
    CHECK(!s.can_place(bro, 59, 40, 3, 1));                                      // én rute på land
    CHECK(!s.can_place(bro, 30, 30, 1, 4));                                      // på land
    CHECK(!s.can_place(bro, 60, 40, 2, 1));                                      // enden ligger i vannet
    CHECK(!s.can_place(bro, 60, 2, 3, 1));                                       // hav
    CHECK(!s.can_place(bro, 90, 40, 2, 1));                                      // ingen ende i bygda
    CHECK(s.can_place(bro, 20, 60, 2, 1));                                       // lite vann hjemme
    CHECK(s.can_place(bro, 40, 65, 2, 2));                                       // 2×2: loddrett retning når land
    CHECK(!s.can_place(barn, 60, 40));                                           // andre bygg står ikke på vann
    CHECK(s.bridge_ok(barn, 60, 40));                                            // regelen gjelder bare bro
    CHECK(s.bridge_problem(bro, 30, 30, 1, 4) == 1);                             // ikke vann
    CHECK(s.bridge_problem(bro, 60, 40, 2, 1) == 2);                             // ende i vann
    CHECK(s.bridge_problem(bro, 90, 40, 2, 1) == 3);                             // ingen ende i bygda
}

static void test_bridge_site_keeps_water() {
    PeopleData d = test_people_data();
    Settlement s(share(river_valley(10.f)), d, default_building_types(), 5, river_params());
    CHECK(s.start(30, 40));
    const int bro = s.type_index("bro");
    const float c0 = s.cost()(61, 40);
    const int r0 = s.regions()(61, 40);
    CHECK(!std::isinf(c0) && r0 == s.home_region());   // vadbar elv: samme område
    s.command_place(bro, 60, 40, 3, 1);
    s.step();
    const int b = s.building_at(61, 40);
    CHECK(b >= 0 && s.buildings()[b].state == BuildingState::Site);
    CHECK(s.cost()(61, 40) == c0 && s.regions()(61, 40) == r0);
}

// ---- M13 oppgave 2: ferdig bro slår sammen områdene --------------------------------------
static int finish_bridge(Settlement& s, int x, int y, int w, int h) {
    s.command_place(s.type_index("bro"), x, y, w, h);
    s.step();
    const int b = s.building_at(x, y);
    if (b >= 0) s.debug_finish_building(b);
    return b;
}

static void test_bridge_joins_regions() {
    PeopleData d = test_people_data();
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, river_params());
    CHECK(s.start(30, 40));
    const int home0 = s.home_region();
    CHECK(s.regions()(80, 40) >= 0 && s.regions()(80, 40) != home0);   // andre siden: eget område
    CHECK(std::isinf(s.cost()(61, 40)));
    for (int t = 0; t < 300; ++t) s.step();
    const int b = finish_bridge(s, 60, 40, 3, 1);
    CHECK(b >= 0 && s.buildings()[b].state == BuildingState::Done);
    CHECK(!std::isinf(s.cost()(61, 40)) && s.cost()(61, 40) >= 1.f);
    CHECK(s.regions()(80, 40) == s.home_region() && s.regions()(30, 40) == s.home_region());
    CHECK(s.regions()(61, 40) == s.home_region());
    for (const Building& o : s.buildings()) CHECK(o.unreachable_until <= s.tick());   // merker nullstilt
}

static void test_bridge_walk() {
    PeopleData d = test_people_data();
    SettlementParams p = river_params();
    p.start_goods = {60, 40, 900, 0};
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, p);
    CHECK(s.start(30, 40));
    CHECK(finish_bridge(s, 60, 40, 3, 1) >= 0);
    s.command_place(s.type_index("tommerhus"), 80, 40);
    s.step();
    const int site = s.building_at(80, 40);
    CHECK(site >= 0);
    if (site < 0) return;
    for (int t = 0; t < 4000 && s.buildings()[site].state != BuildingState::Done; ++t) s.step();
    CHECK(s.buildings()[site].state == BuildingState::Done);   // folk bar tømmer over broa og bygde
    CHECK(s.books_ok());
}

// ---- M13 oppgave 3: bro som forsvinner -----------------------------------------------------
// Bro ferdig og et hus på andre siden; kjører til noen er på andre siden (x > 63)
static int someone_across(const Settlement& s) {
    for (size_t k = 0; k < s.agents().size(); ++k)
        if (s.agents()[k].state != AgentState::Dead && s.agents()[k].x > 63.f) return static_cast<int>(k);
    return -1;
}

static bool all_home(const Settlement& s) {
    for (const Agent& a : s.agents()) {
        if (a.state == AgentState::Dead) continue;
        const int x = static_cast<int>(std::floor(a.x)), y = static_cast<int>(std::floor(a.y));
        if (std::isinf(s.cost()(x, y)) || s.regions()(x, y) != s.home_region()) return false;
    }
    return true;
}

static void test_bridge_demolish_rescues() {
    PeopleData d = test_people_data();
    SettlementParams p = river_params();
    p.start_goods = {60, 40, 900, 0};
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, p);
    CHECK(s.start(30, 40));
    const int b = finish_bridge(s, 60, 40, 3, 1);
    CHECK(b >= 0);
    s.command_place(s.type_index("tommerhus"), 80, 40);
    for (int t = 0; t < 4000 && someone_across(s) < 0; ++t) s.step();
    CHECK(someone_across(s) >= 0);
    s.command_demolish(b);
    s.step();
    CHECK(s.buildings()[b].state == BuildingState::Removed);
    CHECK(std::isinf(s.cost()(61, 40)) && s.regions()(80, 40) != s.home_region());
    CHECK(someone_across(s) < 0 && all_home(s));
    // Tømmeret fra rivingen (halve kostnaden) ligger på land i bygdas område
    for (const auto& [tile, n] : s.ground_items()) {
        const int x = tile % 120, y = tile / 120;
        CHECK(!std::isinf(s.cost()(x, y)) && s.regions()(x, y) == s.home_region());
    }
    CHECK(s.books_ok());
    for (int t = 0; t < 1500; ++t) s.step();
    CHECK(all_home(s) && s.books_ok());
}

static void test_bridge_collapse() {
    PeopleData d = test_people_data();
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, river_params());
    CHECK(s.start(30, 40));
    const int b = finish_bridge(s, 60, 40, 3, 1);
    CHECK(b >= 0 && s.regions()(80, 40) == s.home_region());
    s.collapse(b);
    CHECK(std::isinf(s.cost()(61, 40)) && s.regions()(80, 40) != s.home_region());
    CHECK(s.regions()(30, 40) == s.home_region() && all_home(s) && s.books_ok());
}

// ---- M13 sluttgjennomgang ----------------------------------------------------------------
// Bygdas område beholdes når ny merking gir ekte størrelser (bygg teller ikke) under min_region
static void test_bridge_keeps_home_region() {
    PeopleData d = test_people_data();
    SettlementParams p = river_params();
    p.min_region = 4785;   // hjemmesida har 4790 fremkommelige ruter før byggene
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, p);
    CHECK(s.start(30, 40));
    CHECK(make_done(s, "fjos", 20, 20, 0) >= 0);
    const int b = finish_bridge(s, 60, 40, 3, 1);
    CHECK(b >= 0 && s.regions()(10, 10) == s.home_region());
    s.collapse(b);
    CHECK(s.home_region() >= 0 && s.regions()(10, 10) == s.home_region());
    CHECK(all_home(s));
    int x = -1;
    for (int xx = 5; xx < 50 && x < 0; ++xx)
        if (s.can_place(s.type_index("fjos"), xx, 70)) x = xx;
    CHECK(x >= 0);   // det kan fortsatt bygges hjemme
}

// Tømmer som ligger på broa, havner på land når broa forsvinner
static void test_bridge_deck_timber() {
    PeopleData d = test_people_data();
    Settlement s(share(river_valley(50.f)), d, default_building_types(), 5, river_params());
    CHECK(s.start(30, 40));
    const int b = finish_bridge(s, 60, 40, 3, 1);
    CHECK(b >= 0);
    s.debug_drop_timber(61, 40, 3);
    s.collapse(b);
    int on_land = 0;
    for (const auto& [tile, n] : s.ground_items()) {
        const int x = tile % 120, y = tile / 120;
        CHECK(!std::isinf(s.cost()(x, y)) && s.regions()(x, y) == s.home_region());
        on_land += n;
    }
    CHECK(on_land == 3 && s.books_ok());
}

// ---- M12 oppgave 2: buføring, heimføring og melk på setra --------------------------------
struct SeterVillage {
    std::unique_ptr<Settlement> s;
    int a = -1, b = -1, seter = -1;
};

static SeterVillage seter_village(int cows, bool with_seter = true) {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_cows = cows;
    p.slaughter_day = -1;   // M35: setertestene gjelder kyrne uten høstslakt
    SeterVillage v;
    v.s = std::make_unique<Settlement>(share(make_test_valley(260, 260)), d, default_building_types(), 5, p);
    if (!v.s->start(80, 80)) return v;
    v.a = make_done(*v.s, "fjos", 90, 70, 0);
    v.b = make_done(*v.s, "fjos", 90, 90, 0);
    if (with_seter) v.seter = make_done(*v.s, "seter", v.s->origin_x() - 70, v.s->origin_y(), 0);
    return v;
}

static void test_buforing() {
    SeterVillage v = seter_village(10);
    Settlement& s = *v.s;
    CHECK(v.a >= 0 && v.b >= 0 && v.seter >= 0 && v.a < v.b);
    if (v.seter < 0) return;
    run_to_day(s, 59);
    CHECK(s.buildings()[v.seter].cows == 0 && s.buildings()[v.a].cows == 6 && s.buildings()[v.b].cows == 4);
    const int total = s.cows_total();
    s.take_events();
    run_to_day(s, 60);
    const Building &a = s.buildings()[v.a], &b = s.buildings()[v.b], &st = s.buildings()[v.seter];
    std::printf("buføring: seter %d, fjøs %d og %d, løse %d (av %d)\n", st.cows, a.cows, b.cows, s.loose_cows(), s.cows_total());
    // Kalvingen først (fjøs a: 3 kalver uten plass blir løse, fjøs b: 2 får plass), så løse kyr, så fjøs a
    CHECK(st.cows == 8 && s.loose_cows() == 0 && b.cows == 6 && a.cows == s.cows_total() - 14);
    CHECK(s.cows_total() == total + 5);
    CHECK(count_events(s.take_events(), EventKind::CowsToSeter, v.seter) == 1);
    CHECK(s.overview().cows_seter == 8 && s.overview().cows == s.cows_total());
}

static void test_seter_midsummer() {
    SeterVillage v = seter_village(6, false);
    Settlement& s = *v.s;
    run_to_day(s, 80);
    const int st = make_done(s, "seter", s.origin_x() - 70, s.origin_y(), 0);
    CHECK(st >= 0);
    if (st < 0) return;
    next_day(s);
    // 6 kyr + 3 kalver (dag 60) i fjøsene: setra tar 6 fra fjøs a og 2 fra fjøs b
    CHECK(s.buildings()[st].cows == 8 && s.buildings()[v.a].cows == 0 && s.buildings()[v.b].cows == 1);
}

static void test_cows_home() {
    SeterVillage v = seter_village(10);
    Settlement& s = *v.s;
    if (v.seter < 0) return;
    run_to_day(s, 61);
    const int total = s.cows_total();
    CHECK(s.buildings()[v.seter].cows == 8);
    s.command_demolish(v.b);   // fjøs b rives: kyrne der blir løse og går til fjøs a om det er plass
    run_to_day(s, 149);
    CHECK(s.buildings()[v.seter].cows == 8);
    s.take_events();
    run_to_day(s, 150);
    std::printf("heimføring: seter %d, fjøs %d, løse %d (av %d)\n", s.buildings()[v.seter].cows, s.buildings()[v.a].cows,
                s.loose_cows(), s.cows_total());
    CHECK(s.buildings()[v.seter].cows == 0 && s.buildings()[v.a].cows == 6 && s.loose_cows() == total - 6);
    CHECK(count_events(s.take_events(), EventKind::CowsHome, v.seter) == 1 && s.cows_total() == total && s.books_ok());
}

static void test_seter_milk() {
    SeterVillage v = seter_village(8, true);
    Settlement& s = *v.s;
    if (v.seter < 0) return;
    run_to_day(s, 61);
    CHECK(s.buildings()[v.seter].cows == 8);
    const int m0 = s.buildings()[v.seter].milk_ready;
    next_day(s);
    next_day(s);
    std::printf("melk på setra: %d på to dager\n", s.buildings()[v.seter].milk_ready - m0);
    const int milk2 = s.buildings()[v.seter].milk_ready - m0;
    CHECK(milk2 == 2 || milk2 == 3);   // 8 × 0,12 × 1,5 = 1,44 per dag
    s.command_set_workers(v.seter, 2);
    for (int k = 0; k < 25; ++k) next_day(s);
    std::printf("ost fra setra: %d i lager, %d i stakken\n", s.stock_totals()[gi(Good::Cheese)], s.buildings()[v.seter].cheese_stack);
    CHECK(s.stock_totals()[gi(Good::Cheese)] > 0 && s.books_ok());
}

static void test_seter_not_barn() {
    SeterVillage v = seter_village(4, false);
    Settlement& s = *v.s;
    s.command_demolish(v.a);
    s.command_demolish(v.b);
    s.step();
    const int st = make_done(s, "seter", s.origin_x() - 70, s.origin_y(), 0);
    CHECK(st >= 0);
    if (st < 0) return;
    next_day(s);
    CHECK(s.buildings()[st].cows == 0 && s.loose_cows() == 4);   // våren: løse kyr flytter ikke inn i setra
    run_to_day(s, 100);
    CHECK(s.buildings()[st].cows == 4);
    run_to_day(s, 220);
    CHECK(s.buildings()[st].cows == 0 && s.buildings()[st].hay == 0 && s.loose_cows() == 4);
}

static void test_seter_collapse() {
    SeterVillage v = seter_village(8, true);
    Settlement& s = *v.s;
    if (v.seter < 0) return;
    run_to_day(s, 61);
    s.command_set_workers(v.seter, 2);
    for (int t = 0; t < 600; ++t) s.step();
    const int loose = s.loose_cows(), cows = s.buildings()[v.seter].cows;
    CHECK(cows > 0);
    s.collapse(v.seter);
    for (const Agent& a : s.agents()) CHECK(a.job.building != v.seter && a.job.dest_building != v.seter);
    CHECK(s.loose_cows() == loose + cows && s.workplace(0) != v.seter && s.books_ok());
    for (int t = 0; t < 2000; ++t) s.step();
    CHECK(s.books_ok());
}

// ---- M12 oppgave 3: beite hjemme --------------------------------------------------------
// Én slåtteng (8×8) med fire slåttekarer; kyr hjemme i fjøs, eventuelt seter. Returnerer slått gras til dag 140.
static int64_t meadow_season(int cows, bool seter, float* grazed_at_100 = nullptr) {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_cows = cows;
    Settlement s(share(make_test_valley(260, 260)), d, default_building_types(), 5, p);
    if (!s.start(80, 80)) return -1;
    const int m = make_done(s, "slatteng", 100, 70, 4);
    make_done(s, "fjos", 90, 95, 0);
    if (seter) make_done(s, "seter", s.origin_x() - 70, s.origin_y(), 0);
    run_to_day(s, 100);
    if (grazed_at_100) *grazed_at_100 = s.buildings()[m].grazed;
    run_to_day(s, 140);
    CHECK(s.books_ok());
    return s.produced(Good::Grass);
}

static void test_grazing_cuts_hay() {
    float g_home = 0, g_seter = 0;
    const int64_t none = meadow_season(0, false), home = meadow_season(4, false, &g_home), up = meadow_season(4, true, &g_seter);
    std::printf("beite: gras uten kyr %lld, med fire kyr hjemme %lld (beitet %.2f), med seter %lld (beitet %.2f)\n",
                static_cast<long long>(none), static_cast<long long>(home), g_home, static_cast<long long>(up), g_seter);
    CHECK(none > 0 && home > 0);
    CHECK(home >= 0.40 * none && home <= 0.85 * none);
    CHECK(up >= 0.95 * none && g_seter == 0.f && g_home > 0.f);
}

static void test_grazing_reset() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_cows = 4;
    Settlement s(share(make_test_valley(260, 260)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 100, 70, 0);   // ingen slåttekarer: graset står og beites
    make_done(s, "fjos", 90, 95, 0);
    run_to_day(s, 90);
    CHECK(s.buildings()[m].grazed > 0.f && s.buildings()[m].grazed <= 1.f);
    run_to_day(s, 364);
    run_to_day(s, 0);
    CHECK(s.buildings()[m].grazed == 0.f);
}

static void test_grazing_no_meadow() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_cows = 4;
    Settlement s(share(make_test_valley(200, 200)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    make_done(s, "fjos", 90, 95, 0);
    run_to_day(s, 120);
    CHECK(s.books_ok() && s.cows_total() >= 4);
}

// ---- M12 oppgave 4: lagring ---------------------------------------------------------------
static void test_save_m12_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_cows = 10;
    auto v = share(make_test_valley(260, 260));
    Settlement s(v, d, default_building_types(), 84, p);
    CHECK(s.start(80, 80));
    const int m = make_done(s, "slatteng", 100, 70, 0);
    make_done(s, "fjos", 90, 95, 0);
    make_done(s, "fjos", 100, 95, 0);
    const int st = make_sized(s, "seter", s.origin_x() - 70, s.origin_y(), 3, 3, 0);
    CHECK(m >= 0 && st >= 0);
    if (m < 0 || st < 0) return;
    // Setra er full; de som ikke får plass, er hjemme og beiter
    run_to_day(s, 70);
    s.command_set_workers(st, 2);
    for (int t = 0; t < 30; ++t) s.step();
    CHECK(s.buildings()[st].cows == 8 && s.buildings()[m].grazed > 0.f);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    CHECK(l->buildings()[m].grazed == s.buildings()[m].grazed && l->buildings()[st].cows == 8);
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    // Lagringer fra M11 (versjon 5) avvises
    std::vector<uint8_t> old = bytes;
    old[4] = 5; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (5)");
}

// M13: lagring med ferdig bro; versjon 6 avvises
static void test_save_m13_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = river_params();
    auto v = share(river_valley(50.f));
    Settlement s(v, d, default_building_types(), 5, p);
    CHECK(s.start(30, 40));
    CHECK(finish_bridge(s, 60, 40, 3, 1) >= 0);
    for (int t = 0; t < 200; ++t) s.step();
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    CHECK(l->home_region() == s.home_region() && l->regions()(80, 40) == l->home_region());
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 6; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (6)");
}

// M14: lagring med fiskebu og fisk i stakken; versjon 7 avvises
static void test_save_m14_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    auto v = share(fish_valley());
    Settlement s(v, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int b = make_done(s, "fiskebu", 97, 82, 2);
    CHECK(b >= 0);
    if (b < 0) return;
    for (int t = 0; t < 3000 && s.buildings()[b].fish_stack < 1; ++t) s.step();
    CHECK(s.buildings()[b].fish_stack >= 1);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    const Building& lb = l->buildings()[b];
    const Building& sb = s.buildings()[b];
    CHECK(lb.fish_stack == sb.fish_stack && lb.fish_reserved == sb.fish_reserved && lb.fish_stack_reserved == sb.fish_stack_reserved);
    CHECK(lb.fish_richness == sb.fish_richness && lb.fish_sea == sb.fish_sea);
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 7; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (7)");
}

// M15: lagring med humør og sorg; versjon 8 avvises
static void test_save_m15_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p;
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    s.kill(0, DeathCause::Hunger);
    for (int t = 0; t < 200; ++t) s.step();
    int grieving = 0;
    for (const Needs& n : s.needs()) grieving += n.grief > 0.f;
    CHECK(grieving > 0);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes);
    for (size_t k = 0; k < s.needs().size(); ++k)
        CHECK(l->needs()[k].mood == s.needs()[k].mood && l->needs()[k].grief == s.needs()[k].grief &&
              l->needs()[k].grief_for == s.needs()[k].grief_for);
    for (int t = 0; t < 2000; ++t) {
        s.step();
        l->step();
    }
    CHECK(l->state_hash() == s.state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 8; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (8)");
}

// ---- M16: innflytting og utflytting ------------------------------------------------------
static void set_household_mood(Settlement& s, int household, float mood) {
    for (int m : s.households()[household].members) {
        Needs n = s.needs()[m];
        n.mood = mood;
        s.debug_set_needs(m, n);
    }
}

static void test_emigration() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.mood_rate = 0.f;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int house = make_done(s, "tommerhus", 90, 80, 0);
    CHECK(house >= 0 && s.buildings()[house].household == 0);
    std::vector<int> members;
    for (int m : s.households()[0].members)
        if (!s.people()[m].dead) members.push_back(m);
    CHECK(!members.empty());
    set_household_mood(s, 0, 0.2f);
    CHECK(s.household_mood(0) == 20);
    std::vector<Event> ev;
    for (int k = 0; k < 29; ++k) {
        next_day(s);
        auto e = s.take_events();
        ev.insert(ev.end(), e.begin(), e.end());
    }
    CHECK(s.households()[0].unhappy_days == 29);
    for (int m : members) CHECK(!s.people()[m].dead);
    CHECK(s.overview().unhappy_households == 1);
    next_day(s);
    auto e = s.take_events();
    ev.insert(ev.end(), e.begin(), e.end());
    for (int m : members) CHECK(s.people()[m].dead && s.people()[m].death_cause == DeathCause::MovedAway);
    CHECK(count_events(ev, EventKind::Emigrated) == 1);
    for (const Event& x : ev) {
        if (x.kind == EventKind::Emigrated) CHECK(x.b == static_cast<int>(members.size()));
        if (x.kind == EventKind::Death) CHECK(std::find(members.begin(), members.end(), x.a) == members.end());
    }
    const Overview o = s.overview();
    CHECK(o.moved_out_year == static_cast<int>(members.size()) && o.deaths_year == count_events(ev, EventKind::Death));
    CHECK(o.unhappy_households == 0);
    for (const Needs& n : s.needs())    // ingen sorg ved flytting (andre kan ha dødd av alder)
        CHECK(std::find(members.begin(), members.end(), n.grief_for) == members.end());
    const int next = s.buildings()[house].household;           // huset går til en husløs husholdning
    CHECK(next > 0);
    CHECK(s.households()[0].unhappy_days == 0);
    CHECK(s.books_ok());
    std::printf("utflytting: %zu flyttet etter 30 triste dager, huset til husholdning %d\n", members.size(), next);
}

static void test_unhappy_reset() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.mood_rate = 0.f;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    set_household_mood(s, 0, 0.2f);
    for (int k = 0; k < 20; ++k) next_day(s);
    CHECK(s.households()[0].unhappy_days == 20);
    set_household_mood(s, 0, 0.3f);   // 30 % er ikke trist
    next_day(s);
    CHECK(s.households()[0].unhappy_days == 0);
    // Snittet teller: ett trist medlem av flere holder ikke
    if (s.households()[0].members.size() >= 2) {
        Needs n = s.needs()[s.households()[0].members[0]];
        n.mood = 0.0f;
        s.debug_set_needs(s.households()[0].members[0], n);
        CHECK(s.household_mood(0) >= 0);
    }
}

// Én husholdning med et ferdig hus og ett ledig hus; alle glade
static std::unique_ptr<Settlement> arrival_setup(SettlementParams p, int& spare) {
    p.mood_rate = 0.f;
    p.arrive_per_day = 1.f;
    p.settler_count = 2;
    auto s = std::make_unique<Settlement>(mild_valley(), test_people_data(), default_building_types(), 21, p);
    CHECK(s->start(80, 80));
    CHECK(s->households().size() == 1);
    const int a = make_done(*s, "tommerhus", 90, 80, 0);
    spare = make_done(*s, "tommerhus", 90, 90, 0);
    CHECK(a >= 0 && spare >= 0 && s->buildings()[a].household == 0 && s->buildings()[spare].household < 0);
    CHECK(s->free_house() == spare);
    set_household_mood(*s, 0, 0.8f);
    s->take_events();
    return s;
}

static void test_immigration() {
    int spare = -1;
    auto s = arrival_setup(SettlementParams{}, spare);
    const int before = s->alive_count();
    CHECK(s->arrival_allowed());
    next_day(*s);
    const auto ev = s->take_events();
    CHECK(count_events(ev, EventKind::Immigrated) == 1);
    CHECK(s->households().size() == 2 && s->buildings()[spare].household == 1);
    const int came = s->alive_count() - before;
    CHECK(came >= 1 && came <= 5);
    CHECK(s->overview().moved_in_year == came);
    for (int m : s->households()[1].members) {
        const Person& pr = s->people()[m];
        CHECK(!pr.dead && pr.household == 1 && pr.id == m);
        CHECK(s->life_age(m) >= 0 && s->life_age(m) <= 50);
        if (pr.partner >= 0) CHECK(s->people()[pr.partner].partner == m);
        if (pr.mother >= 0) {
            const auto& ch = s->people()[pr.mother].children;
            CHECK(std::find(ch.begin(), ch.end(), m) != ch.end());
            CHECK(s->people()[pr.mother].household == 1);
        }
        CHECK(std::abs(s->needs()[m].mood - 0.6f) < 1e-4f);
    }
    for (const Event& e : ev)
        if (e.kind == EventKind::Immigrated) CHECK(e.b == came && s->people()[e.a].household == 1);
    // Ikke flere ledige hus: ingen flere
    next_day(*s);
    CHECK(count_events(s->take_events(), EventKind::Immigrated) == 0 && s->households().size() == 2);
    CHECK(s->books_ok());
    std::printf("innflytting: %d personer i det ledige huset\n", came);
}

static void test_immigration_blocked() {
    {   // Om vinteren
        int spare = -1;
        auto s = arrival_setup(SettlementParams{}, spare);
        s->debug_set_tick(kTicksPerYear * 215 / 365);
        next_day(*s);
        CHECK(!s->arrival_allowed() && s->households().size() == 1);
    }
    {   // Uten mat
        SettlementParams p;
        p.start_goods = {30, 40, 0, 0, 0, 0};
        int spare = -1;
        auto s = arrival_setup(p, spare);
        next_day(*s);
        CHECK(!s->arrival_allowed() && s->households().size() == 1);
    }
    {   // Nøytralt humør
        int spare = -1;
        auto s = arrival_setup(SettlementParams{}, spare);
        set_household_mood(*s, 0, 0.6f);
        next_day(*s);
        CHECK(!s->arrival_allowed() && s->households().size() == 1);
    }
    {   // Sjansen trekkes fra egen generator: hovedgeneratoren er lik med og uten innflytting
        SettlementParams p;
        int spare = -1;
        auto a = arrival_setup(p, spare);
        p.arrive_per_day = 0.f;
        auto b = arrival_setup(p, spare);
        b->debug_set_tick(a->tick());
        CHECK(a->rng_state() == b->rng_state());
    }
}

static void test_save_m16_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p;
    int spare = -1;
    auto s = arrival_setup(p, spare);
    next_day(*s);
    CHECK(s->households().size() == 2);
    set_household_mood(*s, 0, 0.1f);
    for (int k = 0; k < 3; ++k) next_day(*s);
    CHECK(s->households()[0].unhappy_days == 3);
    const std::vector<uint8_t> bytes = s->save();
    std::string err;
    SettlementParams lp = p;
    lp.mood_rate = 0.f;
    lp.arrive_per_day = 1.f;
    lp.settler_count = 2;
    auto v = mild_valley();
    auto l = Settlement::load(v, d, default_building_types(), lp, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->save() == bytes);
    CHECK(l->households()[0].unhappy_days == 3 && l->overview().moved_in_year == s->overview().moved_in_year);
    CHECK(l->state_hash() == s->state_hash());
    for (int t = 0; t < 3000; ++t) {
        s->step();
        l->step();
    }
    CHECK(l->state_hash() == s->state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 9; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (9)");
}

// ---- M17: naturfarer ---------------------------------------------------------------------
static void test_hazard_maps() {
    {   // Elv i x = 60 (vannføring 10: stiger 2,5 m); landet stiger 0,5 m per rute ut fra elva
        Valley v = make_test_valley(120, 120);
        for (int y = 0; y < 120; ++y)
            for (int x = 0; x < 120; ++x) v.height_m(x, y) = 100.f + 0.5f * std::abs(x - 60);
        for (int y = 0; y < 120; ++y) set_river(v, 60, y, 10.f);
        compute_hazards(v);
        CHECK(std::abs(v.flood_risk(61, 50) - 0.8f * (1.f - 1.f / 256.f)) < 1e-4f);   // 1 rute ut av 15
        CHECK(v.flood_risk(64, 50) > 0.1f && v.flood_risk(66, 50) == 0.f && v.flood_risk(60, 50) == 0.f);
        float avs = 0;
        for (size_t i = 0; i < v.avalanche_risk.size(); ++i) avs += v.avalanche_risk[i];
        CHECK(avs == 0.f);   // flat: ingen ras
        // Bekk (vannføring under 2) flommer ikke
        Valley b = make_test_valley(120, 120);
        for (int y = 0; y < 120; ++y) set_river(b, 60, y, 1.f);
        compute_hazards(b);
        CHECK(b.flood_risk(61, 50) == 0.f);
    }
    for (int forest = 0; forest < 2; ++forest) {   // Bratt snøfjell i nord (y < 40), flatt nedenfor
        Valley v = make_test_valley(120, 120);
        for (int y = 0; y < 120; ++y)
            for (int x = 0; x < 120; ++x) {
                const bool steep = y < 40;
                v.height_m(x, y) = steep ? 400.f - 2.4f * y : 304.f - 0.3f * (y - 40);
                v.slope(x, y) = steep ? 0.8f : 0.1f;
                v.snow(x, y) = 0.5f;
                if (forest) v.tree_density(x, y) = 0.8f;
            }
        compute_hazards(v);
        if (forest) {
            float sum = 0;
            for (size_t i = 0; i < v.avalanche_risk.size(); ++i) sum += v.avalanche_risk[i];
            CHECK(sum == 0.f);   // skog binder snøen
        } else {
            float below = 0;
            for (int x = 0; x < 120; ++x) below = std::max(below, v.avalanche_risk(x, 44));
            CHECK(below > 0.3f);                  // løpet når ut på flata
            for (int x = 0; x < 120; ++x) CHECK(v.avalanche_risk(x, 70) == 0.f);   // og stopper
            std::printf("rasfare: %.2f på flata nedenfor fjellet\n", below);
        }
    }
    // Ekte dal: farelagene finnes og har flomfare et sted
    const Valley& r = valley42();
    CHECK(r.flood_risk.size() == r.height_m.size() && r.avalanche_risk.size() == r.height_m.size());
    float fmax = 0;
    for (size_t i = 0; i < r.flood_risk.size(); ++i) fmax = std::max(fmax, r.flood_risk[i]);
    CHECK(fmax > 0.5f);
}

// Flat dal med fare (flom eller ras) 0,9 i x 95–114 for alle y
static std::shared_ptr<const Valley> hazard_valley(bool flood, bool avalanche, float r = 0.9f) {
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);
    v.flood_risk = GridF(160, 160, 0.f);
    v.avalanche_risk = GridF(160, 160, 0.f);
    for (int y = 0; y < 160; ++y)
        for (int x = 95; x < 115; ++x) {
            if (flood) v.flood_risk(x, y) = r;
            if (avalanche) v.avalanche_risk(x, y) = r;
        }
    return share(v);
}

static void test_flood() {
    PeopleData d = test_people_data();
    SettlementParams p;
    Settlement s(hazard_valley(true, false), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int type = s.type_index("tommerhus");
    const auto [hx, hy] = find_place(s, type, 100, 70);
    const auto [fx, fy] = find_place(s, type, 100, 100);
    CHECK(hx >= 95 && fx >= 95);
    s.command_place(type, hx, hy);
    s.command_place(type, fx, fy, -1, -1, true);   // med grunnmur
    s.step();
    const int bare = s.building_at(hx, hy), founded = s.building_at(fx, fy);
    s.debug_finish_building(bare);
    s.debug_finish_building(founded);
    const int dry = make_done(s, "tommerhus", 60, 80, 0);   // utenfor fareområdet
    CHECK(s.hazard_at(hx, hy, 3, 3).flood > 0.89f && s.hazard_at(60, 80, 3, 3).flood == 0.f);
    s.debug_drop_timber(100, 60, 5);
    s.take_events();
    s.flood(0.05f, true);   // for svak: terskelen 0,95 er over faren
    CHECK(s.buildings()[bare].condition == 1.f);
    s.flood(1.f, true);
    const auto ev = s.take_events();
    CHECK(std::abs(s.buildings()[bare].condition - 0.6f) < 1e-4f);
    CHECK(std::abs(s.buildings()[founded].condition - 0.8f) < 1e-4f);
    CHECK(s.buildings()[dry].condition == 1.f);
    CHECK(s.ground_items().count(60 * 160 + 100) == 0);
    bool event = false;
    for (const Event& e : ev) event = event || (e.kind == EventKind::SpringFlood && e.a == 2);
    CHECK(event);
    s.debug_set_condition(bare, 0.3f);
    s.flood(1.f, false);
    CHECK(s.buildings()[bare].state == BuildingState::Removed);
    CHECK(s.overview().flood_exposed == 1);   // bare huset med grunnmur står igjen i faren
    CHECK(s.books_ok());
}

static void test_flood_field() {
    PeopleData d = test_people_data();
    Settlement s(hazard_valley(true, false), d, default_building_types(), 16);
    CHECK(s.start(80, 80));
    const int f = make_field(s, 100, 80, 4);
    CHECK(f >= 0);
    s.debug_set_tick(tick_for_day(25));
    int sown = 0;
    for (int t = 0; t < 4000 && sown < 4; ++t) {
        s.step();
        sown = 0;
        for (FieldTile ft : s.buildings()[f].field) sown += ft != FieldTile::Fallow;
    }
    CHECK(sown >= 4);
    int in_zone = 0;
    const Building& b = s.buildings()[f];
    for (int k = 0; k < b.w * b.h; ++k) in_zone += b.x + k % b.w >= 95 && b.field[k] != FieldTile::Fallow;
    s.take_events();
    s.flood(1.f, true);
    int left = 0;
    for (int k = 0; k < b.w * b.h; ++k) left += b.x + k % b.w >= 95 && b.field[k] != FieldTile::Fallow;
    CHECK(left == 0);
    const auto ev = s.take_events();
    CHECK(!ev.empty() && ev.back().kind == EventKind::SpringFlood && ev.back().b == in_zone);
    std::printf("flom på åker: %d sådde ruter tapt\n", in_zone);
}

static void test_avalanche() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.avalanche_hit = 1.f / 0.9f + 0.01f;   // sjanse ≥ 1 på faren 0,9
    Settlement s(hazard_valley(false, true), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int in = make_done(s, "tommerhus", 100, 70, 0), out = make_done(s, "tommerhus", 60, 80, 0);
    CHECK(in >= 0 && out >= 0 && s.buildings()[in].x >= 95);
    s.command_all_go(105, 80);
    for (int t = 0; t < 600; ++t) s.step();
    int in_zone = 0;
    for (size_t k = 0; k < s.agents().size(); ++k)
        in_zone += !s.people()[k].dead && s.agents()[k].x >= 95.f && s.agents()[k].x < 115.f;
    CHECK(in_zone > 0);
    const int alive = s.alive_count();
    s.take_events();
    s.avalanche();
    CHECK(s.buildings()[in].state == BuildingState::Removed && s.buildings()[out].state == BuildingState::Done);
    CHECK(s.alive_count() == alive - in_zone);
    int av_dead = 0;
    for (const Person& pr : s.people()) av_dead += pr.dead && pr.death_cause == DeathCause::Avalanche;
    CHECK(av_dead == in_zone);
    bool event = false;
    for (const Event& e : s.take_events()) event = event || (e.kind == EventKind::Avalanche && e.a == 1 && e.b == in_zone);
    CHECK(event);
    CHECK(s.books_ok());
    std::printf("snøskred: 1 hus og %d personer tatt\n", in_zone);
}

static void test_hazard_days() {
    PeopleData d = test_people_data();
    {   // Vårflom kommer dag 30 med sikker sjanse
        SettlementParams p;
        p.flood_spring_per_day = 1.f;
        Settlement s(hazard_valley(true, false), d, default_building_types(), 21, p);
        CHECK(s.start(80, 80));
        s.debug_set_tick(tick_for_day(28));
        int floods[2] = {0, 0};   // dag 29 (før vårflommen), dag 30
        for (int k = 0; k < 2; ++k) {
            next_day(s);
            for (const Event& e : s.take_events()) floods[k] += e.kind == EventKind::SpringFlood;
        }
        CHECK(floods[0] == 0 && floods[1] == 1);
    }
    {   // Uten farelag trekkes ingenting fra farenes generator (ett år, snø og regn)
        SettlementParams p;
        p.flood_spring_per_day = 1.f;
        p.avalanche_per_day = 1.f;
        Settlement s(mild_valley(), d, default_building_types(), 21, p);
        CHECK(s.start(80, 80));
        const uint64_t h0 = s.hazard_rng_state();
        for (int k = 0; k < 60; ++k) next_day(s);
        CHECK(s.hazard_rng_state() == h0);
    }
    {   // Skred bare om vinteren etter to snødager
        SettlementParams p;
        p.avalanche_per_day = 1.f;
        p.avalanche_hit = 0.f;
        Settlement s(hazard_valley(false, true), d, default_building_types(), 21, p);
        CHECK(s.start(80, 80));
        const uint64_t h0 = s.hazard_rng_state();
        s.debug_set_tick(tick_for_day(213));
        s.step();   // dagskiftet til dag 213 skjer her (eget vær)
        s.debug_set_weather(Weather::Dry);
        next_day(s);
        s.debug_set_weather(Weather::Snow);
        next_day(s);
        CHECK(s.hazard_rng_state() == h0);   // første snødag
        s.debug_set_weather(Weather::Snow);
        next_day(s);
        CHECK(s.hazard_rng_state() != h0);   // andre snødag: trekk
    }
}

static void test_save_m17_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.flood_spring_per_day = 0.5f;
    auto v = hazard_valley(true, true, 0.5f);
    Settlement s(v, d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    s.debug_set_tick(tick_for_day(29));
    for (int k = 0; k < 4; ++k) next_day(s);
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->save() == bytes && l->state_hash() == s.state_hash() && l->hazard_rng_state() == s.hazard_rng_state());
    for (int k = 0; k < 20; ++k) {
        next_day(s);
        next_day(*l);
    }
    CHECK(l->state_hash() == s.state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 10; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (10)");
}

// ---- M18: uår -------------------------------------------------------------------------------
static void test_year_kinds() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    p.settler_count = 2;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    CHECK(s.year_kind() == YearKind::Normal && s.sow_start_day() == 20 && s.year_yield() == 1.f);
    for (int k = 0; k < 400; ++k) s.step();
    CHECK(s.year_kind() == YearKind::Normal);   // første året
    const uint64_t main_rng = s.rng_state();
    int count[3] = {0, 0, 0}, omens = 0;
    s.take_events();
    for (int y = 1; y <= 200; ++y) {
        s.debug_set_tick(y * kTicksPerYear - 2);
        for (int k = 0; k < 4; ++k) s.step();
        ++count[static_cast<int>(s.year_kind())];
        for (const Event& e : s.take_events()) omens += e.kind == EventKind::YearOmen;
    }
    CHECK(count[0] >= 20 && count[0] <= 60 && count[2] >= 20 && count[2] <= 60);
    CHECK(omens == count[0] + count[2]);
    (void)main_rng;
    std::printf("uår: %d gode, %d vanlige, %d uår av 200\n", count[0], count[1], count[2]);
}

static void test_bad_year_field() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 16);
    CHECK(s.start(80, 80));
    const int f = make_field(s, 95, 80, 4);
    CHECK(f >= 0);
    const int frost = s.buildings()[f].frost_day;
    s.debug_set_year(YearKind::Bad);
    CHECK(s.sow_start_day() == 30 && s.frost_day_of(s.buildings()[f]) == frost - 15 && s.year_yield() == 0.7f);
    s.debug_set_year(YearKind::Good);
    CHECK(s.sow_start_day() == 20 && s.frost_day_of(s.buildings()[f]) == frost + 10 && s.year_yield() == 1.2f);
    // Uår: ingen såing dag 25 (våren er sein)
    s.debug_set_year(YearKind::Bad);
    s.debug_set_tick(tick_for_day(24));
    s.step();
    s.debug_set_year(YearKind::Bad);
    for (int k = 0; k < 2; ++k) next_day(s);
    CHECK(s.day_of_year() < 30 && !s.sow_allowed(s.buildings()[f]));
    s.debug_set_year(YearKind::Normal);
    CHECK(s.sow_allowed(s.buildings()[f]));
    // Så til minst fire ruter er sådd, så kommer frosten 15 dager tidligere i et uår
    int sown = 0;
    for (int t = 0; t < 4000 && sown < 4; ++t) {
        s.step();
        sown = 0;
        for (FieldTile ft : s.buildings()[f].field) sown += ft != FieldTile::Fallow;
    }
    CHECK(sown >= 4);
    s.debug_set_year(YearKind::Bad);
    s.command_set_workers(f, 0);   // ingen høster før frosten
    s.step();
    s.debug_set_tick(tick_for_day(frost - 16));
    s.step();
    s.take_events();
    next_day(s);
    int left = 0;
    for (FieldTile ft : s.buildings()[f].field) left += ft != FieldTile::Fallow;
    CHECK(left == 0);
    bool frost_event = false;
    for (const Event& e : s.take_events()) frost_event = frost_event || e.kind == EventKind::FrostLoss;
    CHECK(frost_event);
}

static long long harvest_in(YearKind k) {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 16);
    CHECK(s.start(80, 80));
    const int f = make_field(s, 95, 80, 4);
    s.debug_set_tick(tick_for_day(19));
    s.step();
    s.debug_set_year(k);
    while (s.day_of_year() < 160) s.step();
    (void)f;
    return s.produced(Good::Grain);
}

static void test_year_yield() {
    const long long good = harvest_in(YearKind::Good), normal = harvest_in(YearKind::Normal);
    std::printf("avling: godt år %lld, vanlig %lld korn\n", good, normal);
    CHECK(normal > 0 && good > normal);
}

static void test_save_m18_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p;
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    s.debug_set_year(YearKind::Bad);
    for (int t = 0; t < 300; ++t) s.step();
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->year_kind() == YearKind::Bad && l->save() == bytes && l->state_hash() == s.state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 11; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (11)");
}

// ---- M21: innerster og kjøp av ku ---------------------------------------------------------
static void test_lodgers() {
    PeopleData d = test_people_data();
    auto v = share(make_test_valley(160, 160));
    Settlement s(v, d, default_building_types(), 21, calm_params());
    CHECK(s.start(80, 80));
    const int a = make_done(s, "tommerhus", 92, 72, 0);
    CHECK(a >= 0);
    if (a < 0) return;
    const Building& ha = s.buildings()[a];
    CHECK(ha.household == 0);
    // Innerstene får plass så langt sengene rekker, og ingen husløs husstand ville fått plass
    CHECK(s.house_beds_free(ha) >= 0);
    for (const Household& h : s.households()) {
        if (s.living_members(h.id) == 0 || s.house_of(h.id) >= 0) continue;
        CHECK(s.living_members(h.id) > s.house_beds_free(ha));
    }
    const size_t lodgers = ha.lodgers.size();
    CHECK(lodgers > 0);   // husholdning 0 fyller ikke alle sengene
    for (int h : ha.lodgers) CHECK(s.house_of(h) == a);
    // Et hus til: neste husløse tar det tomme huset som hovedhusstand
    const int homeless_before = s.overview().homeless;
    const int b = make_done(s, "tommerhus", 92, 86, 0);
    CHECK(b >= 0 && s.buildings()[b].household >= 0 && s.overview().homeless < homeless_before);
    // Hovedhusstanden dør ut: første innerst tar over
    const int first = s.buildings()[a].lodgers.front();
    for (int id : members(s, 0)) s.kill(id, DeathCause::Cold);
    CHECK(s.buildings()[a].household == first && s.buildings()[a].lodgers.size() >= lodgers - 1);
    // Riving: alle i huset blir husløse og prøver andre hus
    s.command_demolish(a);
    s.step();
    CHECK(s.buildings()[a].lodgers.empty() && s.buildings()[a].household == -1);
    // Lagring med innerster
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, d, default_building_types(), calm_params(), bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->save() == bytes && l->state_hash() == s.state_hash());
    std::vector<uint8_t> old = bytes;
    old[4] = 11; old[5] = old[6] = old[7] = 0;
    CHECK(load_bytes(v, old, &err) == nullptr && err == "different version (11)");
}

static void test_buy_cow() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 0);
    CHECK(b >= 0);
    if (b < 0) return;
    run_to_day(s, s.day_of_year() + 1);   // de løse kyrne går inn i fjøset
    const int cows = s.buildings()[b].cows;
    CHECK(s.buy_cow_problem(-1) == 1 && s.buy_cow_problem(0) == 1);   // lageret er ikke fjøs
    CHECK(s.buy_cow_problem(b) == 0);
    s.take_events();
    const int64_t used = s.consumed(Good::Grain);
    s.command_buy_cow(b);
    s.step();
    CHECK(s.buildings()[b].cows == cows + 1 && s.consumed(Good::Grain) == used + p.cow_price);
    CHECK(s.books_ok());
    bool ev = false;
    for (const Event& e : s.take_events()) ev = ev || (e.kind == EventKind::CowBought && e.a == b && e.b == p.cow_price);
    CHECK(ev);
    // Fullt fjøs og vinter
    while (s.buildings()[b].cows < s.cows_capacity_of(s.buildings()[b])) { s.command_buy_cow(b); s.step(); if (s.buy_cow_problem(b) == 3) break; }
    CHECK(s.buy_cow_problem(b) == 2 || s.buy_cow_problem(b) == 3);
    s.debug_set_tick(tick_for_day(250));
    s.step();
    CHECK(s.buy_cow_problem(b) == 2 || s.buy_cow_problem(b) == 3 || s.buy_cow_problem(b) == 4);
}

static void test_buy_cow_needs_grain() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.start_goods = {30, 40, 50};   // under prisen
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 0);
    CHECK(b >= 0 && s.buy_cow_problem(b) == 3);
    s.debug_set_tick(tick_for_day(250));
    s.step();
    CHECK(s.buy_cow_problem(b) == 3);   // korn sjekkes før vinteren
}

// ---- Byggetomt: hva den venter på (visning) ---------------------------------------------
static int place_done(Settlement& s, const char* type, int x, int y, int w, int h);
static void test_site_wait() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    const int kl = s.type_index("kornlave");
    int site = -1;
    for (int y = s.origin_y() - 30; y < s.origin_y() + 30 && site < 0; y += 3)
        for (int x = s.origin_x() + 10; x < s.origin_x() + 40 && site < 0; x += 3)
            if (s.can_place(kl, x, y)) {
                s.command_place(kl, x, y);
                s.step();
                site = s.building_at(x, y);
            }
    CHECK(site >= 0);
    if (site < 0) return;
    int w = s.site_wait(site);
    // Kornlåven trenger stein: ingen på lager og ikke noe steinbrudd; tømmer finnes på lageret
    CHECK((w & Settlement::kWaitStoneStock) && (w & Settlement::kWaitNoQuarry));
    CHECK(!(w & Settlement::kWaitTimberStock) && !(w & Settlement::kWaitNoHands) && !(w & Settlement::kWaitWork));
    const auto spots = quarry_spots(s);
    const int q = spots.empty() ? -1 : place_done(s, "steinbrudd", spots[0].first, spots[0].second, -1, -1);
    CHECK(q >= 0);
    w = s.site_wait(site);
    CHECK((w & Settlement::kWaitStoneStock) && !(w & Settlement::kWaitNoQuarry));
    s.debug_finish_building(site);
    CHECK(s.site_wait(site) == 0 && s.site_wait(-1) == 0);
}

// ---- M22: utforsker --------------------------------------------------------------------------
static void test_explore_start() {
    PeopleData d = test_people_data();
    Settlement s(std::make_shared<const Valley>(valley42()), d, 42);
    CHECK(s.start(500, 500));
    CHECK(s.explored(s.origin_x(), s.origin_y()));
    CHECK(!s.explored(s.origin_x() + 120, s.origin_y()) && !s.explored(-1, 0));
    const float share = s.explored_share();
    CHECK(share > 0.f && share < 0.5f);
    const auto& t = default_building_types();
    CHECK(t[16].id == "utforskerbu" && t[16].explorer && t[16].slots == 2);
    // Bare forekomster i kjente celler er kjent
    for (int i : s.known_deposits()) CHECK(s.explored(valley42().deposits[i].x, valley42().deposits[i].y));
    int unknown = 0;
    for (const auto& dp : valley42().deposits) unknown += !s.explored(dp.x, dp.y);
    // Dalen kan mangle forekomster (de trekkes); oppdagelsen testes i explore_valley nedenfor
    CHECK(valley42().deposits.empty() || unknown > 0);
}

// Slett dal (200×200) med en kobberforekomst 90 ruter øst for opphavet
static Valley explore_valley() {
    Valley v = make_test_valley(200, 200);
    v.deposits.push_back({1, 190, 100, 3.f, 0.8f});
    v.deposit(190, 100) = 1;
    return v;
}

static void test_explore_job() {
    PeopleData d = test_people_data();
    const auto vp = std::make_shared<const Valley>(explore_valley());
    Settlement s(vp, d, 42);
    CHECK(s.start(100, 100));
    CHECK(s.known_deposits().empty());
    int hut = -1;
    for (int y = s.origin_y() - 20; y < s.origin_y() + 20 && hut < 0; y += 2)
        for (int x = s.origin_x() + 6; x < s.origin_x() + 30 && hut < 0; x += 2)
            if (s.can_place(s.type_index("utforskerbu"), x, y)) hut = place_done(s, "utforskerbu", x, y, -1, -1);
    CHECK(hut >= 0);
    if (hut < 0) return;
    s.command_set_workers(hut, 2);
    const float before = s.explored_share();
    const size_t known_before = s.known_deposits().size();
    int found = 0;
    bool exploring = false;
    for (int i = 0; i < 20000; ++i) {
        s.step();
        for (const auto& a : s.agents()) exploring = exploring || a.job.kind == JobKind::Explore;
        for (const Event& e : s.take_events()) found += e.kind == EventKind::Discovery;
    }
    CHECK(exploring);
    CHECK(s.explored_share() > before + 0.2f);
    CHECK(found == 1 && s.known_deposits().size() == 1 && known_before == 0);
    std::printf("utforsker: kjent %.1f %% -> %.1f %%, %d funn\n", before * 100, s.explored_share() * 100, found);
    // Lagring tar med kjent-kartet
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), SettlementParams{},
                              bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->explored_share() == s.explored_share() && l->state_hash() == s.state_hash());
}


// v0.93: utforskere langt hjemmefra sultet i hjel med fullt lager, og de som hentet dem etterpå, også
// (dalen er flat, så gangfarten settes ned til den i ulendt terreng: ≈ 5 ruter per dag)
static int starved_far_away(bool fix) {
    PeopleData d = test_people_data();
    SettlementParams p = uniform_needs(SettlementParams{});
    p.settler_count = 12;
    p.start_goods = {60, 400, 1200};
    p.speed = 0.08f;
    const int pack = fix ? 1 : 0;
    p.pack_meals = pack;
    p.pack_meals_explorer = 2 * pack;
    if (!fix) p.eat_far_tiles_per_day = 0;
    p.predators = false;
    const auto vp = share(make_test_valley(700, 700));
    Settlement s(vp, d, default_building_types(), 7, p);
    CHECK(s.start(60, 60));
    const int hut = make_done(s, "utforskerbu", 66, 60, 2);
    CHECK(hut >= 0);
    int starved = 0;
    bool books = true;
    for (int i = 0; i < 2 * kTicksPerYear; ++i) {
        s.step();
        if (i % 100 == 0) books = books && s.books_ok();
        for (const Event& e : s.take_events())
            starved += e.kind == EventKind::Death && (e.b == static_cast<int>(DeathCause::Hunger) || e.b == static_cast<int>(DeathCause::Both));
    }
    CHECK(books);
    CHECK(s.stock_in_stores(Good::Grain) > 0);
    if (fix) {   // nista lagres
        int packed = 0;
        for (const Needs& n : s.needs()) packed += n.packed;
        CHECK(packed > 0);
        const auto bytes = s.save();
        std::string err;
        auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l != nullptr && l->state_hash() == s.state_hash());
    }
    return starved;
}

static void test_packed_food() {
    const int without = starved_far_away(false), with = starved_far_away(true);
    std::printf("niste: %d sultet i hjel uten, %d med\n", without, with);
    CHECK(without > 0 && with == 0);
}

// v0.94: utforskeren og de andre gikk så langt fra det fyrte huset om høsten at de frøs i hjel på hjemveien
static int frozen_far_away(bool fix) {
    PeopleData d = test_people_data();
    SettlementParams p = uniform_needs(SettlementParams{});
    p.settler_count = 12;
    p.start_goods = {200, 600, 1200};
    p.speed = 0.08f;
    p.predators = false;
    if (!fix) { p.warm_trip = false; p.warm_far_margin = -10.f; }   // bare den gamle grensen (warm_up_at)
    Valley v = make_test_valley(500, 500);
    v.t_winter = GridF(500, 500, -15.f);
    const auto vp = share(std::move(v));
    Settlement s(vp, d, default_building_types(), 9, p);
    CHECK(s.start(60, 60));
    for (int i = 0; i < 6; ++i) CHECK(make_done(s, "tommerhus", 70 + 8 * (i % 3), 50 + 10 * (i / 3), 0) >= 0);
    CHECK(make_done(s, "utforskerbu", 52, 70, 2) >= 0);
    s.debug_set_tick(tick_for_day(120));
    int frozen = 0;
    bool books = true;
    while (s.day_of_year() < 300) {
        s.step();
        if (s.tick() % 100 == 0) books = books && s.books_ok();
        for (const Event& e : s.take_events())
            frozen += e.kind == EventKind::Death && (e.b == static_cast<int>(DeathCause::Cold) || e.b == static_cast<int>(DeathCause::Both));
    }
    CHECK(books);
    return frozen;
}

static void test_cold_trip() {
    const int without = frozen_far_away(false), with = frozen_far_away(true);
    std::printf("kulde langt hjemmefra: %d frøs i hjel uten, %d med\n", without, with);
    CHECK(without > 0 && with == 0);
}

// v1.05: et lik så langt ute at varmen aldri rekker turen, skal ikke stoppe alt annet arbeid. Før valgte alle gravferden
// (høy prioritet), fikk den avvist og gikk ledige, mens husene slapp opp for ved
static int hauled_with_far_corpse(bool fix) {
    PeopleData d = test_people_data();
    SettlementParams p = uniform_needs(SettlementParams{});
    p.settler_count = 12;
    p.start_goods = {200, 600, 1200};
    p.speed = 0.08f;
    p.predators = false;
    if (!fix) p.path_tiles_per_day = 0;
    p.missing_dist = 0;   // liket er kjent, ikke savnet
    Valley v = make_test_valley(500, 500);
    v.t_winter = GridF(500, 500, -15.f);
    const auto vp = share(std::move(v));
    Settlement s(vp, d, default_building_types(), 9, p);
    CHECK(s.start(60, 60));
    for (int i = 0; i < 6; ++i) {
        const int h = make_done(s, "tommerhus", 70 + 8 * (i % 3), 50 + 10 * (i / 3), 0);
        CHECK(h >= 0);
        s.debug_set_firewood(h, 4);
    }
    s.debug_set_tick(tick_for_day(215));
    s.debug_set_ground_corpse(0, 440, 440);
    for (int i = 0; i < 20 * s.ticks_per_day(); ++i) s.step();
    int wood = 0;
    for (const Building& b : s.buildings()) wood += b.firewood;
    CHECK(s.books_ok());
    return wood;
}

// v1.05: den som dør langt ute uten vitner, er savnet: ingen leter, liket plager ingen, men den som går forbi, tar det med
static void test_missing() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    p.settler_count = 12;
    p.start_goods = {200, 600, 1200};
    const auto vp = share(make_test_valley(300, 300));
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(60, 60));
    s.debug_set_ground_corpse(0, 200, 200);
    CHECK(s.missing(0) && s.corpses()[0].state == CorpseState::Missing && s.overview().missing == 1 && s.overview().unburied == 0);
    for (int i = 0; i < 60 * s.ticks_per_day(); ++i) s.step();   // blir ikke hentet, råtner ikke, blir ikke jord
    CHECK(s.corpses()[0].state == CorpseState::Missing && s.rotting_corpses() == 0);
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->state_hash() == s.state_hash() && l->missing(0));
    int finder = -1;
    for (const Person& q : s.people())
        if (!q.dead && s.can_work(q.id)) { finder = q.id; break; }
    s.debug_place(finder, 202, 200);
    int found = 0, by = -1;
    for (int i = 0; i < 200 * s.ticks_per_day() && s.corpses()[0].state != CorpseState::Buried; ++i) {
        s.step();
        for (const Event& e : s.take_events())
            if (e.kind == EventKind::RemainsFound) { ++found; by = e.b; }
    }
    std::printf("savnet: funnet %d gang(er) av %d (%d), begravet %d\n", found, by, finder, s.corpses()[0].state == CorpseState::Buried);
    CHECK(found >= 1 && by == finder && s.corpses()[0].state == CorpseState::Buried && s.overview().missing == 0);
    // Dør noen med andre ved siden av, vet bygda hvor det er
    s.debug_place(finder, 201, 201);
    int other = -1;
    for (const Person& q : s.people())
        if (!q.dead && q.id != finder) { other = q.id; break; }
    s.debug_set_ground_corpse(other, 200, 200);
    CHECK(!s.missing(other));
}

static void test_far_corpse() {
    const int without = hauled_with_far_corpse(false), with = hauled_with_far_corpse(true);
    std::printf("lik langt ute: %d ved i husene uten rettelsen, %d med\n", without, with);
    CHECK(with > without + 10);
}

// v0.95: skogen vokser igjen der den er hogd; hoggerne lar ungskogen stå
static void test_forest_regrowth() {
    PeopleData d = test_people_data();
    Valley v = forest_valley(200, 0.3, 12, 31);
    v.tree_density = GridF(200, 200, 0.5f);
    const auto vp = share(std::move(v));
    SettlementParams p = calm_params(12);
    p.old_age_base = 0.f;
    Settlement s(vp, d, default_building_types(), 31, p);
    CHECK(s.start(100, 100));
    const int store = make_done(s, "lager", 112, 100, 0);
    const int hut = make_done(s, "tommerhogst", 110, 110, 4);
    CHECK(store >= 0 && hut >= 0);
    const int trees0 = count_trees(s.objects());
    bool books = true, small_felled = false;
    int sprouted_max = 0, young_max = 0;
    while (s.tick() < 2 * kTicksPerYear) {
        s.step();
        if (s.tick() % 200 == 0) books = books && s.books_ok();
        for (const Agent& a : s.agents())   // ingen tømmerhogger tar et tre som er for lite
            if (a.job.kind == JobKind::Fell && s.young_tree(a.job.target)) small_felled = true;
        if (s.tick() % 500 == 0) {
            int growing = 0;
            for (const auto& r : s.regrowth()) growing += r.stage == 1;
            sprouted_max = std::max(sprouted_max, growing);
            young_max = std::max(young_max, s.young_trees_in_reach(s.buildings()[hut]));
        }
    }
    // Trær som er felt og har vokst opp igjen til de kan felles: var borte, står nå med full nok størrelse
    int grown_back = 0, saplings = 0;
    for (const auto& r : s.regrowth()) saplings += r.stage == 1 && object_size(s.objects()[r.tile]) < p.fell_min_size;
    for (const auto& r : s.regrowth()) grown_back += r.stage == 1 && object_size(s.objects()[r.tile]) >= p.fell_min_size;
    std::printf("skog: %d trær -> %d, felt %lld tømmer, høyst %d spirer, %d ungtrær nå, %d store nok igjen, ungskog i rekkevidde høyst %d\n",
                trees0, count_trees(s.objects()), static_cast<long long>(s.timber_felled()), sprouted_max, saplings, grown_back, young_max);
    CHECK(books);
    CHECK(!small_felled);
    CHECK(sprouted_max > 0 && young_max > 0);
    CHECK(grown_back > 0);
    // Lagring: skogen som vokser, kommer med
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->state_hash() == s.state_hash() && l->regrowth().size() == s.regrowth().size());
    // Uten gjenvekst: ingen stubber
    SettlementParams q = p;
    q.regrow = false;
    Settlement n(vp, d, default_building_types(), 31, q);
    CHECK(n.start(100, 100));
    make_done(n, "tommerhogst", 110, 110, 4);
    for (int t = 0; t < 3000; ++t) n.step();
    CHECK(n.timber_felled() > 0 && n.regrowth().empty());
}

// v0.96: statistikken – et punkt hver 10. dag og siste dag i året, fødte og døde regnes fra grunnleggelsen
static void test_history() {
    using S = HistStat;
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    p.fertility_per_year = 2.f;
    const auto vp = mild_valley();
    Settlement s(vp, d, default_building_types(), 77, p);
    CHECK(s.start(80, 80));
    while (s.tick() < kTicksPerYear * 3 / 2 && (s.history().empty() || s.history().back().day < 540)) s.step();
    const auto& h = s.history();   // stopper på et punkt: ellers teller vi dødsfall etter det siste
    bool days_up = true, totals_up = true, parts_ok = true;
    for (size_t i = 1; i < h.size(); ++i) {
        days_up = days_up && h[i].day > h[i - 1].day;
        totals_up = totals_up && h[i][S::Births] >= h[i - 1][S::Births] && h[i][S::Deaths] >= h[i - 1][S::Deaths] &&
                    h[i][S::MadeTimber] >= h[i - 1][S::MadeTimber] && h[i][S::Sold] >= h[i - 1][S::Sold];   // v0.99
    }
    for (const HistoryPoint& q : h)   // v0.97: delene går opp i helheten
        parts_ok = parts_ok && q[S::Men] + q[S::Women] == q[S::People] && q[S::Adults] + q[S::Children] + q[S::Elders] == q[S::People];
    int births = 0, deaths = 0;
    for (const Person& pr : s.people()) {
        births += pr.mother >= 0 && pr.birth_tick > 0;
        deaths += pr.dead && pr.death_cause != DeathCause::MovedAway;
    }
    const HistoryPoint last = h.empty() ? HistoryPoint{} : h.back();
    const float by_cause = last[S::DiedHunger] + last[S::DiedCold] + last[S::DiedOldAge] + last[S::DiedSickness] + last[S::DiedAccident];
    std::printf("historie: %zu punkter, siste dag %d, %.0f folk, %.0f fødte (%d), %.0f døde (%d, etter årsak %.0f)\n", h.size(),
                last.day, last[S::People], last[S::Births], births, last[S::Deaths], deaths, by_cause);
    CHECK(h.size() >= 54 && h.size() <= 56);   // dag 0, 10 … 540 og dag 364
    CHECK(days_up && totals_up && parts_ok);
    CHECK(!h.empty() && last[S::Births] == births && last[S::Deaths] == deaths && deaths > 0 && last[S::People] == s.alive_count());
    CHECK(by_cause <= deaths && last[S::Houses] >= 0 && last[S::Households] > 0);
    std::printf("historie: laget %.0f tømmer og %.0f ved (nå %lld og %lld)\n", last[S::MadeTimber], last[S::MadeFirewood],
                static_cast<long long>(s.made(Good::Timber)), static_cast<long long>(s.made(Good::Firewood)));
    CHECK(last[S::MadeTimber] >= 0.f && last[S::MadeTimber] <= static_cast<float>(s.made(Good::Timber)));   // v0.99
    CHECK(std::string(hist_stat_name(static_cast<int>(S::Spent))) == "spent");
    CHECK(std::string(hist_stat_name(static_cast<int>(S::FoodDays))) == "food_days" && std::string(hist_stat_name(kHistStats)) == "");
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->history().size() == h.size() && l->history().back().v == last.v);
    // v0.97: en lagring i versjon 55 (fjorten tall) lastes; de faste tallene er med, de nye er 0
    const auto old = s.save(55);
    auto l55 = Settlement::load(vp, d, default_building_types(), p, old.data(), old.size(), &err);
    CHECK(l55 != nullptr);
    if (!l55) { std::printf("versjon 55: %s\n", err.c_str()); return; }
    const HistoryPoint& o = l55->history().back();
    CHECK(l55->history().size() == h.size() && o.day == last.day && o[S::People] == last[S::People] &&
          o[S::Births] == last[S::Births] && o[S::Deaths] == last[S::Deaths] && o[S::Mood] == last[S::Mood] &&
          o[S::FoodDays] == last[S::FoodDays] && o[S::Grain] == 0.f && o[S::DiedCold] == 0.f);
    CHECK(std::isnan(o[S::MadeGrain]) && std::isnan(o[S::Spent]));   // v0.99: tall som bare vokser, er ukjente i eldre lagringer
    CHECK(l55->tick() == s.tick() && l55->alive_count() == s.alive_count() &&   // historikken hashes ikke, og omveien (v1.05)
          l55->stock_in_stores(Good::Grain) == s.stock_in_stores(Good::Grain));   // er ikke med i det gamle formatet
    // Og den kan lagres igjen i dagens format og lastes
    const auto again = l55->save();
    CHECK(Settlement::load(vp, d, default_building_types(), p, again.data(), again.size(), &err) != nullptr);
    std::printf("versjon 55 lastet: %zu punkter, %.0f folk\n", l55->history().size(), o[S::People]);
    // v0.99: tynningen beholder årsslutten (dag 364), så tallene per år er nøyaktige
    SettlementParams pc = p;
    pc.history_cap = 12;
    Settlement c(vp, d, default_building_types(), 77, pc);
    CHECK(c.start(80, 80));
    while (c.tick() < kTicksPerYear * 5 / 2) c.step();
    int year_ends = 0;
    for (const HistoryPoint& q : c.history()) year_ends += q.day % 365 == 364;
    CHECK(year_ends == 2 && c.history().size() <= static_cast<size_t>(pc.history_cap) + 4);
}

// ---- M23: lik, gravplass og gravferd --------------------------------------------------------
static int count_events(std::vector<Event>& log, EventKind k) {
    int n = 0;
    for (const Event& e : log) n += e.kind == k;
    return n;
}

// Lik som er døde (ikke utflyttede) == lik i lista
static bool corpse_books(const Settlement& s) {
    size_t dead = 0;
    for (const Person& p : s.people()) dead += p.dead && p.death_cause != DeathCause::MovedAway;
    return dead == s.corpses().size();
}

static void test_burial() {
    PeopleData d = test_people_data();
    auto vp = share(make_test_valley(200, 200));
    Settlement s(vp, d, 23);
    CHECK(s.start(100, 100));
    CHECK(s.type_index("gravplass") == 17 && default_building_types()[17].auto_place);
    // Spilleren kan ikke legge ut gravplass selv
    s.command_place(s.type_index("gravplass"), 120, 120);
    s.step();
    CHECK(s.building_at(122, 122) < 0);
    for (int i = 0; i < 100; ++i) s.step();
    int dead = -1;
    for (const Person& p : s.people())
        if (!p.dead && p.partner >= 0 && !s.people()[p.partner].dead) { dead = p.id; break; }
    CHECK(dead >= 0);
    if (dead < 0) return;
    const int partner = s.people()[dead].partner;
    s.kill(dead, DeathCause::OldAge);
    CHECK(s.corpses().size() == 1 && s.corpses()[0].state == CorpseState::Lying && corpse_books(s));
    const float grief0 = s.needs()[partner].grief;
    CHECK(grief0 > 0);
    std::vector<Event> log;
    bool mourned = false;
    for (int i = 0; i < 4000 && s.corpses()[0].state != CorpseState::Buried; ++i) {
        s.step();
        mourned = mourned || s.agents()[partner].job.kind == JobKind::Mourn || s.agents()[partner].job.kind == JobKind::Bury;
        for (const Event& e : s.take_events()) log.push_back(e);
    }
    CHECK(count_events(log, EventKind::GraveyardMade) == 1);
    CHECK(s.corpses()[0].state == CorpseState::Buried);
    const int g = s.corpses()[0].grave >= 0 ? s.corpses()[0].grave : -1;
    int yard = -1;
    for (const Building& b : s.buildings()) if (b.type == s.type_index("gravplass")) yard = b.id;
    CHECK(yard >= 0 && (g < 0 || g == yard));
    if (yard >= 0) {
        const Building& b = s.buildings()[yard];
        CHECK(b.graves.size() == 1 && b.graves[0] == dead && b.graves_reserved == 0);
        CHECK(!s.demolish_block_reason(yard).empty());
    }
    int present = -1;
    for (const Event& e : log) if (e.kind == EventKind::Funeral) present = e.b;
    CHECK(mourned && present >= 1);
    CHECK(s.needs()[partner].grief < grief0 * 0.6f);
    std::printf("gravferd: %d i følget, sorg %.2f -> %.2f\n", present, grief0, s.needs()[partner].grief);
    // Lagring tar med lik og graver
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), SettlementParams{}, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->state_hash() == s.state_hash() && l->save() == bytes && l->corpses().size() == 1);
}

// Mange dør på én gang: noen blir liggende, råtner (humøret synker) og blir til slutt jord
static void test_corpse_rot() {
    PeopleData d = test_people_data();
    auto vp = share(make_test_valley(200, 200));
    Settlement s(vp, d, 24);
    CHECK(s.start(100, 100));
    for (int i = 0; i < 50; ++i) s.step();
    int keep = -1;
    for (const Person& p : s.people()) if (s.can_work(p.id)) { keep = p.id; break; }
    CHECK(keep >= 0);
    for (const Person& p : s.people()) if (p.id != keep && !p.dead) s.kill(p.id, DeathCause::Hunger);
    CHECK(corpse_books(s));
    const int n = static_cast<int>(s.corpses().size());
    const int day = static_cast<int>(std::lround(s.ticks_per_day()));
    std::vector<Event> log;
    for (int i = 0; i < 5 * day; ++i) { s.step(); for (const Event& e : s.take_events()) log.push_back(e); }
    CHECK(s.rotting_corpses() > 0 && count_events(log, EventKind::CorpseRotting) > 0);
    bool rot_part = false;
    for (const MoodPart& m : s.mood_parts(keep)) rot_part = rot_part || (m.reason == MoodReason::Corpses && m.value < 0);
    CHECK(rot_part);
    int buried = 0, carried = 0;
    for (int i = 0; i < 400 * day; ++i) { s.step(); for (const Event& e : s.take_events()) log.push_back(e); }
    int dust = 0;
    for (const Corpse& c : s.corpses()) { dust += c.state == CorpseState::Dust; buried += c.state == CorpseState::Buried; carried += c.state == CorpseState::Carried; }
    std::printf("lik: %d døde, %d gravlagt, %d jord, %d båret\n", n, buried, dust, carried);
    CHECK(dust > 0 && buried > 0 && dust + buried + carried == n && carried <= 1);
    CHECK(count_events(log, EventKind::CorpseDust) == dust);
    CHECK(s.rotting_corpses() == 0);
}


// ---- M24: arbeidsprioriteter ---------------------------------------------------------------
// SPEK-M72 0.3: trassige følger «høy» prioritet to av tre dager
static void test_stubborn() {
    PeopleData d = test_people_data();
    int total[2] = {};
    for (int stubborn = 0; stubborn < 2; ++stubborn) {
        SettlementParams p = calm_params(12);
        p.start_goods = {60, 0, 0};
        const auto vp = share(forest_valley(160, 0.3, 4, 21));
        Settlement s(vp, d, default_building_types(), 24, p);
        CHECK(s.start(80, 80));
        for (const Person& q : s.people()) s.debug_set_traits(q.id, stubborn ? std::vector<int>{6} : std::vector<int>{});
        for (int k = 0; k < 2; ++k) s.command_set_workers(make_done(s, "tommerhogst", 70, 80 + 12 * k, 0), 6);
        s.command_set_priority(WorkKind::Build, kPriorityOff);   // tømmeret blir liggende på tomtene
        s.command_set_priority(WorkKind::Supply, kPriorityHigh);
        const int house = s.type_index("tommerhus");
        for (int k = 0; k < 4; ++k) {
            auto [x, y] = find_place(s, house, 95, 70 + 12 * k);
            s.command_place(house, x, y);
            s.step();
        }
        for (int t = 0; t < 600; ++t) {
            s.step();
            for (size_t i = 0; i < s.agents().size(); ++i)
                total[stubborn] += s.workplace(static_cast<int>(i)) >= 0 && s.agents()[i].job.kind == JobKind::HaulToSite;
        }
    }
    std::printf("trassig: %d tick på høy prioritet, andre %d\n", total[1], total[0]);
    CHECK(total[1] > 0 && total[1] * 100 < total[0] * 90);
}

static void test_work_priority() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_goods = {60, 0, 0};
    const auto vp = share(forest_valley(160, 0.3, 4, 21));
    Settlement s(vp, d, default_building_types(), 24, p);
    CHECK(s.start(80, 80));
    CHECK(s.work_priority(WorkKind::Bury) == kPriorityHigh && s.work_priority(WorkKind::Build) == kPriorityNormal);
    CHECK(std::string(work_kind_name(WorkKind::Hay)) == "Hay from the hesjes");
    // Ugyldige verdier avvises
    s.command_set_priority(WorkKind::Build, 7);
    s.step();
    CHECK(s.work_priority(WorkKind::Build) == kPriorityNormal);
    // Byggevarer av: tomta får ikke noe tømmer
    s.command_set_priority(WorkKind::Supply, kPriorityOff);
    const int house = s.type_index("tommerhus");
    auto [hx, hy] = find_place(s, house, 95, 80);
    s.command_place(house, hx, hy);
    s.step();
    const int site = s.building_at(hx, hy);
    CHECK(site >= 0 && s.work_priority(WorkKind::Supply) == kPriorityOff);
    for (int t = 0; t < 1500; ++t) s.step();
    CHECK(s.buildings()[site].timber_delivered == 0 && s.buildings()[site].timber_reserved == 0);
    // Alle arbeidsføre får arbeidsplass (tømmerhogst). Flere tomter, så det er nok å bære.
    const int hut = make_done(s, "tommerhogst", 70, 80, 0), hut2 = make_done(s, "tommerhogst", 70, 92, 0);
    int workers = 0;
    for (const Person& pr : s.people()) workers += s.can_work(pr.id);
    s.command_set_workers(hut, 4);
    s.command_set_workers(hut2, 4);
    for (int k = 0; k < 2; ++k) {
        auto [x2, y2] = find_place(s, house, 95, 92 + 12 * k);
        s.command_place(house, x2, y2);
        s.step();
    }
    s.command_set_priority(WorkKind::Supply, kPriorityNormal);
    for (int t = 0; t < 300; ++t) s.step();
    int employed = 0;
    for (const Person& pr : s.people()) employed += s.workplace(pr.id) >= 0;
    // Tick der en med arbeidsplass bærer til en tomt, på vanlig og så på høy
    auto helping = [&](int ticks) {
        int n = 0;
        for (int t = 0; t < ticks; ++t) {
            s.step();
            for (size_t i = 0; i < s.agents().size(); ++i)
                n += s.workplace(static_cast<int>(i)) >= 0 && s.agents()[i].job.kind == JobKind::HaulToSite;
        }
        return n;
    };
    const int normal = helping(400);
    s.command_set_priority(WorkKind::Supply, kPriorityHigh);
    const int high = helping(400);
    std::printf("prioritet: %d av %d i arbeid; hjelp til tomtene %d tick på vanlig, %d på høy\n", employed, workers, normal, high);
    CHECK(employed == workers && high > 2 * normal + 50);
    // Lagring tar med prioritetene
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) {
        CHECK(l->work_priority(WorkKind::Supply) == kPriorityHigh && l->state_hash() == s.state_hash());
    }
}

// Livshistorie: tellere for arbeid, båret og gått, hendelser, og at alt følger med lagringen
// M33: skjult forekomst gir bare spor; et skjerp nær den finner den, et skjerp langt unna finner ingenting
// ---- M37: langtur til nabodalene -----------------------------------------------------------
static void test_expedition() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 600};
    p.expedition_days = 3;
    const auto vp = share(make_test_valley(120, 120));
    Settlement s(vp, d, default_building_types(), 7, p);
    CHECK(s.start(60, 60));
    // Kanten mot øst: framkommelig rute på østkanten, nærmest midten
    s.set_neighbour_dirs((1u << 2) | (1u << 1));   // øst og nordøst finnes, resten ikke
    CHECK(s.neighbour_dirs() == 6 && s.neighbours_explored() == 0);
    const int hut = make_done(s, "utforskerbu", 66, 60, 1);
    CHECK(hut >= 0);
    if (hut < 0) return;
    std::vector<int> order;
    bool seen_away = false, hunger_same = true;
    std::vector<float> hunger_at;
    for (int i = 0; i < 60000 && s.neighbours_explored() != 6; ++i) {
        std::vector<float> before;
        for (const Needs& n : s.needs()) before.push_back(n.hunger);
        s.step();
        for (size_t k = 0; k < s.agents().size(); ++k)
            if (s.away(static_cast<int>(k))) {
                seen_away = true;
                if (k < before.size() && s.needs()[k].hunger != before[k]) hunger_same = false;
                // Står ved kanten mot retningen
                const int dir = s.expedition_dir(static_cast<int>(k));
                const auto& a = s.agents()[k];
                if (dir == 2) CHECK(static_cast<int>(a.x) == 119);
                if (dir == 1) CHECK(static_cast<int>(a.y) == 0 || static_cast<int>(a.x) == 119);
            }
        for (const Event& e : s.take_events())
            if (e.kind == EventKind::NeighbourExplored) order.push_back(e.a);
    }
    CHECK(s.explored_share() > 0.99f);   // dalen først
    CHECK(seen_away && hunger_same);
    CHECK((order == std::vector<int>{2, 1}));   // rett fram før på skrå
    CHECK(s.neighbours_explored() == 6);
    std::printf("langtur: nabodaler %d, rekkefølge %zu\n", s.neighbours_explored(), order.size());
    // Ingen flere langturer når alle er utforsket
    for (int i = 0; i < 2000; ++i) s.step();
    for (size_t k = 0; k < s.agents().size(); ++k) CHECK(s.expedition_dir(static_cast<int>(k)) < 0);
    // Lagring tar med nabodalene
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->neighbours_explored() == 6 && l->neighbour_dirs() == 6 && l->state_hash() == s.state_hash());
}

static void test_prospecting() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 600, 20};
    Valley v = ore_valley();
    v.deposits[0].hidden = true;   // forekomsten ved (108, 82) ligger skjult
    const auto vp = share(std::move(v));
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int k = s.type_index("skjerp");
    CHECK(k == 26 && s.building_types()[k].prospect == 12 && s.building_types()[k].slots == 0);
    CHECK(!s.deposit_known(0) && s.deposit_hints() == std::vector<int>{0});
    CHECK(s.deposit_at(107, 81) == 0 && s.deposit_at(90, 80) == -1);
    const float bog = s.ore_at(107, 81);
    CHECK(bog < 0.5f);   // skjult forekomst teller ikke
    // Skjerp langt unna: ingenting funnet
    const int far = make_done(s, "skjerp", 80, 110, 0);
    CHECK(far >= 0);
    bool empty = false;
    for (const Event& e : s.take_events()) empty = empty || (e.kind == EventKind::ProspectEmpty && e.a == far);
    CHECK(empty && !s.deposit_known(0));
    // Skjerp som folk bygger selv nær sporene
    const auto [x, y] = find_place(s, k, 98, 82);
    CHECK(x >= 0);
    s.command_place(k, x, y);
    bool found = false;
    for (int t = 0; t < 6000 && !found; ++t) {
        s.step();
        for (const Event& e : s.take_events()) found = found || (e.kind == EventKind::Discovery && e.a == 0);
    }
    CHECK(found && s.deposit_known(0) && s.deposit_hints().empty());
    CHECK(std::abs(s.ore_at(107, 81) - 0.8f) < 1e-5f);
    // Lagring tar med funnet
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->deposit_known(0) && l->state_hash() == s.state_hash());
    std::printf("prospektering: skjerp langt unna tomt, nær sporene funnet\n");
}

// M34: naust ved sjøen – båtene finner banken etter noen turer og får mer fisk; skreien om vinteren
// ---- M38: datterbygd og skipsfart -----------------------------------------------------------
// SPEK-M72 0.1: søsken uten levende foreldre er fortsatt nær slekt etter flyttingen til en datterbygd
static void test_daughter_kin() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(30);
    int pairs = 0;
    for (uint64_t seed : {5, 9, 14, 21, 33}) {
        Settlement mother(vp, d, default_building_types(), seed, p);
        CHECK(mother.start(80, 80));
        mother.set_place(1000);
        // Alle barn blir voksne foreldreløse
        std::vector<int> kids, old;
        for (const Person& q : mother.people()) (q.mother >= 0 ? kids : old).push_back(q.id);
        for (int k : kids) mother.debug_set_age(k, 20);
        for (int o : old)
            if (!mother.people()[o].children.empty()) mother.kill(o, DeathCause::Hunger);
        std::vector<Person> before = mother.people();
        Founders f = mother.send_settlers(12, 0);
        CHECK(!f.people.empty());
        std::vector<int> from(f.people.size(), -1);   // den nye id-en → den gamle
        for (const Person& q : f.people)
            for (const Person& b : before)
                if (!b.dead && b.first_name == q.first_name && b.patronym == q.patronym && b.birth_tick - mother.tick() == q.birth_tick)
                    from[q.id] = b.id;
        Settlement daughter(vp, d, default_building_types(), seed + 1, p);
        daughter.set_start_founders(f);
        CHECK(daughter.start(30, 60));
        daughter.set_place(2000);
        for (size_t a = 0; a < from.size(); ++a)
            for (size_t b = 0; b < from.size(); ++b) {
                CHECK(from[a] >= 0 && from[b] >= 0);
                if (from[a] < 0 || from[b] < 0) continue;
                CHECK(daughter.close_kin(static_cast<int>(a), static_cast<int>(b)) == close_kin(before, from[a], from[b]));
                pairs += a < b && close_kin(before, from[a], from[b]);
            }
        // Slektskapet overlever lagring
        const auto bytes = daughter.save();
        std::string err;
        auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l != nullptr);
        if (!l) continue;
        CHECK(l->state_hash() == daughter.state_hash() && l->place() == 2000);
        for (size_t a = 0; a < from.size(); ++a)
            for (size_t b = 0; b < from.size(); ++b)
                CHECK(l->close_kin(static_cast<int>(a), static_cast<int>(b)) == daughter.close_kin(static_cast<int>(a), static_cast<int>(b)));
    }
    std::printf("datterbygd: %d par foreldreløse søsken er fortsatt nær slekt\n", pairs);
    CHECK(pairs > 0);
}

// SPEK-M72 0.2: all mat kan sendes med skipet
static void test_ship_food() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(20);
    p.start_goods = {};
    Settlement a(vp, d, default_building_types(), 5, p), b(vp, d, default_building_types(), 6, p);
    CHECK(a.start(80, 80) && b.start(80, 80));
    CHECK(make_done(a, "naust", 6, 50, 0) >= 0 && make_done(b, "naust", 6, 50, 0) >= 0);
    for (Good g : kFoodGoods) a.debug_add(0, g, 20);
    const auto plan = ship_plan(a, b, 100000, 1);
    for (Good g : kFoodGoods) {
        bool found = false;
        for (auto& q : plan) found = found || q.first == g;
        CHECK(found);
    }
}

// Hver vare må være vurdert i varelistene. Ny vare: bygget stopper her til den har en rad, og testen feiler til
// listene i koden (kShipGoods i ship_plan, kKeep i market_state, freight i default_goods og kShopGoods) sier det samme
struct GoodRow {
    Good good;
    bool ships;      // går med skipet mellom spillerens egne bygder
    bool villages;   // kjøpes og selges av de styrte bygdene
    bool shop;       // bare hos kjøpmannen
    Freight freight;
};
static constexpr GoodRow kGoodTable[] = {
    {Good::Timber, true, true, false, Freight::Hand},     {Good::Firewood, true, false, false, Freight::Hand},
    {Good::Grain, true, true, false, Freight::Hand},      {Good::Stone, true, true, false, Freight::Hand},
    {Good::Hay, false, false, false, Freight::Hand},      {Good::Cheese, true, true, false, Freight::Hand},
    {Good::Grass, false, false, false, Freight::Hand},    {Good::Fish, true, true, false, Freight::Hand},
    {Good::Flour, true, true, false, Freight::Hand},      {Good::Planks, true, true, false, Freight::Hand},
    {Good::Ore, false, false, false, Freight::Hand},      {Good::Iron, true, true, false, Freight::Hand},
    {Good::Meat, true, true, false, Freight::Hand},       {Good::Flax, false, true, false, Freight::Hand},
    {Good::Clothes, true, true, false, Freight::Hand},    {Good::Wool, false, true, false, Freight::Hand},
    {Good::Hide, false, true, false, Freight::Hand},      {Good::Glass, false, false, true, Freight::Hand},
    {Good::Stove, false, false, true, Freight::Cart},     {Good::Mower, false, false, true, Freight::Cart},
    {Good::Potato, true, true, false, Freight::Hand},     {Good::Stockfish, true, true, false, Freight::Hand},
    {Good::Charcoal, false, true, false, Freight::Hand},  {Good::Tar, false, true, false, Freight::Hand},
    {Good::Dog, false, false, true, Freight::Walk},       {Good::Cart, false, false, false, Freight::Roll},
    {Good::PackSaddle, false, false, false, Freight::Hand}, {Good::HorseRake, false, false, true, Freight::Cart},
    {Good::Plough, false, false, true, Freight::Pack},    {Good::Thresher, false, false, true, Freight::Cart},
    {Good::HandTools, false, false, false, Freight::Hand}, {Good::Horseshoes, false, false, false, Freight::Hand},
};
static_assert(sizeof(kGoodTable) / sizeof(kGoodTable[0]) == kGoodCount, "ny vare: skriv en rad i kGoodTable");

static void test_goods_lists() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(20);
    p.start_goods = {};
    p.hunger_days = SettlementParams().hunger_days;   // styreren kjøper mat etter det folk spiser
    Settlement full(vp, d, default_building_types(), 5, p), empty(vp, d, default_building_types(), 6, p);
    CHECK(full.start(80, 80) && empty.start(80, 80));
    CHECK(make_done(full, "naust", 6, 50, 0) >= 0 && make_done(empty, "naust", 6, 50, 0) >= 0);
    for (int k = 0; k < kGoodCount; ++k) full.debug_add(0, static_cast<Good>(k), 20);
    const auto plan = ship_plan(full, empty, 100000, 1);
    const VillageMarket m = empty.market_state();
    for (int k = 0; k < kGoodCount; ++k) {
        const GoodRow& r = kGoodTable[k];
        const GoodType& t = default_goods()[k];
        const bool ships = std::any_of(plan.begin(), plan.end(), [&](auto& q) { return q.first == r.good; });
        const bool shop = std::find(std::begin(kShopGoods), std::end(kShopGoods), r.good) != std::end(kShopGoods);
        const bool ok = gi(r.good) == k && ships == r.ships && (m.demand[k] > 0) == r.villages && shop == r.shop && t.freight == r.freight;
        if (!ok) std::printf("varelista: %s (skip %d, bygder %d, kjøpmann %d, frakt %d)\n", t.name.c_str(), ships, m.demand[k] > 0, shop, static_cast<int>(t.freight));
        CHECK(ok);
    }
}

static void test_daughter() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(20);
    p.start_goods = {60, 40, 900};
    Settlement mother(vp, d, default_building_types(), 5, p);
    CHECK(mother.start(80, 80));
    for (int i = 0; i < 50; ++i) mother.step();
    CHECK(mother.alive_count() == 20);
    CHECK(mother.daughter_problem(true, false) == 0);
    CHECK(mother.daughter_problem(false, false) == 2);
    CHECK(mother.daughter_problem(false, true) == 3);   // ikke naust
    const int64_t grain0 = mother.stock_in_stores(Good::Grain);
    Founders f = mother.send_settlers(p.daughter_settlers, p.daughter_keep);
    const int sent = static_cast<int>(f.people.size());
    CHECK(sent >= p.daughter_settlers && mother.alive_count() == 20 - sent && mother.alive_count() >= p.daughter_keep);
    bool left_event = false;
    for (const Event& e : mother.take_events()) left_event = left_event || (e.kind == EventKind::SettlersLeft && e.a == sent);
    CHECK(left_event);
    // Familiene henger sammen i den nye bygda
    for (const Person& q : f.people) {
        CHECK(q.id >= 0 && q.id < sent && !q.dead && q.household >= 0 && q.household < static_cast<int>(f.households.size()));
        if (q.partner >= 0) CHECK(f.people[q.partner].partner == q.id);
        for (int c : q.children) CHECK(f.people[c].mother == q.id || f.people[c].father == q.id);
    }
    // Morbygda betaler startlageret
    Goods goods{};
    goods[gi(Good::Grain)] = mother.take_from_stores(Good::Grain, 100);
    CHECK(goods[gi(Good::Grain)] == 100 && mother.stock_in_stores(Good::Grain) == grain0 - 100);
    CHECK(mother.books_ok());
    Settlement daughter(vp, d, default_building_types(), 9, p);
    daughter.set_start_founders(f);
    daughter.set_start_goods(goods);
    daughter.set_start_cows(0);
    CHECK(daughter.start(30, 60));
    CHECK(daughter.alive_count() == sent && daughter.stock_in_stores(Good::Grain) == 100);
    for (int i = 0; i < 200; ++i) { daughter.step(); mother.step(); }
    CHECK(daughter.books_ok() && mother.books_ok());
    // Skipet: bare mellom bygder med naust
    CHECK(ship_plan(mother, daughter, 60, 5).empty());
    const int nm = make_done(mother, "naust", 6, 50, 0), nd = make_done(daughter, "naust", 6, 70, 0);
    CHECK(nm >= 0 && nd >= 0);
    CHECK(mother.has_harbour() && daughter.has_harbour());
    CHECK(mother.daughter_problem(false, true) == 1);   // nå for få igjen til enda en datterbygd
    const auto plan = ship_plan(mother, daughter, 60, 5);
    CHECK(!plan.empty() && plan[0].first == Good::Grain);   // mor har mer korn per innbygger
    int planned = 0;
    for (auto& pr : plan) planned += pr.second;
    CHECK(planned <= 60);
    const int64_t dg = daughter.stock_in_stores(Good::Grain);
    // M73: planen bæres til naustet; skipet tar det som ligger der og setter det i land ved det andre naustet
    mother.set_place(100);
    daughter.set_place(200);
    CHECK(ship_between(mother, daughter) == 0);
    plan_ship(mother, daughter, 60, 5);
    CHECK(mother.ship_planned(Good::Grain) == plan[0].second && mother.ship_loaded(Good::Grain) == 0);
    for (int i = 0; i < 66 * 16; ++i) mother.step();   // naustet ligger 75 ruter unna
    CHECK(mother.buildings()[nm].cargo_out[gi(Good::Grain)] == plan[0].second && mother.books_ok());
    {
        const auto mid = mother.save();
        std::string why;
        auto same = Settlement::load(vp, d, default_building_types(), p, mid.data(), mid.size(), &why);
        CHECK(same != nullptr && same->state_hash() == mother.state_hash() && same->ship_planned(Good::Grain) == plan[0].second);
    }
    const int moved = ship_between(mother, daughter);
    CHECK(moved == planned && mother.ship_planned(Good::Grain) == 0);
    CHECK(daughter.buildings()[nd].cargo_in[gi(Good::Grain)] == plan[0].second && daughter.stock_in_stores(Good::Grain) == dg);
    for (int i = 0; i < 66 * 12; ++i) daughter.step();
    CHECK(daughter.stock_in_stores(Good::Grain) == dg + plan[0].second);
    bool sent_ev = false, arrived_ev = false;
    for (const Event& e : mother.take_events()) sent_ev = sent_ev || e.kind == EventKind::ShipSent;
    for (const Event& e : daughter.take_events()) arrived_ev = arrived_ev || e.kind == EventKind::ShipArrived;
    CHECK(sent_ev && arrived_ev && mother.books_ok() && daughter.books_ok());
    CHECK(ship_plan(daughter, mother, 60, 5).empty() || ship_plan(daughter, mother, 60, 5)[0].first != Good::Grain);
    std::printf("datterbygd: %d flyttet, skipet tok %d varer\n", sent, moved);
    // Lagring av datterbygda
    const auto bytes = daughter.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->state_hash() == daughter.state_hash());
}

// M73: driftekaren kommer 12 dager etter bestillingen, går til fjøset og får kornet når han er framme
static void test_drover() {
    PeopleData d = test_people_data();
    const auto vp = mild_valley();
    SettlementParams p = barn_params();
    p.drover_days = 12;
    Settlement s(vp, d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = barn_at(s, 0);
    CHECK(b >= 0 && s.buy_cow_problem(b) == 0);
    if (b < 0) return;
    run_to_day(s, s.day_of_year() + 1);
    const int cows = s.buildings()[b].cows, room = s.cows_capacity_of(s.buildings()[b]) - cows;
    CHECK(room >= 2);
    const int64_t used = s.consumed(Good::Grain);
    s.command_buy_cow(b);
    s.command_buy_cow(b);
    s.step();
    CHECK(s.ordered_animals(b) == 2 && s.buildings()[b].cows == cows && s.consumed(Good::Grain) == used && s.drover_days_left() == 12);
    const int day0 = s.day_number_now();
    int seen = -1, came = -1, tiles = 0;
    bool loaded_ok = false;
    s.take_events();
    for (int t = 0; t < 66 * 60 && came < 0; ++t) {
        s.step();
        if (s.drover_tile() >= 0) {
            if (seen < 0) {
                seen = s.day_number_now() - day0;
                const auto bytes = s.save();
                std::string err;
                auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
                CHECK(l != nullptr && l->state_hash() == s.state_hash());
                if (l) {
                    for (int k = 0; k < 66 * 12; ++k) l->step();
                    loaded_ok = l->buildings()[b].cows == cows + 2 && l->books_ok();
                }
            }
            ++tiles;
        }
        for (const Event& e : s.take_events()) if (e.kind == EventKind::AnimalsCame && e.a == 0 && e.b == 2) came = s.day_number_now() - day0;
    }
    std::printf("driftekaren: ved kanten etter %d dager, i fjøset etter %d (%d tick i dalen)\n", seen, came, tiles);
    CHECK(seen >= 4 && seen < 12 && came >= 9 && came <= 15 && tiles > 60 && loaded_ok);
    CHECK(s.buildings()[b].cows == cows + 2 && s.consumed(Good::Grain) == used + 2 * p.cow_price && s.ordered_animals(b) == 0 && s.books_ok());
    // Kornet er borte når han kommer: han tar dyret med igjen
    const int b2 = make_done(s, "fjos", s.origin_x() + 14, s.origin_y() + 16, 0);
    CHECK(b2 >= 0 && s.buy_cow_problem(b2) == 0);
    if (b2 < 0) return;
    s.command_buy_cow(b2);
    s.step();
    s.take_from_stores(Good::Grain, 1 << 20);
    const int before = s.buildings()[b2].cows;
    bool back = false;
    for (int t = 0; t < 66 * 40; ++t) {
        s.step();
        for (const Event& e : s.take_events()) back = back || (e.kind == EventKind::AnimalsCame && e.b == -1);
    }
    CHECK(back && s.buildings()[b2].cows <= before && s.ordered_animals(b2) == 0);
}

// M73: lasset nybyggerne har med over land
static void test_daughter_load() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(20);
    p.start_goods = {60, 100, 800};
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int stall = make_done(s, "stall", 86, 104, 0);
    CHECK(stall >= 0 && s.daughter_room(4, true) == 160);
    s.command_buy_cow(stall);
    s.command_buy_cow(stall);
    s.step();
    s.receive_ship(Good::PackSaddle, 1);
    s.receive_ship(Good::Cart, 1);
    CHECK(s.daughter_room(4, false) == 185 && s.daughter_room(4, true) == 265);   // kjerra trenger vei
    const Goods land = s.take_daughter_goods(6, 4, false, false);
    int load = 0;
    for (int k = 0; k < kGoodCount; ++k) load += land[k] * s.load_of(static_cast<Good>(k));
    std::printf("datterbygd over land: %d korn, %d ved, %d tømmer, last %d av 185\n", land[gi(Good::Grain)], land[gi(Good::Firewood)], land[gi(Good::Timber)], load);
    // Mat først, så tømmer til hogsten, så ved til lasset er fullt
    CHECK(load <= 185 && load > 180 && land[gi(Good::Grain)] == 84 && land[gi(Good::Timber)] >= 12 && land[gi(Good::Firewood)] > 0);
    const Goods sea = s.take_daughter_goods(6, 4, true, false);
    CHECK(sea[gi(Good::Grain)] == 300 && sea[gi(Good::Firewood)] == 40 && sea[gi(Good::Timber)] == 30 && s.books_ok());
}

// ---- M39: handel med nabolandet --------------------------------------------------------------
static void test_trade() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int k = s.type_index("handelsbu");
    CHECK(k == 31 && s.building_types()[k].trade);
    CHECK(!s.trade_ok(k, 80, 80) && s.trade_ok(k, 5, 50) && !s.trade_ok(k, 7, 50));   // bare ved sjøen
    CHECK(s.goods()[gi(Good::Iron)].value == 8.f && s.goods()[gi(Good::Grain)].value == 1.f);
    // Prisene etter forholdet
    CHECK(std::abs(s.trade_sell_price(Good::Grain) - 0.4f) < 1e-4f && std::abs(s.trade_buy_price(Good::Iron) - 12.8f) < 1e-3f);
    // Ingen handelsbu: kjøpmannen kommer ikke
    s.command_set_trade(gi(Good::Grain), kTradeSell, 400);
    s.command_set_trade(gi(Good::Iron), kTradeBuy, 10);
    s.command_set_trade(gi(Good::Grass), kTradeSell, 0);   // gras kan ikke handles
    s.step();
    CHECK(s.trade_mode(Good::Grain) == kTradeSell && s.trade_level(Good::Iron) == 10 && s.trade_mode(Good::Grass) == kTradeOff);
    const int post = make_done(s, "handelsbu", 6, 50, 0);
    CHECK(post >= 0 && s.trade_post() == post);
    const int64_t grain0 = s.stock_in_stores(Good::Grain);
    s.merchant_visit();   // M73: ingenting er båret til bua ennå, så ingenting er solgt
    CHECK(s.stock_in_stores(Good::Grain) == grain0 && s.trade_credit() == 0.f && s.trade_visits() == 1);
    s.debug_add_cargo(post, Good::Grain, 120, true);
    s.merchant_visit();
    // 120 korn solgt for 0,4 = 48 tilgode; jern koster 12,8 → 3 jern
    CHECK(s.stock_in_stores(Good::Grain) == grain0 && s.buildings()[post].cargo_out[gi(Good::Grain)] == 0);
    CHECK(s.stock_in_stores(Good::Iron) == 0 && s.buildings()[post].cargo_in[gi(Good::Iron)] == 3);   // M73: ligger ved bua
    CHECK(!s.demolish_block_reason(post).empty());
    CHECK(std::abs(s.trade_credit() - (48.f - 3 * 12.8f)) < 1e-3f);
    CHECK(s.trade_relation() > 0.f && s.trade_visits() == 2 && s.books_ok());
    // v0.99: statistikken – solgt, kjøpt, penger inn og ut; kjøpt jern er ikke laget i bygda
    CHECK(s.trade_sold(Good::Grain) == 120 && s.trade_bought(Good::Iron) == 3 && s.trade_bought(Good::Grain) == 0);
    CHECK(std::abs(s.trade_income() - 48.f) < 1e-3f && std::abs(s.trade_spent() - 3 * 12.8f) < 1e-3f);
    CHECK(s.made(Good::Iron) == 0 && s.produced(Good::Iron) == 3);
    bool ev = false;
    for (const Event& e : s.take_events()) ev = ev || (e.kind == EventKind::MerchantCame && e.a == 120 && e.b == 3);
    CHECK(ev);
    // Kjøpmannen kommer av seg selv i sesongen (hver 20. dag fra dag 90)
    CHECK(s.next_merchant_day() == 90);
    int visits = 0;
    for (int64_t t = 0; t < kTicksPerYear; ++t) {
        s.step();
        for (const Event& e : s.take_events()) visits += e.kind == EventKind::MerchantCame;
    }
    CHECK(visits == 11);   // dag 90, 110, …, 290
    CHECK(s.trade_relation() > 5.f && s.books_ok());
    std::printf("handel: %d besøk, forhold %.1f, tilgode %.1f, jern %lld\n", s.trade_visits(), s.trade_relation(),
                s.trade_credit(), static_cast<long long>(s.stock_in_stores(Good::Iron)));
    // Lagring
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->state_hash() == s.state_hash() && l->trade_mode(Good::Grain) == kTradeSell && l->trade_visits() == s.trade_visits());
    if (l) CHECK(l->trade_sold(Good::Grain) == s.trade_sold(Good::Grain) && l->trade_income() == s.trade_income() &&
                 l->trade_spent() == s.trade_spent() && l->trade_bought(Good::Iron) == s.trade_bought(Good::Iron));
}

// ---- M40: klasser, kirke og bygdelov ---------------------------------------------------------
static int mood_part(const Settlement& s, int id, MoodReason r) {
    int v = 0;
    for (const MoodPart& m : s.mood_parts(id)) if (m.reason == r) v += m.value;
    return v;
}

// ---- M42: bord til finere bygg, glass, ovn, slåmaskin og hester for penger ------------------------
// ---- Feilliste: lagring fra en eldre dalgenerator (trær i vannet) ----------------------------------
static void test_stale_valley() {
    PeopleData d = test_people_data();
    Valley v1 = make_test_valley(160, 160);
    for (int y = 40; y < 60; ++y)
        for (int x = 100; x < 120; ++x) v1.objects(x, y) = make_object(kOConifer, 2);   // skog
    SettlementParams p = calm_params(8);
    const auto vp1 = share(v1);
    Settlement s(vp1, d, default_building_types(), 3, p);
    CHECK(s.start(80, 80));
    for (int t = 0; t < 200; ++t) s.step();
    const auto bytes = s.save();
    std::string err;
    auto same = Settlement::load(vp1, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(same != nullptr && !same->rebased());
    if (same) CHECK(same->state_hash() == s.state_hash());
    // Dalen lages nå med en innsjø der skogen stod: trærne og veikartet bygges opp på nytt
    Valley v2 = v1;
    for (int y = 40; y < 60; ++y)
        for (int x = 100; x < 120; ++x) { v2.lake(x, y) = 1; v2.ground(x, y) = kGLake; v2.objects(x, y) = 0; }
    auto moved = Settlement::load(share(v2), d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(moved != nullptr && moved->rebased());
    if (!moved) return;
    int trees_in_lake = 0;
    for (int y = 40; y < 60; ++y)
        for (int x = 100; x < 120; ++x) trees_in_lake += moved->objects()(x, y) != 0 || moved->passable(x, y);
    CHECK(trees_in_lake == 0);
    for (int t = 0; t < 200; ++t) moved->step();
    CHECK(moved->books_ok() && moved->alive_count() > 0);
    std::printf("gammel dal: lastet på nytt, %d trær eller veier i innsjøen\n", trees_in_lake);
}

static void test_home() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    Settlement s(vp, d, default_building_types(), 7, p);
    CHECK(s.start(80, 80));
    CHECK(s.goods().size() == 32 && s.goods()[gi(Good::Stove)].id == "ovn" && s.goods()[gi(Good::Mower)].value == 50.f);
    const int k = s.type_index("vaningshus");
    CHECK(k == 33 && s.building_types()[k].fine && s.building_types()[k].housing > 0);
    // Bord: våningshuset er alltid bordkledd, kirka trenger bord, handelsbua ikke (v1.05)
    CHECK(s.build_cost(k, 4, 4, 0).planks == 16 && s.build_cost(k, 4, 4, kOptFloors).planks == 32);
    CHECK(s.build_cost(s.type_index("kirke"), -1, -1, 0).planks == 30 && s.build_cost(s.type_index("kirke"), -1, -1, 0).timber == 40);
    CHECK(s.build_cost(s.type_index("handelsbu"), -1, -1, 0).planks == 0 && s.build_cost(s.type_index("kirke"), -1, -1, 0).planks > 0);
    CHECK(s.build_cost(s.type_index("tommerhus"), -1, -1, 0).planks == 0);   // laftet hus: bare tømmer
    // Glass og ovn bæres til husene og settes inn (M73: ovnen på slede, uten vei)
    const int stall0 = make_done(s, "stall", 86, 104, 0);
    s.command_buy_cow(stall0);
    s.step();
    s.debug_set_snow(1.f);
    const int house = make_done(s, "tommerhus", 86, 80, 0);
    CHECK(house >= 0);
    if (house < 0) return;
    const float burn0 = s.burn_factor(s.buildings()[house]);
    CHECK(s.glass_need(s.buildings()[house]) == 3);
    s.receive_ship(Good::Glass, 5);
    s.receive_ship(Good::Stove, 1);
    for (int t = 0; t < 1500; ++t) s.step();
    CHECK(s.buildings()[house].glass == 3 && !s.buildings()[house].stove);   // bar mark uten vei: ovnen blir på lageret
    for (int t = 0; t < 4000 && !s.buildings()[house].stove; ++t) { s.debug_set_snow(40.f); s.step(); }
    s.debug_set_snow(0.f);
    const Building& h = s.buildings()[house];
    CHECK(h.glass == 3 && h.stove && h.glass_reserved == 0 && h.stove_reserved == 0);
    CHECK(s.stock_in_stores(Good::Glass) == 2 && s.stock_in_stores(Good::Stove) == 0 && s.books_ok());
    CHECK(std::abs(s.burn_factor(h) - burn0 * 0.85f * 0.7f) < 1e-4f);
    int resident = -1;
    for (size_t i = 0; i < s.people().size(); ++i)
        if (!s.people()[i].dead && s.house_of(s.people()[i].household) == house) resident = static_cast<int>(i);
    CHECK(resident >= 0);
    if (resident >= 0) {
        CHECK(mood_part(s, resident, MoodReason::Windows) == 3 && mood_part(s, resident, MoodReason::Smoke) == 0);
        CHECK(!s.house_smoky(s.people()[resident].household));
    }
    // Penger: salg gir daler, bestilte hester kommer med kjøpmannen når pengene rekker
    const int shop = make_done(s, "handelsbu", 6, 50, 0);
    CHECK(shop >= 0);
    const int stall = make_done(s, "stall", 86, 92, 0);
    CHECK(stall >= 0);
    s.command_set_trade(gi(Good::Grain), kTradeSell, 0);
    s.command_set_horse_order(2);
    s.step();
    CHECK(s.horse_order() == 2 && std::abs(s.horse_buy_price() - 80.f) < 1e-3f);
    s.debug_add_cargo(shop, Good::Grain, 120, true);   // M73: varene må ligge ved bua
    s.merchant_visit();   // 48 daler: for lite
    CHECK(s.animals_total(Animal::Horse) == 1 && s.horse_order() == 2);   // den ene er kjøpt over
    s.debug_add_cargo(shop, Good::Grain, 120, true);
    s.merchant_visit();   // 96 daler: nok til én hest, men uten kai kommer den ikke sjøveien (M73)
    CHECK(s.animals_total(Animal::Horse) == 1 && s.horse_order() == 2 && s.trade_credit() > 80.f);
    s.debug_deliver_horses();
    CHECK(s.animals_total(Animal::Horse) == 2 && s.horse_order() == 1 && s.trade_credit() < 80.f);
    bool came = false;
    for (const Event& e : s.take_events()) came = came || (e.kind == EventKind::HorsesCame && e.a == 1);
    CHECK(came && s.books_ok());
    // Slåmaskin: to hester, tre maskiner → to i bruk
    CHECK(s.mowers_in_use() == 0);
    s.receive_ship(Good::Mower, 3);
    CHECK(s.mowers_in_use() == 2);
    std::printf("hjem: glass %d, ovn %d, ved ×%.2f, hester %d, daler %.1f\n", h.glass, h.stove ? 1 : 0,
                s.burn_factor(h) / burn0, s.animals_total(Animal::Horse), s.trade_credit());
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->state_hash() == s.state_hash() && l->horse_order() == 1 && l->buildings()[house].stove);
}

static void test_politics() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(200, 200));
    SettlementParams p = calm_params(12);
    p.start_goods = {200, 40, 900, 60};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(100, 100));
    const int k = s.type_index("kirke");
    CHECK(k == 32 && s.building_types()[k].church && s.building_types()[k].cost_stone == 20);
    // Uten hus er alle husmenn; med eget hus bonde
    CHECK(s.household_class(0) == HouseholdClass::Cottar);
    const int house = make_done(s, "tommerhus", 106, 100, 0);
    CHECK(house >= 0);
    for (int i = 0; i < 5; ++i) s.step();
    int farmers = 0;
    for (size_t h = 0; h < s.households().size(); ++h) farmers += s.household_class(static_cast<int>(h)) == HouseholdClass::Farmer;
    CHECK(farmers >= 1);
    // Kirken: +8 for dem som bor nær
    CHECK(!s.has_church() && mood_part(s, 0, MoodReason::Church) == 0);
    const int church = make_done(s, "kirke", 96, 92, 0);
    CHECK(church >= 0 && s.has_church());
    CHECK(s.near_church(0) && mood_part(s, 0, MoodReason::Church) == 8);
    // Fattigkasse: husmenn +8, bønder −3
    s.command_set_policy(static_cast<int>(Policy::PoorRelief));
    s.step();
    CHECK(s.policy() == Policy::PoorRelief);
    int farmer = -1, cottar = -1;
    for (const Person& q : s.people()) {
        if (q.dead) continue;
        if (s.household_class(q.household) == HouseholdClass::Farmer) farmer = q.id; else cottar = q.id;
    }
    CHECK(farmer >= 0 && cottar >= 0);
    CHECK(mood_part(s, farmer, MoodReason::Policy) == -3 && mood_part(s, cottar, MoodReason::Policy) == 8);
    // Kirkeplikt: +12 nær kirken
    s.command_set_policy(static_cast<int>(Policy::ChurchDuty));
    s.step();
    CHECK(mood_part(s, 0, MoodReason::Church) == 12);
    // Dugnad: −4 for alle, og bygging går raskere
    s.command_set_policy(static_cast<int>(Policy::Dugnad));
    s.step();
    CHECK(mood_part(s, farmer, MoodReason::Policy) == -4 && mood_part(s, cottar, MoodReason::Policy) == -4);
    bool set_ev = false;
    for (const Event& e : s.take_events()) set_ev = set_ev || (e.kind == EventKind::PolicySet && e.a == 1);
    CHECK(set_ev);
    // Tinget dag 170: under dugnad stemmer bare de fornøyde for
    const int support = s.policy_support();
    CHECK(support >= 0 && support <= 100);
    int held = 0, repealed = 0;
    for (int64_t t = 0; t < kTicksPerYear && (held + repealed) == 0; ++t) {
        s.step();
        for (const Event& e : s.take_events()) {
            held += e.kind == EventKind::TingHeld;
            repealed += e.kind == EventKind::PolicyRepealed;
        }
    }
    CHECK(held + repealed == 1);
    CHECK(repealed == 0 || s.policy() == Policy::None);
    std::printf("tinget: oppslutning %d %%, %s\n", support, repealed ? "opphevet" : "beholdt");
    // Lagring
    s.command_set_policy(static_cast<int>(Policy::PoorRelief));
    s.step();
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) CHECK(l->policy() == Policy::PoorRelief && l->state_hash() == s.state_hash());
}

// Dugnad gjør byggingen raskere: samme bygg, med og uten
static void test_dugnad_speed() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    int64_t done_tick[2] = {-1, -1};
    for (int run = 0; run < 2; ++run) {
        SettlementParams p = calm_params(10);
        p.start_goods = {200, 40, 900, 60};
        Settlement s(vp, d, default_building_types(), 5, p);
        CHECK(s.start(80, 80));
        if (run == 1) s.command_set_policy(static_cast<int>(Policy::Dugnad));
        s.command_place(s.type_index("vedskjul"), 90, 80);
        for (int t = 0; t < 20000 && done_tick[run] < 0; ++t) {
            s.step();
            const int b = s.building_at(90, 80);
            if (b >= 0 && s.buildings()[b].state == BuildingState::Done) done_tick[run] = s.tick();
        }
    }
    std::printf("dugnad: ferdig %lld uten, %lld med\n", static_cast<long long>(done_tick[0]), static_cast<long long>(done_tick[1]));
    CHECK(done_tick[0] > 0 && done_tick[1] > 0 && done_tick[1] < done_tick[0]);
}

static void test_boats() {
    PeopleData d = test_people_data();
    Valley v = fish_valley();
    v.bank_quality = 0.8f;
    v.skrei_quality = 0.5f;
    const auto vp = share(std::move(v));
    SettlementParams p = calm_params(10);
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int k = s.type_index("naust");
    CHECK(k == 27 && s.building_types()[k].boat && s.building_types()[k].fishery);
    CHECK(!s.fishery_ok(k, 97, 82));         // innsjøen er ikke sjøen
    CHECK(s.fishery_ok(k, 6, 50));
    CHECK(s.boat_catch() == 1 && !s.bank_found());
    const int b = make_done(s, "naust", 6, 50, 2);
    CHECK(b >= 0);
    if (b < 0) return;
    bool found_event = false;
    for (int t = 0; t < 3000; ++t) {
        s.step();
        for (const Event& e : s.take_events()) found_event = found_event || (e.kind == EventKind::BankFound && e.a == 80);
    }
    std::printf("naust: %d turer, %lld fisk, bank funnet %d, fangst per tur %d\n", s.boat_trips(),
                static_cast<long long>(s.produced(Good::Fish)), s.bank_found() ? 1 : 0, s.boat_catch());
    CHECK(s.boat_trips() >= 4 && s.bank_found() && found_event);
    CHECK(s.boat_catch() == 3);              // 1 + 3 × 0,8 = 3,4 → 3
    CHECK(s.produced(Good::Fish) > s.boat_trips());
    CHECK(s.books_ok());
    // Skreisesongen: dag 300 og utover
    const int64_t year = s.tick() / kTicksPerYear + 1;
    s.debug_set_tick(year * kTicksPerYear + static_cast<int64_t>(310.0 * kTicksPerYear / 365.0));
    CHECK(s.skrei_season() && s.boat_catch() == 5);   // 1 + 2,4 + 2 = 5,4 → 5
    // Lagring tar med båtene
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->bank_found() && l->boat_trips() == s.boat_trips() && l->state_hash() == s.state_hash());
}

// M35: geit, gris og hest – kjøp, fødsler, geitemelk, hestene på åkeren og høstslakt når høyet ikke rekker
static void test_more_animals() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.slaughter_day = 195;
    p.start_cows = 0;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const auto& t = s.building_types();
    const int kg = s.type_index("geitefjos"), kp = s.type_index("grisehus"), kh = s.type_index("stall");
    CHECK(kg == 28 && kp == 29 && kh == 30);
    CHECK(t[kg].animal == Animal::Goat && t[kp].animal == Animal::Pig && t[kh].animal == Animal::Horse && !t[kg].sheep);
    CHECK(t[kg].stack_good() == Good::Cheese && t[25].stack_good() == Good::Wool);
    const int ox = s.origin_x(), oy = s.origin_y();
    const int pig = make_done(s, "grisehus", ox + 14, oy, 0);
    const int goat = make_done(s, "geitefjos", ox + 14, oy + 8, 1);
    const int horse = make_done(s, "stall", ox - 16, oy, 0);
    CHECK(pig >= 0 && goat >= 0 && horse >= 0);
    if (pig < 0 || goat < 0 || horse < 0) return;
    const int64_t grain0 = s.stock_totals()[gi(Good::Grain)];
    for (int i = 0; i < 4; ++i) { s.command_buy_cow(pig); s.step(); }
    for (int i = 0; i < 3; ++i) { s.command_buy_cow(goat); s.step(); }
    for (int i = 0; i < 3; ++i) { s.command_buy_cow(horse); s.step(); }
    CHECK(s.animals_total(Animal::Pig) == 4 && s.animals_total(Animal::Goat) == 3 && s.animals_total(Animal::Horse) == 3);
    CHECK(s.cows_total() == 0 && s.sheep_total() == 0);
    CHECK(grain0 - s.stock_totals()[gi(Good::Grain)] >= 4 * 25 + 3 * 15 + 3 * 80 - 30);   // folk spiser litt korn i mellomtiden
    CHECK(std::abs(s.horse_bonus() - 0.3f) < 1e-5f);
    CHECK(std::abs(s.hay_need_per_day() - (4 * 0.3f + 3 * 0.4f + 3 * 1.f) * s.params().hay_per_cow_day) < 1e-4f);
    run_to_day(s, 61);
    CHECK(s.animals_total(Animal::Pig) == 10);     // 4 + 6 smågriser
    CHECK(s.animals_total(Animal::Goat) == 6);     // 3 + 3 kje
    CHECK(s.animals_total(Animal::Horse) == 3);    // 3 × 0,25 → ingen føll
    CHECK(std::abs(s.horse_bonus() - 0.3f) < 1e-5f);
    run_to_day(s, 120);
    CHECK(s.produced(Good::Cheese) > 0);           // geitemelk
    s.take_events();
    run_to_day(s, 196);
    // Ingen høy: grisene ned til 2, så geitene ned til 2; hestene slaktes aldri
    CHECK(s.animals_total(Animal::Pig) == 2 && s.animals_total(Animal::Goat) == 2 && s.animals_total(Animal::Horse) == 3);
    bool ev = false;
    for (const Event& e : s.take_events()) ev = ev || (e.kind == EventKind::Slaughtered && e.a == 12 && e.b == 8 * 3 + 4 * 2);
    std::printf("slakt: kjøtt %lld, skinn %lld, i lager %d kjøtt\n", static_cast<long long>(s.produced(Good::Meat)),
                static_cast<long long>(s.produced(Good::Hide)), s.stock_totals()[gi(Good::Meat)]);
    CHECK(ev && s.produced(Good::Meat) == 32 && s.produced(Good::Hide) == 4 && s.books_ok());
}

// M35: vevstua syr klær av skinn når den mangler lin og ull
static void test_hides_to_clothes() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {40, 40, 300};
    Settlement s(mild_valley(), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    int store = -1;
    for (const Building& b : s.buildings())
        if (s.building_types()[b.type].capacity_per_tile > 0 && store < 0) store = b.id;
    CHECK(store >= 0);
    if (store < 0) return;
    s.debug_add(store, Good::Hide, 12);
    const int v = make_done(s, "vevstue", 92, 80, 2);
    CHECK(v >= 0);
    if (v < 0) return;
    for (int t = 0; t < 2500; ++t) s.step();
    std::printf("vevstue: %lld klær av %lld skinn\n", static_cast<long long>(s.produced(Good::Clothes)),
                static_cast<long long>(s.consumed(Good::Hide)));
    CHECK(s.produced(Good::Clothes) >= 3 && s.consumed(Good::Hide) == s.produced(Good::Clothes) * 3 && s.books_ok());
}

// M36: farelagene for stormflo, jordskred og steinskred i syntetiske daler
static void test_new_hazard_maps() {
    {   // Hav i x < 10 (0 moh), landet stiger 0,4 m per rute: stormflo de første 7 rutene
        Valley v = make_test_valley(120, 120);
        for (int y = 0; y < 120; ++y)
            for (int x = 0; x < 120; ++x) {
                const bool sea = x < 10;
                v.height_m(x, y) = sea ? 0.f : 0.4f * (x - 9);
                if (sea) { v.ocean(x, y) = 1; v.ground(x, y) = kGOcean; }
            }
        compute_hazards(v);
        CHECK(v.surge_risk(10, 50) > 0.8f && v.surge_risk(14, 50) > 0.f && v.surge_risk(18, 50) == 0.f);
        CHECK(v.surge_risk(5, 50) == 0.f);   // havet selv
        float sl = 0, rk = 0;
        for (size_t i = 0; i < v.slide_risk.size(); ++i) { sl += v.slide_risk[i]; rk += v.rock_risk[i]; }
        CHECK(sl == 0.f && rk == 0.f);   // slakt: ingen skred
    }
    for (int rock = 0; rock < 2; ++rock) {   // Bratt li i nord (y < 30): morene (jordskred) eller berg (steinskred)
        Valley v = make_test_valley(120, 120);
        for (int y = 0; y < 120; ++y)
            for (int x = 0; x < 120; ++x) {
                const bool steep = y < 30;
                v.height_m(x, y) = steep ? 400.f - (rock ? 4.f : 1.8f) * y : (rock ? 280.f : 346.f) - 0.3f * (y - 30);
                v.slope(x, y) = steep ? (rock ? 1.3f : 0.6f) : 0.1f;
                v.ground(x, y) = steep ? (rock ? kGRock : kGMoraine) : kGMoraine;
            }
        compute_hazards(v);
        const GridF& g = rock ? v.rock_risk : v.slide_risk;
        const GridF& other = rock ? v.slide_risk : v.rock_risk;
        float below = 0, far = 0, oth = 0;
        for (int x = 0; x < 120; ++x) { below = std::max(below, g(x, 32)); far = std::max(far, g(x, 80)); }
        for (size_t i = 0; i < other.size(); ++i) oth += other[i];
        std::printf("%s: %.2f rett nedenfor lia\n", rock ? "steinskredfare" : "jordskredfare", below);
        CHECK(below > 0.3f && far == 0.f && oth == 0.f);
    }
    // Ekte dal: lagene finnes
    const Valley& r = valley42();
    CHECK(r.surge_risk.size() == r.height_m.size() && r.slide_risk.size() == r.height_m.size() && r.rock_risk.size() == r.height_m.size());
}

// M36: stormflo skader som flom (eget lag, flomvollen verner), jord- og steinskred tar bygg og meldes
static void test_new_hazards() {
    PeopleData d = test_people_data();
    Valley v = make_test_valley(160, 160);
    v.t_winter = GridF(160, 160, 2.f);
    v.surge_risk = GridF(160, 160, 0.f);
    v.slide_risk = GridF(160, 160, 0.f);
    v.rock_risk = GridF(160, 160, 0.f);
    for (int y = 0; y < 160; ++y)
        for (int x = 95; x < 115; ++x) { v.surge_risk(x, y) = 0.9f; v.slide_risk(x, y) = 0.9f; v.rock_risk(x, y) = 0.9f; }
    Settlement s(share(std::move(v)), d, default_building_types(), 21, SettlementParams{});
    CHECK(s.start(80, 80));
    const int type = s.type_index("tommerhus");
    const int house = make_done(s, "tommerhus", 100, 70, 0);
    CHECK(house >= 0);
    if (house < 0) return;
    const auto& bh = s.buildings()[house];
    const Settlement::Hazard hz = s.hazard_at(bh.x, bh.y, bh.w, bh.h);
    CHECK(hz.surge > 0.89f && hz.slide > 0.89f && hz.rock > 0.89f && hz.flood == 0.f);
    CHECK(s.overview().surge_exposed == 1 && s.overview().slide_exposed == 1 && s.overview().rock_exposed == 1);
    CHECK(s.guard_ok(s.type_index("flomvoll"), 100, 90) && s.guard_ok(s.type_index("skredvoll"), 100, 90));
    s.take_events();
    s.flood(1.f, false, 3);
    bool surge = false;
    for (const Event& e : s.take_events()) surge = surge || (e.kind == EventKind::StormSurge && e.a == 1);
    CHECK(surge && std::abs(s.buildings()[house].condition - 0.6f) < 1e-4f);
    // Skred: med treffsjanse 1 tas huset, og hendelsen kommer
    SettlementParams p;
    p.slide_hit = 2.f;
    p.rock_hit = 2.f;
    Settlement s2(share([] {
        Valley w = make_test_valley(160, 160);
        w.t_winter = GridF(160, 160, 2.f);
        w.slide_risk = GridF(160, 160, 0.f);
        w.rock_risk = GridF(160, 160, 0.f);
        for (int y = 0; y < 160; ++y)
            for (int x = 95; x < 115; ++x) { w.slide_risk(x, y) = 0.9f; w.rock_risk(x, y) = 0.9f; }
        return w;
    }()), d, default_building_types(), 21, p);
    CHECK(s2.start(80, 80));
    const int h2 = make_done(s2, "tommerhus", 100, 70, 0);
    const int h3 = make_done(s2, "tommerhus", 100, 100, 0);
    s2.take_events();
    s2.avalanche(4);
    s2.avalanche(5);
    int slides = 0, rocks = 0;
    for (const Event& e : s2.take_events()) {
        slides += e.kind == EventKind::Landslide;
        rocks += e.kind == EventKind::Rockfall;
    }
    CHECK(slides == 1 && rocks == 1);
    CHECK(s2.buildings()[h2].state == BuildingState::Removed && s2.buildings()[h3].state == BuildingState::Removed);
    CHECK(s2.books_ok());
    (void)type;
}

static void test_life_log() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_goods = {60, 0, 900, 0};
    const auto vp = share(forest_valley(160, 0.3, 4, 21));
    Settlement s(vp, d, default_building_types(), 24, p);
    CHECK(s.start(80, 80));
    const int hut = make_done(s, "tommerhogst", 70, 80, 0);
    s.command_set_workers(hut, 4);
    for (int t = 0; t < 3000; ++t) s.step();
    int felled = 0, timber = 0, arrived = 0, jobs = 0;
    float walked = 0;
    for (size_t i = 0; i < s.people().size(); ++i) {
        const PersonLog& lg = s.life_log(static_cast<int>(i));
        felled += lg.done[static_cast<int>(JobKind::Fell)];
        timber += lg.carried[gi(Good::Timber)];
        walked += lg.walked;
        for (const LifeEvent& e : lg.events) {
            arrived += e.kind == LifeKind::Arrived;
            jobs += e.kind == LifeKind::Workplace;
        }
    }
    std::printf("livshistorie: %d trær felt, %d stokker båret, %.0f ruter gått, %d ankomster, %d arbeidsplasser\n",
                felled, timber, walked, arrived, jobs);
    CHECK(felled > 0 && timber > 0 && walked > 100 && arrived == static_cast<int>(s.people().size()) && jobs >= 4);
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (l) {
        CHECK(l->state_hash() == s.state_hash());
        CHECK(l->life_log(0).done == s.life_log(0).done && l->life_log(0).carried == s.life_log(0).carried &&
              l->life_log(0).events.size() == s.life_log(0).events.size() && l->life_log(0).walked == s.life_log(0).walked);
    }
}

// M32: dominans, regionale frekvenser, mutasjoner, sykelig
static void test_gene_system() {
    PeopleData d = test_people_data();
    d.gene_allele_counts = {2, 2, 3};
    d.gene_trait = {0, -1, -1};
    d.gene_dominance = {kGeneDominant, kGeneRecessive, kGeneRanked};
    Genome g;
    g.genes = {{0, 1}, {0, 1}, {2, 1}};
    CHECK(gene_expressed(d, g, 0) && !gene_expressed(d, g, 1) && !gene_expressed(d, g, 2));
    CHECK(gene_phenotype(g, 2) == 1);
    // Frekvenser: regionen går foran genets egne
    d.gene_freq = {{}, {0.9f, 0.1f}, {}};
    d.gene_region_freq = {{}, {{}, {}, {}, {0.1f, 0.9f}}, {}};
    Pcg32 rng(5);
    int ones = 0, ones_r = 0;
    for (int i = 0; i < 4000; ++i) ones += draw_allele(d, 1, rng);
    d.region = 3;
    for (int i = 0; i < 4000; ++i) ones_r += draw_allele(d, 1, rng);
    std::printf("gener: andel «a» %.2f uten region, %.2f på Nordkysten\n", ones / 4000.0, ones_r / 4000.0);
    CHECK(ones > 300 && ones < 500 && ones_r > 3500);
    // Mutasjon: rate 0 endrer ingenting, rate 1 trekker alt på nytt
    Genome m = g;
    mutate_genome(d, m, 0.0, rng);
    CHECK(m.genes == g.genes);
    int changed = 0;
    for (int i = 0; i < 200; ++i) {
        Genome k = g;
        mutate_genome(d, k, 1.0, rng);
        changed += k.genes != g.genes;
    }
    CHECK(changed > 150);
    // Sykelig: mister helsa fortere når hun sulter
    PeopleData pd = test_people_data();
    pd.trait_ids.push_back("sykelig");
    pd.trait_count = static_cast<int>(pd.trait_ids.size());
    Settlement s(mild_valley(), pd, default_building_types(), 3, calm_params(10));
    CHECK(s.start(80, 80));
    const int sick = static_cast<int>(pd.trait_ids.size()) - 1;
    s.debug_set_traits(0, {sick});
    s.debug_set_traits(1, {});
    for (int t = 0; t < 400; ++t) {
        for (int id : {0, 1}) s.debug_set_needs(id, Needs{1.f, 1.f, s.needs()[id].health});
        s.step();
    }
    std::printf("sykelig: helse %.3f mot %.3f\n", s.needs()[0].health, s.needs()[1].health);
    CHECK(s.needs()[0].health < s.needs()[1].health - 0.01f);
}

// Spilletest: med like prioriteter tas høy fra hesjene og gras fra enga foran kornet når høyet rekker kortere enn maten
static void test_hay_urgent_first() {
    PeopleData d = test_people_data();
    // Hva tar folk først: tørt høy fra hesja (1) eller gras fra enga (2)?
    auto first = [&](int extra_hay) {
        Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
        CHECK(s.start(80, 80));
        const int b = barn_at(s, 0);
        const int m = make_done(s, "slatteng", s.origin_x() - 14, s.origin_y(), 0);
        const int r = make_done(s, "hesje", s.origin_x(), s.origin_y() + 10, 0);
        const int r2 = make_done(s, "hesje", s.origin_x() - 14, s.origin_y() + 10, 0);   // tom: til graset fra enga
        CHECK(b >= 0 && m >= 0 && r >= 0 && r2 >= 0);
        if (b < 0 || m < 0 || r < 0) return 0;
        run_to_day(s, 100);
        if (extra_hay > 0) s.debug_add(0, Good::Hay, extra_hay);
        s.debug_set_rack(m, 8, 0);
        s.debug_set_rack(r, 4, 1.f);
        for (int t = 0; t < 200; ++t) {
            s.step();
            for (const Agent& a : s.agents()) {
                if (a.job.kind == JobKind::HaulFromStack && a.job.building == r) return 1;
                if (a.job.kind == JobKind::HangHay && a.job.building == m) return 2;
            }
        }
        return 0;
    };
    const int short_hay = first(0), much_hay = first(400);
    std::printf("høy haster: først %d uten høy, %d med mye høy (1 hesje, 2 eng)\n", short_hay, much_hay);
    CHECK(short_hay == 1 && much_hay == 2);
}

// ---- M19: vern mot farer ------------------------------------------------------------------
// ---- M25: byggeplan med valg ---------------------------------------------------------------
static void test_build_options_cost() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus"), barn = s.type_index("fjos"), grain = s.type_index("kornlave");
    auto same = [](BuildCost a, int t, int st, int w) { return a.timber == t && a.stone == st && a.work == w; };
    CHECK(same(s.build_cost(house, 3, 3, 0), 20, 0, 600));
    CHECK(same(s.build_cost(house, 3, 3, kOptFoundation), 20, 5, 645));               // som før (M11)
    CHECK(same(s.build_cost(house, 3, 3, kOptStone), 5, 20, 945));                    // steinvegger har grunnmur
    CHECK(same(s.build_cost(house, 3, 3, kOptFloors), 34, 0, 1080));
    CHECK(same(s.build_cost(house, 3, 3, kOptStone | kOptFloors), 9, 31, 1665));
    CHECK(same(s.build_cost(house, 3, 3, kOptManure), 20, 0, 600));                   // ikke et valg for hus
    CHECK(same(s.build_cost(barn, 4, 3, kOptManure), 20, 6, 560));
    CHECK(same(s.build_cost(grain, 5, 4, kOptStone), 6, 30, 1200));                   // har grunnmur fra før
    const auto& t = s.building_types();
    const int auto_opts = kOptRoof | kOptDecor | kOptQuick | kOptTar;   // M45: tak, pynt og rask byggemåte for alle tømmerbygg; M49 tjære
    CHECK(t[house].allowed_options() == (kOptFoundation | kOptStone | kOptFloors | kOptPlanks | auto_opts));
    CHECK(t[barn].allowed_options() == (kOptFoundation | kOptStone | kOptFloors | kOptManure | auto_opts));
    CHECK(t[grain].allowed_options() == (kOptStone | kOptFloors | auto_opts));
    CHECK((t[s.type_index("lager")].allowed_options() & ~kOptQuick) == 0 && (t[s.type_index("aker")].allowed_options() & ~kOptQuick) == 0);
    CHECK(t[s.type_index("tommerhogst")].allowed_options() == (kOptFoundation | auto_opts));
    // Tenkt bygg: senger, lagerplass og levetid
    const Building h2 = s.plan_building(house, 3, 3, kOptFloors), h1 = s.plan_building(house, 3, 3, 0);
    CHECK(s.beds_of(h2) == 2 * s.beds_of(h1) && h2.floors == 2 && !h2.foundation);
    const Building g2 = s.plan_building(grain, 5, 4, kOptFloors), g1 = s.plan_building(grain, 5, 4, 0);
    CHECK(s.store_capacity(g2) == 2 * s.store_capacity(g1));
    const Building b2 = s.plan_building(barn, 4, 3, kOptFloors | kOptManure);
    CHECK(s.hay_capacity_of(b2) == 2 * s.hay_capacity_of(s.plan_building(barn, 4, 3, 0)) && b2.manure_cellar);
    CHECK(s.cows_capacity_of(b2) == s.cows_capacity_of(s.plan_building(barn, 4, 3, 0)));
    const Building st = s.plan_building(house, 3, 3, kOptStone);
    CHECK(st.stone_walls && st.foundation && s.life_years(st) == 150.f && s.life_years(h1) == 4.f);
    // Plassert med valg: kommandoen bærer dem fram, og valg typen ikke har, faller bort
    const int a = make_sized(s, "tommerhus", 95, 80, 3, 3, 0, kOptStone | kOptFloors | kOptManure);
    CHECK(a >= 0 && s.buildings()[a].stone_walls && s.buildings()[a].floors == 2 && !s.buildings()[a].manure_cellar);
    CHECK(a >= 0 && s.cost_stone(s.buildings()[a]) == 31 && s.beds_of(s.buildings()[a]) == 16);
}

// Kyrne i et fjøs med møkkakjeller gir møkk om vinteren, høyst manure_capacity; uten kjeller ingenting
static void test_manure_from_barn() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = make_sized(s, "fjos", s.origin_x() + 14, s.origin_y(), 4, 3, 0, kOptManure);
    const int plain = make_sized(s, "fjos", s.origin_x() - 14, s.origin_y(), 4, 3, 0);
    CHECK(b >= 0 && plain >= 0);
    if (b < 0 || plain < 0) return;
    run_to_day(s, s.day_of_year() + 1);   // de løse kyrne går inn
    s.debug_set_tick(tick_for_day(250));
    s.debug_set_hay(b, 60);
    s.debug_set_hay(plain, 60);
    s.step();
    const int cows = s.buildings()[b].cows;
    CHECK(cows > 0);
    run_to_day(s, 270);
    const int m = s.buildings()[b].manure;
    std::printf("møkk: %d kyr gir %d møkk på 20 vinterdager\n", cows, m);
    CHECK(m >= static_cast<int>(cows * p.manure_per_cow_day * 18) && s.buildings()[plain].manure == 0);
    s.debug_set_manure(b, p.manure_capacity - 1);
    run_to_day(s, 290);
    CHECK(s.buildings()[b].manure == p.manure_capacity);
}

// Åkerfolket bærer møkk fra fjøset til åkeren om våren, og full gjødsling gir manure_bonus mer korn
static long long harvest_manured(bool manure, int* fertilized) {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 16);
    CHECK(s.start(80, 80));
    const int b = make_sized(s, "fjos", 95, 60, 4, 3, 0, kOptManure);
    CHECK(b >= 0);
    const int f = make_field(s, 95, 80, 4);
    if (manure && b >= 0) s.debug_set_manure(b, 100);
    s.debug_set_tick(tick_for_day(19));
    s.step();
    s.debug_set_year(YearKind::Normal);
    while (s.day_of_year() < 160) s.step();
    if (fertilized) *fertilized = f >= 0 ? s.buildings()[f].fertilized : 0;
    CHECK(s.books_ok());
    return s.produced(Good::Grain);
}

static void test_manure_on_field() {
    int fert = 0, none = 0;
    const long long with = harvest_manured(true, &fert), without = harvest_manured(false, &none);
    std::printf("gjødsling: %d møkk på åkeren, %lld korn mot %lld uten\n", fert, with, without);
    CHECK(fert == 16 && none == 0);   // 8×8 ruter: 1 møkk per 4 ruter
    CHECK(with >= static_cast<long long>(without * 1.2) && with <= static_cast<long long>(without * 1.4) + 1);
}

static void test_save_m25_roundtrip() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int b = make_sized(s, "fjos", s.origin_x() + 14, s.origin_y(), 4, 3, 0, kOptManure | kOptStone | kOptFloors);
    CHECK(b >= 0);
    if (b < 0) return;
    s.debug_set_manure(b, 37);
    for (int t = 0; t < 200; ++t) s.step();
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    const Building& c = l->buildings()[b];
    CHECK(c.manure_cellar && c.stone_walls && c.floors == 2 && c.manure == 37);
    CHECK(l->save() == bytes && l->state_hash() == s.state_hash());
}

static void test_guard_types() {
    const auto& t = default_building_types();
    CHECK(t.size() == 34 && t[14].id == "flomvoll" && t[15].id == "skredvoll");
    CHECK(t[14].guard == 1 && t[14].guard_reach == 6 && t[14].cost_timber == 0 && t[14].cost_stone == 4);
    CHECK(t[15].guard == 2 && t[15].guard_reach == 8 && t[15].cost_stone == 6 && !t[14].foundation_ok());
    PeopleData d = test_people_data();
    Settlement s(hazard_valley(true, false), d, default_building_types(), 21);
    CHECK(s.start(80, 80));
    const int fv = s.type_index("flomvoll"), sv = s.type_index("skredvoll");
    CHECK(s.can_place(fv, 100, 60) && !s.can_place(fv, 60, 60));   // bare der det er flomfare
    CHECK(!s.can_place(sv, 100, 60));                               // ingen rasfare i denne dalen
}

// Ferdig voll av typen i x 95 (1×4 ved y 40), hus i (97, 40) innenfor og (110, 40) utenfor rekkevidden
static int place_done(Settlement& s, const char* type, int x, int y, int w = -1, int h = -1) {
    s.command_place(s.type_index(type), x, y, w, h);
    s.step();
    const int b = s.building_at(x, y);
    if (b >= 0) s.debug_finish_building(b);
    return b;
}

static void test_flood_guard() {
    PeopleData d = test_people_data();
    Settlement s(hazard_valley(true, false), d, default_building_types(), 21);
    CHECK(s.start(80, 80));
    const int near = place_done(s, "tommerhus", 97, 40), far = place_done(s, "tommerhus", 110, 40);
    CHECK(near >= 0 && far >= 0);
    CHECK(std::abs(s.hazard_at(97, 40, 3, 3).flood - 0.9f) < 1e-4f);
    const int voll = place_done(s, "flomvoll", 95, 40);
    CHECK(voll >= 0 && s.buildings()[voll].state == BuildingState::Done);
    CHECK(s.guarded(97, 40, 1) && !s.guarded(110, 40, 1) && !s.guarded(97, 40, 2));
    CHECK(std::abs(s.hazard_at(97, 40, 3, 3).flood - 0.225f) < 1e-4f);
    s.flood(0.6f, true);   // terskel 0,4: over den vernede faren 0,225
    CHECK(s.buildings()[near].condition == 1.f && s.buildings()[far].condition < 1.f);
    s.flood(1.f, true);    // den største flommen går over vollen
    CHECK(s.buildings()[near].condition < 1.f);
    CHECK(s.buildings()[voll].condition == 1.f && s.buildings()[voll].state == BuildingState::Done);
    CHECK(s.overview().flood_exposed == 2);   // det vernede huset (0,225) teller fortsatt over 0,1
    CHECK(s.books_ok());
}

static void test_avalanche_guard() {
    PeopleData d = test_people_data();
    SettlementParams p;
    p.avalanche_hit = 1.f / 0.9f + 0.01f;   // uten vern: sikkert; med vern: 0,25 · …
    p.guard_factor = 0.f;                   // med vern: ingen fare (gjør testen sikker)
    Settlement s(hazard_valley(false, true), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    const int near = place_done(s, "tommerhus", 97, 40), far = place_done(s, "tommerhus", 110, 40);
    const int voll = place_done(s, "skredvoll", 95, 40);
    CHECK(near >= 0 && far >= 0 && voll >= 0);
    s.avalanche();
    CHECK(s.buildings()[near].state == BuildingState::Done && s.buildings()[far].state == BuildingState::Removed);
    CHECK(s.buildings()[voll].state == BuildingState::Done);
}

// v0.68: tomter med vegger – åker i fri form, hus som rektangel, L eller T, og masken i lagringen
static TileMask mask_from(const char* rows[], int h) {
    TileMask m;
    for (int y = 0; y < h; ++y)
        for (const char* c = rows[y]; *c; ++c) m.push_back(*c == '#' ? 1 : 0);
    return m;
}

static void test_tile_masks() {
    const auto& types = default_building_types();
    auto type = [&](const char* id) -> const BuildingType& {
        for (const BuildingType& t : types)
            if (t.id == id) return t;
        return types[0];
    };
    const BuildingType &house = type("tommerhus"), &field = type("aker"), &store = type("lager"), &barn = type("fjos");
    CHECK(field.shape() == BuildingType::kShapeFree && house.shape() == BuildingType::kShapeRoof &&
          store.shape() == BuildingType::kShapeRect && type("hesje").shape() == BuildingType::kShapeRect &&
          type("bro").shape() == BuildingType::kShapeRect && barn.shape() == BuildingType::kShapeRoof);
    const char* l_rows[] = {"####", "####", "##..", "##.."};
    const char* t_rows[] = {"######", "######", "..##..", "..##.."};
    const char* u_rows[] = {"##.##", "##.##", "#####", "#####"};
    const char* z_rows[] = {"###...", "###...", "..####", "..####"};
    const char* split_rows[] = {"##..", "##..", "...#", "..##"};
    const char* edge_rows[] = {"####", "####", "####", "...."};
    const char* odd_rows[] = {"####", "##..", "##..", "####"};
    const TileMask l = mask_from(l_rows, 4), t = mask_from(t_rows, 4), u = mask_from(u_rows, 4), z = mask_from(z_rows, 4),
                   split = mask_from(split_rows, 4), edge = mask_from(edge_rows, 4), odd = mask_from(odd_rows, 4);
    CHECK(shape_problem(house, 4, 4, l) == 0 && roof_parts(4, 4, l).size() == 2);
    CHECK(shape_problem(house, 6, 4, t) == 0 && roof_parts(6, 4, t).size() == 2);
    CHECK(shape_problem(house, 5, 4, u) == 5 && roof_parts(5, 4, u).empty());
    CHECK(shape_problem(house, 6, 4, z) == 5);
    CHECK(shape_problem(house, 4, 4, odd) == 5);   // C-form: to fløyer
    CHECK(shape_problem(field, 5, 4, u) == 0 && shape_problem(field, 6, 4, z) == 0 && shape_problem(field, 4, 4, odd) == 0);
    CHECK(shape_problem(field, 4, 4, split) == 3);
    CHECK(shape_problem(field, 4, 4, edge) == 2);
    CHECK(shape_problem(store, 4, 4, l) == 4 && shape_problem(store, 4, 4, TileMask{}) == 0);
    CHECK(shape_problem(field, 4, 4, TileMask(5, 1)) == 1);
    CHECK(mask_area(4, 4, l) == 12 && normalize_mask(2, 2, TileMask(4, 1)).empty());
    {   // Hovedfløyen er den største: L på 4×4 = 4×2 + 2×2
        const auto parts = roof_parts(4, 4, l);
        CHECK(parts.size() == 2 && parts[0].w * parts[0].h == 8 && parts[1].w * parts[1].h == 4);
    }

    // I bygda: en L-formet åker på 8×8 med et hull på 4×4 nede til høyre, og et hus i hullet
    PeopleData d = test_people_data();
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 7, calm_params(10));
    CHECK(s.start(80, 80));
    TileMask m(64, 1);
    for (int y = 4; y < 8; ++y)
        for (int x = 4; x < 8; ++x) m[static_cast<size_t>(y) * 8 + x] = 0;
    const int fi = s.type_index("aker");
    int fx = -1, fy = -1;
    for (int r = 0; r <= 40 && fx < 0; ++r)
        for (int y = 80 - r; y <= 80 + r && fx < 0; ++y)
            for (int x = 95 - r; x <= 95 + r && fx < 0; ++x)
                if (std::max(std::abs(x - 95), std::abs(y - 80)) == r && s.can_place(fi, x, y, 8, 8, &m) &&
                    s.can_place(fi, x, y, 8, 8)) { fx = x; fy = y; }
    CHECK(fx >= 0);
    if (fx < 0) return;
    const BuildCost full = s.build_cost(fi, 8, 8, 0), part = s.build_cost(fi, 8, 8, 0, m);
    CHECK(part.work <= full.work);
    s.command_place(fi, fx, fy, 8, 8, 0, m);
    s.step();
    const int fid = s.building_at(fx, fy);
    CHECK(fid >= 0);
    if (fid < 0) return;
    {
        const Building& f = s.buildings()[fid];
        CHECK(f.area() == 48 && !f.mask.empty() && f.covers(fx, fy) && !f.covers(fx + 5, fy + 5));
        CHECK(s.building_at(fx + 5, fy + 5) == -1 && s.building_at(fx + 3, fy + 7) == fid);
        CHECK(count_tiles(f, FieldTile::None) == 16 && count_tiles(f, FieldTile::Fallow) == 48);
    }
    const int hi = s.type_index("tommerhus");
    CHECK(s.can_place(hi, fx + 4, fy + 4, 3, 3));        // huset passer i hullet
    CHECK(!s.can_place(hi, fx + 3, fy + 4, 3, 3));       // men ikke over åkeren
    s.debug_finish_building(fid);
    s.command_set_workers(fid, 2);
    bool none_kept = true, books = true;
    while (s.day_of_year() < 60) {
        s.step();
        books = books && s.books_ok();
        none_kept = none_kept && count_tiles(s.buildings()[fid], FieldTile::None) == 16;
    }
    CHECK(none_kept && books);
    CHECK(count_tiles(s.buildings()[fid], FieldTile::Sown) > 0);
    // Lagring: masken er med, og alt er likt etter lasting
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l2 = Settlement::load(v, d, default_building_types(), calm_params(10), bytes.data(), bytes.size(), &err);
    CHECK(l2 != nullptr);
    if (!l2) return;
    CHECK(l2->buildings()[fid].mask == s.buildings()[fid].mask);
    CHECK(l2->save() == bytes && l2->state_hash() == s.state_hash());
    // Riving gir bare tomtas ruter fri
    s.command_demolish(fid);
    s.step();
    CHECK(s.building_at(fx, fy) == -1);
}

// v0.69: påbygg – en ny tomt inntil et ferdig bygg av samme type blir en del av det når den er ferdig
static void test_extensions() {
    PeopleData d = test_people_data();
    auto v = mild_valley();
    Settlement s(v, d, default_building_types(), 9, calm_params(10));
    CHECK(s.start(80, 80));
    const int hi = s.type_index("tommerhus"), fi = s.type_index("aker");
    // Et sted der et hus på 6×5 og en åker på 12×8 får plass
    auto [hx, hy] = find_place_sized(s, hi, 95, 80, 6, 5);
    CHECK(hx >= 0);
    if (hx < 0) return;
    s.command_place(hi, hx, hy, 3, 3, 0);
    s.step();
    const int house = s.building_at(hx, hy);
    CHECK(house >= 0);
    if (house < 0) return;
    s.debug_finish_building(house);
    const int beds0 = s.beds_of(s.buildings()[house]);
    // Like stort hus inntil til høyre: påbygg (huset blir 6×3)
    CHECK(s.extension_target(hi, hx + 3, hy, 3, 3) == house);
    CHECK(s.extension_target(hi, hx + 4, hy, 3, 3) == -1);   // ikke inntil
    s.command_place(hi, hx + 3, hy, 3, 3, 0);
    s.step();
    const int piece = s.building_at(hx + 3, hy);
    CHECK(piece >= 0 && piece != house && s.buildings()[piece].extends == house);
    if (piece < 0) return;
    s.debug_finish_building(piece);
    {
        const Building& h = s.buildings()[house];
        const Building& p = s.buildings()[piece];
        CHECK(h.w == 6 && h.h == 3 && h.mask.empty() && p.merged && p.state == BuildingState::Removed);
        CHECK(s.building_at(hx + 5, hy + 2) == house);
        CHECK(s.beds_of(h) == 2 * beds0);
    }
    // En fløy på 2×2 under venstre ende er for liten alene, men gir et L-hus på 6×5
    CHECK(!s.building_types()[hi].size_ok(2, 2));
    CHECK(s.can_place(hi, hx, hy + 3, 2, 2));
    CHECK(!s.can_place(hi, hx + 2, hy + 3, 1, 2));   // fløyen må være minst 2 bred
    s.command_place(hi, hx, hy + 3, 2, 2, 0);
    s.step();
    const int wing = s.building_at(hx, hy + 3);
    CHECK(wing >= 0);
    if (wing < 0) return;
    s.debug_finish_building(wing);
    {
        const Building& h = s.buildings()[house];
        CHECK(h.w == 6 && h.h == 5 && h.area() == 22 && roof_parts(h.w, h.h, h.mask).size() == 2);
    }
    // Huset er fullt (6×5): enda et hus inntil blir et eget bygg
    auto [ox, oy] = find_place_sized(s, hi, hx + 6, hy, 3, 3);
    if (ox == hx + 6 && oy == hy) CHECK(s.extension_target(hi, ox, oy, 3, 3) == -1);
    // Åker: et stykke på 4×4 inntil gir en åker i L-form, ferdig straks (ingen kostnad)
    auto [ax, ay] = find_place_sized(s, fi, hx, hy + 20, 12, 8);
    CHECK(ax >= 0);
    if (ax < 0) return;
    s.command_place(fi, ax, ay, 8, 8, 0);
    s.step();
    const int field = s.building_at(ax, ay);
    CHECK(field >= 0);
    if (field < 0) return;
    s.debug_finish_building(field);
    s.command_place(fi, ax + 8, ay, 4, 4, 0);
    s.step();
    {
        const int f2 = s.building_at(ax + 8, ay);
        const Building& f = s.buildings()[field];
        CHECK(f2 == field || (f2 >= 0 && s.buildings()[f2].extends == field));
        if (f2 != field && f2 >= 0) s.debug_finish_building(f2);
        CHECK(f.w == 12 && f.h == 8 && f.area() == 80 && f.field.size() == 96);
        CHECK(count_tiles(f, FieldTile::None) == 16 && count_tiles(f, FieldTile::Fallow) == 80);
        CHECK(s.building_at(ax + 9, ay + 6) == -1 && s.building_at(ax + 11, ay + 3) == field);
    }
    for (int k = 0; k < 50; ++k) s.step();
    CHECK(s.books_ok());
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l2 = Settlement::load(v, d, default_building_types(), calm_params(10), bytes.data(), bytes.size(), &err);
    CHECK(l2 != nullptr);
    if (!l2) return;
    CHECK(l2->buildings()[piece].merged && l2->buildings()[house].w == 6);
    CHECK(l2->save() == bytes && l2->state_hash() == s.state_hash());
}

// v1.14.2 (rapporter fra spilleren): ordrer på pause, rammen for startlageret, større åkrer bare når det er ønsket
static void test_player_reports() {
    auto v = mild_valley();
    PeopleData d = test_people_data();
    // Rammen viser akkurat der start() legger lageret
    Settlement plan(v, d, default_building_types(), 0);
    plan.survey();
    for (auto [px, py] : {std::pair<int, int>{95, 80}, {60, 60}, {110, 100}, {95, 80}}) {
        int sx = -1, sy = -1;
        const bool ok = plan.survey_at(px, py, sx, sy);
        Settlement g(v, d, default_building_types(), 21, calm_params(10));
        CHECK(g.start(px, py) == ok);
        CHECK(!g.buildings().empty() && g.buildings()[0].x == sx && g.buildings()[0].y == sy);
    }
    Settlement s(v, d, default_building_types(), 21, calm_params(10)), twin(v, d, default_building_types(), 21, calm_params(10));
    CHECK(s.start(95, 80) && twin.start(95, 80));
    const int fi = s.type_index("aker");
    auto [ax, ay] = find_place_sized(s, fi, 95, 90, 24, 8);
    CHECK(ax >= 0);
    if (ax < 0) return;
    // På pause: tomta ligger der straks, og tilstanden er den samme som når neste tick utfører ordren
    CHECK(!s.apply_commands());
    const auto tick = s.tick();
    for (Settlement* x : {&s, &twin}) x->command_place(fi, ax, ay, 8, 8, 0);
    CHECK(s.apply_commands() && s.tick() == tick && s.building_at(ax, ay) >= 0 && twin.building_at(ax, ay) < 0);
    s.step();
    twin.step();
    CHECK(s.state_hash() == twin.state_hash());
    const int field = s.building_at(ax, ay);
    s.debug_finish_building(field);
    CHECK(s.tile_problem(fi, ax, ay) == kTileBuilt && s.tile_problem(fi, ax + 8, ay) == kTileFree && s.tile_problem(fi, -1, 0) == kTileOutside);
    // Åtte ruter til blir en egen åker av seg selv, og en del av den første når spilleren vil det
    CHECK(s.extension_target(fi, ax + 8, ay, 8, 8) == -1 && s.extension_target(fi, ax + 8, ay, 8, 8, nullptr, true) == field);
    CHECK(s.can_place(fi, ax + 8, ay, 3, 8));   // for smal alene, men lovlig som utvidelse
    s.command_place(fi, ax + 8, ay, 8, 8, kPlaceJoin);
    s.apply_commands();
    int piece = s.building_at(ax + 8, ay);
    CHECK(piece == field || (piece >= 0 && s.buildings()[piece].extends == field));
    if (piece != field && piece >= 0) s.debug_finish_building(piece);
    CHECK(s.buildings()[field].w == 16 && s.buildings()[field].area() == 128);
    // Et eget bygg når spilleren ber om det, også der det ellers ville blitt et påbygg
    auto [bx, by] = find_place_sized(s, fi, ax, ay + 14, 12, 8);
    if (bx >= 0) {
        s.command_place(fi, bx, by, 8, 8, 0);
        s.apply_commands();
        s.debug_finish_building(s.building_at(bx, by));
        CHECK(s.extension_target(fi, bx + 8, by, 4, 8) == s.building_at(bx, by));
        s.command_place(fi, bx + 8, by, 4, 8, kPlaceSeparate);
        s.apply_commands();
        const int own = s.building_at(bx + 8, by);
        CHECK(own >= 0 && own != s.building_at(bx, by) && s.buildings()[own].extends == -1);
    }
    for (int k = 0; k < 400; ++k) s.step();
    CHECK(s.books_ok());
}

// v0.70: bolig og fjøs som deler vegg, er sammenbygd; står det dyr i fjøset, sparer huset ved
static void test_joined_farm() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, barn_params());
    CHECK(s.start(80, 80));
    const int hi = s.type_index("tommerhus"), bi = s.type_index("fjos");
    auto [x, y] = find_place_sized(s, s.type_index("lager"), s.origin_x() + 14, s.origin_y(), 7, 4);   // plass til 7×3
    CHECK(x >= 0);
    if (x < 0) return;
    s.command_place(hi, x, y, 3, 3, 0);
    s.command_place(bi, x + 3, y, 4, 3, 0);
    s.step();
    const int house = s.building_at(x, y), barn = s.building_at(x + 3, y);
    CHECK(house >= 0 && barn >= 0 && house != barn);
    if (house < 0 || barn < 0) return;
    CHECK(s.extension_target(bi, x + 3, y, 4, 3) == -1);   // ikke påbygg: ulike typer
    CHECK(s.joined_with(s.buildings()[house]).empty());     // tomter er ikke sammenbygd ennå
    s.debug_finish_building(house);
    s.debug_finish_building(barn);
    CHECK(s.joined_with(s.buildings()[house]) == std::vector<int>{barn});
    CHECK(s.joined_with(s.buildings()[barn]) == std::vector<int>{house});
    const float cold = s.burn_factor(s.buildings()[house]);
    for (int t = 0; t < 2000 && s.buildings()[barn].cows == 0; ++t) s.step();
    CHECK(s.buildings()[barn].cows > 0);
    CHECK(s.warm_from_animals(s.buildings()[house]));
    CHECK(std::abs(s.burn_factor(s.buildings()[house]) - cold * s.params().joined_burn) < 1e-4f);
    CHECK(!s.warm_from_animals(s.buildings()[barn]));   // bare huset får varmen
}

// M45: byggevalg (bolk 1) – jordkjeller, tak, steingjerde, grøfting, steinrydding, høyloft, låvebro, rask byggemåte
static std::vector<BuildingType> m45_types() {
    std::vector<BuildingType> v = default_building_types();
    for (BuildingType& t : v) {
        if (t.id == "tommerhus") t.options |= kOptCellar | kOptGallery | kOptFireplace | kOptLoft | kOptPrivy;
        if (t.id == "aker" || t.id == "slatteng") t.options = kOptFence | kOptDrain | kOptClear | kOptGrainRack;
        if (t.id == "fjos") t.options |= kOptHayloft | kOptBarnBridge | kOptCalving | kOptManurePit | kOptUpgrade;
        if (t.id == "fjos") { t.upgrade = "Ysteri"; t.upgrade_timber = 6; t.upgrade_planks = 4; t.upgrade_work = 150; }
        if (t.id == "kornlave") t.options |= kOptBarnBridge | kOptThreshing | kOptDryingLoft;
        if (t.id == "tommerhus") t.turf_roof = true;
        if (t.id == "tommerhus") t.options |= kOptDecor;
        if (t.id == "vedskjul") { t.upgrade = "Sagkrakk"; t.upgrade_firewood = 1; t.options |= kOptUpgrade; }
        if (t.id == "kvernhus") { t.upgrade = "Dobbel kvern"; t.upgrade_speed = 1.6f; t.options |= kOptUpgrade; }
        if (t.id == "sagbruk") { t.upgrade = "Oppgangssag"; t.upgrade_yield = 2; t.options |= kOptUpgrade; }
        if (t.id == "fjos") t.upgrade_milk = 1.3f;
    }
    // M45: nye bygg (sist, så de andre typene beholder indeksen)
    auto add = [&](const char* id, bool BuildingType::*flag) {
        BuildingType t = v[0];
        for (const BuildingType& o : v) if (o.id == "utforskerbu") t = o;
        t.id = id; t.name = id; t.explorer = false; t.slots = 0; t.upgrade.clear();
        t.*flag = true;
        v.push_back(t);
    };
    add("smie", &BuildingType::smithy);
    add("skolestue", &BuildingType::school);
    v.back().cost_planks = 6;
    add("tingstue", &BuildingType::thing_hall);
    for (const BuildingType& o : default_building_types())
        if (o.id == "aker") {
            BuildingType p = o;
            p.id = "potetaker"; p.field_crop = Good::Potato; p.crop_days = 50; p.yield_per_tile = 20; p.options = 0;
            v.push_back(p);
        }
    return v;
}

// M45: boligvalg (humør, peis), oppgraderinger, gjødselkum, tørkeloft, nye bygg og gjenbruk
static void test_m45_more() {
    PeopleData d = test_people_data();
    auto v = mild_valley();
    const auto types = m45_types();
    Settlement s(v, d, types, 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int ox = s.origin_x(), oy = s.origin_y();
    const int hb = make_sized(s, "tommerhus", ox + 12, oy, 3, 3, 0, kOptGallery | kOptPrivy | kOptDecor | kOptFireplace);
    CHECK(hb >= 0);
    if (hb < 0) return;
    s.step();
    const int hh = s.buildings()[hb].household;
    CHECK(hh >= 0);
    int person = -1;
    for (const Person& p : s.people())
        if (!p.dead && p.household == hh) person = p.id;
    CHECK(person >= 0);
    if (person >= 0) {
        bool gallery = false, privy = false, decor = false;
        for (const MoodPart& m : s.mood_parts(person)) {
            gallery |= m.reason == MoodReason::Gallery && m.value == s.params().mood_gallery;
            privy |= m.reason == MoodReason::Privy && m.value == s.params().mood_privy;
            decor |= m.reason == MoodReason::Decor && m.value == 1;   // huset selv er pyntet
        }
        CHECK(gallery && privy && decor);
    }
    // Oppgraderinger
    const int shed = make_sized(s, "vedskjul", ox - 12, oy, 2, 2, 0, kOptUpgrade);
    CHECK(shed >= 0 && s.firewood_yield(s.buildings()[shed]) == 5);
    const Building saw = s.plan_building(s.type_index("sagbruk"), 3, 2, kOptUpgrade);
    CHECK(s.mill_yield_of(saw) == 8 && s.mill_yield_of(s.plan_building(s.type_index("sagbruk"), 3, 2, 0)) == 4);
    // Låvebro: uten hest i bygda bærer folk som før; høyloft: et ferdig fjøs med høyloft tar imot gras
    const int barn = s.type_index("fjos");
    const Building bridge = s.plan_building(barn, 4, 3, kOptBarnBridge);
    CHECK(s.bridge_carry(bridge, 4) == (s.animals_total(Animal::Horse) > 0 ? 8 : 4));
    CHECK(s.bridge_carry(s.plan_building(barn, 4, 3, 0), 4) == 4);
    const int loft = make_sized(s, "fjos", ox + 4, oy - 14, 4, 3, 0, kOptHayloft);
    CHECK(loft >= 0 && s.loft_for(static_cast<float>(ox), static_cast<float>(oy), 1) == loft);
    // Gjødselkum dobler plassen i møkkakjelleren
    CHECK(s.manure_capacity_of(s.plan_building(barn, 4, 3, kOptManure | kOptManurePit)) == 2 * s.params().manure_capacity);
    CHECK(s.manure_capacity_of(s.plan_building(barn, 4, 3, kOptManure)) == s.params().manure_capacity);
    // Tørkeloft i bygda: kornet modner etter 90 % av tida, linen ikke
    const BuildingType& aker = s.building_types()[s.type_index("aker")];
    CHECK(s.crop_days_of(aker) == aker.crop_days);
    const int lave = make_sized(s, "kornlave", ox, oy + 14, 5, 4, 0, kOptDryingLoft | kOptThreshing);
    CHECK(lave >= 0 && s.crop_days_of(aker) == 72);
    // Smie, tingstue og skolestue
    CHECK(!s.has_done(&BuildingType::smithy));
    const int smie = make_sized(s, "smie", ox - 12, oy + 10, 2, 2, 0);
    CHECK(smie >= 0 && s.has_done(&BuildingType::smithy));
    const int school = make_sized(s, "skolestue", ox + 8, oy + 8, 2, 2, 0);
    CHECK(school >= 0 && s.has_done(&BuildingType::school));
    // v0.72: bord kan ikke skaffes før det er et sagbruk eller bord på lager – da vises ikke skolestua og
    // bordkledning; stein finnes på lager fra start
    {
        const int sk = s.type_index("skolestue"), hus = s.type_index("tommerhus"), korn = s.type_index("kornlave");
        const bool planks = s.stock_totals()[gi(Good::Planks)] > 0;
        CHECK(s.good_obtainable(Good::Timber) && s.type_available(hus));
        CHECK(s.type_available(sk) == planks);
        CHECK(s.type_available(s.type_index("vaningshus")) == planks);   // bordkledd uten at det står i kostnaden
        CHECK(((s.unavailable_options(hus) & kOptGallery) != 0) == !planks);
        CHECK(s.type_available(korn) == s.good_obtainable(Good::Stone));
        const int saw = make_sized(s, "sagbruk", ox - 20, oy - 10, 3, 2, 0);
        if (saw >= 0) {   // sagbruket trenger bekk; i testdalen kan det mangle
            CHECK(s.good_obtainable(Good::Planks) && s.type_available(sk) && s.unavailable_options(hus) == 0);
        }
    }
    // Poteter er mat
    bool food = false;
    for (Good g : kFoodGoods) food |= g == Good::Potato;
    CHECK(food && s.goods()[gi(Good::Potato)].id == "poteter");
    // Gjenbruk: tømmerhus uten grunnmur gir halve tømmeret, med grunnmur tre firedeler
    const int plain = make_sized(s, "tommerhus", ox + 20, oy + 12, 3, 3, 0, 0);
    const int stone = make_sized(s, "tommerhus", ox + 26, oy + 12, 3, 3, 0, kOptFoundation);
    CHECK(plain >= 0 && stone >= 0);
    if (plain >= 0 && stone >= 0) {
        const int64_t t0 = s.goods_in_world(Good::Timber);
        const int c = s.cost_timber(s.buildings()[plain]);
        s.command_demolish(plain);
        s.step();
        const int64_t t1 = s.goods_in_world(Good::Timber);
        CHECK(t1 - t0 == c / 2);   // tømmeret i et ferdig hus er brukt; det som kommer tilbake, ligger på bakken
        const int c2 = s.cost_timber(s.buildings()[stone]);
        s.command_demolish(stone);
        s.step();
        CHECK(s.goods_in_world(Good::Timber) - t1 == static_cast<int>(c2 * 0.75));
    }
    // Et barn nær skolestua i et halvt år blir flink med hendene som voksen
    const int handy = trait_index(d, "flink_med_hendene");
    if (person >= 0) {
        s.debug_set_traits(person, {});
        s.debug_set_age(person, 5);
        const int days = static_cast<int>(s.params().school_years * 365) + 2;
        for (int i = 0; i < static_cast<int>(days * s.ticks_per_day()); ++i) s.step();
        std::printf("M45: skoledager %d\n", s.people()[person].school_days);
        CHECK(s.people()[person].school_days >= days - 3 && !s.has_trait(person, handy));
        s.debug_set_age(person, 20);
        for (int i = 0; i < static_cast<int>(2 * s.ticks_per_day()); ++i) s.step();
        CHECK(s.has_trait(person, handy));
    }
    CHECK(s.books_ok());
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l2 = Settlement::load(v, d, types, calm_params(10), bytes.data(), bytes.size(), &err);
    CHECK(l2 && l2->state_hash() == s.state_hash());
}

static void test_m45_options_basic() {
    PeopleData d = test_people_data();
    auto v = mild_valley();
    const auto types = m45_types();
    Settlement s(v, d, types, 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int house = s.type_index("tommerhus"), field = s.type_index("aker"), barn = s.type_index("fjos");
    const auto& t = s.building_types();
    CHECK((t[house].allowed_options() & kOptCellar) && !(t[barn].allowed_options() & kOptCellar));
    CHECK((t[field].allowed_options() & kOptFence) && !(t[field].allowed_options() & kOptRoof));
    CHECK((t[barn].allowed_options() & kOptUpgrade) && !(t[house].allowed_options() & kOptUpgrade));
    // Kostnader og hva valgene gir
    const BuildCost h0 = s.build_cost(house, 3, 3, 0), hc = s.build_cost(house, 3, 3, kOptCellar);
    CHECK(hc.stone > h0.stone && hc.work > h0.work);
    CHECK(s.build_cost(house, 3, 3, kOptQuick).work * 2 <= h0.work + 1);
    CHECK(s.life_years(s.plan_building(house, 3, 3, kOptQuick)) < s.life_years(s.plan_building(house, 3, 3, 0)));
    const Building spon = s.plan_building(house, 3, 3, kOptRoof), torv = s.plan_building(house, 3, 3, 0);
    CHECK(s.turf(torv) && !s.turf(spon) && s.life_years(spon) > s.life_years(torv));
    CHECK(s.cost_timber(spon) > s.cost_timber(torv) && s.burn_factor(spon) > s.burn_factor(torv));
    CHECK(s.build_cost(field, 4, 4, kOptFence).stone == 8);   // omkrets 16 / 2
    CHECK(s.store_capacity(s.plan_building(house, 3, 3, kOptCellar)) == s.params().cellar_capacity);
    CHECK(s.is_store(s.plan_building(house, 3, 3, kOptCellar)) && !s.is_store(torv));
    CHECK(s.store_takes(s.plan_building(house, 3, 3, kOptCellar), Good::Grain) &&
          !s.store_takes(s.plan_building(house, 3, 3, kOptCellar), Good::Timber));
    CHECK(s.beds_of(s.plan_building(house, 3, 3, kOptLoft)) == s.beds_of(torv) + s.params().loft_beds);
    CHECK(s.build_cost(barn, 4, 3, kOptUpgrade).planks == 4);
    // Hus med jordkjeller: korn bæres dit og råtner halvparten så fort
    const int hb = make_sized(s, "tommerhus", s.origin_x() + 12, s.origin_y(), 3, 3, 0, kOptCellar);
    CHECK(hb >= 0);
    if (hb < 0) return;
    CHECK(s.buildings()[hb].opt(kOptCellar) && s.spoil_of(s.buildings()[hb]) == s.params().cellar_spoil);
    CHECK(s.nearest_store(s.buildings()[hb].x + 1.5f, s.buildings()[hb].y + 1.5f, Good::Grain, 1, false) == hb);
    CHECK(s.demolish_block_reason(hb).empty());
    // Lagring: valgene er med
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l2 = Settlement::load(v, d, types, calm_params(10), bytes.data(), bytes.size(), &err);
    CHECK(l2 && l2->buildings()[hb].extra == s.buildings()[hb].extra && l2->state_hash() == s.state_hash());
}

// Steinrydding legger stein på lager når åkeren er ferdig; steingjerde gir mer avling og stenger kyrne ute
static void test_m45_field_options() {
    PeopleData d = test_people_data();
    const auto types = m45_types();
    Settlement s(mild_valley(), d, types, 5, calm_params(10));
    CHECK(s.start(80, 80));
    const int stone0 = s.stock_totals()[gi(Good::Stone)];
    const int f = make_sized(s, "aker", s.origin_x() + 15, s.origin_y(), 8, 8, 0, kOptClear | kOptFence | kOptDrain);
    CHECK(f >= 0);
    if (f < 0) return;
    const Building& b = s.buildings()[f];
    CHECK(b.opt(kOptClear) && b.opt(kOptFence) && b.opt(kOptDrain));
    CHECK(s.stock_totals()[gi(Good::Stone)] >= stone0 + 16);   // 64 ruter / 4
    CHECK(s.books_ok());
}

// M46: mål nås én gang, overlever lagring, og scenariet kan tvinge det første året
static void test_m46_goals() {
    PeopleData d = test_people_data();
    auto v = mild_valley();
    SettlementParams p = calm_params(10);
    p.forced_first_year = static_cast<int>(YearKind::Bad);
    Settlement s(v, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    auto goal = [](const char* id, GoalKind k, int target, int type = -1) { Goal g; g.id = id; g.kind = k; g.target = target; g.type = type; return g; };
    s.set_scenario_id("test");
    s.set_goals({goal("fem", GoalKind::Alive, 5), goal("tusen", GoalKind::Alive, 1000),
                 goal("hus", GoalKind::Built, 0, s.type_index("tommerhus")), goal("datter", GoalKind::Daughters, 1),
                 goal("vinter", GoalKind::Winters, 1), goal("ledd", GoalKind::Generation, 2),
                 goal("handel", GoalKind::TradeRelation, 101), goal("storgard", GoalKind::FineHouse, 0),
                 goal("lager", GoalKind::WinterStock, 1)});
    CHECK(goal_kind_from("winter_stock") == GoalKind::WinterStock && goal_kind_from("tull") == GoalKind::Count);
    s.step();
    CHECK(s.year_kind() == YearKind::Bad);   // tvunget uår det første året
    int reached = 0;
    auto count = [&](Settlement& st) { for (const Event& e : st.take_events()) reached += e.kind == EventKind::GoalReached; };
    for (int t = 0; t < 200; ++t) { s.step(); count(s); }
    CHECK(s.goals()[0].done >= 0 && s.goals()[1].done < 0 && reached == 1);
    CHECK(s.generation_max() == 1 && s.goal_progress(s.goals()[5]) == 0.5f);
    const int h = make_done(s, "tommerhus", s.origin_x() + 12, s.origin_y(), 3);
    CHECK(h >= 0);
    for (int t = 0; t < 200; ++t) { s.step(); count(s); }
    CHECK(s.goals()[2].done >= 0 && reached == 2);
    // Lagring beholder målene og når de ble nådd
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->state_hash() == s.state_hash() && l->save() == bytes && l->scenario_id() == "test");
    CHECK(l->goals().size() == 9 && l->goals()[2].done == s.goals()[2].done);
    // set_goals på nytt beholder det som er nådd
    std::vector<Goal> again = s.goals();
    for (Goal& g : again) g.done = -1;
    s.set_goals(again);
    CHECK(s.goals()[0].done >= 0);
    // Datterbygd
    Founders f = s.send_settlers(2, 2);
    CHECK(!f.people.empty() && s.daughters_sent() == 1);
    while (s.day_of_year() < 230) { s.step(); count(s); }
    CHECK(s.goals()[3].done >= 0);
    CHECK(s.goals()[8].done >= 0);   // på vinterdagen var det mat og ved til minst én dag
    while (s.tick() < kTicksPerYear + 200) { s.step(); count(s); }
    CHECK(s.goals()[4].done >= 0 && s.goals()[6].done < 0 && s.goals()[7].done < 0);
    CHECK(reached == 5);   // hvert mål bare én gang
}

// M47: brønnen (sist, så de andre typene beholder indeksen)
static std::vector<BuildingType> m47_types() {
    std::vector<BuildingType> v = m45_types();
    BuildingType t = v[0];
    for (const BuildingType& o : v) if (o.id == "utforskerbu") t = o;
    t.id = "bronn"; t.name = "bronn"; t.explorer = false; t.slots = 0; t.upgrade.clear();
    t.w = t.h = t.min_w = t.max_w = t.min_h = t.max_h = 1;
    t.cost_timber = 1; t.cost_stone = 4; t.work = 150; t.options = 0; t.well = true;
    v.push_back(t);
    return v;
}

// M47: steinhus brenner aldri; brannen sprer seg til nabo innen 3 ruter, ikke 6 ruter unna; brønn redder bygget,
// uten vann brenner det ned; varene føres som tapt; fire_rng_ endrer ikke resten av simuleringen
static void test_m47_fire() {
    PeopleData d = test_people_data();
    auto v = mild_valley();
    SettlementParams p = calm_params(12);
    Settlement s(v, d, m47_types(), 5, p);
    CHECK(s.start(80, 80));
    const int ox = s.origin_x(), oy = s.origin_y();
    // Steinhus antennes aldri, trebygg kan brenne
    const int stone = make_sized(s, "tommerhus", ox + 14, oy, 3, 3, 0, kOptStone);
    CHECK(stone >= 0 && !s.flammable(s.buildings()[stone]));
    const int a = make_sized(s, "tommerhus", ox + 14, oy + 10, 3, 3, 0, 0);
    CHECK(a >= 0);
    if (a < 0) return;
    const Building& ba = s.buildings()[a];
    const int b = make_sized(s, "vedskjul", ba.x + ba.w + 1, ba.y, 2, 2, 0, 0);
    const int far = make_sized(s, "vedskjul", ba.x + ba.w + 7, ba.y, 2, 2, 0, 0);
    CHECK(b >= 0 && far >= 0 && s.flammable(s.buildings()[b]));
    CHECK(s.fire_risk_near(ba.x, ba.y, ba.w, ba.h) >= 2);
    // Ingen vann og ingen folk i nærheten: huset brenner ned, naboen tar fyr, den fjerne gjør ikke det
    s.debug_set_fire_reach(0);   // ingen slukker
    s.debug_set_firewood(a, 12);
    s.debug_ignite(a);
    bool spread = false;
    for (int t = 0; t < 2000 && s.buildings()[a].state != BuildingState::Removed; ++t) {
        s.step();
        spread |= s.buildings()[b].fire > 0;
    }
    CHECK(s.buildings()[a].state == BuildingState::Removed);
    CHECK(spread);
    CHECK(s.buildings()[far].fire <= 0 && s.buildings()[far].state == BuildingState::Done);
    CHECK(s.books_ok());
    bool burned = false;
    for (const Event& e : s.take_events()) burned |= e.kind == EventKind::BurnedDown && e.a == a;
    CHECK(burned);
    // Med brønn ved siden av og folk til å slukke: brannen slukkes før bygget er borte
    s.debug_set_fire_reach(60);
    const int h2 = make_sized(s, "tommerhus", ox - 14, oy, 3, 3, 0, 0);
    CHECK(h2 >= 0);
    if (h2 < 0) return;
    const Building& bh = s.buildings()[h2];
    const int well = make_sized(s, "bronn", bh.x + bh.w + 1, bh.y, 1, 1, 0, 0);
    CHECK(well >= 0);
    s.debug_ignite(h2);
    bool out = false;
    for (int t = 0; t < 3000 && !out && s.buildings()[h2].state == BuildingState::Done; ++t) {
        s.step();
        for (const Event& e : s.take_events()) out |= e.kind == EventKind::FireOut && e.a == h2;
    }
    std::printf("brann: nedbrent %d, spredt %d, slukket med brønn %d\n", burned, spread, out);
    CHECK(out && s.buildings()[h2].state == BuildingState::Done);
    // Lagring: brannfeltene og generatoren er med
    s.debug_ignite(h2);
    s.step();
    const std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto l = Settlement::load(v, d, m47_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s.state_hash() && l->buildings()[h2].fire > 0);
}

static std::vector<BuildingType> m48_types() {
    std::vector<BuildingType> v = m47_types();
    BuildingType t = v.back();   // brønnen
    t.id = "hjell"; t.name = "hjell"; t.well = false; t.fish_rack = true;
    t.w = 4; t.h = 2; t.min_w = 2; t.max_w = 6; t.min_h = 1; t.max_h = 3;
    t.cost_timber = 6; t.cost_stone = 0; t.work = 200;
    v.push_back(t);
    return v;
}

static int64_t tick_of_day(int year, int day) { return year * kTicksPerYear + (day * kTicksPerYear + 364) / 365; }

static int store_of(const Settlement& s) {
    for (const Building& b : s.buildings())
        if (b.state == BuildingState::Done && s.building_types()[b.type].id == "lager") return b.id;
    return -1;
}

// v0.86: ombygging – steingjerde rundt en ferdig åker, ysteri i fjøset; avlyst ombygging gir materialene tilbake;
// lagring midt i ombyggingen gir samme bygd
static void test_refit() {
    PeopleData d = test_people_data();
    const auto types = m45_types();
    auto v = mild_valley();
    SettlementParams p = calm_params(10);
    Settlement s(v, d, types, 5, p);
    CHECK(s.start(80, 80));
    const int store = store_of(s);
    CHECK(store >= 0);
    if (store < 0) return;
    const int f = make_sized(s, "aker", s.origin_x() + 15, s.origin_y(), 8, 8, 0, 0);
    CHECK(f >= 0);
    if (f < 0) return;
    const int allowed = s.refit_allowed(s.buildings()[f]);
    CHECK((allowed & kOptFence) && !(allowed & kOptFoundation) && !(allowed & kOptQuick));
    const BuildCost c = s.refit_cost(s.buildings()[f], kOptFence);
    std::printf("ombygging: steingjerde koster %d stein, %d tømmer, %d arbeid\n", c.stone, c.timber, c.work);
    CHECK(c.stone > 0 && c.work >= p.refit_min_work);
    s.debug_add(store, Good::Stone, c.stone + 10);
    CHECK(s.refit_problem(f, kOptFoundation) == 3);
    s.command_refit(f, kOptFence);
    s.step();
    CHECK(s.buildings()[f].refit == kOptFence && s.refit_problem(f, kOptDrain) == 2);
    // Lagring midt i ombyggingen
    for (int t = 0; t < 300; ++t) s.step();
    {
        const std::vector<uint8_t> bytes = s.save();
        std::string err;
        auto l = Settlement::load(v, d, types, p, bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s.state_hash());
        if (l) {
            for (int t = 0; t < 50; ++t) { l->step(); s.step(); }
            CHECK(l->state_hash() == s.state_hash());
        }
    }
    bool done = false;
    int refitted = 0;
    for (int t = 0; t < 6000 && !done; ++t) {
        s.step();
        for (const Event& e : s.take_events()) refitted += e.kind == EventKind::Refitted && e.a == f;
        done = s.buildings()[f].opt(kOptFence);
    }
    std::printf("ombygging: steingjerdet %s etter %lld tick\n", done ? "står" : "står ikke", static_cast<long long>(s.tick()));
    CHECK(done && refitted == 1 && s.buildings()[f].refit == 0 && s.books_ok());
    CHECK(!(s.refit_allowed(s.buildings()[f]) & kOptFence));
    // Ysteri i fjøset (tømmer og bord), avlyst etter litt: det som er levert, kommer tilbake
    const int barn = make_sized(s, "fjos", s.origin_x() - 14, s.origin_y(), 4, 3, 0, 0);
    CHECK(barn >= 0);
    if (barn < 0) return;
    const BuildCost cu = s.refit_cost(s.buildings()[barn], kOptUpgrade);
    CHECK(cu.timber > 0 && cu.planks > 0);
    s.debug_add(store, Good::Planks, cu.planks + 2);
    s.debug_add(store, Good::Timber, cu.timber + 2);
    s.command_refit(barn, kOptUpgrade);
    for (int t = 0; t < 4000 && s.buildings()[barn].refit_got[0] + s.buildings()[barn].refit_got[2] == 0; ++t) s.step();
    const int got = s.buildings()[barn].refit_got[0] + s.buildings()[barn].refit_got[2];
    CHECK(got > 0);
    const int64_t t_before = s.stock_totals()[gi(Good::Timber)] + s.stock_totals()[gi(Good::Planks)];
    s.command_cancel_refit(barn);
    for (int t = 0; t < 200; ++t) s.step();
    CHECK(s.buildings()[barn].refit == 0 && !s.buildings()[barn].opt(kOptUpgrade));
    CHECK(s.stock_totals()[gi(Good::Timber)] + s.stock_totals()[gi(Good::Planks)] >= t_before + got - 2);
    CHECK(s.books_ok());
    std::printf("ombygging: ysteriet avlyst med %d levert, regnskapet %s\n", got, s.books_ok() ? "stemmer" : "stemmer ikke");
}

// M48: ingen henging om sommeren; om vinteren henges fisk fra lageret; 2 fisk blir 1 tørrfisk etter 70 tørre dager;
// regn forsinker; fisk som ikke er tørr på dag 150, råtner; vareregnskapet holder; lagring tar med hjellen
static void test_m48_stockfish() {
    PeopleData d = test_people_data();
    auto v = mild_valley();
    SettlementParams p = calm_params(12);
    auto make = [&](std::unique_ptr<Settlement>& s, int& rack) {
        s = std::make_unique<Settlement>(v, d, m48_types(), 5, p);
        CHECK(s->start(80, 80));
        rack = make_sized(*s, "hjell", s->origin_x() + 16, s->origin_y() + 6, 4, 2, 0, 0);
        CHECK(rack >= 0);
    };
    std::unique_ptr<Settlement> s;
    int rack = -1;
    make(s, rack);
    if (rack < 0) return;
    CHECK(s->rack_capacity(s->buildings()[rack]) == 40);
    CHECK(s->rack_open_share(s->buildings()[rack].x, s->buildings()[rack].y, 4, 2) >= 0.7f);
    const int store = store_of(*s);
    CHECK(store >= 0);
    s->debug_add(store, Good::Grain, 1500);
    s->debug_add(store, Good::Fish, 30);
    // Sommer: ingen henging
    s->debug_set_tick(tick_of_day(0, 100));
    for (int t = 0; t < 1500; ++t) s->step();
    CHECK(s->buildings()[rack].rack_fish == 0);
    // Vinter: fisken henges
    s->debug_set_tick(tick_of_day(0, 300));
    for (int t = 0; t < 4000 && s->buildings()[rack].rack_fish < 30; ++t) s->step();
    std::printf("tørrfisk: hengt %d av 30\n", s->buildings()[rack].rack_fish);
    CHECK(s->buildings()[rack].rack_fish == 30);
    CHECK(s->books_ok());
    // Lagring
    {
        const std::vector<uint8_t> bytes = s->save();
        std::string err;
        auto l = Settlement::load(v, d, m48_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s->state_hash() && l->buildings()[rack].rack_fish == 30);
    }
    // Tørking: 70 tørre dager, så tas fisken ned som 15 tørrfisk
    s->debug_set_fish_rack(rack, 20, 0);
    for (int k = 0; k < 80; ++k) s->debug_set_weather(Weather::Dry);
    s->debug_set_tick(tick_of_day(0, 301));
    const int64_t made0 = s->produced(Good::Stockfish);
    for (int day = 0; day < 69; ++day)
        for (int t = 0; t < 66; ++t) s->step();
    CHECK(s->buildings()[rack].rack_fish == 20 && s->produced(Good::Stockfish) == made0);
    for (int t = 0; t < 3000 && s->buildings()[rack].rack_fish > 0; ++t) s->step();
    std::printf("tørrfisk: %lld tørrfisk av 20 fisk, %.1f tørkedager\n",
                static_cast<long long>(s->produced(Good::Stockfish) - made0), s->buildings()[rack].rack_dry);
    CHECK(s->buildings()[rack].rack_fish == 0 && s->produced(Good::Stockfish) - made0 == 10);
    CHECK(s->books_ok());
    // Regn: 70 regndager gir bare ca. 21 tørkedager
    make(s, rack);
    if (rack < 0) return;
    s->debug_set_tick(tick_of_day(0, 300));
    s->debug_set_fish_rack(rack, 20, 0);
    for (int k = 0; k < 75; ++k) s->debug_set_weather(Weather::Rain);
    for (int day = 0; day < 70; ++day)
        for (int t = 0; t < 66; ++t) s->step();
    std::printf("tørrfisk: %.1f tørkedager etter 70 regndager\n", s->buildings()[rack].rack_dry);
    CHECK(s->buildings()[rack].rack_fish == 20 && s->buildings()[rack].rack_dry < 25 && s->buildings()[rack].rack_dry > 15);
    // Råte: ikke tørr nok på dag 150
    s->debug_set_tick(tick_of_day(1, 140));
    s->debug_set_fish_rack(rack, 20, 10);
    s->take_events();
    const int64_t lost0 = s->lost(Good::Fish);
    for (int t = 0; t < 66 * 12; ++t) s->step();
    bool rotted = false;
    for (const Event& e : s->take_events()) rotted |= e.kind == EventKind::FishRotted && e.a == rack && e.b == 20;
    CHECK(rotted && s->buildings()[rack].rack_fish == 0 && s->lost(Good::Fish) - lost0 == 20);
    CHECK(s->books_ok());
}

static std::vector<BuildingType> m49_types() {
    std::vector<BuildingType> v = m48_types();
    BuildingType k = v[0];
    for (const BuildingType& o : v) if (o.id == "blesterovn") k = o;
    k.id = "kolmile"; k.name = "kolmile"; k.w = k.h = k.min_w = k.max_w = k.min_h = k.max_h = 3;
    k.cost_timber = 0; k.cost_stone = 0; k.work = 100; k.slots = 1; k.options = 0;
    k.mill_in = Good::Timber; k.mill_out = Good::Charcoal; k.mill_batch = 6; k.mill_yield = 4; k.mill_ticks = 132;
    k.mill_in_capacity = 12; k.stack_capacity = 24; k.mill_extra_n = 0; k.mill_tended = true;
    v.push_back(k);
    BuildingType t = k;
    t.id = "tjarebrenneri"; t.name = "tjarebrenneri"; t.cost_stone = 4; t.work = 200; t.mill_tended = false;
    t.mill_out = Good::Tar; t.mill_batch = 5; t.mill_yield = 1; t.mill_ticks = 198; t.mill_in_capacity = 10; t.stack_capacity = 10;
    t.pine = true;
    v.push_back(t);
    return v;
}

// M49: blesterovnen står uten kull, 2 malm + 2 kull → 1 jern; mila taper halve batchen ubemannet;
// tjærebrenneriet krever furuskog; tjærebredd tak gir 1,4 × levetid; tjærebredde båter fanger mer
static void test_m49_charcoal_tar() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.start_goods = {80, 40, 300, 40};
    {   // Blesterovnen
        Settlement s(mild_valley(), d, m49_types(), 5, p);
        CHECK(s.start(80, 80));
        const int oven = make_sized(s, "blesterovn", s.origin_x() + 12, s.origin_y(), 2, 2, 2);
        const int store = store_of(s);
        CHECK(oven >= 0 && store >= 0);
        if (oven < 0 || store < 0) return;
        CHECK(s.mill_extra_of(s.buildings()[oven]) == 2);
        s.debug_add(store, Good::Ore, 8);
        for (int t = 0; t < 2000; ++t) s.step();
        CHECK(s.produced(Good::Iron) == 0 && s.buildings()[oven].mill_in_stock > 0);   // malmen er inne, men ingen kull
        s.debug_add(store, Good::Charcoal, 4);
        for (int t = 0; t < 4000 && s.produced(Good::Iron) < 2; ++t) s.step();
        std::printf("kull: %lld jern av %lld malm og %lld kull\n", static_cast<long long>(s.produced(Good::Iron)),
                    static_cast<long long>(s.consumed(Good::Ore)), static_cast<long long>(s.consumed(Good::Charcoal)));
        CHECK(s.produced(Good::Iron) == 2 && s.consumed(Good::Ore) == 4 && s.consumed(Good::Charcoal) == 4);
        CHECK(s.books_ok());
    }
    {   // Mila: brenner med kølbrenner, taper halve batchen når hun går
        Settlement s(mild_valley(), d, m49_types(), 5, p);
        CHECK(s.start(80, 80));
        const int kiln = make_sized(s, "kolmile", s.origin_x() + 12, s.origin_y(), 3, 3, 1);
        CHECK(kiln >= 0);
        if (kiln < 0) return;
        // Vent til brenningen er i gang
        int burner = -1;
        for (int t = 0; t < 3000 && burner < 0; ++t) {
            s.step();
            for (size_t i = 0; i < s.agents().size(); ++i)
                if (s.agents()[i].job.kind == JobKind::Grind && s.agents()[i].job.building == kiln &&
                    s.agents()[i].state == AgentState::Working)
                    burner = static_cast<int>(i);
        }
        CHECK(burner >= 0);
        const int64_t made0 = s.produced(Good::Charcoal);
        s.command_set_workers(kiln, 0);
        s.command_all_go(s.origin_x() - 60, s.origin_y());   // alle går fra mila
        s.take_events();
        bool ruined = false;
        for (int t = 0; t < 200 && !ruined; ++t) {
            s.step();
            for (const Event& e : s.take_events()) ruined |= e.kind == EventKind::KilnRuined && e.a == kiln;
        }
        std::printf("kull: mila ødelagt %d, %lld kull av den halve batchen\n", ruined,
                    static_cast<long long>(s.produced(Good::Charcoal) - made0));
        CHECK(ruined && s.produced(Good::Charcoal) - made0 == 2);
        CHECK(s.books_ok());
    }
    {   // Tjærebrenneriet krever furuskog; tjærebredd tak og båter
        Settlement s(mild_valley(), d, m49_types(), 5, p);
        CHECK(s.start(80, 80));
        const int tb = s.type_index("tjarebrenneri");
        CHECK(s.pine_share(s.origin_x() + 10, s.origin_y(), 3, 3) < 0.4f);
        CHECK(!s.pine_ok(tb, s.origin_x() + 10, s.origin_y()));
        Valley pv = make_test_valley(160, 160);
        pv.t_winter = GridF(160, 160, 2.f);
        for (auto& g : pv.vegetation.d) g = kVConifer;
        Settlement sp(share(pv), d, m49_types(), 5, p);
        CHECK(sp.start(80, 80));
        CHECK(sp.pine_ok(tb, sp.origin_x() + 10, sp.origin_y()));
        // Tjærebredd tak: 3×3-hus trenger 1 tjære og får 1,4 × levetid
        const int plain = make_sized(s, "tommerhus", s.origin_x() + 14, s.origin_y() + 8, 3, 3, 0, 0);
        const int tarh = make_sized(s, "tommerhus", s.origin_x() + 14, s.origin_y() - 8, 3, 3, 0, kOptTar);
        CHECK(plain >= 0 && tarh >= 0);
        if (plain < 0 || tarh < 0) return;
        CHECK(s.tar_need(s.buildings()[tarh]) == 1 && s.tar_need(s.buildings()[plain]) == 0);
        CHECK(!s.tarred(s.buildings()[tarh]));
        s.debug_add(store_of(s), Good::Tar, 3);
        for (int t = 0; t < 3000 && !s.tarred(s.buildings()[tarh]); ++t) s.step();
        CHECK(s.tarred(s.buildings()[tarh]));
        const float ratio = s.life_years(s.buildings()[tarh]) / s.life_years(s.buildings()[plain]);
        std::printf("tjære: levetid × %.2f\n", ratio);
        CHECK(std::abs(ratio - 1.4f) < 1e-3f);
        CHECK(s.books_ok());
        const std::vector<uint8_t> bytes = s.save();
        std::string err;
        auto l = Settlement::load(mild_valley(), d, m49_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s.state_hash() && l->tarred(l->buildings()[tarh]));
    }
}

// M50: krøniken begynner med grunnleggelsen, får fødsler og dødsfall, overlever lagring, og kuttet tar aldri
// dødsfall; gårdsnavnene er like for samme bygd og unike i bygda
static void test_m50_book() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    auto run = [&](std::unique_ptr<Settlement>& s, std::vector<int>& houses) {
        s = std::make_unique<Settlement>(mild_valley(), d, m49_types(), 5, p);
        CHECK(s->start(80, 80));
        const int ox = s->origin_x(), oy = s->origin_y();
        const int spots[][2] = {{14, 0}, {-14, 0}, {0, 14}, {0, -14}, {14, 14}, {-14, -14}, {20, -10}, {-20, 10}};
        for (auto& sp : spots) {
            const int h = make_sized(*s, "tommerhus", ox + sp[0], oy + sp[1], 3, 3, 0, 0);
            CHECK(h >= 0);
            if (h >= 0) houses.push_back(h);
        }
    };
    std::unique_ptr<Settlement> s, s2;
    std::vector<int> houses, houses2;
    run(s, houses);
    run(s2, houses2);
    CHECK(!s->chronicle().empty() && s->chronicle()[0].kind == EventKind::Founded);
    std::set<std::pair<int, int>> names;
    for (size_t k = 0; k < houses.size(); ++k) {
        const Building& a = s->buildings()[houses[k]];
        const Building& b = s2->buildings()[houses2[k]];
        CHECK(a.farm_name >= 0 && a.farm_name == b.farm_name && a.farm_prefix == b.farm_prefix);
        names.insert({a.farm_name, a.farm_prefix});
    }
    std::printf("bygdebok: %zu hus, %zu ulike gårdsnavn\n", houses.size(), names.size());
    CHECK(names.size() == houses.size());
    int done_events = 0;
    for (const Event& e : s->chronicle()) done_events += e.kind == EventKind::BuildingDone;
    CHECK(done_events >= static_cast<int>(houses.size()));
    // Et dødsfall kommer med (også om take_events tømmer meldingene først)
    s->kill(1, DeathCause::OldAge);
    s->step();
    s->take_events();
    bool death = false;
    for (const Event& e : s->chronicle()) death |= e.kind == EventKind::Death && e.a == 1;
    CHECK(death);
    // Lagring
    {
        const std::vector<uint8_t> bytes = s->save();
        std::string err;
        auto l = Settlement::load(mild_valley(), d, m49_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l && l->chronicle().size() == s->chronicle().size() && l->state_hash() == s->state_hash());
        CHECK(l && l->buildings()[houses[0]].farm_name == s->buildings()[houses[0]].farm_name);
    }
    // Taket: vanlige hendelser kuttes, dødsfall og grunnleggelsen aldri
    s->debug_set_chronicle_cap(50);
    for (int k = 0; k < 40; ++k) s->debug_chronicle_add(EventKind::Death, 1000 + k, 1);
    for (int k = 0; k < 200; ++k) s->debug_chronicle_add(EventKind::Birth, k, k);
    int deaths = 0;
    bool founded = false;
    for (const Event& e : s->chronicle()) {
        deaths += e.kind == EventKind::Death && e.a >= 1000;
        founded |= e.kind == EventKind::Founded;
    }
    std::printf("bygdebok: %zu i krøniken etter kuttet, %d av 40 dødsfall\n", s->chronicle().size(), deaths);
    CHECK(deaths == 40 && founded && s->chronicle().size() <= 50);
}

// M51: urtebua (sist, så de andre typene beholder indeksen)
static std::vector<BuildingType> m51_types() {
    std::vector<BuildingType> v = m49_types();
    BuildingType t = v[0];
    for (const BuildingType& o : v) if (o.id == "bronn") t = o;
    t.id = "urtebu"; t.name = "urtebu"; t.well = false; t.healer = true;
    t.w = t.h = t.min_w = t.max_w = t.min_h = t.max_h = 2;
    t.cost_timber = 6; t.cost_stone = 0; t.work = 150;
    v.push_back(t);
    return v;
}

static void step_day(Settlement& s) {
    const int d = s.day_of_year();
    while (s.day_of_year() == d) s.step();
}

// M51: husløse smittes oftere enn de som bor romslig; «frisk» halverer smitten; brønn fjerner blodgang;
// urtebua forkorter forløpet; sykdom kan drepe; farsott kommer ikke før 30 innbyggere og ikke oftere enn hvert 8. år
static void test_m51_sickness() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.sickness = true;
    p.sick_base = p.sick_base_winter = 0.01f;   // nok tilfeller til å måle på 200 dager
    p.sick_household = 0.f;                      // ingen smitte i husstanden: bare trangboddheten teller
    p.sick_health = 0.f;                         // ingen dør i målingen
    auto make = [&](int houses, bool well) {
        auto s = std::make_unique<Settlement>(mild_valley(), d, m51_types(), 5, p);
        CHECK(s->start(80, 80));
        const int ox = s->origin_x(), oy = s->origin_y();
        const int spots[][2] = {{14, 0}, {-14, 0}, {0, 14}, {0, -14}, {14, 14}, {-14, -14}};
        for (int k = 0; k < houses; ++k) {
            const int h = make_sized(*s, "tommerhus", ox + spots[k][0], oy + spots[k][1], 4, 4, 0, 0);
            CHECK(h >= 0);
            if (well && h >= 0) {
                const Building& b = s->buildings()[h];
                CHECK(make_sized(*s, "bronn", b.x + b.w + 1, b.y, 1, 1, 0, 0) >= 0);
            }
        }
        return s;
    };
    auto homeless = make(0, false), housed = make(6, false), wells = make(6, true);
    int homeless_now = 0;
    for (const Person& pr : housed->people()) homeless_now += !pr.dead && housed->house_of(pr.household) < 0;
    CHECK(homeless_now == 0);
    // «frisk» halverer dagens smittesjanse
    const int healthy = trait_index(d, "frisk");
    housed->debug_set_traits(0, {});
    const float c1 = housed->infection_chance(0);
    housed->debug_set_traits(0, {healthy});
    const float c2 = housed->infection_chance(0);
    CHECK(c1 > 0 && std::fabs(c2 - 0.5f * c1) < 1e-6f);
    housed->debug_set_traits(0, {});
    CHECK(homeless->infection_chance(0) > 2.f * c1);
    // 200 dager: tell nye tilfeller og blodgang
    auto run = [&](Settlement& s, int& cases, int& dysentery) {
        std::vector<uint8_t> was(s.people().size(), 0);
        cases = dysentery = 0;
        for (int day = 0; day < 200; ++day) {
            step_day(s);
            for (size_t i = 0; i < s.people().size(); ++i) {
                const uint8_t k = s.sick(static_cast<int>(i)) ? s.sickness_of(static_cast<int>(i)).kind : 0;
                if (i >= was.size()) was.resize(i + 1, 0);
                if (k != 0 && was[i] == 0) { ++cases; dysentery += k == kSickDysentery; }
                was[i] = k;
            }
        }
    };
    int hc, hd, nc, nd, wc, wd;
    run(*homeless, hc, hd);
    run(*housed, nc, nd);
    run(*wells, wc, wd);
    std::printf("sykdom: 200 dager husløse %d tilfeller (%d blodgang), i hus %d (%d), med brønn %d (%d)\n", hc, hd, nc, nd, wc, wd);
    CHECK(hc > nc * 3 / 2);
    CHECK(nd > 0 && wd == 0);
    CHECK(housed->books_ok());
    // Urtebua forkorter forløpet: 10 dager blir 8 (tellingen kan ha én dag ekstra fra dagskiftet)
    auto course = [&](Settlement& s, int id) {
        s.debug_make_sick(id, kSickCold, 10.f, 0.3f);
        int days = 0;
        while (s.sick(id) && days < 30) { step_day(s); ++days; }
        return days;
    };
    housed->debug_set_needs(2, Needs{});
    auto quiet = make(6, false);
    quiet->debug_set_traits(2, {});
    const int plain = course(*quiet, 2);
    const int hut = make_sized(*quiet, "urtebu", quiet->origin_x() + 6, quiet->origin_y() + 6, 2, 2, 0, 0);
    CHECK(hut >= 0 && quiet->healer_near(3));
    quiet->debug_set_traits(3, {});
    const int helped = course(*quiet, 3);
    std::printf("sykdom: forløp 10 dager uten urtebu %d, med %d\n", plain, helped);
    CHECK(plain >= 10 && plain <= 11 && plain - helped == 2);   // 10 dager mot ceil(10 / 1,3) = 8
    // Sykdom dreper: lungebetennelse med svak helse
    {
        SettlementParams q = calm_params(12);
        q.sickness = true;
        Settlement s(mild_valley(), d, m51_types(), 5, q);
        CHECK(s.start(80, 80));
        Needs n; n.health = 0.05f;
        s.debug_set_needs(4, n);
        s.debug_make_sick(4, kSickPneumonia, 15.f, 1.f);
        CHECK(!s.can_work(4) || s.life_age(4) < q.work_age_min);
        for (int k = 0; k < 3; ++k) step_day(s);
        CHECK(s.people()[4].dead && s.people()[4].death_cause == DeathCause::Sickness);
        CHECK(s.sick_deaths_year() == 1);
    }
    // Farsott: ikke med 12 innbyggere; med 40 kommer den, men ikke igjen før det har gått 8 år
    for (int k = 0; k < 500; ++k) housed->maybe_epidemic();
    CHECK(!housed->epidemic_active());
    {
        SettlementParams q = calm_params(40);
        q.sickness = true;
        Settlement s(mild_valley(), d, m51_types(), 5, q);
        CHECK(s.start(80, 80));
        CHECK(s.alive_count() >= 30);
        int tries = 0;
        while (!s.epidemic_active() && tries < 500) { s.maybe_epidemic(); ++tries; }
        CHECK(s.epidemic_active());
        bool started = false;
        for (const Event& e : s.take_events()) started |= e.kind == EventKind::EpidemicStarted;
        CHECK(started);
        const std::vector<uint8_t> bytes = s.save();
        std::string err;
        auto l = Settlement::load(mild_valley(), d, m51_types(), q, bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s.state_hash() && l->epidemic_active());
        s.debug_set_tick(7 * kTicksPerYear);
        for (int k = 0; k < 500; ++k) s.maybe_epidemic();
        CHECK(!s.epidemic_active());
        s.debug_set_tick(8 * kTicksPerYear);
        tries = 0;
        while (!s.epidemic_active() && tries < 500) { s.maybe_epidemic(); ++tries; }
        CHECK(s.epidemic_active());
        std::printf("sykdom: farsott etter %d forsøk i år 8\n", tries);
    }
    // Lagring tar med sykdommen
    housed->debug_make_sick(5, kSickPneumonia, 9.f, 0.5f);
    const std::vector<uint8_t> bytes = housed->save();
    std::string err;
    auto l = Settlement::load(mild_valley(), d, m51_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == housed->state_hash() && l->sick(5) && l->sickness_of(5).kind == kSickPneumonia);
}

// M51: balanse – en voksende bygd over ti år: sykdom tar noen, men er ikke hovedårsaken til død
static void test_m51_balance() {
    auto sp = growth_settlement(62, 30, true);
    CHECK(sp != nullptr);
    if (!sp) return;
    Settlement& s = *sp;
    int epidemics = 0, peak_sick = 0;
    for (int t = 0; t < 10 * kTicksPerYear; ++t) {
        s.step();
        for (const Event& e : s.take_events()) epidemics += e.kind == EventKind::EpidemicStarted;
        if (t % 66 == 0) peak_sick = std::max(peak_sick, s.sick_count());
    }
    int sick_dead = 0, dead = 0;
    for (const Person& p : s.people()) {
        sick_dead += p.dead && p.death_cause == DeathCause::Sickness;
        dead += p.dead && p.death_cause != DeathCause::MovedAway;
    }
    std::printf("sykdom over 10 år: %d døde av sykdom av %d døde, %d lever, flest syke samtidig %d, %d farsotter\n",
                sick_dead, dead, s.alive_count(), peak_sick, epidemics);
    CHECK(peak_sick > 0 && sick_dead * 2 < dead + 2);   // folk blir syke, men sykdom er ikke hovedårsaken til død
    CHECK(epidemics <= 2);
}

// M52: ulvegrava (sist, så de andre typene beholder indeksen)
static std::vector<BuildingType> m52_types() {
    std::vector<BuildingType> v = m51_types();
    BuildingType t = v.back();   // urtebua
    t.id = "ulvegrav"; t.name = "ulvegrav"; t.healer = false; t.wolf_trap = true;
    t.cost_timber = 0; t.cost_stone = 3; t.work = 300;
    v.push_back(t);
    return v;
}

// M52: ingen angrep uten rovdyr; vern 0,9 gir nær null; dyretallet går ikke under 0; jakt senker trykket, som vokser
// tilbake; trykket regnes fra dalen og følger med lagringen
static void test_m52_predators() {
    PeopleData d = test_people_data();
    SettlementParams p = barn_params();
    p.predators = true;
    p.guard_dog = 0.6f;   // hund + ulvegrav = 0,9
    auto make = [&]() {
        auto s = std::make_unique<Settlement>(mild_valley(), d, m52_types(), 21, p);
        CHECK(s->start(80, 80));
        return s;
    };
    auto s = make();
    CHECK(s->wolf_base() >= 0.f && s->wolf_base() <= 1.f && s->bear_base() >= 0.f && s->bear_base() <= 1.f);
    const int f = fold_with_sheep(*s, 12);
    CHECK(f >= 0);
    if (f < 0) return;
    while (s->buy_cow_problem(f) == 0) { s->command_buy_cow(f); s->step(); }
    const int sheep = s->buildings()[f].cows;
    CHECK(sheep >= 10 && s->pastured(s->buildings()[f]));
    s->debug_set_tick(tick_of_day(0, 100));   // sommer: dyrene er på beite
    // Uten rovdyr: ingen angrep
    s->debug_set_predators(0.f, 0.f);
    for (int k = 0; k < 300; ++k) s->predator_day();
    CHECK(s->buildings()[f].cows == sheep && s->predator_taken_year() == 0);
    // Fullt trykk uten vern: dyr tas, men aldri under 0
    auto open = make();
    const int f2 = fold_with_sheep(*open, 12);
    while (open->buy_cow_problem(f2) == 0) { open->command_buy_cow(f2); open->step(); }
    open->debug_set_tick(tick_of_day(0, 100));
    open->debug_set_predators(1.f, 1.f);
    int attacks = 0;
    for (int k = 0; k < 200; ++k) {
        open->predator_day();
        CHECK(open->buildings()[f2].cows >= 0);
        for (const Event& e : open->take_events()) attacks += e.kind == EventKind::PredatorAttack;
    }
    // Vern 0,9: hund på lageret og ulvegrav i nærheten
    const int store = store_of(*s);
    CHECK(store >= 0);
    s->debug_add(store, Good::Dog, 1);
    const Building& fb = s->buildings()[f];
    const int trap = make_sized(*s, "ulvegrav", fb.x + fb.w + 2, fb.y, 2, 2, 0, 0);
    CHECK(trap >= 0);
    std::printf("rovdyr: vern %.2f\n", s->predator_protection(f));
    CHECK(std::fabs(s->predator_protection(f) - 0.9f) < 1e-5f);
    s->debug_set_tick(tick_of_day(0, 100));
    s->debug_set_predators(1.f, 1.f);
    int guarded = 0;
    for (int k = 0; k < 1000; ++k) {
        s->predator_day();
        for (const Event& e : s->take_events()) guarded += e.kind == EventKind::PredatorAttack;
    }
    std::printf("rovdyr: fullt trykk – %d angrep på 200 sommerdager uten vern (%d dyr tatt), %d på 1000 dager med vern 0,9\n",
                attacks, open->predator_taken_year(), guarded);
    CHECK(attacks >= 3 && open->buildings()[f2].cows >= 0);
    CHECK(guarded <= 12);   // uten vern ventes ca. 40 angrep på 1000 dager
    // Jakt senker trykket; uten jegere vokser det tilbake mot utgangsverdien. Elgskog gir mer ulv.
    {
        SettlementParams q = calm_params(10);
        q.predators = true;
        Settlement h(share(hunt_valley()), d, m52_types(), 5, q);
        CHECK(h.start(80, 80));
        Settlement plain(share(make_test_valley(160, 160)), d, m52_types(), 5, q);
        CHECK(plain.start(80, 80));
        std::printf("rovdyr: utgangstrykk ulv %.3f med elgskog, %.3f uten\n", h.wolf_base(), plain.wolf_base());
        CHECK(h.wolf_base() > plain.wolf_base());
        const int hut = make_done(h, "jegerbu", 108, 80, 2);
        CHECK(hut >= 0);
        if (hut < 0) return;
        for (int t = 0; t < 600 && h.buildings()[hut].workers.size() < 2; ++t) h.step();
        CHECK(h.buildings()[hut].workers.size() == 2);
        h.debug_set_predators(0.5f, 0.5f);
        for (int k = 0; k < 100; ++k) h.predator_day();
        const float hunted = h.wolf_pressure();
        CHECK(hunted < 0.5f - 0.1f);
        plain.debug_set_predators(0.5f, 0.5f);   // uten jegere: fra 0,2 tilbake mot 0,5
        plain.debug_set_pressure(0.2f, 0.2f);
        for (int k = 0; k < 100; ++k) plain.predator_day();
        std::printf("rovdyr: trykk 0,5 → %.3f etter 100 dager med 2 jegere; 0,2 → %.3f etter 100 dager uten\n", hunted,
                    plain.wolf_pressure());
        CHECK(std::fabs(plain.wolf_pressure() - 0.25f) < 1e-4f);
        CHECK(h.books_ok());
    }
    CHECK(s->books_ok());
    // Lagring
    const std::vector<uint8_t> bytes = s->save();
    std::string err;
    auto l = Settlement::load(mild_valley(), d, m52_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s->state_hash() && std::fabs(l->wolf_pressure() - s->wolf_pressure()) < 1e-6f);
}

// M53: øving gir nivåer (avtakende); høyt nivå gir raskere arbeid; arv ved 15 år (og skolestua); den flinkeste får
// arbeidsplassen; ferdighetene følger med lagringen
static void test_m53_skills() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    auto s = std::make_unique<Settlement>(mild_valley(), d, m52_types(), 5, p);
    CHECK(s->start(80, 80));
    // Grunnleggerne får nivåer neste dag (uten tilfeldighet), likt i to bygder
    auto s2 = std::make_unique<Settlement>(mild_valley(), d, m52_types(), 5, p);
    CHECK(s2->start(80, 80));
    s->skills_day(); s2->skills_day();   // ellers neste dag
    int adults = 0, nonzero = 0;
    for (const Person& pr : s->people()) {
        if (!pr.came_of_age) continue;
        ++adults;
        for (int k = 0; k < kSkillCount; ++k) nonzero += pr.skills[k] > 0;
        CHECK(pr.skills == s2->people()[pr.id].skills);
    }
    CHECK(adults > 0 && nonzero > 0);
    // Øving: 10 poeng til nivå 1, så 11 til nivå 2
    Person& a = s->debug_person(0);
    a.skills.fill(0); a.skill_xp.fill(0);
    for (int k = 0; k < 10; ++k) s->practice(0, kSkillFarm);
    CHECK(a.skills[kSkillFarm] == 1);
    for (int k = 0; k < 10; ++k) s->practice(0, kSkillFarm);
    CHECK(a.skills[kSkillFarm] == 1);
    s->practice(0, kSkillFarm);
    CHECK(a.skills[kSkillFarm] == 2);
    // Nivå 50 gir en linje i livshistorien
    a.skills[kSkillFarm] = 49; a.skill_xp[kSkillFarm] = 58;
    s->practice(0, kSkillFarm);
    bool skilled = false;
    for (const LifeEvent& e : s->life_log(0).events) skilled |= e.kind == LifeKind::Skilled && e.a == kSkillFarm * 100 + 50;
    CHECK(a.skills[kSkillFarm] == 50 && skilled);
    // Tempo: nivå 100 gir ca. 1/3 ekstra arbeid, nivå 50 1/5, nivå 0 ingenting
    auto extra = [&](int lvl) {
        s->debug_person(1).skills[kSkillWood] = static_cast<uint8_t>(lvl);
        const int64_t t0 = s->tick();
        int n = 0;
        for (int t = 0; t < 3000; ++t) { s->debug_set_tick(t0 + t); n += s->skill_extra(1, JobKind::Fell); }
        s->debug_set_tick(t0);
        return n;
    };
    const int e0 = extra(0), e50 = extra(50), e100 = extra(100);
    std::printf("ferdigheter: ekstra arbeid på 3000 tick – nivå 0: %d, 50: %d, 100: %d\n", e0, e50, e100);
    CHECK(e0 == 0 && e50 == 600 && e100 == 1000);
    // Hele kjeden: tømmerhogger med nivå 100 feller mer enn med nivå 0
    auto felled = [&](int lvl) {
        auto t = std::make_unique<Settlement>(share(forest_valley(160, 0.3, 8, 21)), d, m52_types(), 56, p);
        CHECK(t->start(60, 60));
        t->skills_day();
        for (const Person& pr : t->people()) t->debug_person(pr.id).skills[kSkillWood] = static_cast<uint8_t>(lvl);
        make_done(*t, "tommerhogst", 100, 100, 4);
        for (int k = 0; k < 6000; ++k) t->step();
        return t->timber_felled();
    };
    const int64_t f0 = felled(0), f100 = felled(100);
    std::printf("ferdigheter: felte trær på 6000 tick – nivå 0: %lld, nivå 100: %lld\n", static_cast<long long>(f0),
                static_cast<long long>(f100));
    CHECK(f100 > f0);
    // Arv: barnet får 25 % av den flinkeste forelderen; skolestua gir +10 i håndverk og bygging
    const int child = 6;
    Person& c = s->debug_person(child);
    s->debug_person(2).skills.fill(0);
    s->debug_person(3).skills.fill(0);
    s->debug_person(2).skills[kSkillWood] = 80;
    s->debug_person(3).skills[kSkillWood] = 40;
    s->debug_person(3).skills[kSkillCraft] = 60;
    c.mother = 2; c.father = 3; c.birth_tick = 1; c.came_of_age = false; c.school_days = 1 << 20;
    s->debug_set_age(child, p.work_age_min + 0.1);
    s->skills_day();
    std::printf("ferdigheter: arv hogst %d, håndverk %d, bygging %d\n", c.skills[kSkillWood], c.skills[kSkillCraft], c.skills[kSkillBuild]);
    CHECK(c.came_of_age && c.skills[kSkillWood] == 20 && c.skills[kSkillCraft] == 15 + 10 && c.skills[kSkillBuild] == 10);
    // Arbeidsfordeling: den flinkeste i jordbruk får åkeren
    int best = -1;
    for (const Person& pr : s->people()) {
        if (pr.dead || !s->can_work(pr.id)) continue;
        s->debug_person(pr.id).skills[kSkillFarm] = 5;
        if (best < 0 && pr.id > 4) best = pr.id;
    }
    CHECK(best >= 0);
    s->debug_person(best).skills[kSkillFarm] = 90;
    const int field = make_sized(*s, "aker", s->origin_x() + 14, s->origin_y() + 8, 4, 4, 1);
    CHECK(field >= 0);
    if (field < 0) return;
    for (int t = 0; t < 200 && s->buildings()[field].workers.empty(); ++t) s->step();
    CHECK(s->buildings()[field].workers.size() == 1 && s->buildings()[field].workers[0] == best);
    // Lagring
    const std::vector<uint8_t> bytes = s->save();
    std::string err;
    auto l = Settlement::load(mild_valley(), d, m52_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s->state_hash() && l->people()[child].skills == c.skills);
}

// M54: kårstua (sist, så de andre typene beholder indeksen)
static std::vector<BuildingType> m54_types() {
    std::vector<BuildingType> v = m52_types();
    BuildingType t = v[0];
    for (const BuildingType& o : v) if (o.id == "tommerhus") t = o;
    t.id = "karstue"; t.name = "karstue"; t.retire_house = true;
    t.w = t.min_w = t.max_w = 2; t.h = t.min_h = t.max_h = 3; t.cost_timber = 10; t.beds = 2; t.options = 0;
    v.push_back(t);
    return v;
}

// M54: skiftet skjer når arvingen er gift og bor hjemme og en forelder er 55; foreldrene blir kårfolk i kårstua eller
// som innerster; søsken som ikke arver, blir husmenn; eldste sønn etter gammel skikk; arv ved dødsfall
static void test_m54_odel() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(16);
    auto s = std::make_unique<Settlement>(mild_valley(), d, m54_types(), 5, p);
    CHECK(s->start(80, 80));
    const int ox = s->origin_x(), oy = s->origin_y();
    std::set<int> used;
    // Grunnleggerne er par: løs opp et par og gi personen fri (ugift) til testen
    auto free_person = [&](int avoid_household, int sex) {
        for (const Person& pr : s->people()) {
            if (pr.dead || used.count(pr.id) || pr.household == avoid_household) continue;
            if (sex >= 0 && static_cast<int>(pr.sex) != sex) continue;
            if (pr.partner >= 0) { s->debug_person(pr.partner).partner = -1; used.insert(pr.partner); }
            s->debug_person(pr.id).partner = -1;
            used.insert(pr.id);
            return pr.id;
        }
        return -1;
    };
    const int house = make_sized(*s, "tommerhus", ox + 14, oy, 4, 4, 0, 0);
    CHECK(house >= 0);
    if (house < 0) return;
    const int h = s->buildings()[house].household;
    CHECK(h >= 0);
    if (h < 0) return;
    const int head = s->household_head(h);
    used.insert(head);
    used.insert(s->people()[head].partner);
    // To barn (den eldste skal arve) og en ektefelle til arvingen
    std::vector<int> kids;
    for (int k = 0; k < 2; ++k) {
        const int c = free_person(h, -1);
        CHECK(c >= 0);
        if (c < 0) return;
        s->debug_move(c, h);
        s->debug_person(c).mother = head;
        s->debug_person(c).father = -1;
        s->debug_person(head).children.push_back(c);
        kids.push_back(c);
    }
    s->debug_set_age(head, 58);
    s->debug_set_age(kids[0], 27);
    s->debug_set_age(kids[1], 22);
    const int heir = kids[0];
    CHECK(s->heir_of(h) == heir);
    const int spouse = free_person(h, s->people()[heir].sex == Sex::Male ? static_cast<int>(Sex::Female) : static_cast<int>(Sex::Male));
    CHECK(spouse >= 0);
    if (spouse < 0) return;
    s->debug_set_age(spouse, 25);
    // Ingen skifte før giftermålet
    s->odel_day();
    CHECK(s->buildings()[house].household == h);
    const bool heir_male = s->people()[heir].sex == Sex::Male;
    s->debug_marry(heir_male ? spouse : heir, heir_male ? heir : spouse);
    if (s->people()[heir].household != h) s->debug_move(heir, h);   // bor hjemme
    if (s->people()[spouse].household != h) s->debug_move(spouse, h);
    // Eldste sønn etter gammel skikk: er den eldste ei datter og den yngre en sønn, går garden til ham
    s->set_heir_rule(kHeirEldestSon);
    const int son_heir = s->heir_of(h);
    CHECK(s->people()[son_heir].sex == Sex::Male || (s->people()[kids[0]].sex == Sex::Female && s->people()[kids[1]].sex == Sex::Female));
    s->set_heir_rule(kHeirEldestChild);
    // Skiftet: arvingen og ektefellen tar over huset, foreldrene blir innerster (ingen kårstue)
    s->take_events();
    s->odel_day();
    const int nh = s->buildings()[house].household;
    CHECK(nh != h && s->people()[heir].household == nh && s->people()[spouse].household == nh);
    const auto& lodgers = s->buildings()[house].lodgers;
    CHECK(std::find(lodgers.begin(), lodgers.end(), h) != lodgers.end());
    CHECK(s->people()[head].kaar && s->people()[head].household == h);
    CHECK(s->household_class(h) == HouseholdClass::Cottar && s->household_class(nh) == HouseholdClass::Farmer);
    CHECK(s->people()[kids[1]].household == h);   // søsknet som ikke arver, blir igjen hos foreldrene
    bool taken = false;
    for (const Event& e : s->take_events()) taken |= e.kind == EventKind::FarmTaken && e.a == house && e.b == heir;
    CHECK(taken);
    bool took = false;
    for (const LifeEvent& e : s->life_log(heir).events) took |= e.kind == LifeKind::TookFarm;
    CHECK(took);
    // Kårfolk arbeider ikke i åkeren
    CHECK(!s->kaar_can_work_at(head, s->building_types()[s->type_index("aker")]));
    // Kårstue: en ledig kårstue nær et annet hus tar imot foreldrene der
    const int h2house = make_sized(*s, "tommerhus", ox - 16, oy, 4, 4, 0, 0);
    CHECK(h2house >= 0);
    if (h2house < 0) return;
    const Building& hb2 = s->buildings()[h2house];
    const int stue = make_sized(*s, "karstue", hb2.x + hb2.w + 1, hb2.y, 2, 3, 0, 0);
    CHECK(stue >= 0 && s->buildings()[stue].household < 0);   // ingen flytter inn i en ledig kårstue
    int h2 = s->buildings()[h2house].household;
    if (h2 < 0 || h2 == h || h2 == nh) {   // huset sto ledig: gi det til en ny husstand med et fritt par
        const int a = free_person(-1, static_cast<int>(Sex::Female));
        CHECK(a >= 0);
        if (a < 0) return;
        h2 = s->people()[a].household;
        s->debug_person(a).partner = -1;
    }
    const int head2 = s->household_head(h2);
    s->debug_set_age(head2, 60);
    const int kid2 = free_person(h2, -1);
    CHECK(kid2 >= 0);
    if (kid2 < 0) return;
    s->debug_move(kid2, h2);
    s->debug_person(kid2).mother = head2;
    s->debug_person(head2).children.push_back(kid2);
    s->debug_set_age(kid2, 26);
    const int sp2 = free_person(h2, s->people()[kid2].sex == Sex::Male ? static_cast<int>(Sex::Female) : static_cast<int>(Sex::Male));
    CHECK(sp2 >= 0);
    if (sp2 < 0) return;
    const bool m2 = s->people()[kid2].sex == Sex::Male;
    s->debug_marry(m2 ? sp2 : kid2, m2 ? kid2 : sp2);
    if (s->people()[kid2].household != h2) s->debug_move(kid2, h2);
    if (s->people()[sp2].household != h2) s->debug_move(sp2, h2);
    if (s->buildings()[h2house].household == h2) {
        const int store = store_of(*s);
        if (store >= 0) s->debug_add(store, Good::Grain, 400);   // mat for mer enn 20 dager: kårfolket er fornøyd
        s->odel_day();
        CHECK(s->buildings()[stue].household == h2 && s->people()[head2].kaar);
        CHECK(s->buildings()[h2house].household == s->people()[kid2].household);
        bool kaar_mood = false;
        for (const MoodPart& mp : s->mood_parts(head2)) kaar_mood |= mp.reason == MoodReason::Kaar && mp.value == p.mood_kaar;
        CHECK(kaar_mood);
    } else {
        std::printf("odel: (hopper over kårstua – huset fikk en annen husstand)\n");
    }
    // Arv ved dødsfall: arvingen og ektefellen dør; ungdommens søsken (innerst hos kårfolket) arver huset
    const int head3 = s->household_head(nh);
    const int out = kids[1];
    s->debug_person(out).mother = head3;
    s->debug_person(head3).children.push_back(out);
    std::vector<int> members = s->households()[nh].members;
    for (int m : members) if (!s->people()[m].dead) s->kill(m, DeathCause::OldAge);
    std::printf("odel: skifte i hus %d; etter dødsfallene eies huset av husstand %d (arvingen bor i %d)\n", house,
                s->buildings()[house].household, s->people()[out].household);
    CHECK(s->buildings()[house].household == s->people()[out].household && s->people()[out].household == h);
    const auto& lod = s->buildings()[house].lodgers;
    CHECK(std::find(lod.begin(), lod.end(), h) == lod.end());
    // Lagring
    const std::vector<uint8_t> bytes = s->save();
    std::string err;
    auto l = Settlement::load(mild_valley(), d, m54_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s->state_hash() && l->people()[head].kaar);
}

// M55: juleøl, jul med humør, fattig jul uten korn, høytider av, lagring
static void test_m55_holidays() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    p.holidays = true;
    p.start_goods = {30, 40, 900, 0, 0, 0};
    auto v = mild_valley();
    {
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 7, p);
        CHECK(s->start(80, 80));
        run_to_day(*s, 254);
        const int64_t before = s->goods_in_world(Good::Grain);
        run_to_day(*s, 255);
        CHECK(s->goods_in_world(Good::Grain) < before);   // juleølet er brygget
        run_to_day(*s, 263);
        CHECK(s->holiday_today() == 1 + kHolidayKindYule);
        CHECK(s->holiday_mood() > 0);
        bool reason = false;
        for (const MoodPart& m : s->mood_parts(0))
            if (m.reason == MoodReason::Holiday && m.value > 0) reason = true;
        CHECK(reason);
        bool started = false;
        for (const Event& e : s->take_events())
            if (e.kind == EventKind::HolidayStarted && e.a == kHolidayKindYule) started = true;
        CHECK(started);
        CHECK(s->books_ok());
        // Lagring midt i julen
        const std::vector<uint8_t> bytes = s->save();
        std::string err;
        auto a = load_bytes(v, bytes, &err), b = load_bytes(v, bytes, &err);
        CHECK(a && b);
        if (a && b) {
            CHECK(a->holiday_today() == 1 + kHolidayKindYule);
            CHECK(a->holiday_mood() == s->holiday_mood());
            for (int t = 0; t < 300; ++t) { a->step(); b->step(); }
            CHECK(a->state_hash() == b->state_hash());
        }
        run_to_day(*s, 290);
        CHECK(s->holiday_today() == 0);
    }
    {
        // Ingen korn: fattig jul med minus i humøret
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 7, p);
        CHECK(s->start(80, 80));
        run_to_day(*s, 250);
        s->take_from_stores(Good::Grain, 1 << 30);
        run_to_day(*s, 262);
        bool poor = false;
        for (const Event& e : s->take_events())
            if (e.kind == EventKind::PoorHoliday) poor = true;
        CHECK(poor);
        CHECK(s->holiday_today() == 0);
        CHECK(s->holiday_mood() < 0);
    }
    {
        // Tinget har tatt bort høytidene
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 7, p);
        CHECK(s->start(80, 80));
        s->set_holidays_on(0);
        run_to_day(*s, 263);
        CHECK(s->holiday_today() == 0);
        CHECK(s->holiday_mood() == 0);
    }
    {
        // Sankthans
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 7, p);
        CHECK(s->start(80, 80));
        run_to_day(*s, p.midsummer_day);
        CHECK(s->holiday_today() == 1 + kHolidayKindMidsummer);
        const auto [bx, by] = s->bonfire_spot();
        CHECK(bx >= 0 && by >= 0);
    }
}

// M56: fløting – mottakerne nedover elva, stokker uten lense går tapt, lensa fanger dem, ingen drift utenfor
// fløtingstida, hoggerne bærer stokkene til elva, regnskapet går opp og lagring beholder stokkene i elva
static std::vector<BuildingType> m56_types() {
    std::vector<BuildingType> v = default_building_types();
    for (BuildingType& t : v)
        if (t.id == "tommerhogst") t.floats = true;
    BuildingType b = v[0];
    for (const BuildingType& o : v) if (o.id == "tommerhogst") b = o;
    b.id = "lense"; b.name = "lense"; b.floats = false; b.boom = true; b.walkable = true;
    b.w = b.min_w = b.max_w = 2; b.h = b.min_h = b.max_h = 2; b.cost_timber = 6; b.slots = 1; b.radius = 8; b.options = 0;
    v.push_back(b);
    return v;
}

static void test_m56_floating() {
    PeopleData d = test_people_data();
    SettlementParams p = river_params();
    p.start_goods = {30, 40, 900, 0, 0, 0};
    Valley base = river_valley(80.f);
    for (int y = 20; y <= 36; ++y)   // skog vest for elva
        for (int x = 44; x <= 54; ++x)
            if ((x + y) % 2 == 0) { base.objects(x, y) = make_object(kOConifer, 5); base.vegetation(x, y) = kVConifer; }
    auto v = share(base);
    const int W = v->w;
    {
        // Uten lense: stokkene driver nordover ut i havet og er tapt
        auto s = std::make_unique<Settlement>(v, d, m56_types(), 5, p);
        CHECK(s->start(30, 40));
        CHECK(s->floatable(30 * W + 61));
        CHECK(!s->floatable(30 * W + 30));
        int t = 30 * W + 61, n = 0;
        while (t >= 0 && n < 200) { t = s->float_receiver(t); ++n; }
        CHECK(t == -2 && n < 40);   // nordover til havet
        s->debug_float_logs(30 * W + 61, 20);
        CHECK(s->floating_count() == 20);
        for (int k = 0; k < 300; ++k) s->step();   // ingen fløtingstid: stokkene ligger fast
        CHECK(s->floating_count() == 20);
        CHECK(s->books_ok());
        s->debug_set_float_season(true);
        run_days(*s, 1);
        s->step();
        CHECK(s->float_season());
        for (int k = 0; k < 100; ++k) s->step();
        CHECK(s->floating_count() == 0);
        CHECK(s->books_ok());
        s->take_events();
        s->debug_set_float_season(false);
        run_days(*s, 2);
        bool done = false;
        for (const Event& e : s->take_events())
            if (e.kind == EventKind::FloatingDone && e.a == 0 && e.b == 20) done = true;
        CHECK(done);
    }
    {
        // Med lense ved y 15: stokkene kommer fram og bæres til lageret av lensearbeideren
        auto s = std::make_unique<Settlement>(v, d, m56_types(), 5, p);
        CHECK(s->start(30, 40));
        const int lense = s->type_index("lense");
        CHECK(lense >= 0);
        CHECK(!s->can_place(lense, 30, 30));   // langt fra elva
        CHECK(s->can_place(lense, 58, 14));
        const int boom = make_sized(*s, "lense", 58, 14, 2, 2, 1);
        CHECK(boom >= 0);
        if (boom < 0) return;
        const int store = make_sized(*s, "lager", 40, 12, 6, 6, 0);
        CHECK(store >= 0);
        const int timber0 = s->stock_total();
        s->debug_set_float_season(true);
        run_days(*s, 1);
        s->step();
        s->debug_float_logs(30 * W + 61, 20);
        // Lagring med stokker i elva
        {
            const std::vector<uint8_t> bytes = s->save();
            std::string err;
            auto a = Settlement::load(v, test_people_data(), m56_types(), p, bytes.data(), bytes.size(), &err);
            CHECK(a != nullptr);
            if (a) {
                CHECK(a->floating_count() == 20 && a->float_season());
                CHECK(a->state_hash() == s->state_hash());
            }
        }
        for (int k = 0; k < 40; ++k) s->step();
        CHECK(s->floating_count() == 0);
        int ground = 0;
        for (auto& [tile, c] : s->ground_items()) ground += c;
        CHECK(ground >= 19);   // nesten alle kom fram (2 % per 100 ruter)
        CHECK(s->books_ok());
        for (int k = 0; k < 3000; ++k) s->step();
        CHECK(s->stock_total() >= timber0 + 19);   // lensearbeideren bærer dem til lageret
        CHECK(s->books_ok());
    }
    {
        // Hoggerne bærer stokkene til elva i fløtingstida
        auto s = std::make_unique<Settlement>(v, d, m56_types(), 5, p);
        CHECK(s->start(30, 40));
        const int boom = make_sized(*s, "lense", 58, 14, 2, 2, 1);
        const int hogst = make_sized(*s, "tommerhogst", 50, 28, 2, 2, 3);
        CHECK(boom >= 0 && hogst >= 0);
        if (hogst < 0) return;
        CHECK(s->float_ok(s->buildings()[hogst]));
        s->command_set_float(hogst, true);
        s->debug_set_float_season(true);
        run_days(*s, 1);
        s->step();
        CHECK(s->buildings()[hogst].float_logs);
        bool dropped = false;
        for (int k = 0; k < 3000 && !dropped; ++k) {
            s->step();
            for (int id = 0; id < static_cast<int>(s->people().size()); ++id)
                if (s->agents()[id].job.kind == JobKind::DropLogs) dropped = true;
        }
        CHECK(dropped);
        CHECK(s->books_ok());
    }
}

// M57: vintervei – islegging etter kalde dager, vei over isen, isgang redder folk, usikker is kan ta liv, slede
static Valley lake_band_valley(float winter) {
    Valley v = make_test_valley(120, 80);
    for (int y = 0; y < 80; ++y)
        for (int x = 60; x <= 62; ++x) set_lake(v, x, y);
    v.t_winter = GridF(120, 80, winter);
    return v;
}

static bool on_ice(const Settlement& s, const Valley& v) {
    for (const Agent& a : s.agents()) {
        const int x = static_cast<int>(std::floor(a.x)), y = static_cast<int>(std::floor(a.y));
        if (a.state != AgentState::Dead && x >= 60 && x <= 62 && v.lake(x, y)) return true;
    }
    return false;
}

static void test_m57_winter_road() {
    PeopleData d = test_people_data();
    SettlementParams p = river_params();
    p.start_goods = {30, 40, 900, 0, 0, 0};
    {
        // Islegging etter ti kalde dager, så trygg is etter en uke og en kortere vei over
        auto v = share(lake_band_valley(-25.f));
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, p);
        CHECK(s->start(30, 40));
        CHECK(!s->passable(61, 40));
        CHECK(s->debug_region_at(90.5f, 40.5f) != s->debug_region_at(30.5f, 40.5f));
        bool froze = false, safe = false;
        int froze_day = -1;
        for (int k = 0; k < 4 * 365 * 70 && !safe; ++k) {
            s->step();
            if (s->ice() && !froze) { froze = true; froze_day = s->day_of_year(); }
            for (const Event& e : s->take_events()) safe = safe || e.kind == EventKind::IceSafe;
        }
        CHECK(froze && safe);
        std::printf("vintervei: isen la seg dag %d og bar etter %d dager\n", froze_day, s->ice_days());
        CHECK(s->passable(61, 40));
        CHECK(s->debug_region_at(90.5f, 40.5f) == s->debug_region_at(30.5f, 40.5f));
        CHECK(s->books_ok());
        // Lagring med is
        const std::vector<uint8_t> bytes = s->save();
        std::string err;
        auto a = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(a != nullptr);
        if (a) CHECK(a->ice() && a->passable(61, 40) && a->state_hash() == s->state_hash());
    }
    {
        // Isgang: de som står på isen, reddes hjem
        auto v = share(lake_band_valley(-4.f));
        SettlementParams q = p;
        q.ice_drown = 0.f;
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, q);
        CHECK(s->start(30, 40));
        s->debug_set_ice(true, 10);
        CHECK(!s->ice_unsafe() && s->passable(61, 40));
        s->command_all_go(90, 40);
        bool there = false;
        for (int k = 0; k < 3000 && !there; ++k) { s->step(); there = on_ice(*s, *v); }
        CHECK(there);
        s->debug_set_ice(false, 0);
        CHECK(!s->passable(61, 40));
        CHECK(!on_ice(*s, *v));
        for (const Agent& ag : s->agents())
            if (ag.state != AgentState::Dead) CHECK(s->debug_region_at(ag.x, ag.y) == s->debug_region_at(30.5f, 40.5f));
    }
    {
        // v0.98: bygda på den minste bredden (øst, 57 kolonner mot 60 i vest). Etter isgangen er den fortsatt hjemme:
        // før ble hjemmeområdet den største biten av det islagte området, og alle ble flyttet bort fra lageret
        auto v = share(lake_band_valley(-4.f));
        SettlementParams q = p;
        q.ice_drown = 0.f;
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, q);
        CHECK(s->start(90, 40));
        const int east = s->debug_region_at(90.5f, 40.5f);
        CHECK(s->home_region() == east);
        s->debug_set_ice(true, 10);
        for (int k = 0; k < 200; ++k) s->step();
        s->debug_set_ice(false, 0);
        const int after = s->debug_region_at(90.5f, 40.5f);
        CHECK(s->home_region() == after);
        CHECK(after != s->debug_region_at(30.5f, 40.5f));
        int moved = 0;
        for (const Agent& ag : s->agents())
            if (ag.state != AgentState::Dead && s->debug_region_at(ag.x, ag.y) != after) ++moved;
        CHECK(moved == 0);
        std::printf("isgang på den minste bredden: hjemme i område %d, %d folk på feil side\n", after, moved);
        // Tomt på den andre bredden nås bare over isen (advarselen i planen); uten is er alt som kan legges ut, nåbart
        CHECK(s->reachable_after_thaw(30, 40, 2, 2));
        s->debug_set_ice(true, 10);
        CHECK(!s->reachable_after_thaw(30, 40, 2, 2));
        CHECK(s->reachable_after_thaw(85, 40, 2, 2));
        CHECK(s->reachable_after_thaw(63, 40, 2, 1));    // østbredden, rett ved isen
        s->debug_set_ice(false, 0);
    }
    {
        // Usikker is kan ta liv (sjansen satt til 1 i testen)
        auto v = share(lake_band_valley(-4.f));
        SettlementParams q = p;
        q.ice_drown = 1.f;
        q.ice_thaw_days = 1 << 20;
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, q);
        CHECK(s->start(30, 40));
        s->debug_set_ice(true, 0);
        CHECK(s->ice_unsafe());
        s->command_all_go(90, 40);
        bool drowned = false;
        for (int k = 0; k < 4000 && !drowned; ++k) {
            s->step();
            for (const Event& e : s->take_events())
                drowned = drowned || (e.kind == EventKind::Death && e.b == static_cast<int>(DeathCause::Drowned));
        }
        CHECK(drowned);
    }
    {
        // Bro og is: en uferdig bro er ikke gangbar etter isgangen, og en bro som rives om vinteren, etterlater is
        auto v = share(lake_band_valley(-4.f));
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, p);
        CHECK(s->start(30, 40));
        s->debug_set_ice(true, 10);
        s->command_place(s->type_index("bro"), 60, 40, 3, 1);
        s->step();
        const int b = s->building_at(61, 40);
        CHECK(b >= 0 && s->buildings()[b].state == BuildingState::Site);
        if (b < 0) return;
        s->debug_set_ice(false, 0);
        CHECK(!s->passable(61, 40));
        s->debug_finish_building(b);
        CHECK(s->passable(61, 40));
        s->debug_set_ice(true, 10);
        s->debug_set_ice(false, 0);
        CHECK(s->passable(61, 40));   // den ferdige broa tåler isgangen
        s->debug_set_ice(true, 10);
        s->command_demolish(b);
        s->step();
        CHECK(s->buildings()[b].state == BuildingState::Removed);
        CHECK(s->passable(61, 40));
        CHECK(s->books_ok());
    }
    {
        // Isgang: tømmer og døde på isen havner på land i bygdas område
        auto v = share(lake_band_valley(-4.f));
        SettlementParams q = p;
        q.ice_drown = 0.f;
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, q);
        CHECK(s->start(30, 40));
        s->debug_set_ice(true, 10);
        s->command_all_go(90, 40);
        int dead = -1;
        for (int k = 0; k < 3000 && dead < 0; ++k) {
            s->step();
            for (size_t id = 0; id < s->agents().size() && dead < 0; ++id) {
                const Agent& ag = s->agents()[id];
                if (ag.state != AgentState::Dead && ag.x >= 60.f && ag.x < 63.f) dead = static_cast<int>(id);
            }
        }
        CHECK(dead >= 0);
        if (dead < 0) return;
        s->kill(dead, DeathCause::Cold);
        s->debug_drop_timber(61, 40, 3);
        s->debug_set_ice(false, 0);
        CHECK(s->ground_items().count(40 * 120 + 61) == 0);
        const int home = s->debug_region_at(30.5f, 40.5f);
        for (const Corpse& c : s->corpses()) CHECK(s->debug_region_at(c.x, c.y) == home);
        CHECK(s->corpses().size() == 1 && s->books_ok());
    }
    {
        // Steinblokker på frossen myr stenger fortsatt, og ei bro kan ikke ende ute på isen
        Valley bv = lake_band_valley(-4.f);
        for (int y = 18; y <= 22; ++y)
            for (int x = 38; x <= 42; ++x) bv.ground(x, y) = kGBog;
        bv.objects(40, 20) = make_object(kOBoulder, 3);
        auto v = share(bv);
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, p);
        CHECK(s->start(30, 40));
        CHECK(!s->passable(40, 20));
        const float bog = s->cost()(39, 20);
        s->debug_set_ice(true, 10);
        CHECK(!s->passable(40, 20));
        CHECK(s->cost()(39, 20) < bog);
        const int bro = s->type_index("bro");
        CHECK(s->bridge_problem(bro, 60, 40, 3, 1) == 0);
        CHECK(s->bridge_problem(bro, 60, 40, 2, 1) == 2);
        s->debug_set_ice(false, 0);
        CHECK(s->cost()(39, 20) == bog);
    }
    {
        // Determinisme: et spill lagret med is går videre likt som det som ikke ble lagret
        auto v = share(lake_band_valley(-4.f));
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, p);
        CHECK(s->start(30, 40));
        s->debug_set_ice(true, 10);
        const std::vector<uint8_t> bytes = s->save();
        std::string err;
        auto a = Settlement::load(v, test_people_data(), default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(a != nullptr);
        if (!a) return;
        s->command_all_go(95, 47);
        a->command_all_go(95, 47);
        bool same = true;
        for (int k = 0; k < 1500 && same; ++k) { s->step(); a->step(); same = s->state_hash() == a->state_hash(); }
        CHECK(same);
    }
    {
        // Slede: snø og hest dobler bæringen av tømmer, ved og stein
        auto v = share(lake_band_valley(-4.f));
        auto s = std::make_unique<Settlement>(v, d, default_building_types(), 5, p);
        CHECK(s->start(30, 40));
        const auto carry = [&](Good g) { return s->haul_for(g, 30, 30, 50, 30).carry; };
        const int base = s->goods()[gi(Good::Timber)].carry;
        s->debug_set_snow(30.f);
        CHECK(carry(Good::Timber) == base);   // ingen hest
        const int stall = make_sized(*s, "stall", 30, 30, 3, 3, 0);
        CHECK(stall >= 0);
        if (stall < 0) return;
        s->command_buy_cow(stall);
        s->step();
        CHECK(s->animals_total(Animal::Horse) == 1);
        CHECK(s->sled_on());
        // M73: sleden tar som vogna, for alle varer og uten vei
        CHECK(carry(Good::Timber) == p.cart_carry * base && carry(Good::Grain) == p.cart_carry * s->goods()[gi(Good::Grain)].carry);
        CHECK(s->haul_for(Good::Timber, 30, 30, 50, 30).vehicle == kVehicleSled);
        s->debug_set_snow(5.f);
        CHECK(carry(Good::Timber) == base && !s->sled_on());
        s->debug_set_snow(180.f);
        CHECK(carry(Good::Timber) == base && !s->sled_on());
    }
}

// M58: utseendegener – arv, slektslikhet, regioner, determinisme og lagring
static PeopleData look_people_data() {
    PeopleData d = test_people_data();
    for (const char* id : {"face_width", "face_length", "jaw", "chin", "cheekbones", "nose_length", "nose_width", "nose_bridge",
                           "mouth_width", "lips", "eye_spacing", "eye_size", "brow", "ears"}) {
        LookLocus l;
        l.id = id;
        l.std = 0.22f;
        d.looks.push_back(l);
    }
    d.looks[4].region_mean = {-1.f, -1.f, -1.f, 0.6f, -1.f};   // kinnbein på Nordkysten
    LookLocus beard;
    beard.id = "beard";
    beard.mean = 0.85f;
    beard.male_only = true;
    d.looks.push_back(beard);
    return d;
}

static void test_m58_looks() {
    const PeopleData d = look_people_data();
    {   // Uttrykk
        LookLocus l;
        CHECK(std::abs(look_value(l, {0.2f, 0.8f}) - 0.5f) < 1e-5f);
        l.mode = LookMode::Extreme;
        l.weight = 0.3f;
        CHECK(std::abs(look_value(l, {0.6f, 1.f}) - 0.86f) < 1e-5f);
        l.mode = LookMode::DominantHigh;
        l.weight = 0.7f;
        CHECK(std::abs(look_value(l, {0.f, 1.f}) - 0.7f) < 1e-5f);
    }
    {   // Slektslikhet: forventet √½ av avstanden mellom tilfeldige par når hver forelder gir én av to alleler
        Pcg32 rng(58, kLookSeq);
        auto dist = [&](const Genome& a, const Genome& b) {
            double s = 0;
            for (int k = 0; k < 14; ++k) {
                const double x = look_value(d.looks[k], a.looks[k]) - look_value(d.looks[k], b.looks[k]);
                s += x * x;
            }
            return std::sqrt(s);
        };
        double sib = 0, par = 0, strangers = 0;
        const int n = 400;
        for (int k = 0; k < n; ++k) {
            Genome m, f, a, b;
            draw_looks(d, m, rng);
            draw_looks(d, f, rng);
            inherit_looks(a, m, f, 0.002, rng);
            inherit_looks(b, m, f, 0.002, rng);
            sib += dist(a, b);
            par += 0.5 * (dist(a, m) + dist(a, f));
            strangers += dist(m, f);
        }
        std::printf("slektslikhet: søsken %.2f, barn-forelder %.2f av tilfeldige par\n", sib / strangers, par / strangers);
        CHECK(sib < 0.8 * strangers);
        CHECK(par < 0.8 * strangers);
    }
    {   // Regionens snitt
        PeopleData north = d, west = d;
        north.region = kNordkysten;
        west.region = kFjordlandet;
        Pcg32 r1(1, kLookSeq), r2(1, kLookSeq);
        double a = 0, b = 0;
        for (int k = 0; k < 500; ++k) {
            Genome g, h;
            draw_looks(north, g, r1);
            draw_looks(west, h, r2);
            a += look_value(d.looks[4], g.looks[4]);
            b += look_value(d.looks[4], h.looks[4]);
        }
        CHECK(a / 500 > b / 500 + 0.05);
    }
    {   // Egen generator: simuleringen går likt med og uten utseendegener, også gjennom fødsler
        auto v = mild_valley(200, 200);
        const PeopleData plain = test_people_data();
        SettlementParams sp = no_needs_params();
        sp.life_bare_years = 1e6f;
        auto village = [&](const PeopleData& pd) {
            auto s = std::make_unique<Settlement>(v, pd, default_building_types(), 58, sp);
            CHECK(s->start(100, 100));
            for (int k = 0; k < 15; ++k) make_done(*s, "tommerhus", 100 + (k % 6) * 5 - 12, 100 + (k / 6) * 5 - 15, 0);
            return s;
        };
        auto pa = village(plain), pb = village(d), pc = village(d);
        Settlement &a = *pa, &b = *pb, &c = *pc;
        const size_t founders = b.people().size();
        for (int t = 0; t < 2 * kTicksPerYear; ++t) { a.step(); b.step(); c.step(); }
        std::printf("utseende: %zu født på to år\n", b.people().size() - founders);
        CHECK(b.people().size() > founders + 5);   // fødslene er selve prøven
        CHECK(b.state_hash() == c.state_hash());
        CHECK(a.people().size() == b.people().size());
        bool same = a.people().size() == b.people().size();
        for (size_t k = 0; same && k < a.people().size(); ++k)
            same = a.people()[k].first_name == b.people()[k].first_name && a.people()[k].genome.genes == b.people()[k].genome.genes &&
                   a.agents()[k].x == b.agents()[k].x && a.agents()[k].y == b.agents()[k].y;
        CHECK(same);
        // Alle har utseende, og hvert anlegg hos et barn kommer fra foreldrene (bortsett fra mutasjoner)
        int from = 0, total = 0;
        for (const Person& p : b.people()) {
            CHECK(p.genome.looks.size() == d.looks.size());
            const Look l = b.build_look(p.id);
            CHECK(l.values.size() == d.looks.size() + 10);
            if (p.sex == Sex::Female) CHECK(l.get("beard") == 0.f);
            if (p.mother < 0 || p.father < 0) continue;
            for (size_t k = 0; k < d.looks.size(); ++k) {
                const auto& m = b.people()[p.mother].genome.looks[k];
                const auto& f = b.people()[p.father].genome.looks[k];
                total += 2;
                from += p.genome.looks[k][0] == m[0] || p.genome.looks[k][0] == m[1];
                from += p.genome.looks[k][1] == f[0] || p.genome.looks[k][1] == f[1];
            }
        }
        CHECK(total > 100 && from > total * 0.97);
        // Tilstand og klær, og en nøkkel som følger med
        const Needs before = b.needs()[2];
        Needs n = before;
        n.mood = 0.5f; n.grief = 0; n.hunger = 0; n.warmth = 1; n.health = 1;
        b.debug_set_needs(2, n);
        const uint64_t calm = look_key(b.build_look(2));
        CHECK(std::string(b.build_look(2).mood) == "neutral" && b.build_look(2).get("gaunt") == 0.f);
        n.mood = 0.52f;
        b.debug_set_needs(2, n);
        CHECK(look_key(b.build_look(2)) == calm);      // små endringer gir ikke nytt bilde
        n.mood = 0.8f;
        b.debug_set_needs(2, n);
        CHECK(std::string(b.build_look(2).mood) == "glad" && look_key(b.build_look(2)) != calm);
        n.grief = 0.8f;
        b.debug_set_needs(2, n);
        CHECK(std::string(b.build_look(2).mood) == "grief");
        n.grief = 0; n.hunger = 0.9f; n.health = 0.2f; n.warmth = 0.1f;
        b.debug_set_needs(2, n);
        CHECK(std::string(b.build_look(2).mood) == "weary" && b.build_look(2).get("gaunt") > 0.5f && b.build_look(2).get("cold") == 1.f);
        CHECK(std::string(b.build_look(2, 30).mood) == "neutral" && b.build_look(2, 30).get("gaunt") == 0.f);
        b.debug_set_needs(2, before);
        const int64_t t0 = b.tick();
        b.debug_set_tick(330LL * kTicksPerYear / 365);
        CHECK(b.build_look(2).winter);
        b.debug_set_tick(200LL * kTicksPerYear / 365);
        CHECK(!b.build_look(2).winter && !b.build_look(2).wool && !b.build_look(2).leather);
        b.debug_set_tick(t0);
        const int hh = b.people()[2].household;
        CHECK(b.build_look(2).farmer == (b.household_class(hh) == HouseholdClass::Farmer));
        // Beskrivelsen: alltid en grunnsetning, og noen av barna ligner foreldrene
        int like = 0, born = 0;
        for (const Person& p : b.people()) {
            const std::string t = b.describe_look(p.id);
            CHECK((t.rfind("A ", 0) == 0 || t.rfind("An ", 0) == 0) && t.back() == '.' && t.find(" hair") != std::string::npos);
            CHECK(t == b.describe_look(p.id));
            if (p.mother < 0 || p.father < 0) continue;
            ++born;
            like += t.find("father's") != std::string::npos || t.find("mother's") != std::string::npos;
        }
        std::printf("beskrivelser: %d av %d barn ligner noen; «%s»\n", like, born, b.describe_look(static_cast<int>(b.people().size()) - 1).c_str());
        CHECK(like * 4 > born && like < born + 1);
        // Lagring, og alder som bare endrer det alderen styrer
        const std::vector<uint8_t> bytes = b.save();
        std::string err;
        auto r = Settlement::load(v, d, default_building_types(), sp, bytes.data(), bytes.size(), &err);
        CHECK(r != nullptr);
        if (r) CHECK(r->state_hash() == b.state_hash() && look_key(r->build_look(3)) == look_key(b.build_look(3)));
        CHECK(b.build_look(0, 75).get("grey") > 0.9f && b.build_look(0, 20).get("grey") == 0.f);
        CHECK(b.build_look(0, 75).get("jaw") == b.build_look(0, 5).get("jaw"));
        // En lagring uten utseende (som før M58) får et fast utseende ved lasting
        const std::vector<uint8_t> old = a.save();
        auto o1 = Settlement::load(v, d, default_building_types(), sp, old.data(), old.size(), &err);
        auto o2 = Settlement::load(v, d, default_building_types(), sp, old.data(), old.size(), &err);
        CHECK(o1 && o2);
        if (o1 && o2) CHECK(!o1->people()[0].genome.looks.empty() && o1->state_hash() == o2->state_hash());
    }
}

// M58 fase 2: merkene kommer av hendelsene, blir værende, vises i beskrivelsen og lagres
static void test_m58_marks() {
    const PeopleData d = look_people_data();
    auto count = [](const Settlement& s, uint16_t m) {
        int n = 0;
        for (const Person& p : s.people()) n += (p.marks & m) != 0;
        return n;
    };
    {   // Snøskred som bare treffer svakt: ingen dør, noen får arr
        SettlementParams p;
        p.avalanche_hit = 0.f;
        Settlement s(hazard_valley(false, true), d, default_building_types(), 21, p);
        CHECK(s.start(80, 80));
        s.command_all_go(105, 80);
        for (int t = 0; t < 600; ++t) s.step();
        const int alive = s.alive_count();
        CHECK(count(s, kMarkAll) == 0);
        for (int k = 0; k < 6; ++k) s.avalanche();   // bare noen få står i rasløpet
        const int scars = count(s, kMarkScar);
        std::printf("merker: %d av %d med arr etter skredet\n", scars, alive);
        CHECK(s.alive_count() == alive && scars > 0 && scars < alive);
        for (const Person& q : s.people()) {
            const Look l = s.build_look(q.id);
            CHECK(l.marks == q.marks && s.build_look(q.id, 30).marks == 0);
            CHECK((s.describe_look(q.id).find("scar on the cheek") != std::string::npos) == (q.marks != 0));
            const auto& ev = s.life_log(q.id).events;
            int told = 0;
            for (const LifeEvent& e : ev) told += e.kind == LifeKind::Marked && e.a == kMarkScar;
            CHECK(told == (q.marks ? 1 : 0));
        }
        const std::vector<uint8_t> bytes = s.save();
        std::string err;
        auto r = Settlement::load(hazard_valley(false, true), d, default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(r && r->state_hash() == s.state_hash() && count(*r, kMarkScar) == scars);
    }
    {   // Farsott: et tydelig tilfelle gir kopparr, et mildt gjør ikke det. Frost: nesten frosset i hjel
        SettlementParams q = calm_params(12);
        q.sickness = true;
        Settlement s(mild_valley(), d, m51_types(), 5, q);
        CHECK(s.start(80, 80));
        s.debug_make_sick(1, kSickEpidemic, 1.f, 0.5f);
        s.debug_make_sick(2, kSickEpidemic, 1.f, 0.2f);
        s.debug_make_sick(3, kSickCold, 1.f, 0.9f);
        for (int k = 0; k < 3; ++k) step_day(s);
        CHECK(!s.people()[1].dead && s.people()[1].marks == kMarkPox && s.people()[2].marks == 0 && s.people()[3].marks == 0);
        const uint64_t key = look_key(s.build_look(2));
        s.mark(2, kMarkBurn);
        CHECK(look_key(s.build_look(2)) != key);
    }
    {   // Vær: utearbeid gjennom livet, i tideler, ingenting hos barn
        Settlement s(mild_valley(), d, default_building_types(), 5, calm_params(12));
        CHECK(s.start(80, 80));
        CHECK(s.weathered(0, 10) == 0.f && s.weathered(0, 60) > s.weathered(0, 25));
        CHECK(std::abs(s.weathered(0, 60) - 0.5f) < 1e-5f);
    }
}

// M59: slutten spilleren valgte og ettermælet
static void test_ending() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    p.ending_years = 1;
    const auto vp = mild_valley();
    Settlement s(vp, d, default_building_types(), 31, p);
    CHECK(s.start(80, 80));
    CHECK(s.founder_count() == p.settler_count && s.founder_line_alive() == s.alive_count());
    CHECK(s.ending_state() == EndState::None);   // endeløs er standard
    s.set_ending_mode(EndMode::Years);
    while (s.tick() < kTicksPerYear - 1) s.step();
    CHECK(s.ending_state() == EndState::None);
    s.step(); s.step();
    CHECK(s.ending_state() == EndState::YearsDone);
    s.keep_playing();
    CHECK(s.ending_state() == EndState::None);
    // Målene: et mål om én vinter er alt nådd (etter neste dag)
    Goal g; g.id = "en"; g.kind = GoalKind::Winters; g.target = 1;
    s.set_goals({g});
    s.set_ending_mode(EndMode::Goals);
    const int64_t t0 = s.tick();
    while (s.tick() < t0 + static_cast<int64_t>(s.ticks_per_day()) + 2) s.step();
    CHECK(s.ending_state() == EndState::GoalsDone);
    // Lagret og lastet: valget og at spilleren fortsatte, står i lagringen
    s.keep_playing();
    s.set_ending_mode(EndMode::Line);
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->ending_mode() == EndMode::Line && l->founder_count() == s.founder_count() &&
          l->state_hash() == s.state_hash());
    // Grunnleggernes slekt: når de og etterkommerne er borte, er slekta slutt (innflyttere teller ikke)
    const Legacy before = s.legacy();
    CHECK(before.years == 1 && before.peak >= before.alive && before.alive == s.alive_count() && before.generations >= 1 &&
          before.goals_done == 1 && before.goals_total == 1 && before.disaster == -1 && before.score > 0);
    for (int i = 0; i < static_cast<int>(s.people().size()); ++i)
        if (!s.people()[i].dead) s.kill(i, DeathCause::Hunger);
    CHECK(s.founder_line_alive() == 0 && s.ending_state() == EndState::Extinct);
    const Legacy after = s.legacy();
    CHECK(after.alive == 0 && after.died >= before.alive && after.peak == before.peak);
    std::printf("slutt: %d år, flest %d, %d slektsledd, poeng %d\n", after.years, after.peak, after.generations, after.score);
    // Eldre lagring (versjon 55): grunnleggerne regnes ut, slutten er endeløs
    Settlement o(vp, d, default_building_types(), 31, p);
    CHECK(o.start(80, 80));
    while (o.tick() < kTicksPerYear / 4) o.step();
    const auto old = o.save(55);
    auto lo = Settlement::load(vp, d, default_building_types(), p, old.data(), old.size(), &err);
    CHECK(lo != nullptr && lo->founder_count() == o.founder_count() && lo->ending_mode() == EndMode::Endless &&
          lo->legacy().peak == o.legacy().peak);
}

// M59: dal med bratt li i vest (x < 40), slette (110 moh) og en lavere elveslette (98 moh) mot en stor elv i øst
static std::shared_ptr<const Valley> disaster_valley() {
    Valley v = make_test_valley(160, 160);
    for (int y = 0; y < 160; ++y)
        for (int x = 0; x < 160; ++x) {
            if (x < 40) { v.height_m(x, y) = 110.f + (40 - x) * 2.f; v.slope(x, y) = 0.67f; }
            else if (x < 120) v.height_m(x, y) = 110.f;
            else v.height_m(x, y) = 98.f;
            if (x >= 150) { set_river(v, x, y, 50.f); v.height_m(x, y) = 95.f; }
        }
    return share(v);
}

// M59: katastrofen i «Dark Times Ahead»: skjult plan, fem slag, målet «Through the dark times»
static void test_disaster() {
    PeopleData d = test_people_data();
    const auto vp = disaster_valley();
    {   // uten scenariet: ingen plan; med: samme plan for samme seed, i årene 3–12
        Settlement a(vp, d, default_building_types(), 41);
        CHECK(a.start(80, 80) && a.debug_disaster_planned() == -1);
        int kinds[kDisasterKinds] = {};
        for (uint64_t seed = 1; seed <= 40; ++seed) {
            SettlementParams p;
            p.disaster = true;
            Settlement b(vp, d, default_building_types(), seed, p), c(vp, d, default_building_types(), seed, p);
            CHECK(b.start(80, 80) && c.start(80, 80));
            CHECK(b.debug_disaster_planned() == c.debug_disaster_planned() && b.debug_disaster_tick() == c.debug_disaster_tick());
            const int64_t y = b.debug_disaster_tick() / kTicksPerYear;
            CHECK(y >= 3 && y <= 12 && b.debug_disaster_planned() >= 0);
            ++kinds[b.debug_disaster_planned()];
            CHECK(b.disaster_struck_kind() == -1);   // skjult til den kommer
        }
        std::printf("katastrofer over 40 seeds: farsott %d, flom %d, ras %d, uår %d, brann %d\n", kinds[0], kinds[1], kinds[2],
                    kinds[3], kinds[4]);
        CHECK(kinds[0] > 0 && kinds[1] > 0 && kinds[2] > 0 && kinds[3] > 0 && kinds[4] > 0);
    }
    auto strike = [&](int kind, SettlementParams p) {
        auto s = std::make_unique<Settlement>(vp, d, default_building_types(), 21, p);
        CHECK(s->start(80, 80));
        Goal g; g.id = "gjennom"; g.kind = GoalKind::Survived; g.target = p.survive_days;
        s->set_goals({g});
        s->debug_disaster(kind, s->tick() + static_cast<int64_t>(s->ticks_per_day()));
        s->take_events();
        while (s->tick() < 2 * static_cast<int64_t>(s->ticks_per_day()) + 1) s->step();
        return s;
    };
    {   // Farsotten: farsott i 90 dager, smitter mer og er verre
        SettlementParams p;
        p.tracks = false;
        auto s = strike(0, p);
        bool ev = false;
        for (const Event& e : s->take_events()) ev |= e.kind == EventKind::Disaster && e.a == 0;
        CHECK(ev && s->disaster_struck_kind() == 0 && s->epidemic_active() && s->plague_active());
        const int before = s->alive_count();
        while (s->tick() < 100 * static_cast<int64_t>(s->ticks_per_day())) s->step();
        std::printf("farsotten: %d av %d døde\n", before - s->alive_count(), before);
        CHECK(!s->plague_active() && s->alive_count() < before);
        CHECK(s->legacy().disaster == 0 && s->legacy().disaster_deaths == before - s->alive_count());
    }
    {   // Årene uten sommer: to uår på rad med halv avling i tillegg
        SettlementParams p = no_needs_params();
        auto s = std::make_unique<Settlement>(mild_valley(), d, default_building_types(), 21, p);
        CHECK(s->start(80, 80));
        s->debug_disaster(3, kTicksPerYear);
        while (s->tick() < kTicksPerYear + 10) s->step();
        CHECK(s->year_kind() == YearKind::Bad && std::abs(s->year_yield() - p.bad_yield * p.famine_yield) < 1e-5f);
        while (s->tick() < 2 * kTicksPerYear + 10) s->step();
        CHECK(s->year_kind() == YearKind::Bad && std::abs(s->year_yield() - p.bad_yield * p.famine_yield) < 1e-5f);
        while (s->tick() < 3 * kTicksPerYear + 10) s->step();
        CHECK(s->year_yield() >= p.bad_yield - 1e-5f);   // over: et vanlig trekk igjen
    }
    {   // Storflommen: huset i flomfaren tar skade
        SettlementParams p;
        auto s = std::make_unique<Settlement>(vp, d, default_building_types(), 21, p);
        CHECK(s->start(80, 80));
        const int h = make_done(*s, "tommerhus", 130, 60, 0);   // på elvesletta
        const int dry = make_done(*s, "tommerhus", 90, 60, 0);   // på sletta, 12 m over
        s->debug_disaster(1, -1);
        s->take_events();
        const int64_t t = s->tick();
        while (s->tick() < t + static_cast<int64_t>(s->ticks_per_day()) + 2) s->step();
        bool flood = false;
        for (const Event& e : s->take_events()) flood |= e.kind == EventKind::SpringFlood || e.kind == EventKind::RainFlood;
        CHECK(flood && s->buildings()[h].state == BuildingState::Removed && s->buildings()[dry].condition > 0.99f);
    }
    {   // Storbrannen uten hus: farsotten kommer i stedet
        SettlementParams p;
        auto s = strike(4, p);
        CHECK(s->disaster_struck_kind() == 0);
    }
    {   // Storbrannen: tre hus tar fyr
        SettlementParams p;
        auto s = std::make_unique<Settlement>(vp, d, default_building_types(), 21, p);
        CHECK(s->start(80, 80));
        for (int k = 0; k < 4; ++k) make_done(*s, "tommerhus", 40 + k * 8, 40, 0);
        s->debug_disaster(4, -1);
        s->take_events();
        const int64_t t = s->tick();
        while (s->tick() < t + static_cast<int64_t>(s->ticks_per_day()) + 2) s->step();
        int fires = 0;
        for (const Event& e : s->take_events()) fires += e.kind == EventKind::FireStarted;
        CHECK(s->disaster_struck_kind() == 4 && fires == 3);
    }
    {   // Målet: ett år etter katastrofen, og lagringen husker den
        SettlementParams p = no_needs_params();
        p.survive_days = 20;
        auto s = strike(2, p);
        CHECK(s->disaster_struck_kind() == 2 && s->goals()[0].done < 0);
        bool slide = false;
        for (const Event& e : s->take_events()) slide |= e.kind == EventKind::Landslide || e.kind == EventKind::Avalanche;
        CHECK(slide);
        while (s->tick() < 25 * static_cast<int64_t>(s->ticks_per_day())) s->step();
        CHECK(s->goals()[0].done >= 0);
        const auto bytes = s->save();
        std::string err;
        auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l != nullptr && l->disaster_struck_kind() == 2 && l->disaster_struck_tick() == s->disaster_struck_tick() &&
              l->state_hash() == s->state_hash());
    }
}

// ---- M60–M62: stier, veier, kløv og vogn, og tettstedene --------------------------------------
static int count_track(const Settlement& s, int level) {
    int n = 0;
    for (uint8_t t : s.tracks().d) n += t == level;
    return n;
}

static void test_m60_tracks() {
    PeopleData d = test_people_data();
    // Folk som går på jobb, sliter opp stier; uten regelen blir det ingen
    for (const bool on : {true, false}) {
        SettlementParams p = calm_params(20);
        p.tracks = on;
        p.start_goods = {20, 40, 200};
        Settlement s(share(forest_valley(160, 0.15, 4, 3)), d, default_building_types(), 5, p);
        CHECK(s.start(80, 80));
        CHECK(make_done(s, "lager", 84, 90, 0) >= 0);
        s.debug_drop_timber(115, 84, 90);
        for (int k = 0; k < 66 * 60; ++k) s.step();
        if (on) std::printf("stier: %d ruter tråkk og %d ruter sti etter 60 dager\n", count_track(s, kTrackTrodden), count_track(s, kTrackPath));
        CHECK(on ? count_track(s, kTrackPath) > 5 : count_track(s, kTrackPath) + count_track(s, kTrackTrodden) == 0);
        CHECK(s.books_ok());
    }
    // Stien er billigere, gror igjen når ingen går der, og folk går en omvei for å følge veien
    SettlementParams p = calm_params(10);
    Settlement s(share(make_test_valley(160, 160)), d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const float plain = s.cost()(20, 20);
    s.debug_set_track(20, 20, kTrackPath);
    s.debug_set_track(21, 20, kTrackTrodden);
    CHECK(s.cost()(20, 20) < s.cost()(21, 20) && s.cost()(21, 20) < plain);
    for (int k = 0; k < 66 * 130; ++k) s.step();
    CHECK(s.track_at(20, 20) == kTrackNone && s.track_at(21, 20) == kTrackNone && s.cost()(20, 20) == plain);
    // Veien: 60 ruter i luftlinje over eng (kostnad 1,1), eller 72 ruter langs veien (0,5)
    for (int y = 100; y <= 106; ++y) { s.debug_set_track(40, y, kTrackRoad); s.debug_set_track(100, y, kTrackRoad); }
    for (int x = 40; x <= 100; ++x) s.debug_set_track(x, 106, kTrackRoad);
    CHECK(s.road_tiles() == 73 && s.cost()(70, 106) == p.road_cost);
    const auto route = s.road_route(40, 100, 100, 100);
    int on_road = 0;
    for (int i : route) on_road += s.track_at(i % 160, i / 160) == kTrackRoad;
    CHECK(!route.empty() && on_road == static_cast<int>(route.size()));
    CHECK(s.road_work(route) == 0);
    // Ingen tomt på veien; fjernet vei blir sti
    CHECK(!s.can_place(s.type_index("tommerhus"), 60, 105) && s.can_place(s.type_index("tommerhus"), 60, 110));
    s.command_remove_road(40, 106, 61, 1);
    s.step();
    CHECK(s.track_at(70, 106) == kTrackPath && s.track_at(40, 103) == kTrackRoad);
}

static void test_m61_roads() {
    PeopleData d = test_people_data();
    const auto vp = share(forest_valley(160, 0.15, 4, 3));
    SettlementParams p = calm_params(20);
    p.tracks = true;
    p.start_goods = {80, 40, 900};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const auto route = s.road_route(60, 95, 110, 95);
    CHECK(route.size() >= 51);
    s.command_build_road(route);
    s.step();
    CHECK(s.road_plan().size() == route.size());
    bool done = false, books = true, saved = false;
    int ticks = 0;
    for (; ticks < 66 * 120 && !done; ++ticks) {
        s.step();
        books = books && s.books_ok();
        for (const Event& e : s.take_events()) done = done || (e.kind == EventKind::RoadDone && e.a == static_cast<int>(route.size()));
        if (!saved && s.road_plan().size() < route.size() / 2) {   // midt i arbeidet: lagret og lastet er likt, og fortsetter likt
            saved = true;
            const auto bytes = s.save();
            std::string err;
            auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
            CHECK(l != nullptr && l->state_hash() == s.state_hash());
            if (l) {
                for (int k = 0; k < 300; ++k) { s.step(); l->step(); }
                CHECK(l->state_hash() == s.state_hash());
            }
        }
    }
    std::printf("vei: %zu ruter bygd på %d dager\n", route.size(), ticks / 66);
    CHECK(done && books && saved && s.road_plan().empty());
    bool all = true;
    for (int i : route) all = all && s.track_at(i % 160, i / 160) == kTrackRoad;
    CHECK(all && s.road_component(60.5f, 95.5f, 1) >= 0 && s.road_component(60.5f, 95.5f, 1) == s.road_component(110.5f, 95.5f, 1));

    // Redskapen: ingen hest eller ingen sal → bæres; kløvsal over alt; vogn bare når begge endene har samme vei
    const float x0 = 61, y0 = 96, x1 = 109, y1 = 96;
    const int base = s.goods()[gi(Good::Timber)].carry;
    int store = -1;
    for (const Building& b : s.buildings()) if (b.state == BuildingState::Done && s.building_types()[b.type].capacity_per_tile > 0) store = b.id;
    CHECK(store >= 0);
    s.debug_add(store, Good::Cart, 1);
    s.debug_add(store, Good::PackSaddle, 1);
    CHECK(s.haul_for(Good::Timber, x0, y0, x1, y1).vehicle == kVehicleNone);
    const int stall = make_done(s, "stall", 80, 110, 0);
    CHECK(stall >= 0);
    s.command_buy_cow(stall);
    s.command_buy_cow(stall);
    s.step();
    CHECK(s.animals_total(Animal::Horse) == 2);
    s.debug_set_hay(stall, 40);
    const auto cart = s.haul_for(Good::Timber, x0, y0, x1, y1), pack = s.haul_for(Good::Timber, x0, 30, x1, y1);
    CHECK(cart.vehicle == kVehicleCart && cart.carry == base * p.cart_carry);
    CHECK(pack.vehicle == kVehiclePack && pack.carry == base * p.pack_carry);
    // En haug stokker ved veien kjøres til lageret ved den andre enden
    const int depot = make_done(s, "lager", 106, 97, 0);
    CHECK(depot >= 0);
    s.debug_drop_timber(62, 97, 40);
    int most = 0;
    books = true;
    for (int k = 0; k < 66 * 40; ++k) {
        s.step();
        books = books && s.books_ok() && s.vehicles_in_use(kVehicleCart) <= 1 && s.vehicles_in_use(kVehiclePack) <= 1;
        for (const Agent& a : s.agents()) if (a.job.vehicle != kVehicleNone) most = std::max(most, a.carry);
    }
    std::printf("vogn: største lass %d stokker\n", most);
    CHECK(books && most > base);
}

static Valley market_valley(bool road = true) {
    Valley v = make_test_valley(160, 160);
    TownLink l;
    l.town = 4;
    l.info.name = "Testheim";
    l.info.wants = 1u << gi(Good::Grain);
    l.info.makes = 1u << gi(Good::Iron);
    l.info.services = kServicePost | kServiceDoctor;
    l.cost = 20;
    l.exit_x = 1.f;
    l.exit_y = 0.5f;
    l.road = road;   // M73: landevei helt fram
    v.links.push_back(l);
    return v;
}

static void test_m62_market() {
    PeopleData d = test_people_data();
    const auto vp = share(market_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int k = s.type_index("handelsbu");
    CHECK(!s.trade_ok(k, 90, 90));   // ingen vei ennå
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    CHECK(s.trade_ok(k, 90, 96) && !s.trade_ok(k, 90, 110));
    CHECK(s.trade_partner(false) == 0 && s.trade_partner(true) == -1);
    s.command_place(k, 90, 96);
    s.step();
    const int post = s.building_at(90, 96);
    CHECK(post >= 0);
    if (post < 0) return;
    s.debug_finish_building(post);
    CHECK(s.trade_post_of(false) == post && s.trade_post_of(true) < 0 && s.market_road());
    CHECK(std::abs(s.trade_sell_price(Good::Grain, s.price_link()) - 0.4f * p.town_wants) < 1e-4f);
    CHECK(s.market_capacity() == p.market_foot);
    s.command_set_trade(gi(Good::Grain), kTradeSell, 400);
    int trips = 0, sold = 0;
    bool books = true, compared = false, starved = false;
    for (int t = 0; t < 66 * 90; ++t) {
        s.step();
        books = books && s.books_ok();
        for (const Event& e : s.take_events()) if (e.kind == EventKind::MarketTrip) { ++trips; sold += e.a; }
        const int who = s.market_traveller();
        if (who >= 0 && !compared && s.agents()[who].job.stage == 2) {   // lagring midt i reisen
            compared = true;
            const auto bytes = s.save();
            std::string err;
            auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
            CHECK(l != nullptr && l->state_hash() == s.state_hash());
            if (l) {
                for (int q = 0; q < 300; ++q) { s.step(); l->step(); }
                CHECK(l->state_hash() == s.state_hash());
            }
        }
        for (const Person& pr : s.people()) starved = starved || pr.dead;
    }
    std::printf("tettsted: %d turer, %d korn solgt, forhold %.2f\n", trips, sold, s.trade_relation());
    CHECK(books && compared && !starved && trips >= 2 && sold == trips * p.market_foot);
    CHECK(s.town_services() == (kServicePost | kServiceDoctor) && mood_part(s, 0, MoodReason::News) == p.mood_news);
    // Hest og vogn gir større lass
    int store = -1;
    for (const Building& b : s.buildings()) if (b.state == BuildingState::Done && s.building_types()[b.type].capacity_per_tile > 0) store = b.id;
    const int stall = make_done(s, "stall", 80, 110, 0);
    s.command_buy_cow(stall);
    s.command_buy_cow(stall);
    s.step();
    CHECK(s.animals_total(Animal::Horse) == 2);
    s.debug_add(store, Good::Cart, 1);
    s.debug_add(store, Good::PackSaddle, 1);
    CHECK(s.market_capacity() == p.market_foot + p.market_cart + p.market_pack);
}

// M73 fase C: laget bygger veien ut av dalen, rute for rute, og kommer hjem til vinteren
// M73: vei 420 ruter fra bygda (dalen er 1000 ruter bred). Før stanset den etter 200–300: hver rute var en egen tur hjemmefra
static void test_far_road() {
    PeopleData d = test_people_data();
    const auto vp = share(forest_valley(620, 0.0, 4, 3));
    SettlementParams p = calm_params(20);
    p.tracks = true;
    p.start_goods = {80, 40, 4000};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 300));
    for (int x = 90; x < 480; ++x) s.debug_set_track(x, 300, kTrackRoad);
    std::vector<int> tiles;
    for (int x = 480; x < 510; ++x) tiles.push_back(300 * 620 + x);
    s.command_build_road(tiles);
    s.step();
    CHECK(s.road_plan().size() == 30);
    bool starved = false;
    int day = 0, most = 0;
    for (; day < 180 && !s.road_plan().empty(); ++day) {
        for (int t = 0; t < 66; ++t) s.step();
        int out = 0;
        for (const Agent& a : s.agents()) out += a.job.kind == JobKind::BuildRoad;
        most = std::max(most, out);
        for (const Person& pr : s.people()) starved = starved || pr.dead;
    }
    std::printf("vei langt ute: 30 ruter på %d dager, høyst %d på veien\n", day, most);
    CHECK(s.road_plan().empty() && !starved && most <= p.road_far_crew && s.books_ok());
}

static void test_road_out() {
    PeopleData d = test_people_data();
    Valley mild = *mild_valley();   // ingen hus her: ellers fryser alle om høsten
    mild.links = market_valley(false).links;
    const auto vp = share(std::move(mild));
    SettlementParams p = calm_params(12);
    p.start_goods = {60, 40, 2000};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    CHECK(!s.town_links()[0].road && s.wants_road_out() == -1);
    s.command_road_out(4, 3, {{100, 40, 0}, {101, 60, 10}, {102, 400, 0}});
    s.step();
    CHECK(s.road_out().town == 4 && s.road_out().crew == 3 && s.road_out().cells.size() == 3);
    CHECK((s.road_out_wait() & kRoadOutWinter) != 0);   // dag 0: for tidlig på året
    const int64_t timber = s.stock_in_stores(Good::Timber);
    bool books = true, compared = false, early = false, late = false, starved = false;
    int most = 0;
    std::vector<int> built;
    for (int t = 0; t < 66 * 240; ++t) {
        s.step();
        books = books && s.books_ok();
        const int out = s.road_out_crew(), day = s.day_of_year();
        most = std::max(most, out);
        early = early || (s.road_out().done > 0 && day < p.road_out_from);   // de kan være på vei ut
        late = late || (out > 0 && day > p.road_out_to + 3);
        for (int c : s.take_built_road()) built.push_back(c);
        if (out == 3 && !compared && s.road_out().done > 5) {
            compared = true;
            const auto bytes = s.save();
            std::string err;
            auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
            CHECK(l != nullptr && l->state_hash() == s.state_hash());
            if (l) {
                l->set_links(s.town_links());
                for (int q = 0; q < 600; ++q) l->step();
                Settlement& r = *l;
                CHECK(r.books_ok() && r.road_out().town == 4);
            }
        }
        for (const Person& pr : s.people()) starved = starved || pr.dead;
    }
    std::printf("vei ut: lag på %d, %zu ruter bygd, %.0f dagsverk igjen\n", most, built.size(), s.road_out_days_left());
    CHECK(books && compared && !early && !late && !starved && most == 3);
    CHECK(built.size() == 2 && built[0] == 100 && built[1] == 101 && s.road_out().cells.size() == 1);
    CHECK(s.stock_in_stores(Good::Timber) <= timber - 10 && s.road_out_crew() == 0);
    // Resten bygges av naboen: veien er ferdig, med beskjed
    s.take_events();
    std::vector<TownLink> links = s.town_links();
    links[0].road = true;
    s.set_links(links);
    s.set_road_out_cells({});
    CHECK(s.road_out().town == -1 && s.town_links()[0].road);
    bool told = false;
    for (const Event& e : s.take_events()) told = told || (e.kind == EventKind::RoadOutDone && e.a == 4 && e.b == 2);
    CHECK(told);
    // Stans, og uten mat drar ingen
    s.command_road_out(4, 9, {{102, 50, 0}});
    s.step();
    CHECK(s.road_out().crew == p.road_out_crew_max);
    s.command_stop_road_out();
    s.step();
    CHECK(s.road_out().town == 4 && s.road_out().crew == 0 && s.road_out_wait() == kRoadOutStopped);
}

// M73 fase A: en vare finnes ett sted, og flyttes bare når noen bærer den
static void test_cargo() {
    PeopleData d = test_people_data();
    const auto vp = share(fish_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    const int grain = gi(Good::Grain), iron = gi(Good::Iron);
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    const int post = make_done(s, "handelsbu", 6, 50, 0);
    CHECK(post >= 0);
    if (post < 0) return;
    s.command_set_trade(grain, kTradeSell, 400);
    s.command_set_trade(iron, kTradeBuy, 3);
    bool books = true, room = true, compared = false, landed = false, carried = false;
    auto step = [&](Settlement& q) {
        q.step();
        books = books && q.books_ok();
        room = room && q.load_sum(q.buildings()[post].cargo_out) <= q.cargo_room(q.buildings()[post]);
    };
    int sold = 0;
    for (int t = 0; t < 66 * 200; ++t) {
        step(s);
        const Building& b = s.buildings()[post];
        if (s.day_of_year() < 45) CHECK(b.cargo_out[grain] == 0);   // skipet er langt unna: ingen bærer ennå
        for (const Event& e : s.take_events()) {
            if (e.kind != EventKind::MerchantCame) continue;
            sold += e.a;
            if (e.b > 0 && !landed) {
                landed = true;   // jernet ligger ved bua, ikke på lager
                CHECK(b.cargo_in[iron] == e.b && s.stock_in_stores(Good::Iron) == 0);
            }
        }
        carried = carried || (landed && s.stock_in_stores(Good::Iron) > 0);
        if (!compared && b.cargo_out[grain] > 0 && b.cargo_coming[grain] > 0) {   // lagring midt i bæringen
            compared = true;
            const auto bytes = s.save();
            std::string err;
            auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
            CHECK(l != nullptr && l->state_hash() == s.state_hash());
            if (l) {
                for (int q = 0; q < 300; ++q) { step(s); step(*l); }
                CHECK(l->state_hash() == s.state_hash());
            }
        }
    }
    std::printf("last: %d korn solgt, %d ved bua, jern på lager %d\n", sold, s.buildings()[post].cargo_out[grain],
                static_cast<int>(s.stock_in_stores(Good::Iron)));
    CHECK(books && room && compared && landed && carried && sold > 100 && s.stock_in_stores(Good::Iron) >= 2);   // verktøyet sliter på jernet
    // Skal ikke selges likevel: varene bæres tilbake
    s.debug_add_cargo(post, Good::Grain, 30, true);
    s.command_set_trade(grain, kTradeOff, 0);
    for (int t = 0; t < 66 * 20; ++t) step(s);
    CHECK(s.buildings()[post].cargo_out[grain] == 0 && books && s.demolish_block_reason(post).empty());
    // Bua faller sammen: lasten til nærmeste lager, og alt stemmer
    s.debug_add_cargo(post, Good::Iron, 4, false);
    const int64_t iron0 = s.stock_in_stores(Good::Iron);
    s.collapse(post);
    CHECK(s.books_ok() && s.cargo_total(Good::Iron) == 0 && s.stock_in_stores(Good::Iron) == iron0 + 4);
}

// M73: dør den reisende i dalen, står lasset igjen til noen henter det
static void test_dropped_load() {
    PeopleData d = test_people_data();
    const auto vp = share(market_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    CHECK(make_done(s, "handelsbu", 90, 96, 0) >= 0);
    s.command_set_trade(gi(Good::Grain), kTradeSell, 400);
    bool dropped = false, books = true;
    for (int t = 0; t < 66 * 40 && !dropped; ++t) {
        s.step();
        const int who = s.market_traveller();
        if (who < 0 || s.agents()[who].job.stage != 1 || s.agents()[who].x < 110) continue;
        CHECK(s.trips().size() == 1 && s.trips()[0].load[gi(Good::Grain)] == p.market_foot);
        s.kill(who, DeathCause::OldAge);
        CHECK(s.trips().empty() && s.dropped().size() == 1 && s.books_ok());
        dropped = true;
    }
    s.command_set_trade(gi(Good::Grain), kTradeOff, 0);
    for (int t = 0; t < 66 * 20; ++t) { s.step(); books = books && s.books_ok(); }
    CHECK(dropped && books && s.dropped().empty());
}

// M73 fase B: store ting krever hest og vogn på vei hele veien, eller slede på snø
struct FreightCase { bool horse, cart, town_road, store_road; float snow; };
static int run_freight(const FreightCase& c, Good g, bool* books, Settlement** keep = nullptr, int days = 60) {
    static std::unique_ptr<Settlement> s;
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    s = std::make_unique<Settlement>(share(market_valley(c.town_road)), d, default_building_types(), 5, p);
    CHECK(s->start(80, 80));
    for (int x = 112; x < 160; ++x) s->debug_set_track(x, 95, kTrackRoad);
    const int post = make_done(*s, "handelsbu", 113, 96, 0);
    CHECK(post >= 0 && s->trade_post_of(false) == post);
    if (c.store_road) for (int x = 85; x < 112; ++x) s->debug_set_track(x, 95, kTrackRoad);
    int store = -1;
    for (const Building& b : s->buildings()) if (b.state == BuildingState::Done && s->is_store(b)) store = b.id;
    const int stall = make_done(*s, "stall", 80, 112, 0);
    if (c.horse) { s->command_buy_cow(stall); s->step(); CHECK(s->animals_total(Animal::Horse) == 1); }
    if (c.cart) s->debug_add(store, Good::Cart, 1);
    s->debug_set_money(500);
    s->command_set_trade(gi(g), kTradeBuy, 1);
    s->command_set_trade(gi(Good::Grain), kTradeSell, 400);
    *books = true;
    int home = -1;
    for (int t = 0; t < 66 * days && home < 0; ++t) {
        s->debug_set_snow(c.snow);
        s->step();
        *books = *books && s->books_ok();
        if (s->stock_in_stores(g) > 0) home = t / 66;
    }
    if (keep) *keep = s.get();
    return home;
}

static void test_heavy_freight() {
    bool books = false;
    Settlement* s = nullptr;
    const Good mower = Good::Mower;
    // Alt på plass: kjøpt og kjørt til lageret
    const int day = run_freight({true, true, true, true, 0.f}, mower, &books, &s);
    std::printf("slåmaskin med vogn: på lager dag %d\n", day);
    CHECK(day > 0 && books && s->mowers_in_use() == 1 && s->trade_credit() < 500.f);
    // Mangler ett ledd: ikke kjøpt, pengene er urørt
    const FreightCase lacking[] = {{false, false, true, true, 0.f}, {true, false, true, true, 0.f}, {true, true, false, true, 0.f},
                                   {true, true, true, false, 0.f}, {true, true, false, false, 19.f}, {true, true, true, true, 180.f}};
    const int miss[] = {kMissHorse | kMissVehicle, kMissVehicle, kMissTownRoad, kMissStoreRoad, kMissTownRoad | kMissStoreRoad, kMissDeepSnow};
    for (int i = 0; i < 6; ++i) {
        CHECK(run_freight(lacking[i], mower, &books, &s, 40) < 0 && books);
        CHECK(s->goods_in_world(mower) == 0 && s->trade_credit() >= 500.f);
        CHECK(s->heavy_missing(mower, &s->town_links()[0], false) == miss[i]);
    }
    // Slede: verken vogn, landevei eller vei til lageret trengs fra 20 cm
    const int sled = run_freight({true, false, false, false, 20.f}, mower, &books, &s);
    std::printf("slåmaskin med slede: på lager dag %d\n", sled);
    CHECK(sled > 0 && books);
    // Vogna: hesten trekker den hjem på vei. Plogen: kløvsal holder uten vei
    CHECK(run_freight({true, false, true, true, 0.f}, Good::Cart, &books) > 0 && books);
    CHECK(run_freight({false, false, true, true, 0.f}, Good::Cart, &books, &s, 40) < 0);   // s: den forrige bygda er borte
    // Til fots: ti korn, men bare to stokker. Gjeterhunden går selv
    const auto foot = s->team_space({}, false);
    CHECK(s->fits(foot, Good::Grain) == 10 && s->fits(foot, Good::Timber) == 2 && s->fits(foot, mower) == 0 && s->fits(foot, Good::Dog) > 100);
    const auto cart = s->team_space({1, 1, 0, 0}, false);
    CHECK(s->fits(cart, mower) == 2 && s->fits(cart, Good::Plough) == 5 && s->fits(cart, Good::Thresher) == 1 && s->fits(cart, Good::Cart) == 1);
    CHECK(s->fits(s->team_space({0, 0, 1, 0}, false), mower) == 2);
    // Hestens fart i snøen
    const float speed[][2] = {{0, 1}, {100, 1}, {150, 0.5f}, {200, 0}, {260, 0}};
    for (const auto& q : speed) { s->debug_set_snow(q[0]); CHECK(std::abs(s->horse_speed() - q[1]) < 1e-4f); }
}

// M73: 15 ruter fra veien går, 16 går ikke. Rives veien, står varen igjen med varsel til veien er der igjen. Dyp snø: lasset settes igjen
static void test_heavy_home() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    const auto vp = share(market_valley());
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    const int post = make_done(s, "handelsbu", 113, 96, 0), stall = make_done(s, "stall", 80, 112, 0);
    CHECK(post >= 0 && stall >= 0);
    if (post < 0 || stall < 0) return;
    int store = -1;
    for (const Building& b : s.buildings()) if (b.state == BuildingState::Done && s.is_store(b)) store = b.id;
    s.command_buy_cow(stall);
    s.step();
    s.debug_add(store, Good::Cart, 1);
    const Settlement::Lot from = s.lot_of(s.buildings()[post]);
    CHECK(s.heavy_haul(Good::Mower, from, {120, 95 + 15, 3, 3}).vehicle == kVehicleCart);
    CHECK(s.heavy_haul(Good::Mower, from, {120, 95 + 16, 3, 3}).carry == 0);
    CHECK(s.heavy_haul(Good::Mower, from, {120, 95 - 15 - 2, 3, 3}).carry == 2 && s.heavy_haul(Good::Mower, from, {120, 95 - 16 - 2, 3, 3}).carry == 0);
    // Veien brytes mens maskinen ligger ved bua
    for (int x = 90; x < 112; ++x) s.debug_set_track(x, 95, kTrackNone);
    s.debug_add_cargo(post, Good::Mower, 1, false);
    s.take_events();
    int warned = 0;
    bool books = true;
    auto days = [&](int n, float snow) {
        for (int t = 0; t < 66 * n; ++t) {
            s.debug_set_snow(snow);
            s.step();
            books = books && s.books_ok();
            for (const Event& e : s.take_events()) warned += e.kind == EventKind::HeavyWaiting && e.a == gi(Good::Mower) && e.b == kMissStoreRoad;
        }
    };
    days(10, 0.f);
    CHECK(warned == 1 && s.stock_in_stores(Good::Mower) == 0 && s.buildings()[post].cargo_in[gi(Good::Mower)] == 1);
    for (int x = 90; x < 112; ++x) s.debug_set_track(x, 95, kTrackRoad);
    days(10, 0.f);
    CHECK(warned == 1 && s.stock_in_stores(Good::Mower) == 1);
    // Snøen når 2 m midt på turen med slede
    s.debug_add_cargo(post, Good::Thresher, 1, false);
    bool left = false;
    for (int t = 0; t < 66 * 20 && !left; ++t) {
        s.debug_set_snow(60.f);
        s.step();
        for (const Agent& a : s.agents()) left = left || (a.carry > 0 && a.carry_good == Good::Thresher && a.x < 108);
    }
    CHECK(left);
    days(2, 260.f);
    CHECK(s.dropped().size() == 1 && s.dropped()[0].load[gi(Good::Thresher)] == 1 && s.stock_in_stores(Good::Thresher) == 0 && books);
    for (const Agent& a : s.agents()) CHECK(a.job.vehicle == kVehicleNone);
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s.state_hash() && l->dropped().size() == 1);
    days(10, 60.f);
    CHECK(s.dropped().empty() && s.stock_in_stores(Good::Thresher) == 1 && books);
}

// M70: kaia går fra stranda og ut i havet; med den kommer skipet oftere og tar mer, og folk kan gå på den
static void test_quay() {
    Valley v = make_test_valley(160, 160);
    for (int y = 0; y < 160; ++y)
        for (int x = 0; x < 30; ++x) { v.ocean(x, y) = 1; v.ground(x, y) = kGOcean; v.vegetation(x, y) = kVNone; }
    for (int y = 120; y < 160; ++y)   // trang vik: ikke plass til skipet
        for (int x = 0; x < 22; ++x) { v.ocean(x, y) = 0; v.ground(x, y) = v.ground(60, 60); }
    const auto vp = share(std::move(v));
    std::vector<BuildingType> types = default_building_types();
    BuildingType q;
    q.id = "kai"; q.name = "Quay"; q.w = 3; q.h = 8; q.min_w = 2; q.max_w = 4; q.min_h = 5; q.max_h = 14;
    q.cost_timber = 24; q.cost_stone = 16; q.work = 700; q.walkable = false; q.bridge = q.quay = true;
    types.push_back(q);
    SettlementParams p = calm_params(10);
    p.start_goods = {120, 40, 1500};
    p.start_goods[gi(Good::Stone)] = 40;
    PeopleData d = test_people_data();
    Settlement s(vp, d, types, 5, p);
    CHECK(s.start(60, 60));
    const int k = s.type_index("kai");
    CHECK(s.can_place(k, 23, 60, 8, 3) && s.quay_side(23, 60, 8, 3) == 1);   // én rute på land, ut mot vest
    CHECK(s.bridge_problem(k, 40, 90, 8, 3) == 13);    // på land
    CHECK(s.bridge_problem(k, 10, 60, 8, 3) == 12);    // midt i havet
    CHECK(s.bridge_problem(k, 23, 135, 8, 3) == 11);   // ikke plass til skipet
    CHECK(s.bridge_problem(k, 2, 60, 8, 3) != 0);      // enden for nær dalkanten
    CHECK(s.can_place(k, 22, 60, 8, 3));               // hele kaia i havet, land rett innenfor
    CHECK(!s.can_place(k, 23, 60, 8, 5));
    CHECK(s.ship_every() == 20 && s.ship_capacity() == 120 && !s.has_harbour() && s.quay() < 0);
    s.command_place(k, 23, 60, 8, 3);
    s.step();
    const int b = s.building_at(25, 61);
    CHECK(b >= 0 && std::isinf(s.cost()(25, 61)) && !s.can_place(k, 23, 62, 8, 3));
    if (b < 0) return;
    bool books = true;
    for (int t = 0; t < 66 * 90 && s.buildings()[b].state != BuildingState::Done; ++t) { s.step(); books = books && s.books_ok(); }
    std::printf("kai ferdig etter %d dager\n", static_cast<int>(s.tick() / 66));
    CHECK(books && s.buildings()[b].state == BuildingState::Done);   // folk bygger den selv, fra land
    CHECK(s.passable(24, 61) && s.debug_region_at(24, 61) == s.home_region());
    const auto at = s.berth(s.buildings()[b]);
    CHECK(at.side == 1 && at.x < 23.f && at.x > 19.f && std::abs(at.y - 61.5f) < 0.01f);
    CHECK(s.quay() == b && s.has_harbour() && s.ship_every() == 10 && s.ship_capacity() == 300);
    std::string err;
    const auto bytes = s.save();
    auto l = Settlement::load(vp, d, types, p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s.state_hash() && l->quay() == b && l->passable(24, 61));
    CHECK(make_done(s, "handelsbu", 32, 60, 0) >= 0);
    // M73: store ting settes bare i land ved kaia, og bare når de kan kjøres til et lager
    const int stall = make_done(s, "stall", 60, 80, 0);
    CHECK(make_sized(s, "lager", 70, 60, 6, 6, 0) >= 0);
    s.command_buy_cow(stall);
    s.command_set_trade(gi(Good::Mower), kTradeBuy, 1);
    s.debug_set_money(300);
    s.step();
    s.debug_set_snow(0.f);
    CHECK(s.heavy_missing(Good::Mower, nullptr, true) == (kMissVehicle | kMissStoreRoad));
    s.merchant_visit();
    CHECK(s.goods_in_world(Good::Mower) == 0 && s.trade_credit() >= 300.f);
    s.debug_set_snow(40.f);
    s.merchant_visit();
    CHECK(s.buildings()[b].cargo_in[gi(Good::Mower)] == 1 && s.trade_credit() < 300.f);
    for (int t = 0; t < 66 * 15 && s.stock_in_stores(Good::Mower) == 0; ++t) { s.debug_set_snow(40.f); s.step(); }
    CHECK(s.stock_in_stores(Good::Mower) == 1 && s.books_ok());
    s.command_set_trade(gi(Good::Mower), kTradeOff, 0);
    s.take_events();
    int visits = 0;
    for (int64_t t = 0; t < kTicksPerYear; ++t) {
        s.step();
        for (const Event& e : s.take_events()) visits += e.kind == EventKind::MerchantCame;
    }
    CHECK(visits == 22);   // dag 90, 100, …, 300
    s.command_set_trade(gi(Good::Thresher), kTradeBuy, 1);
    s.debug_set_money(300);
    s.command_demolish(b);
    s.step();
    CHECK(s.quay() < 0 && !s.passable(24, 61) && s.ship_every() == 20);
    s.debug_set_snow(40.f);
    CHECK(s.heavy_missing(Good::Thresher, nullptr, true) & kMissQuay);
    s.merchant_visit();
    CHECK(s.goods_in_world(Good::Thresher) == 0);

    // Bygdestyreren legger ut en kai når bygda har handelsbu ved sjøen (testdalen har ikke stein til å bygge den ferdig)
    Settlement r(vp, d, types, 5, p);
    CHECK(r.start(60, 60));
    CHECK(make_done(r, "handelsbu", 32, 60, 0) >= 0);
    r.command_set_steward(kStewardVillage);
    int64_t t = 0;
    int site = -1;
    for (; t < 6 * kTicksPerYear && site < 0; ++t) {
        r.step();
        for (const Building& o : r.buildings()) if (o.type == k && o.state != BuildingState::Removed) site = o.id;
    }
    if (site < 0) for (const Building& o : r.buildings()) std::printf("  %s %d\n", r.building_types()[o.type].id.c_str(), static_cast<int>(o.state));
    if (site < 0) std::printf("  folk %d\n", r.alive_count());
    std::printf("styreren: kaitomt etter %.1f år\n", static_cast<double>(t) / kTicksPerYear);
    CHECK(site >= 0 && r.books_ok());
    if (site < 0) return;
    r.debug_finish_building(site);
    CHECK(r.quay() == site && r.ship_every() == 10);
}

// M66: et tettsted ber om en vare, bygda leverer den på turene sine; M67: trinnene, gjestgiveriet og høstmarkedet
static void test_orders_and_ranks() {
    PeopleData d = test_people_data();
    const auto vp = share(market_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 1500};
    p.cold_out_days = 1e9f;   // ingen hus i testen
    std::vector<BuildingType> types = default_building_types();
    BuildingType q;
    for (const BuildingType& t : types) if (t.id == "handelsbu") q = t;
    q.id = q.name = "gjestgiveri"; q.trade = false; q.inn = true; q.min_rank = kRankVillage;
    types.push_back(q);
    Settlement s(vp, d, types, 5, p);
    CHECK(s.start(80, 80));
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    int store = -1;
    for (const Building& b : s.buildings()) if (b.state == BuildingState::Done && types[b.type].capacity_per_tile > 0) store = b.id;
    CHECK(!s.offer_order());   // ingen handelsbu
    const int k = s.type_index("handelsbu");
    s.command_place(k, 90, 96);
    s.step();
    const int post = s.building_at(90, 96);
    CHECK(post >= 0 && store >= 0);
    if (post < 0 || store < 0) return;
    s.debug_finish_building(post);
    CHECK(!s.offer_order());   // bygda lager ingenting selv ennå
    s.debug_add(store, Good::Stockfish, 100);
    CHECK(s.offer_order() && s.orders().size() == 1 && !s.offer_order());   // ett oppdrag per sted
    const TownOrder first = s.orders()[0];
    CHECK(first.good == Good::Stockfish && first.amount >= 5 && first.pay > s.goods()[gi(Good::Stockfish)].value && !first.accepted);
    s.command_answer_order(first.id, false);
    s.step();
    CHECK(s.orders().empty() && s.trade_relation() == 0.f);   // nei koster ingenting
    CHECK(s.offer_order());
    const TownOrder o = s.orders()[0];
    s.command_answer_order(o.id, true);
    s.step();
    CHECK(s.orders().size() == 1 && s.orders()[0].accepted);
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(vp, d, types, p, bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->state_hash() == s.state_hash() && l->orders().size() == 1);
    bool books = true, done = false;
    int64_t t0 = s.tick();
    for (int t = 0; t < 66 * o.days && !done; ++t) {
        s.step();
        books = books && s.books_ok();
        for (const Event& e : s.take_events()) if (e.kind == EventKind::OrderDone) { done = true; CHECK(e.a == o.town && e.b == std::lround(o.amount * o.pay)); }
    }
    std::printf("oppdrag: %d tørrfisk levert etter %d av %d dager, forhold %.1f, %.0f mynter\n", o.amount, static_cast<int>((s.tick() - t0) / 66), o.days,
                s.trade_relation(), s.trade_credit());
    CHECK(done && books && s.orders_done() == 1 && s.trade_relation() >= p.order_relation && s.trade_credit() >= o.amount * o.pay - 1.f);
    // For sent: forholdet svekkes
    CHECK(s.offer_order());
    s.command_answer_order(s.orders()[0].id, true);
    s.step();
    s.collapse(post);   // M73: rives kan den ikke mens varene venter der
    const float before = s.trade_relation();
    bool failed = false;
    for (int t = 0; t < 66 * 330 && !failed; ++t) {
        s.step();
        for (const Event& e : s.take_events()) failed = failed || e.kind == EventKind::OrderFailed;
    }
    CHECK(failed && s.trade_relation() < before);
    // Trinnene: gjestgiveriet låses opp, og markedsbygda har høstmarked
    const int inn = s.type_index("gjestgiveri");
    s.debug_set_rank(kRankHamlet);
    CHECK(!s.type_available(inn));
    for (const RankNeed& n : s.rank_needs(kRankVillage)) CHECK(n.need > 0);
    s.debug_set_rank(kRankMarket);
    CHECK(s.type_available(inn));
    CHECK(make_done(s, "gjestgiveri", 80, 110, 0) >= 0);
    s.command_place(k, 90, 96);
    s.step();
    const int post2 = s.building_at(90, 96);
    CHECK(post2 >= 0);
    if (post2 < 0) return;
    s.debug_finish_building(post2);
    s.command_set_trade(gi(Good::Stockfish), kTradeSell, 0);
    s.debug_add(store, Good::Stockfish, 60);
    s.debug_add(store, Good::Grain, 300);
    int fairs = 0, guests = 0;
    for (int t = 0; t < 66 * 370; ++t) {
        s.step();
        books = books && s.books_ok();
        guests = std::max(guests, s.inn_guests_year());
        for (const Event& e : s.take_events()) fairs += e.kind == EventKind::FairHeld;
    }
    std::printf("høstmarked: %d, gjester: %d, %d folk, korn %d, dag %d\n", fairs, guests, s.alive_count(), static_cast<int>(s.stock_in_stores(Good::Grain)), s.day_of_year());
    CHECK(books && fairs == 1 && guests >= 5);
}

// M65: smia lager verktøy og hestesko, og kjøpmannens redskap virker med hest
static void test_m65_smithy() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(200, 200));
    SettlementParams p = calm_params(12);
    p.start_goods = {60, 20, 400, 20};
    std::vector<BuildingType> types = default_building_types();
    BuildingType q;
    for (const BuildingType& t : types) if (t.id == "blesterovn") q = t;
    q.id = q.name = "smie"; q.smithy = true; q.slots = 1;
    q.mill_in = Good::Iron; q.mill_out = Good::HandTools; q.mill_two = true; q.mill_out2 = Good::Horseshoes;
    q.mill_extra = Good::Charcoal; q.mill_extra_n = 1; q.mill_batch = 1; q.mill_yield = 2; q.mill_in_capacity = 4; q.stack_capacity = 8;
    types.push_back(q);
    Settlement s(vp, d, types, 5, p);
    CHECK(s.start(100, 100));
    int store = -1;
    for (const Building& b : s.buildings()) if (b.state == BuildingState::Done && types[b.type].capacity_per_tile > 0) store = b.id;
    const int smie = make_done(s, "smie", 92, 100, 1);
    const int stall = make_done(s, "stall", 106, 106, 0);
    CHECK(store >= 0 && smie >= 0 && stall >= 0);
    if (store < 0 || smie < 0 || stall < 0) return;
    s.command_buy_cow(stall); s.command_buy_cow(stall);
    s.debug_add(store, Good::Iron, 12);
    s.debug_add(store, Good::Charcoal, 12);
    bool books = true, compared = false;
    for (int t = 0; t < 66 * 60; ++t) {
        s.step();
        books = books && s.books_ok();
        if (!compared && s.buildings()[smie].mill_out_good == Good::Horseshoes) {   // lagring midt i arbeidet
            compared = true;
            const auto bytes = s.save();
            std::string err;
            auto l = Settlement::load(vp, d, types, p, bytes.data(), bytes.size(), &err);
            CHECK(l != nullptr && l->state_hash() == s.state_hash());
            if (l) {
                for (int k = 0; k < 300; ++k) { s.step(); l->step(); }
                CHECK(l->state_hash() == s.state_hash());
            }
        }
    }
    std::printf("smie: verktøy %d, sko %d, jern igjen %d, hester %d, stakk %d, på lager %d\n", static_cast<int>(s.goods_in_world(Good::HandTools)),
                static_cast<int>(s.goods_in_world(Good::Horseshoes)), static_cast<int>(s.stock_in_stores(Good::Iron)), s.animals_total(Animal::Horse), s.buildings()[smie].mill_stack, static_cast<int>(s.stock_in_stores(Good::HandTools)));
    CHECK(books && compared && s.fine_tools() && s.tools_on());
    CHECK(s.animals_total(Animal::Horse) == 2 && s.horses_shod() == 2);
    CHECK(std::abs(s.horse_bonus() - (2 * p.horse_bonus + 2 * p.shoe_bonus)) < 1e-4f);
    CHECK(!s.smith_wants(Good::HandTools) && !s.smith_wants(Good::Horseshoes) && s.stock_in_stores(Good::Iron) > 0);   // stopper når det er nok
    s.command_set_trade(gi(Good::HandTools), kTradeSell, 4);
    s.step();
    CHECK(s.smith_wants(Good::HandTools));
    // Redskapen: én per hest, høyst så mange som hjelper
    CHECK(s.rakes_in_use() == 0 && s.ploughs_in_use() == 0 && !s.threshing());
    const int base = s.grass_carry();
    s.debug_add(store, Good::HorseRake, 1);
    s.debug_add(store, Good::Plough, 3);
    s.debug_add(store, Good::Thresher, 1);
    CHECK(s.rakes_in_use() == 1 && s.ploughs_in_use() == 2 && s.threshing() && s.grass_carry() == base * p.rake_carry);
}

// M65: en hesterive bestilt hos kjøpmannen hentes hjem med handelsturen
static void test_m65_fetch() {
    PeopleData d = test_people_data();
    const auto vp = share(market_valley());
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    s.command_place(s.type_index("handelsbu"), 90, 96);
    s.step();
    const int post = s.building_at(90, 96);
    CHECK(post >= 0);
    if (post < 0) return;
    s.debug_finish_building(post);
    for (const Building& b : s.buildings())
        if (b.state == BuildingState::Done && s.building_types()[b.type].capacity_per_tile > 0) { s.debug_add(b.id, Good::Clothes, 40); break; }
    s.command_set_trade(gi(Good::Clothes), kTradeSell, 0);
    s.command_set_trade(gi(Good::HorseRake), kTradeBuy, 1);
    const int stall = make_done(s, "stall", 80, 112, 0);   // M73: riva må kjøres hjem
    s.command_buy_cow(stall);
    s.step();
    for (const Building& b : s.buildings())
        if (b.state == BuildingState::Done && s.is_store(b)) { s.debug_add(b.id, Good::Cart, 1); break; }
    int sold = 0, day = -1;
    bool books = true;
    for (int t = 0; t < 66 * 300 && day < 0; ++t) {
        s.step();
        books = books && s.books_ok();
        for (const Event& e : s.take_events()) if (e.kind == EventKind::MarketTrip) sold += e.a;
        if (s.stock_in_stores(Good::HorseRake) > 0) day = t / 66;
    }
    std::printf("kjøpmannen: hesterive hjemme dag %d etter %d klær solgt\n", day, sold);
    CHECK(books && day > 0 && sold > 0 && s.goods_in_world(Good::HorseRake) == 1 && s.rakes_in_use() == 1);
}

static void test_m62_towns() {
    GenParams gp;
    gp.seed = 42;
    const World a = generate(gp), b = generate(gp);
    CHECK(a.towns.size() >= 20 && a.towns.size() == b.towns.size() && !a.roads.empty() && !a.sea_lanes.empty());
    bool same = a.towns.size() == b.towns.size();
    for (size_t i = 0; same && i < a.towns.size(); ++i)
        same = a.towns[i].x == b.towns[i].x && a.towns[i].y == b.towns[i].y && a.towns[i].name == b.towns[i].name && a.towns[i].wants == b.towns[i].wants;
    CHECK(same && a.road.d == b.road.d);
    int admin[4] = {0, 0, 0, 0};
    for (const Town& t : a.towns) {
        CHECK(a.land(t.x, t.y) && (t.wants & t.makes) == 0 && !t.name.empty());
        if (t.kind == kTownAdmin) ++admin[t.region];
        for (const StartSite& st : a.starts) CHECK(std::max(std::abs(st.x - t.x), std::abs(st.y - t.y)) >= 6);
    }
    CHECK(admin[1] == 1 && admin[2] == 1 && admin[3] == 1);
    int road_start = -1;
    for (size_t i = 0; i < a.starts.size(); ++i) {
        const auto links = town_links(a, a.starts[i].x, a.starts[i].y);
        CHECK(!links.empty());
        for (const TownLink& l : links) if (l.road) road_start = static_cast<int>(i);
    }
    CHECK(road_start >= 0);
    if (road_start < 0) return;
    // Landeveien går fra kant til kant i dalen
    const Valley v = generate_valley(a, a.starts[road_start].x, a.starts[road_start].y);
    int edge = 0;
    for (int i : v.road) edge += i % v.w == 0 || i / v.w == 0 || i % v.w == v.w - 1 || i / v.w == v.h - 1;
    std::printf("tettsteder: %zu, landevei i startdal %d: %zu ruter, %d på kanten\n", a.towns.size(), road_start, v.road.size(), edge);
    CHECK(v.road.size() > 500 && edge >= 2 && !v.links.empty());
    // M73: rutene som mangler av vei, er tomme når og bare når lenka har vei; bygges de, gjelder veien for alle
    int gaps = 0;
    const int roads = static_cast<int>(std::count(a.road.d.begin(), a.road.d.end(), 1));
    World c = generate(gp);
    for (size_t i = 0; i < a.starts.size(); ++i) {
        bool added = false;
        for (const TownLink& l : town_links(c, a.starts[i].x, a.starts[i].y)) {
            if (l.sea) continue;
            std::vector<int> route;
            const auto gap = road_gap(c, a.starts[i].x, a.starts[i].y, l.town, &route);
            if (!added) CHECK(gap.empty() == l.road);   // lenkene er regnet før denne startdalen bygde noe
            CHECK(route.size() >= gap.size() && !route.empty());
            if (gap.empty() || added || gaps >= 3) continue;
            ++gaps;
            added = true;
            float days = 0;
            std::vector<int> cells;
            for (const RoadCell& q : gap) {
                CHECK(q.days >= 40.f && q.days <= 120.f && (q.timber == 0 || q.timber == 10) && !c.road[q.cell]);
                days += q.days;
                cells.push_back(q.cell);
            }
            std::printf("vei ut: startdal %zu til %s, %zu km, %.0f dagsverk\n", i, l.info.name.c_str(), gap.size(), days);
            add_road(c, {cells[0]});
            CHECK(road_gap(c, a.starts[i].x, a.starts[i].y, l.town).size() == gap.size() - 1);
            add_road(c, cells);
            CHECK(road_gap(c, a.starts[i].x, a.starts[i].y, l.town).empty());
            for (const TownLink& n : town_links(c, a.starts[i].x, a.starts[i].y)) if (n.town == l.town && !n.sea) CHECK(n.road);
        }
    }
    CHECK(gaps > 0 && static_cast<int>(std::count(c.road.d.begin(), c.road.d.end(), 1)) == roads + static_cast<int>(c.built.size()));
}

// M63: bygdestyreren driver en bygd i flere år i en ekte dal, og handelen mellom to bygder flytter ekte varer
static void test_m63_steward() {
    GenParams gp;
    gp.seed = 42;
    World w = generate(gp);
    const size_t before = w.towns.size();
    place_villages(w, 8);
    CHECK(w.towns.size() == before + 8);
    place_villages(w, 8);
    CHECK(w.towns.size() == before + 8);
    for (size_t i = before; i < w.towns.size(); ++i) {
        const Town& t = w.towns[i];
        CHECK(t.kind == kTownSettlement && w.land(t.x, t.y) && !t.name.empty());
        for (const StartSite& s : w.starts) CHECK(std::max(std::abs(s.x - t.x), std::abs(s.y - t.y)) >= 6);
        for (size_t j = 0; j < i; ++j) CHECK(std::max(std::abs(w.towns[j].x - t.x), std::abs(w.towns[j].y - t.y)) >= 4);
    }
    const size_t all = w.towns.size();   // M77: bygda spilleren forlater, sist, og bare én gang per rute
    const int added = add_village(w, w.starts[0].x, w.starts[0].y);
    CHECK(added == static_cast<int>(all) && w.towns[added].kind == kTownSettlement && !w.towns[added].name.empty());
    CHECK(add_village(w, w.starts[0].x, w.starts[0].y, "Annet") == added && w.towns.size() == all + 1);
    CHECK(add_village(w, w.towns[before].x, w.towns[before].y) == static_cast<int>(before) && add_village(w, -1, 5) == -1);
    w.towns.pop_back();
    const Town at = w.towns[before];
    const auto vp = share(generate_valley(w, at.x, at.y));
    PeopleData d = test_people_data();
    std::unique_ptr<Settlement> s;
    for (const auto& [x, y] : village_origins(*vp)) {
        s = std::make_unique<Settlement>(vp, d, default_building_types(), 7);
        if (s->start(x, y)) break;
    }
    s->set_steward(kStewardVillage);
    std::string err;
    for (int t = 0; t < 24000 * 2 + 500; ++t) s->step();
    const auto bytes = s->save();
    auto l = Settlement::load(vp, d, default_building_types(), SettlementParams(), bytes.data(), bytes.size(), &err);
    CHECK(l != nullptr && l->state_hash() == s->state_hash() && l->steward() == kStewardVillage);
    for (int t = 0; t < 1200; ++t) { s->step(); l->step(); }
    CHECK(l->state_hash() == s->state_hash());
    for (int t = 0; t < 24000 * 3; ++t) s->step();
    int done = 0;
    for (const Building& b : s->buildings()) done += b.state == BuildingState::Done;
    std::printf("bygdestyrer (%s, %s): %d folk, %d bygg, %d veiruter etter 5 år\n", at.name.c_str(), steward_profile_name(s->steward_profile()),
                s->alive_count(), done, s->road_tiles());
    CHECK(s->books_ok() && s->alive_count() >= 30 && done >= 20);
    // Handel mellom bygder: bare det den andre trenger eller har til overs
    const VillageMarket m = s->market_state();
    CHECK(m.alive && (m.wants & m.makes) == 0);
    const int64_t grain = s->stock_in_stores(Good::Stone);
    s->village_trade(Good::Stone, 12);
    CHECK(s->stock_in_stores(Good::Stone) <= grain + 12 && s->books_ok());
    const int64_t had = s->stock_in_stores(Good::Grain);
    s->village_trade(Good::Grain, -10);
    CHECK(s->stock_in_stores(Good::Grain) == std::max<int64_t>(0, had - 10) && s->books_ok());
}

static void test_m63_village_trade() {
    PeopleData d = test_people_data();
    Valley v = market_valley();
    v.links[0].info.kind = kTownSettlement;
    const auto vp = share(std::move(v));
    SettlementParams p = calm_params(10);
    p.start_goods = {60, 40, 900};
    Settlement s(vp, d, default_building_types(), 5, p);
    CHECK(s.start(80, 80));
    CHECK(s.trade_partner(false) == -1);   // bygda finnes ikke ennå
    VillageMarket m;
    m.alive = true;
    m.demand[gi(Good::Grain)] = 15;
    m.wants = 1u << gi(Good::Grain);
    s.set_village_market(vp->links[0].town, m);
    CHECK(s.trade_partner(false) == 0);
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    s.command_place(s.type_index("handelsbu"), 90, 96);
    s.step();
    const int post = s.building_at(90, 96);
    CHECK(post >= 0);
    if (post < 0) return;
    s.debug_finish_building(post);
    s.command_set_trade(gi(Good::Grain), kTradeSell, 400);
    int sold = 0;
    for (int t = 0; t < 66 * 90; ++t) {
        s.step();
        for (const VillageDeal& q : s.take_village_deals()) { CHECK(q.good == Good::Grain && q.n > 0); sold += q.n; }
    }
    CHECK(sold == 15 && s.books_ok());   // ikke mer enn bygda ville ha
    m.alive = false;
    s.set_village_market(vp->links[0].town, m);
    CHECK(s.trade_partner(false) == -1);
}

// ---- M72: slekt og nabohjelp ----

static SettlementParams kin_params(int count) {
    SettlementParams p = calm_params(count);
    p.start_goods = {60, 40, 900};
    p.kin_move = 0.f;
    p.kin_marry = 0.f;
    p.arrive_per_day = 0.f;   // ingen fremmede: da kan folk telles
    p.arrive_mood = 0.f;
    p.old_age_base = 0.f;
    return p;
}
static MingleParty kin_party(Settlement& s, int x, bool player, int other) {
    MingleParty q;
    q.s = &s;
    q.x = x;
    q.y = 100;
    q.place = 100 * 320 + x;
    q.town = player ? -1 : x;
    q.name = player ? "Heim" : "Granbygd";
    q.player = player;
    q.neighbours = {100 * 320 + other};
    s.set_place(q.place);
    return q;
}
static void kin_days(std::vector<MingleParty>& ps, int days) {
    for (int d = 0; d < days; ++d) {
        for (MingleParty& q : ps) for (int64_t t = 0; t < q.s->ticks_per_day(); ++t) q.s->step();
        if (d % 10 == 9) mingle(ps);
    }
}
static int kin_living(const std::vector<MingleParty>& ps) {   // også dem som er på reise
    int n = 0;
    for (const MingleParty& q : ps) {
        n += q.s->alive_count();
        for (const Convoy& c : q.s->convoys()) n += static_cast<int>(c.people.people.size());
    }
    return n;
}
static std::vector<int> kin_family(const Settlement& s, size_t least) {   // en hel husstand med barn
    for (const Household& h : s.households()) {
        std::vector<int> ids;
        bool kid = false;
        for (int id : h.members) if (!s.people()[id].dead) { ids.push_back(id); kid = kid || s.people()[id].mother >= 0; }
        if (kid && ids.size() >= least && s.can_move(ids)) return ids;
    }
    return {};
}

static void test_m72_take_out_in() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    Settlement a(vp, d, default_building_types(), 5, kin_params(30)), b(vp, d, default_building_types(), 6, kin_params(20));
    CHECK(a.start(80, 80) && b.start(60, 60));
    a.set_place(1000);
    b.set_place(2000);
    for (int i = 0; i < 3000; ++i) a.step();   // ulik klokke
    for (int i = 0; i < 200; ++i) b.step();
    const std::vector<int> ids = kin_family(a, 3);
    CHECK(!ids.empty());
    if (ids.empty()) return;
    a.debug_person(ids[0]).skills[0] = 77;
    a.debug_person(ids[0]).marks = 1;
    std::vector<Person> old;
    std::vector<uint64_t> uid;
    std::vector<double> age;
    for (int id : ids) { old.push_back(a.people()[id]); uid.push_back(a.kin_id(id)); age.push_back(a.life_age(id)); }
    std::vector<std::vector<bool>> kin;
    for (int i : ids) { kin.emplace_back(); for (int j : ids) kin.back().push_back(a.close_kin(i, j)); }
    const int before = a.alive_count() + b.alive_count();
    MovingGroup g = a.take_out(ids, 2000);
    CHECK(static_cast<int>(g.people.size()) + a.alive_count() + b.alive_count() == before);
    const std::vector<int> in = b.take_in(std::move(g), -1);
    CHECK(a.alive_count() + b.alive_count() == before && in.size() == ids.size());
    std::vector<int> now(ids.size(), -1);
    for (size_t i = 0; i < ids.size(); ++i)
        for (int n : in) if (b.kin_id(n) == uid[i]) now[i] = n;
    for (size_t i = 0; i < ids.size(); ++i) {
        CHECK(now[i] >= 0);
        if (now[i] < 0) return;
        const Person& p = b.people()[now[i]];
        CHECK(p.first_name == old[i].first_name && p.sex == old[i].sex && p.skills == old[i].skills && p.marks == old[i].marks);
        CHECK(p.genome.genes == old[i].genome.genes && p.genome.looks == old[i].genome.looks);
        CHECK(std::abs(b.life_age(now[i]) - age[i]) < 0.01);
        CHECK(p.came_from == 1000 && a.people()[ids[i]].moved_to == 2000 && a.people()[ids[i]].dead);
        for (size_t j = 0; j < ids.size(); ++j) CHECK(b.close_kin(now[i], now[j]) == kin[i][j]);
    }
    // Hjem igjen: samme slekts-id, og fortsatt av grunnleggernes slekt i den første bygda
    for (int i = 0; i < 100; ++i) b.step();
    CHECK(b.can_move(in));
    const std::vector<int> back = a.take_in(b.take_out(in, 1000), -1);
    CHECK(back.size() == ids.size() && a.alive_count() + b.alive_count() == before);
    for (int id : back) {
        CHECK(std::find(uid.begin(), uid.end(), a.kin_id(id)) != uid.end());
        CHECK(a.people()[id].line_place == 1000);
    }
    for (int i = 0; i < 500; ++i) { a.step(); b.step(); }
    CHECK(a.books_ok() && b.books_ok());
    for (Settlement* s : {&a, &b}) {
        const auto bytes = s->save();
        std::string err;
        auto l = Settlement::load(vp, d, default_building_types(), kin_params(30), bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s->state_hash());
    }
}

static void test_m72_cannot_move() {
    PeopleData d = test_people_data();
    Settlement a(share(make_test_valley(160, 160)), d, default_building_types(), 5, kin_params(30));
    CHECK(a.start(80, 80));
    const std::vector<int> ids = kin_family(a, 3);
    CHECK(!ids.empty() && !a.can_move({}));
    if (ids.empty()) return;
    int kid = -1, father = -1, mother = -1;
    for (int id : ids) if (a.people()[id].mother >= 0) { kid = id; mother = a.people()[id].mother; father = a.people()[id].father; }
    a.debug_set_age(kid, 3);
    std::vector<int> grown;
    for (int id : ids) if (a.life_age(id) >= 14) grown.push_back(id);
    CHECK(!a.can_move(grown));          // et lite barn blir ikke igjen alene
    a.debug_person(mother).pregnant_until = a.tick() + 5000;
    a.debug_person(mother).pregnancy_father = father;
    CHECK(a.can_move(ids));
    std::vector<int> no_father;
    for (int id : ids) if (id != father) no_father.push_back(id);
    CHECK(!a.can_move(no_father));
    a.debug_person(mother).pregnant_until = -1;
    CHECK(a.depart(ids, 2000, kMoveUnhappy, 5, -1) && !a.can_move(ids));   // allerede på vei
}

static void test_m72_marriage() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    SettlementParams p = kin_params(30);
    p.kin_marry = 1.f;
    Settlement a(vp, d, default_building_types(), 5, p), b(vp, d, default_building_types(), 6, p);
    CHECK(a.start(80, 80) && b.start(80, 80));
    // Én ugift kvinne med et lite barn i a, én ugift mann i b
    int w = -1, kid = -1, man = -1;
    for (const Person& q : a.people()) if (q.mother >= 0) { kid = q.id; w = q.mother; }
    for (const Person& q : b.people()) if (q.sex == Sex::Male && q.mother < 0) man = q.id;
    CHECK(w >= 0 && man >= 0);
    if (w < 0 || man < 0) return;
    for (const Person& q : a.people()) if (q.id != w && q.id != kid && q.partner < 0) a.debug_set_age(q.id, 5);
    for (const Person& q : b.people()) if (q.id != man && q.partner < 0) b.debug_set_age(q.id, 5);
    a.kill(a.people()[w].partner, DeathCause::Hunger);
    if (b.people()[man].partner >= 0) b.kill(b.people()[man].partner, DeathCause::Hunger);
    a.debug_set_age(w, 30);
    a.debug_set_age(kid, 5);
    b.debug_set_age(man, 32);
    std::vector<MingleParty> ps{kin_party(a, 100, true, 110), kin_party(b, 110, false, 100)};
    const uint64_t wid = a.kin_id(w), kin = a.kin_id(kid);
    const int total = kin_living(ps);
    int out = 0, in = 0;
    for (int k = 0; k < 6; ++k) {
        kin_days(ps, 10);
        CHECK(kin_living(ps) == total);
        for (const Event& e : a.take_events()) out += e.kind == EventKind::MarriedOut;
        for (const Event& e : b.take_events()) in += e.kind == EventKind::MarriedIn;
    }
    CHECK(out == 1 && in == 1);
    int bride = -1, child = -1;
    for (const Person& q : b.people()) { if (b.kin_id(q.id) == wid) bride = q.id; if (b.kin_id(q.id) == kin) child = q.id; }
    CHECK(bride >= 0 && child >= 0);
    if (bride < 0 || child < 0) return;
    CHECK(b.people()[man].partner == bride && b.people()[bride].partner == man);
    CHECK(b.people()[child].household == b.people()[bride].household && b.people()[man].household == b.people()[bride].household);
    CHECK(b.people()[bride].promised_to == 0 && b.people()[man].promised_to == 0);
    CHECK(a.neighbours().at(ps[1].place).goodwill > 4.f && a.books_ok() && b.books_ok());
}

static void test_m72_help() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    SettlementParams rich = kin_params(20), poor = kin_params(20);
    poor.start_goods = {60, 40, 0};
    rich.hunger_days = poor.hunger_days = 30.f;
    Settlement a(vp, d, default_building_types(), 5, rich), b(vp, d, default_building_types(), 6, poor);
    CHECK(a.start(80, 80) && b.start(80, 80));
    const int store = a.nearest_store(80, 80, Good::Grain, 1, false);
    if (store >= 0) a.debug_add(store, Good::Grain, 4000);
    std::vector<MingleParty> ps{kin_party(a, 100, true, 110), kin_party(b, 110, false, 100)};
    CHECK(a.help_need() == 0 && b.help_need() == 1 && a.help_surplus(Good::Grain) > 100);
    kin_days(ps, 10);
    CHECK(a.asks().size() == 1);   // PC-bygda ber spilleren
    if (a.asks().size() != 1) return;
    const NeighbourAsk ask = a.asks()[0];
    CHECK(ask.place == ps[1].place && ask.amount >= 5 && ask.kind == AskKind::Goods);
    int64_t gone = 0;
    a.command_answer_ask(ask.id, true);
    int64_t left_at = -1, came_at = -1;
    int came = 0;
    for (int k = 0; k < 10; ++k) {
        for (int day = 0; day < 10; ++day) {
            kin_days(ps, 1);
            if (left_at < 0 && !a.convoys().empty()) left_at = a.tick();
        }
        mingle(ps);
        CHECK(a.books_ok() && b.books_ok());
        for (const Event& e : b.take_events()) if (e.kind == EventKind::HelpCame) { came += e.b; if (came_at < 0) came_at = b.tick(); }
        int64_t now = came;
        for (const Convoy& c : a.convoys()) now += c.goods[gi(ask.good)];
        CHECK(now >= gone && now <= ask.amount);   // ingenting blir borte underveis
        gone = now;
    }
    CHECK(left_at >= 0 && came_at >= 0 && came == ask.amount);
    CHECK(came_at - left_at >= (a.neighbours().at(ps[1].place).days - 1) * a.ticks_per_day());
    CHECK(b.neighbours().at(ps[0].place).goodwill > 0.f);
    std::printf("nabohjelp: %d av %d varer fram på %d dager\n", came, ask.amount, static_cast<int>((came_at - left_at) / a.ticks_per_day()));
}

static void test_m72_help_refused() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    for (int round = 0; round < 3; ++round) {   // 0 nei til PC-bygda, 1 spilleren ber og får, 2 forholdet er for dårlig
        SettlementParams rich = kin_params(20), poor = kin_params(20);
        poor.start_goods = {60, 40, 0};
    rich.hunger_days = poor.hunger_days = 30.f;
        Settlement a(vp, d, default_building_types(), 5, rich), b(vp, d, default_building_types(), 6, poor);
        CHECK(a.start(80, 80) && b.start(80, 80));
        const int store = a.nearest_store(80, 80, Good::Grain, 1, false);
        if (store >= 0) a.debug_add(store, Good::Grain, 4000);
        std::vector<MingleParty> ps{kin_party(a, 100, round == 0, 110), kin_party(b, 110, round != 0, 100)};
        mingle(ps);
        const int pa = ps[0].place, pb = ps[1].place;
        if (round == 0) {
            CHECK(a.asks().size() == 1);
            if (a.asks().empty()) continue;
            const float was = b.neighbours().at(pa).goodwill;
            a.command_answer_ask(a.asks()[0].id, false);
            kin_days(ps, 10);
            CHECK(a.asks().empty() && a.promises().empty() && std::abs(b.neighbours().at(pa).goodwill - (was - 3.f)) < 0.2f);
            continue;
        }
        CHECK(b.help_problem(pa) == 0 && b.help_problem(12345) == 1 && a.help_problem(pb) == 2);
        if (round == 2) a.change_goodwill(pb, -40.f);
        b.command_ask_help(pa);
        b.step();
        CHECK(b.help_problem(pa) == 5);
        mingle(ps);
        CHECK(b.help_problem(pa) == 3);
        int refused = 0;
        for (const Event& e : b.take_events()) refused += e.kind == EventKind::HelpRefused;
        CHECK(a.promises().empty() == (round == 2) && refused == (round == 2 ? 1 : 0));
    }
}

// Redskapen: vogn bare på vei, slede bare på snø
static void test_m72_help_vehicle() {
    PeopleData d = test_people_data();
    for (int round = 0; round < 3; ++round) {   // 0 ingen vei, 1 vei, 2 snø
        const auto vp = share(make_test_valley(160, 160));
        SettlementParams p = kin_params(20);
        Settlement a(vp, d, default_building_types(), 5, p);
        CHECK(a.start(80, 80));
        a.set_place(1000);
        const int stall = make_done(a, "stall", 90, 84, 0);
        CHECK(stall >= 0);
        if (stall < 0) return;
        a.debug_set_money(200.f);
        a.command_buy_cow(stall);   // for korn
        a.step();
        CHECK(a.animals_total(Animal::Horse) == 1);
        const int store = a.nearest_store(80, 80, Good::Grain, 1, false);
        CHECK(store >= 0);
        if (store < 0) return;
        a.debug_add(store, Good::Cart, 1);
        if (round == 1) {
            const Building& s = a.buildings()[store];
            for (int x = s.x; x < 160; ++x) a.debug_set_track(x, s.y + s.h, kTrackRoad);
        }
        if (round == 2) a.debug_set_snow(40.f);
        HelpPromise h;
        h.to = 2000;
        h.left = 60;
        h.until = 90;
        h.days = 4;
        h.exit_x = 1.f;
        h.exit_y = (a.buildings()[store].y + a.buildings()[store].h + 0.5f) / 160.f;
        h.road = true;
        a.promise_help(h);
        bool cart = false, sled = false, any = false;
        for (int t = 0; t < 300; ++t) {
            a.step();
            for (const Agent& q : a.agents())
                if (q.job.kind == JobKind::Aid) { any = true; cart = cart || q.job.vehicle == kVehicleCart; sled = sled || q.job.vehicle == kVehicleSled; }
        }
        CHECK(any && cart == (round == 1) && sled == (round == 2));
        CHECK(a.books_ok());
    }
}

// Samme resultat uansett rekkefølge i lista, og når alle lagres og lastes midtveis
static void test_m72_mingle_order() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    SettlementParams p = kin_params(30);
    p.kin_marry = 0.5f;
    p.kin_move = 1.f;
    p.kin_keep = 5;
    std::vector<std::vector<uint64_t>> hashes;
    int moved = 0;
    for (int round = 0; round < 3; ++round) {
        std::vector<std::unique_ptr<Settlement>> ss;
        for (int i = 0; i < 3; ++i) {
            ss.push_back(std::make_unique<Settlement>(vp, d, default_building_types(), 5 + i, p));
            CHECK(ss.back()->start(80, 80));
            for (int k = 0; k < 16 && i == 0; ++k) CHECK(make_done(*ss.back(), "tommerhus", 92 + 7 * (k % 4), 70 + 7 * (k / 4), 0) >= 0);   // ledige hus bare her
        }
        auto parties = [&]() {
            std::vector<MingleParty> ps;
            for (int i = 0; i < 3; ++i) {
                ps.push_back(kin_party(*ss[i], 100 + 10 * i, i == 0, 110));
                ps.back().neighbours = {100 * 320 + 100, 100 * 320 + 110, 100 * 320 + 120};
            }
            if (round == 1) std::reverse(ps.begin(), ps.end());
            return ps;
        };
        std::vector<MingleParty> ps = parties();
        const int total = kin_living(ps);
        kin_days(ps, 30);
        if (round == 2) {
            for (auto& s : ss) {
                const auto bytes = s->save();
                std::string err;
                auto l = Settlement::load(vp, d, default_building_types(), p, bytes.data(), bytes.size(), &err);
                CHECK(l && l->state_hash() == s->state_hash());
                if (!l) return;
                s = std::move(l);
            }
            ps = parties();
        }
        CHECK(kin_living(ps) == total);
        kin_days(ps, 60);
        CHECK(kin_living(ps) == total);
        hashes.emplace_back();
        for (auto& s : ss) {
            hashes.back().push_back(s->state_hash());
            CHECK(s->books_ok());
            for (const Person& q : s->people()) moved += q.came_from >= 0;
        }
    }
    CHECK(hashes[0] == hashes[1] && hashes[0] == hashes[2]);
    CHECK(moved > 0);
    std::printf("mingle: %d flyttet på 90 dager\n", moved / 3);
}

// Fornøyde husstander i spillerens bygd blir der de er
static void test_m72_player_keeps() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    SettlementParams p = kin_params(20);
    p.kin_move = 1.f;
    p.kin_keep = 1;
    Settlement a(vp, d, default_building_types(), 5, p), b(vp, d, default_building_types(), 6, p);
    CHECK(a.start(80, 80) && b.start(80, 80));
    for (int i = 0; i < 3; ++i) CHECK(make_done(b, "tommerhus", 95 + 10 * i, 80, 0) >= 0);   // ledige hus hos naboen
    std::vector<MingleParty> ps{kin_party(a, 100, true, 110), kin_party(b, 110, false, 100)};
    kin_days(ps, 200);
    CHECK(a.departures().empty() && a.convoys().empty());
    for (const Person& q : a.people()) CHECK(q.moved_to < 0);
}

// ---- M74: jord som slites ----------------------------------------------------------------
static std::vector<BuildingType> soil_types() {
    std::vector<BuildingType> t = default_building_types();
    for (const BuildingType& o : t)
        if (o.id == "aker") {
            BuildingType p = o;
            p.id = "potetaker"; p.field_crop = Good::Potato; p.crop_days = 55; p.yield_per_tile = 20;
            t.push_back(p);
            break;
        }
    return t;
}

// Tallene fra spesifikasjonen: korn hvert år, vekstskifte med gjødsel, vekstskifte med brakk
static void test_m74_numbers() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, soil_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    const int f = place_done(s, "aker", 100, 100, 8, 8);
    CHECK(f >= 0);
    if (f < 0) return;
    auto b = [&]() -> const Building& { return s.buildings()[f]; };
    const int n = b().area(), full = s.manure_need(b());
    CHECK(b().soil == 1.f && b().crop == kCropGrain && std::abs(s.soil_factor(b()) - 1.f) < 1e-6f);
    int told = 0;
    s.take_events();
    for (int y = 0; y < 7; ++y) s.debug_soil_year(f, kCropGrain, n, 0);
    CHECK(std::abs(s.soil_factor(b()) - 0.64f) < 0.01f && b().crop_years == 7 && b().crop_last == kCropGrain);
    for (const Event& e : s.take_events()) told += e.kind == EventKind::SoilTired && e.a == f;
    CHECK(told == 1);   // bare første gang
    s.debug_soil_year(f, kCropFallow, 0, 0);
    CHECK(std::abs(b().soil - 0.54f) < 0.001f && b().crop_last == kCropFallow && b().crop_years == 1);
    s.debug_set_soil(f, 0.8f);   // korn og potet annethvert år med full gjødsling holder seg
    for (int y = 0; y < 10; ++y) s.debug_soil_year(f, y % 2 ? kCropPotato : kCropGrain, n, full);
    CHECK(b().soil >= 0.8f);
    s.debug_set_soil(f, 0.8f);   // korn, potet og brakk uten gjødsel også
    for (int y = 0; y < 12; ++y) s.debug_soil_year(f, y % 3 == 0 ? kCropGrain : y % 3 == 1 ? kCropPotato : kCropFallow, y % 3 == 2 ? 0 : n, 0);
    CHECK(b().soil >= 0.8f);
    s.debug_set_soil(f, 0.8f);   // halve åkeren høstet: halv slitasje og halv hvile
    s.debug_soil_year(f, kCropFlax, n / 2, 0);
    CHECK(std::abs(b().soil - (0.8f + 0.02f + 0.06f - 0.06f)) < 0.001f);
}

// Valget gjelder med en gang på en urørt åker, ellers fra neste vår; stakken beholder fjorårets vare; lagring midt i
static void test_m74_change() {
    PeopleData d = test_people_data();
    const auto vp = mild_valley();
    SettlementParams p = no_needs_params();
    p.start_goods = {200, 0, 0};
    Settlement s(vp, d, soil_types(), 21, p);
    CHECK(s.start(80, 80));
    const int f = place_done(s, "aker", 90, 90, 4, 4);
    CHECK(f >= 0);
    if (f < 0) return;
    auto b = [&]() -> const Building& { return s.buildings()[f]; };
    s.command_set_workers(f, 4);
    auto until = [&](auto done, int days) {
        for (int k = 0; k < days * 66 && !done(); ++k) s.step();
        return done();
    };
    CHECK(until([&] { return std::count(b().field.begin(), b().field.end(), FieldTile::Sown) == 16; }, 200));
    s.command_set_crop(f, kCropPotato);
    s.step();
    CHECK(b().crop_plan == kCropPotato && b().crop == kCropGrain && s.crop_type_of(b()).crop_good() == Good::Grain);
    CHECK(until([&] { return b().harvested == 16; }, 250));
    CHECK(s.produced(Good::Grain) > 0 && s.produced(Good::Potato) == 0 && s.books_ok());
    std::string err;
    const auto bytes = s.save();
    auto l = Settlement::load(vp, d, soil_types(), p, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s.state_hash());
    CHECK(until([&] { return s.produced(Good::Potato) > 0; }, 500));
    CHECK(b().crop == kCropPotato && b().crop_last == kCropGrain && std::abs(b().soil - 0.92f) < 0.001f && s.books_ok());
    if (l) {
        while (l->tick() < s.tick()) l->step();
        CHECK(l->state_hash() == s.state_hash());
    }
    s.command_set_crop(f, kCropFallow);
    CHECK(until([&] { return b().crop == kCropFallow; }, 400));
    const int64_t before = s.produced(Good::Potato) + s.produced(Good::Grain);
    CHECK(!s.sow_allowed(b()));
    s.command_set_crop(f, kCropGrain);   // urørt i år: gjelder straks
    s.step();
    CHECK(b().crop == kCropGrain && s.produced(Good::Potato) + s.produced(Good::Grain) == before);
    s.command_set_crop(f, 77);
    s.step();
    CHECK(b().crop_plan == kCropGrain);
}

// Rotate: en annen vekst enn i fjor, høyst halvparten av samme, brakk når jorda er sliten og det er mat
static void test_m74_rotate() {
    PeopleData d = test_people_data();
    for (int round = 0; round < 2; ++round) {   // 0 lite mat, 1 mye mat
        SettlementParams p = no_needs_params();
        p.hunger_days = 30.f;
        p.start_goods = {200, 200, round ? 30000 : 300};
        Settlement s(mild_valley(), d, soil_types(), 21, p);
        CHECK(s.start(80, 80));
        int f[4];
        for (int k = 0; k < 4; ++k) {
            f[k] = place_done(s, "aker", 95 + 10 * k, 100, 4, 4);
            CHECK(f[k] >= 0);
            if (f[k] < 0) return;
            s.command_set_crop(f[k], kCropRotate);
        }
        if (round) {
            const int store = s.nearest_store(80, 80, Good::Grain, 1, false);
            if (store >= 0) s.debug_add(store, Good::Grain, 20000);
        }
        s.step();
        for (int k = 0; k < 4; ++k) {
            s.debug_soil_year(f[k], kCropGrain, 16, 0);
            s.debug_set_soil(f[k], k == 0 ? 0.5f : 0.9f);
        }
        s.debug_set_tick(kTicksPerYear + 60 * kTicksPerYear / 365);
        for (int k = 0; k < 200; ++k) s.step();
        int grain = 0, potato = 0, rest = 0;
        for (int k = 0; k < 4; ++k) {
            const uint8_t c = s.buildings()[f[k]].crop;
            grain += c == kCropGrain; potato += c == kCropPotato; rest += c == kCropFallow;
        }
        CHECK(potato == 2);
        CHECK(round ? rest == 1 && s.buildings()[f[0]].crop == kCropFallow && grain == 1 : rest == 0 && grain == 2);
    }
}

// Påbygg blander jorda etter areal
static void test_m74_extend() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, soil_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    const int f = place_done(s, "aker", 100, 100, 8, 4);
    CHECK(f >= 0);
    if (f < 0) return;
    s.debug_set_soil(f, 0.4f);
    s.command_place(s.type_index("aker"), 100, 104, 8, 4);
    for (int k = 0; k < 5; ++k) s.step();
    for (const Building& o : s.buildings())
        if (o.extends == f && o.state != BuildingState::Removed && o.id != f) s.debug_finish_building(o.id);
    CHECK(s.buildings()[f].area() == 64 && std::abs(s.buildings()[f].soil - 0.7f) < 0.001f);
}

// ---- M75: vennskap og uvennskap ------------------------------------------------------------
static bool bonds_mutual(const Settlement& s) {
    for (const Person& p : s.people()) {
        if (p.dead) continue;
        if (static_cast<int>(p.bonds.size()) > kBondMax) return false;
        for (const Bond& b : p.bonds)
            if (b.other == p.id || s.people()[b.other].dead || b.value == 0 || s.bond(b.other, p.id) != b.value) return false;
    }
    return true;
}
static int life_count(const Settlement& s, int id, LifeKind k) {
    int n = 0;
    for (const LifeEvent& e : s.life_log(id).events) n += e.kind == k;
    return n;
}

static void test_m75_rules() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    s.take_events();
    for (int i = 1; i <= 6; ++i) s.debug_bond(0, i, 10 + i, kBondFire);
    CHECK(s.people()[0].bonds.size() == 6 && s.bond(3, 0) == 13);
    s.debug_bond(0, 7, 5, kBondFuneral);   // svakere enn alle: får ikke plass
    CHECK(s.bond(0, 7) == 0 && s.people()[7].bonds.empty());
    s.debug_bond(0, 7, -30, kBondQuarrel);   // sterkere: den svakeste glemmes av begge
    CHECK(s.bond(0, 7) == -30 && s.bond(0, 1) == 0 && s.people()[1].bonds.empty() && s.people()[0].bonds.size() == 6);
    s.debug_bond(0, 6, 40, kBondFire);
    s.debug_bond(0, 6, -20, kBondCase);
    s.debug_bond(0, 6, 20, kBondFire);   // venn igjen: ikke fortalt to ganger
    CHECK(s.bond(6, 0) == 56 && life_count(s, 0, LifeKind::Friend) == 1 && life_count(s, 6, LifeKind::Friend) == 1);
    s.debug_bond(0, 7, -20, kBondSpread);
    int quarrels = 0;
    for (const Event& e : s.take_events()) quarrels += e.kind == EventKind::Quarrel && e.a == 0 && e.b == 7;
    CHECK(quarrels == 1 && life_count(s, 7, LifeKind::Foe) == 1);
    CHECK(!s.debug_reconcile(0, 6) && s.debug_reconcile(0, 7) && s.bond(7, 0) == 0);
    s.debug_bond(2, 0, 500, kBondFire);
    CHECK(s.bond(0, 2) == 100 && bonds_mutual(s));
    s.kill(2, DeathCause::OldAge);   // glemt av de andre, men den døde beholder sine til gravferden
    CHECK(s.bond(0, 2) == 0 && s.bond(2, 0) == 100 && bonds_mutual(s));
}

// Søsken uten egen gard får nag til arvingen
static void test_m75_heir() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    for (int i : {1, 2}) { s.debug_person(i).mother = 0; }
    s.debug_bonds_heir(1);
    CHECK(s.bond(1, 2) == -25 && s.bond(1, 3) == 0);
}

// Av to like gode menn velges vennen, og aldri uvennen
static void test_m75_marriage() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    p.pair_per_year = 1000.f;
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    std::vector<int> men;
    int woman = -1;
    for (const Person& q : s.people()) {
        Person& w = s.debug_person(q.id);
        w.partner = -1; w.children.clear(); w.mother = w.father = -1;
        if (q.sex == Sex::Female && woman < 0) { woman = q.id; w.birth_tick = -25 * kTicksPerLifeYear; }
        else if (q.sex == Sex::Male && men.size() < 3) { w.birth_tick = -(25 + static_cast<int64_t>(men.size())) * kTicksPerLifeYear; men.push_back(q.id); }
        else w.birth_tick = -5 * kTicksPerLifeYear;
    }
    CHECK(woman >= 0 && men.size() == 3);
    if (men.size() != 3) return;
    s.debug_bond(woman, men[0], -60, kBondQuarrel);   // nærmest i alder, men uvenn
    s.debug_bond(woman, men[2], 10, kBondWork);
    for (int i = 0; i < 200 && s.people()[woman].partner < 0; ++i) s.step();
    CHECK(s.people()[woman].partner == men[2]);
}

// Arbeidskamerater blir venner på litt over et år, og det kjennes i humøret; lagring midt i
static void test_m75_growth() {
    PeopleData d = test_people_data();
    const auto vp = mild_valley();
    Settlement s(vp, d, default_building_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    const int f = place_done(s, "aker", 90, 90, 8, 8);
    s.command_set_workers(f, 6);
    for (int i = 0; i < 200; ++i) s.step();
    const std::vector<int> team = s.buildings()[f].workers;
    CHECK(team.size() >= 3);
    int friends = 0;
    for (int k = 1; k <= 45; ++k) s.debug_bond_step(k);
    CHECK(bonds_mutual(s));
    for (size_t i = 0; i < team.size(); ++i)
        for (size_t j = i + 1; j < team.size(); ++j) friends += s.bond(team[i], team[j]) >= 40;
    CHECK(friends > 0);
    int glad = 0;
    for (int id : team) for (const MoodPart& m : s.mood_parts(id)) glad += m.reason == MoodReason::Friends;
    CHECK(glad > 0);
    std::vector<uint8_t> bytes = s.save();
    std::string err;
    auto t = Settlement::load(vp, d, default_building_types(), no_needs_params(), bytes.data(), bytes.size(), &err);
    CHECK(t != nullptr);
    if (!t) { std::printf("%s\n", err.c_str()); return; }
    CHECK(t->state_hash() == s.state_hash());
    for (int i = 0; i < 3000; ++i) { s.step(); t->step(); }
    CHECK(t->state_hash() == s.state_hash() && bonds_mutual(s));
    for (int k = 1; k <= 18 * 120; ++k) s.debug_bond_step(3 * k + 1);   // ingen deler hus her: bare arbeid og glemsel
    CHECK(bonds_mutual(s));
}

// Båndene følger med når begge flytter, og bare da
static void test_m75_move() {
    PeopleData d = test_people_data();
    const auto vp = share(make_test_valley(160, 160));
    Settlement a(vp, d, default_building_types(), 5, kin_params(30)), b(vp, d, default_building_types(), 6, kin_params(20));
    CHECK(a.start(80, 80) && b.start(60, 60));
    a.set_place(1000);
    b.set_place(2000);
    const std::vector<int> ids = kin_family(a, 3);
    CHECK(ids.size() >= 2);
    if (ids.size() < 2) return;
    int stays = 0;
    while (std::find(ids.begin(), ids.end(), stays) != ids.end()) ++stays;
    a.debug_bond(ids[0], ids[1], 50, kBondFire);
    a.debug_bond(ids[0], stays, 60, kBondFire);
    const uint64_t u0 = a.kin_id(ids[0]), u1 = a.kin_id(ids[1]);
    const std::vector<int> in = b.take_in(a.take_out(ids, 2000), -1);
    CHECK(a.people()[stays].bonds.empty() && bonds_mutual(a) && bonds_mutual(b));
    int n0 = -1, n1 = -1;
    for (int i : in) { if (b.kin_id(i) == u0) n0 = i; if (b.kin_id(i) == u1) n1 = i; }
    CHECK(n0 >= 0 && n1 >= 0);
    if (n0 < 0 || n1 < 0) return;
    CHECK(b.bond(n0, n1) == 50 && b.people()[n0].bonds.size() == 1);
    CHECK(life_count(b, n0, LifeKind::Friend) == 1);   // vennen som ble igjen, er borte fra historien også
}

// Alle grunnene som vises, flytter humøret (feil siden M40: bare de fra M15 og M23 gjaldt)
static void test_m75_mood_applies() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    s.debug_bond(0, 1, 90, kBondFire);
    s.command_set_policy(static_cast<int>(Policy::Dugnad));
    for (int i = 0; i < 66 * 12; ++i) s.step();
    CHECK(s.bond(0, 1) >= 40);
    for (int id = 0; id < 4; ++id) {
        const int now = static_cast<int>(std::lround(s.needs()[id].mood * 100));
        if (std::abs(now - s.mood_target(id)) > 1) std::printf("humør %d, mål %d\n", now, s.mood_target(id));
        CHECK(std::abs(now - s.mood_target(id)) <= 1);
    }
}

// ---- M76: saker på tinget ------------------------------------------------------------------
static std::vector<BuildingType> case_types() {   // standardtypene, skolestue og tingstue
    std::vector<BuildingType> t = default_building_types();
    for (int k = 0; k < 2; ++k) {
        BuildingType n{k ? "tingstue" : "skolestue", k ? "Hall" : "School", 2, 2, 4, 100, 0, false, 0, 0, 0};
        (k ? n.thing_hall : n.school) = true;
        t.push_back(n);
    }
    return t;
}
static int case_events(Settlement& s, EventKind k, int a, int b = -99) {
    int n = 0;
    for (const Event& e : s.take_events()) n += e.kind == k && e.a == a && (b == -99 || e.b == b);
    return n;
}
static void to_day(Settlement& s, int day) {   // hopper til døgnet før, så ny dag kommer på vanlig vis
    s.debug_set_tick(s.tick() / kTicksPerYear * kTicksPerYear + (static_cast<int64_t>(day) * kTicksPerYear) / 365 - 1);
    for (int k = 0; k < 200 && s.day_of_year() != day; ++k) s.step();
    for (int k = 0; k < 70; ++k) s.step();   // døgnskiftet kommer noen tick etter at datoen skifter
}
static bool case_can(const Settlement& s, int kind) { int a, b; return s.case_possible(kind, a, b); }

// Et hus med foreldre og to voksne barn. Gir husstanden
static int case_family(Settlement& s, int& house) {
    house = place_done(s, "tommerhus", 95, 95);
    if (house < 0) return -1;
    const int h = s.buildings()[house].household;
    if (h < 0) return -1;
    const std::vector<int> m = s.households()[h].members;
    if (m.size() < 2) return -1;
    std::vector<int> kids;
    for (const Person& p : s.people()) if (p.household != h && p.partner < 0 && kids.size() < 2) kids.push_back(p.id);
    if (kids.size() < 2) return -1;
    for (int id : m) s.debug_set_age(id, 45);
    int age = 24;
    for (int k : kids) {
        s.debug_move(k, h);
        s.debug_set_age(k, age);
        age -= 3;
        Person& p = s.debug_person(k);
        p.mother = m[0];
        p.father = -1;
        s.debug_person(m[0]).children.push_back(k);
    }
    for (int id : m) if (id != m[0] && s.people()[id].partner != m[0]) s.debug_set_age(id, 5);
    return h;
}

// Én sak i året dag 160, aldri i PC-styrte bygder, og uten valg avgjør flertallet dag 170
static void test_m76_year() {
    PeopleData d = test_people_data();
    for (int round = 0; round < 3; ++round) {   // 0 spilleren, 1 PC-bygd, 2 saker av
        SettlementParams p = no_needs_params();
        p.cases = round != 2;
        Settlement s(mild_valley(), d, case_types(), 21, p);
        CHECK(s.start(80, 80));
        if (round == 1) s.set_steward(kStewardVillage);
        CHECK(place_done(s, "skolestue", 90, 70) >= 0);
        s.debug_set_age(0, 12);
        CHECK(case_can(s, kCaseSchool));
        to_day(s, 157);
        s.take_events();
        CHECK(s.case_kind() == kCaseNone);
        to_day(s, 160);
        if (round != 0) { CHECK(s.case_kind() == kCaseNone); continue; }
        CHECK(s.case_kind() != kCaseNone);
        const int kind = s.case_kind();
        CHECK(case_events(s, EventKind::CaseRaised, kind) == 1);
        const auto [a, b] = s.case_votes();
        int homes = 0;
        for (const Household& h : s.households()) homes += s.living_members(h.id) > 0;
        CHECK(a + b == homes);
        std::string err;
        const auto bytes = s.save();
        auto l = Settlement::load(mild_valley(), d, case_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s.state_hash() && l->case_kind() == kind);
        to_day(s, 170);
        CHECK(s.case_kind() == kCaseNone && s.case_effect(kind) == (a > b ? kCaseA : kCaseB));
        CHECK(case_events(s, EventKind::CaseDecided, kind) == 1);
    }
}

// Ingen sak uten vilkårene
static void test_m76_conditions() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, case_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    for (int k = 1; k < kCaseKinds; ++k) {
        if (k == kCaseForest) continue;
        if (case_can(s, k)) std::printf("sak %d kan reises uten vilkår\n", k);
        CHECK(!case_can(s, k));
    }
    // Fattigfolk: alle er husløse, men ingen bønder; så ett hus
    CHECK(place_done(s, "tommerhus", 95, 95) >= 0);
    CHECK(case_can(s, kCasePoor));
    // Beite: kyr og slåtteng uten høy
    s.debug_set_loose_cows(4);
    CHECK(!case_can(s, kCaseGrazing));
    CHECK(place_done(s, "slatteng", 110, 80, 8, 8) >= 0);
    CHECK(case_can(s, kCaseGrazing));
    const int store = s.nearest_store(80, 80, Good::Hay, 1, false);
    if (store >= 0) s.debug_add(store, Good::Hay, 5000);
    CHECK(!case_can(s, kCaseGrazing));
    // Skog: få trær i testdalen
    CHECK(!case_can(s, kCaseForest));
    CHECK(place_done(s, "tommerhogst", 60, 110) >= 0);
    CHECK(case_can(s, kCaseForest));
}

static void test_m76_inheritance() {
    PeopleData d = test_people_data();
    for (int choice : {kCaseA, kCaseB}) {
        SettlementParams p = no_needs_params();
        Settlement s(mild_valley(), d, case_types(), 21, p);
        CHECK(s.start(80, 80));
        int house = -1;
        const int h = case_family(s, house);
        CHECK(h >= 0);
        if (h < 0) return;
        const int store = s.nearest_store(80, 80, Good::Timber, 1, false);
        CHECK(!case_can(s, kCaseInheritance));   // uten tømmer er det ikke noe valg
        s.debug_add(store, Good::Timber, 60);
        int a = -1, b = -1;
        CHECK(s.case_possible(kCaseInheritance, a, b) && a == h && s.life_age(b) == 24);
        int young = -1;
        for (int m : s.households()[h].members) if (s.life_age(m) == 21) young = m;
        CHECK(young >= 0);
        if (young < 0) return;
        s.debug_raise_case(kCaseInheritance, a, b);
        s.command_decide_case(choice);
        s.step();
        CHECK(s.case_choice() == choice);
        const size_t before = s.buildings().size();
        s.debug_decide_case();
        CHECK(s.books_ok());
        if (choice == kCaseA) {
            CHECK(s.buildings()[house].household == s.people()[b].household && s.people()[b].household != h);
            CHECK(s.bond(b, young) == -25);
            for (int m : s.households()[h].members) CHECK(!s.people()[m].kaar);   // 45 år: ikke kårfolk ennå
        } else {
            CHECK(s.buildings().size() == before + 1);
            const Building& n = s.buildings().back();
            CHECK(n.state == BuildingState::Site && n.timber_delivered == 20);
            CHECK(!case_can(s, kCaseInheritance));   // huset er ikke ferdig
            const auto bytes = s.save();
            std::string err;
            auto l = Settlement::load(mild_valley(), d, case_types(), p, bytes.data(), bytes.size(), &err);
            CHECK(l && l->state_hash() == s.state_hash());
            s.debug_finish_building(n.id);
            CHECK(s.buildings().back().household == s.people()[young].household && s.people()[young].household != h);
            CHECK(s.bond(b, young) == 0 && s.people()[b].household == h);
        }
        for (int k = 0; k < 400; ++k) s.step();
        CHECK(s.books_ok());
    }
}

// Går spilleren mot flertallet, taper de som ville noe annet humør i 60 dager; med flertallet skjer ingenting
static void test_m76_mood() {
    PeopleData d = test_people_data();
    auto count = [](const Settlement& s, int value) {
        int n = 0;
        for (const Person& p : s.people()) {
            if (p.dead) continue;
            for (const MoodPart& m : s.mood_parts(p.id)) n += m.reason == MoodReason::Case && m.value == value;
        }
        return n;
    };
    for (int against = 0; against < 2; ++against) {
        Settlement s(mild_valley(), d, case_types(), 21, no_needs_params());
        CHECK(s.start(80, 80));
        for (int k = 1; k < 40; ++k)
            if (s.people()[k].household != s.people()[0].household) s.debug_bond(0, k, 20, kBondWork);   // høyst seks blir igjen
        auto known = [&] { int n = 0; for (const Bond& k : s.people()[0].bonds) n += k.value; return n; };
        const int before = known();
        s.debug_raise_case(kCaseGrazing);
        const auto [a, b] = s.case_votes();
        CHECK(a != b);
        const int majority = a > b ? kCaseA : kCaseB;
        s.command_decide_case(against ? kCaseA + kCaseB - majority : majority);
        s.step();
        const int now = known();
        s.debug_decide_case();
        CHECK(now == before && (known() - now) % 5 == 0 && known() <= now);   // de som mente noe annet, −5
        CHECK((count(s, -6) > 0) == (against == 1));
        for (int k = 0; k < 66 * 61 + 10; ++k) s.step();
        CHECK(count(s, -6) == 0);
    }
    // Fattigfolk: bøndene −3 til våren, og husløse får plass over sengene
    Settlement s(mild_valley(), d, case_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    CHECK(place_done(s, "tommerhus", 95, 95) >= 0);
    for (int k = 0; k < 70; ++k) s.step();
    auto lodged = [&] { size_t n = 0; for (const Building& b : s.buildings()) n += b.lodgers.size(); return n; };
    const size_t was = lodged();
    s.debug_set_tick(170 * kTicksPerYear / 365);
    s.debug_raise_case(kCasePoor);
    s.command_decide_case(kCaseA);
    s.step();
    s.debug_decide_case();
    CHECK(lodged() > was && count(s, -3) + count(s, -9) > 0);
    CHECK(s.case_on(kCasePoor, kCaseA));
    s.debug_set_tick(kTicksPerYear + 10);
    CHECK(!s.case_on(kCasePoor, kCaseA));
}

// Virkningene av de andre sakene, og at de slutter når de skal
static void test_m76_effects() {
    PeopleData d = test_people_data();
    auto decide = [](Settlement& s, int kind, int choice) {
        s.debug_raise_case(kind);
        s.command_decide_case(choice);
        s.step();
        s.debug_decide_case();
    };
    // Skolen: barna hjelper til om sommeren, bare med valg B
    for (int choice : {kCaseA, kCaseB}) {
        Settlement s(mild_valley(), d, case_types(), 21, no_needs_params());
        CHECK(s.start(80, 80));
        CHECK(place_done(s, "skolestue", 90, 70) >= 0 && place_done(s, "tommerhus", 95, 80) >= 0);
        const int h = [&] { for (const Building& b : s.buildings()) if (b.household >= 0) return b.household; return -1; }();
        CHECK(h >= 0);
        if (h < 0) return;
        const int kid = s.households()[h].members[0];
        s.debug_set_tick(80 * kTicksPerYear / 365);
        s.debug_set_age(kid, 11);
        decide(s, kCaseSchool, choice);
        CHECK(s.summer_help(kid) == (choice == kCaseB) && !s.can_work(kid));
        const int days = s.people()[kid].school_days;
        for (int k = 0; k < 67; ++k) s.step();
        CHECK(s.people()[kid].school_days >= days + (choice == kCaseA ? 2 : 0) && (choice == kCaseA || s.people()[kid].school_days == days));
        s.debug_set_tick(s.tick() + kTicksPerYear);
        CHECK(!s.case_on(kCaseSchool, choice));
    }
    // Farsott i landet: stengt handel stopper smitten i 60 dager, åpen handel gjør den mer sannsynlig
    int came[2] = {0, 0};
    for (int choice : {kCaseA, kCaseB})
        for (int seed = 1; seed <= 60; ++seed) {
            SettlementParams p = no_needs_params();
            p.sickness = true;
            p.epidemic_min_years = 0;
            p.epidemic_min_people = 1;
            p.epidemic_chance = 0.3f;
            Settlement s(mild_valley(), d, case_types(), seed, p);
            CHECK(s.start(80, 80));
            decide(s, kCaseEpidemic, choice);
            s.maybe_epidemic();
            came[choice - 1] += s.epidemic_active();
            if (choice == kCaseA && seed == 1) {
                s.debug_set_tick(s.tick() + 61 * kTicksPerYear / 365);
                CHECK(!s.case_on(kCaseEpidemic, kCaseA));
            }
        }
    CHECK(came[0] == 0 && came[1] >= 25);   // 60 % mot 30
    // Beiteretten: enga beites ikke
    for (int choice : {kCaseA, kCaseB}) {
        Settlement s(mild_valley(), d, case_types(), 21, no_needs_params());
        CHECK(s.start(80, 80));
        const int f = place_done(s, "slatteng", 100, 80, 8, 8);
        s.debug_set_loose_cows(6);
        s.debug_set_tick(62 * kTicksPerYear / 365);
        decide(s, kCaseGrazing, choice);
        for (int k = 0; k < 66 * 20; ++k) s.step();
        CHECK(f >= 0 && (s.buildings()[f].grazed > 0.1f) == (choice == kCaseB));
    }
}

// Kornlånet bæres ut, og neste høst kommer det tilbake med en tredel ekstra
static void test_m76_loan() {
    PeopleData d = test_people_data();
    const auto vp = mild_valley();
    SettlementParams rich = kin_params(20), poor = kin_params(20);
    rich.hunger_days = poor.hunger_days = 30.f;
    poor.start_goods = {60, 40, 0};
    rich.cases = false;
    rich.help_every_player = 10000;
    Settlement a(vp, d, case_types(), 5, rich), b(vp, d, case_types(), 6, poor);
    CHECK(a.start(80, 80) && b.start(80, 80));
    const int store = a.nearest_store(80, 80, Good::Grain, 1, false);
    if (store >= 0) a.debug_add(store, Good::Grain, 3000);
    std::vector<MingleParty> ps{kin_party(a, 100, true, 110), kin_party(b, 110, false, 100)};
    mingle(ps);
    CHECK(a.neighbours().at(ps[1].place).hungry > 0);
    CHECK(!case_can(a, kCaseGrainLoan));   // de har alt spurt oss
    if (!a.asks().empty()) { a.command_answer_ask(a.asks()[0].id, false); kin_days(ps, 10); }
    int place = -1, n = -1;
    CHECK(a.case_possible(kCaseGrainLoan, place, n) && place == ps[1].place && n >= 5);
    a.debug_raise_case(kCaseGrainLoan, place, n);
    a.command_decide_case(kCaseA);
    a.step();
    a.debug_decide_case();
    CHECK(a.loans().size() == 1);
    if (a.loans().size() != 1) return;
    const int bs = b.nearest_store(80, 80, Good::Grain, 1, false);
    kin_days(ps, 20);
    if (bs >= 0) b.debug_add(bs, Good::Grain, 600);
    kin_days(ps, 80);
    CHECK(a.loans().size() == 1 && a.loans()[0].promised && a.loans()[0].sent == a.loans()[0].amount && b.produced(Good::Grain) >= n);
    const int sent = a.loans()[0].sent;
    if (bs >= 0) b.debug_add(bs, Good::Grain, 2000);
    const std::vector<uint8_t> bytes = a.save();
    std::string err;
    auto l = Settlement::load(vp, d, case_types(), rich, bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == a.state_hash());
    a.take_events();
    int back = 0;
    for (int k = 0; k < 60 && a.loans().size() == 1; ++k) kin_days(ps, 10);
    kin_days(ps, 30);
    for (const Event& e : a.take_events()) if (e.kind == EventKind::HelpCame) back += e.b;
    if (back != (sent * 4 + 2) / 3) std::printf("lån: sendt %d, tilbake %d, lån %zu, folk %d/%d, korn %lld, dag %d\n", sent, back, a.loans().size(), a.alive_count(), b.alive_count(), static_cast<long long>(b.stock_in_stores(Good::Grain)), a.loans().empty() ? 0 : a.loans()[0].due);
    CHECK(a.loans().empty() && back == (sent * 4 + 2) / 3 && a.books_ok() && b.books_ok());
}

// Veien ut: husstandene gjør fem dagsverk hver, så går laget hjem
static void test_m76_road() {
    PeopleData d = test_people_data();
    Valley mild = *mild_valley();
    mild.links = market_valley(false).links;
    const auto vp = share(std::move(mild));
    SettlementParams p = calm_params(12);
    p.start_goods = {60, 40, 3000};
    p.cases = false;
    Settlement s(vp, d, case_types(), 5, p);
    CHECK(s.start(80, 80));
    CHECK(!case_can(s, kCaseRoad));   // ingen handelsbu
    for (int x = 85; x < 160; ++x) s.debug_set_track(x, 95, kTrackRoad);
    CHECK(place_done(s, "handelsbu", 90, 96) >= 0);
    int town = -1, b = -1;
    CHECK(s.case_possible(kCaseRoad, town, b) && town == 4);
    s.debug_raise_case(kCaseRoad, town);
    s.command_decide_case(kCaseA);
    s.step();
    s.debug_decide_case();
    const int owed = s.case_road_days();
    CHECK(owed >= 5 && owed % 5 == 0 && s.wants_road_out() == 4);
    s.command_road_out(4, 2, {{100, 4000, 0}});
    s.step();
    CHECK(s.wants_road_out() == -1);
    float done = 0;
    for (int t = 0; t < 66 * 200 && s.road_out().crew > 0; ++t) { s.step(); done = std::max(done, s.road_out().done); }
    CHECK(s.road_out().crew == 0 && s.case_road_days() == 0 && std::abs(done - owed) < 0.01f && s.books_ok());
}

// To lover med tingstue
static void test_m76_two_laws() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, case_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    auto set = [&](Policy p) { s.command_set_policy(static_cast<int>(p)); s.step(); };
    set(Policy::Dugnad);
    set(Policy::PoorRelief);
    CHECK(s.policy() == Policy::PoorRelief && s.policy2() == Policy::None);
    CHECK(place_done(s, "tingstue", 90, 70) >= 0);
    set(Policy::Dugnad);
    CHECK(s.has_policy(Policy::Dugnad) && s.has_policy(Policy::PoorRelief));
    int law = 0;
    for (const MoodPart& m : s.mood_parts(0)) if (m.reason == MoodReason::Policy) law = m.value;
    CHECK(law == s.policy_mood(s.household_class(s.people()[0].household), Policy::Dugnad) + s.policy_mood(s.household_class(s.people()[0].household), Policy::PoorRelief));
    set(Policy::ChurchDuty);   // den eldste må vike
    CHECK(s.policy() == Policy::Dugnad && s.policy2() == Policy::ChurchDuty);
    const auto bytes = s.save();
    std::string err;
    auto l = Settlement::load(mild_valley(), d, case_types(), no_needs_params(), bytes.data(), bytes.size(), &err);
    CHECK(l && l->state_hash() == s.state_hash() && l->policy2() == Policy::ChurchDuty);
    set(Policy::Dugnad);       // av igjen
    CHECK(s.policy() == Policy::ChurchDuty && s.policy2() == Policy::None);
    set(Policy::None);
    CHECK(s.policy() == Policy::None);
}

static void test_m76() {
    test_m76_year();
    test_m76_conditions();
    test_m76_inheritance();
    test_m76_mood();
    test_m76_effects();
    test_m76_loan();
    test_m76_road();
    test_m76_two_laws();
}

// ---- M77: slektens vei videre ----------------------------------------------------------------
static Founders debug_family(Settlement& from, int family) { return from.send_settlers(from.params().daughter_settlers, 0, family); }

// Slekta bryter opp, kjennes igjen på stedet og uid-en, og kapitlet har egne år, mål og poeng
static void test_m77_chapter() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    Settlement a(mild_valley(), d, default_building_types(), 21, p);
    CHECK(a.start(80, 80));
    a.set_place(1000);
    CHECK(a.family_alive(1000) == a.alive_count() && a.family_alive(-1) == a.alive_count() && a.family_alive(77) == 0);
    a.debug_set_tick(3 * kTicksPerYear + 5);
    CHECK(a.legacy().years == 3 && a.chapter_years() == 3);
    const size_t will = a.pick_settlers(6, 0, 1000).size();
    std::vector<int64_t> uids;
    for (int id : a.pick_settlers(6, 0, 1000)) uids.push_back(a.kin_id(id));
    Founders f = debug_family(a, 1000);
    CHECK(will >= 6 && f.people.size() == will);
    Settlement b(mild_valley(), d, default_building_types(), 22, p);
    b.set_start_founders(f);
    CHECK(b.start(60, 60));
    b.set_place(2000);
    CHECK(b.family_alive(1000) == static_cast<int>(will));
    for (int64_t u : uids) CHECK(std::any_of(b.people().begin(), b.people().end(), [&](const Person& q) { return b.kin_id(q.id) == u; }));
    std::vector<Goal> goals(2);
    goals[0].id = "ti"; goals[0].kind = GoalKind::Winters; goals[0].target = 1;
    goals[1].id = "folk"; goals[1].kind = GoalKind::Alive; goals[1].target = 2;
    b.set_goals(goals);
    b.begin_chapter(1000, EndMode::Line, 1000, "Gamlebygd");
    a.hand_over(2000, "Nybygd");
    CHECK(b.family() == 1000 && b.steward() == kStewardOff && a.steward() == kStewardVillage && a.ending_state() == EndState::None);
    CHECK(b.goals()[0].done < 0 && b.goals()[1].done == 0);
    auto handed = [](const Settlement& s, int place, int side) {
        int n = 0;
        for (const Event& e : s.chronicle()) n += e.kind == EventKind::HandedOver && e.a == place && e.b == side;
        return n;
    };
    CHECK(handed(a, 2000, 0) == 1 && handed(b, 1000, 1) == 1 && a.neighbours().at(2000).name == "Nybygd");
    // Slekta gjennom faren, også når moren er av en annen slekt
    Person& kid = b.debug_person(static_cast<int>(will) - 1);
    kid.line_place = 555;
    kid.mother = -1;
    kid.father = 0;
    CHECK(b.family_line(1000)[will - 1] == 1);
    // Lagring og klokka i begge bygdene
    for (Settlement* s : {&a, &b}) {
        for (int k = 0; k < 700; ++k) s->step();
        const auto bytes = s->save();
        std::string err;
        auto l = Settlement::load(mild_valley(), d, default_building_types(), p, bytes.data(), bytes.size(), &err);
        CHECK(l && l->state_hash() == s->state_hash() && l->family() == s->family() && l->chapter_years() == s->chapter_years());
        CHECK(s->books_ok());
    }
    // Slekta dør ut: slutt på linja, selv om andre lever
    for (const Person& q : std::vector<Person>(b.people()))
        if (!q.dead && b.family_line(1000)[q.id]) b.kill(q.id, DeathCause::Hunger);
    CHECK(b.family_alive(1000) == 0 && b.ending_state() != EndState::None);
}

// Spilleren tar over en bygd slik den er: år og poeng begynner på null, det som var nådd, teller ikke
static void test_m77_take_over() {
    PeopleData d = test_people_data();
    SettlementParams p = no_needs_params();
    Settlement s(mild_valley(), d, default_building_types(), 21, p);
    CHECK(s.start(80, 80));
    s.set_place(2000);
    s.set_steward(kStewardVillage);
    s.debug_set_tick(12 * kTicksPerYear + 3);
    for (int id = 0; id < 5; ++id) s.debug_person(id).line_place = 1000;
    std::vector<Goal> goals(2);
    goals[0].id = "folk"; goals[0].kind = GoalKind::Alive; goals[0].target = 2;
    goals[1].id = "vintre"; goals[1].kind = GoalKind::Winters; goals[1].target = 10;
    s.set_goals(goals);
    s.begin_chapter(1000, EndMode::Years, 1000, "Gamlebygd");
    const Legacy l = s.legacy();
    CHECK(l.years == 0 && l.score == 0 && l.born == 0 && l.goals_done == 0 && l.line_alive >= 5 && l.alive > 0);
    CHECK(s.goals()[0].done >= 0 && s.goals()[1].done < 0 && s.steward() == kStewardOff && s.tick() == 12 * kTicksPerYear + 3);
    CHECK(s.ending_state() == EndState::None && s.family_head(1000) >= 0);
    s.debug_set_tick(62 * kTicksPerYear + 10);
    CHECK(s.ending_state() == EndState::YearsDone && s.legacy().score >= 500);
    // Har bygda alt nådd alle målene, slutter ikke kapitlet samme dag
    goals.resize(1);
    s.set_goals(goals);
    s.begin_chapter(1000, EndMode::Goals, -1, "");
    CHECK(s.ending_state() == EndState::None);
    // Hjemme igjen: slekta er grunnleggernes egen
    s.set_place(1000);
    s.begin_chapter(1000, EndMode::Line, -1, "");
    CHECK(s.family() == -1 && s.family_alive(-1) == s.founder_line_alive());
}

// Ingen av slekta eller for få folk: ingen bryter opp. Blir bare barn igjen, blir alle med
static void test_m77_movers() {
    PeopleData d = test_people_data();
    Settlement s(mild_valley(), d, default_building_types(), 21, no_needs_params());
    CHECK(s.start(80, 80));
    s.set_place(2000);
    CHECK(s.pick_settlers(6, 0, 1000).empty() && s.pick_settlers(10000, 0, 2000).empty());
    const int h = s.people()[0].household;   // én husstand av slekta: den er med, og fylles opp med andre
    for (int m : s.households()[h].members) s.debug_person(m).line_place = 1000;
    const std::vector<int> going = s.pick_settlers(6, 0, 1000);
    CHECK(going.size() >= 6);
    for (int m : s.households()[h].members) CHECK(std::find(going.begin(), going.end(), m) != going.end());
    for (const Person& q : std::vector<Person>(s.people()))
        if (std::find(going.begin(), going.end(), q.id) == going.end()) s.debug_set_age(q.id, 3);
    CHECK(static_cast<int>(s.pick_settlers(6, 0, 1000).size()) == s.alive_count());
}

// v1.14.1: små bygder – nok arbeidsføre i følget, modent korn blir høstet, og ved reddes ut av et hus som brenner
static void test_small_villages() {
    PeopleData d = test_people_data();
    {
        SettlementParams p = no_needs_params();
        p.settler_count = 30;
        Settlement s(mild_valley(), d, default_building_types(), 21, p);
        CHECK(s.start(80, 80));
        const auto workers = [&](const std::vector<int>& ids) { return std::count_if(ids.begin(), ids.end(), [&](int id) { return s.can_work(id); }); };
        // Én voksen i hver husstand: fire husstander må med for å få fire arbeidsføre
        for (const Household& h : s.households())
            for (size_t i = 0; i < h.members.size(); ++i) s.debug_set_age(h.members[i], i == 0 ? 30 : 5);
        const std::vector<int> going = s.pick_settlers(6, 0);
        CHECK(going.size() >= 6 && workers(going) == 4);
    }
    {
        SettlementParams p = calm_params(4);
        p.hunger_days = SettlementParams().hunger_days;   // uten sult er det alltid nok mat, og da dyrker ingen
        Settlement s(mild_valley(), d, default_building_types(), 22, p);
        CHECK(s.start(80, 80));
        for (const Person& q : std::vector<Person>(s.people())) s.debug_set_age(q.id, q.id < 4 ? 30 : 5);   // fire voksne
        const int field = make_done(s, "aker", 100, 80, 0);
        CHECK(field >= 0 && make_done(s, "tommerhogst", 100, 100, 0) >= 0 && make_done(s, "vedskjul", 70, 100, 0) >= 0);
        s.debug_add(0, Good::Timber, 60);
        s.set_steward(kStewardPlayer);
        s.debug_set_tick(tick_of_day(0, 120));
        s.debug_ripen(field);
        int asked = 0;   // første gang styreren bemanner, skal åkeren være med
        while (s.day_of_year() < 130 && asked == 0) {
            s.step();
            for (const Building& b : s.buildings()) asked += b.workers_wanted;
        }
        CHECK(asked > 0 && s.buildings()[field].workers_wanted > 0);
        while (s.day_of_year() < 140) s.step();
        CHECK(s.produced(Good::Grain) > 0);
    }
    {
        SettlementParams p = calm_params(12);
        Settlement s(mild_valley(), d, m47_types(), 5, p);
        CHECK(s.start(80, 80));
        const int ox = s.origin_x(), oy = s.origin_y();
        const int a = make_sized(s, "tommerhus", ox + 14, oy, 3, 3, 0, 0);
        while (s.tick() < 200) s.step();   // de husløse flytter inn ved neste døgn
        const int home = s.buildings()[a].household;
        CHECK(home >= 0);
        std::vector<int> spare;
        for (int k = 0; k < 6; ++k) spare.push_back(make_sized(s, "tommerhus", ox - 30 + 6 * k, oy + 20, 3, 3, 0, 0));
        s.debug_set_firewood(a, 12);
        s.debug_set_fire_reach(0);
        s.debug_ignite(a);
        for (int t = 0; t < 2000 && s.buildings()[a].state != BuildingState::Removed; ++t) s.step();
        const int to = s.house_of(home);
        CHECK(to >= 0 && to != a && s.buildings()[to].firewood > 0 && s.books_ok());
    }
}

// v1.14.1: ved i et annet hus hjelper ikke den som bor i et tomt
static void test_firewood_days() {
    PeopleData d = test_people_data();
    SettlementParams p = calm_params(12);
    auto v = make_test_valley(160, 160);   // kald vinter: uten kulde brenner ingen ved
    v.t_winter = GridF(160, 160, -10.f);
    Settlement s(share(std::move(v)), d, m47_types(), 5, p);
    CHECK(s.start(80, 80));
    CHECK(s.overview().firewood_days < 0);
    std::vector<int> homes;
    for (int k = 0; k < 4; ++k) homes.push_back(make_sized(s, "tommerhus", s.origin_x() - 14 + 6 * k, s.origin_y() + 16, 3, 3, 0, 0));
    while (s.tick() < 200) s.step();
    int lived_in = 0, full = -1;
    for (int h : homes) if (s.buildings()[h].household >= 0) { ++lived_in; full = h; }
    CHECK(lived_in >= 2);
    s.debug_set_firewood(full, 12);
    const float none = s.overview().firewood_days;
    s.debug_add(0, Good::Firewood, 10);
    const float some = s.overview().firewood_days;
    CHECK(none == 0.f && some > 0.f && some < 22.f / (s.firewood_per_day(true) / lived_in));
}

static void test_m77() {
    test_firewood_days();
    test_small_villages();
    test_m77_chapter();
    test_m77_take_over();
    test_m77_movers();
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "reports") {   // bare rapportene fra spilleren (v1.14.2)
        test_player_reports();
        test_extensions();
        std::printf("%d feil\n", failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "family") {   // bare M77
        test_m77();
        std::printf("%d feil\n", failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "cases") {   // bare M76
        test_m76();
        std::printf("%d feil\n", failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "bonds") {   // bare M75
        test_m75_rules();
        test_m75_heir();
        test_m75_marriage();
        test_m75_growth();
        test_m75_move();
        test_m75_mood_applies();
        std::printf("%d feil\n", failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "soil") {   // bare M74
        test_m74_numbers();
        test_m74_change();
        test_m74_rotate();
        test_m74_extend();
        std::printf("%d feil\n", failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "kin") {   // bare M72
        test_m72_take_out_in();
        test_m72_cannot_move();
        test_m72_marriage();
        test_m72_help();
        test_m72_help_refused();
        test_m72_help_vehicle();
        test_m72_mingle_order();
        test_m72_player_keeps();
        std::printf("%d feil\n", failures);
        return failures ? 1 : 0;
    }
    test_m75_rules();
    test_m75_heir();
    test_m75_marriage();
    test_m75_growth();
    test_m75_move();
    test_m75_mood_applies();
    test_m74_numbers();
    test_m74_change();
    test_m74_rotate();
    test_m74_extend();
    test_valley_unchanged();
    test_objects();
    test_cost();
    test_astar();
    test_people();
    test_unique_names();
    test_settlement_basic();
    test_settlement_origin();
    test_settlement_determinism();
    test_settlement_unreachable_goal();
    test_settlement_little_land();
    test_calendar();
    test_settlement_performance();
    test_work_performance();
    test_crowd_performance();
    test_placement();
    test_timber_accounting_start();
    test_woodcutting();
    test_construction();
    test_empty_store();
    test_full_store();
    test_blocked_path();
    test_unreachable_site();
    test_store_finished_by_woodcutter();
    test_logs_moved_out_of_building();
    test_displaced_stays_in_region();
    test_seasons();
    test_goods_store();
    test_eating();
    test_eat_path_fails();
    test_starvation();
    test_freezing();
    test_death_mid_job();
    test_field_cycle();
    test_field_frost();
    test_field_placement();
    test_assign_busy_labourers();
    test_field_workers_idle_in_winter();
    test_firewood();
    test_firewood_from_ground();
    test_heating();
    test_vacant_house();
    test_hash_m5();
    test_m5_determinism();
    test_m5_performance();
    test_year_balance();
    test_stack_haul_reserves_store();
    test_field_unreachable();
    test_life_years();
    test_traits_from_genes();
    test_gene_system();
    test_life_log();
    test_prospecting();
    test_boats();
    test_more_animals();
    test_hides_to_clothes();
    test_new_hazard_maps();
    test_new_hazards();
    test_expedition();
    test_daughter_kin();
    test_ship_food();
    test_goods_lists();
    test_stubborn();
    test_daughter();
    test_drover();
    test_daughter_load();
    test_trade();
    test_politics();
    test_home();
    test_stale_valley();
    test_dugnad_speed();
    test_inherit_genome();
    test_birth();
    test_no_birth_without_bed();
    test_beds_free();
    test_mother_dies_pregnant();
    test_father_dead_birth();
    test_single_name_list();
    test_marriage();
    test_marriage_vacant_house();
    test_no_close_kin();
    test_kin_rules();
    test_children_follow_mother();
    test_old_age();
    test_short_lived();
    test_frugal_hunger();
    test_stunted();
    test_old_lose_work();
    test_strong_fells_faster();
    test_m6_determinism();
    test_m6_growth_performance();
    test_aged_out_delivers();
    test_widower_children_follow();
    test_many_founders();
    test_save_roundtrip();
    test_save_continue();
    test_save_bad_input();
    test_save_mid_search();
    test_demolish_site();
    test_demolish_house();
    test_demolish_blocked();
    test_demolish_busy();
    test_demolish_winter_house();
    test_overview();
    test_balance_two_winters();
    test_overview_late_autumn();
    test_stone_good_and_types();
    test_goods_m9();
    test_meadow_ripens_once();
    test_meadow_hay();
    test_barn_takes_loose_cows();
    test_loose_cows_starve();
    test_barn_feeds_in_winter();
    test_barn_no_food_outside_winter();
    test_barn_makes_cheese();
    test_barn_fetches_hay_first();
    test_barn_fetch_from_meadow();
    test_barn_calves();
    test_barn_demolish();
    test_cheese_stack_drains();
    test_eat_cheese();
    test_eat_grain_on_tie();
    test_overview_m9();
    test_meadow_feeds();
    test_store_accepts();
    test_restock_granary();
    test_build_with_stone();
    test_build_waits_for_stone();
    test_demolish_stone_site();
    test_demolish_stabbur();
    test_quarry_place();
    test_quarry_produces();
    test_quarry_rate();
    test_quarry_full_stack();
    test_quarry_workers_haul();
    test_quarry_store_demolished();
    test_quarry_stack_drains();
    test_overview_stone_usable();
    test_quarry_clears_boulders();
    test_spoil_store();
    test_spoil_storehouses();
    test_spoil_skips_reserved();
    test_spoil_resets_year();
    test_save_quarry_roundtrip();
    test_save_barn_roundtrip();
    test_weather_share();
    test_snow_cover();
    test_snow_depth();
    test_weather_persist();
    test_weather_forecast();
    test_weather_independent();
    test_weather_streaks();
    test_rack_type();
    test_hang_grass();
    test_grass_never_stored();
    test_rack_mix();
    test_drying();
    test_hay_in();
    test_reserved_hay_safe();
    test_rot();
    test_winter_loses_grass();
    test_hay_season_42();
    test_save_weather_roundtrip();
    test_overview_m10();
    test_hay_season_wet();
    test_size_rules();
    test_size_scaling();
    test_default_size_unchanged();
    test_turned_rack_hang();
    test_house_burn_scales();
    test_workers_clamped();
    test_foundation_cost();
    test_build_options_cost();
    test_tile_masks();
    test_extensions();
    test_player_reports();
    test_joined_farm();
    test_m45_options_basic();
    test_m45_field_options();
    test_m46_goals();
    test_m47_fire();
    test_m48_stockfish();
    test_m49_charcoal_tar();
    test_m50_book();
    test_m51_sickness();
    test_m51_balance();
    test_m52_predators();
    test_m53_skills();
    test_m54_odel();
    test_m55_holidays();
    test_m56_floating();
    test_m57_winter_road();
    test_m58_looks();
    test_m58_marks();
    test_refit();
    test_m45_more();
    test_manure_from_barn();
    test_manure_on_field();
    test_save_m25_roundtrip();
    test_foundation_waits_for_stone();
    test_foundation_ignored();
    test_demolish_refund_scaled();
    test_decay_rates();
    test_decay_warning();
    test_repair();
    test_repair_interrupted();
    test_collapse();
    test_collapse_with_jobs();
    test_demolish_refund_condition();
    test_save_m11_roundtrip();
    test_overview_m11();
    test_seter_type();
    test_seter_placement();
    test_mood_target();
    test_mood_moves();
    test_grief();
    test_mood_work_speed();
    test_fish_good();
    test_eat_fish();
    test_eat_fish_order();
    test_fishery_type();
    test_fishery_placement();
    test_fishing();
    test_fish_winter();
    test_fishery_collapse();
    test_mill_type();   // M26
    test_mill_placement();
    test_milling();
    test_mill_power_and_winter();
    test_eat_flour();
    test_miller_eats();
    test_mill_save();
    test_sawmill_type();
    test_sawing();
    test_plank_option();
    test_plank_site();
    test_ore_types();
    test_ore_placement();
    test_ore_and_iron();
    test_tools_speed();
    test_tools_wear();
    test_hunt_type();
    test_hunt_placement();
    test_hunting();
    test_eat_meat();
    test_flax_types();
    test_flax_harvest();
    test_weaving();
    test_clothes_warmth();
    test_clothes_wear();
    test_sheep_types();
    test_sheep_fold();
    test_sheep_winter();
    test_weave_wool();
    test_bridge_type();
    test_bridge_placement();
    test_bridge_site_keeps_water();
    test_bridge_joins_regions();
    test_bridge_walk();
    test_bridge_demolish_rescues();
    test_bridge_collapse();
    test_bridge_keeps_home_region();
    test_bridge_deck_timber();
    test_save_m13_roundtrip();
    test_save_m14_roundtrip();
    test_save_m15_roundtrip();
    test_buforing();
    test_seter_midsummer();
    test_cows_home();
    test_seter_milk();
    test_seter_not_barn();
    test_seter_collapse();
    test_grazing_cuts_hay();
    test_grazing_reset();
    test_grazing_no_meadow();
    test_save_m12_roundtrip();
    test_emigration();
    test_unhappy_reset();
    test_immigration();
    test_immigration_blocked();
    test_save_m16_roundtrip();
    test_hazard_maps();
    test_flood();
    test_flood_field();
    test_avalanche();
    test_hazard_days();
    test_save_m17_roundtrip();
    test_year_kinds();
    test_bad_year_field();
    test_year_yield();
    test_save_m18_roundtrip();
    test_guard_types();
    test_site_wait();
    test_explore_start();
    test_explore_job();
    test_packed_food();
    test_cold_trip();
    test_far_corpse();
    test_missing();
    test_forest_regrowth();
    test_history();
    test_ending();
    test_disaster();
    test_burial();
    test_corpse_rot();
    test_work_priority();
    test_hay_urgent_first();
    test_lodgers();
    test_buy_cow();
    test_buy_cow_needs_grain();
    test_flood_guard();
    test_avalanche_guard();
    test_m60_tracks();
    test_m61_roads();
    test_m62_market();
    test_cargo();
    test_far_road();
    test_road_out();
    test_dropped_load();
    test_heavy_freight();
    test_heavy_home();
    test_m62_towns();
    test_m65_smithy();
    test_m65_fetch();
    test_m63_village_trade();
    test_m63_steward();
    test_quay();
    test_orders_and_ranks();
    test_m72_take_out_in();
    test_m72_cannot_move();
    test_m72_marriage();
    test_m72_help();
    test_m72_help_refused();
    test_m72_help_vehicle();
    test_m72_mingle_order();
    test_m72_player_keeps();
    test_m76();
    test_m77();
    if (failures) { std::printf("%d feil\n", failures); return 1; }
    std::printf("Alle M3-tester OK\n");
    return 0;
}
