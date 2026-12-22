// Song Of The Soil - dalkart (M2).
// Et detaljert kart over 3×3 kontinentruter (ca. 3×3 km) rundt et valgt bosted,
// 1000×1000 ruter à 3 m. Høyde, klima, jordsmonn og ressurser arves fra kontinentet
// og får detaljer oppå. Elver som renner inn fra utsiden tar med seg vannføringen.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "sots/grid.hpp"
#include "sots/world.hpp"

namespace sots {

struct ValleyParams {
    int size_cells = 3;   // kontinentruter langs hver side
    int tiles = 1000;     // dalruter langs hver side
    float tile_m = 3.0f;  // meter per dalrute
};

// Grunntype (jord/underlag)
enum Ground : uint8_t {
    kGOcean = 0, kGLake, kGRiver, kGRock, kGThinSoil, kGMoraine, kGClay, kGAlluvium,
    kGBog, kGBeach, kGIce, kGroundCount
};

// Vegetasjon
enum Vegetation : uint8_t {
    kVNone = 0, kVDeciduous, kVConifer, kVBirch, kVMeadow, kVHeath, kVBogPlants, kVGlacier, kVegCount
};

// Forekomster (punktvise ressurser)
enum Deposit : uint8_t {
    kDNone = 0, kDIron, kDCopper, kDSoapstone, kDSlate, kDLime, kDepositCount
};

struct DepositSite { uint8_t type; int x, y; float radius, richness; bool hidden = false; };   // M33: hidden = under jorda
struct RiverEntry { int x, y; float flow; };  // der en elv kommer inn fra utsiden

struct Valley {
    int w = 0, h = 0;
    int cx = 0, cy = 0;          // midtrute på kontinentet
    float tile_m = 3.0f;
    uint64_t seed = 0;
    uint8_t region = 0;          // regionen til midtruta (sots::Region)

    GridF height_m;              // moh (vannflate for innsjøer)
    GridF slope;                 // m/m
    GridF flow;                  // vannføring i kontinentenheter (som World::flow)
    GridB ocean, lake, river;    // river = elver og bekker
    GridF t_summer, t_winter, grow_days, precip, snow;

    Grid<uint8_t> ground;        // sots::Ground
    GridF soil_depth;            // 0..1
    GridF fertility;             // 0..1 (inkl. vekstsesong)
    Grid<uint8_t> vegetation;    // sots::Vegetation
    GridF tree_density;          // 0..1 (tømmer)
    Grid<uint8_t> geology;       // bergart (sots::rock_names())

    Grid<uint8_t> deposit;       // sots::Deposit
    GridF deposit_richness;      // 0..1
    GridF stone;                 // brytbar stein 0..1
    GridF peat;                  // torv 0..1
    GridF fish;                  // fisk i vann 0..1 (hav, innsjø, elv)
    GridF reindeer, elk;         // vilt 0..1
    // M34: havet utenfor – beste fiskebank og skreifelt (kvalitet, faller til 0 ved 80 / 40 kontinentruter),
    // retning dit i kontinentruter (bare visning). 0 når dalen ikke har hav.
    float bank_quality = 0.f, skrei_quality = 0.f;
    int bank_dx = 0, bank_dy = 0;

    Grid<uint8_t> objects;       // trær og steinblokker (sots/objects.hpp)
    GridF flood_risk;            // M17: flomfare 0..1 (tom = ingen)
    GridF avalanche_risk;        // M17: rasfare 0..1 (tom = ingen)
    GridF surge_risk;            // M36: stormflofare 0..1 (lav mark ved havet)
    GridF slide_risk;            // M36: jordskredfare 0..1 (bratte løsmasser og løpet ned)
    GridF rock_risk;             // M36: steinskredfare 0..1 (under bratt berg)

    std::vector<DepositSite> deposits;
    std::vector<RiverEntry> river_entries;

    // M62: landeveien gjennom dalen (rute-indekser, også over elv og innsjø: bru) og veiene til tettstedene. Hører
    // ikke til valley_fingerprint: eldre bygder får veien lagt på ledige ruter ved lasting
    std::vector<int> road;
    std::vector<TownLink> links;
};

// M17: naturfarer (stup over release_max_slope holder ikke på snøen). Flom: elver med vannføring ≥ flood_min_flow og innsjøer stiger rise meter (elv: min–max etter
// vannføring opp til flood_flow_ref), høyst flood_reach ruter ut. Ras: utløsning ved helning ≥ release_slope, snø ≥
// release_snow og skog ≤ release_max_trees; løpet følger bratteste fall og stopper runout_tiles ruter etter at
// helningen er under runout_slope. Faren = 1 − e^(−load_scale · sum av styrker), naboene får spread av den.
struct HazardParams {
    float flood_min_flow = 2.f, flood_flow_ref = 20.f, flood_rise_min = 1.f, flood_rise_max = 4.f, flood_lake_rise = 1.5f;
    int flood_reach = 15, flood_lake_reach = 8;   // faren avtar også med avstanden: × (1 − (d / (reach + 1))²)
    float release_slope = 0.6f, release_max_slope = 1.2f, release_snow = 0.25f, release_max_trees = 0.3f, full_snow = 0.6f;
    float runout_slope = 0.25f, load_scale = 0.05f, spread = 0.6f;
    int runout_tiles = 10, max_run = 300;
    // M36: stormflo – lav mark inntil surge_rise m over havet innen surge_reach ruter
    float surge_rise = 3.f;
    int surge_reach = 10;
    // M36: jordskred – løsmasser med helning slide_slope..slide_max_slope og skog under slide_max_trees, løpet ned
    float slide_slope = 0.22f, slide_max_slope = 1.0f, slide_max_trees = 0.4f, slide_load_scale = 0.08f;
    int slide_run = 80;
    // M36: steinskred – berg brattere enn rock_slope; steinene ruller høyst rock_run ruter ned
    float rock_slope = 0.6f, rock_load_scale = 0.15f;
    int rock_run = 12;
};
void compute_hazards(Valley& v, const HazardParams& p = HazardParams());

const std::vector<std::string>& ground_names();
const std::vector<std::string>& vegetation_names();
const std::vector<std::string>& deposit_names();

// Lager dalkartet for kontinentruta (cx, cy). Deterministisk fra verdens seed og (cx, cy).
Valley generate_valley(const World& w, int cx, int cy, const ValleyParams& p = ValleyParams());

// RGB8-visning av dalen (rad for rad).
std::vector<unsigned char> render_valley(const Valley& v);

// Spillbarhet: det som finnes innen radius ruter fra (x, y) (standard: midten av dalen). Dyrkbar = land med
// jord (ikke berg, myr, strand eller is), fruktbarhet ≥ farm_fert og helning ≤ farm_slope; skog = tretetthet ≥
// forest_min; stein = brytbar stein ≥ stone_min (som steinbruddet). ok når alle fire når minstekravene.
struct ValleyCheck {
    int farm = 0, forest = 0, water = 0, stone = 0, land = 0;   // ruter
    bool ok = false;
    std::string missing;   // norsk, kommaliste over det som mangler ("" når ok)
};
struct ValleyCheckParams {
    int radius = 200;                 // 600 m
    int water_radius = 400;           // 1,2 km: vann (bekk, elv, innsjø eller hav)
    float farm_fert = 0.3f, farm_slope = 0.25f, forest_min = 0.3f, stone_min = 0.2f;
    int min_farm = 2000, min_forest = 3000, min_water = 1, min_stone = 20;
};
ValleyCheck check_valley(const Valley& v, int x = -1, int y = -1, const ValleyCheckParams& p = ValleyCheckParams());

}  // namespace sots
