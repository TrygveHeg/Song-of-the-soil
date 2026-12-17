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


// A* på rutenettet som kan stoppe og fortsette: run() bruker et telt budsjett av utvidede
// ruter, så et langt søk kan fordeles over flere tick uten å fryse en frame.
// 8 retninger, ingen hjørneskjæring forbi uframkommelige ruter, uavgjort brytes på (f, indeks).
class Pathfinder {
public:
    enum class Status { Idle, Running, Found, NotFound };

    Pathfinder(const GridF& cost, float min_cost);  // holder referanse til cost

    void set_min_cost(float c) { hmin_ = c; }   // M57: trygg is er billigere enn alt ved start
    void begin(int sx, int sy, int tx, int ty, int max_expansions = 400000);
    // Utvider ruter til budsjettet er brukt opp eller søket er ferdig; trekker fra budget
    Status run(int& budget);
    Status status() const { return status_; }
    const std::vector<int>& path() const { return path_; }  // rute-indekser start→mål
    float path_cost() const { return path_cost_; }

private:
    struct Node { float f, g; int i; };
    float heuristic(int i) const;
    void finish_path();

    const GridF& cost_;
    float hmin_;
    std::vector<float> g_;
    std::vector<int> parent_;
    std::vector<uint32_t> seen_, closed_;  // generasjonsstempel: lik gen_ betyr satt i dette søket
    uint32_t gen_ = 0;
    std::vector<Node> heap_;
    int start_ = -1, goal_ = -1, tx_ = 0, ty_ = 0, expanded_ = 0, max_expansions_ = 0;
    Status status_ = Status::Idle;
    std::vector<int> path_;
    float path_cost_ = 0;
};

}  // namespace sots
