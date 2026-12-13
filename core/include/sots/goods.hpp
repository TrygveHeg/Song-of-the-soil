// Song Of The Soil - varer (M5): tømmer, ved og korn; M8: stein; M9: høy og ost; M10: gras; M14: fisk; M26: mel; M27: bord; M28: myrmalm og jern. Fast liste; data i game/data/goods.json.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sots {

enum class Good : uint8_t { Timber = 0, Firewood = 1, Grain = 2, Stone = 3, Hay = 4, Cheese = 5, Grass = 6, Fish = 7, Flour = 8, Planks = 9,
                          Ore = 10, Iron = 11 };
inline constexpr int kGoodCount = 12;
using Goods = std::array<int, kGoodCount>;   // antall per vare, indeksert med Good

inline constexpr int gi(Good g) { return static_cast<int>(g); }

// weight: vektenheter per stk. i lager; carry: stk. per bæretur
struct GoodType {
    std::string id, name;
    int weight = 1, carry = 1;
};

const std::vector<GoodType>& default_goods();  // tommer, ved, korn, stein, hoy, ost, gras, fisk, mel, bord, myrmalm, jern (i Good-rekkefølge)

}  // namespace sots
