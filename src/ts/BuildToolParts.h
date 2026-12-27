#pragma once
// What the small build tools share: a tool's price in the catalogue, its sounds, and the walk over the corners of an
// area of tiles. The original has these inline in each tool.
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "rz/Singleton_20ddfb.h"        // TSGlobals
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCatalog.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace buildtools {

constexpr uint32_t kLevelToolProduct = 0xaae62c5b; // the price of moving a corner by one level

// The price of the catalogue's build tool; `price` stays as it is when the catalogue does not have it.
inline void TakePrice(cITSCatalog *catalog, uint32_t toolClass, int32_t *price)
{
    if (auto *const product = static_cast<cITSProduct32BitGUID *>(catalog->FindUserTool(toolClass)))
        *price = static_cast<int32_t>(product->GetPrice());
}

inline void TakeLevellingPrice(int32_t *price)
{
    if (cITSCatalog *const catalog = TSGlobals()->GetCatalog()) TakePrice(catalog, kLevelToolProduct, price);
}

inline void PlaySoundKey(uint32_t key)
{
    constexpr uint32_t kPlaySoundEvent = 1;
    if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, key, 0, 0, 0);
}

// What it costs to move a corner by the height: whole levels, rounded.
inline int32_t CostOfHeight(float height, float levelHeight, int32_t pricePerLevel)
{
    return static_cast<int32_t>(std::lrintf(std::fabs(height) / levelHeight)) * pricePerLevel;
}

// Every corner of the tiles between two opposite ones, by x, then by y; none when the two are on different levels.
template <class Visitor>
void ForEachCorner(const nTSWorld::WorldCell &from, const nTSWorld::WorldCell &to, Visitor visit)
{
    if (from.level != to.level) return;
    const int32_t lastX = (std::max)(from.x, to.x) + 1;
    const int32_t lastY = (std::max)(from.y, to.y) + 1;
    for (int32_t x = (std::min)(from.x, to.x); x <= lastX; ++x)
        for (int32_t y = (std::min)(from.y, to.y); y <= lastY; ++y) visit(nTSWorld::WorldTile{x, y, to.level});
}

} // namespace buildtools
