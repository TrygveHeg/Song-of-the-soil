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

namespace godot {

class SotsSettlement : public RefCounted {
    GDCLASS(SotsSettlement, RefCounted)

public:
    // data: {"male": [{"name", "genitive"}], "female": [...], "traits": [{"id","name","description"}],
    //        "genes": [{"id","name","alleles"}]} – se game/scripts/people_data.gd
    bool start(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed);
    void step(int n);
    int64_t get_tick() const;
    Dictionary get_calendar() const;
    Vector2i get_origin() const;

    int get_person_count() const;
    PackedVector2Array get_positions() const;
    PackedByteArray get_states() const;
    PackedByteArray get_sexes() const;
    PackedFloat32Array get_ages() const;
    Dictionary get_person(int id) const;
    int get_person_at(double x, double y, double radius) const;
    PackedVector2Array get_path(int id) const;

    Ref<Image> get_object_image() const;
    void command_all_go(int x, int y);

    // M4: bygg og varer
    Array get_building_types() const;                      // {id, name, w, h, cost_timber}
    bool can_place(const String& type_id, int x, int y) const;
    void place_building(const String& type_id, int x, int y);  // kommando, utføres neste tick
    void set_workers(int building_id, int n);
    Array get_buildings() const;
    int get_building_at(int x, int y) const;
    Array get_ground_items() const;                        // {x, y, count}
    int get_stock_total() const;
    PackedByteArray get_carrying() const;
    PackedInt32Array take_object_changes();

protected:
    static void _bind_methods();

private:
    bool ready() const { return sim_ != nullptr; }
    Variant person_ref(int id) const;  // {id, name} eller null
    String building_label(int id) const;  // «Tømmerhus 3»
    String job_text(int id) const;
    String task_text(int id) const;

    std::unique_ptr<sots::Settlement> sim_;
    PackedStringArray trait_names_;
};

}  // namespace godot
