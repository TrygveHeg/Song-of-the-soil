// Jord som slites (M74): åkeren blir sliten av samme vekst år etter år og hviler seg med brakk, vekstskifte og gjødsel.
// Hver åker har sin egen vekst. Byggtypen sier bare hva den starter med.
#include <algorithm>
#include <cmath>

#include "sots/settlement.hpp"

namespace sots {

uint8_t crop_of_good(Good g) { return g == Good::Potato ? kCropPotato : g == Good::Flax ? kCropFlax : kCropGrain; }

// Åkertypen som gir veksten (-1 = finnes ikke i byggkatalogen)
int Settlement::crop_type_index(uint8_t crop) const {
    for (size_t i = 0; i < types_.size(); ++i)
        if (types_[i].field && !types_[i].meadow && crop_of_good(types_[i].field_crop) == crop) return static_cast<int>(i);
    return -1;
}

// Typen som bestemmer dager, tid og avling for det som vokser på åkeren nå (brakk og slåtteng: byggets egen type)
const BuildingType& Settlement::crop_type_of(const Building& b) const {
    const BuildingType& own = types_[b.type];
    if (!own.field || own.meadow || b.crop == kCropFallow || crop_of_good(own.field_crop) == b.crop) return own;
    const int t = crop_type_index(b.crop);
    return t < 0 ? own : types_[t];
}

float Settlement::soil_factor(const Building& b) const {
    if (!p_.soil || types_[b.type].meadow) return 1.f;
    return p_.soil_floor + (1.f - p_.soil_floor) * b.soil;
}

// Rekker veksten å bli moden på denne åkeren?
bool Settlement::crop_ok(const Building& b, uint8_t crop) const {
    const BuildingType& own = types_[b.type];
    if (!own.field || own.meadow || crop > kCropFallow) return false;
    if (crop == kCropFallow || crop == crop_of_good(own.field_crop)) return true;
    const int t = crop_type_index(crop);
    return t >= 0 && field_ok(t, b.x, b.y, b.w, b.h, b.mask.empty() ? nullptr : &b.mask);
}

void Settlement::command_set_crop(int building, uint8_t plan) { commands_.push_back({CommandKind::SetCrop, building, plan, 0}); }

void Settlement::set_crop(int id, int plan) {
    if (id < 0 || id >= static_cast<int>(buildings_.size()) || plan < 0 || plan > kCropOwn) return;
    Building& b = buildings_[id];
    if (b.state == BuildingState::Removed || !types_[b.type].field || types_[b.type].meadow) return;
    if (plan <= kCropFallow && !crop_ok(b, static_cast<uint8_t>(plan))) return;
    b.crop_plan = static_cast<uint8_t>(plan);
    // Er ingenting sådd eller høstet ennå i år, gjelder valget med en gang; ellers fra neste såtid
    const bool touched = b.harvested > 0 || std::any_of(b.field.begin(), b.field.end(), [](FieldTile f) {
        return f == FieldTile::Sown || f == FieldTile::Ripe;
    });
    if (!touched) b.crop_year = -1;
    if (!touched && day_of_year() >= sow_start_day()) crop_day();
}

// Fra såtida: åkrene som ikke har fått årets vekst, får den (id-rekkefølge). Rotate velger selv: brakk når jorda er sliten og
// bygda har mat, ellers en annen vekst enn i fjor, og aldri mer enn halvparten av åkrene med den samme matveksten.
void Settlement::crop_day() {
    if (day_of_year() < sow_start_day()) return;
    const int year = static_cast<int>(tick_ / kTicksPerYear);
    int rotating = 0, resting = 0, count[3] = {};
    bool any = false;
    for (const Building& b : buildings_) {
        if (b.state == BuildingState::Removed || !types_[b.type].field || types_[b.type].meadow) continue;
        any = any || b.crop_year != year;
        if (b.crop_plan != kCropRotate) continue;
        ++rotating;
        if (b.crop_year != year) continue;
        if (b.crop == kCropFallow) ++resting;
        else ++count[b.crop];
    }
    if (!any) return;
    const bool food = food_days_now() >= p_.soil_food_days;
    for (Building& b : buildings_) {
        if (b.state == BuildingState::Removed || !types_[b.type].field || types_[b.type].meadow || b.crop_year == year) continue;
        const uint8_t own = crop_of_good(types_[b.type].field_crop);
        b.crop_year = year;
        if (b.crop_plan != kCropRotate) {
            b.crop = b.crop_plan == kCropOwn ? own : b.crop_plan;
            continue;
        }
        if (b.soil < p_.soil_tired && food && resting < std::max(1, rotating / 3)) {
            b.crop = kCropFallow;
            ++resting;
            continue;
        }
        const uint8_t last = b.crop_last;
        uint8_t next = own;
        if (last == kCropGrain) next = own == kCropFlax ? kCropFlax : kCropPotato;
        else if (last == kCropPotato) next = own == kCropFlax ? kCropFlax : kCropGrain;
        else if (last == kCropFlax) next = kCropGrain;
        if (next != kCropFlax && own != kCropFlax && count[next] >= (rotating + 1) / 2)
            next = next == kCropGrain ? kCropPotato : kCropGrain;
        b.crop = crop_ok(b, next) ? next : own;
        ++count[b.crop];
    }
}

// Dag 0: oppgjøret for året som gikk, etter andelen av rutene som ble høstet. Kjøres før gjødslinga nullstilles.
void Settlement::soil_year(Building& b) {
    const float share = std::min(1.f, static_cast<float>(b.harvested) / static_cast<float>(std::max(1, b.area())));
    const bool grew = share > 0 && b.crop <= kCropFlax;
    const uint8_t now = grew ? b.crop : static_cast<uint8_t>(kCropFallow);
    const float wear[3] = {p_.soil_grain, p_.soil_potato, p_.soil_flax};
    float d = p_.soil_nature + (1.f - share) * p_.soil_rest;
    if (grew) d -= share * (wear[b.crop] + (b.crop_last == b.crop ? p_.soil_same : 0.f));
    d += p_.soil_manure * std::min(1.f, static_cast<float>(b.fertilized) / static_cast<float>(manure_need(b)));
    b.crop_years = b.crop_last == now ? b.crop_years + 1 : 1;
    b.crop_last = now;
    b.harvested = 0;
    if (!p_.soil) return;
    b.soil = std::clamp(b.soil + d, p_.soil_least, 1.f);
    if (b.soil < p_.soil_tired && !b.soil_told) {
        b.soil_told = true;
        events_.push_back({tick_, EventKind::SoilTired, b.id, static_cast<int>(std::lround(b.soil * 100.f))});
    }
}

}  // namespace sots
