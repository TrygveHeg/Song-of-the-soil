// Song Of The Soil - hydrologi og bildefiltre.
#pragma once
#include <vector>

#include "sots/grid.hpp"

namespace sots {

// Hav = sammenhengende områder under 0 som når kartkanten.
GridB ocean_mask(const GridF& h);

// Fyller forsenkninger (Barnes et al. priority-flood + epsilon) slik at alt drenerer til havet.
GridF priority_flood(const GridF& h, const GridB& ocean, float eps = 1e-6f);

// Som over, men bare rutene i seeds er utløp (kartkanten er ikke automatisk utløp).
GridF priority_flood_from(const GridF& h, const GridB& seeds, float eps = 1e-6f);

// Bratteste nedoverretning. rec[i] = indeks til mottakerrute, -1 = utløp.
struct FlowDir {
    std::vector<int32_t> rec;
    GridF slope;  // fall per rute mot mottakeren
};
FlowDir d8(const GridF& filled, const GridB& ocean);

// Strømningsakkumulasjon: hver rute sender sin vekt + alt den har mottatt videre nedstrøms.
GridF accumulate(const GridF& filled, const std::vector<int32_t>& rec, const GridF& weight);

// Utløpsrute for hver rute (følger rec til slutten).
std::vector<int32_t> outlets(const std::vector<int32_t>& rec);

// Fjern sammenhengende områder (4-naboskap) mindre enn min_size ruter.
void remove_small_regions(GridB& m, int min_size);

// Filtre (speilende kant som scipy sin "reflect")
GridF gaussian_blur(const GridF& g, float sigma);
GridF box_blur(const GridF& g, int size);       // som scipy uniform_filter
GridF grey_dilate3(const GridF& g);             // maks i 3x3

// Euklidsk avstand fra hver sann rute til nærmeste usanne (som scipy distance_transform_edt).
GridF distance_transform(const GridB& mask);

}  // namespace sots
