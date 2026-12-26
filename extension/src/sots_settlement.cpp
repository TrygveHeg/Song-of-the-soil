// SotsSettlement: metodelista for Godot, oppstart, data fra JSON, lagring, klokka, været, stiene og utforskingen.
// Resten ligger etter tema i settlement_buildings/people/trade/events/stats.cpp
#include "settlement_shared.h"

namespace godot {

void SotsSettlement::_bind_methods() {
    ClassDB::bind_method(D_METHOD("start", "valley", "x", "y", "data", "seed"), &SotsSettlement::start);
    ClassDB::bind_method(D_METHOD("save_state"), &SotsSettlement::save_state);
    ClassDB::bind_method(D_METHOD("load_state", "valley", "data", "bytes"), &SotsSettlement::load_state);
    ClassDB::bind_method(D_METHOD("get_load_error"), &SotsSettlement::get_load_error);
    ClassDB::bind_method(D_METHOD("step", "n"), &SotsSettlement::step);
    ClassDB::bind_method(D_METHOD("flush_commands"), &SotsSettlement::flush_commands);   // v1.14.2
    ClassDB::bind_method(D_METHOD("survey", "valley", "data"), &SotsSettlement::survey);
    ClassDB::bind_method(D_METHOD("survey_at", "x", "y"), &SotsSettlement::survey_at);
    ClassDB::bind_method(D_METHOD("get_tile_problem", "type_id", "x", "y"), &SotsSettlement::get_tile_problem);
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
    ClassDB::bind_method(D_METHOD("get_extension_target", "type_id", "x", "y", "w", "h", "mask", "big"), &SotsSettlement::get_extension_target,
                         DEFVAL(PackedByteArray()), DEFVAL(false));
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
    ClassDB::bind_method(D_METHOD("debug_ripen", "id", "on"), &SotsSettlement::debug_ripen, DEFVAL(true));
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

bool SotsSettlement::was_rebased() const { return ready() && sim_->rebased(); }   // feilliste: gammel dal

void SotsSettlement::debug_set_neighbours_explored(int mask) {   // M37
    if (ready()) sim_->debug_set_neighbours_explored(static_cast<uint8_t>(mask & 0xff));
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

bool SotsSettlement::flush_commands() { return ready() && sim_->apply_commands(); }

bool SotsSettlement::survey(const Ref<SotsValley>& valley, const Dictionary& data) {
    ERR_FAIL_COND_V_MSG(valley.is_null(), false, "SotsSettlement: mangler dal");
    sots::PeopleData pd;
    std::vector<sots::BuildingType> types;
    std::vector<sots::GoodType> goods;
    if (!parse_data(data, pd, types, goods)) return false;
    sim_ = std::make_unique<sots::Settlement>(valley->get_shared(), pd, std::move(types), 0, sots::SettlementParams{}, std::move(goods));
    sim_->survey();
    return true;
}

Rect2i SotsSettlement::survey_at(int x, int y) {
    int sx = 0, sy = 0;
    if (!ready() || !sim_->survey_at(x, y, sx, sy)) return Rect2i();
    const sots::BuildingType& t = sim_->building_types()[sim_->type_index("lager")];
    return Rect2i(sx, sy, t.w, t.h);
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
void SotsSettlement::debug_set_track(int x, int y, int level) { if (ready()) sim_->debug_set_track(x, y, level); }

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

Ref<Image> SotsSettlement::get_object_image() const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const auto& g = sim_->objects();
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(g.size()));
    memcpy(bytes.ptrw(), g.d.data(), g.size());
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_R8, bytes);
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

bool SotsSettlement::is_game_over() const { return ready() && sim_->game_over(); }

PackedInt32Array SotsSettlement::take_object_changes() {
    PackedInt32Array a;
    if (!ready()) return a;
    for (int i : sim_->take_object_changes()) a.push_back(i);
    return a;
}

// v0.95: objektet i ruta (type << 4 | størrelse), for ruter som har endret seg (ungskog vokser)
int SotsSettlement::get_object(int i) const {
    if (!ready() || i < 0 || static_cast<size_t>(i) >= sim_->objects().size()) return 0;
    return sim_->objects()[static_cast<size_t>(i)];
}

}  // namespace godot
