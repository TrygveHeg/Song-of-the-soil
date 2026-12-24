// Song Of The Soil - varer (M5): tømmer, ved og korn; M8: stein; M9: høy og ost; M10: gras; M14: fisk; M26: mel; M27: bord; M28: myrmalm og jern; M29: kjøtt; M30: lin og klær; M31: ull; M35: skinn; M42: glass, ovn, slåmaskin. Fast liste; data i game/data/goods.json.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sots {

enum class Good : uint8_t { Timber = 0, Firewood = 1, Grain = 2, Stone = 3, Hay = 4, Cheese = 5, Grass = 6, Fish = 7, Flour = 8, Planks = 9,
                          Ore = 10, Iron = 11, Meat = 12,
                          Flax = 13, Clothes = 14, Wool = 15, Hide = 16,
                          Glass = 17, Stove = 18, Mower = 19 /* M42: kjøpes av kjøpmannen, lages ikke i bygda */,
                          Potato = 20 /* M45: poteter fra potetåkeren */,
                          Stockfish = 21 /* M48: tørrfisk fra hjellen */,
                          Charcoal = 22 /* M49: kull fra kolmila */, Tar = 23 /* M49: tjære */,
                          Dog = 24 /* M52: gjeterhund, kjøpes */,
                          Cart = 25, PackSaddle = 26 /* M61: vogn og kløvsal til hesten */,
                          HorseRake = 27, Plough = 28, Thresher = 29 /* M65: redskap fra kjøpmannen */,
                          HandTools = 30, Horseshoes = 31 /* M65: fra smia (32 varer er taket for bitsettene wants/makes) */ };
inline constexpr int kGoodCount = 32;
// M65: det kjøpmannen har, og som bygda ikke kan lage selv
inline constexpr Good kShopGoods[] = {Good::Glass, Good::Stove, Good::Mower, Good::HorseRake, Good::Plough, Good::Thresher, Good::Dog};
// All mat, i rekkefølgen folk velger ved lik avstand (M29: én liste i stedet for mange)
inline constexpr Good kFoodGoods[] = {Good::Grain, Good::Flour, Good::Cheese, Good::Fish, Good::Meat, Good::Potato,
                                       Good::Stockfish /* M48: sist, spises sist */};
using Goods = std::array<int, kGoodCount>;   // antall per vare, indeksert med Good

inline constexpr int gi(Good g) { return static_cast<int>(g); }

// M73: hva varen krever på en reise og for å kjøres i dalen
enum class Freight : uint8_t { Hand = 0 /* bæres */, Pack = 1 /* kløvhest eller vogn */, Cart = 2 /* vogn på vei, eller slede */,
                               Roll = 3 /* trekkes av en hest på vei */, Walk = 4 /* går selv */ };
// weight: vektenheter per stk. i lager; carry: stk. per bæretur
struct GoodType {
    std::string id, name;
    int weight = 1, carry = 1;
    float value = 1.f;   // M39: verdi i handel (korn = 1)
    int load = 0;        // M73: hvor mye varen fyller på en reise (0 = weight)
    Freight freight = Freight::Hand;
};

const std::vector<GoodType>& default_goods();  // tommer, ved, korn, stein, hoy, ost, gras, fisk, mel, bord, myrmalm, jern, kjott, lin, klaer (i Good-rekkefølge)

}  // namespace sots
