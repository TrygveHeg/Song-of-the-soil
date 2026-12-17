// M50: bygdebok – en varig krønike over det som skjer i bygda, og gårdsnavn på husene.
// Krøniken lagres, men hashes ikke (den endrer ingenting i simuleringen). Ingen tilfeldighet.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

// Hendelsene som kommer med i krøniken (resten er bare meldinger i spillet)
bool Settlement::chronicle_kind(EventKind k) {
    switch (k) {
        case EventKind::Death: case EventKind::Birth: case EventKind::Marriage:
        case EventKind::Emigrated: case EventKind::Immigrated:
        case EventKind::SpringFlood: case EventKind::RainFlood: case EventKind::Avalanche:
        case EventKind::StormSurge: case EventKind::Landslide: case EventKind::Rockfall:
        case EventKind::YearOmen: case EventKind::BuildingCollapsed: case EventKind::GraveyardMade:
        case EventKind::Discovery: case EventKind::BankFound: case EventKind::NeighbourExplored:
        case EventKind::SettlersLeft: case EventKind::MerchantCame: case EventKind::HorsesCame:
        case EventKind::PolicySet: case EventKind::TingHeld: case EventKind::PolicyRepealed:
        case EventKind::GoalReached: case EventKind::BurnedDown:
        case EventKind::Founded: case EventKind::BuildingDone:
        case EventKind::EpidemicStarted: case EventKind::EpidemicEnded:
        case EventKind::PoorHoliday:   // M55
        case EventKind::PredatorAttack: case EventKind::PredatorKilled: case EventKind::FarmTaken:
            return true;
        default:
            return false;
    }
}

bool Settlement::chronicle_protected(EventKind k) {
    return k == EventKind::Founded || k == EventKind::Death || k == EventKind::GoalReached;
}

void Settlement::chronicle_add(const Event& e) {
    chronicle_.push_back(e);
    const size_t cap = static_cast<size_t>(std::max(10, p_.chronicle_cap));
    if (chronicle_.size() <= cap) return;
    // Over taket: de eldste vanlige hendelsene kuttes (en tiendedel ekstra, så det ikke skjer hver gang)
    size_t cut = chronicle_.size() - cap + cap / 10;
    std::vector<Event> kept;
    kept.reserve(chronicle_.size());
    for (const Event& c : chronicle_) {
        if (cut > 0 && !chronicle_protected(c.kind)) { --cut; continue; }
        kept.push_back(c);
    }
    chronicle_.swap(kept);
}

// Nye hendelser i events_ siden sist (kalles etter hvert step, i take_events og etter start)
void Settlement::chronicle_collect() {
    if (chronicle_seen_ > events_.size()) chronicle_seen_ = 0;
    for (size_t i = chronicle_seen_; i < events_.size(); ++i) {
        const Event& e = events_[i];
        if (!chronicle_kind(e.kind)) continue;
        if (e.kind == EventKind::Death && e.b == static_cast<int>(DeathCause::MovedAway)) continue;   // står som Emigrated
        if (e.kind == EventKind::MerchantCame) {   // første besøk og hvert tiende; a = besøkets nummer
            if (!(trade_visits_ == 1 || trade_visits_ % 10 == 0)) continue;
            chronicle_add({e.tick, e.kind, trade_visits_, e.b});
            continue;
        }
        chronicle_add(e);
    }
    chronicle_seen_ = events_.size();
}

// Gårdens slag etter terrenget: 0 ved vann, 1 i li, 2 høyt, 3 flatt, 4 ellers
int Settlement::farm_category(int x, int y, int w, int h) const {
    const Valley& v = *v_;
    const int W = v.w, H = v.h;
    for (int yy = std::max(0, y - 5); yy < std::min(H, y + h + 5); ++yy)
        for (int xx = std::max(0, x - 5); xx < std::min(W, x + w + 5); ++xx) {
            const size_t i = static_cast<size_t>(yy) * W + xx;
            if (v.ocean[i] || v.lake[i] || v.river[i]) return 0;
        }
    float slope = 0;
    int n = 0;
    for (int yy = std::max(0, y - 2); yy < std::min(H, y + h + 2); ++yy)
        for (int xx = std::max(0, x - 2); xx < std::min(W, x + w + 2); ++xx) {
            slope += v.slope(xx, yy);
            ++n;
        }
    slope = n > 0 ? slope / n : 0.f;
    if (slope >= 0.25f) return 1;
    const int cx = std::clamp(x + w / 2, 0, W - 1), cy = std::clamp(y + h / 2, 0, H - 1);
    if (v.height_m(cx, cy) - v.height_m(ox_, oy_) > 40.f) return 2;
    if (slope < 0.06f) return 3;
    return 4;
}

// Gårdsnavn: slaget etter terrenget, navnet etter rutas plass; finnes alle navnene i slaget, får huset et
// forledd etter beliggenheten i forhold til gården med samme navn (Øvre/Nedre, Søndre/Nordre, Vestre/Østre)
void Settlement::name_farm(Building& b) {
    if (b.farm_name >= 0) return;
    const int cat = farm_category(b.x, b.y, b.w, b.h);
    const int count = std::max(1, std::min(16, data_.farm_counts[cat]));
    auto used = [&](int name, int prefix) {
        for (const Building& o : buildings_)
            if (o.id != b.id && o.state != BuildingState::Removed && o.farm_name == name && o.farm_prefix == prefix) return true;
        return false;
    };
    const uint32_t hsh = static_cast<uint32_t>(b.x) * 73856093u ^ static_cast<uint32_t>(b.y) * 19349663u;
    const int start = static_cast<int>(hsh % static_cast<uint32_t>(count));
    for (int k = 0; k < count; ++k) {
        const int name = cat * 16 + (start + k) % count;
        if (!used(name, 0)) { b.farm_name = name; b.farm_prefix = 0; return; }
    }
    // Alle navnene i slaget er tatt: forledd etter beliggenheten i forhold til gården som har navnet
    for (int k = 0; k < count; ++k) {
        const int name = cat * 16 + (start + k) % count;
        const Building* twin = nullptr;
        for (const Building& o : buildings_)
            if (o.id != b.id && o.farm_name == name && o.farm_prefix == 0) twin = &o;
        std::vector<int> order;
        if (twin) {
            const Valley& v = *v_;
            const float dh = v.height_m(std::clamp(b.x, 0, v.w - 1), std::clamp(b.y, 0, v.h - 1)) -
                             v.height_m(std::clamp(twin->x, 0, v.w - 1), std::clamp(twin->y, 0, v.h - 1));
            if (dh > 3.f) order.push_back(1);
            else if (dh < -3.f) order.push_back(2);
            order.push_back(b.y > twin->y ? 3 : 4);
            order.push_back(b.x < twin->x ? 5 : 6);
        }
        for (int p = 1; p <= 6; ++p) order.push_back(p);
        for (int p : order)
            if (!used(name, p)) { b.farm_name = name; b.farm_prefix = p; return; }
    }
    b.farm_name = cat * 16 + start;   // alt er tatt: samme navn igjen
    b.farm_prefix = 0;
}

}  // namespace sots
