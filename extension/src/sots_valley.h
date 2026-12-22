// SotsValley: Godot-klasse for et dalkart (M2). Lages med SotsWorld.generate_valley(x, y).
#pragma once

#include <memory>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include "sots/valley.hpp"

namespace godot {

class SotsValley : public RefCounted {
    GDCLASS(SotsValley, RefCounted)

public:
    void set_valley(sots::Valley&& v) { valley_ = std::make_shared<const sots::Valley>(std::move(v)); }
    // Delt med SotsSettlement (bare C++)
    std::shared_ptr<const sots::Valley> get_shared() const { return valley_; }

    int get_width() const { return valley_->w; }
    int get_height() const { return valley_->h; }
    double get_tile_m() const { return valley_->tile_m; }
    Dictionary get_info() const;          // cx, cy, region, tile_m, seed
    Dictionary get_check(int x = -1, int y = -1) const;   // spillbarhet rundt (x, y), standard midten
    Array get_deposits() const;           // [{type, x, y, radius, richness}]
    Array get_river_entries() const;      // [{x, y, flow}]

    PackedStringArray get_layer_names() const;
    PackedStringArray get_ground_names() const;
    PackedStringArray get_vegetation_names() const;
    PackedStringArray get_deposit_names() const;
    PackedStringArray get_object_names() const;

    Ref<Image> get_terrain_image() const;
    Ref<Image> get_layer_image(const String& name) const;                     // FORMAT_RF
    Ref<Image> get_layer_preview(const String& name, double lo, double hi) const;  // RGB8
    Dictionary get_layer_range(const String& name) const;   // v0.85: {min, max, p99} – p99 av verdiene over min
    double get_value(const String& name, int x, int y) const;
    Ref<Image> get_road_image() const;    // M62: FORMAT_R8, 3 = landevei (som SotsSettlement.get_track_image)
    Ref<Image> get_object_image() const;  // FORMAT_R8: type << 4 | størrelse (sots/objects.hpp)

protected:
    static void _bind_methods();

private:
    // Fyller out med laget som flyttall; false om navnet er ukjent
    bool layer_as_float(const String& name, sots::GridF& out) const;

    std::shared_ptr<const sots::Valley> valley_ = std::make_shared<const sots::Valley>();
};

}  // namespace godot
