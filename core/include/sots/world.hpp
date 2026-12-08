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

struct GenParams {
    uint64_t seed = 42;
    int width = 320, height = 448;
    int erosion_iters = 20;
    std::string shape;                  // tom = velg fra seed
    int lofoten = -1;                   // -1 = velg fra seed, 0 = nei, 1 = ja
    bool features_set = false;          // false = velg fra seed
    std::vector<std::string> features;  // brukes når features_set = true
};

struct IslandCut { float t; bool through; float width; };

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
    std::vector<int32_t> receiver; // D8-mottaker per rute, -1 = utløp

    // Trinn 5: klima
    GridF precip, maritime, t_winter, t_summer, grow_days, frost_months, snow, elev_m;

    // TODO (se docs/PORTING.md): jordsmonn, vegetasjon, geologi, fiske, vilt,
    // vannkraft, regioner og startsteder.
};

World generate(const GenParams& p);

}  // namespace sots
