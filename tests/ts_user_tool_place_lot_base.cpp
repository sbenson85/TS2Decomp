// Differential tests for cTSUserToolPlaceLotBase (src/ts/cTSUserToolPlaceLotBase.{h,cpp}, vtable 0xdfeca8, 0xe8 B).
//
// Covers:
//   - PlaceLotPreview ctor/dtor (0x7aa18f, 0x7aa27e) and reverse Release order [3]..[0] then mLotHighlight.
//   - 4-way populated lifetime (orig/ours ctor) x (orig/ours deleting dtor) x (flags 0/1), AllocationCounter == 0,
//     DeleteRecorder, exact Shutdown/Release order.
//   - Init (0x7ab479), Shutdown (0x7ac8a2), UnidentifiedSlot14 (0x7aaeb5).
//   - AlignLotEdges (0x7ab070, incl. 4-edge wrap-around, partial edges, skipFlatten 0/1, 0.1875f rounding, failure).
//   - CollectEdgeOccupants (0x7ab440, GZServiceAllocator clear & populate).
//   - MergeOccupants (0x7abcb8).
//   - FindCompatibleEdgeHeight (0x7aacbe: useInitial 0/1, no lot, disjoint rect, 0.01f adjacent chain, fallback loop).
//   - SetOccupantRectHeights (0x7ab309).
//   - AddUniqueOccupant (0x7aa5d7: duplicate, null, new, GZServiceAllocator cross-boundary growth & destruction).
//   - LoadLotPlopTunables (0x7ac206: missing file, keys present, keys absent defaults),
//     PostNeighborhoodMessage (0x79a97c), ComputeEdgeRect (0x7ab38c: edges 0/1/2/3/other), ClearPreviewScene (0x7ac554).
#include "app/AppInit.h"
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <list>
#include <new>
#include <vector>
#include <windows.h>

namespace {

using difftest::AllocationCounter;

const void *PlaceLotBaseOwnVTable()
{
    const bool savedLoaded = *GameAddress<bool>(0x10deef0);
    *GameAddress<bool>(0x10deef0) = true;
    static const cTSUserToolPlaceLotBase probe;
    *GameAddress<bool>(0x10deef0) = savedLoaded;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kPlaceLotVtPairs[] = {
    {"cTSUserToolPlaceLotBase", cTSUserToolPlaceLotBase::kVTable, &PlaceLotBaseOwnVTable},
};
REGISTER_VT_PAIRS(kPlaceLotVtPairs);

using PLEvent = std::array<uint32_t, 8>;
std::vector<PLEvent> gEvents;
std::vector<PLEvent> gRefEvents;

struct TaggedFake {
    void **vt;
    uint32_t tag;
};

void *gGlobalsVT[20];
void *gHoodVT[64];
void *gTerrainVT[48];
void *gSGVT[48];
void *gSGFXVT[16];
void *gOccMgrVT[16];
void *gSceneMgrVT[16];
void *gMsgSrvVT[8];
void *gFwVT[8];
void *gOccItemVT[12];
void *gLotVT[16];

TaggedFake gGlobalsObj{gGlobalsVT, 1};
TaggedFake gHoodObj{gHoodVT, 10};
TaggedFake gTerrainObj{gTerrainVT, 20};
TaggedFake gSGObj{gSGVT, 30};
TaggedFake gSGFXObj{gSGFXVT, 40};
TaggedFake gOccMgrObj{gOccMgrVT, 50};
TaggedFake gSceneMgrObj{gSceneMgrVT, 60};
TaggedFake gMsgSrvObj{gMsgSrvVT, 70};
TaggedFake gFwObj{gFwVT, 80};

TaggedFake gPreviewLotHL{gOccItemVT, 100};
TaggedFake gPreviewNode{gOccItemVT, 101};
TaggedFake gEdgeHL0{gOccItemVT, 110};
TaggedFake gEdgeHL1{gOccItemVT, 111};
TaggedFake gEdgeHL2{gOccItemVT, 112};
TaggedFake gEdgeHL3{gOccItemVT, 113};
TaggedFake gOccA{gOccItemVT, 200};
TaggedFake gOccB{gOccItemVT, 201};
TaggedFake gOccC{gOccItemVT, 202};
TaggedFake gLotA{gLotVT, 300};

bool gHoodNull = false;
bool gStateSvcNull = false;
bool gSceneMgrNull = false;
bool gOverlapFound = true;
int32_t gLotRect[4] = {0, 0, 10, 10};
int32_t gOccRectA[4] = {2, 2, 4, 3};
int32_t gOccRectB[4] = {5, 5, 6, 5};
bool gUseCoordHeight = false;
std::vector<float> gHeightSeq;
size_t gHeightIdx = 0;
float gDefaultHeight = 10.0f;
uint32_t gLastMsgType = 0;
uint32_t gLastMsgD1 = 0;
uint32_t gLastMsgD2 = 0;
uint32_t gLastMsgD3 = 0;
bool gSelfFindOk = true;
float gSelfFindHeight = 1.0f;
std::vector<std::string> gStandPaths;

void __fastcall PLAddRef(TaggedFake *self, void *) { gRefEvents.push_back({1, self->tag}); }
uint32_t __fastcall PLRelease(TaggedFake *self, void *)
{
    gRefEvents.push_back({2, self->tag});
    return 0;
}
void *__fastcall PLGlobHood(TaggedFake *, void *)
{
    gEvents.push_back({10});
    return gHoodNull ? nullptr : &gHoodObj;
}
void *__fastcall PLGlobTerrain(TaggedFake *, void *)
{
    gEvents.push_back({11});
    return &gTerrainObj;
}
void *__fastcall PLGlobOccMgr(TaggedFake *, void *)
{
    gEvents.push_back({12});
    return &gOccMgrObj;
}
float __fastcall PLHoodCellSize(TaggedFake *, void *)
{
    gEvents.push_back({13});
    return 10.0f;
}
uint32_t __fastcall PLHoodWidth(TaggedFake *, void *)
{
    gEvents.push_back({14});
    return 128u;
}
uint32_t __fastcall PLHoodHeight(TaggedFake *, void *)
{
    gEvents.push_back({15});
    return 96u;
}
void *__fastcall PLHoodFindOverlap(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({16, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
    return gOverlapFound ? &gLotA : nullptr;
}
void __fastcall PLTerrainSetHeight(TaggedFake *, void *, uint32_t x, uint32_t y, float h, bool notify)
{
    uint32_t bh;
    std::memcpy(&bh, &h, 4);
    gEvents.push_back({17, x, y, bh, notify ? 1u : 0u});
}
float __fastcall PLTerrainGetHeight(TaggedFake *, void *, int32_t x, int32_t y)
{
    gEvents.push_back({18, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    if (gUseCoordHeight) {
        return (x == 2 && y == 5) ? -FLT_MAX : static_cast<float>(x * 100 + y);
    }
    if (gHeightIdx < gHeightSeq.size()) {
        return gHeightSeq[gHeightIdx++];
    }
    return gDefaultHeight;
}
bool __fastcall PLFwGetService(TaggedFake *, void *, uint32_t, uint32_t, void **out)
{
    *out = gStateSvcNull ? nullptr : &gSGObj;
    return !gStateSvcNull;
}
void *__fastcall PLSGGetSceneMgr(TaggedFake *, void *)
{
    return gSceneMgrNull ? nullptr : &gSceneMgrObj;
}
void *__fastcall PLSGGetTerrainFx(TaggedFake *, void *)
{
    gEvents.push_back({19});
    return &gSGFXObj;
}
bool __fastcall PLOccMgrCollect(TaggedFake *, void *, const int32_t *rect, uint32_t flags, PlaceLotRefVector *out)
{
    gEvents.push_back({20, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), flags,
                       static_cast<uint32_t>(out->size())});
    return true;
}
void __fastcall PLSceneMgrRemove(TaggedFake *, void *, TaggedFake *node)
{
    gEvents.push_back({21, node ? node->tag : 0u});
}
void __fastcall PLMsgSrvSend(TaggedFake *, void *, cIGZMessage2Standard *msg, bool urgent)
{
    gLastMsgType = msg->GetType();
    gLastMsgD1 = msg->GetData1();
    gLastMsgD2 = msg->GetData2();
    gLastMsgD3 = msg->GetData3();
    gEvents.push_back({22, gLastMsgType, gLastMsgD1, gLastMsgD2, gLastMsgD3, urgent ? 1u : 0u});
}
void __fastcall PLOccGetRect(TaggedFake *self, void *, int32_t *out)
{
    const int32_t *src = (self->tag == 200) ? gOccRectA : gOccRectB;
    std::memcpy(out, src, 16);
    gEvents.push_back({23, self->tag});
}
void __fastcall PLLotGetRect(TaggedFake *, void *, int32_t *out)
{
    std::memcpy(out, gLotRect, 16);
    gEvents.push_back({24});
}
void __fastcall PLSelfCollect(void *, void *, const int32_t *, int32_t edge, PlaceLotRefVector *out)
{
    gEvents.push_back({30, static_cast<uint32_t>(edge)});
    out->clear();
    if (edge == 0) out->push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccA)));
    if (edge == 2) out->push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccB)));
}
void __fastcall PLSelfMerge(void *, void *, const PlaceLotRefVector *src, PlaceLotRefVector *dst)
{
    gEvents.push_back({31, static_cast<uint32_t>(src->size()), static_cast<uint32_t>(dst->size())});
}
bool __fastcall PLSelfFindHeight(void *, void *, const PlaceLotRefVector *, float *outH, bool useInit)
{
    gEvents.push_back({32, useInit ? 1u : 0u});
    if (gSelfFindOk) {
        *outH = gSelfFindHeight;
        return true;
    }
    return false;
}
void __fastcall PLSelfSetHeights(void *, void *, const PlaceLotRefVector *, float h)
{
    uint32_t bh;
    std::memcpy(&bh, &h, 4);
    gEvents.push_back({33, bh});
}

struct StandTunEntry {
    const char *path;
    bool exists;
    bool hasSlope;
    const char *slopeVal;
    bool hasOffset;
    const char *offsetVal;
};
std::vector<StandTunEntry> gStandEntries;

bool __cdecl StandGetAppOptionList(uint32_t id, void *listPtr, uint32_t a, uint32_t b, int32_t mask)
{
    gEvents.push_back({40, id, a, b, static_cast<uint32_t>(mask)});
    auto *const list = static_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(listPtr);
    for (const auto &e : gStandEntries) {
        list->emplace_back(e.path);
    }
    return !gStandEntries.empty();
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    const char *p = path.Data();
    for (const auto &e : gStandEntries) {
        if (std::strcmp(e.path, p) == 0) return e.exists;
    }
    return false;
}
bool __fastcall StandIniGetString(cRZIniFile *self, void *, const cIGZString &sec, const cIGZString &key,
                                  cIGZString *out)
{
    const char *p = self->mPath.Data();
    const bool isSec = (std::strcmp(sec.Data(), "LotPlopTunables") == 0);
    for (const auto &e : gStandEntries) {
        if (std::strcmp(e.path, p) != 0) continue;
        if (isSec && std::strcmp(key.Data(), "MaxLotSlope") == 0 && e.hasSlope) {
            out->FromChar(e.slopeVal);
            return true;
        }
        if (isSec && std::strcmp(key.Data(), "HighlightOffsetAboveTerrain") == 0 && e.hasOffset) {
            out->FromChar(e.offsetVal);
            return true;
        }
    }
    return false;
}

void InitPLFakes()
{
    static bool ready = false;
    if (ready) return;
    ready = true;
    gEvents.reserve(256);
    gRefEvents.reserve(256);
    auto fillRef = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[1] = reinterpret_cast<void *>(&PLAddRef);
        vt[2] = reinterpret_cast<void *>(&PLRelease);
    };
    fillRef(gGlobalsVT, 20);
    gGlobalsVT[6] = reinterpret_cast<void *>(&PLGlobHood);
    gGlobalsVT[11] = reinterpret_cast<void *>(&PLGlobTerrain);
    gGlobalsVT[12] = reinterpret_cast<void *>(&PLGlobOccMgr);
    fillRef(gHoodVT, 64);
    gHoodVT[50] = reinterpret_cast<void *>(&PLHoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&PLHoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&PLHoodHeight);
    gHoodVT[59] = reinterpret_cast<void *>(&PLHoodFindOverlap);
    fillRef(gTerrainVT, 48);
    gTerrainVT[8] = reinterpret_cast<void *>(&PLTerrainSetHeight);
    gTerrainVT[10] = reinterpret_cast<void *>(&PLTerrainGetHeight);
    fillRef(gSGVT, 48);
    gSGVT[33] = reinterpret_cast<void *>(&PLSGGetSceneMgr);
    gSGVT[40] = reinterpret_cast<void *>(&PLSGGetTerrainFx);
    fillRef(gSGFXVT, 16);
    fillRef(gOccMgrVT, 16);
    gOccMgrVT[10] = reinterpret_cast<void *>(&PLOccMgrCollect);
    fillRef(gSceneMgrVT, 16);
    gSceneMgrVT[9] = reinterpret_cast<void *>(&PLSceneMgrRemove);
    fillRef(gMsgSrvVT, 8);
    gMsgSrvVT[4] = reinterpret_cast<void *>(&PLMsgSrvSend);
    fillRef(gFwVT, 8);
    gFwVT[5] = reinterpret_cast<void *>(&PLFwGetService);
    fillRef(gOccItemVT, 12);
    gOccItemVT[8] = reinterpret_cast<void *>(&PLOccGetRect);
    fillRef(gLotVT, 16);
    gLotVT[12] = reinterpret_cast<void *>(&PLLotGetRect);
}

struct PLServicesGuard {
    void *savedGlob, *savedSG, *savedScene, *savedMsg, *savedFw;
    bool savedLoaded;
    float savedSlope, savedOffset;
    PLServicesGuard()
    {
        InitPLFakes();
        savedGlob = *GameAddress<void *>(0x10cc288);
        savedSG = *GameAddress<void *>(0x10cc458);
        savedScene = *GameAddress<void *>(0x10cc460);
        savedMsg = *GameAddress<void *>(0x10f519c);
        savedFw = *GameAddress<void *>(0x10c9378);
        savedLoaded = *GameAddress<bool>(0x10deef0);
        savedSlope = *GameAddress<float>(0x1049aa8);
        savedOffset = *GameAddress<float>(0x1049aac);
        *GameAddress<void *>(0x10cc288) = &gGlobalsObj;
        *GameAddress<void *>(0x10cc458) = gStateSvcNull ? nullptr : &gSGObj;
        *GameAddress<void *>(0x10cc460) = &gSceneMgrObj;
        *GameAddress<void *>(0x10f519c) = &gMsgSrvObj;
        *GameAddress<void *>(0x10c9378) = &gFwObj;
    }
    ~PLServicesGuard()
    {
        *GameAddress<void *>(0x10cc288) = savedGlob;
        *GameAddress<void *>(0x10cc458) = savedSG;
        *GameAddress<void *>(0x10cc460) = savedScene;
        *GameAddress<void *>(0x10f519c) = savedMsg;
        *GameAddress<void *>(0x10c9378) = savedFw;
        *GameAddress<bool>(0x10deef0) = savedLoaded;
        *GameAddress<float>(0x1049aa8) = savedSlope;
        *GameAddress<float>(0x1049aac) = savedOffset;
    }
};

} // namespace

DIFF_TEST(ts_user_placelot_4way_and_ctor, 0x7aa103)
{
    svcfx::AllocatorScope allocator;
    InitPLFakes();
    shape::StandIn dirs(0x1d0c60, &appinit::GetAppOptionList, &StandGetAppOptionList);
    shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
    shape::StandIn getStr(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandIniGetString);
    gStandEntries.clear();
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7aa103);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x7aa2cd);

    gEvents.reserve(64);
    gRefEvents.reserve(64);
    const std::vector<PLEvent> expectedEv = {
        {21, 100}, {21, 101}, {21, 110}, {21, 111}, {21, 112}, {21, 113},
    };
    const std::vector<PLEvent> expectedRef = {
        {2, 100}, {2, 110}, {2, 111}, {2, 112}, {2, 113}, // ClearPreviewScene
        {2, 40},  {2, 20},  {2, 50},  {2, 10},            // Shutdown Assign(nullptr)
        {2, 101},                                         // dtor mLotPreviewNode
    };
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            for (uint32_t flags = 0; flags <= 1; ++flags) {
                int64_t liveBlocks = 0;
                bool ok = false;
                uint32_t deleteCalls = 0;
                {
                    PLServicesGuard guard;
                    *GameAddress<bool>(0x10deef0) = true;
                    *GameAddress<float>(0x1049aa8) = 1.25f;
                    *GameAddress<float>(0x1049aac) = 7.5f;
                    AllocationCounter alloc;
                    gEvents.clear();
                    gRefEvents.clear();
                    void *mem = ::operator new(sizeof(cTSUserToolPlaceLotBase));
                    auto *obj = static_cast<cTSUserToolPlaceLotBase *>(mem);
                    if (ctorOurs) {
                        cTSUserToolPlaceLotBaseAdapters::Construct(obj, nullptr);
                    } else {
                        origCtor(obj);
                    }
                    const bool tunablesUntouched =
                        (*GameAddress<float>(0x1049aa8) == 1.25f && *GameAddress<float>(0x1049aac) == 7.5f);
                    ok = tunablesUntouched && !obj->mPlaceLotInitialized && !obj->mCancelled &&
                         obj->mPlaceNeighborhood == nullptr &&
                         obj->mPlaceTerrain == nullptr && obj->mOccupantMgr == nullptr && obj->mTerrainFx == nullptr &&
                         obj->mLotPreviewNode == nullptr && !obj->mPreview.mValid &&
                         obj->mPreview.mOrientation == -1 && !obj->mPreview.mModelAddedToScene &&
                         obj->mPreview.mLotHighlight == nullptr && !obj->mEdgeEnabled[0] && !obj->mEdgeEnabled[3] &&
                         obj->mEdgeHeights[0] == 0.0f && obj->mEdgeHeights[3] == 0.0f;

                    // Populate all counted pointers, preview highlights, and base map.
                    obj->mPlaceLotInitialized = true;
                    obj->mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
                    obj->mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
                    obj->mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
                    obj->mTerrainFx = reinterpret_cast<cIGZUnknown *>(&gSGFXObj);
                    obj->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gPreviewNode);
                    obj->mPreview.mModelAddedToScene = true;
                    obj->mPreview.mLotHighlight = reinterpret_cast<cIGZUnknown *>(&gPreviewLotHL);
                    obj->mPreview.mEdgeHighlights[0] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL0);
                    obj->mPreview.mEdgeHighlights[1] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL1);
                    obj->mPreview.mEdgeHighlights[2] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL2);
                    obj->mPreview.mEdgeHighlights[3] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL3);
                    obj->mLotHighlights[5] = 99;

                    if (dtorOurs) {
                        cTSUserToolPlaceLotBaseAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDelDtor(obj, flags);
                    }
                    if (flags == 0) ::operator delete(mem, sizeof(cTSUserToolPlaceLotBase));

                    ok = ok && (gEvents == expectedEv) && (gRefEvents == expectedRef);
                    liveBlocks = alloc.Blocks();
                }
                {
                    // Separate DeleteRecorder pass verifies exact sized operator delete for flags=0/1.
                    // Use placement-constructed ours for the internal map sentinel so Release() frees on our heap.
                    void *mem = ::operator new(sizeof(cTSUserToolPlaceLotBase));
                    auto *obj = static_cast<cTSUserToolPlaceLotBase *>(mem);
                    *GameAddress<bool>(0x10deef0) = true;
                    cTSUserToolPlaceLotBaseAdapters::Construct(obj, nullptr);
                    shape::DeleteRecorder del;
                    del.Begin();
                    if (dtorOurs) {
                        cTSUserToolPlaceLotBaseAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDelDtor(obj, flags);
                    }
                    del.End();
                    deleteCalls = del.Deleted(mem) ? 1u : 0u;
                    del.Release();
                    if (flags == 0) ::operator delete(mem, sizeof(cTSUserToolPlaceLotBase));
                }
                ++ctx.cases;
                if (!ok || liveBlocks != 0 || deleteCalls != flags) {
                    ctx.Fail("PlaceLotBase 4-way mismatch (c=%d d=%d f=%u ok=%d blocks=%lld del=%u)", ctorOurs,
                             dtorOurs, flags, ok, static_cast<long long>(liveBlocks), deleteCalls);
                }
            }
        }
    }

    // Also test non-Shutdown destructor release order directly on mPreview [3..0] then mLotHighlight.
    for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
        gEvents.clear();
        gRefEvents.clear();
        PLServicesGuard guard;
        *GameAddress<bool>(0x10deef0) = true;
        cTSUserToolPlaceLotBase *obj = new cTSUserToolPlaceLotBase();
        obj->mPlaceLotInitialized = false;
        obj->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gPreviewNode);
        obj->mTerrainFx = reinterpret_cast<cIGZUnknown *>(&gSGFXObj);
        obj->mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
        obj->mPreview.mLotHighlight = reinterpret_cast<cIGZUnknown *>(&gPreviewLotHL);
        obj->mPreview.mEdgeHighlights[0] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL0);
        obj->mPreview.mEdgeHighlights[1] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL1);
        obj->mPreview.mEdgeHighlights[2] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL2);
        obj->mPreview.mEdgeHighlights[3] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL3);
        obj->mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
        obj->mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
        if (dtorOurs) {
            cTSUserToolPlaceLotBaseAdapters::Destruct(obj, nullptr);
        } else {
            ctx.Original<void(__thiscall *)(void *)>(0x7aa1dd)(obj);
        }
        ::operator delete(obj, sizeof(cTSUserToolPlaceLotBase));
        const std::vector<PLEvent> expectedRef = {
            {2, 101}, {2, 40}, {2, 50}, {2, 113}, {2, 112}, {2, 111}, {2, 110}, {2, 100}, {2, 20}, {2, 10},
        };
        ++ctx.cases;
        if (gRefEvents != expectedRef) ctx.Fail("PlaceLotBase dtor release order mismatch (ours=%d)", dtorOurs);
    }
}

DIFF_TEST(ts_user_placelot_init_shutdown_vf14, 0x7ab479)
{
    svcfx::AllocatorScope allocator;
    InitPLFakes();
    auto origInit = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x7ab479);
    auto origShut = ctx.Original<uint8_t(__thiscall *)(void *)>(0x7ac8a2);
    auto origVf14 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x7aaeb5);

    for (bool hoodNull : {false, true}) {
        for (bool sgNull : {false, true}) {
            gHoodNull = hoodNull;
            gStateSvcNull = sgNull;
            PLServicesGuard guard;
            *GameAddress<bool>(0x10deef0) = true;
            cTSUserToolPlaceLotBase a, b;

            gEvents.clear();
            gRefEvents.clear();
            const uint8_t ra = origInit(&a, 0);
            const auto ea = gEvents;
            const auto refa = gRefEvents;
            gEvents.clear();
            gRefEvents.clear();
            const uint8_t rb = cTSUserToolPlaceLotBaseAdapters::Init(&b, nullptr, 0) ? 1u : 0u;
            const auto eb = gEvents;
            const auto refb = gRefEvents;

            ++ctx.cases;
            if (ra != rb || ea != eb || refa != refb || a.mPlaceLotInitialized != b.mPlaceLotInitialized ||
                a.mPlaceMaxTileX != b.mPlaceMaxTileX || a.mPlaceMaxTileY != b.mPlaceMaxTileY ||
                a.mPlaceWidth != b.mPlaceWidth || a.mPlaceHeight != b.mPlaceHeight ||
                a.mPlaceTerrainCellSize != b.mPlaceTerrainCellSize) {
                ctx.Fail("PlaceLotBase vf4 mismatch (hood=%d sg=%d)", hoodNull, sgNull);
            }

            // vf5 Shutdown (both initialized and uninitialized)
            for (int iter = 0; iter < 2; ++iter) {
                gEvents.clear();
                gRefEvents.clear();
                const uint8_t sa = origShut(&a);
                const auto sea = gEvents;
                const auto srefa = gRefEvents;
                gEvents.clear();
                gRefEvents.clear();
                const uint8_t sb = cTSUserToolPlaceLotBaseAdapters::Shutdown(&b, nullptr) ? 1u : 0u;
                const auto seb = gEvents;
                const auto srefb = gRefEvents;
                ++ctx.cases;
                if (sa != sb || sea != seb || srefa != srefb || a.mPlaceLotInitialized != b.mPlaceLotInitialized) {
                    ctx.Fail("PlaceLotBase vf5 mismatch (iter=%d)", iter);
                }
            }
        }
    }

    // vf14
    for (bool v : {false, true}) {
        *GameAddress<bool>(0x10deef0) = true;
        cTSUserToolPlaceLotBase a, b;
        a.mCancelled = b.mCancelled = v;
        ++ctx.cases;
        if (origVf14(&a) != (cTSUserToolPlaceLotBaseAdapters::UnidentifiedSlot14(&b, nullptr) ? 1u : 0u))
            ctx.Fail("PlaceLotBase vf14 mismatch (%d)", v);
    }
}

DIFF_TEST(ts_user_placelot_edges_and_occupants, 0x7ab070)
{
    svcfx::AllocatorScope allocator;
    InitPLFakes();
    auto origVf38 = ctx.Original<uint8_t(__thiscall *)(void *, const int32_t *, bool)>(0x7ab070);
    auto origVf39 =
        ctx.Original<void(__thiscall *)(void *, const int32_t *, int32_t, PlaceLotRefVector *)>(0x7ab440);
    auto origVf40 =
        ctx.Original<void(__thiscall *)(void *, const PlaceLotRefVector *, PlaceLotRefVector *)>(0x7abcb8);
    auto origVf41 =
        ctx.Original<uint8_t(__thiscall *)(void *, const PlaceLotRefVector *, float *, bool)>(0x7aacbe);
    auto origVf42 = ctx.Original<void(__thiscall *)(void *, const PlaceLotRefVector *, float)>(0x7ab309);
    auto origVf43 = ctx.Original<void(__thiscall *)(void *, cIGZUnknown *, PlaceLotRefVector *)>(0x7aa5d7);
    auto origEdgeRect = ctx.Original<void(__stdcall *)(int32_t, const int32_t *, int32_t *)>(0x7ab38c);

    // ComputeEdgeRect (0x7ab38c)
    const int32_t inRect[4] = {10, 20, 30, 40};
    for (int32_t edge : {-1, 0, 1, 2, 3, 4}) {
        int32_t oa[4] = {1, 2, 3, 4};
        int32_t ob[4] = {1, 2, 3, 4};
        origEdgeRect(edge, inRect, oa);
        cTSUserToolPlaceLotBase::ComputeEdgeRect(edge, inRect, ob);
        ++ctx.cases;
        if (std::memcmp(oa, ob, sizeof(oa)) != 0) ctx.Fail("ComputeEdgeRect mismatch (edge=%d)", edge);
    }

    // vf43 (0x7aa5d7) cross-boundary GZServiceAllocator (orig adds, ours destroys; ours adds, orig destroys)
    for (int dir = 0; dir <= 1; ++dir) {
        int64_t live = 0;
        bool ok = false;
        {
            AllocationCounter alloc;
            PlaceLotRefVector vec;
            gRefEvents.clear();
            auto *pA = reinterpret_cast<cIGZUnknown *>(&gOccA);
            auto *pB = reinterpret_cast<cIGZUnknown *>(&gOccB);
            if (dir == 0) {
                origVf43(nullptr, pA, &vec);
                origVf43(nullptr, pA, &vec); // duplicate
                origVf43(nullptr, nullptr, &vec);
                origVf43(nullptr, pB, &vec);
                cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant(nullptr, nullptr, pB, &vec);
            } else {
                cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant(nullptr, nullptr, pA, &vec);
                cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant(nullptr, nullptr, pA, &vec);
                cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant(nullptr, nullptr, nullptr, &vec);
                cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant(nullptr, nullptr, pB, &vec);
                origVf43(nullptr, pB, &vec);
            }
            ok = (vec.size() == 3 && vec[0].Get() == pA && vec[1].Get() == nullptr && vec[2].Get() == pB);
            vec.clear();
            live = alloc.Blocks();
        }
        ++ctx.cases;
        if (!ok || live != 0) ctx.Fail("PlaceLotBase vf43 mismatch (dir=%d ok=%d blocks=%lld)", dir, ok, (long long)live);
    }

    // vf39 (0x7ab440)
    {
        PLServicesGuard guard;
        *GameAddress<bool>(0x10deef0) = true;
        cTSUserToolPlaceLotBase a, b;
        a.mOccupantMgr = b.mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
        PlaceLotRefVector va, vb;
        va.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccA)));
        vb.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccA)));
        gEvents.clear();
        origVf39(&a, inRect, 2, &va);
        const auto ea = gEvents;
        gEvents.clear();
        cTSUserToolPlaceLotBaseAdapters::CollectEdgeOccupants(&b, nullptr, inRect, 2, &vb);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || !va.empty() || !vb.empty()) ctx.Fail("PlaceLotBase vf39 mismatch");
        a.mOccupantMgr = b.mOccupantMgr = nullptr;
    }

    // vf40 (0x7abcb8)
    {
        *GameAddress<bool>(0x10deef0) = true;
        cTSUserToolPlaceLotBase a, b;
        PlaceLotRefVector src, da, db;
        src.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccA)));
        src.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccB)));
        origVf40(&a, &src, &da);
        cTSUserToolPlaceLotBaseAdapters::MergeOccupants(&b, nullptr, &src, &db);
        ++ctx.cases;
        if (da.size() != db.size() || da.size() != 2 || da[0].Get() != db[0].Get() || da[1].Get() != db[1].Get())
            ctx.Fail("PlaceLotBase vf40 mismatch");
    }

    // vf42 (0x7ab309)
    {
        *GameAddress<bool>(0x10deef0) = true;
        cTSUserToolPlaceLotBase a, b;
        a.mPlaceTerrain = b.mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
        PlaceLotRefVector items;
        items.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccA)));
        items.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccB)));
        gEvents.clear();
        origVf42(&a, &items, 12.25f);
        const auto ea = gEvents;
        gEvents.clear();
        cTSUserToolPlaceLotBaseAdapters::SetOccupantRectHeights(&b, nullptr, &items, 12.25f);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || ea.empty()) ctx.Fail("PlaceLotBase vf42 mismatch");
        a.mPlaceTerrain = b.mPlaceTerrain = nullptr;
    }

    // vf41 (0x7aacbe): no overlap, disjoint, adjacent 0.01f chain, exceeding 0.01f, useInitial 0/1
    {
        *GameAddress<bool>(0x10deef0) = true;
        cTSUserToolPlaceLotBase a, b;
        a.mPlaceNeighborhood = b.mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
        a.mPlaceTerrain = b.mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
        a.mVertexWidth = b.mVertexWidth = 64;
        a.mVertexHeight = b.mVertexHeight = 64;
        PlaceLotRefVector items;
        items.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&gOccA)));

        const struct Case {
            bool overlap;
            int32_t lotR[4];
            bool useInit;
            float initH;
            std::vector<float> seq;
            bool coordHeight;
            int32_t occX;
            int32_t occY;
        } cases[] = {
            {false, {0, 0, 10, 10}, false, 0.0f, {}, false, 2, 2},
            // Fallback with finite bounds (minH = FLT_MAX, maxH = -FLT_MAX): h == -FLT_MAX distinguishes >= vs >.
            // Distinct (x=2, y=5) + coordHeight also pins GetHeightAt(rect[0], rect[1]) argument order.
            {false, {0, 0, 10, 10}, false, 12.5f, {}, true, 2, 5},
            {true, {20, 20, 30, 30}, false, 0.0f, {}, false, 2, 2},
            {true, {0, 0, 10, 10}, false, 0.0f, {5.0f, 5.008f, 5.016f, 5.009f, 5.009f, 5.009f}, false, 2, 2},
            {true, {0, 0, 10, 10}, false, 0.0f, {5.0f, 5.02f}, false, 2, 2},
            {true, {0, 0, 10, 10}, false, 0.0f, {5.0f, 4.98f}, false, 2, 2},
            {true, {0, 0, 10, 10}, true, 5.0f, {5.005f, 5.005f, 5.005f, 5.005f, 5.005f, 5.005f}, false, 2, 2},
            {true, {0, 0, 10, 10}, true, 5.0f, {5.02f}, false, 2, 2},
            {true, {0, 0, 10, 10}, false, 0.0f, {std::numeric_limits<float>::quiet_NaN()}, false, 2, 2},
        };
        const int32_t savedOccRectA[4] = {gOccRectA[0], gOccRectA[1], gOccRectA[2], gOccRectA[3]};
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            gOverlapFound = cases[i].overlap;
            std::memcpy(gLotRect, cases[i].lotR, 16);
            gOccRectA[0] = cases[i].occX;
            gOccRectA[1] = cases[i].occY;
            gOccRectA[2] = cases[i].occX + 2;
            gOccRectA[3] = cases[i].occY + 1;
            gUseCoordHeight = cases[i].coordHeight;
            gHeightSeq = cases[i].seq;
            gDefaultHeight = cases[i].seq.empty() ? 10.0f : cases[i].seq.back();
            gHeightIdx = 0;
            gEvents.clear();
            float ha = cases[i].initH, hb = cases[i].initH;
            const uint8_t ra = origVf41(&a, &items, &ha, cases[i].useInit);
            const auto ea = gEvents;
            gHeightIdx = 0;
            gEvents.clear();
            const uint8_t rb =
                cTSUserToolPlaceLotBaseAdapters::FindCompatibleEdgeHeight(&b, nullptr, &items, &hb, cases[i].useInit)
                    ? 1u
                    : 0u;
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb || std::memcmp(&ha, &hb, sizeof(float)) != 0)
                ctx.Fail("PlaceLotBase vf41 mismatch (case=%zu ra=%u rb=%u ha=%f hb=%f ev=%d)", i, ra, rb, ha, hb,
                         ea == eb);
        }
        gUseCoordHeight = false;
        std::memcpy(gOccRectA, savedOccRectA, 16);
        a.mPlaceNeighborhood = b.mPlaceNeighborhood = nullptr;
        a.mPlaceTerrain = b.mPlaceTerrain = nullptr;
    }

    // vf38 (0x7ab070): all 4 edges (wrap-around), partial edges, skipFlatten 0/1, FindHeight false (early tidy), 0.1875f snap.
    {
        void *plVT[44];
        std::memcpy(plVT, ctx.image.At(cTSUserToolPlaceLotBase::kVTable), sizeof(plVT));
        plVT[39] = reinterpret_cast<void *>(&PLSelfCollect);
        plVT[40] = reinterpret_cast<void *>(&PLSelfMerge);
        plVT[41] = reinterpret_cast<void *>(&PLSelfFindHeight);
        plVT[42] = reinterpret_cast<void *>(&PLSelfSetHeights);

        const uint8_t masks[] = {0x0u, 0xfu, 0x5u, 0x9u, 0x3u};
        for (uint8_t mask : masks) {
            for (bool skipFlatten : {false, true}) {
                for (bool findOk : {false, true}) {
                    for (float h : {0.0f, 0.30f, -0.30f, 10.55f}) {
                        gSelfFindOk = findOk;
                        gSelfFindHeight = h;
                        *GameAddress<bool>(0x10deef0) = true;
                        cTSUserToolPlaceLotBase a, b;
                        void *vtPtr = plVT;
                        std::memcpy(&a, &vtPtr, 4);
                        std::memcpy(&b, &vtPtr, 4);
                        for (int e = 0; e < 4; ++e) {
                            a.mEdgeEnabled[e] = b.mEdgeEnabled[e] = ((mask >> e) & 1u) != 0;
                            a.mEdgeHeights[e] = b.mEdgeHeights[e] = -99.0f;
                        }
                        gEvents.clear();
                        const uint8_t ra = origVf38(&a, inRect, skipFlatten);
                        const auto ea = gEvents;
                        gEvents.clear();
                        const uint8_t rb =
                            cTSUserToolPlaceLotBaseAdapters::AlignLotEdges(&b, nullptr, inRect, skipFlatten) ? 1u : 0u;
                        const auto eb = gEvents;
                        ++ctx.cases;
                        if (ra != rb || ea != eb || std::memcmp(a.mEdgeHeights, b.mEdgeHeights, 16) != 0)
                            ctx.Fail("PlaceLotBase vf38 mismatch (mask=%x skip=%d ok=%d h=%f)", mask, skipFlatten,
                                     findOk, h);
                    }
                }
            }
        }
    }
}

DIFF_TEST(ts_user_placelot_helpers, 0x7ac206)
{
    svcfx::AllocatorScope allocator;
    InitPLFakes();
    auto origLoad = ctx.Original<void(__cdecl *)()>(0x7ac206);
    auto origMsg = ctx.Original<void(__stdcall *)(uint32_t, uint32_t, uint32_t, uint32_t)>(0x79a97c);
    auto origClear = ctx.Original<void(__thiscall *)(void *)>(0x7ac554);

    // PostNeighborhoodMessage (0x79a97c)
    {
        PLServicesGuard guard;
        gEvents.clear();
        origMsg(0x6ce2f90bu, 1, 2, 3);
        const auto ea = gEvents;
        gEvents.clear();
        cTSUserToolPlaceLotBase::PostNeighborhoodMessage(0x6ce2f90bu, 1, 2, 3);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || ea.empty()) ctx.Fail("PostNeighborhoodMessage mismatch");
    }

    // ClearPreviewScene (0x7ac554)
    for (bool hasMgr : {false, true}) {
        for (bool modelAdded : {false, true}) {
            gSceneMgrNull = !hasMgr;
            gStateSvcNull = false;
            PLServicesGuard guard;
            *GameAddress<void *>(0x10cc460) = hasMgr ? &gSceneMgrObj : nullptr;
            *GameAddress<bool>(0x10deef0) = true;
            cTSUserToolPlaceLotBase a, b;
            a.mPreview.mLotHighlight = b.mPreview.mLotHighlight = reinterpret_cast<cIGZUnknown *>(&gPreviewLotHL);
            a.mLotPreviewNode = b.mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gPreviewNode);
            a.mPreview.mModelAddedToScene = b.mPreview.mModelAddedToScene = modelAdded;
            a.mPreview.mEdgeHighlights[1] = b.mPreview.mEdgeHighlights[1] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL1);
            a.mPreview.mEdgeHighlights[3] = b.mPreview.mEdgeHighlights[3] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL3);

            gEvents.clear();
            gRefEvents.clear();
            origClear(&a);
            const auto ea = gEvents;
            const auto refa = gRefEvents;
            gEvents.clear();
            gRefEvents.clear();
            cTSUserToolPlaceLotBaseAdapters::ClearPreviewScene(&b, nullptr);
            const auto eb = gEvents;
            const auto refb = gRefEvents;
            ++ctx.cases;
            if (ea != eb || refa != refb || a.mPreview.mModelAddedToScene != b.mPreview.mModelAddedToScene ||
                a.mPreview.mLotHighlight != b.mPreview.mLotHighlight ||
                a.mPreview.mEdgeHighlights[1] != b.mPreview.mEdgeHighlights[1]) {
                ctx.Fail("ClearPreviewScene mismatch (mgr=%d added=%d)", hasMgr, modelAdded);
            }
            a.mPreview.mLotHighlight = b.mPreview.mLotHighlight = nullptr;
            a.mLotPreviewNode = b.mLotPreviewNode = nullptr;
            a.mPreview.mEdgeHighlights[1] = b.mPreview.mEdgeHighlights[1] = nullptr;
            a.mPreview.mEdgeHighlights[3] = b.mPreview.mEdgeHighlights[3] = nullptr;
        }
    }

    // LoadLotPlopTunables (0x7ac206) with StandIns for GetAppOptionList, PathExists, and cRZIniFile::GetString.
    {
        shape::StandIn dirs(0x1d0c60, &appinit::GetAppOptionList, &StandGetAppOptionList);
        shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
        shape::StandIn getStr(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandIniGetString);

        const std::vector<std::vector<StandTunEntry>> scenarios = {
            {},
            {{"missing.ini", false, false, "", false, ""}},
            {{"empty.ini", true, false, "", false, ""}},
            {{"slope_only.ini", true, true, "15.0", false, ""}},
            {{"offset_only.ini", true, false, "", true, "4.25"}},
            {{"full.ini", true, true, "45.0", true, "6.5"}},
            {{"missing.ini", false, false, "", false, ""}, {"full.ini", true, true, "22.5", true, "5.0"}},
        };
        for (size_t i = 0; i < scenarios.size(); ++i) {
            gStandEntries = scenarios[i];
            PLServicesGuard guard;
            *GameAddress<bool>(0x10deef0) = false;
            *GameAddress<float>(0x1049aa8) = 0.25f;
            *GameAddress<float>(0x1049aac) = 1.25f;
            origLoad();
            const bool la = *GameAddress<bool>(0x10deef0);
            const float sa = *GameAddress<float>(0x1049aa8);
            const float oa = *GameAddress<float>(0x1049aac);

            *GameAddress<bool>(0x10deef0) = false;
            *GameAddress<float>(0x1049aa8) = 0.25f;
            *GameAddress<float>(0x1049aac) = 1.25f;
            cTSUserToolPlaceLotBase::LoadLotPlopTunables();
            const bool lb = *GameAddress<bool>(0x10deef0);
            const float sb = *GameAddress<float>(0x1049aa8);
            const float ob = *GameAddress<float>(0x1049aac);

            ++ctx.cases;
            if (la != lb || std::memcmp(&sa, &sb, 4) != 0 || std::memcmp(&oa, &ob, 4) != 0)
                ctx.Fail("LoadLotPlopTunables mismatch (scenario=%zu la=%d lb=%d sa=%f sb=%f oa=%f ob=%f)", i, la, lb,
                         sa, sb, oa, ob);
        }
    }
}
