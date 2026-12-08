// Enkel visning av kartlag som RGB8-bilder (brukes av CLI og Godot-utvidelsen).
#include "sots/render.hpp"

#include <cmath>

namespace sots {

static unsigned char u8(float v) { return static_cast<unsigned char>(std::fmax(0.f, std::fmin(255.f, v * 255.f))); }

// Enkel terrengvisning: hav etter dybde, land etter høyde med skyggelegging, elver og innsjøer.
std::vector<unsigned char> render_terrain(const World& w) {
    std::vector<unsigned char> rgb(static_cast<size_t>(w.w) * w.h * 3);
    for (int y = 0; y < w.h; ++y)
        for (int x = 0; x < w.w; ++x) {
            size_t i = static_cast<size_t>(y) * w.w + x;
            float r, g, b;
            if (w.ocean[i]) {
                float d = std::fmin(w.depth[i] / 0.5f, 1.f);
                r = 0.24f * (1 - d) + 0.08f * d; g = 0.41f * (1 - d) + 0.16f * d; b = 0.59f * (1 - d) + 0.29f * d;
            } else if (w.lakes[i] || w.river[i]) {
                r = 0.27f; g = 0.49f; b = 0.67f;
            } else {
                float e = w.elev_m[i];
                if (w.t_summer[i] < 5.5f && w.precip[i] > 0.5f) { r = g = b = 0.93f; }          // isbre
                else if (w.t_summer[i] < 8.f) { r = 0.59f; g = 0.57f; b = 0.47f; }              // snaufjell
                else if (w.t_summer[i] < 10.f) { r = 0.47f; g = 0.55f; b = 0.31f; }             // fjellbjørk
                else if (w.t_summer[i] < 13.f) { r = 0.18f; g = 0.32f; b = 0.20f; }             // barskog
                else { r = 0.28f; g = 0.44f; b = 0.23f; }                                        // løvskog
                // skyggelegging fra nordvest
                int xl = x > 0 ? x - 1 : x, yu = y > 0 ? y - 1 : y;
                float dz = (w.height(x, y) - w.height(xl, y)) + (w.height(x, y) - w.height(x, yu));
                float s = std::fmax(0.45f, std::fmin(1.3f, 0.9f + dz * 25.f));
                r *= s; g *= s; b *= s;
                (void)e;
            }
            if (!w.playable[i]) { r *= 0.5f; g *= 0.5f; b *= 0.5f; }
            rgb[i * 3] = u8(r); rgb[i * 3 + 1] = u8(g); rgb[i * 3 + 2] = u8(b);
        }
    return rgb;
}

std::vector<unsigned char> render_gray(const World& w, const GridF& g, float lo, float hi) {
    std::vector<unsigned char> rgb(g.size() * 3);
    for (size_t i = 0; i < g.size(); ++i) {
        float v = w.ocean[i] ? 0.15f : (g[i] - lo) / (hi - lo);
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = u8(v);
    }
    return rgb;
}

}  // namespace sots
