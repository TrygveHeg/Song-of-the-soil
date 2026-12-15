// Song Of The Soil - lik, gravplass og gravferd (M23).
// Den døde blir liggende som et lik der hun døde. En ledig arbeidsfør bærer liket til gravplassen (som bygda
// legger ut selv) og graver; nær familie og husstand følger og får sorgen lettet. Blir liket liggende, råtner det
// (humøret i bygda synker) og blir til slutt jord. Alt i fast rekkefølge (lik-indeks, person-id), uten tilfeldighet.
#include <algorithm>
#include <cmath>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

int Settlement::graveyard_type() const {
    for (size_t t = 0; t < types_.size(); ++t)
        if (types_[t].graveyard) return static_cast<int>(t);
    return -1;
}

int Settlement::graves_free(const Building& b) const {
    return b.w * b.h - static_cast<int>(b.graves.size()) - b.graves_reserved;
}

int Settlement::rotting_corpses() const {
    int n = 0;
    for (const Corpse& c : corpses_) n += c.state == CorpseState::Lying && c.rot >= p_.corpse_rot_days;
    return n;
}

void Settlement::add_corpse(int person) {
    const Agent& a = agents_[person];
    Corpse c;
    c.person = person;
    c.x = a.x;
    c.y = a.y;
    corpses_.push_back(c);   // gravplassen legges ut i corpse_day (kill kan kalles mens bygg-lista gås gjennom)
}

// Ring for ring fra opphavet: første plass der gravplassen kan stå. pass 0: uten trær (kan brukes straks) og utenfor
// flom- og rasfare; pass 1: utenfor fare; pass 2: hvor som helst
int Settlement::graveyard_place_tile(int type, int pass) const {
    const BuildingType& t = types_[type];
    for (int r = p_.graveyard_r_min; r <= p_.graveyard_r_max; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                const int x = ox_ + dx - t.w / 2, y = oy_ + dy - t.h / 2;
                if (!can_place(type, x, y, t.w, t.h)) continue;
                if (pass < 2) {
                    const Hazard hz = hazard_at(x, y, t.w, t.h);
                    if (std::max(hz.flood, hz.avalanche) > p_.graveyard_max_risk) continue;
                }
                if (pass == 0) {
                    bool trees = false;
                    for (int yy = y; yy < y + t.h && !trees; ++yy)
                        for (int xx = x; xx < x + t.w && !trees; ++xx) trees = is_tree(objects_(xx, yy));
                    if (trees) continue;
                }
                return y * cost_.w + x;
            }
    return -1;
}

// Ferdig gravplass med ledig grav; -2 når en ny trengs, -1 når en ny er under arbeid eller typen mangler
int Settlement::free_graveyard() const {
    const int type = graveyard_type();
    if (type < 0) return -1;
    for (const Building& b : buildings_) {
        if (b.type != type || b.state == BuildingState::Removed) continue;
        if (b.state != BuildingState::Done) return -1;   // den nye ryddes ennå
        if (graves_free(b) > 0) return b.id;
    }
    return -2;
}

int Settlement::ensure_graveyard() {
    const int found = free_graveyard();
    if (found != -2) return found;
    const int type = graveyard_type();
    int tile = -1;
    for (int pass = 0; pass < 3 && tile < 0; ++pass) tile = graveyard_place_tile(type, pass);
    if (tile < 0 || !place_building(type, tile % cost_.w, tile / cost_.w, -1, -1, false)) return -1;
    const Building& g = buildings_.back();
    events_.push_back({tick_, EventKind::GraveyardMade, g.id, 0});
    return g.state == BuildingState::Done ? g.id : -1;
}

void Settlement::graveyard_tick() {
    if (corpses_.empty() || free_graveyard() != -2) return;
    for (const Corpse& c : corpses_)
        if (c.state == CorpseState::Lying) { ensure_graveyard(); return; }
}

void Settlement::corpse_day() {
    const float step = season() == Season::Winter ? p_.corpse_winter_rot : 1.f;
    bool lying = false;
    for (Corpse& c : corpses_) {
        if (c.state != CorpseState::Lying && c.state != CorpseState::Carried) continue;
        c.rot += step;
        if (c.state != CorpseState::Lying) continue;
        if (c.rot >= p_.corpse_dust_days) {
            c.state = CorpseState::Dust;
            events_.push_back({tick_, EventKind::CorpseDust, c.person, 0});
            continue;
        }
        lying = true;
        if (c.rot >= p_.corpse_rot_days && !c.rot_warned) {
            c.rot_warned = true;
            events_.push_back({tick_, EventKind::CorpseRotting, c.person, 0});
        }
    }
    if (lying) ensure_graveyard();
}

// Nærmeste liggende lik som kan nås, til en gravplass med ledig grav
bool Settlement::job_bury(int id) {
    Agent& a = agents_[id];
    int best = -1;
    float best_d = 0;
    const int region = region_at(a.x, a.y);
    for (size_t k = 0; k < corpses_.size(); ++k) {
        const Corpse& c = corpses_[k];
        if (c.state != CorpseState::Lying || c.carrier >= 0 || c.unreachable_until > tick_) continue;
        if (region < 0 || region_at(c.x, c.y) != region) continue;
        const float dx = c.x - a.x, dy = c.y - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = static_cast<int>(k); best_d = d; }
    }
    if (best < 0) return false;
    const int g = free_graveyard();
    if (g < 0 || buildings_[g].unreachable_until > tick_ || access_tile(buildings_[g], a.x, a.y) < 0) return false;
    Corpse& c = corpses_[best];
    const int cx = std::clamp(static_cast<int>(std::floor(c.x)), 0, cost_.w - 1);
    const int cy = std::clamp(static_cast<int>(std::floor(c.y)), 0, cost_.h - 1);
    const int tile = stand_tile(cy * cost_.w + cx);
    if (tile < 0) { c.unreachable_until = tick_ + p_.unreachable_ticks; return false; }
    c.carrier = id;
    c.grave = g;
    ++buildings_[g].graves_reserved;
    a.job = Job{JobKind::Bury, tile, g, best, 0, 0};
    request_path(id, tile);
    return true;
}

// Nær familie (som får sorg, M15) og husstanden
bool Settlement::mourning_relation(int dead, int other) const {
    const Person& p = founders_.people[dead];
    const Person& o = founders_.people[other];
    if (o.id == p.partner || o.partner == dead) return true;
    if (o.id == p.mother || o.id == p.father || o.mother == dead || o.father == dead) return true;
    if ((p.mother >= 0 && o.mother == p.mother) || (p.father >= 0 && o.father == p.father)) return true;
    return p.household >= 0 && o.household == p.household;
}

void Settlement::invite_mourners(int corpse) {
    const Corpse& c = corpses_[corpse];
    const int until = 2 * p_.funeral_wait;   // gangtid + venting; gravferden avslutter følget
    for (const Person& o : founders_.people) {
        if (o.dead || o.id == c.person || o.id == c.carrier || !mourning_relation(c.person, o.id)) continue;
        Needs& n = needs_[o.id];
        n.mourn_for = corpse;
        n.mourn_until = tick_ + until;
        // Den som ikke bærer noe og ikke spiser eller varmer seg, legger fra seg arbeidet og går til graven
        Agent& oa = agents_[o.id];
        const JobKind k = oa.job.kind;
        if (oa.state == AgentState::Dead || oa.carry > 0 || k == JobKind::Eat || k == JobKind::WarmUp ||
            k == JobKind::Bury || k == JobKind::Mourn)
            continue;
        if (k != JobKind::None) release_job(oa);
        end_job(o.id);
    }
}

bool Settlement::mourners_present(int corpse) const {
    for (size_t id = 0; id < needs_.size(); ++id) {
        if (founders_.people[id].dead || needs_[id].mourn_for != corpse) continue;
        const Agent& a = agents_[id];   // vent bare på dem som er på vei
        if (a.job.kind == JobKind::Mourn && a.state != AgentState::Working) return false;
    }
    return true;
}

bool Settlement::job_mourn(int id) {
    Needs& n = needs_[id];
    if (n.mourn_for < 0) return false;
    const Corpse& c = corpses_[n.mourn_for];
    if (tick_ >= n.mourn_until || c.state != CorpseState::Carried || c.grave < 0) {
        n.mourn_for = -1;
        return false;
    }
    Agent& a = agents_[id];
    const Building& g = buildings_[c.grave];
    // Følget står spredt i gravplassen (rute etter person-id), ellers ved inngangen
    int tile = (g.y + (id / g.w) % g.h) * cost_.w + g.x + id % g.w;
    if (!passable(tile % cost_.w, tile / cost_.w) || regions_[tile] != region_at(a.x, a.y)) tile = access_tile(g, a.x, a.y);
    if (tile < 0) {
        n.mourn_for = -1;
        return false;
    }
    a.job = Job{JobKind::Mourn, tile, g.id, n.mourn_for, 0, 0};
    request_path(id, tile);
    return true;
}

void Settlement::bury(int carrier, int corpse) {
    Corpse& c = corpses_[corpse];
    Building& g = buildings_[c.grave];
    c.state = CorpseState::Buried;
    c.carrier = -1;
    --g.graves_reserved;
    g.graves.push_back(c.person);
    int present = 0;
    for (size_t id = 0; id < needs_.size(); ++id) {
        Needs& n = needs_[id];
        if (n.mourn_for != corpse) continue;
        n.mourn_for = -1;
        const Agent& a = agents_[id];
        if (founders_.people[id].dead || a.job.kind != JobKind::Mourn || a.state != AgentState::Working) continue;
        n.grief *= p_.funeral_relief;
        ++present;
        end_job(static_cast<int>(id));
    }
    if (mourning_relation(c.person, carrier)) {   // nær familie kan bære selv, og er da med i følget
        needs_[carrier].grief *= p_.funeral_relief;
        ++present;
    }
    events_.push_back({tick_, EventKind::Funeral, c.person, present});
    life(c.person, LifeKind::Funeral, present);   // livshistorie
    end_job(carrier);
}

}  // namespace sots
