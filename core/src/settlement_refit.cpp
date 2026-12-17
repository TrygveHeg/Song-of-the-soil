// v0.86: ombygging – byggevalg som legges til et ferdig bygg (tak over lageret, steingjerde rundt åkeren …).
// Bygget er i bruk hele tiden. Materialene bæres fra lageret som ved innsetting av glass (JobKind::Install), og for
// hver last arbeider bæreren en stund ved bygget. Når alt er levert og arbeidet er gjort, får bygget valget.
#include "sots/settlement.hpp"

#include <algorithm>

namespace sots {

namespace {
constexpr Good kRefitGoods[3] = {Good::Timber, Good::Stone, Good::Planks};
int refit_index(Good g) { return g == Good::Timber ? 0 : g == Good::Stone ? 1 : g == Good::Planks ? 2 : -1; }
}  // namespace

bool Settlement::is_refit_good(Good g) { return refit_index(g) >= 0; }

int& Settlement::delivered_of(Building& b, int k) {
    return k == 0 ? b.timber_delivered : k == 1 ? b.stone_delivered : b.planks_delivered;
}

// Valg som kan legges til senere: alt bygget kan ha og ikke har, unntatt det som hører til selve reisingen
// (grunnmur, steinvegger, to etasjer, rask byggemåte)
int Settlement::refit_allowed(const Building& b) const {
    if (b.state != BuildingState::Done || b.refit != 0 || b.type < 0) return 0;
    const BuildingType& t = types_[b.type];
    if (t.bridge || t.auto_place) return 0;
    const int fixed = kOptFoundation | kOptStone | kOptFloors | kOptQuick;
    return t.allowed_options() & ~b.options() & ~fixed;
}

BuildCost Settlement::refit_cost(const Building& b, int add) const {
    const int old_o = b.options(), new_o = old_o | add;
    const Building a = plan_building(b.type, b.w, b.h, old_o, b.mask);
    const Building n = plan_building(b.type, b.w, b.h, new_o, b.mask);
    BuildCost c;
    c.timber = std::max(0, cost_timber(n) - cost_timber(a));
    c.stone = std::max(0, cost_stone(n) - cost_stone(a));
    c.planks = std::max(0, cost_planks(n) - cost_planks(a));
    // Arbeidet: det valget legger til, men aldri under en tidel av byggets eget arbeid (det må rives og settes opp)
    c.work = std::max({work_of(n) - work_of(a), work_of(a) / 10, p_.refit_min_work});
    return c;
}

void Settlement::start_refit(Building& b, int add) {
    const BuildCost c = refit_cost(b, add);
    b.refit = add;
    b.refit_need[0] = c.timber;
    b.refit_need[1] = c.stone;
    b.refit_need[2] = c.planks;
    for (int k = 0; k < 3; ++k) b.refit_got[k] = b.refit_reserved[k] = 0;
    b.refit_units = std::max(1, c.timber + c.stone + c.planks);   // uten materialer: én arbeidsøkt
    b.refit_work = c.work;
    b.refit_done = b.refit_working = 0;
}

void Settlement::finish_refit(Building& b) {
    const int o = b.options() | b.refit;
    const int add = b.refit;
    b.refit = 0;
    for (int k = 0; k < 3; ++k) b.refit_need[k] = b.refit_got[k] = b.refit_reserved[k] = 0;
    b.refit_units = b.refit_work = b.refit_done = b.refit_working = 0;
    apply_options(b, o);
    events_.push_back({tick_, EventKind::Refitted, b.id, add});
}

bool Settlement::refit_materials_in(const Building& b) const {
    for (int k = 0; k < 3; ++k)
        if (b.refit_got[k] < b.refit_need[k]) return false;
    return true;
}

int Settlement::refit_ticks_per_unit(const Building& b) const {
    return std::max(1, b.refit_work / std::max(1, b.refit_units));
}

// Fellesarbeid (under «Bygging»): bær materialer til et bygg som bygges om, eller gjør det som er igjen av arbeidet
bool Settlement::job_refit(int id) {
    Agent& a = agents_[id];
    for (Building& h : buildings_) {
        if (h.state != BuildingState::Done || h.refit == 0 || h.unreachable_until > tick_) continue;
        for (int k = 0; k < 3; ++k) {
            const Good g = kRefitGoods[k];
            const int want = h.refit_need[k] - h.refit_got[k] - h.refit_reserved[k];
            if (want <= 0) continue;
            const int s = nearest_store(a.x, a.y, g, 0, true);
            if (s < 0) continue;
            Building& st = buildings_[s];
            const int avail = st.stock[gi(g)] - st.stock_reserved_out[gi(g)];
            if (avail <= 0) continue;
            const int n = std::min({want, avail, goods_[gi(g)].carry});
            const int tile = store_tile(st, a.x, a.y);
            if (tile < 0 || access_tile(h, a.x, a.y) < 0) continue;
            st.stock_reserved_out[gi(g)] += n;
            h.refit_reserved[k] += n;
            a.job = Job{JobKind::Install, tile, s, h.id, 0, 0, n, g};
            request_path(id, tile);
            return true;
        }
        // Alt er levert (eller ingenting trengs): arbeidet som ble avbrutt, eller valg uten materialer
        if (refit_materials_in(h) && h.refit_done + h.refit_working < h.refit_units) {
            const int tile = access_tile(h, a.x, a.y);
            if (tile < 0) continue;
            const int n = h.refit_units - h.refit_done - h.refit_working;
            h.refit_working += n;
            a.job = Job{JobKind::Install, tile, -1, h.id, 1, 0, n, Good::Timber};   // stage 1 uten lager: bare arbeid
            request_path(id, tile);
            return true;
        }
    }
    return false;
}

// Ved bygget (stage 1): legg fra seg lasten og arbeid. Gir false når jobben ikke er en ombygging.
bool Settlement::arrive_refit(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    const int k = refit_index(j.good);
    if (k < 0) return false;
    Building& h = buildings_[j.dest_building];
    if (j.building >= 0) {   // med last
        h.refit_reserved[k] -= j.amount;
        if (h.state != BuildingState::Done || h.refit == 0) {   // bygget er borte eller ombyggingen avlyst: til lager
            j = Job{};
            if (!job_deliver(id)) end_job(id);
            return true;
        }
        h.refit_got[k] += a.carry;
        delivered_of(h, k) += a.carry;   // som da bygget ble reist: materialene ligger i bygget (og gir noe tilbake ved riving)
        a.carry = 0;
        h.refit_working += j.amount;
    } else if (h.state != BuildingState::Done || h.refit == 0) {
        end_job(id);
        return true;
    }
    j.stage = 2;   // arbeidet
    a.state = AgentState::Working;
    j.ticks_left = refit_ticks_per_unit(h) * j.amount;
    return true;
}

void Settlement::finish_refit_work(int id) {
    Job& j = agents_[id].job;
    Building& h = buildings_[j.dest_building];
    h.refit_working = std::max(0, h.refit_working - j.amount);
    if (h.state != BuildingState::Done || h.refit == 0) return;
    h.refit_done += j.amount;
    if (h.refit_done >= h.refit_units && refit_materials_in(h)) finish_refit(h);
}

void Settlement::release_refit(const Job& j) {
    const int k = refit_index(j.good);
    if (k < 0 || j.dest_building < 0) return;
    Building& h = buildings_[j.dest_building];
    if (j.stage == 0) {
        buildings_[j.building].stock_reserved_out[gi(j.good)] -= j.amount;
        h.refit_reserved[k] -= j.amount;
    } else if (j.stage == 1) {
        if (j.building >= 0) h.refit_reserved[k] -= j.amount;
        else h.refit_working = std::max(0, h.refit_working - j.amount);
    } else {
        h.refit_working = std::max(0, h.refit_working - j.amount);   // arbeidet går tapt, men materialene er levert
    }
}

int Settlement::refit_problem(int building, int add) const {
    if (building < 0 || building >= static_cast<int>(buildings_.size())) return 1;
    const Building& b = buildings_[building];
    if (b.state != BuildingState::Done) return 1;
    if (b.refit != 0) return 2;
    if (add == 0 || (add & ~refit_allowed(b)) != 0) return 3;
    return 0;
}

void Settlement::command_refit(int building, int add) { commands_.push_back({CommandKind::Refit, building, add, 0}); }

void Settlement::command_cancel_refit(int building) { commands_.push_back({CommandKind::CancelRefit, building, 0, 0}); }

void Settlement::refit(int building, int add) {
    if (refit_problem(building, add) == 0) start_refit(buildings_[building], add);
}

// Avlyst: materialene som er levert, går fra bygget til lager igjen
void Settlement::cancel_refit(Building& b) {
    if (b.refit == 0) return;
    for (int k = 0; k < 3; ++k) {
        if (b.refit_got[k] > 0) {
            delivered_of(b, k) -= b.refit_got[k];
            produced_[gi(kRefitGoods[k])] -= b.refit_got[k];   // store_direct fører det som produsert
            store_direct(kRefitGoods[k], b.refit_got[k], b.x + b.w * 0.5f, b.y + b.h * 0.5f);
        }
    }
    b.refit = 0;
    for (int k = 0; k < 3; ++k) b.refit_need[k] = b.refit_got[k] = 0;
    b.refit_units = b.refit_work = b.refit_done = 0;
    // Reservasjoner og arbeid underveis slippes når jobbene ser at ombyggingen er borte
}

}  // namespace sots
