// Fjøs og kyr (M9): innflytting, fôring om vinteren, sult, kalver og melk – én gang per dag i id-rekkefølge –
// og fjøsarbeidernes jobber (hente høy, yste) og bæring av oststakken.
#include <algorithm>

#include "sots/settlement.hpp"

namespace sots {

int Settlement::cows_total() const {
    return loose_cows_ + animals_total(Animal::Cow);
}

int Settlement::animals_total(Animal k) const {   // M35
    int n = 0;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].cows_capacity > 0 && types_[b.type].animal == k) n += b.cows;
    return n;
}

float Settlement::hay_factor(const BuildingType& t) const {   // M31, M35
    switch (t.animal) {
        case Animal::Sheep: return p_.sheep_hay_factor;
        case Animal::Goat: return p_.goat_hay_factor;
        case Animal::Pig: return p_.pig_hay_factor;
        case Animal::Horse: return p_.horse_hay_factor;
        default: return 1.f;
    }
}

float Settlement::hay_need_per_day() const {
    float n = static_cast<float>(loose_cows_);
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state == BuildingState::Done && t.cows_capacity > 0) n += b.cows * hay_factor(t);
    }
    return n * p_.hay_per_cow_day;
}

float Settlement::horse_bonus() const {
    return std::min(p_.horse_bonus_max, animals_total(Animal::Horse) * p_.horse_bonus) +
           std::min(static_cast<int>(p_.horse_bonus_max / p_.horse_bonus + 0.5f), horses_shod()) * p_.shoe_bonus;   // M65: hestesko
}

void Settlement::store_direct(Good g, int n, float x, float y) {
    if (n <= 0) return;
    const int w = std::max(1, goods_[gi(g)].weight);
    produced_[gi(g)] += n;
    while (n > 0) {
        const int s = nearest_store(x, y, g, w, false);
        if (s < 0) break;
        Building& st = buildings_[s];
        const int k = std::min(n, store_free(st) / w);
        if (k <= 0) break;
        st.stock[gi(g)] += k;
        n -= k;
    }
    lost_[gi(g)] += n;
}

// M35: høstslakt. Løse kyr (de har ikke høy), grisene ned til slaughter_keep per grisehus, og så lenge høyet ikke
// rekker fodder_days: griser, geiter, sauer og kyr i den rekkefølgen (fjøs i id-rekkefølge, aldri under slaughter_keep,
// aldri hester). Kjøtt og skinn går rett til nærmeste lager.
void Settlement::slaughter() {
    int animals = 0, meat = 0;
    auto meat_of = [&](Animal k) {
        return k == Animal::Pig ? p_.meat_pig : k == Animal::Sheep ? p_.meat_sheep : k == Animal::Goat ? p_.meat_goat : p_.meat_cow;
    };
    auto kill_in = [&](Building& b, int n) {
        const Animal k = types_[b.type].animal;
        b.cows -= n;
        animals += n;
        meat += n * meat_of(k);
        store_direct(Good::Meat, n * meat_of(k), b.x + b.w * 0.5f, b.y + b.h * 0.5f);
        if (k != Animal::Pig) store_direct(Good::Hide, n, b.x + b.w * 0.5f, b.y + b.h * 0.5f);
    };
    if (loose_cows_ > 0) {
        const int n = loose_cows_;
        loose_cows_ = 0;
        animals += n;
        meat += n * p_.meat_cow;
        store_direct(Good::Meat, n * p_.meat_cow, static_cast<float>(ox_), static_cast<float>(oy_));
        store_direct(Good::Hide, n, static_cast<float>(ox_), static_cast<float>(oy_));
    }
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state == BuildingState::Done && t.cows_capacity > 0 && t.animal == Animal::Pig && b.cows > p_.slaughter_keep)
            kill_in(b, b.cows - p_.slaughter_keep);
    }
    const double hay = static_cast<double>(goods_in_world(Good::Hay));
    for (Animal k : {Animal::Pig, Animal::Goat, Animal::Sheep, Animal::Cow})
        for (Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (b.state != BuildingState::Done || t.cows_capacity <= 0 || t.seter || t.animal != k) continue;
            while (b.cows > p_.slaughter_keep && hay_need_per_day() * p_.fodder_days > hay) kill_in(b, 1);
        }
    if (animals > 0) events_.push_back({tick_, EventKind::Slaughtered, animals, meat});
}

int Settlement::sheep_total() const {   // M31
    int n = 0;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && types_[b.type].sheep) n += b.cows;
    return n;
}

void Settlement::barn_day() {
    const int d = day_of_year();
    const bool winter = season() == Season::Winter;
    // 1. Løse kyr flytter inn i ferdige fjøs med plass (M12: ikke i setra; dit kommer de ved buføring)
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.cows_capacity <= 0 || t.seter || t.animal != Animal::Cow || loose_cows_ <= 0) continue;
        const int n = std::min(loose_cows_, cows_capacity_of(b) - b.cows);
        b.cows += n;
        loose_cows_ -= n;
    }
    // 2. Fôring: om vinteren står kyrne inne og eter høy; høy som mangler, skyldes ikke
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.cows_capacity <= 0) continue;
        if (!winter || b.cows <= 0 || t.seter) {
            b.hungry_days = 0;
            b.hay_acc = 0;
            continue;
        }
        b.hay_acc += b.cows * p_.hay_per_cow_day * hay_factor(t);   // M31, M35: sau, geit og gris eter lite
        const int due = static_cast<int>(b.hay_acc);
        b.hay_acc -= due;
        const int eat = std::min(due, b.hay);
        b.hay -= eat;
        consumed_[gi(Good::Hay)] += eat;
        if (b.manure_cellar) {   // M25: møkka fra kyrne som står inne, samles i kjelleren
            b.manure_acc += b.cows * p_.manure_per_cow_day * (b.opt(kOptManurePit) ? p_.manure_pit : 1);   // M45
            const int m = static_cast<int>(b.manure_acc);
            b.manure_acc -= m;
            b.manure = std::min(manure_capacity_of(b), b.manure + m);
        }
        const bool hungry = eat < due || (b.hay == 0 && b.hay_acc > 0);
        if (!hungry) {
            b.hungry_days = 0;
        } else if (++b.hungry_days >= p_.cow_starve_days * (b.opt(kOptCalving) ? p_.calving_starve : 1)) {   // M45
            --b.cows;
            if (t.animal == Animal::Cow) ++cows_died_year_;
            b.hungry_days = 0;
            events_.push_back({tick_, EventKind::CowDied, b.id, 0});
        }
    }
    // M45: treskelåve – om vinteren treskes kornet i låven inne, og det blir litt mer
    if (winter)
        for (Building& b : buildings_) {
            if (b.state != BuildingState::Done || !b.opt(kOptThreshing)) continue;
            const int grain = b.stock[gi(Good::Grain)];
            if (grain <= 0) continue;
            b.thresh_acc += grain * p_.thresh_per_day;
            int n = static_cast<int>(b.thresh_acc);
            n = std::min(n, std::max(0, store_free(b) / std::max(1, goods_[gi(Good::Grain)].weight)));
            if (n <= 0) continue;
            b.thresh_acc -= n;
            b.stock[gi(Good::Grain)] += n;
            produced_[gi(Good::Grain)] += n;
        }
    // Løse kyr har ikke høy: de sulter hver vinterdag
    if (!winter || loose_cows_ <= 0) {
        loose_hungry_days_ = 0;
    } else if (++loose_hungry_days_ >= p_.cow_starve_days) {
        --loose_cows_;
        ++cows_died_year_;
        loose_hungry_days_ = 0;
        events_.push_back({tick_, EventKind::CowDied, -1, 0});
    }
    // 3. Kalver første sommerdag i fjøs der kyrne er mette: én per to kyr. Kalver som ikke får plass, blir løse
    //    kyr og flytter inn i neste fjøs med plass (ellers kunne buskapen aldri vokse forbi ett fjøs).
    if (d == 60)
        for (Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (b.state != BuildingState::Done || t.cows_capacity <= 0 || t.seter || b.hungry_days > 0) continue;
            if (t.animal != Animal::Cow) {   // M31, M35: lam, kje, smågriser og føll så langt det er plass; aldri løse
                const float rate = t.animal == Animal::Sheep ? p_.lamb_rate : t.animal == Animal::Goat ? p_.kid_rate
                                 : t.animal == Animal::Pig ? p_.piglet_rate : p_.foal_rate;
                if ((t.animal == Animal::Pig || t.animal == Animal::Horse) && b.cows < 2) continue;   // trenger et par
                const float calving = b.opt(kOptCalving) ? p_.calving_factor : 1.f;   // M45: kalvingsbinge
                const int lambs = std::min(static_cast<int>(b.cows * rate * calving), cows_capacity_of(b) - b.cows);
                if (lambs <= 0) continue;
                b.cows += lambs;
                events_.push_back({tick_, EventKind::Calves, b.id, lambs});
                continue;
            }
            const int n = b.opt(kOptCalving) ? static_cast<int>(b.cows * 0.5f * p_.calving_factor) : b.cows / 2;   // M45
            if (n <= 0) continue;
            const int fit = std::min(n, cows_capacity_of(b) - b.cows);
            b.cows += fit;
            loose_cows_ += n - fit;
            calves_year_ += n;
            events_.push_back({tick_, EventKind::Calves, b.id, n});
        }
    if (d == p_.slaughter_day) slaughter();   // M35
    // M12: buføring og heimføring (etter kalvingen), så beite for kyrne som er hjemme
    seter_day(d);
    graze_day(d);
    // M31: klipping – ull fra mette sauer i stakken (det som ikke får plass, er borte)
    if (d == p_.shear_day)
        for (Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (b.state != BuildingState::Done || !t.sheep || b.hungry_days > 0 || b.cows <= 0) continue;
            const int n = std::min(b.cows * p_.wool_per_sheep, std::max(0, stack_capacity_of(b) - b.cheese_stack));
            if (n <= 0) continue;
            b.cheese_stack += n;
            produced_[gi(Good::Wool)] += n;
            events_.push_back({tick_, EventKind::Sheared, b.id, n});
        }
    // 4. Melk fra mette kyr; det som ikke får plass i stakken, er borte (melk er ikke en vare). M12: mer på setra
    for (Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || t.cows_capacity <= 0 || b.hungry_days > 0) continue;
        if (t.animal != Animal::Cow && t.animal != Animal::Goat) continue;   // M35: bare kyr og geiter melkes
        b.milk_acc += b.cows * p_.cheese_per_cow_day * (t.seter ? p_.seter_milk_factor : 1.f) *
                      (t.animal == Animal::Goat ? p_.goat_milk_factor : 1.f) * upgraded(b, t.upgrade_milk) *   // M45: ysteri
                      (t.animal == Animal::Cow && !t.seter && case_on(kCaseGrazing, kCaseA) ? p_.case_cheese : 1.f);   // M76
        const int whole = static_cast<int>(b.milk_acc);
        b.milk_acc -= whole;
        b.milk_ready = std::min(b.milk_ready + whole, std::max(b.milk_reserved, stack_capacity_of(b) - b.cheese_stack));
    }
}

// M12: i seterperioden fylles hver seter (id-rekkefølge) med løse kyr først, så fra fjøs i id-rekkefølge;
// på heimføringsdagen går kyrne til fjøs med plass, resten blir løse
void Settlement::seter_day(int d) {
    const bool season = d >= p_.buforing_day && d < p_.heimforing_day;
    if (!season && d != p_.heimforing_day) return;
    for (Building& st : buildings_) {
        if (st.state != BuildingState::Done || !types_[st.type].seter) continue;
        if (season) {
            int moved = std::min(loose_cows_, cows_capacity_of(st) - st.cows);
            loose_cows_ -= moved;
            st.cows += moved;
            for (Building& f : buildings_) {
                const BuildingType& ft = types_[f.type];
                if (f.state != BuildingState::Done || ft.cows_capacity <= 0 || ft.seter || ft.animal != Animal::Cow) continue;
                const int n = std::min(f.cows, cows_capacity_of(st) - st.cows);
                f.cows -= n;
                st.cows += n;
                moved += n;
            }
            if (moved > 0) events_.push_back({tick_, EventKind::CowsToSeter, st.id, moved});
        } else if (st.cows > 0) {
            const int moved = st.cows;
            for (Building& f : buildings_) {
                const BuildingType& ft = types_[f.type];
                if (f.state != BuildingState::Done || ft.cows_capacity <= 0 || ft.seter || ft.animal != Animal::Cow) continue;
                const int n = std::min(st.cows, cows_capacity_of(f) - f.cows);
                f.cows += n;
                st.cows -= n;
            }
            loose_cows_ += st.cows;
            st.cows = 0;
            events_.push_back({tick_, EventKind::CowsHome, st.id, moved});
        }
    }
}

// M12: hjemmekyrne (fjøs og løse) spiser G = kyr × graze_per_cow_day gras, fordelt likt på alle ruter med gras som
// står (modent, eller brakk før modningsdagen mens det vokser) på alle ferdige slåttenger. Nullstilles dag 0.
void Settlement::graze_day(int d) {
    if (d == 0)
        for (Building& b : buildings_) b.grazed = 0;
    if (d < p_.graze_start || season() == Season::Winter || case_on(kCaseGrazing, kCaseA)) return;   // M76
    int cows = loose_cows_;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (b.state == BuildingState::Done && t.cows_capacity > 0 && !t.seter && t.animal == Animal::Cow) cows += b.cows;   // M31: sauene går i utmarka
    }
    if (cows <= 0) return;
    auto standing = [&](const Building& b) {
        const BuildingType& t = types_[b.type];
        if (b.state != BuildingState::Done || !t.meadow || d >= frost_day_of(b) || b.opt(kOptFence)) return 0;   // M45: gjerdet
        const bool growing = d < sow_start_day() + t.crop_days;   // M18: årets vår
        int n = 0;
        for (FieldTile f : b.field) n += f == FieldTile::Ripe || (growing && f == FieldTile::Fallow);
        return n;
    };
    int total = 0, yield = 0;
    for (const Building& b : buildings_) {
        const int n = standing(b);
        if (n > 0) { total += n; yield = std::max(yield, types_[b.type].yield_per_tile); }
    }
    if (total <= 0) return;
    const float q = cows * p_.graze_per_cow_day / (static_cast<float>(total) * static_cast<float>(yield));
    for (Building& b : buildings_)
        if (standing(b) > 0) b.grazed = std::min(1.f, b.grazed + q);
}

bool Settlement::job_barn(int id, Building& b) {
    Agent& a = agents_[id];
    if (b.state != BuildingState::Done) return false;
    const int barn_tile = access_tile(b, a.x, a.y);
    if (barn_tile < 0) return false;
    // 1. Hente høy når fjøset har plass til en full bør: nærmeste lager med høy eller hesje med klart høy
    //    (M10: aldri rått gras fra slåttenga)
    const int carry = bridge_carry(b, goods_[gi(Good::Hay)].carry);   // M45: låvebro
    if (b.hay + b.hay_reserved_in + carry <= hay_capacity_of(b)) {
        int src = -1;
        float src_d = 0;
        for (const Building& o : buildings_) {
            const BuildingType& ot = types_[o.type];
            if (o.state != BuildingState::Done || o.unreachable_until > tick_) continue;
            const int avail = ot.hay_rack ? (hay_ready(o) ? o.hay - o.hay_reserved_out : 0)
                              : is_store(o) ? o.stock[gi(Good::Hay)] - o.stock_reserved_out[gi(Good::Hay)] : 0;
            if (avail <= 0) continue;
            float dx = o.x + o.w * 0.5f - a.x, dy = o.y + o.h * 0.5f - a.y, dd = dx * dx + dy * dy;
            if (src < 0 || dd < src_d) { src = o.id; src_d = dd; }
        }
        if (src >= 0) {
            Building& s = buildings_[src];
            const bool rack = types_[s.type].hay_rack;
            const int avail = rack ? s.hay - s.hay_reserved_out : s.stock[gi(Good::Hay)] - s.stock_reserved_out[gi(Good::Hay)];
            const int n = std::min(carry, avail);
            const int tile = rack ? access_tile(s, a.x, a.y) : store_tile(s, a.x, a.y);
            if (tile >= 0) {
                if (rack) s.hay_reserved_out += n;
                else s.stock_reserved_out[gi(Good::Hay)] += n;
                b.hay_reserved_in += n;
                a.job = Job{JobKind::FetchHay, tile, src, b.id, 0, 0, n};
                request_path(id, tile);
                return true;
            }
        }
    }
    // 2. Yste: melk som ingen andre arbeider med
    if (b.milk_ready - b.milk_reserved > 0) {
        ++b.milk_reserved;
        a.job = Job{JobKind::Milk, barn_tile, b.id, -1, 0, 1};
        request_path(id, barn_tile);
        return true;
    }
    return false;  // 3. arbeidsfolk-jobber
}

bool Settlement::job_from_barn(int id) {
    Agent& a = agents_[id];
    int best = -1;
    float best_d = 0;
    for (const Building& b : buildings_) {
        const BuildingType& t = types_[b.type];
        if (t.cows_capacity <= 0 || b.state != BuildingState::Done || b.unreachable_until > tick_) continue;
        if (b.cheese_stack - b.cheese_stack_reserved <= 0) continue;
        float dx = b.x + b.w * 0.5f - a.x, dy = b.y + b.h * 0.5f - a.y, d = dx * dx + dy * dy;
        if (best < 0 || d < best_d) { best = b.id; best_d = d; }
    }
    if (best < 0) return false;
    Building& b = buildings_[best];
    const Good g = types_[b.type].stack_good();   // M31: ull fra sauefjøset
    const int carry = goods_[gi(g)].carry, weight = goods_[gi(g)].weight;
    const int n = std::min(carry, b.cheese_stack - b.cheese_stack_reserved);   // alltid det som er der (lærdom fra M8)
    const int s = nearest_store(a.x, a.y, g, n * weight, false);
    if (s < 0) return false;
    const int tile = access_tile(b, a.x, a.y);
    if (tile < 0) return false;
    b.cheese_stack_reserved += n;
    buildings_[s].stock_reserved_in += n * weight;
    a.job = Job{JobKind::HaulFromStack, tile, b.id, s, 0, 0, n};
    request_path(id, tile);
    return true;
}

void Settlement::debug_add(int building, Good g, int n) {
    buildings_[building].stock[gi(g)] += n;
    produced_[gi(g)] += n;
}

void Settlement::debug_set_hay(int building, int n) {
    produced_[gi(Good::Hay)] += n - buildings_[building].hay;
    buildings_[building].hay = n;
}

}  // namespace sots
