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
    int64_t age = (tick_ - founders_.people[person].birth_tick) / kTicksPerYear;
    return age >= p_.work_age_min && age <= p_.work_age_max;
}

void Settlement::debug_finish_building(int id) { buildings_[id].state = BuildingState::Done; }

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

int Settlement::nearest_store(float x, float y, bool need_space, bool need_stock) const {
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.capacity_per_tile <= 0) continue;
        if (b.unreachable_until > tick_) continue;
        int cap = t.w * t.h * t.capacity_per_tile;
        if (need_space && b.stock + b.stock_reserved_in >= cap) continue;
        if (need_stock && b.stock - b.stock_reserved_out <= 0) continue;
        float dx = b.x + t.w * 0.5f - x, dy = b.y + t.h * 0.5f - y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    return best;
}

int Settlement::store_tile(const Building& b, float x, float y) const {
    const BuildingType& t = types_[b.type];
    int tx = std::clamp(static_cast<int>(std::floor(x)), b.x, b.x + t.w - 1);
    int ty = std::clamp(static_cast<int>(std::floor(y)), b.y, b.y + t.h - 1);
    if (passable(tx, ty)) return ty * cost_.w + tx;
    int best = -1;
    float best_d = 0;
    for (int yy = b.y; yy < b.y + t.h; ++yy)
        for (int xx = b.x; xx < b.x + t.w; ++xx) {
            if (!passable(xx, yy)) continue;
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
        case JobKind::Deliver:
            if (j.dest_building >= 0) --buildings_[j.dest_building].stock_reserved_in;
            break;
        default:
            break;
    }
    j = Job{};
}

void Settlement::drop_carry(Agent& a) {
    if (a.carry <= 0) return;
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
    int64_t until = tick_ + p_.unreachable_ticks;
    if (j.kind == JobKind::Deliver && j.dest_building >= 0) buildings_[j.dest_building].unreachable_until = until;
    else if (j.building >= 0 && (j.kind == JobKind::HaulToSite || j.kind == JobKind::Build))
        buildings_[j.stage == 0 && j.kind == JobKind::HaulToSite ? j.building : j.dest_building].unreachable_until = until;
    else if (j.target >= 0) unreachable_tiles_[j.target] = until;
    release_job(a);
    set_idle(a);
}

bool Settlement::job_deliver(int id) {
    Agent& a = agents_[id];
    int s = nearest_store(a.x, a.y, true, false);
    if (s < 0) {  // ingen lager med plass: legg tømmeret fra seg
        drop_carry(a);
        return false;
    }
    Building& b = buildings_[s];
    int tile = store_tile(b, a.x, a.y);
    if (tile < 0) { drop_carry(a); return false; }
    ++b.stock_reserved_in;
    a.job = Job{JobKind::Deliver, tile, -1, s, 0, 1};
    request_path(id, tile);
    return true;
}

bool Settlement::job_woodcutter(int id, const Building& wp) {
    Agent& a = agents_[id];
    const BuildingType& t = types_[wp.type];
    const float cx = wp.x + t.w * 0.5f, cy = wp.y + t.h * 0.5f;
    const float R = static_cast<float>(t.radius) + 0.5f;
    auto in_radius = [&](int tile) {
        return std::max(std::fabs(tile % cost_.w + 0.5f - cx), std::fabs(tile / cost_.w + 0.5f - cy)) <= R;
    };
    // 1. Stokker på bakken innenfor arbeidsområdet (bare om et lager har plass)
    if (nearest_store(a.x, a.y, true, false) >= 0) {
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
    // 2. Nærmeste ureserverte tre innenfor arbeidsområdet (ikke på byggetomter)
    int x0 = std::max(0, static_cast<int>(std::floor(cx - R))), x1 = std::min(cost_.w - 1, static_cast<int>(std::floor(cx + R)));
    int y0 = std::max(0, static_cast<int>(std::floor(cy - R))), y1 = std::min(cost_.h - 1, static_cast<int>(std::floor(cy + R)));
    int best = -1, best_stand = -1;
    float best_d = 0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            int i = y * cost_.w + x;
            if (!is_tree(objects_[i]) || occupied_[i] >= 0 || tree_reserved_.count(i) || tile_unreachable(i)) continue;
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
    if (workplace_[id] >= 0) return job_woodcutter(id, buildings_[workplace_[id]]);
    return false;  // arbeidsfolk: Task 4
}

void Settlement::arrive(int id) {
    Agent& a = agents_[id];
    Job& j = a.job;
    switch (j.kind) {
        case JobKind::PickupGround: {
            auto r = ground_reserved_.find(j.target);
            if (r != ground_reserved_.end() && --r->second <= 0) ground_reserved_.erase(r);
            auto g = ground_.find(j.target);
            if (g == ground_.end()) { end_job(id); return; }
            a.carry = 1;
            if (--g->second <= 0) ground_.erase(g);
            j = Job{};
            if (!job_deliver(id)) end_job(id);
            return;
        }
        case JobKind::Deliver: {
            Building& b = buildings_[j.dest_building];
            --b.stock_reserved_in;
            b.stock += a.carry;
            a.carry = 0;
            end_job(id);
            return;
        }
        case JobKind::Fell:
        case JobKind::Clear: {
            if (!is_tree(objects_[j.target])) { release_job(a); end_job(id); return; }
            a.state = AgentState::Working;
            j.ticks_left = p_.fell_base + p_.fell_per_size * object_size(objects_[j.target]);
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
    if (j.kind == JobKind::Fell || j.kind == JobKind::Clear) {
        int size = object_size(objects_[j.target]);
        int yield = timber_yield(size);
        remove_object(static_cast<size_t>(j.target));
        timber_felled_ += yield;
        int x = static_cast<int>(std::floor(a.x)), y = static_cast<int>(std::floor(a.y));
        ground_[y * cost_.w + x] += yield;
        tree_reserved_.erase(j.target);
    }
    end_job(id);
}

void Settlement::assign_workers() {
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.slots <= 0) continue;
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
        // For få: nærmeste ledige voksne uten jobb og last
        const float cx = b.x + t.w * 0.5f, cy = b.y + t.h * 0.5f;
        while (static_cast<int>(b.workers.size()) < b.workers_wanted) {
            int best = -1;
            float best_d = 0;
            for (size_t k = 0; k < agents_.size(); ++k) {
                const Agent& a = agents_[k];
                if (workplace_[k] >= 0 || a.job.kind != JobKind::None || a.carry > 0) continue;
                if (!can_work(static_cast<int>(k))) continue;
                float dx = a.x - cx, dy = a.y - cy, d = dx * dx + dy * dy;
                if (best < 0 || d < best_d) { best = static_cast<int>(k); best_d = d; }
            }
            if (best < 0) break;
            workplace_[best] = b.id;
            b.workers.push_back(best);
            Agent& a = agents_[best];
            if (active_search_ == best) active_search_ = -1;
            a.state = AgentState::Idle;  // avbryt vandring
            a.path.clear();
            a.path_i = 0;
            a.wait = 0;
        }
    }
}

}  // namespace sots
