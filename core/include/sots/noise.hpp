// Song Of The Soil - Perlin-støy med egen, seedbar permutasjonstabell.
#pragma once
#include "sots/rng.hpp"

namespace sots {

class Noise {
public:
    explicit Noise(Pcg32& rng);
    double noise(double x, double y) const;  // ca. [-1, 1]
    double fbm(double x, double y, int octaves = 5, double lac = 2.0, double gain = 0.5) const;
    double ridged(double x, double y, int octaves = 5, double lac = 2.0, double gain = 0.5) const;

private:
    int P_[512];
    double G_[256][2];
};

}  // namespace sots
