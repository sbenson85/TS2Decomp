// nTSSG::cTerrainSnowManager (lane 261212c, world-lot WL-4Sc) differential tests against the original image.
//
// Two tests:
//   TerrainSnowManager_Lifecycle (0x31a9c0, 0x31aac0, 0x31ab70, 0x31b280, 0x31b2e0, 0x31b700, 0x31b74d, 0x31b760,
//     0x31b775; also exercises folded AddRef 0x18e960 and +4 thunk 0x31ab90 through our vtables):
//     - Direct ClassId (0x31b2e0) check.
//     - Placement Construct (0x31a9c0) on random-filled storage, verifying both vtables (+0 0xdb8224, +4 0xdb8258 via
//       vtpair::IsTableOf), every initialized member, mMessageIds contents, and deleting destructor with flags=0 and 1.
//     - Factory Create (0x31b280), QueryInterface on both faces (+0 and +4) for kUnknownIid, cITerrainSnowManager::kIid,
//       cIGZMessageTarget2::kIid, unknown IIDs, and null out; AddRef/Release driven to count >= 3 on both faces and
//       released to zero with FreeRecorder confirming frees and leak-free teardown.
//   TerrainSnowManager_Operations (0x31b300 Init, 0x31bb50 Shutdown, 0x31aff0 LoadTerrainSnow, 0x31adb0 LoadLightSnow,
//     0x31bb80 Clear, 0x31b680 Update, 0x31b2f0 GetGrid, 0x31b780 SetLevels, 0x31b190 DoMessage, 0x31aba0
//     EnsureLightSnowMaterial, 0x31acf0 ClearLightSnowLevels, 0x31ae50 CreateLightSnowLevel, 0x31b3e0
//     BindTerrainSnowMaterials, 0x31b400 BindLightSnowMaterials, 0x31b660 LevelAt, 0x31bd30 UpdateSnow):
//     - Deterministic edge-case matrix (every SetLevels branch: unchanged, grow/shrink front/back, disjoint reset;
//       Clear with and without scene manager; LoadTerrainSnow with null/non-null scene and overwriting existing refs;
//       lazy cache fills when state/scene/world cells start null; GetGrid with null and non-null snow node; Update with
//       dirty/clean terrain, null/non-null terrain geometry, level 0 RoadSnowMaterial vs LightSnowMaterial_0, non-zero
//       levels with loaded/unloaded and negative/non-negative page ids; every DoMessage type and null/non-standard
//       messages; UpdateSnow across weather null/non-null, precip kinds 0..4, intensities 0..3, world width <= 0 vs > 0,
//       showSnowOnGround false/true, mInitialised false/true, wall manager null/non-null).
//     - Randomized multi-seed stateful sequences verifying every field, fake refcount, and call log on both sides,
//       ending with FreeRecorder teardown.
//
// Narrowings (docs/verification.md) — valid game states where the original does not null/bounds check:
//   - Property service 0x0ac1887e is present when Init (0x31b37e), Clear (0x31bc3a), and UpdateSnow (0x31be39, 0x31be9c)
//     access it; scene manager is present for LoadLightSnow (0x31ae23) and ClearLightSnowLevels (0x31ad52).
//   - SetLevels (0x31b780) keeps 0 <= level < mLightSnowLevels.size() whenever CreateLightSnowLevel runs (ORIGINAL-BUG
//     at 0x31b660 indexes mLightSnowLevels[level] directly rather than level - mMinLevel), and maxLevel >= minLevel - 1
//     on disjoint resets (0x31bb08).
//   - Created light snow levels hold non-null geometry/light-snow/shape interfaces during Update / BindLightSnowMaterials
//     (0x31b6c7, 0x31b440), and material Clone returns non-null in EnsureLightSnowMaterial (0x31ac39).
//   - GetGrid (0x31b2f0) has no return value (tail-calls GetVertices when non-null, leaves eax untouched when null).
#include "lotfx.h"

#include "free_recorder.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryIterators.h"
#include "sg/cGeometryNode.h"
#include "sg/cLightSnowGeometryNode.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTerrainSnowGeometryNode.h"
#include "sg/cTerrainSnowManager.h"
#include "vt_pairs.h"

#include <bit>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTerrainSnowManager_vftable;
extern "C" const uint8_t ts2_cTerrainSnowManager_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowManager_vftable=??_7cTerrainSnowManager@nTSSG@@6BcITerrainSnowManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowManager_target_vftable=??_7cTerrainSnowManager@nTSSG@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kTerrainSnowManagerVTable = 0xdb8224;
constexpr uint32_t kTerrainSnowManagerTargetVTable = 0xdb8258;

const vtpair::Entry kPairs[] = {
    {"cTerrainSnowManager", kTerrainSnowManagerVTable,
     [] { return static_cast<const void *>(&ts2_cTerrainSnowManager_vftable); }},
    {"cTerrainSnowManager (message target)", kTerrainSnowManagerTargetVTable,
     [] { return static_cast<const void *>(&ts2_cTerrainSnowManager_target_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

using lotfx::F;
using nTSSG::cTerrainSnowManager;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kTerrainShapeRef = lotfx::kHolder,
    kTerrainShape,
    kTerrainSnow,
    kTerrainGeom,
    kLightSnow,
    kLightGeom,
    kPropMgr,
    kPropSet,
    kWeather,
    kWallMgr,
    kMaterials,
    kMatDef,
    kMatClone,
    kWorld,
    kIterBegin,
    kIterEnd,
};
static_assert(uint32_t(kIterEnd) < uint32_t(svcfx::kFakes), "snow manager fakes fit");

constexpr uint32_t kManagerTag = 0x6c000000;
constexpr uint32_t kGridBufTag = 0x6d000000;
constexpr uint32_t kMaterialCell = 0x10f8fcc; // GetCachedQueriedObject's cell
constexpr uint32_t kPropertyServiceId = 0x0ac1887e;
constexpr uint32_t kSgSystemServiceId = 0x9a353ce8;
constexpr uint32_t kSgSystemIid = 0xfa353cdb;
constexpr uint32_t kWorldServiceId = 0x4a037ee3;
constexpr uint32_t kWorldIid = 0x49ff7d6f;
constexpr uint32_t kShapeRefClassId = 0x65245517;

constexpr uint32_t evText = 0x70, evAnyBool = 0x71, evGrid = 0x72, evStep = 0x73, evNames = 0x74;

struct TestState {
    std::mt19937 rng;
    float worldWidth = 16.0f;
    bool showSnowSetting = true;
    bool weatherPresent = true;
    uint32_t precipKind = 1;
    uint32_t precipIntensity = 2;
    bool wallMgrPresent = true;
    bool scenePresent = true;
    int32_t lastFrame = 2;
    bool forceLoaded = false;
    bool forceUnloaded = false;
    bool includeNegPage = false;
    bool listReturnsFalse = false;
    bool listReturnsEmpty = false;
    uint32_t iterStep = 0;
    nTSSG::TerrainSnowVertex gridSample[2]{};
};

TestState gState;

void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}

void LogServiceString(uint32_t ptr)
{
    const auto *s = reinterpret_cast<const GZServiceString *>(uintptr_t(ptr));
    LogText(s ? s->c_str() : nullptr);
}

void LogAnyBool(uint32_t ptr)
{
    const auto *b = reinterpret_cast<const gz::AnyBoolean *>(uintptr_t(ptr));
    Ev(evAnyBool);
    Ev(b ? uint32_t(b->mValue) : 0xffffffffu);
}

const char *CStr(uint32_t a) { return reinterpret_cast<const char *>(uintptr_t(a)); }

template <class T> void WritePtr(uint32_t outAddr, T *value)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(outAddr)), &value, sizeof(value));
}

// ---- Framework class & service tables checking BOTH id and iid ----

uint32_t ClassObjectStrict(Obj *, uint32_t *a)
{
    const uint32_t clsid = a[0];
    const uint32_t iid = a[1];
    const uint32_t out = a[2];
    WritePtr<void>(out, nullptr);
    if (clsid == kShapeRefClassId && iid == nGZSceneGraph::cIShapeRefNode::kIid) {
        return lotfx::HandOut(out, F(kTerrainShapeRef));
    }
    if (clsid == nGZSceneGraph::cShape::kClassId && iid == nGZSceneGraph::cIShape::kIid) {
        return lotfx::HandOut(out, F(kTerrainShape));
    }
    if (clsid == nTSSG::cTerrainSnowGeometryNode::kTypeId && iid == nTSSG::cITerrainSnowGeometryNode::kIid) {
        return lotfx::HandOut(out, F(kTerrainSnow));
    }
    if (clsid == nTSSG::cLightSnowGeometryNode::kTypeId && iid == nTSSG::cILightSnowGeometryNode::kIid) {
        return lotfx::HandOut(out, F(kLightSnow));
    }
    return 0;
}

uint32_t SystemServiceStrict(Obj *, uint32_t *a)
{
    const uint32_t svc = a[0];
    const uint32_t iid = a[1];
    const uint32_t out = a[2];
    WritePtr<void>(out, nullptr);
    if (svc == lotfx::kMessageServiceId) return lotfx::HandOut(out, F(lotfx::kServer));
    if (svc == kPropertyServiceId && iid == cIGZPropertyManagerString::kIid) return lotfx::HandOut(out, F(kPropMgr));
    if (svc == kPropertyServiceId && iid == cGZPropertySetString::kIid) return lotfx::HandOut(out, F(kPropSet));
    if (svc == kSgSystemServiceId && iid == kSgSystemIid) return lotfx::HandOut(out, F(lotfx::kStateService));
    if (svc == kWorldServiceId && iid == kWorldIid) return lotfx::HandOut(out, F(kWorld));
    return 0;
}

// ---- Property fakes ----

uint32_t PropAddNotification(Obj *, uint32_t *a)
{
    LogServiceString(a[2]);
    LogAnyBool(a[3]);
    return 1;
}

uint32_t PropSetProperty(Obj *, uint32_t *a)
{
    LogServiceString(a[0]);
    LogAnyBool(a[1]);
    return 1;
}

uint32_t PropGetPropertyValue(Obj *, uint32_t *a)
{
    LogServiceString(a[0]);
    LogAnyBool(a[1]); // logs initial default value passed in
    if (auto *b = reinterpret_cast<gz::AnyBoolean *>(uintptr_t(a[1]))) {
        b->mValue = gState.showSnowSetting ? 1 : 0;
    }
    return 1;
}

// ---- Geometry / Snow / Shape / Material / World fakes ----

uint32_t LowHalf(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff);
    return 0;
}

uint32_t TerrainSnowQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIGeometryNode::kIid) return lotfx::HandOut(a[1], F(kTerrainGeom));
    WritePtr<void>(a[1], nullptr);
    return 0;
}

uint32_t TerrainSnowGetVertices(Obj *, uint32_t *a)
{
    auto *outCol = reinterpret_cast<int32_t *>(uintptr_t(a[1]));
    auto *outRow = reinterpret_cast<int32_t *>(uintptr_t(a[2]));
    Ev(evGrid);
    if (a[0]) WritePtr<const nTSSG::TerrainSnowVertex>(a[0], gState.gridSample);
    if (outCol) *outCol = 3;
    if (outRow) *outRow = 7;
    return a[2]; // matches cTerrainSnowGeometryNode::GetVertices leftover eax
}

uint32_t LightSnowQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIGeometryNode::kIid) return lotfx::HandOut(a[1], F(kLightGeom));
    WritePtr<void>(a[1], nullptr);
    return 0;
}

uint32_t LightSnowListNames(Obj *, uint32_t *a)
{
    auto *names = reinterpret_cast<nTSSG::GeometrySubsetNames *>(uintptr_t(a[0]));
    Ev(evNames);
    Ev(uint32_t(names->size()));
    if (gState.listReturnsFalse) return 0;
    if (gState.listReturnsEmpty) return 1;
    const unsigned count = 1 + gState.rng() % 3;
    for (unsigned i = 0; i < count; ++i) {
        nTSSG::GeometrySubsetName entry{};
        char buf[64];
        int32_t page = 0;
        if (gState.includeNegPage && i == 0) {
            page = -2;
        } else {
            static constexpr int32_t kPages[] = {0, 1, 2, -1, 5};
            page = kPages[gState.rng() % 5];
        }
        std::snprintf(buf, sizeof buf, "subsetSnowLight_%d_%u", page, i);
        entry.mName = buf;
        entry.mMaterial = "mat";
        entry.mValue = static_cast<uint32_t>(page);
        names->push_back(entry);
    }
    return (gState.rng() & 0xab00) | 1u;
}

uint32_t GeomGetSubsetNames(Obj *, uint32_t *a)
{
    gState.iterStep = 0;
    auto *range = reinterpret_cast<nGZSceneGraph::cGeometrySubsetRange *>(uintptr_t(a[0]));
    ++F(kIterBegin).refs;
    ++F(kIterBegin).refs;
    ++F(kIterEnd).refs;
    range->mCursor = reinterpret_cast<cIGZUnknown *>(&F(kIterBegin));
    range->mBegin = reinterpret_cast<cIGZUnknown *>(&F(kIterBegin));
    range->mEnd = reinterpret_cast<cIGZUnknown *>(&F(kIterEnd));
    return a[0];
}

uint32_t IterIsEqual(Obj *, uint32_t *) { return gState.iterStep >= 2 ? 1 : 0; }
uint32_t IterGet(Obj *, uint32_t *)
{
    static const char *const kNames[] = {"subsetSnowTerrain_0", "subsetSnowTerrain_1"};
    return P(kNames[gState.iterStep < 2 ? gState.iterStep : 0]);
}
uint32_t IterNext(Obj *, uint32_t *)
{
    ++gState.iterStep;
    return 0;
}

uint32_t OneText(Obj *, uint32_t *a)
{
    LogText(CStr(a[0]));
    return 0;
}
uint32_t TwoTexts(Obj *, uint32_t *a)
{
    LogText(CStr(a[0]));
    LogText(CStr(a[1]));
    return 0;
}
uint32_t FindOrLoad(Obj *, uint32_t *a)
{
    LogText(CStr(a[0]));
    return 42;
}
uint32_t IsLoaded(Obj *, uint32_t *a)
{
    LogText(CStr(a[0]));
    if (gState.forceLoaded) return 1;
    if (gState.forceUnloaded) return 0;
    return (gState.rng() & 0xcd00) | uint32_t(gState.rng() % 2);
}
uint32_t GetMatInfo(Obj *, uint32_t *a)
{
    const uint32_t info[5] = {0x2000 + a[1], P(&F(kMatDef)), 0, 1, 0};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof info);
    return a[0];
}

uint32_t GetWeatherInfo(Obj *, uint32_t *) { return gState.weatherPresent ? P(&F(kWeather)) : 0; }
uint32_t GetPrecipKind(Obj *, uint32_t *) { return gState.precipKind; }
uint32_t GetPrecipIntensity(Obj *, uint32_t *) { return gState.precipIntensity; }
uint32_t GetWallManager(Obj *, uint32_t *) { return gState.wallMgrPresent ? P(&F(kWallMgr)) : 0; }
uint32_t GetSceneManager(Obj *, uint32_t *) { return gState.scenePresent ? P(&F(lotfx::kSceneManager)) : 0; }
uint32_t GetLastFrame(Obj *, uint32_t *) { return uint32_t(gState.lastFrame); }

float __fastcall WorldGetWidthFShim(Obj *self, void *)
{
    Ev(svcfx::evCall);
    Ev(self->id);
    Ev(79);
    Ev(0);
    return gState.worldWidth;
}

void BuildSide(uint32_t seed)
{
    gState = TestState{};
    gState.rng.seed(seed * 2654435761u + 19);
    lotfx::Build();
    lotfx::ResetObjects(2);
    svcfx::AddRange(gState.gridSample, sizeof gState.gridSample, kGridBufTag);

    // Override framework slot 3 and 5 with strict CLSID+IID / service+IID checking.
    F(lotfx::kFramework).Set(3, "ddx", 0, &ClassObjectStrict);
    F(lotfx::kFramework).Set(5, "ddx", 0, &SystemServiceStrict);

    F(lotfx::kApp).Set(33, "", 0, &GetWeatherInfo);
    F(lotfx::kStateService).Set(33, "", 0, &GetSceneManager);
    F(lotfx::kStateService).Set(34, "", 0, &GetWallManager);
    F(lotfx::kSceneManager).Set(20, "", 0, &GetLastFrame);

    F(kPropMgr).Set(4, "pdxx", 1, &PropAddNotification);
    F(kPropSet).Set(3, "xx", 1, &PropSetProperty);
    F(kPropSet).Set(9, "xx", 1, &PropGetPropertyValue);

    F(kWeather).Set(29, "", 0, &GetPrecipIntensity);
    F(kWeather).Set(31, "", 0, &GetPrecipKind);

    F(kWallMgr).Set(19, "dd");

    F(kTerrainShapeRef).Set(91, "x", 0, &LowHalf);
    F(kTerrainShapeRef).Set(94, "p");
    F(kTerrainShape).Set(34, "xx", 0, &TwoTexts);
    F(kTerrainShape).Set(41, "pd", 1);

    F(kTerrainSnow).Set(0, "dx", 0, &TerrainSnowQuery);
    F(kTerrainSnow).Set(3, "");
    F(kTerrainSnow).Set(7, "");
    F(kTerrainSnow).Set(8, "xxx", 0, &TerrainSnowGetVertices);

    F(kTerrainGeom).Set(34, "", 1);
    F(kTerrainGeom).Set(42, "x", 0, &GeomGetSubsetNames);
    F(kIterBegin).Set(4, "p", 0, &IterIsEqual);
    F(kIterBegin).Set(5, "", 0, &IterGet);
    F(kIterBegin).Set(6, "", 0, &IterNext);

    F(kLightSnow).Set(0, "dx", 0, &LightSnowQuery);
    F(kLightSnow).Set(3, "");
    F(kLightSnow).Set(6, "");
    F(kLightSnow).Set(7, "d");
    F(kLightSnow).Set(8, "x", 0, &LightSnowListNames);
    F(kLightGeom).Set(34, "", 1);

    F(kMaterials).Set(19, "x", 0, &FindOrLoad);
    F(kMaterials).Set(20, "d");
    F(kMaterials).Set(21, "d");
    F(kMaterials).Set(23, "pd", 1);
    F(kMaterials).Set(31, "x", 0, &IsLoaded);
    F(kMaterials).Set(33, "xd", 0, &GetMatInfo);
    F(kMatDef).Set(7, 0, &F(kMatClone));
    F(kMatClone).Set(10, "x", 0, &OneText);
    F(kMatClone).Set(13, "xx", 0, &TwoTexts);

    F(kWorld).vt[79] = reinterpret_cast<void *>(&WorldGetWidthFShim);

    *GameAddress<void *>(kMaterialCell) = &F(kMaterials);
    *GameAddress<void *>(worldsvc::kWorldDbCell) = &F(kWorld);
}

void DumpManager(Blob &b, const cTerrainSnowManager *m)
{
    b.push_back(uint32_t(m->mLightSnowLevels.size()));
    for (const auto &lvl : m->mLightSnowLevels) {
        b.push_back(svcfx::Norm(P(lvl.mShapeRef.Get())));
        b.push_back(svcfx::Norm(P(lvl.mGeometry.Get())));
        b.push_back(svcfx::Norm(P(lvl.mLightSnow.Get())));
        b.push_back(svcfx::Norm(P(lvl.mShape.Get())));
        b.push_back(lvl.mDirty ? 1u : 0u);
    }
    b.push_back(m->mRefCount);
    b.push_back(m->mInitialised ? 1u : 0u);
    b.push_back(uint32_t(m->mMinLevel));
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    b.push_back(svcfx::Norm(P(m->mTerrainShapeRef.Get())));
    b.push_back(svcfx::Norm(P(m->mTerrainGeometry.Get())));
    b.push_back(svcfx::Norm(P(m->mTerrainSnow.Get())));
    b.push_back(svcfx::Norm(P(m->mTerrainShape.Get())));
    b.push_back(m->mTerrainDirty ? 1u : 0u);
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

void SendStdMessage(void *face4, uint32_t type, void *void2, Blob &b)
{
    auto *msg = new cRZMessage2Standard;
    msg->AddRef();
    msg->SetType(type);
    msg->SetVoid2(void2);
    const bool r = Slot<bool>(face4, 3, static_cast<void *>(msg));
    msg->Release();
    b.push_back(r ? 1u : 0u);
}

// ---- Lifecycle test helper ----

Blob RunLifecycle(difftest::Context &ctx, uint32_t seed, bool original)
{
    BuildSide(seed);
    Blob b;
    const vtpair::Side side = original ? vtpair::Side::Original : vtpair::Side::Ours;

    // 1. ClassId (0x31b2e0)
    const uint32_t clsid = original ? ctx.Original<uint32_t(__cdecl *)()>(0x31b2e0)()
                                    : nTSSG::TerrainSnowManagerClassId();
    b.push_back(clsid);

    // 2. Placement Construct (0x31a9c0) + DeletingDestructor (0x31ab70) with flags=0 on pre-filled buffer
    alignas(16) uint8_t buf[cTerrainSnowManager::kSize];
    std::memset(buf, int(0x50 + (seed & 0x3f)), sizeof buf);
    cTerrainSnowManager *placed = original
        ? ctx.Original<cTerrainSnowManager *(__fastcall *)(void *, void *)>(0x31a9c0)(buf, nullptr)
        : nTSSG::cTerrainSnowManagerAdapters::Construct(buf, nullptr);
    b.push_back(placed == reinterpret_cast<cTerrainSnowManager *>(buf) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 0), side, kTerrainSnowManagerVTable) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 4), side, kTerrainSnowManagerTargetVTable) ? 1u : 0u);
    DumpManager(b, placed);
    // Destroy without freeing (flags=0 -> ~cTerrainSnowManager 0x31aac0 only)
    Slot<void *>(placed, 11, 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 0), side, kTerrainSnowManagerVTable) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(buf, 4), side, kTerrainSnowManagerTargetVTable) ? 1u : 0u);

    // 3. Factory Create (0x31b280), QI / AddRef / Release on BOTH +0 and +4 faces
    cTerrainSnowManager *m = original
        ? ctx.Original<cTerrainSnowManager *(__cdecl *)()>(0x31b280)()
        : cTerrainSnowManager::Create();
    b.push_back(m != nullptr ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(m, 0), side, kTerrainSnowManagerVTable) ? 1u : 0u);
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(m, 4), side, kTerrainSnowManagerTargetVTable) ? 1u : 0u);
    svcfx::AddRange(m, cTerrainSnowManager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;

    // Drive refcount to 3 via both faces (0x18e960 and +4 thunk 0x31ab90)
    b.push_back(Slot<uint32_t>(face0, 1)); // 1
    b.push_back(Slot<uint32_t>(face4, 1)); // 2
    b.push_back(Slot<uint32_t>(face0, 1)); // 3

    // QueryInterface on both faces for every IID + null out
    static constexpr uint32_t kIids[] = {1, nTSSG::cITerrainSnowManager::kIid, cTerrainSnowManager::kMessageTargetIid,
                                         0x12345678, 0};
    for (int f = 0; f < 2; ++f) {
        void *const face = f == 0 ? face0 : face4;
        for (uint32_t iid : kIids) {
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            const bool ok = Slot<bool>(face, 0, iid, &out);
            b.push_back(ok ? 1u : 0u);
            b.push_back(ok ? svcfx::Norm(P(out)) : P(out));
            if (ok) b.push_back(Slot<uint32_t>(out, 2)); // Release via returned face
        }
        b.push_back(Slot<bool>(face, 0, 1u, static_cast<void **>(nullptr)) ? 1u : 0u);
    }

    // Release back down: 3 -> 2 (face4 thunk 0x31b775), 2 -> 1 (face0 0x31b760), 1 -> 0 (face4 or face0)
    b.push_back(Slot<uint32_t>(face4, 2));
    b.push_back(Slot<uint32_t>(face0, 2));
    DumpManager(b, m);
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 1024);
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>((seed & 1) ? face4 : face0, 2));
        freed.Stop();
        b.push_back(freed.Freed(m) ? 1u : 0u);
        size_t sizes[64];
        const size_t n = freed.SortedSizes(sizes, 64);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

// ---- Deterministic full-coverage matrix ----

Blob RunMatrix(difftest::Context &ctx, bool original)
{
    BuildSide(1);
    Blob b;
    cTerrainSnowManager *m = original
        ? ctx.Original<cTerrainSnowManager *(__cdecl *)()>(0x31b280)()
        : cTerrainSnowManager::Create();
    svcfx::AddRange(m, cTerrainSnowManager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));

    // Shutdown before Init (mInitialised == false) -> no-op, true
    b.push_back(Slot<bool>(face0, 4) ? 1u : 0u);
    DumpManager(b, m);

    // Init -> AddNotifications + AddNotification("showSnowOnGround", true)
    b.push_back(Slot<bool>(face0, 3) ? 1u : 0u);
    DumpManager(b, m);

    // GetGrid when mTerrainSnow == nullptr
    const nTSSG::TerrainSnowVertex *verts = reinterpret_cast<const nTSSG::TerrainSnowVertex *>(uintptr_t(0x11111111));
    int32_t col = 0x2222, row = 0x3333;
    Slot<void>(face0, 9, &verts, &col, &row);
    b.push_back(P(verts));
    b.push_back(uint32_t(col));
    b.push_back(uint32_t(row));

    // LoadTerrainSnow with null scene cache (lazy fill) AND scene == nullptr
    *GameAddress<void *>(lotfx::kSceneManagerCell) = nullptr;
    gState.scenePresent = false;
    Slot<void>(face0, 5);
    DumpManager(b, m);

    // LoadTerrainSnow again overwriting existing non-null refs, with scene present
    gState.scenePresent = true;
    *GameAddress<void *>(lotfx::kSceneManagerCell) = nullptr;
    Slot<void>(face0, 5);
    DumpManager(b, m);

    // GetGrid with non-null mTerrainSnow
    Slot<void>(face0, 9, &verts, &col, &row);
    b.push_back(svcfx::Norm(P(verts)));
    b.push_back(uint32_t(col));
    b.push_back(uint32_t(row));

    // Update with mTerrainDirty == true and non-null mTerrainGeometry (rebuilds + BindTerrainSnowMaterials)
    Slot<void>(face0, 8);
    DumpManager(b, m);
    // Update again when mTerrainDirty == false (no-op)
    Slot<void>(face0, 8);
    // Update with mTerrainDirty == true and mTerrainGeometry == nullptr (clears dirty, skips rebuild/bind)
    m->mTerrainGeometry = nullptr;
    m->mTerrainDirty = true;
    Slot<void>(face0, 8);
    DumpManager(b, m);

    // LoadLightSnow with null scene cache -> calls SetLevels(0, lastFrame=2) -> 3 levels
    *GameAddress<void *>(lotfx::kSceneManagerCell) = nullptr;
    gState.lastFrame = 2;
    Slot<void>(face0, 6);
    DumpManager(b, m);

    // SetLevels unchanged [0, 2] -> early return
    Slot<void>(face0, 10, 0, 2);
    // SetLevels grow back [0, 3] (above > 0)
    Slot<void>(face0, 10, 0, 3);
    DumpManager(b, m);
    // SetLevels shrink front [1, 3] (below > 0)
    Slot<void>(face0, 10, 1, 3);
    DumpManager(b, m);
    // SetLevels grow front [0, 3] (below < 0 -> emplace_front + CreateLightSnowLevel(0))
    Slot<void>(face0, 10, 0, 3);
    DumpManager(b, m);
    // SetLevels shrink back [0, 1] (above < 0)
    Slot<void>(face0, 10, 0, 1);
    DumpManager(b, m);

    // Update light snow levels:
    //   level 0: test RoadSnowMaterial (val != 0) + LightSnowMaterial_0 (val == 0), unloaded & loaded
    //   level 1: test negative page (skips SetProperty("page", ...)) and positive page (sets "page")
    gState.forceUnloaded = true;
    gState.includeNegPage = true;
    Slot<void>(face0, 8);
    DumpManager(b, m);

    // Force loaded path + ListSubsetNames false + ListSubsetNames empty
    m->mLightSnowLevels[0].mDirty = true;
    m->mLightSnowLevels[1].mDirty = true;
    gState.forceUnloaded = false;
    gState.forceLoaded = true;
    gState.includeNegPage = false;
    gState.listReturnsFalse = true;
    Slot<void>(face0, 8);
    m->mLightSnowLevels[0].mDirty = true;
    gState.listReturnsFalse = false;
    gState.listReturnsEmpty = true;
    Slot<void>(face0, 8);
    gState.listReturnsEmpty = false;
    m->mLightSnowLevels[0].mDirty = true;
    Slot<void>(face0, 8);
    gState.forceLoaded = false;

    // Disjoint SetLevels: [0, 1] -> [1, 1] -> [0, 0] (disjoint triggers ClearLightSnowLevels + resize + create)
    Slot<void>(face0, 10, 1, 1);
    Slot<void>(face0, 10, 0, 0);
    DumpManager(b, m);

    // ClearLightSnowLevels edge: count=3, lastFrame=1, level 0 mShapeRef null, state cell null
    Slot<void>(face0, 10, 0, 2);
    m->mLightSnowLevels[0].mShapeRef = nullptr;
    gState.lastFrame = 1;
    *GameAddress<void *>(lotfx::kStateServiceCell) = nullptr;
    // Scene stays present while light-snow levels are non-empty (ClearLightSnowLevels dereferences scene);
    // scene == nullptr is tested with empty levels below.
    Slot<void>(face0, 7);
    DumpManager(b, m);

    // Clear with scene == nullptr and non-null terrain refs (empty light snow levels)
    gState.scenePresent = true;
    Slot<void>(face0, 5);
    gState.scenePresent = false;
    Slot<void>(face0, 7);
    DumpManager(b, m);
    gState.scenePresent = true;

    // DoMessage edge cases: null, non-standard, unknown type, kWeatherMessageD (Clear), kShowSnowPropertyMessage
    b.push_back(Slot<bool>(face4, 3, static_cast<void *>(nullptr)) ? 1u : 0u);
    b.push_back(Slot<bool>(face4, 3, static_cast<void *>(&lotfx::GameObject(0))) ? 1u : 0u);
    SendStdMessage(face4, 0x12345678u, nullptr, b);
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageD, nullptr, b);
    SendStdMessage(face4, cTerrainSnowManager::kShowSnowPropertyMessage, nullptr, b);
    gz::AnyBoolean showFalse(0);
    SendStdMessage(face4, cTerrainSnowManager::kShowSnowPropertyMessage, &showFalse, b);

    // UpdateSnow matrix via DoMessage (kWeatherMessageA/B/C and kShowSnowPropertyMessage(true))
    gState.lastFrame = 1;
    // 1) weather == nullptr, worldWidth = 0.0f (skips property/snow/wall)
    gState.weatherPresent = false;
    gState.worldWidth = 0.0f;
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageA, nullptr, b);
    // 2) worldWidth < 0.0f
    gState.worldWidth = -4.0f;
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageB, nullptr, b);
    // 3) worldWidth > 0, weather present, kind=1 intensity=2, showSnow=true, mInitialised=true, wallMgr present -> 0.45f
    gState.weatherPresent = true;
    gState.worldWidth = 32.0f;
    gState.precipKind = 1;
    gState.precipIntensity = 2;
    gState.showSnowSetting = true;
    gState.wallMgrPresent = true;
    *GameAddress<void *>(worldsvc::kWorldDbCell) = nullptr;
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageC, nullptr, b);
    DumpManager(b, m);
    // 4) kind=3 (hail/snow) intensity=1 -> LoadLightSnow only, wall height 0.2f
    gState.precipKind = 3;
    gState.precipIntensity = 1;
    gz::AnyBoolean showTrue(1);
    SendStdMessage(face4, cTerrainSnowManager::kShowSnowPropertyMessage, &showTrue, b);
    DumpManager(b, m);
    // 5) kind=2 (rain, ignored -> intensity=0), wallMgr null
    gState.precipKind = 2;
    gState.precipIntensity = 2;
    gState.wallMgrPresent = false;
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageA, nullptr, b);
    // 6) kind=1 intensity=2, showSnow=false, wallMgr present -> 0.2f (not 0.45f!)
    gState.precipKind = 1;
    gState.precipIntensity = 2;
    gState.showSnowSetting = false;
    gState.wallMgrPresent = true;
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageA, nullptr, b);
    // 7) kind=1 intensity=3 (light snow only, not heavy == 2), mInitialised=false (skips wallMgr)
    b.push_back(Slot<bool>(face0, 4) ? 1u : 0u); // Shutdown -> mInitialised = false
    gState.precipIntensity = 3;
    gState.showSnowSetting = true;
    SendStdMessage(face4, cTerrainSnowManager::kWeatherMessageA, nullptr, b);
    DumpManager(b, m);

    // Teardown with FreeRecorder (non-empty levels + terrain snow active)
    Slot<void>(face0, 5);
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2));
        freed.Stop();
        b.push_back(freed.Freed(m) ? 1u : 0u);
        size_t sizes[128];
        const size_t n = freed.SortedSizes(sizes, 128);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

// ---- Randomized stateful operations ----

struct Counts {
    unsigned initCalls = 0, shutdownCalls = 0, terrainLoads = 0, lightLoads = 0, clears = 0, updates = 0, grids = 0,
             levelChanges = 0, messages = 0, heavySnow = 0, freedAll = 0;
};

Blob RunRandom(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 13 + 7);
    BuildSide(seed);
    Blob b;
    cTerrainSnowManager *m = original
        ? ctx.Original<cTerrainSnowManager *(__cdecl *)()>(0x31b280)()
        : cTerrainSnowManager::Create();
    svcfx::AddRange(m, cTerrainSnowManager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));

    for (unsigned step = 0, steps = 8 + rng() % 18; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        gState.lastFrame = int32_t(rng() % 4);
        gState.weatherPresent = (rng() % 5) != 0;
        gState.precipKind = rng() % 5;
        gState.precipIntensity = rng() % 4;
        gState.showSnowSetting = (rng() % 3) != 0;
        gState.wallMgrPresent = (rng() % 4) != 0;
        gState.worldWidth = (rng() % 5 == 0) ? 0.0f : float(1 + rng() % 40);
        gState.scenePresent = true;

        switch (rng() % 11) {
        case 0:
            b.push_back(Slot<bool>(face0, 3) ? 1u : 0u);
            if (!original) ++counts.initCalls;
            break;
        case 1:
            b.push_back(Slot<bool>(face0, 4) ? 1u : 0u);
            if (!original) ++counts.shutdownCalls;
            break;
        case 2:
            gState.scenePresent = (rng() % 4) != 0;
            Slot<void>(face0, 5);
            if (!original) ++counts.terrainLoads;
            break;
        case 3:
            Slot<void>(face0, 6);
            if (!original) ++counts.lightLoads;
            break;
        case 4:
            if (m->mLightSnowLevels.empty()) gState.scenePresent = (rng() % 3) != 0;
            Slot<void>(face0, 7);
            if (!original) ++counts.clears;
            break;
        case 5:
        case 6:
            Slot<void>(face0, 8);
            if (!original) ++counts.updates;
            break;
        case 7: {
            const nTSSG::TerrainSnowVertex *v = nullptr;
            int32_t c = -1, r = -1;
            Slot<void>(face0, 9, &v, &c, &r);
            b.push_back(v ? svcfx::Norm(P(v)) : 0u);
            b.push_back(uint32_t(c));
            b.push_back(uint32_t(r));
            if (!original) ++counts.grids;
            break;
        }
        case 8: {
            // Keep minLevel == 0 (or shrink front when non-empty and maxLevel stays in-bounds) per 0x31b660 narrowing.
            int32_t minL = 0;
            int32_t maxL = int32_t(rng() % 4);
            if (m->mMinLevel == 0 && m->mLightSnowLevels.size() >= 2 && rng() % 3 == 0) {
                minL = 1;
                maxL = int32_t(m->mLightSnowLevels.size()) - 1;
            }
            Slot<void>(face0, 10, minL, maxL);
            if (!original) ++counts.levelChanges;
            break;
        }
        default: {
            static constexpr uint32_t kTypes[] = {
                cTerrainSnowManager::kWeatherMessageA, cTerrainSnowManager::kWeatherMessageB,
                cTerrainSnowManager::kWeatherMessageC, cTerrainSnowManager::kWeatherMessageD,
                cTerrainSnowManager::kShowSnowPropertyMessage, 0x99999999u,
            };
            const uint32_t type = kTypes[rng() % 6];
            gz::AnyBoolean anyVal(rng() % 2 ? 1 : 0);
            void *const v2 = (rng() % 5 == 0) ? nullptr : static_cast<void *>(&anyVal);
            SendStdMessage(face4, type, v2, b);
            if (!original) {
                ++counts.messages;
                if (gState.showSnowSetting && gState.weatherPresent &&
                    (gState.precipKind == 1 || gState.precipKind == 3) && gState.precipIntensity == 2 &&
                    gState.worldWidth > 0.0f) {
                    ++counts.heavySnow;
                }
            }
            break;
        }
        }
        DumpManager(b, m);
    }

    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2));
        freed.Stop();
        const bool gone = freed.Freed(m);
        b.push_back(gone ? 1u : 0u);
        if (!original && gone) ++counts.freedAll;
        size_t sizes[128];
        const size_t n = freed.SortedSizes(sizes, 128);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(TerrainSnowManager_Lifecycle, 0x31b280)
{
    // Covers: 0x31a9c0 (ctor), 0x31aac0 (dtor), 0x31ab70 (deleting dtor), 0x31b280 (Create), 0x31b2e0 (ClassId),
    // 0x31b700 / 0x31b74d (QueryInterface +0/+4), 0x31b760 / 0x31b775 (Release +0/+4), and folded AddRef 0x18e960 /
    // +4 thunk 0x31ab90 through our vtables.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kMaterialCell, 0);
    for (uint32_t seed = 1; seed <= 16; ++seed) {
        const Blob a = RunLifecycle(ctx, seed, true);
        const Blob b = RunLifecycle(ctx, seed, false);
        if (!svcfx::Same(ctx, a, b, "lifecycle", seed)) break;
    }
}

DIFF_TEST(TerrainSnowManager_Operations, 0x31bd30)
{
    // Covers: 0x31b300 (Init), 0x31bb50 (Shutdown), 0x31aff0 (LoadTerrainSnow), 0x31adb0 (LoadLightSnow),
    // 0x31bb80 (Clear), 0x31b680 (Update), 0x31b2f0 (GetGrid), 0x31b780 (SetLevels), 0x31b190 (DoMessage),
    // 0x31aba0 (EnsureLightSnowMaterial), 0x31acf0 (ClearLightSnowLevels), 0x31ae50 (CreateLightSnowLevel),
    // 0x31b3e0 (BindTerrainSnowMaterials), 0x31b400 (BindLightSnowMaterials), 0x31b660 (LevelAt), 0x31bd30 (UpdateSnow).
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kMaterialCell, 0);

    // Deterministic edge-case matrix first.
    {
        ctx.Mark("matrix original");
        const Blob a = RunMatrix(ctx, true);
        ctx.Mark("matrix ours");
        const Blob b = RunMatrix(ctx, false);
        if (!svcfx::Same(ctx, a, b, "matrix", 0)) return;
    }

    // Randomized multi-seed stateful runs.
    Counts counts;
    constexpr uint32_t kSeeds = 400;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunRandom(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunRandom(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "random", seed)) break;
    }
    if (counts.initCalls < 100 || counts.shutdownCalls < 100 || counts.terrainLoads < 100 || counts.lightLoads < 100 ||
        counts.clears < 100 || counts.updates < 200 || counts.grids < 100 || counts.levelChanges < 100 ||
        counts.messages < 200 || counts.heavySnow < 20 || counts.freedAll < kSeeds) {
        ctx.Fail("coverage: init %u shut %u terrain %u light %u clear %u upd %u grid %u lvls %u msg %u heavy %u freed %u",
                 counts.initCalls, counts.shutdownCalls, counts.terrainLoads, counts.lightLoads, counts.clears,
                 counts.updates, counts.grids, counts.levelChanges, counts.messages, counts.heavySnow, counts.freedAll);
    }
}
