// Åker (M5): plassering etter vekstsesong, såing, modning, høsting, frost og korn fra stakken.
// Rutene i en åker gås gjennom i fast rekkefølge (rad for rad), så forløpet er deterministisk.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
float dist2(float ax, float ay, int tile, int w) {
    float dx = tile % w + 0.5f - ax, dy = tile / w + 0.5f - ay;
    return dx * dx + dy * dy;
}

float mean_grow_days(const Valley& v, int x, int y, int w, int h, const TileMask* mask) {
    double sum = 0;
    int n = 0;
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            if (!mask || mask_has(w, h, *mask, xx - x, yy - y)) { sum += v.grow_days(xx, yy); ++n; }
    return n > 0 ? static_cast<float>(sum / n) : 0.f;
}
}  // namespace

bool Settlement::field_ok(int type, int x, int y, int w, int h, const TileMask* mask) const {
    if (type < 0 || type >= static_cast<int>(types_.size())) return false;
    const BuildingType& t = types_[type];
    if (!t.field) return true;
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    if (x < 0 || y < 0 || x + w > v_->w || y + h > v_->h) return false;
    return mean_grow_days(*v_, x, y, w, h, mask) >= t.crop_days + p_.field_margin_days;
}

int Settlement::field_frost_day(int type, int x, int y, int w, int h) const {
    const BuildingType& t = types_[type];
    if (w < 0) w = t.w;
    if (h < 0) h = t.h;
    float gd = std::min(mean_grow_days(*v_, x, y, w, h, nullptr), static_cast<float>(p_.field_max_grow));
    return p_.field_start_day + static_cast<int>(gd);
}

bool Settlement::sow_allowed(const Building& b) const {
    const int d = day_of_year();
    return b.crop != kCropFallow && d >= sow_start_day() && d + crop_days_of(crop_type_of(b)) < frost_day_of(b) &&   // M18: årets vår og frost
           snow_cm_ <= 0;                                                                 // v0.56: ikke i snø
}

void Settlement::field_day_tick() {
    const int d = day_of_year();
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.field || b.state != BuildingState::Done) continue;
        if (d == 0 && !t.meadow) soil_year(b);   // M74
        if (d == 0) b.fertilized = 0;   // M25: gjødslingen gjelder ett år
        if (d >= frost_day_of(b)) {
            // Frosten tar alt som står; den som sår eller høster en rute, får ingenting når hun er ferdig
            int lost = 0;
            for (FieldTile& f : b.field)
                if (f == FieldTile::Sown || f == FieldTile::Ripe) {
                    f = FieldTile::Fallow;
                    ++lost;
                }
            if (lost > 0) events_.push_back({tick_, EventKind::FrostLoss, b.id, lost});
            continue;
        }
        if (t.meadow) {
            // M9: graset på slåttenga er modent én dag i året; slått eng står brakk til neste år
            if (d == sow_start_day() + t.crop_days)
                for (FieldTile& f : b.field)
                    if (f == FieldTile::Fallow) f = FieldTile::Ripe;
            continue;
        }
        const int cd = crop_days_of(crop_type_of(b));   // M45: tørkeloft
        for (size_t k = 0; k < b.field.size(); ++k)
            if (b.field[k] == FieldTile::Sown && d >= b.sow_day[k] + cd) b.field[k] = FieldTile::Ripe;
    }
}

bool Settlement::job_farmer(int id, Building& b) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || b.unreachable_until > tick_) return false;
    // 1. Høste nærmeste modne rute (om stakken har plass), 2. så nærmeste brakkrute (om det rekker å modnes)
    for (int pass = 0; pass < 2; ++pass) {
        const FieldTile want = pass == 0 ? FieldTile::Ripe : FieldTile::Fallow;
        if (pass == 0 && b.grain_stack >= stack_capacity_of(b)) continue;
        if (pass == 0 && b.grain_stack > 0 && b.stack_good != crop_type_of(b).crop_good()) continue;   // M74: fjorårets stakk først
        if (pass == 1 && (t.meadow || !sow_allowed(b))) continue;   // slåtteng sås ikke
        int best = -1;
        float best_d = 0;
        for (int k = 0; k < b.w * b.h; ++k) {
            if (b.field[k] != want || b.reserved_tile[k]) continue;
            int tile = (b.y + k / b.w) * cost_.w + b.x + k % b.w;
            if (!passable(tile % cost_.w, tile / cost_.w) || tile_unreachable(tile)) continue;
            float d = dist2(a.x, a.y, tile, cost_.w);
            if (best < 0 || d < best_d) { best = k; best_d = d; }
        }
        if (best < 0) continue;
        b.reserved_tile[best] = 1;
        int tile = (b.y + best / b.w) * cost_.w + b.x + best % b.w;
        a.job = Job{pass == 0 ? JobKind::Harvest : JobKind::Sow, tile, b.id, -1, 0, 1};
        request_path(id, tile);
        return true;
    }
    return job_manure(id, b);   // M25: 3. gjødsle
}

// M25: fra såstart til manure_last_day henter åkerfolket møkk fra nærmeste fjøs med møkk til eget jordstykke
bool Settlement::job_manure(int id, Building& f) {
    Agent& a = agents_[id];
    const int d = day_of_year();
    if (d < sow_start_day() || d > p_.manure_last_day) return false;
    const int want = manure_need(f) - f.fertilized - f.fertilize_reserved;
    if (want <= 0) return false;
    int best = -1;
    float best_d = 0;
    for (const Building& o : buildings_) {
        if (o.state != BuildingState::Done || !o.manure_cellar || o.unreachable_until > tick_) continue;
        if (o.manure - o.manure_reserved <= 0) continue;
        const float dx = o.x + o.w * 0.5f - a.x, dy = o.y + o.h * 0.5f - a.y, dd = dx * dx + dy * dy;
        if (best < 0 || dd < best_d) { best = o.id; best_d = dd; }
    }
    if (best < 0) return false;
    Building& barn = buildings_[best];
    const int tile = access_tile(barn, a.x, a.y);
    if (tile < 0) return false;
    const int n = std::min({p_.manure_carry, want, barn.manure - barn.manure_reserved});
    barn.manure_reserved += n;
    f.fertilize_reserved += n;
    a.job = Job{JobKind::FetchManure, tile, barn.id, f.id, 0, 0, n};
    request_path(id, tile);
    return true;
}

bool Settlement::job_from_field(int id) {
    Agent& a = agents_[id];
    int best = -1, best_rank = 0;
    float best_d = 0;
    const bool hay_first = hay_urgent();   // spilletest: enga før kornet når høyet haster
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.field || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.grain_stack - b.stack_reserved <= 0) continue;
        if (t.meadow ? rack_for(b.x + b.w * 0.5f, b.y + b.h * 0.5f, 1) < 0   // M10: gras går til hesje
                     : nearest_store(a.x, a.y, b.stack_good, goods_[gi(b.stack_good)].weight, false) < 0) continue;
        const int rank = hay_first && !t.meadow;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || rank < best_rank || (rank == best_rank && d < best_d)) { best = b.id; best_d = d; best_rank = rank; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    if (types_[b.type].meadow) return start_hang(id, b);
    const Good g = b.stack_good;   // M74
    const int carry = goods_[gi(g)].carry, weight = goods_[gi(g)].weight;
    const int n = std::min(carry, b.grain_stack - b.stack_reserved);
    const int s = nearest_store(a.x, a.y, g, n * weight, false);
    if (s < 0) return false;
    int tile = store_tile(b, a.x, a.y);
    if (tile < 0) return false;
    b.stack_reserved += n;
    buildings_[s].stock_reserved_in += n * weight;  // plassen holdes til hun er fremme
    a.job = Job{JobKind::HaulFromStack, tile, b.id, s, 0, 0, n};
    request_path(id, tile);
    return true;
}

// ---- Ved ------------------------------------------------------------------------------
void Settlement::burn_tick() {
    const float c = cold();
    if (c <= 0) return;
    const float per_tick = p_.burn_per_cold * c / static_cast<float>(ticks_per_day());   // M11: × arealet
    for (Building& b : buildings_) {
        if (b.state != BuildingState::Done || types_[b.type].housing <= 0 || b.household < 0) continue;
        b.burn_acc += per_tick * area_factor(b) * burn_factor(b);   // M25: to etasjer, M27: bordkledning
        if (b.burn_acc < 1.f) continue;
        if (b.firewood > 0) {
            --b.firewood;
            b.burn_acc -= 1.f;
            ++consumed_[gi(Good::Firewood)];
            b.last_burn_tick = tick_;
            if (b.firewood == 0) events_.push_back({tick_, EventKind::NoFirewood, b.id, 0});
        } else {
            b.burn_acc = 1.f;  // ingen gjeld: neste ved som kommer, brennes straks
        }
    }
}

bool Settlement::household_heated(int household) const {
    const int h = house_of(household);
    return h >= 0 && house_warm(buildings_[h]);
}

bool Settlement::house_warm(const Building& b) const {
    if (types_[b.type].radius > 0) return b.state == BuildingState::Done;   // v0.95: koia på hogsten fyres med kvist
    return b.firewood > 0 || (b.last_burn_tick >= 0 && tick_ - b.last_burn_tick <= static_cast<int64_t>(ticks_per_day()));
}

// v0.94: bygdefolk slipper hverandre inn for å varme seg: nærmeste ferdige, fyrte hus (lik avstand: lavest id)
int Settlement::warm_house(int id, float x, float y, int own) const {
    int best = own;
    float best_d = 0;
    if (own >= 0) {
        const Building& b = buildings_[own];
        const float dx = b.x + b.w * 0.5f - x, dy = b.y + b.h * 0.5f - y;
        best_d = dx * dx + dy * dy;
    }
    const int camp = id >= 0 ? workplace_[id] : -1;   // v0.95: tømmerhoggerne varmer seg i koia på hogsten
    for (const Building& b : buildings_) {
        const bool koie = b.id == camp && types_[b.type].radius > 0;
        if (b.state != BuildingState::Done || (types_[b.type].housing <= 0 && !koie) || b.id == own || !house_warm(b)) continue;
        const float dx = b.x + b.w * 0.5f - x, dy = b.y + b.h * 0.5f - y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    return best;
}

bool Settlement::job_chopper(int id, Building& b) {
    Agent& a = agents_[id];
    if (b.state != BuildingState::Done) return false;
    // 1. Hugge: tømmer i skjulet og plass til veden
    if (b.timber_in - b.chop_reserved > 0 && b.firewood + firewood_yield(b) * (b.chop_reserved + 1) <= firewood_capacity_of(b)) {
        int tile = access_tile(b, a.x, a.y);
        if (tile >= 0) {
            ++b.chop_reserved;
            a.job = Job{JobKind::Chop, tile, b.id, -1, 0, 1};
            request_path(id, tile);
            return true;
        }
    }
    // 2. Hente tømmer fra nærmeste lager (om skjulet har plass til det)
    if (b.timber_in + b.timber_reserved_in < timber_capacity_of(b)) {
        int s = nearest_store(a.x, a.y, Good::Timber, 0, true);
        int tile = s >= 0 ? store_tile(buildings_[s], a.x, a.y) : -1;
        if (tile >= 0 && access_tile(b, a.x, a.y) >= 0) {
            ++buildings_[s].stock_reserved_out[gi(Good::Timber)];
            ++b.timber_reserved_in;
            a.job = Job{JobKind::FetchTimber, tile, s, b.id, 0, 0};
            request_path(id, tile);
            return true;
        }
        // v0.97: ingen stokker på lager (f.eks. fulle lagre, så hoggerne legger tømmeret fra seg): hent fra bakken nær
        // skjulet. building = -1 betyr bakken; amount er ruta (reservert i ground_reserved_ til stokken er tatt)
        if (s < 0 && access_tile(b, a.x, a.y) >= 0) {
            const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f, reach2 = p_.chop_ground_reach * p_.chop_ground_reach;
            int best = -1;
            float best_d = 0;
            for (auto& [g, count] : ground_) {
                auto r = ground_reserved_.find(g);
                if (count - (r == ground_reserved_.end() ? 0 : r->second) <= 0 || tile_unreachable(g)) continue;
                const float dx = g % cost_.w + 0.5f - cx, dy = g / cost_.w + 0.5f - cy, d = dx * dx + dy * dy;
                if (d > reach2 || (best >= 0 && d >= best_d)) continue;
                best = g;
                best_d = d;
            }
            if (best >= 0) {
                ++ground_reserved_[best];
                ++b.timber_reserved_in;
                a.job = Job{JobKind::FetchTimber, best, -1, b.id, 0, 0, best};
                request_path(id, best);
                return true;
            }
        }
    }
    return false;  // 3. arbeidsfolk-jobber
}

bool Settlement::job_firewood_house(int id) {
    Agent& a = agents_[id];
    // Huset med minst ved (inkl. på vei), så nærmeste; bare hus med levende husholdning
    int house = -1, house_supply = 0;
    float house_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.housing <= 0 || b.household < 0 || b.unreachable_until > tick_) continue;
        const int supply = b.firewood + b.firewood_reserved_in;
        if (supply >= firewood_capacity_of(b)) continue;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (house >= 0 && (supply > house_supply || (supply == house_supply && d >= house_d))) continue;
        house = b.id;
        house_supply = supply;
        house_d = d;
    }
    if (house < 0) return false;
    Building& h = buildings_[house];
    if (access_tile(h, a.x, a.y) < 0) {
        if (region_at(a.x, a.y) == home_region_) mark_unreachable(house);
        return false;
    }
    // Kilde: nærmeste vedskjul med ved eller lager med ved
    int src = -1;
    float src_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        int avail = t.firewood_per_timber > 0 ? b.firewood - b.firewood_reserved_out
                    : is_store(b) ? b.stock[gi(Good::Firewood)] - b.stock_reserved_out[gi(Good::Firewood)] : 0;
        if (avail <= 0) continue;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (src < 0 || d < src_d) { src = b.id; src_d = d; }
    }
    if (src < 0) return false;
    Building& s = buildings_[src];
    const bool shed = types_[s.type].firewood_per_timber > 0;
    const int avail = shed ? s.firewood - s.firewood_reserved_out
                           : s.stock[gi(Good::Firewood)] - s.stock_reserved_out[gi(Good::Firewood)];
    const Haul haul = haul_for(Good::Firewood, s.x + s.w * 0.5f, s.y + s.h * 0.5f, h.x + h.w * 0.5f, h.y + h.h * 0.5f);   // M61
    const int n = std::min({haul.carry, avail, firewood_capacity_of(h) - house_supply});   // M57: slede
    int tile = access_tile(s, a.x, a.y);
    if (tile < 0 || n <= 0) return false;
    if (shed) s.firewood_reserved_out += n;
    else s.stock_reserved_out[gi(Good::Firewood)] += n;
    h.firewood_reserved_in += n;
    a.job = Job{JobKind::HaulFirewood, tile, src, house, 0, 0, n};
    request_path(id, tile);
    return true;
}

bool Settlement::job_from_shed(int id) {
    Agent& a = agents_[id];
    const int carry = goods_[gi(Good::Firewood)].carry, weight = goods_[gi(Good::Firewood)].weight;
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (t.firewood_per_timber <= 0 || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.firewood - b.firewood_reserved_out < p_.shed_haul_min) continue;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    const int n = std::min(carry, b.firewood - b.firewood_reserved_out);
    const int s = nearest_store(a.x, a.y, Good::Firewood, n * weight, false);
    if (s < 0) return false;
    int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    b.firewood_reserved_out += n;
    buildings_[s].stock_reserved_in += n * weight;  // plassen holdes til hun er fremme
    a.job = Job{JobKind::HaulFromStack, tile, b.id, s, 0, 0, n};
    request_path(id, tile);
    return true;
}

// ---- Hus ------------------------------------------------------------------------------
void Settlement::complete(Building& b) {
    if (b.extends >= 0) {   // v0.69: påbygget blir en del av bygget
        merge_extension(b);
        if (b.merged) return;
    }
    b.state = BuildingState::Done;
    b.condition = 1.f;   // M11
    {   // M50: gårdsnavn på husene; krøniken får alle hus og det første bygget av hver type
        const BuildingType& bt = types_[b.type];
        bool first = true;
        for (const Building& o : buildings_)
            if (o.id != b.id && o.type == b.type && o.state == BuildingState::Done) first = false;
        if (bt.housing > 0 && !bt.seter && !bt.retire_house) name_farm(b);
        if ((bt.housing > 0 && !bt.seter) || (first && !bt.auto_place))
            chronicle_add({tick_, EventKind::BuildingDone, b.id, b.type});
    }
    if (b.opt(kOptClear))   // M45: steinen fra ryddingen havner på lager
        store_direct(Good::Stone, std::max(1, b.area() / 4), b.x + b.w * 0.5f, b.y + b.h * 0.5f);
    if (types_[b.type].bridge) {
        // M13: ferdig bro er vei – flat mark (aldri billigere enn A*-heuristikken antar)
        const float c = std::max(p_.cost.base, min_cost_);
        for (int yy = b.y; yy < b.y + b.h; ++yy)
            for (int xx = b.x; xx < b.x + b.w; ++xx)
                if (b.covers(xx, yy)) cost_(xx, yy) = c;
        relabel_regions();
    }
    case_house_done(b);   // M76
    if (types_[b.type].housing > 0 && b.household < 0) assign_house(b);
    if (types_[b.type].prospect > 0) prospect(b);   // M33
}

// M21: et ferdig hus tar husløse husstander (først som hovedhusstand, så innerster)
void Settlement::assign_house(Building&) { house_homeless(); }

// v0.69: fotavtrykket blir ett; åkerrutene flyttes til det nye rektangelet, og alt som var mot påbygget, slippes.
// Er bygget det skulle bygge på, borte (eller ikke ferdig), blir påbygget et eget bygg.
void Settlement::merge_extension(Building& piece) {
    const int pid = piece.id;
    Building& t = buildings_[piece.extends];
    if (t.state != BuildingState::Done || t.type != piece.type) {
        piece.extends = -1;
        return;
    }
    int ux, uy, uw, uh;
    TileMask um;
    const TileMask* pm = piece.mask.empty() ? nullptr : &piece.mask;
    union_footprint(t, piece.x, piece.y, piece.w, piece.h, pm, ux, uy, uw, uh, um);
    if (types_[t.type].field) {
        const float at = static_cast<float>(t.area()), ap = static_cast<float>(piece.area());   // M74: jorda blandes etter areal
        t.soil = (t.soil * at + piece.soil * ap) / std::max(1.f, at + ap);
        std::vector<FieldTile> field(static_cast<size_t>(uw) * uh, FieldTile::None);
        std::vector<int16_t> sow(field.size(), 0);
        std::vector<uint8_t> res(field.size(), 0);
        for (int yy = uy; yy < uy + uh; ++yy)
            for (int xx = ux; xx < ux + uw; ++xx) {
                const size_t k = static_cast<size_t>(yy - uy) * uw + xx - ux;
                const Building* from = t.covers(xx, yy) ? &t : piece.covers(xx, yy) ? &piece : nullptr;
                if (!from) continue;
                const size_t j = static_cast<size_t>(yy - from->y) * from->w + xx - from->x;
                if (j < from->field.size()) {
                    field[k] = from->field[j];
                    sow[k] = from->sow_day[j];
                    res[k] = from->reserved_tile[j];
                } else {
                    field[k] = FieldTile::Fallow;
                }
            }
        t.field = std::move(field);
        t.sow_day = std::move(sow);
        t.reserved_tile = std::move(res);
    }
    for (int yy = piece.y; yy < piece.y + piece.h; ++yy)
        for (int xx = piece.x; xx < piece.x + piece.w; ++xx)
            if (occupied_(xx, yy) == pid) occupied_(xx, yy) = t.id;
    t.x = ux;
    t.y = uy;
    t.w = uw;
    t.h = uh;
    t.mask = normalize_mask(uw, uh, um);
    // Jobber mot påbygget slippes (det som bæres, beholdes), og arbeiderne der mister plassen
    for (size_t k = 0; k < agents_.size(); ++k) {
        Agent& a = agents_[k];
        if (a.state == AgentState::Dead || (a.job.building != pid && a.job.dest_building != pid)) continue;
        if (active_search_ == static_cast<int>(k)) active_search_ = -1;
        release_job(a);
        set_idle(a);
        a.wait = 0;
    }
    for (int w : piece.workers) workplace_[w] = -1;
    piece.workers.clear();
    piece.workers_wanted = 0;
    piece.state = BuildingState::Removed;
    piece.merged = true;
    events_.push_back({tick_, EventKind::Extended, t.id, pid});
    if (types_[t.type].housing > 0) house_homeless();   // flere senger
}

int Settlement::living_members(int household) const {
    int n = 0;
    for (int m : founders_.households[household].members) n += !founders_.people[m].dead;
    return n;
}

int Settlement::house_beds_free(const Building& b) const {
    int used = 0;
    auto count = [&](int household) {
        for (int m : founders_.households[household].members) {
            const Person& p = founders_.people[m];
            if (!p.dead) used += 1 + (p.pregnant_until >= 0);   // en seng holdes av til barnet
        }
    };
    if (b.household >= 0) count(b.household);
    for (int h : b.lodgers) count(h);
    return beds_of(b) - used;
}

// M21: hver husløs husstand (id-rekkefølge) tar et tomt hus (lavest id), ellers huset med flest ledige senger
// som rommer den (lik: lavest id). Husstander uten plass forblir husløse.
void Settlement::house_homeless() {
    const int squeeze = case_on(kCasePoor, kCaseA) ? p_.case_poor_beds : 0;   // M76: bøndene gjør plass
    std::vector<char> housed(founders_.households.size(), 0);
    for (const Building& o : buildings_) {
        if (o.state != BuildingState::Done) continue;
        if (o.household >= 0) housed[o.household] = 1;
        for (int h : o.lodgers) housed[h] = 1;
    }
    for (Household& h : founders_.households) {
        if (housed[h.id]) continue;
        const int size = living_members(h.id);
        if (size == 0) continue;
        Building* target = nullptr;
        bool main = false;
        int best_free = -1000;
        for (Building& b : buildings_) {
            if (b.state != BuildingState::Done || types_[b.type].housing <= 0 || types_[b.type].retire_house) continue;   // M54
            if (b.household < 0) { target = &b; main = true; break; }
            const int free = house_beds_free(b);
            if (free + squeeze >= size && free > best_free) { target = &b; best_free = free; }
        }
        if (!target) continue;
        if (main) target->household = h.id;
        else target->lodgers.push_back(h.id);
        housed[h.id] = 1;
        const int home = access_tile(*target, target->x + target->w * 0.5f, target->y + target->h * 0.5f, -1);
        if (home >= 0) {
            h.home_x = home % cost_.w;
            h.home_y = home / cost_.w;
        }
    }
}

// ---- M21: kjøp av ku ------------------------------------------------------------------
void Settlement::command_buy_cow(int building) { commands_.push_back({CommandKind::BuyCow, building, 0, 0}); }

int Settlement::buy_cow_problem(int id) const {
    if (id < 0 || id >= static_cast<int>(buildings_.size())) return 1;
    const Building& b = buildings_[id];
    const BuildingType& t = types_[b.type];
    if (b.state != BuildingState::Done || t.cows_capacity <= 0 || t.seter) return 1;
    if (b.cows + ordered_animals(id) >= cows_capacity_of(b)) return 2;
    int64_t grain = -ordered_grain();   // M73: lovt til driftekaren
    for (const Building& s : buildings_)
        if (s.state == BuildingState::Done) grain += s.stock[gi(Good::Grain)] - s.stock_reserved_out[gi(Good::Grain)];
    if (grain < animal_price(t)) return 3;   // M31: sau er billigere
    if (season() == Season::Winter) return 4;
    return 0;
}

void Settlement::buy_cow(int id) {
    if (buy_cow_problem(id) != 0) return;
    if (p_.drover_days > 0) {   // M73: driftekaren tar med alt som er bestilt før han kommer
        if (animal_orders_.empty()) animals_due_ = day_number() + p_.drover_days;
        animal_orders_.push_back(id);
        return;
    }
    const int price = animal_price(types_[buildings_[id].type]);   // M31
    int left = price;
    const int k = gi(Good::Grain);
    for (Building& s : buildings_) {   // lagrene i id-rekkefølge; det reserverte blir liggende
        if (left == 0) break;
        if (s.state != BuildingState::Done) continue;
        const int n = std::min(left, s.stock[k] - s.stock_reserved_out[k]);
        if (n <= 0) continue;
        s.stock[k] -= n;
        left -= n;
    }
    consumed_[k] += price;
    ++buildings_[id].cows;
    events_.push_back({tick_, EventKind::CowBought, id, price});
}

void Settlement::vacate_if_empty(int household) {
    if (household < 0) return;
    for (int m : founders_.households[household].members)
        if (!founders_.people[m].dead) return;
    bool changed = false;
    for (Building& b : buildings_) {
        if (b.household == household && !types_[b.type].retire_house && inherit_house(b, household)) {   // M54: arvingen
            changed = true;
        } else if (b.household == household) {   // M21: første innerst blir hovedhusstand
            b.household = b.lodgers.empty() ? -1 : b.lodgers.front();
            if (!b.lodgers.empty()) b.lodgers.erase(b.lodgers.begin());
            changed = true;
        }
        const auto it = std::find(b.lodgers.begin(), b.lodgers.end(), household);
        if (it != b.lodgers.end()) { b.lodgers.erase(it); changed = true; }
    }
    if (changed) house_homeless();
}

}  // namespace sots
