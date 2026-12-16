#include "sots/objects.hpp"

#include "sots/rng.hpp"
#include "sots/valley.hpp"

namespace sots {

const std::vector<std::string>& object_names() {
    static const std::vector<std::string> n = {"none", "broadleaf tree", "conifer", "birch", "boulder"};
    return n;
}

void generate_objects(Valley& v) {
    v.objects = Grid<uint8_t>(v.w, v.h, 0);
    Pcg32 rng(v.seed ^ 0x0B1EC75EEDULL);
    for (int y = 0; y < v.h; ++y)
        for (int x = 0; x < v.w; ++x) {
            size_t i = static_cast<size_t>(y) * v.w + x;
            uint8_t g = v.ground[i];
            if (g == kGOcean || g == kGLake || g == kGRiver || g == kGBeach || g == kGIce) continue;
            float dens = v.tree_density[i];
            if (dens > 0) {
                uint8_t veg = v.vegetation[i];
                ObjectKind k = veg == kVDeciduous ? kODeciduous : veg == kVConifer ? kOConifer
                             : veg == kVBirch ? kOBirch : kONone;
                if (k != kONone && rng.uniform() < 0.5 * dens) {
                    int size = rng.integers(0, k == kOBirch ? 11 : 16);
                    v.objects[i] = make_object(k, size);
                    continue;
                }
            }
            double p = 0;
            if (g == kGRock || g == kGThinSoil) p = 0.03 * v.stone[i];
            else if (g == kGMoraine) p = 0.01;
            if (p > 0 && rng.uniform() < p) v.objects[i] = make_object(kOBoulder, rng.integers(0, 16));
        }
}

}  // namespace sots
