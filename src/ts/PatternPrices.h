#pragma once
#include <cstdint>

namespace nTSWorld {
struct WorldName;
}

// What the floor patterns cost (RVAs 1.18.0.187).
namespace patternprices {

// 0x7986fb (__cdecl): the price of a tile of the pattern, or with `resale` what the shop gives for one that lay there; 0
// for a pattern the catalogue has no price for.
int32_t __cdecl FloorPrice(const nTSWorld::WorldName *pattern, bool resale);
// 0x7986c0 (__cdecl): the same on the underside of a floor: a third of it, but at least 1 to buy.
int32_t __cdecl CeilingPrice(const nTSWorld::WorldName *pattern, bool resale);

} // namespace patternprices
