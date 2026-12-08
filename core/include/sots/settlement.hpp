// Song Of The Soil - en bosetting (M3): klokke, nybyggere, bevegelse og veisøk.
// Eier all spilltilstand for bosettingen. Deterministisk: samme dal + data + seed + kommandoer
// gir samme forløp (innenfor samme bygg).
#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "sots/grid.hpp"
#include "sots/pathfinding.hpp"
#include "sots/people.hpp"
#include "sots/rng.hpp"
#include "sots/valley.hpp"

namespace sots {

inline constexpr int kTicksPerSecond = 20;  // ved 1×; 3× og 10× betyr flere tick per sekund

enum class AgentState : uint8_t { Idle = 0, WaitingForPath = 1, Walking = 2 };

// Bevegelsestilstand for én nybygger (indeks = person-id).
// Posisjon i ruter som flyttall: rute (i, j) dekker [i, i+1) × [j, j+1), sentrum i + 0.5.
struct Agent {
    float x = 0, y = 0;
    AgentState state = AgentState::Idle;
    int tx = -1, ty = -1;     // mål
    std::vector<int> path;    // rute-indekser
    size_t path_i = 0;        // neste punkt på stien
    int wait = 0;             // tick til neste målvalg når ledig
};

struct Calendar { int day; int year; };

struct SettlementParams {
    int settler_count = 50;
    int path_budget = 6000;         // utvidede ruter per tick, alle søk til sammen (≈ 1 ms)
    int max_expansions = 400000;    // tak for ett søk
    float speed = 0.2f;             // ruter per tick på kostnad 1 (4 ruter per spillsekund)
    int wander_min = 50, wander_max = 250, idle_min = 20, idle_max = 200, target_tries = 10;
    int min_region = 10000, origin_search = 50;
    CostParams cost;
};

class Settlement {
public:
    Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, uint64_t seed,
               const SettlementParams& p = SettlementParams());
    Settlement(const Settlement&) = delete;
    Settlement& operator=(const Settlement&) = delete;

    // Starter bosettingen ved nærmeste egnede rute; false om ingen finnes innen origin_search
    bool start(int origin_x, int origin_y);
    int origin_x() const { return ox_; }
    int origin_y() const { return oy_; }

    void command_all_go(int x, int y);  // feilsøking; utføres ved starten av neste step()
    void step();

    int64_t tick() const { return tick_; }
    Calendar calendar() const;
    const std::vector<Person>& people() const { return founders_.people; }
    const std::vector<Household>& households() const { return founders_.households; }
    const std::vector<Agent>& agents() const { return agents_; }
    const Grid<uint8_t>& objects() const { return objects_; }
    const GridF& cost() const { return cost_; }
    int person_at(float x, float y, float radius) const;  // nærmeste innen radius, ellers -1
    uint64_t state_hash() const;

private:
    struct Command { int x, y; };

    bool passable(int x, int y) const;
    int region_at(float x, float y) const;
    void update_idle(int id);
    void move(Agent& a);
    void process_paths();
    void set_idle(Agent& a);

    std::shared_ptr<const Valley> v_;
    PeopleData data_;
    SettlementParams p_;
    Pcg32 rng_;
    Grid<uint8_t> objects_;
    GridF cost_;
    GridI regions_;
    std::unique_ptr<Pathfinder> pf_;
    Founders founders_;
    std::vector<Agent> agents_;
    std::deque<int> path_queue_;
    int active_search_ = -1;
    std::vector<Command> commands_;
    int64_t tick_ = 0;
    int ox_ = -1, oy_ = -1;
};

}  // namespace sots
