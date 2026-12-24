// M62: tettsteder, landeveier og dampskipsleder på kontinentet. Legges ut etter alle de andre trinnene med en egen
// generator, så terreng, ressurser og startsteder er de samme som før for hver seed.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>

#include "sots/goods.hpp"
#include "sots/hydrology.hpp"
#include "sots/rng.hpp"
#include "sots/world.hpp"
#include "world_internal.hpp"

namespace sots {

namespace {

constexpr uint64_t kTownSeq = 0x5eed70aa5ULL, kVillageSeq = 0x5eed63b16ULL;
constexpr float kInf = std::numeric_limits<float>::infinity();
constexpr int kDx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, kDy[8] = {0, 0, 1, -1, 1, -1, 1, -1};

uint32_t bit(Good g) { return 1u << gi(g); }

struct Reach { std::vector<float> dist; std::vector<int> parent; };

// Billigste vei fra kildene til alle ruter innen limit (stopper ved goal). Uavgjort brytes på ruteindeksen.
Reach spread(const GridF& cost, const std::vector<int>& from, float limit, int goal = -1) {
    Reach r{std::vector<float>(cost.size(), kInf), std::vector<int>(cost.size(), -1)};
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
    for (int s : from) { r.dist[s] = 0; q.push({0.f, s}); }
    while (!q.empty()) {
        const auto [d, i] = q.top();
        q.pop();
        if (d > r.dist[i]) continue;
        if (i == goal || d > limit) break;
        const int x = i % cost.w, y = i / cost.w;
        for (int k = 0; k < 8; ++k) {
            const int nx = x + kDx[k], ny = y + kDy[k];
            if (!cost.inside(nx, ny)) continue;
            const int j = ny * cost.w + nx;
            if (std::isinf(cost[j])) continue;
            const float here = std::isinf(cost[i]) ? cost[j] : cost[i];
            const float nd = d + (k < 4 ? 1.f : 1.41421356f) * 0.5f * (here + cost[j]);
            if (nd >= r.dist[j]) continue;
            r.dist[j] = nd;
            r.parent[j] = i;
            q.push({nd, j});
        }
    }
    return r;
}

std::vector<int> trace(const Reach& r, int goal) {
    std::vector<int> p;
    for (int i = goal; i >= 0; i = r.parent[i]) p.push_back(i);
    std::reverse(p.begin(), p.end());
    return p;
}

// Km flat vei gjennom ruta uten vei
float terrain_cost(const World& w, size_t i) {
    if (w.lakes[i]) return 5.f;
    return 1.f + 10.f * std::max(0.f, w.slope[i] - 0.08f) + (w.bog[i] ? 0.6f : 0.f) + (w.river[i] ? 0.4f : 0.f) +
           (w.elev_m[i] > 800.f ? 2.f : 0.f);
}

// Km flat vei per rute; en landevei gjør turen nesten tre ganger så lett
GridF land_cost(const World& w) {
    GridF c(w.w, w.h, kInf);
    for (size_t i = 0; i < c.size(); ++i) {
        if (!w.land[i] || !w.playable[i]) continue;
        float v = terrain_cost(w, i);
        if (w.road.size() && w.road[i]) v *= 0.35f;
        c[i] = v;
    }
    return c;
}

GridF sea_cost(const World& w) {
    GridF c(w.w, w.h, kInf);
    for (int y = 0; y < w.h; ++y)
        for (int x = 0; x < w.w; ++x) {
            const size_t i = static_cast<size_t>(y) * w.w + x;
            if (!w.ocean[i] || !w.playable[i]) continue;
            bool shore = false;   // leden holder seg litt unna land når den kan
            for (int k = 0; k < 8; ++k) shore = shore || (w.land.inside(x + kDx[k], y + kDy[k]) && w.land(x + kDx[k], y + kDy[k]));
            c[i] = shore ? 1.5f : 1.f;
        }
    return c;
}

int harbour_cell(const World& w, const GridF& sea, int x, int y) {   // havruta ved byen
    for (int k = 0; k < 8; ++k) {
        const int nx = x + kDx[k], ny = y + kDy[k];
        if (sea.inside(nx, ny) && !std::isinf(sea(nx, ny))) return ny * w.w + nx;
    }
    return -1;
}

int find_root(std::vector<int>& up, int i) {
    while (up[i] != i) i = up[i] = up[up[i]];
    return i;
}

std::string town_name(Pcg32& rng, bool port, uint8_t region, const std::vector<Town>& used) {
    static const std::vector<std::string> first[3] = {
        {"Hav", "Sand", "Vik", "Berg", "Eid", "Lone", "Stor", "Fossen", "Od", "Nes", "Skar", "Aur"},          // Fjordland
        {"Elv", "Lund", "Hed", "Gran", "Ny", "Mo", "Skog", "Aker", "Vang", "Rud", "Lind", "Tun"},              // Lowlands
        {"Nord", "Skjer", "Kval", "Torsk", "Sol", "Vard", "Sørv", "Myr", "Stein", "Fugl", "Bjark", "Lang"}};   // North Coast
    static const std::vector<std::string> coast = {"havn", "vik", "sund", "nes", "vågen", "øy"};
    static const std::vector<std::string> inland = {"heim", "bygd", "dal", "voll", "stad", "moen"};
    const auto& a = first[std::clamp(static_cast<int>(region) - 1, 0, 2)];
    const auto& b = port ? coast : inland;
    std::string n;
    for (int t = 0; t < 40; ++t) {
        const std::string& p = a[rng.integers(0, static_cast<int>(a.size()))];
        const std::string& s = b[rng.integers(0, static_cast<int>(b.size()))];
        std::string low = p;
        low[0] = static_cast<char>(low[0] + ('a' - 'A'));
        n = p + s;
        if (low == s) continue;   // «Vikvik»
        bool taken = false;
        for (const Town& o : used) taken = taken || o.name == n;
        if (!taken) return n;
    }
    return n + " " + std::to_string(used.size() + 1);
}

// Hva stedet trenger og har mye av, etter region og slag
void set_goods(Town& t) {
    if (t.region == kFjordlandet) {
        t.wants = bit(Good::Grain) | bit(Good::Flour) | bit(Good::Planks);
        t.makes = bit(Good::Wool) | bit(Good::Cheese) | bit(Good::Hide);
    } else if (t.region == kFlatbygdene) {
        t.wants = bit(Good::Fish) | bit(Good::Stockfish) | bit(Good::Wool) | bit(Good::Clothes);
        t.makes = bit(Good::Grain) | bit(Good::Flour) | bit(Good::Potato) | bit(Good::Planks);
    } else {
        t.wants = bit(Good::Timber) | bit(Good::Planks) | bit(Good::Grain) | bit(Good::Potato);
        t.makes = bit(Good::Fish) | bit(Good::Stockfish) | bit(Good::Hide);
    }
    if (t.port) {   // skipene: tjære og tørrfisk ut, glass og ovner inn
        t.wants |= bit(Good::Tar) | bit(Good::Stockfish);
        t.makes |= bit(Good::Glass) | bit(Good::Stove);
    }
    if (t.kind == kTownMarket) t.makes |= bit(Good::Cart) | bit(Good::PackSaddle);
    if (t.kind == kTownAdmin) {
        t.wants |= bit(Good::Clothes) | bit(Good::Cheese) | bit(Good::Meat);
        t.makes |= bit(Good::Mower) | bit(Good::HorseRake) | bit(Good::Plough) | bit(Good::Thresher);   // M65: størst utvalg
    }
    t.makes &= ~t.wants;
}

}  // namespace

const char* town_kind_name(int kind) {
    if (kind == kTownSettlement) return "settlement";   // M63
    return kind == kTownHarbour ? "harbour town" : kind == kTownAdmin ? "administrative centre" : "market village";
}

int town_near(const World& w, int cx, int cy, int r) {
    for (size_t i = 0; i < w.towns.size(); ++i)
        if (std::max(std::abs(w.towns[i].x - cx), std::abs(w.towns[i].y - cy)) <= r) return static_cast<int>(i);
    return -1;
}

void place_towns(World& w) {
    const int W = w.w, H = w.h;
    Pcg32 rng(w.seed, kTownSeq);
    w.towns.clear();
    w.roads.clear();
    w.sea_lanes.clear();
    w.road = GridB(W, H, 0);
    w.built.clear();
    const GridF sea = sea_cost(w);
    const GridF farm = box_blur(w.farmable, 9);
    GridB dry(W, H);
    for (size_t i = 0; i < dry.size(); ++i) dry[i] = !w.ocean[i];
    const GridF to_sea = distance_transform(dry);

    // Poeng per rute (−1 = går ikke): dyrkbar mark, vann og litt tilfeldighet
    GridF score(W, H, -1.f);
    GridB port(W, H, 0);
    for (int y = 1; y < H - 1; ++y)
        for (int x = 1; x < W - 1; ++x) {
            const size_t i = static_cast<size_t>(y) * W + x;
            const float jitter = static_cast<float>(rng.uniform()) * 0.25f;
            if (!w.land[i] || w.lakes[i] || !w.playable[i] || w.bog[i] || w.slope[i] > 0.3f || w.elev_m[i] > 700.f) continue;
            port[i] = harbour_cell(w, sea, x, y) >= 0;
            if (!port[i] && to_sea[i] < 7.f) continue;   // like ved kysten, men uten havn
            bool water = false;
            for (int k = 0; k < 8; ++k) {
                const int nx = x + kDx[k], ny = y + kDy[k];
                water = water || w.river(nx, ny) || w.lakes(nx, ny);
            }
            score[i] = farm[i] + (water ? 0.15f : 0.f) + (port[i] ? 0.2f : 0.f) + jitter + 0.2f * (1.f - w.slope[i]);
        }
    auto far_enough = [&](int x, int y, float sep) {
        for (const StartSite& s : w.starts)
            if (std::max(std::abs(s.x - x), std::abs(s.y - y)) < 6) return false;   // startdalen og naboene er spillerens
        for (const Town& t : w.towns) {
            const float dx = static_cast<float>(t.x - x), dy = static_cast<float>(t.y - y);
            if (dx * dx + dy * dy < sep * sep) return false;
        }
        return true;
    };
    auto add = [&](int i) {
        Town t;
        t.x = i % W;
        t.y = i / W;
        t.port = port[i] != 0;
        t.region = w.region[i];
        t.kind = t.port ? kTownHarbour : kTownMarket;
        t.name = town_name(rng, t.port, t.region, w.towns);
        w.towns.push_back(t);
    };
    auto best_cell = [&](float sep, auto ok) {
        int best = -1;
        for (size_t i = 0; i < score.size(); ++i) {
            if (score[i] < 0 || (best >= 0 && score[i] <= score[best])) continue;
            const int x = static_cast<int>(i) % W, y = static_cast<int>(i) / W;
            if (ok(x, y, i) && far_enough(x, y, sep)) best = static_cast<int>(i);
        }
        return best;
    };
    // 1. Hvert startsted får et tettsted 7–22 km unna, der terrenget tillater det
    const GridF walk = land_cost(w);
    for (const StartSite& s : w.starts) {
        const Reach r = spread(walk, {s.y * W + s.x}, 45.f);
        bool has = false;
        for (const Town& t : w.towns) has = has || r.dist[t.y * W + t.x] <= 45.f;
        if (has) continue;
        const int i = best_cell(18.f, [&](int x, int y, size_t k) {
            return r.dist[k] <= 45.f && std::max(std::abs(x - s.x), std::abs(y - s.y)) <= 22;
        });
        if (i >= 0) add(i);
    }
    // 2. Resten av landet: havner langs kysten og markedsbygder i innlandet
    for (int k = 0; k < 12; ++k) {
        const int i = best_cell(34.f, [&](int, int, size_t c) { return port[c] != 0; });
        if (i < 0) break;
        add(i);
    }
    for (int k = 0; k < 12; ++k) {
        const int i = best_cell(26.f, [&](int, int, size_t c) { return port[c] == 0 && farm[c] > 0.02f; });
        if (i < 0) break;
        add(i);
    }
    // 3. Ett administrasjonssted per region: stedet med best mark rundt seg
    for (int reg = kFjordlandet; reg <= kNordkysten; ++reg) {
        int best = -1;
        for (size_t i = 0; i < w.towns.size(); ++i)
            if (w.towns[i].region == reg &&
                (best < 0 || farm(w.towns[i].x, w.towns[i].y) > farm(w.towns[best].x, w.towns[best].y))) best = static_cast<int>(i);
        if (best >= 0) w.towns[best].kind = kTownAdmin;
    }
    for (Town& t : w.towns) {
        if (t.kind == kTownAdmin) t.services = kServiceDoctor | kServicePost | kServiceCourt | kServiceBank;
        else {
            t.services = kServicePost;
            if (rng.uniform() < 0.3) t.services |= kServiceDoctor;
            if (t.kind == kTownHarbour && rng.uniform() < 0.4) t.services |= kServiceBank;
        }
        set_goods(t);
    }

    // 4. Landeveier: det billigste treet mellom stedene, men to havner bindes sammen av skipet, ikke av vei
    const int n = static_cast<int>(w.towns.size());
    struct Edge { float cost; int a, b; };
    std::vector<Edge> edges;
    for (int a = 0; a < n; ++a) {
        const Reach r = spread(walk, {w.towns[a].y * W + w.towns[a].x}, 170.f);
        for (int b = a + 1; b < n; ++b) {
            const float d = r.dist[w.towns[b].y * W + w.towns[b].x];
            if (d <= 170.f && !(w.towns[a].port && w.towns[b].port)) edges.push_back({d, a, b});
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& p, const Edge& q) {
        return p.cost != q.cost ? p.cost < q.cost : p.a != q.a ? p.a < q.a : p.b < q.b;
    });
    std::vector<int> up(n);
    for (int i = 0; i < n; ++i) up[i] = i;
    for (const Edge& e : edges) {
        const int ra = find_root(up, e.a), rb = find_root(up, e.b);
        if (ra == rb) continue;
        up[ra] = rb;
        const int goal = w.towns[e.b].y * W + w.towns[e.b].x;
        const Reach r = spread(land_cost(w), {w.towns[e.a].y * W + w.towns[e.a].x}, kInf, goal);   // følger veier som finnes
        if (std::isinf(r.dist[goal])) continue;
        TownRoute t{e.a, e.b, trace(r, goal)};
        for (int c : t.cells) w.road[c] = 1;
        w.roads.push_back(std::move(t));
    }

    // 5. Dampskipsledene: det billigste treet mellom havnene
    std::vector<Edge> lanes;
    std::vector<int> quay(n, -1);
    for (int a = 0; a < n; ++a)
        if (w.towns[a].port) quay[a] = harbour_cell(w, sea, w.towns[a].x, w.towns[a].y);
    std::vector<Reach> from(n);
    for (int a = 0; a < n; ++a) {
        if (quay[a] < 0) continue;
        from[a] = spread(sea, {quay[a]}, 400.f);
        for (int b = a + 1; b < n; ++b)
            if (quay[b] >= 0 && from[a].dist[quay[b]] <= 400.f) lanes.push_back({from[a].dist[quay[b]], a, b});
    }
    std::sort(lanes.begin(), lanes.end(), [](const Edge& p, const Edge& q) {
        return p.cost != q.cost ? p.cost < q.cost : p.a != q.a ? p.a < q.a : p.b < q.b;
    });
    for (int i = 0; i < n; ++i) up[i] = i;
    for (const Edge& e : lanes) {
        const int ra = find_root(up, e.a), rb = find_root(up, e.b);
        if (ra == rb) continue;
        up[ra] = rb;
        w.sea_lanes.push_back({e.a, e.b, trace(from[e.a], quay[e.b])});
    }
}

void place_villages(World& w, int count) {
    w.towns.erase(std::remove_if(w.towns.begin(), w.towns.end(), [](const Town& t) { return t.kind == kTownSettlement; }), w.towns.end());
    if (count <= 0) return;
    const int W = w.w, H = w.h;
    Pcg32 rng(w.seed, kVillageSeq);
    const GridF farm = box_blur(w.farmable, 5), forest = box_blur(w.forest_density, 5), sea = sea_cost(w);
    GridF score(W, H, -1.f);
    for (int y = 2; y < H - 2; ++y)
        for (int x = 2; x < W - 2; ++x) {
            const size_t i = static_cast<size_t>(y) * W + x;
            const float jitter = static_cast<float>(rng.uniform()) * 0.15f;
            if (!w.land[i] || w.lakes[i] || !w.playable[i] || w.bog[i] || w.slope[i] > 0.2f || w.elev_m[i] > 500.f || farm[i] < 0.12f) continue;
            int land = 0;
            bool water = false, road = false, ocean = false;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const size_t j = static_cast<size_t>(y + dy) * W + x + dx;
                    land += w.land[j] && !w.lakes[j];
                    water = water || w.river[j] || w.lakes[j];
                    road = road || (w.road.size() && w.road[j]);
                    ocean = ocean || w.ocean[j];
                }
            if (land < 5) continue;
            score[i] = farm[i] + 0.4f * std::min(forest[i], 0.5f) + (water ? 0.1f : 0.f) + (road ? 0.25f : 0.f) + (ocean ? 0.2f : 0.f) + jitter;
        }
    auto add_best = [&](float sep, auto ok) {
        int best = -1;
        for (size_t i = 0; i < score.size(); ++i) {
            if (score[i] < 0 || (best >= 0 && score[i] <= score[best])) continue;
            const int x = static_cast<int>(i) % W, y = static_cast<int>(i) / W;
            if (!ok(x, y)) continue;
            bool free = true;
            for (const StartSite& s : w.starts) free = free && std::max(std::abs(s.x - x), std::abs(s.y - y)) >= 6;
            for (const Town& t : w.towns) {
                const int d = std::max(std::abs(t.x - x), std::abs(t.y - y));
                free = free && d >= (t.kind == kTownSettlement ? static_cast<int>(sep) : 4);
            }
            if (free) best = static_cast<int>(i);
        }
        if (best < 0) return false;
        Town t;
        t.x = best % W;
        t.y = best / W;
        t.port = harbour_cell(w, sea, t.x, t.y) >= 0;
        t.region = w.region[best];
        t.kind = kTownSettlement;
        t.name = town_name(rng, t.port, t.region, w.towns);
        w.towns.push_back(t);
        return true;
    };
    int placed = 0;
    for (const StartSite& s : w.starts) {   // først én nabo til hvert startsted
        if (placed >= count) break;
        placed += add_best(8.f, [&](int x, int y) { return std::max(std::abs(x - s.x), std::abs(y - s.y)) <= 16; });
    }
    for (float sep : {30.f, 18.f, 10.f})   // så spredt over landet
        while (placed < count && add_best(sep, [](int, int) { return true; })) ++placed;
}

int add_village(World& w, int x, int y, const std::string& name) {
    if (!w.land.inside(x, y)) return -1;
    for (size_t i = 0; i < w.towns.size(); ++i)
        if (w.towns[i].x == x && w.towns[i].y == y) return static_cast<int>(i);
    Town t;
    t.x = x;
    t.y = y;
    t.port = harbour_cell(w, sea_cost(w), x, y) >= 0;
    t.region = w.region[static_cast<size_t>(y) * w.w + x];
    t.kind = kTownSettlement;
    Pcg32 rng(w.seed + static_cast<uint64_t>(y) * w.w + x, kVillageSeq);   // samme navn hver gang i samme dal
    t.name = name.empty() ? town_name(rng, t.port, t.region, w.towns) : name;
    w.towns.push_back(t);
    return static_cast<int>(w.towns.size()) - 1;
}

// Kildene for landveien ut av dalen: midten når den er land, ellers all land i dalens 3 × 3 ruter
static std::vector<int> land_sources(const World& w, const GridF& land, int cx, int cy) {
    const int mid = cy * w.w + cx;
    if (w.land.inside(cx, cy) && !std::isinf(land[mid])) return {mid};
    std::vector<int> out;
    for (int y = std::max(0, cy - 1); y <= std::min(w.h - 1, cy + 1); ++y)
        for (int x = std::max(0, cx - 1); x <= std::min(w.w - 1, cx + 1); ++x)
            if (!std::isinf(land(x, y))) out.push_back(y * w.w + x);
    return out;
}

std::vector<RoadCell> road_gap(const World& w, int cx, int cy, int town, std::vector<int>* route) {
    std::vector<RoadCell> out;
    if (town < 0 || town >= static_cast<int>(w.towns.size())) return out;
    const GridF land = land_cost(w);
    const std::vector<int> src = land_sources(w, land, cx, cy);
    const int goal = w.towns[town].y * w.w + w.towns[town].x;
    if (src.empty()) return out;
    const Reach r = spread(land, src, kInf, goal);
    if (std::isinf(r.dist[goal])) return out;
    std::vector<int> path = trace(r, goal);
    size_t k = 0;   // som i town_links: fra den siste ruta i dalen
    while (k < path.size() && std::abs(path[k] % w.w - cx) <= 1 && std::abs(path[k] / w.w - cy) <= 1) ++k;
    path.erase(path.begin(), path.begin() + (k > 0 ? k - 1 : 0));
    constexpr float kDaysPerKm = 40.f;
    for (int c : path)
        if (!w.road[c]) out.push_back({c, kDaysPerKm * std::clamp(terrain_cost(w, c), 1.f, 3.f), w.river[c] || w.lakes[c] ? 10 : 0});
    if (route) *route = std::move(path);
    return out;
}

void add_road(World& w, const std::vector<int>& cells) {
    for (int c : cells)
        if (c >= 0 && c < static_cast<int>(w.road.size()) && !w.road[c]) {
            w.road[c] = 1;
            w.built.push_back(c);
        }
}

std::vector<TownLink> town_links(const World& w, int cx, int cy) {
    std::vector<TownLink> out;
    if (w.towns.empty()) return out;
    auto inside = [&](int c) { return std::abs(c % w.w - cx) <= 1 && std::abs(c / w.w - cy) <= 1; };
    std::vector<int> sea_src;
    const GridF land = land_cost(w), sea = sea_cost(w);
    for (int y = std::max(0, cy - 1); y <= std::min(w.h - 1, cy + 1); ++y)
        for (int x = std::max(0, cx - 1); x <= std::min(w.w - 1, cx + 1); ++x) {
            const int i = y * w.w + x;
            if (!std::isinf(sea[i])) sea_src.push_back(i);
        }
    const std::vector<int> land_src = land_sources(w, land, cx, cy);
    auto nearest = [&](const GridF& cost, const std::vector<int>& src, float limit, bool by_sea) {
        if (src.empty()) return;
        const Reach r = spread(cost, src, limit);
        std::vector<TownLink> found;
        for (int t = 0; t < static_cast<int>(w.towns.size()); ++t) {
            const Town& town = w.towns[t];
            if (by_sea && !town.port) continue;
            const int goal = by_sea ? harbour_cell(w, cost, town.x, town.y) : town.y * w.w + town.x;
            if (goal < 0 || !(r.dist[goal] <= limit)) continue;
            TownLink l;
            l.town = t;
            l.info = town;
            l.sea = by_sea;
            l.cost = r.dist[goal];
            const std::vector<int> path = trace(r, goal);
            size_t k = 0;
            while (k < path.size() && inside(path[k])) ++k;
            if (k == 0 || k >= path.size()) continue;   // tettstedet ligger i selve dalen
            const float ax = path[k - 1] % w.w + 0.5f, ay = path[k - 1] / w.w + 0.5f;
            const float bx = path[k] % w.w + 0.5f, by = path[k] / w.w + 0.5f;
            l.exit_x = std::clamp(((ax + bx) * 0.5f - (cx - 1)) / 3.f, 0.f, 1.f);
            l.exit_y = std::clamp(((ay + by) * 0.5f - (cy - 1)) / 3.f, 0.f, 1.f);
            if (!by_sea) {
                l.road = true;
                for (size_t c = k - 1; c < path.size(); ++c) l.road = l.road && w.road[path[c]];
            }
            found.push_back(std::move(l));
        }
        std::stable_sort(found.begin(), found.end(), [](const TownLink& a, const TownLink& b) { return a.cost < b.cost; });
        size_t kept = 0;   // de tre nærmeste tettstedene og de to nærmeste bygdene (M63)
        int towns = 0, villages = 0;
        for (size_t i = 0; i < found.size(); ++i) {
            const bool village = found[i].info.kind == kTownSettlement;
            if (village ? villages++ >= 2 : towns++ >= 3) continue;
            if (kept != i) found[kept] = std::move(found[i]);
            ++kept;
        }
        found.resize(kept);
        out.insert(out.end(), found.begin(), found.end());
    };
    nearest(land, land_src, 110.f, false);
    nearest(sea, sea_src, 300.f, true);
    return out;
}

}  // namespace sots
