// Song Of The Soil - deterministisk tilfeldighetsgenerator (PCG32).
// Samme seed gir samme tallrekke på alle plattformer og kompilatorer.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace sots {

class Pcg32 {
public:
    explicit Pcg32(uint64_t seed, uint64_t seq = 0xda3e39cb94b95bdbULL) {
        state_ = 0;
        inc_ = (seq << 1u) | 1u;
        next_u32();
        state_ += seed;
        next_u32();
    }

    uint32_t next_u32() {
        uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
        uint32_t rot = static_cast<uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((-rot) & 31));
    }

    // [0, 1) med 53 bit oppløsning
    double uniform() {
        uint64_t a = next_u32() >> 5, b = next_u32() >> 6;
        return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
    }
    double uniform(double lo, double hi) { return lo + (hi - lo) * uniform(); }

    // Heltall i [lo, hi)
    int integers(int lo, int hi) {
        uint32_t range = static_cast<uint32_t>(hi - lo);
        if (range == 0) return lo;
        uint32_t threshold = (-range) % range;  // forkaster skjevhet
        for (;;) {
            uint32_t r = next_u32();
            if (r >= threshold) return lo + static_cast<int>(r % range);
        }
    }

    double normal(double mu = 0.0, double sigma = 1.0) {
        double u1 = uniform(), u2 = uniform();
        if (u1 < 1e-300) u1 = 1e-300;
        return mu + sigma * std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2);
    }

    // Velg indeks etter vekter (vektene trenger ikke summere til 1)
    int weighted_index(const std::vector<double>& w) {
        double sum = 0;
        for (double v : w) sum += v;
        double r = uniform() * sum;
        for (size_t i = 0; i < w.size(); ++i) {
            r -= w[i];
            if (r < 0) return static_cast<int>(i);
        }
        return static_cast<int>(w.size()) - 1;
    }

    template <class T>
    void shuffle(std::vector<T>& v) {
        for (size_t i = v.size(); i > 1; --i) {
            size_t j = static_cast<size_t>(integers(0, static_cast<int>(i)));
            std::swap(v[i - 1], v[j]);
        }
    }

    // M7: lagring av tilstanden
    uint64_t raw_state() const { return state_; }
    uint64_t raw_inc() const { return inc_; }
    void set_raw(uint64_t state, uint64_t inc) { state_ = state; inc_ = inc; }

private:
    uint64_t state_, inc_;
};

}  // namespace sots
