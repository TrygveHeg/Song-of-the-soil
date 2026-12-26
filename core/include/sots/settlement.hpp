// Song Of The Soil - en bosetting (M3): klokke, nybyggere, bevegelse og veisøk.
// Eier all spilltilstand for bosettingen. Deterministisk: samme dal + data + seed + kommandoer
// gir samme forløp (innenfor samme bygg).
#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <array>
#include <vector>

#include "sots/buildings.hpp"
#include "sots/grid.hpp"
#include "sots/pathfinding.hpp"
#include "sots/people.hpp"
#include "sots/rng.hpp"
#include "sots/valley.hpp"

namespace sots {

inline constexpr int kTicksPerSecond = 20;  // ved 1×; 3× og 10× betyr flere tick per sekund
inline constexpr uint64_t kWeatherSeq = 0x5eed0f0a11ULL;  // M10: egen sekvens for værets generator
inline constexpr uint64_t kMigrateSeq = 0x5eedf1777eULL;  // M16: egen sekvens for flyttingens generator
inline constexpr uint64_t kHazardSeq = 0x5eedf100d5ULL;   // M17: egen sekvens for naturfarenes generator
inline constexpr uint64_t kYearSeq = 0x5eedfea77eULL;     // M18: egen sekvens for årets karakter
inline constexpr uint64_t kGeneSeq = 0x5eed9e9e5eULL;     // M32: egen sekvens for mutasjoner
inline constexpr uint64_t kFireSeq = 0x5eedf12e00ULL;     // M47: egen sekvens for husbrann
enum HeirRule : uint8_t { kHeirEldestChild = 0, kHeirEldestSon = 1 };   // M54
// M55: høytidene (bitsett holidays_on_) og slagene i hendelsene
enum HolidayBit : uint8_t { kHolidayYule = 1, kHolidayMidsummer = 2, kHolidayHayFeast = 4, kHolidayAll = 7 };
enum HolidayKind : int { kHolidayKindYule = 0, kHolidayKindMidsummer = 1, kHolidayKindHayFeast = 2 };
inline constexpr uint64_t kSickSeq = 0x5eed51c400ULL;     // M51: egen sekvens for sykdom
inline constexpr uint64_t kCaseSeq = 0x5eedca5e00ULL;     // M76: egen sekvens for sakene på tinget
inline constexpr uint64_t kBondSeq = 0x5eedb0bd00ULL;     // M75: egen sekvens for krangel og forsoning
inline constexpr uint64_t kPredatorSeq = 0x5eedb0a100ULL; // M52: egen sekvens for rovdyr
inline constexpr uint64_t kIceSeq = 0x5eed1ce000ULL;      // M57: egen sekvens for usikker is
inline constexpr uint64_t kOrderSeq = 0x5eed0de500ULL;   // v1.06: egen sekvens for oppdrag og gjester
inline constexpr uint64_t kKinSeq = 0x5eed71a500ULL;      // M72: egen sekvens for flytting og giftermål mellom bygdene
inline constexpr uint64_t kLookSeq = 0x5eed10c500ULL;     // M58: egen sekvens for utseendet
inline constexpr uint64_t kDisasterSeq = 0x5eedd15a57ULL; // M59: egen sekvens for katastrofen

enum class AgentState : uint8_t { Idle = 0, WaitingForPath = 1, Walking = 2, Working = 3, Dead = 4 };

// Jobb (M4). target: rute-indeks (tre, stokk, stå-rute) eller -1; building: bygget jobben gjelder
// (tomt, lager det hentes fra); dest_building: lager/tomt det leveres til.
// M5: Eat (building = lager), WarmUp (dest_building = huset), Sow/Harvest (target = rute, building = åker),
// HaulFromStack (building = åker, amount = korn reservert i stakken)
// FetchTimber (building = lager, dest_building = vedskjul), Chop (building = vedskjul),
// HaulFirewood (building = vedskjul/lager det hentes fra, dest_building = huset, amount = ved)
enum class JobKind : uint8_t { None, Deliver, PickupGround, Fell, HaulToSite, Build, Clear, HaulToStore, Eat, WarmUp,
                               Sow, Harvest, HaulFromStack, FetchTimber, Chop, HaulFirewood, Quarry,
                               FetchHay, Milk, HangHay, Repair, Fish /* M14 */, Explore /* M22 */,
                               Bury /* M23: building = gravplass, dest_building = lik */,
                               Mourn /* M23: building = gravplass, dest_building = lik */,
                               FetchManure /* M25: building = fjøs, dest_building = åker eller slåtteng */,
                               FetchToMill /* M26: building = lager, dest_building = kvernhus/sagbruk; good = varen */,
                               Grind /* M26: building = kvernhus */,
                               Restock /* spilletest: building = lager, dest_building = kornlåve/stabbur; good = varen */,
                               Install /* M42: building = lager, dest_building = hus; good = glass eller ovn */,
                               FightFire /* M47: dest_building = brannen; stage 0 til vannet, 1 med spann, 2 granbar */,
                               HangFish /* M48: building = kilden, dest_building = hjellen */,
                               TakeDownFish /* M48: dest_building = hjellen */,
                               DropLogs /* M56: building = hogsten, dest_building = elveruta */,
                               BuildRoad /* M61: target = ruta */,
                               Market /* M62: building = handelsbua, amount = plass til varer, dest_building = solgt;
                                         stage 0 til bua, 1 til dalkanten, 2 borte, 3 hjem */,
                               CargoIn /* M73: building = bua/kaia (-1 = lasset ved target), dest_building = lager; team = CargoWay */,
                               CargoOut /* M73: building = lager, dest_building = bua/kaia; stage 0 hent, 1 bær */,
                               RoadOut /* M73: landeveien ut av dalen; stage 0 til dalkanten, 1 borte, 2 hjem */,
                               Depart /* M72: flytter til en nabobygd; stage 0 til dalkanten, 1 venter på de andre */,
                               Aid /* M72: hjelp til en nabobygd: building = lageret, dest_building = stedet; stage 0 til lageret,
                                      1 til dalkanten, 2 borte, 3 hjem */ };
inline constexpr int kJobKindCount = static_cast<int>(JobKind::Aid) + 1;
enum CargoWay : uint8_t { kCargoLanded = 1 /* fra cargo_in */, kCargoBack = 2 /* skal ikke selges likevel: fra cargo_out */ };
// M61: hva bæreren har med seg, og hva ruta er
enum Vehicle : uint8_t { kVehicleNone = 0, kVehiclePack = 1 /* hest med kløvsal */, kVehicleCart = 2 /* hest og vogn */,
                         kVehicleSled = 3 /* M73: hest og slede */, kVehicleLead = 4 /* M73: hest som trekker ei ny vogn */ };
// M73: det som mangler for at en stor ting skal komme fram
enum HeavyMissing : int { kMissHorse = 1, kMissVehicle = 2 /* vogn (eller kløvsal) */, kMissValleyRoad = 4 /* bua til dalkanten */,
                          kMissTownRoad = 8 /* dalkanten til stedet */, kMissStoreRoad = 16 /* bua eller kaia til et lager */,
                          kMissQuay = 32, kMissRoom = 64 /* lager med plass */, kMissDeepSnow = 128 };
// v1.14.2: hvorfor en rute ikke kan bygges på
enum TileProblem : int { kTileFree = 0, kTileOutside, kTileBuilt, kTileRoad, kTileWater, kTileGlacier, kTileBoulder, kTileSteep, kTileCutOff };
enum Track : uint8_t { kTrackNone = 0, kTrackTrodden = 1 /* tråkk */, kTrackPath = 2 /* sti */, kTrackRoad = 3 /* vei */ };
int skill_of_job(JobKind k);   // M53: ferdigheten arbeidet øver (-1 = ingen)

// Livshistorie (spilletest, Trygves ønske): tellere og hendelser per person. Bare for visning – påvirker ikke
// simuleringen og hashes ikke, men lagres.
enum class LifeKind : uint8_t { Arrived = 0 /* grunnlegger */, Born = 1 /* a = mor */, Married = 2 /* a = partner */,
                                Child = 3 /* a = barnet */, Workplace = 4 /* a = bygg */, LostKin = 5 /* a = den døde */,
                                Died = 6 /* a = DeathCause */, Funeral = 7 /* a = følget */, Emigrated = 8,
                                Immigrated = 9, Widowed = 10 /* a = partneren */,
                                Skilled = 11 /* M53: a = ferdighet × 100 + nivå (50 eller 80) */,
                                TookFarm = 12 /* M54: a = huset */, Retired = 13 /* M54: a = kårstua (−1 = innerst) */,
                                Marked = 14 /* M58: a = PersonMark */,
                                MovedFrom = 15 /* M72: kom hit, a = stedet */, MovedTo = 16 /* M72: dro herfra, a = stedet */,
                                Friend = 17 /* M75: a = vennen */, Foe = 18 /* M75: a = uvennen */ };
// a i livshendelsen er en person (regnes om når folk flytter)
constexpr bool life_about_person(LifeKind k) {
    return k == LifeKind::Born || k == LifeKind::Married || k == LifeKind::Child || k == LifeKind::LostKin || k == LifeKind::Widowed ||
           k == LifeKind::Friend || k == LifeKind::Foe;
}
struct LifeEvent { int64_t tick = 0; LifeKind kind = LifeKind::Arrived; int32_t a = -1; };
struct PersonLog {
    std::array<int32_t, kJobKindCount> done{};   // fullførte arbeidsøkter per JobKind (finish_work)
    std::array<int32_t, kGoodCount> carried{};   // varer tatt opp for å bæres
    int32_t build_ticks = 0;                     // tick med byggearbeid
    float walked = 0;                            // ruter gått
    std::vector<LifeEvent> events;
};

struct Job {
    JobKind kind = JobKind::None;
    int target = -1, building = -1, dest_building = -1;
    int ticks_left = 0;
    int stage = 0;   // 0 = på vei for å hente, 1 = på vei for å levere / arbeide
    int amount = 0;  // Deliver: vektenheter reservert i lageret; HaulToSite: stk.
    Good good = Good::Timber;  // M8: HaulToSite: tømmer eller stein
    uint8_t vehicle = kVehicleNone, team = 1;   // M61: redskapen; M62 (Market): vogner + 16 × kløvhester
};

// Bevegelsestilstand for én nybygger (indeks = person-id).
// Posisjon i ruter som flyttall: rute (i, j) dekker [i, i+1) × [j, j+1), sentrum i + 0.5.
struct Agent {
    float x = 0, y = 0;
    AgentState state = AgentState::Idle;
    int tx = -1, ty = -1;     // mål
    std::vector<int> path;    // rute-indekser
    size_t path_i = 0;        // neste punkt på stien
    int wait = 0;             // tick til neste målvalg når ledig
    int need_cooldown = 0;    // tick til hun prøver Spis/Varm deg igjen etter et mislykket søk
    int carry = 0;            // antall båret (høyst carry for varen)
    Good carry_good = Good::Timber;
    Job job;
    float detour = 1.f;       // v1.05: hvor mange ganger luftlinja den siste lange veien var (1 når hun er hjemme igjen)
};

struct Calendar { int day; int year; };

// M63: bygdestyreren og handelen mellom bygder (settlement_steward.cpp)
enum StewardMode : uint8_t { kStewardOff = 0, kStewardPlayer = 1 /* spillerens bygd: alt unntatt handelen */, kStewardVillage = 2 };
enum StewardProfile : uint8_t { kProfileFarming = 0, kProfileFishing = 1, kProfileForestry = 2, kProfileLivestock = 3 };
const char* steward_profile_name(int p);
std::vector<std::pair<int, int>> village_origins(const Valley& v);   // steder å grunnlegge en bygd, best først
// v1.06: et tettsted ber om en vare (settlement_orders.cpp)
struct Trip {   // M73: handelsturen til et tettsted; varene hører til reisen, ikke bygda
    int32_t id = -1, town = -1;   // den reisende og stedet
    Goods load{};
    int32_t sold = 0, bought = 0;
    int32_t carts = 0, packs = 0, sleds = 0, leads = 0;   // hestene med på turen
};
struct Dropped {   // M73: et lass som står igjen ute i dalen
    int32_t tile = -1;
    Goods load{}, reserved{};     // reserved er avledet
};
struct Drove {     // M73: dyrene driftekaren har med (settlement_drover.cpp)
    std::vector<int> barns, path;   // ett fjøs per dyr; veien fra dalkanten (tom = ingen vei funnet)
    float progress = 0;             // ruter gått
};
struct ShipPlan {  // M73: det som skal med skipet til en annen av bygdene
    int32_t place = -1;             // stedet på kontinentet (Settlement::place)
    Goods goods{};
};
struct RoadOut {   // M73: veien ut av dalen (settlement_roadout.cpp)
    int32_t town = -1, crew = 0;      // crew 0 = stanset
    std::vector<RoadCell> cells;      // rutene som gjenstår, sett fra dalen
    float done = 0, meal = 0;         // dagsverk på den første ruta; påbegynt måltid
    bool paid = false;                // tømmeret til brua på den første ruta er tatt
    int32_t built = 0;                // ferdige ruter
};
enum RoadOutWait : int { kRoadOutStopped = 1, kRoadOutWinter = 2, kRoadOutFood = 4, kRoadOutTimber = 8 };
struct TownOrder {
    int32_t id = 0, town = -1;
    bool sea = false, accepted = false;
    Good good = Good::Grain;
    int32_t amount = 0, done = 0;
    int32_t days = 0, due = 0;     // frist etter at det er godtatt; due = dagnummer (før det: så lenge tilbudet står)
    float pay = 0;                 // mynter per vare
};
enum SettlementRank : uint8_t { kRankNew = 0, kRankHamlet = 1, kRankVillage = 2, kRankParish = 3, kRankMarket = 4 };
const char* rank_name(int rank);
struct RankNeed { const char* what; int have, need; };
struct VillageMarket {   // hva en annen bygd selger (stock) og vil ha (demand); wants/makes som for Town
    bool alive = false;
    uint32_t wants = 0, makes = 0;
    std::array<int32_t, kGoodCount> stock{}, demand{};
};
struct VillageDeal { int town = -1; Good good = Good::Timber; int n = 0; };   // n > 0 solgt til bygda, < 0 kjøpt der

// M7: bygdeoversikt. *_days = -1 når forbruket er 0.
struct Overview {
    int adults = 0, children = 0, elders = 0, houses = 0, beds = 0, beds_used = 0, homeless = 0;
    int grain = 0, firewood = 0;
    float grain_per_day = 0, firewood_per_day = 0;
    float food_days = -1, firewood_days = -1;
    int births_year = 0, deaths_year = 0;
    int stone = 0, spoiled_year = 0;     // M8: stein i bygda, korn tapt til svinn i år
    // M9: kyr (i fjøs og løse), høy og ost i bygda, høy per vinterdag og hvor mange vinterdager høyet rekker
    int cows = 0, loose_cows = 0, hay = 0, cheese = 0, calves_year = 0, cows_died_year = 0;
    int fish = 0;   // M14
    int flour = 0;  // M26
    int planks = 0; // M27
    int ore = 0, iron = 0;   // M28
    int meat = 0;            // M29
    int flax = 0, clothes = 0;   // M30
    int sheep = 0, wool = 0;     // M31
    int goats = 0, pigs = 0, horses = 0, hides = 0;   // M35
    float horse_bonus = 0;       // M35: så mye raskere såing og skurd går
    bool clothes_on = false;     // M30: klær på lager
    float clothes_per_day = 0;   // M30: slitasjen på en kald dag
    bool tools = false;      // M28: jernverktøy (jern på lager)
    float iron_per_day = 0;  // M28: slitasjen
    float hay_per_day = 0, hay_days = -1;
    int hay_drying = 0;                  // M10: slått gras som ikke er tørt ennå (på bakken, på hesjer, båret)
    int worn = 0;                        // M11: ferdige bygg med tilstand under 0,5
    int cows_seter = 0;                  // M12: kyr på setre
    float mood_avg = 0;                  // M15: snitt for levende
    int grieving = 0;                    // M15: levende med sorg over 0,05
    int moved_in_year = 0, moved_out_year = 0;   // M16: personer i år
    int unhappy_households = 0;          // M16: husholdninger med unhappy_days > 0
    int flood_exposed = 0, avalanche_exposed = 0;   // M17: ferdige bygg med fare over 0,1
    int surge_exposed = 0, slide_exposed = 0, rock_exposed = 0;   // M36
    int year_kind = 1;                   // M18: YearKind
    float explored_share = 0;            // M22: kjent andel av dalens celler
    int missing = 0;   // v1.05: savnet
    int unburied = 0, rotting = 0, buried = 0;   // M23: lik som ligger ute, av dem som råtner, og gravlagte
};

// v0.96: ett punkt i bygdas historie (statistikkvinduet), hver 10. dag og siste dag i året. Bare visning.
// v0.97: alle tallene ligger i v, indeksert med HistStat. Nye tall legges ALLTID sist (før Count), og navnet
// legges til i kHistStatNames (settlement_book.cpp): lagringen skriver antallet, så eldre lagringer får 0 for nye tall.
enum class HistStat : uint8_t {
    People, Adults, Children, Elders, Men, Women, Homeless, Households, Houses, Beds, Mood, Sick, Grieving, Unhappy,
    Births, Deaths, MovedIn, MovedOut,                                  // fra grunnleggelsen
    DiedHunger, DiedCold, DiedOldAge, DiedSickness, DiedAccident,       // fra grunnleggelsen (ulykke: skred, brann, is)
    Food, FoodDays, Grain, Potatoes, Flour, Cheese, Fish, Meat, Stockfish, FoodPerDay,
    Firewood, FirewoodDays, FirewoodPerDay, Timber, Stone, Planks, Ore, Iron, Charcoal, Tar, Flax, Clothes, Wool, Hides,
    Cows, Sheep, Goats, Pigs, Horses, Animals, Hay, HayDays,
    Buildings, Worn, Explored, Money, Temperature, Snow, Workers, BirthsYear, DeathsYear, MovedInYear, MovedOutYear,
    // v0.99: laget i bygda fra grunnleggelsen (produsert minus kjøpt og kom med skip) og handelen – tall som bare vokser,
    // så året er forskjellen mellom to årsslutter. Eldre lagringer har NaN for dem (ukjent).
    MadeGrain, MadePotatoes, MadeFlax, MadeHay, MadeCheese, MadeFish, MadeMeat, MadeTimber, MadeFirewood, MadeStone,
    MadePlanks, MadeIron, MadeClothes, MadeWool, Sold, Bought, Income, Spent,
    Count
};
inline constexpr int kHistFirstCumulative = static_cast<int>(HistStat::MadeGrain);   // v0.99: NaN i eldre lagringer
inline constexpr int kHistStats = static_cast<int>(HistStat::Count);
const char* hist_stat_name(int i);   // nøkkelen i extension (engelsk, f.eks. "food_days")
struct HistoryPoint {
    int32_t day = 0;
    std::array<float, kHistStats> v{};
    float& operator[](HistStat s) { return v[static_cast<size_t>(s)]; }
    float operator[](HistStat s) const { return v[static_cast<size_t>(s)]; }
};

// M24: slag av fellesarbeid med prioritet satt av spilleren (0 av, 1 lav, 2 vanlig, 3 høy). Rekkefølgen er fast.
enum class WorkKind : uint8_t { Bury, Firewood, Field, Hay, Supply, Build, Repair, Clear, Haul, Count };
inline constexpr int kWorkKinds = static_cast<int>(WorkKind::Count);
inline constexpr int kPriorityOff = 0, kPriorityLow = 1, kPriorityNormal = 2, kPriorityHigh = 3;
const char* work_kind_name(WorkKind w);

// M23: et lik. Ligger der personen døde til noen bærer det til gravplassen; råtner og blir til jord om det blir
// liggende. rot = dager som har gått (en firedel om vinteren). grave = gravplassen bæreren har reservert grav på.
enum class CorpseState : uint8_t { Lying = 0, Carried = 1, Buried = 2, Dust = 3,
                                    Missing = 4 /* v1.05: døde langt fra gården, ingen vet hvor */ };
struct Corpse {
    int person = -1;
    float x = 0, y = 0;
    CorpseState state = CorpseState::Lying;
    float rot = 0;
    int carrier = -1, grave = -1;
    bool rot_warned = false;
    int64_t unreachable_until = -1;
};

// Behov per person (M5), alle i [0, 1]. M15: humør (hundredeler), sorg og hvem sorgen sist gjaldt
// M51: sykdom per person (0 frisk, 1 forkjølelse, 2 lungebetennelse, 3 blodgang, 4 farsott)
enum SickKind : uint8_t { kSickNone = 0, kSickCold = 1, kSickPneumonia = 2, kSickDysentery = 3, kSickEpidemic = 4,
                          kSickKinds = 5 };
struct Sickness {
    uint8_t kind = kSickNone;
    float progress = 0, length = 0, severity = 0;   // dager gått (urtebua gir raskere), forløpets lengde, alvor 0..1
    int immune_until[kSickKinds] = {0, 0, 0, 0, 0}; // dagnummer: ingen ny smitte av samme slag før da
};

struct Needs {
    float hunger = 0, warmth = 1, health = 1;
    float mood = 0.6f, grief = 0;
    int grief_for = -1;
    int mourn_for = -1;          // M23: liket (indeks) hun er invitert til å følge til graven
    int packed = 0;              // v0.93: niste – måltider hun har med seg (Needs hashes som rå bytes: ingen hull)
    int64_t mourn_until = 0;     // M23: invitasjonen gjelder til dette ticket
};

// M15: et bidrag til humørmålet (verdi i hundredeler)
enum class MoodReason : uint8_t { House = 0, NoHouse = 1, Hungry = 2, Cold = 3, Variety = 4, Grief = 5,
                                  Corpses = 6 /* M23: lik som råtner i bygda */,
                                  Church = 7 /* M40: kirke i nærheten (negativ: lang kirkevei under kirkeplikt) */,
                                  Policy = 8 /* M40: bygdeloven */,
                                  Windows = 9 /* M42: glass i vinduene */, Smoke = 10 /* M42: åpen grue uten ovn */,
                                  FineHouse = 11 /* M42: våningshus */,
                                  Gallery = 12 /* M45: svalgang */, Privy = 13 /* M45: utedo */,
                                  Decor = 14 /* M45: pyntede bygg i nærheten */,
                                  Fire = 15 /* M47: huset brant */,
                                  Sickness = 16 /* M51: noen i husstanden er syke */,
                                  Kaar = 17 /* M54: kårfolk med eller uten kårstue */,
                                  Holiday = 18 /* M55: høytid (minus etter fattig jul) */,
                                  News = 19 /* M62: post og nytt fra tettstedet */,
                                  Friends = 20 /* M75: minst én venn */, Feud = 21 /* M75: uvenn på arbeidet eller i nabolaget */,
                                  Case = 22 /* M76: en avgjørelse på tinget */ };
// M76: sakene på tinget (tekstene i cases.json, nøklene i case_id) og de to valgene
enum CaseKind : uint8_t { kCaseNone = 0, kCaseInheritance = 1, kCaseGrazing = 2, kCaseEpidemic = 3, kCaseForest = 4, kCaseRoad = 5,
                          kCasePoor = 6, kCaseSchool = 7, kCaseGrainLoan = 8 };
inline constexpr int kCaseKinds = 9, kCaseA = 1, kCaseB = 2;
const char* case_id(int kind);
// M40: bygdeloven og husstandens klasse (avledet av boligen)
enum class Policy : uint8_t { None = 0, Dugnad = 1, PoorRelief = 2, ChurchDuty = 3 };
enum class HouseholdClass : uint8_t { Farmer = 0 /* bonde: eget hus */, Cottar = 1 /* husmann: innerst eller uten hus */ };
const char* policy_name(Policy p);
uint64_t valley_fingerprint(const Valley& v);   // grunn og trær i dalen (lagres med bygda)
struct MoodPart {
    MoodReason reason;
    int value;
};

// Hendelser for varsellinja (M5). Death: a = person, b = DeathCause; FrostLoss: a = bygg, b = ruter;
// NoFirewood: a = bygg; NewSeason: a = Season
enum class EventKind : uint8_t { Death = 0, FrostLoss = 1, NoFirewood = 2, NewSeason = 3,
                                 Birth = 4 /* a = mor, b = barn */, Marriage = 5 /* a = kvinne, b = mann */,
                                 Calves = 6 /* a = fjøs, b = antall */, CowDied = 7 /* a = fjøs (-1 = løs ku) */,
                                 HayRotted = 8 /* a = bygg, b = antall */,
                                 HayLost = 9 /* a = bygg (-1 = båret), b = antall */,
                                 BuildingDecaying = 10 /* a = bygg */, BuildingCollapsed = 11 /* a = bygg */,
                                 CowsToSeter = 12 /* a = seter, b = antall */, CowsHome = 13 /* a = seter, b = antall */,
                                 Emigrated = 14 /* a = eldste, b = antall */, Immigrated = 15 /* a = eldste, b = antall */,
                                 SpringFlood = 16 /* a = bygg skadet, b = åkerruter tapt */, RainFlood = 17 /* som 16 */,
                                 Avalanche = 18 /* a = bygg tatt, b = omkomne */,
                                 YearOmen = 19 /* a = YearKind (bare godt år og uår) */,
                                 CowBought = 20 /* M21: a = fjøs, b = pris */,
                                 Discovery = 21 /* M22: a = forekomstens indeks i Valley::deposits */,
                                 Funeral = 22 /* M23: a = den døde, b = følget */,
                                 CorpseRotting = 23 /* M23: a = den døde */,
                                 CorpseDust = 24 /* M23: a = den døde */,
                                 GraveyardMade = 25 /* M23: a = gravplassen */,
                                 ToolsOn = 26 /* M28: bygda har jernverktøy */, ToolsOff = 27 /* M28: jernet er brukt opp */,
                                 ClothesOn = 28 /* M30: bygda har klær */, ClothesOff = 29 /* M30: klærne er slitt ut */,
                                 Sheared = 30 /* M31: sauene er klippet, b = ull */,
                                 DepositHint = 31 /* M33: spor av en skjult forekomst, a = indeks */,
                                 ProspectEmpty = 32 /* M33: skjerpet fant ingenting, a = bygg */,
                                 BankFound = 33 /* M34: båtene fant fiskebanken, a = kvalitet i % */,
                                 SkreiArrived = 34 /* M34: skreien er kommet, a = bygg */,
                                 Slaughtered = 35 /* M35: høstslakt, a = dyr, b = kjøtt */,
                                 StormSurge = 36 /* M36: stormflo, som 16 */, Landslide = 37 /* M36: som 18 */,
                                 Rockfall = 38 /* M36: som 18 */,
                                 NeighbourExplored = 39 /* M37: utforskeren er tilbake fra nabodalen, a = retning */,
                                 SettlersLeft = 40 /* M38: nybyggere dro for å grunnlegge en datterbygd, a = antall */,
                                 ShipArrived = 41 /* M38: skipet kom med varer, a = vare, b = antall */,
                                 ShipSent = 42 /* M38: skipet tok varer til en annen bygd, a = vare, b = antall */,
                                 MerchantCame = 43 /* M39: kjøpmannen fra nabolandet, a = solgt, b = kjøpt (antall) */,
                                 PolicySet = 44 /* M40: ny bygdelov, a = Policy */,
                                 TingHeld = 45 /* M40: tinget beholdt loven, a = Policy, b = oppslutning i % */,
                                 PolicyRepealed = 46 /* M40: tinget opphevet loven, a = Policy, b = oppslutning i % */,
                                 HorsesCame = 47 /* M42: kjøpmannen hadde med bestilte hester, a = antall, b = pris i alt */,
                                 Extended = 48 /* v0.69: påbygget er ferdig, a = bygget, b = påbygget */,
                                 GoalReached = 49 /* M46: a = målets indeks */,
                                 FireStarted = 50 /* M47: a = bygg */, FireOut = 51 /* M47: a = bygg */,
                                 BurnedDown = 52 /* M47: a = bygg, b = døde */,
                                 FishRotted = 53 /* M48: a = hjell, b = fisk */,
                                 KilnRuined = 54 /* M49: a = kolmile */,
                                 Founded = 55 /* M50, bare i krøniken: a = personer, b = husstander */,
                                 BuildingDone = 56 /* M50, bare i krøniken: a = bygg, b = type (første av typen, alle hus) */,
                                 EpidemicStarted = 57 /* M51: a = dager */, EpidemicEnded = 58 /* M51: a = døde av farsotten */,
                                 PredatorAttack = 59 /* M52: a = dyreslag × 2 + (1 bjørn), b = antall */,
                                 PredatorKilled = 60 /* M52: a = 0 ulv, 1 bjørn */,
                                 FarmTaken = 61 /* M54: a = huset, b = arvingen */,
                                 Refitted = 62 /* v0.86: a = bygg, b = valgene som kom til */,
                                 HolidayStarted = 63 /* M55: a = 0 jul, 1 sankthans, 2 slåttegilde */,
                                 PoorHoliday = 64 /* M55: a = 0 (fattig jul) */,
                                 FloatingDone = 65 /* M56: a = kom fram, b = tapt */,
                                 IceSafe = 66 /* M57: isen bærer */, IceBreaking = 67 /* M57: isgang om få dager */,
                                 Disaster = 68 /* M59: katastrofen kom, a = DisasterKind */,
                                 RoadDone = 69 /* M61: a = ruter bygd */,
                                 MarketTrip = 70 /* M62: hjemme fra tettstedet, a = solgt, b = kjøpt */,
                                 RemainsFound = 71 /* v1.05: a = den savnede, b = finneren */,
                                 OrderOffered = 72 /* v1.06: a = tettsted, b = vare */, OrderDone = 73 /* b = mynter */,
                                 OrderFailed = 74 /* b = vare */, RankReached = 75 /* a = SettlementRank */,
                                 FairHeld = 76 /* a = solgt, b = mynter */,
                                 CargoLanded = 77 /* M73: a = bygg, b = antall varer */,
                                 HeavyWaiting = 78 /* M73: a = vare, b = HeavyMissing-biter */,
                                 RoadOutDone = 79 /* M73: a = tettsted, b = km */,
                                 AnimalsCame = 80 /* M73: a = Animal, b = antall; under 0 = driftekaren tok dem med igjen */,
                                 MarriedIn = 81 /* M72: a = den som kom, b = sted */, MarriedOut = 82 /* a = den som dro, b = sted */,
                                 NeighboursCame = 83 /* a = eldste, b = sted */, LeftForNeighbour = 84 /* a = eldste, b = sted */,
                                 HelpAsked = 85 /* a = sted, b = vare */, HelpGiven = 86 /* a = sted, b = antall */,
                                 HelpCame = 87 /* a = sted, b = antall */, RefugeesAsk = 88 /* a = sted, b = antall personer */,
                                 HelpRefused = 89 /* de vi ba, kan eller vil ikke hjelpe: a = sted */,
                                 SoilTired = 90 /* M74: a = åkeren, b = jorda i prosent */,
                                 Quarrel = 91 /* M75: a og b er blitt uvenner eller har kranglet */, Reconciled = 92 /* M75: a, b */,
                                 CaseRaised = 93 /* M76: a = CaseKind, b = det den gjelder */, CaseDecided = 94 /* M76: a = CaseKind, b = valg */,
                                 HandedOver = 95 /* M77: a = det andre stedet, b = 0 slekta dro dit, 1 slekta kom derfra */ };

// M39: handel per vare
inline constexpr int kTradeOff = 0, kTradeSell = 1, kTradeBuy = 2;

// M37: nabodalenes retninger (0 nord, 1 nordøst, 2 øst … 7 nordvest; y peker sørover)
inline constexpr int kNeighbourDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
inline constexpr int kNeighbourDy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
struct Event { int64_t tick; EventKind kind; int a, b; };

// Årstider (M5): vår dag 0–59, sommer 60–149, høst 150–209, vinter 210–364. Dag 0 = første vårdag.
enum class Season : uint8_t { Spring = 0, Summer = 1, Autumn = 2, Winter = 3 };
// M10: dagens vær; vått er regn utenom vinteren og snø om vinteren
enum class Weather : uint8_t { Dry = 0, Rain = 1, Snow = 2 };
// M18: årets karakter
enum class YearKind : uint8_t { Good = 0, Normal = 1, Bad = 2 };

// M46: frivillige mål (goals.json). Ingen virkning i simuleringen; bare sjekk og hendelse 49.
enum class GoalKind : uint8_t { Winters = 0, Alive, Built, Generation, TradeRelation, Daughters, WinterStock, FineHouse,
                                Survived /* M59: bygda lever target dager etter katastrofen */, Count };

// M59: slutten spilleren valgte, og hvordan det gikk
enum class EndMode : uint8_t { Endless = 0, Goals = 1, Line = 2, Years = 3 };
enum class EndState : uint8_t { None = 0, Extinct = 1, Abandoned = 2, GoalsDone = 3, LineEnded = 4, YearsDone = 5 };
// M59: katastrofen i scenariet «Dark Times Ahead» (skjult til den kommer)
enum class DisasterKind : uint8_t { Plague = 0, Flood = 1, Slide = 2, Famine = 3, Fire = 4 };
inline constexpr int kDisasterKinds = 5;
// M59: ettermælet
struct Legacy {
    int years = 0, peak = 0, born = 0, died = 0, moved_away = 0, generations = 0, farms = 0;
    int goals_done = 0, goals_total = 0, line_alive = 0, alive = 0;
    int disaster = -1;          // DisasterKind som kom, -1 = ingen (ennå)
    int disaster_deaths = 0;    // døde det første året etter
    bool disaster_survived = false;   // bygda levde et år etter
    int score = 0;
};
struct Goal {
    std::string id;
    GoalKind kind = GoalKind::Winters;
    int target = 0;
    int type = -1;          // Built: byggtypen
    int64_t done = -1;      // tick målet ble nådd, -1 = ikke nådd
};
GoalKind goal_kind_from(const std::string& s);   // "winters" … ; Count = ukjent

struct SettlementParams {
    int settler_count = 50;
    int forced_first_year = -1;     // M46: scenario: YearKind for det første året (-1 = vanlig)
    int goal_winter_day = 210;      // M46: dagen målet «godt forberedt» sjekkes (vinterens første dag)
    int path_budget = 6000;         // utvidede ruter per tick, alle søk til sammen (≈ 1 ms)
    int max_expansions = 400000;    // tak for ett søk
    float speed = 0.2f;             // ruter per tick på kostnad 1 (4 ruter per spillsekund)
    int wander_min = 5, wander_max = 40, idle_min = 20, idle_max = 200, target_tries = 10;
    int min_region = 10000, origin_search = 50;
    CostParams cost;
    // M4: bygg og arbeid
    Goods start_goods = {30, 40, 900, 0, 0, 0};   // i startlageret: tømmer, ved, korn, stein, høy, ost
    // M8: korn som forsvinner per dag i lager og åkerstakk (× lagerets spoil_factor), og minste snitt av
    // dalens stein-lag over et steinbrudds fotavtrykk
    float grain_spoil_per_day = 0.0005f;
    // M9: kyr – løse kyr ved start, høy per ku per vinterdag, ost per mett ku per dag, sultedager før en ku dør
    int start_cows = 4;
    float hay_per_cow_day = 0.5f, cheese_per_cow_day = 0.12f;   // balanse: 6 kyr ≈ en tredjedel av maten til 50 folk
    int cow_starve_days = 15;
    int cow_price = 60;                     // M21: korn for en ku
    int explore_cell = 10;                  // M22: kjent-kartets celle (dalruter)
    float explore_known_radius = 50;        // M22: kjent ved start (ruter fra opphavet til cellens sentrum)
    int explore_ticks = 150;                // M22: undersøkelse på stedet
    int explore_reach = 2;                  // M22: celler som blir kjent rundt målet (2 → 5×5)
    int expedition_days = 30;               // M37: langtur til en nabodal
    int daughter_min_mother = 16;           // M38: innbyggere som trengs for å grunnlegge en datterbygd
    int daughter_settlers = 6;              // M38: minst så mange flytter (hele husstander)
    int daughter_adults = 4;                // v1.14.1: og helst så mange arbeidsføre
    int daughter_keep = 10;                 // M38: minst så mange blir igjen
    Goods daughter_goods = {30, 40, 300};   // M38: tømmer, ved og korn nybyggerne tar med (det som finnes)
    int ship_capacity = 60;                 // M38: varer per skipstur (hver vei)
    int ship_min = 5;                       // M38: mindre enn dette av en vare sendes ikke
    int ship_every_days = 10;               // M38: skipet går mellom bygdene så ofte
    int trade_every_days = 20;              // M39: kjøpmannen kommer så ofte …
    int trade_season_start = 90, trade_season_end = 300;   // … mellom disse dagene
    int trade_capacity = 120;               // M39: varer per besøk hver vei
    int quay_every_days = 10;               // M70: med kai kommer skipet så ofte …
    int quay_capacity = 300;                // … og tar så mange varer hver vei
    float quay_sea_share = 0.6f;            // så mye av kaia må stå i havet
    int quay_ship_side = 7, quay_ship_out = 3;   // åpent hav utenfor enden: til hver side og utover (skipet er 12 langt)
    int trade_sea_reach = 2;                // M39: handelsbua må ha hav så nær
    float trade_sell_base = 0.4f, trade_sell_gain = 0.003f;   // M39: kjøpmannen betaler verdi × (0,4 + 0,003 × forhold)
    float trade_buy_base = 1.6f, trade_buy_gain = 0.005f;     // M39: og tar verdi × (1,6 − 0,005 × forhold)
    float trade_relation_start = 0.f;       // M39: forholdet til nabolandet (0–100)
    float trade_relation_gain = 0.05f;      // M39: per verdienhet handlet
    int church_reach = 60;                  // M40: kirken gir humør så langt fra huset
    int mood_church = 8, mood_church_duty = 12, mood_far_church = -4;   // M40: kirke, kirkeplikt, lang kirkevei
    int mood_dugnad = -4;                   // M40: dugnad – alle
    int mood_relief_cottar = 8, mood_relief_farmer = -3;   // M40: fattigkasse
    int ting_day = 170;                     // M40: tinget holdes denne dagen
    int ting_content = 70;                  // M40: så fornøyd husstand stemmer for loven uansett
    int dugnad_every = 7;                   // M40: under dugnad teller hver så mange tick dobbelt i bygging, reparasjon og rydding
    int glass_tiles = 3;                    // M42: én glassrute per så mange ruter gulv (per etasje)
    float glass_burn = 0.85f, stove_burn = 0.7f;   // M42: ved med glass i vinduene og med vedovn
    float joined_burn = 0.85f;
    // M45: byggevalg
    int cellar_capacity = 40;                 // jordkjeller: vektenheter mat
    float cellar_spoil = 0.5f;                // kornsvinn i kjelleren
    float turf_burn = 0.9f, turf_life = 0.8f, shingle_burn = 1.1f, shingle_life = 1.25f;   // byttet tak
    float fence_bonus = 1.1f, clear_bonus = 1.05f, drain_fertility = 0.25f;
    float hayloft_share = 0.8f;               // gras rett inn på høyloftet blir så mye høy
    float quick_work = 0.5f, quick_life = 0.5f;
    float shed_spoil = 0.6f;                  // lager med tak over
    float grain_rack_spoil = 0.3f;            // kornhesje: kornet i åkerstakken
    int loft_beds = 2;                        // kove
    float loft_store = 1.5f;                  // stabbur med loftsbod   // v0.70: hus sammenbygd med et fjøs med dyr – varmen fra dyra sparer ved
    int mood_windows = 3, mood_smoke = -4, mood_fine = 4;   // M42: lyse vinduer, røyk i stua, fint hus
    float smoke_heal = 0.6f;                // M42: helsen bygges opp så mye saktere i røyk
    int mood_gallery = 2, mood_privy = 1;   // M45: svalgang, utedo
    float calving_factor = 1.3f;            // M45: kalvingsbinge – så mange flere kalver og lam
    int calving_starve = 2;                 // M45: og sultedagene før et dyr dør ganges med dette
    int manure_pit = 2;                     // M45: gjødselkum – møkk og plass ganges med dette
    float thresh_per_day = 0.002f;          // M45: treskelåve – mer korn per vinterdag (av kornet i låven)
    float drying_loft = 0.9f;               // M45: tørkeloft i bygda – kornet kan skjæres etter så stor del av veksttida
    int mood_tower = 1;                     // M45: kirke med tårn og klokke – mer humør
    float smithy_wear = 0.5f;               // M45: smie – verktøyslitasjen ganges med dette
    int school_reach = 40;                  // M45: skolestue – barn som bor så nær
    float school_years = 0.5f;              // M45: … i så mange kalenderår blir flinke med hendene som voksne
    int thing_hall_support = 15;            // M45: tingstue – prosentpoeng mer oppslutning
    float potato_year = 0.5f;               // M45: poteter – årets avling (godt år/uår) slår bare så mye inn
    float reuse_foundation = 0.75f, reuse_plain = 0.5f;   // M45: gjenbruk ved riving (med/uten grunnmur)
    // M47: husbrann. Antennelse per fyrt tømmerhus og dag fra fire_from_day (sein høst og vinter)
    int fire_from_day = 180;
    double fire_base = 0.0006;
    float fire_hearth = 1.5f, fire_stove = 0.5f, fire_floors = 1.3f;   // åpen grue, vedovn, to etasjer
    float fire_cold_temp = -15.f, fire_cold = 1.5f;                    // tørr kulde
    float fire_grow = 0.0008f;         // per tick: ca. 1250 tick til nedbrent uten slukking (folk må rekke å gå til vannet)
    float fire_hot = 0.3f;             // brannen sprer seg fra denne styrken
    int fire_spread_dist = 3;          // ruter kant til kant
    double fire_spread = 0.03;         // per fire_spread_ticks ved vegg i vegg, avtar med avstanden
    int fire_spread_ticks = 30;
    float fire_snow_cm = 30.f;         // snø på taket halverer spredningen
    int fire_reach = 60, fire_water_reach = 40, well_reach = 40;
    float fire_bucket = 0.04f, fire_beat = 0.004f;   // per spann vann / per økt med granbar
    int fire_bucket_ticks = 6, fire_beat_ticks = 40;
    double fire_death = 0.05;          // per person hjemme når huset brenner ned
    int mood_fire = -20, fire_mood_days = 40;
    // M48 tørrfisk: hengesesong (dag hang_from_day … 364 og 0 … hang_until_day), tørketid i dager, regn teller mindre
    int hang_from_day = 300, hang_until_day = 20;
    int stockfish_days = 70;
    float stockfish_rain = 0.3f;
    int rack_rot_day = 150;            // fisk som da er tørket mindre enn rack_rot_share, råtner
    float rack_rot_share = 0.8f;
    int fish_rack_per_tile = 5;        // 4×2-hjell = 40 fisk
    int rack_open_reach = 6;           // hjellen må stå på vind: andel åpne ruter innen så mange ruter
    float rack_open = 0.7f;
    float rack_food_days = 120.f;      // fisk henges bare når resten av maten rekker så mange dager
    // M49 kolmile og tjære
    int chronicle_cap = 20000;         // M50: krønikens tak (vanlige hendelser kuttes først)
    bool iron_needs_charcoal = true;   // blesterovnen trenger kull (testene for M28 slår det av)
    // M51: sykdom
    bool sickness = true;              // av i calm_params og tester som teller arbeid
    float sick_base_winter = 0.0015f, sick_base = 0.0003f;   // smitte per dag
    float sick_crowd = 2.f, sick_homeless = 3.f, sick_household = 0.02f, sick_cold = 2.f, sick_corpse = 0.002f;
    int sick_corpse_reach = 40;
    float sick_healthy = 0.5f, sick_sickly = 2.f, sick_age = 1.5f;
    int sick_min_days = 5, sick_max_days = 15, sick_immune_days = 60;
    float sick_health = 0.03f, sick_pneumonia = 2.f, sick_epidemic = 2.5f, sick_dysentery = 1.5f;
    int epidemic_min_years = 8, epidemic_min_people = 30, epidemic_days = 40;
    float epidemic_chance = 0.1f, epidemic_factor = 5.f;
    int healer_reach = 60;
    float healer_severity = 0.7f, healer_speed = 1.3f;
    int mood_sick = -5;
    // M53: ferdigheter
    float skill_speed = 0.4f;          // arbeidstempo × (1 + skill_speed × nivå / 100)
    int skill_inherit = 25, skill_school = 10, skill_build_ticks = 60;   // arv i prosent, skolestua, byggetick per øving
    // M54: odel og kår
    int retire_age = 55, kaar_reach = 20, mood_kaar = 6, kaar_food_days = 20;
    int refit_min_work = 120;   // v0.86: minste arbeid for en ombygging (tick)
    // M55: høytider (dagene er årets dag, 0-basert)
    int yule_ale_day = 255, yule_first = 262, yule_last = 268, yule_ale_grain = 2, yule_food_days = 30;
    int mood_yule = 15, mood_poor_yule = 8, poor_yule_days = 20;
    int midsummer_day = 78, mood_midsummer = 6;
    int hay_feast_first = 130, hay_feast_last = 210, mood_hay_feast = 8;
    float yule_eat = 1.5f, holiday_pair = 3.f;
    bool holidays = true;   // av i testenes no_needs_params
    // M56: fløting
    float float_min_flow = 4.f;        // vannføring for en fløtingselv eller -bekk (hovedbekken i de fleste daler)
    int float_reach = 20;              // elva må ligge så nær hogsten
    int float_spring_first = 15, float_spring_last = 50;   // vårflommen (årets dag)
    float float_spring_temp = 0.f;     // og døgntemperaturen over dette (isen er gått, snøen smelter)
    int float_rain_days = 3;           // regndager på rad om sommeren gir fløtingsvann
    int float_speed = 2;               // ruter per tick
    float float_loss = 0.0002f;        // andel som setter seg fast per rute (2 % per 100 ruter)
    int boom_reach = 4;                // lensa fanger stokkene i vannrutene så nær seg (over hele elva)
    int boom_bank = 3;                 // lensa står så nær fløtingsvannet (elvebredden er ofte bratt eller skogkledd)
    // M57: vintervei – is på innsjøer, elver og myr, og slede
    float ice_freeze_temp = -2.f, ice_thaw_temp = 2.f;
    int ice_freeze_days = 10, ice_thaw_days = 5;   // dager på rad under/over
    float ice_max_flow = 40.f;         // elver med mer vannføring fryser ikke
    int ice_unsafe_days = 7;           // de første dagene og den siste uka før isgang er isen usikker
    int ice_warn_days = 3;             // varsel om isgang så mange dager før
    float ice_cost = 0.8f, ice_unsafe_cost = 3.f;  // × base: trygg is er rask, usikker is unngås
    float ice_drown = 0.004f;          // per dag for hver person på usikker is
    float sled_snow = 20.f;            // cm snø for slede
    float horse_slow_snow = 100.f, horse_start_snow = 175.f, horse_stop_snow = 200.f;   // M73: hesten sakker, drar ikke ut, står fast
    int heavy_reach = 15;              // M73: så langt fra veien kan store ting bæres
    float heavy_offroad = 0.4f;        // farten der
    double look_mutation = 0.002;      // M58: per allel ved fødsel (± 0,25)
    // M52: rovdyr
    bool predators = true;             // av i testenes no_needs_params og barn_params
    // M59: slutten og katastrofen. Katastrofen kommer et år i [disaster_first_year, disaster_last_year]
    int ending_years = 50;
    bool disaster = false;             // scenariet «Dark Times Ahead»
    int disaster_first_year = 3, disaster_last_year = 12;
    int plague_days = 90;
    float plague_spread = 2.f, plague_severity = 1.6f;
    // Storflommen: vannet stiger så mange meter over store elver og innsjøer (havet: great_surge_rise) og fyller
    // dalbunnen som henger sammen med dem, også utenfor flomfarelaget; flomvoll senker vannet great_flood_guard_m
    float great_flood_rise = 9.f, great_surge_rise = 6.f, great_flood_guard_m = 3.f;
    int great_flood_reach = 250;       // ruter fra vannet
    float great_flood_damage = 1.0f, great_flood_drown = 0.3f;
    // Det store raset: alle ruter med skredfare og alle bratte lier (slope ≥ great_slide_slope) innen great_slide_near
    // ruter fra bygda løsner; raset løper great_slide_runout ruter nedover. Treffsjansen avtar til en tredel ytterst.
    float great_slide_slope = 0.55f, great_slide_hit = 0.85f;
    float great_slide_people = 0.45f;  // folk rekker ofte unna: treffsjansen for folk × dette
    int great_slide_near = 300, great_slide_runout = 45;
    // M60: stier. Et steg på en jobb sliter ruta tread_wear; hver dag gror 1/wear_decay av slitasjen bort
    bool tracks = true;
    int tread_wear = 10, wear_cap = 2000, wear_decay = 50;
    int trodden_on = 30, trodden_off = 15, path_on = 120, path_off = 50;   // grensene for å bli og slutte å være
    float path_factor = 0.7f, track_min_cost = 0.7f;   // kostnaden glir fra 1 til path_factor med slitasjen, aldri under min
    // M61: veier og redskap
    float road_cost = 0.5f;                 // kostnad per rute på vei (dobbel gangfart)
    int road_ticks = 30, road_tree_ticks = 40, road_bog_ticks = 30;   // arbeid per rute, og i tillegg for tre og myr
    int road_max = 600;                     // største avstand i én trasé
    int steward_every = 4;              // M63: bygdestyreren ser over bygda så ofte (dager)
    float steward_risk = 0.15f;         // hus og fjøs legges ikke der faren er større
    int steward_spare_houses = 2, steward_max_people = 90;   // v1.05: ledige hus til unge par og innflyttere
    int steward_village_days = 40;      // v1.05: så lenge til neste handel med samme bygd
    int steward_road_step = 30;         // ruter vei som bestilles om gangen mot dalkanten
    // M73: veien ut av dalen: laget, sommerhalvåret, og maten som må være igjen på lager
    int road_out_crew_min = 2, road_out_crew_max = 6, road_out_from = 60, road_out_to = 209;
    float road_out_food_days = 30;
    int road_snap = 6;                  // M61: ende på et bygg eller vann: så langt unna letes det etter en ledig rute
    int cart_carry = 5, pack_carry = 2;     // bæring ganges med dette
    int cart_reach = 5;                     // veien må gå så nær der det hentes og leveres
    float cart_wear = 0.004f, pack_wear = 0.002f;   // slitasje per redskap i bruk og dag
    // M62: handel over land med tettstedene
    int cargo_room = 160, cargo_room_quay = 400;   // M73: plass til last ved bua og naustet / kaia (i load)
    int cargo_near = 40;                           // kai og bu innen dette er samme handelssted
    int cargo_food_days = 30;                      // rekker maten kortere, bæres mat inn først og aldri ut
    int cargo_lead_days = 40;                      // så lenge før skipet begynner bæringen til kaia
    int cargo_due_days = 10;                       // skipet er så nær: varene bæres til kaia foran annen bæring
    int cargo_wait_days = 6;                       // en handelstur venter så lenge på at varene er båret til bua
    int market_every_days = 12, market_min_goods = 8;
    int market_horses = 3, market_foot = 10, market_pack = 25, market_cart = 80;   // plass til varer
    float market_days_base = 4.f, market_days_per_km = 0.35f;   // borte så lenge (etter kostnaden til stedet)
    int market_days_max = 40;
    float market_ride = 1.6f;               // med hest går turen så mye fortere
    int trade_road_reach = 2;               // handelsbua i innlandet: så nær en vei
    float town_wants = 1.35f, town_makes = 0.75f, bank_bonus = 1.05f, court_gain = 1.5f;
    // v1.06: oppdrag, trinn, gjestgiveri og høstmarked
    bool orders = true;
    int order_every_days = 45, order_max = 3, order_answer_days = 40, order_days = 150, order_max_goods = 60;
    float order_coins = 25.f, order_coins_person = 0.6f, order_pay = 1.7f, order_relation = 6.f, order_fail_relation = 5.f;
    int inn_every_days = 15, inn_guests = 4;
    float inn_pay = 2.f;
    int fair_day = 255, fair_capacity = 120;
    float fair_price = 1.4f;
    float hamlet_arrive = 1.5f, parish_reach = 1.5f;
    int service_days = 90, mood_news = 3;
    float town_doctor = 0.85f;
    float famine_yield = 0.5f;         // årene uten sommer: avlingen × dette i tillegg til uåret
    int famine_years = 2, disaster_fires = 3;
    int survive_days = 365;            // målet «Through the dark times»
    // v0.95: skogen vokser igjen. Stubben spirer etter regrow_sprout_days + 0…regrow_sprout_spread dager, treet vokser ett
    // trinn per regrow_grow_days; tømmerhoggerne feller bare trær fra fell_min_size (rydding av tomter tar alt)
    bool regrow = true;
    int history_cap = 3000;   // v0.96: høyst så mange punkter i statistikken (≈ 80 år)
    int regrow_sprout_days = 180, regrow_sprout_spread = 90, regrow_grow_days = 60, fell_min_size = 6;
    float predator_summer = 0.02f, predator_winter = 0.003f;   // angrep per dag × trykk × (1 − vern)
    float guard_milkmaid = 0.3f, guard_dog = 0.4f, guard_trap = 0.3f, guard_home = 0.3f, guard_max = 0.9f;   // home: folk nær fjøset
    int wolf_trap_reach = 80, wolf_winter_reach = 30;
    float hunt_predator = 0.001f, predator_regrow = 0.0005f;   // per jegerdag, per dag mot utgangsverdien
    float predator_kill_chance = 0.01f, predator_kill_drop = 0.05f;
    int bear_hides = 3, bear_meat = 4, wolf_hides = 1;
    int kiln_idle_ticks = 33;          // en halv dag uten kølbrenner, så er halve batchen tapt
    float tar_pine = 0.4f;             // tjærebrenneriet: andel barskog innen tar_reach ruter
    int tar_reach = 15;
    int tar_tiles = 10;                // 1 tjære per så mange ruter tak
    float tar_life = 1.4f;             // levetid med tjærebredd tak
    float boat_tar_catch = 1.2f;       // fangst med tjærebredde båter
    int decor_reach = 12, decor_max = 3;    // M45: pyntede bygg innen så mange ruter, høyst så mye humør
    float fireplace_smoke = 0.5f;           // M45: peis: røykstraffen (humør og heling) ganges med dette
    float mower_bonus = 1.0f;               // M42: slåmaskin med hest: slåtten går så mye raskere per maskin
    int mower_max = 2;                      // M42: høyst så mange slåmaskiner i bruk
    float horse_money = 50.f;               // M42: hestens verdi hos kjøpmannen (ganges som varene)
    // M23: lik og gravferd
    int graveyard_r_min = 8, graveyard_r_max = 60;   // gravplassens avstand fra opphavet (ruter)
    float graveyard_max_risk = 0.2f;        // helst ikke der flom- eller rasfaren er større
    float corpse_rot_days = 5, corpse_dust_days = 40, corpse_winter_rot = 0.25f;
    int missing_dist = 40, missing_witness = 8;   // v1.05: savnet så langt fra nærmeste bygg uten noen så nær (0 = av)
    int remains_reach = 3;                  // … og funnet av den som går så nær
    int dig_ticks = 30, funeral_wait = 400;  // graving, og høyst så lenge bæreren venter på følget
    float funeral_relief = 0.5f;            // sorgen ganges med dette for den som var med
    int rot_mood = 5, rot_mood_max = 20;    // humør per råtnende lik, og høyst
    // M10: vær – sjanse for nedbør p = rain_base + rain_per_precip × dalens snittnedbør; vedvarenhet r gir
    // P(vått | vått i går) = p + r(1 − p) og P(vått | tørt i går) = p(1 − r)
    float rain_base = 0.12f, rain_per_precip = 0.33f, rain_persist = 0.5f;
    // v0.56 (spilletest): dagstemperatur ved bygda. Nedbør er snø når temperaturen er ≤ snow_temp.
    float temp_warmest_day = 100.f, temp_noise = 3.5f, temp_noise_daily = 1.2f, snow_temp = 0.f;
    // M73 fase 0: snøen regnes i to tall, vannet i den (mm) og dybden (cm). Årsnedbøren i mm er precip_mm_base + precip_mm_linear·w +
    // precip_mm_square·w² (w = wetness); snø er 1 cm per mm ved 0 °C, og lettere jo kaldere det er.
    float precip_mm_base = 300.f, precip_mm_linear = 300.f, precip_mm_square = 2900.f;
    float precip_max_factor = 4.f;                     // den våteste dagen, ganger snittet av de våte dagene
    float snow_cold_factor = 0.05f, snow_max_cm = 2.f; // cm per mm: 1 + snow_cold_factor per kuldegrad, høyst snow_max_cm
    float rain_pack = 0.2f;                            // cm dybde regnet klapper sammen per mm
    float melt_mm_degree = 4.5f, melt_mm_rain = 0.0125f;   // smeltevann per plussgrad og dag, og per mm regn og plussgrad
    float snow_settle = 0.05f, snow_packed = 0.25f;    // setter seg mot tettpakket (cm per mm vann)
    // M10: nytt gras henges ikke på ei hesje som er så tørr (og har gras)
    float dry_mix_max = 0.3f;
    // M10: tørking (tørr dag +1/dry_days, våt dag −rain_setback; klar ved tørrhet 1 og dry_last_days tørre dager),
    // råte (hesje fra våt dag nr. rot_after + 1, stakk på bakken fra første våte dag; andel per dag)
    int dry_days = 14, dry_last_days = 3;
    float rain_setback = 0.035f;
    int rot_after = 4;
    float rot_rate = 0.05f, ground_rot_rate = 0.1f;   // hesje 5 %: ellers berges nesten ikke høy i en våt dal
    float quarry_min_stone = 0.2f;
    // M28: myrmalm i vanlig myr, minste rikhet for malmgrop, verktøyets fart (hver tool_every-te tick teller dobbelt)
    // og slitasje (jern per voksen per dag)
    float bog_ore = 0.25f, ore_min = 0.15f, tool_wear = 0.004f;
    // M30: klær – varmetapet ganges med clothes_cold; slitasje per person per kald dag
    float clothes_cold = 0.7f, clothes_wear = 0.005f;
    // M31: sauer – høy i forhold til ei ku, pris i korn, lam per mett søye, klippedag og ull per sau
    float sheep_hay_factor = 0.2f, lamb_rate = 0.8f;
    int sheep_price = 20, shear_day = 70, wool_per_sheep = 2;
    // M35: geit, gris og hest – høy i forhold til ei ku, fødsler per dyr dag 60, pris i korn; geitemelk i forhold til ku;
    // hester gjør såing og skurd horse_bonus raskere hver (høyst horse_bonus_max); slakt på slaughter_day ned til
    // slaughter_keep per fjøs når høyet ikke rekker fodder_days; kjøtt per dyr; ett skinn per hide_per_meat kjøtt fra jakt
    float goat_hay_factor = 0.4f, pig_hay_factor = 0.3f, horse_hay_factor = 1.f;
    float kid_rate = 1.f, piglet_rate = 1.5f, foal_rate = 0.25f, goat_milk_factor = 0.5f;
    int goat_price = 15, pig_price = 25, horse_price = 80;
    float horse_bonus = 0.1f, horse_bonus_max = 0.5f;
    int slaughter_day = 195, slaughter_keep = 2, fodder_days = 170, hide_per_meat = 3;
    int meat_cow = 4, meat_pig = 3, meat_sheep = 2, meat_goat = 2;
    int tool_every = 4;
    // M65: håndverktøy fra smia (hver tool_fine_every-te tick teller dobbelt), nok er én per tools_per voksne;
    // hestesko: ekstra fart per skodd hest, slitasje per hest og dag; redskap fra kjøpmannen, hver med sin hest
    int tool_fine_every = 3, tools_per = 3, tools_least = 4;
    float shoe_bonus = 0.05f, shoe_wear = 0.004f;
    float plough_bonus = 1.0f, thresher_yield = 1.15f;
    int plough_max = 2, rake_max = 2, rake_carriers = 4, rake_carry = 2;
    // M11: levetid i år uten og med grunnmur, varsel under decay_warn, vedlikehold fra repair_at (til 1),
    // arbeid per stokk
    float life_bare_years = 4.f, life_founded_years = 50.f, decay_warn = 0.25f, repair_at = 0.7f;
    int repair_ticks = 60;
    int seter_min_dist = 60;   // M12
    // M15: humør
    float mood_rate = 0.1f, grief_decay = 0.01f, mood_happy = 0.8f, mood_sad = 0.3f, mood_hungry = 0.8f;
    float grief_partner = 0.5f, grief_lost_child = 0.5f, grief_lost_parent = 0.3f, grief_sibling = 0.2f;
    int mood_happy_every = 5, mood_sad_every = 4;
    // M16: utflytting (trist snitthumør i husholdningen i leave_days dager) og innflytting (ledig hus, snitthumør,
    // mat i dager; sjanse per dag til og med arrive_last_day)
    float leave_mood = 0.3f, arrive_mood = 0.65f, arrive_food_days = 20.f, arrive_per_day = 0.05f;
    int leave_days = 30, arrive_last_day = 209;
    // M75: vennskap og uvennskap (hundredeler, per steg på bond_every dager)
    bool bonds = true;
    int bond_every = 10, bond_reach = 15;      // dager mellom hvert steg; naboer (ruter mellom husene)
    int bond_neighbour_steps = 3;              // naboer: +1 hvert tredje steg
    int bond_fade_steps = 18;                  // 1 mot 0 så ofte (2 per år); nag under bond_deep og de trassige halvt så fort
    int bond_deep = -50, bond_friend = 40, bond_foe = -40, bond_grudge = -20;   // bond_grudge: nag som kan forsones
    int bond_fire = 20, bond_funeral = 5, bond_heir = -25, bond_spread = -20, bond_quarrel = -30;
    float quarrel_per_year = 0.01f;            // per par av nabohusstander
    float quarrel_stubborn = 2.f, quarrel_grudge = 8.f;   // ganger med en trassig, og når det alt er nag
    float reconcile = 0.1f;
    int mood_friends = 3, mood_feud = -4;
    // M76: saker på tinget
    bool cases = true;
    int case_day = 160, case_mood_days = 60, mood_case_lost = -6, mood_case_poor = -3, bond_case = -5;
    int case_sibling_age = 18, case_child_age = 10, case_timber = 20, case_homeless = 3;
    int case_rest_years = 3;           // så mange år går det før samme sak kan reises igjen
    int case_short_days = 365;         // en nabobygd med mindre mat enn dette spør om å låne korn
    int case_poor_beds = 4;            // så mange flere enn sengene tar bøndene inn
    int case_forest_trees = 400, case_closed_days = 60, case_road_work = 5, case_loan_due = 220;
    float case_winter_days = 155.f, case_food_days = 120.f, case_cheese = 0.85f, case_forest_grow = 1.5f;
    float case_rumour = 0.25f, case_epidemic_risk = 2.f, case_loan_interest = 1.f / 3.f;
    // M74: jorda. Avlingen × (soil_floor + (1 − soil_floor) · jorda); resten er endringen per år
    bool soil = true;
    float soil_floor = 0.4f, soil_least = 0.4f, soil_tired = 0.6f;
    float soil_grain = 0.10f, soil_flax = 0.12f, soil_potato = 0.06f, soil_same = 0.02f;
    float soil_rest = 0.12f, soil_manure = 0.07f, soil_nature = 0.02f;
    float soil_food_days = 200.f;      // Rotate lar ingen åker ligge brakk med mindre mat enn dette
    // M72: mellom bygdene. Sjansene gjelder per møte (hver tiende dag)
    float kin_strangers = 0.6f;        // fremmede innflyttere når bygda har naboer
    float kin_move = 0.25f, kin_marry = 0.02f;
    int kin_keep = 25;                 // så mange skal være igjen når trangbodde drar
    int kin_walk_days = 6;             // så lenge venter de på hverandre ved dalkanten
    int kin_walk_max = 150;            // er veien inn i dalen lengre, møter de opp i bygda
    float kin_own_cost = 1.6f;         // reisekostnad per km uten kjent vei (spillerens egne bygder)
    float help_need_days = 30.f, help_amount_days = 40.f, help_keep_days = 150.f;
    int help_every = 90, help_every_player = 180, help_answer_days = 20, help_until = 90;
    int help_crew = 4, help_min = 5, refugee_few = 5;
    float goodwill_help = 25.f, goodwill_refugees = 15.f, goodwill_no = 3.f, goodwill_marry = 5.f;
    float goodwill_fade = 2.f;         // per år mot 0
    float goodwill_least = -20.f, goodwill_friend = 40.f, goodwill_price = 0.1f;
    // M17: naturfarer – vårflom (dagene og sjanse per dag), regnflom (regndager i strekk, sjanse per dag), flomstyrke
    // fra flood_min_strength til 1, skade på et bygg helt under vann; snøskred (snødager i strekk, sjanse per dag,
    // treffsjanse per bygg/person = avalanche_hit · fare)
    int flood_spring_first = 30, flood_spring_last = 59, flood_rain_streak = 5, avalanche_streak = 2;
    float flood_spring_per_day = 0.012f, flood_rain_per_day = 0.05f, flood_min_strength = 0.4f, flood_damage = 0.4f;
    float avalanche_per_day = 0.06f, avalanche_hit = 0.3f;
    // M36: stormflo (høst/vinter, regn minst surge_streak dager), jordskred (ikke vinter, regn minst slide_streak dager),
    // steinskred (vår, første dag med plussgrader etter frost); sjanse per dag og treffsjanse × fare
    float surge_per_day = 0.04f, slide_per_day = 0.05f, rock_per_day = 0.3f, slide_hit = 0.3f, rock_hit = 0.15f;
    int surge_streak = 2, slide_streak = 4;
    float guard_factor = 0.25f;   // M19: andel av faren som er igjen innenfor en volls rekkevidde
    // M18: uår – sjanser per år (fra år 1), vårforsinkelse og frostforskyvning i dager, avlingsfaktor
    float good_year_chance = 0.2f, bad_year_chance = 0.2f, good_yield = 1.2f, bad_yield = 0.7f;
    int bad_spring_delay = 10, bad_frost_shift = -15, good_frost_shift = 10;
    float fish_min = 0.1f;     // M14: minste fiskevann for ei fiskebu
    // M26: vannkraft (vannføring × helning i en elverute): minst mill_min_power for et kvernhus, full fart ved
    // mill_power_ref, aldri saktere enn mill_slowest av full fart
    float mill_min_power = 0.15f, mill_power_ref = 1.f, mill_slowest = 0.25f;
    int fish_radius = 6, fish_min_tiles = 4;
    // M34: båtene finner banken etter bank_search_trips turer; ekstra fisk per tur = bank_catch × kvalitet,
    // og i skreisesongen (fra skrei_start_day) skrei_catch × skreifeltets kvalitet
    int bank_search_trips = 4, skrei_start_day = 300;
    float bank_catch = 3.f, skrei_catch = 4.f;
    // M29: jakt – vilt innen hunt_radius (minst hunt_min_tiles ruter, snitt hunt_min); hver kjøtt tar hunt_take av viltet
    // for buer innen hunt_share_dist, og viltet vokser hunt_regrow av avstanden opp mot det området gir per dag
    int hunt_radius = 15, hunt_min_tiles = 20, hunt_share_dist = 30;
    float hunt_min = 0.15f, hunt_take = 0.01f, hunt_regrow = 0.02f, hunt_floor = 0.05f;
    // M12: seterperioden (buføring fra buforing_day, heimføring heimforing_day) og melk på setra
    int buforing_day = 60, heimforing_day = 150;
    float seter_milk_factor = 1.5f;
    // M12: kyr hjemme beiter på slåttengene fra graze_start til vinteren (gras per ku per dag)
    int graze_start = 60;
    float graze_per_cow_day = 0.5f;
    // M25: byggevalg – steinvegger (tømmer × stone_timber, stein + tømmer × stone_from_timber, arbeid × stone_work,
    // levetid × stone_life), to etasjer (materialer × floors_cost, arbeid × floors_work, ved × floors_burn) og
    // møkkakjeller (møkk per ku per vinterdag, høyst manure_capacity; gjødsling 1 møkk per manure_tiles ruter gir
    // manure_bonus mer avling; møkka spres fra såstart til manure_last_day, manure_carry per bør)
    float stone_timber = 0.25f, stone_from_timber = 0.75f, stone_work = 1.5f, stone_life = 3.f;
    float floors_cost = 1.7f, floors_work = 1.8f, floors_burn = 1.5f;
    float planks_burn = 0.7f, planks_life = 1.5f;   // M27: bordkledning: ved og levetid
    float manure_per_cow_day = 0.25f, manure_bonus = 0.3f;
    int manure_capacity = 200, manure_tiles = 4, manure_last_day = 120, manure_carry = 5;
    int fell_base = 60, fell_per_size = 8, assign_interval = 20;
    int detour_min = 45;            // M63: omveier etter tømmer: kortere stier enn dette går alltid
    float detour_factor = 3.f;      // … ellers høyst så mange ganger luftlinja
    int unreachable_ticks = 2000, job_max_expansions = 100000, start_store_search = 30;
    float start_store_max_risk = 0.02f;
    float chop_ground_reach = 60.f;        // v0.97: vedskjulet henter stokker fra bakken så langt unna når lagrene er tomme   // v0.96: startlageret legges helst der ingen naturfare når det
    float max_build_slope = 0.3f;
    int field_join_extra = 4;   // v1.14.2: en åker inntil en annen slås sammen av seg selv bare når den ikke blir større enn standardbredden + dette
    int work_age_min = 15, work_age_max = 60;
    // M5: behov (dager = spilldager à 24000/365 tick)
    float hunger_days = 30;                 // sult 0 → 1 (en dag er bare ≈ 66 tick: et måltid holder ≈ 3 uker)
    float eat_at = 0.6f, start_hunger_max = 0.3f;
    float snack_at = 0.3f;   // M26: møllere som henter korn i et lager, spiser der fra denne sulten
    int eat_ticks = 30;
    // v0.93: niste. Den som spiser ved et lager, tar med mat til én gang til (utforskeren til to) når det er minst ett
    // måltid per innbygger igjen, og spiser den der hun er når sulten når pack_eat_at
    int pack_meals = 1, pack_meals_explorer = 2;
    float road_far = 80;             // M73: lenger ut enn dette går høyst road_far_crew, og de legger rute etter rute
    int road_far_crew = 4;
    float road_out_steward_km = 30;  // M73: styreren begynner ikke på lengre veier ut av dalen
    int drover_days = 12;            // M73: kjøpte dyr er i fjøset så lenge etter bestillingen, senere når dalen er lang (0 = straks)
    float drover_speed = 0.35f;      // ruter per tick
    float drover_detour = 150.f;     // så mange ruter lenger enn nærmeste kant går han for å følge handelsveien
    int ship_plan_days = 8;          // M73: varene til bygdas egne skip bæres til naustet så lenge før avgang
    int daughter_load_adult = 40, daughter_load_pack = 25, daughter_load_cart = 80;   // M73: nybyggernes lass over land (load)
    int daughter_first_timber = 12;  // M73: tømmer til hogsten og en vegg, før veden
    int steward_small = 16;          // M73: under dette bygger styreren åker, vedskjul og hus før alt annet
    int daughter_food = 14;          // M73: måltider per person over land, omtrent til første avling
    int pack_meals_road = 5;         // M63: veiarbeidere langt ute
    float trip_food_min = 40.f;      // M63: så lange turer (ruter) krever at maten rekker fram og tilbake (0 = av)
    float pack_eat_at = 0.85f;
    // v0.93: langt fra maten går hun for å spise når sulten + hjemveien (rett linje / eat_far_tiles_per_day dager) når
    // eat_far_margin (nista legger til pack_eat_at hver), men aldri før eat_early_min. 0 ruter per dag = av
    float eat_far_tiles_per_day = 5.f, eat_far_margin = 0.9f, eat_early_min = 0.15f;
    int eat_far_poll = 16;               // vandrende og ventende sjekker avstanden hvert 16. tick (jobbvalget alltid)
    float pack_visit_hunger = 0.35f;     // nista fylles ved lagerbesøk fra denne sulten (over start_hunger_max)
    // v0.94: kulde etter avstand. Hun går hjem for å varme seg når varmen ikke rekker hjemveien + warm_far_margin
    // (gangfarten eat_far_tiles_per_day; fra dag 180 regnes full vinterkulde), og en jobb tas bare når varmen rekker
    // hele turen (ut, videre og hjem) – ellers varmer hun seg først, eller blir hjemme. warm_trip = false: av
    float warm_far_margin = 0.15f;
    float path_tiles_per_day = 6.5f;     // v1.05: gangfart langs en kjent sti; prøver turen mot den virkelige veien (0 = av)
    float detour_check = 1.3f, detour_max = 4.f;   // … når den er så mange ganger luftlinja
    bool warm_trip = true;
    float cold_out_days = 4, cold_heated_days = 20, warm_up_days = 1, warm_mild_days = 2;
    float warm_up_at = 0.5f, warm_up_done = 0.95f;
    float starve_days = 8, freeze_days = 3, heal_days = 10;   // helse 1 → 0 (sult, kulde), 0 → 1
    int need_retry_ticks = 200;             // pause etter et Spis/Varm deg-søk som ikke nådde fram
    // M5: åker – frostfri fra field_start_day til field_start_day + snitt grow_days (høyst field_max_grow)
    int field_start_day = 20, field_max_grow = 190, field_margin_days = 10;
    // M5: ved
    float burn_per_cold = 0.15f;            // ved per dag per hus ved kulde 1 (ett vedskjul holder ≈ 12 hus varme)
    int shed_haul_min = 8;                  // arbeidsfolk bærer ved fra vedskjulet til lager når stakken har så mye
    // M6: familier (år = leveår à kTicksPerLifeYear; sannsynligheter per leveår, trukket daglig)
    float fertility_per_year = 0.35f;
    int fertile_min = 18, fertile_max = 42;
    float pregnancy_life_years = 0.75f, birth_health_min = 0.5f;
    float pair_per_year = 0.5f;
    int pair_age_min = 18, pair_age_gap = 12;
    // M6: alderdom og egenskaper
    int old_age_start = 50, short_lived_years = 10, handy_every = 4;
    float old_age_base = 0.01f, old_age_scale = 7.f;   // dødsrisiko per leveår = base · e^((alder − 50) / scale)
    float frugal_factor = 0.8f, healthy_factor = 0.75f, strong_factor = 0.8f;
    float sickly_factor = 1.6f, sickly_heal = 0.6f, enduring_speed = 1.1f;   // M32: sykelig, utholdende
    double mutation_rate = 0.003;                                            // M32: per anlegg per fødsel
    float child_hunger_factor = 0.5f, childhood_hunger_days = 20.f;
};

// M11: hva et bygg koster (tømmer, stein, arbeid)
struct BuildCost {
    int timber = 0, stone = 0, work = 0;
    int planks = 0;   // M27
};

// M14: fiskevann rundt ei fiskebu
struct FishingWater {
    float richness = 0;
    int count = 0;
    bool sea = false;
};

// M72: slekt og nabohjelp mellom bygdene (settlement_kin.cpp). «Sted» er kontinentruta: y * verdensbredde + x
enum MoveWhy : uint8_t { kMoveUnhappy = 0, kMoveCrowded = 1, kMoveMarriage = 2, kMoveRefugee = 3 };
struct MovingGroup {                 // id, mor, far, partner og barn er indekser i gruppen, -1 = ikke med
    std::vector<Person> people;
    std::vector<PersonLog> logs;
    std::vector<Needs> needs;
    std::vector<Sickness> sick;
    int32_t from = -1;               // stedet de forlot
    int64_t tick = 0;                // klokka i bygda de forlot
};
struct Departure {                   // går mot dalkanten; blir en Convoy når alle er der
    std::vector<int> ids;
    int32_t to = -1, tile = -1, day = 0, days = 0;   // målet, ruta der de forlater dalen, dagen de begynte, reisetida
    uint8_t why = kMoveUnhappy;
};
struct Convoy {                      // på reise: hører til bygda de forlot til de er framme
    int32_t from = -1, to = -1;
    int64_t arrive = 0;
    Goods goods{};
    MovingGroup people;
    uint8_t why = kMoveUnhappy;
    bool sick = false;               // det var farsott der de kom fra
};
struct Neighbour {                   // forholdet slik denne bygda ser det
    std::string name;
    int32_t town = -1;               // indeks i World::towns, -1 = en av spillerens egne bygder
    float goodwill = 0, theirs = 0;  // -100 til 100; theirs = slik de ser oss (fra forrige møte)
    int32_t asked_day = -100000;     // sist vi ba dem om hjelp
    int32_t days = 0;                // reisetida dit
    bool alive = true;
    bool epidemic = false;           // M76: farsott der ved forrige møte
    int32_t hungry = 0;              // M76: kornet de trengte da (0 = de har nok)
};
enum class AskKind : uint8_t { Goods = 0, Refugees = 1 };
struct NeighbourAsk {                // forespørsel til spilleren
    int32_t id = 0, place = -1;
    AskKind kind = AskKind::Goods;
    Good good = Good::Grain;
    int32_t amount = 0, until = 0;   // antall varer eller personer; siste dagen for svar
    bool accepted = false;
    int32_t household = -1;          // flyktninger: husstanden (-1 = alle i bygda)
};
struct HelpPromise {                 // varer bygda har lovet bort, og som gjenstår å bringe
    int32_t to = -1;
    Good good = Good::Grain;
    int32_t left = 0, until = 0, days = 0;
    int32_t town = -1;
    float exit_x = 0.5f, exit_y = 0.5f;
    bool sea = false, road = false;
};

struct GrainLoan {                   // M76: korn lånt bort til en nabobygd, betales tilbake med renter
    int32_t place = -1, amount = 0, sent = 0, due = 0;   // sent = det som er kommet av gårde (etter forfall: resten)
    bool promised = false;           // mingle har gjort lånet om til et løfte som bæres ut
    bool late = false;               // betalte ikke alt i tide: får ett år til
};

class Settlement {
public:
    Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, uint64_t seed,
               const SettlementParams& p = SettlementParams());
    Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, std::vector<BuildingType> types,
               uint64_t seed, const SettlementParams& p = SettlementParams(),
               std::vector<GoodType> goods = default_goods());
    Settlement(const Settlement&) = delete;
    // M7: lagring (settlement_save.cpp). load gir nullptr og en norsk feilmelding om bytene ikke passer.
    // v0.97: as_version 55 skriver historikken slik versjon 55 gjorde (bare for testen av lasting av eldre lagringer)
    std::vector<uint8_t> save(uint32_t as_version = 0) const;
    static std::unique_ptr<Settlement> load(std::shared_ptr<const Valley> v, const PeopleData& data,
                                            std::vector<BuildingType> types, const SettlementParams& p,
                                            const uint8_t* bytes, size_t n, std::string* error,
                                            std::vector<GoodType> goods = default_goods());
    Settlement& operator=(const Settlement&) = delete;

    // Starter bosettingen ved nærmeste egnede rute; false om ingen finnes innen origin_search
    bool start(int origin_x, int origin_y);
    // v1.14.2: rammen for startlageret før bygda er grunnlagt. survey() gjør klar kartene (én gang), survey_at gir
    // plassen start(x, y) ville valgt. Objektet brukes bare til dette, aldri som bygd.
    void survey();
    bool survey_at(int x, int y, int& store_x, int& store_y);
    // v1.14.2: utfører kommandoene som venter, uten å la tida gå (pause). false = ingen ventet.
    // Gir samme tilstand som når step() utfører dem først i neste tick.
    bool apply_commands();
    // v1.14.2: hvorfor ruta alene ikke kan bygges på (TileProblem)
    int tile_problem(int type, int x, int y) const;
    int origin_x() const { return ox_; }
    int origin_y() const { return oy_; }

    void command_all_go(int x, int y);  // feilsøking; utføres ved starten av neste step()
    // utføres neste tick og sjekkes på nytt; M11: størrelse (-1 = typens) og grunnmur
    void command_place(int type, int x, int y, int w = -1, int h = -1, int options = 0, TileMask mask = {});   // M25: options = BuildOption
    void command_set_workers(int building, int n);
    // M7: rive (settlement_build.cpp). Grunnen er tom når bygget kan rives.
    void command_demolish(int building);
    // M21: kjøp en ku for cow_price korn til fjøset. 0 lov, 1 ikke fjøs, 2 fullt, 3 for lite korn, 4 vinter.
    void command_buy_cow(int building);
    int buy_cow_problem(int building) const;
    // M22: kjente områder (celler på explore_cell ruter)
    bool explored(int x, int y) const;
    const Grid<uint8_t>& explored_cells() const { return explored_; }
    float explored_share() const;
    std::vector<int> known_deposits() const;          // indekser i Valley::deposits
    std::vector<int> deposit_hints() const;           // M33: skjulte forekomster med spor (kjent celle, ikke funnet)
    bool bank_found() const { return bank_found_; }   // M34
    // M37: nabodalene som finnes (settes av visningen, lagres) og de utforskeren har vært i
    void set_neighbour_dirs(uint8_t mask) { neighbour_dirs_ = mask; }
    uint8_t neighbour_dirs() const { return neighbour_dirs_; }
    uint8_t neighbours_explored() const { return neighbours_explored_; }
    void debug_set_neighbours_explored(uint8_t m) { neighbours_explored_ = m; }   // bare for tester og skjermbilder
    bool away(int id) const;                          // M37: på langtur (vises ikke, sulter og fryser ikke)
    // M38: datterbygd og skipsfart (settlement_daughter.cpp); kalles mellom to tick
    int daughter_problem(bool known_by_land, bool by_sea) const;   // 0 lov, 1 for få folk, 2 ukjent dal, 3 ikke naust
    // Hele husstander flytter ut (hendelse 40); tom = for få. family (M77): slekta fra dette stedet bryter opp, minst én av dem er med
    Founders send_settlers(int min_people, int keep, int family = -1);
    std::vector<int> pick_settlers(int min_people, int keep, int family = -1) const;
    void set_start_founders(Founders f);              // før start(): disse i stedet for nye nybyggere
    void set_start_goods(const Goods& g) { p_.start_goods = g; }
    void set_start_cows(int n) { p_.start_cows = n; }
    // M46: mål og scenario (settlement_goals.cpp)
    void set_settler_count(int n) { p_.settler_count = n; }
    void set_forced_first_year(int k) { p_.forced_first_year = k; }
    void set_scenario_id(std::string id) { scenario_id_ = std::move(id); }
    const std::string& scenario_id() const { return scenario_id_; }
    void set_goals(std::vector<Goal> g);              // beholder `done` for mål med samme id
    const std::vector<Goal>& goals() const { return goals_; }
    float goal_progress(const Goal& g) const;         // 0–1
    int goal_value(const Goal& g) const;              // tallet som sammenlignes med target
    int generation_max() const;                       // høyeste generasjon blant de levende (grunnleggere = 1)
    int daughters_sent() const { return daughters_sent_; }
    // M59: slutten og katastrofen (settlement_ending.cpp)
    void set_ending_mode(EndMode m) { ending_mode_ = m; }
    EndMode ending_mode() const { return ending_mode_; }
    EndState ending_state() const;                   // None så lenge spillet går (eller spilleren valgte å fortsette)
    void keep_playing() { ending_ack_ = static_cast<uint8_t>(ending_state()); }   // siden kommer ikke igjen for samme slutt
    void set_disaster(bool on) { p_.disaster = on; }
    int disaster_struck_kind() const { return disaster_struck_ >= 0 ? disaster_kind_ : -1; }   // -1 før den kom
    int64_t disaster_struck_tick() const { return disaster_struck_; }
    bool plague_active() const { return plague_now(); }   // den store farsotten pågår
    std::vector<uint8_t> founder_line() const;       // per person: av grunnleggernes slekt
    int founder_line_alive() const;                  // levende med grunnleggernes blod
    // M77: slektens vei videre. family = stedet der slekta kom til landet; kapitlet har egen startdag, egne mål og poeng
    std::vector<uint8_t> family_line(int family) const;   // per person: av slekta fra dette stedet
    int family_alive(int family) const;
    int family_head(int family) const;               // den eldste av slekta som lever her, -1 = ingen
    void begin_chapter(int family, EndMode mode, int from, const std::string& from_name);
    void hand_over(int to, const std::string& to_name);   // bygda går videre med styrer
    int family() const { return family_; }
    int chapter_years() const { return static_cast<int>((tick_ - chapter_from_) / kTicksPerYear); }
    int founder_count() const { return founder_count_; }
    int generations_ever() const;                    // flest slektsledd i dalen, døde medregnet
    Legacy legacy() const;
    void debug_disaster(int kind, int64_t at_tick);  // testene: katastrofen (kind) ved at_tick (-1 = i dag)
    int debug_disaster_planned() const { return disaster_kind_; }   // bare testene (skjult i spillet)
    int64_t debug_disaster_tick() const { return disaster_tick_; }
    int take_from_stores(Good g, int n);              // fra lagrene (føres som brukt); gir antallet
    bool has_harbour() const;                         // ferdig naust
    // M73: varene nybyggerne tar med, hentet fra lagrene: mat først, så ved, så tømmer. Over land bare det de kan bære
    Goods take_daughter_goods(int people, int adults, bool by_sea, bool road);
    int daughter_room(int adults, bool road) const;   // load over land
    // M73: skipet mellom bygdene tar det som er båret til naustet (eller kaia)
    void set_ship_plan(int place, const Goods& goods);
    int ship_site() const;                            // naustet, ellers kaia; -1 = ingen havn
    int ship_loaded(Good g) const;                    // ligger klart til skipene
    int ship_planned(Good g, int not_place = -2) const;
    int load_ship(int place, Good g, int n);          // om bord; føres som brukt
    void ship_gone(int place);
    void land_ship(Good g, int n);                    // i land ved naustet (hendelse 41)
    int place() const { return place_; }
    // M73: driftekaren
    int ordered_animals(int building) const;          // bestilt til fjøset, ikke kommet
    int drover_days_left() const;                     // omtrent til dyra er i fjøset, -1 = ikke bestilt
    int drover_tile() const;                          // -1 = ikke i dalen
    int day_number_now() const { return day_number(); }
    void debug_set_drover_days(int n) { p_.drover_days = n; }   // M73: 0 = dyret kommer straks
    void debug_deliver_horses() { deliver_horses(); }   // testene: som når den reisende kommer hjem
    const Drove& drove() const { return drove_; }
    void receive_ship(Good g, int n);                 // til lageret nærmest naustet (hendelse 41)
    void note_ship_sent(Good g, int n);               // hendelse 42
    // M39: handel med nabolandet (settlement_trade.cpp)
    void command_set_trade(int good, int mode, int level);   // mode kTradeOff/Sell/Buy, level = nivå
    int trade_mode(Good g) const { return trade_mode_[gi(g)]; }
    int trade_level(Good g) const { return trade_level_[gi(g)]; }
    float trade_credit() const { return trade_credit_; }
    float trade_relation() const { return trade_relation_; }
    int trade_visits() const { return trade_visits_; }
    // v0.99: statistikken for handelen fra grunnleggelsen (lagres, hashes)
    int64_t trade_sold(Good g) const { return sold_[gi(g)]; }
    int64_t trade_bought(Good g) const { return bought_[gi(g)]; }
    float trade_income() const { return trade_income_; }
    float trade_spent() const { return trade_spent_; }
    int64_t made(Good g) const { return produced_[gi(g)] - bought_[gi(g)] - shipped_in_[gi(g)]; }   // laget i bygda
    // M60–M61: stier og veier (settlement_roads.cpp)
    int track_at(int x, int y) const { return track_.inside(x, y) ? track_(x, y) : 0; }
    const Grid<uint8_t>& tracks() const { return track_; }
    std::vector<int> take_track_changes();
    const std::map<int, int32_t>& road_plan() const { return road_plan_; }   // rute → tick arbeid igjen
    std::vector<int> road_route(int ax, int ay, int bx, int by) const;       // trasé; tom = ingen
    int road_work(const std::vector<int>& tiles) const;                      // tick for rutene som ikke er vei
    void command_build_road(std::vector<int> tiles);
    void command_remove_road(int x, int y, int w, int h);
    int road_tiles() const;
    int road_comp_at(int x, int y) const { label_roads(); return road_comp_(x, y); }
    int road_component(float x, float y, int reach) const;   // veinettet innen reach ruter, -1 = ingen
    struct Haul { uint8_t vehicle = kVehicleNone; int carry = 1; };
    Haul haul_for(Good g, float x0, float y0, float x1, float y1) const;     // beste ledige redskap for turen
    int vehicles_in_use(uint8_t vehicle) const;
    int horses_free() const;
    void debug_set_track(int x, int y, int level);
    // M63: bygdestyreren og handelen med andre bygder (settlement_steward.cpp)
    void set_steward(int mode);
    void command_set_steward(int mode) { commands_.push_back({CommandKind::SetSteward, mode, 0, 0}); }
    int steward() const { return steward_; }
    int steward_profile() const { return steward_profile_; }
    void steward_plan();                               // (public for testene)
    VillageMarket market_state() const;                // denne bygda som handelspartner
    void set_village_market(int town, const VillageMarket& m) { village_markets_[town] = m; }
    std::vector<VillageDeal> take_village_deals();
    void village_trade(Good g, int n);                 // den andre siden: varer inn (> 0) eller ut (< 0)
    bool link_open(const TownLink& l) const;           // bygda der finnes og lever (tettsteder alltid)
    uint32_t link_wants(const TownLink& l) const;
    uint32_t link_makes(const TownLink& l) const;
    // M62: handel over land (settlement_market.cpp)
    const std::vector<TownLink>& town_links() const { return links_; }
    // M73: veiene på kontinentet vokser mens spillet går. Den som eier kontinentet, regner lenkene om (ikke lagret her)
    void set_links(std::vector<TownLink> links) { links_ = std::move(links); }
    void command_road_out(int town, int crew, const std::vector<RoadCell>& cells);
    void command_stop_road_out();
    const RoadOut& road_out() const { return road_out_; }
    void set_road_out_cells(const std::vector<RoadCell>& cells);   // etter at noen har bygd vei; tomt = alt er bygd
    std::vector<int> take_built_road();                            // ferdige kontinentruter siden sist
    float road_out_days_left() const;
    int road_out_crew() const;                                     // så mange er ute eller på vei ut
    int road_out_wait() const;                                     // RoadOutWait-biter
    int wants_road_out() const;                                    // styreren: stedet han vil ha vei til, -1 = ingen
    int trade_partner(bool sea, bool usual = false) const;                 // indeks i town_links, -1 = ingen
    void command_set_partner(int link);
    bool land_post(const Building& b) const;           // handelsbu uten sjø ved seg
    int trade_post_of(bool sea) const;                 // ferdig handelsbu ved sjøen eller i innlandet
    int market_exit_tile(bool usual = false) const;                      // der turen forlater dalen
    bool market_road(bool usual = false) const;                          // sammenhengende vei fra bua til dalkanten
    int market_capacity() const { return team_room(market_team()); }   // i load
    int market_capacity_full() const { return team_room(market_team(true)); }   // M73: med alle hestene hjemme
    // M73: frakt av store ting (settlement_freight.cpp)
    struct Team { int carts = 0, packs = 0, sleds = 0, leads = 0; };
    Team market_team(bool owned = false) const;
    int team_room(const Team& t) const;
    struct Space { int foot = 0, pack = 0, cart = 0, flat = 0 /* tar alt: slede og skip ved kai */, lead = 0 /* hester */; };
    Space team_space(const Team& t, bool home) const;
    Space ship_space() const;
    int fits(const Space& s, Good g) const;            // så mange til av varen får plass
    void fill(Space& s, Good g, int count) const;
    bool is_heavy(Good g) const;
    float horse_speed() const;                         // 1 til 1 m snø, 0 ved 2 m
    struct Lot { int x = 0, y = 0, w = 1, h = 1; };
    Lot lot_of(const Building& b) const;
    Haul heavy_haul(Good g, const Lot& a, const Lot& b, bool owned = false) const;   // carry 0 = går ikke
    int heavy_missing_home(Good g, const Lot& from) const;                           // HeavyMissing
    int heavy_missing(Good g, const TownLink* l, bool sea) const;
    int road_break(bool sea, int missing) const;   // ruta der veien stopper (kMissStoreRoad, kMissValleyRoad), -1 = ingen
    int heavy_waiting(const Building& b) const;    // hva de store tingene som ligger her, mangler for å komme til et lager
    std::vector<int> near_roads() const;           // lagre, hus, buer og kaier nær nok veinettet for store ting
    // M73: lasten (settlement_cargo.cpp)
    bool cargo_site(const Building& b) const;
    int cargo_room(const Building& b) const;
    int cargo_free(const Building& b) const;      // ledig plass i load
    int load_of(Good g) const;
    int load_sum(const Goods& goods) const;
    std::vector<int> cargo_place(bool sea) const;
    int64_t cargo_total(Good g) const;            // i lasten, på reise og i lass som står igjen
    int64_t cargo_out_total(Good g) const;        // ligger klar til salg ved alle handelsstedene
    int64_t goods_coming(Good g) const;           // kjøpt, men ikke på lager ennå
    const std::vector<Trip>& trips() const { return trips_; }
    const std::vector<Dropped>& dropped() const { return dropped_; }
    void debug_add_cargo(int building, Good g, int n, bool out);   // for tester (føres som produsert)
    int market_days() const;
    int next_market_day() const { return market_next_; }   // dagnummer
    bool on_market_trip(int id) const;                 // har niste og klær for hele turen
    int market_traveller() const;                      // person-id på tur, -1 = ingen
    const std::vector<TownOrder>& orders() const { return orders_; }   // v1.06
    int orders_done() const { return orders_done_; }
    void command_answer_order(int id, bool accept);
    bool offer_order();                                // (public for testene)
    int rank() const { return rank_; }
    std::vector<RankNeed> rank_needs(int rank) const;
    int inn_guests_year() const { return inn_guests_year_; }
    bool inn_news() const { return day_number() < inn_news_until_; }
    void debug_set_rank(int r) { rank_ = static_cast<uint8_t>(r); }   // tester
    void debug_set_money(float c) { trade_credit_ = c; }
    int town_services() const;                         // TownService fra stedene handlet med de siste service_days
    float town_price(Good g, bool selling, const TownLink* l) const;   // faktor fra tettstedet
    const TownLink* price_link() const;                // stedet prisene i handelsvinduet gjelder
    int trade_post() const;                           // ferdig handelsbu (id), ellers -1
    float trade_sell_price(Good g, const TownLink* l = nullptr) const;             // det kjøpmannen betaler per vare
    float trade_buy_price(Good g, const TownLink* l = nullptr) const;              // det han tar per vare
    int next_merchant_day() const;                    // dagen i året han kommer neste gang
    bool trade_ok(int type, int x, int y, int w = -1, int h = -1) const;
    void merchant_visit();                            // public for testene
    // Feilliste: en lagring fra en eldre dalgenerator passer ikke dalen slik den lages nå (trær i vannet).
    // Da bygges trær og veikart opp på nytt fra dalen (rebase_valley); rebased() sier om det skjedde ved lasting.
    bool rebased() const { return rebased_; }
    void rebase_valley();
    // M42: glass, ovn, slåmaskin og hester for penger (settlement_home.cpp)
    int glass_need(const Building& b) const;          // glassruter huset trenger
    bool has_windows(const Building& b) const { return b.glass >= glass_need(b); }
    bool house_smoky(int household) const;            // fyrer på åpen grue nå
    // M65: redskap med hest å spenne for
    int implements_in_use(Good g, int most) const;
    int rakes_in_use() const { return implements_in_use(Good::HorseRake, p_.rake_max); }
    int ploughs_in_use() const { return implements_in_use(Good::Plough, p_.plough_max); }
    bool threshing() const { return implements_in_use(Good::Thresher, 1) > 0; }
    int horses_shod() const;
    int grass_carry() const;                          // bør med gras til hesja (dobbel med hesterive)
    bool smith_wants(Good g) const;                   // trenger bygda mer av varen (eller skal den selges)?
    bool fine_tools() const { return fine_tools_; }   // håndverktøy fra smia i bruk
    int mowers_in_use() const;                        // slåmaskiner med hest å spenne for
    int horse_order() const { return horse_order_; }
    float horse_buy_price() const;                    // daler per hest
    void command_set_horse_order(int n);
    // M40: klasser, kirke og bygdelov (settlement_politics.cpp)
    HouseholdClass household_class(int household) const;
    bool near_church(int household) const { return church_level(household) > 0; }
    int church_level(int household) const;   // M45: 0 ingen kirke nær, 1 kirke, 2 kirke med tårn
    bool has_church() const;
    Policy policy() const { return policy_; }
    Policy policy2() const { return policy2_; }       // M76: lov nummer to (med tingstue)
    bool has_policy(Policy p) const { return p != Policy::None && (policy_ == p || policy2_ == p); }
    // M76: sakene på tinget (settlement_cases.cpp)
    int case_kind() const { return case_kind_; }
    int case_choice() const { return case_choice_; }
    int case_subject() const { return case_a_; }
    int case_other() const { return case_b_; }
    std::pair<int, int> case_votes() const;           // husstander for A og for B
    bool case_on(int kind, int choice) const;         // virkningen gjelder nå
    int case_until(int kind) const { return case_until_[kind]; }
    int case_effect(int kind) const { return case_effect_[kind]; }
    bool case_possible(int kind, int& a, int& b) const;
    void command_decide_case(int choice);             // 0 = la flertallet avgjøre
    const std::vector<GrainLoan>& loans() const { return loans_; }
    int case_road_days() const { return case_road_days_; }
    bool summer_help(int id) const;                   // barn som hjelper til om sommeren
    int case_sibling() const;                         // arvestriden: den bygda kan hjelpe med å bygge (-1 = ingen)
    int homeless_people() const;
    void debug_raise_case(int kind, int a = -1, int b = -1) { raise_case(kind, a, b); }
    void debug_decide_case() { decide_case(); }
    void debug_cases_in_villages() { debug_cases_ = true; }   // styrersjekken: saker også i PC-styrte bygder (lagres ikke)
    void command_set_policy(int policy);
    int policy_support(Policy p) const;               // % av husstandene som ville stemt for loven nå
    int policy_support() const { return policy_support(policy_); }
    bool votes_for(int household, Policy p) const;
    int policy_mood(HouseholdClass c, Policy p) const;
    int expedition_dir(int id) const;                 // M37: retningen til langturen personen er på vei til (-1 = ingen)
    int boat_trips() const { return boat_trips_; }
    bool skrei_season() const;                        // M34: skreisesong og dalen har skreifelt
    int boat_catch() const;                           // M34: fisk per båttur nå
    bool deposit_known(int i) const;                  // M33: kjent celle og (ikke skjult eller funnet med skjerp)
    int deposit_at(int x, int y) const;               // M33: forekomsten ruta ligger i (-1 = ingen)
    int house_beds_free(const Building& b) const;     // M21: senger − levende − gravide, alle husstander i huset
    int living_members(int household) const;
    std::string demolish_block_reason(int building) const;

    // Bygg
    int type_index(const std::string& id) const;      // -1 om ukjent
    // Nærmeste ferdige lager som tar varen g (med plass need_space vektenheter / med varen på lager)
    int nearest_store(float x, float y, Good g, int need_space, bool need_stock) const;
    bool site_supplied(const Building& b) const;      // M8: tomta har fått alt tømmer og all stein
    // M8: steinbrudd (settlement_quarry.cpp). quarry_stone = snittet av dalens stein-lag over fotavtrykket;
    // quarry_ok er sann for andre typer og for steinbrudd med snitt >= quarry_min_stone.
    float quarry_stone(int type, int x, int y) const;   // M28: rikheten for typens vare (stein eller myrmalm)
    float ore_at(int x, int y) const;                    // M28: myrmalm i ruta (myr, eller utforsket forekomst)
    bool tools_on() const { return tools_on_; }          // M28: bygda har jernverktøy
    void tools_day();                                    // M28: slitasje og om verktøyet finnes
    void hunt_day();                                     // M29: viltet vokser tilbake
    int64_t stock_in_stores(Good g) const;              // M28/M30: ledig på lagrene (ferdige bygg)
    bool clothes_on() const { return clothes_on_; }      // M30: bygda har klær
    void clothes_day();                                  // M30: slitasje og om klærne finnes
    bool quarry_ok(int type, int x, int y) const;
    // M12: setra står i utmarka: hele fotavtrykket minst seter_min_dist ruter (Chebyshev) fra opphavet, og i
    // bygdas område. Sann for alle andre typer.
    bool seter_ok(int type, int x, int y, int w = -1, int h = -1) const;
    // M13: bro – 0 = lov (eller ikke bro), 1 = ikke vann (eller opptatt), 2 = en ende når ikke land, 3 = ingen ende i bygda
    int bridge_problem(int type, int x, int y, int w = -1, int h = -1) const;
    bool bridge_ok(int type, int x, int y, int w = -1, int h = -1) const { return bridge_problem(type, x, y, w, h) == 0; }
    // M70: kai – retningen fra land mot havet (0 øst, 1 vest, 2 sør, 3 nord), ellers 10 = ruter som ikke er strand eller hav
    // (eller opptatt), 11 = ikke åpent hav utenfor enden, 12 = når ikke land i bygda, 13 = for lite i havet
    int quay_side(int x, int y, int w, int h, int self = -1) const;
    int quay() const;                    // ferdig kai, eller -1
    struct Berth { float x = -1, y = -1; int side = 0; };
    Berth berth(const Building& b) const;   // midten av skipet når det ligger til
    int ship_every() const { return quay() >= 0 ? p_.quay_every_days : p_.trade_every_days; }
    int ship_capacity() const { return quay() >= 0 ? p_.quay_capacity : p_.trade_capacity; }
    int home_region() const { return home_region_; }
    // M15: bidragene til humørmålet og målet (hundredeler, 0–100); mood_day flytter humøret mot målet
    struct MoodContext { int kinds = 0, rot = 0; bool news = false; double food = 0, per_day = 0; };   // likt for alle samme dag
    MoodContext mood_context() const;
    std::vector<MoodPart> mood_parts(int id, const MoodContext& c) const;
    std::vector<MoodPart> mood_parts(int id) const { return mood_parts(id, mood_context()); }
    // M75: vennskap og uvennskap (settlement_bonds.cpp)
    int bond(int a, int b) const;   // −100 … 100, 0 = ikke noe forhold
    void debug_bond(int a, int b, int delta, uint8_t cause) { bond_add(a, b, delta, cause); }   // bare for tester
    bool debug_reconcile(int a, int b) { return reconcile(a, b, 2.f); }
    void debug_bond_step(int64_t step) { bond_step(step); }
    void debug_bonds_heir(int heir) { bonds_heir(heir); }
    int mood_target(int id) const;
    void mood_day();
    void give_grief(int dead);   // M15: kalles fra kill
    // M16: flytting (settlement_migrate.cpp). household_mood: snitt for levende i hundredeler (-1 uten levende);
    // free_house: ledig ferdig bolig med lavest id (-1 = ingen); leave: personen flytter (som død, uten sorg)
    int household_mood(int household) const;
    int free_house() const;
    bool arrival_allowed() const;                     // vilkårene for innflytting (uten sjansen)
    void migrate_day();
    void leave(int id);
    int immigrate(int house);                         // ny husholdning i huset; gir husholdningens id
    int moved_in_year() const { return moved_in_year_; }
    // M17: naturfarer (settlement_hazards.cpp). hazard_at: største flom- og rasfare i fotavtrykket (0 uten farelag)
    struct Hazard { float flood = 0, avalanche = 0, surge = 0, slide = 0, rock = 0; };   // M36: stormflo, jord- og steinskred
    Hazard hazard_at(int x, int y, int w, int h) const;   // M19: med vern fra voller
    // M19: voller. kind 1 = flom, 2 = ras (M36: 3 stormflo, 4 jordskred, 5 steinskred; flomvollen verner mot 1 og 3,
    // skredvollen mot 2, 4 og 5). guarded: innenfor rekkevidden til en ferdig voll av slaget;
    // risk_at: dalens fare (× guard_factor om vernet); guard_ok: vollens fotavtrykk har faren (sann for andre typer)
    bool guarded(int x, int y, int kind) const;
    float risk_at(int x, int y, int kind) const;
    bool guard_ok(int type, int x, int y, int w = -1, int h = -1) const;
    void hazard_day();
    void flood(float strength, bool spring, int kind = 1);   // M36: kind 3 = stormflo
    void avalanche(int kind = 2);                            // M36: kind 4 = jordskred, 5 = steinskred
    static int guard_kind(int kind) { return kind == 1 || kind == 3 ? 1 : 2; }   // M36: vollen som verner
    const GridF& risk_grid(int kind) const;                  // M36
    // M18: årets karakter (settlement_year.cpp). sow_start_day: årets såstart; frost_day_of: årets frostdag for
    // åker/slåtteng; year_yield: avlingsfaktor
    YearKind year_kind() const { return year_kind_; }
    int sow_start_day() const;
    int frost_day_of(const Building& b) const;
    float year_yield() const;
    void debug_set_year(YearKind k) { year_kind_ = k; }   // bare for tester
    int moved_out_year() const { return moved_out_year_; }
    // M14: fiskevann for ei fiskebu: vannruter med fisk innen fish_radius (Chebyshev) fra fotavtrykket – snitt,
    // antall og om flest er hav. fishery_ok er sann for andre typer.
    FishingWater fishing_water(int type, int x, int y, int w = -1, int h = -1) const;
    bool fishery_ok(int type, int x, int y, int w = -1, int h = -1) const;
    void boat_trip(Building& b);   // M34: en båttur er ferdig – fangst, banken og skreien
    // M26: vannkraft i ruta (0 utenfor elver), sterkeste elverute innen 1 rute fra fotavtrykket, og om et kvernhus kan
    // stå der (mill_ok er sann for andre typer)
    float waterpower_at(int x, int y) const;
    float mill_power(int type, int x, int y, int w = -1, int h = -1) const;
    bool mill_ok(int type, int x, int y, int w = -1, int h = -1) const;
    bool mill_frozen() const;   // M26: bekken er frosset (vinter)
    bool mill_stopped(const Building& b) const;   // M28: frosset vasshjul (blesterovnen stopper aldri)
    // M13: merker alle områder på nytt (bro ferdig eller borte), finner bygdas område fra opphavet og nullstiller
    // «kan ikke nås»-merkene
    void relabel_regions();
    // v0.98: området i regs der flest ferdige hus og lagre står (bare blant områdene med allowed[r] > 0, om gitt); -1 = ingen
    int village_region(const GridI& regs, const std::vector<int>* allowed) const;
    // v0.98: kan tomta nås når isen er borte? Sann uten is. Bare visning (advarsel i planen, balanseboten)
    bool reachable_after_thaw(int x, int y, int w, int h) const;
    void rescue_agents();   // M13: levende utenfor bygdas område flyttes til nærmeste rute i det, jobben slippes
    const GridI& regions() const { return regions_; }
    const std::vector<BuildingType>& building_types() const { return types_; }
    bool can_place(int type, int x, int y, int w = -1, int h = -1, const TileMask* mask = nullptr) const;
    // v0.69: et ferdig bygg av samme type som tomta ligger inntil, og der de to sammen har en lov form (-1 = ingen)
    // big = også når åkeren blir større enn field_join_extra tillater (v1.14.2)
    int extension_target(int type, int x, int y, int w, int h, const TileMask* mask = nullptr, bool big = false) const;
    // v0.70: ferdige bygg som deler en vegg med b – hus og fjøs/stall er sammenbygd (gård i ett)
    std::vector<int> joined_with(const Building& b) const;
    bool warm_from_animals(const Building& house) const;   // sammenbygd med et fjøs der det står dyr
    bool field_ok(int type, int x, int y, int w = -1, int h = -1, const TileMask* mask = nullptr) const;      // åker: snitt grow_days ≥ crop_days + margin (andre: true)
    int field_frost_day(int type, int x, int y, int w = -1, int h = -1) const;
    bool sow_allowed(const Building& b) const;        // innenfor frostfri periode, og rekker å modnes
    const std::vector<Building>& buildings() const { return buildings_; }
    int building_at(int x, int y) const;              // bygg-id eller -1
    bool unreachable(const Building& b) const { return b.unreachable_until > tick_; }  // «Kan ikke nås»
    // Hva en byggetomt venter på (bitsett av SiteWait); 0 for ferdige bygg. Bare til visning.
    enum SiteWait : int {
        kWaitUnreachable = 1, kWaitTimberStock = 2, kWaitStoneStock = 4, kWaitNoQuarry = 8,
        kWaitHauling = 16, kWaitTrees = 32, kWaitNoHands = 64, kWaitWork = 128,
        kWaitPlankStock = 256, kWaitNoSawmill = 512,   // M27
    };
    int site_wait(int building) const;
    std::vector<int> take_object_changes();           // rute-indekser med endrede objekter; tømmes

    // Varer (M5). Regnskap per vare: start + produsert == i verden + forbrukt + tapt (books_ok)
    const std::vector<GoodType>& goods() const { return goods_; }
    const SettlementParams& params() const { return p_; }
    const std::map<int, int>& ground_items() const { return ground_; }  // rute-indeks → stokker
    int carrying(int person) const { return agents_[person].carry; }
    Goods stock_totals() const;                       // sum i ferdige lagre
    int stock_total() const { return stock_totals()[gi(Good::Timber)]; }
    int store_capacity(const Building& b) const;      // vektenheter
    // M45: lager er lagertyper og hus med jordkjeller (bare mat); svinnet etter typen og valgene
    bool is_store(const Building& b) const;
    bool store_takes(const Building& b, Good g) const;
    float spoil_of(const Building& b) const;
    bool turf(const Building& b) const;               // torvtak (typens tak, eller byttet)
    int perimeter(const Building& b) const;           // kanter rundt tomta (steingjerdet)
    int bridge_carry(const Building& dest, int carry) const;   // M45: låvebro med hest dobler børa
    int loft_for(float mx, float my, int n) const;
    float field_fertility(const Building& b, int tile) const;   // M45: grøftet myr og leire får bedre jord    // M45: fjøs med høyloft og plass til n gras (-1 = ingen)
    // M11: byggets størrelse mot typens standard; det som er «per bygg», skaleres med arealet
    float area_factor(const Building& b) const;
    int scaled(const Building& b, int base) const;    // base > 0 ? max(1, lround(base · f)) : 0
    // M11: kostnad for type i størrelse w×h, med eller uten grunnmur (stein ⌈w·h/2⌉, arbeid + 5·w·h)
    // M25: options er bitsett BuildOption (true = grunnmur som før); valg typen ikke har, ses bort fra
    BuildCost build_cost(int type, int w, int h, int options, const TileMask& mask = {}) const;
    Building plan_building(int type, int w, int h, int options, const TileMask& mask = {}) const;   // M25: tenkt bygg (kostnad og kapasitet)
    float life_years(const Building& b) const;
    float life_years_base(const Building& b) const;   // M45: uten rask byggemåte og byttet tak
    BuildCost upgrade_cost(const Building& b) const;  // M45: typens oppgradering
    int manure_need(const Building& field) const;     // M25: møkk for full gjødsling
    float manure_factor(const Building& field) const; // M25: 1 + bonus × gjødslet andel
    int cost_timber(const Building& b) const;
    int cost_stone(const Building& b) const;          // typens stein skalert pluss grunnmursteinen
    int cost_planks(const Building& b) const;         // M27: bordkledning: bredde × dybde × etasjer
    float burn_factor(const Building& b) const;       // M27: etasjer og bordkledning (1 = ett hus i én etasje)
    int work_of(const Building& b) const;
    int slots_of(const Building& b) const;
    float upgraded(const Building& b, float factor) const { return b.opt(kOptUpgrade) ? factor : 1.f; }   // M45
    int firewood_yield(const Building& b) const;     // M45: ved per tømmer (sagkrakk +1)
    int mill_yield_of(const Building& b) const;      // M45: oppgangssag
    int manure_capacity_of(const Building& b) const; // M45: gjødselkum
    int crop_days_of(const BuildingType& t) const;   // M45: tørkeloft i bygda
    // M74 (settlement_soil.cpp): spør alltid crop_type_of(b), aldri types_[b.type], om det som vokser på en åker
    const BuildingType& crop_type_of(const Building& b) const;
    int crop_type_index(uint8_t crop) const;
    float soil_factor(const Building& b) const;
    bool crop_ok(const Building& b, uint8_t crop) const;   // rekker veksten å bli moden her?
    void command_set_crop(int building, uint8_t plan);
    void debug_set_soil(int building, float s) { buildings_[building].soil = s; }   // bare for tester
    void debug_ripen(int building, bool on = true) { for (FieldTile& f : buildings_[building].field) if (f != FieldTile::None) f = on ? FieldTile::Ripe : FieldTile::Fallow; }   // bare for tester
    void debug_soil_year(int building, uint8_t crop, int harvested, int fertilized) {   // bare for tester: oppgjøret for ett år
        Building& b = buildings_[building];
        b.crop = crop; b.harvested = harvested; b.fertilized = fertilized;
        soil_year(b);
        b.fertilized = 0;
    }
    bool has_drying_loft() const;
    // v0.72: kan bygda skaffe varen (på lager, eller et ferdig bygg lager den)? Byggtyper og valg som trenger
    // stein eller bord bygda ikke kan skaffe, vises ikke i byggemenyen
    bool good_obtainable(Good g) const;
    bool type_available(int type) const;
    int unavailable_options(int type) const;   // valgene typen tilbyr som krever en vare bygda ikke kan skaffe
    bool has_done(bool BuildingType::*flag) const;   // M45: et ferdig bygg av typen med flagget finnes
    void school_day();                               // M45
    int beds_of(const Building& b) const;
    int cows_capacity_of(const Building& b) const;
    int hay_capacity_of(const Building& b) const;
    int stack_capacity_of(const Building& b) const;   // steinbruddets stakk er fast
    int firewood_capacity_of(const Building& b) const;
    int timber_capacity_of(const Building& b) const;
    int store_free(const Building& b) const;          // kapasitet − brukt − reservert inn (vektenheter)
    int64_t goods_in_world(Good g) const;             // lagre + bygg + bakke + båret
    int64_t produced(Good g) const { return produced_[gi(g)]; }
    int64_t consumed(Good g) const { return consumed_[gi(g)]; }
    int64_t lost(Good g) const { return lost_[gi(g)]; }
    bool books_ok() const;
    int64_t timber_felled() const { return produced_[gi(Good::Timber)]; }
    int64_t timber_in_world() const { return goods_in_world(Good::Timber); }
    static int timber_yield(int size) { return size < 8 ? 1 : size < 12 ? 2 : 3; }

    // Arbeid
    int workplace(int person) const { return workplace_[person]; }   // bygg-id eller -1
    int skill_of_building(const BuildingType& t) const;             // M53: -1 = ingen
    int household_head(int household) const;                        // M54: eldste voksne medlem
    int heir_of(int household) const;                               // M54: -1 = ingen arving i bygda
    bool is_kaar_house(const Building& b) const;
    bool kaar_can_work_at(int person, const BuildingType& t) const;
    int heir_rule() const { return heir_rule_; }
    void set_heir_rule(int r) { heir_rule_ = static_cast<uint8_t>(r == kHeirEldestSon ? kHeirEldestSon : kHeirEldestChild); }
    void odel_day();                                                // M54 (public for testene)
    // M55: høytider
    void holiday_day();                                             // (public for testene)
    int holiday_today() const { return holiday_today_; }            // 0 ingen, ellers slag + 1
    int holiday_mood() const { return holiday_mood_; }
    int holidays_on() const { return holidays_on_; }
    void set_holidays_on(int bits) { holidays_on_ = static_cast<uint8_t>(bits & kHolidayAll); }
    // M56: fløting
    struct FloatGroup { int tile = -1, count = 0; float lost_acc = 0.f; };
    bool floatable(int tile) const;                    // elverute med nok vannføring
    int float_drop_tile(const Building& b, int* stand) const;   // nærmeste fløtingsrute fra hogsten (-1 = ingen)
    bool float_ok(const Building& b) const;            // hogsten kan fløte
    bool boom_ok(int type, int x, int y, int w = -1, int h = -1) const;   // lensa står ved en fløtingselv
    bool float_season() const { return float_season_; }
    const std::vector<FloatGroup>& floating() const { return floating_; }
    int floating_count() const;
    int float_arrived() const { return float_arrived_; }
    int float_lost() const { return float_lost_; }
    int float_receiver(int tile) const { return tile >= 0 && tile < static_cast<int>(float_recv_.size()) ? float_recv_[tile] : -1; }
    void command_set_float(int building, bool on);
    void debug_float_logs(int tile, int n);            // bare for tester: stokker i elva (føres som produsert)
    void debug_set_float_season(bool on) { float_force_on_ = on; float_forced_ = true; }   // gjelder fra neste dag
    // M57: vintervei
    bool ice() const { return ice_; }
    bool ice_unsafe() const { return ice_ && ice_unsafe_; }
    int ice_days() const { return ice_days_; }
    bool iced_water(int tile) const;                   // vann som fryser (innsjø, elv med lite vannføring)
    bool sled_on() const;                              // nok snø og hest i stallen
    // M58: utseendet (ren funksjon; alder < 0 = nå, for døde alderen ved døden)
    Look build_look(int id, double age = -1) const;
    float weathered(int id, double age) const;   // 0–1: utearbeid gjennom livet, i tideler
    void mark(int id, PersonMark m);             // merke for livet (og i livshistorien)
    double look_age(int id) const;
    std::string describe_look(int id) const;           // på engelsk: hva som skiller personen fra bygda, og slektslikhet
    void debug_set_ice(bool on, int days);             // bare for tester: islegging (days = dager isen har ligget)
    void debug_set_snow(float cm) { snow_cm_ = cm; swe_ = 2.5f * cm; }   // bare for tester
    int debug_region_at(float x, float y) const { return region_at(x, y); }   // bare for tester
    bool haymaking_done() const;
    std::pair<int, int> bonfire_spot() const;
    double food_days_now() const;
    // v0.86: ombygging av ferdige bygg
    int refit_allowed(const Building& b) const;                     // valgbiter som kan legges til
    BuildCost refit_cost(const Building& b, int add) const;
    int refit_problem(int building, int add) const;                 // 0 lov, 1 ikke ferdig, 2 bygges om, 3 valget går ikke
    void command_refit(int building, int add);
    void command_cancel_refit(int building);
    static bool is_refit_good(Good g);
    bool skill_extra(int id, JobKind k) const;                      // M53: ekstra arbeid denne ticken
    void practice(int id, int skill);                               // M53: ett poeng øving
    void skills_day();                                              // M53 (public for testene)
    Person& debug_person(int id) { return founders_.people[id]; }   // bare for tester
    void debug_marry(int woman, int man) { marry(woman, man); }        // bare for tester (M54)
    void debug_move(int person, int household) { move_to_household(person, household); }   // bare for tester (M54)
    void debug_set_loose_cows(int n) { loose_cows_ = n; }
    float wolf_pressure() const { return wolf_pressure_; }          // M52
    float bear_pressure() const { return bear_pressure_; }
    float wolf_base() const { return wolf_base_; }
    float bear_base() const { return bear_base_; }
    int predator_taken_year() const { return predator_taken_year_; }
    float predator_protection(int building) const;                  // M52: vernet 0..guard_max for dyr på beite
    bool pastured(const Building& b) const;                         // M52: dyr ute (setrer, fjøs med dyr)
    void debug_set_predators(float wolf, float bear) { wolf_pressure_ = wolf_base_ = wolf; bear_pressure_ = bear_base_ = bear; }
    void debug_set_pressure(float wolf, float bear) { wolf_pressure_ = wolf; bear_pressure_ = bear; }
    void predator_day();                                            // M52 (public for testene)
    bool sick(int person) const { return person >= 0 && person < static_cast<int>(sick_.size()) && sick_[person].kind != kSickNone; }
    const Sickness& sickness_of(int person) const { return sick_[person]; }
    int sick_count() const;                                         // M51: syke nå
    bool epidemic_active() const { return epidemic_until_ > tick_; }
    int sick_deaths_year() const;                                   // M51: døde av sykdom i år
    float infection_chance(int person) const;                       // M51: dagens smittesjanse (uten farsott, før immunitet)
    bool healer_near(int person) const;                             // M51: urtebu innen healer_reach fra hjemmet
    void debug_make_sick(int person, int kind, float days, float severity);
    void debug_set_last_epidemic_year(int y) { last_epidemic_year_ = y; }
    void maybe_epidemic();                                          // M51: skip eller kjøpmann kan ta med farsott
    bool can_work(int person) const;                                // alder work_age_min..work_age_max
    void debug_finish_building(int id);                             // bare for tester: tomt → ferdig
    void step();

    int64_t tick() const { return tick_; }
    Calendar calendar() const;
    // Kalender og kulde (M5, settlement_needs.cpp)
    int day_of_year() const;
    Season season() const;
    float base_cold() const { return base_cold_; }    // max(0, -t_winter ved opphavet) / 10
    float cold() const;                               // full om vinteren, halv dag 180–209, ellers 0
    double ticks_per_day() const { return static_cast<double>(kTicksPerYear) / 365; }
    // Vær (M10, settlement_weather.cpp)
    Weather weather() const { return weather_; }
    bool wet() const { return weather_ != Weather::Dry; }
    float temperature(int days_ahead = 0) const;       // v0.56: °C ved bygda i dag (eller om noen dager)
    float snow_water() const { return swe_; }         // M73: vannet i snøen, mm
    float precip_mm() const;                          // M73: dagens nedbør i mm (0 når det er tørt)
    float new_snow_cm() const;                        // M73: dagens snøfall i cm
    float snow_cm() const { return snow_cm_; }        // v0.56: snødybde på bakken ved bygda
    int dry_streak() const { return dry_streak_; }    // tørre dager i strekk, dagens med
    int wet_streak() const { return wet_streak_; }
    float rain_chance(int days_ahead) const;          // sannsynlighet for nedbør om 1–3 dager (Markov)
    float wetness() const { return wetness_; }        // dalens snittnedbør over land
    bool hay_ready(const Building& b) const;          // hesje: tørt og de siste dagene tørre (kan tas inn)
    void debug_set_weather(Weather w) { forced_weather_.push_back(w); }   // bare for tester: neste dags vær
    uint64_t rng_state() const { return rng_.raw_state(); }   // bare for tester
    uint64_t hazard_rng_state() const { return hazard_rng_.raw_state(); }   // M17, bare for tester
    void debug_place(int id, float x, float y) { agents_[id].x = x; agents_[id].y = y; agents_[id].path.clear(); agents_[id].path_i = 0; }   // tester
    void debug_set_ground_corpse(int id, float x, float y);   // v1.05, bare for tester: hun dør der ute
    void debug_set_tick(int64_t t) { tick_ = t; }     // bare for tester

    // Behov, død og hendelser (M5, settlement_needs.cpp)
    const std::vector<Needs>& needs() const { return needs_; }
    void debug_set_needs(int id, const Needs& n) { needs_[id] = n; }   // bare for tester
    // M8, bare for tester: flytt varer mellom lagre (regnskapet holder), reserver varer for henting
    void debug_move_stock(int from, int to, Good g, int n) {
        buildings_[from].stock[gi(g)] -= n;
        buildings_[to].stock[gi(g)] += n;
    }
    void debug_reserve_out(int building, Good g, int n) { buildings_[building].stock_reserved_out[gi(g)] += n; }
    void debug_add(int building, Good g, int n);       // M9, bare for tester: varer i et lager (føres som produsert)
    void debug_set_hay(int building, int n);           // M9, bare for tester: høy i et fjøs (føres som produsert)
    void debug_set_manure(int building, int n) { buildings_[building].manure = n; }   // M25, bare for tester
    void debug_set_rack(int building, int grass, float dryness);   // M10, bare for tester: gras på hesje eller i
                                                       // slåttengstakk (føres som produsert)
    void debug_set_condition(int building, float c) { buildings_[building].condition = c; }   // M11, bare for tester
    void collapse(int building);                      // M11: bygget faller sammen (alt i det er tapt)
    // M47: husbrann (settlement_fire.cpp)
    bool flammable(const Building& b) const;          // ferdig trebygg (ikke steinvegger, åker, voll, bro, brønn)
    bool fired_house(const Building& b) const;        // tømmerhus som er fyrt i dag
    int fire_risk_near(int x, int y, int w, int h) const;   // brennbare bygg innen fire_spread_dist
    bool any_fire() const;
    void debug_ignite(int building) { ignite(building); }
    // M48 tørrfisk
    int rack_capacity(const Building& b) const;
    float rack_open_share(int x, int y, int w, int h) const;
    bool fish_rack_ok(int type, int x, int y, int w = -1, int h = -1) const;
    bool hang_season() const;
    bool rack_ready(const Building& b) const;
    void debug_set_fish_rack(int building, int fish, float dry);
    // M49 kolmile og tjære
    int mill_extra_of(const Building& b) const;       // tilleggsvare per batch (0 = ingen)
    float pine_share(int x, int y, int w, int h) const;
    bool pine_ok(int type, int x, int y, int w = -1, int h = -1) const;
    int tar_need(const Building& b) const;            // tjære taket trenger (0 uten tjærebredd)
    bool tarred(const Building& b) const { return tar_need(b) > 0 && b.tar >= tar_need(b); }
    void debug_set_iron_needs_charcoal(bool on) { p_.iron_needs_charcoal = on; }
    // M50 bygdebok: varig krønike og gårdsnavn
    const std::vector<Event>& chronicle() const { return chronicle_; }
    const std::vector<HistoryPoint>& history() const { return history_; }   // v0.96
    void history_day();                               // v0.96: i new_day (sist), hver 10. dag og dag 364
    static bool chronicle_kind(EventKind k);
    static bool chronicle_protected(EventKind k);   // kuttes aldri (grunnleggelse, dødsfall, mål)
    void debug_set_chronicle_cap(int n) { p_.chronicle_cap = n; }
    void debug_chronicle_add(EventKind k, int a, int b) { chronicle_add({tick_, k, a, b}); }
    int farm_category(int x, int y, int w, int h) const;   // 0 ved vann, 1 i li, 2 høyt, 3 flatt, 4 ellers
    void debug_set_fire_reach(int r) { p_.fire_reach = r; }
    float restore_of(const Building& b) const;        // M11: tilstand per stokk = 2 / cost_timber(b)
    void debug_set_firewood(int building, int n);     // M11, bare for tester: ved i et hus (føres som produsert)
    void debug_carry(int person, Good g, int n);       // M10, bare for tester: hun bærer n (føres som produsert)
    void debug_drop_timber(int x, int y, int n) {      // M13, bare for tester: tømmer på bakken (føres som produsert)
        ground_[y * cost_.w + x] += n;
        produced_[gi(Good::Timber)] += n;
    }
    // M9: kyr (settlement_barn.cpp)
    int loose_cows() const { return loose_cows_; }     // kyr uten fjøs
    int cows_total() const;                            // i fjøs + løse
    int sheep_total() const;                           // M31: i sauefjøsene
    int animal_price(const BuildingType& t) const {   // M31, M35
        switch (t.animal) {
            case Animal::Sheep: return p_.sheep_price;
            case Animal::Goat: return p_.goat_price;
            case Animal::Pig: return p_.pig_price;
            case Animal::Horse: return p_.horse_price;
            default: return p_.cow_price;
        }
    }
    int animals_total(Animal k) const;                 // M35: i ferdige fjøs av arten (kyr: uten de løse)
    float hay_factor(const BuildingType& t) const;     // M35: høy per dyr i forhold til ei ku
    float hay_need_per_day() const;                    // M35: alle dyr (og løse kyr) om vinteren
    float horse_bonus() const;                         // M35: såing og skurd går så mye raskere
    void store_direct(Good g, int n, float x, float y);   // M35: varer rett til nærmeste lager (resten tapt), føres som produsert
    int calves_year() const { return calves_year_; }
    int cows_died_year() const { return cows_died_year_; }
    int alive_count() const;
    bool game_over() const { return alive_count() == 0; }
    std::vector<Event> take_events();
    int house_of(int household) const;                // ferdig hus med husholdningen, ellers -1
    bool household_heated(int household) const;      // huset har ved eller brant ved siste dag
    void kill(int id, DeathCause cause);              // slipper jobb, last og arbeidsplass
    void remove_person(int id, DeathCause cause);     // M16: felles for død og utflytting (uten hendelse og sorg)
    int reservation_count() const;                    // reserverte trær + stokker (tester)
    const std::vector<Person>& people() const { return founders_.people; }
    const std::vector<Household>& households() const { return founders_.households; }
    const std::vector<Agent>& agents() const { return agents_; }
    const Valley& valley() const { return *v_; }   // M22
    const PeopleData& people_data() const { return data_; }   // M32: genenes dominans
    const PersonLog& life_log(int id) const { return logs_[id]; }   // livshistorie
    // M24: arbeidsprioriteter
    int work_priority(WorkKind w) const { return work_priority_[static_cast<int>(w)]; }
    void command_set_priority(WorkKind w, int priority);   // utføres neste tick; ugyldig verdi avvises der
    // M23: lik og gravplasser
    bool missing(int person) const;                  // v1.05
    const std::vector<Corpse>& corpses() const { return corpses_; }
    int rotting_corpses() const;
    int graveyard_type() const;                      // byggtypen for gravplass, -1 om den ikke finnes
    int free_graveyard() const;                      // ferdig gravplass med ledig grav, -2 = trengs ny, ellers -1
    int ensure_graveyard();                          // gravplass med ledig grav (lages om nødvendig), ellers -1
    int graves_free(const Building& b) const;
    const Grid<uint8_t>& objects() const { return objects_; }
    const GridF& cost() const { return cost_; }
    bool passable(int x, int y) const;
    int store_tile(const Building& b, float x, float y) const;   // nærmeste lagerrute (langs veggen for hus)
    int person_at(float x, float y, float radius) const;  // nærmeste innen radius, ellers -1
    uint64_t state_hash() const;

    // Familier (M6, settlement_family.cpp)
    int life_age(int id) const;                       // alder i hele leveår
    bool pregnant(int id) const { return founders_.people[id].pregnant_until >= 0; }
    std::vector<int> siblings(int id) const;          // felles forelder, id-rekkefølge
    int beds_free(int household) const;               // -1 uten hus; ellers husets house_beds_free (M21: med innerster)
    void debug_set_age(int id, double life_years);    // bare for tester
    // Slektslinja (SPEK-M72 fase 1): nær slekt kjennes igjen også når den ene er fra en annen bygd
    bool close_kin(int a, int b) const;               // også onkel/tante, ikke søskenbarn
    void set_place(int place) { place_ = place; }     // kontinentruta i midten av dalen: y * verdensbredde + x
    uint64_t kin_id(int id) const;                    // slekts-id: lik i alle bygder
    // M72: flytting og hjelp mellom bygdene (settlement_kin.cpp); mingle() under klassen binder dem sammen
    bool can_move(const std::vector<int>& ids) const; // friske, hjemme, ingen gravide uten barnefaren, ingen små barn igjen alene
    MovingGroup take_out(const std::vector<int>& ids, int to);
    std::vector<int> take_in(MovingGroup g, int house, int tile = -1);   // house -1 = uten hus; gir de nye id-ene
    bool depart(const std::vector<int>& ids, int to, uint8_t why, int days, int tile);
    bool departing(int id) const;
    const std::vector<Departure>& departures() const { return departures_; }
    const std::vector<Convoy>& convoys() const { return convoys_; }
    const std::map<int, Neighbour>& neighbours() const { return neighbours_; }
    void set_neighbour(int place, const std::string& name, int town);
    void change_goodwill(int place, float d);
    bool has_neighbour() const;                       // minst én levende nabobygd
    int help_surplus(Good g) const;                   // det bygda har utover help_keep_days eget forbruk
    int help_need() const;                            // 0 ingen, 1 mat, 2 ved
    int help_amount(int need) const;                  // nok til help_amount_days
    int help_problem(int place) const;                // 0 kan be, 1 ukjent, 2 ikke i nød, 3 spurt nylig, 4 forlatt, 5 venter på svar
    const std::vector<NeighbourAsk>& asks() const { return asks_; }
    const std::vector<HelpPromise>& promises() const { return promises_; }
    void promise_help(const HelpPromise& p);
    void gift_in(const Goods& goods, int from);
    void command_answer_ask(int id, bool accept) { commands_.push_back({CommandKind::AnswerAsk, id, accept ? 1 : 0, 0}); }
    void command_ask_help(int place) { commands_.push_back({CommandKind::AskHelp, place, 0, 0}); }
    void debug_ask(const NeighbourAsk& a) { asks_.push_back(a); }
    Lineage lineage(int id) const;
    bool unmarried(int id) const;                     // lever og har ingen levende partner
    bool has_trait(int id, int trait) const;
    // M7: oversikt (settlement_needs.cpp)
    float hunger_rate(int id) const;                  // sult per tick (barn, nøysom)
    float grain_per_day() const;                      // alle levende: korn per dag
    float firewood_per_day(bool winter) const;
    float firewood_days_now() const;   // v1.14.1: vinterdager til det første bebodde huset går tomt (-1 = ingen hus)        // bebodde hus: ved per dag (winter: full vinterkulde, ellers kulden nå)
    Overview overview() const;
    void spoil_day();                                 // M8: kornsvinn i lager og åkerstakker, én gang per dag
    void debug_set_traits(int id, std::vector<int> traits) { founders_.people[id].traits = std::move(traits); }

private:
    enum class CommandKind : uint8_t { AllGo, Place, SetWorkers, Demolish, BuyCow /* M21 */, SetPriority /* M24 */,
                                       SetTrade /* M39: a = vare, b = mode, c = nivå */, SetPolicy /* M40: a = Policy */,
                                       SetHorseOrder /* M42: a = antall */,
                                       Refit /* v0.86: a = bygg, b = valg */, CancelRefit /* v0.86: a = bygg */,
                                       SetFloat /* M56: a = bygg, b = på */,
                                       BuildRoad /* M61: tiles */, RemoveRoad /* M61: a, b, c, d = x, y, w, h */,
                                       SetPartner /* M62: a = indeks i town_links */, RoadOut /* M73: a = tettsted (-1 = stans), b = lag, tiles = ruter */, SetSteward /* M63: a = StewardMode */,
                                       AnswerOrder /* v1.06: a = id, b = godtatt */,
                                       AnswerAsk /* M72: a = id, b = ja */, AskHelp /* M72: a = sted */,
                                       SetCrop /* M74: a = bygg, b = CropKind */,
                                       DecideCase /* M76: a = valg */ };
    void set_crop(int building, int plan);            // M74
    void crop_day();
    void soil_year(Building& b);
    void tread(int tile);                             // M60: et steg på ruta
    void set_track(int tile, uint8_t level);
    void lower_min_cost();
    void track_day();
    float with_track(size_t i, float c) const;        // kostnaden c for ruta med sti eller vei
    float ground_cost(size_t i) const;                // uten is, med sti og vei
    void lay_valley_road();                           // M62: landeveien som alt går gjennom dalen
    bool road_ok(int tile) const;
    int road_tile_work(int tile) const;
    void build_road(const std::vector<int>& tiles);
    void remove_road(int x, int y, int w, int h);
    bool job_road(int id, bool next = false);
    void finish_road(int id);
    void label_roads() const;
    void vehicle_day();
    void shoe_day();                                  // M65
    // M73: hvor varene som selges tas fra, og de kjøpte legges: lasten ved handelsstedet, eller lasset på reisen
    struct Hold { std::vector<int> place; Trip* trip = nullptr; };
    int hold_free(const Hold& h, Good g) const;
    int hold_sell(const Hold& h, Good g, int n);   // føres som brukt
    int hold_land(const Hold& h, Good g, int n);   // føres som produsert; gir det det var plass til
    std::pair<int, float> sell_surplus(Space& room, const TownLink* l, const Hold& from);   // antall og verdi
    std::pair<int, float> buy_wanted(Space& room, const TownLink* l, const Hold& to);
    std::vector<int> roads_near(const Lot& a) const;
    bool share_road(const Lot& a, const Lot& b) const;
    std::pair<int, Haul> heavy_store(Good g, const Lot& from, bool owned) const;
    void deep_snow_day();
    void heavy_day();
    uint32_t heavy_warned_ = 0;       // varer det er sagt fra om (lagres, hashes)
    std::vector<Trip> trips_;         // lagres, hashes
    std::vector<Dropped> dropped_;    // lagres, hashes
    int cargo_out_free(const std::vector<int>& place, Good g) const;
    int cargo_take(const std::vector<int>& place, Good g, int n);
    Goods cargo_target(bool sea, const std::vector<int>& place) const;
    bool food_short() const;
    bool job_cargo_in(int id, bool food_only);
    bool job_cargo_out(int id);
    bool cargo_due() const;   // en handelstur eller et skip er nær, eller noe er kommet: frakten går foran annen bæring
    void arrive_cargo(int id);
    void release_cargo(const Job& j);
    void rebuild_cargo_reservations();
    void spill_cargo(Building& b);
    int dropped_at(int tile) const;
    void drop_load(int tile, const Goods& load);
    Trip* trip_of(int id);
    const Trip* trip_of(int id) const;
    void end_trip(int id);
    void abandon_trip(int id);
    const TownLink* link_of(int town, bool sea) const;
    void load_trip(int id, const TownLink& l, const Team& team);
    void settle_trip(int id);
    void grow_relation(float value);
    void note_town(const TownLink* l);
    bool market_wanted() const;
    bool job_market(int id);
    int exit_tile(const TownLink& l) const;
    bool job_road_out(int id);        // M73
    void arrive_road_out(int id);
    void road_out_no_path(int id);
    float road_out_walk(float x, float y, int tile) const;
    void finish_road_out(int id);
    void order_road_out(int town, int crew, const std::vector<int>& packed);
    void road_out_done();
    bool road_out_carer(int id) const;
    RoadOut road_out_;                // lagres, hashes
    std::vector<int> animal_orders_;  // M73: ett fjøs per bestilt dyr (lagres, hashes)
    int32_t animals_due_ = 0;         // dagen driftekaren er ved dalkanten
    Drove drove_;
    int64_t ordered_grain() const;
    int drover_entry(int building) const;
    int drover_walk(int building) const;
    float walk_day() const;
    void drover_day();
    void drover_tick();
    void deliver_drove();
    std::vector<ShipPlan> ships_;     // M73 (lagres, hashes)
    int32_t ship_plan_day_ = -1000;
    bool trading_site(int building) const;
    int ship_held(const Building& b, int good, bool coming) const;
    std::vector<int> road_built_out_; // lagres, hashes
    int road_out_retry_ = 0;          // avledet
    std::vector<TownLink> links_;     // dalens lenker, med veiene som er bygd siden
    void arrive_market(int id);
    void finish_market(int id);
    void start_holiday(int kind);                     // M55
    void compute_float_receivers();                   // M56 (avledet fra dalen)
    void float_day();
    void float_tick();
    bool job_drop_logs(int id);
    void arrive_drop_logs(int id);
    bool job_boom(int id, const Building& wp);
    int boom_catching(int tile) const;
    void ice_day();                                   // M57
    void apply_ice();
    void fill_looks(bool fixed);                      // M58
    float tile_cost_now(size_t i) const;              // tile_cost med isen som ligger nå
    int nearest_home_tile(int ax, int ay) const;      // nærmeste rute i bygdas område (ikke ruta selv), -1 = ingen
    bool holiday_job(int id);
    int adults_count() const;
    int households_living() const;
    void refit(int building, int add);                // v0.86
    void start_refit(Building& b, int add);
    void finish_refit(Building& b);
    void cancel_refit(Building& b);
    bool refit_materials_in(const Building& b) const;
    int refit_ticks_per_unit(const Building& b) const;
    bool job_refit(int id);
    bool arrive_refit(int id);
    void finish_refit_work(int id);
    void release_refit(const Job& j);
    static int& delivered_of(Building& b, int k);     // v0.86: tømmer, stein eller bord levert til bygget
    void ting_day();                                  // M40
    void raise_case(int kind, int a, int b);          // M76
    void case_day();
    void decide_case();
    bool case_votes_a(int household) const;
    int case_mood(int household) const;
    void bonds_case();
    std::vector<int> grown_at_home(int household) const;
    std::vector<int> family_of(int id) const;
    void hand_over_farm(int building, int heir);
    void case_farm_to_heir();
    void case_house_for_sibling();
    void case_house_done(Building& b);
    bool is_farm(const Building& b) const;            // ferdig hus (ikke kårstue) med en husstand
    int house_type() const;
    int road_out_wanted() const;                      // så mange kan være ute på veien
    void set_policy(int policy);
    void politics_mood(int id, std::vector<MoodPart>& out) const;
    void home_mood(int id, std::vector<MoodPart>& out) const;   // M42
    bool job_install(int id);                         // M42: glass og ovn fra lageret til husene
    void deliver_horses();                            // M42: hjem fra handelsturen, eller i land ved en kai (M73)
    void trade_day();                                 // M39
    bool trade_season(int day) const;
    void set_trade(int good, int mode, int level);
    struct Command { CommandKind kind; int a, b, c, d = -1, e = -1, f = 0; TileMask mask{}; std::vector<int> tiles{}; };   // v0.68: tomtas form   // M11: Place: d, e = størrelse, f = valg (M25)

    int region_at(float x, float y) const;
    void update_idle(int id);
    void move(int id);
    void process_paths();
    void set_idle(Agent& a);
    void apply_command(const Command& c);
    bool place_building(int type, int x, int y, int w = -1, int h = -1, int options = 0, const TileMask* mask = nullptr);   // uten kø; false om
                                                                                                    // regelen ikke holder
    void remove_object(size_t i);                    // fjerner objekt, oppdaterer kost og endringsliste
    // Flytt nybyggere ut av ruter som er blitt stengt; foretrekk ruter i område region (bygget lå der)
    void displace_agents(int region);
    void block_footprints();   // ved lasting: stenger fotavtrykk for bygg som ikke er gåbare (eldre lagringer)
    void displace_ground(int x, int y, int w, int h, int region = -1);  // flytt stokker ut av et fotavtrykk (M13: til område)
    bool place_start_store();
    void lay_ground();                       // v1.14.2: kartene start() og survey() bygger på
    bool find_origin(int x, int y);
    bool find_start_store(int type, int& sx, int& sy) const;

    // Behov (settlement_needs.cpp)
    void update_needs();                              // hvert tick før agentene, i id-rekkefølge
    bool needs_urgent(int id) const;                  // sulten med mat tilgjengelig, eller kald med varmt hus
    bool job_eat(int id);
    bool trip_too_hungry(int id) const;               // M63
    void pack_meal(int id, Building& st, int meals = 0);             // v0.93: niste fra lageret hun nettopp spiste ved
    float eat_threshold(int id, int store) const;     // v0.93: sulten hun går for å spise ved, etter avstanden til lageret
    bool time_to_eat(int id, bool poll = false) const;   // v0.93: sulten nok til å gå til lageret nå
    float warmth_loss_per_day(int id) const;          // v0.94: varmetap ute per dag, full vinterkulde fra dag 180
    float warm_threshold(int id, int house) const;    // v0.94: varmen hun går hjem ved, etter avstanden til huset
    bool time_to_warm(int id, bool poll = false) const;  // v0.94: kald nok til å gå hjem nå (huset er fyrt)
    bool job_warm_up(int id);                         // Varm deg: gå til døra i nærmeste fyrte hus; false om ikke fyrt hjem
    bool house_warm(const Building& b) const;         // v0.94: ferdig hus med ved eller som brant siste dag
    int warm_house(int id, float x, float y, int own) const;  // v0.94: nærmeste fyrte hus (også naboens, v0.95: koia på
                                                      // egen tømmerhogst), ellers eget (own)
    float far_tiles_per_day(int id) const;            // v1.05: luftlinje per dag, med omveien hun kom
    enum class TripCheck : uint8_t { Ok, Prepare /* varm deg eller spis først */, Never };
    TripCheck check_path(int id, int path_tiles) const;   // v1.05: rekker mat og varme den virkelige veien?
    bool food_for_pack() const;
    bool feasible(int id, bool found);                // v1.05: slipper jobben hvis turen er umulig også for den som er varm og mett
    bool trip_too_cold(int id) const;                 // v0.94: varmen rekker ikke turen den valgte jobben gir
    bool job_needs(int id);                           // Spis eller Varm deg; false om ingen
    std::pair<int, Good> food_store(float x, float y) const;   // M9: nærmeste lager med korn eller ost (-1 om ingen)
    void new_day();                                   // kalles når dagen skifter

    // Familier (settlement_family.cpp)
    int add_person(Person p, float x, float y);       // ny person: alle per-person-vektorer vokser
    double per_day(float per_life_year) const;        // sannsynlighet per leveår → per dag
    void pregnancy_day();                             // nye graviditeter, én gang per dag
    void pair_day();                                  // nye par, én gang per dag (før graviditet)
    void marry(int woman, int man);                   // partnere og flytting
    void move_to_household(int person, int household);
    void old_age_day();                               // død av alderdom, først i den daglige rekkefølgen
    void demolish(int building);                      // M7: utfører riving (kommandoen)
    void remove_building(int building, bool collapsed, bool burned = false);   // M11: riving og sammenfall; M47: brann
    void decay_day();                                 // M11: forfall, varsel og sammenfall (settlement_decay.cpp)
    void seter_day(int day);                          // M12: buføring og heimføring (i barn_day)
    void graze_day(int day);                          // M12: kyr hjemme beiter på slåttengene (i barn_day)
    bool job_repair(int id);                          // M11: arbeidsfolk: tømmer fra lager til bygg som forfaller
    void births_tick();                               // fødsler når svangerskapet er over
    void give_birth(int mother);
    std::string child_first_name(int mother, Sex sex);

    // Åker (settlement_farm.cpp)
    void field_day_tick();                            // modning og frost, én gang per dag
    bool job_farmer(int id, Building& b);             // høste → så → gjødsle; false om ingenting å gjøre
    bool job_manure(int id, Building& field);         // M25: hente møkk fra et fjøs til eget jordstykke
    void apply_options(Building& b, int options) const;   // M25
    bool job_restock(int id);                         // spilletest: korn fra lager som råtner mer → kornlåve/stabbur
    bool hay_urgent() const;                          // høyet rekker kortere enn maten: hesjer og eng først
    bool job_from_field(int id);                      // arbeidsfolk: korn fra åkerstakk → lager
    // Ved (settlement_farm.cpp)
    void burn_tick();                                 // husene brenner ved når det er kaldt
    bool job_chopper(int id, Building& b);            // hugge ved → hente tømmer; false om ingenting å gjøre
    bool job_firewood_house(int id);                  // arbeidsfolk: ved fra vedskjul/lager → hus
    bool job_from_shed(int id);                       // arbeidsfolk: ved fra vedskjulets stakk → lager
    bool job_quarry(int id, Building& b);             // M8: bryte stein; false når stakken er full
    bool job_from_stack(int id, bool stone_only = false);
    bool job_supply(int id);   // M24: slagene av fellesarbeid
    bool job_build(int id);
    bool job_clear(int id);
    bool job_haul(int id);
    bool try_work(int id, WorkKind w);   // stone_only: bare steinbrudd
    bool site_needs_stone() const;   // en åpen tomt mangler stein som ikke er på vei                      // M8/M14: arbeidsfolk: stein eller fisk fra stakken → lager
    bool job_fishery(int id, Building& b);            // M14: fiske; false ved is eller full stakk
    bool job_mill(int id, Building& b);               // M26: male, eller hente korn til kvernhuset
    bool fishing_frozen(const Building& b) const;     // M14: ferskvannsbu om vinteren
    struct StackRef { Good good; int* stack; int* reserved; };
    StackRef stack_of(Building& b);                   // M8: åkerens, vedskjulets eller steinbruddets stakk (M9: fjøsets ost)
    // M9: fjøs (settlement_barn.cpp)
    void weather_day();                               // M10: trekk dagens vær, først i new_day
    void hay_day();                                   // M10: tørking, råte og tap dag 210, etter været
    bool job_from_rack(int id);                       // M10: arbeidsfolk: klart høy fra hesje → lager
    void rack_took(Building& rack, int n);            // M10: n tas fra hesja: gras brukt, høy laget
    void barn_day();                                  // innflytting, fôring, sult, kalver og melk, én gang per dag
    void slaughter();                                 // M35: høstslakt på slaughter_day
    int rack_for(float mx, float my, int n) const;    // M10: hesje å henge n gras på (nærmest (mx, my)), -1 = ingen
    bool job_hang(int id, Building& meadow);          // M10: slåttekar: henge gras fra egen stakk
    bool start_hang(int id, Building& meadow);        // M10: HangHay fra slåttengas stakk til hesje
    bool deliver_grass(int id);                       // M10: båret gras uten jobb: hesje, slåttengstakk eller tapt
    bool job_barn(int id, Building& b);               // hente høy → yste; false om ingenting å gjøre
    bool job_from_barn(int id);                       // arbeidsfolk: ost fra fjøsets stakk → lager
    void complete(Building& b);                       // tomt → ferdig; hus får husholdning
    void merge_extension(Building& piece);            // v0.69: ferdig påbygg blir en del av bygget det bygger på
    void assign_house(Building& b);                   // husholdningen med lavest id som lever og mangler hus
    void vacate_if_empty(int household);              // alle døde: huset blir ledig (første innerst tar over)
    void house_homeless();                            // M21: husløse inn i tomme hus, ellers som innerster
    void buy_cow(int building);

    // Arbeid (settlement_jobs.cpp)
    void assign_workers();
    bool choose_job(int id);                          // velger jobb og ber om sti; false om ingen
    bool job_woodcutter(int id, const Building& wp);
public:
    int trees_in_reach(const Building& b) const;      // v0.94: trær tømmerhogsten kan felle (radius, ikke på tomter); -1 = ingen hogst
    int young_trees_in_reach(const Building& b) const;   // v0.95: stubber og ungskog som ikke kan felles ennå
    // v0.95: skogen vokser igjen (settlement_forest.cpp)
    struct Regrow { int32_t tile = -1, day = 0; uint8_t kind = 0, stage = 0, max_size = 0, pad_ = 0; };   // stage 0 stubbe, 1 vokser
    const std::vector<Regrow>& regrowth() const { return regrow_; }
    int day_number() const;                           // dager siden tick 0
    void forest_day();                                // i new_day: stubber spirer, ungskogen vokser
    bool young_tree(int tile) const { return !young_.empty() && young_[tile] != 0; }   // ungskog: hoggerne lar den stå
private:
    bool job_labourer(int id, bool only_high);                        // arbeidsfolk: bære til tomt → bygge → rydde → stokker til lager
    bool site_open(const Building& b) const;
    bool long_detour(int id, int path_tiles) const;   // M63
    void skip_detour(int tile);
    void mark_unreachable(int building);              // «Kan ikke nås» i unreachable_ticks          // byggetomt som ikke er merket utilgjengelig
    bool site_has_trees(const Building& b) const;
    // Nærmeste framkommelige rute inntil bygget (lager: på bygget) fra (x, y), i område region
    // (-2 = områdets til (x, y), -1 = hvilket som helst)
    int access_tile(const Building& b, float x, float y, int region = -2) const;
    void check_complete(Building& b);                 // tomt → ferdig når alt er levert, bygget og ryddet
    void build_tick(int id);                          // én byggers arbeid dette ticket
    bool deliver_to(int id, int store);               // M73: lever til akkurat dette lageret
    bool job_deliver(int id);                         // lever det som bæres til nærmeste lager med plass
    void request_path(int id, int tile);
    void arrive(int id);                              // stien er gått
    void finish_work(int id);                         // Working er ferdig
    void job_failed(int id);                          // målet kan ikke nås
    void release_job(Agent& a);                       // frigjør reservasjoner, jobb = None
    void drop_carry(Agent& a);                        // legg det som bæres på bakken der hun står
    void end_job(int id);                             // jobben er fullført: ledig og klar for ny jobb straks
    // Nærmeste ferdige, nåbare lager med plass til need_space vektenheter og (need_stock) vare g å hente

    int stand_tile(int tile) const;                   // tre-ruta om framkommelig, ellers nærmeste framkommelige nabo
    bool tile_unreachable(int tile) const;
    std::shared_ptr<const Valley> v_;
    PeopleData data_;
    SettlementParams p_;
    Pcg32 rng_;
    Pcg32 weather_rng_;              // M10: egen generator, så været ikke endrer annen tilfeldighet
    Pcg32 migrate_rng_;              // M16: egen generator for innflytting
    Pcg32 hazard_rng_;               // M17: egen generator for flom og skred
    bool has_flood_ = false, has_avalanche_ = false;   // M17: dalen har farelag med fare (regnes fra dalen)
    bool has_surge_ = false, has_slide_ = false, has_rock_ = false;   // M36
    Pcg32 year_rng_;                 // M18: egen generator for årets karakter
    Pcg32 gene_rng_;                 // M32: mutasjoner (lagres, hashes)
    YearKind year_kind_ = YearKind::Normal;
    void year_day();                 // M18: dag 0: trekk årets karakter
    void goals_day();                // M46: sjekk målene (etter mood_day)
    void plan_disaster();            // M59: i start, fra disaster_rng_
    void disaster_day();             // M59: først i new_day
    void strike_disaster();
    bool plague_now() const { return disaster_kind_ == 0 && disaster_struck_ >= 0 && tick_ < disaster_until_; }
    bool famine_now() const { return disaster_kind_ == 3 && disaster_struck_ >= 0 && tick_ < disaster_until_; }
    void fire_day();                 // M47: fyrte hus kan ta fyr
    void sickness_day();             // M51: smitte, forløp, død og farsottens slutt
    void predator_base_from_valley();// M52: utgangstrykket fra dalen (ved start)
    int new_household(int x, int y);                 // M54
    void set_home(int household, const Building& b);
    bool inherit_house(Building& b, int household);  // M54: arv ved dødsfall
    float predator_guard(const Building& b) const;   // M52: budeie og ulvegrav (uten hunder)
    bool people_near(const Building& b, int reach) const;
    int predator_take(Building& b, bool bear);
    void fire_tick();                // M47: brannene vokser, sprer seg og brenner ned
    void ignite(int building);
    void burn_down(int building);
    int fire_water_tile(const Building& b) const;
    bool job_fight_fire(int id);
    void arrive_fire(int id);
    void finish_fire(int id);
    void fish_rack_day();            // M48: tørking og råte på hjellene
    bool job_hang_fish(int id);
    bool job_take_down_fish(int id);
    void arrive_fish_rack(int id);
    void release_fish_rack(const Job& j);
    void rebuild_fish_rack_reservations();   // M48: rack_in/rack_out fra jobbene (etter lasting)
    void kiln_tick();                // M49: mila som står ubemannet
    void tar_day();                  // M49: dag 0 – naustene smører båtene
    std::vector<Event> chronicle_;   // M50 (lagres, hashes ikke)
    std::vector<HistoryPoint> history_;   // v0.96: statistikken (lagres, hashes ikke)
    size_t chronicle_seen_ = 0;      // M50: hendelser i events_ som er sett (avledet)
    void chronicle_collect();        // M50: nye hendelser fra events_ til krøniken
    void chronicle_add(const Event& e);
    void name_farm(Building& b);     // M50: gårdsnavn når huset er ferdig
    bool fetch_to_mill(int id, Building& b, Good g, int room, int Building::*reserved);
    Pcg32 fire_rng_{0, kFireSeq};    // M47 (lagres, hashes; seedes i konstruktøren)
    Pcg32 sick_rng_{0, kSickSeq};    // M51 (lagres, hashes)
    std::vector<Sickness> sick_;     // M51: per person (lagres, hashes)
    int64_t epidemic_until_ = -1;    // M51: farsott til dette ticket
    int last_epidemic_year_ = -1000; // M51
    int64_t epidemic_check_day_ = -1;// M51: skipene en dag teller som ett besøk
    int epidemic_deaths_ = 0;        // M51: døde under farsotten som pågår
    Pcg32 bond_rng_{0, kBondSeq};    // M75 (lagres, hashes)
    void bond_add(int a, int b, int delta, uint8_t cause);
    void bond_drop(int a, int b);
    void bonds_forget(int id);       // den som er borte, forsvinner fra de andres forhold
    void bond_day();
    void bond_step(int64_t step);
    void bond_fade(int64_t step);
    void quarrel(const std::vector<int>& as, const std::vector<int>& bs);
    bool reconcile(int a, int b, float chance);
    void bonds_yule();
    void bonds_heir(int heir);       // søsken uten egen gard
    void bonds_fire_out(int building);
    void bonds_fire_spread(int from, int to);
    void bonds_funeral(int dead, const std::vector<int>& present);
    void bonds_mood(int id, std::vector<MoodPart>& out) const;
    int house_gap(int house_a, int house_b) const;
    std::vector<int> household_adults(int household) const;
    Pcg32 predator_rng_{0, kPredatorSeq};   // M52 (lagres, hashes)
    float wolf_pressure_ = 0, bear_pressure_ = 0, wolf_base_ = 0, bear_base_ = 0;   // M52 (lagres, hashes)
    int predator_taken_year_ = 0;    // M52: dyr tatt i år (lagres)
    uint8_t heir_rule_ = kHeirEldestChild;   // M54 (lagres, hashes)
    uint8_t holidays_on_ = kHolidayAll;      // M55 (lagres, hashes)
    uint8_t holiday_today_ = 0;              // M55: 0 ingen, ellers slag + 1 (lagres, hashes)
    int holiday_mood_ = 0, holiday_mood_hold_ = 0;   // M55: humøret fra høytiden og dagene det holdes (lagres, hashes)
    bool yule_ale_ = false, yule_poor_ = false;      // M55: juleølet er brygget / fattig jul i år (lagres)
    int feast_year_ = -1;                    // M55: året slåttegildet ble holdt (lagres)
    std::vector<FloatGroup> floating_;       // M56: stokker i elva (lagres, hashes)
    std::vector<Regrow> regrow_;             // v0.95: stubber og ungskog (lagres, hashes)
    std::vector<uint8_t> young_;             // v0.95: 1 = ungskog som ikke kan felles ennå (avledet av regrow_)
    void rebuild_young();
    bool regrow_ok(int tile) const;
    void add_stump(int tile, uint8_t old_object);     // et tre er felt eller ryddet
    void seed_regrowth_from_valley();                 // eldre lagringer: skogen som er borte, vokser til
    bool float_season_ = false;              // M56: fløtingstid i dag (lagres, hashes)
    bool float_forced_ = false, float_force_on_ = false;   // M56: testene styrer fløtingstida
    int float_arrived_ = 0, float_lost_ = 0; // M56: i denne fløtingstida (lagres)
    std::vector<int> float_recv_;            // M56: neste vannrute nedover (-1 ingen, -2 ut av dalen; avledet)
    bool ice_ = false, ice_unsafe_ = false, ice_warned_ = false;   // M57 (lagres, hashes)
    int ice_days_ = 0, cold_streak_ = 0, warm_streak_ = 0;         // M57 (lagres, hashes)
    Pcg32 ice_rng_{0, kIceSeq};              // M57 (lagres, hashes)
    Pcg32 look_rng_{0, kLookSeq};            // M58 (lagres, hashes)
    int fires_ = 0;                  // M47: bygg som brenner (avledet)
    bool goal_met(const Goal& g) const;
    std::string scenario_id_;        // M46 (lagres)
    std::vector<Goal> goals_;        // M46 (lagres, hashes)
    int daughters_sent_ = 0;         // M46: datterbygder grunnlagt fra denne (lagres, hashes)
    // M59 (alt lagres og hashes)
    EndMode ending_mode_ = EndMode::Endless;
    uint8_t ending_ack_ = 0;         // EndState spilleren valgte å spille videre etter
    int founder_count_ = 0;          // personene med id under dette er grunnleggerne
    int peak_alive_ = 0;
    int32_t family_ = -1;            // M77 (alt lagres og hashes): slektas første sted når kapitlet ikke er det første
    int64_t chapter_from_ = 0;       // tick da spilleren tok over
    int32_t chapter_people_ = 0, chapter_generations_ = 0;   // det som var her fra før, gir ikke poeng
    bool goal_scored(const Goal& g) const { return g.done >= 0 && (chapter_from_ == 0 || g.done > chapter_from_); }
    void mark_line(int id, Person& p, const std::vector<uint8_t>& line, const std::vector<uint8_t>& fam) const;
    int disaster_kind_ = -1;         // planlagt katastrofe (-1 ingen)
    int64_t disaster_tick_ = -1, disaster_struck_ = -1, disaster_until_ = -1;
    int famine_left_ = 0;            // uår som gjenstår
    std::vector<float> great_flood_zone() const;    // M59: vannstanden der storflommen når (NAN = tørt)
    std::vector<float> great_slide_zone() const;    // M59: treffsjansen der det store raset går (0 = ikke)
    void great_flood();
    int buildings_in_zone(const std::vector<float>& z, bool flood) const;
    void great_slide();
    std::vector<uint8_t> guarded_flood_cache_;      // M59: bare under great_flood
    Pcg32 disaster_rng_{0, kDisasterSeq};
    // M60–M61 (lagres, hashes)
    Grid<uint8_t> track_;                 // Track per rute
    Grid<uint16_t> wear_;                 // slitasje
    std::map<int, int32_t> road_plan_;    // planlagt vei: rute → tick arbeid igjen
    int32_t road_built_ = 0;              // ruter bygd siden sist melding
    float cart_wear_acc_ = 0.f, pack_wear_acc_ = 0.f;
    std::set<int> road_reserved_;         // avledet av jobbene
    std::vector<int> track_changes_;      // for visningen
    mutable GridI road_comp_;             // avledet: veinettene
    mutable bool road_comp_ok_ = false;
    // M62 (lagres, hashes)
    int32_t partner_land_ = -1, partner_sea_ = -1;   // tettstedet (TownLink::town), -1 = det nærmeste
    int32_t market_next_ = 0;             // dagnummer for neste tur
    std::map<int, int32_t> town_visits_;  // tettsted → dagnummer sist handlet
    // M63 (lagres; styringen hashes)
    std::vector<TownOrder> orders_;                  // v1.06 (lagres, hashes)
    int32_t next_order_ = 1, orders_done_ = 0;
    uint8_t rank_ = kRankNew;
    int32_t inn_guests_year_ = 0, inn_news_until_ = 0;
    Pcg32 order_rng_{0, kOrderSeq};
    void order_day();
    void answer_order(int id, bool accept);
    std::pair<int, float> deliver_orders(Space& room, const TownLink* l, const Hold& from);
    bool order_waiting(const TownLink& l) const;
    void rank_day();
    void inn_day();
    void fair_day();
    uint8_t steward_ = kStewardOff, steward_profile_ = kProfileFarming;
    std::vector<int32_t> steward_failed_;            // per byggtype: dagen det ikke var plass
    std::map<int, VillageMarket> village_markets_;   // tettsted (indeks i World::towns) → bygda der
    std::vector<VillageDeal> village_deals_;         // handel som ikke er ført over ennå
    int find_profile() const;
    void steward_day();
    bool steward_reach(int x, int y, int w, int h) const;
    bool steward_site(int type, int w, int h, const int* planned, int n_planned, std::array<int, 4>& at) const;
    void steward_staff(const Overview& ov, const Goods& stock, int day);
    void steward_road(bool busy);
    void steward_trade();
    void steward_partner(const VillageMarket& m);     // v1.05: tettstedet eller en annen bygd
    const VillageMarket* village_market(const TownLink& l) const;
    void note_deal(const TownLink* l, Good g, int n);
    int winter_days_ = -1;           // M46: dager med mat og ved på vinterdagen (bare under goals_day)
    void init_hazards();
    void init_explored();                             // M22: nærområdet kjent, resten ukjent
    void explore_cells(int cx, int cy, int r);        // M22: gjør cellene kjent; funn gir hendelser
    void prospect(const Building& b);                  // M33: ferdig skjerp leter etter skjulte forekomster
    bool job_explore(int id, Building& wp);
    int explore_tile(int cell, int region) const;     // framkommelig rute i cellen (nærmest midten), ellers -1
    int expedition_tile(int dir, int region) const;   // M37: rute ved dalkanten mot nabodalen, ellers -1
    bool job_expedition(int id, Building& wp);        // M37: langtur når dalen er utforsket
    void add_corpse(int person);                      // M23: fra kill
    void corpse_day();
    void graveyard_tick();                            // M23: legger ut gravplass når et lik venter og ingen har plass                                // M23: råte, jord, gravplass
    bool job_bury(int id);
    bool job_mourn(int id);
    void invite_mourners(int corpse);
    bool mourners_present(int corpse) const;
    void bury(int carrier, int corpse);
    bool mourning_relation(int dead, int other) const;
    int graveyard_place_tile(int type, int pass) const;   // øvre venstre hjørne (rute-indeks) eller -1
    int moved_in_year_ = 0, moved_out_year_ = 0;   // M16: nullstilles dag 0
    Weather weather_ = Weather::Dry;
    int dry_streak_ = 1, wet_streak_ = 0;
    float wetness_ = 0;
    float mean_precip_mm() const;                     // M73: snittet av en våt dag
    void snow_day(float mm);
    float swe_ = 0;       // M73: vannet i snøen, mm (lagres, hashes)
    float snow_cm_ = 0;   // v0.56: snødekke (lagres, hashes)
    std::deque<Weather> forced_weather_;   // bare for tester, lagres ikke
    Grid<uint8_t> objects_;
    Grid<uint8_t> explored_;         // M22: 1 = kjent celle
    std::vector<uint8_t> deposit_found_;   // M33: 1 = skjult forekomst funnet med skjerp (lagres, hashes)
    uint8_t neighbour_dirs_ = 0, neighbours_explored_ = 0;   // M37: bitsett per retning (lagres, hashes)
    uint8_t expedition_blocked_ = 0;   // M37: retninger uten vei til kanten (avledet, tømmes ved ny merking)
    std::unique_ptr<Founders> given_founders_;   // M38: nybyggerne til en datterbygd (bare før start)
    // M39: handel (lagres, hashes)
    std::array<uint8_t, kGoodCount> trade_mode_{};
    std::array<int32_t, kGoodCount> trade_level_ = {100, 200, 400, 50, 200, 100, 0, 100, 100, 50, 50, 20, 100, 30, 20, 30, 20,
                                                    12, 2, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 10, 4};   // M42: glass, ovn, slåmaskin
    float trade_credit_ = 0.f, trade_relation_ = 0.f;
    int32_t trade_visits_ = 0;
    // v0.99: solgt og kjøpt per vare, varer som kom med skip, penger inn og ut (kjøpmannen og hestene) – bare statistikk
    std::array<int64_t, kGoodCount> sold_{}, bought_{}, shipped_in_{};
    float trade_income_ = 0.f, trade_spent_ = 0.f;
    Policy policy_ = Policy::None;   // M40 (lagres, hashes)
    Policy policy2_ = Policy::None;  // M76 (lagres, hashes)
    // M76: saken som er reist, og virkningene fram til dagen case_until_ (alt lagres og hashes)
    int32_t case_kind_ = 0, case_choice_ = 0, case_a_ = -1, case_b_ = -1;
    std::array<int32_t, kCaseKinds> case_effect_{}, case_until_{}, case_raised_{};   // case_raised_ = året + 1 den sist ble reist
    std::vector<int> case_losers_;   // husstandene som tapte da spilleren gikk mot flertallet (stigende)
    int32_t case_losers_until_ = 0;
    int32_t case_house_ = -1, case_sibling_ = -1;        // huset bygda ga tømmer til, og hvem som skal ha det
    int32_t case_road_days_ = 0, case_road_town_ = -1;   // dagsverkene husstandene skylder veien
    bool case_road_only_ = false;    // bare dugnaden: laget går hjem når den er gjort
    bool case_rumour_ = false;
    bool debug_cases_ = false;
    std::vector<GrainLoan> loans_;
    Pcg32 case_rng_{0, kCaseSeq};
    int32_t horse_order_ = 0;        // M42: bestilte hester (lagres, hashes)
    bool rebased_ = false;           // feilliste: trær og veikart laget på nytt ved lasting (lagres ikke)
    int boat_trips_ = 0;          // M34: båtturer i alt (lagres, hashes)
    bool bank_found_ = false;     // M34: båtene har funnet fiskebanken
    int skrei_year_ = -1;         // M34: året skreien sist ble meldt
    bool far_from_farm(float x, float y) const;      // v1.05
    void remains_tick();
    std::vector<Corpse> corpses_;
    std::array<uint8_t, kWorkKinds> work_priority_{3, 2, 2, 2, 2, 2, 2, 2, 2};   // M24
    mutable int64_t hay_urgent_tick_ = -1;   // avledet: hay_urgent() regnes én gang per tick
    mutable bool hay_urgent_ = false;
    bool tools_on_ = false;        // M28 (lagres)
    bool fine_tools_ = false;      // M65 (lagres, hashes)
    float shoe_wear_acc_ = 0.f;    // M65 (lagres, hashes)
    bool clothes_on_ = false;      // M30 (lagres)
    float clothes_wear_acc_ = 0.f; // M30 (lagres)
    float tool_wear_acc_ = 0.f;    // M28: slitasje som ikke er blitt et helt jern ennå (lagres)    // M23: alle lik (også gravlagte og de som er blitt jord)
    std::vector<uint8_t> explore_blocked_;   // M22: celler uten vei hit (avledet, lagres ikke; tømmes ved ny merking)
    GridF cost_;
    GridI regions_;
    mutable GridI thaw_regions_;       // v0.98: områdene uten isen (avledet, mellomlagret; bare når isen ligger)
    mutable int thaw_home_ = -1;
    mutable bool thaw_valid_ = false;
    std::unique_ptr<Pathfinder> pf_;
    float min_cost_ = 1.f;           // laveste kost ved start (heuristikken i veisøket)
    std::vector<BuildingType> types_;
    std::vector<Building> buildings_;
    GridI occupied_;                 // bygg-id per rute, -1 = ledig
    std::vector<int> region_sizes_;
    std::vector<int> object_changes_;
    std::map<int, int> ground_;      // stokker på bakken
    std::vector<GoodType> goods_;
    std::array<int64_t, kGoodCount> produced_{}, consumed_{}, lost_{};
    std::vector<int> workplace_;     // per person: bygg-id eller -1
    std::vector<PersonLog> logs_;    // livshistorie per person (lagres, hashes ikke)
    std::vector<int> carry_prev_;    // avledet: hva hun bar forrige tick (for tellingen av båret)
    std::vector<Good> carry_good_prev_;
    void life(int id, LifeKind k, int a = -1);   // legger en hendelse i livshistorien
    void count_carry();                           // etter hvert tick: nye bører telles
    std::set<int> tree_reserved_;
    std::map<int, int> ground_reserved_;
    std::map<int, int64_t> unreachable_tiles_;  // rute → tick merket utløper
    Founders founders_;
    std::vector<Agent> agents_;
    std::deque<int> path_queue_;
    int active_search_ = -1;
    std::vector<Command> commands_;
    int64_t tick_ = 0;
    int ox_ = -1, oy_ = -1;
    int home_region_ = -1;           // bygdas område: bare nybyggere her merker mål «Kan ikke nås»
    float base_cold_ = 0;
    std::vector<Needs> needs_;
    std::vector<Event> events_;
    int last_day_ = 0;
    int births_year_ = 0, deaths_year_ = 0;  // M7: nullstilles dag 0
    int grain_spoiled_year_ = 0;              // M8: nullstilles dag 0
    int loose_cows_ = 0, loose_hungry_days_ = 0;   // M9: kyr uten fjøs, og deres sultedager
    int calves_year_ = 0, cows_died_year_ = 0;     // M9: nullstilles dag 0
    int hunt_meat_count_ = 0;                      // M35: kjøtt fra jakt i alt (hvert hide_per_meat-te gir skinn; lagres, hashes)
    // M6: egenskaper med virkning (indeks i traits.json, -1 om de mangler)
    int t_short_ = -1, t_frugal_ = -1, t_healthy_ = -1, t_strong_ = -1, t_handy_ = -1;
    int t_sickly_ = -1, t_enduring_ = -1;   // M32
    void carry_kin(int id, Person& p) const;
    bool heeds_high(int id) const { return !has_trait(id, t_stubborn_) || (day_number() + id) % 3 != 0; }   // SPEK-M72 0.3
    int t_stubborn_ = -1;                   // trassig
    int place_ = -1;                        // SPEK-M72: stedet på kontinentet (-1 = ikke satt)
    // M72 (lagres, hashes)
    friend struct Mingler;
    std::map<int, Neighbour> neighbours_;   // sted → forholdet
    std::vector<Departure> departures_;
    std::vector<Convoy> convoys_;
    std::vector<NeighbourAsk> asks_;
    std::vector<HelpPromise> promises_;
    int32_t next_ask_ = 1, ask_place_ = -1; // stedet spilleren vil be om hjelp (utføres ved neste møte)
    int32_t help_day_ = -100000, refugee_day_ = -100000, kin_day_ = -1;
    Pcg32 kin_rng_{0, kKinSeq};
    void emigrate(int household);           // ut av spillet, som før M72
    void depart_day();
    bool job_depart(int id);
    bool job_aid(int id);
    void arrive_aid(int id);
    void finish_aid(int id);
    void aid_leaves(int id, float extra_days);
    int free_houses() const;
    bool owns_house(int id) const;
};

// M72: møtet mellom bygdene, hver tiende dag på hovedtråden. Rekkefølgen i parties spiller ingen rolle (sorteres etter sted).
// Naboer: to bygder der minst én har den andre blant sine town_links, spillerens egne bygder med hverandre, og neighbours.
struct MingleParty {
    Settlement* s = nullptr;
    int place = -1, x = 0, y = 0;    // kontinentruta
    int town = -1;                   // indeks i World::towns (PC-styrte bygder)
    std::string name;
    bool player = false;
    std::vector<int> neighbours{};   // steder i tillegg til dem fra town_links
};
void mingle(std::vector<MingleParty>& parties);

// M38: skipsfart mellom to bygder med naust. ship_plan: varene som bør gå fra a til b (mat først, halve forskjellen
// i lager per innbygger); ship_between flytter dem og gir antallet.
std::vector<std::pair<Good, int>> ship_plan(const Settlement& a, const Settlement& b, int capacity, int min_amount);
void plan_ship(Settlement& from, const Settlement& to, int capacity, int min_amount);   // M73: åtte dager før avgang
int ship_between(Settlement& from, Settlement& to);

}  // namespace sots
