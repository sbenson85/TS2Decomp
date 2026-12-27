// Differential tests for cTSNHoodUserToolBase (src/ts/cTSNHoodUserToolBase.h/.cpp, vtable 0xdfe354, 0x78 bytes).
//
// Coverage:
//   - REGISTER_VT_PAIRS for 0xdfe354.
//   - Ctor (0x7999ad, comparing initialized fields), dtor (0x799a18), and 4-way (orig/ours ctor) x
//     (orig/ours deleting dtor) x (flags 0/1) with populated mLotHighlights map + all 4 held refs, verifying exact
//     Release() order and 0 leaks via AllocationCounter.
//   - QueryInterface (0x79aa1d: rejects IID 1, accepts kIid and kMessageTargetIid), AddRef/Release.
//   - Init (0x799ebb), Shutdown (0x79ac49), SetActive (0x799ab3).
//   - OnMouseEvent (0x79a1d5: toolbar/cursor gates, event types 3/4/5/other), OnKeyEvent (0x799f69: keys
//     0x50/0xdb/0xdc/0xdd/other, handled/unhandled, toolbar gate), OnMouseEventInternal (0x79a0d0: init 0/1,
//     pick hit/miss, event types 3/4/5/other, flags bit 0, showCursor 0/1).
//   - ExpandAndClampRect (0x799caf), WorldToTile (0x799b91, |val| < 2^22 narrowing), IsValidTile (0x799f4e,
//     signed/unsigned boundaries), ClampVertex (0x799b62).
//   - PickLot (0x79a553), PickLotWithName (0x79a5a4), PickOccupant (0x79a7d5), PickGround (0x799cfc).
//   - ShowTooltip (0x799c28), HideTooltip (0x79a006).
//   - SetSelectionHighlight (0x799b01), ClearSelectionHighlight (0x79ab49), AddLotHighlight (0x799e0b),
//     RemoveLotHighlight (0x79ab12), ClearAllLotHighlights (0x79aad4).
//   - Private helpers: BeginLotDrag (0x79a255), UpdateLotDrag (0x79a3fb), EndLotDrag (0x79a54c),
//     FlattenLotRect (0x79a041), RaiseLotRect (0x79aa45), SlopeLotRect (0x79acd4), IsLotRectBlocked (0x79ad69).
#include "compgeom/Linear3.h"
#include "difftest.h"
#include "game/game.h"
#include "rz/cRZString.h"
#include "ts/cTSNHoodUserToolBase.h"
#include "ui/GZWinHelpers.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using difftest::AllocationCounter;

const void *NHoodToolOwnVTable()
{
    static const cTSNHoodUserToolBase probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kNHoodToolVtPairs[] = {
    {"cTSNHoodUserToolBase", cTSNHoodUserToolBase::kVTable, &NHoodToolOwnVTable},
};
REGISTER_VT_PAIRS(kNHoodToolVtPairs);

using Event = std::array<uint32_t, 6>;
enum : uint32_t {
    kEvAddRef = 1,
    kEvRelease,
    kEvGlobalsHood,
    kEvGlobalsTerrain,
    kEvGlobalsOccMgr,
    kEvHoodCellSize,
    kEvHoodWidth,
    kEvHoodHeight,
    kEvHoodGetLot,
    kEvHoodFindOverlap,
    kEvTerrainW2V,
    kEvTerrainHeightAt,
    kEvTerrainSlope,
    kEvTerrainRaise,
    kEvTerrainSetHeight,
    kEvSGGetNHoodTerrain,
    kEvSGGetQSM,
    kEvSGFXAddHL,
    kEvSGFXRemHL,
    kEvWinSetCap,
    kEvWinRelCap,
    kEvWinScreenToRay,
    kEvWinGetRoot,
    kEvRootRayPick,
    kEvHitQueryExt,
    kEvHitGetNext,
    kEvExtTypeName,
    kEvExtGetS32,
    kEvExtGetOcc,
    kEvLotGetRect,
    kEvLotGetInfo,
    kEvInfoGetName,
    kEvStrFromString,
    kEvOccHasInRect,
    kEvMsgSend,
    kEvToolbarFlag128,
    kEvCursorDefault,
    kEvSelfOnDown,
    kEvSelfOnUp,
    kEvSelfOnHover,
    kEvSelfOnDrag,
    kEvSelfOnKey,
};

std::vector<Event> gEvents;
uint32_t gToolbarFlag = 1;
uint32_t gCursorDefault = 1;
uint32_t gRayPickHit = 1;
uint32_t gExtMatch = 1;
const char *gExtName = "LotData";
int32_t gLotId = 7;
uint32_t gOccHas = 0;
uint32_t gHoodOverlap = 0;
uint32_t gNextHandle = 100;
uint32_t gKeyRet = 0;
uint32_t gOccPtrRet = 1;
uint32_t gLotInfoValid = 1;

struct TaggedFake {
    void **vt;
    uint32_t tag;
};

void *gGlobalsVT[20];
void *gHoodVT[64];
void *gTerrainVT[48];
void *gSGVT[48];
void *gQSMVT[8];
void *gSGFXVT[16];
void *gWinSGVT[40];
void *gWinVT[10];
void *gWinMgrVT[36];
void *gRootVT[96];
void *gHitVT[40];
void *gDataExtVT[32];
void *gOccExtVT[8];
void *gLotVT[24];
void *gLotInfoVT[8];
void *gOccMgrVT[12];
void *gMsgSrvVT[8];
void *gToolbarVT[96];
void *gCursorMgrVT[20];
void *gStrVT[8];

TaggedFake gGlobalsObj, gHoodObj, gTerrainObj, gSGObj, gQSMObj, gSGFXObj, gWinSGObj, gWinObj, gWinMgrObj;
TaggedFake gRootObj, gHitObj, gDataExtObj, gOccExtObj, gLotObj, gLotInfoObj, gOccMgrObj, gMsgSrvObj, gToolbarObj, gCursorMgrObj;
TaggedFake gDummyStrat, gDummyOcc, gDummyStr;
bool gInit = false;

uint32_t __fastcall TagAddRef(TaggedFake *self, void *) { gEvents.push_back({kEvAddRef, self->tag}); return 2; }
uint32_t __fastcall TagRelease(TaggedFake *self, void *) { gEvents.push_back({kEvRelease, self->tag}); return 1; }
uint32_t __fastcall ExtReleaseThunk(void *self, void *)
{
    gEvents.push_back({kEvRelease, 60});
    (void)self;
    return 1;
}

void *__fastcall GlobalsGetHood(void *, void *) { gEvents.push_back({kEvGlobalsHood}); return &gHoodObj; }
void *__fastcall GlobalsGetTerrain(void *, void *) { gEvents.push_back({kEvGlobalsTerrain}); return &gTerrainObj; }
void *__fastcall GlobalsGetOccMgr(void *, void *) { gEvents.push_back({kEvGlobalsOccMgr}); return &gOccMgrObj; }
float __fastcall HoodCellSize(void *, void *) { gEvents.push_back({kEvHoodCellSize}); return 10.0f; }
uint32_t __fastcall HoodWidth(void *, void *) { gEvents.push_back({kEvHoodWidth}); return 65u; }
uint32_t __fastcall HoodHeight(void *, void *) { gEvents.push_back({kEvHoodHeight}); return 33u; }
void *__fastcall HoodGetLot(void *, void *, int32_t id) { gEvents.push_back({kEvHoodGetLot, static_cast<uint32_t>(id)}); return gLotInfoValid ? &gLotObj : nullptr; }
void *__fastcall HoodFindOverlap(void *, void *, const int32_t *r) { gEvents.push_back({kEvHoodFindOverlap, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[1]), static_cast<uint32_t>(r[2]), static_cast<uint32_t>(r[3])}); return gHoodOverlap ? &gLotObj : nullptr; }

void __fastcall TerrainW2V(void *, void *, float x, float y, int32_t *vx, int32_t *vy)
{
    gEvents.push_back({kEvTerrainW2V});
    *vx = static_cast<int32_t>(x) + 1;
    *vy = static_cast<int32_t>(y) + 2;
}
float __fastcall TerrainHeightAt(void *, void *, int32_t x, int32_t y) { gEvents.push_back({kEvTerrainHeightAt, static_cast<uint32_t>(x), static_cast<uint32_t>(y)}); return 4.5f; }
void __fastcall TerrainSlope(void *, void *, const int32_t *r, float a, int32_t p, float s, uint32_t l) { gEvents.push_back({kEvTerrainSlope, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(p), l}); (void)a; (void)s; }
void __fastcall TerrainRaise(void *, void *, const uint32_t *r, float d) { uint32_t db = 0; std::memcpy(&db, &d, 4); gEvents.push_back({kEvTerrainRaise, r[0], db}); }
void __fastcall TerrainSetH(void *, void *, const uint32_t *r, float h) { uint32_t hb = 0; std::memcpy(&hb, &h, 4); gEvents.push_back({kEvTerrainSetHeight, r[0], hb}); }

void *__fastcall SGGetNHoodTerrain(void *, void *) { gEvents.push_back({kEvSGGetNHoodTerrain}); return &gSGFXObj; }
void *__fastcall SGGetQSM(void *, void *) { gEvents.push_back({kEvSGGetQSM}); return &gQSMObj; }
void *__fastcall QSMGetStrat(void *, void *) { return &gDummyStrat; }

uint32_t __fastcall SGFXAddHL(void *, void *, const int32_t *r, float h, const cRZString *name, int32_t lotId)
{
    uint32_t hb = 0;
    std::memcpy(&hb, &h, 4);
    gEvents.push_back({kEvSGFXAddHL, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[2]), hb, static_cast<uint32_t>(lotId)});
    (void)name;
    return ++gNextHandle;
}
void __fastcall SGFXRemHL(void *, void *, uint32_t h) { gEvents.push_back({kEvSGFXRemHL, h}); }

void *__fastcall WinSGAsWin(void *, void *) { return &gWinObj; }
nGZCompGeom::Ray3 *__fastcall WinSGScreenToRay(void *, void *, nGZCompGeom::Ray3 *out, int32_t x, int32_t y)
{
    gEvents.push_back({kEvWinScreenToRay, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    out->origin = {1.0f, 2.0f, 3.0f};
    out->direction = {0.0f, 1.0f, 0.0f};
    return out;
}
void *__fastcall WinSGGetRoot(void *, void *) { gEvents.push_back({kEvWinGetRoot}); return &gRootObj; }
void *__fastcall WinGetMgr(void *, void *) { return &gWinMgrObj; }
bool __fastcall WinMgrSetCap(void *, void *, void *) { gEvents.push_back({kEvWinSetCap}); return true; }
bool __fastcall WinMgrRelCap(void *, void *, void *) { gEvents.push_back({kEvWinRelCap}); return true; }
void *__fastcall WinMgrGetCursor(void *, void *) { return &gCursorMgrObj; }

void *__fastcall RootRayPick(void *, void *, float *dist, void *, nGZCompGeom::cRay3 *)
{
    gEvents.push_back({kEvRootRayPick});
    if (gRayPickHit) {
        *dist = 2.0f;
        return &gHitObj;
    }
    return nullptr;
}
struct FakeDataListExt {
    void **vt;
    void **vbptr;
    uint32_t tag;
};
FakeDataListExt gRealDataExt{};
void *gExtVbTable[2] = {nullptr, reinterpret_cast<void *>(-4)};

bool __fastcall HitQueryExt(void *, void *, uint32_t iid, void **out, uint32_t)
{
    gEvents.push_back({kEvHitQueryExt, iid});
    if (gExtMatch) {
        *out = (iid == 0x6a836d51u) ? static_cast<void *>(&gRealDataExt) : static_cast<void *>(&gOccExtObj);
        return true;
    }
    return false;
}
void *__fastcall HitGetNext(void *, void *) { gEvents.push_back({kEvHitGetNext}); return nullptr; }
const char *__fastcall DataExtTypeName(void *, void *) { gEvents.push_back({kEvExtTypeName}); return gExtName; }
bool __fastcall DataExtGetS32(void *, void *, const char *, int32_t *out) { gEvents.push_back({kEvExtGetS32}); *out = gLotId; return true; }
void *__fastcall OccExtGetOcc(void *, void *) { gEvents.push_back({kEvExtGetOcc}); return gOccPtrRet ? &gDummyOcc : nullptr; }
void __fastcall LotGetRect(void *, void *, int32_t *out) { gEvents.push_back({kEvLotGetRect}); out[0] = -2; out[1] = 3; out[2] = 70; out[3] = 40; }
void *__fastcall LotGetInfo(void *, void *) { gEvents.push_back({kEvLotGetInfo}); return &gLotInfoObj; }
const char *__fastcall InfoGetName(void *, void *) { gEvents.push_back({kEvInfoGetName}); return "TestLot"; }
void __fastcall StrFromString(void *, void *, void *) { gEvents.push_back({kEvStrFromString}); }
bool __fastcall OccHasInRect(void *, void *, const int32_t *r, uint32_t fl, uint32_t) { gEvents.push_back({kEvOccHasInRect, static_cast<uint32_t>(r[0]), static_cast<uint32_t>(r[2]), fl}); return gOccHas != 0; }
bool __fastcall MsgSrvSend(void *, void *, uint32_t *msg)
{
    gEvents.push_back({kEvMsgSend, msg[0], msg[0] == 0x22c010d0u ? reinterpret_cast<GZWinTooltipRequest *>(msg[1])->flags : msg[1]});
    if (msg[0] == 0x22c010d0u) reinterpret_cast<GZWinTooltipRequest *>(msg[1])->id = 0x55aa;
    return true;
}
bool __fastcall ToolbarFlag128(void *, void *) { gEvents.push_back({kEvToolbarFlag128}); return gToolbarFlag != 0; }
bool __fastcall CursorDefault(void *, void *) { gEvents.push_back({kEvCursorDefault}); return gCursorDefault != 0; }
void __fastcall SelfOnDown(void *, void *, const float *) { gEvents.push_back({kEvSelfOnDown}); }
void __fastcall SelfOnUp(void *, void *, const float *) { gEvents.push_back({kEvSelfOnUp}); }
void __fastcall SelfOnHover(void *, void *, const float *) { gEvents.push_back({kEvSelfOnHover}); }
void __fastcall SelfOnDrag(void *, void *, const float *) { gEvents.push_back({kEvSelfOnDrag}); }
uint32_t __fastcall SelfOnKey(void *, void *, uint32_t, uint32_t, uint32_t) { gEvents.push_back({kEvSelfOnKey}); return gKeyRet; }

void SetUpFakes()
{
    if (gInit) return;
    auto setup = [](TaggedFake &o, void **vt, uint32_t tag) { o.vt = vt; o.tag = tag; vt[1] = reinterpret_cast<void *>(&TagAddRef); vt[2] = reinterpret_cast<void *>(&TagRelease); };
    std::memset(gGlobalsVT, 0, sizeof(gGlobalsVT));
    gGlobalsVT[6] = reinterpret_cast<void *>(&GlobalsGetHood);
    gGlobalsVT[11] = reinterpret_cast<void *>(&GlobalsGetTerrain);
    gGlobalsVT[12] = reinterpret_cast<void *>(&GlobalsGetOccMgr);
    gGlobalsObj.vt = gGlobalsVT;

    std::memset(gHoodVT, 0, sizeof(gHoodVT)); setup(gHoodObj, gHoodVT, 10);
    gHoodVT[50] = reinterpret_cast<void *>(&HoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&HoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&HoodHeight);
    gHoodVT[57] = reinterpret_cast<void *>(&HoodGetLot);
    gHoodVT[59] = reinterpret_cast<void *>(&HoodFindOverlap);

    std::memset(gTerrainVT, 0, sizeof(gTerrainVT)); setup(gTerrainObj, gTerrainVT, 20);
    gTerrainVT[10] = reinterpret_cast<void *>(&TerrainHeightAt);
    gTerrainVT[13] = reinterpret_cast<void *>(&TerrainW2V);
    gTerrainVT[35] = reinterpret_cast<void *>(&TerrainSlope);
    gTerrainVT[41] = reinterpret_cast<void *>(&TerrainRaise);
    gTerrainVT[42] = reinterpret_cast<void *>(&TerrainSetH);

    std::memset(gSGVT, 0, sizeof(gSGVT));
    gSGVT[40] = reinterpret_cast<void *>(&SGGetNHoodTerrain);
    gSGVT[46] = reinterpret_cast<void *>(&SGGetQSM);
    gSGObj.vt = gSGVT;

    std::memset(gQSMVT, 0, sizeof(gQSMVT));
    gQSMVT[3] = reinterpret_cast<void *>(&QSMGetStrat);
    gQSMVT[5] = reinterpret_cast<void *>(&QSMGetStrat);
    gQSMVT[6] = reinterpret_cast<void *>(&QSMGetStrat);
    gQSMObj.vt = gQSMVT;

    std::memset(gSGFXVT, 0, sizeof(gSGFXVT)); setup(gSGFXObj, gSGFXVT, 30);
    gSGFXVT[11] = reinterpret_cast<void *>(&SGFXAddHL);
    gSGFXVT[12] = reinterpret_cast<void *>(&SGFXRemHL);

    std::memset(gWinSGVT, 0, sizeof(gWinSGVT)); setup(gWinSGObj, gWinSGVT, 40);
    gWinSGVT[15] = reinterpret_cast<void *>(&WinSGAsWin);
    gWinSGVT[21] = reinterpret_cast<void *>(&WinSGScreenToRay);
    gWinSGVT[35] = reinterpret_cast<void *>(&WinSGGetRoot);

    std::memset(gWinVT, 0, sizeof(gWinVT)); gWinVT[6] = reinterpret_cast<void *>(&WinGetMgr); gWinObj.vt = gWinVT;
    std::memset(gWinMgrVT, 0, sizeof(gWinMgrVT));
    gWinMgrVT[30] = reinterpret_cast<void *>(&WinMgrSetCap);
    gWinMgrVT[31] = reinterpret_cast<void *>(&WinMgrRelCap);
    gWinMgrVT[33] = reinterpret_cast<void *>(&WinMgrGetCursor);
    gWinMgrObj.vt = gWinMgrVT;

    std::memset(gRootVT, 0, sizeof(gRootVT)); gRootVT[92] = reinterpret_cast<void *>(&RootRayPick); gRootObj.vt = gRootVT;
    std::memset(gHitVT, 0, sizeof(gHitVT)); setup(gHitObj, gHitVT, 50);
    gHitVT[24] = reinterpret_cast<void *>(&HitQueryExt);
    gHitVT[34] = reinterpret_cast<void *>(&HitGetNext);

    std::memset(gDataExtVT, 0, sizeof(gDataExtVT));
    gDataExtVT[2] = reinterpret_cast<void *>(&ExtReleaseThunk);
    gDataExtVT[12] = reinterpret_cast<void *>(&DataExtTypeName);
    gDataExtVT[14] = reinterpret_cast<void *>(&DataExtGetS32);
    gRealDataExt.vt = gDataExtVT;
    gRealDataExt.vbptr = gExtVbTable;
    gRealDataExt.tag = 60;

    std::memset(gOccExtVT, 0, sizeof(gOccExtVT)); setup(gOccExtObj, gOccExtVT, 70);
    gOccExtVT[4] = reinterpret_cast<void *>(&OccExtGetOcc);

    std::memset(gLotVT, 0, sizeof(gLotVT));
    gLotVT[13] = reinterpret_cast<void *>(&LotGetRect);
    gLotVT[19] = reinterpret_cast<void *>(&LotGetInfo);
    gLotObj.vt = gLotVT;

    std::memset(gLotInfoVT, 0, sizeof(gLotInfoVT)); gLotInfoVT[5] = reinterpret_cast<void *>(&InfoGetName); gLotInfoObj.vt = gLotInfoVT;
    std::memset(gOccMgrVT, 0, sizeof(gOccMgrVT)); gOccMgrVT[10] = reinterpret_cast<void *>(&OccHasInRect); gOccMgrObj.vt = gOccMgrVT;
    std::memset(gMsgSrvVT, 0, sizeof(gMsgSrvVT)); gMsgSrvVT[3] = reinterpret_cast<void *>(&MsgSrvSend); gMsgSrvObj.vt = gMsgSrvVT;
    std::memset(gToolbarVT, 0, sizeof(gToolbarVT)); gToolbarVT[92] = reinterpret_cast<void *>(&ToolbarFlag128); gToolbarObj.vt = gToolbarVT;
    std::memset(gCursorMgrVT, 0, sizeof(gCursorMgrVT)); gCursorMgrVT[16] = reinterpret_cast<void *>(&CursorDefault); gCursorMgrObj.vt = gCursorMgrVT;
    std::memset(gStrVT, 0, sizeof(gStrVT)); gStrVT[4] = reinterpret_cast<void *>(&StrFromString); gDummyStr.vt = gStrVT;
    static void *sDummyVT[4];
    sDummyVT[1] = reinterpret_cast<void *>(&TagAddRef);
    sDummyVT[2] = reinterpret_cast<void *>(&TagRelease);
    gDummyStrat.vt = sDummyVT;
    gDummyStrat.tag = 80;
    gDummyOcc.vt = sDummyVT;
    gDummyOcc.tag = 90;
    gInit = true;
}

struct NHoodEnvScope {
    void *savedGlob, *savedSG, *savedTb, *savedWm, *savedMsg;
    NHoodEnvScope()
    {
        savedGlob = *GameAddress<void *>(0x10cc288);
        savedSG = *GameAddress<void *>(0x10cc458);
        savedTb = *GameAddress<void *>(0x10cc28c);
        savedWm = *GameAddress<void *>(0x10f51ac);
        savedMsg = *GameAddress<void *>(0x10f5198);
        *GameAddress<void *>(0x10cc288) = &gGlobalsObj;
        *GameAddress<void *>(0x10cc458) = &gSGObj;
        *GameAddress<void *>(0x10cc28c) = &gToolbarObj;
        *GameAddress<void *>(0x10f51ac) = &gWinMgrObj;
        *GameAddress<void *>(0x10f5198) = &gMsgSrvObj;
    }
    ~NHoodEnvScope()
    {
        *GameAddress<void *>(0x10cc288) = savedGlob;
        *GameAddress<void *>(0x10cc458) = savedSG;
        *GameAddress<void *>(0x10cc28c) = savedTb;
        *GameAddress<void *>(0x10f51ac) = savedWm;
        *GameAddress<void *>(0x10f5198) = savedMsg;
    }
};

} // namespace

DIFF_TEST(ts_nhood_user_tool_base_4way_and_ctor, 0x7999ad)
{
    SetUpFakes();
    NHoodEnvScope env;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7999ad);
    auto origDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x799a94);

    gEvents.reserve(64);
    for (int ctorMine = 0; ctorMine < 2; ++ctorMine) {
        for (int dtorMine = 0; dtorMine < 2; ++dtorMine) {
            for (uint32_t flags : {0u, 1u}) {
                gEvents.clear();
                uint64_t blocks = 0;
                uint32_t w0 = 0;
                {
                    AllocationCounter alloc;
                    void *mem = ::operator new(sizeof(cTSNHoodUserToolBase));
                    if (ctorMine) {
                        cTSNHoodUserToolBaseAdapters::Construct(static_cast<cTSNHoodUserToolBase *>(mem), nullptr);
                    } else {
                        origCtor(mem);
                    }
                    auto *t = static_cast<cTSNHoodUserToolBase *>(mem);
                    t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinSGObj);
                    t->mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
                    t->mSGNHoodTerrain = reinterpret_cast<cIGZUnknown *>(&gSGFXObj);
                    t->mTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
                    t->mLotHighlights[1] = 11;
                    t->mLotHighlights[2] = 22;
                    t->mLotHighlights[3] = 33;
                    t->mInitialized = true;
                    t->mCursorLocked = true;
                    t->mSelectionHighlightHandle = 77;
                    gEvents.clear();
                    if (dtorMine) {
                        cTSNHoodUserToolBaseAdapters::DeletingDestructor(t, nullptr, flags);
                    } else {
                        origDel(t, flags);
                    }
                    if (!(flags & 1)) {
                        std::memcpy(&w0, mem, 4);
                        ::operator delete(mem, sizeof(cTSNHoodUserToolBase));
                    }
                    blocks = alloc.Blocks();
                }
                ++ctx.cases;
                if (blocks != 0)
                    ctx.Fail("NHood 4-way (ctor=%d dtor=%d flags=%u): leaked %llu blocks", ctorMine, dtorMine, flags,
                             static_cast<unsigned long long>(blocks));
                // Check exact Shutdown / Release order: ReleaseWinCapture, ClearSelectionHighlight(77),
                // ClearAllLotHighlights(11, 22, 33), then Release win(40), terrain(20), sgfx(30), hood(10).
                std::vector<uint32_t> remOrder;
                std::vector<uint32_t> relOrder;
                bool sawRelCapBeforeRelease = false;
                bool sawRelease = false;
                for (const auto &e : gEvents) {
                    if (e[0] == kEvWinRelCap && !sawRelease) sawRelCapBeforeRelease = true;
                    if (e[0] == kEvSGFXRemHL) remOrder.push_back(e[1]);
                    if (e[0] == kEvRelease) {
                        sawRelease = true;
                        relOrder.push_back(e[1]);
                    }
                }
                const std::vector<uint32_t> kExpectedRemOrder = {77u, 11u, 22u, 33u};
                const std::vector<uint32_t> kExpectedRelOrder = {40u, 20u, 30u, 10u};
                if (!sawRelCapBeforeRelease)
                    ctx.Fail("NHood 4-way (ctor=%d dtor=%d flags=%u): expected ReleaseWinCapture before Release",
                             ctorMine, dtorMine, flags);
                if (remOrder != kExpectedRemOrder)
                    ctx.Fail("NHood 4-way (ctor=%d dtor=%d flags=%u): unexpected RemoveHighlight order (count=%zu)",
                             ctorMine, dtorMine, flags, remOrder.size());
                if (relOrder != kExpectedRelOrder)
                    ctx.Fail("NHood 4-way (ctor=%d dtor=%d flags=%u): unexpected Release order (count=%zu)",
                             ctorMine, dtorMine, flags, relOrder.size());
                if (!(flags & 1)) {
                    if (!vtpair::IsTable(w0, cTSNHoodUserToolBase::kVTable))
                        ctx.Fail("NHood 4-way flags=0: bad vtable %08x", w0);
                }
            }
        }
    }
}

DIFF_TEST(ts_nhood_user_tool_base_core_and_math, 0x799ebb)
{
    SetUpFakes();
    NHoodEnvScope env;
    auto origQI = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x79aa1d);
    auto origInit = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x799ebb);
    auto origShut = ctx.Original<uint8_t(__thiscall *)(void *)>(0x79ac49);
    auto origSetAct = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x799ab3);
    auto origExpand = ctx.Original<void(__thiscall *)(void *, int32_t *, int32_t)>(0x799caf);
    auto origW2T = ctx.Original<void(__thiscall *)(void *, const float *, int32_t *, int32_t *)>(0x799b91);
    auto origValid = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x799f4e);
    auto origClamp = ctx.Original<void(__thiscall *)(void *, int32_t *, int32_t *)>(0x799b62);
    auto origTooltip = ctx.Original<void(__thiscall *)(void *, void *, const int32_t *, uint32_t)>(0x799c28);
    auto origHideTT = ctx.Original<void(__thiscall *)(void *)>(0x79a006);

    // QI (rejects IID 1!).
    for (uint32_t iid : {0u, 1u, cITSUserTool::kIid, cITSUserTool::kMessageTargetIid}) {
        cTSNHoodUserToolBase a, b;
        void *oa = nullptr, *ob = nullptr;
        const uint8_t ra = origQI(&a, iid, &oa);
        const uint8_t rb = b.cTSNHoodUserToolBase::QueryInterface(iid, &ob) ? 1 : 0;
        ++ctx.cases;
        if (ra != rb || a.mRefCount != b.mRefCount || ((oa == &a) != (ob == &b)))
            ctx.Fail("NHood QI mismatch (iid=%08x)", iid);
    }

    // Init & Shutdown & SetActive.
    {
        cTSNHoodUserToolBase a, b;
        gEvents.clear();
        const uint8_t ra = origInit(&a, 0);
        const auto ea = gEvents;
        gEvents.clear();
        const uint8_t rb = b.cTSNHoodUserToolBase::Init(0) ? 1 : 0;
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb || a.mMaxTileX != b.mMaxTileX || a.mMaxTileY != b.mMaxTileY ||
            a.mVertexWidth != b.mVertexWidth || a.mVertexHeight != b.mVertexHeight || a.mTileSize != b.mTileSize)
            ctx.Fail("NHood Init mismatch");

        a.mCursorLocked = b.mCursorLocked = true;
        a.mSceneGraphWin = b.mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinSGObj);
        gEvents.clear();
        origSetAct(&a, 0);
        const auto eSa = gEvents;
        gEvents.clear();
        b.cTSNHoodUserToolBase::SetActive(0);
        const auto eSb = gEvents;
        ++ctx.cases;
        if (eSa != eSb || a.mCursorLocked != b.mCursorLocked) ctx.Fail("NHood SetActive mismatch");

        a.mCursorLocked = b.mCursorLocked = true;
        gEvents.clear();
        origShut(&a);
        const auto eShA = gEvents;
        gEvents.clear();
        b.cTSNHoodUserToolBase::Shutdown();
        const auto eShB = gEvents;
        ++ctx.cases;
        if (eShA != eShB || a.mInitialized != b.mInitialized) ctx.Fail("NHood Shutdown mismatch");
        a.mNeighborhood = b.mNeighborhood = nullptr;
        a.mSGNHoodTerrain = b.mSGNHoodTerrain = nullptr;
        a.mTerrain = b.mTerrain = nullptr;
    }

    // Math helpers (ExpandAndClampRect, WorldToTile, IsValidTile, ClampVertex).
    std::mt19937 rng(0x799000);
    for (int i = 0; i < 500; ++i) {
        cTSNHoodUserToolBase a, b;
        a.mMaxTileX = b.mMaxTileX = 64;
        a.mMaxTileY = b.mMaxTileY = 32;
        a.mVertexWidth = b.mVertexWidth = 65;
        a.mVertexHeight = b.mVertexHeight = 33;
        a.mTileSize = b.mTileSize = 10.0f;

        int32_t rA[4] = {static_cast<int32_t>(rng() % 80) - 10, static_cast<int32_t>(rng() % 50) - 10,
                         static_cast<int32_t>(rng() % 80) - 10, static_cast<int32_t>(rng() % 50) - 10};
        int32_t rB[4]; std::memcpy(rB, rA, sizeof(rA));
        const int32_t d = static_cast<int32_t>(rng() % 10) - 5;
        origExpand(&a, rA, d);
        b.cTSNHoodUserToolBase::ExpandAndClampRect(rB, d);
        ++ctx.cases;
        if (std::memcmp(rA, rB, sizeof(rA)) != 0) ctx.Fail("NHood ExpandAndClampRect mismatch");

        const float wp[2] = {(static_cast<float>(static_cast<int32_t>(rng() % 2000) - 1000)) * 0.37f,
                             (static_cast<float>(static_cast<int32_t>(rng() % 2000) - 1000)) * 0.5f};
        int32_t xA = 0, yA = 0, xB = 0, yB = 0;
        origW2T(&a, wp, &xA, &yA);
        b.cTSNHoodUserToolBase::WorldToTile(wp, &xB, &yB);
        ++ctx.cases;
        if (xA != xB || yA != yB) ctx.Fail("NHood WorldToTile mismatch");

        const uint32_t tx = (rng() % 4 == 0) ? 64u : rng() % 80;
        const uint32_t ty = (rng() % 4 == 0) ? 32u : rng() % 45;
        ++ctx.cases;
        if (origValid(&a, tx, ty) != (b.cTSNHoodUserToolBase::IsValidTile(tx, ty) ? 1 : 0))
            ctx.Fail("NHood IsValidTile mismatch");

        int32_t vxA = static_cast<int32_t>(rng() % 90) - 10, vyA = static_cast<int32_t>(rng() % 60) - 10;
        int32_t vxB = vxA, vyB = vyA;
        origClamp(&a, &vxA, &vyA);
        b.cTSNHoodUserToolBase::ClampVertex(&vxB, &vyB);
        ++ctx.cases;
        if (vxA != vxB || vyA != vyB) ctx.Fail("NHood ClampVertex mismatch");
    }

    // ShowTooltip & HideTooltip.
    {
        cTSNHoodUserToolBase a, b;
        const int32_t area[4] = {1, 2, 30, 40};
        gEvents.clear();
        origTooltip(&a, &gDummyStr, area, 7u);
        const auto ea = gEvents;
        gEvents.clear();
        b.cTSNHoodUserToolBase::ShowTooltip(reinterpret_cast<cIGZString *>(&gDummyStr), area, 7u);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || a.mTooltipId != b.mTooltipId) ctx.Fail("NHood ShowTooltip mismatch");

        gEvents.clear();
        origHideTT(&a);
        const auto eha = gEvents;
        gEvents.clear();
        b.cTSNHoodUserToolBase::HideTooltip();
        const auto ehb = gEvents;
        ++ctx.cases;
        if (eha != ehb || a.mTooltipId != b.mTooltipId) ctx.Fail("NHood HideTooltip mismatch");
    }
}

DIFF_TEST(ts_nhood_user_tool_base_picks_highlights_drag, 0x79a1d5)
{
    SetUpFakes();
    NHoodEnvScope env;
    auto origMouse =
        ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *, uint32_t)>(0x79a1d5);
    auto origKey = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(0x799f69);
    auto origMouseIn = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(0x79a0d0);
    auto origPickLot = ctx.Original<uint8_t(__thiscall *)(void *, const int32_t *, int32_t *)>(0x79a553);
    auto origPickLotName = ctx.Original<uint8_t(__thiscall *)(void *, const int32_t *, int32_t *, cIGZString *)>(0x79a5a4);
    auto origPickOcc = ctx.Original<uint8_t(__thiscall *)(void *, const int32_t *, void **)>(0x79a7d5);
    auto origPickGnd = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, float *)>(0x799cfc);
    auto origSetHL = ctx.Original<void(__thiscall *)(void *, const int32_t *, float, const cRZString *)>(0x799b01);
    auto origAddLotHL = ctx.Original<void(__thiscall *)(void *, int32_t, const cRZString *)>(0x799e0b);
    auto origRemLotHL = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x79ab12);
    auto origClearLotHL = ctx.Original<void(__thiscall *)(void *)>(0x79aad4);
    auto origBlocked = ctx.Original<uint8_t(__stdcall *)(const int32_t *)>(0x79ad69);

    // PickGround, PickLot (hits PickLotWithName), PickOccupant.
    const int32_t sp[2] = {10, 20};
    for (uint32_t hit : {0u, 1u}) {
        gRayPickHit = hit;
        cTSNHoodUserToolBase a, b;
        a.mSceneGraphWin = b.mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinSGObj);
        a.mNeighborhood = b.mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
        float xyA[2] = {}, xyB[2] = {};
        gEvents.clear();
        const uint8_t ga = origPickGnd(&a, 10, 20, xyA);
        const auto ega = gEvents;
        gEvents.clear();
        const uint8_t gb = b.cTSNHoodUserToolBase::PickGround(10, 20, xyB) ? 1 : 0;
        const auto egb = gEvents;
        ++ctx.cases;
        if (ga != gb || ega != egb || std::memcmp(xyA, xyB, sizeof(xyA)) != 0)
            ctx.Fail("NHood PickGround mismatch");

        int32_t idA = -9, idB = -9;
        for (const char *extName : {"LotData", "Other"}) {
            for (int32_t lid : {-1, 7}) {
                gExtMatch = hit;
                gExtName = extName;
                gLotId = lid;
                cRZString nameA, nameB;
                gEvents.clear();
                const uint8_t la = origPickLotName(&a, sp, &idA, &nameA);
                const auto ela = gEvents;
                gEvents.clear();
                const uint8_t lb = b.cTSNHoodUserToolBase::PickLotWithName(sp, &idB, &nameB) ? 1 : 0;
                const auto elb = gEvents;
                ++ctx.cases;
                if (la != lb || ela != elb || idA != idB)
                    ctx.Fail("NHood PickLotWithName mismatch (hit=%u name=%s lid=%d)", hit, extName, lid);
            }
        }
        gExtMatch = hit;
        gExtName = "LotData";
        gLotId = 7;
        void *origVT[38];
        std::memcpy(origVT, ctx.image.At(cTSNHoodUserToolBase::kVTable), sizeof(origVT));
        void *savedVtA = nullptr;
        void *origVtPtr = origVT;
        std::memcpy(&savedVtA, &a, sizeof(savedVtA));
        std::memcpy(&a, &origVtPtr, sizeof(origVtPtr));
        gEvents.clear();
        const uint8_t la = origPickLot(&a, sp, &idA);
        const auto ela = gEvents;
        std::memcpy(&a, &savedVtA, sizeof(savedVtA));
        gEvents.clear();
        const uint8_t lb = b.cTSNHoodUserToolBase::PickLot(sp, &idB) ? 1 : 0;
        const auto elb = gEvents;
        ++ctx.cases;
        if (la != lb || ela != elb || idA != idB) ctx.Fail("NHood PickLot mismatch");

        void *occA = nullptr, *occB = nullptr;
        gOccPtrRet = hit;
        gEvents.clear();
        const uint8_t oa = origPickOcc(&a, sp, &occA);
        const auto eoa = gEvents;
        gEvents.clear();
        const uint8_t ob = b.cTSNHoodUserToolBase::PickOccupant(sp, reinterpret_cast<cIGZUnknown **>(&occB)) ? 1 : 0;
        const auto eob = gEvents;
        ++ctx.cases;
        if (oa != ob || eoa != eob || occA != occB) ctx.Fail("NHood PickOccupant mismatch");

        a.mSceneGraphWin = b.mSceneGraphWin = nullptr;
        a.mNeighborhood = b.mNeighborhood = nullptr;
    }

    // Highlight map ops: Set/ClearSelectionHighlight, Add/Remove/ClearAllLotHighlights.
    {
        cTSNHoodUserToolBase a, b;
        a.mVertexWidth = b.mVertexWidth = 65;
        a.mVertexHeight = b.mVertexHeight = 33;
        a.mNeighborhood = b.mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
        a.mSGNHoodTerrain = b.mSGNHoodTerrain = reinterpret_cast<cIGZUnknown *>(&gSGFXObj);
        const int32_t rect[4] = {-1, 2, 70, 40};
        const cRZString style("DefaultLotHighlight");
        const cRZString empty("");

        gNextHandle = 100;
        gEvents.clear();
        origSetHL(&a, rect, 0.5f, &style);
        const auto e1a = gEvents;
        gNextHandle = 100;
        gEvents.clear();
        b.cTSNHoodUserToolBase::SetSelectionHighlight(rect, 0.5f, &style);
        const auto e1b = gEvents;
        ++ctx.cases;
        if (e1a != e1b || a.mSelectionHighlightHandle != b.mSelectionHighlightHandle)
            ctx.Fail("NHood SetSelectionHighlight mismatch");

        gNextHandle = 200;
        gEvents.clear();
        origAddLotHL(&a, 1, &empty);
        origAddLotHL(&a, 5, &style);
        origAddLotHL(&a, 5, &style); // duplicate ignored
        const auto e2a = gEvents;
        gNextHandle = 200;
        gEvents.clear();
        b.cTSNHoodUserToolBase::AddLotHighlight(1, &empty);
        b.cTSNHoodUserToolBase::AddLotHighlight(5, &style);
        b.cTSNHoodUserToolBase::AddLotHighlight(5, &style);
        const auto e2b = gEvents;
        ++ctx.cases;
        if (e2a != e2b || a.mLotHighlights != b.mLotHighlights) ctx.Fail("NHood AddLotHighlight mismatch");

        gEvents.clear();
        origRemLotHL(&a, 5);
        origRemLotHL(&a, 99);
        const auto e3a = gEvents;
        gEvents.clear();
        b.cTSNHoodUserToolBase::RemoveLotHighlight(5);
        b.cTSNHoodUserToolBase::RemoveLotHighlight(99);
        const auto e3b = gEvents;
        ++ctx.cases;
        if (e3a != e3b || a.mLotHighlights != b.mLotHighlights) ctx.Fail("NHood RemoveLotHighlight mismatch");

        a.mLotHighlights[2] = 55;
        b.mLotHighlights[2] = 55;
        gEvents.clear();
        origClearLotHL(&a);
        const auto e4a = gEvents;
        gEvents.clear();
        b.cTSNHoodUserToolBase::ClearAllLotHighlights();
        const auto e4b = gEvents;
        ++ctx.cases;
        if (e4a != e4b || a.mLotHighlights != b.mLotHighlights) ctx.Fail("NHood ClearAllLotHighlights mismatch");
        a.mNeighborhood = b.mNeighborhood = nullptr;
        a.mSGNHoodTerrain = b.mSGNHoodTerrain = nullptr;
    }

    // IsLotRectBlocked.
    for (uint32_t occ : {0u, 1u}) {
        for (uint32_t ov : {0u, 1u}) {
            gOccHas = occ;
            gHoodOverlap = ov;
            const int32_t r[4] = {10, 20, 30, 40};
            cTSNHoodUserToolBase b;
            gEvents.clear();
            const uint8_t ra = origBlocked(r);
            const auto ea = gEvents;
            gEvents.clear();
            const uint8_t rb = b.IsLotRectBlocked(r) ? 1 : 0;
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb) ctx.Fail("NHood IsLotRectBlocked mismatch");
        }
    }

    // OnMouseEvent (4->3->5 drag sequence) & OnKeyEvent (0x50/0xdb/0xdc/0xdd/other).
    gToolbarFlag = 1;
    gCursorDefault = 1;
    gRayPickHit = 1;
    gExtMatch = 0; // no lot hit so drag starts
    gOccHas = 0;
    gHoodOverlap = 0;
    for (uint32_t et : {4u, 3u, 5u, 9u}) {
        cTSNHoodUserToolBase a, b;
        a.mInitialized = b.mInitialized = true;
        a.mVertexWidth = b.mVertexWidth = 65;
        a.mVertexHeight = b.mVertexHeight = 33;
        a.mSceneGraphWin = b.mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinSGObj);
        a.mSGNHoodTerrain = b.mSGNHoodTerrain = reinterpret_cast<cIGZUnknown *>(&gSGFXObj);
        a.mLotDragActive = b.mLotDragActive = (et == 3u);
        a.mLotDragStarted = b.mLotDragStarted = (et == 3u);
        gNextHandle = 300;
        gEvents.clear();
        const uint8_t ra = static_cast<uint8_t>(origMouse(&a, 1u, et, sp, 0));
        const auto ea = gEvents;
        gNextHandle = 300;
        gEvents.clear();
        const uint8_t rb = static_cast<uint8_t>(b.cTSNHoodUserToolBase::OnMouseEvent(1u, et, sp, 0));
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb || a.mLotDragActive != b.mLotDragActive || a.mLotDragStarted != b.mLotDragStarted)
            ctx.Fail("NHood OnMouseEvent mismatch (et=%u)", et);
        a.mSceneGraphWin = b.mSceneGraphWin = nullptr;
        a.mSGNHoodTerrain = b.mSGNHoodTerrain = nullptr;
    }

    for (uint32_t key : {0x50u, 0xdbu, 0xdcu, 0xddu, 0x41u}) {
        for (uint32_t blocked : {0u, 1u}) {
            cTSNHoodUserToolBase a, b;
            a.mLotDragStarted = b.mLotDragStarted = true;
            a.mLotRectBlocked = b.mLotRectBlocked = (blocked != 0);
            a.mDragStartHeight = b.mDragStartHeight = 5.0f;
            a.mSGNHoodTerrain = b.mSGNHoodTerrain = reinterpret_cast<cIGZUnknown *>(&gSGFXObj);
            a.mVertexWidth = b.mVertexWidth = 65;
            a.mVertexHeight = b.mVertexHeight = 33;
            gNextHandle = 400;
            gEvents.clear();
            const uint8_t ra = static_cast<uint8_t>(origKey(&a, 0, 1, key, 0));
            const auto ea = gEvents;
            gNextHandle = 400;
            gEvents.clear();
            const uint8_t rb = static_cast<uint8_t>(b.cTSNHoodUserToolBase::OnKeyEvent(0, 1, key, 0));
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb) ctx.Fail("NHood OnKeyEvent mismatch (key=%02x blk=%u)", key, blocked);
            a.mSGNHoodTerrain = b.mSGNHoodTerrain = nullptr;
        }
    }

    // OnMouseEventInternal: uninitialized, plus initialized across event types 3/4/5/9, flags 0/1, showCursor 0/1.
    {
        cTSNHoodUserToolBase a, b;
        a.mInitialized = b.mInitialized = false;
        ++ctx.cases;
        if (origMouseIn(&a, 0, 3, sp) != static_cast<uint8_t>(b.cTSNHoodUserToolBase::OnMouseEventInternal(0, 3, sp)))
            ctx.Fail("NHood OnMouseEventInternal(uninit) mismatch");
    }
    {
        void *origVT[38];
        std::memcpy(origVT, ctx.image.At(cTSNHoodUserToolBase::kVTable), sizeof(origVT));
        origVT[29] = reinterpret_cast<void *>(&SelfOnDown);
        origVT[30] = reinterpret_cast<void *>(&SelfOnUp);
        origVT[31] = reinterpret_cast<void *>(&SelfOnHover);
        origVT[32] = reinterpret_cast<void *>(&SelfOnDrag);
        struct MouseProbe : cTSNHoodUserToolBase {
            void OnLeftDown(const float *p) override { SelfOnDown(this, nullptr, p); }
            void OnLeftUp(const float *p) override { SelfOnUp(this, nullptr, p); }
            void OnHoverMove(const float *p) override { SelfOnHover(this, nullptr, p); }
            void OnDragMove(const float *p) override { SelfOnDrag(this, nullptr, p); }
        };
        gRayPickHit = 1;
        for (uint32_t et : {3u, 4u, 5u, 9u}) {
            for (uint32_t fl : {0u, 1u, 2u}) {
                for (bool showCur : {false, true}) {
                    cTSNHoodUserToolBase a;
                    MouseProbe b;
                    void *savedVtA = nullptr;
                    void *origVtPtr = origVT;
                    std::memcpy(&savedVtA, &a, sizeof(savedVtA));
                    std::memcpy(&a, &origVtPtr, sizeof(origVtPtr));
                    a.mInitialized = b.mInitialized = true;
                    a.mShowCursor = b.mShowCursor = showCur;
                    a.mSceneGraphWin = b.mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinSGObj);
                    gEvents.clear();
                    const uint8_t ra = origMouseIn(&a, fl, et, sp);
                    const auto ea = gEvents;
                    std::memcpy(&a, &savedVtA, sizeof(savedVtA));
                    gEvents.clear();
                    const uint8_t rb = static_cast<uint8_t>(b.cTSNHoodUserToolBase::OnMouseEventInternal(fl, et, sp));
                    const auto eb = gEvents;
                    ++ctx.cases;
                    if (ra != rb || ea != eb || a.mCursorLocked != b.mCursorLocked || a.mHasWorldPos != b.mHasWorldPos)
                        ctx.Fail("NHood OnMouseEventInternal mismatch (et=%u fl=%u cur=%d)", et, fl, showCur ? 1 : 0);
                    a.mSceneGraphWin = b.mSceneGraphWin = nullptr;
                }
            }
        }
    }
}
