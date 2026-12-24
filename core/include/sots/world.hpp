// Song Of The Soil - kontinentgenerator.
// Referanseimplementasjon: prototype/mapgen.py. Denne C++-versjonen følger samme
// trinn og formler, men bruker PCG32 i stedet for numpy sin RNG, så kartene blir
// like i karakter, men ikke identiske rute for rute.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "sots/grid.hpp"

namespace sots {

constexpr float kHeightScaleM = 2000.0f;  // høyde 1.0 = 2000 moh. Én rute = ca. 1 km.

struct Capsule { float x0, y0, x1, y1, r; };

// Grunnform. west: (y, x)-punkter, north: (x, y)-punkter. Normaliserte koordinater:
// x 0..1 vest->øst, y 0..1 nord->sør. add = halvøyer, cut = bukter.
struct ShapeDef {
    std::string name;
    std::vector<std::pair<float, float>> west, north;
    std::vector<Capsule> add, cut;
};

struct FeatureDef { std::string name; float probability; };

const std::vector<ShapeDef>& builtin_shapes();
const std::vector<FeatureDef>& builtin_features();
// Feil i en grunnform som kommer utenfra (game/data/shapes.json): "" = brukbar
std::string shape_problem(const ShapeDef& s);

struct GenParams {
    uint64_t seed = 42;
    int width = 320, height = 448;
    int erosion_iters = 20;
    std::string shape;                  // tom = velg fra seed
    int lofoten = -1;                   // -1 = velg fra seed, 0 = nei, 1 = ja
    bool features_set = false;          // false = velg fra seed
    std::vector<std::string> features;  // brukes når features_set = true
    // Grunnformer og spesialformer (fra shapes.json); null = de innebygde. Må leve under generate().
    const std::vector<ShapeDef>* shape_defs = nullptr;
    const std::vector<FeatureDef>* feature_defs = nullptr;
};

struct IslandCut { float t; bool through; float width; };
struct FishFeature {
    std::string type;    // "fishing bank" eller "spawning ground (skrei)"
    int x, y;
    float radius, quality;
    std::string season;  // "all year" / "winter (Feb–Apr)"
};
struct StartSite { int x, y; float score; uint8_t region; };

// M62: tettsteder med handel og administrasjon. wants/makes: bitsett over sots::Good (1 << vare)
enum TownKind : uint8_t { kTownMarket = 0 /* markedsbygd i innlandet */, kTownHarbour = 1 /* havneby */,
                          kTownAdmin = 2 /* administrasjonssted, ett per region */,
                          kTownSettlement = 3 /* M63: bygd styrt av PC-en */ };
enum TownService : uint8_t { kServiceDoctor = 1, kServicePost = 2, kServiceCourt = 4, kServiceBank = 8 };
struct Town {
    int x = 0, y = 0;
    std::string name;
    uint8_t kind = kTownMarket, region = 0, services = 0;
    bool port = false;          // ligger ved havet (dampskipet legger til)
    uint32_t wants = 0, makes = 0;
};
// Landevei (kontinentruter fra tettsted a til b) eller dampskipsled
struct TownRoute { int a = -1, b = -1; std::vector<int> cells; };
// Veien fra en dal til et tettsted. sea: med dampskip. exit: der landveien forlater dalen (0..1 av dalens sider)
struct TownLink {
    int town = -1;
    Town info;
    bool sea = false, road = false;   // road: landevei helt fram fra dalkanten
    float cost = 0;                   // ca. km flat vei
    float exit_x = 0, exit_y = 0;
};


struct RoadCell { int32_t cell = -1; float days = 0; int32_t timber = 0; };   // M73: dagsverk og tømmer til bru

struct World {
    int w = 0, h = 0;
    uint64_t seed = 0;
    std::string shape;
    bool lofoten = false;
    std::vector<std::string> features;
    std::vector<IslandCut> island_cuts;

    // Trinn 1–3: terreng
    GridF height_initial, height;  // 1.0 = 2000 moh, < 0 = under havet
    GridF spine_x;                 // fjellaksens x-posisjon (normalisert) per rute
    GridF belt, alpine;            // platåbelte (0..1) og alpin andel (0..1)
    GridF fjord_carve;
    GridB playable;                // innenfor riksgrensen

    // Trinn 4: vann
    GridB ocean, land, lakes, river;
    GridF flow;                    // akkumulert nedbør (vannføring)
    GridF slope;                   // ca. m/m
    GridF depth;                   // havdybde (høydeenheter)
    GridF filled;                  // fylt høyde (vannflate i innsjøer), høydeenheter
    std::vector<int32_t> receiver; // D8-mottaker per rute, -1 = utløp

    // Trinn 5: klima
    GridF precip, maritime, t_winter, t_summer, grow_days, frost_months, snow, elev_m;

    // Trinn 6: jordsmonn
    GridF soil_depth, fertility;   // 0..1
    GridB bog, bare_rock;

    // Trinn 7: vegetasjon (biomkoder, se Biome)
    Grid<uint8_t> biome;
    GridF forest_density;          // 0..1, tømmer

    // Trinn 8: geologi (bergart, se rock_names()) og malm/stein 0..1
    Grid<uint8_t> geology;
    std::vector<GridF> ore;        // samme rekkefølge som ore_names()
    GridF stone;

    // Trinn 9: fiske, vilt, vannkraft (0..1)
    GridF fish, fish_coast, fish_fjord, fish_banks, fish_skrei, salmon;
    std::vector<FishFeature> fish_features;
    GridF reindeer, elk, hydro, peat;

    // Trinn 10: regioner og startsteder
    Grid<uint8_t> region;          // se Region
    GridF farmable;                // fruktbarhet × sesong, 0 i bratt terreng
    std::vector<StartSite> starts;

    // Trinn 11 (M62): tettsteder, landeveier og dampskipsleder. Egen generator; endrer ingen av lagene over
    std::vector<Town> towns;
    std::vector<TownRoute> roads, sea_lanes;
    GridB road;                    // rutene med landevei
    std::vector<int> built;        // M73: rutene bygdene har bygd vei i siden (add_road); dalkartene bruker bare roads
};

enum Biome : uint8_t {
    kOcean = 0, kLake, kGlacier, kBareMountain, kMountainBirch, kConifer,
    kMixedForest, kBog, kMeadow, kBareRock, kBeach, kBiomeCount
};
enum Region : uint8_t { kRegOcean = 0, kFjordlandet, kFlatbygdene, kNordkysten, kNabolandet };


const std::vector<std::string>& biome_names();
const std::vector<std::string>& region_names();
const std::vector<std::string>& rock_names();
const std::vector<std::string>& ore_names();

struct WorldStats {
    float land_share_playable = 0;
    int flatbygdene_coast_cells = 0;
    float top_m = 0;
    int lake_cells = 0, river_cells = 0;
    float region_share[3] = {0, 0, 0};       // Fjordlandet, Flatbygdene, Nordkysten
    float region_farmable[3] = {0, 0, 0};    // snitt dyrkbarhet per region
};
WorldStats compute_stats(const World& w);

World generate(const GenParams& p);

void place_towns(World& w);        // M62: kalles sist i generate
int town_near(const World& w, int cx, int cy, int r = 1);   // tettstedet innen r ruter (Chebyshev), -1 = ingen
// De nærmeste tettstedene fra dalen rundt (cx, cy): høyst tre over land og tre havner (når dalen har hav), nærmest først
// M63: legger ut count PC-styrte bygder sist i World::towns (de forrige fjernes). Endrer ikke noe annet på kartet
void place_villages(World& w, int count);
// M77: bygda spilleren forlot, sist i towns (så numrene ikke flytter seg); står det en bygd i ruta, brukes den. name "" = nytt navn
int add_village(World& w, int x, int y, const std::string& name = "");
std::vector<TownLink> town_links(const World& w, int cx, int cy);
// M73: rutene uten vei på den billigste traseen fra dalen til stedet, sett fra dalen. Tomt når TownLink::road er sann
std::vector<RoadCell> road_gap(const World& w, int cx, int cy, int town, std::vector<int>* route = nullptr);
void add_road(World& w, const std::vector<int>& cells);
const char* town_kind_name(int kind);

}  // namespace sots
