#pragma once
// M62: et tettsted som ordbok for GDScript (kartet, dalen og handelsvinduet)
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "sots/goods.hpp"
#include "sots/world.hpp"

namespace godot {

inline Dictionary town_dict(const sots::Town& t) {
    Dictionary d;
    d["x"] = t.x;
    d["y"] = t.y;
    d["name"] = String::utf8(t.name.c_str());
    d["kind"] = String::utf8(sots::town_kind_name(t.kind));
    d["admin"] = t.kind == sots::kTownAdmin;
    d["port"] = t.port;
    d["region"] = String::utf8(sots::region_names()[t.region].c_str());
    PackedStringArray services, wants, makes;
    static const char* kNames[4] = {"doctor", "post office", "court", "bank"};
    for (int k = 0; k < 4; ++k) if (t.services >> k & 1) services.push_back(kNames[k]);
    const auto& goods = sots::default_goods();
    for (int g = 0; g < sots::kGoodCount; ++g) {
        if (t.wants >> g & 1) wants.push_back(String::utf8(goods[g].name.c_str()));
        if (t.makes >> g & 1) makes.push_back(String::utf8(goods[g].name.c_str()));
    }
    d["services"] = services;
    d["wants"] = wants;
    d["makes"] = makes;
    return d;
}

}  // namespace godot
