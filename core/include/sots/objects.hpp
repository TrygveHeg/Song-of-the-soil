// Song Of The Soil - objekter i dalkartet (M3): trær og steinblokker, én per rute.
// Koding i én byte: type i de høye 4 bitene, størrelse/alder 0–15 i de lave.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sots {

struct Valley;

enum ObjectKind : uint8_t { kONone = 0, kODeciduous = 1, kOConifer = 2, kOBirch = 3, kOBoulder = 4, kObjectKindCount };

inline uint8_t make_object(ObjectKind k, int size) { return static_cast<uint8_t>((k << 4) | (size & 15)); }
inline ObjectKind object_kind(uint8_t o) { return static_cast<ObjectKind>(o >> 4); }
inline int object_size(uint8_t o) { return o & 15; }
inline bool is_tree(uint8_t o) {
    ObjectKind k = object_kind(o);
    return k == kODeciduous || k == kOConifer || k == kOBirch;
}

const std::vector<std::string>& object_names();

// Fyller v.objects fra vegetasjon, skogtetthet og stein. Bruker egen RNG avledet av v.seed,
// slik at dalens øvrige lag ikke påvirkes.
void generate_objects(Valley& v);

}  // namespace sots
