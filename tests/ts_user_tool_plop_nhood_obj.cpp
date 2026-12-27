// Differential tests for Lane 261221ao:
//   - cTSUserToolPlopNeighborhoodObject (src/ts/cTSUserToolPlopNeighborhoodObject.{h,cpp}, vtable 0xdeb5d4, 0xf0 B,
//     26 hooked functions; folded base bodies 0x60e708/0x78d9a2/0x145260/0x140fe0/0x147480/0x1474a0/0x300a0 and STL
//     helper 0x22589e are not hooked):
//     ctor 0x6b1887, Create 0x6b1a95, dtor 0x6b1920, vf16 0x6b19ee, vf3/DoMessage 0x6b1a10, vf4/Init 0x6b1ad0,
//     vf5/Shutdown 0x6b2ad1, vf10 0x6b1f9a, vf11 0x6b2b78, vf15 0x6b1aca, vf17 0x6b2145,
//     CreatePreviewFromProduct 0x6b1c05, CanPlaceOccupant 0x6b1d5f, RecordUndoAction 0x6b20ae,
//     NotifyOccupantChanged 0x6b21a9, CommitPlacement 0x6b2256, OnMouseDown 0x6b22ab, OnMouseMove 0x6b22fd,
//     OnMouseUp 0x6b2464, CancelPlacement 0x6b25da, RestoreMovingOccupant 0x6b263c, SaveMovingOccupantState 0x6b272e,
//     SelectProduct 0x6b27f9, UpdatePreviewPosition 0x6b2826, ApplyRotation 0x6b29ff,
//     UpdatePlacementHighlight 0x6b2b94.
//   - cTSUserToolUndoableNHoodObject (vtables 0xdec5cc and 0xdec634, 0x84 bytes):
//     ctor 0x6bfe4d, dtor 0x6bfeb5, deleting dtor 0x6bff56, Create 0x6bff98, CancelMove 0x6bff78, RecordPlace 0x6bffd3,
//     RecordMoveStart 0x6c0099, RecordMoveEnd 0x6c015f, RecordDelete 0x6c0225, and through the slots of records that
//     each side builds, calls and destroys itself (with the change's destructor, 0x6bff11): UndoSelf / RedoSelf 0x6c02ec, CommitSelf 0x6c02f4 with ReverseChange
//     0x6c0304, TakeAway 0x6c03d6, PutBack 0x6c051c and MoveBack 0x6c0410. References are compared as net counts.
//
// Narrowings (docs/verification.md):
//   - OnMouseUp (0x6b2464): cTSString::Construct (0x1d0e90) is stood in (`StandTSString`) via `shape::StandIn`
//     because the uninitialized image's CRT `_onexit` corrupts heap under difftest; `cTSString` is verified separately
//     in `tests/ts_string.cpp`. Also matches cTSNHoodUserToolBase::ShowValidationErrors (0x79ac10) /
//     ShowValidationError (0x79abb6) / ShowWorldTooltip (0x79ab7d) inline; both sides compare identical AddTooltip
//     calls and arguments.
//   - The undo record's ctor (0x6bfe4d): the positions and rotations are not compared before a Record* has set them; the
//     original leaves them as the memory was, ours sets them to 0. A move's end is recorded after its start.
//   - PutBack (0x6c051c narrowed): what was placed or deleted was flora or a prop, the only occupants the tool has; for
//     another one 0x6c057b and 0x6c05cc read a rotation that was never set.
//   - CanPlaceOccupant (0x6b1d5f): uses `ServiceRefVector` (allocator service via `svcfx::AllocatorScope`) so both
//     the original's `0x22589e` (`std::vector::_Tidy`) and ours release and free identically.
//   - Ctor (0x6b1887): leaves `mPlacing` (+0xa8) and `mUnidentified94` (+0x94..+0x9f) untouched, matching the original;
//     both sides start from identical bytes (mRandom seeded via `ConstructAt(UINT32_MAX, 0x6b18c1u)`).
//   - ApplyRotation (0x6b29ff): the `degrees` argument is ignored by the original, which reads `mRotation` (+0x84).
//   - UpdatePreviewPosition (0x6b2826): exact sign-magnitude-to-ordered ULP distance check (`diff < -32 || diff > 31`).
//   - Sound keys `ts2_rva_10de540` ("ui_error") and `ts2_rva_10de604` ("ui_build_garden_plop") are owned statics
//     populated at runtime by StaticInit.cpp; tests install non-zero sentinel values in the image globals.
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "vtable_faces.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <vector>

// Named, not taken from an object: the record's constructor asks the globals for the occupant manager.
#define NHOOD_RECORD_TABLES(X)                                                                                              \
    X(NHoodRecordVt, "??_7cTSUserToolUndoableNHoodObject@@6BcITSUserToolUndoable@@@", 0xdec5cc)                             \
    X(NHoodRecordVt4, "??_7cTSUserToolUndoableNHoodObject@@6BcIGZMessageTarget2@@@", 0xdec634)
VTFACES_TABLES(NHOOD_RECORD_TABLES);

namespace {

using difftest::AllocationCounter;

// Vtable pair registration for cTSUserToolPlopNeighborhoodObject (real compiler-emitted vtable).
const void *PlopNHoodObjOwnVTable()
{
    static const cTSUserToolPlopNeighborhoodObject probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kPlopNHoodObjVtPairs[] = {
    {"cTSUserToolPlopNeighborhoodObject", cTSUserToolPlopNeighborhoodObject::kVTable, &PlopNHoodObjOwnVTable},
    {"cTSUserToolUndoableNHoodObject", cTSUserToolUndoableNHoodObject::kVTable,
     []() -> const void * { return &VTF_NHoodRecordVt; }},
    {"cTSUserToolUndoableNHoodObject +4", cTSUserToolUndoableNHoodObject::kMsgVTable,
     []() -> const void * { return &VTF_NHoodRecordVt4; }},
};
REGISTER_VT_PAIRS(kPlopNHoodObjVtPairs);

uint32_t Bits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    return u;
}

float FromBits(uint32_t u)
{
    float f = 0.0f;
    std::memcpy(&f, &u, 4);
    return f;
}

void Check(difftest::Context &ctx, bool ok, const char *label)
{
    ++ctx.cases;
    if (!ok) {
        ctx.Fail("mismatch: %s", label);
    }
}

struct SimpleRng {
    uint32_t state;
    explicit SimpleRng(uint32_t seed) : state(seed) {}
    uint32_t Next()
    {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }
};

// ---- Shared event recording & tagged fakes ----------------------------------------------------------------------

using Ev = std::array<uint32_t, 8>;
std::vector<Ev> gEvents;
std::vector<Ev> gRefEvents;
std::vector<std::string> gStrEvents;

struct TaggedFake {
    void **vt;
    uint32_t tag;
};

struct ProductFake {
    void **mainVt;
    const int32_t *vbptr;
    void **unkVt;
    void **matVt;
    void **idVt;
    uint32_t tag;
};
const int32_t kProductVbTable[4] = {0, 4, 8, 12};

void *gGlobalsVT[32];
void *gHoodVT[64];
void *gTerrainVT[48];
void *gOccMgrVT[28];
void *gCatalogVT[80];
void *gWinVT[64];
void *gMsgSrvVT[12];
void *gMsgVT[40];
void *gStateSvcVT[44];
void *gToolbarVT[96];
void *gUndoMgrVT[12];
void *gUndoObjVT[28];
void *gSoundVT[16];
void *gConfigVT[84];
void *gOccVT[20];
void *gFloraFaceVT[12];
void *gPropFaceVT[12];
void *gProdMainVT[16];
void *gProdUnkVT[8];
void *gProdMatVT[36];
void *gProdIdVT[8];

TaggedFake gGlobalsObj{gGlobalsVT, 1};
TaggedFake gHoodObj{gHoodVT, 2};
TaggedFake gTerrainObj{gTerrainVT, 3};
TaggedFake gOccMgrObj{gOccMgrVT, 4};
TaggedFake gCatalogObj{gCatalogVT, 5};
TaggedFake gWinObj{gWinVT, 6};
TaggedFake gMsgSrvObj{gMsgSrvVT, 7};
TaggedFake gStateSvcObj{gStateSvcVT, 8};
TaggedFake gToolbarObj{gToolbarVT, 9};
TaggedFake gUndoMgrObj{gUndoMgrVT, 10};
TaggedFake gUndoObjStorage[17];
#define gUndoObj (gUndoObjStorage[0])
TaggedFake gSoundObj{gSoundVT, 12};
TaggedFake gConfigObj{gConfigVT, 13};
TaggedFake gOccMain{gOccVT, 20};
TaggedFake gOccOther1{gOccVT, 21};
TaggedFake gOccOther2{gOccVT, 22};
TaggedFake gFloraFace{gFloraFaceVT, 30};
TaggedFake gPropFace{gPropFaceVT, 31};
TaggedFake gCreatedFloraFace{gFloraFaceVT, 32};
TaggedFake gCreatedPropFace{gPropFaceVT, 33};
TaggedFake gCreatedOcc{gOccVT, 34};
TaggedFake gPickedOcc{gOccVT, 35};
TaggedFake gMsgIn{gMsgVT, 40};
TaggedFake gMsgStd{gMsgVT, 41};
ProductFake gProdA{gProdMainVT, kProductVbTable, gProdUnkVT, gProdMatVT, gProdIdVT, 50};
ProductFake gProdB{gProdMainVT, kProductVbTable, gProdUnkVT, gProdMatVT, gProdIdVT, 51};

// Configurable fake state
uint32_t gHoodWidth = 128;
uint32_t gHoodHeight = 128;
uint32_t gConfigGuid = 0x12345678u;
ProductFake *gFindExtraReturn = nullptr;
ProductFake *gOccCatalogReturn = &gProdA;
uint32_t gProdKind = 0;
bool gProdAllowLot = true;
bool gProdForceLot = false;
bool gProdAllowOcc = false;
uint32_t gProdPlacementType = 0;
bool gLotOverlapFound = false;
uint32_t gCellWaterMask = 0xffffu;
uint32_t gCellWaterCallIdx = 0;
bool gFindOccRet = false;
int32_t gFindOccCount = 0;
bool gIntersects1 = false;
bool gIntersects2 = false;
int32_t gTileBounds[4] = {2, 3, 4, 5};
float gOccPos[3] = {10.0f, 20.0f, 30.0f};
float gOccBoundsMin[2] = {1.0f, 2.0f};
float gOccBoundsMax[2] = {5.0f, 6.0f};
uint8_t gOccType = 8;
uint32_t gOccLayer = 3;
bool gOccQiProp = true;
bool gOccQiFlora = false;
float gFloraRot = 45.0f;
float gPropRot = 135.0f;
float gGroundHeight = 15.0f;
float gWaterLevel = 20.0f;
uint32_t gLayerMask = 0; // of a product: 0 for flora
bool gMsgQiStdOk = true;
uint32_t gMsgTypeIn = 0;
uint32_t gMsgData1In = 0;
bool gSelfPickGroundRet = true;
float gSelfPickGroundXY[2] = {50.0f, 60.0f};
bool gSelfPickOccRet = false;
uint8_t gSelfPickOccType = 8;
std::string gFakeTooltipText = "TooltipErr";

void ResetFakeState()
{
    gEvents.clear();
    gRefEvents.clear();
    gStrEvents.clear();
    gHoodWidth = 128;
    gHoodHeight = 128;
    gConfigGuid = 0x12345678u;
    gFindExtraReturn = nullptr;
    gOccCatalogReturn = &gProdA;
    gProdKind = 0;
    gProdAllowLot = true;
    gProdForceLot = false;
    gProdAllowOcc = false;
    gProdPlacementType = 0;
    gLotOverlapFound = false;
    gCellWaterMask = 0xffffu;
    gCellWaterCallIdx = 0;
    gFindOccRet = false;
    gFindOccCount = 0;
    gIntersects1 = false;
    gIntersects2 = false;
    gTileBounds[0] = 2;
    gTileBounds[1] = 3;
    gTileBounds[2] = 4;
    gTileBounds[3] = 5;
    gOccPos[0] = 10.0f;
    gOccPos[1] = 20.0f;
    gOccPos[2] = 30.0f;
    gOccBoundsMin[0] = 1.0f;
    gOccBoundsMin[1] = 2.0f;
    gOccBoundsMax[0] = 5.0f;
    gOccBoundsMax[1] = 6.0f;
    gOccType = 8;
    gOccLayer = 3;
    gOccQiProp = true;
    gOccQiFlora = false;
    gFloraRot = 45.0f;
    gPropRot = 135.0f;
    gGroundHeight = 15.0f;
    gWaterLevel = 20.0f;
    gLayerMask = 0;
    gMsgQiStdOk = true;
    gMsgTypeIn = 0;
    gMsgData1In = 0;
    gSelfPickGroundRet = true;
    gSelfPickGroundXY[0] = 50.0f;
    gSelfPickGroundXY[1] = 60.0f;
    gSelfPickOccRet = false;
    gSelfPickOccType = 8;
    gFakeTooltipText = "TooltipErr";
}

// ---- Fake method implementations --------------------------------------------------------------------------------

uint32_t __fastcall FAddRef(TaggedFake *self, void *)
{
    gRefEvents.push_back({1, self->tag});
    return 2;
}
uint32_t __fastcall FRelease(TaggedFake *self, void *)
{
    gRefEvents.push_back({2, self->tag});
    return 1;
}
uint32_t __fastcall FProdUnkAddRef(void **unkFace, void *)
{
    const auto *prod = reinterpret_cast<const ProductFake *>(reinterpret_cast<const uint8_t *>(unkFace) - 8);
    gRefEvents.push_back({3, prod->tag});
    return 2;
}
uint32_t __fastcall FProdUnkRelease(void **unkFace, void *)
{
    const auto *prod = reinterpret_cast<const ProductFake *>(reinterpret_cast<const uint8_t *>(unkFace) - 8);
    gRefEvents.push_back({4, prod->tag});
    return 1;
}

void *__fastcall FGlobHood(TaggedFake *, void *) { return &gHoodObj; }
void *__fastcall FGlobTerrain(TaggedFake *, void *) { return &gTerrainObj; }
void *__fastcall FGlobOccMgr(TaggedFake *, void *) { return &gOccMgrObj; }
void *__fastcall FGlobCatalog(TaggedFake *, void *) { return &gCatalogObj; }

float __fastcall FHoodCellSize(TaggedFake *, void *) { return 10.0f; }
uint32_t __fastcall FHoodWidth(TaggedFake *, void *) { return gHoodWidth; }
uint32_t __fastcall FHoodHeight(TaggedFake *, void *) { return gHoodHeight; }
void *__fastcall FHoodFindLotOverlap(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({10, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
    return gLotOverlapFound ? &gHoodObj : nullptr;
}

float __fastcall FTerrainGetInterp(TaggedFake *, void *, float x, float y)
{
    gEvents.push_back({15, Bits(x), Bits(y)});
    return gGroundHeight;
}
float __fastcall FTerrainGetWater(TaggedFake *, void *)
{
    gEvents.push_back({16});
    return gWaterLevel;
}
bool __fastcall FTerrainCellUnderWater(TaggedFake *, void *, uint32_t x, uint32_t y)
{
    const bool r = ((gCellWaterMask >> (gCellWaterCallIdx++ & 15u)) & 1u) != 0;
    gEvents.push_back({17, x, y, r ? 1u : 0u});
    return r;
}
bool __fastcall FTerrainCellAboveWater(TaggedFake *, void *, uint32_t x, uint32_t y)
{
    const bool r = ((gCellWaterMask >> (gCellWaterCallIdx++ & 15u)) & 1u) != 0;
    gEvents.push_back({18, x, y, r ? 1u : 0u});
    return r;
}

bool __fastcall FOccMgrAdd(TaggedFake *, void *, void *occ)
{
    gEvents.push_back({20, reinterpret_cast<TaggedFake *>(occ)->tag});
    return true;
}
void __fastcall FOccMgrRemove(TaggedFake *, void *, void *occ)
{
    gEvents.push_back({21, reinterpret_cast<TaggedFake *>(occ)->tag});
}
void __fastcall FOccMgrUpdate(TaggedFake *, void *, void *occ)
{
    gEvents.push_back({22, reinterpret_cast<TaggedFake *>(occ)->tag});
}
bool __fastcall FOccMgrFindInRect(TaggedFake *, void *, const int32_t *rect, uint8_t mask, ServiceRefVector *out)
{
    gEvents.push_back({23, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), mask});
    if (!gFindOccRet) {
        return false;
    }
    if (out != nullptr && gFindOccCount > 0) {
        out->PushBack(&gOccOther1);
        if (gFindOccCount > 1) {
            out->PushBack(&gOccOther2);
        }
    }
    return true;
}
void *__fastcall FOccMgrCreateFlora(TaggedFake *, void *)
{
    gEvents.push_back({24});
    return &gCreatedFloraFace;
}
void *__fastcall FOccMgrCreateProp(TaggedFake *, void *)
{
    gEvents.push_back({25});
    return &gCreatedPropFace;
}

uint32_t __fastcall FOccMgrLayerMask(TaggedFake *, void *, void *product)
{
    gEvents.push_back({26, static_cast<ProductFake *>(product)->tag});
    return gLayerMask;
}

void *__fastcall FCatalogFindExtra(TaggedFake *, void *, uint32_t guid)
{
    gEvents.push_back({30, guid});
    return gFindExtraReturn;
}

void __fastcall FWinSetCursor(TaggedFake *, void *, uint32_t c) { gEvents.push_back({40, c}); }
void __fastcall FWinSetAccel(TaggedFake *, void *, uint32_t a) { gEvents.push_back({41, a}); }
bool __fastcall FWinAddTooltip(TaggedFake *, void *, const float *pos, const cIGZString *text, uint32_t dur,
                               int32_t style, const char *title, uint32_t icon)
{
    gEvents.push_back({42, Bits(pos[0]), Bits(pos[1]), Bits(pos[2]), dur, static_cast<uint32_t>(style),
                       title ? 1u : 0u, icon});
    gStrEvents.emplace_back(text ? text->Data() : "");
    return true;
}
void __fastcall FWinRemTooltips(TaggedFake *, void *) { gEvents.push_back({43}); }

bool __fastcall FMsgSrvPost(TaggedFake *, void *, cIGZMessage2 *msg, bool)
{
    auto *const stdMsg = static_cast<cIGZMessage2Standard *>(msg);
    gEvents.push_back({50, stdMsg->GetType(), stdMsg->HasData1() ? stdMsg->GetData1() : 0xeeeeeeeeu,
                       stdMsg->HasIGZUnknown() ? reinterpret_cast<TaggedFake *>(stdMsg->GetIGZUnknown())->tag : 0u});
    return true;
}
bool __fastcall FMsgSrvAddNotif(TaggedFake *, void *, void *, uint32_t id)
{
    gEvents.push_back({51, id});
    return true;
}
bool __fastcall FMsgSrvRemNotif(TaggedFake *, void *, void *, uint32_t id)
{
    gEvents.push_back({52, id});
    return true;
}

bool __fastcall FMsgQI(TaggedFake *, void *, uint32_t iid, void **out)
{
    gEvents.push_back({55, iid});
    if (iid == cIGZMessage2Standard::kIid && gMsgQiStdOk) {
        *out = &gMsgStd;
        FAddRef(&gMsgStd, nullptr);
        return true;
    }
    return false;
}
uint32_t __fastcall FMsgGetType(TaggedFake *, void *) { return gMsgTypeIn; }
uint32_t __fastcall FMsgGetData1(TaggedFake *, void *) { return gMsgData1In; }

void *__fastcall FStateGetTerrainFx(TaggedFake *, void *) { return nullptr; }
void *__fastcall FToolbarWin94(TaggedFake *, void *) { return &gUndoMgrObj; }

void __fastcall FUndoMgrCreate(TaggedFake *, void *, uint32_t clsid, void **out)
{
    gEvents.push_back({60, clsid});
    std::memset(gUndoObjStorage, 0, sizeof(gUndoObjStorage));
    gUndoObj.vt = gUndoObjVT;
    gUndoObj.tag = 11;
    *out = &gUndoObj;
    FAddRef(&gUndoObj, nullptr);
}
void __fastcall FUndoMgrPushAndDo(TaggedFake *, void *, void *obj)
{
    auto *const u = reinterpret_cast<cTSUserToolUndoableNHoodObject *>(obj);
    gEvents.push_back({61, reinterpret_cast<TaggedFake *>(obj)->tag, u->mChange.mActionKind});
}
void __fastcall FUndoObjShutdown(TaggedFake *, void *) { gEvents.push_back({62}); }

void __fastcall FSoundPlay(TaggedFake *, void *, uint32_t ch, uint32_t key, uint32_t a, uint32_t b, uint32_t c)
{
    gEvents.push_back({65, ch, key, a, b, c});
}
const uint32_t *__fastcall FConfigGetGuid(TaggedFake *, void *) { return &gConfigGuid; }

bool __fastcall FOccQI(TaggedFake *self, void *, uint32_t iid, void **out)
{
    gEvents.push_back({70, self->tag, iid});
    if (iid == cITSNHoodPropOccupant::kIid && gOccQiProp) {
        *out = &gPropFace;
        FAddRef(&gPropFace, nullptr);
        return true;
    }
    if (iid == cITSNHoodFloraOccupant::kIid && gOccQiFlora) {
        *out = &gFloraFace;
        FAddRef(&gFloraFace, nullptr);
        return true;
    }
    return false;
}
uint8_t __fastcall FOccGetType(TaggedFake *self, void *)
{
    return (self->tag == 35) ? gSelfPickOccType : gOccType;
}
uint32_t __fastcall FOccGetLayer(TaggedFake *, void *) { return gOccLayer; }
void __fastcall FOccSetPos(TaggedFake *self, void *, const float *pos)
{
    gEvents.push_back({71, self->tag, Bits(pos[0]), Bits(pos[1]), Bits(pos[2])});
}
void __fastcall FOccGetPos(TaggedFake *self, void *, float *out)
{
    gEvents.push_back({73, self->tag});
    out[0] = gOccPos[0];
    out[1] = gOccPos[1];
    out[2] = gOccPos[2];
}
void __fastcall FOccGetBounds(TaggedFake *, void *, float *outMin, float *outMax)
{
    outMin[0] = gOccBoundsMin[0];
    outMin[1] = gOccBoundsMin[1];
    outMax[0] = gOccBoundsMax[0];
    outMax[1] = gOccBoundsMax[1];
}
void __fastcall FOccGetTileBounds(TaggedFake *, void *, int32_t *out)
{
    out[0] = gTileBounds[0];
    out[1] = gTileBounds[1];
    out[2] = gTileBounds[2];
    out[3] = gTileBounds[3];
}
bool __fastcall FOccIntersects(TaggedFake *self, void *, const float *minPt, const float *maxPt)
{
    gEvents.push_back({72, self->tag, Bits(minPt[0]), Bits(minPt[1]), Bits(maxPt[0]), Bits(maxPt[1])});
    return (self->tag == 21) ? gIntersects1 : gIntersects2;
}
void *__fastcall FOccGetCatalog(TaggedFake *, void *) { return gOccCatalogReturn; }

void *__fastcall FFloraAsOcc(TaggedFake *self, void *)
{
    gEvents.push_back({75, self->tag});
    return (self->tag == 32) ? &gCreatedOcc : &gOccMain;
}
void __fastcall FFloraSetProd(TaggedFake *self, void *, void *prod)
{
    gEvents.push_back({76, self->tag, reinterpret_cast<ProductFake *>(prod)->tag});
}
void __fastcall FFloraSetRot(TaggedFake *self, void *, float deg)
{
    gEvents.push_back({77, self->tag, Bits(deg)});
}
float __fastcall FFloraGetRot(TaggedFake *, void *) { return gFloraRot; }

void *__fastcall FPropAsOcc(TaggedFake *self, void *)
{
    gEvents.push_back({80, self->tag});
    return (self->tag == 33) ? &gCreatedOcc : &gOccMain;
}
void __fastcall FPropSetProd(TaggedFake *self, void *, void *prod)
{
    gEvents.push_back({81, self->tag, reinterpret_cast<ProductFake *>(prod)->tag});
}
void __fastcall FPropSetRot(TaggedFake *self, void *, float deg)
{
    gEvents.push_back({82, self->tag, Bits(deg)});
}
float __fastcall FPropGetRot(TaggedFake *, void *) { return gPropRot; }

uint32_t __fastcall FProdGetKind(ProductFake *, void *) { return gProdKind; }
bool __fastcall FProdAllowLot(ProductFake *, void *) { return gProdAllowLot; }
bool __fastcall FProdForceLot(ProductFake *, void *) { return gProdForceLot; }
bool __fastcall FProdAllowOcc(ProductFake *, void *) { return gProdAllowOcc; }
uint32_t __fastcall FProdPlacementType(ProductFake *, void *) { return gProdPlacementType; }

bool __fastcall FSelfPickGround(void *, void *, int32_t x, int32_t y, float *out)
{
    gEvents.push_back({90, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    if (!gSelfPickGroundRet) {
        return false;
    }
    out[0] = gSelfPickGroundXY[0];
    out[1] = gSelfPickGroundXY[1];
    return true;
}
bool __fastcall FSelfPickOcc(void *, void *, const int32_t *pos, cIGZUnknown **out)
{
    gEvents.push_back({91, static_cast<uint32_t>(pos[0]), static_cast<uint32_t>(pos[1])});
    if (!gSelfPickOccRet) {
        *out = nullptr;
        return false;
    }
    *out = reinterpret_cast<cIGZUnknown *>(&gPickedOcc);
    FAddRef(&gPickedOcc, nullptr);
    return true;
}
void __fastcall FSelfClearHL(void *, void *) { gEvents.push_back({92}); }

void __fastcall StandRandomSeed(cRZRandom *self, void *, uint32_t seed)
{
    gEvents.push_back({96, seed});
    self->mIntegerSeed = 0x13579bdfu;
    self->mRealSeed = 0x2468ace0;
}

void __fastcall StandAddNotif(MessageIdSet *self, void *, cIGZMessageTarget2 *, cIGZMessageServer2 *)
{
    for (uint32_t id : *self) {
        gEvents.push_back({51, id});
    }
}

void __fastcall StandRemNotif(MessageIdSet *self, void *, cIGZMessageTarget2 *, cIGZMessageServer2 *)
{
    for (uint32_t id : *self) {
        gEvents.push_back({52, id});
    }
}

cTSString *__fastcall StandTSString(cTSString *self, void *, uint16_t tbl, uint16_t entry, uint32_t grp, uint32_t type)
{
    gEvents.push_back({99, tbl, entry, grp, type});
    new (&self->mString) cRZString(gFakeTooltipText.c_str());
    self->mGroup = grp;
    self->mResourceType = type;
    self->mEntry = entry;
    self->mTable = tbl;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}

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
    gGlobalsVT[11] = reinterpret_cast<void *>(&FGlobTerrain);
    gGlobalsVT[12] = reinterpret_cast<void *>(&FGlobOccMgr);
    gGlobalsVT[16] = reinterpret_cast<void *>(&FGlobCatalog);

    fill(gHoodVT, 64);
    gHoodVT[50] = reinterpret_cast<void *>(&FHoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&FHoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&FHoodHeight);
    gHoodVT[59] = reinterpret_cast<void *>(&FHoodFindLotOverlap);

    fill(gTerrainVT, 48);
    gTerrainVT[11] = reinterpret_cast<void *>(&FTerrainGetInterp);
    gTerrainVT[16] = reinterpret_cast<void *>(&FTerrainGetWater);
    gTerrainVT[38] = reinterpret_cast<void *>(&FTerrainCellUnderWater);
    gTerrainVT[39] = reinterpret_cast<void *>(&FTerrainCellAboveWater);

    fill(gOccMgrVT, 28);
    gOccMgrVT[6] = reinterpret_cast<void *>(&FOccMgrAdd);
    gOccMgrVT[7] = reinterpret_cast<void *>(&FOccMgrRemove);
    gOccMgrVT[9] = reinterpret_cast<void *>(&FOccMgrUpdate);
    gOccMgrVT[10] = reinterpret_cast<void *>(&FOccMgrFindInRect);
    gOccMgrVT[12] = reinterpret_cast<void *>(&FOccMgrCreateFlora);
    gOccMgrVT[18] = reinterpret_cast<void *>(&FOccMgrCreateProp);
    gOccMgrVT[24] = reinterpret_cast<void *>(&FOccMgrLayerMask);

    fill(gCatalogVT, 80);
    gCatalogVT[72] = reinterpret_cast<void *>(&FCatalogFindExtra);

    fill(gWinVT, 64);
    gWinVT[17] = reinterpret_cast<void *>(&FWinSetCursor);
    gWinVT[36] = reinterpret_cast<void *>(&FWinAddTooltip);
    gWinVT[37] = reinterpret_cast<void *>(&FWinRemTooltips);
    gWinVT[46] = reinterpret_cast<void *>(&FWinSetAccel);

    fill(gMsgSrvVT, 12);
    gMsgSrvVT[4] = reinterpret_cast<void *>(&FMsgSrvPost);
    gMsgSrvVT[5] = reinterpret_cast<void *>(&FMsgSrvAddNotif);
    gMsgSrvVT[6] = reinterpret_cast<void *>(&FMsgSrvRemNotif);

    fill(gMsgVT, 40);
    gMsgVT[0] = reinterpret_cast<void *>(&FMsgQI);
    gMsgVT[4] = reinterpret_cast<void *>(&FMsgGetType);
    gMsgVT[9] = reinterpret_cast<void *>(&FMsgGetData1);

    fill(gStateSvcVT, 44);
    gStateSvcVT[40] = reinterpret_cast<void *>(&FStateGetTerrainFx);

    fill(gToolbarVT, 96);
    gToolbarVT[47] = reinterpret_cast<void *>(&FToolbarWin94);

    fill(gUndoMgrVT, 12);
    gUndoMgrVT[3] = reinterpret_cast<void *>(&FUndoMgrCreate);
    gUndoMgrVT[4] = reinterpret_cast<void *>(&FUndoMgrPushAndDo);

    gUndoObj.vt = gUndoObjVT;
    gUndoObj.tag = 11;
    fill(gUndoObjVT, 28);
    gUndoObjVT[4] = reinterpret_cast<void *>(&FUndoObjShutdown);

    fill(gSoundVT, 16);
    gSoundVT[11] = reinterpret_cast<void *>(&FSoundPlay);

    fill(gConfigVT, 84);
    gConfigVT[78] = reinterpret_cast<void *>(&FConfigGetGuid);

    fill(gOccVT, 20);
    gOccVT[0] = reinterpret_cast<void *>(&FOccQI);
    gOccVT[3] = reinterpret_cast<void *>(&FOccGetType);
    gOccVT[4] = reinterpret_cast<void *>(&FOccGetLayer);
    gOccVT[5] = reinterpret_cast<void *>(&FOccSetPos);
    gOccVT[6] = reinterpret_cast<void *>(&FOccGetPos);
    gOccVT[7] = reinterpret_cast<void *>(&FOccGetBounds);
    gOccVT[8] = reinterpret_cast<void *>(&FOccGetTileBounds);
    gOccVT[9] = reinterpret_cast<void *>(&FOccIntersects);
    gOccVT[12] = reinterpret_cast<void *>(&FOccGetCatalog);

    fill(gFloraFaceVT, 12);
    gFloraFaceVT[3] = reinterpret_cast<void *>(&FFloraAsOcc);
    gFloraFaceVT[4] = reinterpret_cast<void *>(&FFloraSetProd);
    gFloraFaceVT[6] = reinterpret_cast<void *>(&FFloraSetRot);
    gFloraFaceVT[7] = reinterpret_cast<void *>(&FFloraGetRot);

    fill(gPropFaceVT, 12);
    gPropFaceVT[3] = reinterpret_cast<void *>(&FPropAsOcc);
    gPropFaceVT[4] = reinterpret_cast<void *>(&FPropSetProd);
    gPropFaceVT[6] = reinterpret_cast<void *>(&FPropSetRot);
    gPropFaceVT[7] = reinterpret_cast<void *>(&FPropGetRot);

    fill(gProdMainVT, 16);
    gProdMainVT[7] = reinterpret_cast<void *>(&FProdGetKind);
    gProdMainVT[9] = reinterpret_cast<void *>(&FProdAllowLot);
    gProdMainVT[10] = reinterpret_cast<void *>(&FProdForceLot);
    gProdMainVT[11] = reinterpret_cast<void *>(&FProdAllowOcc);
    gProdMainVT[12] = reinterpret_cast<void *>(&FProdPlacementType);

    fill(gProdUnkVT, 8);
    gProdUnkVT[1] = reinterpret_cast<void *>(&FProdUnkAddRef);
    gProdUnkVT[2] = reinterpret_cast<void *>(&FProdUnkRelease);
    fill(gProdMatVT, 36);
    fill(gProdIdVT, 8);
}

template <class T> struct ScopedVTPatch {
    void *mSaved[38]{};
    void **mOurVt = nullptr;
    void *mOrigSaved[38]{};
    void **mOrigVt = nullptr;

    ScopedVTPatch(difftest::Context &ctx, uint32_t gameVt, const T &probe)
    {
        std::memcpy(&mOurVt, &probe, sizeof(mOurVt));
        std::memcpy(mSaved, mOurVt, sizeof(mSaved));
        mOrigVt = ctx.image.At<void *>(gameVt);
        std::memcpy(mOrigSaved, mOrigVt, sizeof(mOrigSaved));
    }

    void Patch(size_t slot, void *fn)
    {
        DWORD old = 0;
        VirtualProtect(&mOurVt[slot], sizeof(void *), PAGE_READWRITE, &old);
        mOurVt[slot] = fn;
        VirtualProtect(&mOurVt[slot], sizeof(void *), old, &old);

        VirtualProtect(&mOrigVt[slot], sizeof(void *), PAGE_READWRITE, &old);
        mOrigVt[slot] = fn;
        VirtualProtect(&mOrigVt[slot], sizeof(void *), old, &old);
    }

    ~ScopedVTPatch()
    {
        DWORD old = 0;
        VirtualProtect(mOurVt, sizeof(mSaved), PAGE_READWRITE, &old);
        std::memcpy(mOurVt, mSaved, sizeof(mSaved));
        VirtualProtect(mOurVt, sizeof(mSaved), old, &old);

        VirtualProtect(mOrigVt, sizeof(mOrigSaved), PAGE_READWRITE, &old);
        std::memcpy(mOrigVt, mOrigSaved, sizeof(mOrigSaved));
        VirtualProtect(mOrigVt, sizeof(mOrigSaved), old, &old);
    }
};

struct ScopedEnv {
    difftest::Context &mCtx;
    void *savedGlobals = nullptr;
    void *savedToolbar = nullptr;
    void *savedMsgSrv = nullptr;
    void *savedStateSvc = nullptr;
    void *savedSound = nullptr;
    uint32_t savedErrKey = 0;
    uint32_t savedPlopKey = 0;
    svcfx::AllocatorScope allocScope;
    shape::StandIn tsStringStandIn;
    shape::StandIn randomSeedStandIn;
    shape::StandIn addNotifStandIn;
    shape::StandIn remNotifStandIn;

    explicit ScopedEnv(difftest::Context &ctx, bool soundOn = true)
        : mCtx(ctx),
          tsStringStandIn(0x1d0e90,
                          static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                              &cTSString::Construct),
                          &StandTSString),
          randomSeedStandIn(0x1b8ecb, &cRZRandom::Seed, &StandRandomSeed),
          addNotifStandIn(0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotif),
          remNotifStandIn(0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemNotif)
    {
        InitVTables();
        gEvents.reserve(512);
        gRefEvents.reserve(128);
        gStrEvents.reserve(64);
        savedGlobals = *mCtx.image.At<void *>(0x10cc288);
        savedToolbar = *mCtx.image.At<void *>(0x10cc28c);
        savedMsgSrv = *mCtx.image.At<void *>(0x10f519c);
        savedStateSvc = *mCtx.image.At<void *>(0x10cc458);
        savedSound = *mCtx.image.At<void *>(0x10f51b4);
        savedErrKey = *mCtx.image.At<uint32_t>(0x10de540);
        savedPlopKey = *mCtx.image.At<uint32_t>(0x10de604);

        *mCtx.image.At<void *>(0x10cc288) = &gGlobalsObj;
        *mCtx.image.At<void *>(0x10cc28c) = &gToolbarObj;
        *mCtx.image.At<void *>(0x10f519c) = &gMsgSrvObj;
        *mCtx.image.At<void *>(0x10cc458) = &gStateSvcObj;
        *mCtx.image.At<void *>(0x10f51b4) = soundOn ? &gSoundObj : nullptr;
        *mCtx.image.At<uint32_t>(0x10de540) = 0x11112222u;
        *mCtx.image.At<uint32_t>(0x10de604) = 0x33334444u;
    }

    ~ScopedEnv()
    {
        *mCtx.image.At<void *>(0x10cc288) = savedGlobals;
        *mCtx.image.At<void *>(0x10cc28c) = savedToolbar;
        *mCtx.image.At<void *>(0x10f519c) = savedMsgSrv;
        *mCtx.image.At<void *>(0x10cc458) = savedStateSvc;
        *mCtx.image.At<void *>(0x10f51b4) = savedSound;
        *mCtx.image.At<uint32_t>(0x10de540) = savedErrKey;
        *mCtx.image.At<uint32_t>(0x10de604) = savedPlopKey;
    }
};

struct RawToolBuf {
    alignas(16) uint8_t bytes[sizeof(cTSUserToolPlopNeighborhoodObject)];
    cTSUserToolPlopNeighborhoodObject *Ptr()
    {
        return reinterpret_cast<cTSUserToolPlopNeighborhoodObject *>(bytes);
    }
};

struct RawUndoBuf {
    alignas(16) uint8_t bytes[sizeof(cTSUserToolUndoableNHoodObject)];
    cTSUserToolUndoableNHoodObject *Ptr()
    {
        return reinterpret_cast<cTSUserToolUndoableNHoodObject *>(bytes);
    }
};

// A record's occupant as it is in memory, neither counted nor let go.
void SetOccupant(cTSUserToolUndoableNHoodObject *record, TaggedFake *occupant)
{
    std::memcpy(&record->mChange.mOccupant, &occupant, sizeof(occupant));
}

struct FakeResult {
    bool retBool = false;
    uint32_t retU32 = 0;
    std::vector<Ev> events;
    std::vector<Ev> refEvents;
    std::vector<std::string> strEvents;
    int32_t allocBlocks = 0;
    std::vector<cTSNHoodPlacementError> errors;
};

void CheckEvents(difftest::Context &ctx, const char *label, const FakeResult &o, const FakeResult &n)
{
    Check(ctx, o.events == n.events, (std::string(label) + ": events").c_str());
    for (size_t i = 0; o.events != n.events && i < (std::max)(o.events.size(), n.events.size()); ++i) {
        const Ev none{};
        const Ev &a = i < o.events.size() ? o.events[i] : none, &b = i < n.events.size() ? n.events[i] : none;
        if (a == b) continue;
        ctx.Fail("%s: event %zu: %x %x %x %x %x %x %x, ours %x %x %x %x %x %x %x", label, i, a[0], a[1], a[2], a[3], a[4],
                 a[5], a[6], b[0], b[1], b[2], b[3], b[4], b[5], b[6]);
        break;
    }
    Check(ctx, o.refEvents == n.refEvents, (std::string(label) + ": refEvents").c_str());
    Check(ctx, o.strEvents == n.strEvents, (std::string(label) + ": strEvents").c_str());
}

void FillBaseTool(RawToolBuf &buf, uint8_t seed)
{
    std::memset(buf.bytes, seed, sizeof(buf.bytes));
    auto *const t = buf.Ptr();
    t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
    t->mRefCount = 1;
    t->mShowCursor = true;
    t->mInitialized = false;
    t->mDeleteMode = false;
    t->mWorldWidth = 1280.0f;
    t->mWorldHeight = 1280.0f;
    t->mRotation = 0.0f;
    t->mHoodWidth = 128;
    t->mHoodHeight = 128;
    t->mPlacing = false;
    t->mRotating = false;
    t->mMovingExisting = false;
    t->mSavedPos[0] = 1.0f;
    t->mSavedPos[1] = 2.0f;
    t->mSavedPos[2] = 3.0f;
    t->mSavedRotation = 90.0f;
    t->mCursorWorldPos[0] = 0.0f;
    t->mCursorWorldPos[1] = 0.0f;
    t->mRotateAnchorPos[0] = 0.0f;
    t->mRotateAnchorPos[1] = 0.0f;
    t->mPlopNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
    t->mPlopTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
    t->mOccupantManager = reinterpret_cast<cITSNHoodOccupantManager *>(&gOccMgrObj);
    std::memset(&t->mProduct, 0, sizeof(t->mProduct));
    t->mOccupant = nullptr;
    t->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&gUndoMgrObj);
    t->mPendingUndo = nullptr;
    t->mLotDragStarted = true;
    t->mLotToolDisabled = false;
    t->mSelectionHighlightHandle = 0;
    t->mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
    t->mSGNHoodTerrain = nullptr;
    t->mTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
}

void CheckToolFields(difftest::Context &ctx, const char *label, const cTSUserToolPlopNeighborhoodObject *o,
                     const cTSUserToolPlopNeighborhoodObject *n)
{
    Check(ctx, o->mInitialized == n->mInitialized, (std::string(label) + ": mInitialized").c_str());
    Check(ctx, o->mDeleteMode == n->mDeleteMode, (std::string(label) + ": mDeleteMode").c_str());
    Check(ctx, Bits(o->mWorldWidth) == Bits(n->mWorldWidth), (std::string(label) + ": mWorldWidth").c_str());
    Check(ctx, Bits(o->mWorldHeight) == Bits(n->mWorldHeight), (std::string(label) + ": mWorldHeight").c_str());
    Check(ctx, Bits(o->mRotation) == Bits(n->mRotation), (std::string(label) + ": mRotation").c_str());
    Check(ctx, o->mHoodWidth == n->mHoodWidth, (std::string(label) + ": mHoodWidth").c_str());
    Check(ctx, o->mHoodHeight == n->mHoodHeight, (std::string(label) + ": mHoodHeight").c_str());
    Check(ctx, o->mPlacing == n->mPlacing, (std::string(label) + ": mPlacing").c_str());
    Check(ctx, o->mRotating == n->mRotating, (std::string(label) + ": mRotating").c_str());
    Check(ctx, o->mMovingExisting == n->mMovingExisting, (std::string(label) + ": mMovingExisting").c_str());
    Check(ctx, std::memcmp(o->mSavedPos, n->mSavedPos, sizeof(o->mSavedPos)) == 0,
          (std::string(label) + ": mSavedPos").c_str());
    Check(ctx, Bits(o->mSavedRotation) == Bits(n->mSavedRotation), (std::string(label) + ": mSavedRotation").c_str());
    Check(ctx, std::memcmp(o->mCursorWorldPos, n->mCursorWorldPos, sizeof(o->mCursorWorldPos)) == 0,
          (std::string(label) + ": mCursorWorldPos").c_str());
    Check(ctx, std::memcmp(o->mRotateAnchorPos, n->mRotateAnchorPos, sizeof(o->mRotateAnchorPos)) == 0,
          (std::string(label) + ": mRotateAnchorPos").c_str());
    Check(ctx, o->mPlopNeighborhood == n->mPlopNeighborhood, (std::string(label) + ": mPlopNeighborhood").c_str());
    Check(ctx, o->mPlopTerrain == n->mPlopTerrain, (std::string(label) + ": mPlopTerrain").c_str());
    Check(ctx, o->mOccupantManager == n->mOccupantManager, (std::string(label) + ": mOccupantManager").c_str());
    Check(ctx, o->mProduct.Get() == n->mProduct.Get(), (std::string(label) + ": mProduct").c_str());
    Check(ctx, o->mOccupant == n->mOccupant, (std::string(label) + ": mOccupant").c_str());
    Check(ctx, o->mUndoManager == n->mUndoManager, (std::string(label) + ": mUndoManager").c_str());
    Check(ctx, (o->mPendingUndo != nullptr) == (n->mPendingUndo != nullptr),
          (std::string(label) + ": mPendingUndo").c_str());
    Check(ctx, o->mLotDragStarted == n->mLotDragStarted, (std::string(label) + ": mLotDragStarted").c_str());
    Check(ctx, o->mLotToolDisabled == n->mLotToolDisabled, (std::string(label) + ": mLotToolDisabled").c_str());
}

void InitToolWithFakeProduct(cTSUserToolPlopNeighborhoodObject *t, void *product)
{
    std::memcpy(&t->mProduct, &product, sizeof(product));
}

void FreeToolSets(difftest::Context &ctx, cTSUserToolPlopNeighborhoodObject *t, bool isOrig)
{
    if (isOrig) {
        using DtorFn = void(__thiscall *)(void *);
        ctx.Original<DtorFn>(0x1c0366)(&t->mMessageIds);
        ctx.Original<DtorFn>(0x1c0366)(&t->mLotHighlights);
    } else {
        t->mMessageIds.clear();
        t->mLotHighlights.clear();
    }
}

void InitToolSets(difftest::Context &ctx, cTSUserToolPlopNeighborhoodObject *t, bool isOrig)
{
    if (isOrig) {
        using CtorFn = void *(__thiscall *)(void *);
        ctx.Original<CtorFn>(0x1c02fb)(&t->mMessageIds);
        ctx.Original<CtorFn>(0x1c02fb)(&t->mLotHighlights);
    } else {
        new (&t->mMessageIds) MessageIdSet();
        new (&t->mLotHighlights) std::map<int32_t, uint32_t>();
    }
}

void RunCtorCase(difftest::Context &ctx, cTSUserToolPlopNeighborhoodObject *t, bool isOrig, bool useCreate,
                 bool callDelDtor, uint32_t delFlags, FakeResult &out)
{
    ResetFakeState();
    AllocationCounter alloc;
    if (useCreate) {
        cTSUserToolPlopNeighborhoodObject *obj =
            isOrig ? ctx.Original<cTSUserToolPlopNeighborhoodObject *(__cdecl *)()>(0x6b1a95)()
                   : cTSUserToolPlopNeighborhoodObject::Create();
        out.retU32 = (obj != nullptr) ? 1u : 0u;
        out.events.push_back({100, static_cast<uint32_t>(obj->mInitialized), static_cast<uint32_t>(obj->mDeleteMode),
                              Bits(obj->mRotation), static_cast<uint32_t>(obj->mRotating),
                              static_cast<uint32_t>(obj->mMovingExisting), obj->mRandom.mIntegerSeed,
                              static_cast<uint32_t>(obj->mMessageIds.size())});
        out.events.push_back({101, *obj->mMessageIds.begin(), obj->mPlopNeighborhood ? 1u : 0u,
                              obj->mPlopTerrain ? 1u : 0u, obj->mOccupantManager ? 1u : 0u,
                              obj->mProduct.Get() ? 1u : 0u, obj->mOccupant ? 1u : 0u,
                              obj->mUndoManager ? 1u : 0u});
        if (isOrig) {
            ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6b19ee)(obj, 1u);
        } else {
            cTSUserToolPlopNeighborhoodObjectAdapters::DeletingDestructor(obj, nullptr, 1u);
        }
    } else {
        if (isOrig) {
            ctx.Original<void *(__thiscall *)(void *)>(0x6b1887)(t);
        } else {
            new (t) cTSUserToolPlopNeighborhoodObject();
        }
        out.events.push_back({100, static_cast<uint32_t>(t->mInitialized), static_cast<uint32_t>(t->mDeleteMode),
                              Bits(t->mRotation), static_cast<uint32_t>(t->mRotating),
                              static_cast<uint32_t>(t->mMovingExisting), t->mRandom.mIntegerSeed,
                              static_cast<uint32_t>(t->mMessageIds.size())});
        out.events.push_back({101, *t->mMessageIds.begin(), t->mPendingUndo ? 1u : 0u});
        if (callDelDtor) {
            if (isOrig) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6b19ee)(t, delFlags);
            } else {
                cTSUserToolPlopNeighborhoodObjectAdapters::DeletingDestructor(t, nullptr, delFlags);
            }
        } else {
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *)>(0x6b1920)(t);
            } else {
                t->cTSUserToolPlopNeighborhoodObject::~cTSUserToolPlopNeighborhoodObject();
            }
        }
    }
    out.events.insert(out.events.end(), gEvents.begin(), gEvents.end());
    out.refEvents = gRefEvents;
    out.strEvents = gStrEvents;
    out.allocBlocks = alloc.Blocks();
}

} // namespace

// ---- Tests ------------------------------------------------------------------------------------------------------

DIFF_TEST(PlopNHoodObj_CtorDtorAndFactory, 0x6b1887)
{
    ScopedEnv env(ctx);
    // 4-way factory Create + deleting dtor(1)
    {
        FakeResult o, n;
        RunCtorCase(ctx, nullptr, true, true, true, 1, o);
        RunCtorCase(ctx, nullptr, false, true, true, 1, n);
        CheckEvents(ctx, "factory", o, n);
        Check(ctx, o.allocBlocks == n.allocBlocks, "factory allocBlocks");
    }
    // Placement ctor + non-deleting dtor
    {
        RawToolBuf ob, nb;
        std::memset(ob.bytes, 0xa5, sizeof(ob.bytes));
        std::memset(nb.bytes, 0xa5, sizeof(nb.bytes));
        FakeResult o, n;
        RunCtorCase(ctx, ob.Ptr(), true, false, false, 0, o);
        RunCtorCase(ctx, nb.Ptr(), false, false, false, 0, n);
        CheckEvents(ctx, "placement_dtor", o, n);
        Check(ctx, o.allocBlocks == n.allocBlocks, "placement_dtor allocBlocks");
        Check(ctx, ob.Ptr()->mPlacing == nb.Ptr()->mPlacing, "mPlacing untouched by ctor");
    }
    // Placement ctor + deleting dtor(0)
    {
        RawToolBuf ob, nb;
        std::memset(ob.bytes, 0x5a, sizeof(ob.bytes));
        std::memset(nb.bytes, 0x5a, sizeof(nb.bytes));
        FakeResult o, n;
        RunCtorCase(ctx, ob.Ptr(), true, false, true, 0, o);
        RunCtorCase(ctx, nb.Ptr(), false, false, true, 0, n);
        CheckEvents(ctx, "del_dtor_0", o, n);
    }
    // Dtor release order with all counted pointers populated & mInitialized=true/false
    const cTSUserToolPlopNeighborhoodObject dtorProbe;
    ScopedVTPatch<cTSUserToolPlopNeighborhoodObject> dtorVtPatch(ctx, cTSUserToolPlopNeighborhoodObject::kVTable,
                                                                 dtorProbe);
    for (int initFlag = 0; initFlag <= 1; ++initFlag) {
        ctx.Mark(initFlag ? "dtor_init_true" : "dtor_init_false");
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0x00);
            auto *const t = b.Ptr();
            void *vt = isOrig ? static_cast<void *>(dtorVtPatch.mOrigVt) : static_cast<void *>(dtorVtPatch.mOurVt);
            std::memcpy(t, &vt, sizeof(vt));
            InitToolSets(ctx, t, isOrig);
            t->mMessageIds.insert(0xdfu);
            t->mInitialized = (initFlag != 0);
            t->mPlacing = true;
            t->mMovingExisting = false;
            t->mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
            t->mPendingUndo = reinterpret_cast<cITSUserToolUndoable *>(&gUndoObj);
            t->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&gUndoMgrObj);
            t->mOccupantManager = reinterpret_cast<cITSNHoodOccupantManager *>(&gOccMgrObj);
            t->mPlopTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
            t->mPlopNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            InitToolWithFakeProduct(t, &gProdA);
            t->mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            t->mTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *)>(0x6b1920)(t);
            } else {
                t->cTSUserToolPlopNeighborhoodObject::~cTSUserToolPlopNeighborhoodObject();
            }
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, initFlag ? "dtor_init_true" : "dtor_init_false", o, n);
    }
}

DIFF_TEST(PlopNHoodObj_DoMessageSlot11Slot15, 0x6b1a10)
{
    ScopedEnv env(ctx);
    // Slot 15
    ctx.Mark("slot15");
    {
        RawToolBuf ob, nb;
        const uint32_t o = ctx.Original<uint32_t(__thiscall *)(void *)>(0x6b1aca)(ob.Ptr());
        const uint32_t n = nb.Ptr()->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot15();
        Check(ctx, o == n && n == 0x8c6582d2u, "slot 15 kClassId");
    }
    // Slot 11
    ctx.Mark("slot11");
    for (uint32_t mode : {0u, 1u, 2u, 3u, 0x10001u, 0x20002u, 0xffff0000u}) {
        for (int initial = 0; initial <= 1; ++initial) {
            RawToolBuf ob, nb;
            FillBaseTool(ob, 0);
            FillBaseTool(nb, 0);
            ob.Ptr()->mDeleteMode = (initial != 0);
            nb.Ptr()->mDeleteMode = (initial != 0);
            ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x6b2b78)(ob.Ptr(), mode);
            nb.Ptr()->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot11(mode);
            Check(ctx, ob.Ptr()->mDeleteMode == nb.Ptr()->mDeleteMode, "slot 11 mDeleteMode");
        }
    }
    // DoMessage (slot 3)
    ctx.Mark("DoMessage_setup");
    const cTSUserToolPlopNeighborhoodObject probe;
    ScopedVTPatch<cTSUserToolPlopNeighborhoodObject> vtPatch(ctx, cTSUserToolPlopNeighborhoodObject::kVTable, probe);
    vtPatch.Patch(34, reinterpret_cast<void *>(&FSelfClearHL));
    const struct {
        bool nullMsg;
        bool qiOk;
        uint32_t msgType;
        uint32_t data1;
    } cases[] = {
        {true, true, 0xdfu, 0u},
        {false, false, 0xdfu, 0u},
        {false, true, 0xdeu, 0u},
        {false, true, 0xdfu, 0u},
        {false, true, 0xdfu, 1u},
        {false, true, 0xdfu, 2u},
        {false, true, 0xdfu, 0xffffffffu},
    };
    for (const auto &c : cases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            void *vt = isOrig ? static_cast<void *>(vtPatch.mOrigVt) : static_cast<void *>(vtPatch.mOurVt);
            std::memcpy(b.Ptr(), &vt, sizeof(vt));
            gMsgQiStdOk = c.qiOk;
            gMsgTypeIn = c.msgType;
            gMsgData1In = c.data1;
            void *arg = c.nullMsg ? nullptr : &gMsgIn;
            r.retBool = isOrig ? ctx.Original<bool(__thiscall *)(void *, void *)>(0x6b1a10)(b.Ptr(), arg)
                               : b.Ptr()->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot3(
                                     reinterpret_cast<uint32_t>(arg));
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, o.retBool == n.retBool, "DoMessage ret");
        CheckEvents(ctx, "DoMessage", o, n);
        CheckToolFields(ctx, "DoMessage", ob.Ptr(), nb.Ptr());
    }
}

DIFF_TEST(PlopNHoodObj_InitAndShutdown, 0x6b1ad0)
{
    ScopedEnv env(ctx);
    const struct {
        bool hasCfg;
        ProductFake *prod;
        uint32_t kind;
        uint32_t w;
        uint32_t h;
    } initCases[] = {
        {false, nullptr, 0, 128, 128},
        {true, nullptr, 0, 64, 96},
        {true, &gProdA, 0, 256, 128},
        {true, &gProdB, 2, 0, 32},
    };
    for (const auto &c : initCases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mPlopNeighborhood = nullptr;
            b.Ptr()->mPlopTerrain = nullptr;
            b.Ptr()->mOccupantManager = nullptr;
            b.Ptr()->mUndoManager = nullptr;
            b.Ptr()->mNeighborhood = nullptr;
            b.Ptr()->mTerrain = nullptr;
            b.Ptr()->mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
            b.Ptr()->mCursorWorldPos[0] = 7.0f;
            b.Ptr()->mCursorWorldPos[1] = 8.0f;
            b.Ptr()->mPlacing = true;
            b.Ptr()->mRotating = true;
            InitToolSets(ctx, b.Ptr(), isOrig);
            b.Ptr()->mMessageIds.insert(0xdfu);
            gHoodWidth = c.w;
            gHoodHeight = c.h;
            gFindExtraReturn = c.prod;
            gProdKind = c.kind;
            const uint32_t a1 = c.hasCfg ? reinterpret_cast<uint32_t>(&gConfigObj) : 0u;
            r.retBool = isOrig ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6b1ad0)(b.Ptr(), a1)
                               : b.Ptr()->cTSUserToolPlopNeighborhoodObject::Init(a1);
            r.events = gEvents;
            r.refEvents = gRefEvents;
            FreeToolSets(ctx, b.Ptr(), isOrig);
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, o.retBool == n.retBool, "Init ret");
        CheckEvents(ctx, "Init", o, n);
        CheckToolFields(ctx, "Init", ob.Ptr(), nb.Ptr());
    }
    const struct {
        bool init;
        bool moving;
        bool placing;
        bool hasOcc;
        bool hasPending;
    } shutCases[] = {
        {false, true, true, true, true},
        {true, true, true, true, true},
        {true, false, false, true, false},
        {true, false, true, true, false},
        {true, false, true, false, true},
    };
    for (const auto &c : shutCases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            InitToolSets(ctx, b.Ptr(), isOrig);
            b.Ptr()->mMessageIds.insert(0xdfu);
            b.Ptr()->mInitialized = c.init;
            b.Ptr()->mMovingExisting = c.moving;
            b.Ptr()->mPlacing = c.placing;
            b.Ptr()->mOccupant = c.hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            b.Ptr()->mPendingUndo = c.hasPending ? reinterpret_cast<cITSUserToolUndoable *>(&gUndoObj) : nullptr;
            if (c.hasPending) {
                std::memset(gUndoObjStorage, 0, sizeof(gUndoObjStorage));
                gUndoObj.vt = gUndoObjVT;
                gUndoObj.tag = 11;
            }
            r.retBool = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6b2ad1)(b.Ptr())
                               : b.Ptr()->cTSUserToolPlopNeighborhoodObject::Shutdown();
            r.events = gEvents;
            r.refEvents = gRefEvents;
            FreeToolSets(ctx, b.Ptr(), isOrig);
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, o.retBool == n.retBool, "Shutdown ret");
        CheckEvents(ctx, "Shutdown", o, n);
        CheckToolFields(ctx, "Shutdown", ob.Ptr(), nb.Ptr());
    }
}

DIFF_TEST(PlopNHoodObj_Slot10AndSlot17, 0x6b1f9a)
{
    ScopedEnv env(ctx);
    const struct {
        uint32_t a2;
        bool nullMsg;
        uint32_t msgType;
        int32_t dir;
        bool hasOcc;
        bool placing;
        bool moving;
        float startRot;
    } s10Cases[] = {
        {1u, false, 0x8ca297e2u, 0, true, true, false, 0.0f},
        {0u, true, 0u, 0, true, true, false, 0.0f},
        {0u, false, 0xdeadbeefu, 0, true, true, false, 0.0f},
        {0u, false, 0x8ca297e2u, 0, true, true, false, 0.0f},
        {0u, false, 0x8ca297e2u, 0, true, true, true, 0.0f},
        {0u, false, 0xacb3a629u, 1, false, true, false, 0.0f},
        {0u, false, 0xacb3a629u, 1, true, false, false, 0.0f},
        {0u, false, 0xacb3a629u, 1, true, true, false, 355.0f},
        {0u, false, 0xacb3a629u, 1, true, true, false, 350.0f},
        {0u, false, 0xacb3a629u, 0, true, true, false, 5.0f},
        {0u, false, 0xacb3a629u, -3, true, true, false, 10.0f},
        {0u, false, 0xecb3fb43u, 0, true, false, false, 0.0f},
        {0u, false, 0xecb3fb43u, 0, true, true, false, 0.0f},
        {0u, false, 0xecb3fb43u, 0, true, true, true, 0.0f},
    };
    for (const auto &c : s10Cases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mOccupant = c.hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            b.Ptr()->mPlacing = c.placing;
            b.Ptr()->mMovingExisting = c.moving;
            b.Ptr()->mRotation = c.startRot;
            gMsgTypeIn = c.msgType;
            gMsgData1In = static_cast<uint32_t>(c.dir);
            const uint32_t a1 = c.nullMsg ? 0u : reinterpret_cast<uint32_t>(&gMsgStd);
            r.retU32 = isOrig
                           ? ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x6b1f9a)(b.Ptr(), a1,
                                                                                                        c.a2)
                           : b.Ptr()->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot10(a1, c.a2);
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, static_cast<uint8_t>(o.retU32) == static_cast<uint8_t>(n.retU32), "slot10 ret");
        CheckEvents(ctx, "slot10", o, n);
        CheckToolFields(ctx, "slot10", ob.Ptr(), nb.Ptr());
    }
    const cTSUserToolPlopNeighborhoodObject probe;
    ScopedVTPatch<cTSUserToolPlopNeighborhoodObject> vtPatch(ctx, cTSUserToolPlopNeighborhoodObject::kVTable, probe);
    vtPatch.Patch(25, reinterpret_cast<void *>(&FSelfPickOcc));
    vtPatch.Patch(28, reinterpret_cast<void *>(&FSelfPickGround));
    const struct {
        bool pickOk;
        uint32_t ev;
    } s17Cases[] = {
        {false, 3u},
        {true, 3u},
        {true, 4u},
        {true, 5u},
        {true, 2u},
        {true, 6u},
    };
    for (const auto &c : s17Cases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        const int32_t pos[2] = {120, 240};
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            void *vt = isOrig ? static_cast<void *>(vtPatch.mOrigVt) : static_cast<void *>(vtPatch.mOurVt);
            std::memcpy(b.Ptr(), &vt, sizeof(vt));
            gSelfPickGroundRet = c.pickOk;
            gSelfPickGroundXY[0] = 100.0f;
            gSelfPickGroundXY[1] = 200.0f;
            r.retU32 = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(
                                    0x6b2145)(b.Ptr(), 0u, c.ev, pos)
                              : b.Ptr()->OnMouseEventInternal(0u, c.ev, pos);
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, static_cast<uint8_t>(o.retU32) == static_cast<uint8_t>(n.retU32), "slot17 ret");
        CheckEvents(ctx, "slot17", o, n);
        CheckToolFields(ctx, "slot17", ob.Ptr(), nb.Ptr());
    }
}

DIFF_TEST(PlopNHoodObj_CreatePreviewAndSelectProduct, 0x6b1c05)
{
    ScopedEnv env(ctx);
    for (ProductFake *p : {static_cast<ProductFake *>(nullptr), &gProdA}) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            InitToolWithFakeProduct(b.Ptr(), &gProdB);
            gFindExtraReturn = p;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x6b27f9)(b.Ptr(), 0xaabbccddu);
            } else {
                b.Ptr()->SelectProduct(0xaabbccddu);
            }
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "SelectProduct", o, n);
        CheckToolFields(ctx, "SelectProduct", ob.Ptr(), nb.Ptr());
    }
    const struct {
        ProductFake *prod;
        uint32_t kind;
        bool preOcc;
    } prevCases[] = {
        {nullptr, 0, true},
        {&gProdA, 0, false},
        {&gProdA, 1, false},
        {&gProdA, 2, false},
        {&gProdA, 3, false},
        {&gProdA, 4, false},
        {&gProdA, 5, false},
        {&gProdA, 5, true},
    };
    for (const auto &c : prevCases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            InitToolWithFakeProduct(b.Ptr(), c.prod);
            b.Ptr()->mOccupant = c.preOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            gProdKind = c.kind;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *)>(0x6b1c05)(b.Ptr());
            } else {
                b.Ptr()->CreatePreviewFromProduct();
            }
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "CreatePreviewFromProduct", o, n);
        CheckToolFields(ctx, "CreatePreviewFromProduct", ob.Ptr(), nb.Ptr());
    }
}

DIFF_TEST(PlopNHoodObj_CanPlaceOccupant, 0x6b1d5f)
{
    ScopedEnv env(ctx);
    const struct {
        bool hasOcc;
        ProductFake *prod;
        bool allowLot;
        bool forceLot;
        bool lotOverlap;
        uint32_t placementType;
        uint32_t waterMask;
        bool allowOcc;
        bool findOccRet;
        int32_t findOccCount;
        bool hit1;
        bool hit2;
        bool withErrors;
    } cases[] = {
        {false, &gProdA, true, false, false, 0, 0xffff, false, false, 0, false, false, true},
        {true, nullptr, true, false, false, 0, 0xffff, false, false, 0, false, false, true},
        {true, &gProdA, false, false, true, 0, 0xffff, false, false, 0, false, false, true},
        {true, &gProdA, false, false, true, 0, 0xffff, false, false, 0, false, false, false},
        {true, &gProdA, true, true, true, 0, 0xffff, false, false, 0, false, false, true},
        {true, &gProdA, true, false, true, 0, 0xffff, true, false, 0, false, false, true},
        {true, &gProdA, true, false, false, 0, 0b1011, true, false, 0, false, false, true},
        {true, &gProdA, true, false, false, 0, 0b1111, true, false, 0, false, false, false},
        {true, &gProdA, true, false, false, 1, 0b1101, true, false, 0, false, false, true},
        {true, &gProdA, true, false, false, 1, 0b1111, true, false, 0, false, false, true},
        {true, &gProdA, true, false, false, 2, 0x0000, true, false, 0, false, false, true},
        {true, &gProdA, true, false, false, 2, 0xffff, false, false, 0, false, false, true},
        {true, &gProdA, true, false, false, 2, 0xffff, false, true, 0, false, false, true},
        {true, &gProdA, true, false, false, 2, 0xffff, false, true, 2, false, false, true},
        {true, &gProdA, true, false, false, 2, 0xffff, false, true, 2, true, false, true},
        {true, &gProdA, true, false, false, 2, 0xffff, false, true, 2, false, true, true},
        {true, &gProdA, true, false, false, 2, 0xffff, false, true, 2, true, false, false},
    };
    for (const auto &c : cases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mOccupant = c.hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            gOccCatalogReturn = c.prod;
            gProdAllowLot = c.allowLot;
            gProdForceLot = c.forceLot;
            gLotOverlapFound = c.lotOverlap;
            gProdPlacementType = c.placementType;
            gCellWaterMask = c.waterMask;
            gProdAllowOcc = c.allowOcc;
            gFindOccRet = c.findOccRet;
            gFindOccCount = c.findOccCount;
            gIntersects1 = c.hit1;
            gIntersects2 = c.hit2;
            AllocationCounter alloc;
            std::vector<cTSNHoodPlacementError> errs;
            auto *const outPtr = c.withErrors ? &errs : nullptr;
            r.retBool = isOrig
                            ? ctx.Original<bool(__thiscall *)(void *, std::vector<cTSNHoodPlacementError> *)>(0x6b1d5f)(
                                  b.Ptr(), outPtr)
                            : b.Ptr()->CanPlaceOccupant(outPtr);
            r.errors = errs;
            r.events = gEvents;
            r.refEvents = gRefEvents;
            r.allocBlocks = alloc.Blocks();
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, o.retBool == n.retBool, "CanPlaceOccupant ret");
        Check(ctx, o.errors.size() == n.errors.size(), "CanPlaceOccupant errors size");
        if (o.errors.size() == n.errors.size() && !o.errors.empty()) {
            Check(ctx, std::memcmp(o.errors.data(), n.errors.data(),
                                   o.errors.size() * sizeof(cTSNHoodPlacementError)) == 0,
                  "CanPlaceOccupant errors bytes");
        }
        CheckEvents(ctx, "CanPlaceOccupant", o, n);
        Check(ctx, o.allocBlocks == n.allocBlocks, "CanPlaceOccupant allocBlocks");
    }
}

DIFF_TEST(PlopNHoodObj_UndoAndLifecycleHelpers, 0x6b20ae)
{
    ScopedEnv env(ctx);
    for (uint32_t kind : {0u, 1u, 2u, 3u, 4u, 5u}) {
        for (int prePending = 0; prePending <= 1; ++prePending) {
            RawToolBuf ob, nb;
            FakeResult o, n;
            auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                FillBaseTool(b, 0);
                std::memset(gUndoObjStorage, 0, sizeof(gUndoObjStorage));
                gUndoObj.vt = gUndoObjVT;
                gUndoObj.tag = 11;
                auto *const u = reinterpret_cast<cTSUserToolUndoableNHoodObject *>(&gUndoObj);
                u->mChange.mActionKind = 3u;
                SetOccupant(u, &gOccMain);
                if (prePending) {
                    b.Ptr()->mPendingUndo = reinterpret_cast<cITSUserToolUndoable *>(&gUndoObj);
                }
                auto *const occ = (kind == 5u && prePending == 0)
                                      ? nullptr
                                      : reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *, void *, uint32_t)>(0x6b20ae)(b.Ptr(), occ, kind);
                } else {
                    b.Ptr()->RecordUndoAction(occ, kind);
                }
                r.events = gEvents;
                r.refEvents = gRefEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            char label[64];
            std::snprintf(label, sizeof(label), "RecordUndoAction(k=%u,p=%d)", kind, prePending);
            CheckEvents(ctx, label, o, n);
            CheckToolFields(ctx, label, ob.Ptr(), nb.Ptr());
        }
    }
    for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *)>(0x6b21a9)(b.Ptr());
            } else {
                b.Ptr()->NotifyOccupantChanged();
            }
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "NotifyOccupantChanged", o, n);
    }
    for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
        for (int moving = 0; moving <= 1; ++moving) {
            RawToolBuf ob, nb;
            FakeResult o, n;
            auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                FillBaseTool(b, 0);
                b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                b.Ptr()->mMovingExisting = (moving != 0);
                b.Ptr()->mPlacing = true;
                b.Ptr()->mRotating = true;
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *)>(0x6b2256)(b.Ptr());
                } else {
                    b.Ptr()->CommitPlacement();
                }
                r.events = gEvents;
                r.refEvents = gRefEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            CheckEvents(ctx, "CommitPlacement", o, n);
            CheckToolFields(ctx, "CommitPlacement", ob.Ptr(), nb.Ptr());
        }
    }
    for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
        for (int hasMgr = 0; hasMgr <= 1; ++hasMgr) {
            for (int hasWin = 0; hasWin <= 1; ++hasWin) {
                RawToolBuf ob, nb;
                FakeResult o, n;
                auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                    ResetFakeState();
                    FillBaseTool(b, 0);
                    b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                    b.Ptr()->mOccupantManager =
                        hasMgr ? reinterpret_cast<cITSNHoodOccupantManager *>(&gOccMgrObj) : nullptr;
                    b.Ptr()->mSceneGraphWin = hasWin ? reinterpret_cast<cITSWinSceneGraph *>(&gWinObj) : nullptr;
                    InitToolWithFakeProduct(b.Ptr(), &gProdA);
                    b.Ptr()->mPlacing = true;
                    b.Ptr()->mMovingExisting = true;
                    b.Ptr()->mRotating = true;
                    if (isOrig) {
                        ctx.Original<void(__thiscall *)(void *)>(0x6b25da)(b.Ptr());
                    } else {
                        b.Ptr()->CancelPlacement();
                    }
                    r.events = gEvents;
                    r.refEvents = gRefEvents;
                };
                run(ob, true, o);
                run(nb, false, n);
                CheckEvents(ctx, "CancelPlacement", o, n);
                CheckToolFields(ctx, "CancelPlacement", ob.Ptr(), nb.Ptr());
            }
        }
    }
}

DIFF_TEST(PlopNHoodObj_MouseAndHighlightHelpers, 0x6b22fd)
{
    ScopedEnv env(ctx);
    for (int placing = 0; placing <= 1; ++placing) {
        for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
            RawToolBuf ob, nb;
            FakeResult o, n;
            const float wp[2] = {33.5f, 44.5f};
            auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                FillBaseTool(b, 0);
                b.Ptr()->mPlacing = (placing != 0);
                b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *, const float *)>(0x6b22ab)(b.Ptr(), wp);
                } else {
                    b.Ptr()->OnMouseDown(wp);
                }
                r.events = gEvents;
                r.refEvents = gRefEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            CheckEvents(ctx, "OnMouseDown", o, n);
            CheckToolFields(ctx, "OnMouseDown", ob.Ptr(), nb.Ptr());
        }
    }
    const cTSUserToolPlopNeighborhoodObject probe;
    ScopedVTPatch<cTSUserToolPlopNeighborhoodObject> vtPatch(ctx, cTSUserToolPlopNeighborhoodObject::kVTable, probe);
    vtPatch.Patch(25, reinterpret_cast<void *>(&FSelfPickOcc));
    const struct {
        bool hasWin;
        bool placing;
        bool rotating;
        bool pickOk;
        uint8_t pickType;
        float wx;
        float wy;
    } moveCases[] = {
        {false, false, false, false, 8, 10.0f, 10.0f},
        {true, false, false, false, 8, 10.0f, 10.0f},
        {true, false, false, true, 2, 10.0f, 10.0f},
        {true, false, false, true, 4, 10.0f, 10.0f},
        {true, false, false, true, 1, 10.0f, 10.0f},
        {true, false, false, true, 8, 10.0f, 10.0f},
        {true, true, false, false, 8, 55.0f, 65.0f},
        {true, true, true, false, 8, 105.0f, 105.0f},
        {true, true, true, false, 8, 115.9f, 100.0f},
        {true, true, true, false, 8, 116.0f, 100.0f},
        {true, true, true, false, 8, 108.5f, 108.0f},
        {true, true, true, false, 8, 120.0f, 110.0f},
        {true, true, true, false, 8, 80.0f, 130.0f},
        {true, true, true, false, 8, 70.0f, 70.0f},
        {true, true, true, false, 8, 130.0f, 80.0f},
    };
    for (const auto &c : moveCases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        const int32_t sp[2] = {10, 20};
        const float wp[2] = {c.wx, c.wy};
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            void *vt = isOrig ? static_cast<void *>(vtPatch.mOrigVt) : static_cast<void *>(vtPatch.mOurVt);
            std::memcpy(b.Ptr(), &vt, sizeof(vt));
            b.Ptr()->mSceneGraphWin = c.hasWin ? reinterpret_cast<cITSWinSceneGraph *>(&gWinObj) : nullptr;
            b.Ptr()->mPlacing = c.placing;
            b.Ptr()->mRotating = c.rotating;
            b.Ptr()->mRotateAnchorPos[0] = 100.0f;
            b.Ptr()->mRotateAnchorPos[1] = 100.0f;
            b.Ptr()->mRotation = 42.0f;
            b.Ptr()->mOccupant = c.placing ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            gSelfPickOccRet = c.pickOk;
            gSelfPickOccType = c.pickType;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *, const int32_t *, const float *)>(0x6b22fd)(b.Ptr(), sp, wp);
            } else {
                b.Ptr()->OnMouseMove(sp, wp);
            }
            r.events = gEvents;
            r.refEvents = gRefEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "OnMouseMove", o, n);
        CheckToolFields(ctx, "OnMouseMove", ob.Ptr(), nb.Ptr());
    }
    const struct {
        bool hasOcc;
        float wx;
        float wy;
        bool placing;
        ProductFake *prod;
        bool lotOverlap;
        bool deleteMode;
        bool moving;
        bool soundOn;
    } upCases[] = {
        {false, 100.0f, 100.0f, true, &gProdA, false, false, false, true},
        {true, 0.0f, 100.0f, true, &gProdA, false, false, false, true},
        {true, 100.0f, 0.0f, true, &gProdA, false, false, false, true},
        {true, 1280.0f, 100.0f, true, &gProdA, false, false, false, true},
        {true, 100.0f, 1280.0f, true, &gProdA, false, false, false, true},
        {true, std::numeric_limits<float>::quiet_NaN(), 100.0f, true, &gProdA, false, false, false, true},
        {true, 100.0f, 100.0f, false, &gProdA, false, false, false, true},
        {true, 100.0f, 100.0f, false, nullptr, false, false, false, true},
        {true, 100.0f, 100.0f, true, &gProdA, true, false, false, true},
        {true, 100.0f, 100.0f, true, &gProdA, true, false, false, false},
        {true, 100.0f, 100.0f, true, &gProdA, false, true, false, true},
        {true, 100.0f, 100.0f, true, &gProdA, false, true, true, true},
        {true, 100.0f, 100.0f, true, &gProdA, false, false, false, true},
        {true, 100.0f, 100.0f, true, nullptr, false, false, true, true},
        {true, 100.0f, 100.0f, true, &gProdA, false, false, false, false},
    };
    for (const auto &c : upCases) {
        *ctx.image.At<void *>(0x10f51b4) = c.soundOn ? &gSoundObj : nullptr;
        RawToolBuf ob, nb;
        FakeResult o, n;
        const float wp[2] = {c.wx, c.wy};
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mRotating = true;
            b.Ptr()->mPlacing = c.placing;
            b.Ptr()->mDeleteMode = c.deleteMode;
            b.Ptr()->mMovingExisting = c.moving;
            b.Ptr()->mOccupant = c.hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
            InitToolWithFakeProduct(b.Ptr(), c.prod);
            gOccCatalogReturn = &gProdA;
            gProdAllowLot = false;
            gLotOverlapFound = c.lotOverlap;
            gProdPlacementType = 2;
            gProdAllowOcc = true;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *, const float *)>(0x6b2464)(b.Ptr(), wp);
            } else {
                b.Ptr()->OnMouseUp(wp);
            }
            r.events = gEvents;
            r.refEvents = gRefEvents;
            r.strEvents = gStrEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "OnMouseUp", o, n);
        CheckToolFields(ctx, "OnMouseUp", ob.Ptr(), nb.Ptr());
    }
    *ctx.image.At<void *>(0x10f51b4) = &gSoundObj;
    for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
        for (int valid = 0; valid <= 1; ++valid) {
            RawToolBuf ob, nb;
            FakeResult o, n;
            auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                FillBaseTool(b, 0);
                b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                gOccCatalogReturn = &gProdA;
                gProdAllowLot = false;
                gLotOverlapFound = (valid == 0);
                gProdPlacementType = 2;
                gProdAllowOcc = true;
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *)>(0x6b2b94)(b.Ptr());
                } else {
                    b.Ptr()->UpdatePlacementHighlight();
                }
                r.events = gEvents;
                r.refEvents = gRefEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            CheckEvents(ctx, "UpdatePlacementHighlight", o, n);
        }
    }
}

DIFF_TEST(PlopNHoodObj_PositionRotationAndMoveState, 0x6b2826)
{
    ScopedEnv env(ctx);
    for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
        for (int moving = 0; moving <= 1; ++moving) {
            for (int qiMode = 0; qiMode < 3; ++qiMode) {
                RawToolBuf ob, nb;
                FakeResult o, n;
                auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                    ResetFakeState();
                    FillBaseTool(b, 0);
                    b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                    b.Ptr()->mMovingExisting = (moving != 0);
                    gOccQiProp = (qiMode == 0);
                    gOccQiFlora = (qiMode == 1);
                    if (isOrig) {
                        ctx.Original<void(__thiscall *)(void *)>(0x6b272e)(b.Ptr());
                    } else {
                        b.Ptr()->SaveMovingOccupantState();
                    }
                    r.events = gEvents;
                    r.refEvents = gRefEvents;
                };
                run(ob, true, o);
                run(nb, false, n);
                CheckEvents(ctx, "SaveMovingOccupantState", o, n);
                CheckToolFields(ctx, "SaveMovingOccupantState", ob.Ptr(), nb.Ptr());
            }
        }
    }
    for (int moving = 0; moving <= 1; ++moving) {
        for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
            // Tests both real GetLayer values (0=flora, 3=prop) and ORIGINAL-BUG values (1, 8).
            for (uint32_t layer : {0u, 3u, 8u, 1u, 2u}) {
                for (int qiOk = 0; qiOk <= 1; ++qiOk) {
                    RawToolBuf ob, nb;
                    FakeResult o, n;
                    auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                        ResetFakeState();
                        FillBaseTool(b, 0);
                        b.Ptr()->mMovingExisting = (moving != 0);
                        b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                        gOccLayer = layer;
                        gOccQiProp = (qiOk != 0);
                        gOccQiFlora = (qiOk != 0);
                        if (isOrig) {
                            ctx.Original<void(__thiscall *)(void *)>(0x6b263c)(b.Ptr());
                        } else {
                            b.Ptr()->RestoreMovingOccupant();
                        }
                        r.events = gEvents;
                        r.refEvents = gRefEvents;
                    };
                    run(ob, true, o);
                    run(nb, false, n);
                    CheckEvents(ctx, "RestoreMovingOccupant", o, n);
                    CheckToolFields(ctx, "RestoreMovingOccupant", ob.Ptr(), nb.Ptr());
                }
            }
        }
    }
    for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
        for (uint32_t layer : {3u, 0u, 1u}) {
            for (int notify = 0; notify <= 1; ++notify) {
                for (int qiOk = 0; qiOk <= 1; ++qiOk) {
                    RawToolBuf ob, nb;
                    FakeResult o, n;
                    auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                        ResetFakeState();
                        FillBaseTool(b, 0);
                        b.Ptr()->mOccupant = hasOcc ? reinterpret_cast<cITSNHoodOccupant *>(&gOccMain) : nullptr;
                        b.Ptr()->mRotation = 77.5f;
                        gOccLayer = layer;
                        gOccQiProp = (qiOk != 0);
                        gOccQiFlora = (qiOk != 0);
                        if (isOrig) {
                            ctx.Original<void(__thiscall *)(void *, float, bool)>(0x6b29ff)(b.Ptr(), 999.0f,
                                                                                            notify != 0);
                        } else {
                            b.Ptr()->ApplyRotation(999.0f, notify != 0);
                        }
                        r.events = gEvents;
                        r.refEvents = gRefEvents;
                    };
                    run(ob, true, o);
                    run(nb, false, n);
                    CheckEvents(ctx, "ApplyRotation", o, n);
                }
            }
        }
    }
    const uint32_t baseBits = Bits(10.0f);
    for (int axis = 0; axis < 3; ++axis) {
        for (int32_t delta : {-33, -32, -1, 0, 31, 32, 33}) {
            RawToolBuf ob, nb;
            FakeResult o, n;
            auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                FillBaseTool(b, 0);
                b.Ptr()->mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
                gOccPos[0] = 10.0f;
                gOccPos[1] = 10.0f;
                gOccPos[2] = 10.0f;
                gGroundHeight = (axis == 2) ? FromBits(baseBits + delta) : 10.0f;
                gOccCatalogReturn = nullptr;
                const float wp[2] = {
                    (axis == 0) ? FromBits(baseBits + delta) : 10.0f,
                    (axis == 1) ? FromBits(baseBits + delta) : 10.0f,
                };
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *, const float *, bool)>(0x6b2826)(b.Ptr(), wp, true);
                } else {
                    b.Ptr()->UpdatePreviewPosition(wp, true);
                }
                r.events = gEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            CheckEvents(ctx, "UpdatePreviewPosition_ulp", o, n);
            CheckToolFields(ctx, "UpdatePreviewPosition_ulp", ob.Ptr(), nb.Ptr());
        }
    }
    const struct {
        ProductFake *prod;
        uint32_t type;
        float gz;
        float wz;
        bool notify;
    } posCases[] = {
        {&gProdA, 1, 10.0f, 20.0f, true},
        {&gProdA, 1, 30.0f, 20.0f, false},
        {&gProdA, 0, 10.0f, 20.0f, true},
        {&gProdA, 0, 30.0f, 20.0f, false},
        {&gProdA, 2, 10.0f, 20.0f, true},
    };
    for (const auto &c : posCases) {
        RawToolBuf ob, nb;
        FakeResult o, n;
        const float wp[2] = {10.0f, 10.0f};
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
            gOccCatalogReturn = c.prod;
            gProdPlacementType = c.type;
            gGroundHeight = c.gz;
            gWaterLevel = c.wz;
            gOccPos[0] = 10.0f;
            gOccPos[1] = 10.0f;
            gOccPos[2] = 10.0f;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *, const float *, bool)>(0x6b2826)(b.Ptr(), wp, c.notify);
            } else {
                b.Ptr()->UpdatePreviewPosition(wp, c.notify);
            }
            r.events = gEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "UpdatePreviewPosition_clamp", o, n);
    }
    {
        RawToolBuf ob, nb;
        FakeResult o, n;
        const float wp[2] = {-0.0f, 0.0f};
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
            gOccCatalogReturn = nullptr;
            gOccPos[0] = 0.0f;
            gOccPos[1] = -0.0f;
            gOccPos[2] = 0.0f;
            gGroundHeight = -0.0f;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *, const float *, bool)>(0x6b2826)(b.Ptr(), wp, true);
            } else {
                b.Ptr()->UpdatePreviewPosition(wp, true);
            }
            r.events = gEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        CheckEvents(ctx, "UpdatePreviewPosition_zero", o, n);
    }
}

DIFF_TEST(PlopNHoodObj_UndoableHelpers, 0x6bffd3)
{
    ScopedEnv env(ctx);
    for (uint32_t kind : {0u, 2u, 3u, 4u}) {
        for (int hasOcc = 0; hasOcc <= 1; ++hasOcc) {
            RawUndoBuf ob, nb;
            FakeResult o, n;
            auto run = [&](RawUndoBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                std::memset(b.bytes, 0, sizeof(b.bytes));
                b.Ptr()->mChange.mActionKind = kind;
                SetOccupant(b.Ptr(), hasOcc ? &gOccMain : nullptr);
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *, void *)>(0x6bff78)(b.Ptr(), &gOccOther1);
                } else {
                    b.Ptr()->CancelMove(reinterpret_cast<cITSNHoodOccupant *>(&gOccOther1));
                }
                r.events = gEvents;
                r.refEvents = gRefEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            Check(ctx, ob.Ptr()->mChange.mActionKind == nb.Ptr()->mChange.mActionKind, "CancelMove kind");
            Check(ctx, ob.Ptr()->mChange.mOccupant.Get() == nb.Ptr()->mChange.mOccupant.Get(), "CancelMove occ");
            CheckEvents(ctx, "CancelMove", o, n);
        }
    }
    const uint32_t rvas[4] = {0x6bffd3, 0x6c0099, 0x6c015f, 0x6c0225};
    for (int fn = 0; fn < 4; ++fn) {
        for (int qiMode = 0; qiMode < 3; ++qiMode) {
            RawUndoBuf ob, nb;
            FakeResult o, n;
            auto run = [&](RawUndoBuf &b, bool isOrig, FakeResult &r) {
                ResetFakeState();
                std::memset(b.bytes, 0x33, sizeof(b.bytes));
                SetOccupant(b.Ptr(), &gOccOther1);
                ProductFake *prev = &gProdB;
                std::memcpy(&b.Ptr()->mChange.mProduct, &prev, sizeof(prev));
                gOccCatalogReturn = &gProdA;
                gOccQiProp = (qiMode == 0);
                gOccQiFlora = (qiMode == 1);
                auto *const occ = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
                if (isOrig) {
                    ctx.Original<void(__thiscall *)(void *, void *)>(rvas[fn])(b.Ptr(), occ);
                } else {
                    if (fn == 0) b.Ptr()->RecordPlace(occ);
                    else if (fn == 1) b.Ptr()->RecordMoveStart(occ);
                    else if (fn == 2) b.Ptr()->RecordMoveEnd(occ);
                    else b.Ptr()->RecordDelete(occ);
                }
                r.events = gEvents;
                r.refEvents = gRefEvents;
            };
            run(ob, true, o);
            run(nb, false, n);
            const cTSUserToolUndoableNHoodObject::Change &a = ob.Ptr()->mChange, &c = nb.Ptr()->mChange;
            Check(ctx, a.mActionKind == c.mActionKind, "UndoableHelper mActionKind");
            Check(ctx, a.mProduct.Get() == c.mProduct.Get(), "UndoableHelper mProduct");
            Check(ctx, a.mOccupant.Get() == c.mOccupant.Get(), "UndoableHelper mOccupant");
            Check(ctx, std::memcmp(a.mStartPos, c.mStartPos, sizeof(a.mStartPos)) == 0,
                  "UndoableHelper mStartPos");
            Check(ctx, Bits(a.mStartRotation) == Bits(c.mStartRotation),
                  "UndoableHelper mStartRotation");
            Check(ctx, std::memcmp(a.mEndPos, c.mEndPos, sizeof(a.mEndPos)) == 0,
                  "UndoableHelper mEndPos");
            Check(ctx, Bits(a.mEndRotation) == Bits(c.mEndRotation),
                  "UndoableHelper mEndRotation");
            CheckEvents(ctx, "UndoableHelper", o, n);
        }
    }
}

namespace {

using Record = cTSUserToolUndoableNHoodObject;

enum RecordSlot { kRecordDeletingDtor = 18, kRecordUndoSelf = 21, kRecordRedoSelf = 22, kRecordCommitSelf = 23 };

// The net count of each fake's references, by tag.
std::vector<Ev> NetReferences()
{
    std::vector<Ev> net(60);
    for (const Ev &event : gRefEvents) net[event[1]][0] += event[0] % 2 ? 1u : ~0u;
    return net;
}

// A record of one side's, and what one run of it did.
struct RecordRun {
    difftest::Context &ctx;
    bool isOrig;
    FakeResult result;
    alignas(16) uint8_t bytes[sizeof(Record)];

    RecordRun(difftest::Context &context, bool orig) : ctx(context), isOrig(orig) { std::memset(bytes, 0xcd, sizeof(bytes)); }
    RecordRun(const RecordRun &) = delete;
    RecordRun &operator=(const RecordRun &) = delete;

    Record *Get() { return reinterpret_cast<Record *>(bytes); }
    void Construct()
    {
        if (isOrig) ctx.Original<void *(__thiscall *)(void *)>(0x6bfe4d)(bytes);
        else ::new (bytes) Record;
    }
    void Destroy()
    {
        if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x6bfeb5)(bytes);
        else Get()->Record::~Record();
    }
    uint32_t Slot(int slot)
    {
        void *const *table;
        std::memcpy(&table, bytes, sizeof(table));
        return reinterpret_cast<uint32_t(__thiscall *)(void *)>(table[slot])(bytes);
    }
    void Do(uint32_t rva, void (Record::*ours)(cITSNHoodOccupant *), TaggedFake *occupant)
    {
        if (isOrig) ctx.Original<void(__thiscall *)(void *, void *)>(rva)(bytes, occupant);
        else (Get()->*ours)(reinterpret_cast<cITSNHoodOccupant *>(occupant));
    }
    // The tables and what the constructor sets.
    void NoteNew()
    {
        const auto side = isOrig ? vtpair::Side::Original : vtpair::Side::Ours;
        const Record &record = *Get();
        const Record::Change &change = record.mChange;
        gEvents.push_back({200, vtpair::IsTableOf(vtpair::WordAt(&record, 0), side, Record::kVTable),
                           vtpair::IsTableOf(vtpair::WordAt(&record, 4), side, Record::kMsgVTable), record.mRefCount,
                           record.mState, change.mActionKind, change.mProduct.Get() != nullptr, change.mOccupant.Get() != nullptr});
        gEvents.push_back({201, record.mOccupantManager.Get() == reinterpret_cast<void *>(&gOccMgrObj)});
    }
    // What a Record* sets, and what turning the change round changes. An occupant that is neither flora nor a prop has no
    // rotation: the words are not set, nor read later.
    void Note(bool hasEnd, bool hasRotation)
    {
        const Record::Change &change = Get()->mChange;
        const uint32_t startRotation = hasRotation ? Bits(change.mStartRotation) : 0;
        const uint32_t endRotation = hasRotation ? Bits(change.mEndRotation) : 0;
        gEvents.push_back({202, change.mActionKind, uint32_t(reinterpret_cast<uintptr_t>(change.mOccupant.Get())),
                           uint32_t(reinterpret_cast<uintptr_t>(change.mProduct.Get()))});
        gEvents.push_back({203, Bits(change.mStartPos[0]), Bits(change.mStartPos[1]), Bits(change.mStartPos[2]), startRotation});
        if (hasEnd) gEvents.push_back({204, Bits(change.mEndPos[0]), Bits(change.mEndPos[1]), Bits(change.mEndPos[2]), endRotation});
    }
};

struct RecordCounts {
    uint32_t placed, deleted, moved, started, gone, flora, prop, neither;
};

// Something recorded as the tool does it, then slots called.
void RunRecord(RecordRun &run, uint32_t seed, int first, RecordCounts &counts)
{
    SimpleRng rng{seed};
    for (int i = 0; i < 4; ++i) rng.Next();
    ResetFakeState();
    const auto below = [&](uint32_t n) { return (rng.Next() >> 8) % n; };
    const auto place = [&] {
        for (float &at : gOccPos) at = float(below(1280)) * 0.5f;
        gPropRot = float(below(360));
        gFloraRot = float(below(360));
    };
    gLayerMask = below(2) * 4;
    const uint32_t action = below(6);
    // The occupant is a prop, flora or neither; the tool only places and deletes the first two.
    const uint32_t kind = below(action < 2 ? 2 : 3);
    gOccQiProp = kind == 0;
    gOccQiFlora = kind == 1;
    place();

    const difftest::AllocationCounter allocations;
    run.Construct();
    run.NoteNew();
    bool hasEnd = false;
    switch (action) {
    case 0: run.Do(0x6bffd3, &Record::RecordPlace, &gOccMain); break;
    case 1: run.Do(0x6c0225, &Record::RecordDelete, &gOccMain); break;
    case 2:
    case 3:
        run.Do(0x6c0099, &Record::RecordMoveStart, &gOccMain);
        place();
        run.Do(0x6c015f, &Record::RecordMoveEnd, &gOccMain);
        hasEnd = true;
        break;
    case 4: run.Do(0x6c0099, &Record::RecordMoveStart, &gOccMain); break;
    default: break; // nothing recorded
    }
    // Now and then the record holds no occupant any more: there is nothing to turn round then.
    const bool isGone = action != 1 && action < 4 && below(5) == 0;
    if (isGone) run.Get()->mChange.mOccupant = nullptr;
    if (!run.isOrig) {
        counts.placed += action == 0;
        counts.deleted += action == 1;
        counts.moved += hasEnd;
        counts.started += action == 4;
        counts.gone += isGone;
        ++(kind == 0 ? counts.prop : kind == 1 ? counts.flora : counts.neither);
    }
    // A new record's places are only set by what is recorded.
    const bool hasStart = action < 5;
    const auto call = [&](int slot) {
        gEvents.push_back({205, uint32_t(slot), run.Slot(slot)});
        if (hasStart) run.Note(hasEnd, kind != 2);
    };
    call(first);
    for (uint32_t n = below(4); n; --n) call(kRecordUndoSelf + int(below(3)));
    if (hasStart) run.Note(hasEnd, kind != 2);
    run.Destroy();
    run.result.events = gEvents;
    run.result.refEvents = NetReferences();
    run.result.allocBlocks = allocations.Blocks();
}

void CompareRecord(difftest::Context &ctx, int slot)
{
    ScopedEnv env(ctx);
    RecordCounts counts{};
    for (const uint32_t seed : fuzz::Seeds(600)) {
        RecordRun o(ctx, true), n(ctx, false);
        RunRecord(o, seed * 7919u + 1u, slot, counts);
        RunRecord(n, seed * 7919u + 1u, slot, counts);
        CheckEvents(ctx, "record", o.result, n.result);
        Check(ctx, o.result.allocBlocks == n.result.allocBlocks, "record allocBlocks");
    }
    fuzz::RequireOccurred(ctx, "a placement", counts.placed, 50);
    fuzz::RequireOccurred(ctx, "a deletion", counts.deleted, 50);
    fuzz::RequireOccurred(ctx, "a move", counts.moved, 100);
    fuzz::RequireOccurred(ctx, "a move only started", counts.started, 50);
    fuzz::RequireOccurred(ctx, "an occupant gone", counts.gone, 30);
    fuzz::RequireOccurred(ctx, "a prop", counts.prop, 100);
    fuzz::RequireOccurred(ctx, "flora", counts.flora, 100);
    fuzz::RequireOccurred(ctx, "neither", counts.neither, 100);
}

} // namespace

DIFF_TEST(PlopNHoodObj_RecordConstructor, 0x6bfe4d) { CompareRecord(ctx, kRecordUndoSelf); }
DIFF_TEST(PlopNHoodObj_RecordDestructor, 0x6bfeb5) { CompareRecord(ctx, kRecordUndoSelf); }
// The factory, and the deleting destructor with each flag.
DIFF_TEST(PlopNHoodObj_RecordCreate, 0x6bff98)
{
    ScopedEnv env(ctx);
    for (uint32_t flags = 0; flags < 4; ++flags) {
        for (int withOccupant = 0; withOccupant <= 1; ++withOccupant) {
            FakeResult results[2];
            for (int ours = 0; ours < 2; ++ours) {
                ResetFakeState();
                const difftest::AllocationCounter allocations;
                void *const made = ours ? Record::Create() : ctx.Original<void *(__cdecl *)()>(0x6bff98)();
                auto *const record = static_cast<Record *>(static_cast<cTSUserToolUndoable *>(
                    static_cast<cITSUserToolUndoable *>(made)));
                const auto side = ours ? vtpair::Side::Ours : vtpair::Side::Original;
                gEvents.push_back({210, vtpair::IsTableOf(vtpair::WordAt(made, 0), side, Record::kVTable),
                                   vtpair::IsTableOf(vtpair::WordAt(made, 4), side, Record::kMsgVTable), record->mRefCount,
                                   record->mChange.mActionKind, uint32_t(allocations.Blocks())});
                if (withOccupant) record->mChange.mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
                void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(
                    (*static_cast<void ***>(made))[kRecordDeletingDtor])(made, flags);
                gEvents.push_back({211, result == made, uint32_t(allocations.Blocks())});
                if (!(flags & 1)) ::operator delete(made, sizeof(Record));
                results[ours].events = gEvents;
                results[ours].refEvents = NetReferences();
            }
            CheckEvents(ctx, "record factory", results[0], results[1]);
        }
    }
}
DIFF_TEST(PlopNHoodObj_RecordUndoSelf, 0x6c02ec) { CompareRecord(ctx, kRecordUndoSelf); }
DIFF_TEST(PlopNHoodObj_RecordRedoSelf, 0x6c02ec) { CompareRecord(ctx, kRecordRedoSelf); }
DIFF_TEST(PlopNHoodObj_RecordCommitSelf, 0x6c02f4) { CompareRecord(ctx, kRecordCommitSelf); }
// The private steps.
DIFF_TEST(PlopNHoodObj_RecordReverseChange, 0x6c0304) { CompareRecord(ctx, kRecordUndoSelf); }
DIFF_TEST(PlopNHoodObj_RecordTakeAway, 0x6c03d6) { CompareRecord(ctx, kRecordUndoSelf); }
DIFF_TEST(PlopNHoodObj_RecordPutBack, 0x6c051c) { CompareRecord(ctx, kRecordUndoSelf); }
DIFF_TEST(PlopNHoodObj_RecordMoveBack, 0x6c0410) { CompareRecord(ctx, kRecordUndoSelf); }

DIFF_TEST(PlopNHoodObj_Randomized, 0x6b22fd)
{
    ScopedEnv env(ctx);
    SimpleRng rng(0x261221a0u);
    for (int i = 0; i < 40; ++i) {
        const float ax = static_cast<float>(static_cast<int32_t>(rng.Next() % 400u) - 200);
        const float ay = static_cast<float>(static_cast<int32_t>(rng.Next() % 400u) - 200);
        const float wx = static_cast<float>(static_cast<int32_t>(rng.Next() % 400u) - 200);
        const float wy = static_cast<float>(static_cast<int32_t>(rng.Next() % 400u) - 200);
        const float startRot = static_cast<float>(rng.Next() % 360u);
        RawToolBuf ob, nb;
        FakeResult o, n;
        const int32_t sp[2] = {10, 20};
        const float wp[2] = {wx, wy};
        auto run = [&](RawToolBuf &b, bool isOrig, FakeResult &r) {
            ResetFakeState();
            FillBaseTool(b, 0);
            b.Ptr()->mPlacing = true;
            b.Ptr()->mRotating = true;
            b.Ptr()->mRotateAnchorPos[0] = ax;
            b.Ptr()->mRotateAnchorPos[1] = ay;
            b.Ptr()->mRotation = startRot;
            b.Ptr()->mOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccMain);
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *, const int32_t *, const float *)>(0x6b22fd)(b.Ptr(), sp, wp);
            } else {
                b.Ptr()->OnMouseMove(sp, wp);
            }
            r.events = gEvents;
        };
        run(ob, true, o);
        run(nb, false, n);
        Check(ctx, Bits(ob.Ptr()->mRotation) == Bits(nb.Ptr()->mRotation), "rand drag rotate");
        CheckEvents(ctx, "rand drag rotate", o, n);
    }
}
