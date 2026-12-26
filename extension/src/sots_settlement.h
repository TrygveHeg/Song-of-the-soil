// SotsSettlement: Godot-klasse for en bosetting (M3). Oversetter mellom sots::Settlement og Godot.
// Godot driver klokka: step(n) kalles fra _process etter valgt hastighet.
#pragma once

#include <memory>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "sots/settlement.hpp"
#include "sots_valley.h"
#include "sots_world.h"

namespace godot {

class SotsSettlement : public RefCounted {
    GDCLASS(SotsSettlement, RefCounted)

public:
    // data: {"male": [{"name", "genitive"}], "female": [...], "traits": [{"id","name","description"}],
    //        "genes": [{"id","name","alleles"}]} – se game/scripts/people_data.gd
    bool start(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed);
    // M7: lagring. load_state beholder den gamle bosettingen og setter get_load_error() om bytene ikke passer.
    PackedByteArray save_state() const;
    bool load_state(const Ref<SotsValley>& valley, const Dictionary& data, const PackedByteArray& bytes);
    String get_load_error() const { return load_error_; }
    void step(int n);
    bool flush_commands();   // v1.14.2: utfør det spilleren har bedt om uten at tida går (pause)
    // v1.14.2: rammen for startlageret før bygda er grunnlagt (eget objekt, brukes ikke som bygd)
    bool survey(const Ref<SotsValley>& valley, const Dictionary& data);
    Rect2i survey_at(int x, int y);   // tom = ingen plass her
    int get_tile_problem(const String& type_id, int x, int y) const;   // 0 = ruta kan bygges på
    int64_t get_tick() const;
    Dictionary get_calendar() const;
    Vector2i get_origin() const;

    int get_person_count() const;
    PackedVector2Array get_positions() const;
    PackedByteArray get_states() const;
    PackedByteArray get_job_kinds() const;   // M41
    PackedByteArray get_sexes() const;
    PackedFloat32Array get_ages() const;
    Dictionary get_person(int id) const;
    PackedStringArray get_mood_reasons(int id) const;
    String describe_look(int id) const;          // M58
    Dictionary get_look(int id) const;              // M58: det portrettet får
    Dictionary get_look_at_age(int id, double age) const;
    void debug_mark(int id, int marks);   // M58: PersonMark-biter
    Dictionary get_family_tree(int id) const;  // M6: tre generasjoner opp og ned
    int get_person_at(double x, double y, double radius) const;
    PackedVector2Array get_path(int id) const;

    Ref<Image> get_object_image() const;
    void command_all_go(int x, int y);

    // M4: bygg og varer
    Array get_building_types() const;                      // {id, name, w, h, cost_timber}
    // v0.68: mask = tomtas form rad for rad i fotavtrykket (1 = med); tom = hele rektangelet
    bool can_place(const String& type_id, int x, int y, int w = -1, int h = -1, const PackedByteArray& mask = PackedByteArray()) const;
    // M25: options = bitsett (1 grunnmur, 2 steinvegger, 4 to etasjer, 8 møkkakjeller); true = grunnmur som før
    void place_building(const String& type_id, int x, int y, int w = -1, int h = -1,
                        int options = 0, const PackedByteArray& mask = PackedByteArray());  // kommando, utføres neste tick
    // M11: {timber, stone, work}; M25: også det bygget gir (beds, store, hay_capacity, cows_capacity, life_years …)
    Dictionary get_build_cost(const String& type_id, int w, int h, int options, const PackedByteArray& mask = PackedByteArray()) const;
    Array get_roof_parts(int w, int h, const PackedByteArray& mask) const;
    // v0.69: bygget en ny tomt blir påbygg til (-1 = eget bygg)
    bool is_type_available(const String& type_id) const;     // v0.72: bygda kan skaffe stein/bord typen trenger
    int get_unavailable_options(const String& type_id) const; // v0.72: valg (bitsett) som trenger en vare bygda ikke kan skaffe
    int get_extension_target(const String& type_id, int x, int y, int w, int h, const PackedByteArray& mask = PackedByteArray(), bool big = false) const;   // v0.68: [Rect2i] (tom = ingen takform)
    Dictionary get_hazard(int x, int y, int w, int h) const;
    // M22: kjent-kartet. Bilde med én piksel per celle (255 = kjent), cellestørrelse i ruter, kjente forekomster
    Ref<Image> get_explored_image() const;
    int get_explore_cell() const;
    void set_neighbour_dirs(int mask);      // M37: bit per retning (0 nord … 7 nordvest)
    int get_neighbour_dirs() const;
    int get_neighbours_explored() const;
    // M38: datterbygd og skipsfart
    bool found_daughter(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed,
                        const Ref<SotsSettlement>& mother, bool by_sea, int family);   // family (M77): slekta fra dette stedet bryter opp, -1 = vanlig datterbygd
    String get_daughter_reason(bool known_by_land, bool by_sea) const;
    int ship_to(const Ref<SotsSettlement>& other);
    void debug_set_drover_days(int n) { if (ready()) sim_->debug_set_drover_days(n); }   // M73: 0 = dyra kommer straks
    void plan_ship(const Ref<SotsSettlement>& other);   // M73
    int get_ship_plan_days() const;
    godot::Dictionary get_drover() const;
    bool has_harbour() const;
    int get_ship_every_days() const;
    bool is_explored(int x, int y) const;
    PackedInt32Array get_known_deposits() const;   // indekser i SotsValley.get_deposits()
    PackedInt32Array get_deposit_hints() const;    // M33: skjulte forekomster med spor (indekser)
    Dictionary get_year() const;   // M18: {kind, sow_start, frost_shift, yield}   // M17: {flood, avalanche} – største fare i fotavtrykket
    void set_workers(int building_id, int n);
    Array get_buildings() const;
    int get_building_at(int x, int y) const;
    Array get_ground_items() const;                        // {x, y, count}
    int get_stock_total() const;
    PackedByteArray get_carrying() const;
    PackedInt32Array take_object_changes();
    int get_object(int i) const;   // v0.95
    Dictionary get_history() const;   // v0.96: statistikken

    // M5: varer, behov, årstider, åker og ved
    Dictionary get_stock_totals() const;                   // {tommer, ved, korn} i ferdige lagre
    PackedByteArray get_carrying_goods() const;            // vare-indeks per person (0 tømmer, 1 ved, 2 korn)
    PackedByteArray get_needs() const;                     // bit 1 sulten, 2 fryser, 4 død
    int get_alive_count() const;
    bool is_game_over() const;
    Array take_events();                                   // {tick, text} ferdig formulert
    String get_place_reason(const String& type_id, int x, int y, int w = -1, int h = -1,
                            const PackedByteArray& mask = PackedByteArray()) const;  // "" om det går

    // M7: riving og oversikt
    void demolish(int building_id);                        // kommando, utføres neste tick
    String get_demolish_reason(int building_id) const;     // "" om bygget kan rives
    void buy_cow(int building_id);                         // M21: kommando, utføres neste tick
    String get_buy_cow_reason(int building_id) const;      // M21: "" om kua kan kjøpes
    Array get_refit_options(int building_id) const;        // v0.86: [{bit, timber, stone, planks, work}]
    void refit(int building_id, int bits);                 // v0.86: kommando
    void cancel_refit(int building_id);
    Dictionary get_overview() const;
    Dictionary get_weather() const;                        // M10: {weather, dry_streak, rain_chance: [3]}
    Dictionary get_life(int id) const;                     // livshistorie: arbeid, båret, hendelser
    Array get_corpses() const;
    Array get_work_priorities() const;                      // M24: [{id, name, priority}] i fast rekkefølge
    Dictionary get_trade() const;                           // M39: {relation, credit, visits, post, next_day, goods: [...]}
    void set_trade(int good, int mode, int level);          // M39: 0 av, 1 selg over nivået, 2 kjøp opp til nivået
    Array get_goals() const;                                // M46: [{id, name, kind, target, value, done, tick, progress}]
    Array get_chronicle() const;                            // M50: [{tick, year, day, kind, a, b}]
    Array get_roster() const;                               // M50: alle som har bodd i bygda, lett (til bygdeboka)
    String farm_name_of(int building) const;                // M50: «Øvre Haugen» (tom = ikke et hus)
    String get_scenario_id() const;
    // M59: slutten og katastrofen
    Dictionary get_ending() const;          // {mode, state} som tekst: endless/goals/line/years; none/extinct/abandoned/…
    void set_ending_mode(const String& mode);
    void keep_playing();
    void begin_chapter(const Dictionary& data, int family, const String& mode, int from, const String& from_name);   // M77
    void hand_over(int to, const String& to_name);
    Dictionary get_family(int family) const;
    int get_family_movers(int family) const;   // så mange bryter opp til en ny dal, 0 = går ikke
    Dictionary get_legacy() const;
    Dictionary get_disaster() const;        // {} før den kom; ellers {kind, name, tick, year}
    void debug_disaster(int kind, int64_t at_tick);
    int debug_disaster_planned() const;
    Dictionary get_predators() const;                       // M52: {wolf, bear, wolf_base, bear_base, taken_year, dogs}
    void debug_set_predators(float wolf, float bear) { if (ready()) sim_->debug_set_predators(wolf, bear); }
    Dictionary get_case() const;                            // M76: saken på tinget ({} = ingen): {id, choice, votes_a, votes_b, days, names…}
    static String case_id(int kind);
    Array get_case_effects() const;                         // det som gjelder nå: {id, choice, days}
    Array get_loans() const;                                // korn lånt bort: {name, amount, sent, days, late}
    void decide_case(int choice);                           // 0 = la flertallet avgjøre, 1 = A, 2 = B
    void debug_raise_case(int kind, int a, int b);
    void debug_decide_case();
    void debug_cases_in_villages();
    Dictionary get_politics() const;                        // M40: {policy, policy_name, support, ting_day, church, farmers, cottars, …}
    bool was_rebased() const;                               // lastet i en dal som lages annerledes nå
    void set_horse_order(int n);                            // M42: hester kjøpmannen skal ha med
    void debug_add_goods(int good, int n);                  // M42: varer rett i lageret (tester)
    Dictionary get_holidays() const;                        // M55
    void set_holidays_on(int bits);                         // M55: 1 jul, 2 sankthans, 4 slåttegilde
    // M60–M62: stier, veier, redskap og tettsteder
    Ref<Image> get_track_image() const;                     // FORMAT_R8: 0 ingen, 1 tråkk, 2 sti, 3 vei
    PackedInt32Array take_track_changes();                  // rutene (y × bredde + x) som er endret
    int get_track(int x, int y) const;
    PackedInt32Array get_road_route(int ax, int ay, int bx, int by) const;   // trasé, tom = ingen vei fram
    int get_road_work(const PackedInt32Array& tiles) const; // tick arbeid
    void build_road(const PackedInt32Array& tiles);         // kommando
    void remove_road(int x, int y, int w, int h);           // kommando
    PackedInt32Array get_road_plan() const;
    PackedByteArray get_vehicles() const;                   // per person: 0 ingen, 1 kløvhest, 2 vogn, 3 slede, 4 leier en hest (M73)
    // M73: veien ut av dalen. (x, y) er dalens kontinentrute
    void update_links(const Ref<SotsWorld>& world, int x, int y);   // etter at noen har bygd vei på kontinentet
    void order_road_out(const Ref<SotsWorld>& world, int x, int y, int town, int crew);
    void stop_road_out();
    PackedInt32Array take_built_road();
    int wants_road_out() const;
    Dictionary get_road_out() const;                        // {} når ingen vei er bestilt
    Array get_dropped() const;                              // M73: lass som står igjen ute
    String get_heavy_reason(int bits) const;
    godot::Vector2i get_road_break(bool sea, int missing) const;   // M73
    godot::PackedInt32Array get_near_roads() const;
    void debug_add_cargo(int building, int good, int n, bool out);
    godot::Vector2i get_market_exit() const;
    bool found_village(const godot::Ref<SotsValley>& valley, const godot::Dictionary& data, int64_t seed);   // M63
    void set_steward(int mode);
    void set_place(int place);   // SPEK-M72: kontinentruta, y * verdensbredde + x
    // M72: slekt og nabohjelp. mingle: møtet mellom bygdene hver tiende dag, [{settlement, x, y, town, name, player}] (hovedtråden)
    static void mingle(const Array& parties);
    Array get_neighbours() const;                // {place, name, town, goodwill, theirs, days, alive, reason ("" = kan be om hjelp)}
    Array get_asks() const;                      // forespørslene: {id, place, name, kind, good, amount, left, days, enough_for, free_beds …}
    void answer_ask(int id, bool accept);        // kommando
    void ask_help(int place);                    // kommando; utføres ved neste møte
    int get_help_need() const;                   // 0 ingen, 1 mat, 2 ved
    int count_from(int place) const;             // levende her som sist flyttet fra stedet
    void change_goodwill(int place, float d);
    void debug_ask(int place, bool refugees, int amount);   // bare for tester
    int debug_move_to(const Ref<SotsSettlement>& other, int min_people);   // bare for tester: en husstand flytter straks; gir den eldstes id her
    String place_name(int place) const;
    int get_place() const;
    int get_steward() const;
    godot::Dictionary get_village_summary() const;
    void set_village_market(int town, const godot::Ref<SotsSettlement>& village);
    godot::Array take_village_deals();
    void village_trade(int good, int n);
    void answer_order(int id, bool accept);                 // M66: ja eller nei til et oppdrag i get_trade().orders
    Dictionary get_rank() const;                            // M67: {rank, name, next, needs: [{what, have, need}], guests}
    void debug_set_rank(int r);
    void debug_set_money(double coins);
    bool debug_offer_order();
    void set_trade_partner(int link);                       // indeks i get_trade().partners
    void debug_set_track(int x, int y, int level);
    void set_crop(int id, const String& crop);              // M74: grain, potatoes, flax, fallow, rotate (kommando)
    void debug_set_soil(int id, float soil);
    void debug_ripen(int id, bool on);   // v1.14.1: bare for tester
    Ref<Image> get_soil_image(float lo, float hi) const;    // M74: jorda på åkrene (RGBA, gjennomsiktig ellers); null uten åkrer
    void set_float_logs(int id, bool on);                   // M56: hogsten fløter tømmeret (kommando)
    Array get_floating() const;                             // M56: [Vector3i(x, y, stokker)] i elva
    Dictionary get_float_info() const;                      // M56: season, floating, arrived, lost
    void debug_float_logs(int x, int y, int n);             // M56: bare for tester
    void debug_set_float_season(bool on);
    bool is_floatable(int x, int y) const;
    void debug_set_ice(bool on, int days);                  // M57: bare for tester
    int debug_region_at(float x, float y) const;            // v0.98: bare for tester
    int get_home_region() const;
    void debug_set_snow(float cm);
    void set_heir_rule(int rule);                           // M54: 0 eldste barn, 1 eldste sønn
    int get_heir_rule() const;
    void set_policy(int policy);                            // M40: 0 ingen, 1 dugnad, 2 fattigkasse, 3 kirkeplikt
    void set_work_priority(int kind, int priority);         // M24: kommando (0 av, 1 lav, 2 vanlig, 3 høy)
    void debug_finish_building(int id);   // bare for tester og skjermbilder
    void debug_make_sick(int id, int kind, float days, float severity) {   // M51
        if (ready() && id >= 0 && id < static_cast<int>(sim_->people().size())) sim_->debug_make_sick(id, kind, days, severity);
    }
    void debug_ignite(int id) { if (ready() && id >= 0 && id < static_cast<int>(sim_->buildings().size())) sim_->debug_ignite(id); }   // M47
    void debug_set_fish_rack(int id, int fish, float dry) {   // M48
        if (ready() && id >= 0 && id < static_cast<int>(sim_->buildings().size())) sim_->debug_set_fish_rack(id, fish, dry);
    }
    void debug_set_neighbours_explored(int mask);   // M37: bare for tester og skjermbilder
    void debug_bond(int a, int b, int delta, int cause);   // M75: bare for tester (cause = BondCause)
    bool debug_reconcile(int a, int b);
    void debug_kill(int id);                                // M23: bare for tester og skjermbilder                              // M23: lik som ligger ute eller bæres
    int get_loose_cows() const;                            // M9: kyr uten fjøs                       // nøklene fra sots::Overview

protected:
    static void _bind_methods();

private:
    bool ready() const { return sim_ != nullptr; }
    // Leser navn, egenskaper, gener, byggtyper og varer fra data (også trait_names_ m.fl.)
    bool parse_data(const Dictionary& data, sots::PeopleData& pd, std::vector<sots::BuildingType>& types,
                    std::vector<sots::GoodType>& goods);
    Variant person_ref(int id) const;  // {id, name} eller null
    String building_label(int id) const;  // «Tømmerhus 3»
    String job_text(int id) const;
    String task_text(int id) const;
    String good_name(int g) const;                         // «tømmer», «ved», «korn»

    std::unique_ptr<sots::Settlement> sim_;
    PackedStringArray trait_names_;
    PackedStringArray gene_names_;                 // M6: «Styrke» …
    std::vector<PackedStringArray> gene_alleles_;  // «A», «a» per gen
    std::vector<PackedStringArray> gene_phenotypes_;  // M32: utseendet per anlegg for rangerte gener
    String load_error_;
    Dictionary goal_names_;   // M46: målets id → navn (fra data["goals"])
    std::vector<PackedStringArray> farm_names_;   // M50: gårdsnavn per slag (ved vann, i li, høyt, flatt, ellers)
    PackedStringArray farm_prefixes_;
    void apply_goals(const Dictionary& data);           // M46: data["goals"] inn i bygda (beholder det som er nådd)
    static void apply_scenario(const Dictionary& data, sots::SettlementParams& p, const std::vector<sots::GoodType>& goods);
};

}  // namespace godot
