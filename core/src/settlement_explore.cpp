// Song Of The Soil - utforsker (M22): kjent-kartet og utforskernes jobb.
// Dalen deles i celler på explore_cell × explore_cell ruter. Ressursene i en celle er bare kjent for spilleren når
// cellen er kjent. Nærområdet er kjent ved start; resten gjøres kjent av folk i utforskerbua.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

void Settlement::init_explored() {
    const int c = p_.explore_cell, cw = (cost_.w + c - 1) / c, ch = (cost_.h + c - 1) / c;
    explored_ = Grid<uint8_t>(cw, ch, 0);
    deposit_found_.assign(v_->deposits.size(), 0);   // M33
    explore_blocked_.assign(static_cast<size_t>(cw) * ch, 0);
    const float r2 = p_.explore_known_radius * p_.explore_known_radius;
    for (int y = 0; y < ch; ++y)
        for (int x = 0; x < cw; ++x) {
            const float dx = (x + 0.5f) * c - (ox_ + 0.5f), dy = (y + 0.5f) * c - (oy_ + 0.5f);
            if (dx * dx + dy * dy <= r2) explored_(x, y) = 1;
        }
}

bool Settlement::explored(int x, int y) const {
    const int c = p_.explore_cell;
    if (x < 0 || y < 0 || explored_.w == 0) return false;
    const int cx = x / c, cy = y / c;
    return cx < explored_.w && cy < explored_.h && explored_(cx, cy) != 0;
}

float Settlement::explored_share() const {
    if (explored_.size() == 0) return 0.f;
    size_t n = 0;
    for (size_t i = 0; i < explored_.size(); ++i) n += explored_[i] != 0;
    return static_cast<float>(n) / static_cast<float>(explored_.size());
}

bool Settlement::deposit_known(int i) const {
    if (i < 0 || i >= static_cast<int>(v_->deposits.size())) return false;
    const DepositSite& d = v_->deposits[i];
    if (!explored(d.x, d.y)) return false;
    return !d.hidden || (static_cast<size_t>(i) < deposit_found_.size() && deposit_found_[i]);
}

int Settlement::deposit_at(int x, int y) const {
    for (size_t i = 0; i < v_->deposits.size(); ++i) {
        const DepositSite& d = v_->deposits[i];
        const float dx = static_cast<float>(x - d.x), dy = static_cast<float>(y - d.y);
        if (dx * dx + dy * dy <= (d.radius + 0.5f) * (d.radius + 0.5f)) return static_cast<int>(i);
    }
    return -1;
}

std::vector<int> Settlement::known_deposits() const {
    std::vector<int> out;
    for (size_t i = 0; i < v_->deposits.size(); ++i)
        if (deposit_known(static_cast<int>(i))) out.push_back(static_cast<int>(i));
    return out;
}

std::vector<int> Settlement::deposit_hints() const {
    std::vector<int> out;
    for (size_t i = 0; i < v_->deposits.size(); ++i) {
        const DepositSite& d = v_->deposits[i];
        if (d.hidden && explored(d.x, d.y) && !deposit_known(static_cast<int>(i))) out.push_back(static_cast<int>(i));
    }
    return out;
}

// M33: et ferdig skjerp finner de skjulte forekomstene det når (fra forekomstens kant), ellers «ingenting funnet»
void Settlement::prospect(const Building& b) {
    const int r = types_[b.type].prospect;
    const float bx = b.x + b.w * 0.5f, by = b.y + b.h * 0.5f;
    bool any = false;
    for (size_t i = 0; i < v_->deposits.size(); ++i) {
        const DepositSite& d = v_->deposits[i];
        if (!d.hidden || deposit_found_[i]) continue;
        const float dist = std::hypot(d.x + 0.5f - bx, d.y + 0.5f - by);
        if (dist > d.radius + r) continue;
        deposit_found_[i] = 1;
        any = true;
        if (!explored(d.x, d.y)) {   // skjerpet gjør også cella med forekomsten kjent
            const int c = p_.explore_cell;
            explored_(d.x / c, d.y / c) = 1;
        }
        events_.push_back({tick_, EventKind::Discovery, static_cast<int>(i), 0});
    }
    if (!any) events_.push_back({tick_, EventKind::ProspectEmpty, b.id, 0});
}

void Settlement::explore_cells(int cx, int cy, int r) {
    const int c = p_.explore_cell;
    for (int y = std::max(0, cy - r); y <= std::min(explored_.h - 1, cy + r); ++y)
        for (int x = std::max(0, cx - r); x <= std::min(explored_.w - 1, cx + r); ++x) {
            if (explored_(x, y)) continue;
            explored_(x, y) = 1;
            for (size_t i = 0; i < v_->deposits.size(); ++i) {
                const DepositSite& d = v_->deposits[i];
                if (d.x / c != x || d.y / c != y) continue;
                const bool hint = d.hidden && !deposit_found_[i];   // M33: skjult – bare spor
                events_.push_back({tick_, hint ? EventKind::DepositHint : EventKind::Discovery, static_cast<int>(i), 0});
            }
        }
}

int Settlement::explore_tile(int cell, int region) const {
    const int c = p_.explore_cell, cw = explored_.w;
    const int x0 = (cell % cw) * c, y0 = (cell / cw) * c;
    const float mx = x0 + c * 0.5f, my = y0 + c * 0.5f;
    int best = -1;
    float best_d = 0;
    for (int y = y0; y < std::min(y0 + c, cost_.h); ++y)
        for (int x = x0; x < std::min(x0 + c, cost_.w); ++x) {
            if (!passable(x, y) || regions_(x, y) != region) continue;
            const float d = (x + 0.5f - mx) * (x + 0.5f - mx) + (y + 0.5f - my) * (y + 0.5f - my);
            if (best < 0 || d < best_d) { best = y * cost_.w + x; best_d = d; }
        }
    return best;
}

// Nærmeste ukjente celle (ring for ring rundt utforskeren; i ringen laveste indeks) med vei dit, som ingen
// annen utforsker er på vei til
bool Settlement::job_explore(int id, Building& wp) {
    if (wp.state != BuildingState::Done || explored_.size() == 0) return false;
    Agent& a = agents_[id];
    const int region = region_at(a.x, a.y);
    if (region < 0) return false;
    std::vector<int> taken;
    for (const Agent& o : agents_)
        if (o.job.kind == JobKind::Explore) taken.push_back(o.job.dest_building);
    const int c = p_.explore_cell, cw = explored_.w, ch = explored_.h;
    const int acx = std::clamp(static_cast<int>(a.x) / c, 0, cw - 1), acy = std::clamp(static_cast<int>(a.y) / c, 0, ch - 1);
    const int max_r = std::max({acx, acy, cw - 1 - acx, ch - 1 - acy});
    for (int r = 0; r <= max_r; ++r)
        for (int y = std::max(0, acy - r); y <= std::min(ch - 1, acy + r); ++y)
            for (int x = std::max(0, acx - r); x <= std::min(cw - 1, acx + r); ++x) {
                if (std::max(std::abs(x - acx), std::abs(y - acy)) != r) continue;
                const int cell = y * cw + x;
                if (explored_[cell] || explore_blocked_[cell]) continue;
                if (std::find(taken.begin(), taken.end(), cell) != taken.end()) continue;
                const int tile = explore_tile(cell, region);
                if (tile < 0) { explore_blocked_[cell] = 1; continue; }
                a.job = Job{JobKind::Explore, tile, wp.id, cell, 0, 0};
                request_path(id, tile);
                return true;
            }
    return job_expedition(id, wp);
}

// M37: Explore-jobber med dest_building ≥ antall celler er langturer; retningen er resten
int Settlement::expedition_dir(int id) const {
    const Job& j = agents_[id].job;
    const int cells = static_cast<int>(explored_.size());
    if (j.kind != JobKind::Explore || cells == 0 || j.dest_building < cells) return -1;
    return j.dest_building - cells;
}

bool Settlement::away(int id) const {
    if (agents_[id].job.kind == JobKind::Market && agents_[id].job.stage == 2) return true;   // M62: på handelsreise
    if (agents_[id].job.kind == JobKind::RoadOut && agents_[id].job.stage == 1) return true;   // M73: bygger vei utenfor dalen
    if (agents_[id].job.kind == JobKind::Aid && agents_[id].job.stage == 2) return true;      // M72: hos en nabobygd
    return expedition_dir(id) >= 0 && agents_[id].state == AgentState::Working;
}

// Framkommelig rute i området langs den eller de kantene som vender mot retningen, nærmest kantens midte
// (på skrå: nærmest hjørnet)
int Settlement::expedition_tile(int dir, int region) const {
    const int w = cost_.w, h = cost_.h, dx = kNeighbourDx[dir], dy = kNeighbourDy[dir];
    const float tx = dx < 0 ? 0.f : dx > 0 ? w - 1.f : w * 0.5f;
    const float ty = dy < 0 ? 0.f : dy > 0 ? h - 1.f : h * 0.5f;
    int best = -1;
    float best_d = 0;
    auto consider = [&](int x, int y) {
        if (!passable(x, y) || regions_(x, y) != region) return;
        const float d = (x - tx) * (x - tx) + (y - ty) * (y - ty);
        if (best < 0 || d < best_d) { best = y * w + x; best_d = d; }
    };
    if (dy != 0) for (int x = 0; x < w; ++x) consider(x, dy < 0 ? 0 : h - 1);
    if (dx != 0) for (int y = 0; y < h; ++y) consider(dx < 0 ? 0 : w - 1, y);
    return best;
}

bool Settlement::job_expedition(int id, Building& wp) {
    const uint8_t open = neighbour_dirs_ & ~neighbours_explored_ & ~expedition_blocked_;
    if (open == 0) return false;
    Agent& a = agents_[id];
    const int region = region_at(a.x, a.y);
    if (region < 0) return false;
    uint8_t taken = 0;
    for (size_t k = 0; k < agents_.size(); ++k) {
        const int d = expedition_dir(static_cast<int>(k));
        if (d >= 0) taken |= static_cast<uint8_t>(1u << d);
    }
    static constexpr int kOrder[8] = {0, 2, 4, 6, 1, 3, 5, 7};   // rett fram før på skrå
    for (int dir : kOrder) {
        if (!(open & (1u << dir)) || (taken & (1u << dir))) continue;
        const int tile = expedition_tile(dir, region);
        if (tile < 0) { expedition_blocked_ |= static_cast<uint8_t>(1u << dir); continue; }
        a.job = Job{JobKind::Explore, tile, wp.id, static_cast<int>(explored_.size()) + dir, 0, 0};
        request_path(id, tile);
        return true;
    }
    return false;
}

}  // namespace sots
