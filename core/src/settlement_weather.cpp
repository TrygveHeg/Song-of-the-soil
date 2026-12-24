// Vær og høyonn (M10): én trekning per dag fra en Markov-kjede med to tilstander (tørt/vått) og egen
// generator, varsel for de neste dagene fra samme kjede, og hesjene: henging av slått gras.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

namespace {
float base_chance(const SettlementParams& p, float wetness) {
    return std::clamp(p.rain_base + p.rain_per_precip * wetness, 0.f, 1.f);
}
}  // namespace

void Settlement::weather_day() {
    const float p = base_chance(p_, wetness_), r = p_.rain_persist;
    const float chance = wet() ? p + r * (1 - p) : p * (1 - r);
    bool w = weather_rng_.uniform() < chance;   // trekkes alltid, så tvunget vær ikke forskyver rekka
    Weather forced = Weather::Dry;
    const bool is_forced = !forced_weather_.empty();
    if (is_forced) {
        forced = forced_weather_.front();
        w = forced != Weather::Dry;
        forced_weather_.pop_front();
    }
    // v0.56: snø når det er kuldegrader, ellers regn (før: snø hele vinteren)
    const float temp = temperature();
    weather_ = is_forced ? forced : !w ? Weather::Dry : temp <= p_.snow_temp ? Weather::Snow : Weather::Rain;
    snow_day(!w ? 0.f : is_forced ? mean_precip_mm() : precip_mm());
    if (w) {
        ++wet_streak_;
        dry_streak_ = 0;
    } else {
        ++dry_streak_;
        wet_streak_ = 0;
    }
}

// v0.56: dagstemperatur fra dalens vinter- og sommertemperatur ved opphavet (kaldeste og varmeste måned) med en
// jevn variasjon over noen dager og litt fra dag til dag. Ren funksjon av dagen og stedet: lagres ikke, trekker ingenting.
static float hash01(uint64_t k) {
    k += 0x9E3779B97F4A7C15ull;
    k = (k ^ (k >> 30)) * 0xBF58476D1CE4E5B9ull;
    k = (k ^ (k >> 27)) * 0x94D049BB133111EBull;
    k ^= k >> 31;
    return static_cast<float>(k >> 40) / static_cast<float>(1ull << 24);
}

float Settlement::temperature(int days_ahead) const {
    const float tw = v_->t_winter.inside(ox_, oy_) ? v_->t_winter(ox_, oy_) : -4.f;
    const float ts = v_->t_summer.inside(ox_, oy_) ? v_->t_summer(ox_, oy_) : 14.f;
    const int64_t day = tick_ / kTicksPerYear * 365 + day_of_year() + days_ahead;
    const int d = static_cast<int>(day % 365);
    const float mean = 0.5f * (tw + ts), amp = 0.5f * std::max(0.f, ts - tw);
    const float season = mean + amp * std::cos(6.2831853f * (d - p_.temp_warmest_day) / 365.f);
    const uint64_t key = static_cast<uint64_t>(ox_) * 73856093ull ^ static_cast<uint64_t>(oy_) * 19349663ull;
    const int64_t knot = day / 4;
    const float f = static_cast<float>(day % 4) / 4.f, s = f * f * (3 - 2 * f);
    const float a = hash01(key ^ static_cast<uint64_t>(knot) * 0x632BE59BD9B4E019ull);
    const float b = hash01(key ^ static_cast<uint64_t>(knot + 1) * 0x632BE59BD9B4E019ull);
    const float daily = hash01(key * 31 ^ static_cast<uint64_t>(day) * 0x8CB92BA72F3D8DD7ull);
    return season + ((a + (b - a) * s) * 2 - 1) * p_.temp_noise + (daily * 2 - 1) * p_.temp_noise_daily;
}

// ---- M73 fase 0: nedbør i mm og snødybde ------------------------------------------------
float Settlement::mean_precip_mm() const {
    const float w = wetness_;
    const float year = p_.precip_mm_base + p_.precip_mm_linear * w + p_.precip_mm_square * w * w;
    return year / 365.f / std::max(0.01f, base_chance(p_, w));
}

// Mange små og noen store nedbørsdager. Fast hash av stedet og dagen, så ingen tilfeldig trekning legges til
float Settlement::precip_mm() const {
    if (!wet()) return 0;
    const uint64_t key = static_cast<uint64_t>(ox_) * 73856093ull ^ static_cast<uint64_t>(oy_) * 19349663ull;
    const uint64_t day = static_cast<uint64_t>(tick_ / kTicksPerYear * 365 + day_of_year());
    const float u = hash01(key * 17 ^ day * 0xA24BAED4963EE407ull);
    return mean_precip_mm() * std::min(p_.precip_max_factor, -std::log(1.f - u));
}

static float cm_per_mm(const SettlementParams& p, float temp) {
    return std::clamp(1.f - p.snow_cold_factor * temp, 1.f, p.snow_max_cm);
}

float Settlement::new_snow_cm() const { return weather_ == Weather::Snow ? precip_mm() * cm_per_mm(p_, temperature()) : 0.f; }

void Settlement::snow_day(float mm) {
    const float temp = temperature();
    if (weather_ == Weather::Snow) {
        swe_ += mm;
        snow_cm_ += mm * cm_per_mm(p_, temp);
    } else if (mm > 0) {
        snow_cm_ = std::max(0.f, snow_cm_ - p_.rain_pack * mm);   // regnet klapper snøen sammen
    }
    if (temp > 0 && swe_ > 0) {
        const float melt = std::min(swe_, p_.melt_mm_degree * temp + p_.melt_mm_rain * mm * temp);
        snow_cm_ *= (swe_ - melt) / swe_;
        swe_ -= melt;
    }
    const float packed = p_.snow_packed * swe_;
    if (snow_cm_ > packed) snow_cm_ -= p_.snow_settle * (snow_cm_ - packed);
    snow_cm_ = std::max(snow_cm_, 0.9f * packed);
    if (swe_ < 0.5f) swe_ = snow_cm_ = 0;
}

// P(vått om k dager) = p + (i dag − p) × r^k, der «i dag» er 1 når det er vått og 0 når det er tørt
float Settlement::rain_chance(int days_ahead) const {
    const float p = base_chance(p_, wetness_), r = p_.rain_persist;
    return p + ((wet() ? 1.f : 0.f) - p) * std::pow(r, static_cast<float>(std::max(1, days_ahead)));
}

// ---- Hesjer --------------------------------------------------------------------------
bool Settlement::hay_ready(const Building& b) const {
    return types_[b.type].hay_rack && b.hay > 0 && b.dryness >= 1.f && dry_streak_ >= p_.dry_last_days;
}

void Settlement::rack_took(Building& b, int n) {
    b.hay -= n;
    consumed_[gi(Good::Grass)] += n;   // graset er blitt høy
    produced_[gi(Good::Hay)] += n;
    if (b.hay <= 0) b.dryness = b.rot_acc = 0;
}

void Settlement::hay_day() {
    const int grass = gi(Good::Grass);
    if (day_of_year() == 210) {
        // Vinteren: henging avbrytes, og alt gras som ikke er tatt inn (og ikke reservert som høy) er tapt
        int carried = 0;
        for (size_t k = 0; k < agents_.size(); ++k) {
            Agent& a = agents_[k];
            if (a.state == AgentState::Dead) continue;
            if (a.job.kind == JobKind::HangHay) {
                if (active_search_ == static_cast<int>(k)) active_search_ = -1;
                release_job(a);
                set_idle(a);
                a.wait = 0;
            }
            if (a.carry > 0 && a.carry_good == Good::Grass) {
                carried += a.carry;
                a.carry = 0;
            }
        }
        lost_[grass] += carried;
        if (carried > 0) events_.push_back({tick_, EventKind::HayLost, -1, carried});
        for (Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (b.state != BuildingState::Done) continue;
            int* stack = t.hay_rack ? &b.hay : t.meadow ? &b.grain_stack : nullptr;
            if (!stack) continue;
            const int n = *stack - (t.hay_rack ? b.hay_reserved_out : b.stack_reserved);
            if (n <= 0) continue;
            *stack -= n;
            lost_[grass] += n;
            if (t.hay_rack && b.hay <= 0) b.dryness = 0;
            b.rot_acc = 0;
            events_.push_back({tick_, EventKind::HayLost, b.id, n});
        }
        return;
    }
    if (season() == Season::Winter) return;
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || (!t.hay_rack && !t.meadow)) continue;
        if (!wet()) {
            b.rot_reported = false;
            b.rot_acc = 0;
        }
        if (t.hay_rack && b.hay > 0) {   // tørking
            if (wet()) {
                b.dryness = std::max(0.f, b.dryness - p_.rain_setback);
            } else {
                b.dryness = std::min(1.f, b.dryness + 1.f / static_cast<float>(p_.dry_days));
                if (b.dryness > 0.9999f) b.dryness = 1.f;   // 14 × 1/14 i flyttall
            }
        }
        if (!wet()) continue;
        // Råte: hesja etter rot_after våte dager på rad, stakken på bakken fra første våte dag; reservert røres ikke
        int* stack;
        int avail;
        float rate;
        if (t.hay_rack) {
            if (wet_streak_ <= p_.rot_after) continue;
            stack = &b.hay;
            avail = b.hay - b.hay_reserved_out;
            rate = p_.rot_rate;
        } else {
            stack = &b.grain_stack;
            avail = b.grain_stack - b.stack_reserved;
            rate = p_.ground_rot_rate;
        }
        if (avail <= 0) continue;
        b.rot_acc += avail * rate;
        const int n = std::min(avail, static_cast<int>(b.rot_acc));
        if (n <= 0) continue;
        b.rot_acc -= n;
        *stack -= n;
        lost_[grass] += n;
        if (t.hay_rack && b.hay <= 0) b.dryness = b.rot_acc = 0;
        if (!b.rot_reported) {
            b.rot_reported = true;
            events_.push_back({tick_, EventKind::HayRotted, b.id, n});
        }
    }
}

bool Settlement::job_from_rack(int id) {
    Agent& a = agents_[id];
    const int carry = goods_[gi(Good::Hay)].carry, weight = goods_[gi(Good::Hay)].weight;
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.hay_rack || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.hay - b.hay_reserved_out <= 0 || !hay_ready(b)) continue;   // klar sjekkes bare her
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    int n = std::min(carry, b.hay - b.hay_reserved_out);
    const int s = nearest_store(a.x, a.y, Good::Hay, n * weight, false);
    if (s < 0) return false;
    {   // M45: låvebro
        const int more = std::min(bridge_carry(buildings_[s], carry), b.hay - b.hay_reserved_out);
        if (more > n && store_free(buildings_[s]) >= more * weight) n = more;
    }
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    b.hay_reserved_out += n;
    buildings_[s].stock_reserved_in += n * weight;
    a.job = Job{JobKind::HaulFromStack, tile, b.id, s, 0, 0, n};
    request_path(id, tile);
    return true;
}
int Settlement::rack_for(float mx, float my, int n) const {
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (!t.hay_rack || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.hay + b.hay_reserved_in + n > hay_capacity_of(b)) continue;
        if (b.hay > 0 && b.dryness >= p_.dry_mix_max) continue;   // vått gras blandes ikke inn i nesten tørt
        float dx = b.x + b.w * 0.5f - mx, dy = b.y + b.h * 0.5f - my, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    return best;
}

// M45: fjøs med høyloft tar gras rett inn (det blir høy, hayloft_share av det)
int Settlement::loft_for(float mx, float my, int n) const {
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        if (!b.opt(kOptHayloft) || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.hay + b.hay_reserved_in + n > hay_capacity_of(b)) continue;
        float dx = b.x + b.w * 0.5f - mx, dy = b.y + b.h * 0.5f - my, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    return best;
}

bool Settlement::start_hang(int id, Building& m) {
    Agent& a = agents_[id];
    const int avail = m.grain_stack - m.stack_reserved;
    if (avail <= 0) return false;
    const int load = grass_carry();   // M65: hesterive
    int r = rack_for(m.x + m.w * 0.5f, m.y + m.h * 0.5f, 1);   // nærmest slåttenga: én hesje fylles først
    if (r < 0) r = loft_for(m.x + m.w * 0.5f, m.y + m.h * 0.5f, std::min(avail, load));   // M45
    if (r < 0) return false;
    Building& rack = buildings_[r];
    const int space = hay_capacity_of(rack) - rack.hay - rack.hay_reserved_in;
    const int n = std::min({load, avail, space});
    if (!types_[rack.type].hay_rack && n < std::min(avail, load)) return false;
    const int tile = store_tile(m, a.x, a.y);
    if (n <= 0 || tile < 0 || access_tile(rack, a.x, a.y) < 0) return false;
    m.stack_reserved += n;
    rack.hay_reserved_in += n;
    a.job = Job{JobKind::HangHay, tile, m.id, r, 0, 0, n, Good::Grass};
    request_path(id, tile);
    return true;
}

bool Settlement::job_hang(int id, Building& m) {
    if (m.state != BuildingState::Done || m.unreachable_until > tick_) return false;
    return start_hang(id, m);
}

bool Settlement::deliver_grass(int id) {
    Agent& a = agents_[id];
    if (season() != Season::Winter || loft_for(a.x, a.y, a.carry) >= 0) {   // M45: høyloftet tar gras også om vinteren
        // 1. Nærmeste hesje med plass til alt hun bærer (eller et høyloft)
        int r = season() != Season::Winter ? rack_for(a.x, a.y, a.carry) : -1;
        if (r < 0) r = loft_for(a.x, a.y, a.carry);
        const int tile = r >= 0 ? access_tile(buildings_[r], a.x, a.y) : -1;
        if (tile >= 0) {
            buildings_[r].hay_reserved_in += a.carry;
            a.job = Job{JobKind::HangHay, tile, -1, r, 0, 1, a.carry, Good::Grass};
            request_path(id, tile);
            return true;
        }
        // 2. Nærmeste slåttengstakk
        int best = -1;
        float best_d = 0;
        for (const Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (!t.meadow || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
            float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
            if (best < 0 || d < best_d) { best = b.id; best_d = d; }
        }
        const int mt = best >= 0 ? store_tile(buildings_[best], a.x, a.y) : -1;
        if (mt >= 0) {
            a.job = Job{JobKind::HangHay, mt, -1, best, 0, 1, a.carry, Good::Grass};
            request_path(id, mt);
            return true;
        }
    }
    // 3. Ingen steder å henge det, eller vinter: graset er tapt
    lost_[gi(Good::Grass)] += a.carry;
    a.carry = 0;
    return false;
}

void Settlement::debug_set_rack(int building, int grass, float dryness) {
    Building& b = buildings_[building];
    int& n = types_[b.type].meadow ? b.grain_stack : b.hay;
    produced_[gi(Good::Grass)] += grass - n;
    n = grass;
    if (!types_[b.type].meadow) b.dryness = dryness;
}

void Settlement::debug_carry(int person, Good g, int n) {
    Agent& a = agents_[person];
    a.carry = n;
    a.carry_good = g;
    produced_[gi(g)] += n;
}

}  // namespace sots
