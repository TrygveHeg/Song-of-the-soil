// Song Of The Soil - veifinning i dalkartet (M3): kostnad per rute, sammenhengende områder, A*.
#pragma once
#include <cstdint>
#include <limits>
#include <vector>

#include "sots/grid.hpp"

namespace sots {

struct Valley;

inline constexpr float kImpassable = std::numeric_limits<float>::infinity();

// Utgangsverdier for gangkostnad (1 = fri, flat mark). Justeres under testing.
struct CostParams {
    float base = 1.0f, meadow_heath = 1.1f, forest_per_density = 0.5f, bog = 2.0f, beach = 1.2f;
    float slope_factor = 4.0f, slope_max = 1.2f;   // helning i m/m
    float wade = 4.0f, wade_max_flow = 30.0f;      // elv ca. 8 m bred ved flow 30
    float glacier = 3.0f, tree = 0.5f;
};

// Kostnad for å gå gjennom rute i; kImpassable om den ikke kan krysses
float tile_cost(const Valley& v, const Grid<uint8_t>& objects, size_t i, const CostParams& p);
GridF build_cost(const Valley& v, const Grid<uint8_t>& objects, const CostParams& p = {});

// Sammenhengende områder (4-naboskap) over framkommelige ruter: -1 = uframkommelig, ellers 0, 1, 2 …
// Nummereres i rekkefølgen den første ruta i området dukker opp (rad for rad).
GridI label_regions(const GridF& cost);
std::vector<int> region_sizes(const GridI& regions);

}  // namespace sots
