// M47: husbrann. Fyrte tømmerhus kan ta fyr om vinteren; brannen sprer seg til trebygg tett inntil, og
// folk slukker med vann fra nærmeste innsjø, elv, hav eller brønn. Egen generator (fire_rng_), så ingen
// annen tilfeldighet endres; den trekkes bare når det finnes fyrte hus eller en brann.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

// Trebygg som kan brenne: alle ferdige bygg med tømmer i, unntatt steinvegger, åker/eng, voller og bro
bool Settlement::flammable(const Building& b) const {
    if (b.state != BuildingState::Done) return false;
    const BuildingType& t = types_[b.type];
    if (b.stone_walls || t.field || t.meadow || t.bridge || t.guard != 0 || t.well || t.graveyard) return false;
    return cost_timber(b) > 0 || t.cost_planks > 0;
}

// Avstand kant til kant mellom to fotavtrykk (i ruter; 0 = vegg i vegg)
static int edge_gap(const Building& a, const Building& b) {
    const int dx = std::max({0, b.x - (a.x + a.w), a.x - (b.x + b.w)});
    const int dy = std::max({0, b.y - (a.y + a.h), a.y - (b.y + b.h)});
    return std::max(dx, dy);
}

bool Settlement::fired_house(const Building& b) const {
    const BuildingType& t = types_[b.type];
    return b.state == BuildingState::Done && t.housing > 0 && b.household >= 0 && !b.stone_walls && b.last_burn_tick >= 0 &&
           tick_ - b.last_burn_tick <= static_cast<int64_t>(ticks_per_day());
}

int Settlement::fire_risk_near(int x, int y, int w, int h) const {
    Building probe;
    probe.x = x; probe.y = y; probe.w = w; probe.h = h;
    int n = 0;
    for (const Building& b : buildings_)
        if (flammable(b) && edge_gap(probe, b) <= p_.fire_spread_dist) ++n;
    return n;
}

void Settlement::ignite(int id) {
    Building& b = buildings_[id];
    if (b.fire > 0) return;
    b.fire = 0.01f;
    b.fire_ticks = 0;
    b.fire_water = fire_water_tile(b);
    events_.push_back({tick_, EventKind::FireStarted, id, 0});
}

// Daglig: hvert fyrt tømmerhus kan ta fyr om vinteren og i sein høst
void Settlement::fire_day() {
    const int day = day_of_year();
    if (day < p_.fire_from_day) return;
    const float cold = temperature() < p_.fire_cold_temp ? p_.fire_cold : 1.f;
    for (size_t k = 0; k < buildings_.size(); ++k) {
        const Building& b = buildings_[k];
        if (!fired_house(b) || b.fire > 0) continue;
        double p = p_.fire_base * (b.stove ? p_.fire_stove : p_.fire_hearth) * cold;
        if (b.floors >= 2) p *= p_.fire_floors;
        if (fire_rng_.uniform() < p) ignite(static_cast<int>(k));
    }
}

// Vannet nærmest bygget: en brønn innen well_reach, ellers en gåbar rute inntil vann innen fire_water_reach
int Settlement::fire_water_tile(const Building& b) const {
    const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
    int best = -1;
    float best_d = 0;
    for (const Building& wl : buildings_) {
        if (wl.state != BuildingState::Done || !types_[wl.type].well) continue;
        const float dx = wl.x + 0.5f - cx, dy = wl.y + 0.5f - cy, d = dx * dx + dy * dy;
        if (d > p_.well_reach * p_.well_reach || (best >= 0 && d >= best_d)) continue;
        const int tile = access_tile(wl, cx, cy);
        if (tile < 0) continue;
        best = tile;
        best_d = d;
    }
    if (best >= 0) return best;
    const int r = p_.fire_water_reach, W = v_->w, H = v_->h;
    for (int y = std::max(1, b.y - r); y < std::min(H - 1, b.y + b.h + r); ++y)
        for (int x = std::max(1, b.x - r); x < std::min(W - 1, b.x + b.w + r); ++x) {
            const size_t i = static_cast<size_t>(y) * W + x;
            if (std::isinf(cost_[i]) || regions_[i] != home_region_) continue;
            bool wet = false;
            for (int d = 0; d < 4 && !wet; ++d) {
                const size_t j = static_cast<size_t>(y + (d == 0) - (d == 1)) * W + x + (d == 2) - (d == 3);
                wet = v_->ocean[j] || v_->lake[j] || v_->river[j];
            }
            if (!wet) continue;
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = dx * dx + dy * dy;
            if (best >= 0 && d >= best_d) continue;
            best = static_cast<int>(i);
            best_d = d;
        }
    return best;
}

// Hvert tick: brannene vokser, sprer seg hvert fire_spread_ticks, og bygg som er nedbrent, forsvinner
void Settlement::fire_tick() {
    if (fires_ == 0) {
        for (const Building& b : buildings_) fires_ += b.fire > 0;
        if (fires_ == 0) return;
    }
    fires_ = 0;
    const bool spread_now = tick_ % std::max(1, p_.fire_spread_ticks) == 0;
    const float snow = snow_cm() > p_.fire_snow_cm ? 0.5f : 1.f;
    for (size_t k = 0; k < buildings_.size(); ++k) {
        Building& b = buildings_[k];
        if (b.fire <= 0) continue;
        if (b.state != BuildingState::Done) { b.fire = 0; continue; }
        ++fires_;
        ++b.fire_ticks;
        b.fire += p_.fire_grow;
        if (spread_now && b.fire > p_.fire_hot)
            for (size_t n = 0; n < buildings_.size(); ++n) {
                Building& o = buildings_[n];
                if (n == k || o.fire > 0 || !flammable(o)) continue;
                const int gap = edge_gap(b, o);
                if (gap > p_.fire_spread_dist) continue;
                const double p = p_.fire_spread * (1.0 - gap / (p_.fire_spread_dist + 1.0)) * snow;
                if (fire_rng_.uniform() < p) {
                    ignite(static_cast<int>(n));
                    bonds_fire_spread(static_cast<int>(k), static_cast<int>(n));   // M75
                }
            }
        if (b.fire >= 1.f) burn_down(static_cast<int>(k));
    }
}

// Nedbrent: bygget er borte som ved sammenfall (varene inne er tapt), grunnmuren gir stein tilbake.
// De som var hjemme da huset brant, dør med fire_death hver; husstanden blir husløs og sørger over huset.
void Settlement::burn_down(int id) {
    Building& b = buildings_[id];
    std::vector<int> households;
    if (b.household >= 0) households.push_back(b.household);
    for (int h : b.lodgers) households.push_back(h);
    int dead = 0;
    for (int h : households)
        for (const Person& p : founders_.people) {
            if (p.dead || p.household != h || away(p.id)) continue;
            const Agent& a = agents_[p.id];
            const bool home = a.x >= b.x - 1 && a.x < b.x + b.w + 1 && a.y >= b.y - 1 && a.y < b.y + b.h + 1;
            if (home && fire_rng_.uniform() < p_.fire_death) {
                kill(p.id, DeathCause::Fire);
                ++dead;
            } else if (home && look_rng_.uniform() < 0.35) {   // M58: kom seg ut med brannsår
                mark(p.id, kMarkBurn);
            }
        }
    for (const Agent& a : agents_) {   // de som slukket helt til det siste
        const int who = static_cast<int>(&a - agents_.data());
        if (a.job.kind == JobKind::FightFire && a.job.dest_building == id && a.job.stage > 0 && look_rng_.uniform() < 0.1)
            mark(who, kMarkBurn);
    }
    for (int h : households)   // sorg over huset
        founders_.households[h].burned_until = tick_ + static_cast<int64_t>(p_.fire_mood_days) * ticks_per_day();
    b.fire = 0;
    int saved = b.firewood / 2;   // v1.14.1: halve vedstabelen reddes og følger familiene til de nye husene
    b.firewood -= saved;
    remove_building(id, true, true);
    events_.push_back({tick_, EventKind::BurnedDown, id, dead});
    house_homeless();
    for (size_t i = 0; i < households.size() && saved > 0; ++i) {
        const int to = house_of(households[i]);
        if (to < 0 || living_members(households[i]) == 0) continue;
        const int left = static_cast<int>(households.size() - i);
        const int n = std::clamp((saved + left - 1) / left, 0, std::max(0, firewood_capacity_of(buildings_[to]) - buildings_[to].firewood));
        buildings_[to].firewood += n;
        saved -= n;
    }
    lost_[gi(Good::Firewood)] += saved;
}

bool Settlement::any_fire() const { return fires_ > 0; }

// Slukking: alle voksne innen fire_reach går til brannen før annet arbeid. Med vann innen rekkevidde bærer de
// spann; ellers slår de med granbar.
bool Settlement::job_fight_fire(int id) {
    if (fires_ == 0) return false;
    Agent& a = agents_[id];
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        if (b.fire <= 0 || b.state != BuildingState::Done) continue;
        const float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (d > p_.fire_reach * p_.fire_reach || (best >= 0 && d >= best_d)) continue;
        best = b.id;
        best_d = d;
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    if (b.fire_water >= 0) {
        a.job = Job{JobKind::FightFire, b.fire_water, best, best, 0, 0};
        request_path(id, b.fire_water);
        return true;
    }
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    a.job = Job{JobKind::FightFire, tile, best, best, 0, 2};   // stage 2: slå med granbar
    request_path(id, tile);
    return true;
}

// Fram ved vannet (stage 0): fyll spannet og gå til brannen. Fram ved brannen: tøm spannet (stage 1) eller slå (2).
void Settlement::arrive_fire(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    Building& b = buildings_[j.dest_building];
    if (b.fire <= 0 || b.state != BuildingState::Done) { end_job(id); return; }
    if (j.stage == 0) {
        const int tile = access_tile(b, a.x, a.y);
        if (tile < 0) { end_job(id); return; }
        j.stage = 1;
        j.target = tile;
        request_path(id, tile);
        return;
    }
    a.state = AgentState::Working;
    j.ticks_left = j.stage == 1 ? p_.fire_bucket_ticks : p_.fire_beat_ticks;
}

void Settlement::finish_fire(int id) {
    Job& j = agents_[id].job;
    Building& b = buildings_[j.dest_building];
    if (b.fire <= 0) return;
    b.fire -= j.stage == 1 ? p_.fire_bucket : p_.fire_beat;
    if (b.fire <= 0) {
        b.fire = 0;
        b.fire_ticks = 0;
        events_.push_back({tick_, EventKind::FireOut, b.id, 0});
        bonds_fire_out(b.id);   // M75
    }
}

}  // namespace sots
