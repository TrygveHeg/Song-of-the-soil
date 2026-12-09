// Song Of The Soil - bygg (M4): typer, tilstand og plasseringsregler.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "sots/goods.hpp"
#include "sots/grid.hpp"

namespace sots {

struct Valley;

// Fra game/data/buildings.json (sendt inn fra Godot); default_building_types() har samme verdier
struct BuildingType {
    std::string id, name;
    int w = 1, h = 1;
    int cost_timber = 0, work = 0, slots = 0;
    bool walkable = false;
    int radius = 0, capacity_per_tile = 0, housing = 0;   // capacity_per_tile i vektenheter (M5)
};

const std::vector<BuildingType>& default_building_types();  // lager, tommerhogst, tommerhus

enum class BuildingState : uint8_t { Site = 0, Done = 1 };

struct Building {
    int id = -1, type = -1, x = 0, y = 0;  // (x, y) = øvre venstre hjørne
    BuildingState state = BuildingState::Site;
    int timber_delivered = 0, timber_reserved = 0;          // byggetomt
    int work_done = 0;
    int workers_wanted = 0;
    std::vector<int> workers;                               // person-id
    Goods stock{}, stock_reserved_out{};                    // lager: varer, og stk. reservert for henting
    int stock_reserved_in = 0;                              // lager: vektenheter reservert for levering
    int household = -1;                                     // hus
    int64_t unreachable_until = -1;
};

// Plasseringsregel: innenfor kartet, framkommelig, ikke vann/elv, ingen steinblokk, helning <= max_slope,
// ingen overlapp (occupied: bygg-id per rute eller -1), hele fotavtrykket i ett område >= min_region.
// Trær er lov (de ryddes før bygging).
bool placement_ok(const Valley& v, const Grid<uint8_t>& objects, const GridI& occupied, const GridI& regions,
                  const std::vector<int>& region_sizes, int min_region, float max_slope,
                  const BuildingType& t, int x, int y);

}  // namespace sots
