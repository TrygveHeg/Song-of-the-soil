// Song Of The Soil - nybyggere (M3): personer, husholdninger, genom og navn.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "sots/rng.hpp"

namespace sots {

inline constexpr int64_t kTicksPerYear = 24000;  // et år ≈ 20 min ved 1× (20 tick/s)

enum class Sex : uint8_t { Male = 0, Female = 1 };
enum class DeathCause : uint8_t { None = 0, Hunger = 1, Cold = 2, Both = 3 };  // M5

struct MaleName { std::string name; std::string genitive; };  // tom genitive → regel (navn + «s»)

// Data fra game/data/*.json, sendt inn fra Godot
struct PeopleData {
    std::vector<MaleName> male;
    std::vector<std::string> female;
    int trait_count = 0;                  // egenskaper indekseres 0..trait_count-1
    std::vector<int> gene_allele_counts;  // antall alleler per gen
};

struct Genome { std::vector<std::array<uint8_t, 2>> genes; };  // to alleler per gen, én fra hver forelder

struct Person {
    int id = -1;
    std::string first_name, patronym;
    Sex sex = Sex::Male;
    int64_t birth_tick = 0;               // alder = (tick - birth_tick) / kTicksPerYear
    std::vector<int> traits;
    int household = -1, mother = -1, father = -1, partner = -1;
    std::vector<int> children;
    Genome genome;
    bool dead = false;                    // M5: døde blir liggende i datamodellen (slektstre i M6)
    int64_t death_tick = -1;
    DeathCause death_cause = DeathCause::None;
};

struct Household { int id = -1; std::vector<int> members; int home_x = 0, home_y = 0; };

struct Founders { std::vector<Person> people; std::vector<Household> households; };

// Farens navn + «sson»/«sdotter» (Olav → Olavsson). Navn på -s får bare «son»/«dotter».
std::string patronym(const MaleName& father, Sex child);

// Grunnleggerne av en bosetting: count personer i 10–14 husholdninger
Founders generate_founders(const PeopleData& data, int count, int64_t now_tick, Pcg32& rng);

}  // namespace sots
