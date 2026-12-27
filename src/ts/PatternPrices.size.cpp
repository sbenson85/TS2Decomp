// The floor patterns' prices (src/ts/PatternPrices.h). Built for size, as the original is.
#include "ts/PatternPrices.h"

#include "game/vtable.h" // As
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCatalog.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cmath>

namespace patternprices {

namespace {

constexpr uint32_t kFloorPattern = 1; // FindPattern's type

} // namespace

// 0x7986fb
int32_t __cdecl FloorPrice(const nTSWorld::WorldName *pattern, bool resale)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    auto *const product = static_cast<cIPatternProduct *>(catalog->FindPattern(kFloorPattern, pattern->text, true));
    if (!product) return 0;
    auto *const priced = As<cITSProduct>(static_cast<cIProductMaterial *>(product));
    auto price = static_cast<float>(static_cast<int32_t>(priced->GetPrice()));
    if (resale) price *= catalog->GetValueScale();
    return static_cast<int32_t>(std::floor(price));
}

// 0x7986c0
int32_t __cdecl CeilingPrice(const nTSWorld::WorldName *pattern, bool resale)
{
    const float third = static_cast<float>(FloorPrice(pattern, resale)) * 0.33333334f;
    return static_cast<int32_t>(std::max(third, resale ? 0.0f : 1.0f));
}

} // namespace patternprices
