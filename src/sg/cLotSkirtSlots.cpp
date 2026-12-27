// nTSSG::cLotSkirt's remaining cILotSkirt slots (lane 261112t, row LT1a4; see sg/cLotSkirt.h): the shut-down (slot 4),
// the tear-down (slot 6), the height range under a rectangle (slot 11) and the lot's load (slot 16). Each gets the face
// (+8) as `this`.
#include "sg/cLotSkirt.h"

#include "compgeom/ConvexMath.h" // X87Pick
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cILotSkirt.h"
#include "ifaces/cITSGameStateController.h"
#include "misc/X87.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals, RZFramework, ScopedRef
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "sg/SgSystemService.h"  // GetCachedStateService
#include "sg/cOverlayNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShapeRefNode.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "world/cWorldDB.h"

#include <cfloat>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace nTSSG {

namespace {

namespace convex = nGZCompGeom::convex;

constexpr uint32_t kSettingsId = 0x0ac1887e;                  // the property manager service
constexpr uint32_t kSettingsIid = 0x4bb0d269;                 // its cIGZPropertySetString face
constexpr uint32_t kMessageTargetOffset = 0xc;                // the skirt's cIGZMessageTarget2 face
constexpr char kSizeIncreaseText[] = "lotSkirtSizeIncrease";  // verified 0xdae4b8

constexpr float kTenth = 0.1f;            // 0xda74f0
constexpr float kHalf = 0.5f;             // 0xd9c694
constexpr float kRoundBias = 12582912.0f; // 0xd9ff00: 1.5 * 2^23
constexpr uint32_t kRoundBiasBits = 0x4b400000u;

int32_t Plus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); }
int32_t Minus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); }
int32_t Times(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }

// The magic-number rounding of v (single steps): v plus or minus a half, plus 1.5 * 2^23, its low bits.
int32_t Biased(float v, bool up)
{
    const float biased = (up ? v + kHalf : v - kHalf) + kRoundBias;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    return static_cast<int32_t>(bits - kRoundBiasBits);
}

// Up: one less when that is exactly v; down: one more when that is exactly v (ordered compares).
int32_t RoundUp(float v)
{
    const int32_t i = Biased(v, true);
    return static_cast<float>(Minus(i, 1)) == v ? Minus(i, 1) : i;
}
int32_t RoundDown(float v)
{
    const int32_t i = Biased(v, false);
    return static_cast<float>(Plus(i, 1)) == v ? Plus(i, 1) : i;
}

// Null the member, then release what it held (slot 2).
template <class T> void ReleaseMember(T *&member)
{
    if (T *const old = member) {
        member = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
}
template <class T> void ReleaseMember(SkirtPtr<T> &member)
{
    if (T *const old = member.Get()) {
        member = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
}

// The counted assignment: nothing when equal; else the new one counted (slot 1), stored, the old one released.
template <class T> void AssignCounted(T *&member, std::type_identity_t<T> *value)
{
    T *const old = member;
    if (value == old) return;
    if (value) static_cast<cIGZUnknown *>(value)->AddRef();
    member = value;
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}

} // namespace

// 0x2fbf90.
bool cLotSkirtFace::Shutdown()
{
    cLotSkirt *const skirt = Skirt();
    if (!skirt->mReady) return true;
    ReleaseMember(skirt->mLotTerrain);
    ReleaseMember(skirt->mRenderGroup);
    ReleaseMember(skirt->mSeaViewer);
    ReleaseMember(skirt->mSeaShapes);
    ReleaseMember(skirt->mSeaBuilder);
    ReleaseMember(skirt->mTileSource);
    ReleaseMember(skirt->mSkirtTerrain);
    ReleaseMember(skirt->mOccupants);
    ReleaseMember(skirt->mTerrain);
    const uint8_t watching = skirt->mWatchingReflection;
    skirt->mReady = 0;
    skirt->mSeaReflecting = 0;
    if (watching) {
        ScopedRef notifier{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kSettingsId, cIGZPropertyManagerString::kIid,
                                                                   &notifier.mObject);
        // The message target face. (The original's cast keeps a null skirt null; a null skirt never gets here:
        // its +0x10 was read above.)
        cIGZMessageTarget2 *const target =
            reinterpret_cast<cIGZMessageTarget2 *>(reinterpret_cast<uint8_t *>(skirt) + kMessageTargetOffset);
        // ORIGINAL-BUG: the property manager is not checked (0x2fc0e3 / 0x2fc0e9): without one this faults.
        As<cIGZPropertyManagerString>(notifier.mObject)->RemoveAllNotifications(target);
        skirt->mWatchingReflection = 0;
        notifier.ReleaseObject();
    }
    return true;
}

// 0x2fc470.
void cLotSkirtFace::TearDown()
{
    cLotSkirt *const skirt = Skirt();
    if (auto *const overlay = static_cast<cIOverlayNode *>(skirt->mOverlay)) {
        auto *const groups = static_cast<cISceneManager *>(
            static_cast<cITSSGSystem *>(GetCachedStateService())->GetSceneManager());
        auto *const node = static_cast<nGZSceneGraph::cICompositionTreeNode *>(overlay->GetNode());
        groups->RemoveNodeFromFrame(node, 0);
        static_cast<cIOverlayNode *>(skirt->mOverlay)->Shutdown();
        ReleaseMember(skirt->mOverlay);
    }
    if (skirt->mRenderGroup) {
        auto *const groups = static_cast<cISceneManager *>(
            static_cast<cITSSGSystem *>(GetCachedStateService())->GetSceneManager());
        groups->RemoveNode(skirt->mRenderGroup);
        ReleaseMember(skirt->mRenderGroup);
        ReleaseMember(skirt->mSeaViewer);
        ReleaseMember(skirt->mSeaBuilder);
        ReleaseMember(skirt->mSeaShapes);
        skirt->mSeaReflecting = 0;
    }
}

// 0x2faff0.
uint32_t cLotSkirtFace::GetRectHeightRange(const float rect[4], float *lowest, float *highest)
{
    cLotSkirt *const skirt = Skirt();
    *lowest = FLT_MAX;
    *highest = -FLT_MAX;
    const int32_t c0 = RoundUp(rect[0] * kTenth);
    const int32_t minX = skirt->mMinX;
    const int32_t c1 = RoundDown(rect[1] * kTenth);
    const int32_t maxX = skirt->mMaxX;
    // ORIGINAL-BUG: the x bounds are clamped the wrong way (0x2fb06a cmovle, 0x2fb0bb cmovge): the walk covers the union
    // of the rectangle and the tile rectangle across x, reading outside a row's heights.
    const int32_t x0 = c0 <= minX ? c0 : minX;
    const int32_t x1 = c1 >= maxX ? c1 : maxX;
    const int32_t c2 = RoundDown(rect[2] * kTenth);
    const int32_t minZ = skirt->mMinZ;
    const int32_t z0 = c2 >= minZ ? c2 : minZ;
    const int32_t c3 = RoundUp(rect[3] * kTenth);
    const int32_t maxZ = skirt->mMaxZ;
    const int32_t z1 = c3 <= maxZ ? c3 : maxZ;
    const int32_t width = Plus(Minus(maxX, minX), 1);
    for (int32_t z = z0; z <= z1; ++z) {
        const int32_t row = Times(Minus(z, skirt->mMinZ), width);
        if (x0 > x1) continue;
        const uintptr_t heights = reinterpret_cast<uintptr_t>(skirt->mHeightsBegin);
        for (int32_t x = x0; x <= x1; ++x) {
            const uint32_t index = static_cast<uint32_t>(Plus(Minus(x, skirt->mMinX), row));
            const float h = *reinterpret_cast<const float *>(heights + index * 4u);
            if (*lowest > h) *lowest = h;
            if (h > *highest) *highest = h;
        }
    }
    return reinterpret_cast<cILotSkirt *>(this)->LeavesLot(rect) ? 1u : 0u;
}

// 0x2f7330.
void cLotSkirtFace::Load()
{
    cLotSkirt *const skirt = Skirt();
    if (!skirt->mShown) return;
    cITSGlobals *const services = TSGlobals();
    AssignCounted(skirt->mTileSource, static_cast<void *>(services->GetNeighborhood()));
    AssignCounted(skirt->mSkirtTerrain, static_cast<void *>(services->GetNeighborhoodTerrain()));
    AssignCounted(skirt->mOccupants, services->GetOccupantManager());
    AssignCounted(skirt->mTerrain, static_cast<nTSWorld::cIWorldDB *>(GetWorldDB()));
    skirt->mLotWidth = skirt->mTerrain->GetWidth();
    skirt->mLotDepth = skirt->mTerrain->GetHeight();
    const char *const name = static_cast<cITSNeighborhood *>(skirt->mTileSource)->GetNameText();
    skirt->mRoadMaterial.mString.assign(name, std::strlen(name));
    AssignCounted(skirt->mLotTerrain,
                  As<ifaces::cITSGameStateController>(GetGameStateController())->GetNeighborhoodSubInfo());
    if (!skirt->mLotTerrain) return;

    skirt->UpdateLotOrigin();
    static_cast<cITSLotInfo *>(skirt->mLotTerrain)->GetBounds(skirt->mLotRect);
    static_cast<cITSLotInfo *>(skirt->mLotTerrain)->GetEdgeStrip(&skirt->mLotBlock[0]);
    std::memcpy(skirt->mSkirtRect, skirt->mLotRect, sizeof skirt->mSkirtRect);

    gz::AnyUint32 increase(1);
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    if (settings.mObject) {
        GZServiceString key(kSizeIncreaseText);
        As<ifaces::cIGZPropertySetString>(settings.mObject)->GetPropertyValue(&key, static_cast<cIGZAny *>(&increase));
    }
    const int32_t grow = static_cast<int32_t>(increase.mValue < 1u ? 1u : increase.mValue);
    auto *const tiles = static_cast<cITSNeighborhood *>(skirt->mTileSource); // (read before the rectangle grows, 0x2f7593)
    int32_t *const rect = skirt->mSkirtRect;
    rect[0] = Minus(rect[0], grow);
    rect[2] = Plus(rect[2], grow);
    rect[1] = Minus(rect[1], grow);
    rect[3] = Plus(rect[3], grow);
    const int32_t boundZ = static_cast<int32_t>(tiles->GetHeight());
    const int32_t boundX = static_cast<int32_t>(tiles->GetWidth());
    if (rect[2] >= 0 && rect[0] <= boundX && rect[3] >= 0 && rect[1] <= boundZ) {
        rect[0] = rect[0] > 0 ? rect[0] : 0;
        rect[1] = rect[1] > 0 ? rect[1] : 0;
        rect[2] = rect[2] < boundX ? rect[2] : boundX;
        rect[3] = rect[3] < boundZ ? rect[3] : boundZ;
    } else {
        rect[1] = 0;
        rect[2] = 0;
        rect[0] = 0;
        rect[3] = 0;
    }
    int32_t *const blend = skirt->mBlendRect;
    std::memcpy(blend, rect, sizeof skirt->mBlendRect);
    blend[0] = Plus(blend[0], 1);
    blend[2] = Minus(blend[2], 1);
    blend[1] = Plus(blend[1], 1);
    blend[3] = Minus(blend[3], 1);

    // The level: the skirt terrain's height stored as a float, the lot terrain's (x87) subtracted from it (as BuildSea).
    auto *const skirtTerrain = static_cast<cITSNHoodTerrain *>(skirt->mSkirtTerrain);
    auto *const lot = static_cast<cITSLotInfo *>(skirt->mLotTerrain);
    const float skirtHeight = skirtTerrain->GetWaterLevel();
    const double lotHeight = lot->GetElevation();
    skirt->mLevel = static_cast<float>((skirtHeight != skirtHeight && lotHeight != lotHeight)
                                           ? convex::X87Pick(skirtHeight, lotHeight)
                                           : x87::Rounded(double(skirtHeight) - lotHeight));
    settings.ReleaseObject();
}

} // namespace nTSSG
