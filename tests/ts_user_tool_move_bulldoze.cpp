// Differential tests for Lane 261221v:
//   - cTSUserToolPlaceLotHelpers (4 helpers added in src/ts/UserToolsPlaceLotHelpers.cpp):
//     FlattenBeachEdge (0x7abce5), RemoveRemovableOccupants (0x7ac426), UpdateLotTerrainType (0x7ac78f),
//     SnapRoadsInRect (0x7ac8f2).
//   - cTSUserToolMoveLot (src/ts/cTSUserToolMoveLot.{h,cpp}, vtable 0xdeb1d4, 0x12c B, 18 functions):
//     ctor 0x6ad636, Create 0x6adc40, dtor 0x6ad685, vf16 0x6ad6de, vf4 0x6adcfd, vf5 0x6adff4, vf10 0x6ade02,
//     vf15 0x6adc75, vf17 0x6adec8, OnLeftDown 0x6ad700, OnMouseMove 0x6ad759, OnLeftUp 0x6ad86a,
//     RefreshPreview 0x6adb89, ComputeTargetRect 0x6adc7b, CanPlaceRotatedLot 0x6add16, IsLotMovable 0x6adddd,
//     PostCurrentLotState 0x6adf03, UpdateRotationDrag 0x6adf57.
//   - cTSUserToolBulldozeLot (src/ts/cTSUserToolBulldozeLot.{h,cpp}, vtable 0xde8fcc, 0x80 B, 10 functions):
//     ctor 0x68606f, Create 0x6865c0, dtor 0x68608b, vf16 0x686096, folded vf5 0x68682e (unhooked),
//     folded vf10 0x686678 (unhooked), folded vf14 0x6865bc (4 B, unhooked), vf15 0x6865f5, vf17 0x686723,
//     ConfirmAndBulldozeLot 0x6860b8, GetLotHighlightStyle 0x6865fb.
//
// Narrowings (docs/verification.md):
//   - FlattenBeachEdge (0x7abce5): edge tested for 0..3; default branch in original reads the rect pointer itself as
//     integer bounds (UB for invalid edges). Ours returns early on invalid edges.
//   - FlattenBeachEdge (0x7abce5): original uses add/sub 12582912.0f rounding trick (exact for |x| < 2^22).
//   - MoveLot::vf10 (0x6ade02): bool byte a2 tested with 0, 1, 0x100, 0x101.
//   - MoveLot::ctor (0x6ad636) / BulldozeLot::ctor (0x68606f): unwritten fields (+0x110, +0x118..+0x12b on MoveLot;
//     +0x78 on BulldozeLot) are excluded from ctor byte comparison; initialized fields and vtables are checked.
//   - BulldozeLot::GetLotHighlightStyle (0x6865fb): uses string literals matching initterm-initialized cRZString
//     globals at 0x10dca58/0x10dca78/0x10dca98 (read at +0x04 fields 0x10dca5c "ResidentialLotHighlight",
//     0x10dca7c "CommunityLotHighlight", 0x10dca9c "DormLotHighlight").
//   - BulldozeLot::ConfirmAndBulldozeLot (0x6860b8): original allocates `new cRZString(*lot->GetBaseName())`
//     (slot 19, +0x4c) before passing to SetString (refcount 0 -> 1); ours matches and releases cleanly with
//     AllocationCounter == 0. Original call to cTSString::Construct (0x1d0e90) is stood in (`StandTSString`)
//     because the uninitialized image's CRT `_onexit` crashes under difftest; `cTSString` is verified separately
//     in `tests/ts_string.cpp`.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"
#include "sg/cNHoodTerrain.h"
#include "simantics/ServiceRefVector.h"
#include "ts/UserTools.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolBulldozeLot.h"
#include "ts/cTSUserToolMoveLot.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

using difftest::AllocationCounter;

// Vtable pair registration for VTablePairs test (real compiler-emitted vtables).
const void *MoveLotOwnVTable()
{
    const bool savedLoaded = ts2_rva_10deef0;
    ts2_rva_10deef0 = true;
    static const cTSUserToolMoveLot probe;
    ts2_rva_10deef0 = savedLoaded;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const void *BulldozeLotOwnVTable()
{
    static const cTSUserToolBulldozeLot probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kMoveBulldozeVtPairs[] = {
    {"cTSUserToolMoveLot", cTSUserToolMoveLot::kVTable, &MoveLotOwnVTable},
    {"cTSUserToolBulldozeLot", cTSUserToolBulldozeLot::kVTable, &BulldozeLotOwnVTable},
};
REGISTER_VT_PAIRS(kMoveBulldozeVtPairs);

uint32_t Bits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    return u;
}

// ---- Shared event recording & tagged fakes ----------------------------------------------------------------------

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
void *gProdVT[16];
void *gLotVT[48];
void *gBaseLotVT[44];
void *gWinVT[64];
void *gMsgSrvVT[12];
void *gMsgVT[40];
void *gSceneMgrVT[16];
void *gTerrainFxVT[24];
void *gFwVT[8];
void *gComVT[8];
void *gDirVT[16];
void *gStateSvcVT[44];
void *gFamilyMgrVT[16];
void *gFamilyVT[48];
void *gGscVT[16];
void *gHoodInfoVT[24];
void *gToolbarVT[90];
void *gUISvcMgrVT[16];
void *gUISvc2VT[24];
void *gUISubVT[8];
void *gResMgrVT[16];
void *gResBufVT[8];
void *gIconVT[4];

TaggedFake gGlobalsObj{gGlobalsVT, 1};
TaggedFake gHoodObj{gHoodVT, 2};
TaggedFake gTerrainObj{gTerrainVT, 3};
TaggedFake gOccMgrObj{gOccMgrVT, 4};
TaggedFake gWinObj{gWinVT, 5};
TaggedFake gMsgSrvObj{gMsgSrvVT, 6};
TaggedFake gSceneMgrObj{gSceneMgrVT, 7};
TaggedFake gTerrainFxObj{gTerrainFxVT, 8};
TaggedFake gFwObj{gFwVT, 9};
TaggedFake gComObj{gComVT, 90};
TaggedFake gDirObj{gDirVT, 91};
TaggedFake gStateSvcObj{gStateSvcVT, 10};
TaggedFake gFamilyMgrObj{gFamilyMgrVT, 11};
TaggedFake gGscObj{gGscVT, 12};
TaggedFake gHoodInfoObj{gHoodInfoVT, 13};
TaggedFake gToolbarObj{gToolbarVT, 14};
TaggedFake gUISvcMgrObj{gUISvcMgrVT, 15};
TaggedFake gUISvc2Obj{gUISvc2VT, 16};
TaggedFake gUISubObj{gUISubVT, 17};
TaggedFake gResMgrObj{gResMgrVT, 18};
TaggedFake gResBufObj{gResBufVT, 19};
TaggedFake gIconObj{gIconVT, 20};

TaggedFake gLotA{gLotVT, 100};
TaggedFake gLotB{gLotVT, 101};
TaggedFake gLotBiz{gLotVT, 102};
TaggedFake gBaseA{gBaseLotVT, 200};
TaggedFake gBaseB{gBaseLotVT, 201};
TaggedFake gOccA{gOccVT, 300};
TaggedFake gOccB{gOccVT, 301};
TaggedFake gProdA{gProdVT, 400};
TaggedFake gProdB{gProdVT, 401};
TaggedFake gFamilyA{gFamilyVT, 500};
TaggedFake gFamilyBiz{gFamilyVT, 501};
TaggedFake gPreviewLotHL{gIconVT, 600};
TaggedFake gEdgeHL0{gIconVT, 610};
TaggedFake gEdgeHL1{gIconVT, 611};
TaggedFake gEdgeHL2{gIconVT, 612};
TaggedFake gEdgeHL3{gIconVT, 613};

// Configurable fake state
bool gHoodNull = false;
bool gOccMgrNull = false;
bool gOccMgrFindOk = true;
std::vector<void *> gOccList;
bool gOccIntersectA = true, gOccIntersectB = true;
bool gProdRemovableA = true, gProdRemovableB = false;
bool gOccProdNullB = false;
float gWaterLevel = 20.0f;
float gDefaultHeight = 25.0f;
std::vector<std::tuple<int32_t, int32_t, float>> gHeightOverrides;
std::vector<uint8_t> gRectTypeWeights;
std::string gTypeAltName = "Temperate";
int32_t gEdgeStripRect[4] = {1, 2, 3, 4};

int32_t gLotNumA = 10;
int32_t gLotNumB = 20;
int32_t gLotOriginA[2] = {10, 12};
uint8_t gLotRotA = 1;
bool gLotHasResA = true;
int32_t gLotConnCountA = 0;
std::vector<int32_t> gLotConnsA;
bool gLotNullForConn = false;
uint32_t gBaseLotTypeA = 0;
uint32_t gBaseLotTypeB = 0;
uint32_t gBaseRotA = 0;
int32_t gBaseSizeA[2] = {3, 5};
uint8_t gBaseRoadMaskA = 0x01;
bool gBaseHasFlag80A = false;
bool gBaseHasFlag80B = false;
cRZString gLotNameA("LotAlpha");
cRZString gLotNameB("LotBeta");
cRZString gLotNameBiz("BizLot");
cRZString gFamilyNameA("Goth");
cRZString gToolbarHelp("HelpTitle");

uint32_t gMsgTypeIn = 0;
int32_t gMsgData1In = 0;
bool gPickGroundOk = true;
float gPickGroundXY[2] = {105.0f, 125.0f};
bool gPickLotOk = true;
int32_t gPickLotId = 10;
bool gOverlapFound = false;
int32_t gWinNullAtStart = 0;

bool gFamilyNull = true;
bool gBizFamilyNull = true;
uint32_t gFamHomeLot = 10;
uint32_t gFamBizLot = 10;
bool gBizLotNull = false;
bool gGscNull = false;
bool gHoodInfoNull = false;
uint32_t gHoodKind = 1;
uint32_t gDialogReturn = 0x5301814cu;
bool gResLoadOk = true;
bool gLotAMissing = false;
bool gLotBMissing = false;
bool gUseConnForLotB = false;
bool gMoveSelfCanPlace = true;
bool gMoveSelfAlignOk = true;

// Fake string resource returned by resource manager for cTSString::Load (slots 6 Data / 7 Strlen).
cRZString gFakeFmtRes("FMT(%s)");

void ResetFakes()
{
    gEvents.clear();
    gRefEvents.clear();
    gStrEvents.clear();
    gHoodNull = false;
    gOccMgrNull = false;
    gOccMgrFindOk = true;
    gOccList.clear();
    gOccIntersectA = true;
    gOccIntersectB = true;
    gProdRemovableA = true;
    gProdRemovableB = false;
    gOccProdNullB = false;
    gWaterLevel = 20.0f;
    gDefaultHeight = 25.0f;
    gHeightOverrides.clear();
    gRectTypeWeights.clear();
    gTypeAltName = "Temperate";
    gEdgeStripRect[0] = 1; gEdgeStripRect[1] = 2; gEdgeStripRect[2] = 3; gEdgeStripRect[3] = 4;
    gLotNumA = 10; gLotNumB = 20;
    gLotOriginA[0] = 10; gLotOriginA[1] = 12;
    gLotRotA = 1;
    gLotHasResA = true;
    gLotConnCountA = 0;
    gLotConnsA.clear();
    gLotNullForConn = false;
    gBaseLotTypeA = 0; gBaseLotTypeB = 0;
    gBaseRotA = 0;
    gBaseSizeA[0] = 3; gBaseSizeA[1] = 5;
    gBaseRoadMaskA = 0x01;
    gBaseHasFlag80A = false;
    gBaseHasFlag80B = false;
    gMsgTypeIn = 0; gMsgData1In = 0;
    gPickGroundOk = true;
    gPickGroundXY[0] = 105.0f; gPickGroundXY[1] = 125.0f;
    gPickLotOk = true;
    gPickLotId = 10;
    gOverlapFound = false;
    gWinNullAtStart = 0;
    gFamilyNull = true;
    gBizFamilyNull = true;
    gFamHomeLot = 10; gFamBizLot = 10;
    gBizLotNull = false;
    gGscNull = false;
    gHoodInfoNull = false;
    gHoodKind = 1;
    gDialogReturn = 0x5301814cu;
    gResLoadOk = true;
    gLotAMissing = false;
    gLotBMissing = false;
    gUseConnForLotB = false;
    gMoveSelfCanPlace = true;
    gMoveSelfAlignOk = true;
    gLotNameA.mString = "LotAlpha";
    gLotNameB.mString = "LotBeta";
    gLotNameBiz.mString = "BizLot";
    gFamilyNameA.mString = "Goth";
    gToolbarHelp.mString = "HelpTitle";
}

// ---- Fake callback implementations ------------------------------------------------------------------------------

void __fastcall FAddRef(TaggedFake *s, void *) { gRefEvents.push_back({1, s->tag}); }
uint32_t __fastcall FRelease(TaggedFake *s, void *) { gRefEvents.push_back({2, s->tag}); return 0; }

void *__fastcall FGlobHood(TaggedFake *, void *) { return gHoodNull ? nullptr : &gHoodObj; }
void *__fastcall FGlobFamilyMgr(TaggedFake *, void *) { return &gFamilyMgrObj; }
void *__fastcall FGlobTerrain(TaggedFake *, void *) { return &gTerrainObj; }
void *__fastcall FGlobOccMgr(TaggedFake *, void *) { return gOccMgrNull ? nullptr : &gOccMgrObj; }
void *__fastcall FGlobGsc(TaggedFake *, void *) { return gGscNull ? nullptr : &gGscObj; }

float __fastcall FHoodCellSize(TaggedFake *, void *) { return 10.0f; }
uint32_t __fastcall FHoodWidth(TaggedFake *, void *) { return 128u; }
uint32_t __fastcall FHoodHeight(TaggedFake *, void *) { return 96u; }
void *__fastcall FHoodGetLot(TaggedFake *, void *, int32_t lotId)
{
    gEvents.push_back({10, static_cast<uint32_t>(lotId)});
    if (lotId == 10) return gLotAMissing ? nullptr : &gLotA;
    if (lotId == 20) return gLotNullForConn ? nullptr : (gLotBMissing ? nullptr : &gLotB);
    if (lotId == 30) return gBizLotNull ? nullptr : &gLotBiz;
    return nullptr;
}
void *__fastcall FHoodFindOverlap(TaggedFake *, void *, const int32_t *)
{
    return gOverlapFound ? &gLotB : nullptr;
}

float __fastcall FTerrainGetHeight(TaggedFake *, void *, int32_t x, int32_t y)
{
    gEvents.push_back({20, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    for (const auto &t : gHeightOverrides) {
        if (std::get<0>(t) == x && std::get<1>(t) == y) return std::get<2>(t);
    }
    return gDefaultHeight;
}
void __fastcall FTerrainSetHeight(TaggedFake *, void *, uint32_t x, uint32_t y, float h, bool notify)
{
    gEvents.push_back({21, x, y, Bits(h), notify ? 1u : 0u});
}
float __fastcall FTerrainWater(TaggedFake *, void *)
{
    gEvents.push_back({22});
    return gWaterLevel;
}
bool __fastcall FTerrainUnderWater(TaggedFake *, void *, uint32_t, uint32_t) { return false; }
void __fastcall FTerrainRectWeights(TaggedFake *, void *, const uint32_t *rect, TerrainTypeIdVector *out, uint32_t cnt)
{
    gEvents.push_back({23, rect[0], rect[1], rect[2], rect[3], cnt});
    out->clear();
    for (uint8_t b : gRectTypeWeights) out->push_back(b);
}
bool __fastcall FTerrainTypeAltName(TaggedFake *, void *, uint8_t typeId, cIGZString *out)
{
    gEvents.push_back({24, typeId});
    out->FromChar(gTypeAltName.c_str());
    return true;
}

bool __fastcall FOccMgrFind(TaggedFake *, void *, const int32_t *rect, uint8_t mask, ServiceRefVector *out)
{
    gEvents.push_back({30, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), mask});
    if (!out) return !gOccList.empty();
    out->ReleaseAndFree();
    if (!gOccMgrFindOk) return false;
    for (void *p : gOccList) out->PushBack(p);
    return true;
}
void __fastcall FOccMgrRemove(TaggedFake *, void *, TaggedFake *occ)
{
    gEvents.push_back({31, occ ? occ->tag : 0u});
}
void __fastcall FOccMgrSnapRoads(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({32, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
}
bool __fastcall FOccIntersects(TaggedFake *s, void *, const float *mn, const float *mx)
{
    gEvents.push_back({33, s->tag, Bits(mn[0]), Bits(mn[1]), Bits(mx[0]), Bits(mx[1])});
    return s->tag == 300 ? gOccIntersectA : gOccIntersectB;
}
void *__fastcall FOccGetProd(TaggedFake *s, void *)
{
    gEvents.push_back({34, s->tag});
    if (s->tag == 300) return &gProdA;
    return gOccProdNullB ? nullptr : &gProdB;
}
bool __fastcall FProdRemovable(TaggedFake *s, void *)
{
    gEvents.push_back({35, s->tag});
    return s->tag == 400 ? gProdRemovableA : gProdRemovableB;
}

void *__fastcall FLotGetBase(TaggedFake *s, void *) { return s->tag == 101 ? &gBaseB : &gBaseA; }
void __fastcall FLotSetOrigin(TaggedFake *s, void *, int32_t x, int32_t y)
{
    gEvents.push_back({40, s->tag, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
}
void __fastcall FLotGetOrigin(TaggedFake *s, void *, int32_t *x, int32_t *y)
{
    *x = gLotOriginA[0];
    *y = gLotOriginA[1];
    gEvents.push_back({41, s->tag});
}
void __fastcall FLotGetEdgeStrip(TaggedFake *s, void *, int32_t *out)
{
    std::memcpy(out, gEdgeStripRect, 16);
    gEvents.push_back({42, s->tag});
}
void __fastcall FLotSetElev(TaggedFake *s, void *, float e)
{
    gEvents.push_back({43, s->tag, Bits(e)});
}
int32_t __fastcall FLotGetNum(TaggedFake *s, void *) { return s->tag == 101 ? gLotNumB : gLotNumA; }
void __fastcall FLotSetRot(TaggedFake *s, void *, uint8_t r) { gEvents.push_back({44, s->tag, r}); }
uint32_t __fastcall FLotGetRot(TaggedFake *s, void *) { (void)s; return gLotRotA; }
bool __fastcall FLotHasRes(TaggedFake *s, void *)
{
    gEvents.push_back({45, s->tag});
    return gLotHasResA;
}
void __fastcall FLotSetDesc(TaggedFake *s, void *, const cIGZString *str)
{
    gEvents.push_back({46, s->tag});
    gStrEvents.emplace_back(str ? str->Data() : "");
}
cRZString *__fastcall FLotGetName(TaggedFake *s, void *)
{
    if (s->tag == 101) return &gLotNameB;
    if (s->tag == 102) return &gLotNameBiz;
    return &gLotNameA;
}
uint32_t __fastcall FLotGetType(TaggedFake *s, void *) { return s->tag == 101 ? gBaseLotTypeB : gBaseLotTypeA; }
int32_t __fastcall FLotGetConnCount(TaggedFake *, void *) { return gLotConnCountA; }
int32_t __fastcall FLotGetConn0(TaggedFake *, void *, int32_t i)
{
    return (i >= 0 && static_cast<size_t>(i) < gLotConnsA.size()) ? gLotConnsA[static_cast<size_t>(i)] : 0;
}

void __fastcall FBaseGetSize(TaggedFake *, void *, int32_t *w, int32_t *d)
{
    *w = gBaseSizeA[0];
    *d = gBaseSizeA[1];
}
uint32_t __fastcall FBaseGetType(TaggedFake *s, void *) { return s->tag == 201 ? gBaseLotTypeB : gBaseLotTypeA; }
uint32_t __fastcall FBaseGetRot(TaggedFake *, void *) { return gBaseRotA; }
bool __fastcall FBaseHasRoad(TaggedFake *, void *, uint32_t side) { return (gBaseRoadMaskA & (1u << side)) != 0; }
bool __fastcall FBaseGetHeights(TaggedFake *, void *, LotHeightVector *) { return false; }
void __fastcall FBaseMarkChanged(TaggedFake *s, void *, uint32_t bits) { gEvents.push_back({50, s->tag, bits}); }
void __fastcall FBaseClearFlags(TaggedFake *s, void *, uint32_t bits) { gEvents.push_back({51, s->tag, bits}); }
bool __fastcall FBaseHasFlags(TaggedFake *s, void *, uint32_t bits)
{
    gEvents.push_back({52, s->tag, bits});
    if (bits == 0x80u) return s->tag == 201 ? gBaseHasFlag80B : gBaseHasFlag80A;
    return false;
}

void __fastcall FWinSetCursor(TaggedFake *, void *, uint32_t id) { gEvents.push_back({60, id}); }
void __fastcall FWinSetCursorPrio(TaggedFake *, void *, uint32_t id, int32_t prio)
{
    gEvents.push_back({61, id, static_cast<uint32_t>(prio)});
}
void __fastcall FWinSetAccel(TaggedFake *, void *, uint32_t id) { gEvents.push_back({62, id}); }

bool __fastcall FMsgSrvSend(TaggedFake *, void *, cIGZMessage2Standard *msg)
{
    gEvents.push_back({70, msg->GetType(), msg->GetData1(), msg->GetData2(), msg->GetData3(), msg->GetData4()});
    return true;
}
bool __fastcall FMsgSrvPost(TaggedFake *, void *, cIGZMessage2Standard *msg, bool urgent)
{
    gEvents.push_back({71, msg->GetType(), msg->GetData1(), msg->GetData2(), urgent ? 1u : 0u});
    if (msg->HasString()) {
        cRZAutoRefCount<cIGZString> s;
        if (msg->GetString(cRZString::kGZIID_cIGZString, s.AsPPVoid()) && s) {
            gStrEvents.emplace_back(s->Data());
        }
    }
    return true;
}
uint32_t __fastcall FMsgGetType(TaggedFake *, void *) { return gMsgTypeIn; }
uint32_t __fastcall FMsgGetData1(TaggedFake *, void *) { return static_cast<uint32_t>(gMsgData1In); }

void __fastcall FSceneRem(TaggedFake *, void *, TaggedFake *n) { gEvents.push_back({80, n ? n->tag : 0u}); }
void __fastcall FSceneAdd(TaggedFake *, void *, TaggedFake *n) { gEvents.push_back({81, n ? n->tag : 0u}); }
bool __fastcall FBuildOutline(TaggedFake *, void *, const nTSSG::NHoodTerrainRect *rect, float, uint8_t rot,
                              const cIGZString *mat, void **outNode)
{
    gEvents.push_back({82, static_cast<uint32_t>(rect->minX), static_cast<uint32_t>(rect->minY),
                       static_cast<uint32_t>(rect->maxX), static_cast<uint32_t>(rect->maxY), rot});
    gStrEvents.emplace_back(mat ? mat->Data() : "");
    TaggedFake *edges[4] = {&gEdgeHL0, &gEdgeHL1, &gEdgeHL2, &gEdgeHL3};
    *outNode = (mat && std::strncmp(mat->Data(), "house", 5) == 0) ? &gPreviewLotHL : edges[rot & 3];
    return true;
}
float __fastcall FTerrainGetInterpF(TaggedFake *, void *, float x, float y)
{
    return FTerrainGetHeight(nullptr, nullptr, static_cast<int32_t>(x / 10.0f), static_cast<int32_t>(y / 10.0f));
}
float __fastcall FBaseGetRoadH(TaggedFake *, void *)
{
    return gDefaultHeight;
}

void *__fastcall FDirGetCom(TaggedFake *, void *) { return &gComObj; }
bool __fastcall FComGetClass(TaggedFake *, void *, uint32_t, uint32_t, void **out) { *out = nullptr; return false; }
void *__fastcall FComGetFw(TaggedFake *, void *) { return &gFwObj; }
bool __fastcall FFwGetService(TaggedFake *, void *, uint32_t, uint32_t, void **out) { *out = &gStateSvcObj; return true; }

cTSString *__fastcall StandTSString(cTSString *self, void *, uint16_t tbl, uint16_t entry, uint32_t grp, uint32_t rtype)
{
    gEvents.push_back({120, tbl, entry, grp, rtype});
    self->mString.Construct();
    if (tbl == 0xd2u && entry == 0x11u) self->mString.mString = "H:%s|%s";
    else if ((tbl == 0x83u && (entry == 0x1eu || entry == 0x1bu)) || (tbl == 0xc9u && entry == 0x12u))
        self->mString.mString = "F:%s";
    else self->mString.mString = "PLAIN";
    self->mResourceType = rtype;
    self->mGroup = grp;
    self->mEntry = entry;
    self->mTable = tbl;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}
void *__fastcall FSGGetSceneMgr(TaggedFake *, void *) { return &gSceneMgrObj; }
void *__fastcall FSGGetTerrainFx(TaggedFake *, void *) { return &gTerrainFxObj; }

void *__fastcall FFamMgrByLot(TaggedFake *, void *, int32_t lotId)
{
    gEvents.push_back({90, static_cast<uint32_t>(lotId)});
    return gFamilyNull ? nullptr : &gFamilyA;
}
void *__fastcall FFamMgrByBiz(TaggedFake *, void *, int32_t lotId)
{
    gEvents.push_back({91, static_cast<uint32_t>(lotId)});
    return gBizFamilyNull ? nullptr : &gFamilyBiz;
}
cRZString *__fastcall FFamGetName(TaggedFake *, void *) { return &gFamilyNameA; }
uint32_t __fastcall FFamGetHome(TaggedFake *, void *) { return gFamHomeLot; }
uint32_t __fastcall FFamGetBiz(TaggedFake *, void *) { return gFamBizLot; }
void *__fastcall FGscGetHoodInfo(TaggedFake *, void *) { return gHoodInfoNull ? nullptr : &gHoodInfoObj; }
uint32_t __fastcall FHoodInfoGetKind(TaggedFake *, void *) { return gHoodKind; }
cRZString *__fastcall FToolbarHelp(TaggedFake *, void *) { return &gToolbarHelp; }
uint32_t __fastcall FToolbarShowDlg(TaggedFake *, void *, const cIGZString *body, const cIGZString *title,
                                    uint32_t flags, uint32_t d, void *icon)
{
    gEvents.push_back({95, flags, d, icon ? 1u : 0u});
    gStrEvents.emplace_back(body ? body->Data() : "");
    gStrEvents.emplace_back(title ? title->Data() : "");
    return gDialogReturn;
}
void *__fastcall FUISvcMgrGet2(TaggedFake *, void *) { return &gUISvc2Obj; }
void *__fastcall FUISvc2GetSub(TaggedFake *, void *, uint32_t idx)
{
    gEvents.push_back({96, idx});
    return &gUISubObj;
}
void __fastcall FUISubRefresh(TaggedFake *, void *) { gEvents.push_back({97}); }
bool __fastcall FResMgrLoad(TaggedFake *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t, uint32_t)
{
    gEvents.push_back({98, key[0], key[2], iid});
    if (key[0] == cTSString::kStringTableType) {
        gFakeFmtRes.mRefCount = 10;
        *out = &gFakeFmtRes;
        return true;
    }
    if (!gResLoadOk) {
        *out = nullptr;
        return false;
    }
    *out = &gResBufObj;
    return true;
}
bool __fastcall FResBufQuery(TaggedFake *, void *, uint32_t iid, void **out)
{
    gEvents.push_back({99, iid});
    *out = &gIconObj;
    return true;
}

// Virtual fake callbacks for self-dispatch tests on MoveLot / BulldozeLot vtables
void __fastcall FSelfWorldToTile(void *, void *, const float *w, int32_t *ox, int32_t *oy)
{
    *ox = static_cast<int32_t>(w[0] / 10.0f);
    *oy = static_cast<int32_t>(w[1] / 10.0f);
    gEvents.push_back({110, Bits(w[0]), Bits(w[1])});
}
bool __fastcall FSelfPickLot(void *, void *, const int32_t *pos, int32_t *outId)
{
    gEvents.push_back({111, static_cast<uint32_t>(pos[0]), static_cast<uint32_t>(pos[1])});
    *outId = gPickLotId;
    return gPickLotOk;
}
bool __fastcall FSelfPickLotName(void *, void *, const int32_t *pos, int32_t *outId, cIGZString *outName)
{
    gEvents.push_back({112, static_cast<uint32_t>(pos[0]), static_cast<uint32_t>(pos[1])});
    if (!gPickLotOk) return false;
    *outId = gPickLotId;
    if (outName) outName->FromChar("PickedLot");
    return true;
}
bool __fastcall FSelfPickGround(void *, void *, int32_t x, int32_t y, float *out)
{
    gEvents.push_back({113, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    if (!gPickGroundOk) return false;
    out[0] = gPickGroundXY[0];
    out[1] = gPickGroundXY[1];
    return true;
}
void __fastcall FSelfAddHL(void *, void *, int32_t lotId, const cRZString *style)
{
    gEvents.push_back({114, static_cast<uint32_t>(lotId)});
    gStrEvents.emplace_back(style ? style->Data() : "");
}
void __fastcall FSelfRemHL(void *, void *, int32_t lotId)
{
    gEvents.push_back({115, static_cast<uint32_t>(lotId)});
}
bool __fastcall FSelfAlignEdges(void *, void *, const int32_t *rect, bool skipFlatten)
{
    gEvents.push_back({116, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), skipFlatten ? 1u : 0u});
    return gMoveSelfAlignOk;
}
bool __fastcall FSelfIsValidTile(void *, void *, uint32_t x, uint32_t y) { return x < 128 && y < 96; }

void InitVTables()
{
    static bool done = false;
    if (done) return;
    done = true;
    auto fill = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[1] = reinterpret_cast<void *>(&FAddRef);
        vt[2] = reinterpret_cast<void *>(&FRelease);
    };
    fill(gGlobalsVT, 32);
    gGlobalsVT[6] = reinterpret_cast<void *>(&FGlobHood);
    gGlobalsVT[9] = reinterpret_cast<void *>(&FGlobFamilyMgr);
    gGlobalsVT[11] = reinterpret_cast<void *>(&FGlobTerrain);
    gGlobalsVT[12] = reinterpret_cast<void *>(&FGlobOccMgr);
    gGlobalsVT[23] = reinterpret_cast<void *>(&FGlobGsc);

    fill(gHoodVT, 64);
    gHoodVT[50] = reinterpret_cast<void *>(&FHoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&FHoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&FHoodHeight);
    gHoodVT[57] = reinterpret_cast<void *>(&FHoodGetLot);
    gHoodVT[59] = reinterpret_cast<void *>(&FHoodFindOverlap);

    fill(gTerrainVT, 48);
    gTerrainVT[8] = reinterpret_cast<void *>(&FTerrainSetHeight);
    gTerrainVT[10] = reinterpret_cast<void *>(&FTerrainGetHeight);
    gTerrainVT[11] = reinterpret_cast<void *>(&FTerrainGetInterpF);
    gTerrainVT[16] = reinterpret_cast<void *>(&FTerrainWater);
    gTerrainVT[28] = reinterpret_cast<void *>(&FTerrainRectWeights);
    gTerrainVT[32] = reinterpret_cast<void *>(&FTerrainTypeAltName);
    gTerrainVT[37] = reinterpret_cast<void *>(&FTerrainUnderWater);

    fill(gOccMgrVT, 24);
    gOccMgrVT[7] = reinterpret_cast<void *>(&FOccMgrRemove);
    gOccMgrVT[10] = reinterpret_cast<void *>(&FOccMgrFind);
    gOccMgrVT[20] = reinterpret_cast<void *>(&FOccMgrSnapRoads);

    fill(gOccVT, 20);
    gOccVT[9] = reinterpret_cast<void *>(&FOccIntersects);
    gOccVT[12] = reinterpret_cast<void *>(&FOccGetProd);

    fill(gProdVT, 16);
    gProdVT[10] = reinterpret_cast<void *>(&FProdRemovable);

    fill(gLotVT, 48);
    gLotVT[4] = reinterpret_cast<void *>(&FLotGetBase);
    gLotVT[9] = reinterpret_cast<void *>(&FLotSetOrigin);
    gLotVT[10] = reinterpret_cast<void *>(&FLotGetOrigin);
    gLotVT[14] = reinterpret_cast<void *>(&FLotGetEdgeStrip);
    gLotVT[15] = reinterpret_cast<void *>(&FLotSetElev);
    gLotVT[18] = reinterpret_cast<void *>(&FLotGetNum);
    gLotVT[19] = reinterpret_cast<void *>(&FLotGetName);
    gLotVT[21] = reinterpret_cast<void *>(&FLotSetRot);
    gLotVT[22] = reinterpret_cast<void *>(&FLotGetRot);
    gLotVT[26] = reinterpret_cast<void *>(&FLotHasRes);
    gLotVT[27] = reinterpret_cast<void *>(&FLotSetDesc);
    gLotVT[32] = reinterpret_cast<void *>(&FLotGetType);
    gLotVT[42] = reinterpret_cast<void *>(&FLotGetConnCount);
    gLotVT[43] = reinterpret_cast<void *>(&FLotGetConn0);

    fill(gBaseLotVT, 44);
    gBaseLotVT[5] = reinterpret_cast<void *>(&FBaseGetSize);
    gBaseLotVT[8] = reinterpret_cast<void *>(&FBaseGetType);
    gBaseLotVT[10] = reinterpret_cast<void *>(&FBaseGetRot);
    gBaseLotVT[12] = reinterpret_cast<void *>(&FBaseGetRoadH);
    gBaseLotVT[14] = reinterpret_cast<void *>(&FBaseHasRoad);
    gBaseLotVT[16] = reinterpret_cast<void *>(&FBaseGetHeights);
    gBaseLotVT[22] = reinterpret_cast<void *>(&FBaseMarkChanged);
    gBaseLotVT[23] = reinterpret_cast<void *>(&FBaseClearFlags);
    gBaseLotVT[24] = reinterpret_cast<void *>(&FBaseHasFlags);

    fill(gWinVT, 64);
    gWinVT[17] = reinterpret_cast<void *>(&FWinSetCursor);
    gWinVT[18] = reinterpret_cast<void *>(&FWinSetCursorPrio);
    gWinVT[46] = reinterpret_cast<void *>(&FWinSetAccel);

    fill(gMsgSrvVT, 12);
    gMsgSrvVT[3] = reinterpret_cast<void *>(&FMsgSrvSend);
    gMsgSrvVT[4] = reinterpret_cast<void *>(&FMsgSrvPost);

    fill(gMsgVT, 40);
    gMsgVT[4] = reinterpret_cast<void *>(&FMsgGetType);
    gMsgVT[9] = reinterpret_cast<void *>(&FMsgGetData1);

    fill(gSceneMgrVT, 16);
    gSceneMgrVT[7] = reinterpret_cast<void *>(&FSceneAdd);
    gSceneMgrVT[9] = reinterpret_cast<void *>(&FSceneRem);

    fill(gTerrainFxVT, 24);
    gTerrainFxVT[13] = reinterpret_cast<void *>(&FBuildOutline);

    fill(gFwVT, 8);
    gFwVT[5] = reinterpret_cast<void *>(&FFwGetService);

    fill(gComVT, 8);
    gComVT[3] = reinterpret_cast<void *>(&FComGetClass);
    gComVT[4] = reinterpret_cast<void *>(&FComGetFw);

    fill(gDirVT, 16);
    gDirVT[3] = reinterpret_cast<void *>(&FComGetClass);
    gDirVT[12] = reinterpret_cast<void *>(&FDirGetCom);

    fill(gStateSvcVT, 44);
    gStateSvcVT[33] = reinterpret_cast<void *>(&FSGGetSceneMgr);
    gStateSvcVT[40] = reinterpret_cast<void *>(&FSGGetTerrainFx);

    fill(gFamilyMgrVT, 16);
    gFamilyMgrVT[10] = reinterpret_cast<void *>(&FFamMgrByLot);
    gFamilyMgrVT[12] = reinterpret_cast<void *>(&FFamMgrByBiz);

    fill(gFamilyVT, 48);
    gFamilyVT[37] = reinterpret_cast<void *>(&FFamGetName);
    gFamilyVT[42] = reinterpret_cast<void *>(&FFamGetHome);
    gFamilyVT[44] = reinterpret_cast<void *>(&FFamGetBiz);

    fill(gGscVT, 16);
    gGscVT[6] = reinterpret_cast<void *>(&FGscGetHoodInfo);

    fill(gHoodInfoVT, 24);
    gHoodInfoVT[18] = reinterpret_cast<void *>(&FHoodInfoGetKind);

    fill(gToolbarVT, 90);
    gToolbarVT[45] = reinterpret_cast<void *>(&FToolbarHelp);
    gToolbarVT[82] = reinterpret_cast<void *>(&FToolbarShowDlg);

    fill(gUISvcMgrVT, 16);
    gUISvcMgrVT[5] = reinterpret_cast<void *>(&FUISvcMgrGet2);

    fill(gUISvc2VT, 24);
    gUISvc2VT[19] = reinterpret_cast<void *>(&FUISvc2GetSub);

    fill(gUISubVT, 8);
    gUISubVT[4] = reinterpret_cast<void *>(&FUISubRefresh);

    fill(gResMgrVT, 16);
    gResMgrVT[3] = reinterpret_cast<void *>(&FResMgrLoad);

    fill(gResBufVT, 8);
    gResBufVT[4] = reinterpret_cast<void *>(&FResBufQuery);

    fill(gIconVT, 4);
}

// RAII scope installing all cached service pointers in the mapped image.
struct ScopedEnv {
    difftest::Context &mCtx;
    void *savedGlobals, *savedMsgSrv, *savedSceneMgr, *savedStateSvc, *savedFw;
    void *savedToolbar, *savedUIMgr, *savedResMgr;
    bool savedLoaded;
    float savedSlope, savedOffset;
    uint8_t savedStrs[0x80];
    uint8_t savedBdStrs[0x60];
    uint8_t savedDir[0x64];
    int savedDirGuard;
    svcfx::AllocatorScope allocScope;

    explicit ScopedEnv(difftest::Context &ctx)
        : mCtx(ctx),
          savedGlobals(*ctx.image.At<void *>(0x10cc288)),
          savedMsgSrv(*ctx.image.At<void *>(0x10f519c)),
          savedSceneMgr(*ctx.image.At<void *>(0x10cc460)),
          savedStateSvc(*ctx.image.At<void *>(0x10cc458)),
          savedFw(*ctx.image.At<void *>(0x10c9378)),
          savedToolbar(*ctx.image.At<void *>(0x10cc28c)),
          savedUIMgr(*ctx.image.At<void *>(0x10cc2a0)),
          savedResMgr(*ctx.image.At<void *>(0x10f51a8)),
          savedLoaded(*ctx.image.At<bool>(0x10deef0)),
          savedSlope(*ctx.image.At<float>(0x1049aa8)),
          savedOffset(*ctx.image.At<float>(0x1049aac))
    {
        InitVTables();
        gEvents.reserve(2048);
        gRefEvents.reserve(256);
        gStrEvents.reserve(128);
        std::memcpy(savedStrs, mCtx.image.At<void>(0x10deefc), sizeof(savedStrs));
        new (mCtx.image.At<cRZString>(0x10deefc)) cRZString("housePlacementOKHighlight");
        new (mCtx.image.At<cRZString>(0x10def1c)) cRZString("housePlacementNotOKHighlight");
        new (mCtx.image.At<cRZString>(0x10def3c)) cRZString("roadIndicatorOK");
        new (mCtx.image.At<cRZString>(0x10def5c)) cRZString("roadIndicatorNotOK");
        std::memcpy(savedBdStrs, mCtx.image.At<void>(0x10dca58), sizeof(savedBdStrs));
        new (mCtx.image.At<cRZString>(0x10dca58)) cRZString("ResidentialLotHighlight");
        new (mCtx.image.At<cRZString>(0x10dca78)) cRZString("CommunityLotHighlight");
        new (mCtx.image.At<cRZString>(0x10dca98)) cRZString("DormLotHighlight");
        std::memcpy(savedDir, mCtx.image.At<void>(0x10c9390), sizeof(savedDir));
        savedDirGuard = *mCtx.image.At<int>(0x10c93f4);
        *mCtx.image.At<int>(0x10c93f4) = 1;
        std::memcpy(mCtx.image.At<void>(0x10c9390), &gDirObj, sizeof(void *));
        *mCtx.image.At<void *>(0x10cc288) = &gGlobalsObj;
        *mCtx.image.At<void *>(0x10f519c) = &gMsgSrvObj;
        *mCtx.image.At<void *>(0x10cc460) = &gSceneMgrObj;
        *mCtx.image.At<void *>(0x10cc458) = &gStateSvcObj;
        *mCtx.image.At<void *>(0x10c9378) = &gFwObj;
        *mCtx.image.At<void *>(0x10cc28c) = &gToolbarObj;
        *mCtx.image.At<void *>(0x10cc2a0) = &gUISvcMgrObj;
        *mCtx.image.At<void *>(0x10f51a8) = &gResMgrObj;
        *mCtx.image.At<bool>(0x10deef0) = true;
        *mCtx.image.At<float>(0x1049aa8) = 0.5f;
        *mCtx.image.At<float>(0x1049aac) = 3.0f;
    }
    ~ScopedEnv()
    {
        mCtx.image.At<cRZString>(0x10dca98)->~cRZString();
        mCtx.image.At<cRZString>(0x10dca78)->~cRZString();
        mCtx.image.At<cRZString>(0x10dca58)->~cRZString();
        std::memcpy(mCtx.image.At<void>(0x10dca58), savedBdStrs, sizeof(savedBdStrs));
        mCtx.image.At<cRZString>(0x10def5c)->~cRZString();
        mCtx.image.At<cRZString>(0x10def3c)->~cRZString();
        mCtx.image.At<cRZString>(0x10def1c)->~cRZString();
        mCtx.image.At<cRZString>(0x10deefc)->~cRZString();
        std::memcpy(mCtx.image.At<void>(0x10deefc), savedStrs, sizeof(savedStrs));
        *mCtx.image.At<void *>(0x10cc288) = savedGlobals;
        *mCtx.image.At<void *>(0x10f519c) = savedMsgSrv;
        *mCtx.image.At<void *>(0x10cc460) = savedSceneMgr;
        *mCtx.image.At<void *>(0x10cc458) = savedStateSvc;
        *mCtx.image.At<void *>(0x10c9378) = savedFw;
        *mCtx.image.At<void *>(0x10cc28c) = savedToolbar;
        *mCtx.image.At<void *>(0x10cc2a0) = savedUIMgr;
        *mCtx.image.At<void *>(0x10f51a8) = savedResMgr;
        *mCtx.image.At<bool>(0x10deef0) = savedLoaded;
        *mCtx.image.At<float>(0x1049aa8) = savedSlope;
        *mCtx.image.At<float>(0x1049aac) = savedOffset;
        std::memcpy(mCtx.image.At<void>(0x10c9390), savedDir, sizeof(savedDir));
        *mCtx.image.At<int>(0x10c93f4) = savedDirGuard;
    }
};

struct Snapshot {
    uint32_t ret = 0;
    std::vector<Ev> events;
    std::vector<Ev> refs;
    std::vector<std::string> strs;
    int32_t allocDelta = 0;
    bool operator==(const Snapshot &o) const
    {
        return ret == o.ret && events == o.events && refs == o.refs && strs == o.strs && allocDelta == o.allocDelta;
    }
};

void PopulateMoveLot(cTSUserToolMoveLot *t, bool initBase, bool moving, bool rotating, bool hoverMovable,
                     bool withLot, bool withWin)
{
    std::memset(&t->mPlaceNeighborhood, 0, 0xe8 - 0x78);
    t->mSceneGraphWin = withWin ? reinterpret_cast<cITSWinSceneGraph *>(&gWinObj) : nullptr;
    t->mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
    t->mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
    t->mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
    t->mTerrainFx = reinterpret_cast<cIGZUnknown *>(&gTerrainFxObj);
    t->mPlaceLotInitialized = initBase;
    t->mInitialized = initBase;
    t->mMoveInitialized = initBase;
    t->mMovingLot = moving;
    t->mRotatingLot = rotating;
    t->mHoverLotMovable = hoverMovable;
    t->mPlacementValid = false;
    t->mLotId = 10;
    t->mSelectedLot = withLot ? reinterpret_cast<cITSLotInfo *>(&gLotA) : nullptr;
    t->mTargetOrigin[0] = 5;
    t->mTargetOrigin[1] = 6;
    t->mTargetRotation = 1;
    t->mRotateStartWorldXY[0] = 50.0f;
    t->mRotateStartWorldXY[1] = 60.0f;
    t->mEdgeEnabled[0] = true; t->mEdgeEnabled[1] = false; t->mEdgeEnabled[2] = false; t->mEdgeEnabled[3] = false;
    t->mEdgeHeights[0] = 24.0f; t->mEdgeHeights[1] = 25.0f; t->mEdgeHeights[2] = 26.0f; t->mEdgeHeights[3] = 27.0f;
}

template <class F> void CompareMoveLotCase(difftest::Context &ctx, const char *label, bool checkBytes, F &&fn)
{
    ctx.Mark(label);
    ++ctx.cases;
    alignas(cTSUserToolMoveLot) uint8_t origBuf[sizeof(cTSUserToolMoveLot)];
    alignas(cTSUserToolMoveLot) uint8_t ourBuf[sizeof(cTSUserToolMoveLot)];
    std::memset(origBuf, 0xcd, sizeof(origBuf));
    std::memset(ourBuf, 0xcd, sizeof(ourBuf));

    using CtorFn = void(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto *orig = reinterpret_cast<cTSUserToolMoveLot *>(origBuf);
    auto *ours = new (ourBuf) cTSUserToolMoveLot();
    ctx.Original<CtorFn>(0x6ad636)(orig);

    ResetFakes();
    const Snapshot sOrig = fn(orig, true);
    ResetFakes();
    const Snapshot sOurs = fn(ours, false);

    if (!(sOrig == sOurs)) {
        ctx.Fail("MoveLot mismatch [%s]: ret %u vs %u, ev %zu vs %zu, ref %zu vs %zu, str %zu vs %zu, alloc %d vs %d",
                 label, sOrig.ret, sOurs.ret, sOrig.events.size(), sOurs.events.size(),
                 sOrig.refs.size(), sOurs.refs.size(), sOrig.strs.size(), sOurs.strs.size(),
                 sOrig.allocDelta, sOurs.allocDelta);
        for (size_t i = 0; i < sOrig.events.size() && i < sOurs.events.size(); ++i) {
            if (sOrig.events[i] != sOurs.events[i]) {
                ctx.Fail("  ev[%zu]: {%u,%u,%u,%u} vs {%u,%u,%u,%u}", i,
                         sOrig.events[i][0], sOrig.events[i][1], sOrig.events[i][2], sOrig.events[i][3],
                         sOurs.events[i][0], sOurs.events[i][1], sOurs.events[i][2], sOurs.events[i][3]);
                break;
            }
        }
        for (size_t i = 0; i < sOrig.refs.size() && i < sOurs.refs.size(); ++i) {
            if (sOrig.refs[i] != sOurs.refs[i]) {
                ctx.Fail("  ref[%zu]: {%u,%u} vs {%u,%u}", i,
                         sOrig.refs[i][0], sOrig.refs[i][1], sOurs.refs[i][0], sOurs.refs[i][1]);
                break;
            }
        }
    }
    if (checkBytes) {
        for (size_t off : {size_t(0x0c), size_t(0xe8), size_t(0xe9), size_t(0xea), size_t(0xeb), size_t(0xec),
                           size_t(0x110), size_t(0x114), size_t(0x118), size_t(0x11c), size_t(0x120),
                           size_t(0x124), size_t(0x128)}) {
            if (origBuf[off] != ourBuf[off]) {
                ctx.Fail("MoveLot field mismatch [%s] at +0x%zx", label, off);
            }
        }
    }

    ours->~cTSUserToolMoveLot();
    ctx.Original<DtorFn>(0x6ad685)(orig);
}

// Helper to temporarily patch vtable slots on BOTH 0xdeb1d4 and our MoveLot vtable for self-dispatch testing.
struct ScopedMoveLotVTPatch {
    void **gameVt;
    void **ourVt;
    void *savedGame[44];
    void *savedOur[44];
    DWORD oldProt = 0;

    explicit ScopedMoveLotVTPatch(difftest::Context &ctx)
        : gameVt(ctx.image.At<void *>(cTSUserToolMoveLot::kVTable)), ourVt(vtpair::OurTable(cTSUserToolMoveLot::kVTable))
    {
        VirtualProtect(gameVt, sizeof(savedGame), PAGE_READWRITE, &oldProt);
        DWORD tmp = 0;
        VirtualProtect(ourVt, sizeof(savedOur), PAGE_READWRITE, &tmp);
        std::memcpy(savedGame, gameVt, sizeof(savedGame));
        std::memcpy(savedOur, ourVt, sizeof(savedOur));
    }
    void Patch(size_t slot, void *fn)
    {
        gameVt[slot] = fn;
        ourVt[slot] = fn;
    }
    ~ScopedMoveLotVTPatch()
    {
        std::memcpy(gameVt, savedGame, sizeof(savedGame));
        std::memcpy(ourVt, savedOur, sizeof(savedOur));
        DWORD tmp = 0;
        VirtualProtect(gameVt, sizeof(savedGame), oldProt, &tmp);
    }
};

struct ScopedBulldozeLotVTPatch {
    void **gameVt;
    void **ourVt;
    void *savedGame[38];
    void *savedOur[38];
    DWORD oldProt = 0;

    explicit ScopedBulldozeLotVTPatch(difftest::Context &ctx)
        : gameVt(ctx.image.At<void *>(cTSUserToolBulldozeLot::kVTable)), ourVt(vtpair::OurTable(cTSUserToolBulldozeLot::kVTable))
    {
        VirtualProtect(gameVt, sizeof(savedGame), PAGE_READWRITE, &oldProt);
        DWORD tmp = 0;
        VirtualProtect(ourVt, sizeof(savedOur), PAGE_READWRITE, &tmp);
        std::memcpy(savedGame, gameVt, sizeof(savedGame));
        std::memcpy(savedOur, ourVt, sizeof(savedOur));
    }
    void Patch(size_t slot, void *fn)
    {
        gameVt[slot] = fn;
        ourVt[slot] = fn;
    }
    ~ScopedBulldozeLotVTPatch()
    {
        std::memcpy(gameVt, savedGame, sizeof(savedGame));
        std::memcpy(ourVt, savedOur, sizeof(savedOur));
        DWORD tmp = 0;
        VirtualProtect(gameVt, sizeof(savedGame), oldProt, &tmp);
    }
};

} // namespace

// ---- PlaceLotBase helper tests (0x7abce5, 0x7ac426, 0x7ac78f, 0x7ac8f2) ----------------------------------------

DIFF_TEST(PlaceLotHelpers_FlattenBeachEdge, 0x7abce5)
{
    ScopedEnv env(ctx);
    using Fn = void(__thiscall *)(cTSUserToolPlaceLotBase *, const int32_t *, int32_t);
    auto origFn = ctx.Original<Fn>(0x7abce5);

    cTSUserToolPlaceLotBase tool;
    tool.mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);

    const int32_t rects[][4] = {
        {2, 3, 7, 6},
        {1, 1, 5, 5},
        {2, 3, 6, 7},
    };
    const float waters[] = {20.0f, 20.1f, 3.0f};

    for (const auto &r : rects) {
        for (int32_t edge = 0; edge < 4; ++edge) {
            for (float wl : waters) {
                ++ctx.cases;
                auto run = [&](bool isOrig) {
                    ResetFakes();
                    gWaterLevel = wl;
                    gDefaultHeight = wl + 2.0f;
                    gHeightOverrides.push_back({3, 4, wl - 1.5f});
                    gHeightOverrides.push_back({4, 3, wl - 0.5f});
                    gHeightOverrides.push_back({2, 4, wl});
                    if (isOrig) origFn(&tool, r, edge);
                    else cTSUserToolPlaceLotHelpers::FlattenBeachEdge(&tool, r, edge);
                    return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
                };
                if (!(run(true) == run(false))) ctx.Fail("FlattenBeachEdge mismatch edge=%d wl=%.1f", edge, wl);
            }
        }
    }
}

DIFF_TEST(PlaceLotHelpers_RemoveRemovableOccupants, 0x7ac426)
{
    ScopedEnv env(ctx);
    using Fn = void(__thiscall *)(cTSUserToolPlaceLotBase *, const int32_t *);
    auto origFn = ctx.Original<Fn>(0x7ac426);

    cTSUserToolPlaceLotBase tool;
    tool.mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
    const int32_t rect[4] = {2, 3, 6, 8};

    for (int mode = 0; mode < 5; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            if (mode == 0) gOccMgrFindOk = false;
            else if (mode == 1) { gOccList = {}; }
            else if (mode == 2) { gOccList = {&gOccA, &gOccB}; gOccIntersectA = true; gProdRemovableA = true; gOccIntersectB = false; }
            else if (mode == 3) { gOccList = {&gOccA, &gOccB}; gOccIntersectA = true; gProdRemovableA = false; gOccIntersectB = true; gOccProdNullB = true; }
            else { gOccList = {&gOccA, &gOccB}; gOccIntersectA = true; gProdRemovableA = true; gOccIntersectB = true; gProdRemovableB = true; }

            AllocationCounter ac;
            if (isOrig) origFn(&tool, rect);
            else cTSUserToolPlaceLotHelpers::RemoveRemovableOccupants(&tool, rect);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("RemoveRemovableOccupants mismatch mode=%d ev=%zu/%zu ref=%zu/%zu alloc=%d/%d",
                     mode, sO.events.size(), sU.events.size(), sO.refs.size(), sU.refs.size(),
                     sO.allocDelta, sU.allocDelta);
        }
    }
}

DIFF_TEST(PlaceLotHelpers_UpdateLotTerrainType, 0x7ac78f)
{
    ScopedEnv env(ctx);
    using Fn = void(__thiscall *)(cTSUserToolPlaceLotBase *, cITSLotInfo *);
    auto origFn = ctx.Original<Fn>(0x7ac78f);

    cTSUserToolPlaceLotBase tool;
    tool.mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
    auto *const lot = reinterpret_cast<cITSLotInfo *>(&gLotA);

    for (int mode = 0; mode < 3; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            if (mode == 0) gRectTypeWeights = {};
            else if (mode == 1) { gRectTypeWeights = {5}; gTypeAltName = "Desert"; }
            else { gRectTypeWeights = {7, 3}; gTypeAltName = "LushTerrainLongNamePastSSO"; }
            AllocationCounter ac;
            if (isOrig) origFn(&tool, lot);
            else cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(&tool, lot);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("UpdateLotTerrainType mismatch mode=%d ev=%zu/%zu str=%zu/%zu alloc=%d/%d",
                     mode, sO.events.size(), sU.events.size(), sO.strs.size(), sU.strs.size(),
                     sO.allocDelta, sU.allocDelta);
        }
    }
}

DIFF_TEST(PlaceLotHelpers_SnapRoadsInRect, 0x7ac8f2)
{
    ScopedEnv env(ctx);
    using Fn = void(__thiscall *)(cTSUserToolPlaceLotBase *, const int32_t *);
    auto origFn = ctx.Original<Fn>(0x7ac8f2);

    cTSUserToolPlaceLotBase tool;
    const int32_t rect[4] = {3, 4, 9, 10};
    for (int hasMgr = 0; hasMgr < 2; ++hasMgr) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            tool.mOccupantMgr = hasMgr ? reinterpret_cast<cIGZUnknown *>(&gOccMgrObj) : nullptr;
            if (isOrig) origFn(&tool, rect);
            else cTSUserToolPlaceLotHelpers::SnapRoadsInRect(&tool, rect);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("SnapRoadsInRect mismatch hasMgr=%d", hasMgr);
    }
}

// ---- cTSUserToolMoveLot tests -----------------------------------------------------------------------------------

DIFF_TEST(MoveLot_LifetimeAndFactory, 0x6ad636)
{
    ScopedEnv env(ctx);
    using CtorFn = cTSUserToolMoveLot *(__thiscall *)(void *);
    using FactoryFn = cTSUserToolMoveLot *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    auto origCtor = ctx.Original<CtorFn>(0x6ad636);
    auto origFactory = ctx.Original<FactoryFn>(0x6adc40);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x6ad6de);

    // Check 4-way ctor/dtor (flags 0 and 1) and AllocationCounter == 0.
    for (int withLot = 0; withLot < 2; ++withLot) {
        for (int origBuild = 0; origBuild < 2; ++origBuild) {
            for (int origDestroy = 0; origDestroy < 2; ++origDestroy) {
                ++ctx.cases;
                AllocationCounter ac;
                ResetFakes();
                cTSUserToolMoveLot *p = origBuild ? origFactory() : cTSUserToolMoveLot::Create();
                if (!p) { ctx.Fail("MoveLot factory null"); continue; }
                if (origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Original, cTSUserToolMoveLot::kVTable))
                    ctx.Fail("MoveLot orig vtable mismatch");
                if (!origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Ours, cTSUserToolMoveLot::kVTable))
                    ctx.Fail("MoveLot our vtable mismatch");
                if (p->mShowCursor || p->mMoveInitialized || p->mMovingLot || p->mRotatingLot ||
                    p->mHoverLotMovable || p->mPlacementValid || p->mSelectedLot != nullptr) {
                    ctx.Fail("MoveLot ctor field state mismatch");
                }
                if (withLot) p->mSelectedLot = reinterpret_cast<cITSLotInfo *>(&gLotA);
                if (origDestroy) origDelDtor(p, 1);
                else delete p;
                if (ac.Blocks() != 0) ctx.Fail("MoveLot lifetime alloc leak");
                if (withLot && gRefEvents.size() != 1) ctx.Fail("MoveLot dtor did not release mSelectedLot");
            }
        }
    }

    // Check flags == 0 (non-deleting) + placement ctor parity.
    ++ctx.cases;
    alignas(cTSUserToolMoveLot) uint8_t b0[sizeof(cTSUserToolMoveLot)];
    alignas(cTSUserToolMoveLot) uint8_t b1[sizeof(cTSUserToolMoveLot)];
    std::memset(b0, 0xaa, sizeof(b0));
    std::memset(b1, 0xaa, sizeof(b1));
    origCtor(b0);
    new (b1) cTSUserToolMoveLot();
    for (size_t off : {size_t(0x0c), size_t(0xe8), size_t(0xe9), size_t(0xea), size_t(0xeb), size_t(0xec),
                       size_t(0x114)}) {
        if (b0[off] != b1[off]) ctx.Fail("MoveLot placement ctor byte mismatch at +0x%zx", off);
    }
    origDelDtor(b0, 0);
    cTSUserToolMoveLotAdapters::DeletingDestructor(reinterpret_cast<cTSUserToolMoveLot *>(b1), nullptr, 0);
    {
        ++ctx.cases;
        AllocationCounter ac;
        cTSUserToolMoveLot *p = cTSUserToolMoveLot::Create();
        cTSUserToolMoveLotAdapters::DeletingDestructor(p, nullptr, 1);
        if (ac.Blocks() != 0) ctx.Fail("MoveLot adapter deleting dtor leak");
    }
}

DIFF_TEST(MoveLot_VirtualSlotsAndHelpers, 0x6adcfd)
{
    ScopedEnv env(ctx);
    ScopedMoveLotVTPatch vtp(ctx);
    vtp.Patch(20, reinterpret_cast<void *>(&FSelfWorldToTile));
    vtp.Patch(21, reinterpret_cast<void *>(&FSelfIsValidTile));
    vtp.Patch(24, reinterpret_cast<void *>(&FSelfPickLotName));
    vtp.Patch(28, reinterpret_cast<void *>(&FSelfPickGround));
    vtp.Patch(38, reinterpret_cast<void *>(&FSelfAlignEdges));

    // vf15: class id
    CompareMoveLotCase(ctx, "vf15", false, [&](cTSUserToolMoveLot *t, bool isOrig) {
        const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x6adc75)(t)
                                  : t->UnidentifiedSlot15();
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // vf4: Init
    CompareMoveLotCase(ctx, "vf4", true, [&](cTSUserToolMoveLot *t, bool isOrig) {
        PopulateMoveLot(t, false, false, false, false, false, true);
        const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6adcfd)(t, 0x123u)
                                  : t->Init(0x123u);
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // vf5: Shutdown (uninit, init not moving, init moving with lot)
    for (int m = 0; m < 3; ++m) {
        CompareMoveLotCase(ctx, "vf5", true, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, m > 0, m == 2, true, true, m > 0, true);
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6adff4)(t)
                                      : t->Shutdown();
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf10: a2!=0, null msg, cancel 0x8ca297e2, rotate +1 / -1, unknown msg
    for (int m = 0; m < 7; ++m) {
        CompareMoveLotCase(ctx, "vf10", true, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, true, true, true, true, true);
            TaggedFake msgObj{gMsgVT, 999};
            const uint32_t a1 = (m == 1) ? 0u : reinterpret_cast<uint32_t>(&msgObj);
            uint32_t a2 = 0u;
            if (m == 0) a2 = 1u;
            else if (m == 2) a2 = 0x100u;
            else if (m == 3) { gMsgTypeIn = 0x8ca297e2u; }
            else if (m == 4) { gMsgTypeIn = 0xacb3a629u; gMsgData1In = 1; }
            else if (m == 5) { gMsgTypeIn = 0xacb3a629u; gMsgData1In = -1; }
            else { gMsgTypeIn = 0x12345678u; }
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x6ade02)(t, a1, a2) & 0xffu)
                                      : (t->UnidentifiedSlot10(a1, a2) & 0xffu);
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf17: dispatch 3, 4, 5, other
    for (uint32_t ev : {3u, 4u, 5u, 9u}) {
        CompareMoveLotCase(ctx, "vf17", true, [&, ev](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, false, false, false, false, true);
            const int32_t pos[2] = {10, 20};
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(0x6adec8)(t, 0, ev, pos) & 0xffu)
                                      : (t->OnMouseEventInternal(0, ev, pos) & 0xffu);
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // OnLeftDown (0x6ad700): !moving && !hover, !moving && hover, moving && !pick, moving && pick
    for (int m = 0; m < 4; ++m) {
        CompareMoveLotCase(ctx, "OnLeftDown", true, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, m >= 2, false, m == 1, m >= 2, true);
            gPickGroundOk = (m == 3);
            const int32_t pos[2] = {40, 50};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x6ad700)(t, pos);
            else t->OnLeftDown(pos);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // OnMouseMove (0x6ad759): null win, !moving miss, !moving unmovable, !moving movable, moving !rot pick, moving !rot miss, moving rot
    for (int m = 0; m < 7; ++m) {
        CompareMoveLotCase(ctx, "OnMouseMove", true, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, m >= 4, m == 6, false, m >= 4, m != 0);
            gPickLotOk = (m != 1);
            gLotHasResA = (m != 2);
            gPickGroundOk = (m != 5);
            gPickGroundXY[0] = 80.0f; gPickGroundXY[1] = 90.0f;
            const int32_t pos[2] = {15, 25};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x6ad759)(t, pos);
            else t->OnMouseMove(pos);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // IsLotMovable (0x6adddd): null hood, null lot, res false, res true
    for (int m = 0; m < 4; ++m) {
        CompareMoveLotCase(ctx, "IsLotMovable", false, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, false, false, false, false, true);
            if (m == 0) t->mPlaceNeighborhood = nullptr;
            gLotAMissing = (m == 1);
            gLotHasResA = (m == 3);
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *, int32_t)>(0x6adddd)(t, 10)
                                      : t->IsLotMovable(10);
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // ComputeTargetRect (0x6adc7b): null lot, even rot, odd rot
    for (int m = 0; m < 3; ++m) {
        CompareMoveLotCase(ctx, "ComputeTargetRect", false, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, true, false, true, m != 0, true);
            t->mTargetRotation = (m == 2) ? 1 : 2;
            gBaseRotA = 0;
            int32_t rect[4] = {-1, -1, -1, -1};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, int32_t *)>(0x6adc7b)(t, rect);
            else t->ComputeTargetRect(rect);
            gEvents.push_back({200, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                               static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // PostCurrentLotState (0x6adf03): null lot, with lot
    for (int m = 0; m < 2; ++m) {
        CompareMoveLotCase(ctx, "PostCurrentLotState", false, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, true, false, true, m == 1, true);
            if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x6adf03)(t);
            else t->PostCurrentLotState();
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // UpdateRotationDrag (0x6adf57): pick miss, short drag, same orient, all 4 new orientations
    const float dragCoords[][2] = {{50.0f, 60.0f}, {51.0f, 61.0f}, {10.0f, 60.0f}, {50.0f, 100.0f}, {100.0f, 60.0f}, {50.0f, 10.0f}};
    for (int m = 0; m < 7; ++m) {
        CompareMoveLotCase(ctx, "UpdateRotationDrag", true, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, true, true, true, true, true);
            gPickGroundOk = (m != 0);
            if (m > 0) {
                gPickGroundXY[0] = dragCoords[m - 1][0];
                gPickGroundXY[1] = dragCoords[m - 1][1];
            }
            if (m == 2) t->mTargetRotation = 2; // test same orient
            const int32_t pos[2] = {10, 20};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x6adf57)(t, pos);
            else t->UpdateRotationDrag(pos);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // CanPlaceRotatedLot (0x6add16) & RefreshPreview (0x6adb89)
    for (int m = 0; m < 4; ++m) {
        CompareMoveLotCase(ctx, "CanPlaceRotatedLot", false, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, true, false, true, m != 0, true);
            gOverlapFound = (m == 1);
            if (m == 2) { gBaseRoadMaskA = 0x02; t->mEdgeEnabled[0] = true; t->mTargetRotation = 0; }
            if (m == 3) { gBaseRoadMaskA = 0x01; t->mEdgeEnabled[1] = true; t->mEdgeEnabled[0] = false; t->mTargetRotation = 1; }
            const int32_t rect[4] = {5, 6, 8, 11};
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *, const int32_t *)>(0x6add16)(t, rect)
                                      : t->CanPlaceRotatedLot(rect);
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    CompareMoveLotCase(ctx, "RefreshPreview", true, [&](cTSUserToolMoveLot *t, bool isOrig) {
        PopulateMoveLot(t, true, true, false, true, true, true);
        t->mTargetRotation = 1;
        gBaseRotA = 0;
        gBaseRoadMaskA = 0x05;
        if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x6adb89)(t);
        else t->RefreshPreview();
        return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
    });
    CompareMoveLotCase(ctx, "RefreshPreview_NonZeroBaseRot", true, [&](cTSUserToolMoveLot *t, bool isOrig) {
        PopulateMoveLot(t, true, true, false, true, true, true);
        t->mTargetRotation = 2;
        gBaseRotA = 1;
        gBaseRoadMaskA = 0x01;
        if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x6adb89)(t);
        else t->RefreshPreview();
        return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
    });

    // OnLeftUp (0x6ad86a): null lot, !moving !hover, !moving hover, moving invalid
    for (int m = 0; m < 4; ++m) {
        CompareMoveLotCase(ctx, "OnLeftUp", true, [&, m](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, m >= 3, true, m >= 2, m != 0, true);
            gOverlapFound = (m == 3);
            const int32_t pos[2] = {10, 20};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x6ad86a)(t, pos);
            else t->OnLeftUp(pos);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
}

// Dedicated test for OnLeftUp placement-commit path (when CanPlaceLot succeeds via real road check).
DIFF_TEST(MoveLot_OnLeftUpCommit, 0x6ad86a)
{
    ScopedEnv env(ctx);
    ScopedMoveLotVTPatch vtp(ctx);
    vtp.Patch(21, reinterpret_cast<void *>(&FSelfIsValidTile));
    vtp.Patch(38, reinterpret_cast<void *>(&FSelfAlignEdges));

    static void *sRoadVT[28] = {};
    static void *sRoadOccVT[20] = {};

    struct CommitFakes {
        static TaggedFake &Road()
        {
            static TaggedFake r{sRoadVT, 701};
            return r;
        }
        static TaggedFake &RoadOcc()
        {
            static TaggedFake ro{sRoadOccVT, 700};
            return ro;
        }
        static bool __fastcall RoadHasConn(TaggedFake *, void *, uint32_t side) { return side == 1 || side == 3; }
        static void __fastcall RoadCorners(TaggedFake *, void *, const void *, cTSNHoodRoadTileCoordVector *out)
        {
            out->clear();
        }
        static bool __fastcall RoadOccQI(TaggedFake *, void *, uint32_t iid, void **out)
        {
            if (iid == 0xabd4c3f4u) { *out = &Road(); return true; }
            *out = nullptr;
            return false;
        }
        static void __fastcall RoadOccBounds(TaggedFake *, void *, int32_t *out)
        {
            out[0] = 5; out[1] = 6; out[2] = 6; out[3] = 11;
        }
        static bool __fastcall RoadOccIntersect(TaggedFake *, void *, const float *, const float *) { return false; }
        static void *__fastcall RoadOccProd(TaggedFake *, void *) { return nullptr; }
        static uint32_t __fastcall RoadOccFlag(TaggedFake *, void *) { return 0; }
        static bool __fastcall OccMgrFind(TaggedFake *, void *, const int32_t *, uint8_t mask, ServiceRefVector *out)
        {
            if (out) out->ReleaseAndFree();
            if (mask == 0x0f) return false;
            if (mask == 9) return false;
            if (out) out->PushBack(&RoadOcc());
            return true;
        }
        static bool __fastcall BaseGetHeights(TaggedFake *, void *, LotHeightVector *out)
        {
            out->clear();
            for (int i = 0; i < 4 * 6; ++i) out->push_back(0.0f);
            return true;
        }
    };

    sRoadVT[1] = reinterpret_cast<void *>(&FAddRef);
    sRoadVT[2] = reinterpret_cast<void *>(&FRelease);
    sRoadVT[18] = reinterpret_cast<void *>(&CommitFakes::RoadHasConn);
    sRoadVT[26] = reinterpret_cast<void *>(&CommitFakes::RoadCorners);
    sRoadOccVT[0] = reinterpret_cast<void *>(&CommitFakes::RoadOccQI);
    sRoadOccVT[1] = reinterpret_cast<void *>(&FAddRef);
    sRoadOccVT[2] = reinterpret_cast<void *>(&FRelease);
    sRoadOccVT[8] = reinterpret_cast<void *>(&CommitFakes::RoadOccBounds);
    sRoadOccVT[9] = reinterpret_cast<void *>(&CommitFakes::RoadOccIntersect);
    sRoadOccVT[12] = reinterpret_cast<void *>(&CommitFakes::RoadOccProd);
    sRoadOccVT[13] = reinterpret_cast<void *>(&CommitFakes::RoadOccFlag);
    gOccMgrVT[10] = reinterpret_cast<void *>(&CommitFakes::OccMgrFind);
    gBaseLotVT[16] = reinterpret_cast<void *>(&CommitFakes::BaseGetHeights);

    for (int mode = 0; mode < 2; ++mode) {
        CompareMoveLotCase(ctx, mode == 0 ? "commit_plain" : "commit_beach_apt", true, [&, mode](cTSUserToolMoveLot *t, bool isOrig) {
            PopulateMoveLot(t, true, true, true, true, true, true);
            t->mTargetOrigin[0] = 5; t->mTargetOrigin[1] = 6; t->mTargetRotation = 0;
            t->mEdgeEnabled[0] = true; t->mEdgeEnabled[1] = false; t->mEdgeEnabled[2] = false; t->mEdgeEnabled[3] = false;
            t->mEdgeHeights[0] = 25.0f;
            gBaseRotA = 0;
            gBaseSizeA[0] = 3; gBaseSizeA[1] = 5;
            gBaseRoadMaskA = 0x01;
            gBaseHasFlag80A = (mode == 1);
            gBaseLotTypeA = (mode == 1) ? 8u : 0u;
            gLotConnCountA = (mode == 1) ? 2 : 0;
            gLotConnsA = {20, 999};
            gWaterLevel = 20.0f;
            gDefaultHeight = 25.0f;
            if (mode == 1) {
                gHeightOverrides.push_back({8, 6, 19.0f});
            }
            const int32_t pos[2] = {10, 20};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x6ad86a)(t, pos);
            else t->OnLeftUp(pos);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
    gOccMgrVT[10] = reinterpret_cast<void *>(&FOccMgrFind);
    gBaseLotVT[16] = reinterpret_cast<void *>(&FBaseGetHeights);
}

// ---- cTSUserToolBulldozeLot tests -------------------------------------------------------------------------------

DIFF_TEST(BulldozeLot_LifetimeAndFactory, 0x68606f)
{
    ScopedEnv env(ctx);
    using FactoryFn = cTSUserToolBulldozeLot *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    auto origFactory = ctx.Original<FactoryFn>(0x6865c0);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x686096);

    for (int origBuild = 0; origBuild < 2; ++origBuild) {
        for (int origDestroy = 0; origDestroy < 2; ++origDestroy) {
            ++ctx.cases;
            AllocationCounter ac;
            ResetFakes();
            cTSUserToolBulldozeLot *p = origBuild ? origFactory() : cTSUserToolBulldozeLot::Create();
            if (!p) { ctx.Fail("BulldozeLot factory null"); continue; }
            if (origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Original, cTSUserToolBulldozeLot::kVTable))
                ctx.Fail("BulldozeLot orig vtable mismatch");
            if (!origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Ours, cTSUserToolBulldozeLot::kVTable))
                ctx.Fail("BulldozeLot our vtable mismatch");
            if (p->mCanceled) ctx.Fail("BulldozeLot mCanceled not false");
            if (origDestroy) origDelDtor(p, 1);
            else delete p;
            if (ac.Blocks() != 0) ctx.Fail("BulldozeLot lifetime alloc leak");
        }
    }
    {
        ++ctx.cases;
        alignas(cTSUserToolBulldozeLot) uint8_t b[sizeof(cTSUserToolBulldozeLot)];
        new (b) cTSUserToolBulldozeLot();
        cTSUserToolBulldozeLotAdapters::DeletingDestructor(reinterpret_cast<cTSUserToolBulldozeLot *>(b), nullptr, 0);
        AllocationCounter ac;
        cTSUserToolBulldozeLot *p = cTSUserToolBulldozeLot::Create();
        cTSUserToolBulldozeLotAdapters::DeletingDestructor(p, nullptr, 1);
        if (ac.Blocks() != 0) ctx.Fail("BulldozeLot adapter deleting dtor leak");
    }
}

DIFF_TEST(BulldozeLot_SlotsAndHelpers, 0x686723)
{
    ScopedEnv env(ctx);
    shape::StandIn strStand(0x1d0e90u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);
    ScopedBulldozeLotVTPatch vtp(ctx);
    vtp.Patch(23, reinterpret_cast<void *>(&FSelfPickLot));
    vtp.Patch(24, reinterpret_cast<void *>(&FSelfPickLotName));
    vtp.Patch(35, reinterpret_cast<void *>(&FSelfAddHL));
    vtp.Patch(36, reinterpret_cast<void *>(&FSelfRemHL));

    auto cmpTool = [&](const char *label, auto &&fn) {
        ctx.Mark(label);
        ++ctx.cases;
        cTSUserToolBulldozeLot orig, ours;
        ResetFakes();
        const Snapshot a = fn(&orig, true);
        ResetFakes();
        const Snapshot b = fn(&ours, false);
        if (!(a == b)) ctx.Fail("BulldozeLot mismatch [%s]", label);
    };

    // vf5 (folded 0x68682e, unhooked): win null and non-null
    for (int hasWin = 0; hasWin < 2; ++hasWin) {
        cmpTool("vf5", [&, hasWin](cTSUserToolBulldozeLot *t, bool isOrig) {
            t->mSceneGraphWin = hasWin ? reinterpret_cast<cITSWinSceneGraph *>(&gWinObj) : nullptr;
            t->mInitialized = false;
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x68682e)(t) : t->Shutdown();
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf10 (folded 0x686678, unhooked) & vf14 (folded 0x6865bc, 4 B unhooked)
    for (uint32_t mt : {0x8ca297e2u, 0x11112222u}) {
        cmpTool("vf10_14", [&, mt](cTSUserToolBulldozeLot *t, bool isOrig) {
            gMsgTypeIn = mt;
            t->mCanceled = false;
            TaggedFake msg{gMsgVT, 1};
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x686678)(t, reinterpret_cast<uint32_t>(&msg), 0) & 0xffu)
                                      : (t->UnidentifiedSlot10(reinterpret_cast<uint32_t>(&msg), 0) & 0xffu);
            const uint32_t f14 = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6865bc)(t) : t->UnidentifiedSlot14();
            gEvents.push_back({200, f14});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf15 (0x6865f5)
    cmpTool("vf15", [&](cTSUserToolBulldozeLot *t, bool isOrig) {
        const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x6865f5)(t) : t->UnidentifiedSlot15();
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // GetLotHighlightStyle (0x6865fb): null hood, null lot, type 0/1/2
    for (int m = 0; m < 5; ++m) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gHoodNull = (m == 0);
            gLotAMissing = (m == 1);
            gBaseLotTypeA = (m == 2) ? 0u : ((m == 3) ? 1u : 2u);
            cRZString out("old");
            const bool ok = isOrig ? ctx.Original<bool(__stdcall *)(int32_t, cRZString *)>(0x6865fb)(10, &out)
                                   : cTSUserToolBulldozeLot::GetLotHighlightStyle(10, &out);
            gStrEvents.emplace_back(out.mString);
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("GetLotHighlightStyle mismatch mode=%d", m);
    }

    // vf17 (0x686723): event 3 (same lot, new lot 0, new lot 10), event 4 (pick miss, pick hit), event 9
    for (int m = 0; m < 6; ++m) {
        cmpTool("vf17", [&, m](cTSUserToolBulldozeLot *t, bool isOrig) {
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mHoveredLotId = (m == 0) ? 10 : 99;
            gPickLotOk = (m != 3);
            gPickLotId = (m == 1) ? 0 : 10;
            gBaseLotTypeA = 1;
            const uint32_t ev = (m < 3) ? 3u : ((m < 5) ? 4u : 9u);
            const int32_t pos[2] = {33, 44};
            gDialogReturn = 0;
            const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(0x686723)(t, 0, ev, pos)
                                      : t->OnMouseEventInternal(0, ev, pos);
            gEvents.push_back({201, static_cast<uint32_t>(t->mHoveredLotId)});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
}

DIFF_TEST(BulldozeLot_ConfirmAndBulldozeLot, 0x6860b8)
{
    ScopedEnv env(ctx);
    shape::StandIn strStand(0x1d0e90u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);
    using Fn = void(__stdcall *)(int32_t);
    auto origFn = ctx.Original<Fn>(0x6860b8);

    for (int m = 0; m < 11; ++m) {
        ctx.Mark(m == 0 ? "bd_m0" : (m == 1 ? "bd_m1" : (m == 2 ? "bd_m2" : (m == 3 ? "bd_m3" : (m == 4 ? "bd_m4" : (m == 5 ? "bd_m5" : (m == 6 ? "bd_m6" : (m == 7 ? "bd_m7" : (m == 8 ? "bd_m8" : (m == 9 ? "bd_m9" : "bd_m10"))))))))));
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gHoodNull = (m == 0);
            gLotAMissing = (m == 1);
            gFamilyNull = !(m >= 2 && m <= 5);
            gFamHomeLot = 10;
            gFamBizLot = (m == 2 || m == 3) ? 30 : 10;
            gBizLotNull = (m == 3);
            gHoodKind = (m == 5) ? 2u : 1u;
            gBizFamilyNull = (m != 6);
            gBaseLotTypeA = (m == 7 || m == 10) ? 8u : 0u;
            gLotConnCountA = (m == 7) ? 1 : 0;
            gDialogReturn = (m == 9) ? 0x5301814cu : 0u;
            gResLoadOk = (m != 8);

            if (isOrig) ctx.Mark("bd_orig");
            else ctx.Mark("bd_ours");
            AllocationCounter ac;
            if (isOrig) origFn(10);
            else cTSUserToolBulldozeLot::ConfirmAndBulldozeLot(10);
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("ConfirmAndBulldozeLot mismatch mode=%d ev=%zu/%zu ref=%zu/%zu str=%zu/%zu alloc=%d/%d",
                     m, sO.events.size(), sU.events.size(), sO.refs.size(), sU.refs.size(),
                     sO.strs.size(), sU.strs.size(), sO.allocDelta, sU.allocDelta);
        }
    }
}
