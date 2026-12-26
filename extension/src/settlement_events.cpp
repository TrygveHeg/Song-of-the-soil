// SotsSettlement – hendelsene og krøniken som engelsk tekst
#include "settlement_shared.h"

namespace godot {

// v1.15: bygget hendelsen gjelder (Event::a), eller -1 – for «Show me» i meldingsvinduet
static int event_building(const sots::Event& e) {
    using K = sots::EventKind;
    switch (e.kind) {
        case K::FrostLoss: case K::NoFirewood: case K::Calves: case K::CowDied: case K::HayRotted: case K::HayLost:
        case K::BuildingDecaying: case K::BuildingCollapsed: case K::CowsToSeter: case K::CowsHome: case K::CowBought:
        case K::GraveyardMade: case K::ProspectEmpty: case K::SkreiArrived: case K::Sheared: case K::Extended:
        case K::FireStarted: case K::FireOut: case K::BurnedDown: case K::FishRotted: case K::KilnRuined:
        case K::FarmTaken: case K::Refitted: case K::CargoLanded: case K::SoilTired: return e.a;
        default: return -1;
    }
}

Array SotsSettlement::get_chronicle() const {
    Array out;
    if (!ready()) return out;
    for (const sots::Event& e : sim_->chronicle()) {
        Dictionary d;
        d["tick"] = e.tick;
        d["year"] = static_cast<int>(e.tick / sots::kTicksPerYear) + 1;
        d["day"] = static_cast<int>(e.tick % sots::kTicksPerYear * 365 / sots::kTicksPerYear) + 1;
        d["kind"] = static_cast<int>(e.kind);
        d["a"] = e.a;
        d["b"] = e.b;
        if (e.kind == sots::EventKind::RoadOutDone) d["name"] = town_name_of(*sim_, e.a);   // M73
        if (e.kind >= sots::EventKind::MarriedIn && e.kind <= sots::EventKind::LeftForNeighbour) d["name"] = place_name(e.b);   // M72
        if (e.kind >= sots::EventKind::HelpAsked && e.kind <= sots::EventKind::HelpRefused) d["name"] = place_name(e.a);
        if (e.kind == sots::EventKind::HandedOver) d["name"] = place_name(e.a);   // M77
        out.push_back(d);
    }
    return out;
}

Array SotsSettlement::take_events() {
    Array out;
    if (!ready()) return out;
    auto animal_of = [&](int id) {   // M31, M35: dyrearten i fjøset hendelsen gjelder (0 = ku)
        return id >= 0 && id < static_cast<int>(sim_->buildings().size())
                   ? static_cast<int>(sim_->building_types()[sim_->buildings()[id].type].animal) : 0;
    };
    for (const sots::Event& e : sim_->take_events()) {
        String text;
        switch (e.kind) {
            case sots::EventKind::Death: {
                const sots::Person& p = sim_->people()[e.a];
                if (sim_->missing(e.a)) { text = gstr(p.first_name + " " + p.patronym) + String::utf8(" never came home and is missing"); break; }   // v1.05
                text = gstr(p.first_name + " " + p.patronym) + String::utf8(" died of ") + String::utf8(kDeathCauses[e.b]);
                break;
            }
            case sots::EventKind::FrostLoss:
                text = String("The frost took ") + String::num_int64(e.b) + String::utf8(" tiles at ") + building_label(e.a);
                break;
            case sots::EventKind::NoFirewood: text = building_label(e.a) + " is out of firewood"; break;
            case sots::EventKind::NewSeason: text = String::utf8(kSeasonEvents[e.a]); break;
            case sots::EventKind::Birth: {
                const sots::Person& c = sim_->people()[e.b];
                text = gstr(sim_->people()[e.a].first_name) + String::utf8(" had ") +
                       (c.sex == sots::Sex::Male ? String::utf8("a son: ") : String("a daughter: ")) + gstr(c.first_name);
                break;
            }
            case sots::EventKind::Marriage:
                text = gstr(sim_->people()[e.a].first_name) + " and " + gstr(sim_->people()[e.b].first_name) +
                       " have married";
                break;
            case sots::EventKind::Calves:
                text = e.b == 1 ? String::utf8(kYoungOne[animal_of(e.a)]) + String::utf8(" was born in ") + building_label(e.a)
                                : String::num_int64(e.b) + String::utf8(kYoungMany[animal_of(e.a)]) + String::utf8(" were born in ") +
                                      building_label(e.a);   // M31, M35
                break;
            case sots::EventKind::CowDied:
                text = e.a >= 0 ? String::utf8(kAnimalOne[animal_of(e.a)]).substr(0, 1).to_upper() + String::utf8(kAnimalOne[animal_of(e.a)]).substr(1) + String::utf8(" starved in ") + building_label(e.a)
                                : String::utf8("A cow without a cowshed starved");
                break;
            case sots::EventKind::HayRotted:   // M10
                text = String::utf8("The rain has rotted ") + String::num_int64(e.b) + String::utf8(" hay on ") + building_label(e.a);
                break;
            case sots::EventKind::HayLost:
                text = String::num_int64(e.b) + String::utf8(" grass did not dry before winter") +
                       (e.a >= 0 ? String::utf8(" (") + building_label(e.a) + ")" : String());
                break;
            case sots::EventKind::BuildingDecaying: text = building_label(e.a) + String::utf8(" is falling into disrepair"); break;   // M11
            case sots::EventKind::BuildingCollapsed: text = building_label(e.a) + String::utf8(" has collapsed"); break;
            case sots::EventKind::CowsToSeter:   // M12
                text = String::utf8("Up to the seter: ") + String::num_int64(e.b) + String::utf8(e.b == 1 ? " cow to " : " cows to ") + building_label(e.a);
                break;
            case sots::EventKind::CowsHome:
                text = String::utf8("Home from the seter: ") + String::num_int64(e.b) + String::utf8(e.b == 1 ? " cow home from " : " cows home from ") + building_label(e.a);
                break;
            case sots::EventKind::Emigrated:   // M16
            case sots::EventKind::Immigrated: {
                const sots::Person& p = sim_->people()[e.a];
                text = gstr(p.first_name + " " + p.patronym);
                if (e.b > 1) text += String::utf8(" and the household (") + String::num_int64(e.b) + ")";
                text += String::utf8(e.kind == sots::EventKind::Emigrated ? " moved away from the settlement" : " moved to the settlement");
                break;
            }
            case sots::EventKind::SpringFlood:   // M17
            case sots::EventKind::RainFlood:
            case sots::EventKind::StormSurge: {   // M36
                text = String::utf8(e.kind == sots::EventKind::SpringFlood ? "Spring flood"
                                    : e.kind == sots::EventKind::StormSurge ? "Storm surge" : "Flood after the rain");
                if (e.a == 0 && e.b == 0) text += String::utf8(" – no damage in the settlement");
                else text += String::utf8(": ") + String::num_int64(e.a) + String::utf8(" buildings damaged, ") +
                             String::num_int64(e.b) + String::utf8(" field tiles lost");
                break;
            }
            case sots::EventKind::Discovery: {   // M22
                const auto& deps = sim_->valley().deposits;
                if (e.a >= 0 && e.a < static_cast<int>(deps.size())) {
                    const sots::DepositSite& dp = deps[e.a];
                    text = String::utf8(dp.hidden ? "The test pit found " : "The explorer found ") +   // M33
                           String::utf8(sots::deposit_names()[dp.type].c_str()).to_lower() +
                           String::utf8(" (richness ") + String::num_int64(std::lround(dp.richness * 100)) + String::utf8(" %)");
                } else {
                    text = String::utf8("The explorer found a deposit");
                }
                break;
            }
            case sots::EventKind::Funeral: {   // M23
                const sots::Person& p = sim_->people()[e.a];
                text = gstr(p.first_name + " " + p.patronym) + String::utf8(" was buried");
                text += e.b == 0 ? String::utf8(" with no mourners") : e.b == 1 ? String::utf8(" (1 mourner)")
                                 : String::utf8(" (") + String::num_int64(e.b) + String::utf8(" mourners)");
                break;
            }
            case sots::EventKind::OrderOffered:   // M66
                text = town_name_of(*sim_, e.a) + String::utf8(" asks for ") + gstr(sim_->goods()[e.b].name).to_lower() +
                       String::utf8(" – answer in the Trade window");
                break;
            case sots::EventKind::OrderDone:
                text = String::utf8("The order from ") + (e.a < 0 ? String("the merchant") : town_name_of(*sim_, e.a)) + String::utf8(" is delivered: %d coins in all") % Array::make(e.b);
                break;
            case sots::EventKind::OrderFailed:
                text = String::utf8("Too late: ") + town_name_of(*sim_, e.a) + String::utf8(" did not get the ") + gstr(sim_->goods()[e.b].name).to_lower() +
                       String::utf8(" it ordered. Relations suffer.");
                break;
            case sots::EventKind::RankReached:   // M67
                text = String::utf8("The settlement has grown: it is now a ") + String(sots::rank_name(e.a)).to_lower();
                break;
            case sots::EventKind::CargoLanded:   // M73
                text = String::num_int64(e.b) + String::utf8(e.b == 1 ? " item was put ashore at " : " goods were put ashore at ") +
                       building_label(e.a) + String::utf8(" and must be carried to a store");
                break;
            case sots::EventKind::RoadOutDone:   // M73
                text = String::utf8("The road to ") + town_name_of(*sim_, e.a) + String::utf8(" is finished: %d km") % Array::make(e.b);
                break;
            case sots::EventKind::AnimalsCame: {   // M73
                const int n = std::abs(e.b), k = std::clamp(e.a, 0, 4);
                const String what = n == 1 ? String::utf8(kAnimalOne[k]) : String::num_int64(n) + " " + String::utf8(kAnimalMany[k]);
                text = e.b > 0 ? String::utf8("The drover brought ") + what
                               : String::utf8("The drover took ") + what + String::utf8(" away again: no room, or too little grain to pay");
                break;
            }
            case sots::EventKind::MarriedIn: case sots::EventKind::MarriedOut:   // M72
            case sots::EventKind::NeighboursCame: case sots::EventKind::LeftForNeighbour: {
                const sots::Person& p = sim_->people()[e.a];
                const String who = gstr(p.first_name + " " + p.patronym);
                if (e.b == sim_->place()) text = who + String(" has come home again: no one lived there any more");
                else if (e.kind == sots::EventKind::MarriedIn) text = who + String(" came from ") + place_name(e.b) + " to marry here";
                else if (e.kind == sots::EventKind::MarriedOut) text = who + String(" left to marry in ") + place_name(e.b);
                else if (e.kind == sots::EventKind::NeighboursCame) text = String("The household of ") + who + " moved here from " + place_name(e.b);
                else text = String("The household of ") + who + " moved to " + place_name(e.b);
                break;
            }
            case sots::EventKind::HelpAsked:
                text = place_name(e.a) + (static_cast<sots::Good>(e.b) == sots::Good::Firewood ? String(" is short of firewood") : String(" is short of food")) +
                       " and asks for help. Answer in the trade window";
                break;
            case sots::EventKind::RefugeesAsk:
                text = String::num_int64(e.b) + (e.b == 1 ? String(" person from ") : String(" people from ")) + place_name(e.a) +
                       (e.b == 1 ? String(" asks") : String(" ask")) + " to live here. Answer in the trade window";
                break;
            case sots::EventKind::HelpGiven: text = String::num_int64(e.b) + String(" goods are promised to ") + place_name(e.a) + ". People will carry them there"; break;
            case sots::EventKind::HelpCame: text = String("Help came from ") + place_name(e.a) + ": " + String::num_int64(e.b) + " goods"; break;
            case sots::EventKind::Quarrel: case sots::EventKind::Reconciled: {   // M75
                const auto& pp = sim_->people();
                const sots::Person& pa = pp[std::clamp(e.a, 0, get_person_count() - 1)];
                const sots::Person& pb = pp[std::clamp(e.b, 0, get_person_count() - 1)];
                text = gstr(pa.first_name + " " + pa.patronym) + String(" and ") + gstr(pb.first_name + " " + pb.patronym) +
                       String(e.kind == sots::EventKind::Quarrel ? " have quarrelled" : " have made peace");
                break;
            }
            case sots::EventKind::CaseRaised:   // M76
                text = String("The yearly assembly asks: ") + gstr(case_texts().question[std::clamp(e.a, 0, sots::kCaseKinds - 1)]) +
                       String::utf8(" Choose under «Assembly» before day ") + String::num_int64(sim_->params().ting_day + 1) + ", or the households vote";
                break;
            case sots::EventKind::CaseDecided:
                text = String("The assembly has decided: ") + gstr(case_texts().done[std::clamp(e.a, 0, sots::kCaseKinds - 1)][std::clamp(e.b, 0, 2)]);
                break;
            case sots::EventKind::HandedOver:   // M77
                text = e.b == 1 ? (e.a >= 0 ? String("The family from ") + place_name(e.a) + " has taken charge here" : String("The family has taken charge here"))
                                : String("The family has moved on to ") + place_name(e.a) + ". A headman leads the settlement now";
                break;
            case sots::EventKind::SoilTired:   // M74
                text = String("The soil is tired at ") + building_label(e.a) + " (" + String::num_int64(e.b) + " %). Let it lie fallow, change the crop or spread manure";
                break;
            case sots::EventKind::HelpRefused: text = place_name(e.a) + String(" cannot or will not help"); break;
            case sots::EventKind::HeavyWaiting: {   // M73
                String where = String::utf8("out in the valley");   // et lass som ble satt igjen
                for (const sots::Building& b : sim_->buildings())
                    if (b.cargo_in[e.a] > 0) where = String::utf8("at the ") + gstr(sim_->building_types()[b.type].name).to_lower();
                const String thing = gstr(sim_->goods()[e.a].name).to_lower();
                text = String::utf8("The ") + thing + (thing.ends_with("s") ? String(" are ") : String(" is ")) + where +
                       String::utf8(", but cannot be taken to a store: ") + heavy_reason(e.b);
                break;
            }
            case sots::EventKind::FairHeld:
                text = e.a > 0 ? String::utf8("The autumn fair: %d goods sold for %d coins") % Array::make(e.a, e.b)
                               : String::utf8("The autumn fair was held, but there was nothing to sell");
                break;
            case sots::EventKind::RemainsFound: {   // v1.05
                const sots::Person& p = sim_->people()[e.a];
                const sots::Person& f = sim_->people()[e.b];
                text = gstr(f.first_name + " " + f.patronym) + String::utf8(" came upon the remains of ") + gstr(p.first_name + " " + p.patronym) +
                       String::utf8(" and is bringing them home");
                break;
            }
            case sots::EventKind::CorpseRotting: {
                const sots::Person& p = sim_->people()[e.a];
                text = String::utf8("The body of ") + gstr(p.first_name + " " + p.patronym) +
                       String::utf8(" lies unburied and is rotting");
                break;
            }
            case sots::EventKind::CorpseDust: {
                const sots::Person& p = sim_->people()[e.a];
                text = String::utf8("The body of ") + gstr(p.first_name + " " + p.patronym) + String::utf8(" has returned to the earth");
                break;
            }
            case sots::EventKind::ToolsOn:   // M28
                text = String::utf8("The settlement has iron tools – work goes faster");
                break;
            case sots::EventKind::ToolsOff:
                text = String::utf8("The iron is used up – the tools are worn out");
                break;
            case sots::EventKind::ClothesOn:   // M30
                text = String::utf8("The settlement has clothes – people get cold more slowly");
                break;
            case sots::EventKind::ClothesOff:
                text = String::utf8("The clothes are worn out – weave more from flax or wool");
                break;
            case sots::EventKind::DepositHint: {   // M33
                const auto& deps = sim_->valley().deposits;
                text = String::utf8("The explorer saw signs of ") +
                       (e.a >= 0 && e.a < static_cast<int>(deps.size())
                            ? String::utf8(sots::deposit_names()[deps[e.a].type].c_str()).to_lower()
                            : String::utf8("something")) +
                       String::utf8(" underground – dig a test pit there to find it");
                break;
            }
            case sots::EventKind::Slaughtered:   // M35
                text = String::utf8("Autumn slaughter: ") + String::num_int64(e.a) + String::utf8(e.a == 1 ? " animal gave " : " animals gave ") +
                       String::num_int64(e.b) + String::utf8(" meat");
                break;
            case sots::EventKind::PolicySet:   // M40
                text = String::utf8("New settlement law: ") + String::utf8(sots::policy_name(static_cast<sots::Policy>(e.a)));
                break;
            case sots::EventKind::TingHeld:
                text = String::utf8("The assembly kept the law on ") + String::utf8(sots::policy_name(static_cast<sots::Policy>(e.a))) +
                       String::utf8(" (") + String::num_int64(e.b) + String::utf8(" % in favour)");
                break;
            case sots::EventKind::PolicyRepealed:
                text = String::utf8("The assembly repealed the law on ") + String::utf8(sots::policy_name(static_cast<sots::Policy>(e.a))) +
                       String::utf8(" (only ") + String::num_int64(e.b) + String::utf8(" % in favour)");
                break;
            case sots::EventKind::FireStarted:   // M47
                text = String::utf8("Fire! ") + building_label(e.a) + String::utf8(" is burning – everyone nearby fetches water");
                break;
            case sots::EventKind::FireOut:
                text = String::utf8("The fire in ") + building_label(e.a) + String::utf8(" is out");
                break;
            case sots::EventKind::BurnedDown:
                text = building_label(e.a) + String::utf8(" burned down") +
                       (e.b > 0 ? String::utf8(" – ") + String::num_int64(e.b) + String::utf8(" died") : String());
                break;
            case sots::EventKind::PredatorAttack: {   // M52
                static const char* kOne[] = {"cow", "sheep", "goat", "pig", "horse"};
                static const char* kMany[] = {"cows", "sheep", "goats", "pigs", "horses"};
                const int animal = std::clamp(e.a / 2, 0, 4);
                text = String::utf8(e.a % 2 ? "A bear" : "Wolves") + String::utf8(" took ") + String::num_int64(e.b) +
                       String::utf8(" ") + String::utf8(e.b == 1 ? kOne[animal] : kMany[animal]);
                break;
            }
            case sots::EventKind::HolidayStarted: {   // M55
                static const char* kText[] = {"Yule has come – seven days of rest, ale and good food",
                                              "Midsummer – a bonfire by the water and a day off",
                                              "The hay is in – a haymaking feast and a day off"};
                text = String::utf8(kText[std::clamp(e.a, 0, 2)]);
                break;
            }
            case sots::EventKind::PoorHoliday:
                text = String::utf8("A poor Yule – not enough grain for the ale or food for the winter");
                break;
            case sots::EventKind::Disaster: {   // M59
                static const char* kText[] = {
                    "The Great Sickness has come to the valley – it spreads fast and it kills",
                    "The Great Flood – the water rises over the valley floor",
                    "The Great Slide – the mountainside comes down",
                    "The Years Without Summer – the spring never comes",
                    "The Great Fire – the houses are burning"};
                text = String::utf8(kText[std::clamp(e.a, 0, sots::kDisasterKinds - 1)]);
                break;
            }
            case sots::EventKind::RoadDone:   // M61
                text = String::utf8("The road is finished (%d tiles)") % Array::make(e.a);
                break;
            case sots::EventKind::MarketTrip: {   // M62
                const int k = sim_->trade_partner(false);
                text = String::utf8("Back from ") + (k >= 0 ? gstr(sim_->town_links()[k].info.name) : String("town")) +
                       String::utf8(": %d goods sold and %d bought") % Array::make(e.a, e.b);
                break;
            }
            case sots::EventKind::IceSafe:   // M57
                text = String::utf8("The ice is safe now – the lakes and bogs are winter roads");
                break;
            case sots::EventKind::IceBreaking:
                text = e.a <= 0 ? String::utf8("The ice is breaking up – keep off the lakes")
                                : String::utf8("The ice will break up in about %d days – it is unsafe already") % Array::make(e.a);
                break;
            case sots::EventKind::FloatingDone:   // M56
                text = String::utf8("The log driving is over: %d logs reached the boom, %d were lost") % Array::make(e.a, e.b);
                break;
            case sots::EventKind::Refitted:   // v0.86
                text = String::utf8("Finished improving ") + building_label(e.a);
                break;
            case sots::EventKind::FarmTaken: {   // M54
                const sots::Person& p = sim_->people()[std::clamp(e.b, 0, get_person_count() - 1)];
                text = gstr(p.first_name + " " + p.patronym) + String::utf8(" took over ") + building_label(e.a) +
                       String::utf8(" – the old folk have retired");
                break;
            }
            case sots::EventKind::PredatorKilled:
                text = e.a == 1 ? String::utf8("The hunters felled a bear – hides and meat to the stores")
                                : String::utf8("The hunters shot a wolf");
                break;
            case sots::EventKind::EpidemicStarted:   // M51
                text = String::utf8("An epidemic has come with the strangers – keep the sick apart and bury the dead");
                break;
            case sots::EventKind::EpidemicEnded:
                text = String::utf8("The epidemic is over") +
                       (e.a > 0 ? String::utf8(" – ") + String::num_int64(e.a) + String::utf8(" died of it") : String());
                break;
            case sots::EventKind::KilnRuined:   // M49
                text = String::utf8("Nobody tended ") + building_label(e.a) +
                       String::utf8(" – half the charcoal burned to ash");
                break;
            case sots::EventKind::FishRotted:   // M48
                text = String::num_int64(e.b) + String::utf8(" fish on ") + building_label(e.a) +
                       String::utf8(" rotted – it was not dry before summer");
                break;
            case sots::EventKind::GoalReached:   // M46
                if (e.a >= 0 && e.a < static_cast<int>(sim_->goals().size())) {
                    const String id = String::utf8(sim_->goals()[e.a].id.c_str());
                    text = String::utf8("Goal reached: ") + String(goal_names_.get(id, id));
                }
                break;
            case sots::EventKind::Extended:   // v0.69
                text = String::utf8("The extension is finished: ") + building_label(e.a) + String::utf8(" is larger now");
                break;
            case sots::EventKind::HorsesCame:   // M42
                text = String::utf8("The merchant brought ") + String::num_int64(e.a) +
                       String::utf8(e.a == 1 ? " horse" : " horses") + String::utf8(" (") + String::num_int64(e.b) +
                       String::utf8(" coins)");
                break;
            case sots::EventKind::MerchantCame:   // M39
                text = (sim_->trade_partner(true) >= 0   // M62: dampskipet fra havnebyen
                            ? String::utf8("The steamship from ") + gstr(sim_->town_links()[sim_->trade_partner(true)].info.name)
                            : String::utf8("The merchant from the neighbouring land")) + String::utf8(" was here: bought ") + String::num_int64(e.a) +
                       String::utf8(" goods and sold ") + String::num_int64(e.b) + String::utf8(" (relations ") +
                       String::num_int64(std::lround(sim_->trade_relation())) + ")";
                break;
            case sots::EventKind::SettlersLeft:   // M38
                text = String::num_int64(e.a) + String::utf8(" settlers left to found a daughter settlement");
                break;
            case sots::EventKind::ShipArrived:
                text = String::utf8("The ship brought ") + String::num_int64(e.b) + " " + good_name(e.a).to_lower();
                break;
            case sots::EventKind::ShipSent:
                text = String::utf8("The ship took ") + String::num_int64(e.b) + " " + good_name(e.a).to_lower() + String::utf8(" to another settlement");
                break;
            case sots::EventKind::NeighbourExplored: {   // M37
                const sots::Person& p = sim_->people()[e.b];
                text = gstr(p.first_name + " " + p.patronym) + String::utf8(" is back from the neighbouring valley to the ") +
                       String::utf8(kDirNames[e.a & 7]) + String::utf8(" – that valley is now explored");
                break;
            }
            case sots::EventKind::BankFound:   // M34
                text = String::utf8("The boats found a fishing bank off the coast (quality ") + String::num_int64(e.a) +
                       String::utf8(" %) – more fish per trip");
                break;
            case sots::EventKind::SkreiArrived:   // M34
                text = String::utf8("The skrei cod have come! The boats from ") + building_label(e.a) + String::utf8(" will catch plenty until spring");
                break;
            case sots::EventKind::ProspectEmpty:   // M33
                text = String::utf8("The test pit found nothing");
                break;
            case sots::EventKind::Sheared:   // M31
                text = String::utf8("The sheep in ") + building_label(e.a) + String::utf8(" have been sheared: ") + String::num_int64(e.b) + " wool";
                break;
            case sots::EventKind::GraveyardMade:
                text = String::utf8("The settlement laid out ") + building_label(e.a).to_lower();
                break;
            case sots::EventKind::CowBought:   // M21
                text = String::utf8("Bought ") + String::utf8(kAnimalOne[animal_of(e.a)]) + String::utf8(" for ") + building_label(e.a) + String::utf8(" for ") +
                       String::num_int64(e.b) + String::utf8(" grain");
                break;
            case sots::EventKind::YearOmen:   // M18
                text = String::utf8(e.a == 0 ? "An early spring – it looks like a good year"
                                             : "Spring comes late – it looks like a bad year");
                break;
            case sots::EventKind::Avalanche:
            case sots::EventKind::Landslide:   // M36
            case sots::EventKind::Rockfall:
                text = String::utf8(e.kind == sots::EventKind::Landslide ? "Landslide" : e.kind == sots::EventKind::Rockfall ? "Rockfall" : "Avalanche");
                if (e.a == 0 && e.b == 0) text += String::utf8(" – no damage in the settlement");
                else text += String::utf8(": ") + String::num_int64(e.a) + String::utf8(" buildings taken, ") + String::num_int64(e.b) + String::utf8(" killed");
                break;
        }
        Dictionary d;
        d["tick"] = e.tick;
        d["kind"] = static_cast<int>(e.kind);
        d["text"] = text;
        PackedInt32Array who;   // M58: de hendelsen gjelder, for portrettene i loggen
        switch (e.kind) {
            case sots::EventKind::Death: who.push_back(e.a); break;
            case sots::EventKind::RemainsFound: who.push_back(e.a); who.push_back(e.b); break;
            case sots::EventKind::Quarrel: case sots::EventKind::Reconciled:   // M75
            case sots::EventKind::Birth: case sots::EventKind::Marriage: who.push_back(e.a); who.push_back(e.b); break;
            case sots::EventKind::NeighbourExplored: case sots::EventKind::FarmTaken: who.push_back(e.b); break;
            case sots::EventKind::Emigrated: case sots::EventKind::Immigrated: who.push_back(e.a); break;
            case sots::EventKind::MarriedIn: case sots::EventKind::MarriedOut: case sots::EventKind::NeighboursCame:   // M72
            case sots::EventKind::LeftForNeighbour: who.push_back(e.a); break;
            default: break;
        }
        d["people"] = who;
        d["a"] = e.a;   // v1.15: det forklaringen og «Show me» trenger
        d["b"] = e.b;
        const int bid = event_building(e);
        if (bid >= 0 && bid < static_cast<int>(sim_->buildings().size())) {
            const sots::Building& b = sim_->buildings()[bid];
            d["building"] = bid;
            d["pos"] = Vector2(b.x + b.w * 0.5f, b.y + b.h * 0.5f);
        } else if ((e.kind == sots::EventKind::Discovery || e.kind == sots::EventKind::DepositHint) && e.a >= 0 &&
                   e.a < static_cast<int>(sim_->valley().deposits.size())) {
            const sots::DepositSite& dp = sim_->valley().deposits[e.a];
            d["pos"] = Vector2(dp.x + 0.5f, dp.y + 0.5f);
        }
        out.push_back(d);
    }
    return out;
}

}  // namespace godot
