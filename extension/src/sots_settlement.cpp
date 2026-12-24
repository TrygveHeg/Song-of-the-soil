#include "sots_settlement.h"

#include "town_dict.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/core/class_db.hpp>

#include "sots/world.hpp"   // M32: regionnavn for genfrekvensene

namespace godot {

namespace {
// M25/M45: navnene på byggevalgene i buildings.json
int option_bit(const String& n) {
    static const char* names[] = {"grunnmur", "stein", "etasjer", "mokkakjeller", "bord", "kjeller", "tak", "steingjerde",
                                  "grofting", "steinrydding", "hoyloft", "lavebro", "rask", "svalgang", "peis", "kove",
                                  "utedo", "oppgradering", "kalving", "gjodselkum", "treske", "torkeloft", "kornhesje", "pynt", "tjaerebredd"};
    for (int k = 0; k < 25; ++k)
        if (n == names[k]) return 1 << k;
    return 0;
}
}  // namespace

namespace {
std::string utf8(const String& s) { return s.utf8().get_data(); }
String gstr(const std::string& s) { return String::utf8(s.c_str()); }
const char* kStateNames[] = {"idle", "waiting for a path", "walking", "working", "dead"};
const char* kSeasonNames[] = {"spring", "summer", "autumn", "winter"};
const int kSeasonStart[] = {0, 60, 150, 210};
const char* kSeasonEvents[] = {"Spring has come", "Summer has come", "Autumn has come", "Winter has come"};
// M37: nabodalenes retninger (som kNeighbourDx/Dy)
const char* kDirNames[] = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
const char* kDeathCauses[] = {"", "hunger", "cold", "hunger and cold", "old age", "moved away", "avalanche", "landslide", "rockfall", "fire", "sickness", "drowning"};   // M57: gjennom isen   // M36, M47   // M16: flyttet, M17: snøskred
const char* kGoodKeys[] = {"tommer", "ved", "korn", "stein", "hoy", "ost", "gras", "fisk", "mel", "bord", "myrmalm", "jern", "kjott", "lin", "klaer", "ull", "skinn", "glass", "ovn", "slamaskin", "poteter", "torrfisk", "kull", "tjaere", "hund", "vogn", "klovsal", "hesterive", "stalplog", "treskeverk", "redskap", "hestesko"};
// M35: dyreartene (sots::Animal): nøkkel, entall, flertall, unge (entall/flertall), bygg
const char* kAnimalKeys[] = {"ku", "sau", "geit", "gris", "hest"};
const char* kAnimalOne[] = {"a cow", "a sheep", "a goat", "a pig", "a horse"};
const char* kAnimalMany[] = {"cows", "sheep", "goats", "pigs", "horses"};
const char* kYoungOne[] = {"A calf", "A lamb", "A kid", "A piglet", "A foal"};
const char* kYoungMany[] = {" calves", " lambs", " kids", " piglets", " foals"};
const char* kBarnNames[] = {"The cowshed", "The sheep shed", "The goat shed", "The pigsty", "The stable"};
static_assert(sizeof(kGoodKeys) / sizeof(kGoodKeys[0]) == sots::kGoodCount, "én nøkkel per vare");
// Varselgrenser for varsellinja og fargene: sulten/fryser før helsen faller
constexpr float kHungryAt = 0.9f, kFreezingAt = 0.25f;

int read_int(const Dictionary& d, const char* key, int def) { return d.get(key, def); }
}  // namespace

void SotsSettlement::_bind_methods() {
    ClassDB::bind_method(D_METHOD("start", "valley", "x", "y", "data", "seed"), &SotsSettlement::start);
    ClassDB::bind_method(D_METHOD("save_state"), &SotsSettlement::save_state);
    ClassDB::bind_method(D_METHOD("load_state", "valley", "data", "bytes"), &SotsSettlement::load_state);
    ClassDB::bind_method(D_METHOD("get_load_error"), &SotsSettlement::get_load_error);
    ClassDB::bind_method(D_METHOD("step", "n"), &SotsSettlement::step);
    ClassDB::bind_method(D_METHOD("get_tick"), &SotsSettlement::get_tick);
    ClassDB::bind_method(D_METHOD("get_calendar"), &SotsSettlement::get_calendar);
    ClassDB::bind_method(D_METHOD("get_origin"), &SotsSettlement::get_origin);
    ClassDB::bind_method(D_METHOD("get_person_count"), &SotsSettlement::get_person_count);
    ClassDB::bind_method(D_METHOD("get_positions"), &SotsSettlement::get_positions);
    ClassDB::bind_method(D_METHOD("get_states"), &SotsSettlement::get_states);
    ClassDB::bind_method(D_METHOD("get_job_kinds"), &SotsSettlement::get_job_kinds);   // M41
    ClassDB::bind_method(D_METHOD("get_sexes"), &SotsSettlement::get_sexes);
    ClassDB::bind_method(D_METHOD("get_ages"), &SotsSettlement::get_ages);
    ClassDB::bind_method(D_METHOD("get_person", "id"), &SotsSettlement::get_person);
    ClassDB::bind_method(D_METHOD("get_mood_reasons", "id"), &SotsSettlement::get_mood_reasons);
    ClassDB::bind_method(D_METHOD("get_family_tree", "id"), &SotsSettlement::get_family_tree);
    ClassDB::bind_method(D_METHOD("get_look", "id"), &SotsSettlement::get_look);
    ClassDB::bind_method(D_METHOD("debug_mark", "id", "marks"), &SotsSettlement::debug_mark);
    ClassDB::bind_method(D_METHOD("describe_look", "id"), &SotsSettlement::describe_look);
    ClassDB::bind_method(D_METHOD("get_look_at_age", "id", "age"), &SotsSettlement::get_look_at_age);
    ClassDB::bind_method(D_METHOD("get_person_at", "x", "y", "radius"), &SotsSettlement::get_person_at);
    ClassDB::bind_method(D_METHOD("get_path", "id"), &SotsSettlement::get_path);
    ClassDB::bind_method(D_METHOD("get_object_image"), &SotsSettlement::get_object_image);
    ClassDB::bind_method(D_METHOD("command_all_go", "x", "y"), &SotsSettlement::command_all_go);
    ClassDB::bind_method(D_METHOD("get_building_types"), &SotsSettlement::get_building_types);
    ClassDB::bind_method(D_METHOD("can_place", "type_id", "x", "y", "w", "h", "mask"), &SotsSettlement::can_place, DEFVAL(-1), DEFVAL(-1),
                         DEFVAL(PackedByteArray()));
    ClassDB::bind_method(D_METHOD("place_building", "type_id", "x", "y", "w", "h", "options", "mask"), &SotsSettlement::place_building,
                         DEFVAL(-1), DEFVAL(-1), DEFVAL(0), DEFVAL(PackedByteArray()));
    ClassDB::bind_method(D_METHOD("get_build_cost", "type_id", "w", "h", "options", "mask"), &SotsSettlement::get_build_cost,
                         DEFVAL(PackedByteArray()));
    ClassDB::bind_method(D_METHOD("get_roof_parts", "w", "h", "mask"), &SotsSettlement::get_roof_parts);
    ClassDB::bind_method(D_METHOD("is_type_available", "type_id"), &SotsSettlement::is_type_available);
    ClassDB::bind_method(D_METHOD("get_unavailable_options", "type_id"), &SotsSettlement::get_unavailable_options);
    ClassDB::bind_method(D_METHOD("get_extension_target", "type_id", "x", "y", "w", "h", "mask"), &SotsSettlement::get_extension_target,
                         DEFVAL(PackedByteArray()));
    ClassDB::bind_method(D_METHOD("get_hazard", "x", "y", "w", "h"), &SotsSettlement::get_hazard);
    ClassDB::bind_method(D_METHOD("get_explored_image"), &SotsSettlement::get_explored_image);
    ClassDB::bind_method(D_METHOD("get_explore_cell"), &SotsSettlement::get_explore_cell);
    ClassDB::bind_method(D_METHOD("set_neighbour_dirs", "mask"), &SotsSettlement::set_neighbour_dirs);   // M37
    ClassDB::bind_method(D_METHOD("get_neighbour_dirs"), &SotsSettlement::get_neighbour_dirs);
    ClassDB::bind_method(D_METHOD("get_neighbours_explored"), &SotsSettlement::get_neighbours_explored);
    ClassDB::bind_method(D_METHOD("found_daughter", "valley", "x", "y", "data", "seed", "mother", "by_sea", "family"), &SotsSettlement::found_daughter, DEFVAL(true), DEFVAL(-1));   // M38
    ClassDB::bind_method(D_METHOD("get_daughter_reason", "known_by_land", "by_sea"), &SotsSettlement::get_daughter_reason);
    ClassDB::bind_method(D_METHOD("ship_to", "other"), &SotsSettlement::ship_to);
    ClassDB::bind_method(D_METHOD("debug_set_drover_days", "days"), &SotsSettlement::debug_set_drover_days);
    ClassDB::bind_method(D_METHOD("plan_ship", "other"), &SotsSettlement::plan_ship);   // M73
    ClassDB::bind_method(D_METHOD("get_ship_plan_days"), &SotsSettlement::get_ship_plan_days);
    ClassDB::bind_method(D_METHOD("get_drover"), &SotsSettlement::get_drover);
    ClassDB::bind_method(D_METHOD("has_harbour"), &SotsSettlement::has_harbour);
    ClassDB::bind_method(D_METHOD("get_ship_every_days"), &SotsSettlement::get_ship_every_days);
    ClassDB::bind_method(D_METHOD("is_explored", "x", "y"), &SotsSettlement::is_explored);
    ClassDB::bind_method(D_METHOD("get_known_deposits"), &SotsSettlement::get_known_deposits);
    ClassDB::bind_method(D_METHOD("get_deposit_hints"), &SotsSettlement::get_deposit_hints);   // M33
    ClassDB::bind_method(D_METHOD("get_year"), &SotsSettlement::get_year);
    ClassDB::bind_method(D_METHOD("set_workers", "building_id", "n"), &SotsSettlement::set_workers);
    ClassDB::bind_method(D_METHOD("get_buildings"), &SotsSettlement::get_buildings);
    ClassDB::bind_method(D_METHOD("get_building_at", "x", "y"), &SotsSettlement::get_building_at);
    ClassDB::bind_method(D_METHOD("get_ground_items"), &SotsSettlement::get_ground_items);
    ClassDB::bind_method(D_METHOD("get_stock_total"), &SotsSettlement::get_stock_total);
    ClassDB::bind_method(D_METHOD("get_carrying"), &SotsSettlement::get_carrying);
    ClassDB::bind_method(D_METHOD("take_object_changes"), &SotsSettlement::take_object_changes);
    ClassDB::bind_method(D_METHOD("get_object", "index"), &SotsSettlement::get_object);
    ClassDB::bind_method(D_METHOD("get_history"), &SotsSettlement::get_history);
    ClassDB::bind_method(D_METHOD("get_stock_totals"), &SotsSettlement::get_stock_totals);
    ClassDB::bind_method(D_METHOD("get_carrying_goods"), &SotsSettlement::get_carrying_goods);
    ClassDB::bind_method(D_METHOD("get_needs"), &SotsSettlement::get_needs);
    ClassDB::bind_method(D_METHOD("get_alive_count"), &SotsSettlement::get_alive_count);
    ClassDB::bind_method(D_METHOD("is_game_over"), &SotsSettlement::is_game_over);
    ClassDB::bind_method(D_METHOD("take_events"), &SotsSettlement::take_events);
    ClassDB::bind_method(D_METHOD("get_place_reason", "type_id", "x", "y", "w", "h", "mask"), &SotsSettlement::get_place_reason, DEFVAL(-1),
                         DEFVAL(-1), DEFVAL(PackedByteArray()));
    ClassDB::bind_method(D_METHOD("demolish", "building_id"), &SotsSettlement::demolish);
    ClassDB::bind_method(D_METHOD("get_demolish_reason", "building_id"), &SotsSettlement::get_demolish_reason);
    ClassDB::bind_method(D_METHOD("buy_cow", "building_id"), &SotsSettlement::buy_cow);   // M21
    ClassDB::bind_method(D_METHOD("get_buy_cow_reason", "building_id"), &SotsSettlement::get_buy_cow_reason);
    ClassDB::bind_method(D_METHOD("get_refit_options", "building_id"), &SotsSettlement::get_refit_options);   // v0.86
    ClassDB::bind_method(D_METHOD("refit", "building_id", "bits"), &SotsSettlement::refit);
    ClassDB::bind_method(D_METHOD("cancel_refit", "building_id"), &SotsSettlement::cancel_refit);
    ClassDB::bind_method(D_METHOD("get_overview"), &SotsSettlement::get_overview);
    ClassDB::bind_method(D_METHOD("get_corpses"), &SotsSettlement::get_corpses);   // M23
    ClassDB::bind_method(D_METHOD("debug_bond", "a", "b", "delta", "cause"), &SotsSettlement::debug_bond);
    ClassDB::bind_method(D_METHOD("debug_reconcile", "a", "b"), &SotsSettlement::debug_reconcile);
    ClassDB::bind_method(D_METHOD("debug_kill", "id"), &SotsSettlement::debug_kill);
    ClassDB::bind_method(D_METHOD("debug_finish_building", "id"), &SotsSettlement::debug_finish_building);
    ClassDB::bind_method(D_METHOD("debug_ignite", "id"), &SotsSettlement::debug_ignite);   // M47
    ClassDB::bind_method(D_METHOD("debug_make_sick", "id", "kind", "days", "severity"), &SotsSettlement::debug_make_sick);   // M51
    ClassDB::bind_method(D_METHOD("debug_set_fish_rack", "id", "fish", "dry"), &SotsSettlement::debug_set_fish_rack);   // M48
    ClassDB::bind_method(D_METHOD("debug_set_neighbours_explored", "mask"), &SotsSettlement::debug_set_neighbours_explored);   // M37
    ClassDB::bind_method(D_METHOD("get_work_priorities"), &SotsSettlement::get_work_priorities);   // M24
    ClassDB::bind_method(D_METHOD("get_trade"), &SotsSettlement::get_trade);   // M39
    ClassDB::bind_method(D_METHOD("get_case"), &SotsSettlement::get_case);   // M76
    ClassDB::bind_static_method("SotsSettlement", D_METHOD("case_id", "kind"), &SotsSettlement::case_id);
    ClassDB::bind_method(D_METHOD("get_case_effects"), &SotsSettlement::get_case_effects);
    ClassDB::bind_method(D_METHOD("get_loans"), &SotsSettlement::get_loans);
    ClassDB::bind_method(D_METHOD("decide_case", "choice"), &SotsSettlement::decide_case);
    ClassDB::bind_method(D_METHOD("debug_raise_case", "kind", "a", "b"), &SotsSettlement::debug_raise_case);
    ClassDB::bind_method(D_METHOD("debug_cases_in_villages"), &SotsSettlement::debug_cases_in_villages);
    ClassDB::bind_method(D_METHOD("debug_decide_case"), &SotsSettlement::debug_decide_case);
    ClassDB::bind_method(D_METHOD("get_politics"), &SotsSettlement::get_politics);   // M40
    ClassDB::bind_method(D_METHOD("get_predators"), &SotsSettlement::get_predators);   // M52
    ClassDB::bind_method(D_METHOD("debug_set_predators", "wolf", "bear"), &SotsSettlement::debug_set_predators);
    ClassDB::bind_method(D_METHOD("get_goals"), &SotsSettlement::get_goals);   // M46
    ClassDB::bind_method(D_METHOD("get_chronicle"), &SotsSettlement::get_chronicle);   // M50
    ClassDB::bind_method(D_METHOD("get_roster"), &SotsSettlement::get_roster);
    ClassDB::bind_method(D_METHOD("farm_name_of", "building"), &SotsSettlement::farm_name_of);
    ClassDB::bind_method(D_METHOD("get_scenario_id"), &SotsSettlement::get_scenario_id);
    ClassDB::bind_method(D_METHOD("set_policy", "policy"), &SotsSettlement::set_policy);
    ClassDB::bind_method(D_METHOD("set_heir_rule", "rule"), &SotsSettlement::set_heir_rule);
    ClassDB::bind_method(D_METHOD("get_holidays"), &SotsSettlement::get_holidays);   // M55
    ClassDB::bind_method(D_METHOD("set_holidays_on", "bits"), &SotsSettlement::set_holidays_on);
    ClassDB::bind_method(D_METHOD("get_track_image"), &SotsSettlement::get_track_image);   // M60
    ClassDB::bind_method(D_METHOD("take_track_changes"), &SotsSettlement::take_track_changes);
    ClassDB::bind_method(D_METHOD("get_track", "x", "y"), &SotsSettlement::get_track);
    ClassDB::bind_method(D_METHOD("get_road_route", "ax", "ay", "bx", "by"), &SotsSettlement::get_road_route);   // M61
    ClassDB::bind_method(D_METHOD("get_road_work", "tiles"), &SotsSettlement::get_road_work);
    ClassDB::bind_method(D_METHOD("build_road", "tiles"), &SotsSettlement::build_road);
    ClassDB::bind_method(D_METHOD("remove_road", "x", "y", "w", "h"), &SotsSettlement::remove_road);
    ClassDB::bind_method(D_METHOD("get_road_plan"), &SotsSettlement::get_road_plan);
    ClassDB::bind_method(D_METHOD("get_vehicles"), &SotsSettlement::get_vehicles);
    ClassDB::bind_method(D_METHOD("get_dropped"), &SotsSettlement::get_dropped);
    ClassDB::bind_method(D_METHOD("update_links", "world", "x", "y"), &SotsSettlement::update_links);
    ClassDB::bind_method(D_METHOD("order_road_out", "world", "x", "y", "town", "crew"), &SotsSettlement::order_road_out);
    ClassDB::bind_method(D_METHOD("stop_road_out"), &SotsSettlement::stop_road_out);
    ClassDB::bind_method(D_METHOD("take_built_road"), &SotsSettlement::take_built_road);
    ClassDB::bind_method(D_METHOD("wants_road_out"), &SotsSettlement::wants_road_out);
    ClassDB::bind_method(D_METHOD("get_road_out"), &SotsSettlement::get_road_out);
    ClassDB::bind_method(D_METHOD("get_heavy_reason", "bits"), &SotsSettlement::get_heavy_reason);
    ClassDB::bind_method(D_METHOD("get_road_break", "sea", "missing"), &SotsSettlement::get_road_break);
    ClassDB::bind_method(D_METHOD("get_near_roads"), &SotsSettlement::get_near_roads);
    ClassDB::bind_method(D_METHOD("debug_add_cargo", "building", "good", "n", "out"), &SotsSettlement::debug_add_cargo);
    ClassDB::bind_method(D_METHOD("found_village", "valley", "data", "seed"), &SotsSettlement::found_village);   // M63
    ClassDB::bind_method(D_METHOD("set_steward", "mode"), &SotsSettlement::set_steward);
    ClassDB::bind_method(D_METHOD("set_place", "place"), &SotsSettlement::set_place);
    ClassDB::bind_static_method("SotsSettlement", D_METHOD("mingle", "parties"), &SotsSettlement::mingle);   // M72
    ClassDB::bind_method(D_METHOD("get_neighbours"), &SotsSettlement::get_neighbours);
    ClassDB::bind_method(D_METHOD("get_asks"), &SotsSettlement::get_asks);
    ClassDB::bind_method(D_METHOD("answer_ask", "id", "accept"), &SotsSettlement::answer_ask);
    ClassDB::bind_method(D_METHOD("ask_help", "place"), &SotsSettlement::ask_help);
    ClassDB::bind_method(D_METHOD("get_help_need"), &SotsSettlement::get_help_need);
    ClassDB::bind_method(D_METHOD("count_from", "place"), &SotsSettlement::count_from);
    ClassDB::bind_method(D_METHOD("change_goodwill", "place", "d"), &SotsSettlement::change_goodwill);
    ClassDB::bind_method(D_METHOD("debug_move_to", "other", "min_people"), &SotsSettlement::debug_move_to);
    ClassDB::bind_method(D_METHOD("debug_ask", "place", "refugees", "amount"), &SotsSettlement::debug_ask);
    ClassDB::bind_method(D_METHOD("get_place"), &SotsSettlement::get_place);
    ClassDB::bind_method(D_METHOD("get_steward"), &SotsSettlement::get_steward);
    ClassDB::bind_method(D_METHOD("get_village_summary"), &SotsSettlement::get_village_summary);
    ClassDB::bind_method(D_METHOD("set_village_market", "town", "village"), &SotsSettlement::set_village_market);
    ClassDB::bind_method(D_METHOD("take_village_deals"), &SotsSettlement::take_village_deals);
    ClassDB::bind_method(D_METHOD("village_trade", "good", "n"), &SotsSettlement::village_trade);
    ClassDB::bind_method(D_METHOD("get_market_exit"), &SotsSettlement::get_market_exit);   // M62
    ClassDB::bind_method(D_METHOD("answer_order", "id", "accept"), &SotsSettlement::answer_order);   // M66
    ClassDB::bind_method(D_METHOD("get_rank"), &SotsSettlement::get_rank);   // M67
    ClassDB::bind_method(D_METHOD("debug_set_rank", "rank"), &SotsSettlement::debug_set_rank);
    ClassDB::bind_method(D_METHOD("debug_set_money", "coins"), &SotsSettlement::debug_set_money);
    ClassDB::bind_method(D_METHOD("debug_offer_order"), &SotsSettlement::debug_offer_order);
    ClassDB::bind_method(D_METHOD("set_trade_partner", "link"), &SotsSettlement::set_trade_partner);   // M62
    ClassDB::bind_method(D_METHOD("debug_set_track", "x", "y", "level"), &SotsSettlement::debug_set_track);
    ClassDB::bind_method(D_METHOD("set_crop", "id", "crop"), &SotsSettlement::set_crop);   // M74
    ClassDB::bind_method(D_METHOD("debug_set_soil", "id", "soil"), &SotsSettlement::debug_set_soil);
    ClassDB::bind_method(D_METHOD("get_soil_image", "lo", "hi"), &SotsSettlement::get_soil_image);
    ClassDB::bind_method(D_METHOD("set_float_logs", "id", "on"), &SotsSettlement::set_float_logs);   // M56
    ClassDB::bind_method(D_METHOD("get_floating"), &SotsSettlement::get_floating);
    ClassDB::bind_method(D_METHOD("get_float_info"), &SotsSettlement::get_float_info);
    ClassDB::bind_method(D_METHOD("debug_float_logs", "x", "y", "n"), &SotsSettlement::debug_float_logs);
    ClassDB::bind_method(D_METHOD("debug_set_float_season", "on"), &SotsSettlement::debug_set_float_season);
    ClassDB::bind_method(D_METHOD("is_floatable", "x", "y"), &SotsSettlement::is_floatable);
    ClassDB::bind_method(D_METHOD("debug_set_ice", "on", "days"), &SotsSettlement::debug_set_ice);   // M57
    ClassDB::bind_method(D_METHOD("debug_region_at", "x", "y"), &SotsSettlement::debug_region_at);   // v0.98: bare for tester
    ClassDB::bind_method(D_METHOD("get_home_region"), &SotsSettlement::get_home_region);
    ClassDB::bind_method(D_METHOD("debug_set_snow", "cm"), &SotsSettlement::debug_set_snow);
    ClassDB::bind_method(D_METHOD("get_heir_rule"), &SotsSettlement::get_heir_rule);
    ClassDB::bind_method(D_METHOD("set_trade", "good", "mode", "level"), &SotsSettlement::set_trade);
    ClassDB::bind_method(D_METHOD("set_horse_order", "n"), &SotsSettlement::set_horse_order);
    ClassDB::bind_method(D_METHOD("was_rebased"), &SotsSettlement::was_rebased);
    ClassDB::bind_method(D_METHOD("debug_add_goods", "good", "n"), &SotsSettlement::debug_add_goods);
    ClassDB::bind_method(D_METHOD("set_work_priority", "kind", "priority"), &SotsSettlement::set_work_priority);
    ClassDB::bind_method(D_METHOD("get_loose_cows"), &SotsSettlement::get_loose_cows);
    ClassDB::bind_method(D_METHOD("get_weather"), &SotsSettlement::get_weather);
    ClassDB::bind_method(D_METHOD("get_life", "id"), &SotsSettlement::get_life);
    ClassDB::bind_method(D_METHOD("get_ending"), &SotsSettlement::get_ending);   // M59
    ClassDB::bind_method(D_METHOD("set_ending_mode", "mode"), &SotsSettlement::set_ending_mode);
    ClassDB::bind_method(D_METHOD("keep_playing"), &SotsSettlement::keep_playing);
    ClassDB::bind_method(D_METHOD("begin_chapter", "data", "family", "mode", "from", "from_name"), &SotsSettlement::begin_chapter);   // M77
    ClassDB::bind_method(D_METHOD("hand_over", "to", "to_name"), &SotsSettlement::hand_over);
    ClassDB::bind_method(D_METHOD("get_family", "family"), &SotsSettlement::get_family);
    ClassDB::bind_method(D_METHOD("get_family_movers", "family"), &SotsSettlement::get_family_movers);
    ClassDB::bind_method(D_METHOD("get_legacy"), &SotsSettlement::get_legacy);
    ClassDB::bind_method(D_METHOD("get_disaster"), &SotsSettlement::get_disaster);
    ClassDB::bind_method(D_METHOD("debug_disaster", "kind", "at_tick"), &SotsSettlement::debug_disaster);
    ClassDB::bind_method(D_METHOD("debug_disaster_planned"), &SotsSettlement::debug_disaster_planned);
}

bool SotsSettlement::start(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed) {
    ERR_FAIL_COND_V_MSG(valley.is_null(), false, "SotsSettlement: mangler dal");
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    if (!parse_data(data, pd, types, goods)) return false;
    sots::SettlementParams p;
    apply_scenario(data, p, goods);   // M46
    auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, std::move(types), static_cast<uint64_t>(seed),
                                                  p, std::move(goods));
    if (!sim->start(x, y)) return false;
    if (data.has("scenario")) sim->set_scenario_id(String(Dictionary(data["scenario"]).get("id", "")).utf8().get_data());
    sim_ = std::move(sim);
    if (data.has("ending")) set_ending_mode(String(data["ending"]));   // M59
    apply_goals(data);
    return true;
}

// M63: PC-styrt bygd: grunnlegges på det beste stedet i dalen og styres av bygdestyreren. Kan kjøres i en egen tråd
bool SotsSettlement::found_village(const Ref<SotsValley>& valley, const Dictionary& data, int64_t seed) {
    ERR_FAIL_COND_V_MSG(valley.is_null(), false, "SotsSettlement: mangler dal");
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    if (!parse_data(data, pd, types, goods)) return false;
    const auto origins = sots::village_origins(*valley->get_shared());
    for (size_t i = 0; i < origins.size() && i < 25; ++i) {
        auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, types, static_cast<uint64_t>(seed), sots::SettlementParams(), goods);
        if (!sim->start(origins[i].first, origins[i].second)) continue;
        sim->set_steward(sots::kStewardVillage);
        sim_ = std::move(sim);
        return true;
    }
    return false;
}

void SotsSettlement::set_place(int place) { if (ready()) sim_->set_place(place); }

// ---- M72: slekt og nabohjelp ----

void SotsSettlement::mingle(const Array& parties) {
    std::vector<sots::MingleParty> ps;
    for (int i = 0; i < parties.size(); ++i) {
        const Dictionary d = parties[i];
        const Ref<SotsSettlement> s = d.get("settlement", Variant());
        if (s.is_null() || !s->ready()) continue;
        sots::MingleParty p;
        p.s = s->sim_.get();
        p.place = s->sim_->place();
        p.x = int(d.get("x", 0));
        p.y = int(d.get("y", 0));
        p.town = int(d.get("town", -1));
        p.name = String(d.get("name", "")).utf8().get_data();
        p.player = bool(d.get("player", false));
        ps.push_back(std::move(p));
    }
    sots::mingle(ps);
}

String SotsSettlement::place_name(int place) const {
    if (!ready() || place < 0) return String();
    const auto it = sim_->neighbours().find(place);
    return it == sim_->neighbours().end() || it->second.name.empty() ? String("another settlement") : gstr(it->second.name);
}

Array SotsSettlement::get_neighbours() const {
    Array out;
    if (!ready()) return out;
    const sots::SettlementParams& p = sim_->params();
    for (const auto& [place, n] : sim_->neighbours()) {
        if (n.days <= 0) continue;   // M77: bare navnet er kjent, de er ikke naboer
        Dictionary d;
        d["place"] = place;
        d["name"] = gstr(n.name);
        d["town"] = n.town;
        d["goodwill"] = n.goodwill;
        d["theirs"] = n.theirs;
        d["days"] = n.days;
        d["alive"] = n.alive;
        String why;
        switch (sim_->help_problem(place)) {
            case 0: break;
            case 2: why = "You have food and firewood enough. You can ask when either is running out."; break;
            case 3: why = String("You asked them not long ago. Wait %d days.") %
                          Array::make(std::max(1, n.asked_day + p.help_every_player - sim_->day_number_now())); break;
            case 5: why = "Word has been sent. They answer within ten days."; break;
            default: why = "No one lives there any more."; break;
        }
        d["reason"] = why;
        out.push_back(d);
    }
    return out;
}

Array SotsSettlement::get_asks() const {
    Array out;
    if (!ready()) return out;
    const sots::Overview o = sim_->overview();
    int beds = 0;
    for (const sots::Building& b : sim_->buildings())
        if (b.state == sots::BuildingState::Done && sim_->building_types()[b.type].housing > 0 && !sim_->building_types()[b.type].retire_house)
            beds += std::max(0, sim_->house_beds_free(b));
    for (const sots::NeighbourAsk& a : sim_->asks()) {
        Dictionary d;
        const auto it = sim_->neighbours().find(a.place);
        d["id"] = a.id;
        d["place"] = a.place;
        d["name"] = place_name(a.place);
        d["refugees"] = a.kind == sots::AskKind::Refugees;
        d["everyone"] = a.kind == sots::AskKind::Refugees && a.household < 0;
        d["good"] = good_name(static_cast<int>(a.good));
        d["firewood"] = a.good == sots::Good::Firewood;
        d["amount"] = a.amount;
        d["left"] = a.until - sim_->day_number_now();
        d["accepted"] = a.accepted;
        d["stock"] = static_cast<int>(sim_->stock_in_stores(a.good));
        d["enough_for"] = a.good == sots::Good::Firewood ? static_cast<int>(o.firewood_days) : static_cast<int>(o.food_days);
        d["free_beds"] = beds;
        d["days"] = it == sim_->neighbours().end() ? 0 : it->second.days;
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::answer_ask(int id, bool accept) { if (ready()) sim_->command_answer_ask(id, accept); }
void SotsSettlement::ask_help(int place) { if (ready()) sim_->command_ask_help(place); }
int SotsSettlement::get_help_need() const { return ready() ? sim_->help_need() : 0; }
void SotsSettlement::change_goodwill(int place, float d) { if (ready()) sim_->change_goodwill(place, d); }

int SotsSettlement::count_from(int place) const {
    int n = 0;
    if (ready() && place >= 0)
        for (const sots::Person& p : sim_->people()) n += !p.dead && p.came_from == place;
    return n;
}

int SotsSettlement::debug_move_to(const Ref<SotsSettlement>& other, int min_people) {
    if (!ready() || other.is_null() || !other->ready()) return -1;
    for (const sots::Household& h : sim_->households()) {
        std::vector<int> ids;
        for (int id : h.members) if (!sim_->people()[id].dead) ids.push_back(id);
        if (static_cast<int>(ids.size()) < min_people || !sim_->can_move(ids)) continue;
        other->sim_->take_in(sim_->take_out(ids, other->sim_->place()), -1);
        return *std::min_element(ids.begin(), ids.end(), [&](int a, int b) { return sim_->people()[a].birth_tick < sim_->people()[b].birth_tick; });
    }
    return -1;
}

void SotsSettlement::debug_ask(int place, bool refugees, int amount) {
    if (!ready()) return;
    sots::NeighbourAsk a;
    a.id = 1000 + static_cast<int>(sim_->asks().size());
    a.place = place;
    a.kind = refugees ? sots::AskKind::Refugees : sots::AskKind::Goods;
    a.amount = amount;
    a.until = sim_->day_number_now() + sim_->params().help_answer_days;
    sim_->debug_ask(a);
}

int SotsSettlement::get_place() const { return ready() ? sim_->place() : -1; }
void SotsSettlement::set_steward(int mode) { if (ready()) sim_->command_set_steward(mode); }
int SotsSettlement::get_steward() const { return ready() ? sim_->steward() : 0; }

Dictionary SotsSettlement::get_village_summary() const {
    Dictionary d;
    if (!ready()) return d;
    const sots::Overview o = sim_->overview();
    d["people"] = sim_->alive_count();
    d["year"] = sim_->calendar().year + 1;
    d["profile"] = String::utf8(sots::steward_profile_name(sim_->steward_profile()));
    d["houses"] = o.houses;
    d["food_days"] = o.food_days;
    d["firewood_days"] = o.firewood_days;
    const sots::VillageMarket m = sim_->market_state();
    PackedStringArray wants, makes;
    for (int g = 0; g < sots::kGoodCount; ++g) {
        if (m.wants >> g & 1) wants.push_back(gstr(sim_->goods()[g].name));
        if (m.makes >> g & 1) makes.push_back(gstr(sim_->goods()[g].name));
    }
    d["wants"] = wants;
    d["makes"] = makes;
    return d;
}

void SotsSettlement::set_village_market(int town, const Ref<SotsSettlement>& village) {
    if (!ready()) return;
    const auto& links = sim_->town_links();   // bare bygdene denne har vei eller skipslei til
    if (std::none_of(links.begin(), links.end(), [&](const sots::TownLink& l) { return l.town == town; })) return;
    sim_->set_village_market(town, village.is_valid() && village->ready() ? village->sim_->market_state() : sots::VillageMarket());
}

Array SotsSettlement::take_village_deals() {   // [Vector3i(tettsted, vare, antall)]
    Array a;
    if (ready()) for (const sots::VillageDeal& q : sim_->take_village_deals()) a.push_back(Vector3i(q.town, sots::gi(q.good), q.n));
    return a;
}

void SotsSettlement::village_trade(int good, int n) {
    if (ready() && good >= 0 && good < sots::kGoodCount) sim_->village_trade(static_cast<sots::Good>(good), n);
}

// M46: scenariet (data["scenario"]): antall nybyggere, startvarer, kyr og det første året
void SotsSettlement::apply_scenario(const Dictionary& data, sots::SettlementParams& p, const std::vector<sots::GoodType>& goods) {
    (void)goods;
    if (!data.has("scenario")) return;
    const Dictionary sc = data["scenario"];
    if (sc.has("founders")) p.settler_count = std::clamp(int(sc["founders"]), 2, 200);
    if (sc.has("cows")) p.start_cows = std::clamp(int(sc["cows"]), 0, 40);
    if (sc.has("goods")) {
        const Dictionary g = sc["goods"];
        const Array keys = g.keys();
        for (int i = 0; i < keys.size(); ++i)
            for (int k = 0; k < sots::kGoodCount; ++k)
                if (String(keys[i]) == kGoodKeys[k] && k < static_cast<int>(p.start_goods.size()))
                    p.start_goods[k] = std::max(0, int(g[keys[i]]));
    }
    if (sc.has("goods_factor")) {   // «Etter uåret»: halve lagre
        const double f = std::clamp(double(sc["goods_factor"]), 0.0, 4.0);
        for (int& n : p.start_goods) n = static_cast<int>(n * f);
    }
    if (bool(sc.get("disaster", false))) p.disaster = true;   // M59: «Dark Times Ahead»
    const String fy = sc.get("first_year", "");
    p.forced_first_year = fy == "bad" ? static_cast<int>(sots::YearKind::Bad)
                        : fy == "good" ? static_cast<int>(sots::YearKind::Good) : -1;
}

// M46: målene i data["goals"]: [{id, name, kind, target, type}]
void SotsSettlement::apply_goals(const Dictionary& data) {
    if (!ready() || !data.has("goals")) return;
    const Array arr = data["goals"];
    std::vector<sots::Goal> goals;
    for (int i = 0; i < arr.size(); ++i) {
        const Dictionary d = arr[i];
        sots::Goal g;
        g.id = String(d.get("id", "")).utf8().get_data();
        g.kind = sots::goal_kind_from(String(d.get("kind", "")).utf8().get_data());
        if (g.id.empty() || g.kind == sots::GoalKind::Count) continue;
        const String only = d.get("scenario", "");   // scenarioets ekstra mål gjelder bare der
        if (!only.is_empty()) {
            goal_names_[d["id"]] = d.get("name", d["id"]);
            if (only != String::utf8(sim_->scenario_id().c_str())) continue;
        }
        g.target = int(d.get("target", 0));
        if (d.has("type")) g.type = sim_->type_index(String(d["type"]).utf8().get_data());
        if (g.kind == sots::GoalKind::Built && g.type < 0) continue;
        goal_names_[d["id"]] = d.get("name", d["id"]);
        goals.push_back(std::move(g));
    }
    if (!sim_->goals().empty() && !sim_->scenario_id().empty()) {   // scenarioets mål står i lagringen
        for (const sots::Goal& g : sim_->goals())
            for (int i = 0; i < arr.size(); ++i)
                if (String(Dictionary(arr[i]).get("id", "")) == String::utf8(g.id.c_str()))
                    goal_names_[Dictionary(arr[i])["id"]] = Dictionary(arr[i]).get("name", "");
        return;
    }
    sim_->set_goals(std::move(goals));
}

static String town_name_of(const sots::Settlement& s, int town);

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

Array SotsSettlement::get_roster() const {
    Array out;
    if (!ready()) return out;
    const int64_t now = sim_->tick();
    for (const sots::Person& p : sim_->people()) {
        Dictionary d;
        d["id"] = p.id;
        d["name"] = gstr(p.first_name + " " + p.patronym);
        d["first_name"] = gstr(p.first_name);
        d["sex"] = p.sex == sots::Sex::Female ? "woman" : "man";
        const int64_t born = p.birth_tick;
        d["born_year"] = static_cast<int>(std::floor(static_cast<double>(born) / sots::kTicksPerYear)) + 1;
        d["founder"] = born < 0;
        const bool moved = p.dead && p.death_cause == sots::DeathCause::MovedAway;
        d["dead"] = p.dead && !moved;
        d["moved"] = moved;
        d["moved_to"] = place_name(p.moved_to);   // M72: "" når de dro ut av spillet
        d["came_from"] = place_name(p.came_from);
        const int64_t end = p.dead && p.death_tick >= 0 ? p.death_tick : now;
        d["age"] = static_cast<int>((end - born) / sots::kTicksPerLifeYear);
        d["missing"] = p.dead && sim_->missing(p.id);   // v1.05
        d["died_year"] = p.dead && p.death_tick >= 0 ? static_cast<int>(p.death_tick / sots::kTicksPerYear) + 1 : -1;
        d["cause"] = p.dead ? String(kDeathCauses[std::clamp(static_cast<int>(p.death_cause), 0, 11)]) : String();
        d["household"] = p.household;
        d["mother"] = p.mother;
        d["father"] = p.father;
        d["partner"] = p.partner;
        PackedInt32Array ch;
        for (int c : p.children) ch.push_back(c);
        d["children"] = ch;
        out.push_back(d);
    }
    return out;
}

String SotsSettlement::farm_name_of(int building) const {
    if (!ready() || building < 0 || building >= static_cast<int>(sim_->buildings().size())) return String();
    const sots::Building& b = sim_->buildings()[building];
    if (b.farm_name < 0) return String();
    const int cat = b.farm_name / 16, idx = b.farm_name % 16;
    String name;
    if (cat < static_cast<int>(farm_names_.size()) && idx < farm_names_[cat].size()) name = farm_names_[cat][idx];
    else name = String("Farm ") + String::num_int64(b.farm_name);
    if (b.farm_prefix > 0 && b.farm_prefix < farm_prefixes_.size()) name = farm_prefixes_[b.farm_prefix] + String(" ") + name;
    return name;
}

Array SotsSettlement::get_goals() const {
    Array out;
    if (!ready()) return out;
    static const char* kinds[] = {"winters", "alive", "built", "generation", "trade_relation", "daughters", "winter_stock", "fine_house"};
    for (const sots::Goal& g : sim_->goals()) {
        Dictionary d;
        const String id = String::utf8(g.id.c_str());
        d["id"] = id;
        d["name"] = goal_names_.get(id, id);
        d["kind"] = kinds[static_cast<int>(g.kind)];
        d["target"] = g.target;
        d["value"] = sim_->goal_value(g);
        d["done"] = g.done >= 0;
        d["tick"] = g.done;
        d["progress"] = sim_->goal_progress(g);
        out.append(d);
    }
    return out;
}

String SotsSettlement::get_scenario_id() const { return ready() ? String::utf8(sim_->scenario_id().c_str()) : String(); }

// M38: datterbygd – nybyggerne (hele husstander) og startlageret kommer fra morbygda. Dalen prøves først med en
// vanlig oppstart, så ingen flytter ut om bygda ikke kan ligge der.
bool SotsSettlement::found_daughter(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed,
                                    const Ref<SotsSettlement>& mother, bool by_sea, int family) {
    ERR_FAIL_COND_V_MSG(valley.is_null() || mother.is_null() || !mother->ready(), false, "SotsSettlement: mangler dal eller morbygd");
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    if (!parse_data(data, pd, types, goods)) return false;
    {
        sots::PeopleData pd2 = pd;
        sots::Settlement probe(valley->get_shared(), pd2, types, static_cast<uint64_t>(seed), sots::SettlementParams(), goods);
        if (!probe.start(x, y)) return false;
    }
    auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, std::move(types), static_cast<uint64_t>(seed),
                                                  sots::SettlementParams(), std::move(goods));
    sots::Settlement& m = *mother->sim_;
    sots::Founders f = m.send_settlers(m.params().daughter_settlers, family >= 0 ? 0 : m.params().daughter_keep, family);   // M77: slekta bryter opp
    if (f.people.empty()) return false;
    int adults = 0;
    for (const sots::Person& q : f.people) adults += -q.birth_tick >= static_cast<int64_t>(m.params().work_age_min) * sots::kTicksPerLifeYear;
    // M73: over land bærer de varene selv, og kjerra trenger landevei gjennom begge dalene
    const sots::Goods got = m.take_daughter_goods(static_cast<int>(f.people.size()), adults, by_sea, !m.valley().road.empty() && !valley->get_shared()->road.empty());
    sim->set_start_founders(std::move(f));
    sim->set_start_goods(got);
    sim->set_start_cows(0);
    if (!sim->start(x, y)) return false;   // skjer ikke: prøvd over
    sim_ = std::move(sim);
    apply_goals(data);   // M46
    return true;
}

String SotsSettlement::get_daughter_reason(bool known_by_land, bool by_sea) const {   // M38
    if (!ready()) return String::utf8("no settlement");
    switch (sim_->daughter_problem(known_by_land, by_sea)) {
        case 0: return "";
        case 1: return String::utf8("the settlement needs at least ") + String::num_int64(sim_->params().daughter_min_mother) + " inhabitants";
        case 2: return String::utf8("the valley is unknown – send the explorer on a long trip, or build a boathouse and choose a valley by the sea");
        default: return String::utf8("the sea route needs a finished boathouse in the settlement");
    }
}

int SotsSettlement::ship_to(const Ref<SotsSettlement>& other) {   // M38
    if (!ready() || other.is_null() || !other->ready()) return 0;
    return sots::ship_between(*sim_, *other->sim_);
}

void SotsSettlement::plan_ship(const Ref<SotsSettlement>& other) {   // M73: ship_plan_days før avgang
    if (!ready() || other.is_null() || !other->ready()) return;
    const sots::SettlementParams& p = sim_->params();
    sots::plan_ship(*sim_, *other->sim_, p.ship_capacity, p.ship_min);
}

int SotsSettlement::get_ship_plan_days() const { return ready() ? sim_->params().ship_plan_days : 8; }

// M73: driftekaren. {} uten bestilling; days til han er ved dalkanten, x/y når han er i dalen, animals = arten per dyr
Dictionary SotsSettlement::get_drover() const {
    Dictionary d;
    if (!ready() || sim_->drover_days_left() < 0) return d;
    d["days"] = sim_->drover_days_left();
    const int tile = sim_->drover_tile();
    if (tile >= 0) d["pos"] = Vector2(tile % sim_->cost().w + 0.5f, tile / sim_->cost().w + 0.5f);
    const sots::Drove& dr = sim_->drove();
    if (tile >= 0) {
        const int next = dr.path[std::min(dr.path.size() - 1, static_cast<size_t>(dr.progress) + 3)];
        d["to"] = Vector2(next % sim_->cost().w + 0.5f, next / sim_->cost().w + 0.5f);
        PackedInt32Array kinds;
        for (int b : dr.barns) kinds.push_back(static_cast<int>(sim_->building_types()[sim_->buildings()[b].type].animal));
        d["animals"] = kinds;
    }
    return d;
}

bool SotsSettlement::has_harbour() const { return ready() && sim_->has_harbour(); }
int SotsSettlement::get_ship_every_days() const { return ready() ? sim_->params().ship_every_days : 10; }

void SotsSettlement::demolish(int building_id) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_demolish(building_id);
}

String SotsSettlement::get_demolish_reason(int building_id) const {
    if (!ready()) return String::utf8("No settlement");
    return String::utf8(sim_->demolish_block_reason(building_id).c_str());
}

void SotsSettlement::buy_cow(int building_id) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_buy_cow(building_id);
}

// v0.86: valgene som kan legges til et ferdig bygg, med det de koster
Array SotsSettlement::get_refit_options(int building_id) const {
    Array out;
    if (!ready() || building_id < 0 || building_id >= static_cast<int>(sim_->buildings().size())) return out;
    const sots::Building& b = sim_->buildings()[building_id];
    const int allowed = sim_->refit_allowed(b);
    for (int bit = 1; bit < (1 << 25); bit <<= 1) {
        if (!(allowed & bit)) continue;
        const sots::BuildCost c = sim_->refit_cost(b, bit);
        Dictionary d;
        d["bit"] = bit;
        d["timber"] = c.timber;
        d["stone"] = c.stone;
        d["planks"] = c.planks;
        d["work"] = c.work;
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::refit(int building_id, int bits) {
    if (ready()) sim_->command_refit(building_id, bits);
}

void SotsSettlement::cancel_refit(int building_id) {
    if (ready()) sim_->command_cancel_refit(building_id);
}

String SotsSettlement::get_buy_cow_reason(int building_id) const {
    if (!ready()) return String::utf8("No settlement");
    const bool valid = building_id >= 0 && building_id < static_cast<int>(sim_->buildings().size());
    const sots::BuildingType* bt = valid ? &sim_->building_types()[sim_->buildings()[building_id].type] : nullptr;
    const int k = bt ? static_cast<int>(bt->animal) : 0;   // M31, M35: dyrearten
    switch (sim_->buy_cow_problem(building_id)) {
        case 0: return String();
        case 2: return String::utf8(kBarnNames[k]) + String::utf8(" is full");
        case 3: return String::utf8("Not enough grain in store (needs ") +
                       String::num_int64(bt ? sim_->animal_price(*bt) : sim_->params().cow_price) + ")";
        case 4: return String::utf8("No ") + String::utf8(kAnimalMany[k]) + String::utf8(" for sale in winter");
        default: return String::utf8("Only a finished cowshed can buy cows");
    }
}

int SotsSettlement::get_loose_cows() const { return ready() ? sim_->loose_cows() : 0; }

Array SotsSettlement::get_work_priorities() const {
    Array out;
    if (!ready()) return out;
    for (int w = 0; w < sots::kWorkKinds; ++w) {
        Dictionary d;
        d["id"] = w;
        d["name"] = String::utf8(sots::work_kind_name(static_cast<sots::WorkKind>(w)));
        d["priority"] = sim_->work_priority(static_cast<sots::WorkKind>(w));
        out.push_back(d);
    }
    return out;
}

// M39: handelen – forhold, penger tilgode, neste besøk og én rad per vare som kan handles
// Navnet på stedet med denne tettsted-id-en
static String town_name_of(const sots::Settlement& s, int town) {
    if (town < 0) return String("The merchant");
    for (const sots::TownLink& l : s.town_links())
        if (l.town == town) return gstr(l.info.name);
    return String("The town");
}

// M73: hva som mangler for å flytte en stor ting (HeavyMissing-biter), som en setning uten stor forbokstav
static String heavy_reason(int bits) {
    static const std::pair<int, const char*> kWhy[] = {
        {sots::kMissDeepSnow, "the snow is too deep for horses"}, {sots::kMissHorse, "no horse"},
        {sots::kMissVehicle, "no cart"}, {sots::kMissRoom, "no store with room"},
        {sots::kMissStoreRoad, "no road from here to a store (or snow for a sled)"},
        {sots::kMissValleyRoad, "no road from the trading post to the edge of the valley"},
        {sots::kMissTownRoad, "no road on to the town"}, {sots::kMissQuay, "no quay"}};
    String s;
    for (const auto& w : kWhy)
        if (bits & w.first) s += (s.is_empty() ? String() : String(", ")) + String::utf8(w.second);
    return s;
}

void SotsSettlement::debug_add_cargo(int building, int good, int n, bool out) {
    if (ready() && good >= 0 && good < sots::kGoodCount) sim_->debug_add_cargo(building, static_cast<sots::Good>(good), n, out);
}

Vector2i SotsSettlement::get_road_break(bool sea, int missing) const {
    const int i = ready() ? sim_->road_break(sea, missing) : -1;
    return i < 0 ? Vector2i(-1, -1) : Vector2i(i % sim_->cost().w, i / sim_->cost().w);
}

PackedInt32Array SotsSettlement::get_near_roads() const {
    PackedInt32Array a;
    if (ready()) for (int id : sim_->near_roads()) a.push_back(id);
    return a;
}

String SotsSettlement::get_heavy_reason(int bits) const { return heavy_reason(bits); }

// M73: lass som står igjen ute i dalen: {x, y, goods: {vareindeks: antall}}
Array SotsSettlement::get_dropped() const {
    Array a;
    if (!ready()) return a;
    for (const sots::Dropped& p : sim_->dropped()) {
        Dictionary d, g;
        d["x"] = p.tile % sim_->cost().w;
        d["y"] = p.tile / sim_->cost().w;
        for (int k = 0; k < sots::kGoodCount; ++k)
            if (p.load[k] > 0) g[k] = p.load[k];
        d["goods"] = g;
        a.push_back(d);
    }
    return a;
}

void SotsSettlement::update_links(const Ref<SotsWorld>& world, int x, int y) {
    if (!ready() || world.is_null() || !world->is_generated()) return;
    sim_->set_links(sots::town_links(world->world(), x, y));
    if (sim_->road_out().town >= 0) sim_->set_road_out_cells(sots::road_gap(world->world(), x, y, sim_->road_out().town));
}

void SotsSettlement::order_road_out(const Ref<SotsWorld>& world, int x, int y, int town, int crew) {
    if (!ready() || world.is_null() || !world->is_generated()) return;
    const std::vector<sots::RoadCell> gap = sots::road_gap(world->world(), x, y, town);
    if (!gap.empty()) sim_->command_road_out(town, crew, gap);
}

void SotsSettlement::stop_road_out() { if (ready()) sim_->command_stop_road_out(); }

PackedInt32Array SotsSettlement::take_built_road() {
    PackedInt32Array a;
    if (ready()) for (int c : sim_->take_built_road()) a.push_back(c);
    return a;
}

int SotsSettlement::wants_road_out() const { return ready() ? sim_->wants_road_out() : -1; }

Dictionary SotsSettlement::get_road_out() const {
    Dictionary d;
    if (!ready() || sim_->road_out().town < 0) return d;
    const sots::RoadOut& o = sim_->road_out();
    d["town"] = o.town;
    d["name"] = town_name_of(*sim_, o.town);
    d["crew"] = o.crew;
    d["out"] = sim_->road_out_crew();
    d["built"] = o.built;
    d["left"] = static_cast<int64_t>(o.cells.size());
    d["days_left"] = sim_->road_out_days_left();
    d["timber"] = o.cells.empty() || o.paid ? 0 : o.cells[0].timber;
    d["wait"] = sim_->road_out_wait();   // 1 stanset, 2 vinter, 4 mat, 8 tømmer
    return d;
}

void SotsSettlement::answer_order(int id, bool accept) { if (ready()) sim_->command_answer_order(id, accept); }
void SotsSettlement::debug_set_rank(int r) { if (ready()) sim_->debug_set_rank(r); }
void SotsSettlement::debug_set_money(double coins) { if (ready()) sim_->debug_set_money(static_cast<float>(coins)); }
bool SotsSettlement::debug_offer_order() { return ready() && sim_->offer_order(); }

Dictionary SotsSettlement::get_rank() const {
    Dictionary d;
    if (!ready()) return d;
    const int r = sim_->rank();
    d["rank"] = r;
    d["name"] = String(sots::rank_name(r));
    d["next"] = r < sots::kRankMarket ? String(sots::rank_name(r + 1)) : String();
    Array needs;
    for (const sots::RankNeed& n : sim_->rank_needs(r + 1)) {
        Dictionary q;
        q["what"] = String(n.what);
        q["have"] = n.have;
        q["need"] = n.need;
        needs.push_back(q);
    }
    d["needs"] = needs;
    d["guests"] = sim_->inn_guests_year();
    return d;
}

Dictionary SotsSettlement::get_trade() const {
    Dictionary d;
    if (!ready()) return d;
    d["relation"] = sim_->trade_relation();
    d["credit"] = sim_->trade_credit();
    d["visits"] = sim_->trade_visits();
    d["post"] = sim_->trade_post();
    d["next_day"] = sim_->next_merchant_day();
    d["horse_order"] = sim_->horse_order();          // M42
    d["horse_price"] = sim_->horse_buy_price();
    d["horses"] = sim_->animals_total(sots::Animal::Horse);
    {
        bool stall = false;
        for (const sots::Building& b : sim_->buildings())
            stall = stall || (b.state == sots::BuildingState::Done &&
                              sim_->building_types()[b.type].animal == sots::Animal::Horse);
        d["has_stall"] = stall;
    }
    d["capacity"] = sim_->ship_capacity();
    d["every_days"] = sim_->ship_every();   // M70
    d["quay"] = sim_->quay();
    // M62: tettstedene bygda kan handle med
    const sots::TownLink* link = sim_->price_link();
    const int land = sim_->trade_partner(false), sea = sim_->trade_partner(true);
    Array partners;
    for (size_t i = 0; i < sim_->town_links().size(); ++i) {
        const sots::TownLink& l = sim_->town_links()[i];
        if (!sim_->link_open(l)) continue;   // M63: bygda er ikke grunnlagt, eller er forlatt
        sots::Town info = l.info;
        info.wants = sim_->link_wants(l);
        info.makes = sim_->link_makes(l);
        Dictionary r = town_dict(info);
        r["index"] = static_cast<int64_t>(i);
        r["town"] = l.town;
        r["sea"] = l.sea;
        r["road"] = l.road;
        r["km"] = l.cost;
        r["chosen"] = static_cast<int>(i) == (l.sea ? sea : land);
        partners.push_back(r);
    }
    d["partners"] = partners;
    d["price_town"] = link ? gstr(link->info.name) : String();
    d["sea_post"] = sim_->trade_post_of(true);
    d["land_post"] = sim_->trade_post_of(false);
    if (sim_->trade_post_of(false) >= 0) {
        const sots::Settlement::Team team = sim_->market_team();
        d["trip_capacity"] = sim_->team_room(team);   // M73: i plassenheter
        d["trip_carts"] = team.carts;
        d["trip_packs"] = team.packs;
        d["trip_sleds"] = team.sleds;
        d["trip_leads"] = team.leads;
        d["trip_days"] = sim_->market_days();
        d["trip_road"] = sim_->market_road();
        d["trip_in"] = std::max(0, sim_->next_market_day() - sim_->day_number());
        d["traveller"] = sim_->market_traveller();
    }
    d["services"] = sim_->town_services();
    Array orders;   // M66
    for (const sots::TownOrder& o : sim_->orders()) {
        Dictionary r;
        r["id"] = o.id;
        r["town"] = town_name_of(*sim_, o.town);
        r["sea"] = o.sea;
        r["accepted"] = o.accepted;
        r["good"] = gstr(sim_->goods()[static_cast<int>(o.good)].name);
        r["amount"] = o.amount;
        r["done"] = o.done;
        r["days"] = o.days;
        r["left"] = o.due - sim_->day_number();
        r["pay"] = o.pay;
        r["stock"] = static_cast<int64_t>(sim_->stock_in_stores(o.good));
        orders.push_back(r);
    }
    d["orders"] = orders;
    d["orders_done"] = sim_->orders_done();
    d["income"] = sim_->trade_income();   // v0.99: penger inn og ut fra grunnleggelsen
    d["spent"] = sim_->trade_spent();
    Array goods;
    for (int k = 0; k < sots::kGoodCount; ++k) {
        const sots::Good g = static_cast<sots::Good>(k);
        if (g == sots::Good::Grass) continue;
        Dictionary r;
        r["index"] = k;
        r["id"] = gstr(sim_->goods()[k].id);
        r["name"] = gstr(sim_->goods()[k].name);
        r["mode"] = sim_->trade_mode(g);
        r["level"] = sim_->trade_level(g);
        r["stock"] = static_cast<int64_t>(sim_->stock_in_stores(g));
        r["value"] = sim_->goods()[k].value;
        r["sell"] = sim_->trade_sell_price(g, link);
        r["buy"] = sim_->trade_buy_price(g, link);
        r["shop"] = std::find(std::begin(sots::kShopGoods), std::end(sots::kShopGoods), g) != std::end(sots::kShopGoods);   // M65
        r["wanted"] = link && (sim_->link_wants(*link) >> k & 1);   // M62
        r["plenty"] = link && (sim_->link_makes(*link) >> k & 1);
        r["sold_total"] = sim_->trade_sold(g);       // v0.99: fra grunnleggelsen
        r["bought_total"] = sim_->trade_bought(g);
        r["made_total"] = sim_->made(g);
        r["load"] = sim_->goods()[k].load > 0 ? sim_->goods()[k].load : sim_->goods()[k].weight;   // M73
        r["heavy"] = sim_->is_heavy(g);
        if (sim_->is_heavy(g)) {
            // Det som mangler for å få varen hjem, for hver vei bygda handler (HeavyMissing-biter, 0 = alt er klart)
            if (sim_->trade_post_of(true) >= 0) r["missing_sea"] = sim_->heavy_missing(g, sea >= 0 ? &sim_->town_links()[sea] : nullptr, true);
            if (sim_->trade_post_of(false) >= 0) r["missing_land"] = sim_->heavy_missing(g, land >= 0 ? &sim_->town_links()[land] : nullptr, false);
        }
        goods.push_back(r);
    }
    d["goods"] = goods;
    return d;
}

// M40: bygdeloven, klassene og tinget
// M52: rovdyrtrykket i dalen (0..1) og utgangsverdien, dyr tatt i år, hunder på lager
Dictionary SotsSettlement::get_predators() const {
    Dictionary d;
    if (!ready()) return d;
    d["wolf"] = sim_->wolf_pressure();
    d["bear"] = sim_->bear_pressure();
    d["wolf_base"] = sim_->wolf_base();
    d["bear_base"] = sim_->bear_base();
    d["taken_year"] = sim_->predator_taken_year();
    d["dogs"] = static_cast<int64_t>(sim_->stock_in_stores(sots::Good::Dog));
    return d;
}

// M76: titlene og utfallene fra res://data/cases.json, for hendelsesloggen (lest én gang)
struct CaseTexts {
    std::string title[sots::kCaseKinds], book[sots::kCaseKinds][3];
};
static const CaseTexts& case_texts() {
    static const CaseTexts t = [] {
        CaseTexts x;
        const String path = "res://data/cases.json";
        if (!FileAccess::file_exists(path)) return x;
        const Variant root = JSON::parse_string(FileAccess::get_file_as_string(path));
        if (root.get_type() != Variant::ARRAY) return x;
        const Array list = root;
        for (int i = 0; i < list.size(); ++i) {
            const Dictionary c = list[i];
            const std::string id = utf8(c.get("id", ""));
            for (int k = 1; k < sots::kCaseKinds; ++k) {
                if (id != sots::case_id(k)) continue;
                x.title[k] = utf8(c.get("title", ""));
                x.book[k][1] = utf8(Dictionary(c.get("a", Dictionary())).get("book", ""));
                x.book[k][2] = utf8(Dictionary(c.get("b", Dictionary())).get("book", ""));
            }
        }
        return x;
    }();
    return t;
}

Dictionary SotsSettlement::get_case() const {
    Dictionary d;
    if (!ready() || sim_->case_kind() == sots::kCaseNone) return d;
    const int kind = sim_->case_kind(), a = sim_->case_subject(), b = sim_->case_other();
    auto name = [&](int id) {
        if (id < 0 || id >= get_person_count()) return String("someone");
        const sots::Person& p = sim_->people()[id];
        return gstr(p.first_name + " " + p.patronym);
    };
    const auto [va, vb] = sim_->case_votes();
    d["id"] = String(sots::case_id(kind));
    d["choice"] = sim_->case_choice();
    d["votes_a"] = va;
    d["votes_b"] = vb;
    d["days"] = std::max(0, sim_->params().ting_day - static_cast<int>(sim_->day_of_year()));
    if (kind == sots::kCaseInheritance) {
        d["head"] = name(a >= 0 ? sim_->household_head(a) : -1);
        d["heir"] = name(b);
        d["sibling"] = name(sim_->case_sibling());
    } else if (kind == sots::kCaseEpidemic) {
        d["sick_place"] = a >= 0 ? place_name(a) : String("A town along the trade route");
    } else if (kind == sots::kCaseRoad) {
        d["town"] = town_name_of(*sim_, a);
    } else if (kind == sots::kCasePoor) {
        d["homeless"] = sim_->homeless_people();
    } else if (kind == sots::kCaseGrainLoan) {
        d["place"] = place_name(a);
        d["amount"] = b;
    }
    return d;
}

String SotsSettlement::case_id(int kind) { return String(sots::case_id(kind)); }

Array SotsSettlement::get_case_effects() const {
    Array out;
    if (!ready()) return out;
    for (int k = 1; k < sots::kCaseKinds; ++k) {
        const int c = sim_->case_effect(k);
        if (c == 0 || !sim_->case_on(k, c)) continue;
        Dictionary d;
        d["id"] = String(sots::case_id(k));
        d["choice"] = c;
        d["days"] = sim_->case_until(k) - static_cast<int>(sim_->day_number_now());
        d["road_days"] = k == sots::kCaseRoad ? sim_->case_road_days() : 0;
        out.push_back(d);
    }
    return out;
}

Array SotsSettlement::get_loans() const {
    Array out;
    if (!ready()) return out;
    for (const sots::GrainLoan& l : sim_->loans()) {
        Dictionary d;
        d["name"] = place_name(l.place);
        d["amount"] = l.amount;
        d["sent"] = l.sent;
        d["days"] = l.due - static_cast<int>(sim_->day_number_now());
        d["late"] = l.late;
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::decide_case(int choice) { if (ready()) sim_->command_decide_case(choice); }
void SotsSettlement::debug_raise_case(int kind, int a, int b) { if (ready() && kind > 0 && kind < sots::kCaseKinds) sim_->debug_raise_case(kind, a, b); }
void SotsSettlement::debug_cases_in_villages() { if (ready()) sim_->debug_cases_in_villages(); }
void SotsSettlement::debug_decide_case() { if (ready()) sim_->debug_decide_case(); }

Dictionary SotsSettlement::get_politics() const {
    Dictionary d;
    if (!ready()) return d;
    d["policy"] = static_cast<int>(sim_->policy());
    d["policy_name"] = String::utf8(sots::policy_name(sim_->policy()));
    d["support"] = sim_->policy_support(sim_->policy());
    d["policy2"] = static_cast<int>(sim_->policy2());   // M76: med tingstue kan to lover gjelde
    d["policy2_name"] = String::utf8(sots::policy_name(sim_->policy2()));
    d["support2"] = sim_->policy_support(sim_->policy2());
    d["hall"] = std::any_of(sim_->buildings().begin(), sim_->buildings().end(), [&](const sots::Building& b) {
        return b.state == sots::BuildingState::Done && sim_->building_types()[b.type].thing_hall;
    });
    d["ting_day"] = sim_->params().ting_day;
    d["church"] = sim_->has_church();
    int farmers = 0, cottars = 0, farmer_hh = 0, cottar_hh = 0;
    for (size_t h = 0; h < sim_->households().size(); ++h) {
        int alive = 0;
        for (int m : sim_->households()[h].members) alive += sim_->people()[m].dead ? 0 : 1;
        if (alive == 0) continue;
        if (sim_->household_class(static_cast<int>(h)) == sots::HouseholdClass::Farmer) { farmers += alive; ++farmer_hh; }
        else { cottars += alive; ++cottar_hh; }
    }
    d["farmers"] = farmers;
    d["cottars"] = cottars;
    d["farmer_households"] = farmer_hh;
    d["cottar_households"] = cottar_hh;
    return d;
}

void SotsSettlement::set_heir_rule(int rule) {   // M54: 0 eldste barn, 1 eldste sønn
    if (ready()) sim_->set_heir_rule(rule);
}

int SotsSettlement::get_heir_rule() const { return ready() ? sim_->heir_rule() : 0; }

void SotsSettlement::set_policy(int policy) {   // M40: kommando, gjelder fra neste tick
    if (ready()) sim_->command_set_policy(policy);
}

void SotsSettlement::set_trade(int good, int mode, int level) {   // M39: kommando, gjelder fra neste tick
    if (ready()) sim_->command_set_trade(good, mode, level);
}

bool SotsSettlement::was_rebased() const { return ready() && sim_->rebased(); }   // feilliste: gammel dal

void SotsSettlement::set_horse_order(int n) {   // M42: kommando
    if (ready()) sim_->command_set_horse_order(n);
}

void SotsSettlement::debug_add_goods(int good, int n) {   // M42: bare tester og skjermbilder (som et skip)
    if (ready() && good >= 0 && good < sots::kGoodCount) sim_->receive_ship(static_cast<sots::Good>(good), n);
}

void SotsSettlement::set_work_priority(int kind, int priority) {
    if (ready() && kind >= 0 && kind < sots::kWorkKinds) sim_->command_set_priority(static_cast<sots::WorkKind>(kind), priority);
}

void SotsSettlement::debug_set_neighbours_explored(int mask) {   // M37
    if (ready()) sim_->debug_set_neighbours_explored(static_cast<uint8_t>(mask & 0xff));
}

// Bare for tester og skjermbilder: byggetomt → ferdig
void SotsSettlement::debug_finish_building(int id) {
    if (ready() && id >= 0 && id < static_cast<int>(sim_->buildings().size())) sim_->debug_finish_building(id);
}

void SotsSettlement::debug_bond(int a, int b, int delta, int cause) {   // M75
    if (ready() && std::min(a, b) >= 0 && std::max(a, b) < get_person_count()) sim_->debug_bond(a, b, delta, static_cast<uint8_t>(cause));
}

bool SotsSettlement::debug_reconcile(int a, int b) {
    return ready() && std::min(a, b) >= 0 && std::max(a, b) < get_person_count() && sim_->debug_reconcile(a, b);
}

void SotsSettlement::debug_kill(int id) {
    if (ready() && id >= 0 && id < static_cast<int>(sim_->people().size()) && !sim_->people()[id].dead)
        sim_->kill(id, sots::DeathCause::OldAge);
}

// M23: {person, name, x, y, carried, rotting, rot} for lik som ligger ute eller bæres (bæreren holder liket)
Array SotsSettlement::get_corpses() const {
    Array out;
    if (!ready()) return out;
    for (const sots::Corpse& c : sim_->corpses()) {
        if (c.state != sots::CorpseState::Lying && c.state != sots::CorpseState::Carried && c.state != sots::CorpseState::Missing) continue;
        const sots::Person& p = sim_->people()[c.person];
        Dictionary d;
        d["person"] = c.person;
        d["name"] = gstr(p.first_name + " " + p.patronym);
        const bool carried = c.state == sots::CorpseState::Carried && c.carrier >= 0;
        d["x"] = carried ? sim_->agents()[c.carrier].x : c.x;
        d["y"] = carried ? sim_->agents()[c.carrier].y : c.y;
        d["carried"] = carried;
        d["missing"] = c.state == sots::CorpseState::Missing;   // v1.05: restene av en savnet
        d["rotting"] = c.rot >= sim_->params().corpse_rot_days;
        d["rot"] = c.rot;
        out.push_back(d);
    }
    return out;
}

Dictionary SotsSettlement::get_weather() const {
    Dictionary d;
    static const char* kWeather[] = {"dry", "rain", "snow"};
    const int w = ready() ? static_cast<int>(sim_->weather()) : 0;
    d["weather"] = String::utf8(kWeather[w]);
    d["dry_streak"] = ready() ? sim_->dry_streak() : 0;
    d["wet_streak"] = ready() ? sim_->wet_streak() : 0;
    Array chance;
    for (int k = 1; k <= 3; ++k) chance.push_back(ready() ? sim_->rain_chance(k) : 0.f);
    d["rain_chance"] = chance;
    d["temperature"] = ready() ? sim_->temperature() : 0.f;   // v0.56: °C ved bygda
    d["snow_cm"] = ready() ? sim_->snow_cm() : 0.f;           // v0.56: snødekket
    d["precip_mm"] = ready() ? sim_->precip_mm() : 0.f;        // M73
    d["new_snow_cm"] = ready() ? sim_->new_snow_cm() : 0.f;
    d["ice"] = ready() && sim_->ice();                          // M57: is på innsjøer og små elver
    d["ice_unsafe"] = ready() && sim_->ice_unsafe();
    d["ice_days"] = ready() ? sim_->ice_days() : 0;
    d["sled"] = ready() && sim_->sled_on();
    d["horse_speed"] = ready() ? sim_->horse_speed() : 1.f;   // M73: 0 = hestene kommer ikke fram
    return d;
}

Dictionary SotsSettlement::get_overview() const {
    Dictionary d;
    if (!ready()) return d;
    const sots::Overview o = sim_->overview();
    d["adults"] = o.adults;
    d["children"] = o.children;
    d["elders"] = o.elders;
    d["houses"] = o.houses;
    d["beds"] = o.beds;
    d["beds_used"] = o.beds_used;
    d["homeless"] = o.homeless;
    d["grain"] = o.grain;
    d["firewood"] = o.firewood;
    d["grain_per_day"] = o.grain_per_day;
    d["firewood_per_day"] = o.firewood_per_day;
    d["food_days"] = o.food_days;
    d["firewood_days"] = o.firewood_days;
    d["births_year"] = o.births_year;
    d["deaths_year"] = o.deaths_year;
    d["sick"] = sim_->sick_count();                       // M51
    d["sick_deaths_year"] = sim_->sick_deaths_year();
    d["epidemic"] = sim_->epidemic_active();
    d["predator_taken_year"] = sim_->predator_taken_year();   // M52
    d["stone"] = o.stone;
    d["spoiled_year"] = o.spoiled_year;
    d["cows"] = o.cows;                   // M9
    d["loose_cows"] = o.loose_cows;
    d["hay"] = o.hay;
    d["cheese"] = o.cheese;
    d["fish"] = o.fish;   // M14
    d["flour"] = o.flour;   // M26
    d["planks"] = o.planks;   // M27
    d["ore"] = o.ore;         // M28
    d["meat"] = o.meat;       // M29
    d["bank_found"] = sim_->bank_found();   // M34
    d["bank_quality"] = sim_->valley().bank_quality;
    d["skrei_quality"] = sim_->valley().skrei_quality;
    d["skrei_season"] = sim_->skrei_season();
    d["boat_trips"] = sim_->boat_trips();
    d["boat_catch"] = sim_->boat_catch();
    d["flax"] = o.flax;       // M30
    d["clothes"] = o.clothes;
    d["clothes_on"] = o.clothes_on;
    d["sheep"] = o.sheep;     // M31
    d["goats"] = o.goats;     // M35
    d["pigs"] = o.pigs;
    d["horses"] = o.horses;
    d["hides"] = o.hides;
    d["horse_bonus"] = o.horse_bonus;
    d["wool"] = o.wool;
    d["clothes_per_day"] = o.clothes_per_day;
    d["iron"] = o.iron;
    d["tools"] = o.tools;
    d["iron_per_day"] = o.iron_per_day;
    d["explored_share"] = o.explored_share;   // M22
    {   // M37: nabodaler (finnes / utforsket)
        int n = 0, e = 0;
        for (int k = 0; k < 8; ++k) {
            n += (sim_->neighbour_dirs() >> k) & 1;
            e += (sim_->neighbours_explored() >> k) & 1;
        }
        d["neighbours"] = n;
        d["neighbours_explored"] = e;
    }
    {   // M39: handel
        d["trade_relation"] = sim_->trade_relation();
        d["trade_post"] = sim_->trade_post() >= 0;
    }
    {   // M42: glass og ovn i husene, slåmaskiner, penger
        int houses = 0, windows = 0, stoves = 0;
        for (const sots::Building& b : sim_->buildings()) {
            if (b.state != sots::BuildingState::Done || sim_->building_types()[b.type].housing <= 0) continue;
            ++houses;
            windows += sim_->has_windows(b);
            stoves += b.stove;
        }
        d["houses_done"] = houses;
        d["houses_windows"] = windows;
        d["houses_stove"] = stoves;
        d["mowers"] = sim_->mowers_in_use();
        d["rakes"] = sim_->rakes_in_use();   // M65
        d["ploughs"] = sim_->ploughs_in_use();
        d["thresher"] = sim_->threshing();
        d["shod"] = sim_->horses_shod();
        d["fine_tools"] = sim_->fine_tools();
        d["money"] = sim_->trade_credit();
        d["roads"] = sim_->road_tiles();   // M61
        d["road_plan"] = static_cast<int64_t>(sim_->road_plan().size());
        d["carts"] = static_cast<int64_t>(sim_->stock_in_stores(sots::Good::Cart));
        d["pack_saddles"] = static_cast<int64_t>(sim_->stock_in_stores(sots::Good::PackSaddle));
        d["carts_used"] = sim_->vehicles_in_use(sots::kVehicleCart);
        d["pack_used"] = sim_->vehicles_in_use(sots::kVehiclePack);
        d["sled"] = sim_->sled_on();   // M73
        d["horse_speed"] = sim_->horse_speed();
        d["town_services"] = sim_->town_services();   // M62
    }
    d["missing"] = o.missing;   // v1.05
    d["unburied"] = o.unburied;   // M23
    d["rotting"] = o.rotting;
    d["buried"] = o.buried;
    d["hay_per_day"] = o.hay_per_day;
    d["hay_days"] = o.hay_days;
    d["calves_year"] = o.calves_year;
    d["cows_died_year"] = o.cows_died_year;
    d["hay_drying"] = o.hay_drying;       // M10
    d["worn"] = o.worn;                   // M11
    d["cows_seter"] = o.cows_seter;       // M12
    d["mood_avg"] = o.mood_avg;           // M15
    d["grieving"] = o.grieving;
    d["moved_in_year"] = o.moved_in_year;   // M16
    d["moved_out_year"] = o.moved_out_year;
    d["unhappy_households"] = o.unhappy_households;
    d["year_kind"] = o.year_kind;                   // M18
    d["cow_price"] = sim_->params().cow_price;      // M21
    d["sheep_price"] = sim_->params().sheep_price;  // M31
    d["goat_price"] = sim_->params().goat_price;    // M35
    d["pig_price"] = sim_->params().pig_price;
    d["horse_price"] = sim_->params().horse_price;
    d["flood_exposed"] = o.flood_exposed;           // M17
    d["avalanche_exposed"] = o.avalanche_exposed;
    d["surge_exposed"] = o.surge_exposed;           // M36
    d["slide_exposed"] = o.slide_exposed;
    d["rock_exposed"] = o.rock_exposed;
    return d;
}

PackedByteArray SotsSettlement::save_state() const {
    PackedByteArray a;
    ERR_FAIL_COND_V_MSG(!ready(), a, "SotsSettlement: ingen bosetting å lagre");
    const std::vector<uint8_t> bytes = sim_->save();
    a.resize(static_cast<int64_t>(bytes.size()));
    std::memcpy(a.ptrw(), bytes.data(), bytes.size());
    return a;
}

bool SotsSettlement::load_state(const Ref<SotsValley>& valley, const Dictionary& data, const PackedByteArray& bytes) {
    load_error_ = "";
    if (valley.is_null()) {
        load_error_ = String::utf8("no valley");
        return false;
    }
    // Navnene leses inn i kopier: en mislykket lasting skal ikke røre bosettingen som går
    PackedStringArray old_traits = trait_names_, old_genes = gene_names_;
    std::vector<PackedStringArray> old_alleles = gene_alleles_, old_pheno = gene_phenotypes_;
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    std::string error = "invalid data";
    std::unique_ptr<sots::Settlement> sim;
    if (parse_data(data, pd, types, goods))
        sim = sots::Settlement::load(valley->get_shared(), pd, std::move(types), sots::SettlementParams(), bytes.ptr(),
                                     static_cast<size_t>(bytes.size()), &error, std::move(goods));
    if (!sim) {
        trait_names_ = old_traits;
        gene_names_ = old_genes;
        gene_alleles_ = old_alleles;
        gene_phenotypes_ = old_pheno;
        load_error_ = String::utf8(error.c_str());
        return false;
    }
    sim_ = std::move(sim);
    apply_goals(data);   // M46: eldre lagringer får målene; scenarioets mål står i lagringen
    return true;
}

bool SotsSettlement::parse_data(const Dictionary& data, sots::PeopleData& pd, std::vector<sots::BuildingType>& types,
                                std::vector<sots::GoodType>& goods) {
    Array male = data.get("male", Array());
    for (int i = 0; i < male.size(); ++i) {
        Dictionary m = male[i];
        pd.male.push_back({utf8(m.get("name", "")), utf8(m.get("genitive", ""))});
    }
    PackedStringArray female = data.get("female", PackedStringArray());
    for (int i = 0; i < female.size(); ++i) pd.female.push_back(utf8(female[i]));
    {   // M50: gårdsnavn
        const Dictionary farms = data.get("farms", Dictionary());
        farm_names_.assign(5, PackedStringArray());
        const char* cats[] = {"water", "slope", "high", "flat", "other"};
        for (int c = 0; c < 5; ++c) {
            farm_names_[c] = PackedStringArray(farms.get(cats[c], PackedStringArray()));
            if (farm_names_[c].size() > 0) pd.farm_counts[c] = std::min(16, static_cast<int>(farm_names_[c].size()));
        }
        farm_prefixes_ = data.get("farm_prefixes", PackedStringArray());
    }
    Array traits = data.get("traits", Array());
    trait_names_.clear();
    for (int i = 0; i < traits.size(); ++i) {
        trait_names_.push_back(String(Dictionary(traits[i]).get("name", "")));
        pd.trait_ids.push_back(utf8(Dictionary(traits[i]).get("id", "")));
    }
    pd.trait_count = static_cast<int>(trait_names_.size());
    Array genes = data.get("genes", Array());
    gene_names_.clear();
    gene_alleles_.clear();
    gene_phenotypes_.clear();
    for (int i = 0; i < genes.size(); ++i) {
        Dictionary g = genes[i];
        PackedStringArray alleles = g.get("alleles", PackedStringArray());
        pd.gene_allele_counts.push_back(static_cast<int>(alleles.size()));
        pd.gene_trait.push_back(sots::trait_index(pd, utf8(g.get("trait", ""))));
        gene_names_.push_back(String(g.get("name", "")));
        gene_alleles_.push_back(alleles);
        // M32: dominans, frekvenser (også per region) og navn på utseendet
        const String dom = g.get("dominance", "recessiv");
        pd.gene_dominance.push_back(dom == "dominant" ? sots::kGeneDominant : dom == "rangert" ? sots::kGeneRanked
                                                                                               : sots::kGeneRecessive);
        std::vector<float> freq;
        Array fa = g.get("freq", Array());
        for (int k = 0; k < fa.size(); ++k) freq.push_back(static_cast<float>(double(fa[k])));
        pd.gene_freq.push_back(freq);
        std::vector<std::vector<float>> by_region(sots::region_names().size());
        Dictionary rf = g.get("region_freq", Dictionary());
        for (size_t r = 0; r < by_region.size(); ++r) {
            const String key = String::utf8(sots::region_names()[r].c_str());
            if (!rf.has(key)) continue;
            Array ra = rf[key];
            for (int k = 0; k < ra.size(); ++k) by_region[r].push_back(static_cast<float>(double(ra[k])));
        }
        pd.gene_region_freq.push_back(by_region);
        gene_phenotypes_.push_back(PackedStringArray(g.get("phenotypes", PackedStringArray())));
    }
    for (int i = 0; i < genes.size(); ++i) {   // M58: hår- og øyefarge er grunntonen i utseendet
        const String id = Dictionary(genes[i]).get("id", "");
        if (id == "harfarge") pd.hair_gene = i;
        if (id == "oyefarge") pd.eye_gene = i;
    }
    {   // M58: utseendegenene
        const Dictionary looks = data.get("looks", Dictionary());
        const Array loci = looks.get("loci", Array());
        const Dictionary regions = looks.get("regions", Dictionary());
        for (int i = 0; i < loci.size(); ++i) {
            const Dictionary g = loci[i];
            sots::LookLocus l;
            l.id = utf8(g.get("id", ""));
            const String mode = g.get("mode", "blend");
            l.mode = mode == "extreme" ? sots::LookMode::Extreme : mode == "dominant_high" ? sots::LookMode::DominantHigh
                     : mode == "dominant_low" ? sots::LookMode::DominantLow : sots::LookMode::Blend;
            l.mean = static_cast<float>(double(g.get("mean", 0.5)));
            l.std = static_cast<float>(double(g.get("std", 0.2)));
            l.weight = static_cast<float>(double(g.get("weight", 0.3)));
            l.male_only = String(g.get("sex", "")) == "male";
            for (const std::string& name : sots::region_names()) {
                const Dictionary means = regions.get(String::utf8(name.c_str()), Dictionary());
                l.region_mean.push_back(static_cast<float>(double(means.get(g.get("id", ""), -1.0))));
            }
            pd.looks.push_back(l);
        }
    }
    ERR_FAIL_COND_V_MSG(pd.male.empty() || pd.female.empty(), false, "SotsSettlement: navnelistene er tomme");

    Array bt = data.get("buildings", Array());
    for (int i = 0; i < bt.size(); ++i) {
        Dictionary b = bt[i];
        sots::BuildingType t;
        t.id = utf8(b.get("id", ""));
        t.name = utf8(b.get("name", ""));
        t.w = b.get("w", 1);
        t.h = b.get("h", 1);
        t.min_w = read_int(b, "min_w", t.w);   // M11: størrelsesgrenser; uten dem er størrelsen fast
        t.max_w = read_int(b, "max_w", t.w);
        t.min_h = read_int(b, "min_h", t.h);
        t.max_h = read_int(b, "max_h", t.h);
        t.cost_timber = b.get("cost_timber", 0);
        t.work = b.get("work", 0);
        t.slots = b.get("slots", 0);
        t.walkable = b.get("walkable", false);
        t.radius = b.get("radius", 0);
        t.capacity_per_tile = b.get("capacity_per_tile", 0);
        t.housing = b.get("housing", 0);
        t.field = b.get("field", false);
        t.crop_days = read_int(b, "crop_days", 0);
        t.sow_ticks = read_int(b, "sow_ticks", 0);
        t.harvest_ticks = read_int(b, "harvest_ticks", 0);
        t.yield_per_tile = read_int(b, "yield_per_tile", 0);
        t.stack_capacity = read_int(b, "stack_capacity", 0);
        t.firewood_per_timber = read_int(b, "firewood_per_timber", 0);
        t.chop_ticks = read_int(b, "chop_ticks", 0);
        t.timber_capacity = read_int(b, "timber_capacity", 0);
        t.firewood_capacity = read_int(b, "firewood_capacity", 0);
        t.beds = read_int(b, "beds", 0);
        t.cost_stone = read_int(b, "cost_stone", 0);
        t.spoil_factor = static_cast<float>(double(b.get("spoil_factor", 1.0)));
        t.quarry = b.get("quarry", false);
        t.mill_water = b.get("mill_water", true);   // M28
        t.quarry_ticks = read_int(b, "quarry_ticks", 0);
        t.meadow = b.get("meadow", false);
        t.cows_capacity = read_int(b, "cows_capacity", 0);
        t.hay_capacity = read_int(b, "hay_capacity", 0);
        t.hay_rack = b.get("hay_rack", false);   // M10
        t.seter = b.get("seter", false);         // M12
        t.bridge = b.get("bridge", false);       // M13
        t.quay = b.get("quay", false);           // M70
        t.fishery = b.get("fishery", false);     // M14
        t.hunt = b.get("hunt", false);           // M29
        t.sheep = b.get("sheep", false);         // M31
        if (t.sheep) t.animal = sots::Animal::Sheep;
        if (b.has("animal")) {   // M35: "ku", "sau", "geit", "gris", "hest"
            int found = -1;
            for (int k = 0; k < 5; ++k)
                if (String(b["animal"]) == kAnimalKeys[k]) found = k;
            ERR_FAIL_COND_V_MSG(found < 0, false, "SotsSettlement: ukjent dyreart");
            t.animal = static_cast<sots::Animal>(found);
            t.sheep = t.animal == sots::Animal::Sheep;
        }
        t.fish_ticks = read_int(b, "fish_ticks", 0);
        t.explorer = b.get("explorer", false);   // M22
        t.prospect = b.get("prospect", 0);       // M33
        t.boat = b.get("boat", false);           // M34
        t.trade = b.get("trade", false);         // M39
        t.church = b.get("church", false);       // M40
        t.smithy = b.get("smithy", false);       // M45
        t.school = b.get("school", false);
        t.thing_hall = b.get("thing_hall", false);
        t.well = b.get("well", false);   // M47
        t.fish_rack = b.get("fish_rack", false);   // M48
        t.cost_planks = read_int(b, "cost_planks", 0);   // M42
        t.fine = b.get("fine", false);
        t.mill = b.get("mill", false);           // M26
        t.mill_ticks = read_int(b, "mill_ticks", 0);
        t.mill_batch = read_int(b, "mill_batch", 0);
        t.mill_yield = read_int(b, "mill_yield", 0);
        t.mill_in_capacity = read_int(b, "mill_in_capacity", 0);
        t.mill_extra_n = read_int(b, "mill_extra_n", 0);   // M49: kull i blesterovnen
        t.mill_tended = b.get("mill_tended", false);       // M49: kolmila
        t.pine = b.get("pine", false);                     // M49: tjærebrenneriet
        t.inn = b.get("inn", false);                       // M67: gjestgiveri
        t.min_rank = b.get("min_rank", 0);
        t.healer = b.get("healer", false);                 // M51: urtebua
        t.wolf_trap = b.get("wolf_trap", false);           // M52: ulvegrava
        t.retire_house = b.get("retire_house", false);     // M54: kårstua
        t.floats = b.get("floats", false);                 // M56: hogsten kan fløte
        t.boom = b.get("boom", false);                     // M56: lense
        for (const char* key : {"mill_in", "mill_out", "quarry_good", "field_crop", "mill_in2", "mill_in3", "mill_extra", "mill_out2"}) {   // M27: hva vasshjulet tar inn og gir ut; M28: bruddets vare
            if (!b.has(key)) continue;
            int found = -1;
            for (int g = 0; g < sots::kGoodCount; ++g)
                if (String(b[key]) == kGoodKeys[g]) found = g;
            ERR_FAIL_COND_V_MSG(found < 0, false, "SotsSettlement: ukjent vare i mill_in/mill_out/quarry_good/field_crop");
            const std::string k(key);
            (k == "mill_in" ? t.mill_in : k == "mill_out" ? t.mill_out : k == "quarry_good" ? t.quarry_good
             : k == "mill_in2" ? t.mill_in2 : k == "mill_in3" ? t.mill_in3 : k == "mill_out2" ? t.mill_out2 : k == "mill_extra" ? t.mill_extra   // M49
             : t.field_crop) = static_cast<sots::Good>(found);
            if (k == "mill_in2") t.mill_alt = true;   // M31: vevstua tar også ull
            if (k == "mill_out2") t.mill_two = true;   // M65: smia
            if (k == "mill_in3") t.mill_alt3 = true;  // M35: og skinn
        }
        t.graveyard = b.get("graveyard", false);   // M23
        t.auto_place = b.get("auto", false);
        if (b.has("options")) {   // M25: byggevalg
            const Array o = b["options"];
            t.options = 0;
            for (int k = 0; k < o.size(); ++k) {
                const String n = o[k];
                t.options |= option_bit(n);
            }
        }
        t.turf_roof = String(b.get("roof", "spon")) == "torv";   // M45
        t.upgrade = utf8(String(b.get("upgrade", "")));
        t.upgrade_speed = b.get("upgrade_speed", 1.0);   // M45: hva oppgraderingen gir
        t.upgrade_yield = b.get("upgrade_yield", 1.0);
        t.upgrade_slots = b.get("upgrade_slots", 1.0);
        t.upgrade_milk = b.get("upgrade_milk", 1.0);
        t.upgrade_reach = b.get("upgrade_reach", 1.0);
        t.upgrade_firewood = b.get("upgrade_firewood", 0);
        if (b.has("upgrade_cost")) {   // [tømmer, stein, bord, arbeid]
            const Array u = b["upgrade_cost"];
            if (u.size() >= 4) {
                t.upgrade_timber = u[0];
                t.upgrade_stone = u[1];
                t.upgrade_planks = u[2];
                t.upgrade_work = u[3];
            }
        }
        {   // M19: voll
            const String g = b.get("guard", String());
            t.guard = g == "flom" ? 1 : g == "ras" ? 2 : 0;
            ERR_FAIL_COND_V_MSG(!g.is_empty() && t.guard == 0, false, "SotsSettlement: ukjent guard (flom/ras)");
            t.guard_reach = read_int(b, "guard_reach", 0);
        }
        t.milk_ticks = read_int(b, "milk_ticks", 0);
        Array acc = b.get("accepts", Array());
        for (int k = 0; k < acc.size(); ++k) {
            int found = -1;
            for (int g = 0; g < sots::kGoodCount; ++g)
                if (String(acc[k]) == kGoodKeys[g]) found = g;
            ERR_FAIL_COND_V_MSG(found < 0, false, "SotsSettlement: ukjent vare i accepts");
            t.accepts.push_back(static_cast<sots::Good>(found));
        }
        ERR_FAIL_COND_V_MSG(t.id.empty() || t.w < 1 || t.h < 1, false, "SotsSettlement: ugyldig byggtype");
        types.push_back(t);
    }
    if (types.empty()) types = sots::default_building_types();
    // Varer: fast rekkefølge (tømmer, ved, korn); data fra goods.json overstyrer vekt og bæremengde
    goods = sots::default_goods();
    Array gd = data.get("goods", Array());
    for (int i = 0; i < gd.size(); ++i) {
        Dictionary g = gd[i];
        const std::string id = utf8(g.get("id", ""));
        bool known = false;
        for (sots::GoodType& k : goods)
            if (k.id == id) {
                k.name = utf8(g.get("name", gstr(k.name)));
                k.weight = read_int(g, "weight", k.weight);
                k.carry = read_int(g, "carry", k.carry);
                k.value = static_cast<float>(static_cast<double>(g.get("value", k.value)));   // M39
                k.load = read_int(g, "load", k.load);   // M73
                if (g.has("freight")) {
                    static const char* kFreight[] = {"hand", "pack", "cart", "roll", "walk"};
                    const std::string f = utf8(g["freight"]);
                    const auto it = std::find(std::begin(kFreight), std::end(kFreight), f);
                    ERR_FAIL_COND_V_MSG(it == std::end(kFreight), false, "SotsSettlement: ukjent freight i goods.json");
                    k.freight = static_cast<sots::Freight>(it - std::begin(kFreight));
                }
                known = true;
            }
        ERR_FAIL_COND_V_MSG(!known, false, "SotsSettlement: ukjent vare i goods.json");
    }
    return true;
}

void SotsSettlement::step(int n) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    for (int i = 0; i < n; ++i) sim_->step();
}

int64_t SotsSettlement::get_tick() const { return ready() ? sim_->tick() : 0; }

Dictionary SotsSettlement::get_calendar() const {
    Dictionary d;
    sots::Calendar c = ready() ? sim_->calendar() : sots::Calendar{0, 0};
    d["day"] = c.day;
    d["year"] = c.year;
    const int season = ready() ? static_cast<int>(sim_->season()) : 0;
    d["season"] = String::utf8(kSeasonNames[season]);
    d["season_day"] = c.day - kSeasonStart[season];
    static const char* kHolidayNames[] = {"", "Yule", "Midsummer", "Haymaking feast"};   // M55
    d["holiday"] = String::utf8(kHolidayNames[ready() ? std::clamp(sim_->holiday_today(), 0, 3) : 0]);
    return d;
}

// M55: høytidene – hvilke som holdes (bitsett 1 jul, 2 sankthans, 4 slåttegilde), dagens, humøret og bålplassen
Dictionary SotsSettlement::get_holidays() const {
    Dictionary d;
    if (!ready()) return d;
    d["on"] = sim_->holidays_on();
    d["today"] = sim_->holiday_today();
    d["mood"] = sim_->holiday_mood();
    const auto [bx, by] = sim_->bonfire_spot();
    d["bonfire"] = Vector2i(bx, by);
    const sots::SettlementParams& p = sim_->params();
    d["yule_first"] = p.yule_first;
    d["yule_last"] = p.yule_last;
    d["yule_ale_day"] = p.yule_ale_day;
    d["midsummer_day"] = p.midsummer_day;
    d["ale_grain"] = p.yule_ale_grain;
    return d;
}

// ---- M60–M62: stier, veier, redskap og tettsteder ----
Ref<Image> SotsSettlement::get_track_image() const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const auto& g = sim_->tracks();
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(g.size()));
    memcpy(bytes.ptrw(), g.d.data(), g.size());
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_R8, bytes);
}

PackedInt32Array SotsSettlement::take_track_changes() {
    PackedInt32Array a;
    if (ready()) for (int i : sim_->take_track_changes()) a.push_back(i);
    return a;
}

int SotsSettlement::get_track(int x, int y) const { return ready() ? sim_->track_at(x, y) : 0; }

PackedInt32Array SotsSettlement::get_road_route(int ax, int ay, int bx, int by) const {
    PackedInt32Array a;
    if (ready()) for (int i : sim_->road_route(ax, ay, bx, by)) a.push_back(i);
    return a;
}

static std::vector<int> to_tiles(const PackedInt32Array& tiles) {
    std::vector<int> v;
    for (int64_t k = 0; k < tiles.size(); ++k) v.push_back(tiles[k]);
    return v;
}

int SotsSettlement::get_road_work(const PackedInt32Array& tiles) const { return ready() ? sim_->road_work(to_tiles(tiles)) : 0; }
void SotsSettlement::build_road(const PackedInt32Array& tiles) { if (ready()) sim_->command_build_road(to_tiles(tiles)); }
void SotsSettlement::remove_road(int x, int y, int w, int h) { if (ready()) sim_->command_remove_road(x, y, w, h); }

PackedInt32Array SotsSettlement::get_road_plan() const {
    PackedInt32Array a;
    if (ready()) for (const auto& kv : sim_->road_plan()) a.push_back(kv.first);
    return a;
}

PackedByteArray SotsSettlement::get_vehicles() const {
    PackedByteArray a;
    if (ready()) for (const auto& ag : sim_->agents()) a.push_back(ag.job.vehicle);
    return a;
}

// Ruta på dalkanten der veien til det valgte tettstedet går ut, (-1, -1) uten et slikt sted
Vector2i SotsSettlement::get_market_exit() const {
    const int t = ready() ? sim_->market_exit_tile() : -1;
    return t < 0 ? Vector2i(-1, -1) : Vector2i(t % sim_->valley().w, t / sim_->valley().w);
}

void SotsSettlement::set_trade_partner(int link) { if (ready()) sim_->command_set_partner(link); }
void SotsSettlement::debug_set_track(int x, int y, int level) { if (ready()) sim_->debug_set_track(x, y, level); }

static const char* const kCropKeys[] = {"grain", "potatoes", "flax", "fallow", "rotate", "own"};   // M74: CropKind

void SotsSettlement::set_crop(int id, const String& crop) {
    if (!ready()) return;
    for (int k = 0; k <= sots::kCropOwn; ++k)
        if (crop == String(kCropKeys[k])) { sim_->command_set_crop(id, static_cast<uint8_t>(k)); return; }
    ERR_FAIL_MSG("SotsSettlement: ukjent vekst");
}

void SotsSettlement::debug_set_soil(int id, float soil) { if (ready()) sim_->debug_set_soil(id, soil); }

Ref<Image> SotsSettlement::get_soil_image(float lo, float hi) const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const int w = sim_->valley().w, h = sim_->valley().h;
    PackedByteArray bytes;
    bool any = false;
    for (const sots::Building& b : sim_->buildings()) {
        const sots::BuildingType& t = sim_->building_types()[b.type];
        if (b.state != sots::BuildingState::Done || !t.field || t.meadow) continue;
        if (!any) { bytes.resize(static_cast<int64_t>(w) * h * 4); bytes.fill(0); any = true; }
        const uint8_t v = static_cast<uint8_t>(std::lround(255.f * std::clamp((b.soil - lo) / std::max(0.01f, hi - lo), 0.f, 1.f)));
        uint8_t* out = bytes.ptrw();
        for (int y = b.y; y < b.y + b.h; ++y)
            for (int x = b.x; x < b.x + b.w; ++x)
                if (b.covers(x, y)) {
                    uint8_t* p = out + (static_cast<int64_t>(y) * w + x) * 4;
                    p[0] = p[1] = p[2] = v;
                    p[3] = 255;
                }
    }
    return any ? Image::create_from_data(w, h, false, Image::FORMAT_RGBA8, bytes) : Ref<Image>();
}

void SotsSettlement::set_float_logs(int id, bool on) {   // M56
    if (ready()) sim_->command_set_float(id, on);
}

Array SotsSettlement::get_floating() const {
    Array a;
    if (!ready()) return a;
    const int w = sim_->valley().w;
    for (const auto& g : sim_->floating()) a.push_back(Vector3i(g.tile % w, g.tile / w, g.count));
    return a;
}

Dictionary SotsSettlement::get_float_info() const {
    Dictionary d;
    if (!ready()) return d;
    d["season"] = sim_->float_season();
    d["floating"] = sim_->floating_count();
    d["arrived"] = sim_->float_arrived();
    d["lost"] = sim_->float_lost();
    return d;
}

void SotsSettlement::debug_float_logs(int x, int y, int n) {
    if (ready() && x >= 0 && y >= 0 && x < sim_->valley().w && y < sim_->valley().h) sim_->debug_float_logs(y * sim_->valley().w + x, n);
}

void SotsSettlement::debug_set_float_season(bool on) {
    if (ready()) sim_->debug_set_float_season(on);
}

bool SotsSettlement::is_floatable(int x, int y) const {
    if (!ready() || x < 0 || y < 0 || x >= sim_->valley().w || y >= sim_->valley().h) return false;
    return sim_->floatable(y * sim_->valley().w + x);
}

int SotsSettlement::debug_region_at(float x, float y) const { return ready() ? sim_->debug_region_at(x, y) : -1; }
int SotsSettlement::get_home_region() const { return ready() ? sim_->home_region() : -1; }

void SotsSettlement::debug_set_ice(bool on, int days) {   // M57
    if (ready()) sim_->debug_set_ice(on, days);
}

void SotsSettlement::debug_set_snow(float cm) {
    if (ready()) sim_->debug_set_snow(cm);
}

void SotsSettlement::set_holidays_on(int bits) {
    if (ready()) sim_->set_holidays_on(bits);
}

Vector2i SotsSettlement::get_origin() const { return ready() ? Vector2i(sim_->origin_x(), sim_->origin_y()) : Vector2i(-1, -1); }

int SotsSettlement::get_person_count() const { return ready() ? static_cast<int>(sim_->people().size()) : 0; }

PackedVector2Array SotsSettlement::get_positions() const {
    PackedVector2Array a;
    if (!ready()) return a;
    a.resize(static_cast<int64_t>(sim_->agents().size()));
    for (size_t i = 0; i < sim_->agents().size(); ++i) a.set(i, Vector2(sim_->agents()[i].x, sim_->agents()[i].y));
    return a;
}

// M41: jobbslaget per person (JobKind), for arbeidslydene
PackedByteArray SotsSettlement::get_job_kinds() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (auto& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.job.kind));
    return a;
}

PackedByteArray SotsSettlement::get_states() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (auto& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.state));
    return a;
}

PackedByteArray SotsSettlement::get_sexes() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (auto& p : sim_->people()) a.push_back(static_cast<uint8_t>(p.sex));
    return a;
}

PackedFloat32Array SotsSettlement::get_ages() const {
    PackedFloat32Array a;
    if (!ready()) return a;
    for (auto& p : sim_->people())
        a.push_back(static_cast<float>(static_cast<double>(sim_->tick() - p.birth_tick) / sots::kTicksPerLifeYear));
    return a;
}

Variant SotsSettlement::person_ref(int id) const {
    if (id < 0 || id >= get_person_count()) return Variant();
    const sots::Person& p = sim_->people()[id];
    Dictionary d;
    d["id"] = id;
    d["name"] = gstr(p.first_name + " " + p.patronym);
    d["dead"] = p.dead;
    d["moved"] = p.death_cause == sots::DeathCause::MovedAway;   // M16
    d["moved_to"] = place_name(p.moved_to);   // M72
    return d;
}

// Livshistorie: arbeid som er gjort, varer båret, byggetimer, strekning og hendelser med dato (eldste først)
Dictionary SotsSettlement::get_life(int id) const {
    Dictionary d;
    if (!ready() || id < 0 || id >= get_person_count()) return d;
    const sots::PersonLog& lg = sim_->life_log(id);
    static const char* kWork[] = {
        "", "Loads delivered to store", "Logs picked up", "Trees felled", "Loads to building sites", "Building shifts",
        "Trees and boulders cleared", "Loads to store", "Meals", "Times warmed up", "Tiles sown", "Tiles harvested",
        "Loads from fields and stacks", "Logs fetched to the woodshed", "Times split firewood", "Loads of firewood to houses",
        "Times broke stone or ore", "Loads of hay to the cowshed", "Times milked and made cheese", "Loads of grass hung on the hesje",
        "Repairs", "Catching trips (fishing and hunting)", "Areas explored", "Graves dug", "Funerals attended",
        "Loads of manure to the fields", "Loads to mill, saw and loom", "Times milled, sawed, smelted or wove",
        "Loads of grain moved to the granary", "Window panes and stoves fitted",
        "Times fought a fire", "Loads of fish hung on the drying rack", "Loads of stockfish taken down",   // M47, M48
        "Logs put in the river",   // M56
        "Road tiles built", "Trade trips to town",   // M61, M62
        "Loads carried from the trading post", "Loads carried to the trading post",
        "Days of work on the road out of the valley",   // M73
        "Journeys to a new home", "Trips with help for a neighbour"};   // M72
    static_assert(sizeof(kWork) / sizeof(kWork[0]) == sots::kJobKindCount, "ett navn per JobKind");
    Array work;
    for (int k = 1; k < sots::kJobKindCount; ++k) {
        if (lg.done[k] <= 0) continue;
        Dictionary w;
        w["text"] = String::utf8(kWork[k]);
        w["n"] = lg.done[k];
        work.push_back(w);
    }
    d["work"] = work;
    Dictionary carried;
    for (int g = 0; g < sots::kGoodCount; ++g)
        if (lg.carried[g] > 0) carried[kGoodKeys[g]] = lg.carried[g];
    d["carried"] = carried;
    d["build_hours"] = lg.build_ticks * 24.0 / sim_->ticks_per_day();
    d["walked_tiles"] = lg.walked;
    static const char* kSeason[] = {"spring", "summer", "autumn", "winter"};
    Array events;
    for (const sots::LifeEvent& e : lg.events) {
        Dictionary ev;
        const int64_t in_year = e.tick % sots::kTicksPerYear;
        const int day = static_cast<int>(in_year * 365 / sots::kTicksPerYear);
        const int season = day < 60 ? 0 : day < 150 ? 1 : day < 210 ? 2 : 3;
        const int season_start[] = {0, 60, 150, 210};
        ev["tick"] = e.tick;
        ev["date"] = String::utf8((std::string("Year ") + std::to_string(e.tick / sots::kTicksPerYear + 1) + ", " +
                                   kSeason[season] + " day " + std::to_string(day - season_start[season] + 1)).c_str());
        auto name = [&](int p) -> String {
            if (p < 0 || p >= get_person_count()) return String("?");
            const sots::Person& q = sim_->people()[p];
            return gstr(q.first_name + " " + q.patronym);
        };
        String text;
        switch (e.kind) {
            case sots::LifeKind::Arrived: text = String::utf8("Came to the valley as a settler"); break;
            case sots::LifeKind::Born: text = String::utf8("Born, child of ") + name(e.a); break;
            case sots::LifeKind::Married: text = String::utf8("Married ") + name(e.a); break;
            case sots::LifeKind::Child: text = String::utf8("Had a child, ") + name(e.a); break;
            case sots::LifeKind::Workplace: text = String::utf8("Started work at ") + building_label(e.a); break;
            case sots::LifeKind::LostKin: text = String::utf8("Lost ") + name(e.a); break;
            case sots::LifeKind::Widowed: text = String::utf8("Widowed by the death of ") + name(e.a); break;
            case sots::LifeKind::Skilled: {   // M53
                static const char* kSkilled[] = {"woodcutter", "farmer", "builder", "craftsman", "hunter and fisher", "stockman"};
                text = String::utf8(e.a % 100 >= 80 ? "Became a master " : "Became a skilled ") +
                       String::utf8(kSkilled[std::clamp(e.a / 100, 0, 5)]);
                break;
            }
            case sots::LifeKind::TookFarm: text = String::utf8("Took over the farm ") + building_label(e.a); break;   // M54
            case sots::LifeKind::Retired:
                text = e.a >= 0 ? String::utf8("Handed over the farm and moved to ") + building_label(e.a)
                                : String::utf8("Handed over the farm and stayed on as a retired lodger");
                break;
            case sots::LifeKind::Marked:   // M58
                text = String::utf8(e.a == sots::kMarkScar ? "Escaped a slide with a scar on the cheek"
                                    : e.a == sots::kMarkBurn ? "Burned in a house fire"
                                    : e.a == sots::kMarkPox  ? "Survived the epidemic, but the pockmarks stayed"
                                                             : "Nearly froze to death; the nose was frostbitten");
                break;
            case sots::LifeKind::Died:
                if (sim_->missing(id)) { text = String::utf8("Never came home, and is missing"); break; }   // v1.05
                text = String::utf8("Died of ") + String::utf8(kDeathCauses[std::clamp(e.a, 0, static_cast<int>(sizeof(kDeathCauses) / sizeof(kDeathCauses[0])) - 1)]);
                break;
            case sots::LifeKind::Funeral:
                text = String::utf8("Buried, ") + String::num_int64(e.a) + String::utf8(" mourners");
                break;
            case sots::LifeKind::Emigrated: text = String::utf8("Moved away from the settlement"); break;
            case sots::LifeKind::Immigrated: text = String::utf8("Moved to the settlement"); break;
            case sots::LifeKind::Friend: text = String("Became friends with ") + name(e.a); break;   // M75
            case sots::LifeKind::Foe: text = String("Fell out with ") + name(e.a); break;
            case sots::LifeKind::MovedFrom: text = String("Moved here from ") + (e.a == sim_->place() ? String("this settlement") : place_name(e.a)); break;   // M72
            case sots::LifeKind::MovedTo: text = e.a == sim_->place() ? String("Moved to this settlement") : String("Moved to ") + place_name(e.a); break;
        }
        ev["text"] = text;
        events.push_back(ev);
    }
    d["events"] = events;
    return d;
}

Dictionary SotsSettlement::get_family_tree(int id) const {
    Dictionary d;
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), d, "SotsSettlement: ukjent person");
    const auto& people = sim_->people();
    auto refs = [&](const std::vector<int>& ids) {
        Array a;
        for (int i : ids)
            if (i >= 0) a.push_back(person_ref(i));
        return a;
    };
    const sots::Person& p = people[id];
    std::vector<int> parents{p.father, p.mother}, grand, grandkids;
    for (int par : parents)
        if (par >= 0) { grand.push_back(people[par].father); grand.push_back(people[par].mother); }
    for (int c : p.children)
        for (int g : people[c].children) grandkids.push_back(g);
    d["grandparents"] = refs(grand);
    d["parents"] = refs(parents);
    d["self"] = refs({id});
    d["partner"] = refs({p.partner});
    d["siblings"] = refs(sim_->siblings(id));
    d["children"] = refs(p.children);
    d["grandchildren"] = refs(grandkids);
    return d;
}

Dictionary SotsSettlement::get_look(int id) const { return get_look_at_age(id, -1.0); }

String SotsSettlement::describe_look(int id) const {
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), String(), "SotsSettlement: ukjent person");
    return String::utf8(sim_->describe_look(id).c_str());
}

Dictionary SotsSettlement::get_look_at_age(int id, double age) const {
    Dictionary d;
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), d, "SotsSettlement: ukjent person");
    const sots::Look l = sim_->build_look(id, age);
    Dictionary look;
    for (const auto& [k, v] : l.values) look[String::utf8(k.c_str())] = v;
    d["id"] = id;
    d["sex"] = l.sex == sots::Sex::Male ? "male" : "female";
    d["age"] = l.age;
    d["region"] = l.region >= 0 ? String::utf8(sots::region_names()[l.region].c_str()) : String();
    d["look"] = look;
    d["mood"] = String(l.mood);
    Dictionary dress;
    PackedStringArray marks;   // fase 2
    if (l.marks & sots::kMarkScar) marks.push_back("scar");
    if (l.marks & sots::kMarkBurn) marks.push_back("burn");
    if (l.marks & sots::kMarkPox) marks.push_back("pox");
    if (l.marks & sots::kMarkFrost) marks.push_back("frost");
    d["marks"] = marks;
    dress["farmer"] = l.farmer;
    dress["winter"] = l.winter;
    dress["wool"] = l.wool;
    dress["leather"] = l.leather;
    d["dress"] = dress;
    d["key"] = static_cast<int64_t>(sots::look_key(l));
    return d;
}

Dictionary SotsSettlement::get_person(int id) const {
    Dictionary d;
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), d, "SotsSettlement: ukjent person");
    const sots::Person& p = sim_->people()[id];
    const sots::Agent& a = sim_->agents()[id];
    d["id"] = id;
    d["name"] = gstr(p.first_name + " " + p.patronym);
    d["first_name"] = gstr(p.first_name);
    d["patronym"] = gstr(p.patronym);
    d["sex"] = p.sex == sots::Sex::Male ? "man" : "woman";
    d["age"] = sim_->life_age(id);
    d["pregnant"] = sim_->pregnant(id);
    d["look_key"] = static_cast<int64_t>(sots::look_key(sim_->build_look(id)));   // M58
    {   // M53: ferdighetene (0–100) i rekkefølgen hogst, jordbruk, bygging, håndverk, fangst, stell
        PackedInt32Array sk;
        for (int k = 0; k < sots::kSkillCount; ++k) sk.push_back(p.skills[k]);
        d["skills"] = sk;
    }
    {   // M51: sykdom
        static const char* kSick[] = {"", "a cold", "pneumonia", "dysentery", "the epidemic"};
        const sots::Sickness& k = sim_->sickness_of(id);
        d["sick"] = String::utf8(kSick[std::min<int>(k.kind, 4)]);
        d["sick_day"] = static_cast<int>(k.progress) + 1;
        d["sick_days"] = static_cast<int>(k.length + 0.5f);
        d["sick_severity"] = k.severity;
        d["healer_near"] = k.kind != 0 && sim_->healer_near(id);
    }
    d["stunted"] = p.stunted;
    Array genes;
    for (size_t g = 0; g < p.genome.genes.size(); ++g) {
        Dictionary gd;
        gd["name"] = g < static_cast<size_t>(gene_names_.size()) ? gene_names_[g] : String::num_int64(g);
        String al;
        for (uint8_t a : p.genome.genes[g]) {
            const bool known = g < gene_alleles_.size() && a < gene_alleles_[g].size();
            al += known ? gene_alleles_[g][a] : String::num_int64(a);
        }
        gd["alleles"] = al;
        gd["expressed"] = sots::gene_expressed(sim_->people_data(), p.genome, static_cast<int>(g));   // M32: dominans
        const int ph = sots::gene_phenotype(p.genome, static_cast<int>(g));
        gd["phenotype"] = g < gene_phenotypes_.size() && ph < gene_phenotypes_[g].size() ? gene_phenotypes_[g][ph] : String();
        genes.push_back(gd);
    }
    d["genes"] = genes;
    Array sibs;
    for (int s : sim_->siblings(id)) sibs.push_back(person_ref(s));
    d["siblings"] = sibs;
    PackedStringArray traits;
    for (int t : p.traits) traits.push_back(t < trait_names_.size() ? trait_names_[t] : String::num_int64(t));
    d["traits"] = traits;
    d["household"] = p.household;
    d["mother"] = person_ref(p.mother);
    d["father"] = person_ref(p.father);
    d["partner"] = person_ref(p.partner);
    Array children;
    for (int c : p.children) children.push_back(person_ref(c));
    d["children"] = children;
    d["state"] = String::utf8(kStateNames[static_cast<int>(a.state)]);
    d["job"] = job_text(id);
    d["task"] = task_text(id);
    d["class"] = String::utf8(sim_->household_class(p.household) == sots::HouseholdClass::Farmer ? "farmer" : "cottar");   // M40
    d["retired"] = p.kaar;   // M54: kårfolk
    d["carrying"] = a.carry;
    d["carrying_good"] = a.carry > 0 ? good_name(static_cast<int>(a.carry_good)) : String();
    d["target"] = Vector2i(a.tx, a.ty);
    const sots::Needs& n = sim_->needs()[id];
    d["hunger"] = n.hunger;
    d["packed"] = n.packed;   // v0.93: niste
    d["warmth"] = n.warmth;
    d["health"] = n.health;
    d["dead"] = p.dead;
    d["missing"] = p.dead && sim_->missing(id);   // v1.05
    d["death_cause"] = String::utf8(kDeathCauses[static_cast<int>(p.death_cause)]);
    // M16: flyttet, og hvor lenge husstanden har vært misfornøyd (dager igjen = leave_days − unhappy_days)
    d["moved"] = p.death_cause == sots::DeathCause::MovedAway;
    d["moved_to"] = place_name(p.moved_to);   // M72
    d["came_from"] = place_name(p.came_from);
    d["came_year"] = 0;
    for (const sots::LifeEvent& e : sim_->life_log(id).events)
        if (e.kind == sots::LifeKind::MovedFrom) d["came_year"] = static_cast<int>(e.tick / sots::kTicksPerYear) + 1;
    d["leaving"] = sim_->departing(id);
    static const char* const kBondWhy[] = {"", "work together", "neighbours", "put out the fire", "came to the funeral", "the inheritance",
                                           "the fire that spread", "the assembly", "a quarrel"};   // M75, BondCause
    Array friends, foes;   // {id, name, value, why}, sterkest først
    std::vector<sots::Bond> bonds = p.dead ? std::vector<sots::Bond>{} : p.bonds;
    std::stable_sort(bonds.begin(), bonds.end(), [](const sots::Bond& a, const sots::Bond& b) { return std::abs(a.value) > std::abs(b.value); });
    for (const sots::Bond& b : bonds) {
        const bool friendly = b.value >= sim_->params().bond_friend;
        if (!friendly && b.value > sim_->params().bond_foe) continue;
        const sots::Person& o = sim_->people()[b.other];
        Dictionary k;
        k["id"] = b.other;
        k["name"] = gstr(o.first_name + " " + o.patronym);
        k["value"] = static_cast<int>(b.value);
        k["why"] = String(kBondWhy[std::min<size_t>(b.cause, std::size(kBondWhy) - 1)]);
        (friendly ? friends : foes).push_back(k);
    }
    d["friends"] = friends;
    d["foes"] = foes;
    const int hh = p.household;
    const int unhappy = hh >= 0 && hh < static_cast<int>(sim_->households().size()) ? sim_->households()[hh].unhappy_days : 0;
    d["unhappy_days"] = unhappy;
    d["leave_in_days"] = unhappy > 0 ? sim_->params().leave_days - unhappy : -1;
    // M15: humør og sorg; grunnene hentes med get_mood_reasons (bare for personpanelet, avklaring 9)
    d["mood"] = n.mood;
    d["grief"] = n.grief;
    String grief_for;
    if (n.grief_for >= 0 && n.grief_for < get_person_count()) {
        const sots::Person& g = sim_->people()[n.grief_for];
        grief_for = gstr(g.first_name + " " + g.patronym);
    }
    d["grief_for"] = grief_for;
    return d;
}

// M15: grunnene til humørmålet som norske tekster, i kjernens faste rekkefølge (hus, sult, kulde, kost, sorg)
PackedStringArray SotsSettlement::get_mood_reasons(int id) const {
    if (!ready() || id < 0 || id >= get_person_count() || sim_->people()[id].dead) return PackedStringArray();
    const sots::Needs& n = sim_->needs()[id];
    String grief_for;
    if (n.grief_for >= 0 && n.grief_for < get_person_count()) {
        const sots::Person& g = sim_->people()[n.grief_for];
        grief_for = gstr(g.first_name + " " + g.patronym);
    }
    PackedStringArray reasons;
    for (const sots::MoodPart& m : sim_->mood_parts(id)) {
        switch (m.reason) {
            case sots::MoodReason::House: reasons.push_back(String::utf8("has a house")); break;
            case sots::MoodReason::NoHouse: reasons.push_back(String::utf8("no house")); break;
            case sots::MoodReason::Hungry: reasons.push_back(String::utf8("hungry")); break;
            case sots::MoodReason::Cold: reasons.push_back(String::utf8("cold")); break;
            case sots::MoodReason::Variety: reasons.push_back(String::utf8("varied food")); break;
            case sots::MoodReason::Grief:
                reasons.push_back(grief_for.is_empty() ? String::utf8("grieving") : String::utf8("grieving for ") + grief_for);
                break;
            case sots::MoodReason::Corpses: reasons.push_back(String::utf8("bodies rotting in the settlement")); break;   // M23
            case sots::MoodReason::Church:   // M40
                reasons.push_back(String::utf8(m.value > 0 ? "church nearby" : "long way to church (church duty)"));
                break;
            case sots::MoodReason::Windows: reasons.push_back(String::utf8("bright windows")); break;   // M42
            case sots::MoodReason::Smoke: reasons.push_back(String::utf8("smoke in the house (open hearth)")); break;
            case sots::MoodReason::FineHouse: reasons.push_back(String::utf8("fine house")); break;
            case sots::MoodReason::Gallery: reasons.push_back(String("the gallery")); break;   // M45
            case sots::MoodReason::Privy: reasons.push_back(String("the privy")); break;
            case sots::MoodReason::Decor: reasons.push_back(String::utf8("decoration and rose painting nearby")); break;
            case sots::MoodReason::Fire: reasons.push_back(String::utf8("the house burned down")); break;   // M47
            case sots::MoodReason::Sickness: reasons.push_back(String::utf8("someone at home is sick")); break;   // M51
            case sots::MoodReason::News: reasons.push_back(String::utf8("letters and news from town")); break;   // M62
            case sots::MoodReason::Case: reasons.push_back(String("what the assembly decided")); break;   // M76
            case sots::MoodReason::Friends: reasons.push_back(String("good friends")); break;   // M75
            case sots::MoodReason::Feud: reasons.push_back(String("an enemy close by")); break;
            case sots::MoodReason::Holiday:   // M55
                reasons.push_back(String::utf8(m.value > 0 ? "the holiday" : "a poor Yule"));
                break;
            case sots::MoodReason::Kaar:   // M54
                reasons.push_back(String::utf8(m.value > 0 ? "a good retirement in their own cottage"
                                                               : "retired without a cottage of their own"));
                break;
            case sots::MoodReason::Policy:
                reasons.push_back(String::utf8("settlement law: ") + String::utf8(sots::policy_name(sim_->policy())) +
                                  (sim_->policy2() == sots::Policy::None ? String() : String(" and ") + String::utf8(sots::policy_name(sim_->policy2()))) +
                                  String::utf8(m.value > 0 ? " (gains from it)" : " (loses from it)"));
                break;
        }
    }
    return reasons;
}

int SotsSettlement::get_person_at(double x, double y, double radius) const {
    return ready() ? sim_->person_at(static_cast<float>(x), static_cast<float>(y), static_cast<float>(radius)) : -1;
}

PackedVector2Array SotsSettlement::get_path(int id) const {
    PackedVector2Array a;
    if (!ready() || id < 0 || id >= get_person_count()) return a;
    const sots::Agent& ag = sim_->agents()[id];
    const int w = sim_->cost().w;
    a.push_back(Vector2(ag.x, ag.y));
    for (size_t k = ag.path_i; k < ag.path.size(); ++k)
        a.push_back(Vector2(ag.path[k] % w + 0.5f, ag.path[k] / w + 0.5f));
    return a;
}

Ref<Image> SotsSettlement::get_object_image() const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const auto& g = sim_->objects();
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(g.size()));
    memcpy(bytes.ptrw(), g.d.data(), g.size());
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_R8, bytes);
}

void SotsSettlement::command_all_go(int x, int y) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_all_go(x, y);
}

String SotsSettlement::building_label(int id) const {
    if (id < 0 || id >= static_cast<int>(sim_->buildings().size())) return String();
    const sots::Building& b = sim_->buildings()[id];
    return gstr(sim_->building_types()[b.type].name) + " " + String::num_int64(id + 1);
}

String SotsSettlement::good_name(int g) const {
    if (g < 0 || g >= static_cast<int>(sim_->goods().size())) return String();
    return gstr(sim_->goods()[g].name).to_lower();
}

String SotsSettlement::job_text(int id) const {
    if (sim_->people()[id].dead) return String::utf8("dead");
    int wp = sim_->workplace(id);
    if (wp >= 0) {
        const sots::BuildingType& t = sim_->building_types()[sim_->buildings()[wp].type];
        if (t.meadow) return String::utf8("mower at ") + building_label(wp);
        if (t.field) return String::utf8("field worker at ") + building_label(wp);
        if (t.firewood_per_timber > 0) return String::utf8("woodcutter at ") + building_label(wp);
        if (t.quarry) return String::utf8("stonecutter at ") + building_label(wp);
        if (t.fishery) return String::utf8("fisher at ") + building_label(wp);   // M14
        if (t.mill) return String::utf8("miller at ") + building_label(wp);   // M26
        if (t.explorer) return String::utf8("explorer at ") + building_label(wp);   // M22
        if (t.seter) return String::utf8("dairymaid at ") + building_label(wp);   // M12
        if (t.cows_capacity > 0) return String::utf8("cowhand at ") + building_label(wp);
        return String::utf8("lumberjack at ") + building_label(wp);
    }
    if (sim_->can_work(id)) return "worker";
    return sim_->life_age(id) < 15 ? "child" : "elder";
}

String SotsSettlement::task_text(int id) const {
    const sots::Agent& a = sim_->agents()[id];
    const sots::Job& j = a.job;
    if (a.state == sots::AgentState::Dead) return String::utf8("dead");
    if (const int dir = sim_->expedition_dir(id); dir >= 0)   // M37
        return String::utf8(sim_->away(id) ? "on a long trip in the neighbouring valley to the " : "setting out on a long trip to the ") + String::utf8(kDirNames[dir]);
    switch (j.kind) {
        case sots::JobKind::Deliver: return String::utf8("carrying ") + good_name(static_cast<int>(a.carry_good)) + " to store";
        case sots::JobKind::Eat: return "eating";
        case sots::JobKind::WarmUp: return "warming up";
        case sots::JobKind::Sow: return String::utf8("sowing at ") + building_label(j.building);
        case sots::JobKind::Harvest:
            return String::utf8(sim_->building_types()[sim_->buildings()[j.building].type].meadow ? "mowing grass at " : "harvesting at ") +
                   building_label(j.building);
        case sots::JobKind::HaulFromStack: {
            const sots::BuildingType& st = sim_->building_types()[sim_->buildings()[j.building].type];
            return String::utf8("fetching ") + good_name(static_cast<int>(st.hay_rack ? sots::Good::Hay
                                                                           : st.field ? sim_->buildings()[j.building].stack_good   // M74
                                                                           : st.quarry ? st.quarry_good
                                                                           : st.fishery ? st.catch_good()
                                                                           : st.mill ? sim_->buildings()[j.building].mill_out_good
                                                                           : st.cows_capacity > 0 ? st.stack_good()
                                                                                                  : sots::Good::Firewood)).to_lower() +
                   " from " + building_label(j.building);
        }
        case sots::JobKind::Quarry:   // M28: malmgropa graver myrmalm
            return sim_->building_types()[sim_->buildings()[j.building].type].quarry_good == sots::Good::Ore ? "digging bog ore"
                                                                                                            : "breaking stone";
        case sots::JobKind::Fish:   // M14, M29
            return sim_->building_types()[sim_->buildings()[j.building].type].hunt ? "hunting" : "fishing";
        case sots::JobKind::Grind:   // M26, M27
        {
            const sots::Good out = sim_->buildings()[j.building].mill_out_good;
            return String::utf8(out == sots::Good::Planks ? "sawing planks" : out == sots::Good::Iron ? "smelting iron"
                                : out == sots::Good::Clothes ? "weaving clothes" : out == sots::Good::HandTools ? "forging tools"
                                : out == sots::Good::Horseshoes ? "forging horseshoes" : out == sots::Good::Cart ? "building a cart"
                                : out == sots::Good::PackSaddle ? "making a pack saddle" : out == sots::Good::Charcoal ? "burning charcoal"
                                : out == sots::Good::Tar ? "burning tar" : "milling grain");
        }
        case sots::JobKind::FetchToMill: {
            const String g = good_name(static_cast<int>(j.good)).to_lower();
            return j.stage == 0 ? String::utf8("fetching ") + g + " for " + building_label(j.dest_building)
                                : String::utf8("carrying ") + g + " to " + building_label(j.dest_building);
        }
        case sots::JobKind::Install:   // M42
            return j.stage == 0 ? String::utf8("fetching ") + good_name(static_cast<int>(j.good)).to_lower() + " for " +
                                      building_label(j.dest_building)
                                : String::utf8(j.good == sots::Good::Glass ? "fitting glass in " : "fitting a stove in ") +
                                      building_label(j.dest_building);
        case sots::JobKind::CargoIn: {   // M73
            const String g = good_name(static_cast<int>(j.good)).to_lower();
            return j.building >= 0 ? String::utf8("fetching ") + g + String::utf8(" at ") + building_label(j.building)
                                   : String::utf8("fetching ") + g + String::utf8(" that was left behind");
        }
        case sots::JobKind::CargoOut: {
            const String g = good_name(static_cast<int>(j.good)).to_lower();
            return (j.stage == 0 ? String::utf8("fetching ") : String::utf8("carrying ")) + g +
                   (j.stage == 0 ? String::utf8(" for ") : String::utf8(" to ")) + building_label(j.dest_building);
        }
        case sots::JobKind::Restock:   // spilletest: korn til kornlåven
            return String::utf8("fetching ") + good_name(static_cast<int>(j.good)).to_lower() + " for " +
                   building_label(j.dest_building);
        case sots::JobKind::Milk: return "making cheese";
        case sots::JobKind::HangHay:   // M10
            return j.stage == 0 ? String::utf8("fetching grass at ") + building_label(j.building)
                                : String::utf8("hanging grass on ") + building_label(j.dest_building);
        case sots::JobKind::FetchHay:
            return j.stage == 0 ? String::utf8("fetching hay for ") + building_label(j.dest_building)
                                : String::utf8("carrying hay to ") + building_label(j.dest_building);
        case sots::JobKind::Repair:   // M11
            return j.stage == 0 ? String::utf8("fetching timber for ") + building_label(j.dest_building)
                                : String::utf8("repairing ") + building_label(j.dest_building);
        case sots::JobKind::FetchTimber:
            return j.stage == 0 ? String::utf8("fetching timber for ") + building_label(j.dest_building)
                                : String::utf8("carrying timber to ") + building_label(j.dest_building);
        case sots::JobKind::Chop: return "splitting firewood";
        case sots::JobKind::HaulFirewood:
            return j.stage == 0 ? String::utf8("fetching firewood for ") + building_label(j.dest_building)
                                : String::utf8("carrying firewood to ") + building_label(j.dest_building);
        case sots::JobKind::PickupGround: return "fetching a log";
        case sots::JobKind::Fell: return "felling a tree";
        case sots::JobKind::Clear: return String("clearing the site for ") + building_label(j.dest_building);
        case sots::JobKind::HaulToSite:
            return (j.stage == 0 ? String::utf8("fetching ") : String::utf8("carrying ")) + good_name(static_cast<int>(j.good)) +
                   " to " + building_label(j.dest_building);
        case sots::JobKind::Build: return String("building ") + building_label(j.dest_building);
        case sots::JobKind::Bury: {   // M23
            const sots::Person& p = sim_->people()[sim_->corpses()[j.dest_building].person];
            const String who = gstr(p.first_name + " " + p.patronym);
            return j.stage == 0 ? String::utf8("fetching the body of ") + who
                 : j.stage == 1 ? String::utf8("carrying ") + who + String::utf8(" to the graveyard")
                                : String::utf8("digging a grave for ") + who;
        }
        case sots::JobKind::FetchManure:   // M25
            return j.stage == 0 ? String::utf8("fetching manure at ") + building_label(j.building)
                                : String::utf8("spreading manure on ") + building_label(j.dest_building);
        case sots::JobKind::BuildRoad:   // M61
            return String::utf8("building the road");
        case sots::JobKind::Depart:   // M72
            return j.stage == 0 ? String("leaving for a new home") : String("waiting for the others at the edge of the valley");
        case sots::JobKind::Aid: {
            const String to = place_name(j.dest_building);
            return j.stage == 0 ? String("fetching help for ") + to : j.stage == 1 ? String("setting out with help for ") + to
                 : j.stage == 2 ? String("away with help for ") + to : String("coming home from ") + to;
        }
        case sots::JobKind::RoadOut: {   // M73
            const String to = String::utf8("the road to ") + town_name_of(*sim_, sim_->road_out().town);
            return j.stage == 0 ? String::utf8("leaving to build ") + to
                 : j.stage == 1 ? String::utf8("away building ") + to
                                : String::utf8("coming home from the road work");
        }
        case sots::JobKind::Market: {   // M62
            const int k = sim_->trade_partner(false);
            const String town = k >= 0 ? gstr(sim_->town_links()[k].info.name) : String("town");
            return j.stage == 0 ? String::utf8("loading goods at the trading post for the trip to ") + town
                 : j.stage == 1 ? String::utf8("travelling to ") + town + String::utf8(" with goods")
                 : j.stage == 2 ? String::utf8("away trading in ") + town
                                : String::utf8("coming home from ") + town;
        }
        case sots::JobKind::DropLogs:   // M56
            return String::utf8("carrying a log to the river for log driving");
        case sots::JobKind::Mourn: {
            const sots::Person& p = sim_->people()[sim_->corpses()[j.dest_building].person];
            return String::utf8("following ") + gstr(p.first_name) + String::utf8(" to the grave");
        }
        default: break;
    }
    if (a.carry > 0) return String::utf8("carrying ") + good_name(static_cast<int>(a.carry_good));
    return a.state == sots::AgentState::Idle ? "idle" : String::utf8("walking");
}

Array SotsSettlement::get_building_types() const {
    Array out;
    if (!ready()) return out;
    for (const sots::BuildingType& t : sim_->building_types()) {
        Dictionary d;
        d["id"] = gstr(t.id);
        d["name"] = gstr(t.name);
        d["w"] = t.w;
        d["h"] = t.h;
        d["min_w"] = t.lo_w();   // M11
        d["max_w"] = t.hi_w();
        d["min_h"] = t.lo_h();
        d["max_h"] = t.hi_h();
        d["cost_timber"] = t.cost_timber;
        d["cost_stone"] = t.cost_stone;
        d["slots"] = t.slots;
        d["field"] = t.field;
        d["walkable"] = t.walkable;
        d["meadow"] = t.meadow;
        d["cows_capacity"] = t.cows_capacity;
        d["hay_rack"] = t.hay_rack;   // M10
        d["foundation_ok"] = t.foundation_ok();   // M11
        d["options"] = t.allowed_options();       // M25: bitsett
        d["seter"] = t.seter;                     // M12
        d["bridge"] = t.bridge;                   // M13
        d["quay"] = t.quay;                       // M70
        d["fishery"] = t.fishery;                 // M14
        d["hunt"] = t.hunt;                       // M29
        d["sheep"] = t.sheep;                     // M31
        d["animal"] = kAnimalKeys[static_cast<int>(t.animal)];   // M35
        d["field_crop"] = kGoodKeys[static_cast<int>(t.field_crop)];   // M30
        d["mill"] = t.mill;                       // M26
        d["mill_water"] = t.mill_water;           // M28
        d["quarry_good"] = kGoodKeys[static_cast<int>(t.quarry_good)];
        d["explorer"] = t.explorer;               // M22
        d["prospect"] = t.prospect;               // M33
        d["boat"] = t.boat;                       // M34
        d["trade"] = t.trade;                     // M39
        d["church"] = t.church;                   // M40
        d["smithy"] = t.smithy;                   // M45
        d["school"] = t.school;
        d["thing_hall"] = t.thing_hall;
        d["well"] = t.well;   // M47
        d["fish_rack"] = t.fish_rack;   // M48
        d["pine"] = t.pine;             // M49
        d["inn"] = t.inn;               // M67
        d["healer"] = t.healer;         // M51
        d["wolf_trap"] = t.wolf_trap;   // M52
        d["retire_house"] = t.retire_house;   // M54
        d["floats"] = t.floats;               // M56
        d["boom"] = t.boom;
        d["cost_planks"] = t.cost_planks;         // M42
        d["fine"] = t.fine;
        d["turf_roof"] = t.turf_roof;   // M45
        d["upgrade"] = String::utf8(t.upgrade.c_str());
        d["graveyard"] = t.graveyard;             // M23
        d["auto"] = t.auto_place;                 // M23: legges ut av bygda selv
        d["guard"] = t.guard == 1 ? "flom" : t.guard == 2 ? "ras" : "";   // M19
        d["guard_reach"] = t.guard_reach;
        d["shape"] = t.shape();   // v0.68: 0 rektangel, 1 rektangel/L/T (tak), 2 fri form
        out.push_back(d);
    }
    return out;
}

namespace {
sots::TileMask to_mask(const PackedByteArray& a) {
    sots::TileMask m(static_cast<size_t>(a.size()));
    for (int64_t i = 0; i < a.size(); ++i) m[static_cast<size_t>(i)] = a[i] != 0 ? 1 : 0;
    return m;
}
}  // namespace

bool SotsSettlement::can_place(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask) const {
    if (!ready()) return false;
    int t = sim_->type_index(utf8(type_id));
    const sots::TileMask m = to_mask(mask);
    return t >= 0 && sim_->can_place(t, x, y, w, h, m.empty() ? nullptr : &m);
}

void SotsSettlement::place_building(const String& type_id, int x, int y, int w, int h, int options, const PackedByteArray& mask) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    int t = sim_->type_index(utf8(type_id));
    ERR_FAIL_COND_MSG(t < 0, "SotsSettlement: ukjent byggtype");
    sim_->command_place(t, x, y, w, h, options, to_mask(mask));
}

bool SotsSettlement::is_type_available(const String& type_id) const {
    return ready() && sim_->type_available(sim_->type_index(utf8(type_id)));
}

int SotsSettlement::get_unavailable_options(const String& type_id) const {
    return ready() ? sim_->unavailable_options(sim_->type_index(utf8(type_id))) : 0;
}

int SotsSettlement::get_extension_target(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask) const {
    if (!ready()) return -1;
    const int t = sim_->type_index(utf8(type_id));
    const sots::TileMask m = to_mask(mask);
    return t < 0 ? -1 : sim_->extension_target(t, x, y, w, h, m.empty() ? nullptr : &m);
}

Array SotsSettlement::get_roof_parts(int w, int h, const PackedByteArray& mask) const {
    Array out;
    for (const sots::TileRect& r : sots::roof_parts(w, h, to_mask(mask))) out.push_back(Rect2i(r.x, r.y, r.w, r.h));
    return out;
}

Dictionary SotsSettlement::get_year() const {
    static const char* kKinds[] = {"good year", "normal year", "bad year"};
    Dictionary d;
    const int k = ready() ? static_cast<int>(sim_->year_kind()) : 1;
    d["kind"] = String::utf8(kKinds[k]);
    d["sow_start"] = ready() ? sim_->sow_start_day() : 0;
    const sots::SettlementParams& p = ready() ? sim_->params() : sots::SettlementParams{};
    d["frost_shift"] = k == 0 ? p.good_frost_shift : k == 2 ? p.bad_frost_shift : 0;
    d["yield"] = ready() ? sim_->year_yield() : 1.f;
    return d;
}

Ref<Image> SotsSettlement::get_explored_image() const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const auto& g = sim_->explored_cells();
    if (g.size() == 0) return Ref<Image>();
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(g.size()));
    for (size_t i = 0; i < g.size(); ++i) bytes.set(static_cast<int64_t>(i), g[i] ? 255 : 0);
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_L8, bytes);
}

int SotsSettlement::get_explore_cell() const { return ready() ? sim_->params().explore_cell : 10; }
void SotsSettlement::set_neighbour_dirs(int mask) { if (ready()) sim_->set_neighbour_dirs(static_cast<uint8_t>(mask & 0xff)); }   // M37
int SotsSettlement::get_neighbour_dirs() const { return ready() ? sim_->neighbour_dirs() : 0; }
int SotsSettlement::get_neighbours_explored() const { return ready() ? sim_->neighbours_explored() : 0; }

bool SotsSettlement::is_explored(int x, int y) const { return ready() && sim_->explored(x, y); }

PackedInt32Array SotsSettlement::get_known_deposits() const {
    PackedInt32Array out;
    if (!ready()) return out;
    for (int i : sim_->known_deposits()) out.push_back(i);
    return out;
}

PackedInt32Array SotsSettlement::get_deposit_hints() const {
    PackedInt32Array out;
    if (!ready()) return out;
    for (int i : sim_->deposit_hints()) out.push_back(i);
    return out;
}

Dictionary SotsSettlement::get_hazard(int x, int y, int w, int h) const {
    Dictionary d;
    const sots::Settlement::Hazard hz = ready() ? sim_->hazard_at(x, y, w, h) : sots::Settlement::Hazard{};
    d["flood"] = hz.flood;
    d["avalanche"] = hz.avalanche;
    d["surge"] = hz.surge;   // M36
    d["slide"] = hz.slide;
    d["rock"] = hz.rock;
    d["fire_near"] = ready() ? sim_->fire_risk_near(x, y, w, h) : 0;   // M47: brennbare bygg innen 3 ruter
    d["ice_only"] = ready() && !sim_->reachable_after_thaw(x, y, w, h);   // v0.98: bare over isen
    return d;
}

Dictionary SotsSettlement::get_build_cost(const String& type_id, int w, int h, int options, const PackedByteArray& mask) const {
    Dictionary d;
    if (!ready()) return d;
    const int t = sim_->type_index(utf8(type_id));
    if (t < 0) return d;
    const sots::TileMask m = to_mask(mask);
    const sots::BuildCost c = sim_->build_cost(t, w, h, options, m);
    d["timber"] = c.timber;
    d["stone"] = c.stone;
    d["planks"] = c.planks;   // M27
    d["work"] = c.work;
    // M25: det bygget gir med disse valgene (planvinduet)
    const sots::Building b = sim_->plan_building(t, w, h, options, m);
    d["area"] = b.area();   // v0.68
    const sots::BuildingType& bt = sim_->building_types()[t];
    const sots::SettlementParams& p = sim_->params();
    d["options"] = b.options();
    d["beds"] = sim_->beds_of(b);
    d["store"] = sim_->is_store(b) ? sim_->store_capacity(b) : 0;
    d["hay_capacity"] = bt.hay_rack ? 0 : sim_->hay_capacity_of(b);
    d["cows_capacity"] = sim_->cows_capacity_of(b);
    d["slots"] = sim_->slots_of(b);
    d["life_years"] = bt.cost_timber > 0 ? sim_->life_years(b) : 0.f;
    d["burn"] = bt.housing > 0 ? sim_->burn_factor(b) : 0.f;   // M25 etasjer, M27 bordkledning
    d["manure_capacity"] = sim_->manure_capacity_of(b);
    d["manure_bonus"] = p.manure_bonus;
    return d;
}

void SotsSettlement::set_workers(int building_id, int n) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_set_workers(building_id, n);
}

Array SotsSettlement::get_buildings() const {
    Array out;
    if (!ready()) return out;
    for (const sots::Building& b : sim_->buildings()) {
        const sots::BuildingType& t = sim_->building_types()[b.type];
        Dictionary d;
        d["id"] = b.id;
        d["type"] = gstr(t.id);
        d["name"] = building_label(b.id);
        d["x"] = b.x;
        d["y"] = b.y;
        d["w"] = b.w;   // M11: byggets egen størrelse
        d["h"] = b.h;
        {   // v0.68: tomtas form (tom = hele rektangelet) og takdelene
            PackedByteArray mask;
            for (uint8_t m : b.mask) mask.push_back(m);
            d["mask"] = mask;
            Array parts;
            if (!b.mask.empty())
                for (const sots::TileRect& r : sots::roof_parts(b.w, b.h, b.mask)) parts.push_back(Rect2i(r.x, r.y, r.w, r.h));
            d["roof_parts"] = parts;
            d["extends"] = b.extends;   // v0.69: påbygg til dette bygget
            d["merged"] = b.merged;
        }
        d["state"] = b.state == sots::BuildingState::Done ? "ferdig" : b.state == sots::BuildingState::Removed ? "revet" : "tomt";
        d["timber_delivered"] = b.timber_delivered;
        d["timber_cost"] = sim_->cost_timber(b);   // M11: byggets egen kostnad
        d["stone_delivered"] = b.stone_delivered;
        d["stone_cost"] = sim_->cost_stone(b);
        d["planks_delivered"] = b.planks_delivered;   // M27
        d["planks_cost"] = sim_->cost_planks(b);
        d["planks"] = b.planks;
        d["stone_stack"] = b.stone_stack;
        d["quarry"] = t.quarry;
        d["quarry_good"] = kGoodKeys[static_cast<int>(t.quarry_good)];   // M28
        d["quarry_richness"] = b.quarry_richness;
        d["trees_left"] = b.state == sots::BuildingState::Done ? sim_->trees_in_reach(b) : -1;   // v0.94
        d["trees_young"] = b.state == sots::BuildingState::Done ? sim_->young_trees_in_reach(b) : -1;   // v0.95
        d["quarry_capacity"] = t.quarry ? t.stack_capacity : 0;
        d["meadow"] = t.meadow;   // M9
        d["cows"] = b.cows;
        d["ordered"] = sim_->ordered_animals(b.id);   // M73
        d["cows_capacity"] = sim_->cows_capacity_of(b);
        d["hay"] = b.hay;
        d["hay_capacity"] = sim_->hay_capacity_of(b);
        d["cheese_stack"] = b.cheese_stack;
        d["cheese_capacity"] = t.cows_capacity > 0 ? sim_->stack_capacity_of(b) : 0;
        d["hungry_days"] = b.hungry_days;
        d["hay_rack"] = t.hay_rack;   // M10: hesje (hay = gras på hesja)
        d["dryness"] = b.dryness;
        d["foundation"] = b.foundation;   // M11
        d["options"] = b.options();       // M25
        d["refit"] = b.refit;             // v0.86: ombygging
        if (b.refit != 0) {
            PackedInt32Array need, got;
            for (int k = 0; k < 3; ++k) { need.push_back(b.refit_need[k]); got.push_back(b.refit_got[k]); }
            d["refit_need"] = need;
            d["refit_got"] = got;
            d["refit_progress"] = static_cast<double>(b.refit_done) / std::max(1, b.refit_units);
        }
        d["stone_walls"] = b.stone_walls;
        d["floors"] = b.floors;
        d["manure_cellar"] = b.manure_cellar;
        d["manure"] = b.manure;
        d["manure_capacity"] = sim_->manure_capacity_of(b);
        d["fertilized"] = b.fertilized;
        d["manure_need"] = t.field ? sim_->manure_need(b) : 0;
        d["condition"] = b.condition;
        d["fire"] = b.fire;   // M47: 0 = ingen brann, 1 = nedbrent
        d["fire_water"] = b.fire_water >= 0;
        d["farm"] = farm_name_of(b.id);   // M50
        if (t.fish_rack) {   // M48: hjell
            d["rack_fish"] = b.rack_fish;
            d["rack_capacity"] = sim_->rack_capacity(b);
            d["rack_dry"] = b.rack_dry;
            d["rack_days"] = sim_->params().stockfish_days;
            d["rack_ready"] = sim_->rack_ready(b);
            d["hang_season"] = sim_->hang_season();
        }
        d["repairing"] = b.repairing;
        d["pastured"] = sim_->pastured(b);   // M52: dyr på beite, og vernet mot rovdyr
        d["predator_guard"] = sim_->predator_protection(b.id);
        d["seter"] = t.seter;   // M12
        d["bridge"] = t.bridge;   // M13
        if (t.quay) {             // M70: der skipet ligger, og retningen ut fra land
            const auto berth = sim_->berth(b);
            static const Vector2i kOut[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            d["quay"] = true;
            d["berth"] = Vector2(berth.x, berth.y);
            d["berth_out"] = kOut[berth.side & 3];
        }
        if (sim_->cargo_site(b)) {   // M73: lasten som venter, og plassen
            Dictionary in, out_goods;
            for (int g = 0; g < sots::kGoodCount; ++g) {
                if (b.cargo_in[g] > 0) in[kGoodKeys[g]] = b.cargo_in[g];
                if (b.cargo_out[g] > 0) out_goods[kGoodKeys[g]] = b.cargo_out[g];
            }
            d["cargo_in"] = in;
            d["cargo_out"] = out_goods;
            d["cargo_missing"] = heavy_reason(sim_->heavy_waiting(b));
            d["cargo_room"] = sim_->cargo_room(b);
            d["cargo_free"] = sim_->cargo_free(b);
        }
        d["fishery"] = t.fishery;   // M14
        d["explorer"] = t.explorer;   // M22
        d["prospect"] = t.prospect;   // M33
        d["boat"] = t.boat;           // M34
        d["trade"] = t.trade;         // M39
        d["church"] = t.church;       // M40
        d["smithy"] = t.smithy;       // M45
        d["school"] = t.school;
        d["thing_hall"] = t.thing_hall;
        d["well"] = t.well;   // M47
        d["fish_rack"] = t.fish_rack;   // M48
        d["pine"] = t.pine;             // M49
        d["inn"] = t.inn;               // M67
        d["healer"] = t.healer;         // M51
        d["wolf_trap"] = t.wolf_trap;   // M52
        d["retire_house"] = t.retire_house;   // M54
        d["floats"] = t.floats;               // M56
        d["boom"] = t.boom;
        d["fine"] = t.fine;           // M42
        d["turf"] = sim_->turf(b);    // M45: torvtak
        d["store_food"] = !t.capacity_per_tile && sim_->is_store(b);   // jordkjeller
        d["glass"] = b.glass;
        d["glass_need"] = sim_->glass_need(b);
        d["windows"] = t.housing > 0 && sim_->has_windows(b);
        {   // v0.70: sammenbygd med (hus ↔ fjøs), og varme fra dyra
            Array joined;
            for (int id : sim_->joined_with(b)) joined.push_back(id);
            d["joined"] = joined;
            d["warm_animals"] = t.housing > 0 && sim_->warm_from_animals(b);
        }
        d["stove"] = b.stove;
        if (t.boat) {   // båten: ute når en fisker er i arbeid; retning mot sjøen fra naustet (bare visning)
            bool out = false;
            for (const sots::Agent& a : sim_->agents())
                out = out || (a.job.kind == sots::JobKind::Fish && a.job.building == b.id && a.state == sots::AgentState::Working);
            d["boat_out"] = out;
            const sots::Valley& v = sim_->valley();
            const float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
            float sx = 0.f, sy = 0.f;
            const int r = sim_->params().fish_radius + 2;
            for (int yy = std::max(0, b.y - r); yy < std::min(v.h, b.y + b.h + r); ++yy)
                for (int xx = std::max(0, b.x - r); xx < std::min(v.w, b.x + b.w + r); ++xx)
                    if (v.ocean(xx, yy)) { sx += xx + 0.5f - cx; sy += yy + 0.5f - cy; }
            const float len = std::sqrt(sx * sx + sy * sy);
            d["sea_dir"] = len > 0.f ? Vector2(sx / len, sy / len) : Vector2(1, 0);
        }
        d["graveyard"] = t.graveyard;   // M23
        if (t.graveyard) {   // de gravlagte, eldste grav først
            Array graves;
            for (int pid : b.graves) {
                const sots::Person& p = sim_->people()[pid];
                Dictionary g;
                g["id"] = pid;
                g["name"] = gstr(p.first_name + " " + p.patronym);
                g["age"] = static_cast<int>((p.death_tick - p.birth_tick) / sots::kTicksPerLifeYear);
                g["year"] = static_cast<int>(p.death_tick / sots::kTicksPerYear);
                g["cause"] = String::utf8(kDeathCauses[static_cast<int>(p.death_cause)]);
                graves.push_back(g);
            }
            d["graves"] = graves;
            d["graves_capacity"] = b.w * b.h;
        }
        d["guard"] = t.guard == 1 ? "flom" : t.guard == 2 ? "ras" : "";   // M19
        d["guard_reach"] = t.guard_reach;
        {   // M19: vernet av en voll (et punkt i fotavtrykket)
            bool gf = false, ga = false;
            for (int yy = b.y; yy < b.y + b.h; ++yy)
                for (int xx = b.x; xx < b.x + b.w; ++xx) {
                    gf = gf || sim_->guarded(xx, yy, 1);
                    ga = ga || sim_->guarded(xx, yy, 2);
                }
            d["guarded_flood"] = t.guard == 0 && gf;
            d["guarded_avalanche"] = t.guard == 0 && ga;
        }
        d["fish_stack"] = b.fish_stack;
        d["fish_capacity"] = t.fishery ? t.stack_capacity : 0;
        d["fish_richness"] = b.fish_richness;
        d["fish_sea"] = b.fish_sea;
        d["hunt"] = t.hunt;            // M29
        d["sheep"] = t.sheep;          // M31
        d["animal"] = kAnimalKeys[static_cast<int>(t.animal)];   // M35
        d["field_crop"] = kGoodKeys[static_cast<int>(t.field && !t.meadow ? sim_->crop_type_of(b).field_crop : t.field_crop)];   // M30, M74: det som vokser nå
        d["game_base"] = b.game_base;
        d["mill"] = t.mill;   // M26
        d["mill_in"] = kGoodKeys[static_cast<int>(t.mill ? b.mill_in_good : t.mill_in)];    // M27, M31: varen som er inne
        d["mill_out"] = kGoodKeys[static_cast<int>(t.mill ? b.mill_out_good : t.mill_out)];
        d["mill_power"] = b.mill_power;
        d["mill_speed"] = t.mill ? std::clamp(b.mill_power / sim_->params().mill_power_ref, sim_->params().mill_slowest, 1.f) : 0.f;
        d["mill_in_stock"] = b.mill_in_stock;
        d["mill_in_capacity"] = t.mill_in_capacity;
        d["mill_stack"] = b.mill_stack;
        d["mill_capacity"] = t.mill ? t.stack_capacity : 0;
        d["mill_extra"] = kGoodKeys[static_cast<int>(t.mill_extra)];   // M49
        d["mill_extra_n"] = t.mill ? sim_->mill_extra_of(b) : 0;
        d["mill_extra_stock"] = b.mill_extra_stock;
        d["mill_tended"] = t.mill_tended;
        d["kiln_unattended"] = b.kiln_idle_from >= 0;
        d["tar"] = b.tar;
        d["tar_need"] = sim_->tar_need(b);
        d["boat_tarred"] = b.boat_tarred;
        d["mill_frozen"] = t.mill && sim_->mill_stopped(b);   // M28: blesterovnen stopper ikke
        d["mill_water"] = t.mill && t.mill_water;
        if (t.mill && t.mill_water) {   // retningen til den sterkeste elveruta inntil kvernhuset (der vasshjulet sitter)
            float best = 0.f;
            Vector2 dir(1, 0);
            for (int yy = b.y - 1; yy <= b.y + b.h; ++yy)
                for (int xx = b.x - 1; xx <= b.x + b.w; ++xx) {
                    const float pw = sim_->waterpower_at(xx, yy);
                    if (pw > best) {
                        best = pw;
                        dir = Vector2(xx + 0.5f - (b.x + b.w * 0.5f), yy + 0.5f - (b.y + b.h * 0.5f));
                    }
                }
            d["mill_dir"] = dir;
        }
        d["grazed"] = b.grazed;
        d["ready"] = sim_->hay_ready(b);
        PackedStringArray accepts;
        for (sots::Good g : t.accepts) accepts.push_back(kGoodKeys[static_cast<int>(g)]);
        d["accepts"] = accepts;
        d["spoil_factor"] = t.spoil_factor;
        d["work_done"] = b.work_done;
        d["work_total"] = sim_->work_of(b);
        Array workers;
        for (int w : b.workers) workers.push_back(person_ref(w));
        d["workers"] = workers;
        d["workers_wanted"] = b.workers_wanted;
        d["slots"] = sim_->slots_of(b);
        Dictionary stock;
        for (int g = 0; g < sots::kGoodCount; ++g) stock[kGoodKeys[g]] = b.stock[g];
        d["stock"] = stock;
        d["capacity"] = sim_->store_capacity(b);
        d["used"] = sim_->is_store(b) ? sim_->store_capacity(b) - sim_->store_free(b) - b.stock_reserved_in : 0;
        d["household"] = b.household;
        {   // M21: hovedhusstanden først, så innerstene
            Array hh;
            if (b.household >= 0) hh.push_back(b.household);
            for (int h : b.lodgers) hh.push_back(h);
            d["households"] = hh;
        }
        if (b.household >= 0 && sim_->building_types()[b.type].housing > 0 && !sim_->is_kaar_house(b)) {   // M54: odel
            const int owner = sim_->household_head(b.household), heir = sim_->heir_of(b.household);
            d["owner"] = owner;
            d["owner_name"] = owner >= 0 ? gstr(sim_->people()[owner].first_name + " " + sim_->people()[owner].patronym) : String();
            d["heir"] = heir;
            d["heir_name"] = heir >= 0 ? gstr(sim_->people()[heir].first_name + " " + sim_->people()[heir].patronym) : String();
            d["heir_age"] = heir >= 0 ? sim_->life_age(heir) : 0;
        }
        d["retire_house"] = sim_->building_types()[b.type].retire_house;
        if (sim_->building_types()[b.type].floats) {   // M56
            d["float_logs"] = b.float_logs;
            d["float_ok"] = sim_->float_ok(b);
        }
        d["boom"] = sim_->building_types()[b.type].boom;
        d["beds"] = sim_->building_types()[b.type].housing > 0 ? sim_->beds_of(b) : 0;
        d["beds_free"] = sim_->building_types()[b.type].housing > 0 ? sim_->house_beds_free(b) : 0;
        d["unreachable"] = sim_->unreachable(b);
        d["wait"] = sim_->site_wait(b.id);   // bitsett: hva tomta venter på (Settlement::SiteWait)
        d["firewood"] = b.firewood;
        d["firewood_capacity"] = sim_->firewood_capacity_of(b);
        d["heated"] = t.housing > 0 && b.household >= 0 && sim_->household_heated(b.household);
        d["burning"] = static_cast<bool>(d["heated"]) && sim_->cold() > 0.f;   // ild i ovnen bare når det er kaldt
        d["timber_in"] = b.timber_in;
        d["timber_capacity"] = sim_->timber_capacity_of(b);
        if (t.field) {
            PackedByteArray field;
            PackedFloat32Array growth;  // 0..1 for sådde ruter
            const int day = sim_->day_of_year();
            for (size_t k = 0; k < b.field.size(); ++k) {
                field.push_back(static_cast<uint8_t>(b.field[k]));
                growth.push_back(b.field[k] == sots::FieldTile::Sown
                                     ? std::clamp(static_cast<float>(day - b.sow_day[k]) / sim_->crop_type_of(b).crop_days, 0.f, 1.f)
                                     : b.field[k] == sots::FieldTile::Ripe ? 1.f : 0.f);
            }
            d["field"] = field;
            d["growth"] = growth;
            d["frost_day"] = sim_->frost_day_of(b);   // M18: årets frost og vår
            d["sow_start"] = sim_->sow_start_day();
            d["crop_days"] = sim_->crop_type_of(b).crop_days;
            d["stack_good"] = kGoodKeys[static_cast<int>(b.grain_stack > 0 ? b.stack_good : sim_->crop_type_of(b).crop_good())];   // M74: tom stakk: det som vokser
            if (!t.meadow) {   // M74
                d["soil"] = b.soil;
                d["soil_yield"] = sim_->soil_factor(b);
                d["crop"] = kCropKeys[b.crop];
                d["crop_plan"] = kCropKeys[b.crop_plan == sots::kCropOwn ? sots::crop_of_good(t.field_crop) : b.crop_plan];
                d["crop_last"] = b.crop_last <= sots::kCropFallow ? String(kCropKeys[b.crop_last]) : String();
                d["crop_years"] = b.crop_years;
                PackedStringArray can;
                for (uint8_t k = 0; k <= sots::kCropFallow; ++k)
                    if (sim_->crop_ok(b, k)) can.push_back(kCropKeys[k]);
                d["crop_options"] = can;
            }
            d["day"] = sim_->day_of_year();
            d["sow_ok"] = b.state == sots::BuildingState::Done && sim_->sow_allowed(b);
            d["grain_stack"] = b.grain_stack;
            d["stack_capacity"] = sim_->stack_capacity_of(b);
        }
        out.push_back(d);
    }
    return out;
}

int SotsSettlement::get_building_at(int x, int y) const { return ready() ? sim_->building_at(x, y) : -1; }

Array SotsSettlement::get_ground_items() const {
    Array out;
    if (!ready()) return out;
    const int w = sim_->cost().w;
    for (auto& [i, c] : sim_->ground_items()) {
        Dictionary d;
        d["x"] = i % w;
        d["y"] = i / w;
        d["count"] = c;
        out.push_back(d);
    }
    return out;
}

int SotsSettlement::get_stock_total() const { return ready() ? sim_->stock_total() : 0; }

PackedByteArray SotsSettlement::get_carrying() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (const sots::Agent& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.carry));
    return a;
}

Dictionary SotsSettlement::get_stock_totals() const {
    Dictionary d;
    sots::Goods g = ready() ? sim_->stock_totals() : sots::Goods{};
    for (int k = 0; k < sots::kGoodCount; ++k) d[kGoodKeys[k]] = g[k];
    return d;
}

PackedByteArray SotsSettlement::get_carrying_goods() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (const sots::Agent& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.carry_good));
    return a;
}

PackedByteArray SotsSettlement::get_needs() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (size_t k = 0; k < sim_->people().size(); ++k) {
        const sots::Needs& n = sim_->needs()[k];
        uint8_t bits = 0;
        if (sim_->people()[k].dead) bits |= 4;
        else if (sim_->away(static_cast<int>(k))) bits |= 8;   // M37: på langtur – vises ikke
        else {
            if (n.hunger >= kHungryAt) bits |= 1;
            if (n.warmth <= kFreezingAt) bits |= 2;
            if (sim_->sick(static_cast<int>(k))) bits |= 16;   // M51: syk – blek figur
        }
        a.push_back(bits);
    }
    return a;
}

void SotsSettlement::debug_mark(int id, int marks) {
    if (!ready() || id < 0 || id >= get_person_count()) return;
    for (int k = 1; k <= sots::kMarkFrost; k <<= 1)
        if (marks & k) sim_->mark(id, static_cast<sots::PersonMark>(k));
}

int SotsSettlement::get_alive_count() const { return ready() ? sim_->alive_count() : 0; }

bool SotsSettlement::is_game_over() const { return ready() && sim_->game_over(); }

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
                text = String("A matter for the assembly: ") + gstr(case_texts().title[std::clamp(e.a, 0, sots::kCaseKinds - 1)]) +
                       ". Choose in the Assembly window before day " + String::num_int64(sim_->params().ting_day + 1);
                break;
            case sots::EventKind::CaseDecided:
                text = String("The assembly decided: ") + gstr(case_texts().book[std::clamp(e.a, 0, sots::kCaseKinds - 1)][std::clamp(e.b, 0, 2)]);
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
        out.push_back(d);
    }
    return out;
}

String SotsSettlement::get_place_reason(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask) const {
    if (!ready()) return "no settlement";
    int t = sim_->type_index(utf8(type_id));
    if (t < 0) return String::utf8("unknown building type");
    const sots::TileMask m = to_mask(mask);
    if (sim_->can_place(t, x, y, w, h, m.empty() ? nullptr : &m)) return String();
    const sots::BuildingType& bt = sim_->building_types()[t];
    if (w < 0) w = bt.w;
    if (h < 0) h = bt.h;
    switch (sots::shape_problem(bt, w, h, m)) {   // v0.68
        case 1: case 2: return String::utf8("invalid plot");
        case 3: return String::utf8("the plot must be connected");
        case 4: return String::utf8("must be a rectangle");
        case 5: return String::utf8("the roof needs a rectangle, L or T (the wing at least 2 tiles wide)");
        default: break;
    }
    if (!bt.size_ok(w, h)) return String::utf8("invalid size");
    if (x < 0 || y < 0 || x + w > sim_->cost().w || y + h > sim_->cost().h) return String::utf8("outside the map");
    switch (sim_->bridge_problem(t, x, y, w, h)) {   // M13
        case 1: return String::utf8("a bridge must stand on water");
        case 2: return String::utf8("both ends must reach land");
        case 3: return String::utf8("neither end reaches the settlement");
        case 10: return String::utf8("the quay must run from the shore out into the sea, on free ground");   // M70
        case 11: return String::utf8("the outer end needs open sea, with room for the steamship across it");
        case 12: return String::utf8("the inner end must reach land in the settlement");
        case 13: return String::utf8("more of the quay must stand in the sea");
        default: break;
    }
    if (!sim_->seter_ok(t, x, y, w, h)) {   // M12
        const int ox = sim_->origin_x(), oy = sim_->origin_y();
        const int dx = ox < x ? x - ox : ox > x + w - 1 ? ox - (x + w - 1) : 0;
        const int dy = oy < y ? y - oy : oy > y + h - 1 ? oy - (y + h - 1) : 0;
        if (std::max(dx, dy) < sim_->params().seter_min_dist)
            return String::utf8("too close to the settlement (the seter must be at least %d tiles away)") % Array::make(sim_->params().seter_min_dist);
        return String::utf8("cannot be reached from the settlement");
    }
    if (!sim_->field_ok(t, x, y, w, h, m.empty() ? nullptr : &m)) return String::utf8("growing season too short");
    if (!sim_->guard_ok(t, x, y, w, h))   // M19
        return String::utf8(bt.guard == 1 ? "no flood or storm surge risk here" : "no slide risk here");
    if (!sim_->fishery_ok(t, x, y, w, h))   // M14
        return String::utf8(bt.hunt ? "too little game here (%d %%) – elk and reindeer in explored land" : "too little fishing water here (%d %%)") %
               Array::make(static_cast<int>(std::lround(sim_->fishing_water(t, x, y, w, h).richness * 100)));
    if (!sim_->mill_ok(t, x, y, w, h)) {   // M26
        const float pw = sim_->mill_power(t, x, y, w, h);
        if (pw <= 0.f) return String::utf8("must stand next to a stream or river");
        return String::utf8("too little fall in the stream here (%d %% of what is needed)") %
               Array::make(static_cast<int>(std::lround(pw / sim_->params().mill_min_power * 100)));
    }
    if (!sim_->trade_ok(t, x, y, w, h)) return String::utf8("the trading post must stand by the sea, or right beside a road inland");   // M39, M62
    for (int yy = y; yy < y + h; ++yy)   // M61
        for (int xx = x; xx < x + w; ++xx)
            if (sim_->track_at(xx, yy) == sots::kTrackRoad) return String::utf8("a road runs here – remove it first");
    if (!sim_->boom_ok(t, x, y, w, h))   // M56
        return String::utf8("the log boom must stand on the bank of a river big enough for log driving");
    if (!sim_->pine_ok(t, x, y, w, h))   // M49
        return String::utf8("the tar kiln needs pine forest around it (") +
               String::num_int64(std::lround(sim_->pine_share(x, y, w < 0 ? sim_->building_types()[t].w : w,
                                                               h < 0 ? sim_->building_types()[t].h : h) * 100.f)) +
               String::utf8(" % pine, needs 40 %)");
    if (!sim_->fish_rack_ok(t, x, y, w, h))   // M48
        return String::utf8("the drying rack needs open, windy ground (no forest or buildings close by)");
    if (!sim_->quarry_ok(t, x, y))
        return String::utf8(bt.quarry_good == sots::Good::Ore ? "too little bog ore here (%d %%) – dig in a bog or on a found deposit"
                                                              : "too little stone here (%d %%)") % Array::make(static_cast<int>(std::lround(sim_->quarry_stone(t, x, y) * 100)));
    return String::utf8("cannot be built here");
}

PackedInt32Array SotsSettlement::take_object_changes() {
    PackedInt32Array a;
    if (!ready()) return a;
    for (int i : sim_->take_object_changes()) a.push_back(i);
    return a;
}

// v0.96: statistikken – kolonner (PackedInt32Array/PackedFloat32Array) i stedet for én ordbok per punkt
Dictionary SotsSettlement::get_history() const {
    Dictionary d;
    if (!ready()) return d;
    // v0.97: én kolonne per tall (nøklene fra sots::hist_stat_name), og "day"
    const auto& hist = sim_->history();
    PackedInt32Array day;
    std::vector<PackedFloat32Array> cols(sots::kHistStats);
    for (const sots::HistoryPoint& h : hist) {
        day.push_back(h.day);
        for (int i = 0; i < sots::kHistStats; ++i) cols[i].push_back(h.v[i]);
    }
    d["day"] = day;
    for (int i = 0; i < sots::kHistStats; ++i) d[String(sots::hist_stat_name(i))] = cols[i];
    return d;
}

// v0.95: objektet i ruta (type << 4 | størrelse), for ruter som har endret seg (ungskog vokser)
int SotsSettlement::get_object(int i) const {
    if (!ready() || i < 0 || static_cast<size_t>(i) >= sim_->objects().size()) return 0;
    return sim_->objects()[static_cast<size_t>(i)];
}

// ---- M59: slutten og katastrofen ---------------------------------------------------------
namespace {
const char* kEndModes[] = {"endless", "goals", "line", "years"};
const char* kEndStates[] = {"none", "extinct", "abandoned", "goals", "line", "years"};
const char* kDisasterKeys[] = {"plague", "flood", "slide", "famine", "fire"};
const char* kDisasterNames[] = {"The Great Sickness", "The Great Flood", "The Great Slide", "The Years Without Summer",
                                "The Great Fire"};
}  // namespace

Dictionary SotsSettlement::get_ending() const {
    Dictionary d;
    if (!ready()) return d;
    d["mode"] = kEndModes[static_cast<int>(sim_->ending_mode())];
    d["state"] = kEndStates[static_cast<int>(sim_->ending_state())];
    return d;
}

void SotsSettlement::set_ending_mode(const String& mode) {
    if (!ready()) return;
    for (int i = 0; i < 4; ++i)
        if (mode == kEndModes[i]) sim_->set_ending_mode(static_cast<sots::EndMode>(i));
}

// M77: spilleren tar over bygda (eller har nettopp grunnlagt den) og begynner et nytt kapittel. family = slektas første sted
void SotsSettlement::begin_chapter(const Dictionary& data, int family, const String& mode, int from, const String& from_name) {
    if (!ready()) return;
    apply_goals(data);
    sots::EndMode m = sots::EndMode::Endless;
    for (int i = 0; i < 4; ++i) if (mode == kEndModes[i]) m = static_cast<sots::EndMode>(i);
    sim_->begin_chapter(family, m, from, from_name.utf8().get_data());
}

void SotsSettlement::hand_over(int to, const String& to_name) { if (ready()) sim_->hand_over(to, to_name.utf8().get_data()); }

// {alive, head (navnet på den eldste), head_id}
Dictionary SotsSettlement::get_family(int family) const {
    Dictionary d;
    if (!ready()) return d;
    const int head = sim_->family_head(family);
    d["alive"] = sim_->family_alive(family);
    d["head_id"] = head;
    d["head"] = head < 0 ? String() : gstr(sim_->people()[head].first_name + " " + sim_->people()[head].patronym);
    return d;
}

int SotsSettlement::get_family_movers(int family) const {
    return ready() ? static_cast<int>(sim_->pick_settlers(sim_->params().daughter_settlers, 0, family).size()) : 0;
}

void SotsSettlement::keep_playing() {
    if (ready()) sim_->keep_playing();
}

Dictionary SotsSettlement::get_legacy() const {
    Dictionary d;
    if (!ready()) return d;
    const sots::Legacy l = sim_->legacy();
    d["years"] = l.years; d["peak"] = l.peak; d["born"] = l.born; d["died"] = l.died; d["moved_away"] = l.moved_away;
    d["generations"] = l.generations; d["farms"] = l.farms; d["goals_done"] = l.goals_done; d["goals_total"] = l.goals_total;
    d["line_alive"] = l.line_alive; d["alive"] = l.alive; d["founders"] = sim_->founder_count();
    d["family"] = sim_->family();   // M77
    d["disaster"] = l.disaster >= 0 ? String(kDisasterNames[l.disaster]) : String();
    d["disaster_deaths"] = l.disaster_deaths; d["disaster_survived"] = l.disaster_survived; d["score"] = l.score;
    return d;
}

Dictionary SotsSettlement::get_disaster() const {
    Dictionary d;
    if (!ready() || sim_->disaster_struck_kind() < 0) return d;
    const int k = sim_->disaster_struck_kind();
    d["kind"] = kDisasterKeys[k];
    d["name"] = kDisasterNames[k];
    d["tick"] = sim_->disaster_struck_tick();
    d["year"] = static_cast<int>(sim_->disaster_struck_tick() / sots::kTicksPerYear) + 1;
    return d;
}

void SotsSettlement::debug_disaster(int kind, int64_t at_tick) {
    if (ready()) sim_->debug_disaster(kind, at_tick);
}

int SotsSettlement::debug_disaster_planned() const { return ready() ? sim_->debug_disaster_planned() : -1; }

}  // namespace godot
