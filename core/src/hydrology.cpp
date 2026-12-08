#include "sots/hydrology.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
#include <queue>

namespace sots {

float percentile(const GridF& g, float p, const GridB* mask) {
    std::vector<float> v;
    v.reserve(g.size());
    for (size_t i = 0; i < g.size(); ++i)
        if (!mask || (*mask)[i]) v.push_back(g[i]);
    if (v.empty()) return 0.f;
    // Lineær interpolasjon som numpy.percentile
    double pos = (p / 100.0) * (v.size() - 1);
    size_t lo = static_cast<size_t>(std::floor(pos));
    size_t hi = std::min(lo + 1, v.size() - 1);
    std::nth_element(v.begin(), v.begin() + lo, v.end());
    float a = v[lo];
    float b = a;
    if (hi != lo) b = *std::min_element(v.begin() + lo + 1, v.end());
    return static_cast<float>(a + (b - a) * (pos - lo));
}

GridB ocean_mask(const GridF& h) {
    GridB ocean(h.w, h.h, 0);
    std::deque<int> q;
    auto seed = [&](int x, int y) {
        if (h(x, y) < 0 && !ocean(x, y)) {
            ocean(x, y) = 1;
            q.push_back(y * h.w + x);
        }
    };
    for (int x = 0; x < h.w; ++x) { seed(x, 0); seed(x, h.h - 1); }
    for (int y = 0; y < h.h; ++y) { seed(0, y); seed(h.w - 1, y); }
    // 8-naboskap som scipy.ndimage.label med standardstruktur? scipy bruker 4-naboskap som standard.
    static const int dx4[4] = {1, -1, 0, 0}, dy4[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        int i = q.front();
        q.pop_front();
        int x = i % h.w, y = i / h.w;
        for (int k = 0; k < 4; ++k) {
            int nx = x + dx4[k], ny = y + dy4[k];
            if (h.inside(nx, ny) && !ocean(nx, ny) && h(nx, ny) < 0) {
                ocean(nx, ny) = 1;
                q.push_back(ny * h.w + nx);
            }
        }
    }
    return ocean;
}

GridF priority_flood(const GridF& h, const GridB& ocean, float eps) {
    GridB seeds = ocean;
    for (int x = 0; x < h.w; ++x) seeds(x, 0) = seeds(x, h.h - 1) = 1;
    for (int y = 0; y < h.h; ++y) seeds(0, y) = seeds(h.w - 1, y) = 1;
    return priority_flood_from(h, seeds, eps);
}

GridF priority_flood_from(const GridF& h, const GridB& seeds, float eps) {
    GridF F = h;
    GridB done(h.w, h.h, 0);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
    for (int y = 0; y < h.h; ++y)
        for (int x = 0; x < h.w; ++x)
            if (seeds(x, y)) {
                done(x, y) = 1;
                pq.emplace(F(x, y), y * h.w + x);
            }
    while (!pq.empty()) {
        auto [z, i] = pq.top();
        pq.pop();
        int x = i % h.w, y = i / h.w;
        for (const auto& nb : kNeighbours) {
            int nx = x + nb.dx, ny = y + nb.dy;
            if (!h.inside(nx, ny) || done(nx, ny)) continue;
            done(nx, ny) = 1;
            if (F(nx, ny) <= z) F(nx, ny) = z + eps;
            pq.emplace(F(nx, ny), ny * h.w + nx);
        }
    }
    return F;
}

FlowDir d8(const GridF& F, const GridB& ocean) {
    FlowDir r;
    r.rec.assign(F.size(), -1);
    r.slope = GridF(F.w, F.h, 0.f);
    for (int y = 0; y < F.h; ++y)
        for (int x = 0; x < F.w; ++x) {
            size_t i = static_cast<size_t>(y) * F.w + x;
            float best = 0;
            int bi = -1;
            for (const auto& nb : kNeighbours) {
                int nx = x + nb.dx, ny = y + nb.dy;
                if (!F.inside(nx, ny)) continue;
                float drop = (F(x, y) - F(nx, ny)) / nb.dist;
                if (drop > best) { best = drop; bi = ny * F.w + nx; }
            }
            r.slope[i] = best;
            r.rec[i] = ocean[i] ? -1 : bi;
        }
    return r;
}

GridF accumulate(const GridF& F, const std::vector<int32_t>& rec, const GridF& weight) {
    std::vector<int32_t> order(F.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return F[a] > F[b]; });
    GridF A = weight;
    for (int32_t i : order) {
        int32_t r = rec[i];
        if (r >= 0) A[r] += A[i];
    }
    return A;
}

std::vector<int32_t> outlets(const std::vector<int32_t>& rec) {
    std::vector<int32_t> out(rec.size());
    for (size_t i = 0; i < rec.size(); ++i) out[i] = rec[i] >= 0 ? rec[i] : static_cast<int32_t>(i);
    for (int k = 0; k < 24; ++k)  // pekerhopping: 2^24 steg er mer enn nok
        for (size_t i = 0; i < out.size(); ++i) out[i] = out[out[i]];
    return out;
}

void remove_small_regions(GridB& m, int min_size) {
    GridI lab(m.w, m.h, 0);
    std::vector<int> sizes(1, 0);
    std::deque<int> q;
    for (int start = 0; start < static_cast<int>(m.size()); ++start) {
        if (!m[start] || lab[start]) continue;
        int id = static_cast<int>(sizes.size()), count = 0;
        lab[start] = id;
        q.push_back(start);
        while (!q.empty()) {
            int j = q.front();
            q.pop_front();
            ++count;
            int cx = j % m.w, cy = j / m.w;
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (m.inside(nx, ny) && m(nx, ny) && !lab(nx, ny)) {
                    lab(nx, ny) = id;
                    q.push_back(ny * m.w + nx);
                }
            }
        }
        sizes.push_back(count);
    }
    for (size_t i = 0; i < m.size(); ++i)
        if (m[i] && sizes[lab[i]] < min_size) m[i] = 0;
}

static inline int reflect(int i, int n) {
    // scipy 'reflect': (d c b a | a b c d | d c b a)
    while (i < 0 || i >= n) {
        if (i < 0) i = -i - 1;
        if (i >= n) i = 2 * n - i - 1;
    }
    return i;
}

GridF gaussian_blur(const GridF& g, float sigma) {
    int rad = static_cast<int>(4.0f * sigma + 0.5f);
    std::vector<float> k(2 * rad + 1);
    float sum = 0;
    for (int i = -rad; i <= rad; ++i) sum += k[i + rad] = std::exp(-0.5f * i * i / (sigma * sigma));
    for (float& v : k) v /= sum;
    GridF tmp(g.w, g.h), out(g.w, g.h);
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            float s = 0;
            for (int i = -rad; i <= rad; ++i) s += k[i + rad] * g(reflect(x + i, g.w), y);
            tmp(x, y) = s;
        }
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            float s = 0;
            for (int i = -rad; i <= rad; ++i) s += k[i + rad] * tmp(x, reflect(y + i, g.h));
            out(x, y) = s;
        }
    return out;
}

GridF box_blur(const GridF& g, int size) {
    int lo = -(size / 2), hi = lo + size - 1;
    GridF tmp(g.w, g.h), out(g.w, g.h);
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            float s = 0;
            for (int i = lo; i <= hi; ++i) s += g(reflect(x + i, g.w), y);
            tmp(x, y) = s / size;
        }
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            float s = 0;
            for (int i = lo; i <= hi; ++i) s += tmp(x, reflect(y + i, g.h));
            out(x, y) = s / size;
        }
    return out;
}

GridF grey_dilate3(const GridF& g) {
    GridF out(g.w, g.h);
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            float m = -std::numeric_limits<float>::infinity();
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) m = std::max(m, g(reflect(x + dx, g.w), reflect(y + dy, g.h)));
            out(x, y) = m;
        }
    return out;
}

// Felzenszwalb & Huttenlocher: eksakt kvadrert avstand i 1D, brukt to ganger.
static void edt1d(const std::vector<float>& f, std::vector<float>& d, int n) {
    std::vector<int> v(n);
    std::vector<float> z(n + 1);
    int k = 0;
    v[0] = 0;
    z[0] = -std::numeric_limits<float>::infinity();
    z[1] = std::numeric_limits<float>::infinity();
    for (int q = 1; q < n; ++q) {
        float s;
        for (;;) {
            s = ((f[q] + q * q) - (f[v[k]] + v[k] * v[k])) / (2.0f * q - 2.0f * v[k]);
            if (s <= z[k] && k > 0) { --k; continue; }
            break;
        }
        ++k;
        v[k] = q;
        z[k] = s;
        z[k + 1] = std::numeric_limits<float>::infinity();
    }
    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[k + 1] < q) ++k;
        float dq = static_cast<float>(q - v[k]);
        d[q] = dq * dq + f[v[k]];
    }
}

GridF distance_transform(const GridB& mask) {
    const float INF = 1e20f;
    GridF D(mask.w, mask.h);
    std::vector<float> f(std::max(mask.w, mask.h)), d(std::max(mask.w, mask.h));
    for (int x = 0; x < mask.w; ++x) {
        for (int y = 0; y < mask.h; ++y) f[y] = mask(x, y) ? INF : 0.f;
        edt1d(f, d, mask.h);
        for (int y = 0; y < mask.h; ++y) D(x, y) = d[y];
    }
    for (int y = 0; y < mask.h; ++y) {
        for (int x = 0; x < mask.w; ++x) f[x] = D(x, y);
        edt1d(f, d, mask.w);
        for (int x = 0; x < mask.w; ++x) D(x, y) = std::sqrt(d[x]);
    }
    return D;
}

}  // namespace sots
