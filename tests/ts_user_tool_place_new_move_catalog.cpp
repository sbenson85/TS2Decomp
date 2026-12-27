// Differential tests for Lane 261221ab:
//   - cTSUserToolPlaceLotBase::AlignSurroundingEdgeOccupants (0x7aaf1b, 341 B, in src/ts/UserToolsPlaceLotHelpers.cpp).
//   - cTSUserToolPlaceNewLot (src/ts/cTSUserToolPlaceNewLot.{h,cpp}, vtable 0xdeafa0 +0, 0xdeb054 +0xe8, 0x130 B):
//     ctor 0x6abee3, Create 0x6abf8c, dtor 0x6abf3f, vf16 0x6abf5f, folded QI 0x6ac530 (unhooked),
//     folded +0xe8 thunks 0x6ac55d / 0x6abf81 / 0x6ac748 / 0x6ac068 / 0x6ac7d2 (unhooked),
//     folded Release stub 0x6ac743 (unhooked), vf4 0x6abfdc, vf5 0x6ac795, vf10 0x6ac10d, vf15 0x6abfc1,
//     vf29 0x6ac182, vf30 0x6ac238, vf31 0x6ac1ee, vf32 0x6ac1a1, vf232_5 0x6ac753, vf232_6 0x6ac775,
//     vf232_7 0x6ac073, vf232_8 0x6ac317, LoadSmoothingTunables 0x6ac568, UpdatePlacementPreview 0x6ac7dd,
//     folded GetPlacementRect 0x6abfc7 (cGZWinOutline::vf15, unhooked).
//   - cTSUserToolMoveLotToCatalog (src/ts/cTSUserToolMoveLotToCatalog.{h,cpp}, vtable 0xde920c, 0x84 B):
//     ctor 0x68ac0d, Create 0x68aca7, dtor 0x68ac46, vf16 0x68ac85, vf4 0x68add1,
//     folded vf5 0x68682e (unhooked), folded vf10 0x686678 (unhooked), folded vf14 0x6865bc (4 B, unhooked),
//     vf15 0x68acdc, vf17 0x68ae38, GetLotHighlightStyle 0x68ace2, ConfirmAndMoveLotToCatalog 0x68af29.
//
// Narrowings (docs/verification.md):
//   - PlaceNewLot::ctor (0x6abee3) / MoveLotToCatalog::ctor (0x68ac0d): unwritten fields (+0xf0..+0xfc, +0x104..+0x110,
//     +0x124..+0x12b, +0x12e on PlaceNewLot; +0x7d on MoveLotToCatalog) are excluded from ctor byte comparison;
//     initialized fields and vtables are checked.
//   - PlaceNewLot::vf10 (0x6ac10d): bool byte a2 tested with 0, 1, 0x100, 0x101.
//   - PlaceNewLot::AlignSurroundingEdgeOccupants (0x7aaf1b) and PlaceNewLot::PlaceNewLot (0x6ac317): original uses
//     add/sub 12582912.0f rounding trick (exact for |x| < 2^22).
//   - PlaceNewLot::LoadSmoothingTunables (0x6ac568): StandIns for GetAppOptionList (0x1d0c60), PathExists (0x1c1242),
//     and cRZIniFile::GetString (0x9c679f); matches the pattern in tests/ts_user_tool_place_lot_base.cpp.
//   - MoveLotToCatalog::GetLotHighlightStyle (0x68ace2): uses literals matching initterm-initialized cRZString
//     globals at 0x10dcc74/0x10dcc94/0x10dccb4/0x10dccd4 (fields +0x04: Residential/Community/Dorm/NotOKLotHighlight).
//   - MoveLotToCatalog::ConfirmAndMoveLotToCatalog (0x68af29): original call to cTSString::Construct (0x1d0e90) is
//     stood in (`StandTSString`) because the uninitialized image's CRT `_onexit` crashes under difftest;
//     cTSString is verified separately in tests/ts_string.cpp.
#include "app/AppInit.h"
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "gz/cDraw2D.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/cNHoodTerrain.h"
#include "shape.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolMoveLotToCatalog.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ts/cTSUserToolPlaceNewLot.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <list>
#include <new>
#include <string>
#include <tuple>
#include <vector>
#include <windows.h>

namespace {

using difftest::AllocationCounter;

// Vtable pair registrations for VTablePairs test (real compiler-emitted vtables).
const cTSUserToolPlaceNewLot &PlaceNewProbe()
{
    const bool savedBase = ts2_rva_10deef0;
    const bool savedNew = ts2_rva_10dd190;
    ts2_rva_10deef0 = true;
    ts2_rva_10dd190 = true;
    static const cTSUserToolPlaceNewLot probe;
    ts2_rva_10deef0 = savedBase;
    ts2_rva_10dd190 = savedNew;
    return probe;
}

const void *PlaceNewOwnVTable0()
{
    const void *vt = nullptr;
    std::memcpy(&vt, &PlaceNewProbe(), sizeof(vt));
    return vt;
}

const void *PlaceNewOwnVTable232()
{
    const auto *iface = static_cast<const cITSPlaceNewLot *>(&PlaceNewProbe());
    const void *vt = nullptr;
    std::memcpy(&vt, iface, sizeof(vt));
    return vt;
}

const void *MoveCatalogOwnVTable()
{
    static const cTSUserToolMoveLotToCatalog probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kLaneVtPairs[] = {
    {"cTSUserToolPlaceNewLot", cTSUserToolPlaceNewLot::kVTable, &PlaceNewOwnVTable0},
    {"cTSUserToolPlaceNewLot_232", cTSUserToolPlaceNewLot::kPlaceNewVTable, &PlaceNewOwnVTable232},
    {"cTSUserToolMoveLotToCatalog", cTSUserToolMoveLotToCatalog::kVTable, &MoveCatalogOwnVTable},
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
void *gProdVT[16];
void *gRoadVT[28];
void *gRoadOccVT[20];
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
void *gPendingDlgVT[12];
void *gResMgrVT[16];
void *gResBufVT[8];
void *gIconVT[4];
void *gPresetArgVT[84];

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
TaggedFake gPendingDlgObj{gPendingDlgVT, 18};
TaggedFake gResMgrObj{gResMgrVT, 19};
TaggedFake gResBufObj{gResBufVT, 20};
TaggedFake gIconObj{gIconVT, 21};
TaggedFake gPresetArgObj{gPresetArgVT, 22};

TaggedFake gLotA{gLotVT, 100};
TaggedFake gLotBiz{gLotVT, 102};
TaggedFake gBaseA{gBaseLotVT, 200};
TaggedFake gOccA{gOccVT, 300};
TaggedFake gProdA{gProdVT, 400};
TaggedFake gRoadObj{gRoadVT, 701};
TaggedFake gRoadOccObj{gRoadOccVT, 700};
TaggedFake gFamilyA{gFamilyVT, 500};
TaggedFake gPreviewLotHL{gIconVT, 600};

// Configurable fake state
bool gHoodNull = false;
bool gOccMgrNull = false;
bool gOccMgrFindOk = false;
bool gOccMgrRoadOk = false;
bool gOccMgrCollectHasRoad = false;
bool gOccMgrCollectOverlap = false;
int32_t gRoadOccRect[4] = {4, 5, 5, 8};
bool gRoadHasConnAll = true;
bool gOccIntersectA = true;
bool gProdRemovableA = true;
float gWaterLevel = 20.0f;
float gDefaultHeight = 25.0f;
std::vector<std::tuple<int32_t, int32_t, float>> gHeightOverrides;
std::vector<uint8_t> gRectTypeWeights;
std::string gTypeAltName = "Lush";
int32_t gEdgeStripRect[4] = {1, 2, 3, 4};

bool gLotAMissing = false;
bool gLotHasResA = true;
int32_t gLotConnCountA = 0;
uint32_t gBaseLotTypeA = 0;
bool gBaseHasFlag40A = false;
cRZString gLotNameA("CatalogLot");
cRZString gLotNameBiz("OwnerBiz");
cRZString gFamilyNameA("Pleasant");
cRZString gToolbarHelp("MoveCatalogTitle");
cRZString gPendingLotName("NewEmptyLot");
uint32_t gPendingLotType = 2u;
bool gPendingLotOk = true;
bool gUISvcMgrNull = false;
bool gUISvc2Null = false;
bool gPendingDlgNull = false;
bool gComLotCreateOk = true;
uint32_t gPresetValue = 0u;

uint32_t gMsgTypeIn = 0;
int32_t gMsgData1In = 0;
bool gPickLotOk = true;
int32_t gPickLotId = 10;
bool gFamilyNull = true;
uint32_t gFamHomeLot = 10;
uint32_t gFamBizLot = 10;
bool gBizLotNull = false;
bool gGscNull = false;
bool gHoodInfoNull = false;
uint32_t gHoodKind = 1;
uint32_t gDialogReturn = 0x5301814cu;
bool gResLoadOk = true;
bool gSelfCanPlace = true;
bool gSelfAlignOk = true;
bool gSelfCompatHeightOk = true;
float gSelfCompatHeightOut = 25.1f;

cRZString gFakeFmtRes("CAT(%s)");

struct StandTunEntry {
    const char *path;
    bool exists;
    bool hasTalus;
    const char *talus;
    bool hasPasses;
    const char *passes;
};
std::vector<StandTunEntry> gStandEntries;

void ResetFakes()
{
    gEvents.clear();
    gRefEvents.clear();
    gStrEvents.clear();
    gHoodNull = false;
    gOccMgrNull = false;
    gOccMgrFindOk = false;
    gOccMgrRoadOk = false;
    gOccMgrCollectHasRoad = false;
    gOccMgrCollectOverlap = false;
    gRoadOccRect[0] = 4; gRoadOccRect[1] = 5; gRoadOccRect[2] = 5; gRoadOccRect[3] = 8;
    gRoadHasConnAll = true;
    gOccIntersectA = true;
    gProdRemovableA = true;
    gWaterLevel = 20.0f;
    gDefaultHeight = 25.0f;
    gHeightOverrides.clear();
    gRectTypeWeights.clear();
    gTypeAltName = "Lush";
    gEdgeStripRect[0] = 1; gEdgeStripRect[1] = 2; gEdgeStripRect[2] = 3; gEdgeStripRect[3] = 4;
    gLotAMissing = false;
    gLotHasResA = true;
    gLotConnCountA = 0;
    gBaseLotTypeA = 0;
    gBaseHasFlag40A = false;
    gLotNameA.mString = "CatalogLot";
    gLotNameBiz.mString = "OwnerBiz";
    gFamilyNameA.mString = "Pleasant";
    gToolbarHelp.mString = "MoveCatalogTitle";
    gPendingLotName.mString = "NewEmptyLot";
    gPendingLotType = 2u;
    gPendingLotOk = true;
    gUISvcMgrNull = false;
    gUISvc2Null = false;
    gPendingDlgNull = false;
    gComLotCreateOk = true;
    gPresetValue = 0u;
    gMsgTypeIn = 0;
    gMsgData1In = 0;
    gPickLotOk = true;
    gPickLotId = 10;
    gFamilyNull = true;
    gFamHomeLot = 10;
    gFamBizLot = 10;
    gBizLotNull = false;
    gGscNull = false;
    gHoodInfoNull = false;
    gHoodKind = 1;
    gDialogReturn = 0x5301814cu;
    gResLoadOk = true;
    gSelfCanPlace = true;
    gSelfAlignOk = true;
    gSelfCompatHeightOk = true;
    gSelfCompatHeightOut = 25.1f;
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
    if (lotId == 30) return gBizLotNull ? nullptr : &gLotBiz;
    return nullptr;
}
void *__fastcall FHoodFindOverlap(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({11, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
    return nullptr;
}
uint8_t __fastcall FHoodAddLot(TaggedFake *, void *, void *lot)
{
    gEvents.push_back({12, lot ? static_cast<TaggedFake *>(lot)->tag : 0u});
    return 1;
}

void __fastcall FTerrainSetHeight(TaggedFake *self, void *, uint32_t x, uint32_t y, float h, bool notify)
{
    gEvents.push_back({20, x, y, Bits(h), notify ? 1u : 0u, self ? self->tag : 0u});
}
float __fastcall FTerrainGetHeight(TaggedFake *, void *, int32_t x, int32_t y)
{
    for (const auto &ov : gHeightOverrides) {
        if (std::get<0>(ov) == x && std::get<1>(ov) == y) return std::get<2>(ov);
    }
    return gDefaultHeight;
}
float __fastcall FTerrainWaterLevel(TaggedFake *, void *) { return gWaterLevel; }
void __fastcall FTerrainRectWeights(TaggedFake *, void *, const uint32_t *r, std::vector<uint8_t, GZServiceAllocator<uint8_t>> *out, uint32_t count)
{
    gEvents.push_back({21, r[0], r[1], r[2], r[3], count});
    out->clear();
    for (uint8_t b : gRectTypeWeights) out->push_back(b);
}
bool __fastcall FTerrainTypeAltName(TaggedFake *, void *, uint8_t id, cRZString *out)
{
    gEvents.push_back({22, id});
    out->mString = gTypeAltName;
    return true;
}
void __fastcall FTerrainSlopeRect(TaggedFake *, void *, const int32_t *r, float angle, int32_t passes, float strength, uint32_t lockLots)
{
    gEvents.push_back({23, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3]),
                       Bits(angle), static_cast<uint32_t>(passes), Bits(strength) ^ lockLots});
}
bool __fastcall FTerrainUnderWater(TaggedFake *, void *, uint32_t, uint32_t) { return false; }

bool __fastcall FOccMgrFind(TaggedFake *, void *, const int32_t *r, uint8_t mask, ServiceRefVector *out)
{
    gEvents.push_back({30, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3]), mask});
    if (out) out->ReleaseAndFree();
    if (mask == 2u) {
        if (gOccMgrCollectOverlap && r[0] == 3) {
            if (out) out->PushBack(&gRoadOccObj);
            return true;
        }
        if (gOccMgrCollectHasRoad || gOccMgrRoadOk) {
            if (out) out->PushBack(&gRoadOccObj);
            return true;
        }
        return false;
    }
    if (!gOccMgrFindOk) return false;
    if (out) out->PushBack(&gOccA);
    return true;
}
void __fastcall FOccMgrRemove(TaggedFake *, void *, TaggedFake *occ) { gEvents.push_back({31, occ->tag}); }
void __fastcall FOccMgrSnapRoads(TaggedFake *, void *, const int32_t *r)
{
    gEvents.push_back({32, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3])});
}

bool __fastcall FOccIntersect(TaggedFake *s, void *, const float *, const float *)
{
    gEvents.push_back({33, s->tag});
    return gOccIntersectA;
}
void *__fastcall FOccProd(TaggedFake *, void *) { return &gProdA; }
bool __fastcall FOccFlag(TaggedFake *, void *) { return false; }
void __fastcall FOccBounds(TaggedFake *, void *, int32_t *out)
{
    out[0] = gRoadOccRect[0]; out[1] = gRoadOccRect[1]; out[2] = gRoadOccRect[2]; out[3] = gRoadOccRect[3];
}
bool __fastcall FProdRemovable(TaggedFake *s, void *)
{
    gEvents.push_back({34, s->tag});
    return gProdRemovableA;
}

bool __fastcall FRoadHasConn(TaggedFake *, void *, uint32_t side)
{
    return gRoadHasConnAll ? true : (side == 1u || side == 3u);
}
bool __fastcall FRoadOccQI(TaggedFake *, void *, uint32_t iid, void **out)
{
    if (iid == 0xabd4c3f4u) { *out = &gRoadObj; return true; }
    *out = nullptr;
    return false;
}

void *__fastcall FLotGetBase(TaggedFake *, void *) { return &gBaseA; }
void __fastcall FLotSetOrigin(TaggedFake *s, void *, int32_t x, int32_t y)
{
    gEvents.push_back({40, s->tag, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
}
void __fastcall FLotGetEdgeStrip(TaggedFake *, void *, int32_t *out)
{
    out[0] = gEdgeStripRect[0]; out[1] = gEdgeStripRect[1]; out[2] = gEdgeStripRect[2]; out[3] = gEdgeStripRect[3];
}
void __fastcall FLotSetElev(TaggedFake *s, void *, float v) { gEvents.push_back({41, s->tag, Bits(v)}); }
void *__fastcall FLotBaseName(TaggedFake *s, void *) { return (s->tag == 102u) ? &gLotNameBiz : &gLotNameA; }
void __fastcall FLotSetRot(TaggedFake *s, void *, uint8_t r) { gEvents.push_back({42, s->tag, r}); }
bool __fastcall FLotHasRes(TaggedFake *, void *) { return gLotHasResA; }
void __fastcall FLotSetDesc(TaggedFake *s, void *, cRZString *str)
{
    gEvents.push_back({43, s->tag});
    gStrEvents.emplace_back(str ? str->mString : "<null>");
}
uint32_t __fastcall FLotType(TaggedFake *, void *) { return gBaseLotTypeA; }
int32_t __fastcall FLotConnCount(TaggedFake *, void *) { return gLotConnCountA; }

void __fastcall FBaseSetSize(TaggedFake *, void *, int32_t w, int32_t d)
{
    gEvents.push_back({50, static_cast<uint32_t>(w), static_cast<uint32_t>(d)});
}
void __fastcall FBaseSetType(TaggedFake *, void *, uint32_t t) { gEvents.push_back({51, t}); }
uint32_t __fastcall FBaseGetType(TaggedFake *, void *) { return gBaseLotTypeA; }
void __fastcall FBaseSetRot(TaggedFake *, void *, uint8_t r) { gEvents.push_back({52, r}); }
void __fastcall FBaseSetRoadHeight(TaggedFake *, void *, float h) { gEvents.push_back({53, Bits(h)}); }
void __fastcall FBaseSetRoadOnSide(TaggedFake *, void *, uint32_t side, uint8_t on)
{
    gEvents.push_back({54, side, on & 1u});
}
void __fastcall FBaseSetName(TaggedFake *, void *, const cIGZString &name)
{
    gEvents.push_back({55});
    gStrEvents.emplace_back(name.Data());
}
void __fastcall FBaseMarkChanged(TaggedFake *, void *, uint32_t bits) { gEvents.push_back({56, bits}); }
void __fastcall FBaseClearFlags(TaggedFake *, void *, uint32_t bits) { gEvents.push_back({57, bits}); }
bool __fastcall FBaseHasFlags(TaggedFake *, void *, uint32_t bits)
{
    return (bits & 0x40u) != 0 ? gBaseHasFlag40A : false;
}

void __fastcall FWinSetCursor(TaggedFake *, void *, uint32_t id) { gEvents.push_back({60, id}); }
void __fastcall FWinSetCursorPrio(TaggedFake *, void *, uint32_t id, int32_t p)
{
    gEvents.push_back({61, id, static_cast<uint32_t>(p)});
}

bool __fastcall FMsgSrvSend(TaggedFake *, void *, cIGZMessage2Standard *msg)
{
    gEvents.push_back({70, msg->GetType(), msg->GetData1(), msg->GetData2(), msg->GetData3(), msg->GetData4()});
    return true;
}
bool __fastcall FMsgSrvPost(TaggedFake *, void *, cIGZMessage2Standard *msg, bool urgent)
{
    gEvents.push_back({71, msg->GetType(), msg->GetData1(), urgent ? 1u : 0u});
    if (msg->HasString()) {
        void *raw = nullptr;
        msg->GetString(cRZString::kGZIID_cIGZString, &raw);
        auto *const s = static_cast<cIGZString *>(raw);
        if (s != nullptr) {
            gStrEvents.emplace_back(s->Data());
            s->Release();
        }
    }
    return true;
}
uint32_t __fastcall FMsgType(TaggedFake *, void *) { return gMsgTypeIn; }
int32_t __fastcall FMsgData1(TaggedFake *, void *) { return gMsgData1In; }

void __fastcall FSceneMgrRemove(TaggedFake *, void *, TaggedFake *node)
{
    gEvents.push_back({80, node ? node->tag : 0u});
}
void __fastcall FSceneMgrAdd(TaggedFake *, void *, TaggedFake *node)
{
    gEvents.push_back({81, node ? node->tag : 0u});
}
bool __fastcall FTerrainFxBuildOutline(TaggedFake *, void *, const int32_t *r, float h, uint8_t edge,
                                       const cRZString *style, void **out)
{
    gEvents.push_back({82, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3]), Bits(h), edge});
    gStrEvents.emplace_back(style ? style->mString : "<null>");
    *out = &gPreviewLotHL;
    return false;
}

void *__fastcall FFwGetService(TaggedFake *, void *, uint32_t id, uint32_t, void **out)
{
    if (id == 0x0bd09b0bu) {
        if (gUISvcMgrNull) { *out = nullptr; return nullptr; }
        *out = &gUISvcMgrObj;
        return &gUISvcMgrObj;
    }
    *out = &gResMgrObj;
    return &gResMgrObj;
}
void *__fastcall FDirGetCom(TaggedFake *, void *) { return &gComObj; }
bool __fastcall FComGetClass(TaggedFake *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gEvents.push_back({90, clsid, iid});
    if (clsid == 0xbf999e7u && iid == 0x6bf97e03u && gComLotCreateOk) {
        *out = &gLotA;
        return true;
    }
    *out = nullptr;
    return false;
}
void *__fastcall FStateGetTerrain(TaggedFake *, void *) { return &gTerrainFxObj; }
void *__fastcall FFamMgrFindByLot(TaggedFake *, void *, int32_t lotId)
{
    gEvents.push_back({100, static_cast<uint32_t>(lotId)});
    return gFamilyNull ? nullptr : &gFamilyA;
}
void *__fastcall FFamName(TaggedFake *, void *) { return &gFamilyNameA; }
uint32_t __fastcall FFamHomeLot(TaggedFake *, void *) { return gFamHomeLot; }
uint32_t __fastcall FFamBizLot(TaggedFake *, void *) { return gFamBizLot; }
void *__fastcall FGscHoodInfo(TaggedFake *, void *) { return gHoodInfoNull ? nullptr : &gHoodInfoObj; }
uint32_t __fastcall FHoodInfoKind(TaggedFake *, void *) { return gHoodKind; }
void *__fastcall FToolbarHelp(TaggedFake *, void *) { return &gToolbarHelp; }
uint32_t __fastcall FToolbarDialog(TaggedFake *, void *, const cIGZString *body, const cIGZString *title,
                                   uint32_t flags, uint32_t d, TaggedFake *icon)
{
    gEvents.push_back({110, flags, d, icon ? icon->tag : 0u});
    gStrEvents.emplace_back(body ? body->Data() : "<null>");
    gStrEvents.emplace_back(title ? title->Data() : "<null>");
    return gDialogReturn;
}
void *__fastcall FUISvcMgrGetSvc2(TaggedFake *, void *) { return gUISvc2Null ? nullptr : &gUISvc2Obj; }
void *__fastcall FUISvc2GetDlg(TaggedFake *, void *) { return gPendingDlgNull ? nullptr : &gPendingDlgObj; }
void *__fastcall FUISvc2GetSub(TaggedFake *, void *, uint32_t idx)
{
    gEvents.push_back({120, idx});
    return &gUISubObj;
}
void __fastcall FUISubRefresh(TaggedFake *, void *) { gEvents.push_back({121}); }
bool __fastcall FPendingHasLot(TaggedFake *, void *) { return gPendingLotOk; }
void __fastcall FPendingGetName(TaggedFake *, void *, cIGZString *out) { out->Copy(gPendingLotName); }
uint32_t __fastcall FPendingGetType(TaggedFake *, void *) { return gPendingLotType; }
const uint32_t *__fastcall FPresetGet(TaggedFake *, void *) { return &gPresetValue; }

bool __fastcall FResMgrLoad(TaggedFake *, void *, const uint32_t *, uint32_t, void **out, uint32_t, uint32_t)
{
    if (!gResLoadOk) { *out = nullptr; return false; }
    *out = &gResBufObj;
    return true;
}
void __fastcall FWinSetAccel(TaggedFake *, void *, uint32_t id)
{
    gEvents.push_back({62, id});
}
void *__fastcall FComGetFw(TaggedFake *, void *) { return &gFwObj; }
void *__fastcall FStateGetSceneMgr(TaggedFake *, void *) { return &gSceneMgrObj; }
bool __fastcall FResBufQuery(TaggedFake *, void *, uint32_t iid, void **out)
{
    gEvents.push_back({99, iid});
    *out = &gIconObj;
    return true;
}

cTSString *__fastcall StandTSString(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                    uint32_t resType)
{
    gEvents.push_back({130, table, entry, group, resType});
    new (&self->mString) cRZString();
    char buf[48];
    if (table == 0xd2u && entry == 4u) {
        std::snprintf(buf, sizeof(buf), "STR(%x,%x):%%s:%%s", table, entry);
    } else if ((table == 0x83u && (entry == 0x1cu || entry == 0x1fu)) ||
               (table == 0xc9u && entry == 5u) ||
               (table == 0xd2u && entry == 0x1eu)) {
        std::snprintf(buf, sizeof(buf), "STR(%x,%x):%%s", table, entry);
    } else {
        std::snprintf(buf, sizeof(buf), "STR(%x,%x)", table, entry);
    }
    self->mString.mString = buf;
    self->mTable = table;
    self->mEntry = entry;
    self->mGroup = group;
    self->mResourceType = resType;
    self->mLoaded = true;
    self->mLoadFlags = 0;
    return self;
}

bool __cdecl StandGetAppOptionList(uint32_t id, void *listPtr, uint32_t a, uint32_t b, int32_t mask)
{
    gEvents.push_back({140, id, a, b, static_cast<uint32_t>(mask)});
    auto *const list = static_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(listPtr);
    for (const auto &e : gStandEntries) list->emplace_back(e.path);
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
    const bool isSec = (std::strcmp(sec.Data(), "SmoothingUnderNewLot") == 0);
    for (const auto &e : gStandEntries) {
        if (std::strcmp(e.path, p) != 0) continue;
        if (isSec && std::strcmp(key.Data(), "SmoothingTalusAngle") == 0 && e.hasTalus) {
            out->FromChar(e.talus, static_cast<uint32_t>(std::strlen(e.talus)));
            return true;
        }
        if (isSec && std::strcmp(key.Data(), "NumberOfSmoothingPasses") == 0 && e.hasPasses) {
            out->FromChar(e.passes, static_cast<uint32_t>(std::strlen(e.passes)));
            return true;
        }
    }
    return false;
}

// Self-virtual stand-ins for patching tool vtables inside tests
bool __fastcall FSelfPickLot(void *, void *, const int32_t *pos, int32_t *outId)
{
    gEvents.push_back({150, static_cast<uint32_t>(pos[0]), static_cast<uint32_t>(pos[1])});
    *outId = gPickLotId;
    return gPickLotOk;
}
bool __fastcall FSelfPickLotName(void *, void *, const int32_t *pos, int32_t *outId, cIGZString *outName)
{
    gEvents.push_back({151, static_cast<uint32_t>(pos[0]), static_cast<uint32_t>(pos[1])});
    *outId = gPickLotId;
    if (outName) outName->Copy(gLotNameA);
    return gPickLotOk;
}
void __fastcall FSelfAddHL(void *, void *, int32_t lotId, const cRZString *style)
{
    gEvents.push_back({152, static_cast<uint32_t>(lotId)});
    gStrEvents.emplace_back(style ? style->mString : "<null>");
}
void __fastcall FSelfRemHL(void *, void *, int32_t lotId) { gEvents.push_back({153, static_cast<uint32_t>(lotId)}); }
void __fastcall FSelfWorldToTile(void *, void *, const float *w, int32_t *ox, int32_t *oy)
{
    *ox = static_cast<int32_t>(w[0] / 10.0f);
    *oy = static_cast<int32_t>(w[1] / 10.0f);
}
bool __fastcall FSelfIsValidTile(void *, void *, uint32_t tx, uint32_t ty) { return tx < 100u && ty < 100u; }
bool __fastcall FSelfAlignEdges(void *, void *, const int32_t *r, bool skip)
{
    gEvents.push_back({154, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]),
                       static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3]), skip ? 1u : 0u});
    return gSelfAlignOk;
}
bool __fastcall FSelfCompatHeight(void *, void *, const PlaceLotRefVector *items, float *outH, bool useInit)
{
    gEvents.push_back({155, static_cast<uint32_t>(items->size()), useInit ? 1u : 0u, useInit ? Bits(*outH) : 0u});
    if (gSelfCompatHeightOk && !useInit) *outH = gSelfCompatHeightOut;
    return gSelfCompatHeightOk;
}
void __fastcall FSelfSetOccHeights(void *, void *, const PlaceLotRefVector *items, float h)
{
    gEvents.push_back({156, static_cast<uint32_t>(items->size()), Bits(h)});
}
bool __fastcall FSelfCanPlaceNew(void *, void *)
{
    gEvents.push_back({157});
    return gSelfCanPlace;
}

void InitFakes()
{
    auto fill = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[1] = reinterpret_cast<void *>(&FAddRef);
        vt[2] = reinterpret_cast<void *>(&FRelease);
    };
    fill(gGlobalsVT, 32);
    fill(gHoodVT, 64);
    fill(gTerrainVT, 48);
    fill(gOccMgrVT, 24);
    fill(gOccVT, 20);
    fill(gProdVT, 16);
    fill(gRoadVT, 28);
    fill(gRoadOccVT, 20);
    fill(gLotVT, 48);
    fill(gBaseLotVT, 44);
    fill(gWinVT, 64);
    fill(gMsgSrvVT, 12);
    fill(gMsgVT, 40);
    fill(gSceneMgrVT, 16);
    fill(gTerrainFxVT, 24);
    fill(gFwVT, 8);
    fill(gComVT, 8);
    fill(gDirVT, 16);
    fill(gStateSvcVT, 44);
    fill(gFamilyMgrVT, 16);
    fill(gFamilyVT, 48);
    fill(gGscVT, 16);
    fill(gHoodInfoVT, 24);
    fill(gToolbarVT, 90);
    fill(gUISvcMgrVT, 16);
    fill(gUISvc2VT, 24);
    fill(gUISubVT, 8);
    fill(gPendingDlgVT, 12);
    fill(gResMgrVT, 16);
    fill(gResBufVT, 8);
    fill(gIconVT, 4);
    fill(gPresetArgVT, 84);

    gGlobalsVT[6] = reinterpret_cast<void *>(&FGlobHood);
    gGlobalsVT[9] = reinterpret_cast<void *>(&FGlobFamilyMgr);
    gGlobalsVT[11] = reinterpret_cast<void *>(&FGlobTerrain);
    gGlobalsVT[12] = reinterpret_cast<void *>(&FGlobOccMgr);
    gGlobalsVT[23] = reinterpret_cast<void *>(&FGlobGsc);

    gHoodVT[50] = reinterpret_cast<void *>(&FHoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&FHoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&FHoodHeight);
    gHoodVT[57] = reinterpret_cast<void *>(&FHoodGetLot);
    gHoodVT[59] = reinterpret_cast<void *>(&FHoodFindOverlap);
    gHoodVT[61] = reinterpret_cast<void *>(&FHoodAddLot);

    gTerrainVT[8] = reinterpret_cast<void *>(&FTerrainSetHeight);
    gTerrainVT[10] = reinterpret_cast<void *>(&FTerrainGetHeight);
    gTerrainVT[16] = reinterpret_cast<void *>(&FTerrainWaterLevel);
    gTerrainVT[28] = reinterpret_cast<void *>(&FTerrainRectWeights);
    gTerrainVT[32] = reinterpret_cast<void *>(&FTerrainTypeAltName);
    gTerrainVT[35] = reinterpret_cast<void *>(&FTerrainSlopeRect);
    gTerrainVT[37] = reinterpret_cast<void *>(&FTerrainUnderWater);

    gOccMgrVT[7] = reinterpret_cast<void *>(&FOccMgrRemove);
    gOccMgrVT[10] = reinterpret_cast<void *>(&FOccMgrFind);
    gOccMgrVT[20] = reinterpret_cast<void *>(&FOccMgrSnapRoads);

    gOccVT[8] = reinterpret_cast<void *>(&FOccBounds);
    gOccVT[9] = reinterpret_cast<void *>(&FOccIntersect);
    gOccVT[12] = reinterpret_cast<void *>(&FOccProd);
    gOccVT[13] = reinterpret_cast<void *>(&FOccFlag);
    gProdVT[10] = reinterpret_cast<void *>(&FProdRemovable);

    gRoadVT[18] = reinterpret_cast<void *>(&FRoadHasConn);
    gRoadOccVT[0] = reinterpret_cast<void *>(&FRoadOccQI);
    gRoadOccVT[8] = reinterpret_cast<void *>(&FOccBounds);
    gRoadOccVT[9] = reinterpret_cast<void *>(&FOccIntersect);
    gRoadOccVT[12] = reinterpret_cast<void *>(&FOccProd);
    gRoadOccVT[13] = reinterpret_cast<void *>(&FOccFlag);

    gLotVT[4] = reinterpret_cast<void *>(&FLotGetBase);
    gLotVT[9] = reinterpret_cast<void *>(&FLotSetOrigin);
    gLotVT[14] = reinterpret_cast<void *>(&FLotGetEdgeStrip);
    gLotVT[15] = reinterpret_cast<void *>(&FLotSetElev);
    gLotVT[19] = reinterpret_cast<void *>(&FLotBaseName);
    gLotVT[21] = reinterpret_cast<void *>(&FLotSetRot);
    gLotVT[26] = reinterpret_cast<void *>(&FLotHasRes);
    gLotVT[27] = reinterpret_cast<void *>(&FLotSetDesc);
    gLotVT[32] = reinterpret_cast<void *>(&FLotType);
    gLotVT[42] = reinterpret_cast<void *>(&FLotConnCount);

    gBaseLotVT[4] = reinterpret_cast<void *>(&FBaseSetSize);
    gBaseLotVT[7] = reinterpret_cast<void *>(&FBaseSetType);
    gBaseLotVT[8] = reinterpret_cast<void *>(&FBaseGetType);
    gBaseLotVT[9] = reinterpret_cast<void *>(&FBaseSetRot);
    gBaseLotVT[11] = reinterpret_cast<void *>(&FBaseSetRoadHeight);
    gBaseLotVT[13] = reinterpret_cast<void *>(&FBaseSetRoadOnSide);
    gBaseLotVT[17] = reinterpret_cast<void *>(&FBaseSetName);
    gBaseLotVT[22] = reinterpret_cast<void *>(&FBaseMarkChanged);
    gBaseLotVT[23] = reinterpret_cast<void *>(&FBaseClearFlags);
    gBaseLotVT[24] = reinterpret_cast<void *>(&FBaseHasFlags);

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

    gFamilyMgrVT[10] = reinterpret_cast<void *>(&FFamMgrFindByLot);
    gFamilyVT[37] = reinterpret_cast<void *>(&FFamName);
    gFamilyVT[42] = reinterpret_cast<void *>(&FFamHomeLot);
    gFamilyVT[44] = reinterpret_cast<void *>(&FFamBizLot);
    gGscVT[6] = reinterpret_cast<void *>(&FGscHoodInfo);
    gHoodInfoVT[18] = reinterpret_cast<void *>(&FHoodInfoKind);
    gToolbarVT[45] = reinterpret_cast<void *>(&FToolbarHelp);
    gToolbarVT[82] = reinterpret_cast<void *>(&FToolbarDialog);
    gUISvcMgrVT[5] = reinterpret_cast<void *>(&FUISvcMgrGetSvc2);
    gUISvc2VT[11] = reinterpret_cast<void *>(&FUISvc2GetDlg);
    gUISvc2VT[19] = reinterpret_cast<void *>(&FUISvc2GetSub);
    gUISubVT[4] = reinterpret_cast<void *>(&FUISubRefresh);
    gPendingDlgVT[4] = reinterpret_cast<void *>(&FPendingHasLot);
    gPendingDlgVT[5] = reinterpret_cast<void *>(&FPendingGetName);
    gPendingDlgVT[6] = reinterpret_cast<void *>(&FPendingGetType);
    gPresetArgVT[78] = reinterpret_cast<void *>(&FPresetGet);
    gResMgrVT[3] = reinterpret_cast<void *>(&FResMgrLoad);
    gResBufVT[4] = reinterpret_cast<void *>(&FResBufQuery);
}

struct ScopedEnv {
    difftest::Context &mCtx;
    void *savedGlobals, *savedMsgSrv, *savedSceneMgr, *savedStateSvc, *savedFw;
    void *savedToolbar, *savedUIMgr, *savedResMgr;
    bool savedBaseLoaded, savedNewLoaded;
    float savedTalus;
    uint32_t savedPasses;
    uint8_t savedPlaceStrs[0x80];
    uint8_t savedCatStrs[0x80];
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
          savedToolbar(*ctx.image.At<void *>(0x10cc28c)),
          savedUIMgr(*ctx.image.At<void *>(0x10cc2a0)),
          savedResMgr(*ctx.image.At<void *>(0x10f51a8)),
          savedBaseLoaded(ts2_rva_10deef0),
          savedNewLoaded(ts2_rva_10dd190),
          savedTalus(ts2_rva_102a558),
          savedPasses(ts2_rva_102a55c)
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
        std::memcpy(savedCatStrs, mCtx.image.At<void>(0x10dcc74), sizeof(savedCatStrs));
        new (mCtx.image.At<cRZString>(0x10dcc74)) cRZString("ResidentialLotHighlight");
        new (mCtx.image.At<cRZString>(0x10dcc94)) cRZString("CommunityLotHighlight");
        new (mCtx.image.At<cRZString>(0x10dccb4)) cRZString("DormLotHighlight");
        new (mCtx.image.At<cRZString>(0x10dccd4)) cRZString("NotOKLotHighlight");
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
        ts2_rva_10deef0 = true;
        ts2_rva_10dd190 = true;
        ts2_rva_102a558 = 2.0f;
        ts2_rva_102a55c = 8u;
    }
    ~ScopedEnv()
    {
        mCtx.image.At<cRZString>(0x10dccd4)->~cRZString();
        mCtx.image.At<cRZString>(0x10dccb4)->~cRZString();
        mCtx.image.At<cRZString>(0x10dcc94)->~cRZString();
        mCtx.image.At<cRZString>(0x10dcc74)->~cRZString();
        std::memcpy(mCtx.image.At<void>(0x10dcc74), savedCatStrs, sizeof(savedCatStrs));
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
        *mCtx.image.At<void *>(0x10cc28c) = savedToolbar;
        *mCtx.image.At<void *>(0x10cc2a0) = savedUIMgr;
        *mCtx.image.At<void *>(0x10f51a8) = savedResMgr;
        ts2_rva_10deef0 = savedBaseLoaded;
        ts2_rva_10dd190 = savedNewLoaded;
        ts2_rva_102a558 = savedTalus;
        ts2_rva_102a55c = savedPasses;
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
    ScopedVTPatch(void *obj)
    {
        std::memcpy(&vt, obj, sizeof(vt));
    }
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

void PopulatePlaceNew(cTSUserToolPlaceNewLot *t, bool init = true, bool beach = false)
{
    t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
    t->mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
    t->mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
    t->mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
    t->mTerrainFx = reinterpret_cast<cIGZUnknown *>(&gTerrainFxObj);
    t->mPlaceWidth = 100;
    t->mPlaceHeight = 100;
    t->mPlaceMaxTileX = 99;
    t->mPlaceMaxTileY = 99;
    t->mPlaceTerrainCellSize = 10.0f;
    t->mPlaceLotInitialized = init;
    t->mPlaceNewInitialized = init;
    t->mLotWidth = 3;
    t->mLotDepth = 5;
    t->mTileX = 10;
    t->mTileY = 12;
    t->mRotation = 0;
    t->mLotRect[0] = 10; t->mLotRect[1] = 12; t->mLotRect[2] = 13; t->mLotRect[3] = 17;
    t->mPlacementRect[0] = 9; t->mPlacementRect[1] = 12; t->mPlacementRect[2] = 13; t->mPlacementRect[3] = 17;
    t->mDraggingRotation = false;
    t->mPlacingLot = false;
    t->mBeachLot = beach;
}

void DetachPlaceNewRefs(cTSUserToolPlaceNewLot *t)
{
    t->mPlaceNeighborhood = nullptr;
    t->mPlaceTerrain = nullptr;
    t->mOccupantMgr = nullptr;
    t->mTerrainFx = nullptr;
    t->mSceneGraphWin = nullptr;
}

} // namespace

// ---- cTSUserToolPlaceLotBase::SnapTerrainRectHeights (0x7ac705) -------------------------------------------------

DIFF_TEST(PlaceLotBase_SnapTerrainRectHeights, 0x7ac705)
{
    ScopedEnv env(ctx);
    // Use a distinct terrain object on mPlaceTerrain (different tag from global gTerrainObj) so reading
    // this->mPlaceTerrain rather than TSGlobals()->GetNeighborhoodTerrain() is verified directly.
    static TaggedFake gDistinctTerrain{gTerrainVT, 909u};
    auto origFn = ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x7ac705);

    for (int mode = 0; mode < 3; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gHeightOverrides.push_back({1, 2, 0.75f});   // already 4 * 0.1875f -> untouched
            gHeightOverrides.push_back({2, 2, 0.25f});   // snaps to 0.1875f
            gHeightOverrides.push_back({1, 3, 0.30f});   // snaps to 0.375f
            gHeightOverrides.push_back({2, 3, -0.30f});  // snaps to -0.375f
            cTSUserToolPlaceLotBase probe;
            probe.mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gDistinctTerrain);
            const int32_t rects[3][4] = {{1, 2, 2, 3}, {3, 4, 1, 2}, {1, 2, 1, 2}};
            const int32_t *const rect = rects[mode];
            if (isOrig) origFn(&probe, rect);
            else probe.SnapTerrainRectHeights(rect);
            probe.mPlaceTerrain = nullptr;
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("SnapTerrainRectHeights mismatch mode=%d ev=%zu/%zu", mode, sO.events.size(), sU.events.size());
        }
    }
}

// ---- cTSUserToolPlaceLotBase::AlignSurroundingEdgeOccupants (0x7aaf1b) ------------------------------------------

DIFF_TEST(PlaceLotBase_AlignSurroundingEdgeOccupants, 0x7aaf1b)
{
    ScopedEnv env(ctx);
    cTSUserToolPlaceLotBase probe;
    ScopedVTPatch vtp(&probe);
    vtp.Patch(41, reinterpret_cast<void *>(&FSelfCompatHeight));
    vtp.Patch(42, reinterpret_cast<void *>(&FSelfSetOccHeights));

    auto origFn = ctx.Original<void(__thiscall *)(void *, const int32_t *, int32_t, float)>(0x7aaf1b);

    for (int mode = 0; mode < 6; ++mode) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceLotBase t;
            t.mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
            t.mPlaceWidth = (mode == 0) ? 4 : 20;
            t.mPlaceHeight = (mode == 0) ? 4 : 20;
            gOccMgrCollectHasRoad = (mode >= 2);
            gOccMgrCollectOverlap = (mode == 1);
            gSelfCompatHeightOk = (mode != 3);
            gSelfCompatHeightOut = 25.1f; // snaps to 25.125 (134 * 0.1875)
            const int32_t rect[4] = {4, 5, 8, 9};
            const int32_t skipEdge = (mode == 5) ? 2 : 0;
            const float targetH = 26.2f; // snaps to 26.25 (140 * 0.1875)
            if (isOrig) origFn(&t, rect, skipEdge, targetH);
            else t.AlignSurroundingEdgeOccupants(rect, skipEdge, targetH);
            t.mOccupantMgr = nullptr;
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) {
            ctx.Fail("AlignSurroundingEdgeOccupants mismatch mode=%d", mode);
        }
    }
}

// ---- cTSUserToolPlaceNewLot tests -------------------------------------------------------------------------------

DIFF_TEST(PlaceNewLot_LifetimeAndSecondaryIface, 0x6abee3)
{
    ScopedEnv env(ctx);
    using FactoryFn = cTSUserToolPlaceNewLot *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    auto origFactory = ctx.Original<FactoryFn>(0x6abf8c);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x6abf5f);

    for (int origBuild = 0; origBuild < 2; ++origBuild) {
        for (int origDestroy = 0; origDestroy < 2; ++origDestroy) {
            ++ctx.cases;
            AllocationCounter ac;
            ResetFakes();
            cTSUserToolPlaceNewLot *p = origBuild ? origFactory() : cTSUserToolPlaceNewLot::Create();
            if (!p) { ctx.Fail("PlaceNewLot factory null"); continue; }
            auto *const face = static_cast<cITSPlaceNewLot *>(p);
            const uintptr_t diff = reinterpret_cast<uintptr_t>(face) - reinterpret_cast<uintptr_t>(p);
            if (diff != 0xe8u) ctx.Fail("cITSPlaceNewLot offset mismatch: 0x%x", static_cast<unsigned>(diff));
            if (origBuild) {
                if (!vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Original, cTSUserToolPlaceNewLot::kVTable))
                    ctx.Fail("PlaceNewLot orig +0 vtable mismatch");
                if (!vtpair::IsTableOf(vtpair::WordAt(face), vtpair::Side::Original, cTSUserToolPlaceNewLot::kPlaceNewVTable))
                    ctx.Fail("PlaceNewLot orig +232 vtable mismatch");
            } else {
                if (!vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Ours, cTSUserToolPlaceNewLot::kVTable))
                    ctx.Fail("PlaceNewLot our +0 vtable mismatch");
                if (!vtpair::IsTableOf(vtpair::WordAt(face), vtpair::Side::Ours, cTSUserToolPlaceNewLot::kPlaceNewVTable))
                    ctx.Fail("PlaceNewLot our +232 vtable mismatch");
            }
            if (p->mShowCursor || p->mPlaceNewInitialized || p->mRotation != 0 || p->mDraggingRotation || p->mPlacingLot) {
                ctx.Fail("PlaceNewLot ctor field init mismatch");
            }
            for (int i = 0; i < 4; ++i) {
                if (p->mPlacementRect[i] != 0) ctx.Fail("PlaceNewLot mPlacementRect[%d] not zero", i);
            }
            if (origDestroy) origDelDtor(p, 1);
            else delete p;
            if (ac.Blocks() != 0) ctx.Fail("PlaceNewLot lifetime alloc leak");
        }
    }

    // Adapter DeletingDestructor flags=0 and flags=1
    {
        ++ctx.cases;
        alignas(cTSUserToolPlaceNewLot) uint8_t b[sizeof(cTSUserToolPlaceNewLot)];
        new (b) cTSUserToolPlaceNewLot();
        cTSUserToolPlaceNewLotAdapters::DeletingDestructor(reinterpret_cast<cTSUserToolPlaceNewLot *>(b), nullptr, 0);
        AllocationCounter ac;
        cTSUserToolPlaceNewLot *p = cTSUserToolPlaceNewLot::Create();
        cTSUserToolPlaceNewLotAdapters::DeletingDestructor(p, nullptr, 1);
        if (ac.Blocks() != 0) ctx.Fail("PlaceNewLot adapter deleting dtor leak");
    }

    // Direct destructor (0x6abf3f) must invoke Shutdown() side effects (post 0x2d790fbd + SetLotToolDisabled(false)).
    {
        ++ctx.cases;
        auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x6abf3f);
        auto runDtor = [&](bool isOrig) {
            ResetFakes();
            alignas(cTSUserToolPlaceNewLot) uint8_t storage[sizeof(cTSUserToolPlaceNewLot)];
            auto *t = new (storage) cTSUserToolPlaceNewLot();
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mPlaceNewInitialized = true;
            t->mPlaceLotInitialized = false;
            if (isOrig) origDtor(t);
            else t->~cTSUserToolPlaceNewLot();
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        };
        const Snapshot sO = runDtor(true);
        const Snapshot sU = runDtor(false);
        if (!(sO == sU)) {
            ctx.Fail("PlaceNewLot direct dtor Shutdown side effects mismatch ev=%zu/%zu",
                     sO.events.size(), sU.events.size());
        }
        bool sawDisable = false;
        for (const auto &ev : sU.events) {
            if ((ev[0] == 70u || ev[0] == 71u) && ev[1] == 0x2d790fbdu) sawDisable = true;
        }
        if (!sawDisable) {
            ctx.Fail("PlaceNewLot direct dtor did not post 0x2d790fbd via Shutdown()");
        }
    }

    // Secondary-face QueryInterface / AddRef / Release / Init / Shutdown adjustor thunks (0x6ac530, 0x6ac55d,
    // 0x6abf81, 0x6ac748, 0x6ac068, 0x6ac7d2, 0x6ac743).
    {
        ++ctx.cases;
        cTSUserToolPlaceNewLot *orig = origFactory();
        cTSUserToolPlaceNewLot *ours = cTSUserToolPlaceNewLot::Create();
        auto *origFace = static_cast<cITSPlaceNewLot *>(orig);
        auto *oursFace = static_cast<cITSPlaceNewLot *>(ours);

        void *oOut = nullptr, *uOut = nullptr;
        const bool oQi = orig->QueryInterface(cITSPlaceNewLot::kIid, &oOut);
        const bool uQi = ours->QueryInterface(cITSPlaceNewLot::kIid, &uOut);
        if (!oQi || !uQi || oOut != origFace || uOut != oursFace) ctx.Fail("QI(+0) PlaceNewLot failed");

        oOut = nullptr; uOut = nullptr;
        if (!origFace->QueryInterface(cITSPlaceNewLot::kIid, &oOut) ||
            !oursFace->QueryInterface(cITSPlaceNewLot::kIid, &uOut) ||
            oOut != origFace || uOut != oursFace) ctx.Fail("QI(+232) PlaceNewLot failed");

        // Fallback QI for unknown IID
        if (orig->QueryInterface(0xdeadbeefu, &oOut) != ours->QueryInterface(0xdeadbeefu, &uOut))
            ctx.Fail("QI fallback mismatch");

        const uint32_t oAdd = origFace->AddRef();
        const uint32_t uAdd = oursFace->AddRef();
        if (oAdd != uAdd) ctx.Fail("AddRef(+232) mismatch: %u vs %u", oAdd, uAdd);

        // Init/Shutdown through +232 adjuster thunks
        gPresetValue = 16u;
        const bool oInit = origFace->Init(reinterpret_cast<uint32_t>(&gPresetArgObj));
        const bool uInit = oursFace->Init(reinterpret_cast<uint32_t>(&gPresetArgObj));
        if (!oInit || !uInit || !orig->mBeachLot || !ours->mBeachLot) ctx.Fail("Init(+232) mismatch");

        const bool oShut = origFace->Shutdown();
        const bool uShut = oursFace->Shutdown();
        if (!oShut || !uShut || orig->mPlaceNewInitialized || ours->mPlaceNewInitialized)
            ctx.Fail("Shutdown(+232) mismatch");

        // Release through +232 thunk (down from refcount 3 -> 2 -> 1 -> 0 deletes).
        if (origFace->Release() != oursFace->Release()) ctx.Fail("Release(+232) mismatch 1");
        if (origFace->Release() != oursFace->Release()) ctx.Fail("Release(+232) mismatch 2");
        if (origFace->Release() != oursFace->Release()) ctx.Fail("Release(+232) mismatch 3");
    }
}

DIFF_TEST(PlaceNewLot_SlotsAndHelpers, 0x6abfdc)
{
    ScopedEnv env(ctx);

    auto cmp = [&](const char *label, auto &&fn) {
        ctx.Mark(label);
        ++ctx.cases;
        cTSUserToolPlaceNewLot orig, ours;
        ResetFakes();
        const Snapshot a = fn(&orig, true);
        DetachPlaceNewRefs(&orig);
        ResetFakes();
        const Snapshot b = fn(&ours, false);
        DetachPlaceNewRefs(&ours);
        if (!(a == b)) ctx.Fail("PlaceNewLot mismatch [%s]", label);
    };

    // Init (0x6abfdc): a1=0, preset 0, preset 15, preset 16 (beach), preset 19 (beach), preset 20 (false),
    // and preset 0 with !ts2_rva_10dd190 (exercises LoadSmoothingTunables call inside Init).
    {
        shape::StandIn dirs(0x1d0c60, &appinit::GetAppOptionList, &StandGetAppOptionList);
        shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
        shape::StandIn getStr(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandIniGetString);
        gStandEntries.clear();
        for (int m = 0; m < 7; ++m) {
            cmp("Init", [&, m](cTSUserToolPlaceNewLot *t, bool isOrig) {
                ts2_rva_10dd190 = (m != 6);
                gPresetValue = (m == 1 || m == 6) ? 0u : (m == 2) ? 15u : (m == 3) ? 16u : (m == 4) ? 19u : 20u;
                const uint32_t a1 = (m == 0) ? 0u : reinterpret_cast<uint32_t>(&gPresetArgObj);
                const bool ok = isOrig ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6abfdc)(t, a1)
                                       : t->Init(a1);
                gEvents.push_back({200, ok ? 1u : 0u, t->mPlaceNewInitialized ? 1u : 0u, t->mBeachLot ? 1u : 0u,
                                   static_cast<uint32_t>(t->mLotWidth), static_cast<uint32_t>(t->mLotDepth),
                                   static_cast<uint32_t>(t->mRotation), ts2_rva_10dd190 ? 1u : 0u});
                return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
            });
        }
    }

    // Shutdown (0x6ac795): uninit and init
    for (int init = 0; init < 2; ++init) {
        cmp("Shutdown", [&, init](cTSUserToolPlaceNewLot *t, bool isOrig) {
            ctx.Mark(init ? (isOrig ? "Shut_1_orig" : "Shut_1_ours") : (isOrig ? "Shut_0_orig" : "Shut_0_ours"));
            PopulatePlaceNew(t, init != 0);
            t->mPlaceLotInitialized = (init != 0);
            const bool ok = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6ac795)(t) : t->Shutdown();
            gEvents.push_back({201, t->mPlaceNewInitialized ? 1u : 0u, t->mPlaceLotInitialized ? 1u : 0u});
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf15 (0x6abfc1)
    cmp("vf15", [&](cTSUserToolPlaceNewLot *t, bool isOrig) {
        const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x6abfc1)(t) : t->UnidentifiedSlot15();
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // vf10 (0x6ac10d): a2=1/0x100/0x101, null msg, unknown msg, cancel, rotate (+1/-1/0 from rot 0 and 3)
    for (int m = 0; m < 10; ++m) {
        cmp("vf10", [&, m](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            t->mRotation = (m >= 8) ? 3 : 0;
            TaggedFake msg{gMsgVT, 1};
            uint32_t a1 = reinterpret_cast<uint32_t>(&msg);
            uint32_t a2 = 0u;
            if (m == 0) a2 = 1u;
            else if (m == 1) a2 = 0x100u;
            else if (m == 2) a2 = 0x101u;
            else if (m == 3) a1 = 0u;
            else if (m == 4) gMsgTypeIn = 0x12345678u;
            else if (m == 5) gMsgTypeIn = 0x8ca297e2u;
            else {
                gMsgTypeIn = 0xacb3a629u;
                gMsgData1In = (m == 6 || m == 8) ? 1 : ((m == 7) ? -1 : 0);
            }
            const uint32_t r = isOrig
                ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x6ac10d)(t, a1, a2) & 0xffu)
                : (t->UnidentifiedSlot10(a1, a2) & 0xffu);
            gEvents.push_back({202, static_cast<uint32_t>(t->mRotation), t->mCancelled ? 1u : 0u});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf29 OnLeftDown (0x6ac182), vf31 OnHoverMove (0x6ac1ee), vf32 OnDragMove (0x6ac1a1)
    cmp("vf29", [&](cTSUserToolPlaceNewLot *t, bool isOrig) {
        PopulatePlaceNew(t, true);
        const float w[2] = {12.5f, 34.75f};
        if (isOrig) ctx.Original<void(__thiscall *)(void *, const float *)>(0x6ac182)(t, w);
        else t->OnLeftDown(w);
        gEvents.push_back({203, Bits(t->mDragStartWorldXY[0]), Bits(t->mDragStartWorldXY[1]), t->mDraggingRotation ? 1u : 0u});
        return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
    });

    for (int valid = 0; valid < 2; ++valid) {
        cmp("vf31", [&, valid](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            const float w[2] = {valid ? 150.0f : -50.0f, 160.0f};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const float *)>(0x6ac1ee)(t, w);
            else t->OnHoverMove(w);
            gEvents.push_back({204, static_cast<uint32_t>(t->mTileX), static_cast<uint32_t>(t->mTileY)});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    for (int m = 0; m < 3; ++m) {
        cmp("vf32", [&, m](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            t->mDraggingRotation = (m != 0);
            t->mDragStartWorldXY[0] = 100.0f;
            t->mDragStartWorldXY[1] = 100.0f;
            const float w[2] = {(m == 2) ? 140.0f : 102.0f, 100.0f};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const float *)>(0x6ac1a1)(t, w);
            else t->OnDragMove(w);
            gEvents.push_back({205, static_cast<uint32_t>(t->mRotation)});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf30 OnLeftUp (0x6ac238): all branches
    for (int m = 0; m < 6; ++m) {
        cTSUserToolPlaceNewLot dummy;
        ScopedVTPatch vtp(static_cast<cITSPlaceNewLot *>(&dummy));
        vtp.Patch(7, reinterpret_cast<void *>(&FSelfCanPlaceNew));
        cmp("vf30", [&, m](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            gSelfCanPlace = (m != 0);
            gUISvcMgrNull = (m == 1);
            gUISvc2Null = (m == 2);
            gPendingDlgNull = (m == 3);
            gPendingLotOk = (m == 5);
            gComLotCreateOk = false; // keep vf30 test focused; PlaceNewLot has its own test
            const float w[2] = {0.0f, 0.0f};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const float *)>(0x6ac238)(t, w);
            else t->OnLeftUp(w);
            gEvents.push_back({206, t->mDraggingRotation ? 1u : 0u, t->mPlacingLot ? 1u : 0u, t->mCancelled ? 1u : 0u});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // SetLotOrigin (0x6ac753), SetLotRotation (0x6ac775), UpdatePlacementPreview (0x6ac7dd), GetPlacementRect (0x6abfc7)
    for (int placing = 0; placing < 2; ++placing) {
        cmp("SetLotOrigin", [&, placing](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            t->mPlacingLot = (placing != 0);
            auto *face = static_cast<cITSPlaceNewLot *>(t);
            if (isOrig) ctx.Original<void(__thiscall *)(void *, int32_t, int32_t)>(0x6ac753)(face, 14, 15);
            else face->SetLotOrigin(14, 15);
            gEvents.push_back({207, static_cast<uint32_t>(t->mTileX), static_cast<uint32_t>(t->mTileY)});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
    for (int m = 0; m < 3; ++m) {
        cmp("SetLotRotation", [&, m](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            t->mPlacingLot = (m == 0);
            t->mRotation = 1;
            const int32_t nextRot = (m == 1) ? 1 : 2;
            auto *face = static_cast<cITSPlaceNewLot *>(t);
            if (isOrig) ctx.Original<void(__thiscall *)(void *, int32_t)>(0x6ac775)(face, nextRot);
            else face->SetLotRotation(nextRot);
            gEvents.push_back({208, static_cast<uint32_t>(t->mRotation)});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
    for (int rot = 0; rot < 4; ++rot) {
        cmp("UpdatePlacementPreview", [&, rot](cTSUserToolPlaceNewLot *t, bool isOrig) {
            PopulatePlaceNew(t, true);
            t->mRotation = rot;
            if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x6ac7dd)(t);
            else t->UpdatePlacementPreview();
            cGZRect r{};
            if (isOrig) ctx.Original<void(__thiscall *)(void *, cGZRect *)>(0x6abfc7)(t, &r);
            else t->GetPlacementRect(&r);
            gEvents.push_back({209, static_cast<uint32_t>(t->mLotRect[0]), static_cast<uint32_t>(t->mLotRect[1]),
                               static_cast<uint32_t>(t->mLotRect[2]), static_cast<uint32_t>(t->mLotRect[3]),
                               static_cast<uint32_t>(r.left), static_cast<uint32_t>(r.top),
                               static_cast<uint32_t>(r.right) ^ (static_cast<uint32_t>(r.bottom) << 8)});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
}

DIFF_TEST(PlaceNewLot_CanPlaceAndPlace, 0x6ac317)
{
    ScopedEnv env(ctx);

    // CanPlaceNewLot (0x6ac073): CanPlaceLot false, true+road, true+no road
    for (int m = 0; m < 3; ++m) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceNewLot t;
            ScopedVTPatch vtp(&t);
            vtp.Patch(21, reinterpret_cast<void *>(&FSelfIsValidTile));
            vtp.Patch(38, reinterpret_cast<void *>(&FSelfAlignEdges));
            PopulatePlaceNew(&t, true);
            t.mPlacementRect[0] = 4; t.mPlacementRect[1] = 5; t.mPlacementRect[2] = 8; t.mPlacementRect[3] = 10;
            t.mLotRect[0] = 5; t.mLotRect[1] = 5; t.mLotRect[2] = 8; t.mLotRect[3] = 10;
            gOccMgrRoadOk = (m != 0);
            gOccMgrCollectHasRoad = (m == 1);
            gRoadOccRect[0] = 4; gRoadOccRect[1] = 5; gRoadOccRect[2] = 5; gRoadOccRect[3] = 10;
            gRoadHasConnAll = false;
            auto *face = static_cast<cITSPlaceNewLot *>(&t);
            const bool ok = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6ac073)(face)
                                   : face->CanPlaceNewLot();
            DetachPlaceNewRefs(&t);
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("CanPlaceNewLot mismatch mode=%d", m);
    }

    // PlaceNewLot (0x6ac317): com fail, no enabled edge, normal (with snapped+unsnapped heights), beach
    for (int m = 0; m < 4; ++m) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolPlaceNewLot t;
            ScopedVTPatch vtp(&t);
            vtp.Patch(38, reinterpret_cast<void *>(&FSelfAlignEdges));
            PopulatePlaceNew(&t, true, m == 3);
            t.mPlacementRect[0] = 4; t.mPlacementRect[1] = 5; t.mPlacementRect[2] = 6; t.mPlacementRect[3] = 7;
            if (m == 3) { // a beach preset's size (19: 5 x 6; they are 5 wide, 3 to 6 deep)
                // FlattenBeachEdge walks from the third tile until it equals the far edge: a lot 2 deep, which no preset
                // is, starts past it and takes 2^32 steps a column on both sides.
                t.mPlacementRect[2] = 9;
                t.mPlacementRect[3] = 11;
            }
            t.mEdgeEnabled[0] = false;
            t.mEdgeEnabled[1] = (m >= 2);
            t.mEdgeEnabled[2] = false;
            t.mEdgeEnabled[3] = false;
            t.mEdgeHeights[1] = 24.0f;
            gComLotCreateOk = (m != 0);
            gWaterLevel = 20.0f;
            gDefaultHeight = 24.0f; // already snapped (128 * 0.1875)
            if (m >= 2) gHeightOverrides.push_back({5, 6, 24.1f}); // unsnapped -> triggers SetHeightAt
            if (m == 3) {
                // Under water at the first and last tile of the walk (raised) and at the far edge (not reached); one at
                // the water level (left alone).
                gHeightOverrides.push_back({4, 8, 19.0f});
                gHeightOverrides.push_back({9, 10, 18.0f});
                gHeightOverrides.push_back({6, 11, 17.0f});
                gHeightOverrides.push_back({7, 9, 20.0f});
            }
            cRZString name("PlacedNew");
            auto *face = static_cast<cITSPlaceNewLot *>(&t);
            ctx.Mark(m == 0 ? "PNL_0" : (m == 1 ? "PNL_1" : (m == 2 ? "PNL_2" : "PNL_3")));
            const bool ok = isOrig
                ? ctx.Original<bool(__thiscall *)(void *, const cIGZString *, uint32_t)>(0x6ac317)(face, name.AsInterface(), 3u)
                : face->PlaceNewLot(name.AsInterface(), 3u);
            DetachPlaceNewRefs(&t);
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("PlaceNewLot mismatch mode=%d", m);
    }

    // LoadSmoothingTunables (0x6ac568) via StandIns
    {
        shape::StandIn dirs(0x1d0c60, &appinit::GetAppOptionList, &StandGetAppOptionList);
        shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
        shape::StandIn getStr(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandIniGetString);

        const std::vector<std::vector<StandTunEntry>> scenarios = {
            {},
            {{"missing.ini", false, false, "", false, ""}},
            {{"empty.ini", true, false, "", false, ""}},
            {{"talus.ini", true, true, "3.5", false, ""}},
            {{"passes.ini", true, false, "", true, "12"}},
            {{"both.ini", true, true, "4.25", true, "6"}},
        };
        for (size_t i = 0; i < scenarios.size(); ++i) {
            gStandEntries = scenarios[i];
            ts2_rva_10dd190 = false;
            ts2_rva_102a558 = 1.5f;
            ts2_rva_102a55c = 5u;
            ctx.Original<void(__cdecl *)()>(0x6ac568)();
            const bool la = ts2_rva_10dd190;
            const float ta = ts2_rva_102a558;
            const uint32_t pa = ts2_rva_102a55c;

            ts2_rva_10dd190 = false;
            ts2_rva_102a558 = 1.5f;
            ts2_rva_102a55c = 5u;
            cTSUserToolPlaceNewLot::LoadSmoothingTunables();
            const bool lb = ts2_rva_10dd190;
            const float tb = ts2_rva_102a558;
            const uint32_t pb = ts2_rva_102a55c;

            ++ctx.cases;
            if (la != lb || Bits(ta) != Bits(tb) || pa != pb) {
                ctx.Fail("LoadSmoothingTunables mismatch scenario=%zu", i);
            }
        }
    }
}

// ---- cTSUserToolMoveLotToCatalog tests --------------------------------------------------------------------------

DIFF_TEST(MoveLotToCatalog_LifetimeAndFactory, 0x68ac0d)
{
    ScopedEnv env(ctx);
    using FactoryFn = cTSUserToolMoveLotToCatalog *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    auto origFactory = ctx.Original<FactoryFn>(0x68aca7);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x68ac85);

    for (int origBuild = 0; origBuild < 2; ++origBuild) {
        for (int origDestroy = 0; origDestroy < 2; ++origDestroy) {
            ++ctx.cases;
            AllocationCounter ac;
            ResetFakes();
            cTSUserToolMoveLotToCatalog *p = origBuild ? origFactory() : cTSUserToolMoveLotToCatalog::Create();
            if (!p) { ctx.Fail("MoveLotToCatalog factory null"); continue; }
            if (origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Original, cTSUserToolMoveLotToCatalog::kVTable))
                ctx.Fail("MoveLotToCatalog orig vtable mismatch");
            if (!origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Ours, cTSUserToolMoveLotToCatalog::kVTable))
                ctx.Fail("MoveLotToCatalog our vtable mismatch");
            if (p->mHoveredLotId != 0 || p->mCanceled || p->mCatalogNeighborhood != nullptr)
                ctx.Fail("MoveLotToCatalog ctor field init mismatch");
            p->mCatalogNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            if (origDestroy) origDelDtor(p, 1);
            else delete p;
            if (ac.Blocks() != 0) ctx.Fail("MoveLotToCatalog lifetime alloc leak");
            if (gRefEvents.size() != 1 || gRefEvents[0][0] != 2 || gRefEvents[0][1] != 2)
                ctx.Fail("MoveLotToCatalog dtor did not release mCatalogNeighborhood");
        }
    }
    {
        ++ctx.cases;
        alignas(cTSUserToolMoveLotToCatalog) uint8_t b[sizeof(cTSUserToolMoveLotToCatalog)];
        new (b) cTSUserToolMoveLotToCatalog();
        cTSUserToolMoveLotToCatalogAdapters::DeletingDestructor(reinterpret_cast<cTSUserToolMoveLotToCatalog *>(b), nullptr, 0);
        AllocationCounter ac;
        cTSUserToolMoveLotToCatalog *p = cTSUserToolMoveLotToCatalog::Create();
        cTSUserToolMoveLotToCatalogAdapters::DeletingDestructor(p, nullptr, 1);
        if (ac.Blocks() != 0) ctx.Fail("MoveLotToCatalog adapter deleting dtor leak");
    }
}

DIFF_TEST(MoveLotToCatalog_SlotsAndHelpers, 0x68ae38)
{
    ScopedEnv env(ctx);
    shape::StandIn strStand(0x1d0e90u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);

    auto cmp = [&](const char *label, auto &&fn) {
        ctx.Mark(label);
        ++ctx.cases;
        cTSUserToolMoveLotToCatalog orig, ours;
        ScopedVTPatch vtpO(&orig), vtpU(&ours);
        vtpO.Patch(23, reinterpret_cast<void *>(&FSelfPickLot));
        vtpO.Patch(24, reinterpret_cast<void *>(&FSelfPickLotName));
        vtpO.Patch(35, reinterpret_cast<void *>(&FSelfAddHL));
        vtpO.Patch(36, reinterpret_cast<void *>(&FSelfRemHL));
        vtpU.Patch(23, reinterpret_cast<void *>(&FSelfPickLot));
        vtpU.Patch(24, reinterpret_cast<void *>(&FSelfPickLotName));
        vtpU.Patch(35, reinterpret_cast<void *>(&FSelfAddHL));
        vtpU.Patch(36, reinterpret_cast<void *>(&FSelfRemHL));
        ResetFakes();
        const Snapshot a = fn(&orig, true);
        orig.mCatalogNeighborhood = nullptr;
        orig.mSceneGraphWin = nullptr;
        ResetFakes();
        const Snapshot b = fn(&ours, false);
        ours.mCatalogNeighborhood = nullptr;
        ours.mSceneGraphWin = nullptr;
        if (!(a == b)) ctx.Fail("MoveLotToCatalog mismatch [%s]", label);
    };

    // Init (0x68add1): null gsc, null hoodInfo, hoodKind=1, hoodKind=2
    for (int m = 0; m < 4; ++m) {
        cmp("Init", [&, m](cTSUserToolMoveLotToCatalog *t, bool isOrig) {
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mIsUniversityHood = (m == 2); // verify cleared when hoodKind=1
            gGscNull = (m == 0);
            gHoodInfoNull = (m == 1);
            gHoodKind = (m == 3) ? 2u : 1u;
            const bool ok = isOrig ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x68add1)(t, 0u)
                                   : t->Init(0u);
            gEvents.push_back({200, t->mIsUniversityHood ? 1u : 0u, t->mCatalogNeighborhood ? 1u : 0u});
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // Folded vf5 (0x68682e), vf10 (0x686678), vf14 (0x6865bc), and vf15 (0x68acdc)
    for (int hasWin = 0; hasWin < 2; ++hasWin) {
        cmp("vf5", [&, hasWin](cTSUserToolMoveLotToCatalog *t, bool isOrig) {
            t->mSceneGraphWin = hasWin ? reinterpret_cast<cITSWinSceneGraph *>(&gWinObj) : nullptr;
            t->mInitialized = false;
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x68682e)(t) : t->Shutdown();
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
    for (uint32_t mt : {0x8ca297e2u, 0x11112222u}) {
        cmp("vf10_14", [&, mt](cTSUserToolMoveLotToCatalog *t, bool isOrig) {
            gMsgTypeIn = mt;
            t->mCanceled = false;
            TaggedFake msg{gMsgVT, 1};
            const uint32_t r = isOrig
                ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x686678)(t, reinterpret_cast<uint32_t>(&msg), 0) & 0xffu)
                : (t->UnidentifiedSlot10(reinterpret_cast<uint32_t>(&msg), 0) & 0xffu);
            const uint32_t f14 = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6865bc)(t) : t->UnidentifiedSlot14();
            gEvents.push_back({201, f14});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
    cmp("vf15", [&](cTSUserToolMoveLotToCatalog *t, bool isOrig) {
        const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x68acdc)(t) : t->UnidentifiedSlot15();
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // GetLotHighlightStyle (0x68ace2): null hood, null lot, !res, flag 0x40, home!=biz, home==biz, types 0/1/2
    for (int m = 0; m < 9; ++m) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            gHoodNull = (m == 0);
            gLotAMissing = (m == 1);
            gLotHasResA = (m != 2);
            gBaseHasFlag40A = (m == 3);
            gFamilyNull = !(m == 4 || m == 5);
            gFamHomeLot = 10;
            gFamBizLot = (m == 4) ? 30 : 10;
            gBaseLotTypeA = (m == 7) ? 1u : ((m == 8) ? 2u : 0u);
            cRZString out("old");
            const bool ok = isOrig ? ctx.Original<bool(__stdcall *)(int32_t, cRZString *)>(0x68ace2)(10, &out)
                                   : cTSUserToolMoveLotToCatalog::GetLotHighlightStyle(10, &out);
            gStrEvents.emplace_back(out.mString);
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        };
        if (!(run(true) == run(false))) ctx.Fail("GetLotHighlightStyle mismatch mode=%d", m);
    }

    // vf17 (0x68ae38): event 3 (miss, same, new ok, new missing, new 0), event 4 (miss, hit), event 9
    for (int m = 0; m < 8; ++m) {
        cmp("vf17", [&, m](cTSUserToolMoveLotToCatalog *t, bool isOrig) {
            t->mCatalogNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            t->mHoveredLotId = (m == 1) ? 10 : 99;
            gPickLotOk = (m != 0 && m != 5);
            gPickLotId = (m == 4) ? 0 : 10;
            gLotAMissing = (m == 3);
            gDialogReturn = 0u;
            const uint32_t ev = (m < 5) ? 3u : ((m < 7) ? 4u : 9u);
            const int32_t pos[2] = {11, 22};
            const uint32_t r = isOrig
                ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(0x68ae38)(t, 0, ev, pos) & 0xffu)
                : (t->OnMouseEventInternal(0, ev, pos) & 0xffu);
            gEvents.push_back({202, static_cast<uint32_t>(t->mHoveredLotId)});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
}

DIFF_TEST(MoveLotToCatalog_ConfirmAndMove, 0x68af29)
{
    ScopedEnv env(ctx);
    shape::StandIn strStand(0x1d0e90u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);
    using Fn = void(__thiscall *)(void *, int32_t);
    auto origFn = ctx.Original<Fn>(0x68af29);

    for (int m = 0; m < 12; ++m) {
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            ResetFakes();
            cTSUserToolMoveLotToCatalog t;
            t.mCatalogNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            t.mIsUniversityHood = (m == 8);
            gLotAMissing = (m == 0);
            gLotHasResA = (m != 1);
            gBaseHasFlag40A = (m == 2);
            gBaseLotTypeA = (m == 3 || m == 4) ? 8u : 0u;
            gLotConnCountA = (m == 3) ? 1 : 0;
            gFamilyNull = !(m >= 5 && m <= 8);
            gFamHomeLot = 10;
            gFamBizLot = (m == 5 || m == 6) ? 30 : 10;
            gBizLotNull = (m == 6);
            gResLoadOk = (m != 9);
            gDialogReturn = (m == 10 || m == 11) ? ((m == 11) ? 0x5301814cu : 0u) : 0u;
            if (m == 7 || m == 8) gDialogReturn = 0u;

            AllocationCounter ac;
            if (isOrig) origFn(&t, 10);
            else t.ConfirmAndMoveLotToCatalog(10);
            t.mCatalogNeighborhood = nullptr;
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("ConfirmAndMoveLotToCatalog mismatch mode=%d ev=%zu/%zu ref=%zu/%zu str=%zu/%zu alloc=%d/%d",
                     m, sO.events.size(), sU.events.size(), sO.refs.size(), sU.refs.size(),
                     sO.strs.size(), sU.strs.size(), sO.allocDelta, sU.allocDelta);
        }
    }
}
