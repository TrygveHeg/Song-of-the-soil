// Enkel visning av kartlag som RGB8-bilder (brukes av CLI og Godot-utvidelsen).
// Farger og skyggelegging som render_terrain() i prototype/mapgen.py.
#include "sots/render.hpp"

#include <algorithm>
#include <cmath>

#include "world_internal.hpp"

namespace sots {

namespace {

unsigned char u8(float v) { return static_cast<unsigned char>(std::fmax(0.f, std::fmin(255.f, v * 255.f + 0.5f))); }

const unsigned char kBiomeRgb[kBiomeCount][3] = {
    {38, 70, 108},   {70, 120, 160}, {235, 240, 245}, {150, 146, 120}, {120, 140, 80}, {46, 82, 50},
    {72, 112, 58},   {130, 120, 80}, {150, 160, 95},  {120, 116, 112}, {200, 190, 150}};

// Skyggelegging (azimut 315°, høyde 40°), som hillshade() i prototypen.
GridF hillshade(const World& w) {
    GridF hs(w.w, w.h);
    const float z = 60.f, az = 315.f * 3.14159265f / 180.f, alt = 40.f * 3.14159265f / 180.f;
    auto hz = [&](int x, int y) { return w.ocean(x, y) ? 0.f : w.height(x, y) * z; };
    for (int y = 0; y < w.h; ++y)
        for (int x = 0; x < w.w; ++x) {
            float gx = x == 0 ? hz(1, y) - hz(0, y) : x == w.w - 1 ? hz(x, y) - hz(x - 1, y) : 0.5f * (hz(x + 1, y) - hz(x - 1, y));
            float gy = y == 0 ? hz(x, 1) - hz(x, 0) : y == w.h - 1 ? hz(x, y) - hz(x, y - 1) : 0.5f * (hz(x, y + 1) - hz(x, y - 1));
            float slope = 1.5707963f - std::atan(std::hypot(gx, gy));
            float aspect = std::atan2(-gx, gy);
            float v = std::sin(alt) * std::sin(slope) + std::cos(alt) * std::cos(slope) * std::cos(az - aspect);
            hs(x, y) = std::fmax(0.f, std::fmin(1.f, v));
        }
    return hs;
}

}  // namespace

std::vector<unsigned char> render_terrain(const World& w) {
    std::vector<unsigned char> rgb(static_cast<size_t>(w.w) * w.h * 3);
    GridF hs = hillshade(w);
    GridB big_river(w.w, w.h);
    for (size_t i = 0; i < big_river.size(); ++i) big_river[i] = w.river[i] && w.flow[i] > 2500.f;
    big_river = detail::dilate_cross(big_river, 1);
    const bool has_biome = w.biome.size() == w.height.size();
    for (size_t i = 0; i < w.height.size(); ++i) {
        float r, g, b;
        if (w.ocean[i]) {
            float d = std::fmin(w.depth[i] / 0.5f, 1.f);
            r = (60 * (1 - d) + 20 * d) / 255.f;
            g = (105 * (1 - d) + 40 * d) / 255.f;
            b = (150 * (1 - d) + 75 * d) / 255.f;
        } else {
            uint8_t bi = has_biome ? w.biome[i] : static_cast<uint8_t>(kMeadow);
            r = kBiomeRgb[bi][0] / 255.f;
            g = kBiomeRgb[bi][1] / 255.f;
            b = kBiomeRgb[bi][2] / 255.f;
            float s = 0.45f + 0.75f * hs[i];
            r *= s; g *= s; b *= s;
            if (w.river[i] || big_river[i]) { r = 70 / 255.f; g = 125 / 255.f; b = 170 / 255.f; }
        }
        if (!w.playable[i]) { r *= 0.55f; g *= 0.55f; b *= 0.55f; }
        rgb[i * 3] = u8(r);
        rgb[i * 3 + 1] = u8(g);
        rgb[i * 3 + 2] = u8(b);
    }
    return rgb;
}

std::vector<unsigned char> render_gray(const World& w, const GridF& g, float lo, float hi) {
    std::vector<unsigned char> rgb(g.size() * 3);
    for (size_t i = 0; i < g.size(); ++i) {
        float v = w.ocean[i] && g[i] == 0.f ? 0.15f : (g[i] - lo) / (hi - lo);
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = u8(v);
    }
    return rgb;
}

}  // namespace sots
