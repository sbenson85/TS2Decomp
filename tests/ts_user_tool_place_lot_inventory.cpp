// Differential tests for Lane 261221aj:
//   - cTSUserToolPlaceLotFromInventory (src/ts/cTSUserToolPlaceLotFromInventory.{h,cpp},
//     vtable 0xdeb0d4 +0 [44 slots], 0xdeb188 +0xe8 [9 slots], 0x12c B):
//     ctor 0x6ac8b8, Create 0x6acb51, dtor 0x6ac931, vf16 0x6ac9ab,
//     folded QI 0x6ac530 (unhooked; tested through vtable against 0x6ac530),
//     folded Release stub 0x6ac743 (0x60e708, unhooked),
//     folded +0xe8 adjustor thunks 0x6ac55d / 0x6abf81 / 0x6ac748 / 0x6ace3e / 0x6ad58e / 0x6ad51f (unhooked),
//     vf4 0x6acca9, vf5 0x6ad52a, vf10 0x6acefa, vf13 0x6ad172, vf15 0x6acb86,
//     vf29 0x6acf71, vf30 0x6ad047, vf31 0x6acfeb, vf32 0x6acf99,
//     vf232_5 0x6ad4e0, vf232_6 0x6ad49d (via thunk 0x6ad51f), vf232_7 0x6ace49, vf232_8 0x6ad1ab,
//     CreatePreviewLot 0x6ac9cd, GenerateUniqueLotName 0x6acb8c, ComputePlacementRect 0x6acc2a,
//     PlaceInventoryLot 0x6ad1e1, RemovePreviewLot 0x6ad470, UpdatePlacementPreview 0x6ad599.
//
// Narrowings (docs/verification.md):
//   - ctor (0x6ac8b8) / Create (0x6acb51): unwritten fields (+0xf0..+0x103, +0x108..+0x10f, +0x11c..+0x11f) are
//     excluded from ctor byte comparison; initialized fields, vtables, and AllocationCounter::Blocks() are checked.
//   - vf10 (0x6acefa): bool byte a2 tested with 0, 1, 0x100, 0x101.
//   - ComputePlacementRect / CanPlaceNewLot / UpdatePlacementPreview: rotations tested in valid range 0..3.
//   - PlaceInventoryLot (0x6ad1e1): baseLotInfo->GetLotType() is read once by our switch/check vs up to 4 times by the
//     original's chained ifs; GetLotType is a pure getter so its read count is excluded from event logs.
#include "difftest.h"
#include "gz/cDraw2D.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSPlaceNewLot.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ts/cTSUserToolPlaceLotFromInventory.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <tuple>
#include <vector>
#include <windows.h>

namespace {

using difftest::AllocationCounter;

const cTSUserToolPlaceLotFromInventory &PlaceInvProbe()
{
    const bool savedBase = ts2_rva_10deef0;
    ts2_rva_10deef0 = true;
    static const cTSUserToolPlaceLotFromInventory probe;
    ts2_rva_10deef0 = savedBase;
    return probe;
}

const void *PlaceInvOwnVTable0()
{
    const void *vt = nullptr;
    std::memcpy(&vt, &PlaceInvProbe(), sizeof(vt));
    return vt;
}

const void *PlaceInvOwnVTable232()
{
    const auto *iface = static_cast<const cITSPlaceNewLot *>(&PlaceInvProbe());
    const void *vt = nullptr;
    std::memcpy(&vt, iface, sizeof(vt));
    return vt;
}

const vtpair::Entry kLaneVtPairs[] = {
    {"cTSUserToolPlaceLotFromInventory", cTSUserToolPlaceLotFromInventory::kVTable, &PlaceInvOwnVTable0},
    {"cTSUserToolPlaceLotFromInventory_232", cTSUserToolPlaceLotFromInventory::kPlaceNewVTable,
     &PlaceInvOwnVTable232},
};
REGISTER_VT_PAIRS(kLaneVtPairs);

uint32_t Bits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    return u;
}

using Ev = std::array<uint32_t, 8>;
std::vector<Ev> gEvents;
std::vector<Ev> gRefEvents;
std::vector<std::string> gStrEvents;

struct TaggedFake {
    void **vt;
    uint32_t tag;
};

void *gGlobalsVT[32];
void *gHoodVT[64];
void *gTerrainVT[48];
void *gOccMgrVT[24];
void *gOccVT[20];
void *gRoadOccVT[20];
void *gRoadVT[24];
void *gProdVT[16];
void *gLotVT[48];
void *gBaseLotVT[44];
void *gCatVT[24];
void *gEntryVT[20];
void *gFamVT[48];
void *gWinVT[64];
void *gMsgSrvVT[12];
void *gMsgVT[40];
void *gSceneMgrVT[16];
void *gTerrainFxVT[24];
void *gFwVT[8];
void *gComVT[8];
void *gDirVT[16];
void *gStateSvcVT[44];
void *gUISvcMgrVT[16];
void *gUISvc2VT[20];
void *gDlgVT[12];
void *gParamArgVT[64];
void *gHLVT[4];

TaggedFake gGlobalsObj{gGlobalsVT, 1};
TaggedFake gHoodObj{gHoodVT, 2};
TaggedFake gTerrainObj{gTerrainVT, 3};
TaggedFake gOccMgrObj{gOccMgrVT, 4};
TaggedFake gWinObj{gWinVT, 5};
TaggedFake gMsgSrvObj{gMsgSrvVT, 6};
TaggedFake gMsgObj{gMsgVT, 24};
TaggedFake gSceneMgrObj{gSceneMgrVT, 7};
TaggedFake gTerrainFxObj{gTerrainFxVT, 8};
TaggedFake gFwObj{gFwVT, 90};
TaggedFake gComObj{gComVT, 91};
TaggedFake gDirObj{gDirVT, 92};
TaggedFake gStateSvcObj{gStateSvcVT, 9};
TaggedFake gUISvcMgrObj{gUISvcMgrVT, 10};
TaggedFake gUISvc2Obj{gUISvc2VT, 11};
TaggedFake gDlgObj{gDlgVT, 12};
TaggedFake gParamArgObj{gParamArgVT, 13};
TaggedFake gCatObj{gCatVT, 14};
TaggedFake gEntryObj{gEntryVT, 15};
TaggedFake gBaseLotObj{gBaseLotVT, 16};
TaggedFake gClonedBaseObj{gBaseLotVT, 17};
TaggedFake gPreviewLotObj{gLotVT, 18};
TaggedFake gPlacedLotObj{gLotVT, 19};
TaggedFake gFamObj{gFamVT, 20};
TaggedFake gOccObj{gOccVT, 21};
TaggedFake gRoadOccObj{gRoadOccVT, 25};
TaggedFake gRoadObj{gRoadVT, 26};
TaggedFake gProdObj{gProdVT, 22};
TaggedFake gHLObj{gHLVT, 23};

// Configurable fake state
bool gGlobalsNull = false;
bool gHoodNull = false;
bool gCatNull = false;
bool gEntryNull = false;
bool gEntryHasFamily = false;
bool gBaseLotNull = false;
bool gPlaceLotTempOk = true;
bool gPlaceLotFinalOk = true;
bool gPlaceLotGiveFamily = false;
bool gCanPlaceOk = true;
bool gGenNameOk = true;
bool gDlgConfirmOk = true;
bool gHasBeachFlag = false;
bool gUnderWater = false;
bool gOccHasOverlap = false;
bool gOccHasRoad = false;
int32_t gRoadOccRect[4] = {10, 12, 11, 17};
int32_t gLotW = 3;
int32_t gLotD = 5;
uint32_t gBaseRot = 1u;
uint32_t gBaseLotType = 0u;
bool gBaseRoads[4] = {true, false, false, false};
int32_t gPreviewLotNum = 42;
int32_t gPlacedLotNum = 77;
std::string gParamStr = "3;1";
cRZString gBaseName("InvLot");
cRZString gDlgOutName("ConfirmedLot");
int32_t gCollideCount = 0;
int32_t gFindLotCalls = 0;
float gWaterLevel = 10.0f;
float gDefaultHeight = 20.0f;
std::vector<uint8_t> gTypeWeights;
std::string gTypeAltName = "Desert";
int32_t gEdgeStripRect[4] = {1, 2, 3, 4};

uint32_t gMsgTypeIn = 0;
int32_t gMsgData1In = 0;

void ResetFakes()
{
    gEvents.clear();
    gRefEvents.clear();
    gStrEvents.clear();
    gGlobalsNull = false;
    gHoodNull = false;
    gCatNull = false;
    gEntryNull = false;
    gEntryHasFamily = false;
    gBaseLotNull = false;
    gPlaceLotTempOk = true;
    gPlaceLotFinalOk = true;
    gPlaceLotGiveFamily = false;
    gCanPlaceOk = true;
    gGenNameOk = true;
    gDlgConfirmOk = true;
    gHasBeachFlag = false;
    gUnderWater = false;
    gOccHasOverlap = false;
    gOccHasRoad = false;
    gRoadOccRect[0] = 10; gRoadOccRect[1] = 12; gRoadOccRect[2] = 11; gRoadOccRect[3] = 17;
    gLotW = 3;
    gLotD = 5;
    gBaseRot = 1u;
    gBaseLotType = 0u;
    gBaseRoads[0] = true;
    gBaseRoads[1] = false;
    gBaseRoads[2] = false;
    gBaseRoads[3] = false;
    gPreviewLotNum = 42;
    gPlacedLotNum = 77;
    gParamStr = "3;1";
    gBaseName.mString = "InvLot";
    gDlgOutName.mString = "ConfirmedLot";
    gCollideCount = 0;
    gFindLotCalls = 0;
    gWaterLevel = 10.0f;
    gDefaultHeight = 20.0f;
    gTypeWeights.clear();
    gTypeAltName = "Desert";
    gEdgeStripRect[0] = 1;
    gEdgeStripRect[1] = 2;
    gEdgeStripRect[2] = 3;
    gEdgeStripRect[3] = 4;
    gMsgTypeIn = 0;
    gMsgData1In = 0;
}

// ---- Fake callbacks ---------------------------------------------------------------------------------------------

void __fastcall FAddRef(TaggedFake *s, void *) { gRefEvents.push_back({1, s->tag}); }
uint32_t __fastcall FRelease(TaggedFake *s, void *)
{
    gRefEvents.push_back({2, s->tag});
    return 0;
}

void *__fastcall FGlobHood(TaggedFake *, void *) { return gHoodNull ? nullptr : &gHoodObj; }
void *__fastcall FGlobTerrain(TaggedFake *, void *) { return &gTerrainObj; }
void *__fastcall FGlobOccMgr(TaggedFake *, void *) { return &gOccMgrObj; }
void *__fastcall FGlobLotCatalog(TaggedFake *, void *) { return gCatNull ? nullptr : &gCatObj; }

float __fastcall FHoodCellSize(TaggedFake *, void *) { return 10.0f; }
uint32_t __fastcall FHoodWidth(TaggedFake *, void *) { return 128u; }
uint32_t __fastcall FHoodHeight(TaggedFake *, void *) { return 96u; }
void *__fastcall FHoodFindByName(TaggedFake *, void *, const cIGZString *name)
{
    const char *txt = name ? name->Data() : "";
    gStrEvents.push_back(std::string("find:") + txt);
    const int32_t idx = gFindLotCalls++;
    return (idx < gCollideCount) ? &gPlacedLotObj : nullptr;
}
void *__fastcall FHoodFindOverlap(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({11, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
    return nullptr;
}
void __fastcall FHoodCollectOverlap(TaggedFake *, void *, const int32_t *rect, void *)
{
    gEvents.push_back({14, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
}
uint8_t __fastcall FHoodAddLot(TaggedFake *, void *, void *lot)
{
    gEvents.push_back({12, lot ? static_cast<TaggedFake *>(lot)->tag : 0u});
    return 1;
}
uint8_t __fastcall FHoodRemoveLot(TaggedFake *, void *, int32_t lotNum)
{
    gEvents.push_back({13, static_cast<uint32_t>(lotNum)});
    return 1;
}

void __fastcall FTerrainSetHeight(TaggedFake *, void *, uint32_t x, uint32_t y, float h, bool notify)
{
    gEvents.push_back({20, x, y, Bits(h), notify ? 1u : 0u});
}
float __fastcall FTerrainGetHeight(TaggedFake *, void *, int32_t, int32_t) { return gDefaultHeight; }
float __fastcall FTerrainGetWaterLevel(TaggedFake *, void *) { return gWaterLevel; }
void __fastcall FTerrainGetRectTypeWeights(TaggedFake *, void *, const uint32_t *r,
                                           std::vector<uint8_t, GZServiceAllocator<uint8_t>> *out, uint32_t count)
{
    gEvents.push_back({21, r[0], r[1], r[2], r[3], count});
    if (out != nullptr) {
        out->clear();
        for (uint8_t b : gTypeWeights) out->push_back(b);
    }
}
bool __fastcall FTerrainGetTypeAltName(TaggedFake *, void *, uint8_t id, cRZString *out)
{
    gEvents.push_back({22, id});
    if (out != nullptr) out->mString = gTypeAltName;
    return true;
}
void __fastcall FTerrainSlopeRect(TaggedFake *, void *, const int32_t *r, float angle, int32_t passes, float strength,
                                  uint32_t lockLots)
{
    gEvents.push_back({23, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3]),
                       Bits(angle), static_cast<uint32_t>(passes), Bits(strength) ^ lockLots});
}
bool __fastcall FTerrainUnderWater(TaggedFake *, void *, uint32_t, uint32_t) { return gUnderWater; }

bool __fastcall FOccMgrCollect(TaggedFake *, void *, const int32_t *rect, uint8_t mask, ServiceRefVector *out)
{
    gEvents.push_back({30, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), mask});
    if (out != nullptr) out->ReleaseAndFree();
    if (mask == 2u && gOccHasRoad) {
        if (out != nullptr) out->PushBack(&gRoadOccObj);
        return true;
    }
    if (mask == 0xfu && gOccHasOverlap) {
        if (out != nullptr) out->PushBack(&gOccObj);
        return true;
    }
    return false;
}
void __fastcall FOccMgrSnapRoads(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({31, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
}
void __fastcall FOccMgrRemove(TaggedFake *, void *, cIGZUnknown *occ)
{
    gEvents.push_back({32, occ ? reinterpret_cast<TaggedFake *>(occ)->tag : 0u});
}
void __fastcall FOccGetRect(TaggedFake *s, void *, int32_t *out)
{
    if (s->tag == gRoadOccObj.tag) {
        std::memcpy(out, gRoadOccRect, sizeof(gRoadOccRect));
        return;
    }
    out[0] = 1; out[1] = 1; out[2] = 2; out[3] = 2;
}
bool __fastcall FRoadOccQI(TaggedFake *, void *, uint32_t iid, void **out)
{
    if (iid == 0xabd4c3f4u) {
        *out = &gRoadObj;
        return true;
    }
    *out = nullptr;
    return false;
}
bool __fastcall FRoadHasConn(TaggedFake *, void *, uint32_t) { return true; }
bool __fastcall FOccIntersect(TaggedFake *s, void *, const float *, const float *)
{
    gEvents.push_back({33, s->tag});
    return true;
}
void *__fastcall FOccGetProd(TaggedFake *, void *) { return &gProdObj; }
bool __fastcall FOccFlag(TaggedFake *, void *) { return false; }
bool __fastcall FProdGetFlag(TaggedFake *, void *) { return true; }

void __fastcall FLotSetBase(TaggedFake *s, void *, void *base)
{
    gEvents.push_back({40, s->tag, base ? static_cast<TaggedFake *>(base)->tag : 0u});
}
void *__fastcall FLotGetBase(TaggedFake *s, void *)
{
    return (s->tag == gPreviewLotObj.tag) ? &gClonedBaseObj : &gBaseLotObj;
}
void __fastcall FLotSetOrigin(TaggedFake *s, void *, int32_t x, int32_t y)
{
    gEvents.push_back({41, s->tag, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
}
void __fastcall FLotGetEdgeStrip(TaggedFake *, void *, int32_t *out)
{
    std::memcpy(out, gEdgeStripRect, sizeof(gEdgeStripRect));
}
void __fastcall FLotSetElev(TaggedFake *s, void *, float h)
{
    gEvents.push_back({42, s->tag, Bits(h)});
}
int32_t __fastcall FLotGetNumber(TaggedFake *s, void *)
{
    return (s->tag == gPreviewLotObj.tag) ? gPreviewLotNum : gPlacedLotNum;
}
void __fastcall FLotSetRot(TaggedFake *s, void *, uint8_t rot)
{
    gEvents.push_back({43, s->tag, rot});
}
void __fastcall FLotSetDesc(TaggedFake *s, void *, const cIGZString *desc)
{
    gStrEvents.push_back(std::string("desc:") + std::to_string(s->tag) + ":" + (desc ? desc->Data() : ""));
}

void *__fastcall FBaseClone(TaggedFake *s, void *)
{
    gEvents.push_back({50, s->tag});
    return &gClonedBaseObj;
}
void __fastcall FBaseGetSize(TaggedFake *, void *, int32_t *w, int32_t *d)
{
    *w = gLotW;
    *d = gLotD;
}
uint32_t __fastcall FBaseGetLotType(TaggedFake *, void *) { return gBaseLotType; }
uint32_t __fastcall FBaseGetRot(TaggedFake *, void *) { return gBaseRot; }
float __fastcall FBaseGetRoadHeight(TaggedFake *, void *) { return gDefaultHeight; }
bool __fastcall FBaseHasRoad(TaggedFake *, void *, uint32_t side)
{
    return (side < 4u) ? gBaseRoads[side] : false;
}
bool __fastcall FBaseGetHeights(TaggedFake *, void *, LotHeightVector *out)
{
    if (out != nullptr) {
        out->assign(static_cast<size_t>((gLotW + 1) * (gLotD + 1)), 0.0f);
    }
    return true;
}
void __fastcall FBaseSetName(TaggedFake *s, void *, const cIGZString *name)
{
    gStrEvents.push_back(std::string("name:") + std::to_string(s->tag) + ":" + (name ? name->Data() : ""));
}
cIGZString *__fastcall FBaseGetName(TaggedFake *, void *) { return &gBaseName; }
void __fastcall FBaseMarkChanged(TaggedFake *s, void *, uint32_t bits)
{
    gEvents.push_back({51, s->tag, bits});
}
void __fastcall FBaseClearFlags(TaggedFake *s, void *, uint32_t bits)
{
    gEvents.push_back({52, s->tag, bits});
}
bool __fastcall FBaseHasFlags(TaggedFake *, void *, uint32_t bits)
{
    return (bits & 0x80u) != 0 && gHasBeachFlag;
}

bool __fastcall FCatPlaceLot(TaggedFake *, void *, bool secondList, bool keepListed, uint32_t index, bool temporary,
                             void **outLot, void **outFamily)
{
    gEvents.push_back({60, secondList ? 1u : 0u, keepListed ? 1u : 0u, index, temporary ? 1u : 0u});
    if (temporary) {
        if (!gPlaceLotTempOk) return false;
        *outLot = &gPreviewLotObj;
        *outFamily = gPlaceLotGiveFamily ? &gFamObj : nullptr;
        return true;
    }
    if (!gPlaceLotFinalOk) return false;
    *outLot = &gPlacedLotObj;
    *outFamily = gPlaceLotGiveFamily ? &gFamObj : nullptr;
    return true;
}
void *__fastcall FCatGetLot(TaggedFake *, void *, bool secondList, uint32_t index)
{
    gEvents.push_back({61, secondList ? 1u : 0u, index});
    return gEntryNull ? nullptr : &gEntryObj;
}

void *__fastcall FEntryGetBase(TaggedFake *, void *) { return gBaseLotNull ? nullptr : &gBaseLotObj; }
void *__fastcall FEntryGetFamily(TaggedFake *, void *) { return gEntryHasFamily ? &gFamObj : nullptr; }

void __fastcall FFamSetHomeLot(TaggedFake *, void *, uint32_t lot) { gEvents.push_back({70, lot}); }
void __fastcall FFamSetBizLot(TaggedFake *, void *, uint32_t lot) { gEvents.push_back({71, lot}); }

void __fastcall FWinSetCursor(TaggedFake *, void *, uint32_t id) { gEvents.push_back({80, id}); }
void __fastcall FWinSetCursorPrio(TaggedFake *, void *, uint32_t id, int32_t p)
{
    gEvents.push_back({81, id, static_cast<uint32_t>(p)});
}
void __fastcall FWinSetAccel(TaggedFake *, void *, uint32_t id)
{
    gEvents.push_back({82, id});
}
bool __fastcall FMsgSrvSend(TaggedFake *, void *, cIGZMessage2Standard *msg)
{
    gEvents.push_back({84, msg->GetType(), msg->GetData1(), msg->GetData2(), msg->GetData3()});
    return true;
}
bool __fastcall FMsgSrvPost(TaggedFake *, void *, cIGZMessage2Standard *msg, bool urgent)
{
    gEvents.push_back({85, msg->GetType(), msg->GetData1(), msg->GetData2(), msg->GetData3(), urgent ? 1u : 0u});
    return true;
}
uint32_t __fastcall FMsgType(TaggedFake *, void *) { return gMsgTypeIn; }
int32_t __fastcall FMsgData1(TaggedFake *, void *) { return gMsgData1In; }

void __fastcall FSceneMgrAdd(TaggedFake *, void *, void *node)
{
    gEvents.push_back({90, node ? static_cast<TaggedFake *>(node)->tag : 0u});
}
void __fastcall FSceneMgrRemove(TaggedFake *, void *, void *node)
{
    gEvents.push_back({91, node ? static_cast<TaggedFake *>(node)->tag : 0u});
}
bool __fastcall FTerrainFxBuildOutline(TaggedFake *, void *, const int32_t *r, float h, uint8_t edge,
                                       const cRZString *style, void **out)
{
    gEvents.push_back({92, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3]), Bits(h), edge});
    gStrEvents.push_back(std::string("hl:") + (style ? style->Data() : ""));
    *out = &gHLObj;
    return false;
}
void *__fastcall FFwGetService(TaggedFake *, void *, uint32_t id, uint32_t, void **out)
{
    if (id == 0x0bd09b0bu) {
        *out = &gUISvcMgrObj;
        return &gUISvcMgrObj;
    }
    *out = nullptr;
    return nullptr;
}
void *__fastcall FDirGetCom(TaggedFake *, void *) { return &gComObj; }
bool __fastcall FComGetClass(TaggedFake *, void *, uint32_t, uint32_t, void **out)
{
    *out = nullptr;
    return false;
}
void *__fastcall FComGetFw(TaggedFake *, void *) { return &gFwObj; }
void *__fastcall FStateGetSceneMgr(TaggedFake *, void *) { return &gSceneMgrObj; }
void *__fastcall FStateGetTerrain(TaggedFake *, void *) { return &gTerrainFxObj; }

void *__fastcall FUISvcMgrGetSvc2(TaggedFake *, void *) { return &gUISvc2Obj; }
void *__fastcall FUISvc2GetDlg(TaggedFake *, void *) { return &gDlgObj; }
void __fastcall FDlgSetDefaultName(TaggedFake *, void *, const cIGZString *name)
{
    gStrEvents.push_back(std::string("dlg_def:") + (name ? name->Data() : ""));
}
bool __fastcall FDlgShowConfirm(TaggedFake *, void *)
{
    gEvents.push_back({95});
    return gDlgConfirmOk;
}
void __fastcall FDlgGetLotName(TaggedFake *, void *, cIGZString *out)
{
    if (out != nullptr) out->Copy(gDlgOutName);
}

void __fastcall FParamGetString(TaggedFake *, void *, cRZString *out, uint32_t a1, uint32_t a2)
{
    gEvents.push_back({98, a1, a2});
    if (out != nullptr) out->mString = gParamStr;
}

bool __fastcall FStubCanPlace(void *, void *)
{
    gEvents.push_back({99});
    return gCanPlaceOk;
}

void InitFakes()
{
    auto fillAddRel = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[1] = reinterpret_cast<void *>(&FAddRef);
        vt[2] = reinterpret_cast<void *>(&FRelease);
    };
    fillAddRel(gGlobalsVT, 32);
    fillAddRel(gHoodVT, 64);
    fillAddRel(gTerrainVT, 48);
    fillAddRel(gOccMgrVT, 24);
    fillAddRel(gOccVT, 20);
    fillAddRel(gRoadOccVT, 20);
    fillAddRel(gRoadVT, 24);
    fillAddRel(gProdVT, 16);
    fillAddRel(gLotVT, 48);
    fillAddRel(gBaseLotVT, 44);
    fillAddRel(gCatVT, 24);
    fillAddRel(gEntryVT, 20);
    fillAddRel(gFamVT, 48);
    fillAddRel(gWinVT, 64);
    fillAddRel(gMsgSrvVT, 12);
    fillAddRel(gMsgVT, 40);
    fillAddRel(gSceneMgrVT, 16);
    fillAddRel(gTerrainFxVT, 24);
    fillAddRel(gFwVT, 8);
    fillAddRel(gComVT, 8);
    fillAddRel(gDirVT, 16);
    fillAddRel(gStateSvcVT, 44);
    fillAddRel(gUISvcMgrVT, 16);
    fillAddRel(gUISvc2VT, 20);
    fillAddRel(gDlgVT, 12);
    fillAddRel(gParamArgVT, 64);
    fillAddRel(gHLVT, 4);

    gGlobalsVT[6] = reinterpret_cast<void *>(&FGlobHood);
    gGlobalsVT[11] = reinterpret_cast<void *>(&FGlobTerrain);
    gGlobalsVT[12] = reinterpret_cast<void *>(&FGlobOccMgr);
    gGlobalsVT[14] = reinterpret_cast<void *>(&FGlobLotCatalog);

    gHoodVT[50] = reinterpret_cast<void *>(&FHoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&FHoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&FHoodHeight);
    gHoodVT[56] = reinterpret_cast<void *>(&FHoodFindByName);
    gHoodVT[59] = reinterpret_cast<void *>(&FHoodFindOverlap);
    gHoodVT[60] = reinterpret_cast<void *>(&FHoodCollectOverlap);
    gHoodVT[61] = reinterpret_cast<void *>(&FHoodAddLot);
    gHoodVT[62] = reinterpret_cast<void *>(&FHoodRemoveLot);

    gTerrainVT[8] = reinterpret_cast<void *>(&FTerrainSetHeight);
    gTerrainVT[10] = reinterpret_cast<void *>(&FTerrainGetHeight);
    gTerrainVT[16] = reinterpret_cast<void *>(&FTerrainGetWaterLevel);
    gTerrainVT[28] = reinterpret_cast<void *>(&FTerrainGetRectTypeWeights);
    gTerrainVT[32] = reinterpret_cast<void *>(&FTerrainGetTypeAltName);
    gTerrainVT[35] = reinterpret_cast<void *>(&FTerrainSlopeRect);
    gTerrainVT[37] = reinterpret_cast<void *>(&FTerrainUnderWater);

    gOccMgrVT[7] = reinterpret_cast<void *>(&FOccMgrRemove);
    gOccMgrVT[10] = reinterpret_cast<void *>(&FOccMgrCollect);
    gOccMgrVT[20] = reinterpret_cast<void *>(&FOccMgrSnapRoads);
    gOccVT[8] = reinterpret_cast<void *>(&FOccGetRect);
    gOccVT[9] = reinterpret_cast<void *>(&FOccIntersect);
    gOccVT[12] = reinterpret_cast<void *>(&FOccGetProd);
    gOccVT[13] = reinterpret_cast<void *>(&FOccFlag);
    gRoadOccVT[0] = reinterpret_cast<void *>(&FRoadOccQI);
    gRoadOccVT[8] = reinterpret_cast<void *>(&FOccGetRect);
    gRoadOccVT[9] = reinterpret_cast<void *>(&FOccIntersect);
    gRoadOccVT[12] = reinterpret_cast<void *>(&FOccGetProd);
    gRoadOccVT[13] = reinterpret_cast<void *>(&FOccFlag);
    gRoadVT[18] = reinterpret_cast<void *>(&FRoadHasConn);
    gProdVT[10] = reinterpret_cast<void *>(&FProdGetFlag);

    gLotVT[3] = reinterpret_cast<void *>(&FLotSetBase);
    gLotVT[4] = reinterpret_cast<void *>(&FLotGetBase);
    gLotVT[9] = reinterpret_cast<void *>(&FLotSetOrigin);
    gLotVT[14] = reinterpret_cast<void *>(&FLotGetEdgeStrip);
    gLotVT[15] = reinterpret_cast<void *>(&FLotSetElev);
    gLotVT[18] = reinterpret_cast<void *>(&FLotGetNumber);
    gLotVT[21] = reinterpret_cast<void *>(&FLotSetRot);
    gLotVT[27] = reinterpret_cast<void *>(&FLotSetDesc);

    gBaseLotVT[3] = reinterpret_cast<void *>(&FBaseClone);
    gBaseLotVT[5] = reinterpret_cast<void *>(&FBaseGetSize);
    gBaseLotVT[8] = reinterpret_cast<void *>(&FBaseGetLotType);
    gBaseLotVT[10] = reinterpret_cast<void *>(&FBaseGetRot);
    gBaseLotVT[12] = reinterpret_cast<void *>(&FBaseGetRoadHeight);
    gBaseLotVT[14] = reinterpret_cast<void *>(&FBaseHasRoad);
    gBaseLotVT[16] = reinterpret_cast<void *>(&FBaseGetHeights);
    gBaseLotVT[17] = reinterpret_cast<void *>(&FBaseSetName);
    gBaseLotVT[19] = reinterpret_cast<void *>(&FBaseGetName);
    gBaseLotVT[22] = reinterpret_cast<void *>(&FBaseMarkChanged);
    gBaseLotVT[23] = reinterpret_cast<void *>(&FBaseClearFlags);
    gBaseLotVT[24] = reinterpret_cast<void *>(&FBaseHasFlags);

    gCatVT[7] = reinterpret_cast<void *>(&FCatPlaceLot);
    gCatVT[9] = reinterpret_cast<void *>(&FCatGetLot);
    gEntryVT[11] = reinterpret_cast<void *>(&FEntryGetBase);
    gEntryVT[12] = reinterpret_cast<void *>(&FEntryGetFamily);
    gFamVT[43] = reinterpret_cast<void *>(&FFamSetHomeLot);
    gFamVT[45] = reinterpret_cast<void *>(&FFamSetBizLot);

    gWinVT[17] = reinterpret_cast<void *>(&FWinSetCursor);
    gWinVT[18] = reinterpret_cast<void *>(&FWinSetCursorPrio);
    gWinVT[46] = reinterpret_cast<void *>(&FWinSetAccel);
    gMsgSrvVT[3] = reinterpret_cast<void *>(&FMsgSrvSend);
    gMsgSrvVT[4] = reinterpret_cast<void *>(&FMsgSrvPost);
    gMsgVT[4] = reinterpret_cast<void *>(&FMsgType);
    gMsgVT[9] = reinterpret_cast<void *>(&FMsgData1);

    gSceneMgrVT[7] = reinterpret_cast<void *>(&FSceneMgrAdd);
    gSceneMgrVT[9] = reinterpret_cast<void *>(&FSceneMgrRemove);
    gTerrainFxVT[13] = reinterpret_cast<void *>(&FTerrainFxBuildOutline);
    gFwVT[5] = reinterpret_cast<void *>(&FFwGetService);
    gDirVT[3] = reinterpret_cast<void *>(&FComGetClass);
    gDirVT[12] = reinterpret_cast<void *>(&FDirGetCom);
    gComVT[3] = reinterpret_cast<void *>(&FComGetClass);
    gComVT[4] = reinterpret_cast<void *>(&FComGetFw);
    gStateSvcVT[33] = reinterpret_cast<void *>(&FStateGetSceneMgr);
    gStateSvcVT[40] = reinterpret_cast<void *>(&FStateGetTerrain);

    gUISvcMgrVT[5] = reinterpret_cast<void *>(&FUISvcMgrGetSvc2);
    gUISvc2VT[12] = reinterpret_cast<void *>(&FUISvc2GetDlg);
    gDlgVT[4] = reinterpret_cast<void *>(&FDlgSetDefaultName);
    gDlgVT[5] = reinterpret_cast<void *>(&FDlgShowConfirm);
    gDlgVT[6] = reinterpret_cast<void *>(&FDlgGetLotName);
    gParamArgVT[56] = reinterpret_cast<void *>(&FParamGetString);
}

struct ScopedEnv {
    difftest::Context &mCtx;
    void *savedGlobals, *savedMsgSrv, *savedSceneMgr, *savedStateSvc, *savedFw, *savedUIMgr;
    bool savedBaseLoaded;
    uint8_t savedPlaceStrs[0x80];
    uint8_t savedDir[0x64];
    int savedDirGuard;
    svcfx::AllocatorScope allocator;

    explicit ScopedEnv(difftest::Context &ctx)
        : mCtx(ctx),
          savedGlobals(*ctx.image.At<void *>(0x10cc288)),
          savedMsgSrv(*ctx.image.At<void *>(0x10f519c)),
          savedSceneMgr(*ctx.image.At<void *>(0x10cc460)),
          savedStateSvc(*ctx.image.At<void *>(0x10cc458)),
          savedFw(*ctx.image.At<void *>(0x10c9378)),
          savedUIMgr(*ctx.image.At<void *>(0x10cc2a0)),
          savedBaseLoaded(ts2_rva_10deef0)
    {
        InitFakes();
        ResetFakes();
        gEvents.reserve(2048);
        gRefEvents.reserve(256);
        gStrEvents.reserve(128);
        std::memcpy(savedPlaceStrs, mCtx.image.At<void>(0x10deefc), sizeof(savedPlaceStrs));
        new (mCtx.image.At<cRZString>(0x10deefc)) cRZString("housePlacementOKHighlight");
        new (mCtx.image.At<cRZString>(0x10def1c)) cRZString("housePlacementNotOKHighlight");
        new (mCtx.image.At<cRZString>(0x10def3c)) cRZString("roadIndicatorOK");
        new (mCtx.image.At<cRZString>(0x10def5c)) cRZString("roadIndicatorNotOK");
        std::memcpy(savedDir, mCtx.image.At<void>(0x10c9390), sizeof(savedDir));
        savedDirGuard = *mCtx.image.At<int>(0x10c93f4);
        *mCtx.image.At<int>(0x10c93f4) = 1;
        std::memcpy(mCtx.image.At<void>(0x10c9390), &gDirObj, sizeof(void *));
        *mCtx.image.At<void *>(0x10cc288) = &gGlobalsObj;
        *mCtx.image.At<void *>(0x10f519c) = &gMsgSrvObj;
        *mCtx.image.At<void *>(0x10cc460) = &gSceneMgrObj;
        *mCtx.image.At<void *>(0x10cc458) = &gStateSvcObj;
        *mCtx.image.At<void *>(0x10c9378) = &gFwObj;
        *mCtx.image.At<void *>(0x10cc2a0) = &gUISvcMgrObj;
        ts2_rva_10deef0 = true;
    }
    ~ScopedEnv()
    {
        mCtx.image.At<cRZString>(0x10def5c)->~cRZString();
        mCtx.image.At<cRZString>(0x10def3c)->~cRZString();
        mCtx.image.At<cRZString>(0x10def1c)->~cRZString();
        mCtx.image.At<cRZString>(0x10deefc)->~cRZString();
        std::memcpy(mCtx.image.At<void>(0x10deefc), savedPlaceStrs, sizeof(savedPlaceStrs));
        *mCtx.image.At<void *>(0x10cc288) = savedGlobals;
        *mCtx.image.At<void *>(0x10f519c) = savedMsgSrv;
        *mCtx.image.At<void *>(0x10cc460) = savedSceneMgr;
        *mCtx.image.At<void *>(0x10cc458) = savedStateSvc;
        *mCtx.image.At<void *>(0x10c9378) = savedFw;
        *mCtx.image.At<void *>(0x10cc2a0) = savedUIMgr;
        ts2_rva_10deef0 = savedBaseLoaded;
        std::memcpy(mCtx.image.At<void>(0x10c9390), savedDir, sizeof(savedDir));
        *mCtx.image.At<int>(0x10c93f4) = savedDirGuard;
    }
};

struct Snapshot {
    uint32_t ret;
    std::vector<Ev> events;
    std::vector<Ev> refs;
    std::vector<std::string> strs;
    int32_t allocDelta;
    bool operator==(const Snapshot &o) const
    {
        return ret == o.ret && events == o.events && refs == o.refs && strs == o.strs && allocDelta == o.allocDelta;
    }
};

struct ScopedVTPatch {
    void **vt = nullptr;
    std::vector<std::pair<size_t, void *>> saved;
    explicit ScopedVTPatch(void *obj) { std::memcpy(&vt, obj, sizeof(vt)); }
    void Patch(size_t slot, void *fn)
    {
        DWORD oldProt = 0;
        VirtualProtect(&vt[slot], sizeof(void *), PAGE_READWRITE, &oldProt);
        saved.push_back({slot, vt[slot]});
        vt[slot] = fn;
        VirtualProtect(&vt[slot], sizeof(void *), oldProt, &oldProt);
    }
    ~ScopedVTPatch()
    {
        for (auto it = saved.rbegin(); it != saved.rend(); ++it) {
            DWORD oldProt = 0;
            VirtualProtect(&vt[it->first], sizeof(void *), PAGE_READWRITE, &oldProt);
            vt[it->first] = it->second;
            VirtualProtect(&vt[it->first], sizeof(void *), oldProt, &oldProt);
        }
    }
};

void PopulatePlaceInv(cTSUserToolPlaceLotFromInventory *t, bool init = true, bool withRefs = true)
{
    t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
    t->mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
    t->mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
    t->mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
    t->mTerrainFx = reinterpret_cast<cIGZUnknown *>(&gTerrainFxObj);
    t->mMaxTileX = 99u;
    t->mMaxTileY = 99u;
    t->mVertexWidth = 100u;
    t->mVertexHeight = 100u;
    t->mTileSize = 10.0f;
    t->mPlaceWidth = 100;
    t->mPlaceHeight = 100;
    t->mPlaceMaxTileX = 99;
    t->mPlaceMaxTileY = 99;
    t->mPlaceTerrainCellSize = 10.0f;
    t->mPlaceLotInitialized = init;
    t->mPlaceInvInitialized = init;
    t->mTileX = 10;
    t->mTileY = 12;
    t->mLotWidth = 3;
    t->mLotDepth = 5;
    t->mCatalogIndex = 3u;
    t->mPlacementValid = false;
    t->mDragStartWorldXY[0] = 100.0f;
    t->mDragStartWorldXY[1] = 200.0f;
    t->mDraggingRotation = false;
    t->mPlacingDelayActive = false;
    t->mPlacingDelayTicks = 0;
    t->mPlacingLot = false;
    t->mPermanentList = false;
    t->mHasFamily = false;
    t->mRotation = 1;
    t->mBaseLotInfo = withRefs ? reinterpret_cast<cITSBaseLotInfo *>(&gBaseLotObj) : nullptr;
    t->mLotCatalog = withRefs ? reinterpret_cast<cITSLotCatalog *>(&gCatObj) : nullptr;
    t->mPreviewLot = withRefs ? reinterpret_cast<cITSLotInfo *>(&gPreviewLotObj) : nullptr;
}

void DetachRefs(cTSUserToolPlaceLotFromInventory *t)
{
    t->mSceneGraphWin = nullptr;
    t->mPlaceNeighborhood = nullptr;
    t->mPlaceTerrain = nullptr;
    t->mOccupantMgr = nullptr;
    t->mTerrainFx = nullptr;
    t->mBaseLotInfo = nullptr;
    t->mLotCatalog = nullptr;
    t->mPreviewLot = nullptr;
}

bool SameInitBytes(const uint8_t *a, const uint8_t *b)
{
    // Compare all bytes written by ctor (skip unwritten fields).
    auto eq = [&](size_t off, size_t len) { return std::memcmp(a + off, b + off, len) == 0; };
    return eq(offsetof(cTSUserToolPlaceLotFromInventory, mPlaceInvInitialized), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mPlacementValid), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mDraggingRotation), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mPlacingDelayActive), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mPlacingDelayTicks), 4) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mPlacingLot), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mPermanentList), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mHasFamily), 1) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mBaseLotInfo), 4) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mLotCatalog), 4) &&
           eq(offsetof(cTSUserToolPlaceLotFromInventory, mPreviewLot), 4);
}

} // namespace

// ---- Ctor / Create / Dtor / DeletingDtor / QueryInterface / vf15 ------------------------------------------------

DIFF_TEST(PlaceLotFromInventory_CtorCreateDtor, 0x6ac8b8)
{
    ScopedEnv env(ctx);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x6ac8b8);
    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x6acb51);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x6ac931);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6ac9ab);

    // 1. Ctor parity (from identical non-zero pattern) + direct dtor with initialized=false (member release order)
    for (int mode = 0; mode < 2; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            alignas(16) uint8_t buf[sizeof(cTSUserToolPlaceLotFromInventory)];
            std::memset(buf, 0x5a, sizeof(buf));
            AllocationCounter ac;
            const uint32_t before = static_cast<uint32_t>(ac.Blocks());
            if (isOrig) origCtor(buf);
            else new (buf) cTSUserToolPlaceLotFromInventory();
            const uint32_t afterCtor = static_cast<uint32_t>(ac.Blocks());
            auto *const t = reinterpret_cast<cTSUserToolPlaceLotFromInventory *>(buf);
            alignas(16) uint8_t snapBuf[sizeof(cTSUserToolPlaceLotFromInventory)];
            std::memcpy(snapBuf, buf, sizeof(snapBuf));
            if (mode == 1) {
                t->mPreviewLot = reinterpret_cast<cITSLotInfo *>(&gPreviewLotObj);
                t->mLotCatalog = reinterpret_cast<cITSLotCatalog *>(&gCatObj);
                t->mBaseLotInfo = reinterpret_cast<cITSBaseLotInfo *>(&gBaseLotObj);
            }
            if (isOrig) origDtor(buf);
            else t->~cTSUserToolPlaceLotFromInventory();
            const uint32_t afterDtor = static_cast<uint32_t>(ac.Blocks());
            return std::tuple<std::array<uint8_t, sizeof(buf)>, Snapshot>{
                *reinterpret_cast<std::array<uint8_t, sizeof(buf)> *>(snapBuf),
                Snapshot{afterCtor - before, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(afterDtor - before)}};
        };
        const auto rO = run(true);
        const auto rU = run(false);
        if (!SameInitBytes(std::get<0>(rO).data(), std::get<0>(rU).data()) || !(std::get<1>(rO) == std::get<1>(rU))) {
            ctx.Fail("Ctor/Dtor mismatch mode=%d refs=%zu/%zu alloc=%d/%d", mode, std::get<1>(rO).refs.size(),
                     std::get<1>(rU).refs.size(), std::get<1>(rO).allocDelta, std::get<1>(rU).allocDelta);
        }
        // Check vtable words on freshly constructed object
        const uint32_t vtO0 = *reinterpret_cast<const uint32_t *>(std::get<0>(rO).data());
        const uint32_t vtO232 = *reinterpret_cast<const uint32_t *>(std::get<0>(rO).data() + 0xe8);
        const uint32_t vtU0 = *reinterpret_cast<const uint32_t *>(std::get<0>(rU).data());
        const uint32_t vtU232 = *reinterpret_cast<const uint32_t *>(std::get<0>(rU).data() + 0xe8);
        if (vtO0 != ctx.image.Base() + cTSUserToolPlaceLotFromInventory::kVTable ||
            vtO232 != ctx.image.Base() + cTSUserToolPlaceLotFromInventory::kPlaceNewVTable ||
            vtU0 != reinterpret_cast<uintptr_t>(PlaceInvOwnVTable0()) ||
            vtU232 != reinterpret_cast<uintptr_t>(PlaceInvOwnVTable232())) {
            ctx.Fail("Ctor vtable mismatch vtO=(%x,%x) vtU=(%x,%x)", vtO0, vtO232, vtU0, vtU232);
        }
    }

    // 2. Direct dtor (0x6ac931) explicitly calls Shutdown() when mPlaceInvInitialized == true
    {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            alignas(16) uint8_t buf[sizeof(cTSUserToolPlaceLotFromInventory)];
            if (isOrig) origCtor(buf);
            else new (buf) cTSUserToolPlaceLotFromInventory();
            auto *const t = reinterpret_cast<cTSUserToolPlaceLotFromInventory *>(buf);
            PopulatePlaceInv(t, true, true);
            if (isOrig) origDtor(buf);
            else t->~cTSUserToolPlaceLotFromInventory();
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU) || sO.events.empty()) {
            ctx.Fail("Direct dtor Shutdown mismatch ev=%zu/%zu", sO.events.size(), sU.events.size());
        }
    }

    // 3. Create (0x6acb51) + DeletingDestructor (0x6ac9ab) for flags=0 and flags=1 + AllocationCounter::Blocks()
    for (uint32_t flags : {0u, 1u}) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            auto *const t = static_cast<cTSUserToolPlaceLotFromInventory *>(
                isOrig ? origCreate() : cTSUserToolPlaceLotFromInventory::Create());
            const int32_t afterCreate = static_cast<int32_t>(ac.Blocks());
            PopulatePlaceInv(t, true, true);
            if (isOrig) origDelDtor(t, flags);
            else cTSUserToolPlaceLotFromInventoryAdapters::DeletingDestructor(t, nullptr, flags);
            const int32_t afterDel = static_cast<int32_t>(ac.Blocks());
            if ((flags & 1u) == 0u) {
                if (isOrig) ctx.Original<void(__cdecl *)(void *)>(0x824624)(t);
                else ::operator delete(t, sizeof(cTSUserToolPlaceLotFromInventory));
            }
            const int32_t afterFree = static_cast<int32_t>(ac.Blocks());
            return Snapshot{static_cast<uint32_t>(afterCreate - before), gEvents, gRefEvents, gStrEvents,
                            (afterDel - before) * 100 + (afterFree - before)};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("Create/DelDtor mismatch flags=%u alloc=%d/%d ev=%zu/%zu", flags, sO.allocDelta, sU.allocDelta,
                     sO.events.size(), sU.events.size());
        }
    }
}

DIFF_TEST(PlaceLotFromInventory_QIAndClassId, 0x6acb86)
{
    ScopedEnv env(ctx);
    auto origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x6ac530);
    auto origId = ctx.Original<uint32_t(__thiscall *)(void *)>(0x6acb86);

    // QueryInterface on folded 0x6ac530 (unhooked; verified via our override).
    for (uint32_t iid : {cITSPlaceNewLot::kIid, cITSUserTool::kIid, cITSUserTool::kMessageTargetIid, 0x12345678u}) {
        ++ctx.cases;
        cTSUserToolPlaceLotFromInventory tool;
        tool.mRefCount = 1u;
        void *outO = reinterpret_cast<void *>(0xdeadbeefu);
        void *outU = reinterpret_cast<void *>(0xdeadbeefu);
        const uint32_t savedRef = tool.mRefCount;
        const bool okO = origQI(&tool, iid, &outO);
        const uint32_t refO = tool.mRefCount;
        tool.mRefCount = savedRef;
        const bool okU = tool.QueryInterface(iid, &outU);
        const uint32_t refU = tool.mRefCount;
        if (okO != okU || outO != outU || refO != refU) {
            ctx.Fail("QI mismatch iid=%x ok=%d/%d out=%p/%p ref=%u/%u", iid, okO, okU, outO, outU, refO, refU);
        }
    }
    ++ctx.cases;
    cTSUserToolPlaceLotFromInventory tool;
    if (origId(&tool) != tool.UnidentifiedSlot15()) {
        ctx.Fail("vf15 classId mismatch");
    }
}

// ---- Init (0x6acca9) & Shutdown (0x6ad52a) ----------------------------------------------------------------------

DIFF_TEST(PlaceLotFromInventory_InitShutdown, 0x6acca9)
{
    ScopedEnv env(ctx);
    auto origInit = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6acca9);
    auto origShut = ctx.Original<bool(__thiscall *)(void *)>(0x6ad52a);

    struct InitCase {
        uint32_t a1;
        bool globalsNull, catNull, entryNull, hasFam, baseNull;
        const char *param;
        int32_t w, d;
        bool tempOk;
    };
    const InitCase cases[] = {
        {0u, false, false, false, false, false, "0;0", 3, 5, true},
        {1u, false, true, false, false, false, "3;1", 3, 5, true},
        {1u, false, false, true, false, false, "3;0", 3, 5, true},
        {1u, false, false, false, true, true, "3;1", 3, 5, true},
        {1u, false, false, false, false, false, "4;0", 0, 0, true},
        {1u, false, false, false, true, false, ";;7;;1", 0, 4, true},
        {1u, false, false, false, false, false, "2;1", 3, 0, false},
        {1u, false, false, false, true, false, "5;1", 3, 5, true},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const auto &c = cases[i];
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gGlobalsNull = c.globalsNull;
            gCatNull = c.catNull;
            gEntryNull = c.entryNull;
            gEntryHasFamily = c.hasFam;
            gBaseLotNull = c.baseNull;
            gParamStr = c.param;
            gLotW = c.w;
            gLotD = c.d;
            gPlaceLotTempOk = c.tempOk;
            *ctx.image.At<void *>(0x10cc288) = gGlobalsNull ? nullptr : &gGlobalsObj;
            cTSUserToolPlaceLotFromInventory tool;
            const uint32_t a1 = c.a1 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gParamArgObj)) : 0u;
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            const bool ret = isOrig ? origInit(&tool, a1) : tool.Init(a1);
            const int32_t after = static_cast<int32_t>(ac.Blocks());
            Ev state{tool.mPlaceInvInitialized ? 1u : 0u, tool.mCatalogIndex, tool.mPermanentList ? 1u : 0u,
                     tool.mHasFamily ? 1u : 0u, static_cast<uint32_t>(tool.mLotWidth),
                     static_cast<uint32_t>(tool.mLotDepth), tool.mDraggingRotation ? 1u : 0u,
                     tool.mPreviewLot ? 1u : 0u};
            gEvents.push_back(state);
            gEvents.push_back({static_cast<uint32_t>(tool.mTileX), static_cast<uint32_t>(tool.mTileY),
                               static_cast<uint32_t>(tool.mRotation), tool.mLotToolDisabled ? 1u : 0u,
                               tool.mBaseLotInfo ? 1u : 0u, tool.mLotCatalog ? 1u : 0u, 0u, 0u});
            // Ensure clean detach
            *ctx.image.At<void *>(0x10cc288) = &gGlobalsObj;
            DetachRefs(&tool);
            return Snapshot{ret ? 1u : 0u, gEvents, gRefEvents, gStrEvents, after - before};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("Init mismatch case=%zu param=%s ev=%zu/%zu refs=%zu/%zu strs=%zu/%zu alloc=%d/%d", i, c.param,
                     sO.events.size(), sU.events.size(), sO.refs.size(), sU.refs.size(), sO.strs.size(),
                     sU.strs.size(), sO.allocDelta, sU.allocDelta);
        }
    }

    // Shutdown (0x6ad52a)
    for (int mode = 0; mode < 3; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, mode != 0, mode == 2);
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            const bool ret = isOrig ? origShut(&tool) : tool.Shutdown();
            const int32_t after = static_cast<int32_t>(ac.Blocks());
            gEvents.push_back({tool.mPlaceInvInitialized ? 1u : 0u, tool.mPlaceLotInitialized ? 1u : 0u,
                               tool.mLotToolDisabled ? 1u : 0u, tool.mPreviewLot ? 1u : 0u,
                               tool.mLotCatalog ? 1u : 0u, tool.mBaseLotInfo ? 1u : 0u, 0u, 0u});
            DetachRefs(&tool);
            return Snapshot{ret ? 1u : 0u, gEvents, gRefEvents, gStrEvents, after - before};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("Shutdown mismatch mode=%d ev=%zu/%zu refs=%zu/%zu", mode, sO.events.size(), sU.events.size(),
                     sO.refs.size(), sU.refs.size());
        }
    }
}

// ---- vf10 (0x6acefa), vf13 (0x6ad172), vf29 (0x6acf71), vf31 (0x6acfeb), vf32 (0x6acf99) ------------------------

DIFF_TEST(PlaceLotFromInventory_EventsAndInput, 0x6acefa)
{
    ScopedEnv env(ctx);
    auto orig10 = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x6acefa);
    auto orig13 = ctx.Original<void(__thiscall *)(void *)>(0x6ad172);
    auto orig29 = ctx.Original<void(__thiscall *)(void *, const float *)>(0x6acf71);
    auto orig31 = ctx.Original<void(__thiscall *)(void *, const float *)>(0x6acfeb);
    auto orig32 = ctx.Original<void(__thiscall *)(void *, const float *)>(0x6acf99);

    // vf10
    struct S10Case {
        uint32_t a1, a2, msgType;
        int32_t data1, startRot;
        bool hasPreview;
    };
    const S10Case s10Cases[] = {
        {0u, 1u, 0u, 0, 0, true},
        {0u, 0x101u, 0u, 0, 0, true},
        {0u, 0x100u, 0u, 0, 0, true},
        {1u, 0u, 0x11223344u, 0, 0, true},
        {1u, 0u, 0x8ca297e2u, 0, 0, true},
        {1u, 0u, 0xacb3a629u, 1, 1, false},
        {1u, 0u, 0xacb3a629u, 1, 3, true},
        {1u, 0u, 0xacb3a629u, 0, 0, true},
        {1u, 0u, 0xacb3a629u, -5, 2, true},
    };
    for (size_t i = 0; i < sizeof(s10Cases) / sizeof(s10Cases[0]); ++i) {
        const auto &c = s10Cases[i];
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gMsgTypeIn = c.msgType;
            gMsgData1In = c.data1;
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mRotation = c.startRot;
            if (!c.hasPreview) tool.mPreviewLot = nullptr;
            const uint32_t a1 = c.a1 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gMsgObj)) : 0u;
            const uint32_t ret = isOrig ? (orig10(&tool, a1, c.a2) & 0xffu) : tool.UnidentifiedSlot10(a1, c.a2);
            gEvents.push_back({static_cast<uint32_t>(tool.mRotation), tool.mCancelled ? 1u : 0u});
            DetachRefs(&tool);
            return Snapshot{ret, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("vf10 mismatch case=%zu ret=%u/%u", i, sO.ret, sU.ret);
        }
    }

    // vf13
    for (int active = 0; active < 2; ++active) {
        for (int ticks : {0, 1, 2, 3, 4}) {
            for (int hasWin = 0; hasWin < 2; ++hasWin) {
                ++ctx.cases;
                auto run = [&](bool isOrig) {
                    ResetFakes();
                    cTSUserToolPlaceLotFromInventory tool;
                    PopulatePlaceInv(&tool, true, true);
                    tool.mPlacingDelayActive = (active != 0);
                    tool.mPlacingDelayTicks = ticks;
                    if (!hasWin) tool.mSceneGraphWin = nullptr;
                    if (isOrig) orig13(&tool);
                    else tool.UnidentifiedSlot13();
                    gEvents.push_back({tool.mPlacingDelayActive ? 1u : 0u,
                                       static_cast<uint32_t>(tool.mPlacingDelayTicks),
                                       tool.mCancelled ? 1u : 0u});
                    DetachRefs(&tool);
                    return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
                };
                const Snapshot sO = run(true);
                const Snapshot sU = run(false);
                if (!(sO == sU)) {
                    ctx.Fail("vf13 mismatch active=%d ticks=%d win=%d", active, ticks, hasWin);
                }
            }
        }
    }

    // vf29 (OnLeftDown)
    for (int delay = 0; delay < 2; ++delay) {
        ++ctx.cases;
        const float xy[2] = {12.5f, 34.25f};
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mPlacingDelayActive = (delay != 0);
            if (isOrig) orig29(&tool, xy);
            else tool.OnLeftDown(xy);
            gEvents.push_back({tool.mDraggingRotation ? 1u : 0u, Bits(tool.mDragStartWorldXY[0]),
                               Bits(tool.mDragStartWorldXY[1])});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("vf29 mismatch delay=%d", delay);
        }
    }

    // vf31 (OnHoverMove)
    for (int mode = 0; mode < 5; ++mode) {
        ++ctx.cases;
        const float xy[2] = {mode == 4 ? -50.0f : 55.0f, 65.0f};
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            if (mode == 0) tool.mPlacingDelayActive = true;
            if (mode == 1) tool.mPlacingLot = true;
            if (mode == 2) tool.mPreviewLot = nullptr;
            if (isOrig) orig31(&tool, xy);
            else tool.OnHoverMove(xy);
            gEvents.push_back({static_cast<uint32_t>(tool.mTileX), static_cast<uint32_t>(tool.mTileY)});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("vf31 mismatch mode=%d", mode);
        }
    }

    // vf32 (OnDragMove)
    const float dragEnds[][2] = {{102.0f, 202.0f}, {130.0f, 200.0f}, {70.0f, 200.0f}, {100.0f, 230.0f}, {100.0f, 170.0f}};
    for (int mode = 0; mode < 4; ++mode) {
        for (size_t k = 0; k < sizeof(dragEnds) / sizeof(dragEnds[0]); ++k) {
            ++ctx.cases;
            auto run = [&](bool isOrig) {
                ResetFakes();
                cTSUserToolPlaceLotFromInventory tool;
                PopulatePlaceInv(&tool, true, true);
                tool.mDraggingRotation = (mode == 3);
                if (mode == 0) tool.mPlacingDelayActive = true;
                if (mode == 1) tool.mPlacingLot = true;
                if (isOrig) orig32(&tool, dragEnds[k]);
                else tool.OnDragMove(dragEnds[k]);
                gEvents.push_back({static_cast<uint32_t>(tool.mRotation)});
                DetachRefs(&tool);
                return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
            };
            const Snapshot sO = run(true);
            const Snapshot sU = run(false);
            if (!(sO == sU)) {
                ctx.Fail("vf32 mismatch mode=%d k=%zu", mode, k);
            }
        }
    }
}

// ---- vf30 (0x6ad047) --------------------------------------------------------------------------------------------

DIFF_TEST(PlaceLotFromInventory_OnLeftUp, 0x6ad047)
{
    ScopedEnv env(ctx);
    auto orig30 = ctx.Original<void(__thiscall *)(void *, const float *)>(0x6ad047);

    struct LUpCase {
        bool delay, hasWin, hasHood, hasPreview, hasBase, canPlace, genOk, confirmOk;
    };
    const LUpCase cases[] = {
        {true, true, true, true, true, true, true, true},
        {false, false, false, true, true, true, true, true},
        {false, true, true, false, true, true, true, true},
        {false, true, true, true, false, true, true, true},
        {false, true, true, true, true, false, true, true},
        {false, true, true, true, true, true, false, true},
        {false, true, true, true, true, true, true, false},
        {false, true, true, true, true, true, true, true},
        {false, false, true, true, true, true, true, true},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const auto &c = cases[i];
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gCanPlaceOk = c.canPlace;
            gCollideCount = c.genOk ? 0 : 1005;
            gDlgConfirmOk = c.confirmOk;
            gPlaceLotGiveFamily = true;
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mPlacingDelayActive = c.delay;
            tool.mDraggingRotation = true;
            tool.mPlacingDelayTicks = 3;
            if (!c.hasWin) tool.mSceneGraphWin = nullptr;
            if (!c.hasHood) tool.mPlaceNeighborhood = nullptr;
            if (!c.hasPreview) tool.mPreviewLot = nullptr;
            if (!c.hasBase) tool.mBaseLotInfo = nullptr;
            // Patch +0xe8 slot 7 (CanPlaceNewLot) so OnLeftUp tests every guard cleanly.
            ScopedVTPatch patch232(static_cast<cITSPlaceNewLot *>(&tool));
            patch232.Patch(7, reinterpret_cast<void *>(&FStubCanPlace));
            const float xy[2] = {10.0f, 20.0f};
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            if (isOrig) orig30(&tool, xy);
            else tool.OnLeftUp(xy);
            const int32_t after = static_cast<int32_t>(ac.Blocks());
            gEvents.push_back({tool.mDraggingRotation ? 1u : 0u, tool.mPlacingDelayActive ? 1u : 0u,
                               static_cast<uint32_t>(tool.mPlacingDelayTicks), tool.mPlacingLot ? 1u : 0u,
                               tool.mPreviewLot ? 1u : 0u});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, after - before};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("vf30 mismatch case=%zu ev=%zu/%zu refs=%zu/%zu strs=%zu/%zu alloc=%d/%d", i, sO.events.size(),
                     sU.events.size(), sO.refs.size(), sU.refs.size(), sO.strs.size(), sU.strs.size(),
                     sO.allocDelta, sU.allocDelta);
        }
    }
}

// ---- Secondary face +0xe8: SetLotOrigin (0x6ad4e0), SetLotRotation (0x6ad49d / thunk 0x6ad51f),
//      CanPlaceNewLot (0x6ace49), PlaceNewLot (0x6ad1ab) --------------------------------------------------------

DIFF_TEST(PlaceLotFromInventory_PlaceNewFace, 0x6ace49)
{
    ScopedEnv env(ctx);
    auto origSetOrigin = ctx.Original<void(__thiscall *)(void *, int32_t, int32_t)>(0x6ad4e0);
    auto origSetRot = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x6ad49d);
    auto origSetRotThunk = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x6ad51f);
    auto origCanPlace = ctx.Original<bool(__thiscall *)(void *)>(0x6ace49);
    auto origPlaceNew = ctx.Original<bool(__thiscall *)(void *, const cIGZString *, uint32_t)>(0x6ad1ab);

    // SetLotOrigin (0x6ad4e0)
    for (int placing = 0; placing < 2; ++placing) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mPlacingLot = (placing != 0);
            cITSPlaceNewLot *const face = static_cast<cITSPlaceNewLot *>(&tool);
            if (isOrig) origSetOrigin(face, 15, 22);
            else face->SetLotOrigin(15, 22);
            gEvents.push_back({static_cast<uint32_t>(tool.mTileX), static_cast<uint32_t>(tool.mTileY)});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("SetLotOrigin mismatch placing=%d", placing);
    }

    // SetLotRotation (0x6ad49d & thunk 0x6ad51f)
    for (int mode = 0; mode < 5; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mRotation = 1;
            if (mode == 0) tool.mPlacingLot = true;
            if (mode == 1) tool.mPreviewLot = nullptr;
            const int32_t nextRot = (mode == 2) ? 1 : 3;
            if (isOrig) {
                if (mode == 4) origSetRotThunk(static_cast<cITSPlaceNewLot *>(&tool), nextRot);
                else origSetRot(&tool, nextRot);
            } else {
                if (mode == 4) static_cast<cITSPlaceNewLot *>(&tool)->SetLotRotation(nextRot);
                else tool.SetLotRotation(nextRot);
            }
            gEvents.push_back({static_cast<uint32_t>(tool.mRotation)});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("SetLotRotation mismatch mode=%d", mode);
    }

    // CanPlaceNewLot (0x6ace49)
    for (int mode = 0; mode < 8; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gBaseRot = 1u;
            gBaseRoads[0] = (mode != 3);
            gBaseRoads[1] = (mode == 3);
            gBaseRoads[2] = false;
            gBaseRoads[3] = false;
            gHasBeachFlag = (mode == 4);
            gUnderWater = (mode == 4 || mode == 7);
            if (mode == 4 || mode == 7) gWaterLevel = 20.0f;
            gOccHasOverlap = (mode == 2);
            gOccHasRoad = (mode >= 3);
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mTileX = (mode == 1) ? -5 : 10;
            tool.mRotation = (mode == 6) ? 2 : 1;
            if (mode == 0) tool.mBaseLotInfo = nullptr;
            if (mode == 6) {
                // relRot = 1 -> spanX = 5, spanY = 3 -> rect is {10, 12, 15, 15}; road along edge 1 (bottom == 15).
                gRoadOccRect[0] = 10; gRoadOccRect[1] = 14; gRoadOccRect[2] = 15; gRoadOccRect[3] = 15;
            }
            cITSPlaceNewLot *const face = static_cast<cITSPlaceNewLot *>(&tool);
            const bool ret = isOrig ? origCanPlace(face) : face->CanPlaceNewLot();
            DetachRefs(&tool);
            return Snapshot{ret ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("CanPlaceNewLot mismatch mode=%d ret=%u/%u ev=%zu/%zu", mode, sO.ret, sU.ret, sO.events.size(),
                     sU.events.size());
        }
        const bool expectTrue = (mode == 4 || mode == 5 || mode == 6);
        if ((sO.ret != 0u) != expectTrue) {
            std::string evs;
            for (const auto &e : sO.events) {
                evs += std::to_string(e[0]) + ":" + std::to_string(e[5]) + " ";
            }
            ctx.Fail("CanPlaceNewLot mode=%d expected=%d got=%u ev=%zu [%s]", mode, expectTrue ? 1 : 0, sO.ret,
                     sO.events.size(), evs.c_str());
        }
    }

    // PlaceNewLot (0x6ad1ab)
    for (int ok = 0; ok < 2; ++ok) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gPlaceLotFinalOk = (ok != 0);
            cRZString name("PlacedFromFace");
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            cITSPlaceNewLot *const face = static_cast<cITSPlaceNewLot *>(&tool);
            const bool ret = isOrig ? origPlaceNew(face, &name, 99u) : face->PlaceNewLot(&name, 99u);
            gEvents.push_back({tool.mPlacingLot ? 1u : 0u, tool.mCancelled ? 1u : 0u,
                               tool.mPreviewLot ? 1u : 0u});
            DetachRefs(&tool);
            return Snapshot{ret ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("PlaceNewLot mismatch ok=%d", ok);
    }
}

// ---- Private helpers: CreatePreviewLot (0x6ac9cd), GenerateUniqueLotName (0x6acb8c),
//      ComputePlacementRect (0x6acc2a), PlaceInventoryLot (0x6ad1e1), RemovePreviewLot (0x6ad470),
//      UpdatePlacementPreview (0x6ad599) ------------------------------------------------------------------------

DIFF_TEST(PlaceLotFromInventory_Helpers, 0x6ad1e1)
{
    ScopedEnv env(ctx);
    auto origCreatePrev = ctx.Original<void(__thiscall *)(void *)>(0x6ac9cd);
    auto origGenName = ctx.Original<bool(__thiscall *)(void *, cRZString *)>(0x6acb8c);
    auto origCompRect = ctx.Original<void(__thiscall *)(void *, int32_t *)>(0x6acc2a);
    auto origPlaceInv = ctx.Original<bool(__thiscall *)(void *, const cIGZString *)>(0x6ad1e1);
    auto origRemovePrev = ctx.Original<void(__thiscall *)(void *)>(0x6ad470);
    auto origUpdatePrev = ctx.Original<void(__thiscall *)(void *)>(0x6ad599);

    // CreatePreviewLot (0x6ac9cd)
    for (int mode = 0; mode < 8; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gPlaceLotTempOk = (mode != 3);
            gPlaceLotGiveFamily = (mode == 6);
            gCollideCount = (mode == 5) ? 2 : (mode == 7 ? 1005 : 0);
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            if (mode != 0) tool.mPreviewLot = nullptr;
            if (mode == 1) tool.mLotCatalog = nullptr;
            if (mode == 2) tool.mBaseLotInfo = nullptr;
            if (mode == 4) { tool.mHasFamily = true; tool.mPermanentList = true; }
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            if (isOrig) origCreatePrev(&tool);
            else tool.CreatePreviewLot();
            const int32_t after = static_cast<int32_t>(ac.Blocks());
            gEvents.push_back({tool.mPreviewLot ? 1u : 0u, static_cast<uint32_t>(tool.mRotation),
                               static_cast<uint32_t>(tool.mTileX), static_cast<uint32_t>(tool.mTileY),
                               tool.mPlacementValid ? 1u : 0u});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, after - before};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("CreatePreviewLot mismatch mode=%d ev=%zu/%zu strs=%zu/%zu", mode, sO.events.size(),
                     sU.events.size(), sO.strs.size(), sU.strs.size());
        }
    }

    // GenerateUniqueLotName (0x6acb8c)
    for (int collisions : {0, 1, 3, 1005}) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gCollideCount = collisions;
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            cRZString out("old");
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            const bool ret = isOrig ? origGenName(&tool, &out) : tool.GenerateUniqueLotName(&out);
            const int32_t after = static_cast<int32_t>(ac.Blocks());
            gStrEvents.push_back(std::string("out:") + out.Data());
            DetachRefs(&tool);
            return Snapshot{ret ? 1u : 0u, gEvents, gRefEvents, gStrEvents, after - before};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("GenerateUniqueLotName mismatch col=%d ret=%u/%u", collisions, sO.ret, sU.ret);
        }
    }

    // ComputePlacementRect (0x6acc2a)
    for (int hasPrev = 0; hasPrev < 2; ++hasPrev) {
        for (int rot = 0; rot < 4; ++rot) {
            ++ctx.cases;
            auto run = [&](bool isOrig) {
                ResetFakes();
                gBaseRot = 1u;
                cTSUserToolPlaceLotFromInventory tool;
                PopulatePlaceInv(&tool, true, true);
                tool.mRotation = rot;
                if (!hasPrev) tool.mPreviewLot = nullptr;
                int32_t rect[4] = {-1, -2, -3, -4};
                if (isOrig) origCompRect(&tool, rect);
                else tool.ComputePlacementRect(rect);
                gEvents.push_back({static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                                   static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
                DetachRefs(&tool);
                return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
            };
            if (!(run(true) == run(false))) {
                ctx.Fail("ComputePlacementRect mismatch hasPrev=%d rot=%d", hasPrev, rot);
            }
        }
    }

    // PlaceInventoryLot (0x6ad1e1)
    const uint32_t lotTypes[] = {0u, 4u, 6u, 7u, 10u};
    for (int mode = 0; mode < 9; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gPlaceLotFinalOk = (mode != 0);
            gBaseLotType = (mode >= 1 && mode <= 5) ? lotTypes[mode - 1] : 2u;
            gPlaceLotGiveFamily = (mode == 6 || mode == 7);
            gHasBeachFlag = (mode == 7);
            gTypeWeights = {5, 10, 20};
            cRZString name("FinalInvLot");
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            tool.mPermanentList = (mode == 8);
            tool.mHasFamily = (mode == 6);
            tool.mEdgeEnabled[1] = true;
            tool.mEdgeHeights[1] = 21.5f;
            AllocationCounter ac;
            const int32_t before = static_cast<int32_t>(ac.Blocks());
            const bool ret = isOrig ? origPlaceInv(&tool, &name) : tool.PlaceInventoryLot(&name);
            const int32_t after = static_cast<int32_t>(ac.Blocks());
            gEvents.push_back({tool.mPreviewLot ? 1u : 0u});
            DetachRefs(&tool);
            return Snapshot{ret ? 1u : 0u, gEvents, gRefEvents, gStrEvents, after - before};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("PlaceInventoryLot mismatch mode=%d ret=%u/%u ev=%zu/%zu refs=%zu/%zu strs=%zu/%zu alloc=%d/%d",
                     mode, sO.ret, sU.ret, sO.events.size(), sU.events.size(), sO.refs.size(), sU.refs.size(),
                     sO.strs.size(), sU.strs.size(), sO.allocDelta, sU.allocDelta);
        }
    }

    // RemovePreviewLot (0x6ad470)
    for (int hasPrev = 0; hasPrev < 2; ++hasPrev) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotFromInventory tool;
            PopulatePlaceInv(&tool, true, true);
            if (!hasPrev) tool.mPreviewLot = nullptr;
            if (isOrig) origRemovePrev(&tool);
            else tool.RemovePreviewLot();
            gEvents.push_back({tool.mPreviewLot ? 1u : 0u});
            DetachRefs(&tool);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("RemovePreviewLot mismatch hasPrev=%d", hasPrev);
    }

    // UpdatePlacementPreview (0x6ad599)
    for (int rot = 0; rot < 4; ++rot) {
        for (int valid = 0; valid < 2; ++valid) {
            ++ctx.cases;
            auto run = [&](bool isOrig) {
                ResetFakes();
                gCanPlaceOk = (valid != 0);
                gBaseRot = 1u;
                gBaseRoads[0] = true;
                gBaseRoads[1] = false;
                gBaseRoads[2] = true;
                gBaseRoads[3] = false;
                cTSUserToolPlaceLotFromInventory tool;
                PopulatePlaceInv(&tool, true, true);
                tool.mRotation = rot;
                ScopedVTPatch patch232(static_cast<cITSPlaceNewLot *>(&tool));
                patch232.Patch(7, reinterpret_cast<void *>(&FStubCanPlace));
                if (isOrig) origUpdatePrev(&tool);
                else tool.UpdatePlacementPreview();
                gEvents.push_back({tool.mPlacementValid ? 1u : 0u});
                DetachRefs(&tool);
                return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
            };
            const Snapshot sO = run(true);
            const Snapshot sU = run(false);
            if (!(sO == sU)) {
                ctx.Fail("UpdatePlacementPreview mismatch rot=%d valid=%d ev=%zu/%zu strs=%zu/%zu", rot, valid,
                         sO.events.size(), sU.events.size(), sO.strs.size(), sU.strs.size());
            }
        }
    }
}
