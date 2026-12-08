// Song Of The Soil - enkelt 2D-rutenett. x = vest->øst, y = nord->sør.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace sots {

template <class T>
struct Grid {
    int w = 0, h = 0;
    std::vector<T> d;

    Grid() = default;
    Grid(int w_, int h_, T v = T{}) : w(w_), h(h_), d(static_cast<size_t>(w_) * h_, v) {}

    size_t size() const { return d.size(); }
    T& operator()(int x, int y) { return d[static_cast<size_t>(y) * w + x]; }
    const T& operator()(int x, int y) const { return d[static_cast<size_t>(y) * w + x]; }
    T& operator[](size_t i) { return d[i]; }
    const T& operator[](size_t i) const { return d[i]; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    void fill(T v) { std::fill(d.begin(), d.end(), v); }
};

using GridF = Grid<float>;
using GridB = Grid<uint8_t>;  // boolske masker (0/1)
using GridI = Grid<int32_t>;

// 8 naboer: dx, dy, avstand
struct Nb { int dx, dy; float dist; };
inline constexpr Nb kNeighbours[8] = {
    {-1, -1, 1.41421356f}, {0, -1, 1.f}, {1, -1, 1.41421356f}, {-1, 0, 1.f},
    {1, 0, 1.f}, {-1, 1, 1.41421356f}, {0, 1, 1.f}, {1, 1, 1.41421356f}};

inline float smoothstep(float a, float b, float x) {
    float t = (x - a) / (b - a);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3 - 2 * t);
}

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Persentil (0..100) av verdiene der maske er sann (eller alle om maske er tom)
float percentile(const GridF& g, float p, const GridB* mask = nullptr);

}  // namespace sots
