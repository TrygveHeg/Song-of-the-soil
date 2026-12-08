#include "sots/noise.hpp"

#include <cmath>
#include <vector>

namespace sots {

Noise::Noise(Pcg32& rng) {
    std::vector<int> p(256);
    for (int i = 0; i < 256; ++i) p[i] = i;
    rng.shuffle(p);
    for (int i = 0; i < 512; ++i) P_[i] = p[i & 255];
    for (int i = 0; i < 256; ++i) {
        double a = rng.uniform(0.0, 6.283185307179586);
        G_[i][0] = std::cos(a);
        G_[i][1] = std::sin(a);
    }
}

double Noise::noise(double x, double y) const {
    double x0 = std::floor(x), y0 = std::floor(y);
    double xf = x - x0, yf = y - y0;
    int xi = static_cast<int>(static_cast<long long>(x0) & 255);
    int yi = static_cast<int>(static_cast<long long>(y0) & 255);
    auto grad = [&](int ix, int iy, double dx, double dy) {
        int hsh = P_[P_[ix] + iy] & 255;
        return G_[hsh][0] * dx + G_[hsh][1] * dy;
    };
    double u = xf * xf * xf * (xf * (xf * 6 - 15) + 10);
    double v = yf * yf * yf * (yf * (yf * 6 - 15) + 10);
    double n00 = grad(xi, yi, xf, yf);
    double n10 = grad(xi + 1, yi, xf - 1, yf);
    double n01 = grad(xi, yi + 1, xf, yf - 1);
    double n11 = grad(xi + 1, yi + 1, xf - 1, yf - 1);
    double a = n00 + u * (n10 - n00);
    double b = n01 + u * (n11 - n01);
    return (a + v * (b - a)) * 1.4;
}

double Noise::fbm(double x, double y, int octaves, double lac, double gain) const {
    double s = 0, amp = 1, f = 1, norm = 0;
    for (int o = 0; o < octaves; ++o) {
        s += amp * noise(x * f + o * 17.31, y * f + o * 9.73);
        norm += amp;
        amp *= gain;
        f *= lac;
    }
    return s / norm;
}

double Noise::ridged(double x, double y, int octaves, double lac, double gain) const {
    double s = 0, amp = 1, f = 1, norm = 0;
    for (int o = 0; o < octaves; ++o) {
        double n = 1.0 - std::fabs(noise(x * f + o * 31.7, y * f + o * 4.1));
        s += amp * n * n;
        norm += amp;
        amp *= gain;
        f *= lac;
    }
    return s / norm;
}

}  // namespace sots
