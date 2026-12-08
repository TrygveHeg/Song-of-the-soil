// Intern deling mellom world.cpp (trinn 1–5) og world_resources.cpp (trinn 6–10).
#pragma once
#include "sots/noise.hpp"
#include "sots/rng.hpp"
#include "sots/world.hpp"

namespace sots::detail {

// Trinn 6–10: jordsmonn, vegetasjon, geologi, fiske/vilt/vannkraft, regioner og startsteder.
// filled = priority-flood-fylt høyde fra trinn 4. chain = øygruppefeltet (nullptr uten øygruppe).
void finish_world(World& w, Pcg32& rng, const Noise& nz, const GridF& filled, const GridF* chain, float lof_y);

// Morfologi med kors-struktur (som scipy sin standard). Kanten regnes som usann.
GridB dilate_cross(const GridB& m, int iterations);
GridB erode_cross(const GridB& m, int iterations);
GridB open_cross(const GridB& m);

}  // namespace sots::detail
