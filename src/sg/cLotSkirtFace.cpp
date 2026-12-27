// nTSSG::cLotSkirt's small members (lane 261112s, row LT1a4; see sg/cLotSkirt.h): the cILotSkirt face's accessors
// (slots 3, 7-10, 12-15), the message target's DoMessage 0x2fad20 and the lot origin 0x2f7680.
#include "sg/cLotSkirt.h"

#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cILotSkirt.h"
#include "ifaces/cITSGameStateController.h"
#include "rz/StaticGetters2.h" // GetGameStateController
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"

#include <cfloat>
#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

constexpr float kTileSize = 10.0f; // 0xda8658

constexpr uint32_t kSettingChanged = 0xcf74f75d; // the message type BuildSea asks the settings for

int32_t Plus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); }
int32_t Minus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); }
int32_t Negated(int32_t a) { return static_cast<int32_t>(0u - static_cast<uint32_t>(a)); }

} // namespace

// 0x2fb500.
bool cLotSkirtFace::MarkReady()
{
    Skirt()->mReady = 1;
    return true;
}

// 0x2fbf60.
void cLotSkirtFace::SetShown(uint8_t shown)
{
    cLotSkirt *const skirt = Skirt();
    if (skirt->mShown == shown) return;
    skirt->mShown = shown;
    using Slot = void(__thiscall *)(void *);
    if (shown) {
        As<ifaces::cILotSkirt>(this)->Load(); // receiver: nTSSG::cILotSkirt
        As<ifaces::cILotSkirt>(this)->Build(); // receiver: nTSSG::cILotSkirt
    } else {
        As<ifaces::cILotSkirt>(this)->TearDown(); // receiver: nTSSG::cILotSkirt
    }
}

// 0x2fb2d0.
void cLotSkirtFace::GetWorldOrigin(int32_t *x, int32_t *z)
{
    cLotSkirt *const skirt = Skirt();
    *x = static_cast<int32_t>(static_cast<float>(skirt->mMinX) * kTileSize);
    *z = static_cast<int32_t>(static_cast<float>(skirt->mMinZ) * kTileSize);
}

// 0x2faf40.
void cLotSkirtFace::GetHeights(float **heights, int32_t *width, int32_t *depth)
{
    cLotSkirt *const skirt = Skirt();
    *heights = skirt->mHeightsBegin;
    *width = Plus(Minus(skirt->mMaxX, skirt->mMinX), 1);
    *depth = Plus(Minus(skirt->mMaxZ, skirt->mMinZ), 1);
}

// 0x2fbaf0.
bool cLotSkirtFace::LeavesLot(const float rect[4])
{
    cLotSkirt *const skirt = Skirt();
    return 0.0f > rect[0] || rect[1] > static_cast<float>(skirt->mLotWidth) ||
           rect[3] > static_cast<float>(skirt->mLotDepth) || 0.0f > rect[2];
}

// 0x2faf80.
void cLotSkirtFace::GetHeightRange(float *lowest, float *highest)
{
    cLotSkirt *const skirt = Skirt();
    *lowest = FLT_MAX;
    *highest = -FLT_MAX;
    // The count is re-read at each step (the outs may be anywhere); the walk goes on from the first begin.
    const auto count = [skirt] {
        return static_cast<uint32_t>(skirt->mHeightsEnd - skirt->mHeightsBegin);
    };
    const float *height = skirt->mHeightsBegin;
    for (uint32_t i = 0; i < count(); ++i, ++height) {
        const float v = *height;
        if (*lowest > v) *lowest = v;
        if (v > *highest) *highest = v;
    }
}

// 0x2faf20.
uint8_t cLotSkirtFace::GetSkirtRect(int32_t out[4])
{
    cLotSkirt *const skirt = Skirt();
    if (skirt->mReady) { // read whole before the store (the out may overlap it)
        int32_t rect[4];
        std::memcpy(rect, skirt->mSkirtRect, sizeof rect);
        std::memcpy(out, rect, sizeof rect);
    }
    return skirt->mReady;
}

// 0x2fc310.
void cLotSkirtFace::LotToWorldTile(int32_t x, int32_t z, int32_t *worldX, int32_t *worldZ)
{
    cLotSkirt *const skirt = Skirt();
    if (!skirt->mLotTerrain) return;
    const int32_t dx = Minus(x, skirt->mOffsetX), dz = Minus(z, skirt->mOffsetZ);
    switch (skirt->mOrientation) {
    case 0:
        *worldX = dx;
        *worldZ = dz;
        break;
    case 1:
        *worldX = Negated(dz);
        *worldZ = dx;
        break;
    case 2:
        *worldX = Negated(dx);
        *worldZ = Negated(dz);
        break;
    case 3:
        *worldX = dz;
        *worldZ = Negated(dx);
        break;
    default: break;
    }
}

// 0x2fc3a0.
void cLotSkirtFace::WorldToLot(float point[3])
{
    cLotSkirt *const skirt = Skirt();
    if (!skirt->mLotTerrain) return;
    const float a = point[0] - static_cast<float>(skirt->mOffsetX) * kTileSize;
    const float b = point[1] - static_cast<float>(skirt->mOffsetZ) * kTileSize;
    float x = a, z = b;
    switch (skirt->mOrientation) {
    case 1: x = -b, z = a; break;
    case 2: x = -a, z = -b; break;
    case 3: x = b, z = -a; break;
    default: break;
    }
    point[0] = x;
    point[1] = z;
    const float level = static_cast<cITSLotInfo *>(skirt->mLotTerrain)->GetElevation();
    point[2] = point[2] - level;
}

// 0x2fad20.
bool cLotSkirtTarget::DoMessage(void *message)
{
    if (!message) return false;
    void *standardRaw = nullptr;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, &standardRaw)) {
        if (static_cast<cIGZMessage2Standard *>(standardRaw)->GetType() == kSettingChanged && standardRaw &&
            static_cast<cIGZMessage2Standard *>(standardRaw)->HasData2())
            reinterpret_cast<cLotSkirt *>(reinterpret_cast<uint8_t *>(this) - 0xc)->ConfigureOceanReflection();
        handled = true;
    }
    if (standardRaw) static_cast<cIGZMessage2Standard *>(standardRaw)->Release();
    return handled;
}

// 0x2f7680.
void cLotSkirt::UpdateLotOrigin()
{
    auto *const lot = static_cast<cITSLotInfo *>(
        As<ifaces::cITSGameStateController>(GetGameStateController())->GetNeighborhoodSubInfo());
    if (!lot) return;
    mOrientation = lot->GetRelativeRotation();
    auto *const sizes = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    int32_t a, b;
    sizes->GetSize(&a, &b);
    int32_t x, z;
    lot->GetOrigin(&x, &z);
    int32_t moveX, moveZ;
    switch (mOrientation) {
    case 0: moveX = 0, moveZ = 0; break;
    case 1: moveX = 0, moveZ = a; break;
    case 2: moveX = a, moveZ = b; break;
    case 3: moveX = b, moveZ = 0; break;
    // ORIGINAL-BUG: any other orientation moves both by the lot's z (0x2f770a), where LotGridOrigin takes the size.
    default: moveX = z, moveZ = z; break;
    }
    mOffsetX = Plus(x, moveX);
    mOffsetZ = Plus(z, moveZ);
}

} // namespace nTSSG
