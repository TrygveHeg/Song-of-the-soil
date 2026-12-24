// Arbeid i bosettingen (M4): arbeidsplasser, jobbvalg, reservasjoner, felling og bæring.
// Alt skjer i fast rekkefølge (person-id, så (avstand, rute-indeks)), så forløpet er deterministisk.
#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

namespace {
float dist2(float ax, float ay, int tile, int w) {
    float dx = tile % w + 0.5f - ax, dy = tile / w + 0.5f - ay;
    return dx * dx + dy * dy;
}
}  // namespace

bool Settlement::can_work(int person) const {
    if (founders_.people[person].dead) return false;
    if (sick(person)) return false;   // M51: den syke hviler
    int64_t age = (tick_ - founders_.people[person].birth_tick) / kTicksPerLifeYear;
    return age >= p_.work_age_min && age <= p_.work_age_max;
}

void Settlement::debug_finish_building(int id) { complete(buildings_[id]); }

namespace {
// Det som må bort fra en tomt før bygging: trær, og for steinbrudd også steinblokker (M8)
bool clearable(uint8_t o, const BuildingType& t) { return is_tree(o) || (t.quarry && object_kind(o) == kOBoulder); }
}  // namespace

bool Settlement::tile_unreachable(int tile) const {
    auto it = unreachable_tiles_.find(tile);
    return it != unreachable_tiles_.end() && it->second > tick_;
}

int Settlement::stand_tile(int tile) const {
    int x = tile % cost_.w, y = tile / cost_.w;
    if (passable(x, y)) return tile;
    for (const Nb& nb : kNeighbours)
        if (passable(x + nb.dx, y + nb.dy)) return (y + nb.dy) * cost_.w + x + nb.dx;
    return -1;
}

int Settlement::nearest_store(float x, float y, Good g, int need_space, bool need_stock) const {
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        (void)t;
        if (b.state != BuildingState::Done || !is_store(b) || !store_takes(b, g)) continue;   // M45: også jordkjeller
        if (b.unreachable_until > tick_) continue;
        if (need_space > 0 && store_free(b) < need_space) continue;
        if (need_stock && b.stock[gi(g)] - b.stock_reserved_out[gi(g)] <= 0) continue;
        float dx = b.x + b.w * 0.5f - x, dy = b.y + b.h * 0.5f - y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    return best;
}

int Settlement::store_tile(const Building& b, float x, float y) const {
    if (!types_[b.type].walkable && !types_[b.type].bridge) return access_tile(b, x, y);   // kornlåve, stabbur
    int tx = std::clamp(static_cast<int>(std::floor(x)), b.x, b.x + b.w - 1);
    int ty = std::clamp(static_cast<int>(std::floor(y)), b.y, b.y + b.h - 1);
    if (b.covers(tx, ty) && passable(tx, ty)) return ty * cost_.w + tx;
    int best = -1;
    float best_d = 0;
    for (int yy = b.y; yy < b.y + b.h; ++yy)
        for (int xx = b.x; xx < b.x + b.w; ++xx) {
            if (!b.covers(xx, yy) || !passable(xx, yy)) continue;
            int i = yy * cost_.w + xx;
            float d = dist2(x, y, i, cost_.w);
            if (best < 0 || d < best_d) { best = i; best_d = d; }
        }
    return best;
}

void Settlement::request_path(int id, int tile) {
    Agent& a = agents_[id];
    a.tx = tile % cost_.w;
    a.ty = tile / cost_.w;
    a.path.clear();
    a.path_i = 0;
    a.state = AgentState::WaitingForPath;
    path_queue_.push_back(id);
}

void Settlement::release_job(Agent& a) {
    Job& j = a.job;
    switch (j.kind) {
        case JobKind::PickupGround:
            if (j.stage == 0) {
                auto it = ground_reserved_.find(j.target);
                if (it != ground_reserved_.end() && --it->second <= 0) ground_reserved_.erase(it);
            }
            break;
        case JobKind::Fell:
        case JobKind::Clear:
            tree_reserved_.erase(j.target);
            break;
        case JobKind::BuildRoad:   // M61
            road_reserved_.erase(j.target);
            break;
        case JobKind::Deliver:
            if (j.dest_building >= 0) buildings_[j.dest_building].stock_reserved_in -= j.amount;
            break;
        case JobKind::HaulToSite:
            if (j.stage == 0) buildings_[j.building].stock_reserved_out[gi(j.good)] -= j.amount;
            (j.good == Good::Stone    ? buildings_[j.dest_building].stone_reserved
             : j.good == Good::Planks ? buildings_[j.dest_building].planks_reserved   // M27
                                      : buildings_[j.dest_building].timber_reserved) -= j.amount;
            break;
        case JobKind::Eat:
            --buildings_[j.building].stock_reserved_out[gi(j.good)];
            break;
        case JobKind::Sow:
        case JobKind::Harvest: {
            Building& b = buildings_[j.building];
            b.reserved_tile[(j.target / cost_.w - b.y) * b.w + j.target % cost_.w - b.x] = 0;
            break;
        }
        case JobKind::HaulFromStack: {
            const StackRef st = stack_of(buildings_[j.building]);
            if (j.stage == 0) *st.reserved -= j.amount;
            if (j.dest_building >= 0) buildings_[j.dest_building].stock_reserved_in -= j.amount * goods_[gi(st.good)].weight;
            break;
        }
        case JobKind::Quarry:
            --buildings_[j.building].quarry_reserved;
            break;
        case JobKind::Fish:   // M14
            --buildings_[j.building].fish_reserved;
            break;
        case JobKind::Install: {   // M42
            if (is_refit_good(j.good)) { release_refit(j); break; }   // v0.86: ombygging
            if (j.stage == 0) buildings_[j.building].stock_reserved_out[gi(j.good)] -= j.amount;
            Building& h = buildings_[j.dest_building];
            (j.good == Good::Glass ? h.glass_reserved : j.good == Good::Tar ? h.tar_reserved : h.stove_reserved) -= j.amount;   // M49
            break;
        }
        case JobKind::Restock:   // bare før hentingen; etterpå er det en vanlig levering
            buildings_[j.building].stock_reserved_out[gi(j.good)] -= j.amount;
            buildings_[j.dest_building].stock_reserved_in -= j.amount * goods_[gi(j.good)].weight;
            break;
        case JobKind::CargoIn:       // M73
        case JobKind::CargoOut:
            release_cargo(j);
            break;
        case JobKind::Aid:           // M72: det som ikke kom av gårde, står fortsatt igjen å bringe
            if (j.stage == 0) buildings_[j.building].stock_reserved_out[gi(j.good)] -= j.amount;
            if (j.stage <= 1)
                for (HelpPromise& p : promises_)
                    if (p.to == j.dest_building && p.good == j.good) { p.left += j.amount; break; }
            break;
        case JobKind::Market:        // M73: lasset blir stående der den reisende er
            if (j.stage >= 1) abandon_trip(static_cast<int>(&a - agents_.data()));
            break;
        case JobKind::HangFish:      // M48
        case JobKind::TakeDownFish:
            release_fish_rack(j);
            break;
        case JobKind::FetchToMill: {   // M26
            if (j.stage == 0) buildings_[j.building].stock_reserved_out[gi(j.good)] -= j.amount;
            Building& m = buildings_[j.dest_building];
            if (mill_extra_of(m) > 0 && j.good == types_[m.type].mill_extra) m.mill_extra_reserved -= j.amount;   // M49
            else m.mill_in_reserved -= j.amount;
            break;
        }
        case JobKind::Grind: {
            Building& m = buildings_[j.building];
            --m.grind_reserved;
            // M49: mila brenner videre uten kølbrenneren – kommer ingen innen en halv dag, går halve batchen tapt
            if (types_[m.type].mill_tended && a.state == AgentState::Working && j.ticks_left > 0 &&
                m.state == BuildingState::Done) {
                m.kiln_left = j.ticks_left;
                m.kiln_idle_from = tick_;
            }
            break;
        }
        case JobKind::FetchHay:
            if (j.stage == 0) {
                Building& s = buildings_[j.building];
                if (types_[s.type].hay_rack) s.hay_reserved_out -= j.amount;
                else s.stock_reserved_out[gi(Good::Hay)] -= j.amount;
            }
            buildings_[j.dest_building].hay_reserved_in -= j.amount;
            break;
        case JobKind::Milk:
            --buildings_[j.building].milk_reserved;
            break;
        case JobKind::HangHay:
            if (j.stage == 0 && j.building >= 0) buildings_[j.building].stack_reserved -= j.amount;
            if (types_[buildings_[j.dest_building].type].hay_rack || buildings_[j.dest_building].opt(kOptHayloft))   // M45
                buildings_[j.dest_building].hay_reserved_in -= j.amount;
            break;
        case JobKind::FetchTimber:
            if (j.stage == 0 && j.building >= 0) --buildings_[j.building].stock_reserved_out[gi(Good::Timber)];
            if (j.stage == 0 && j.building < 0) {   // v0.97: fra bakken
                auto it = ground_reserved_.find(j.amount);
                if (it != ground_reserved_.end() && --it->second <= 0) ground_reserved_.erase(it);
            }
            --buildings_[j.dest_building].timber_reserved_in;
            break;
        case JobKind::Repair:   // M11: i steg 1 bærer hun stokken og leverer den til lager senere
            if (j.stage == 0) --buildings_[j.building].stock_reserved_out[gi(Good::Timber)];
            --buildings_[j.dest_building].repair_reserved;
            break;
        case JobKind::Chop:
            --buildings_[j.building].chop_reserved;
            break;
        case JobKind::Bury: {   // M23: liket blir liggende der hun står
            Corpse& c = corpses_[j.dest_building];
            if (j.stage >= 1) {
                c.state = CorpseState::Lying;
                c.x = a.x;
                c.y = a.y;
            }
            if (far_from_farm(c.x, c.y)) {   // v1.05: langt ute må den som bar, gi opp – til noen kommer forbi igjen
                c.state = CorpseState::Missing;
                c.unreachable_until = std::max(c.unreachable_until, tick_ + static_cast<int64_t>(ticks_per_day()));
            }
            c.carrier = -1;
            c.grave = -1;
            --buildings_[j.building].graves_reserved;
            break;
        }
        case JobKind::FetchManure:   // M25: møkk som bæres, er borte (den er ingen vare)
            if (j.stage == 0) buildings_[j.building].manure_reserved -= j.amount;
            buildings_[j.dest_building].fertilize_reserved -= j.amount;
            break;
        case JobKind::HaulFirewood:
            if (j.stage == 0) {
                Building& s = buildings_[j.building];
                if (types_[s.type].firewood_per_timber > 0) s.firewood_reserved_out -= j.amount;
                else s.stock_reserved_out[gi(Good::Firewood)] -= j.amount;
            }
            buildings_[j.dest_building].firewood_reserved_in -= j.amount;
            break;
        default:
            break;
    }
    j = Job{};
}

void Settlement::drop_carry(Agent& a) {
    if (a.carry <= 0 || a.carry_good != Good::Timber) return;  // bare tømmer legges på bakken
    int x = std::clamp(static_cast<int>(std::floor(a.x)), 0, cost_.w - 1);
    int y = std::clamp(static_cast<int>(std::floor(a.y)), 0, cost_.h - 1);
    ground_[y * cost_.w + x] += a.carry;
    a.carry = 0;
}

void Settlement::end_job(int id) {
    Agent& a = agents_[id];
    a.job = Job{};
    a.state = AgentState::Idle;
    a.path.clear();
    a.path_i = 0;
    a.wait = 0;  // klar for neste jobb straks
}

void Settlement::job_failed(int id) {
    Agent& a = agents_[id];
    const Job& j = a.job;
    switch (j.kind) {
        case JobKind::Deliver:
        case JobKind::Build:   // er bygget alt ferdig, sier turen til byggeplassen ingenting om det
            if (j.kind == JobKind::Deliver || buildings_[j.dest_building].state == BuildingState::Site) mark_unreachable(j.dest_building);
            break;
        case JobKind::HaulToSite:
            mark_unreachable(j.stage == 0 ? j.building : j.dest_building);
            break;
        case JobKind::Eat:
        case JobKind::WarmUp:  // bare hun venter; lageret og huset er åpne for de andre
            a.need_cooldown = p_.need_retry_ticks;
            break;
        case JobKind::Sow:
        case JobKind::Harvest:  // ruta og åkeren merkes, så arbeiderne går til annet arbeid
            unreachable_tiles_[j.target] = tick_ + p_.unreachable_ticks;
            mark_unreachable(j.building);
            break;
        case JobKind::HaulFromStack:
        case JobKind::Chop:
        case JobKind::Quarry:
        case JobKind::Fish:
        case JobKind::Grind:   // M26
        case JobKind::Milk:
            mark_unreachable(j.building);
            break;
        case JobKind::Bury:   // M23
            if (j.stage == 0) corpses_[j.dest_building].unreachable_until = tick_ + p_.unreachable_ticks;
            else mark_unreachable(j.building);
            break;
        case JobKind::Mourn:
            needs_[id].mourn_for = -1;
            break;
        case JobKind::RoadOut:   // M73
            if (j.stage == 0) { road_out_no_path(id); return; }
            break;
        case JobKind::Aid:       // M72
            if (j.stage == 0) { mark_unreachable(j.building); break; }
            if (j.stage == 1) { aid_leaves(id, road_out_walk(a.x, a.y, j.target)); return; }
            break;
        case JobKind::Depart:    // venter der hen er; de andre tar hen med når de drar
            a.path.clear();
            a.path_i = 0;
            a.job.stage = 1;
            a.state = AgentState::Working;
            a.job.ticks_left = static_cast<int>(ticks_per_day());
            return;
        case JobKind::Market:   // M62: kommer ikke fram – prøv igjen om noen dager
            // v1.05: med varene lastet er de alt solgt. Før forsvant turen her (veisøket rakk ikke til en fjern dalkant),
            // og ingenting ble kjøpt. Nå er hun borte til hun ville vært hjemme, og handelen gjøres opp
            if (j.stage == 1) {
                const float dx = j.target % cost_.w - a.x, dy = j.target / cost_.w - a.y;
                a.path.clear();
                a.path_i = 0;
                a.job.stage = 2;
                a.state = AgentState::Working;
                a.job.ticks_left = static_cast<int>(std::lround(
                    (market_days() + 2.f * std::sqrt(dx * dx + dy * dy) / 5.f) * ticks_per_day()));
                return;
            }
            if (j.stage == 3) { arrive_market(id); return; }
            market_next_ = day_number() + 5;
            break;
        case JobKind::Explore:   // M22: målet kan ikke nås – velg et annet neste gang
            if (j.dest_building >= 0 && j.dest_building < static_cast<int>(explore_blocked_.size()))
                explore_blocked_[j.dest_building] = 1;
            else if (j.dest_building >= static_cast<int>(explore_blocked_.size()))   // M37: langtur
                expedition_blocked_ |= static_cast<uint8_t>(1u << ((j.dest_building - explore_blocked_.size()) & 7));
            break;
        case JobKind::FetchHay:
        case JobKind::FetchTimber:
        case JobKind::HaulFirewood:
        case JobKind::HangHay:
        case JobKind::Repair:
        case JobKind::FetchManure:   // M25
        case JobKind::FetchToMill:    // M26
        case JobKind::CargoIn:        // M73
        case JobKind::CargoOut:
            if (j.building < 0) {
                unreachable_tiles_[j.target] = tick_ + p_.unreachable_ticks;
                break;
            }
            mark_unreachable(j.stage == 0 ? j.building : j.dest_building);
            break;
        case JobKind::Restock:
        case JobKind::Install:        // M42
        case JobKind::HangFish:       // M48
        case JobKind::TakeDownFish:
            if (j.kind == JobKind::FetchTimber && j.stage == 0 && j.building < 0) {   // v0.97: stokken på bakken
                unreachable_tiles_[j.target] = tick_ + p_.unreachable_ticks;
                break;
            }
            mark_unreachable(j.stage == 0 ? j.building : j.dest_building);
            break;
        default:
            if (j.target >= 0) unreachable_tiles_[j.target] = tick_ + p_.unreachable_ticks;
            break;
    }
    release_job(a);
    set_idle(a);
}

bool Settlement::job_deliver(int id) {
    Agent& a = agents_[id];
    if (a.carry_good == Good::Grass) return deliver_grass(id);   // M10: gras lagres aldri
    if (a.carry_good == Good::Timber && job_drop_logs(id)) return true;   // M56: fløtingstid – stokkene til elva
    const int units = a.carry * goods_[gi(a.carry_good)].weight;
    int s = nearest_store(a.x, a.y, a.carry_good, units, false);
    if (s < 0) {  // ingen lager med plass: tømmer legges fra seg, annet bæres til det blir plass
        drop_carry(a);
        return false;
    }
    if (deliver_to(id, s)) return true;
    drop_carry(a);
    return false;
}

bool Settlement::deliver_to(int id, int s) {
    Agent& a = agents_[id];
    Building& b = buildings_[s];
    const int units = a.carry * goods_[gi(a.carry_good)].weight;
    const int tile = store_tile(b, a.x, a.y);
    if (tile < 0 || b.state != BuildingState::Done || store_free(b) < units) return false;
    b.stock_reserved_in += units;
    a.job = Job{JobKind::Deliver, tile, -1, s, 0, 1, units};
    request_path(id, tile);
    return true;
}

// v0.94: så spilleren ser når skogen rundt hogsten er hogd ut (bare visning og varsel)
int Settlement::trees_in_reach(const Building& b) const {
    const BuildingType& t = types_[b.type];
    if (t.radius <= 0) return -1;
    const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f, R = static_cast<float>(t.radius) + 0.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - R))), x1 = std::min(cost_.w - 1, static_cast<int>(std::floor(cx + R)));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - R))), y1 = std::min(cost_.h - 1, static_cast<int>(std::floor(cy + R)));
    int n = 0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const int i = y * cost_.w + x;
            if (is_tree(objects_[i]) && !young_tree(static_cast<int>(i)) && occupied_[i] < 0 &&
                std::max(std::fabs(x + 0.5f - cx), std::fabs(y + 0.5f - cy)) <= R) ++n;
        }
    return n;
}

bool Settlement::job_woodcutter(int id, const Building& wp) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[wp.type];
    const float cx = wp.x + wp.w * 0.5f, cy = wp.y + wp.h * 0.5f;
    const float R = static_cast<float>(t.radius) + 0.5f;
    auto in_radius = [&](int tile) {
        return std::max(std::fabs(tile % cost_.w + 0.5f - cx), std::fabs(tile / cost_.w + 0.5f - cy)) <= R;
    };
    // 1. Stokker på bakken innenfor arbeidsområdet (bare om et lager har plass)
    if (nearest_store(a.x, a.y, Good::Timber, goods_[gi(Good::Timber)].weight, false) >= 0) {
        int best = -1;
        float best_d = 0;
        for (auto& [tile, count] : ground_) {
            auto r = ground_reserved_.find(tile);
            int free = count - (r == ground_reserved_.end() ? 0 : r->second);
            if (free <= 0 || !in_radius(tile) || tile_unreachable(tile)) continue;
            float d = dist2(a.x, a.y, tile, cost_.w);
            if (best < 0 || d < best_d) { best = tile; best_d = d; }
        }
        if (best >= 0) {
            ++ground_reserved_[best];
            a.job = Job{JobKind::PickupGround, best, -1, -1, 0, 0};
            request_path(id, best);
            return true;
        }
    }
    if (case_on(kCaseForest, kCaseA) && day_number() % 2 != 0) return false;   // M76: halv hogst – annenhver dag gjør hoggerne annet arbeid
    // 2. Nærmeste ureserverte tre innenfor arbeidsområdet (ikke på byggetomter)
    int x0 = std::max(0, static_cast<int>(std::floor(cx - R))), x1 = std::min(cost_.w - 1, static_cast<int>(std::floor(cx + R)));
    int y0 = std::max(0, static_cast<int>(std::floor(cy - R))), y1 = std::min(cost_.h - 1, static_cast<int>(std::floor(cy + R)));
    int best = -1, best_stand = -1;
    float best_d = 0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            int i = y * cost_.w + x;
            if (!is_tree(objects_[i]) || occupied_[i] >= 0 || tree_reserved_.count(i) || tile_unreachable(i)) continue;
            if (young_tree(i)) continue;   // v0.95: ungskogen får stå
            if (!in_radius(i)) continue;
            float d = dist2(a.x, a.y, i, cost_.w);
            if (best >= 0 && d >= best_d) continue;
            int st = stand_tile(i);
            if (st < 0) continue;
            best = i;
            best_stand = st;
            best_d = d;
        }
    if (best < 0) return false;
    tree_reserved_.insert(best);
    a.job = Job{JobKind::Fell, best, -1, -1, 0, 0};
    request_path(id, best_stand);
    return true;
}

bool Settlement::choose_job(int id) {
    Agent& a = agents_[id];
    if (a.carry > 0) return job_deliver(id);
    if (job_fight_fire(id)) return true;   // M47: brann går foran alt annet arbeid
    if (holiday_today_ != 0) return holiday_job(id);   // M55: fri – bare ved, dyrestell og gravferd
    // M24: fellesarbeid på høy prioritet går foran arbeidsplassen (begravelse står på høy fra start)
    if (job_labourer(id, true)) return true;
    if (job_road_out(id)) return true;   // M73: laget spilleren har bedt om, dra ut
    // Arbeidsplassen først; har den ingenting å gjøre, tar hun arbeidsfolk-jobber og beholder plassen
    if (workplace_[id] >= 0) {
        Building& wp = buildings_[workplace_[id]];
        const BuildingType& t = types_[wp.type];
        bool found = t.meadow                    ? job_hang(id, wp) || job_farmer(id, wp)
                     : t.field                   ? job_farmer(id, wp)
                     : t.firewood_per_timber > 0 ? job_chopper(id, wp)
                     : t.quarry                  ? job_quarry(id, wp) || job_from_stack(id, true)   // full stakk: bær selv
                     : t.fishery                 ? job_fishery(id, wp)
                     : t.mill                    ? job_mill(id, wp) || job_from_stack(id)   // M26: full stakk: bær selv
                     : t.cows_capacity > 0       ? job_barn(id, wp)
                     : t.explorer                ? job_explore(id, wp)
                     : t.boom                    ? job_boom(id, wp)   // M56
                                                 : job_woodcutter(id, wp);
        if (feasible(id, found)) return true;
    }
    return job_labourer(id, false);
}

void Settlement::mark_unreachable(int building) {
    buildings_[building].unreachable_until = tick_ + p_.unreachable_ticks;
}

bool Settlement::site_supplied(const Building& b) const {
    return b.timber_delivered >= cost_timber(b) && b.stone_delivered >= cost_stone(b) && b.planks_delivered >= cost_planks(b);
}

int Settlement::site_wait(int building) const {
    if (building < 0 || building >= static_cast<int>(buildings_.size())) return 0;
    const Building& b = buildings_[building];
    if (b.state != BuildingState::Site) return 0;
    int w = 0;
    if (unreachable(b)) w |= kWaitUnreachable;
    const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
    const bool need_timber = b.timber_delivered + b.timber_reserved < cost_timber(b);
    const bool need_stone = b.stone_delivered + b.stone_reserved < cost_stone(b);
    if (need_timber && nearest_store(cx, cy, Good::Timber, 0, true) < 0) w |= kWaitTimberStock;
    if (need_stone && nearest_store(cx, cy, Good::Stone, 0, true) < 0) {
        w |= kWaitStoneStock;
        bool quarry = false;
        for (const Building& q : buildings_)
            quarry = quarry || (q.state == BuildingState::Done && types_[q.type].quarry);
        if (!quarry) w |= kWaitNoQuarry;
    }
    if (b.planks_delivered + b.planks_reserved < cost_planks(b) && nearest_store(cx, cy, Good::Planks, 0, true) < 0) {   // M27
        w |= kWaitPlankStock;
        bool saw = false;
        for (const Building& q : buildings_)
            saw = saw || (q.state == BuildingState::Done && types_[q.type].mill && types_[q.type].mill_out == Good::Planks);
        if (!saw) w |= kWaitNoSawmill;
    }
    if (!site_supplied(b) && !(w & (kWaitTimberStock | kWaitStoneStock | kWaitPlankStock))) w |= kWaitHauling;
    if (site_has_trees(b)) w |= kWaitTrees;
    if (site_supplied(b) && !site_has_trees(b) && b.work_done < work_of(b)) w |= kWaitWork;
    // Ingen uten arbeidsplass: arbeidsfolk-jobbene (bæring, bygging, rydding) tas bare når arbeidsplassen er tom
    bool free_hand = false;
    for (size_t i = 0; i < agents_.size() && !free_hand; ++i)
        free_hand = can_work(static_cast<int>(i)) && workplace_[i] < 0;
    if (!free_hand) w |= kWaitNoHands;
    return w;
}

bool Settlement::site_open(const Building& b) const {
    return b.state == BuildingState::Site && b.unreachable_until <= tick_;
}

// Trær (og for steinbrudd: steinblokker) som må ryddes før bygging
bool Settlement::site_has_trees(const Building& b) const {
    const BuildingType& t = types_[b.type];
    for (int y = b.y; y < b.y + b.h; ++y)
        for (int x = b.x; x < b.x + b.w; ++x)
            if (b.covers(x, y) && clearable(objects_(x, y), t)) return true;
    return false;
}

int Settlement::access_tile(const Building& b, float x, float y, int region) const {
    const BuildingType& t = types_[b.type];
    if (t.walkable) return store_tile(b, x, y);
    if (region == -2) region = region_at(x, y);
    int best = -1;
    float best_d = 0;
    for (int yy = b.y - 1; yy <= b.y + b.h; ++yy)
        for (int xx = b.x - 1; xx <= b.x + b.w; ++xx) {
            if (b.covers(xx, yy)) continue;  // fotavtrykket
            // v0.68: en rute i et innhakk må ligge inntil tomta
            if (!b.mask.empty() && !b.covers(xx - 1, yy) && !b.covers(xx + 1, yy) && !b.covers(xx, yy - 1) &&
                !b.covers(xx, yy + 1))
                continue;
            if (!passable(xx, yy) || (region >= 0 && regions_(xx, yy) != region)) continue;
            int i = yy * cost_.w + xx;
            float d = dist2(x, y, i, cost_.w);
            if (best < 0 || d < best_d) { best = i; best_d = d; }
        }
    return best;
}

void Settlement::check_complete(Building& b) {
    if (b.state != BuildingState::Site || !site_supplied(b) || b.work_done < work_of(b) || site_has_trees(b)) return;
    complete(b);  // husholdningen med lavest id som lever og mangler hus, flytter inn
}

void Settlement::build_tick(int id) {
    Agent& a = agents_[id];
    Building& b = buildings_[a.job.dest_building];
    if (b.state != BuildingState::Site) { end_job(id); return; }
    ++logs_[id].build_ticks;   // livshistorie
    if (logs_[id].build_ticks % p_.skill_build_ticks == 0) practice(id, kSkillBuild);   // M53
    ++b.work_done;
    if (has_trait(id, t_handy_) && (tick_ + id) % p_.handy_every == 0 && b.work_done < work_of(b)) ++b.work_done;
    check_complete(b);
    if (b.state == BuildingState::Done) end_job(id);
}

// M24 «Byggevarer»: tømmer og stein fra lager til tomter, og stein fra steinbruddet når en tomt venter
bool Settlement::job_supply(int id) {
    Agent& a = agents_[id];
    // 1. Bære til byggetomt: nærmeste tomt som mangler tømmer eller stein, fra nærmeste lager med varen.
    //    Tømmer først; stein når tomta ikke mangler tømmer eller intet lager har tømmer (M8).
    {
        int best = -1, best_tile = -1;
        Good best_good = Good::Timber;
        float best_d = 0;
        const int stores[3] = {nearest_store(a.x, a.y, Good::Timber, 0, true), nearest_store(a.x, a.y, Good::Stone, 0, true),
                               nearest_store(a.x, a.y, Good::Planks, 0, true)};   // M27: bord
        if (stores[0] >= 0 || stores[1] >= 0 || stores[2] >= 0)
            for (const Building& b : buildings_) {
                if (!site_open(b)) continue;
                Good g;
                if (stores[0] >= 0 && b.timber_delivered + b.timber_reserved < cost_timber(b)) g = Good::Timber;
                else if (stores[1] >= 0 && b.stone_delivered + b.stone_reserved < cost_stone(b)) g = Good::Stone;
                else if (stores[2] >= 0 && b.planks_delivered + b.planks_reserved < cost_planks(b)) g = Good::Planks;
                else continue;
                float d = dist2(a.x, a.y, (b.y + b.h / 2) * cost_.w + b.x + b.w / 2, cost_.w);
                if (best >= 0 && d >= best_d) continue;
                if (access_tile(b, a.x, a.y) < 0) { if (region_at(a.x, a.y) == home_region_) mark_unreachable(b.id); continue; }
                best = b.id;
                best_good = g;
                best_d = d;
            }
        const int store = best >= 0 ? stores[best_good == Good::Stone ? 1 : best_good == Good::Planks ? 2 : 0] : -1;
        if (best >= 0) best_tile = store_tile(buildings_[store], a.x, a.y);
        if (best >= 0 && best_tile >= 0) {
            Building& st = buildings_[store];
            Building& site = buildings_[best];
            const int k = gi(best_good);
            const int missing = best_good == Good::Stone    ? cost_stone(site) - site.stone_delivered - site.stone_reserved
                              : best_good == Good::Planks ? cost_planks(site) - site.planks_delivered - site.planks_reserved
                                                          : cost_timber(site) - site.timber_delivered - site.timber_reserved;
            const Haul haul = haul_for(best_good, st.x + st.w * 0.5f, st.y + st.h * 0.5f, site.x + site.w * 0.5f, site.y + site.h * 0.5f);   // M61
            const int n = std::min({haul.carry, missing, st.stock[k] - st.stock_reserved_out[k]});   // M57: slede
            st.stock_reserved_out[k] += n;
            (best_good == Good::Stone ? site.stone_reserved : best_good == Good::Planks ? site.planks_reserved : site.timber_reserved) += n;
            a.job = Job{JobKind::HaulToSite, best_tile, store, best, 0, 0, n, best_good};
            if (n > goods_[k].carry) a.job.vehicle = haul.vehicle;
            request_path(id, best_tile);
            return true;
        }
    }
    // 1b. Stein fra steinbruddet til lager når en tomt venter på stein (ellers blir den liggende til alle er ledige)
    if (site_needs_stone() && job_from_stack(id, true)) return true;
    return false;
}

// M24 «Bygging»: arbeid på en tomt som har fått alt og er ryddet
bool Settlement::job_build(int id) {
    Agent& a = agents_[id];
    // 2. Bygge: tomt med alt tømmer levert og ryddet
    {
        int best = -1, best_tile = -1;
        float best_d = 0;
        for (const Building& b : buildings_) {
            if (!site_open(b) || !site_supplied(b) || b.work_done >= work_of(b) || site_has_trees(b)) continue;
            int tile = access_tile(b, a.x, a.y);
            if (tile < 0) { if (region_at(a.x, a.y) == home_region_) mark_unreachable(b.id); continue; }
            float d = dist2(a.x, a.y, tile, cost_.w);
            if (best < 0 || d < best_d) { best = b.id; best_tile = tile; best_d = d; }
        }
        if (best >= 0) {
            a.job = Job{JobKind::Build, best_tile, -1, best, 0, 1};
            request_path(id, best_tile);
            return true;
        }
    }
    return false;
}

// M24 «Rydding»: felle trær på tomtene
bool Settlement::job_clear(int id) {
    Agent& a = agents_[id];
    // 3. Rydde tomt: ureservert tre på en tomts fotavtrykk, felles fra en rute inntil
    {
        int best = -1, best_stand = -1, best_site = -1;
        float best_d = 0;
        for (const Building& b : buildings_) {
            if (!site_open(b)) continue;
            if (site_has_trees(b) && access_tile(b, a.x, a.y) < 0) { if (region_at(a.x, a.y) == home_region_) mark_unreachable(b.id); continue; }
            const BuildingType& t = types_[b.type];
            for (int y = b.y; y < b.y + b.h; ++y)
                for (int x = b.x; x < b.x + b.w; ++x) {
                    int i = y * cost_.w + x;
                    if (!b.covers(x, y)) continue;
                    if (!clearable(objects_[i], t) || tree_reserved_.count(i) || tile_unreachable(i)) continue;
                    float d = dist2(a.x, a.y, i, cost_.w);
                    if (best >= 0 && d >= best_d) continue;
                    int st = stand_tile(i);
                    const int region = region_at(a.x, a.y);
                    if (st < 0 || regions_[st] != region) st = access_tile(b, x + 0.5f, y + 0.5f, region);
                    if (st < 0) continue;
                    best = i;
                    best_stand = st;
                    best_site = b.id;
                    best_d = d;
                }
        }
        if (best >= 0) {
            tree_reserved_.insert(best);
            a.job = Job{JobKind::Clear, best, -1, best_site, 0, 0};
            request_path(id, best_stand);
            return true;
        }
    }
    return false;
}

// M24 «Varer til lager»: ved fra vedskjul, stein, fisk, ost og stokker på bakken
bool Settlement::job_haul(int id) {
    Agent& a = agents_[id];
    if (food_short() && job_cargo_in(id, true)) return true;   // M73: mat inn går foran annen frakt når den er knapp
    // Ved fra vedskjulets stakk til lager, stein fra steinbruddet (M8)
    if (job_from_shed(id)) return true;
    if (job_from_stack(id)) return true;
    if (job_from_barn(id)) return true;
    if (job_cargo_in(id, false) || job_cargo_out(id)) return true;   // M73: lasten ved bua og kaia
    // 4. Stokker på bakken hvor som helst → nærmeste lager med plass
    if (nearest_store(a.x, a.y, Good::Timber, goods_[gi(Good::Timber)].weight, false) >= 0) {
        int best = -1;
        float best_d = 0;
        for (auto& [tile, count] : ground_) {
            auto r = ground_reserved_.find(tile);
            int free = count - (r == ground_reserved_.end() ? 0 : r->second);
            if (free <= 0 || tile_unreachable(tile)) continue;
            float d = dist2(a.x, a.y, tile, cost_.w);
            if (best < 0 || d < best_d) { best = tile; best_d = d; }
        }
        if (best >= 0) {
            ++ground_reserved_[best];
            a.job = Job{JobKind::PickupGround, best, -1, -1, 0, 0};
            request_path(id, best);
            return true;
        }
    }
    if (job_take_down_fish(id) || job_hang_fish(id)) return true;   // M48
    return job_restock(id);
}

// Spilletest: kornlåven ble aldri fylt fordi kornet ble levert til nærmeste lager. Korn flyttes fra et lager der
// det råtner mer (spoil_factor) til kornlåven eller stabburet med minst svinn og plass – nærmeste ved likt svinn.
bool Settlement::job_restock(int id) {
    Agent& a = agents_[id];
    const Good good = Good::Grain;
    const int g = gi(good), weight = goods_[g].weight, carry = goods_[g].carry;
    auto usable = [&](const Building& b) {
        return b.state == BuildingState::Done && is_store(b) && store_takes(b, good) && b.unreachable_until <= tick_;
    };
    int dest = -1;
    float dest_f = 0, dest_d = 0;
    for (const Building& b : buildings_) {
        if (!usable(b) || store_free(b) < weight) continue;
        const float f = spoil_of(b);
        const float d = dist2(a.x, a.y, b.y * cost_.w + b.x, cost_.w);
        if (dest < 0 || f < dest_f || (f == dest_f && d < dest_d)) { dest = b.id; dest_f = f; dest_d = d; }
    }
    if (dest < 0) return false;
    int src = -1;
    float src_d = 0;
    for (const Building& b : buildings_) {
        if (!usable(b) || spoil_of(b) <= dest_f) continue;
        if (b.stock[g] - b.stock_reserved_out[g] <= 0) continue;
        const float d = dist2(a.x, a.y, b.y * cost_.w + b.x, cost_.w);
        if (src < 0 || d < src_d) { src = b.id; src_d = d; }
    }
    if (src < 0) return false;
    Building& s = buildings_[src];
    Building& t = buildings_[dest];
    const int n = std::min({carry, s.stock[g] - s.stock_reserved_out[g], store_free(t) / weight});
    const int tile = n > 0 ? store_tile(s, a.x, a.y) : -1;
    if (tile < 0 || store_tile(t, a.x, a.y) < 0) return false;
    s.stock_reserved_out[g] += n;
    t.stock_reserved_in += n * weight;
    a.job = Job{JobKind::Restock, tile, src, dest, 0, 0, n, good};
    request_path(id, tile);
    return true;
}

// M24: ett slag fellesarbeid
bool Settlement::try_work(int id, WorkKind w) {
    const Season season = this->season();
    auto ok = [&](bool found) { return feasible(id, found); };   // v1.05: umulige turer slipper neste jobb til
    switch (w) {
        case WorkKind::Bury: return ok(job_bury(id));
        case WorkKind::Firewood: return season != Season::Spring && season != Season::Summer && ok(job_firewood_house(id));
        case WorkKind::Field: return ok(job_from_field(id));
        case WorkKind::Hay: return season != Season::Winter && ok(job_from_rack(id));
        case WorkKind::Supply: return ok(job_aid(id)) || ok(job_market(id)) || (cargo_due() && (ok(job_cargo_out(id)) || ok(job_cargo_in(id, false)))) ||   // M62: turen til tettstedet; M73: varene til og fra bua når det haster
                                      ok(job_supply(id));
        case WorkKind::Build: return ok(job_build(id)) || ok(job_install(id)) || ok(job_refit(id)) || ok(job_road(id));   // M42: glass og ovn; v0.86: ombygging
        case WorkKind::Repair: return ok(job_repair(id));
        case WorkKind::Clear: return ok(job_clear(id));
        case WorkKind::Haul: return ok(job_haul(id));
        default: return false;
    }
}

// Fellesarbeid etter spillerens prioriteter (høy før vanlig før lav, like i fast rekkefølge). only_high: bare
// slagene på høy – de tas også av folk med arbeidsplass, før arbeidsplassen.
// Spilletest: med like prioriteter bar folk korn det var nok av mens høyet ble liggende. Når det tørre høyet
// rekker færre dager enn maten, tas høy foran åker – og i åkerarbeidet tas enga først.
bool Settlement::hay_urgent() const {
    if (hay_urgent_tick_ == tick_) return hay_urgent_;
    hay_urgent_tick_ = tick_;
    hay_urgent_ = false;
    const float hay_per_day = hay_need_per_day();   // M35: alle dyr
    if (hay_per_day <= 0) return false;
    const double hay = static_cast<double>(goods_in_world(Good::Hay));   // bare tørt høy, ikke gras på eng og hesje
    double food = 0;
    for (Good g : kFoodGoods) food += static_cast<double>(goods_in_world(g));
    const float eat = grain_per_day();
    hay_urgent_ = eat <= 0 || hay / hay_per_day < food / eat;
    return hay_urgent_;
}

bool Settlement::job_labourer(int id, bool only_high) {
    if (only_high && !heeds_high(id)) return false;   // trassig: gjør sitt eget hver tredje dag
    // Rekkefølgen innen samme prioritet: fast, men høy foran åker når høyet haster
    std::array<int, kWorkKinds> order;
    for (int w = 0; w < kWorkKinds; ++w) order[w] = w;
    if (work_priority_[static_cast<int>(WorkKind::Hay)] == work_priority_[static_cast<int>(WorkKind::Field)] &&
        hay_urgent())
        std::swap(order[static_cast<int>(WorkKind::Hay)], order[static_cast<int>(WorkKind::Field)]);
    for (int p = kPriorityHigh; p >= (only_high ? kPriorityHigh : kPriorityLow); --p)
        for (int w : order)
            if (work_priority_[w] == p && try_work(id, static_cast<WorkKind>(w))) return true;
    return false;  // vandre rundt hjemmet
}

void Settlement::arrive(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    {   // v0.93: den som henter eller leverer ved et lager og begynner å bli sulten, fyller på nista (lange bæreturer)
        const int at = j.kind == JobKind::Deliver ? j.dest_building : j.stage == 0 ? j.building : -1;
        if (j.kind != JobKind::Eat && needs_[id].hunger >= p_.pack_visit_hunger && at >= 0 && at < static_cast<int>(buildings_.size()) &&
            buildings_[at].state == BuildingState::Done && is_store(buildings_[at]))
            pack_meal(id, buildings_[at]);
    }
    switch (j.kind) {
        case JobKind::PickupGround: {
            auto r = ground_reserved_.find(j.target);
            if (r != ground_reserved_.end() && --r->second <= 0) ground_reserved_.erase(r);
            auto g = ground_.find(j.target);
            if (g == ground_.end()) { end_job(id); return; }
            a.carry = 1;
            a.carry_good = Good::Timber;
            Haul haul;
            if (g->second > 1) {   // M61: med hest tas flere stokker fra samme haug
                const int s = nearest_store(a.x, a.y, Good::Timber, goods_[gi(Good::Timber)].weight, false);
                const auto rr = ground_reserved_.find(j.target);
                const int others = rr == ground_reserved_.end() ? 0 : rr->second;
                if (s >= 0) {
                    const Building& st = buildings_[s];
                    haul = haul_for(Good::Timber, a.x, a.y, st.x + st.w * 0.5f, st.y + st.h * 0.5f);
                    const int room = store_free(st) / std::max(1, goods_[gi(Good::Timber)].weight);
                    if (haul.vehicle != kVehicleNone) a.carry = std::max(1, std::min({haul.carry, g->second - others, room}));
                }
            }
            if ((g->second -= a.carry) <= 0) ground_.erase(g);
            j = Job{};
            if (!job_deliver(id)) { end_job(id); return; }
            if (a.carry > 1) a.job.vehicle = haul.vehicle;
            return;
        }
        case JobKind::FightFire:   // M47
            arrive_fire(id);
            return;
        case JobKind::CargoIn:     // M73
        case JobKind::CargoOut:
            arrive_cargo(id);
            return;
        case JobKind::DropLogs:    // M56
            arrive_drop_logs(id);
            return;
        case JobKind::BuildRoad: {   // M61
            auto it = road_plan_.find(j.target);
            if (it == road_plan_.end()) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            j.ticks_left = it->second;
            return;
        }
        case JobKind::Market:      // M62
            arrive_market(id);
            return;
        case JobKind::RoadOut:     // M73
            arrive_road_out(id);
            return;
        case JobKind::Aid:         // M72
            arrive_aid(id);
            return;
        case JobKind::Depart:
            j.stage = 1;
            a.state = AgentState::Working;
            j.ticks_left = static_cast<int>(ticks_per_day()) / 4 + 1;
            return;
        case JobKind::HangFish:      // M48
        case JobKind::TakeDownFish:
            arrive_fish_rack(id);
            return;
        case JobKind::Install: {   // M42: ved lageret ta glasset eller ovnen, ved huset sette det inn
            Building& h = buildings_[j.dest_building];
            if (j.stage == 0) {
                Building& st = buildings_[j.building];
                st.stock_reserved_out[gi(j.good)] -= j.amount;
                st.stock[gi(j.good)] -= j.amount;
                a.carry = j.amount;
                a.carry_good = j.good;
                j.stage = 1;
                const int tile = access_tile(h, a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            if (arrive_refit(id)) return;   // v0.86: ombygging
            if (j.good == Good::Glass) { h.glass_reserved -= j.amount; h.glass += a.carry; }
            else if (j.good == Good::Tar) { h.tar_reserved -= j.amount; h.tar += a.carry; }   // M49
            else { h.stove_reserved -= j.amount; h.stove = true; }
            consumed_[gi(j.good)] += a.carry;
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::Restock: {   // ved lageret: ta kornet og bær det til kornlåven eller stabburet
            Building& st = buildings_[j.building];
            const int g = gi(j.good), units = j.amount * goods_[g].weight, dest = j.dest_building;
            st.stock_reserved_out[g] -= j.amount;
            st.stock[g] -= j.amount;
            a.carry = j.amount;
            a.carry_good = j.good;
            const int tile = store_tile(buildings_[dest], a.x, a.y);
            if (tile < 0) {   // plassen holdes ikke lenger: lever til nærmeste lager
                buildings_[dest].stock_reserved_in -= units;
                j = Job{};
                if (!job_deliver(id)) end_job(id);
                return;
            }
            j = Job{JobKind::Deliver, tile, -1, dest, 0, 1, units};   // plassen er alt reservert
            request_path(id, tile);
            return;
        }
        case JobKind::Deliver: {
            Building& b = buildings_[j.dest_building];
            b.stock_reserved_in -= j.amount;
            b.stock[gi(a.carry_good)] += a.carry;
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::HaulToSite: {
            if (j.stage == 0) {  // ved lageret: ta det som er reservert (én stokk, eller stein)
                Building& st = buildings_[j.building];
                st.stock_reserved_out[gi(j.good)] -= j.amount;
                st.stock[gi(j.good)] -= j.amount;
                a.carry = j.amount;
                a.carry_good = j.good;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }  // leveres til lager neste gang
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& site = buildings_[j.dest_building];
            if (j.good == Good::Stone) {
                site.stone_reserved -= j.amount;
                site.stone_delivered += a.carry;
            } else if (j.good == Good::Planks) {   // M27
                site.planks_reserved -= j.amount;
                site.planks_delivered += a.carry;
            } else {
                site.timber_reserved -= j.amount;
                site.timber_delivered += a.carry;
            }
            a.carry = 0;
            check_complete(site);
            end_job(id);
            return;
        }
        case JobKind::Build: {
            Building& b = buildings_[j.dest_building];
            if (b.state != BuildingState::Site) { end_job(id); return; }
            a.state = AgentState::Working;
            return;
        }
        case JobKind::Eat:
            a.detour = 1.f;   // v1.05
            a.state = AgentState::Working;
            j.ticks_left = p_.eat_ticks;
            return;
        case JobKind::Sow:
        case JobKind::Harvest: {
            a.state = AgentState::Working;
            const BuildingType& t = crop_type_of(buildings_[j.building]);   // M74
            const int base = j.kind == JobKind::Sow ? t.sow_ticks : t.harvest_ticks;
            float speed = 1.f + horse_bonus();   // M35: hestene
            if (j.kind == JobKind::Harvest && t.meadow) speed += p_.mower_bonus * static_cast<float>(mowers_in_use());   // M42
            if (j.kind == JobKind::Sow) speed += p_.plough_bonus * static_cast<float>(ploughs_in_use());   // M65
            j.ticks_left = std::max(1, static_cast<int>(std::lround(base / speed)));
            return;
        }
        case JobKind::HaulFromStack: {
            Building& src = buildings_[j.building];
            const StackRef st = stack_of(src);
            *st.reserved -= j.amount;
            if (types_[src.type].hay_rack) rack_took(src, j.amount);
            else *st.stack -= j.amount;
            a.carry_good = st.good;
            a.carry = j.amount;
            // Plassen i lageret ble holdt; slipp den rett før leveringen reserverer på nytt
            if (j.dest_building >= 0) buildings_[j.dest_building].stock_reserved_in -= a.carry * goods_[gi(a.carry_good)].weight;
            const uint8_t vehicle = j.vehicle;   // M61
            j = Job{};
            if (!job_deliver(id)) end_job(id);
            else a.job.vehicle = vehicle;
            return;
        }
        case JobKind::FetchTimber: {
            if (j.stage == 0 && j.building < 0) {   // v0.97: stokken på bakken
                auto r = ground_reserved_.find(j.amount);
                if (r != ground_reserved_.end() && --r->second <= 0) ground_reserved_.erase(r);
                auto g = ground_.find(j.amount);
                if (g == ground_.end()) { --buildings_[j.dest_building].timber_reserved_in; end_job(id); return; }
                if (--g->second <= 0) ground_.erase(g);
            } else if (j.stage == 0) {  // ved lageret: ta én stokk og gå til vedskjulet
                Building& st = buildings_[j.building];
                --st.stock_reserved_out[gi(Good::Timber)];
                --st.stock[gi(Good::Timber)];
            }
            if (j.stage == 0) {
                a.carry = 1;
                a.carry_good = Good::Timber;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& shed = buildings_[j.dest_building];
            --shed.timber_reserved_in;
            shed.timber_in += a.carry;
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::Repair: {
            if (j.stage == 0) {  // M11: ved lageret: ta én stokk og gå til bygget
                Building& st = buildings_[j.building];
                --st.stock_reserved_out[gi(Good::Timber)];
                --st.stock[gi(Good::Timber)];
                a.carry = 1;
                a.carry_good = Good::Timber;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            if (buildings_[j.dest_building].state != BuildingState::Done) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            j.ticks_left = p_.repair_ticks;
            return;
        }
        case JobKind::FetchHay: {
            if (j.stage == 0) {  // ved kilden: ta høyet og gå til fjøset
                Building& s = buildings_[j.building];
                if (types_[s.type].hay_rack) {
                    s.hay_reserved_out -= j.amount;
                    rack_took(s, j.amount);
                } else {
                    s.stock_reserved_out[gi(Good::Hay)] -= j.amount;
                    s.stock[gi(Good::Hay)] -= j.amount;
                }
                a.carry = j.amount;
                a.carry_good = Good::Hay;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }  // leveres til lager neste gang
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& barn = buildings_[j.dest_building];
            barn.hay_reserved_in -= j.amount;
            barn.hay += a.carry;
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::HangHay: {
            if (j.stage == 0) {  // ved slåttengas stakk: ta graset og gå til hesja
                Building& m = buildings_[j.building];
                m.stack_reserved -= j.amount;
                m.grain_stack -= j.amount;
                a.carry = j.amount;
                a.carry_good = Good::Grass;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }  // henges et annet sted neste gang
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& d = buildings_[j.dest_building];
            if (d.state != BuildingState::Done) {
                release_job(a);
                if (!job_deliver(id)) end_job(id);
                return;
            }
            if (types_[d.type].hay_rack) {   // tørrheten blir et snitt vektet etter mengde
                d.hay_reserved_in -= j.amount;
                d.dryness = d.dryness * d.hay / static_cast<float>(d.hay + a.carry);
                d.hay += a.carry;
            } else if (d.opt(kOptHayloft) && !types_[d.type].meadow) {   // M45: høyloftet – graset blir høy inne
                d.hay_reserved_in -= j.amount;
                const int hay = static_cast<int>(std::floor(a.carry * p_.hayloft_share));
                consumed_[gi(Good::Grass)] += a.carry;
                produced_[gi(Good::Hay)] += hay;
                d.hay += hay;
            } else {
                d.grain_stack += a.carry;    // tilbake i slåttengas stakk
            }
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::Milk: {
            const Building& b = buildings_[j.building];
            if (b.state != BuildingState::Done) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            j.ticks_left = types_[b.type].milk_ticks;
            return;
        }
        case JobKind::Chop:
            a.state = AgentState::Working;
            j.ticks_left = types_[buildings_[j.building].type].chop_ticks;
            if (has_trait(id, t_strong_)) j.ticks_left = std::max(1, static_cast<int>(std::lround(j.ticks_left * p_.strong_factor)));
            return;
        case JobKind::Quarry: {
            const Building& b = buildings_[j.building];
            if (b.state != BuildingState::Done) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            j.ticks_left = static_cast<int>(std::lround(types_[b.type].quarry_ticks / std::max(p_.quarry_min_stone, b.quarry_richness)));
            if (has_trait(id, t_strong_)) j.ticks_left = std::max(1, static_cast<int>(std::lround(j.ticks_left * p_.strong_factor)));
            return;
        }
        case JobKind::Explore:   // M22: undersøk stedet
            a.state = AgentState::Working;
            j.ticks_left = j.dest_building >= static_cast<int>(explored_.size())   // M37: langtur
                               ? static_cast<int>(std::lround(p_.expedition_days * ticks_per_day()))
                               : p_.explore_ticks;
            return;
        case JobKind::Bury: {   // M23
            Corpse& c = corpses_[j.dest_building];
            const Building& g = buildings_[j.building];
            if (j.stage == 0) {   // ved liket: løft det og gå til gravplassen; følget inviteres
                if (c.state != CorpseState::Lying || g.state != BuildingState::Done) { release_job(a); end_job(id); return; }
                c.state = CorpseState::Carried;
                if (j.amount == 0) invite_mourners(j.dest_building);
                j.stage = 1;
                const int tile = access_tile(g, a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            if (j.amount == 1) invite_mourners(j.dest_building);   // v1.05: restene av en savnet er hjemme
            a.state = AgentState::Working;   // grav
            j.stage = 2;
            j.ticks_left = p_.dig_ticks;
            j.amount = 0;
            return;
        }
        case JobKind::FetchManure: {   // M25
            if (j.stage == 0) {   // i fjøset: ta møkka og gå til jordstykket
                Building& barn = buildings_[j.building];
                barn.manure_reserved -= j.amount;
                j.amount = std::min(j.amount, barn.manure);
                barn.manure -= j.amount;
                j.stage = 1;
                Building& f = buildings_[j.dest_building];
                const int tile = f.state == BuildingState::Done ? access_tile(f, a.x, a.y) : -1;
                if (tile < 0 || j.amount <= 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& f = buildings_[j.dest_building];
            f.fertilize_reserved -= j.amount;
            f.fertilized += j.amount;
            end_job(id);
            return;
        }
        case JobKind::Mourn:   // M23: bli ved graven til gravferden er over
            a.state = AgentState::Working;
            j.ticks_left = std::max<int64_t>(1, needs_[id].mourn_until - tick_);
            return;
        case JobKind::FetchToMill: {   // M26
            if (j.stage == 0) {  // ved lageret: ta varen og gå til kvernhuset eller sagbruket
                Building& st = buildings_[j.building];
                st.stock_reserved_out[gi(j.good)] -= j.amount;
                st.stock[gi(j.good)] -= j.amount;
                // Det er langt mellom lager og bekk: er hun sulten, spiser hun en matbit her
                if (needs_[id].hunger >= p_.snack_at)
                    for (Good f : kFoodGoods)
                        if (st.stock[gi(f)] - st.stock_reserved_out[gi(f)] > 0) {
                            --st.stock[gi(f)];
                            ++consumed_[gi(f)];
                            needs_[id].hunger = 0;
                            break;
                        }
                a.carry = j.amount;
                a.carry_good = j.good;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& m = buildings_[j.dest_building];
            if (mill_extra_of(m) > 0 && j.good == types_[m.type].mill_extra) {   // M49: kull
                m.mill_extra_reserved -= j.amount;
                m.mill_extra_stock += a.carry;
            } else {
                m.mill_in_reserved -= j.amount;
                m.mill_in_stock += a.carry;
            }
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::Grind: {   // M26: malingen går etter vannkraften, ikke etter mølleren
            const Building& b = buildings_[j.building];
            if (b.state != BuildingState::Done) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            const float speed = std::clamp(b.mill_power / p_.mill_power_ref, p_.mill_slowest, 1.f);
            j.ticks_left = static_cast<int>(std::lround(types_[b.type].mill_ticks / speed /
                                                        upgraded(b, types_[b.type].upgrade_speed)));   // M45
            if (b.kiln_left > 0) {   // M49: en ny kølbrenner tar over brenningen
                Building& k = buildings_[j.building];
                j.ticks_left = k.kiln_left;
                k.kiln_left = 0;
                k.kiln_idle_from = -1;
            }
            return;
        }
        case JobKind::Fish: {   // M14: «sterk» gjelder ikke fiske
            const Building& b = buildings_[j.building];
            if (b.state != BuildingState::Done) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            const float floor = types_[b.type].hunt ? p_.hunt_floor : p_.fish_min;   // M29: utjaktet vilt
            j.ticks_left = static_cast<int>(std::lround(types_[b.type].fish_ticks / std::max(floor, b.fish_richness)));
            return;
        }
        case JobKind::HaulFirewood: {
            if (j.stage == 0) {  // ved kilden: ta veden og gå til huset
                Building& s = buildings_[j.building];
                if (types_[s.type].firewood_per_timber > 0) {
                    s.firewood_reserved_out -= j.amount;
                    s.firewood -= j.amount;
                } else {
                    s.stock_reserved_out[gi(Good::Firewood)] -= j.amount;
                    s.stock[gi(Good::Firewood)] -= j.amount;
                }
                a.carry = j.amount;
                a.carry_good = Good::Firewood;
                j.stage = 1;
                int tile = access_tile(buildings_[j.dest_building], a.x, a.y);
                if (tile < 0) { release_job(a); end_job(id); return; }
                j.target = tile;
                request_path(id, tile);
                return;
            }
            Building& h = buildings_[j.dest_building];
            h.firewood_reserved_in -= j.amount;
            h.firewood += a.carry;
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::WarmUp:
            a.detour = 1.f;
            a.state = AgentState::Working;
            return;
        case JobKind::Fell:
        case JobKind::Clear: {
            const bool boulder = j.kind == JobKind::Clear && object_kind(objects_[j.target]) == kOBoulder;
            if (!is_tree(objects_[j.target]) && !boulder) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            j.ticks_left = p_.fell_base + p_.fell_per_size * object_size(objects_[j.target]);
            if (has_trait(id, t_strong_)) j.ticks_left = std::max(1, static_cast<int>(std::lround(j.ticks_left * p_.strong_factor)));
            return;
        }
        default:
            end_job(id);
            return;
    }
}

void Settlement::finish_work(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    ++logs_[id].done[static_cast<int>(j.kind)];   // livshistorie
    practice(id, skill_of_job(j.kind));            // M53
    if (j.kind == JobKind::FightFire) { finish_fire(id); end_job(id); return; }   // M47
    if (j.kind == JobKind::BuildRoad) {   // M61
        finish_road(id);
        end_job(id);
        // M73: før gikk hun hele veien hjem etter hver rute, og veien stanset 300 ruter ute
        if (!time_to_eat(id, false) && !time_to_warm(id, false)) job_road(id, true);
        return;
    }
    if (j.kind == JobKind::RoadOut) { finish_road_out(id); return; }              // M73
    if (j.kind == JobKind::Aid) { finish_aid(id); return; }                       // M72
    if (j.kind == JobKind::Depart) { end_job(id); return; }                       // spiser om hen trenger det, og venter videre
    if (j.kind == JobKind::Market) { finish_market(id); return; }                  // M62
    if (j.kind == JobKind::Install && is_refit_good(j.good)) { finish_refit_work(id); end_job(id); return; }   // v0.86
    if (j.kind == JobKind::Clear && object_kind(objects_[j.target]) == kOBoulder) {
        // M8: steinblokk på et steinbrudds tomt: borte, gir ingenting
        remove_object(static_cast<size_t>(j.target));
        tree_reserved_.erase(j.target);
        if (occupied_[j.target] >= 0) check_complete(buildings_[occupied_[j.target]]);
    } else if (j.kind == JobKind::Fell || j.kind == JobKind::Clear) {
        int size = object_size(objects_[j.target]);
        int yield = timber_yield(size);
        add_stump(j.target, objects_[j.target]);   // v0.95: skogen vokser igjen
        if (!young_.empty()) young_[j.target] = 0;
        remove_object(static_cast<size_t>(j.target));
        produced_[gi(Good::Timber)] += yield;
        int x = static_cast<int>(std::floor(a.x)), y = static_cast<int>(std::floor(a.y));
        ground_[y * cost_.w + x] += yield;
        tree_reserved_.erase(j.target);
        // Også en tømmerhoggers tre kan stå på en tomt (plassert etter at hun tok jobben)
        if (occupied_[j.target] >= 0) check_complete(buildings_[occupied_[j.target]]);
    } else if (j.kind == JobKind::Sow || j.kind == JobKind::Harvest) {
        Building& b = buildings_[j.building];
        const BuildingType& t = crop_type_of(b);   // M74
        const int k = (j.target / cost_.w - b.y) * b.w + j.target % cost_.w - b.x;
        // Frosten kan ha tatt ruta mens hun arbeidet: da blir det ingenting
        if (j.kind == JobKind::Sow && b.field[k] == FieldTile::Fallow && sow_allowed(b)) {
            b.field[k] = FieldTile::Sown;
            b.sow_day[k] = static_cast<int16_t>(day_of_year());
        } else if (j.kind == JobKind::Harvest && b.field[k] == FieldTile::Ripe) {
            // M12: på slåttenga er det kyrne har beitet, borte; ruta kan være helt nedbeitet
            const float yy = t.crop_good() == Good::Potato ? 1.f + (year_yield() - 1.f) * p_.potato_year : year_yield();   // M45
            const float base = t.yield_per_tile * field_fertility(b, j.target) * soil_factor(b) * yy * manure_factor(b) *   // M18, M25
                               (b.opt(kOptFence) ? p_.fence_bonus : 1.f) * (b.opt(kOptClear) ? p_.clear_bonus : 1.f) *   // M45
                               (t.crop_good() == Good::Grain && threshing() ? p_.thresher_yield : 1.f);   // M65
            const int n = t.meadow ? static_cast<int>(std::lround(base * (1.f - b.grazed)))
                                   : std::max(1, static_cast<int>(std::lround(base)));
            b.field[k] = FieldTile::Fallow;
            b.stack_good = t.crop_good();   // M74
            ++b.harvested;
            b.grain_stack += n;
            produced_[gi(t.crop_good())] += n;
        }
        b.reserved_tile[k] = 0;
    } else if (j.kind == JobKind::Quarry) {
        Building& b = buildings_[j.building];
        --b.quarry_reserved;
        ++b.stone_stack;
        ++produced_[gi(types_[b.type].quarry_good)];   // M28: stein eller myrmalm
    } else if (j.kind == JobKind::Bury) {   // M23: venter på følget (høyst funeral_wait), så senkes liket
        if (j.amount < p_.funeral_wait && !mourners_present(j.dest_building)) {
            j.amount += 10;
            j.ticks_left = 10;
            return;
        }
        bury(id, j.dest_building);
        return;
    } else if (j.kind == JobKind::Mourn) {   // M23: gravferden ble ikke noe av mens hun ventet
        needs_[id].mourn_for = -1;
    } else if (j.kind == JobKind::Explore) {   // M22
        const int cw = explored_.w, cells = static_cast<int>(explored_.size());
        if (j.dest_building >= cells) {   // M37: tilbake fra nabodalen
            const int dir = (j.dest_building - cells) & 7;
            neighbours_explored_ |= static_cast<uint8_t>(1u << dir);
            events_.push_back({tick_, EventKind::NeighbourExplored, dir, id});
        } else
            explore_cells(j.dest_building % cw, j.dest_building / cw, p_.explore_reach);
    } else if (j.kind == JobKind::Grind) {   // M26
        Building& b = buildings_[j.building];
        const BuildingType& t = types_[b.type];
        --b.grind_reserved;
        b.mill_in_stock -= t.mill_batch;
        const int ex = mill_extra_of(b);   // M49: kull
        b.mill_extra_stock -= ex;
        consumed_[gi(t.mill_extra)] += ex;
        const int yield = mill_yield_of(b);   // M45: oppgangssag
        b.mill_stack += yield;
        consumed_[gi(b.mill_in_good)] += t.mill_batch;   // M31
        produced_[gi(b.mill_out_good)] += yield;   // M65
    } else if (j.kind == JobKind::Fish) {   // M14
        Building& b = buildings_[j.building];
        --b.fish_reserved;
        if (types_[b.type].boat) boat_trip(b);   // M34: båten kan ta mer enn én fisk
        else {
            ++b.fish_stack;
            ++produced_[gi(types_[b.type].catch_good())];
            if (types_[b.type].hunt && ++hunt_meat_count_ % p_.hide_per_meat == 0)   // M35: skinn fra jakta
                store_direct(Good::Hide, 1, b.x + b.w * 0.5f, b.y + b.h * 0.5f);
        }
        if (types_[b.type].hunt) {   // M29: viltet jaktes ned for alle jegerbuer i nærheten
            const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
            const float d2 = static_cast<float>(p_.hunt_share_dist) * p_.hunt_share_dist;
            for (Building& o : buildings_) {
                if (!types_[o.type].hunt || o.state != BuildingState::Done) continue;
                const float dx = o.x + o.w * 0.5f - cx, dy = o.y + o.h * 0.5f - cy;
                if (dx * dx + dy * dy <= d2) o.fish_richness *= 1.f - p_.hunt_take;
            }
        }
    } else if (j.kind == JobKind::Milk) {
        Building& b = buildings_[j.building];
        --b.milk_reserved;
        --b.milk_ready;
        ++b.cheese_stack;
        ++produced_[gi(Good::Cheese)];
    } else if (j.kind == JobKind::Chop) {
        Building& b = buildings_[j.building];
        --b.chop_reserved;
        --b.timber_in;
        const int wood = firewood_yield(b);   // M45: sagkrakk
        b.firewood += wood;
        ++consumed_[gi(Good::Timber)];
        produced_[gi(Good::Firewood)] += wood;
    } else if (j.kind == JobKind::Repair) {   // M11: stokken er brukt
        Building& b = buildings_[j.dest_building];
        --b.repair_reserved;
        b.condition = std::min(1.f, b.condition + restore_of(b));
        if (b.condition >= 1.f) b.repairing = false;
        a.carry = 0;
        ++consumed_[gi(Good::Timber)];
    } else if (j.kind == JobKind::Eat) {
        Building& st = buildings_[j.building];
        --st.stock_reserved_out[gi(j.good)];
        --st.stock[gi(j.good)];
        ++consumed_[gi(j.good)];
        needs_[id].hunger = 0;
        pack_meal(id, st, j.amount);   // v0.93, M63: veiarbeidere tar med mer
    }
    end_job(id);
}

void Settlement::assign_workers() {
    for (Building& b : buildings_) {
        if (b.state != BuildingState::Done || slots_of(b) <= 0) continue;
        // M6: den som ikke lenger er i arbeidsalder (blitt for gammel), slutter
        for (size_t k = 0; k < b.workers.size();) {
            const int pid = b.workers[k];
            if (can_work(pid) && kaar_can_work_at(pid, types_[b.type])) { ++k; continue; }
            b.workers.erase(b.workers.begin() + static_cast<long>(k));
            workplace_[pid] = -1;
            Agent& a = agents_[pid];
            if (active_search_ == pid) active_search_ = -1;
            release_job(a);
            drop_carry(a);
            a.state = AgentState::Idle;
            a.path.clear();
            a.path_i = 0;
            a.wait = 0;
        }
        // For mange: frigjør høyest id først; de slipper det de bærer
        std::sort(b.workers.begin(), b.workers.end());
        while (static_cast<int>(b.workers.size()) > b.workers_wanted) {
            int pid = b.workers.back();
            b.workers.pop_back();
            workplace_[pid] = -1;
            Agent& a = agents_[pid];
            if (active_search_ == pid) active_search_ = -1;
            release_job(a);
            drop_carry(a);
            a.state = AgentState::Idle;
            a.path.clear();
            a.path_i = 0;
            a.wait = 0;
        }
        // For få: nærmeste arbeidsføre uten arbeidsplass. En arbeidsfolk-jobb avbrytes (som i SoS); den som
        // spiser eller varmer seg, får være i fred. Det hun bærer, leverer hun først.
        const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
        const int skill = skill_of_building(types_[b.type]);   // M53: den flinkeste først, så den nærmeste
        while (static_cast<int>(b.workers.size()) < b.workers_wanted) {
            int best = -1, best_lvl = -1;
            float best_d = 0;
            for (size_t k = 0; k < agents_.size(); ++k) {
                const Agent& a = agents_[k];
                if (workplace_[k] >= 0 || a.job.kind == JobKind::Eat || a.job.kind == JobKind::WarmUp) continue;
                if (!can_work(static_cast<int>(k)) || !kaar_can_work_at(static_cast<int>(k), types_[b.type])) continue;
                const int lvl = skill >= 0 ? founders_.people[k].skills[skill] : 0;
                float dx = a.x - cx, dy = a.y - cy, d = dx * dx + dy * dy;
                if (best < 0 || lvl > best_lvl || (lvl == best_lvl && d < best_d)) { best = static_cast<int>(k); best_d = d; best_lvl = lvl; }
            }
            if (best < 0) break;
            workplace_[best] = b.id;
            life(best, LifeKind::Workplace, b.id);
            b.workers.push_back(best);
            Agent& a = agents_[best];
            if (active_search_ == best) active_search_ = -1;
            release_job(a);
            a.state = AgentState::Idle;  // avbryt vandring eller arbeidsfolk-jobb
            a.path.clear();
            a.path_i = 0;
            a.wait = 0;
        }
    }
}

}  // namespace sots
