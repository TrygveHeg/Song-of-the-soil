// M56: fløting – tømmerhogsten bærer stokkene til elva i vårflommen (og etter regn om sommeren), stokkene driver
// nedover og fanges av en lense, eller går tapt ut av dalen.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>
#include <deque>

namespace sots {

namespace {
constexpr int kDx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
constexpr int kDy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
float dist2(float ax, float ay, int tile, int w) {
    const float dx = tile % w + 0.5f - ax, dy = tile / w + 0.5f - ay;
    return dx * dx + dy * dy;
}
}  // namespace

bool Settlement::floatable(int tile) const {
    if (tile < 0 || tile >= v_->w * v_->h) return false;
    return v_->river[tile] && v_->flow[tile] >= p_.float_min_flow && float_recv_.size() > 0 && float_recv_[tile] != -1;
}

// Vannrutene (elv og innsjø) får en mottaker nedover: bredde først fra utløpene (ved havet eller kanten av dalen),
// bare oppover eller flatt (innsjøene er flate). Ruter uten vei ut får -1 (stokkene setter seg fast og går tapt).
void Settlement::compute_float_receivers() {
    const int W = v_->w, Hh = v_->h, N = W * Hh;
    float_recv_.assign(static_cast<size_t>(N), -1);
    if (v_->river.size() == 0) return;
    auto water = [&](int i) { return v_->river[i] || v_->lake[i]; };
    std::vector<uint8_t> seen(static_cast<size_t>(N), 0);
    std::deque<int> q;
    for (int i = 0; i < N; ++i) {
        if (!water(i)) continue;
        const int x = i % W, y = i / W;
        bool exit = x == 0 || y == 0 || x == W - 1 || y == Hh - 1;
        for (int k = 0; k < 8 && !exit; ++k) {
            const int nx = x + kDx[k], ny = y + kDy[k];
            if (nx >= 0 && ny >= 0 && nx < W && ny < Hh && v_->ocean[ny * W + nx]) exit = true;
        }
        if (exit) { float_recv_[i] = -2; seen[i] = 1; q.push_back(i); }
    }
    while (!q.empty()) {
        const int t = q.front();
        q.pop_front();
        const int x = t % W, y = t / W;
        for (int k = 0; k < 8; ++k) {
            const int nx = x + kDx[k], ny = y + kDy[k];
            if (nx < 0 || ny < 0 || nx >= W || ny >= Hh) continue;
            const int n = ny * W + nx;
            if (seen[n] || !water(n) || v_->height_m[n] < v_->height_m[t] - 0.25f) continue;
            seen[n] = 1;
            float_recv_[n] = t;
            q.push_back(n);
        }
    }
}

// Nærmeste fløtingsrute innen float_reach fra hogsten, med en landrute ved siden av i bygdas område
int Settlement::float_drop_tile(const Building& b, int* stand) const {
    const int W = v_->w, Hh = v_->h;
    const int cx = b.x + b.w / 2, cy = b.y + b.h / 2, R = p_.float_reach;
    int best = -1, best_stand = -1;
    int best_d = 0;
    for (int y = std::max(0, cy - R); y <= std::min(Hh - 1, cy + R); ++y)
        for (int x = std::max(0, cx - R); x <= std::min(W - 1, cx + R); ++x) {
            const int i = y * W + x;
            if (!floatable(i)) continue;
            const int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (best >= 0 && d >= best_d) continue;
            // Landruta ved elva, så folk kan stå der og velte stokkene ut
            for (int k = 0; k < 8; ++k) {
                const int nx = x + kDx[k], ny = y + kDy[k];
                if (nx < 0 || ny < 0 || nx >= W || ny >= Hh || !passable(nx, ny)) continue;
                const int n = ny * W + nx;
                if (regions_[n] != home_region_ || occupied_[n] >= 0 || tile_unreachable(n)) continue;
                best = i;
                best_stand = n;
                best_d = d;
                break;
            }
        }
    if (stand) *stand = best_stand;
    return best;
}

bool Settlement::float_ok(const Building& b) const {
    return b.type >= 0 && types_[b.type].floats && float_drop_tile(b, nullptr) >= 0;
}

bool Settlement::boom_ok(int type, int x, int y, int w, int h) const {
    if (type < 0 || type >= static_cast<int>(types_.size()) || !types_[type].boom) return true;
    if (w < 0) w = types_[type].w;
    if (h < 0) h = types_[type].h;
    const int m = p_.boom_bank;
    for (int yy = y - m; yy < y + h + m; ++yy)
        for (int xx = x - m; xx < x + w + m; ++xx)
            if (xx >= 0 && yy >= 0 && xx < v_->w && yy < v_->h && floatable(yy * v_->w + xx)) return true;
    return false;
}

int Settlement::floating_count() const {
    int n = 0;
    for (const FloatGroup& g : floating_) n += g.count;
    return n;
}

void Settlement::command_set_float(int building, bool on) {
    commands_.push_back({CommandKind::SetFloat, building, on ? 1 : 0, 0});
}

void Settlement::debug_float_logs(int tile, int n) {
    if (n <= 0 || tile < 0 || tile >= v_->w * v_->h) return;
    produced_[gi(Good::Timber)] += n;
    floating_.push_back({tile, n, 0.f});
}

// Fløtingstid: vårflommen (dag 15–50 når det er mildt) eller etter tre regndager på rad om sommeren.
// Når tida er over, melder bygda hvor mye som kom fram og hvor mye som gikk tapt.
void Settlement::float_day() {
    const bool was = float_season_;
    if (float_forced_) {
        float_season_ = float_force_on_;
    } else {
        const int d = day_of_year();
        const bool spring = d >= p_.float_spring_first && d <= p_.float_spring_last && temperature(0) > p_.float_spring_temp;
        const bool rain = season() == Season::Summer && weather_ == Weather::Rain && wet_streak_ >= p_.float_rain_days;
        float_season_ = spring || rain;
    }
    if (was && !float_season_ && float_arrived_ + float_lost_ > 0) {
        events_.push_back({tick_, EventKind::FloatingDone, float_arrived_, float_lost_});
        float_arrived_ = float_lost_ = 0;
    }
}

// Lensa som fanger stokkene i denne ruta (vannruter innen boom_reach fra lensa, så hele elva stenges), -1 = ingen
int Settlement::boom_catching(int tile) const {
    const int x = tile % v_->w, y = tile / v_->w, R = p_.boom_bank + p_.boom_reach;
    for (const Building& b : buildings_) {   // lensa når over bredden og elva: boom_bank + boom_reach
        if (b.state != BuildingState::Done || !types_[b.type].boom) continue;
        if (x >= b.x - R && x < b.x + b.w + R && y >= b.y - R && y < b.y + b.h + R) return b.id;
    }
    return -1;
}

void Settlement::float_tick() {
    if (floating_.empty() || !float_season_) return;   // utenfor fløtingstida ligger stokkene fast
    const int timber = gi(Good::Timber);
    for (FloatGroup& g : floating_) {
        for (int step = 0; step < p_.float_speed && g.count > 0; ++step) {
            const int boom = boom_catching(g.tile);
            if (boom >= 0) {   // lensa: stokkene legges på land ved lensa
                const Building& b = buildings_[boom];
                ground_[b.y * v_->w + b.x] += g.count;
                float_arrived_ += g.count;
                g.count = 0;
                break;
            }
            const int next = float_receiver(g.tile);
            if (next < 0) {   // ut av dalen eller fast for godt
                lost_[timber] += g.count;
                float_lost_ += g.count;
                g.count = 0;
                break;
            }
            g.tile = next;
            g.lost_acc += g.count * p_.float_loss;
            while (g.lost_acc >= 1.f && g.count > 0) {
                g.lost_acc -= 1.f;
                --g.count;
                ++lost_[timber];
                ++float_lost_;
            }
        }
    }
    floating_.erase(std::remove_if(floating_.begin(), floating_.end(), [](const FloatGroup& g) { return g.count <= 0; }),
                    floating_.end());
}

// Hoggeren med stokker på ryggen: i fløtingstida til elva i stedet for lageret
bool Settlement::job_drop_logs(int id) {
    if (!float_season_ || workplace_[id] < 0) return false;
    const Building& wp = buildings_[workplace_[id]];
    if (!wp.float_logs || !types_[wp.type].floats || wp.state != BuildingState::Done) return false;
    int stand = -1;
    const int river = float_drop_tile(wp, &stand);
    if (river < 0 || stand < 0) return false;
    Agent& a = agents_[id];
    a.job = Job{JobKind::DropLogs, stand, wp.id, river, 0, 1, a.carry, Good::Timber};
    request_path(id, stand);
    return true;
}

void Settlement::arrive_drop_logs(int id) {
    Agent& a = agents_[id];
    const int river = a.job.dest_building;
    if (a.carry > 0 && a.carry_good == Good::Timber && river >= 0) {
        bool merged = false;
        for (FloatGroup& g : floating_)
            if (g.tile == river) { g.count += a.carry; merged = true; break; }
        if (!merged) floating_.push_back({river, a.carry, 0.f});
        a.carry = 0;
    }
    end_job(id);
}

// Lensearbeideren: stokker på bakken ved lensa → lageret
bool Settlement::job_boom(int id, const Building& wp) {
    Agent& a = agents_[id];
    if (nearest_store(a.x, a.y, Good::Timber, goods_[gi(Good::Timber)].weight, false) < 0) return false;
    const int R = std::max(2, types_[wp.type].radius);
    int best = -1;
    float best_d = 0;
    for (auto& [tile, count] : ground_) {
        auto r = ground_reserved_.find(tile);
        const int free = count - (r == ground_reserved_.end() ? 0 : r->second);
        const int x = tile % v_->w, y = tile / v_->w;
        if (free <= 0 || tile_unreachable(tile)) continue;
        if (x < wp.x - R || x >= wp.x + wp.w + R || y < wp.y - R || y >= wp.y + wp.h + R) continue;
        const float d = dist2(a.x, a.y, tile, cost_.w);
        if (best < 0 || d < best_d) { best = tile; best_d = d; }
    }
    if (best < 0) return false;
    ++ground_reserved_[best];
    a.job = Job{JobKind::PickupGround, best, -1, -1, 0, 0};
    request_path(id, best);
    return true;
}

}  // namespace sots
