#include "sots/settlement.hpp"

#include "sots/objects.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sots {

Settlement::Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, uint64_t seed,
                       const SettlementParams& p)
    : Settlement(std::move(v), data, default_building_types(), seed, p) {}

Settlement::Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, std::vector<BuildingType> types,
                       uint64_t seed, const SettlementParams& p, std::vector<GoodType> goods)
    : v_(std::move(v)), data_(data), p_(p), rng_(seed), weather_rng_(seed, kWeatherSeq), migrate_rng_(seed, kMigrateSeq), hazard_rng_(seed, kHazardSeq), year_rng_(seed, kYearSeq), gene_rng_(seed, kGeneSeq), types_(std::move(types)), goods_(std::move(goods)) {
    links_ = v_->links;
    data_.region = v_ ? v_->region : -1;   // M32: regionens allelfrekvenser
    fire_rng_ = Pcg32(seed, kFireSeq);     // M47
    sick_rng_ = Pcg32(seed, kSickSeq);     // M51
    bond_rng_ = Pcg32(seed, kBondSeq);     // M75
    case_rng_ = Pcg32(seed, kCaseSeq);     // M76
    predator_rng_ = Pcg32(seed, kPredatorSeq);   // M52
    ice_rng_ = Pcg32(seed, kIceSeq);             // M57
    look_rng_ = Pcg32(seed, kLookSeq);           // M58
    order_rng_ = Pcg32(seed, kOrderSeq);         // v1.06
    kin_rng_ = Pcg32(seed, kKinSeq);             // M72
    disaster_rng_ = Pcg32(seed, kDisasterSeq);   // M59
}

bool Settlement::passable(int x, int y) const { return cost_.inside(x, y) && !std::isinf(cost_(x, y)); }

int Settlement::region_at(float x, float y) const {
    int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    return regions_.inside(ix, iy) ? regions_(ix, iy) : -1;
}

void Settlement::lay_ground() {
    const Valley& v = *v_;
    objects_ = v.objects.size() == static_cast<size_t>(v.w) * v.h ? v.objects : Grid<uint8_t>(v.w, v.h, 0);
    young_.assign(objects_.size(), 0);   // v0.95
    cost_ = sots::build_cost(v, objects_, p_.cost);
    occupied_ = GridI(v.w, v.h, -1);
    track_ = Grid<uint8_t>(v.w, v.h, 0);   // M60
    wear_ = Grid<uint16_t>(v.w, v.h, 0);
    road_plan_.clear();
    lay_valley_road();   // M62: landeveien, med bruer
    regions_ = label_regions(cost_);
    region_sizes_ = region_sizes(regions_);
}

// Nærmeste egnede rute: ringer utover (Chebyshev), innenfor en ring laveste indeks
bool Settlement::find_origin(int origin_x, int origin_y) {
    ox_ = oy_ = -1;
    for (int r = 0; r <= p_.origin_search && ox_ < 0; ++r)
        for (int y = origin_y - r; y <= origin_y + r && ox_ < 0; ++y)
            for (int x = origin_x - r; x <= origin_x + r; ++x) {
                if (std::max(std::abs(x - origin_x), std::abs(y - origin_y)) != r) continue;
                if (!passable(x, y) || region_sizes_[regions_(x, y)] < p_.min_region) continue;
                ox_ = x;
                oy_ = y;
                break;
            }
    return ox_ >= 0;
}

void Settlement::survey() {
    lay_ground();
    init_hazards();
}

bool Settlement::survey_at(int x, int y, int& store_x, int& store_y) {
    const int store = type_index("lager");
    if (store < 0 || !find_origin(x, y)) return false;
    home_region_ = regions_(ox_, oy_);
    return find_start_store(store, store_x, store_y);
}

bool Settlement::start(int origin_x, int origin_y) {
    const Valley& v = *v_;
    lay_ground();
    buildings_.clear();
    object_changes_.clear();
    ground_.clear();
    produced_ = {};
    consumed_ = {};
    lost_ = {};
    loose_cows_ = p_.start_cows;   // M9: kyrne kommer med nybyggerne og står ute til et fjøs er ferdig
    loose_hungry_days_ = calves_year_ = cows_died_year_ = 0;
    // M10: dag 0 er tørr; dalens snittnedbør over land (hav og innsjø teller ikke)
    weather_ = Weather::Dry;
    dry_streak_ = 1;
    wet_streak_ = 0;
    {
        double sum = 0;
        long n = 0;
        for (int y = 0; y < v.h; ++y)
            for (int x = 0; x < v.w; ++x) {
                if (v.ocean(x, y) || v.lake(x, y)) continue;
                sum += v.precip(x, y);
                ++n;
            }
        wetness_ = n > 0 ? static_cast<float>(sum / n) : 0.f;
    }
    ground_reserved_.clear();
    unreachable_tiles_.clear();
    float min_cost = kImpassable;
    for (size_t i = 0; i < cost_.size(); ++i) min_cost = std::min(min_cost, cost_[i]);
    if (std::isinf(min_cost)) return false;
    min_cost = std::max(min_cost, p_.track_min_cost);   // M61: se set_track

    if (!find_origin(origin_x, origin_y)) return false;

    min_cost_ = min_cost;
    pf_ = std::make_unique<Pathfinder>(cost_, min_cost);
    trade_relation_ = p_.trade_relation_start;   // M39
    if (given_founders_) {   // M38: datterbygd – nybyggerne kommer fra morbygda
        founders_ = std::move(*given_founders_);
        given_founders_.reset();
    } else
        founders_ = generate_founders(data_, p_.settler_count, 0, rng_);
    fill_looks(false);   // M58 (nybyggere fra morbygda har sitt fra før)
    t_short_ = trait_index(data_, "kortlivet");
    t_frugal_ = trait_index(data_, "noysom");
    t_healthy_ = trait_index(data_, "frisk");
    t_strong_ = trait_index(data_, "sterk");
    t_handy_ = trait_index(data_, "flink_med_hendene");
    t_sickly_ = trait_index(data_, "sykelig");      // M32
    t_enduring_ = trait_index(data_, "utholdende");
    t_stubborn_ = trait_index(data_, "trassig");    // SPEK-M72 0.3
    for (auto& h : founders_.households) { h.home_x = ox_; h.home_y = oy_; }
    workplace_.assign(founders_.people.size(), -1);
    const int home_region = regions_(ox_, oy_);
    home_region_ = home_region;
    base_cold_ = std::max(0.f, -v.t_winter(ox_, oy_)) / 10.f;
    agents_.assign(founders_.people.size(), Agent{});
    logs_.assign(founders_.people.size(), PersonLog{});   // livshistorie: grunnleggerne kom hit
    for (size_t i = 0; i < logs_.size(); ++i) logs_[i].events.push_back({0, LifeKind::Arrived, -1});
    for (auto& a : agents_) {
        int px = ox_, py = oy_;
        for (int t = 0; t < 50; ++t) {
            int x = ox_ + rng_.integers(-5, 6), y = oy_ + rng_.integers(-5, 6);
            if (passable(x, y) && regions_(x, y) == home_region) { px = x; py = y; break; }
        }
        a.x = px + 0.5f;
        a.y = py + 0.5f;
        a.wait = rng_.integers(p_.idle_min, p_.idle_max);
    }
    needs_.assign(founders_.people.size(), Needs{});
    sick_.assign(founders_.people.size(), Sickness{});   // M51
    for (Needs& n : needs_) n.hunger = static_cast<float>(rng_.uniform()) * p_.start_hunger_max;
    events_.clear();
    moved_in_year_ = moved_out_year_ = 0;   // M16
    init_hazards();                         // M17
    init_explored();                        // M22
    founder_count_ = static_cast<int>(founders_.people.size());   // M59
    peak_alive_ = founder_count_;
    ending_ack_ = 0;
    plan_disaster();                        // M59 (etter farelagene)
    year_kind_ = YearKind::Normal;          // M18: det første året er vanlig
    last_day_ = 0;
    tick_ = 0;
    year_day();   // M46: det første året (dag 0 kjøres ellers ikke ved start)
    predator_base_from_valley();   // M52
    compute_float_receivers();     // M56
    predator_taken_year_ = 0;
    place_start_store();
    chronicle_.clear();   // M50: krøniken begynner med grunnleggelsen
    chronicle_seen_ = 0;
    chronicle_add({0, EventKind::Founded, static_cast<int>(founders_.people.size()),
                   static_cast<int>(founders_.households.size())});
    chronicle_collect();
    return true;
}

// ---- Bygg ---------------------------------------------------------------------------
int Settlement::type_index(const std::string& id) const {
    for (size_t k = 0; k < types_.size(); ++k)
        if (types_[k].id == id) return static_cast<int>(k);
    return -1;
}

int Settlement::extension_target(int type, int x, int y, int w, int h, const TileMask* mask, bool big) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || occupied_.size() == 0) return -1;
    const BuildingType& t = types_[type];
    if (t.shape() == BuildingType::kShapeRect || w <= 0 || h <= 0) return -1;
    if (mask && !mask->empty() && mask->size() != static_cast<size_t>(w) * h) return -1;
    if (x < 0 || y < 0 || x + w > occupied_.w || y + h > occupied_.h) return -1;
    int best = -1;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            if (mask && !mask_has(w, h, *mask, xx - x, yy - y)) continue;
            const int nx[4] = {xx - 1, xx + 1, xx, xx}, ny[4] = {yy, yy, yy - 1, yy + 1};
            for (int k = 0; k < 4; ++k) {
                if (!occupied_.inside(nx[k], ny[k])) continue;
                const int id = occupied_(nx[k], ny[k]);
                if (id < 0 || (best >= 0 && id >= best)) continue;
                const Building& b = buildings_[id];
                if (b.type != type || b.state != BuildingState::Done || b.extends >= 0) continue;
                int ux, uy, uw, uh;
                TileMask um;
                union_footprint(b, x, y, w, h, mask, ux, uy, uw, uh, um);
                if (!t.size_ok(uw, uh) || shape_problem(t, uw, uh, um) != 0) continue;
                if (!big && t.field && std::max(uw, uh) > std::max(t.w, t.h) + p_.field_join_extra) continue;   // v1.14.2
                best = id;
            }
        }
    return best;
}

bool Settlement::can_place(int type, int x, int y, int w, int h, const TileMask* mask) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || occupied_.size() == 0) return false;
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    // v0.69: et påbygg trenger ikke typens minste størrelse alene – bygget og påbygget sammen må holde reglene
    if (!t.size_ok(w, h) && extension_target(type, x, y, w, h, mask, true) < 0) return false;
    if (t.bridge) return bridge_ok(type, x, y, w, h);   // M13: egen regel for bro
    for (int yy = y; yy < y + h; ++yy)   // M61: ikke på en vei (den må fjernes først)
        for (int xx = x; xx < x + w; ++xx)
            if (track_at(xx, yy) == kTrackRoad && (!mask || mask->empty() || mask_has(w, h, *mask, xx - x, yy - y))) return false;
    return placement_ok(*v_, objects_, occupied_, regions_, region_sizes_, p_.min_region, p_.max_build_slope,
                        t, x, y, w, h, home_region_, mask) &&
           field_ok(type, x, y, w, h, mask) && quarry_ok(type, x, y) && seter_ok(type, x, y, w, h) &&
           fishery_ok(type, x, y, w, h) && guard_ok(type, x, y, w, h) && mill_ok(type, x, y, w, h) &&
           trade_ok(type, x, y, w, h) && fish_rack_ok(type, x, y, w, h) && pine_ok(type, x, y, w, h) &&
           boom_ok(type, x, y, w, h);
}

int Settlement::tile_problem(int type, int x, int y) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !cost_.inside(x, y)) return kTileOutside;
    const size_t i = static_cast<size_t>(y) * v_->w + x;
    if (occupied_[i] >= 0) return kTileBuilt;
    if (track_at(x, y) == kTrackRoad) return kTileRoad;
    const uint8_t g = v_->ground[i];
    if (v_->ocean[i] || v_->lake[i] || v_->river[i] || g == kGOcean || g == kGLake || g == kGRiver) return kTileWater;
    if (g == kGIce) return kTileGlacier;
    if (object_kind(objects_[i]) == kOBoulder) return types_[type].quarry ? kTileFree : kTileBoulder;
    if (v_->slope[i] > p_.max_build_slope) return kTileSteep;
    const int r = regions_[i];
    if (r < 0 || (r != home_region_ && region_sizes_[r] < p_.min_region)) return kTileCutOff;
    return kTileFree;
}

bool Settlement::seter_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].seter) return true;
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    // Avstand fra opphavet til nærmeste rute i fotavtrykket
    const int dx = ox_ < x ? x - ox_ : ox_ > x + w - 1 ? ox_ - (x + w - 1) : 0;
    const int dy = oy_ < y ? y - oy_ : oy_ > y + h - 1 ? oy_ - (y + h - 1) : 0;
    if (std::max(dx, dy) < p_.seter_min_dist) return false;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            if (!regions_.inside(xx, yy) || regions_(xx, yy) != home_region_) return false;
    return true;
}

void Settlement::relabel_regions() {
    const GridI old = regions_;
    const int old_home = home_region_;
    std::fill(explore_blocked_.begin(), explore_blocked_.end(), 0);   // M22: nye veier (bro)
    expedition_blocked_ = 0;   // M37
    regions_ = label_regions(cost_);
    region_sizes_ = region_sizes(regions_);
    // Bygdas område: det nye området som har flest ruter fra det gamle (laveste id ved likt); ekte størrelser
    // teller ikke bygg, så min_region brukes ikke her
    std::vector<int> share(region_sizes_.size(), 0);
    for (size_t i = 0; i < regions_.size(); ++i)
        if (old[i] == old_home && regions_[i] >= 0) ++share[regions_[i]];
    // v0.98: men først der bygda står – ferdige hus og lagre (ruta rett utenfor veggen). Når isen går, er det gamle
    // området begge breddene; den største biten kan være den andre siden, og da ble alle flyttet bort fra maten
    thaw_valid_ = false;
    home_region_ = village_region(regions_, &share);
    if (home_region_ < 0)   // ingen hus eller lagre: flest gamle ruter
        for (size_t r = 0; r < share.size(); ++r)
            if (share[r] > 0 && (home_region_ < 0 || share[r] > share[home_region_])) home_region_ = static_cast<int>(r);
    // Ingen gamle ruter igjen: nærmeste fremkommelige rute rundt opphavet
    const int rmax = std::max(cost_.w, cost_.h);
    for (int r = 0; r <= rmax && home_region_ < 0; ++r)
        for (int y = oy_ - r; y <= oy_ + r && home_region_ < 0; ++y)
            for (int x = ox_ - r; x <= ox_ + r; ++x) {
                if (std::max(std::abs(x - ox_), std::abs(y - oy_)) != r || !passable(x, y)) continue;
                home_region_ = regions_(x, y);
                break;
            }
    unreachable_tiles_.clear();
    for (Building& b : buildings_) b.unreachable_until = -1;
    rescue_agents();
}

int Settlement::village_region(const GridI& regs, const std::vector<int>* allowed) const {
    int n = 0;
    for (int v : regs.d) n = std::max(n, v + 1);
    std::vector<int> village(n, 0);
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || (types_[b.type].housing <= 0 && !is_store(b))) continue;
        int found = -1;   // ruta rett utenfor veggen (eller under et gåbart lager)
        for (int y = b.y - 1; y <= b.y + b.h && found < 0; ++y)
            for (int x = b.x - 1; x <= b.x + b.w; ++x) {
                if (!regs.inside(x, y)) continue;
                const bool ring = x < b.x || x >= b.x + b.w || y < b.y || y >= b.y + b.h;
                if ((ring || b.covers(x, y)) && regs(x, y) >= 0) { found = regs(x, y); break; }
            }
        if (found >= 0 && (!allowed || (found < static_cast<int>(allowed->size()) && (*allowed)[found] > 0))) ++village[found];
    }
    int best = -1;
    for (int r = 0; r < n; ++r) {
        if (village[r] <= 0) continue;
        const int ar = allowed ? (*allowed)[r] : 0, ab = best >= 0 && allowed ? (*allowed)[best] : 0;
        if (best < 0 || village[r] > village[best] || (village[r] == village[best] && ar > ab)) best = r;
    }
    return best;
}

int Settlement::nearest_home_tile(int ax, int ay) const {
    const int rmax = std::max(cost_.w, cost_.h);
    for (int r = 1; r <= rmax; ++r)
        for (int y = ay - r; y <= ay + r; ++y)
            for (int x = ax - r; x <= ax + r; ++x) {
                if (std::max(std::abs(x - ax), std::abs(y - ay)) != r) continue;
                if (passable(x, y) && regions_(x, y) == home_region_) return y * cost_.w + x;
            }
    return -1;
}

void Settlement::rescue_agents() {
    if (home_region_ < 0) return;
    for (size_t k = 0; k < agents_.size(); ++k) {
        Agent& a = agents_[k];
        if (a.state == AgentState::Dead) continue;
        const int ax = static_cast<int>(std::floor(a.x)), ay = static_cast<int>(std::floor(a.y));
        if (passable(ax, ay) && regions_(ax, ay) == home_region_) continue;
        // Nærmeste rute i bygdas område, ringer utover uten grense; ellers husholdningens hjem
        const int tile = nearest_home_tile(ax, ay);
        int px = tile >= 0 ? tile % cost_.w : -1, py = tile >= 0 ? tile / cost_.w : -1;
        if (px < 0) {
            const int hh = founders_.people[k].household;
            px = hh >= 0 ? founders_.households[hh].home_x : ox_;
            py = hh >= 0 ? founders_.households[hh].home_y : oy_;
        }
        if (active_search_ == static_cast<int>(k)) active_search_ = -1;
        release_job(a);   // det som bæres, beholdes
        set_idle(a);
        a.wait = 0;
        a.x = px + 0.5f;
        a.y = py + 0.5f;
    }
}

int Settlement::bridge_problem(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].bridge) return 0;
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    const Valley& v = *v_;
    if (x < 0 || y < 0 || x + w > v.w || y + h > v.h) return 1;
    if (t.quay) {   // M70
        const int side = quay_side(x, y, w, h);
        return side < 10 ? 0 : side;
    }
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) {
            const size_t i = static_cast<size_t>(yy) * v.w + xx;
            const uint8_t g = v.ground[i];
            const bool water = v.river[i] || v.lake[i] || g == kGRiver || g == kGLake;
            if (!water || v.ocean[i] || g == kGOcean || occupied_[i] >= 0) return 1;
        }
    // Endene: radene rett utenfor kortsidene (lengden er den lengste siden; 2×2 prøver begge retninger)
    int best = 2;
    for (int dir = 0; dir < 2; ++dir) {
        const bool along_x = dir == 0;
        if (along_x ? w < h : h < w) continue;
        bool land = true, home[2] = {true, true};
        for (int e = 0; e < 2; ++e)
            for (int k = 0; k < (along_x ? h : w); ++k) {
                const int ex = along_x ? (e == 0 ? x - 1 : x + w) : x + k;
                const int ey = along_x ? y + k : (e == 0 ? y - 1 : y + h);
                if (!passable(ex, ey)) { land = false; continue; }
                // M57: isen er ikke land (en ferdig bro eller et vadested er det)
                const int ei = ey * v.w + ex;
                if (ice_ && iced_water(ei) && occupied_[ei] < 0 &&
                    std::isinf(tile_cost(v, objects_, static_cast<size_t>(ei), p_.cost))) { land = false; continue; }
                if (regions_(ex, ey) != home_region_) home[e] = false;
            }
        if (!land) continue;
        if (home[0] || home[1]) return 0;
        best = 3;
    }
    return best;
}

float Settlement::area_factor(const Building& b) const {
    const BuildingType& t = types_[b.type];
    return static_cast<float>(b.area()) / static_cast<float>(t.w * t.h);
}

// M25: valgene typen ikke har, ses bort fra; steinvegger har alltid grunnmur, og steinbygg har den fra før
void Settlement::apply_options(Building& b, int options) const {
    const BuildingType& t = types_[b.type];
    const int o = options & t.allowed_options();
    b.stone_walls = (o & kOptStone) != 0;
    b.floors = (o & kOptFloors) ? 2 : 1;
    b.manure_cellar = (o & kOptManure) != 0;
    b.planks = ((o & kOptPlanks) != 0 || t.fine) && !b.stone_walls;   // M27: steinhus har ingen tømmervegger å kle; M42: våningshus
    b.foundation = t.cost_stone > 0 || b.stone_walls || (o & kOptFoundation) != 0;
    b.extra = o & kOptExtra;   // M45
}

bool Settlement::is_store(const Building& b) const {
    const BuildingType& t = types_[b.type];
    return t.capacity_per_tile > 0 || (t.housing > 0 && b.opt(kOptCellar));
}

bool Settlement::store_takes(const Building& b, Good g) const {
    const BuildingType& t = types_[b.type];
    if (t.capacity_per_tile > 0) return t.takes(g);
    if (!is_store(b)) return false;
    for (Good f : kFoodGoods)
        if (f == g) return true;   // jordkjelleren tar bare mat
    return false;
}

float Settlement::spoil_of(const Building& b) const {
    const BuildingType& t = types_[b.type];
    if (t.capacity_per_tile <= 0) return p_.cellar_spoil;
    float f = t.spoil_factor;
    if (b.opt(kOptUpgrade) && t.walkable) f *= p_.shed_spoil;   // lager med tak over
    return f;
}

BuildCost Settlement::upgrade_cost(const Building& b) const {
    const BuildingType& t = types_[b.type];
    BuildCost c;
    c.timber = t.upgrade_timber;
    c.stone = t.upgrade_stone;
    c.planks = t.upgrade_planks;
    c.work = t.upgrade_work;
    return c;
}

bool Settlement::turf(const Building& b) const { return types_[b.type].turf_roof != b.opt(kOptRoof); }

int Settlement::perimeter(const Building& b) const {
    int n = 0;
    for (int yy = b.y; yy < b.y + b.h; ++yy)
        for (int xx = b.x; xx < b.x + b.w; ++xx) {
            if (!b.covers(xx, yy)) continue;
            n += !b.covers(xx - 1, yy) + !b.covers(xx + 1, yy) + !b.covers(xx, yy - 1) + !b.covers(xx, yy + 1);
        }
    return n;
}

float Settlement::field_fertility(const Building& b, int tile) const {
    float f = v_->fertility[tile];
    const uint8_t g = v_->ground[tile];
    if (b.opt(kOptDrain) && (g == kGBog || g == kGClay)) f = std::min(1.f, f + p_.drain_fertility);
    return f;
}

int Settlement::bridge_carry(const Building& dest, int carry) const {
    return dest.opt(kOptBarnBridge) && animals_total(Animal::Horse) > 0 ? carry * 2 : carry;
}

Building Settlement::plan_building(int type, int w, int h, int options, const TileMask& mask) const {
    const BuildingType& t = types_[type];
    Building b;
    b.type = type;
    b.w = w < 0 ? t.w : w;
    b.h = h < 0 ? t.h : h;
    if (mask.size() == static_cast<size_t>(b.w) * b.h) b.mask = normalize_mask(b.w, b.h, mask);
    apply_options(b, options);
    return b;
}

BuildCost Settlement::build_cost(int type, int w, int h, int options, const TileMask& mask) const {
    const Building b = plan_building(type, w, h, options, mask);
    return {cost_timber(b), cost_stone(b), work_of(b), cost_planks(b)};
}

namespace {
int times(int n, float f) { return n <= 0 ? 0 : std::max(1, static_cast<int>(std::lround(n * f))); }
}  // namespace

// M25: tømmeret før steinveggene (to etasjer gir mer av alt)
static int base_timber(const Settlement& s, const Building& b, float floors_cost) {
    const int t = s.scaled(b, s.building_types()[b.type].cost_timber);
    return b.floors > 1 ? times(t, floors_cost) : t;
}

int Settlement::cost_timber(const Building& b) const {
    const int t = base_timber(*this, b, p_.floors_cost);
    int n = b.stone_walls ? times(t, p_.stone_timber) : t;
    // M45
    if (b.opt(kOptRoof) && !turf(b)) n += std::max(1, b.area() / 3);   // spon
    if (b.opt(kOptHayloft)) n += std::max(2, b.area() / 3);
    if (b.opt(kOptBarnBridge)) n += 6;
    if (b.opt(kOptLoft)) n += 4;
    if (b.opt(kOptPrivy)) n += 2;
    if (b.opt(kOptCalving)) n += 4;
    if (b.opt(kOptThreshing)) n += 6;
    if (b.opt(kOptDryingLoft)) n += 8;
    if (b.opt(kOptGrainRack)) n += std::max(2, b.area() / 8);
    if (b.opt(kOptUpgrade)) n += upgrade_cost(b).timber;
    return n;
}

int Settlement::cost_stone(const Building& b) const {
    const BuildingType& t = types_[b.type];
    int s = scaled(b, t.cost_stone);
    if (b.floors > 1) s = times(s, p_.floors_cost);
    if (b.stone_walls) s += times(base_timber(*this, b, p_.floors_cost), p_.stone_from_timber);
    if (b.foundation && t.foundation_ok()) s += (b.area() + 1) / 2;
    if (b.manure_cellar) s += (b.area() + 1) / 2;
    // M45
    if (b.opt(kOptCellar)) s += std::max(2, b.area() / 3);
    if (b.opt(kOptFence)) s += (perimeter(b) + 1) / 2;
    if (b.opt(kOptBarnBridge)) s += 4;
    if (b.opt(kOptFireplace)) s += 6;
    if (b.opt(kOptManurePit)) s += 6;
    if (b.opt(kOptUpgrade)) s += upgrade_cost(b).stone;
    return s;
}

int Settlement::work_of(const Building& b) const {
    const BuildingType& t = types_[b.type];
    float w = static_cast<float>(scaled(b, t.work));
    if (b.floors > 1) w *= p_.floors_work;
    if (b.stone_walls) w *= p_.stone_work;
    int n = w > 0 ? std::max(1, static_cast<int>(std::lround(w))) : 0;
    if (b.foundation && t.foundation_ok()) n += 5 * b.area();
    if (b.manure_cellar) n += 5 * b.area();
    if (b.planks) n += 2 * b.area();   // M27
    // M45
    if (b.opt(kOptCellar)) n += 4 * b.area();
    if (b.opt(kOptRoof) && turf(b)) n += 3 * b.area();   // torvskjæring
    if (b.opt(kOptDrain)) n += 6 * b.area();
    if (b.opt(kOptClear)) n += 5 * b.area();
    if (b.opt(kOptGallery)) n += 2 * b.area();
    if (b.opt(kOptDecor)) n += 100;
    if (b.opt(kOptUpgrade)) n += upgrade_cost(b).work;
    if (b.opt(kOptQuick)) n = static_cast<int>(std::lround(n * p_.quick_work));
    return n;
}

int Settlement::cost_planks(const Building& b) const {
    int n = scaled(b, types_[b.type].cost_planks);   // M42: kirke og handelsbu
    if (n > 0 && b.floors > 1) n = static_cast<int>(std::lround(n * p_.floors_cost));
    n += b.planks ? b.area() * b.floors : 0;
    // M45
    if (b.opt(kOptGallery)) n += std::max(2, b.area() / 2);
    if (b.opt(kOptDecor)) n += 4;
    if (b.opt(kOptUpgrade)) n += upgrade_cost(b).planks;
    return n;
}

float Settlement::burn_factor(const Building& b) const {
    return (b.floors > 1 ? p_.floors_burn : 1.f) * (b.planks ? p_.planks_burn : 1.f) *
           (b.glass > 0 && has_windows(b) ? p_.glass_burn : 1.f) * (b.stove ? p_.stove_burn : 1.f) *   // M42
           (b.id >= 0 && warm_from_animals(b) ? p_.joined_burn : 1.f) *   // v0.70
           (b.opt(kOptRoof) ? (turf(b) ? p_.turf_burn : p_.shingle_burn) : 1.f);   // M45: byttet tak
}

// v0.70: bolig og fjøs (eller stall, sauefjøs …) som deler vegg, er sammenbygd
static bool joins(const BuildingType& a, const BuildingType& b) {
    auto house = [](const BuildingType& t) { return t.housing > 0; };
    auto barn = [](const BuildingType& t) { return t.cows_capacity > 0 && !t.seter; };
    return (house(a) && barn(b)) || (barn(a) && house(b));
}

std::vector<int> Settlement::joined_with(const Building& b) const {
    std::vector<int> out;
    if (b.state != BuildingState::Done || b.id < 0 || occupied_.size() == 0) return out;
    const BuildingType& t = types_[b.type];
    for (int yy = b.y; yy < b.y + b.h; ++yy)
        for (int xx = b.x; xx < b.x + b.w; ++xx) {
            if (!b.covers(xx, yy)) continue;
            const int nx[4] = {xx - 1, xx + 1, xx, xx}, ny[4] = {yy, yy, yy - 1, yy + 1};
            for (int k = 0; k < 4; ++k) {
                if (!occupied_.inside(nx[k], ny[k])) continue;
                const int id = occupied_(nx[k], ny[k]);
                if (id < 0 || id == b.id || std::find(out.begin(), out.end(), id) != out.end()) continue;
                const Building& o = buildings_[id];
                if (o.state == BuildingState::Done && joins(t, types_[o.type])) out.push_back(id);
            }
        }
    return out;
}

bool Settlement::warm_from_animals(const Building& house) const {
    if (types_[house.type].housing <= 0) return false;
    for (int id : joined_with(house))
        if (buildings_[id].cows > 0) return true;
    return false;
}

float Settlement::life_years(const Building& b) const {
    float f = b.opt(kOptQuick) ? p_.quick_life : 1.f;   // M45: rask byggemåte og byttet tak
    if (b.opt(kOptRoof)) f *= turf(b) ? p_.turf_life : p_.shingle_life;
    if (tarred(b)) f *= p_.tar_life;   // M49: tjærebredd tak
    return f * life_years_base(b);
}

float Settlement::life_years_base(const Building& b) const {
    if (b.stone_walls) return p_.life_founded_years * p_.stone_life;
    return (b.foundation ? p_.life_founded_years : p_.life_bare_years) * (b.planks ? p_.planks_life : 1.f);   // M27
}

int Settlement::manure_need(const Building& f) const { return std::max(1, (f.area() + p_.manure_tiles - 1) / p_.manure_tiles); }

float Settlement::manure_factor(const Building& f) const {
    return 1.f + p_.manure_bonus * std::min(1.f, static_cast<float>(f.fertilized) / static_cast<float>(manure_need(f)));
}

int Settlement::scaled(const Building& b, int base) const {
    if (base <= 0) return 0;
    return std::max(1, static_cast<int>(std::lround(static_cast<double>(base) * b.area() / (types_[b.type].w * types_[b.type].h))));
}

int Settlement::slots_of(const Building& b) const {
    const int n = scaled(b, types_[b.type].slots);
    return static_cast<int>(std::lround(n * upgraded(b, types_[b.type].upgrade_slots)));   // M45: to båter
}

int Settlement::firewood_yield(const Building& b) const {
    return types_[b.type].firewood_per_timber + (b.opt(kOptUpgrade) ? types_[b.type].upgrade_firewood : 0);
}

int Settlement::mill_yield_of(const Building& b) const {
    return static_cast<int>(std::lround(types_[b.type].mill_yield * upgraded(b, types_[b.type].upgrade_yield)));
}

int Settlement::manure_capacity_of(const Building& b) const {
    return b.manure_cellar ? p_.manure_capacity * (b.opt(kOptManurePit) ? p_.manure_pit : 1) : 0;
}

bool Settlement::has_done(bool BuildingType::*flag) const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].*flag) return true;
    return false;
}

bool Settlement::good_obtainable(Good g) const {
    if (g == Good::Timber || stock_totals()[gi(g)] > 0) return true;
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done) continue;
        const BuildingType& t = types_[b.type];
        if ((t.quarry && t.quarry_good == g) || (t.mill && (t.mill_out == g || (t.mill_two && t.mill_out2 == g)))) return true;
    }
    return false;
}

bool Settlement::type_available(int type) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return false;
    const BuildingType& t = types_[type];
    if (rank_ < t.min_rank) return false;   // v1.06
    const BuildCost c = build_cost(type, t.w, t.h, 0, TileMask{});   // med det typen alltid har (våningshuset er bordkledd)
    return (c.stone <= 0 || good_obtainable(Good::Stone)) && (c.planks <= 0 || good_obtainable(Good::Planks));
}

int Settlement::unavailable_options(int type) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return 0;
    const BuildingType& t = types_[type];
    const bool stone = good_obtainable(Good::Stone), planks = good_obtainable(Good::Planks), tar = good_obtainable(Good::Tar);
    if (stone && planks && tar) return 0;
    const TileMask m;
    const BuildCost base = build_cost(type, t.w, t.h, 0, m);
    int out = 0;
    for (int bit = 0; bit < 25; ++bit) {
        const int o = 1 << bit;
        if (!(t.allowed_options() & o)) continue;
        if (o == kOptTar) {   // M49: tjære smøres på når bygget er ferdig
            if (!tar) out |= o;
            continue;
        }
        const BuildCost c = build_cost(type, t.w, t.h, o, m);
        if ((!stone && c.stone > base.stone) || (!planks && c.planks > base.planks)) out |= o;
    }
    return out;
}

bool Settlement::has_drying_loft() const {
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && b.opt(kOptDryingLoft)) return true;
    return false;
}

int Settlement::crop_days_of(const BuildingType& t) const {
    if (t.meadow || t.field_crop != Good::Grain || !has_drying_loft()) return t.crop_days;
    return static_cast<int>(std::lround(t.crop_days * p_.drying_loft));
}
int Settlement::beds_of(const Building& b) const {
    return scaled(b, types_[b.type].beds) * b.floors + (b.opt(kOptLoft) ? p_.loft_beds : 0);   // M45: kove
}   // M25: etasjer
int Settlement::cows_capacity_of(const Building& b) const { return scaled(b, types_[b.type].cows_capacity); }
int Settlement::hay_capacity_of(const Building& b) const { return scaled(b, types_[b.type].hay_capacity) * b.floors; }
int Settlement::stack_capacity_of(const Building& b) const {
    const BuildingType& t = types_[b.type];
    return t.quarry ? t.stack_capacity : scaled(b, t.stack_capacity);
}
int Settlement::firewood_capacity_of(const Building& b) const { return scaled(b, types_[b.type].firewood_capacity); }
int Settlement::timber_capacity_of(const Building& b) const { return scaled(b, types_[b.type].timber_capacity); }

void Settlement::debug_set_firewood(int building, int n) {
    produced_[gi(Good::Firewood)] += n - buildings_[building].firewood;
    buildings_[building].firewood = n;
}

int Settlement::building_at(int x, int y) const {
    return occupied_.inside(x, y) ? occupied_(x, y) : -1;
}

Goods Settlement::stock_totals() const {
    Goods n{};
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done)
            for (int g = 0; g < kGoodCount; ++g) n[g] += b.stock[g];
    return n;
}

int Settlement::store_capacity(const Building& b) const {
    const BuildingType& t = types_[b.type];
    if (t.capacity_per_tile <= 0) return b.opt(kOptCellar) ? p_.cellar_capacity : 0;   // M45: jordkjeller
    if (b.opt(kOptUpgrade) && !t.walkable && t.spoil_factor <= 0.f)   // M45: stabburets loftsbod
        return static_cast<int>(std::lround(b.area() * t.capacity_per_tile * b.floors * p_.loft_store));
    return b.area() * t.capacity_per_tile * b.floors;   // M25: to etasjer gir dobbel plass
}

int Settlement::store_free(const Building& b) const {
    int used = b.stock_reserved_in;
    for (int g = 0; g < kGoodCount; ++g) used += b.stock[g] * goods_[g].weight;
    return store_capacity(b) - used;
}

int64_t Settlement::goods_in_world(Good g) const {
    const int k = gi(g);
    int64_t n = 0;
    for (const Building& b : buildings_) {
        n += b.stock[k];
        if (g == Good::Timber) n += b.timber_delivered;
        if (g == Good::Stone) n += b.stone_delivered;
        if (b.type >= 0 && types_[b.type].quarry && g == types_[b.type].quarry_good) n += b.stone_stack;   // M28
        if (b.type >= 0 && types_[b.type].fishery && g == types_[b.type].catch_good()) n += b.fish_stack;   // M14, M29
        if (b.type >= 0 && types_[b.type].mill) {   // M26: kvernhus, M27: sagbruk
            if (g == b.mill_in_good) n += b.mill_in_stock;   // M31: lin eller ull
            if (g == b.mill_out_good) n += b.mill_stack;
            if (g == types_[b.type].mill_extra) n += b.mill_extra_stock;   // M49: kull
        }
        if (g == Good::Planks) n += b.planks_delivered;   // M27
        if (b.type >= 0 && types_[b.type].field && b.stack_good == g) n += b.grain_stack;  // åker: korn, slåtteng: høy
        if (g == Good::Firewood) n += b.firewood;
        if (g == Good::Fish) n += b.rack_fish;   // M48: fisk på hjellen
        if (g == Good::Timber) n += b.timber_in;
        if (b.type >= 0 && g == (types_[b.type].hay_rack ? Good::Grass : Good::Hay)) n += b.hay;   // M9: fjøs, M10: gras på hesje
        if (b.type >= 0 && g == types_[b.type].stack_good()) n += b.cheese_stack;   // M31: ull i sauefjøset
    }
    n += cargo_total(g);   // M73: ved bua og kaia, på reise og i lass som står igjen
    if (g == Good::Timber) {
        for (auto& [i, c] : ground_) n += c;
        for (const FloatGroup& f : floating_) n += f.count;   // M56: i elva
    }
    for (const Agent& a : agents_)
        if (a.carry_good == g) n += a.carry;
    return n;
}

bool Settlement::books_ok() const {
    for (int g = 0; g < kGoodCount; ++g)
        if (p_.start_goods[g] + produced_[g] != goods_in_world(static_cast<Good>(g)) + consumed_[g] + lost_[g]) return false;
    return true;
}

std::vector<int> Settlement::take_object_changes() {
    std::vector<int> out;
    out.swap(object_changes_);
    return out;
}

uint64_t valley_fingerprint(const Valley& v) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint8_t b) { h = (h ^ b) * 1099511628211ull; };
    for (int k = 0; k < 4; ++k) { mix(static_cast<uint8_t>(v.w >> (8 * k))); mix(static_cast<uint8_t>(v.h >> (8 * k))); }
    for (size_t i = 0; i < v.ground.size(); ++i) mix(v.ground[i]);
    for (size_t i = 0; i < v.objects.size(); ++i) mix(v.objects[i]);
    return h;
}

// Trær og veikart på nytt fra dalen: trærne som stod der da bygda ble grunnlagt (felte trær kommer tilbake),
// ryddet under byggene; bygg stenger, ferdige broer er vei. Folk og stokker som havner på stengte ruter, flyttes.
void Settlement::rebase_valley() {
    const Valley& v = *v_;
    objects_ = v.objects.size() == static_cast<size_t>(v.w) * v.h ? v.objects : Grid<uint8_t>(v.w, v.h, 0);
    rebuild_young();   // v0.95: stubbene på nye trær slippes i forest_day
    for (const Building& b : buildings_) {
        if (b.state == BuildingState::Removed) continue;
        if (b.state == BuildingState::Done)
            for (int yy = b.y; yy < b.y + b.h; ++yy)
                for (int xx = b.x; xx < b.x + b.w; ++xx)
                    if (b.covers(xx, yy)) objects_(xx, yy) = 0;
    }
    cost_ = sots::build_cost(v, objects_, p_.cost);
    float min_cost = kImpassable;
    for (size_t i = 0; i < cost_.size(); ++i) min_cost = std::min(min_cost, cost_[i]);
    min_cost_ = min_cost;
    for (size_t i = 0; i < track_.size(); ++i) {   // M60: stier og veier blir liggende
        if (track_[i] == kTrackNone && wear_[i] == 0) continue;
        if (track_[i] == kTrackRoad) objects_[i] = 0;
        cost_[i] = ground_cost(i);
        min_cost_ = std::min(min_cost_, p_.track_min_cost);
    }
    for (const Building& b : buildings_) {
        if (b.state == BuildingState::Removed) continue;
        const BuildingType& t = types_[b.type];
        if (t.walkable) continue;
        for (int yy = b.y; yy < b.y + b.h; ++yy)
            for (int xx = b.x; xx < b.x + b.w; ++xx) {
                if (occupied_(xx, yy) != b.id) continue;
                if (!t.bridge) cost_(xx, yy) = kImpassable;
                else if (b.state == BuildingState::Done) cost_(xx, yy) = std::max(p_.cost.base, min_cost_);
            }
    }
    relabel_regions();
    displace_agents(home_region_);
    for (const Building& b : buildings_)
        if (b.state != BuildingState::Removed && !types_[b.type].walkable && !types_[b.type].bridge)
            displace_ground(b.x, b.y, b.w, b.h, home_region_);
    object_changes_.clear();
    if (ice_) apply_ice();   // M57: kostnadskartet er bygd på nytt
    rebased_ = true;
}

void Settlement::remove_object(size_t i) {
    objects_[i] = 0;
    object_changes_.push_back(static_cast<int>(i));
    if (occupied_[i] < 0 || types_[buildings_[occupied_[i]].type].walkable) cost_[i] = tile_cost_now(i);
}

bool Settlement::place_building(int type, int x, int y, int w, int h, int options, const TileMask* mask) {
    if (mask && mask->empty()) mask = nullptr;
    if (!can_place(type, x, y, w, h, mask)) return false;
    const BuildingType& t = types_[type];
    Building b;
    b.id = static_cast<int>(buildings_.size());
    b.type = type;
    b.x = x;
    b.y = y;
    b.w = w < 0 ? t.w : w;
    b.h = h < 0 ? t.h : h;
    if (mask) b.mask = normalize_mask(b.w, b.h, *mask);   // v0.68
    // v0.69: påbygg får byggets valg. v1.14.2: spilleren kan be om et eget bygg, eller om en større åker
    const bool alone_ok = t.size_ok(b.w, b.h);
    const bool wish = options >= 0;
    if (!(wish && (options & kPlaceSeparate) && alone_ok))
        b.extends = extension_target(type, x, y, b.w, b.h, mask, !alone_ok || (wish && (options & kPlaceJoin)));
    apply_options(b, b.extends >= 0 ? buildings_[b.extends].options() : options);   // M25
    bool trees = false;
    // Hele fotavtrykket ligger i ett område (plasseringsregelen); steinblokker (steinbrudd) har ingen region
    int region = -1;
    for (int yy = y; yy < y + b.h && region < 0; ++yy)
        for (int xx = x; xx < x + b.w && region < 0; ++xx)
            if (b.covers(xx, yy)) region = regions_(xx, yy);
    for (int yy = y; yy < y + b.h; ++yy)
        for (int xx = x; xx < x + b.w; ++xx) {
            if (!b.covers(xx, yy)) continue;
            size_t i = static_cast<size_t>(yy) * v_->w + xx;
            if (track_[i] != kTrackNone && track_[i] != kTrackRoad) set_track(static_cast<int>(i), kTrackNone);   // M60
            wear_[i] = 0;
            occupied_[i] = b.id;
            trees = trees || is_tree(objects_[i]) || object_kind(objects_[i]) == kOBoulder;
            if (!t.walkable && !t.bridge) {   // M13: brotomta beholder vannet (ferdig bro blir vei)
                cost_[i] = kImpassable;
                regions_[i] = -1;
            }
        }
    if (cost_timber(b) == 0 && work_of(b) == 0 && !trees) b.state = BuildingState::Done;
    if (t.field) {
        b.field.assign(static_cast<size_t>(b.w) * b.h, FieldTile::Fallow);
        for (size_t k = 0; k < b.field.size(); ++k)
            if (!b.covers(b.x + static_cast<int>(k) % b.w, b.y + static_cast<int>(k) / b.w)) b.field[k] = FieldTile::None;
        b.sow_day.assign(b.field.size(), 0);
        b.reserved_tile.assign(b.field.size(), 0);
        b.frost_day = field_frost_day(type, x, y, b.w, b.h);
        b.crop = crop_of_good(t.field_crop);   // M74
        b.stack_good = t.crop_good();
        b.crop_year = static_cast<int>(tick_ / kTicksPerYear) - (day_of_year() < sow_start_day());
    }
    if (t.quarry) b.quarry_richness = std::min(1.f, quarry_stone(type, x, y));
    if (t.fishery) {   // M14
        const FishingWater f = fishing_water(type, x, y, b.w, b.h);
        b.fish_richness = std::min(1.f, f.richness);
        b.game_base = b.fish_richness;   // M29
        b.fish_sea = f.sea;
    }
    if (t.mill) b.mill_power = t.mill_water ? mill_power(type, x, y, b.w, b.h) : p_.mill_power_ref;   // M26, M28
    b.mill_in_good = t.mill_in;   // M31
    b.mill_out_good = t.mill_out;   // M65
    buildings_.push_back(b);
    if (!t.walkable && !t.bridge) {
        displace_agents(region);
        displace_ground(x, y, b.w, b.h);
    }
    if (buildings_.back().extends >= 0 && buildings_.back().state == BuildingState::Done) merge_extension(buildings_.back());
    return true;
}

// Eldre lagringer: kornlåve og stabbur var gåbare. Fotavtrykket stenges, og folk og varer flyttes ut.
void Settlement::block_footprints() {
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (t.walkable || t.bridge) continue;
        bool changed = false;
        for (int yy = b.y; yy < b.y + b.h; ++yy)
            for (int xx = b.x; xx < b.x + b.w; ++xx) {
                const size_t i = static_cast<size_t>(yy) * v_->w + xx;
                if (occupied_[i] != b.id || std::isinf(cost_[i])) continue;
                cost_[i] = kImpassable;
                regions_[i] = -1;
                changed = true;
            }
        if (!changed) continue;
        int region = -1;
        for (int yy = b.y - 1; yy <= b.y + b.h && region < 0; ++yy)
            for (int xx = b.x - 1; xx <= b.x + b.w && region < 0; ++xx)
                if (regions_.inside(xx, yy) && regions_(xx, yy) >= 0) region = regions_(xx, yy);
        displace_agents(region);
        displace_ground(b.x, b.y, b.w, b.h, region);
    }
}

void Settlement::displace_agents(int region) {
    for (Agent& a : agents_) {
        int ax = static_cast<int>(std::floor(a.x)), ay = static_cast<int>(std::floor(a.y));
        if (a.state == AgentState::Dead || passable(ax, ay)) continue;
        bool moved = false;
        // Først en rute i samme område som bygget, ellers hvilken som helst framkommelig
        for (int pass = 0; pass < 2 && !moved; ++pass)
            for (int r = 1; r <= 20 && !moved; ++r)
                for (int y = ay - r; y <= ay + r && !moved; ++y)
                    for (int x = ax - r; x <= ax + r; ++x) {
                        if (std::max(std::abs(x - ax), std::abs(y - ay)) != r || !passable(x, y)) continue;
                        if (pass == 0 && regions_(x, y) != region) continue;
                        a.x = x + 0.5f;
                        a.y = y + 0.5f;
                        moved = true;
                        break;
                    }
        a.path.clear();
        a.path_i = 0;
        if (a.state == AgentState::Walking) {  // stien kan gå gjennom bygget: søk på nytt
            a.state = AgentState::WaitingForPath;
            path_queue_.push_back(static_cast<int>(&a - agents_.data()));
        }
    }
}

void Settlement::displace_ground(int bx, int by, int w, int h, int region) {
    for (int yy = by; yy < by + h; ++yy)
        for (int xx = bx; xx < bx + w; ++xx) {
            auto it = ground_.find(yy * cost_.w + xx);
            if (it == ground_.end()) continue;
            const int count = it->second;
            ground_.erase(it);
            // Nærmeste framkommelige rute utenfor, ring for ring (fast rekkefølge); reservasjoner på den
            // gamle ruta frigjøres når jobben mot den avbrytes
            int dest = -1;
            for (int r = 1; r <= 40 && dest < 0; ++r)
                for (int y = yy - r; y <= yy + r && dest < 0; ++y)
                    for (int x = xx - r; x <= xx + r; ++x)
                        if (std::max(std::abs(x - xx), std::abs(y - yy)) == r && passable(x, y) &&
                            (region < 0 || regions_(x, y) == region)) {
                            dest = y * cost_.w + x;
                            break;
                        }
            if (dest < 0) dest = yy * cost_.w + xx;  // ingen plass: bli liggende (regnskapet holder)
            ground_[dest] += count;
        }
}

bool Settlement::find_start_store(int store, int& sx, int& sy) const {
    const BuildingType& t = types_[store];
    int x0 = ox_ - t.w / 2, y0 = oy_ - t.h / 2;
    // v0.96: første runde bare der ingen naturfare når lageret (et skred tok en gang all maten første vår);
    // finnes ingen slik plass innen søket, tas den nærmeste lovlige som før
    auto safe = [&](int x, int y) {
        const Hazard hz = hazard_at(x, y, t.w, t.h);
        return std::max({hz.flood, hz.avalanche, hz.surge, hz.slide, hz.rock}) <= p_.start_store_max_risk;
    };
    for (int pass = 0; pass < 2; ++pass)
    for (int r = 0; r <= p_.start_store_search; ++r)
        for (int y = y0 - r; y <= y0 + r; ++y)
            for (int x = x0 - r; x <= x0 + r; ++x) {
                if (std::max(std::abs(x - x0), std::abs(y - y0)) != r || !can_place(store, x, y)) continue;
                if (pass == 0 && !safe(x, y)) continue;
                sx = x;
                sy = y;
                return true;
            }
    return false;
}

bool Settlement::place_start_store() {
    const int store = type_index("lager");
    int x = 0, y = 0;
    if (store < 0 || !find_start_store(store, x, y)) return false;
    const BuildingType& t = types_[store];
    // Startlageret ryddes ved oppstart (uten stokker) og er ferdig fra første tick
    for (int yy = y; yy < y + t.h; ++yy)
        for (int xx = x; xx < x + t.w; ++xx) {
            size_t i = static_cast<size_t>(yy) * v_->w + xx;
            if (objects_[i] != 0) remove_object(i);
        }
    place_building(store, x, y);
    Building& b = buildings_.back();
    b.state = BuildingState::Done;
    b.stock = p_.start_goods;
    return true;
}

void Settlement::command_all_go(int x, int y) { commands_.push_back({CommandKind::AllGo, x, y, 0}); }
void Settlement::command_place(int type, int x, int y, int w, int h, int options, TileMask mask) {
    commands_.push_back({CommandKind::Place, type, x, y, w, h, options, std::move(mask)});
}
void Settlement::command_set_workers(int building, int n) { commands_.push_back({CommandKind::SetWorkers, building, n, 0}); }

void Settlement::set_idle(Agent& a) {
    a.state = AgentState::Idle;
    a.path.clear();
    a.path_i = 0;
    a.wait = rng_.integers(p_.idle_min, p_.idle_max);
}

void Settlement::update_idle(int id) {
    Agent& a = agents_[id];
    if (a.wait > 0 && !needs_urgent(id) && !(fires_ > 0 && can_work(id))) { --a.wait; return; }   // M47: brann!
    // M47: brann går foran alt for voksne som ikke bærer noe og ikke fryser eller sulter hardt
    if (fires_ > 0 && can_work(id) && a.carry == 0 && !needs_urgent(id) && job_fight_fire(id)) return;
    // Behov først (alle aldre), så ser arbeidsføre etter jobb før de vandrer
    if (job_needs(id)) return;
    if (a.carry == 0 && !departures_.empty() && job_depart(id)) return;   // M72
    // Den som ikke lenger kan arbeide (for gammel) leverer det hun bærer før hun går ledig
    if (!can_work(id) && a.carry > 0 && job_deliver(id)) return;
    // M23: følg den døde til graven (alle aldre)
    if (a.carry == 0 && job_mourn(id)) return;
    if ((can_work(id) || summer_help(id)) && (!founders_.people[id].kaar || workplace_[id] >= 0) && choose_job(id)) {   // M54: kår
        // v0.94: rekker ikke varmen turen, slippes jobben: hun varmer seg først, eller blir hjemme (full varme)
        if (a.carry == 0 && trip_too_cold(id)) {
            release_job(a);
            a.job = Job{};
            set_idle(a);
            if (needs_[id].warmth < p_.warm_up_done - 0.05f) job_warm_up(id);
        } else if (a.carry == 0 && trip_too_hungry(id)) {   // M63: spis først og ta med niste, ellers er det for langt
            const JobKind k = a.job.kind;
            const int target = a.job.target, meals = k == JobKind::BuildRoad ? p_.pack_meals_road : p_.pack_meals;
            release_job(a);
            a.job = Job{};
            set_idle(a);
            if (needs_[id].hunger < p_.eat_early_min && needs_[id].packed >= meals) {
                if (target >= 0 && (k == JobKind::BuildRoad || k == JobKind::Fell || k == JobKind::PickupGround))
                    unreachable_tiles_[target] = tick_ + p_.unreachable_ticks;
            } else if (job_eat(id)) {
                a.job.amount = meals;
            }
        }
        return;
    }
    const Household& h = founders_.households[founders_.people[id].household];
    int hx = h.home_x, hy = h.home_y, rmin = p_.wander_min, rmax = p_.wander_max;
    if (workplace_[id] >= 0) {  // tømmerhogger uten noe å gjøre: vent nær bua
        const Building& b = buildings_[workplace_[id]];
        hx = b.x + b.w / 2;
        hy = b.y + b.h / 2;
        rmin = 3;
        rmax = 12;
    }
    int region = region_at(a.x, a.y);
    for (int t = 0; t < p_.target_tries; ++t) {
        double ang = rng_.uniform() * 6.283185307179586;
        int r = rng_.integers(rmin, rmax);
        int x = hx + static_cast<int>(std::lround(r * std::cos(ang)));
        int y = hy + static_cast<int>(std::lround(r * std::sin(ang)));
        if (!passable(x, y) || regions_(x, y) != region) continue;
        a.tx = x;
        a.ty = y;
        a.state = AgentState::WaitingForPath;
        path_queue_.push_back(id);
        return;
    }
    a.wait = rng_.integers(p_.idle_min, p_.idle_max);
}

void Settlement::move(int id) {
    Agent& a = agents_[id];
    float remaining = p_.speed * (has_trait(id, t_enduring_) ? p_.enduring_speed : 1.f) *
                      (a.job.kind == JobKind::Market && a.job.vehicle != kVehicleNone ? p_.market_ride : 1.f);   // M32: utholdende
    if (a.job.vehicle != kVehicleNone) remaining *= horse_speed();   // M73: dyp snø
    const bool heavy = a.carry > 0 && (a.job.vehicle == kVehicleCart || a.job.vehicle == kVehicleLead) && is_heavy(a.carry_good);
    const float x0 = a.x, y0 = a.y;   // livshistorie: strekningen telles etterpå
    while (remaining > 0 && a.path_i < a.path.size()) {
        int ix = static_cast<int>(std::floor(a.x)), iy = static_cast<int>(std::floor(a.y));
        float c = cost_.inside(ix, iy) && !std::isinf(cost_(ix, iy)) ? cost_(ix, iy) : 1.f;
        if (heavy && track_.inside(ix, iy) && road_comp_at(ix, iy) < 0) c /= p_.heavy_offroad;   // M73: det siste stykket bæres
        int wp = a.path[a.path_i];
        if (std::isinf(cost_[wp])) {  // stien er stengt (nytt bygg): søk ny vei til samme mål
            a.path.clear();
            a.path_i = 0;
            a.state = AgentState::WaitingForPath;
            path_queue_.push_back(id);
            return;
        }
        float wx = wp % cost_.w + 0.5f, wy = wp / cost_.w + 0.5f;
        float dx = wx - a.x, dy = wy - a.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        float reach = remaining / c;
        if (reach >= dist) {
            a.x = wx;
            a.y = wy;
            remaining -= dist * c;
            ++a.path_i;
            if (a.job.kind != JobKind::None) tread(wp);   // M60: stier dannes der folk går på jobb
        } else {
            a.x += dx / dist * reach;
            a.y += dy / dist * reach;
            remaining = 0;
        }
    }
    logs_[id].walked += std::sqrt((a.x - x0) * (a.x - x0) + (a.y - y0) * (a.y - y0));
    if (a.path_i >= a.path.size()) {
        if (a.job.kind != JobKind::None) arrive(id);
        else set_idle(a);
    }
}

void Settlement::life(int id, LifeKind k, int a) {
    if (id < 0 || id >= static_cast<int>(logs_.size())) return;
    logs_[id].events.push_back({tick_, k, a});
}

void Settlement::count_carry() {
    carry_prev_.resize(agents_.size(), 0);
    carry_good_prev_.resize(agents_.size(), Good::Timber);
    for (size_t id = 0; id < agents_.size(); ++id) {
        const Agent& a = agents_[id];
        const int before = a.carry_good == carry_good_prev_[id] ? carry_prev_[id] : 0;
        if (a.carry > before) logs_[id].carried[gi(a.carry_good)] += a.carry - before;
        carry_prev_[id] = a.carry;
        carry_good_prev_[id] = a.carry_good;
    }
}

// M63: treet eller stokken er nær i luftlinje, men på andre siden av elva: en stokk er ikke verdt en lang omvei (folk frøs og
// sultet på slike turer om vinteren). Gjelder bare på vei ut fra arbeidsplassen eller bygda, aldri på vei tilbake.
bool Settlement::long_detour(int id, int path_tiles) const {
    if (path_tiles <= p_.detour_min) return false;
    const Agent& a = agents_[id];
    const Job& j = a.job;
    const bool log = j.kind == JobKind::FetchTimber && j.stage == 0 && j.building < 0;
    if ((j.kind != JobKind::Fell && j.kind != JobKind::PickupGround && !log) || j.target < 0) return false;
    const int tx = j.target % cost_.w, ty = j.target / cost_.w;
    float cx = static_cast<float>(ox_), cy = static_cast<float>(oy_);
    if (workplace_[id] >= 0) {
        const Building& b = buildings_[workplace_[id]];
        cx = b.x + b.w * 0.5f;
        cy = b.y + b.h * 0.5f;
    }
    auto dist = [](float x0, float y0, float x1, float y1) { return std::max(std::fabs(x1 - x0), std::fabs(y1 - y0)); };
    if (dist(a.x, a.y, cx, cy) > dist(tx + 0.5f, ty + 0.5f, cx, cy)) return false;
    return path_tiles > p_.detour_factor * std::max(5.f, dist(a.x, a.y, tx + 0.5f, ty + 0.5f));
}

// Naboene til treet ligger på samme side av elva: merk dem også, så de ikke prøves ett og ett
void Settlement::skip_detour(int tile) {
    const int tx = tile % cost_.w, ty = tile / cost_.w;
    for (int y = std::max(0, ty - 6); y <= std::min(cost_.h - 1, ty + 6); ++y)
        for (int x = std::max(0, tx - 6); x <= std::min(cost_.w - 1, tx + 6); ++x) {
            const int i = y * cost_.w + x;
            if (is_tree(objects_[i]) || ground_.count(i)) unreachable_tiles_[i] = tick_ + p_.unreachable_ticks;
        }
}

void Settlement::process_paths() {
    int budget = p_.path_budget;
    while (budget > 0) {
        if (active_search_ < 0) {
            if (path_queue_.empty()) return;
            int id = path_queue_.front();
            path_queue_.pop_front();
            Agent& a = agents_[id];
            if (a.state != AgentState::WaitingForPath) continue;
            // Mål i et annet område (eller uframkommelig) kan ikke nås: ikke søk
            if (!passable(a.tx, a.ty) || regions_(a.tx, a.ty) != region_at(a.x, a.y)) {
                if (a.job.kind != JobKind::None && region_at(a.x, a.y) == home_region_) job_failed(id);
                else {  // en nybygger utenfor bygdas område merker ingenting for de andre
                    if (a.job.kind == JobKind::Eat || a.job.kind == JobKind::WarmUp) a.need_cooldown = p_.need_retry_ticks;
                    release_job(a);
                    set_idle(a);
                }
                continue;
            }
            // M73: veiarbeid langt ute (og hjem derfra) trenger et langt søk, ellers stanser veien 200–300 ruter fra bygda
            const JobKind k = a.job.kind;
            const bool lang = k == JobKind::None || k == JobKind::BuildRoad || k == JobKind::Eat || k == JobKind::WarmUp;
            pf_->begin(static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y)), a.tx, a.ty,
                       lang ? p_.max_expansions : p_.job_max_expansions);
            active_search_ = id;
        }
        Agent& a = agents_[active_search_];
        Pathfinder::Status st = pf_->run(budget);
        if (st == Pathfinder::Status::Running) return;  // fortsetter neste tick
        int id = active_search_;
        active_search_ = -1;
        if (st == Pathfinder::Status::Found && long_detour(id, static_cast<int>(pf_->path().size()))) {   // M63
            skip_detour(a.job.target);
            job_failed(id);
        } else if (const TripCheck c = st == Pathfinder::Status::Found ? check_path(id, static_cast<int>(pf_->path().size())) : TripCheck::Ok;
                   c != TripCheck::Ok) {   // v1.05: omveien er for lang for maten eller varmen
            if (c == TripCheck::Never) {
                job_failed(id);
            } else {
                const bool cold_first = needs_[id].warmth < p_.warm_up_done - 0.05f && cold() > 0;
                release_job(a);
                a.job = Job{};
                set_idle(a);
                if (!(cold_first && job_warm_up(id)) && job_eat(id)) a.job.amount = p_.pack_meals;
            }
        } else if (st == Pathfinder::Status::Found && pf_->path().size() > 1) {
            a.path = pf_->path();
            if (a.path.size() > 30 && a.job.kind != JobKind::Eat && a.job.kind != JobKind::WarmUp) {   // v1.05: huskes til hun er hjemme
                const float dx = a.tx + 0.5f - a.x, dy = a.ty + 0.5f - a.y;
                a.detour = std::clamp(a.path.size() / std::max(5.f, std::sqrt(dx * dx + dy * dy)), 1.f, p_.detour_max);
            }
            a.path_i = 1;
            a.state = AgentState::Walking;
        } else if (st == Pathfinder::Status::Found) {  // står allerede på målet
            a.path.clear();
            a.path_i = 0;
            if (a.job.kind != JobKind::None) arrive(id);
            else set_idle(a);
        } else if (a.job.kind != JobKind::None) {
            job_failed(id);
        } else {
            set_idle(a);
        }
    }
}

void Settlement::apply_command(const Command& c) {
    switch (c.kind) {
        case CommandKind::Place:   // M23: gravplassen legges ut av bygda selv
            if (c.a >= 0 && c.a < static_cast<int>(types_.size()) && !types_[c.a].auto_place)
                place_building(c.a, c.b, c.c, c.d, c.e, c.f, c.mask.empty() ? nullptr : &c.mask);
            return;
        case CommandKind::Demolish: demolish(c.a); return;
        case CommandKind::BuyCow: buy_cow(c.a); return;   // M21
        case CommandKind::SetTrade: set_trade(c.a, c.b, c.c); return;   // M39
        case CommandKind::BuildRoad: build_road(c.tiles); return;       // M61
        case CommandKind::RoadOut: order_road_out(c.a, c.b, c.tiles); return;   // M73
        case CommandKind::RemoveRoad: remove_road(c.a, c.b, c.c, c.d); return;
        case CommandKind::SetPartner:                                  // M62
            if (c.a >= 0 && c.a < static_cast<int>(links_.size()))
                (links_[c.a].sea ? partner_sea_ : partner_land_) = links_[c.a].town;
            return;
        case CommandKind::AnswerOrder: answer_order(c.a, c.b != 0); return;   // v1.06
        case CommandKind::AnswerAsk:                                   // M72
            for (NeighbourAsk& a : asks_)
                if (a.id == c.a && !a.accepted) {
                    if (c.b != 0) a.accepted = true;
                    else a.until = -1;                                 // nei: mingle fører det ved neste møte
                }
            return;
        case CommandKind::AskHelp:
            if (help_problem(c.a) == 0) ask_place_ = c.a;
            return;
        case CommandKind::SetSteward: set_steward(c.a); return;        // M63
        case CommandKind::SetPolicy: set_policy(c.a); return;           // M40
        case CommandKind::SetHorseOrder: horse_order_ = std::clamp(c.a, 0, 20); return;   // M42
        case CommandKind::Refit: refit(c.a, c.b); return;   // v0.86
        case CommandKind::SetCrop: set_crop(c.a, c.b); return;   // M74
        case CommandKind::DecideCase:   // M76
            if (case_kind_ != kCaseNone && c.a >= 0 && c.a <= kCaseB) case_choice_ = c.a;
            return;
        case CommandKind::SetFloat:   // M56
            if (c.a >= 0 && c.a < static_cast<int>(buildings_.size()) && types_[buildings_[c.a].type].floats)
                buildings_[c.a].float_logs = c.b != 0;
            return;
        case CommandKind::CancelRefit:
            if (c.a >= 0 && c.a < static_cast<int>(buildings_.size())) cancel_refit(buildings_[c.a]);
            return;
        case CommandKind::SetPriority:   // M24
            if (c.a >= 0 && c.a < kWorkKinds && c.b >= kPriorityOff && c.b <= kPriorityHigh)
                work_priority_[c.a] = static_cast<uint8_t>(c.b);
            return;
        case CommandKind::SetWorkers:
            if (c.a >= 0 && c.a < static_cast<int>(buildings_.size()))
                buildings_[c.a].workers_wanted = std::clamp(c.b, 0, slots_of(buildings_[c.a]));
            return;
        case CommandKind::AllGo: break;
    }
    active_search_ = -1;
    path_queue_.clear();
    for (size_t id = 0; id < agents_.size(); ++id) {
        Agent& a = agents_[id];
        if (a.state == AgentState::Dead) continue;
        release_job(a);
        a.path.clear();
        a.path_i = 0;
        a.tx = c.a;
        a.ty = c.b;
        a.state = AgentState::WaitingForPath;
        path_queue_.push_back(static_cast<int>(id));
    }
}

bool Settlement::apply_commands() {
    if (commands_.empty()) return false;
    for (const Command& c : commands_) apply_command(c);
    commands_.clear();
    return true;
}

void Settlement::step() {
    apply_commands();
    if (tick_ % 8 == 0) remains_tick();   // v1.05
    graveyard_tick();   // M23: trengs en (ny) gravplass, legges den ut straks (trygt her, utenfor alle løkker)
    if (day_of_year() != last_day_) {
        last_day_ = day_of_year();
        new_day();
    }
    births_tick();
    burn_tick();
    fire_tick();   // M47
    float_tick();  // M56
    drover_tick(); // M73
    kiln_tick();   // M49
    update_needs();
    if (tick_ % p_.assign_interval == 0) assign_workers();
    for (size_t id = 0; id < agents_.size(); ++id) {
        Agent& a = agents_[id];
        const int i = static_cast<int>(id);
        if (a.state == AgentState::Idle) update_idle(i);
        else if (a.state == AgentState::Walking) {
            // Vandring avbrytes når hun trenger mat eller varme (v0.94: også veien til en gravferd)
            if ((a.job.kind == JobKind::None || a.job.kind == JobKind::Mourn) && needs_urgent(i)) {
                if (a.job.kind == JobKind::Mourn) needs_[id].mourn_for = -1;
                a.job = Job{};
                set_idle(a);
                a.wait = 0;
            } else {
                move(i);
            }
        } else if (a.state == AgentState::Working) {
            // M15: humøret endrer tempoet i arbeid (ikke å spise eller varme seg). Trist: hver mood_sad_every-te
            // tick teller ikke; glad: hver mood_happy_every-te tick teller dobbelt. Egne mønstre, så «flink med
            // hendene» ((tick + id) % handy_every) ikke kanselleres.
            const bool paced = a.job.kind != JobKind::WarmUp && a.job.kind != JobKind::Eat;
            // M28: jernverktøy – hver tool_every-te tick teller dobbelt (eget mønster)
            const bool tool_extra = paced && tools_on_ && a.job.kind != JobKind::Mourn && (tick_ + i + 3) % (fine_tools_ ? p_.tool_fine_every : p_.tool_every) == 0;   // M65
            const float mood = needs_[id].mood;
            const bool sad_skip = paced && mood < p_.mood_sad - 0.005f && (tick_ + i + 2) % p_.mood_sad_every == 0 &&
                                  !has_trait(static_cast<int>(i), t_stubborn_);   // den trassige gir ikke opp
            const bool happy_extra = paced && mood >= p_.mood_happy - 0.005f && (tick_ + i + 1) % p_.mood_happy_every == 0;
            // M40: dugnad – bygging, reparasjon og rydding går raskere (eget mønster)
            const bool dugnad_extra = has_policy(Policy::Dugnad) && (tick_ + i + 5) % p_.dugnad_every == 0 &&
                                      (a.job.kind == JobKind::Build || a.job.kind == JobKind::Repair || a.job.kind == JobKind::Clear);
            const bool skilled_extra = paced && skill_extra(i, a.job.kind);   // M53: øvd arbeid går raskere
            if (sad_skip) {
                // hun står og henger med hodet
            } else if (a.job.kind == JobKind::Build) {
                build_tick(i);
                if (happy_extra && a.state == AgentState::Working && a.job.kind == JobKind::Build) build_tick(i);
                if (tool_extra && a.state == AgentState::Working && a.job.kind == JobKind::Build) build_tick(i);
                if (dugnad_extra && a.state == AgentState::Working && a.job.kind == JobKind::Build) build_tick(i);
                if (skilled_extra && a.state == AgentState::Working && a.job.kind == JobKind::Build) build_tick(i);
            } else if (a.job.kind == JobKind::WarmUp) {
                if (needs_[id].warmth >= p_.warm_up_done || cold() <= 0 || (fires_ > 0 && can_work(id) && needs_[id].warmth > p_.warm_up_at + 0.2f) ||   // M47
                    !house_warm(buildings_[a.job.dest_building]))   // v0.94: huset hun varmer seg i
                    end_job(i);
            } else if (a.job.kind == JobKind::Mourn && needs_urgent(i)) {
                // v0.94: følget går fra graven for å spise eller varme seg (før frøs de i hjel mens de ventet)
                needs_[id].mourn_for = -1;
                a.job = Job{};
                set_idle(a);
                a.wait = 0;
            } else if (a.job.kind == JobKind::Grind && types_[buildings_[a.job.building].type].mill_tended && needs_urgent(i)) {
                // M49: kølbrenneren går fra mila for å spise eller varme seg; mila brenner videre uten tilsyn
                release_job(a);
                set_idle(a);
                a.wait = 0;
            } else {
                a.job.ticks_left -= 1 + (happy_extra ? 1 : 0) + (tool_extra ? 1 : 0) + (dugnad_extra ? 1 : 0) +
                                    (skilled_extra ? 1 : 0);   // aldri dobbelt finish_work
                if (a.job.ticks_left <= 0) finish_work(i);
            }
        }
    }
    process_paths();
    count_carry();   // livshistorie
    chronicle_collect();   // M50
    ++tick_;
}

Calendar Settlement::calendar() const {
    int64_t in_year = tick_ % kTicksPerYear;
    return {static_cast<int>(in_year * 365 / kTicksPerYear), static_cast<int>(tick_ / kTicksPerYear)};
}

int Settlement::person_at(float x, float y, float radius) const {
    int best = -1;
    float best_d = radius * radius;
    for (size_t id = 0; id < agents_.size(); ++id) {
        if (agents_[id].state == AgentState::Dead) continue;
        float dx = agents_[id].x - x, dy = agents_[id].y - y, d = dx * dx + dy * dy;
        if (d <= best_d && (best < 0 || d < best_d)) { best = static_cast<int>(id); best_d = d; }
    }
    return best;
}

const char* work_kind_name(WorkKind w) {
    static const char* names[] = {"Burials", "Firewood to the houses", "Grain from the fields", "Hay from the hesjes", "Building materials",
                                  "Building", "Maintenance", "Clearing", "Goods to store"};
    static_assert(sizeof(names) / sizeof(names[0]) == kWorkKinds, "ett navn per slag");
    const int i = static_cast<int>(w);
    return i >= 0 && i < kWorkKinds ? names[i] : "";
}

void Settlement::command_set_priority(WorkKind w, int priority) {
    commands_.push_back({CommandKind::SetPriority, static_cast<int>(w), priority, 0});
}

uint64_t Settlement::state_hash() const {
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&](const void* p, size_t n) {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; }
    };
    mix(&tick_, sizeof tick_);
    mix(&home_region_, sizeof home_region_);   // M13: bro endrer bygdas område
    mix(work_priority_.data(), work_priority_.size());   // M24
    mix(&tools_on_, sizeof tools_on_);   // M28
    mix(&fine_tools_, sizeof fine_tools_);   // M65
    mix(&shoe_wear_acc_, sizeof shoe_wear_acc_);
    if (track_.size()) mix(track_.d.data(), track_.size());   // M60
    if (wear_.size()) mix(wear_.d.data(), wear_.size() * sizeof(uint16_t));
    for (const auto& [i, t] : road_plan_) { mix(&i, sizeof i); mix(&t, sizeof t); }   // M61
    mix(&partner_land_, sizeof partner_land_); mix(&partner_sea_, sizeof partner_sea_);   // M62
    mix(&market_next_, sizeof market_next_);
    mix(&steward_, sizeof steward_); mix(&steward_profile_, sizeof steward_profile_);   // M63
    for (int d : steward_failed_) mix(&d, sizeof d);
    for (const auto& [t, m] : village_markets_) {
        mix(&t, sizeof t); mix(&m.alive, sizeof m.alive); mix(&m.wants, sizeof m.wants); mix(&m.makes, sizeof m.makes);
        mix(m.stock.data(), sizeof m.stock); mix(m.demand.data(), sizeof m.demand);
    }
    for (const auto& [i, t] : town_visits_) { mix(&i, sizeof i); mix(&t, sizeof t); }
    mix(&tool_wear_acc_, sizeof tool_wear_acc_);
    mix(&clothes_on_, sizeof clothes_on_);   // M30
    mix(&clothes_wear_acc_, sizeof clothes_wear_acc_);
    for (const Corpse& c : corpses_) {   // M23
        mix(&c.person, sizeof c.person); mix(&c.x, sizeof c.x); mix(&c.y, sizeof c.y); mix(&c.state, sizeof c.state);
        mix(&c.rot, sizeof c.rot); mix(&c.carrier, sizeof c.carrier); mix(&c.grave, sizeof c.grave);
    }
    if (explored_.size()) mix(&explored_[0], explored_.size());   // M22: kjent-kartet
    if (!deposit_found_.empty()) mix(deposit_found_.data(), deposit_found_.size());   // M33
    mix(&hunt_meat_count_, sizeof hunt_meat_count_);   // M35
    mix(&neighbour_dirs_, sizeof neighbour_dirs_); mix(&neighbours_explored_, sizeof neighbours_explored_);   // M37
    mix(trade_mode_.data(), sizeof trade_mode_); mix(trade_level_.data(), sizeof trade_level_);   // M39
    mix(&trade_credit_, sizeof trade_credit_); mix(&trade_relation_, sizeof trade_relation_); mix(&trade_visits_, sizeof trade_visits_);
    mix(&policy_, sizeof policy_);   // M40
    {   // M76
        mix(&policy2_, sizeof policy2_);
        const int32_t cs[] = {case_kind_, case_choice_, case_a_, case_b_, case_losers_until_, case_house_, case_sibling_,
                              case_road_days_, case_road_town_, case_road_only_, case_rumour_};
        mix(cs, sizeof cs);
        mix(case_effect_.data(), sizeof case_effect_); mix(case_until_.data(), sizeof case_until_);
        for (int h : case_losers_) mix(&h, sizeof h);
        for (const GrainLoan& l : loans_) { const int32_t v[] = {l.place, l.amount, l.sent, l.due, l.promised, l.late}; mix(v, sizeof v); }
        const uint64_t cr = case_rng_.raw_state();
        mix(&cr, sizeof cr);
    }
    mix(&horse_order_, sizeof horse_order_);   // M42
    mix(&daughters_sent_, sizeof daughters_sent_);   // M46
    for (const Goal& g : goals_) { mix(&g.kind, sizeof g.kind); mix(&g.target, sizeof g.target); mix(&g.done, sizeof g.done); }
    mix(&boat_trips_, sizeof boat_trips_); mix(&bank_found_, sizeof bank_found_); mix(&skrei_year_, sizeof skrei_year_);   // M34
    // M10: vær
    const uint64_t wr = weather_rng_.raw_state();
    mix(&wr, sizeof wr);
    mix(&weather_, sizeof weather_);
    mix(&dry_streak_, sizeof dry_streak_);
    mix(&wet_streak_, sizeof wet_streak_);
    mix(&wetness_, sizeof wetness_);
    mix(&snow_cm_, sizeof snow_cm_);   // v0.56
    mix(&swe_, sizeof swe_);           // M73
    for (const Trip& t : trips_) {
        mix(&t.id, sizeof t.id); mix(&t.town, sizeof t.town); mix(t.load.data(), sizeof t.load);
        const int32_t team[] = {t.carts, t.packs, t.sleds, t.leads};
        mix(team, sizeof team);
    }
    mix(&heavy_warned_, sizeof heavy_warned_);
    {
        const int32_t ro[] = {road_out_.town, road_out_.crew, road_out_.built, road_out_.paid, static_cast<int32_t>(road_out_.cells.size())};
        mix(ro, sizeof ro);
        mix(&road_out_.done, sizeof road_out_.done);
        for (int c : road_built_out_) mix(&c, sizeof c);
    }
    for (int b : animal_orders_) mix(&b, sizeof b);
    for (int b : drove_.barns) mix(&b, sizeof b);
    if (!animal_orders_.empty() || !drove_.barns.empty()) { mix(&animals_due_, sizeof animals_due_); mix(&drove_.progress, sizeof drove_.progress); }
    for (const ShipPlan& s : ships_) { mix(&s.place, sizeof s.place); mix(s.goods.data(), sizeof s.goods); }
    for (const Dropped& d : dropped_) { mix(&d.tile, sizeof d.tile); mix(d.load.data(), sizeof d.load); }
    for (const Agent& a : agents_) {
        mix(&a.x, sizeof a.x);
        mix(&a.y, sizeof a.y);
        mix(&a.state, sizeof a.state);
        mix(&a.tx, sizeof a.tx);
        mix(&a.ty, sizeof a.ty);
        mix(&a.carry, sizeof a.carry);
        mix(&a.carry_good, sizeof a.carry_good);
        mix(&a.job.kind, sizeof a.job.kind);
        mix(&a.job.target, sizeof a.job.target);
        mix(&a.job.dest_building, sizeof a.job.dest_building);
        mix(&a.job.building, sizeof a.job.building);
        mix(&a.job.stage, sizeof a.job.stage);
        mix(&a.job.ticks_left, sizeof a.job.ticks_left);
        mix(&a.job.amount, sizeof a.job.amount);
        mix(&a.job.good, sizeof a.job.good);
        mix(&a.job.vehicle, sizeof a.job.vehicle);   // M61
        mix(&a.job.team, sizeof a.job.team);
        mix(&a.need_cooldown, sizeof a.need_cooldown);
        mix(&a.detour, sizeof a.detour);   // v1.05
    }
    for (const Needs& n : needs_) mix(&n, sizeof n);
    const size_t people = founders_.people.size();
    mix(&people, sizeof people);
    for (const Person& p : founders_.people) {
        mix(&p.pregnant_until, sizeof p.pregnant_until);
        mix(&p.pregnancy_father, sizeof p.pregnancy_father);
        mix(&p.partner, sizeof p.partner);
        mix(&p.household, sizeof p.household);
        mix(&p.childhood_hunger_ticks, sizeof p.childhood_hunger_ticks);
        mix(&p.stunted, sizeof p.stunted);
        mix(&p.school_days, sizeof p.school_days);   // M45
        mix(p.skills.data(), p.skills.size()); mix(p.skill_xp.data(), p.skill_xp.size() * 2);   // M53
        mix(&p.came_of_age, sizeof p.came_of_age);
        mix(&p.kaar, sizeof p.kaar);   // M54
        mix(&p.marks, sizeof p.marks);   // M58
        mix(&p.promised_to, sizeof p.promised_to);
        mix(&p.uid, sizeof p.uid); mix(p.kin.data(), sizeof p.kin); mix(&p.line_place, sizeof p.line_place);   // SPEK-M72
        for (int t : p.traits) mix(&t, sizeof t);
    }
    for (int w : workplace_) mix(&w, sizeof w);
    for (int t : tree_reserved_) mix(&t, sizeof t);
    for (auto& [t, c] : ground_reserved_) {
        mix(&t, sizeof t);
        mix(&c, sizeof c);
    }
    for (const Building& b : buildings_) {
        mix(&b.type, sizeof b.type);
        mix(&b.x, sizeof b.x);
        mix(&b.y, sizeof b.y);
        mix(&b.w, sizeof b.w);   // M13: størrelse (M11)
        mix(&b.h, sizeof b.h);
        mix(&b.state, sizeof b.state);
        mix(&b.timber_delivered, sizeof b.timber_delivered);
        mix(&b.work_done, sizeof b.work_done);
        mix(&b.stock, sizeof b.stock);
        mix(&b.household, sizeof b.household);
        for (int h : b.lodgers) mix(&h, sizeof h);   // M21
        for (int w : b.workers) mix(&w, sizeof w);
        // M5: ønsket antall, reservasjoner, åker og ved
        for (int v : {b.workers_wanted, b.timber_reserved, b.stock_reserved_in, b.frost_day, b.grain_stack, b.stack_reserved,
                      b.firewood, b.firewood_reserved_in, b.firewood_reserved_out, b.timber_in, b.timber_reserved_in, b.chop_reserved,
                      b.stone_delivered, b.stone_reserved, b.stone_stack, b.stone_stack_reserved, b.quarry_reserved,  // M8
                      b.cows, b.hay, b.hay_reserved_in, b.milk_ready, b.milk_reserved, b.cheese_stack,       // M9
                      b.cheese_stack_reserved, b.hungry_days, b.hay_reserved_out, b.rot_reported ? 1 : 0,     // M10
                      b.w, b.h, b.foundation ? 1 : 0, b.repairing ? 1 : 0, b.repair_reserved, b.decay_warned ? 1 : 0,   // M11
                      b.options(), b.manure, b.manure_reserved, b.fertilized, b.fertilize_reserved,   // M25
                      b.planks_delivered, b.planks_reserved,   // M27
                      b.glass, b.glass_reserved, b.stove ? 1 : 0, b.stove_reserved})   // M42
            mix(&v, sizeof v);
        mix(&b.manure_acc, sizeof b.manure_acc);
        for (int v : {static_cast<int>(b.crop), static_cast<int>(b.crop_plan), static_cast<int>(b.crop_last), b.crop_years, b.crop_year,
                      b.harvested, b.soil_told ? 1 : 0, static_cast<int>(b.stack_good)})   // M74
            mix(&v, sizeof v);
        mix(&b.soil, sizeof b.soil);
        mix(&b.dryness, sizeof b.dryness);
        mix(&b.condition, sizeof b.condition);   // M11
        mix(&b.fire, sizeof b.fire); mix(&b.fire_ticks, sizeof b.fire_ticks);   // M47
        mix(&b.rack_fish, sizeof b.rack_fish); mix(&b.rack_dry, sizeof b.rack_dry);   // M48
        mix(b.cargo_in.data(), sizeof b.cargo_in); mix(b.cargo_out.data(), sizeof b.cargo_out);   // M73
        mix(&b.mill_extra_stock, sizeof b.mill_extra_stock); mix(&b.kiln_left, sizeof b.kiln_left);   // M49
        mix(&b.kiln_idle_from, sizeof b.kiln_idle_from); mix(&b.tar, sizeof b.tar);
        { const uint8_t bt = b.boat_tarred ? 1 : 0; mix(&bt, 1); }
        mix(&b.boat_acc, sizeof b.boat_acc);
        mix(&b.farm_name, sizeof b.farm_name); mix(&b.farm_prefix, sizeof b.farm_prefix);   // M50
        mix(&b.float_logs, sizeof b.float_logs);   // M56
        mix(&b.refit, sizeof b.refit); mix(b.refit_got, sizeof b.refit_got); mix(&b.refit_done, sizeof b.refit_done);   // v0.86
        mix(&b.grazed, sizeof b.grazed);         // M12
        mix(&b.rot_acc, sizeof b.rot_acc);
        mix(&b.hay_acc, sizeof b.hay_acc);
        mix(&b.milk_acc, sizeof b.milk_acc);
        mix(&b.quarry_richness, sizeof b.quarry_richness);
        for (int f : {b.fish_stack, b.fish_stack_reserved, b.fish_reserved}) mix(&f, sizeof f);   // M14
        mix(&b.fish_richness, sizeof b.fish_richness);
        mix(&b.game_base, sizeof b.game_base);   // M29
        mix(&b.mill_in_good, sizeof b.mill_in_good);   // M31
        mix(&b.mill_out_good, sizeof b.mill_out_good);   // M65
        for (int f : {b.mill_in_stock, b.mill_in_reserved, b.grind_reserved, b.mill_stack, b.mill_stack_reserved})
            mix(&f, sizeof f);   // M26
        mix(&b.mill_power, sizeof b.mill_power);
        const uint8_t sea = b.fish_sea ? 1 : 0;
        mix(&sea, sizeof sea);
        mix(&b.spoil_acc, sizeof b.spoil_acc);
        mix(b.stock_reserved_out.data(), sizeof b.stock_reserved_out);
        mix(&b.burn_acc, sizeof b.burn_acc);
        mix(&b.last_burn_tick, sizeof b.last_burn_tick);
        mix(&b.unreachable_until, sizeof b.unreachable_until);
        if (!b.field.empty()) {
            mix(b.field.data(), b.field.size() * sizeof(FieldTile));
        if (!b.mask.empty()) mix(b.mask.data(), b.mask.size());   // v0.68
        mix(&b.extends, sizeof b.extends);   // v0.69
        mix(&b.extra, sizeof b.extra);       // M45
        mix(&b.thresh_acc, sizeof b.thresh_acc);
        const uint8_t merged = b.merged ? 1 : 0;
        mix(&merged, sizeof merged);
            mix(b.sow_day.data(), b.sow_day.size() * sizeof(int16_t));
            mix(b.reserved_tile.data(), b.reserved_tile.size());
        }
    }
    size_t events = events_.size();
    mix(&events, sizeof events);
    for (auto& [i, c] : ground_) {
        mix(&i, sizeof i);
        mix(&c, sizeof c);
    }
    mix(produced_.data(), sizeof produced_);
    mix(consumed_.data(), sizeof consumed_);
    mix(lost_.data(), sizeof lost_);
    // M7: objektendringene er bare en tegneliste for Godot (lagres ikke) – objektkartet selv er med
    mix(objects_.d.data(), objects_.d.size());
    mix(&births_year_, sizeof births_year_);
    mix(&grain_spoiled_year_, sizeof grain_spoiled_year_);
    mix(&deaths_year_, sizeof deaths_year_);
    for (int v : {loose_cows_, loose_hungry_days_, calves_year_, cows_died_year_}) mix(&v, sizeof v);   // M9
    // M16: flytting
    const uint64_t mr = migrate_rng_.raw_state();
    mix(&mr, sizeof mr);
    for (int v : {moved_in_year_, moved_out_year_}) mix(&v, sizeof v);
    const size_t households = founders_.households.size();
    mix(&households, sizeof households);
    for (const Household& hh : founders_.households) mix(&hh.unhappy_days, sizeof hh.unhappy_days);
    const uint64_t hr = hazard_rng_.raw_state();   // M17
    mix(&hr, sizeof hr);
    const uint64_t yr = year_rng_.raw_state();     // M18
    mix(&yr, sizeof yr);
    const uint64_t gr = gene_rng_.raw_state();     // M32
    mix(&gr, sizeof gr);
    const uint64_t fr = fire_rng_.raw_state();     // M47
    mix(&fr, sizeof fr);
    for (const TownOrder& o : orders_) {   // v1.06
        mix(&o.id, sizeof o.id); mix(&o.town, sizeof o.town); mix(&o.accepted, sizeof o.accepted); mix(&o.good, sizeof o.good);
        mix(&o.amount, sizeof o.amount); mix(&o.done, sizeof o.done); mix(&o.due, sizeof o.due); mix(&o.pay, sizeof o.pay);
    }
    mix(&rank_, sizeof rank_);
    mix(&inn_news_until_, sizeof inn_news_until_);
    {   // M72
        auto num = [&](int64_t v) { mix(&v, sizeof v); };
        for (const Household& hh : founders_.households) if (hh.leaving) num(hh.id);
        for (const auto& [p, n] : neighbours_) { num(p); num(n.town); mix(&n.goodwill, sizeof n.goodwill); mix(&n.theirs, sizeof n.theirs); num(n.asked_day); num(n.alive); num(n.epidemic); num(n.hungry); }
        for (const Departure& d : departures_) { for (int i : d.ids) num(i); num(d.to); num(d.tile); num(d.day); num(d.days); num(d.why); }
        for (const Convoy& c : convoys_) {
            num(c.to); num(c.arrive); num(c.why); mix(c.goods.data(), sizeof c.goods);
            for (const Person& p : c.people.people) { num(p.birth_tick); num(static_cast<int64_t>(p.uid)); }
        }
        for (const NeighbourAsk& a : asks_) { num(a.id); num(a.place); num(static_cast<int>(a.kind)); num(gi(a.good)); num(a.amount); num(a.until); num(a.accepted); }
        for (const HelpPromise& p : promises_) { num(p.to); num(gi(p.good)); num(p.left); num(p.until); }
        num(ask_place_); num(help_day_); num(refugee_day_); num(kin_day_);
        num(static_cast<int64_t>(kin_rng_.raw_state()));
    }
    const uint64_t odr = order_rng_.raw_state();
    mix(&odr, sizeof odr);
    const uint64_t bdr = bond_rng_.raw_state();    // M75
    mix(&bdr, sizeof bdr);
    for (const Person& p : founders_.people)
        for (const Bond& b : p.bonds) { mix(&b.other, sizeof b.other); mix(&b.value, sizeof b.value); mix(&b.cause, sizeof b.cause); }
    const uint64_t sr = sick_rng_.raw_state();     // M51
    mix(&sr, sizeof sr);
    for (const Sickness& sk : sick_) {
        mix(&sk.kind, sizeof sk.kind); mix(&sk.progress, sizeof sk.progress); mix(&sk.length, sizeof sk.length);
        mix(&sk.severity, sizeof sk.severity); mix(sk.immune_until, sizeof sk.immune_until);
    }
    mix(&epidemic_until_, sizeof epidemic_until_); mix(&last_epidemic_year_, sizeof last_epidemic_year_);
    const uint64_t pr = predator_rng_.raw_state();   // M52
    mix(&pr, sizeof pr);
    for (float f : {wolf_pressure_, bear_pressure_, wolf_base_, bear_base_}) mix(&f, sizeof f);
    mix(&heir_rule_, sizeof heir_rule_);   // M54
    mix(&holidays_on_, sizeof holidays_on_); mix(&holiday_today_, sizeof holiday_today_);   // M55
    mix(&holiday_mood_, sizeof holiday_mood_); mix(&holiday_mood_hold_, sizeof holiday_mood_hold_);
    mix(&float_season_, sizeof float_season_);   // M56
    mix(&ice_, sizeof ice_); mix(&ice_unsafe_, sizeof ice_unsafe_); mix(&ice_days_, sizeof ice_days_);   // M57
    mix(&cold_streak_, sizeof cold_streak_); mix(&warm_streak_, sizeof warm_streak_);
    const uint64_t ir = ice_rng_.raw_state();
    mix(&ir, sizeof ir);
    if (!data_.looks.empty()) {   // M58
        const uint64_t lr = look_rng_.raw_state();
        mix(&lr, sizeof lr);
        for (const Person& p : founders_.people)
            if (!p.genome.looks.empty()) mix(p.genome.looks.data(), p.genome.looks.size() * sizeof p.genome.looks[0]);
    }
    for (const FloatGroup& g : floating_) { mix(&g.tile, sizeof g.tile); mix(&g.count, sizeof g.count); }
    if (!regrow_.empty()) mix(regrow_.data(), regrow_.size() * sizeof regrow_[0]);   // v0.95 (ingen hull: pad_ = 0)
    mix(sold_.data(), sizeof sold_); mix(bought_.data(), sizeof bought_); mix(shipped_in_.data(), sizeof shipped_in_);   // v0.99
    mix(&trade_income_, sizeof trade_income_); mix(&trade_spent_, sizeof trade_spent_);
    mix(&ending_mode_, sizeof ending_mode_); mix(&ending_ack_, sizeof ending_ack_);   // M59
    mix(&family_, sizeof family_); mix(&chapter_from_, sizeof chapter_from_);   // M77
    mix(&chapter_people_, sizeof chapter_people_); mix(&chapter_generations_, sizeof chapter_generations_);
    mix(&founder_count_, sizeof founder_count_);   // peak_alive_ er bare statistikk
    mix(&disaster_kind_, sizeof disaster_kind_); mix(&disaster_tick_, sizeof disaster_tick_);
    mix(&disaster_struck_, sizeof disaster_struck_); mix(&disaster_until_, sizeof disaster_until_);
    mix(&famine_left_, sizeof famine_left_);
    if (disaster_kind_ >= 0) { const uint64_t ds = disaster_rng_.raw_state(); mix(&ds, sizeof ds); }
    for (const Household& hh : founders_.households) mix(&hh.burned_until, sizeof hh.burned_until);
    mix(&year_kind_, sizeof year_kind_);
    return h;
}

}  // namespace sots
