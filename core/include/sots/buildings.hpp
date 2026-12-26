// Song Of The Soil - bygg (M4): typer, tilstand og plasseringsregler.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "sots/goods.hpp"
#include "sots/grid.hpp"

namespace sots {

struct Valley;

// M25: byggevalg i planvinduet (bitsett); grunnmur = 1, så det gamle flagget «grunnmur» gjelder fortsatt
// M27: bordkledning (bord fra sagbruket) = 16
// M45: flere valg (bit 5–23); kOptUpgrade er typens egen oppgradering (navnet står i typen)
enum BuildOption : int {
    kOptFoundation = 1, kOptStone = 2, kOptFloors = 4, kOptManure = 8, kOptPlanks = 16,
    kOptCellar = 1 << 5, kOptRoof = 1 << 6, kOptFence = 1 << 7, kOptDrain = 1 << 8, kOptClear = 1 << 9,
    kOptHayloft = 1 << 10, kOptBarnBridge = 1 << 11, kOptQuick = 1 << 12, kOptGallery = 1 << 13,
    kOptFireplace = 1 << 14, kOptLoft = 1 << 15, kOptPrivy = 1 << 16, kOptUpgrade = 1 << 17, kOptCalving = 1 << 18,
    kOptManurePit = 1 << 19, kOptThreshing = 1 << 20, kOptDryingLoft = 1 << 21, kOptGrainRack = 1 << 22,
    kOptDecor = 1 << 23, kOptTar = 1 << 24   /* M49: tjærebredd tak */
};
constexpr int kOptAll = (1 << 25) - 1;
// v1.14.2: ønsker for selve plasseringen (sendes med valgene, lagres aldri i bygget)
constexpr int kPlaceJoin = 1 << 29;       // slå sammen med nabobygget også når åkeren blir større enn field_join_extra tillater
constexpr int kPlaceSeparate = 1 << 30;   // et eget bygg, selv om det kunne vært et påbygg
constexpr int kOptBasic = kOptFoundation | kOptStone | kOptFloors | kOptManure | kOptPlanks;
constexpr int kOptExtra = kOptAll & ~kOptBasic;   // lagres i Building::extra

// Fra game/data/buildings.json (sendt inn fra Godot); default_building_types() har samme verdier
// M35: dyrearten i et fjøs (kyr er de eneste som kan bli løse og gå til seters)
enum class Animal : uint8_t { Cow = 0, Sheep = 1, Goat = 2, Pig = 3, Horse = 4 };

struct BuildingType {
    std::string id, name;
    int w = 1, h = 1;
    int cost_timber = 0, work = 0, slots = 0;
    bool walkable = false;
    int radius = 0, capacity_per_tile = 0, housing = 0;   // capacity_per_tile i vektenheter (M5)
    // M5: åker (korn per rute = round(yield_per_tile × fertilitet), minst 1; stakken tar stack_capacity korn)
    bool field = false;
    int crop_days = 0, sow_ticks = 0, harvest_ticks = 0, yield_per_tile = 0, stack_capacity = 0;
    // M5: vedskjul (1 tømmer → firewood_per_timber ved på chop_ticks; timber_capacity tømmer inn)
    // og vedlager (vedskjulets stakk, husets ved)
    int firewood_per_timber = 0, chop_ticks = 0, timber_capacity = 0, firewood_capacity = 0;
    int beds = 0;                       // M6: senger i et hus (fødsler krever ledig seng)
    // M8: stein i byggekostnaden, lagre som bare tar visse varer (tom = alle) og svinn på korn,
    // steinbrudd (quarry_ticks arbeids-tick per stein ved rikhet 1; stakken tar stack_capacity stein)
    int cost_stone = 0;
    std::vector<Good> accepts;
    float spoil_factor = 1.f;
    bool quarry = false;
    int quarry_ticks = 0;
    Good quarry_good = Good::Stone;   // M28: malmgropa graver myrmalm
    // M9: slåtteng (åker uten såing, avlingen er høy) og fjøs (kyr, høy inn, ost i stakken på milk_ticks)
    bool meadow = false;
    int cows_capacity = 0, hay_capacity = 0, milk_ticks = 0;
    bool sheep = false;   // M31: sauefjøs – «kyrne» er sauer: lite høy, lam, ull i stakken i stedet for ost
    Animal animal = Animal::Cow;   // M35: dyrearten i fjøset (sheep == (animal == Sheep))
    Good stack_good() const { return animal == Animal::Sheep ? Good::Wool : Good::Cheese; }   // fjøsets stakk
    // M10: hesje (slått gras henges her og tørker; hay_capacity er plassen på hesja)
    bool hay_rack = false;
    // M12: seter (fjøs i utmarka uten høy: kyrne er der om sommeren, budeiene yster)
    bool seter = false;
    bool bridge = false;   // M13: bro – står på vann, ferdig bro kan gås på
    bool quay = false;     // M70: kai (en bro fra stranda og ut i havet) – dampskipet legger til ved den ytre enden
    bool fishery = false;  // M14: fiskebu – fiskerne fisker ved bua (fish_ticks per fisk ved fiskevann 1)
    int fish_ticks = 0;
    bool hunt = false;     // M29: jegerbu – en fiskebu som jakter vilt på land (elg og rein) og gir kjøtt
    Good catch_good() const { return hunt ? Good::Meat : Good::Fish; }
    bool explorer = false;            // M22: utforskerbu – arbeiderne leter etter ressurser
    int prospect = 0;                 // M33: skjerp – ferdig skjerp finner skjulte forekomster innen så mange ruter
    bool boat = false;                // M34: naust – en fiskebu ved sjøen med båt: fiskebank og skrei
    bool trade = false;               // M39: handelsbu ved sjøen – kjøpmannen fra nabolandet kommer hit
    bool church = false;              // M40: kirke – humør til dem som bor nær
    bool smithy = false;              // M45: smie – jernverktøyet slites halvparten så fort
    bool school = false;              // M45: skolestue – barn i nærheten blir flinke med hendene
    bool thing_hall = false;          // M45: tingstue – lovene får mer oppslutning
    bool well = false;                // M47: brønn – vann til slukking innen well_reach
    bool fish_rack = false;           // M48: hjell – fisk henges til tørrfisk
    int cost_planks = 0;              // M42: bord fra sagbruket (skalert med arealet som tømmeret)
    bool fine = false;                // M42: finere hus (våningshus): alltid bordkledd, humør «fint hus»
    // M26: vannkraft ved bekk med fall – mill_batch av mill_in blir mill_yield av mill_out på mill_ticks ved full kraft;
    // mill_in_capacity inne, stakken tar stack_capacity. Kvernhus: korn → mel; M27 sagbruk: tømmer → bord
    bool mill = false;
    int mill_ticks = 0, mill_batch = 0, mill_yield = 0, mill_in_capacity = 0;
    Good mill_in = Good::Grain, mill_out = Good::Flour;
    bool mill_alt = false;          // M31: tar også mill_in2 (vevstua: ull) når mill_in mangler
    Good mill_in2 = Good::Grain;
    bool mill_alt3 = false;         // M35: tar også mill_in3 (vevstua: skinn) når de to andre mangler
    Good mill_in3 = Good::Grain;
    bool mill_water = true;   // M28: blesterovnen har ikke vasshjul (står hvor som helst, går om vinteren)
    bool mill_two = false;            // M65: smia lager mill_out eller mill_out2 (Building::mill_out_good er den hun lager nå)
    Good mill_out2 = Good::Grain;
    Good mill_extra = Good::Timber;   // M49: tilleggsvare per batch (blesterovnen: kull), mill_extra_n stk.
    int mill_extra_n = 0;
    bool mill_tended = false;         // M49: kolmila – brenningen må passes, ellers går halve batchen tapt
    bool pine = false;                // M49: tjærebrenneri – krever furuskog rundt
    bool inn = false;                 // v1.06: gjestgiveri – reisende betaler for kost og losji
    int min_rank = 0;                 // v1.06: først når bygda er blitt så stor (SettlementRank)
    bool healer = false;              // M51: urtebu – syke innen healer_reach blir raskere og mildere syke
    bool wolf_trap = false;           // M52: ulvegrav – verner dyr på beite innen wolf_trap_reach
    bool retire_house = false;        // M54: kårstue – bare for kårfolk
    bool floats = false;              // M56: hogsten kan fløte tømmeret
    bool boom = false;                // M56: lense – fanger fløtingstømmer i elva ved siden av
    bool graveyard = false;           // M23: gravplass – én grav per rute
    bool auto_place = false;          // M23: plasseres bare av bygda selv (ikke i byggemenyen, kan ikke rives)
    int guard = 0, guard_reach = 0;   // M19: voll – 1 verner mot flom, 2 mot skred, innen guard_reach ruter
    // M11: grenser for byggets størrelse (0 = fast, lik w/h); bygget kan snus (bredde og dybde byttes)
    int min_w = 0, max_w = 0, min_h = 0, max_h = 0;
    int options = -1;   // M25: valg som kan tas (bitsett BuildOption); -1 = bare grunnmur (om foundation_ok)

    int lo_w() const { return min_w > 0 ? min_w : w; }
    int hi_w() const { return max_w > 0 ? max_w : w; }
    int lo_h() const { return min_h > 0 ? min_h : h; }
    int hi_h() const { return max_h > 0 ? max_h : h; }
    bool size_ok(int bw, int bh) const {
        auto fits = [&](int a, int b) { return a >= lo_w() && a <= hi_w() && b >= lo_h() && b <= hi_h(); };
        // Standardstørrelsen (også dreid) er alltid lov, selv om grensene ikke dekker den
        if ((bw == w && bh == h) || (bw == h && bh == w)) return true;
        return fits(bw, bh) || fits(bh, bw);
    }

    // Tomt med vegger (v0.68): åker, eng og linåker kan ha hvilken som helst sammenhengende form; bygg med tak
    // og valgfri størrelse kan være rektangel, L eller T; resten bare rektangel
    enum Shape : int { kShapeRect = 0, kShapeRoof = 1, kShapeFree = 2 };
    int shape() const {
        if (field) return kShapeFree;
        const bool sized = lo_w() != hi_w() || lo_h() != hi_h();
        if (sized && !walkable && !bridge && !hay_rack && guard == 0 && !auto_place) return kShapeRoof;
        return kShapeRect;
    }

    // M11: grunnmur kan velges for tømmerbygg uten stein (ikke hesje eller åker); steinbygg har den alltid
    bool foundation_ok() const { return cost_timber > 0 && cost_stone == 0 && !hay_rack && !field; }
    // M25: valgene typen tilbyr (grunnmur bare for tømmerbygg uten stein, steinvegger bare for bygg med tømmer)
    // M45: bygg med tak av tømmer (tak, pynt), og «rask byggemåte» for alt som krever arbeid
    bool roofed() const { return cost_timber > 0 && !walkable && !field && !bridge && guard == 0 && !hay_rack; }
    int allowed_options() const {
        int o = options < 0 ? kOptFoundation : options & kOptAll;
        if (!foundation_ok()) o &= ~kOptFoundation;
        if (cost_timber <= 0) o &= ~(kOptStone | kOptPlanks);
        if (housing <= 0) o &= ~(kOptCellar | kOptGallery | kOptFireplace | kOptLoft | kOptPrivy);
        if (!field) o &= ~(kOptFence | kOptDrain | kOptClear | kOptGrainRack);
        if (meadow || field_crop != Good::Grain) o &= ~kOptGrainRack;
        if (upgrade.empty()) o &= ~kOptUpgrade;
        if (!(o & kOptManure)) o &= ~kOptManurePit;
        if (roofed()) o |= kOptRoof | kOptDecor | kOptTar;   // M49: tjærebredd for trebygg med tak
        else o &= ~(kOptRoof | kOptDecor | kOptTar);
        if (work > 0) o |= kOptQuick;
        return o;
    }
    bool turf_roof = false;     // M45: typens vanlige tak er torv (ellers spon); valget kOptRoof gir det andre
    std::string upgrade;        // M45: navnet på typens oppgradering (tom = ingen), f.eks. «Ysteri»
    int upgrade_timber = 0, upgrade_stone = 0, upgrade_planks = 0, upgrade_work = 0;   // og hva den koster
    // M45: hva oppgraderingen gir (1 = ingenting): fart (mill), utbytte (mill), arbeidsplasser, melk, kirkas rekkevidde,
    // ved per tømmer i tillegg
    float upgrade_speed = 1, upgrade_yield = 1, upgrade_slots = 1, upgrade_milk = 1, upgrade_reach = 1;
    int upgrade_firewood = 0;

    Good field_crop = Good::Grain;   // M30: linåkeren gir lin
    Good crop_good() const { return meadow ? Good::Grass : field_crop; }   // M10: slått gras er gras

    bool takes(Good g) const {
        if (g == Good::Grass) return false;   // M10: rått gras lagres aldri
        if (accepts.empty()) return true;
        for (Good a : accepts)
            if (a == g) return true;
        return false;
    }
};

// lager, tommerhogst, tommerhus, aker, vedskjul, steinbrudd, kornlave, stabbur, slatteng, fjos, hesje
const std::vector<BuildingType>& default_building_types();

enum class FieldTile : uint8_t { Fallow = 0, Sown = 1, Ripe = 2, None = 3 };   // M5: brakk, sådd, moden; utenfor tomta

// v0.68: rutene i fotavtrykket som hører til tomta, rad for rad (1 = med); tom = hele rektangelet
using TileMask = std::vector<uint8_t>;
struct TileRect { int x = 0, y = 0, w = 0, h = 0; };   // relativt til fotavtrykkets hjørne

int mask_area(int w, int h, const TileMask& mask);
bool mask_has(int w, int h, const TileMask& mask, int dx, int dy);   // ruta (dx, dy) i fotavtrykket er med
TileMask normalize_mask(int w, int h, const TileMask& mask);           // helt rektangel → tom
// Takdelene til et bygg: én (rektangel) eller to (L eller T: en fløy som ligger inntil og innenfor siden på
// hoveddelen, minst 2×2); tom liste = formen kan ikke ha tak
std::vector<TileRect> roof_parts(int w, int h, const TileMask& mask);
// 0 = lov; 1 = masken har feil størrelse, 2 = en kant av fotavtrykket er tom, 3 = ikke sammenhengende,
// 4 = bare rektangel for denne typen, 5 = bare rektangel, L eller T (taket)
int shape_problem(const BuildingType& t, int w, int h, const TileMask& mask);

enum class BuildingState : uint8_t { Site = 0, Done = 1, Removed = 2 };  // M7: revet (id beholdes)

// M74: veksten på en åker. De fire første kan vokse (eller hvile); Rotate og Own er bare valg (Own = det byggtypen gir)
enum CropKind : uint8_t { kCropGrain, kCropPotato, kCropFlax, kCropFallow, kCropRotate, kCropOwn };
uint8_t crop_of_good(Good g);

struct Building {
    int id = -1, type = -1, x = 0, y = 0;  // (x, y) = øvre venstre hjørne
    int w = 0, h = 0;                       // M11: byggets eget fotavtrykk (valgt ved plassering)
    bool foundation = false;                // M11: grunnmur av stein (valgt, eller alltid for steinbygg)
    BuildingState state = BuildingState::Site;
    int timber_delivered = 0, timber_reserved = 0;          // byggetomt
    int stone_delivered = 0, stone_reserved = 0;            // M8: byggetomt
    // M8: steinbrudd: stein i stakken, reservert for bæring, stein under arbeid, og rikhet (fast fra plassering)
    int stone_stack = 0, stone_stack_reserved = 0, quarry_reserved = 0;
    float quarry_richness = 0;
    // M14: fiskebu: fisk i stakken, reservert for bæring, fisk under fangst; fiskevann og hav (fast fra plassering)
    int fish_stack = 0, fish_stack_reserved = 0, fish_reserved = 0;
    float fish_richness = 0;
    bool fish_sea = false;
    float game_base = 0;   // M29: jegerbua: viltet området gir (fish_richness er det som er igjen)
    float spoil_acc = 0;                                    // M8: påbegynt kornsvinn (lager og åkerstakk)
    // M26: kvernhus: korn inne (og på vei inn), omganger under maling, mel i stakken (og reservert for bæring),
    // vannkraft (fast fra plassering)
    int mill_in_stock = 0, mill_in_reserved = 0, grind_reserved = 0, mill_stack = 0, mill_stack_reserved = 0;
    Good mill_out_good = Good::Flour;  // M65: varen som lages og ligger i stakken (typens mill_out, eller mill_out2)
    Good mill_in_good = Good::Grain;   // M31: varen som er inne (typens mill_in, eller mill_in2)
    float mill_power = 0;
    int work_done = 0;
    int workers_wanted = 0;
    std::vector<int> workers;                               // person-id
    Goods stock{}, stock_reserved_out{};                    // lager: varer, og stk. reservert for henting
    int stock_reserved_in = 0;                              // lager: vektenheter reservert for levering
    int household = -1;                                     // hus: hovedhusstanden
    std::vector<int> lodgers;                               // M21: innerster (husstander) i tillegg
    std::vector<int> graves;                                // M23: gravplass: gravlagte (person-id) i rekkefølge
    int graves_reserved = 0;                                // M23: graver bærere er på vei til
    int64_t unreachable_until = -1;
    // M5: åker (per rute, rad for rad i fotavtrykket)
    std::vector<FieldTile> field;
    std::vector<int16_t> sow_day;
    std::vector<uint8_t> reserved_tile;                     // 1 = en arbeider sår eller høster her
    int frost_day = 0;                                      // dagen frosten tar det som står igjen
    int grain_stack = 0, stack_reserved = 0;                // korn i stakken, og reservert for bæring
    // M5: ved (vedskjulets stakk eller husets ved) og tømmer inn til vedskjulet
    int firewood = 0, firewood_reserved_in = 0, firewood_reserved_out = 0;
    int timber_in = 0, timber_reserved_in = 0, chop_reserved = 0;
    float burn_acc = 0;                                     // hus: påbegynt ved
    int64_t last_burn_tick = -1;
    // M9: fjøs – kyr, høy (inne, og reservert på vei inn), påbegynt høy og melk, melk klar til ysting (og under
    // ysting), ost i stakken (og reservert for bæring), dager i strekk kyrne har sultet
    int cows = 0, hay = 0, hay_reserved_in = 0;
    float hay_acc = 0, milk_acc = 0;
    float thresh_acc = 0;   // M45: treskelåve – brøkdelen av kornet som er tresket om vinteren
    float fire = 0;         // M47: brann, 0 = ingen, 1 = nedbrent
    int fire_ticks = 0;     // M47: hvor lenge det har brent
    int fire_water = -1;    // M47: ruta folk henter vann ved (-1 = ikke vann i nærheten: granbar)
    int rack_fish = 0;      // M48: fisk på hjellen
    float rack_dry = 0;     // M48: tørkedager (snitt for fisken som henger)
    // M73: last ved handelsbua, kaia og naustet, utenfor stock: kommet, men ikke båret bort / skal ut
    Goods cargo_in{}, cargo_out{};
    Goods cargo_in_reserved{}, cargo_out_reserved{}, cargo_coming{};   // på vei bort / tilbake / hit (avledet, regnes om ved lasting)
    int rack_in = 0, rack_out = 0;   // M48: fisk på vei opp / reservert til nedtaking (avledet, regnes om ved lasting)
    int mill_extra_stock = 0, mill_extra_reserved = 0;   // M49: kull inne i blesterovnen (og på vei)
    int kiln_left = 0;              // M49: tick igjen av en avbrutt brenning i mila
    int64_t kiln_idle_from = -1;    // M49: mila brenner uten kølbrenner siden (-1 = nei)
    int tar = 0, tar_reserved = 0;  // M49: tjære smurt på taket (og på vei)
    bool boat_tarred = false;       // M49: naustets båter er tjærebredd i år
    float boat_acc = 0;             // M49: brøkdelen av fangsten (tjærebredde båter tar 20 % mer)
    int farm_name = -1;             // M50: gårdsnavn = slag × 16 + indeks (-1 = ikke et hus)
    int farm_prefix = 0;            // M50: 0 ingen, 1 Øvre, 2 Nedre, 3 Søndre, 4 Nordre, 5 Vestre, 6 Østre
    // v0.86: ombygging – valgbitene som legges til, materialene (tømmer, stein, bord) som trengs, er levert og er
    // på vei, arbeidsøktene (én per enhet materiale), arbeidet i alt (tick), øktene som er gjort og som pågår
    bool float_logs = false;   // M56: hogsten fløter tømmeret i fløtingstida (lagres, hashes)
    int refit = 0;
    int refit_need[3] = {0, 0, 0}, refit_got[3] = {0, 0, 0}, refit_reserved[3] = {0, 0, 0};
    int refit_units = 0, refit_work = 0, refit_done = 0, refit_working = 0;
    int milk_ready = 0, milk_reserved = 0, cheese_stack = 0, cheese_stack_reserved = 0, hungry_days = 0;
    // M10: hesje – gras på hesja er hay (og hay_reserved_in på vei), hay_reserved_out reservert for å bæres inn,
    // tørrhet 0–1, påbegynt råte, og om råten i denne regnperioden er meldt
    int hay_reserved_out = 0;
    float dryness = 0, rot_acc = 0;
    bool rot_reported = false;
    // M11: tilstand 0–1 (1 når bygget blir ferdig), under vedlikehold (fra repair_at til 1), stokker på vei eller
    // under arbeid, og om varselet er gitt
    float condition = 1.f;
    bool repairing = false;
    int repair_reserved = 0;
    bool decay_warned = false;
    float grazed = 0;                       // M12: slåtteng: andel av årets gras som kyrne hjemme har beitet
    // M25: valgene fra planvinduet, møkk i fjøsets kjeller (og reservert for bæring, og påbegynt), og gjødsling
    // på åker og slåtteng i år (og på vei)
    bool stone_walls = false, manure_cellar = false;
    bool planks = false;                                    // M27: bordkledd (ikke sammen med steinvegger)
    int planks_delivered = 0, planks_reserved = 0;          // M27: byggetomt
    int glass = 0, glass_reserved = 0;                      // M42: glassruter satt inn (og på vei)
    bool stove = false;                                     // M42: vedovn satt inn
    int stove_reserved = 0;
    int floors = 1;
    int manure = 0, manure_reserved = 0;
    float manure_acc = 0;
    int fertilized = 0, fertilize_reserved = 0;
    // M74: jorda på åkeren, veksten i år, valget (CropKind), fjorårets vekst og hvor mange år på rad, og året veksten ble valgt
    float soil = 1.f;
    uint8_t crop = 0, crop_plan = 5 /* kCropOwn */, crop_last = 255;
    int crop_years = 0, crop_year = -1;
    int harvested = 0;                                      // ruter høstet i år
    bool soil_told = false;
    Good stack_good = Good::Grain;                          // varen i åkerens stakk (kan være fjorårets vekst)
    TileMask mask;                                          // v0.68: tomtas form (tom = hele rektangelet)
    int extra = 0;                                          // M45: de nye valgene (bitsett, kOptExtra)
    bool opt(int o) const { return (extra & o) != 0; }
    int extends = -1;                                       // v0.69: påbygg til dette bygget (slås sammen når ferdig)
    bool merged = false;                                    // v0.69: påbygget er slått sammen (state Removed)
    bool covers(int xx, int yy) const {
        return xx >= x && yy >= y && xx < x + w && yy < y + h && mask_has(w, h, mask, xx - x, yy - y);
    }
    int area() const { return mask_area(w, h, mask); }
    int options() const {
        return (foundation ? kOptFoundation : 0) | (stone_walls ? kOptStone : 0) | (floors > 1 ? kOptFloors : 0) |
               (manure_cellar ? kOptManure : 0) | (planks ? kOptPlanks : 0) | extra;
    }
};

struct Building;
// v0.69: fotavtrykket til bygget b sammen med en ny tomt (x, y, w, h, mask) → (ux, uy, uw, uh, um)
void union_footprint(const Building& b, int x, int y, int w, int h, const TileMask* mask, int& ux, int& uy,
                     int& uw, int& uh, TileMask& um);

// Plasseringsregel: innenfor kartet, framkommelig, ikke vann/elv, ingen steinblokk, helning <= max_slope,
// ingen overlapp (occupied: bygg-id per rute eller -1), hele fotavtrykket i ett område >= min_region.
// Trær er lov (de ryddes før bygging).
bool placement_ok(const Valley& v, const Grid<uint8_t>& objects, const GridI& occupied, const GridI& regions,
                  const std::vector<int>& region_sizes, int min_region, float max_slope,
                  const BuildingType& t, int x, int y, int w, int h, int home_region = -1,
                  const TileMask* mask = nullptr);

}  // namespace sots
