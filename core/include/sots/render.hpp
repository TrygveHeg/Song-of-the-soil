// Song Of The Soil - enkel visning av kartlag som RGB8 (rad for rad, 3 byte per rute).
#pragma once
#include <vector>

#include "sots/world.hpp"

namespace sots {

// Terreng: hav etter dybde, vegetasjonssoner etter sommertemperatur, elver, innsjøer,
// skyggelegging fra nordvest. Utenfor riksgrensen nedtonet.
std::vector<unsigned char> render_terrain(const World& w);

// Gråtoner for et vilkårlig lag, skalert fra lo til hi. Hav vises mørkt.
std::vector<unsigned char> render_gray(const World& w, const GridF& g, float lo, float hi);

}  // namespace sots
