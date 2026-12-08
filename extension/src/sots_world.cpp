#include "sots_world.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/array.hpp>

#include "sots/render.hpp"

namespace godot {

namespace {
// Navn på lagene slik GDScript ser dem
const char* kFloatLayers[] = {"height", "height_initial", "elev_m", "slope", "depth", "flow",
                              "precip", "maritime", "t_winter", "t_summer", "grow_days",
                              "frost_months", "snow", "fjord_carve", "spine_x", "belt", "alpine",
                              "soil_depth", "fertility", "farmable", "forest_density", "stone", "hydro",
                              "peat", "reindeer", "elk", "fish", "fish_coast", "fish_fjord", "fish_banks",
                              "fish_skrei", "salmon", "ore_iron", "ore_copper", "ore_soapstone", "ore_slate",
                              "ore_lime"};
const char* kBoolLayers[] = {"ocean", "land", "lakes", "river", "playable", "bog", "bare_rock"};
const char* kCodeLayers[] = {"biome", "geology", "region"};  // heltallskoder, se get_*_names()
const char* kOreLayers[] = {"ore_iron", "ore_copper", "ore_soapstone", "ore_slate", "ore_lime"};

PackedStringArray to_psa(const std::vector<std::string>& v) {
    PackedStringArray a;
    for (auto& s : v) a.push_back(String::utf8(s.c_str()));
    return a;
}
}  // namespace

void SotsWorld::_bind_methods() {
    ClassDB::bind_method(D_METHOD("generate", "seed", "options"), &SotsWorld::generate, DEFVAL(Dictionary()));
    ClassDB::bind_method(D_METHOD("get_width"), &SotsWorld::get_width);
    ClassDB::bind_method(D_METHOD("get_height"), &SotsWorld::get_height);
    ClassDB::bind_method(D_METHOD("is_generated"), &SotsWorld::is_generated);
    ClassDB::bind_method(D_METHOD("get_info"), &SotsWorld::get_info);
    ClassDB::bind_method(D_METHOD("get_shape_names"), &SotsWorld::get_shape_names);
    ClassDB::bind_method(D_METHOD("get_feature_names"), &SotsWorld::get_feature_names);
    ClassDB::bind_method(D_METHOD("get_layer_names"), &SotsWorld::get_layer_names);
    ClassDB::bind_method(D_METHOD("get_terrain_image"), &SotsWorld::get_terrain_image);
    ClassDB::bind_method(D_METHOD("get_layer_image", "name"), &SotsWorld::get_layer_image);
    ClassDB::bind_method(D_METHOD("get_layer_preview", "name", "lo", "hi"), &SotsWorld::get_layer_preview);
    ClassDB::bind_method(D_METHOD("get_value", "name", "x", "y"), &SotsWorld::get_value);
    ClassDB::bind_method(D_METHOD("get_stats"), &SotsWorld::get_stats);
    ClassDB::bind_method(D_METHOD("get_fish_features"), &SotsWorld::get_fish_features);
    ClassDB::bind_method(D_METHOD("get_start_sites"), &SotsWorld::get_start_sites);
    ClassDB::bind_method(D_METHOD("get_biome_names"), &SotsWorld::get_biome_names);
    ClassDB::bind_method(D_METHOD("get_region_names"), &SotsWorld::get_region_names);
    ClassDB::bind_method(D_METHOD("get_rock_names"), &SotsWorld::get_rock_names);
    ClassDB::bind_method(D_METHOD("generate_valley", "x", "y"), &SotsWorld::generate_valley);
}

void SotsWorld::generate(int64_t seed, const Dictionary& options) {
    sots::GenParams p;
    p.seed = static_cast<uint64_t>(seed);
    if (options.has("width")) p.width = options["width"];
    if (options.has("height")) p.height = options["height"];
    if (options.has("erosion_iters")) p.erosion_iters = options["erosion_iters"];
    if (options.has("shape")) p.shape = String(options["shape"]).utf8().get_data();
    if (options.has("lofoten")) p.lofoten = bool(options["lofoten"]) ? 1 : 0;
    if (options.has("features")) {
        PackedStringArray f = options["features"];
        p.features_set = true;
        for (int i = 0; i < f.size(); ++i) p.features.push_back(f[i].utf8().get_data());
    }
    world_ = sots::generate(p);
    generated_ = true;
}

Dictionary SotsWorld::get_info() const {
    Dictionary d;
    d["seed"] = static_cast<int64_t>(world_.seed);
    d["width"] = world_.w;
    d["height"] = world_.h;
    d["shape"] = String::utf8(world_.shape.c_str());
    d["lofoten"] = world_.lofoten;
    PackedStringArray f;
    for (auto& s : world_.features) f.push_back(String::utf8(s.c_str()));
    d["features"] = f;
    return d;
}

PackedStringArray SotsWorld::get_shape_names() const {
    PackedStringArray a;
    for (auto& s : sots::builtin_shapes()) a.push_back(String::utf8(s.name.c_str()));
    return a;
}

PackedStringArray SotsWorld::get_feature_names() const {
    PackedStringArray a;
    for (auto& f : sots::builtin_features()) a.push_back(String::utf8(f.name.c_str()));
    return a;
}

PackedStringArray SotsWorld::get_layer_names() const {
    PackedStringArray a;
    for (auto* n : kFloatLayers) a.push_back(n);
    for (auto* n : kBoolLayers) a.push_back(n);
    for (auto* n : kCodeLayers) a.push_back(n);
    return a;
}

const sots::GridF* SotsWorld::float_layer(const String& n) const {
    const auto& w = world_;
    if (n == "height") return &w.height;
    if (n == "height_initial") return &w.height_initial;
    if (n == "elev_m") return &w.elev_m;
    if (n == "slope") return &w.slope;
    if (n == "depth") return &w.depth;
    if (n == "flow") return &w.flow;
    if (n == "precip") return &w.precip;
    if (n == "maritime") return &w.maritime;
    if (n == "t_winter") return &w.t_winter;
    if (n == "t_summer") return &w.t_summer;
    if (n == "grow_days") return &w.grow_days;
    if (n == "frost_months") return &w.frost_months;
    if (n == "snow") return &w.snow;
    if (n == "fjord_carve") return &w.fjord_carve;
    if (n == "spine_x") return &w.spine_x;
    if (n == "belt") return &w.belt;
    if (n == "alpine") return &w.alpine;
    if (n == "soil_depth") return &w.soil_depth;
    if (n == "fertility") return &w.fertility;
    if (n == "farmable") return &w.farmable;
    if (n == "forest_density") return &w.forest_density;
    if (n == "stone") return &w.stone;
    if (n == "hydro") return &w.hydro;
    if (n == "peat") return &w.peat;
    if (n == "reindeer") return &w.reindeer;
    if (n == "elk") return &w.elk;
    if (n == "fish") return &w.fish;
    if (n == "fish_coast") return &w.fish_coast;
    if (n == "fish_fjord") return &w.fish_fjord;
    if (n == "fish_banks") return &w.fish_banks;
    if (n == "fish_skrei") return &w.fish_skrei;
    if (n == "salmon") return &w.salmon;
    for (size_t k = 0; k < w.ore.size() && k < 5; ++k)
        if (n == kOreLayers[k]) return &w.ore[k];
    return nullptr;
}

const sots::GridB* SotsWorld::bool_layer(const String& n) const {
    const auto& w = world_;
    if (n == "ocean") return &w.ocean;
    if (n == "land") return &w.land;
    if (n == "lakes") return &w.lakes;
    if (n == "river") return &w.river;
    if (n == "playable") return &w.playable;
    if (n == "bog") return &w.bog;
    if (n == "bare_rock") return &w.bare_rock;
    return nullptr;
}

const sots::Grid<uint8_t>* SotsWorld::code_layer(const String& n) const {
    if (n == "biome") return &world_.biome;
    if (n == "geology") return &world_.geology;
    if (n == "region") return &world_.region;
    return nullptr;
}

Dictionary SotsWorld::get_stats() const {
    Dictionary d;
    if (!generated_) return d;
    sots::WorldStats s = sots::compute_stats(world_);
    d["land_share_playable"] = s.land_share_playable;
    d["flatbygdene_coast_cells"] = s.flatbygdene_coast_cells;
    d["top_m"] = s.top_m;
    d["lake_cells"] = s.lake_cells;
    d["river_cells"] = s.river_cells;
    Dictionary share, farm;
    const char* rn[3] = {"Fjordlandet", "Flatbygdene", "Nordkysten"};
    for (int r = 0; r < 3; ++r) {
        share[rn[r]] = s.region_share[r];
        farm[rn[r]] = s.region_farmable[r];
    }
    d["region_share"] = share;
    d["region_farmable"] = farm;
    return d;
}

Array SotsWorld::get_fish_features() const {
    Array a;
    for (auto& f : world_.fish_features) {
        Dictionary d;
        d["type"] = String::utf8(f.type.c_str());
        d["x"] = f.x;
        d["y"] = f.y;
        d["radius"] = f.radius;
        d["quality"] = f.quality;
        d["season"] = String::utf8(f.season.c_str());
        a.push_back(d);
    }
    return a;
}

Array SotsWorld::get_start_sites() const {
    Array a;
    for (auto& s : world_.starts) {
        Dictionary d;
        d["x"] = s.x;
        d["y"] = s.y;
        d["score"] = s.score;
        d["region"] = String::utf8(sots::region_names()[s.region].c_str());
        a.push_back(d);
    }
    return a;
}

Ref<SotsValley> SotsWorld::generate_valley(int x, int y) const {
    ERR_FAIL_COND_V_MSG(!generated_, Ref<SotsValley>(), "SotsWorld: kall generate() først");
    Ref<SotsValley> v;
    v.instantiate();
    v->set_valley(sots::generate_valley(world_, x, y));
    return v;
}

PackedStringArray SotsWorld::get_biome_names() const { return to_psa(sots::biome_names()); }
PackedStringArray SotsWorld::get_region_names() const { return to_psa(sots::region_names()); }
PackedStringArray SotsWorld::get_rock_names() const { return to_psa(sots::rock_names()); }

static Ref<Image> rgb_image(int w, int h, const std::vector<unsigned char>& rgb) {
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgb.size()));
    memcpy(bytes.ptrw(), rgb.data(), rgb.size());
    return Image::create_from_data(w, h, false, Image::FORMAT_RGB8, bytes);
}

Ref<Image> SotsWorld::get_terrain_image() const {
    ERR_FAIL_COND_V_MSG(!generated_, Ref<Image>(), "SotsWorld: kall generate() først");
    return rgb_image(world_.w, world_.h, sots::render_terrain(world_));
}

Ref<Image> SotsWorld::get_layer_image(const String& name) const {
    ERR_FAIL_COND_V_MSG(!generated_, Ref<Image>(), "SotsWorld: kall generate() først");
    PackedFloat32Array f;
    f.resize(static_cast<int64_t>(world_.w) * world_.h);
    if (auto* g = float_layer(name)) {
        memcpy(f.ptrw(), g->d.data(), g->d.size() * sizeof(float));
    } else if (auto* b = bool_layer(name)) {
        for (size_t i = 0; i < b->size(); ++i) f.set(static_cast<int64_t>(i), (*b)[i] ? 1.0f : 0.0f);
    } else if (auto* cl = code_layer(name)) {
        for (size_t i = 0; i < cl->size(); ++i) f.set(static_cast<int64_t>(i), static_cast<float>((*cl)[i]));
    } else {
        ERR_FAIL_V_MSG(Ref<Image>(), "SotsWorld: ukjent lag " + name);
    }
    return Image::create_from_data(world_.w, world_.h, false, Image::FORMAT_RF, f.to_byte_array());
}

Ref<Image> SotsWorld::get_layer_preview(const String& name, double lo, double hi) const {
    ERR_FAIL_COND_V_MSG(!generated_, Ref<Image>(), "SotsWorld: kall generate() først");
    sots::GridF tmp;
    const sots::GridF* g = float_layer(name);
    if (!g) {
        tmp = sots::GridF(world_.w, world_.h);
        if (auto* b = bool_layer(name)) {
            for (size_t i = 0; i < b->size(); ++i) tmp[i] = (*b)[i] ? 1.f : 0.f;
        } else if (auto* cl = code_layer(name)) {
            for (size_t i = 0; i < cl->size(); ++i) tmp[i] = (*cl)[i];
        } else {
            ERR_FAIL_V_MSG(Ref<Image>(), "SotsWorld: ukjent lag " + name);
        }
        g = &tmp;
    }
    return rgb_image(world_.w, world_.h, sots::render_gray(world_, *g, static_cast<float>(lo), static_cast<float>(hi)));
}

double SotsWorld::get_value(const String& name, int x, int y) const {
    if (!generated_ || x < 0 || y < 0 || x >= world_.w || y >= world_.h) return 0.0;
    if (auto* g = float_layer(name)) return (*g)(x, y);
    if (auto* b = bool_layer(name)) return (*b)(x, y) ? 1.0 : 0.0;
    if (auto* cl = code_layer(name)) return (*cl)(x, y);
    return 0.0;
}

}  // namespace godot
