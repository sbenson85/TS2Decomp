#pragma once
// The two skin filters behind the composite materials of a Create-a-Sim part (cTSCASBodyPartSystem::CollectMaterialLayers;
// both in an unnamed namespace of the original's source file, which only that function uses).
#include "cas/cTSSkinFilters.h"

#include <cstddef>
#include <cstdint>

namespace nTSCASCore {

// The skins that bring materials of their own. Vtables 0xeba33c and, for the filter face, 0xeba360.
class cSkinWithMaterialFilter : public cTSSkinFilter {
public:
    explicit cSkinWithMaterialFilter(uint32_t parts) : cTSSkinFilter(parts) {}

    bool Accept(cISkinPartFull *skin) override; // +0x54 slot 3, 0xce9360
};
static_assert(sizeof(cSkinWithMaterialFilter) == 0x7c, "cSkinWithMaterialFilter size");

// The texture overlays for a Sim's tones or a pet's coats that go on one group of subsets. Vtables 0xeba378 (slot 3, the deleting
// destructor, is the 0xb64eb0 that cTSOutfitMatchSkinFilter has too) and 0xeba39c.
class cTextureOverlayFilter : public cTSSkinBaseFilter {
public:
    bool Accept(cITSSkinEntryBase *entry) override; // +0x54 slot 3, 0xce9390

    cGZPersistResourceKey mSkinTone{}; // +0x58  zero: any
    cGZPersistResourceKey mHairTone{}; // +0x68  zero: any
    uint32_t mCoats = 0;               // +0x78  0: any
    uint32_t mGroup = 5;               // +0x7c  a SubsetGroup (cas/SkinTextureLayers.h); others accept nothing
};
static_assert(sizeof(cTextureOverlayFilter) == 0x80 && offsetof(cTextureOverlayFilter, mSkinTone) == 0x58 &&
                  offsetof(cTextureOverlayFilter, mGroup) == 0x7c,
              "cTextureOverlayFilter layout");

} // namespace nTSCASCore
