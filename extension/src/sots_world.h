// SotsWorld: Godot-klasse som eier et generert kontinent og gir lagene ut som bilder.
#pragma once

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include "sots/world.hpp"
#include "sots_valley.h"

namespace godot {

class SotsWorld : public RefCounted {
    GDCLASS(SotsWorld, RefCounted)

public:
    // options (alle valgfrie): width, height, erosion_iters, shape (String),
    // lofoten (bool), features (PackedStringArray)
    void generate(int64_t seed, const Dictionary& options);

    int get_width() const { return world_.w; }
    int get_height() const { return world_.h; }
    bool is_generated() const { return generated_; }
    Dictionary get_info() const;

    PackedStringArray get_shape_names() const;
    PackedStringArray get_feature_names() const;
    bool shapes_from_json() const;   // true når grunnformene kom fra data/shapes.json
    PackedStringArray get_layer_names() const;

    // Ferdig fargelagt terrengbilde (RGB8)
    Ref<Image> get_terrain_image() const;
    // Ett lag som flyttall (FORMAT_RF), for shadere og videre beregning
    Ref<Image> get_layer_image(const String& name) const;
    // Ett lag som gråtonebilde (RGB8) skalert lo..hi, for rask visning
    Ref<Image> get_layer_preview(const String& name, double lo, double hi) const;
    // Verdi i én rute
    double get_value(const String& name, int x, int y) const;

    // Statistikk, fiskeplasser og foreslåtte startsteder
    Dictionary get_stats() const;
    Array get_fish_features() const;   // [{type, x, y, radius, quality, season}]
    void place_villages(int count);   // M63
    // M77: bygdene spilleren har forlatt, etter dem kartet hadde fra før
    int add_village(int x, int y, const String& name);   // nummeret i get_towns
    Array get_extra_towns() const;     // [{x, y, name}], til lagringen
    void set_extra_towns(const Array& list);
    Array get_towns() const;           // M62: se town_dict.h, med index
    Array get_roads() const;           // PackedVector2Array per vei (rutemidter), også de bygdene har bygd (M73)
    Dictionary road_gap(int cx, int cy, int town) const;   // M73: {cells, route, km, days, timber} – det som mangler av vei
    void add_road(const PackedInt32Array& cells);
    PackedInt32Array get_built_roads() const;
    void set_built_roads(const PackedInt32Array& cells);   // i stedet for dem som er bygd (ved lasting)
    const sots::World& world() const { return world_; }
    Array get_sea_lanes() const;
    int town_at(int x, int y, int r) const;   // tettstedet innen r ruter, -1 = ingen
    Array get_start_sites() const;     // [{x, y, score, region}]
    PackedStringArray get_biome_names() const;
    PackedStringArray get_region_names() const;
    PackedStringArray get_rock_names() const;

    // Dalkart (M2) for kontinentruta (x, y): 3×3 km, 1000×1000 ruter à 3 m
    Ref<SotsValley> generate_valley(int x, int y) const;

protected:
    static void _bind_methods();

private:
    const sots::GridF* float_layer(const String& name) const;
    const sots::GridB* bool_layer(const String& name) const;
    const sots::Grid<uint8_t>* code_layer(const String& name) const;

    sots::World world_;
    bool generated_ = false;
    size_t base_towns_ = 0;   // M77
};

}  // namespace godot
