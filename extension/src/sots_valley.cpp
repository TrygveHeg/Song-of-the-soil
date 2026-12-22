#include "sots_valley.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>

#include "sots/objects.hpp"
#include "sots/render.hpp"
#include <algorithm>
#include <vector>

namespace godot {

namespace {
const char* kLayers[] = {"height_m", "slope", "flow", "ocean", "lake", "river", "t_summer", "t_winter",
                         "grow_days", "precip", "snow", "ground", "soil_depth", "fertility", "vegetation",
                         "tree_density", "geology", "deposit", "deposit_richness", "stone", "peat", "fish",
                         "reindeer", "elk", "objects", "flood_risk", "avalanche_risk" /* M17 */,
                         "waterpower" /* M26 */, "surge_risk", "slide_risk", "rock_risk" /* M36 */};

PackedStringArray to_psa(const std::vector<std::string>& v) {
    PackedStringArray a;
    for (auto& s : v) a.push_back(String::utf8(s.c_str()));
    return a;
}

template <class T>
void copy_grid(const sots::Grid<T>& g, sots::GridF& out) {
    out = sots::GridF(g.w, g.h);
    for (size_t i = 0; i < g.size(); ++i) out[i] = static_cast<float>(g[i]);
}

Ref<Image> rgb_image(int w, int h, const std::vector<unsigned char>& rgb) {
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgb.size()));
    memcpy(bytes.ptrw(), rgb.data(), rgb.size());
    return Image::create_from_data(w, h, false, Image::FORMAT_RGB8, bytes);
}
}  // namespace

void SotsValley::_bind_methods() {
    ClassDB::bind_method(D_METHOD("get_width"), &SotsValley::get_width);
    ClassDB::bind_method(D_METHOD("get_height"), &SotsValley::get_height);
    ClassDB::bind_method(D_METHOD("get_tile_m"), &SotsValley::get_tile_m);
    ClassDB::bind_method(D_METHOD("get_info"), &SotsValley::get_info);
    ClassDB::bind_method(D_METHOD("get_check", "x", "y"), &SotsValley::get_check, DEFVAL(-1), DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("get_deposits"), &SotsValley::get_deposits);
    ClassDB::bind_method(D_METHOD("get_river_entries"), &SotsValley::get_river_entries);
    ClassDB::bind_method(D_METHOD("get_layer_names"), &SotsValley::get_layer_names);
    ClassDB::bind_method(D_METHOD("get_ground_names"), &SotsValley::get_ground_names);
    ClassDB::bind_method(D_METHOD("get_vegetation_names"), &SotsValley::get_vegetation_names);
    ClassDB::bind_method(D_METHOD("get_deposit_names"), &SotsValley::get_deposit_names);
    ClassDB::bind_method(D_METHOD("get_object_names"), &SotsValley::get_object_names);
    ClassDB::bind_method(D_METHOD("get_road_image"), &SotsValley::get_road_image);
    ClassDB::bind_method(D_METHOD("get_object_image"), &SotsValley::get_object_image);
    ClassDB::bind_method(D_METHOD("get_terrain_image"), &SotsValley::get_terrain_image);
    ClassDB::bind_method(D_METHOD("get_layer_image", "name"), &SotsValley::get_layer_image);
    ClassDB::bind_method(D_METHOD("get_layer_preview", "name", "lo", "hi"), &SotsValley::get_layer_preview);
    ClassDB::bind_method(D_METHOD("get_layer_range", "name"), &SotsValley::get_layer_range);
    ClassDB::bind_method(D_METHOD("get_value", "name", "x", "y"), &SotsValley::get_value);
}

Ref<Image> SotsValley::get_road_image() const {
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(valley_->w) * valley_->h);
    bytes.fill(0);
    for (int i : valley_->road) bytes.set(i, 3);
    return Image::create_from_data(valley_->w, valley_->h, false, Image::FORMAT_R8, bytes);
}

Dictionary SotsValley::get_check(int x, int y) const {
    sots::ValleyCheckParams p;
    sots::ValleyCheck c = sots::check_valley(*valley_, x, y, p);
    Dictionary d;
    d["farm"] = c.farm;
    d["forest"] = c.forest;
    d["water"] = c.water;
    d["stone"] = c.stone;
    d["land"] = c.land;
    d["ok"] = c.ok;
    d["missing"] = String::utf8(c.missing.c_str());
    d["radius_m"] = p.radius * valley_->tile_m;
    d["water_radius_m"] = p.water_radius * valley_->tile_m;
    d["farm_ok"] = c.farm >= p.min_farm;
    d["forest_ok"] = c.forest >= p.min_forest;
    d["water_ok"] = c.water >= p.min_water;
    d["stone_ok"] = c.stone >= p.min_stone;
    return d;
}

Dictionary SotsValley::get_info() const {
    Dictionary d;
    d["cx"] = valley_->cx;
    d["cy"] = valley_->cy;
    d["region"] = String::utf8(sots::region_names()[valley_->region].c_str());
    d["tile_m"] = valley_->tile_m;
    d["seed"] = static_cast<int64_t>(valley_->seed);
    d["bank_quality"] = valley_->bank_quality;   // M34: havet utenfor
    d["skrei_quality"] = valley_->skrei_quality;
    d["width"] = valley_->w;
    d["height"] = valley_->h;
    return d;
}

Array SotsValley::get_deposits() const {
    Array a;
    for (auto& dp : valley_->deposits) {
        Dictionary d;
        d["type"] = String::utf8(sots::deposit_names()[dp.type].c_str());
        d["x"] = dp.x;
        d["y"] = dp.y;
        d["radius"] = dp.radius;
        d["richness"] = dp.richness;
        d["hidden"] = dp.hidden;   // M37: nabodalene viser bare de som ikke er skjulte
        a.push_back(d);
    }
    return a;
}

Array SotsValley::get_river_entries() const {
    Array a;
    for (auto& e : valley_->river_entries) {
        Dictionary d;
        d["x"] = e.x;
        d["y"] = e.y;
        d["flow"] = e.flow;
        a.push_back(d);
    }
    return a;
}

PackedStringArray SotsValley::get_layer_names() const {
    PackedStringArray a;
    for (auto* n : kLayers) a.push_back(n);
    return a;
}
PackedStringArray SotsValley::get_ground_names() const { return to_psa(sots::ground_names()); }
PackedStringArray SotsValley::get_vegetation_names() const { return to_psa(sots::vegetation_names()); }
PackedStringArray SotsValley::get_deposit_names() const { return to_psa(sots::deposit_names()); }
PackedStringArray SotsValley::get_object_names() const { return to_psa(sots::object_names()); }

Ref<Image> SotsValley::get_object_image() const {
    const auto& g = valley_->objects;
    ERR_FAIL_COND_V_MSG(g.size() == 0, Ref<Image>(), "SotsValley: dalen har ingen objekter");
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(g.size()));
    memcpy(bytes.ptrw(), g.d.data(), g.size());
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_R8, bytes);
}

bool SotsValley::layer_as_float(const String& n, sots::GridF& out) const {
    const auto& v = *valley_;
    if (n == "height_m") { out = v.height_m; return true; }
    if (n == "slope") { out = v.slope; return true; }
    if (n == "flow") { out = v.flow; return true; }
    if (n == "t_summer") { out = v.t_summer; return true; }
    if (n == "t_winter") { out = v.t_winter; return true; }
    if (n == "grow_days") { out = v.grow_days; return true; }
    if (n == "precip") { out = v.precip; return true; }
    if (n == "snow") { out = v.snow; return true; }
    if (n == "soil_depth") { out = v.soil_depth; return true; }
    if (n == "fertility") { out = v.fertility; return true; }
    if (n == "tree_density") { out = v.tree_density; return true; }
    if (n == "deposit_richness") { out = v.deposit_richness; return true; }
    if (n == "stone") { out = v.stone; return true; }
    if (n == "peat") { out = v.peat; return true; }
    if (n == "fish") { out = v.fish; return true; }
    if (n == "reindeer") { out = v.reindeer; return true; }
    if (n == "elk") { out = v.elk; return true; }
    if (n == "flood_risk") { out = v.flood_risk; return true; }          // M17
    if (n == "avalanche_risk") { out = v.avalanche_risk; return true; }
    if (n == "surge_risk") { out = v.surge_risk; return true; }          // M36
    if (n == "slide_risk") { out = v.slide_risk; return true; }
    if (n == "rock_risk") { out = v.rock_risk; return true; }
    if (n == "waterpower") {   // M26: vannkraft = vannføring × helning i elveruter
        out = sots::GridF(v.w, v.h, 0.f);
        for (size_t i = 0; i < out.size(); ++i) out[i] = v.river[i] ? v.flow[i] * v.slope[i] : 0.f;
        return true;
    }
    if (n == "ocean") { copy_grid(v.ocean, out); return true; }
    if (n == "lake") { copy_grid(v.lake, out); return true; }
    if (n == "river") { copy_grid(v.river, out); return true; }
    if (n == "ground") { copy_grid(v.ground, out); return true; }
    if (n == "vegetation") { copy_grid(v.vegetation, out); return true; }
    if (n == "geology") { copy_grid(v.geology, out); return true; }
    if (n == "deposit") { copy_grid(v.deposit, out); return true; }
    if (n == "objects") { copy_grid(v.objects, out); return true; }
    return false;
}

Ref<Image> SotsValley::get_terrain_image() const {
    ERR_FAIL_COND_V_MSG(valley_->w == 0, Ref<Image>(), "SotsValley: tom dal");
    return rgb_image(valley_->w, valley_->h, sots::render_valley(*valley_));
}

Ref<Image> SotsValley::get_layer_image(const String& name) const {
    sots::GridF g;
    ERR_FAIL_COND_V_MSG(!layer_as_float(name, g), Ref<Image>(), "SotsValley: ukjent lag " + name);
    PackedFloat32Array f;
    f.resize(static_cast<int64_t>(g.size()));
    memcpy(f.ptrw(), g.d.data(), g.d.size() * sizeof(float));
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_RF, f.to_byte_array());
}

Ref<Image> SotsValley::get_layer_preview(const String& name, double lo, double hi) const {
    sots::GridF g;
    ERR_FAIL_COND_V_MSG(!layer_as_float(name, g), Ref<Image>(), "SotsValley: ukjent lag " + name);
    std::vector<unsigned char> rgb(g.size() * 3);
    for (size_t i = 0; i < g.size(); ++i) {
        float t = static_cast<float>((g[i] - lo) / (hi - lo));
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = static_cast<unsigned char>(t * 255.f);
    }
    return rgb_image(g.w, g.h, rgb);
}

// v0.85: overleggets skala etter dalen – laveste, høyeste og 99-persentilen av verdiene over den laveste
Dictionary SotsValley::get_layer_range(const String& name) const {
    Dictionary d;
    sots::GridF g;
    if (!layer_as_float(name, g) || g.size() == 0) return d;
    float mn = g[0], mx = g[0];
    for (size_t i = 0; i < g.size(); ++i) { mn = std::min(mn, g[i]); mx = std::max(mx, g[i]); }
    std::vector<float> above;
    above.reserve(g.size());
    for (size_t i = 0; i < g.size(); ++i)
        if (g[i] > mn + 1e-6f) above.push_back(g[i]);
    float p99 = mx;
    if (!above.empty()) {
        const size_t k = std::min(above.size() - 1, static_cast<size_t>(above.size() * 0.99));
        std::nth_element(above.begin(), above.begin() + static_cast<std::ptrdiff_t>(k), above.end());
        p99 = above[k];
    }
    d["min"] = mn;
    d["max"] = mx;
    d["p99"] = p99;
    return d;
}

double SotsValley::get_value(const String& name, int x, int y) const {
    const auto& v = *valley_;
    if (x < 0 || y < 0 || x >= v.w || y >= v.h) return 0.0;
    size_t i = static_cast<size_t>(y) * v.w + x;
    if (name == "height_m") return v.height_m[i];
    if (name == "slope") return v.slope[i];
    if (name == "fertility") return v.fertility[i];
    if (name == "tree_density") return v.tree_density[i];
    if (name == "ground") return v.ground[i];
    if (name == "vegetation") return v.vegetation[i];
    if (name == "deposit") return v.deposit[i];
    if (name == "deposit_richness") return v.deposit_richness[i];
    if (name == "geology") return v.geology[i];
    if (name == "grow_days") return v.grow_days[i];
    if (name == "t_summer") return v.t_summer[i];
    if (name == "t_winter") return v.t_winter[i];
    if (name == "flow") return v.flow[i];
    if (name == "fish") return v.fish[i];
    if (name == "stone") return v.stone[i];
    if (name == "peat") return v.peat[i];
    if (name == "objects") return v.objects[i];
    if (name == "waterpower") return v.river[i] ? v.flow[i] * v.slope[i] : 0.0;   // M26
    sots::GridF g;  // øvrige lag (tregere vei)
    if (layer_as_float(name, g)) return g[i];
    return 0.0;
}

}  // namespace godot
