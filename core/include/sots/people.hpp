// Song Of The Soil - nybyggere (M3): personer, husholdninger, genom og navn.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "sots/rng.hpp"

namespace sots {

inline constexpr int64_t kTicksPerYear = 24000;  // et år ≈ 20 min ved 1× (20 tick/s)
// M6: livsløpet er komprimert – ett spillår er fire leveår, så en generasjon tar ≈ 2 timer ved 1×
inline constexpr int64_t kTicksPerLifeYear = 6000;

enum class Sex : uint8_t { Male = 0, Female = 1 };
enum class DeathCause : uint8_t { None = 0, Hunger = 1, Cold = 2, Both = 3, OldAge = 4,
                                  MovedAway = 5 /* M16: flyttet fra bygda */, Avalanche = 6 /* M17 */,
                                  Landslide = 7 /* M36: jordskred */, Rockfall = 8 /* M36: steinskred */,
                                  Fire = 9 /* M47: husbrann */,
                                  Sickness = 10 /* M51 */, Drowned = 11 /* M57: gikk gjennom isen */ };  // M5, M6

struct MaleName { std::string name; std::string genitive; };  // tom genitive → regel (navn + «s»)

// M58: et utseendeanlegg (game/data/looks.json) – to flyttallsalleler, uttrykt etter mode
enum class LookMode : uint8_t { Blend = 0, Extreme = 1, DominantHigh = 2, DominantLow = 3 };
struct LookLocus {
    std::string id;
    LookMode mode = LookMode::Blend;
    float mean = 0.5f, std = 0.2f, weight = 0.3f;   // snitt og spredning for hver allel hos grunnleggere og innflyttere
    bool male_only = false;                         // bæres av begge kjønn, vises bare hos menn
    std::vector<float> region_mean;                 // per Region, negativ = mean
};

// Data fra game/data/*.json, sendt inn fra Godot
struct PeopleData {
    std::vector<MaleName> male;
    std::vector<std::string> female;
    int trait_count = 0;                  // egenskaper indekseres 0..trait_count-1
    std::vector<std::string> trait_ids;   // M6: id per egenskap (traits.json), f.eks. «kortlivet»
    std::vector<int> gene_allele_counts;  // antall alleler per gen
    std::vector<int> gene_trait;          // M6: egenskap (indeks) som genet gir ved «aa», −1 = ingen
    // M32: dominans per gen (tom = recessivt for alle), allelfrekvenser (tom = like sannsynlige) og frekvenser per
    // region (indeks = sots::Region; tom = gene_freq). region settes av bosettingen (dalens region).
    std::vector<uint8_t> gene_dominance;
    std::vector<std::vector<float>> gene_freq;
    std::vector<std::vector<std::vector<float>>> gene_region_freq;
    int region = -1;
    // M50: antall gårdsnavn per slag (ved vann, i li, høyt, flatt, ellers), fra names.json «farms»
    std::array<int, 5> farm_counts{3, 3, 3, 3, 2};
    std::vector<LookLocus> looks;         // M58: tom = ingen utseendegener
    int hair_gene = -1, eye_gene = -1;    // M58: indeksene til «harfarge» og «oyefarge»
};

// M32: hvordan et gen uttrykkes
inline constexpr uint8_t kGeneRecessive = 0;   // egenskapen bare med to «svake» anlegg (begge > 0), som i M6
inline constexpr uint8_t kGeneDominant = 1;    // ett anlegg > 0 er nok
inline constexpr uint8_t kGeneRanked = 2;      // utseende: det laveste anlegget (sterkeste) vises; ingen egenskap

struct Genome {
    std::vector<std::array<uint8_t, 2>> genes;  // to alleler per gen, én fra hver forelder
    std::vector<std::array<float, 2>> looks;    // M58: utseendet, i rekkefølgen til PeopleData::looks
};

// M53: seks ferdigheter som øves
enum SkillKind : int { kSkillWood = 0, kSkillFarm = 1, kSkillBuild = 2, kSkillCraft = 3, kSkillCatch = 4, kSkillHusbandry = 5,
                       kSkillCount = 6 };

// M58 fase 2: varige merker etter hendelser (Person::marks, bitsett)
enum PersonMark : uint16_t { kMarkScar = 1 /* skred */, kMarkBurn = 2 /* brann */, kMarkPox = 4 /* farsott */, kMarkFrost = 8 /* frost */ };
inline constexpr uint16_t kMarkAll = 15;

// M75: et forhold til en annen i bygda. Alltid gjensidig (samme verdi hos begge); ≥ 40 venn, ≤ −40 uvenn
enum BondCause : uint8_t { kBondWork = 1, kBondNeighbour = 2, kBondFire = 3 /* slukket brannen */, kBondFuneral = 4,
                           kBondHeir = 5 /* arvestrid */, kBondSpread = 6 /* brannen smittet */, kBondCase = 7 /* M76: tinget */,
                           kBondQuarrel = 8 };
struct Bond { int32_t other = -1; int8_t value = 0; uint8_t cause = 0; };
inline constexpr int kBondMax = 6;

struct Person {
    int id = -1;
    std::string first_name, patronym;
    Sex sex = Sex::Male;
    int64_t birth_tick = 0;               // alder i leveår = (tick - birth_tick) / kTicksPerLifeYear
    std::vector<int> traits;
    int household = -1, mother = -1, father = -1, partner = -1;
    std::vector<int> children;
    Genome genome;
    bool dead = false;                    // M5: døde blir liggende i datamodellen (slektstre i M6);
                                          // M16: også utflyttede (death_cause MovedAway) – «ikke lenger i bygda»
    int64_t death_tick = -1;
    DeathCause death_cause = DeathCause::None;
    int64_t pregnant_until = -1;          // M6: tick for fødselen, −1 = ikke gravid
    int pregnancy_father = -1;
    int64_t childhood_hunger_ticks = 0;   // tick med sterk sult før 15 år (samlet)
    bool stunted = false;                 // sultet i oppveksten: sterk og frisk kommer ikke til uttrykk
    int school_days = 0;                  // M45: dager som barn nær en skolestue
    std::array<uint8_t, kSkillCount> skills{};     // M53: 0–100
    std::array<uint16_t, kSkillCount> skill_xp{};  // M53: øving mot neste nivå (10 + nivå)
    bool came_of_age = false;             // M53: har fått arv og grunnlag som voksen
    bool kaar = false;                    // M54: kårfolk – har gitt fra seg garden
    uint16_t marks = 0;                   // M58: PersonMark; forsvinner aldri
    // SPEK-M72 fase 1: slekt på tvers av bygder. Fylles når hen flytter; den som aldri har flyttet, har uid 0
    uint64_t uid = 0;                     // slekts-id fra den første bygda (0 = født eller grunnlagt her)
    std::array<uint64_t, 6> kin{};        // mor, far, mormor, morfar, farmor, farfar (slekts-id), 0 = ukjent
    int32_t came_from = -1;               // stedet hen sist flyttet fra
    int32_t moved_to = -1;                // stedet hen flyttet til (når death_cause = MovedAway)
    int32_t line_place = -1;              // stedet der hen er av grunnleggernes slekt (M59)
    uint64_t promised_to = 0;             // M72: lovet bort til denne slekts-id-en i en annen bygd (0 = ingen)
    std::vector<Bond> bonds;              // M75: høyst kBondMax. Den døde beholder sine (følget til graven)
};

struct Household {
    int id = -1;
    std::vector<int> members;
    int home_x = 0, home_y = 0;
    int unhappy_days = 0;   // M16: dager i strekk med trist snitthumør
    int64_t burned_until = -1;   // M47: huset brant – sorg over huset til dette ticket
    bool leaving = false;        // M72: misfornøyd og på vei til en nabobygd (mingle finner stedet)
};

// M75: nye id-er etter flytting; de som ikke er med (−1), glemmes
template <class F>
void remap_bonds(std::vector<Bond>& bonds, F&& id_of) {
    std::vector<Bond> keep;
    for (Bond b : bonds)
        if ((b.other = id_of(b.other)) >= 0) keep.push_back(b);
    bonds = std::move(keep);
}

struct Founders { std::vector<Person> people; std::vector<Household> households; };

// Farens navn + «sson»/«sdotter» (Olav → Olavsson). Navn på -s får bare «son»/«dotter».
std::string patronym(const MaleName& father, Sex child);

// M6: egenskapens indeks fra id, −1 hvis ukjent
int trait_index(const PeopleData& data, const std::string& id);
// Genet er uttrykt når begge alleler er recessive (indeks > 0, «aa»)
bool gene_expressed(const Genome& g, int gene);
// M32: med genets dominans (rangerte gener er aldri «uttrykt» som egenskap)
bool gene_expressed(const PeopleData& d, const Genome& g, int gene);
int gene_phenotype(const Genome& g, int gene);   // M32: rangert gen: anlegget som vises (det laveste)
int draw_allele(const PeopleData& d, int gene, Pcg32& rng);   // M32: etter (regionens) frekvens
// M32: hvert anlegg muterer med sannsynlighet rate til et tilfeldig anlegg (egen generator, så arven ellers er lik)
void mutate_genome(const PeopleData& d, Genome& g, double rate, Pcg32& rng);
// Egenskaper fra genomet (uttrykte gener) pluss hver egenskap uten gen med 20 % sjanse; sortert
std::vector<int> traits_from_genome(const PeopleData& data, const Genome& g, Pcg32& rng);
// Barnet får ett tilfeldig allel fra mor og ett fra far for hvert gen
Genome inherit_genome(const Genome& mother, const Genome& father, Pcg32& rng);
// M58: utseendegenene (looks.cpp), med egen generator
float look_value(const LookLocus& l, const std::array<float, 2>& alleles);
void draw_looks(const PeopleData& d, Genome& g, Pcg32& rng);
void inherit_looks(Genome& child, const Genome& mother, const Genome& father, double mutation, Pcg32& rng);

// M58: det portrettet får – uttrykte anlegg, avledede farger (hair_dark, hair_red, eye_dark, eye_green, freckles, grey) og
// tilstanden nå (gaunt, cold, sick i faste trinn, så bildet ikke tegnes på nytt for hver lille endring)
struct Look {
    std::vector<std::pair<std::string, float>> values;
    Sex sex = Sex::Male;
    double age = 0;      // leveår
    int region = -1;
    const char* mood = "neutral";        // neutral, glad, grim, weary, grief
    bool farmer = false;                 // bonde eller husmann (M40)
    bool winter = false;
    bool wool = false, leather = false;  // hva bygda har å kle seg i
    uint16_t marks = 0;                  // PersonMark
    float get(const std::string& id, float missing = 0.5f) const;
};
uint64_t look_key(const Look& l);

// M16: en innflyttet husholdning – et par (65 %) med 0–3 barn eller en enslig. id, mother, father, partner og
// children er indekser i den returnerte lista; household er −1.
std::vector<Person> generate_newcomers(const PeopleData& data, int64_t now_tick, Pcg32& rng);

// Grunnleggerne av en bosetting: count personer i 10–14 husholdninger
Founders generate_founders(const PeopleData& data, int count, int64_t now_tick, Pcg32& rng);

// For nær slekt til å gifte seg: forelder/barn, besteforelder/barnebarn, søsken (felles forelder) og
// onkel/tante–nevø/niese. Søskenbarn kan gifte seg (designdokumentet); innavlen følger da av genene (M32).
bool close_kin(const std::vector<Person>& people, int a, int b);

// SPEK-M72: slekts-id-ene til en person, forelderne (mor, far) og besteforelderne (mormor, morfar, farmor, farfar).
// Id-ene er like i alle bygder. 0 = ukjent, og teller aldri som slekt.
struct Lineage { uint64_t self = 0, parent[2] = {}, grand[4] = {}; };
bool close_kin(const Lineage& a, const Lineage& b);   // samme regler som over

}  // namespace sots
