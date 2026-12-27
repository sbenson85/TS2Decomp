// Differential tests for Lane 261221ae:
//   - cTSUserToolEvictFamily (src/ts/cTSUserToolEvictFamily.{h,cpp}, vtable 0xde9154, 0x8c B, 11 hooked functions +
//     unhooked folded vf14 0x6865bc):
//     ctor 0x689fda, Create 0x68a803, dtor 0x68a020, vf16 0x68a08b, vf4 0x68a971, vf5 0x68abbc, vf10 0x68a9f1,
//     folded vf14 0x6865bc (4 B, unhooked), vf15 0x68a838, vf17 0x68aab1, ConfirmAndEvictFamily 0x68a0ad,
//     GetLotHighlightStyle 0x68a83e.
//   - cTSUserToolNHoodEyedropper (src/ts/cTSUserToolNHoodEyedropper.{h,cpp}, vtable 0xdec65c, 0x84 B, 16 hooked
//     functions):
//     ctor 0x6c0638, Create 0x6c083e, dtor 0x6c0675, vf16 0x6c06c7, vf4 0x6c0879, vf5 0x6c0afc, vf10 0x6c08b4,
//     vf15 0x6c0873, vf17 0x6c08d8, CancelTool 0x6c06e9, UnhighlightTarget 0x6c079e, HighlightTarget 0x6c0a48,
//     OnMouseDown 0x6c0913, OnMouseMove 0x6c0936, OnMouseUp 0x6c095b, UpdateTarget 0x6c0b3e.
//
// Narrowings (docs/verification.md):
//   - cTSUserToolEvictFamily::GetLotHighlightStyle (0x68a83e): uses string literals matching initterm-initialized
//     cRZString globals at 0x10dcbc0/0x10dcbe0/0x10dcc00/0x10dcc20 (fields +0x04: "ResidentialLotHighlight",
//     "CommunityLotHighlight", "DormLotHighlight", "NotOKLotHighlight").
//   - cTSUserToolEvictFamily::ConfirmAndEvictFamily (0x68a0ad): cTSString::Construct (0x1d0e90) is stood in
//     (`StandTSString`) because the uninitialized image's CRT `_onexit` corrupts heap under difftest; `cTSString`
//     is verified separately in `tests/ts_string.cpp`. FreeThroughAllocatorService (0x197100) is stood in so
//     non-empty `ListKeys` buffers are logged and freed cleanly without invoking uninitialized allocator state.
//   - cTSUserToolEvictFamily::ConfirmAndEvictFamily (0x68a0ad): when `lot->GetLotType() == 8 && connCount > 1`
//     and `mApartmentPicker` is null, original jumps to 0x68a20b with `family == nullptr` (crashes later); tests
//     cover valid non-null picker (returning 0, missing lot, missing family, valid lot) and null-picker cases are
//     excluded.
//   - cTSUserToolEvictFamily::GetLotHighlightStyle (0x68a83e): when `hood != nullptr` and `hood->GetLot(lotId)`
//     returns null on the first lookup, the original dereferences null at 0x68a8a6; tests cover non-null lot on
//     first lookup, and null lot on the second lookup (`return false`).
//   - cTSUserToolEvictFamily::ConfirmAndEvictFamily (0x68a0ad): `new cRZString(*lot->GetBaseName())` is passed to
//     SetString (refcount 0 -> 1); fake message records and releases it cleanly so AllocationCounter::Blocks() == 0.
//   - cTSUserToolNHoodEyedropper::UpdateTarget (0x6c0b3e): inlines cTSNHoodUserToolBase::ShowWorldTooltip (0x79ab7d)
//     as `if (mSceneGraphWin && label.Length() != 0) mSceneGraphWin->AddTooltip(...)`; both sides compare identical
//     AddTooltip calls and arguments.
#include "app/AppInit.h"
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "gz/cRZAutoRefCount.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolEvictFamily.h"
#include "ts/cTSUserToolNHoodEyedropper.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

using difftest::AllocationCounter;

// Vtable pair registration (real compiler-emitted vtables).
const void *EvictFamilyOwnVTable()
{
    static const cTSUserToolEvictFamily probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const void *NHoodEyedropperOwnVTable()
{
    static const cTSUserToolNHoodEyedropper probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kEvictEyedropperVtPairs[] = {
    {"cTSUserToolEvictFamily", cTSUserToolEvictFamily::kVTable, &EvictFamilyOwnVTable},
    {"cTSUserToolNHoodEyedropper", cTSUserToolNHoodEyedropper::kVTable, &NHoodEyedropperOwnVTable},
};
REGISTER_VT_PAIRS(kEvictEyedropperVtPairs);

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

// MSVC x86 virtual-base product fake matching cITSProductNeighborhoodObject's vbtable layout:
//   +0x00 main vtable, +0x04 vbptr -> {0, offUnk(0x04), offMat(0x08), offId(0x0c)}
//   +0x08 cIGZUnknown, +0x0c cIProductMaterial, +0x10 cIProductIdentity<uint32_t>.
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
void *gLotVT[48];
void *gBaseLotVT[44];
void *gWinVT[64];
void *gMsgSrvVT[12];
void *gMsgVT[40];
void *gStateSvcVT[44];
void *gFamilyMgrVT[16];
void *gFamilyVT[48];
void *gGscVT[16];
void *gHoodInfoVT[24];
void *gToolbarVT[90];
void *gUISvcMgrVT[16];
void *gUISvc2VT[24];
void *gUISubVT[8];
void *gPickerVT[8];
void *gFwVT[8];
void *gPersistVT[40];
void *gResMgrVT[16];
void *gResBufVT[8];
void *gIconVT[4];
void *gOccVT[20];
void *gProdMainVT[16];
void *gProdUnkVT[8];
void *gProdMatVT[36];
void *gProdIdVT[8];

TaggedFake gGlobalsObj{gGlobalsVT, 1};
TaggedFake gHoodObj{gHoodVT, 2};
TaggedFake gTerrainObj{gTerrainVT, 3};
TaggedFake gWinObj{gWinVT, 5};
TaggedFake gMsgSrvObj{gMsgSrvVT, 6};
TaggedFake gStateSvcObj{gStateSvcVT, 10};
TaggedFake gFamilyMgrObj{gFamilyMgrVT, 11};
TaggedFake gGscObj{gGscVT, 12};
TaggedFake gHoodInfoObj{gHoodInfoVT, 13};
TaggedFake gToolbarObj{gToolbarVT, 14};
TaggedFake gUISvcMgrObj{gUISvcMgrVT, 15};
TaggedFake gUISvc2Obj{gUISvc2VT, 16};
TaggedFake gUISubObj{gUISubVT, 17};
TaggedFake gPickerObj{gPickerVT, 18};
TaggedFake gFwObj{gFwVT, 19};
TaggedFake gPersistObj{gPersistVT, 20};
TaggedFake gResMgrObj{gResMgrVT, 21};
TaggedFake gResBufObj{gResBufVT, 22};
TaggedFake gIconObj{gIconVT, 23};

TaggedFake gLotA{gLotVT, 100};
TaggedFake gLotAptUnit{gLotVT, 101};
TaggedFake gLotBiz{gLotVT, 102};
TaggedFake gBaseA{gBaseLotVT, 200};
TaggedFake gFamilyA{gFamilyVT, 500};
TaggedFake gOccA{gOccVT, 300};
TaggedFake gOccB{gOccVT, 301};
ProductFake gProductA{gProdMainVT, kProductVbTable, gProdUnkVT, gProdMatVT, gProdIdVT, 400};

// Configurable fake state
bool gHoodNull = false;
bool gLotAMissing = false;
bool gLotAptUnitMissing = false;
bool gBizLotNull = false;
uint32_t gLotTypeA = 0;
uint32_t gBaseLotTypeA = 0;
int32_t gLotConnCountA = 0;
int32_t gLotConn0A = 20;
bool gFamilyNullA = false;
bool gFamilyNullUnit = false;
uint32_t gFamHomeLot = 10;
uint32_t gFamBizLot = 10;
bool gGscNull = false;
bool gHoodInfoNull = false;
uint32_t gHoodKind = 1;
bool gUISvcMgrNull = false;
bool gUISvc2Null = false;
int32_t gPickerReturn = 20;
bool gPersistNull = false;
bool gHasExpi = false;
bool gExpiAllocBlock = false;
bool gToolbarNull = false;
uint32_t gDialogReturn = 0;
bool gResLoadOk = true;
uint32_t gOptionMask = 0;
uint32_t gMsgTypeIn = 0;
bool gPickLotOk = true;
int32_t gPickLotId = 10;
bool gPickGroundOk = true;
float gPickGroundXY[2] = {12.5f, 34.25f};
float gTerrainInterpH = 7.5f;
bool gPickOccOk = true;
TaggedFake *gPickedOcc = &gOccA;
bool gOccProdNull = false;
int32_t gOccProdCalls = 0;
bool gOccProdNullOnSecond = false;
bool gProdSelectable = true;
uint32_t gProdKey = 0x55aa1234u;
const char *gProdDisplayName = "OakTree";
int32_t gGetLotCount = 0;
bool gSecondGetLotNull = false;

cRZString gLotNameA("LotA");
cRZString gLotBaseNameA("BaseLotA");
cRZString gLotBaseNameUnit("BaseUnit20");
cRZString gLotBaseNameBiz("BizLot30");
cRZString gFamilyNameA("Goth");
cRZString gToolbarHelp("ToolbarHelp");
uint8_t gFakeKeyBuf[32];

void ResetFakes()
{
    gEvents.clear();
    gRefEvents.clear();
    gStrEvents.clear();
    gHoodNull = false;
    gLotAMissing = false;
    gLotAptUnitMissing = false;
    gBizLotNull = false;
    gLotTypeA = 0;
    gBaseLotTypeA = 0;
    gLotConnCountA = 0;
    gLotConn0A = 20;
    gFamilyNullA = false;
    gFamilyNullUnit = false;
    gFamHomeLot = 10;
    gFamBizLot = 10;
    gGscNull = false;
    gHoodInfoNull = false;
    gHoodKind = 1;
    gUISvcMgrNull = false;
    gUISvc2Null = false;
    gPickerReturn = 20;
    gPersistNull = false;
    gHasExpi = false;
    gExpiAllocBlock = false;
    gToolbarNull = false;
    gDialogReturn = 0;
    gResLoadOk = true;
    gOptionMask = 0x1000u;
    gMsgTypeIn = 0;
    gPickLotOk = true;
    gPickLotId = 10;
    gPickGroundOk = true;
    gPickGroundXY[0] = 12.5f;
    gPickGroundXY[1] = 34.25f;
    gTerrainInterpH = 7.5f;
    gPickOccOk = true;
    gPickedOcc = &gOccA;
    gOccProdNull = false;
    gOccProdCalls = 0;
    gOccProdNullOnSecond = false;
    gProdSelectable = true;
    gProdKey = 0x55aa1234u;
    gProdDisplayName = "OakTree";
    gGetLotCount = 0;
    gSecondGetLotNull = false;
    std::memset(gFakeKeyBuf, 0, sizeof(gFakeKeyBuf));
}

// ---- Stand-in callbacks -----------------------------------------------------------------------------------------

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
uint32_t __fastcall FProdAddRef(void *, void *)
{
    gRefEvents.push_back({1, 400});
    return 2;
}
uint32_t __fastcall FProdRelease(void *, void *)
{
    gRefEvents.push_back({2, 400});
    return 1;
}

void *__fastcall FGlobHood(TaggedFake *, void *) { return gHoodNull ? nullptr : &gHoodObj; }
void *__fastcall FGlobFamilyMgr(TaggedFake *, void *) { return &gFamilyMgrObj; }
void *__fastcall FGlobTerrain(TaggedFake *, void *) { return &gTerrainObj; }
void *__fastcall FGlobGsc(TaggedFake *, void *) { return gGscNull ? nullptr : &gGscObj; }

void *__fastcall FHoodGetLot(TaggedFake *, void *, int32_t lotId)
{
    ++gGetLotCount;
    gEvents.push_back({10, static_cast<uint32_t>(lotId)});
    if (gSecondGetLotNull && gGetLotCount == 2) return nullptr;
    if (lotId == 10) return gLotAMissing ? nullptr : &gLotA;
    if (lotId == 20) return gLotAptUnitMissing ? nullptr : &gLotAptUnit;
    if (lotId == 30) return gBizLotNull ? nullptr : &gLotBiz;
    return nullptr;
}
float __fastcall FHoodCellSize(TaggedFake *, void *) { return 10.0f; }
uint32_t __fastcall FHoodWidth(TaggedFake *, void *) { return 128; }
uint32_t __fastcall FHoodHeight(TaggedFake *, void *) { return 96; }

float __fastcall FTerrainGetInterp(TaggedFake *, void *, float x, float y)
{
    gEvents.push_back({20, Bits(x), Bits(y)});
    return gTerrainInterpH;
}

void *__fastcall FLotGetBase(TaggedFake *, void *) { return &gBaseA; }
cRZString *__fastcall FLotGetName(TaggedFake *, void *) { return &gLotNameA; }
cRZString *__fastcall FLotGetBaseName(TaggedFake *self, void *)
{
    if (self->tag == 101) return &gLotBaseNameUnit;
    if (self->tag == 102) return &gLotBaseNameBiz;
    return &gLotBaseNameA;
}
uint32_t __fastcall FLotGetType(TaggedFake *self, void *)
{
    return (self->tag == 101) ? 0u : gLotTypeA;
}
uint8_t __fastcall FLotRemoveConnFirst(TaggedFake *self, void *, int32_t val)
{
    gEvents.push_back({30, self->tag, static_cast<uint32_t>(val)});
    return 1;
}
int32_t __fastcall FLotGetConnCount(TaggedFake *, void *) { return gLotConnCountA; }
int32_t __fastcall FLotGetConn0(TaggedFake *, void *, int32_t idx)
{
    gEvents.push_back({31, static_cast<uint32_t>(idx)});
    return gLotConn0A;
}
uint32_t __fastcall FBaseGetLotType(TaggedFake *, void *) { return gBaseLotTypeA; }

void __fastcall FWinSetCursor(TaggedFake *, void *, uint32_t c) { gEvents.push_back({40, c}); }
void __fastcall FWinSetCursorPrio(TaggedFake *, void *, uint32_t c, int32_t p)
{
    gEvents.push_back({41, c, static_cast<uint32_t>(p)});
}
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
    const uint32_t t = stdMsg->GetType();
    gEvents.push_back({50, t, stdMsg->HasData1() ? stdMsg->GetData1() : 0xeeeeeeeeu,
                       stdMsg->HasData2() ? stdMsg->GetData2() : 0xeeeeeeeeu,
                       stdMsg->HasIGZUnknown() ? reinterpret_cast<TaggedFake *>(stdMsg->GetIGZUnknown())->tag : 0u});
    if (stdMsg->HasString()) {
        cRZAutoRefCount<cIGZString> s;
        if (stdMsg->GetString(cRZString::kGZIID_cIGZString, s.AsPPVoid()) && s) {
            gStrEvents.emplace_back(s->Data());
        }
    }
    return true;
}
uint32_t __fastcall FMsgGetType(TaggedFake *, void *) { return gMsgTypeIn; }

void *__fastcall FStateGetTerrainFx(TaggedFake *, void *) { return nullptr; }

void *__fastcall FFamMgrByLot(TaggedFake *, void *, int32_t lotId)
{
    gEvents.push_back({60, static_cast<uint32_t>(lotId)});
    if (lotId == 10) return gFamilyNullA ? nullptr : &gFamilyA;
    if (lotId == 20) return gFamilyNullUnit ? nullptr : &gFamilyA;
    return nullptr;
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
    gEvents.push_back({70, flags, d, icon ? 1u : 0u});
    gStrEvents.emplace_back(body ? body->Data() : "");
    gStrEvents.emplace_back(title ? title->Data() : "");
    return gDialogReturn;
}

void *__fastcall FUISvcMgrGet2(TaggedFake *, void *) { return gUISvc2Null ? nullptr : &gUISvc2Obj; }
void *__fastcall FUISvc2GetPicker(TaggedFake *, void *) { return &gPickerObj; }
void *__fastcall FUISvc2GetSub(TaggedFake *, void *, uint32_t idx)
{
    gEvents.push_back({75, idx});
    return &gUISubObj;
}
void __fastcall FUISubRefresh(TaggedFake *, void *) { gEvents.push_back({76}); }
int32_t __fastcall FPickerPick(TaggedFake *, void *, int32_t lotId, uint32_t a1, uint32_t a2)
{
    gEvents.push_back({77, static_cast<uint32_t>(lotId), a1, a2});
    return gPickerReturn;
}
void __fastcall FPickerDismiss(TaggedFake *, void *) { gEvents.push_back({78}); }

bool __fastcall FFwGetSysSvc(TaggedFake *, void *, uint32_t svcId, uint32_t iid, void **out)
{
    gEvents.push_back({80, svcId, iid});
    if (svcId != 0x056b906eu || gPersistNull) {
        *out = nullptr;
        return false;
    }
    *out = &gPersistObj;
    return true;
}
uint32_t __fastcall FPersistGetGroup(TaggedFake *, void *, const cIGZString *name)
{
    gEvents.push_back({81});
    gStrEvents.emplace_back(name ? name->Data() : "");
    return 0x1234u;
}
uint32_t __fastcall FPersistListKeys(TaggedFake *, void *, ServiceBlockVector *out, uint32_t groupId, uint32_t type)
{
    gEvents.push_back({82, groupId, type});
    if (gExpiAllocBlock) {
        out->mFirst = gFakeKeyBuf;
        out->mLast = gFakeKeyBuf + 16;
        out->mEnd = gFakeKeyBuf + 32;
    } else {
        out->mFirst = out->mLast = out->mEnd = nullptr;
    }
    return gHasExpi ? 1u : 0u;
}

bool __fastcall FResMgrLoad(TaggedFake *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t, uint32_t)
{
    gEvents.push_back({85, key[0], key[2], iid});
    if (!gResLoadOk) {
        *out = nullptr;
        return false;
    }
    *out = &gResBufObj;
    return true;
}
bool __fastcall FResBufQuery(TaggedFake *, void *, uint32_t iid, void **out)
{
    gEvents.push_back({86, iid});
    *out = &gIconObj;
    return true;
}

void *__fastcall FOccGetProduct(TaggedFake *, void *)
{
    ++gOccProdCalls;
    if (gOccProdNull || (gOccProdNullOnSecond && gOccProdCalls >= 2)) {
        return nullptr;
    }
    return &gProductA;
}
const char *__fastcall FProdMatGetName(void *, void *) { return gProdDisplayName; }
bool __fastcall FProdMatIsSelectable(void *, void *) { return gProdSelectable; }
uint32_t __fastcall FProdIdGetKey(void *, void *) { return gProdKey; }

// Self-dispatch virtual fake callbacks for EvictFamily / NHoodEyedropper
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
bool __fastcall FSelfPickOcc(void *, void *, const int32_t *pos, cIGZUnknown **outOcc)
{
    gEvents.push_back({114, static_cast<uint32_t>(pos[0]), static_cast<uint32_t>(pos[1])});
    if (!gPickOccOk) {
        *outOcc = nullptr;
        return false;
    }
    *outOcc = reinterpret_cast<cIGZUnknown *>(gPickedOcc);
    if (gPickedOcc) gRefEvents.push_back({1, gPickedOcc->tag});
    return true;
}
void __fastcall FSelfAddHL(void *, void *, int32_t lotId, const cRZString *style)
{
    gEvents.push_back({115, static_cast<uint32_t>(lotId)});
    gStrEvents.emplace_back(style ? style->Data() : "");
}
void __fastcall FSelfRemHL(void *, void *, int32_t lotId)
{
    gEvents.push_back({116, static_cast<uint32_t>(lotId)});
}

cTSString *__fastcall StandTSString(cTSString *self, void *, uint16_t tbl, uint16_t entry, uint32_t grp, uint32_t type)
{
    gEvents.push_back({99, tbl, entry, grp, type});
    new (&self->mString) cRZString("FMT<%s|%s>");
    self->mGroup = grp;
    self->mResourceType = type;
    self->mEntry = entry;
    self->mTable = tbl;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}

void __stdcall StandFreeService(void *mem, uint32_t cap)
{
    gEvents.push_back({83, mem == gFakeKeyBuf ? 1u : 0u, cap});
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
    gGlobalsVT[9] = reinterpret_cast<void *>(&FGlobFamilyMgr);
    gGlobalsVT[11] = reinterpret_cast<void *>(&FGlobTerrain);
    gGlobalsVT[23] = reinterpret_cast<void *>(&FGlobGsc);

    fill(gHoodVT, 64);
    gHoodVT[50] = reinterpret_cast<void *>(&FHoodCellSize);
    gHoodVT[52] = reinterpret_cast<void *>(&FHoodWidth);
    gHoodVT[53] = reinterpret_cast<void *>(&FHoodHeight);
    gHoodVT[57] = reinterpret_cast<void *>(&FHoodGetLot);

    fill(gTerrainVT, 48);
    gTerrainVT[11] = reinterpret_cast<void *>(&FTerrainGetInterp);

    fill(gLotVT, 48);
    gLotVT[4] = reinterpret_cast<void *>(&FLotGetBase);
    gLotVT[8] = reinterpret_cast<void *>(&FLotGetName);
    gLotVT[19] = reinterpret_cast<void *>(&FLotGetBaseName);
    gLotVT[32] = reinterpret_cast<void *>(&FLotGetType);
    gLotVT[40] = reinterpret_cast<void *>(&FLotRemoveConnFirst);
    gLotVT[42] = reinterpret_cast<void *>(&FLotGetConnCount);
    gLotVT[43] = reinterpret_cast<void *>(&FLotGetConn0);

    fill(gBaseLotVT, 44);
    gBaseLotVT[8] = reinterpret_cast<void *>(&FBaseGetLotType);

    fill(gWinVT, 64);
    gWinVT[17] = reinterpret_cast<void *>(&FWinSetCursor);
    gWinVT[18] = reinterpret_cast<void *>(&FWinSetCursorPrio);
    gWinVT[36] = reinterpret_cast<void *>(&FWinAddTooltip);
    gWinVT[37] = reinterpret_cast<void *>(&FWinRemTooltips);

    fill(gMsgSrvVT, 12);
    gMsgSrvVT[4] = reinterpret_cast<void *>(&FMsgSrvPost);

    fill(gMsgVT, 40);
    gMsgVT[4] = reinterpret_cast<void *>(&FMsgGetType);

    fill(gStateSvcVT, 44);
    gStateSvcVT[40] = reinterpret_cast<void *>(&FStateGetTerrainFx);

    fill(gFamilyMgrVT, 16);
    gFamilyMgrVT[10] = reinterpret_cast<void *>(&FFamMgrByLot);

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
    gUISvc2VT[13] = reinterpret_cast<void *>(&FUISvc2GetPicker);
    gUISvc2VT[19] = reinterpret_cast<void *>(&FUISvc2GetSub);

    fill(gUISubVT, 8);
    gUISubVT[4] = reinterpret_cast<void *>(&FUISubRefresh);

    fill(gPickerVT, 8);
    gPickerVT[4] = reinterpret_cast<void *>(&FPickerPick);
    gPickerVT[5] = reinterpret_cast<void *>(&FPickerDismiss);

    fill(gFwVT, 8);
    gFwVT[5] = reinterpret_cast<void *>(&FFwGetSysSvc);

    fill(gPersistVT, 40);
    gPersistVT[11] = reinterpret_cast<void *>(&FPersistGetGroup);
    gPersistVT[36] = reinterpret_cast<void *>(&FPersistListKeys);

    fill(gResMgrVT, 16);
    gResMgrVT[3] = reinterpret_cast<void *>(&FResMgrLoad);

    fill(gResBufVT, 8);
    gResBufVT[4] = reinterpret_cast<void *>(&FResBufQuery);

    fill(gIconVT, 4);

    fill(gOccVT, 20);
    gOccVT[12] = reinterpret_cast<void *>(&FOccGetProduct);

    for (size_t i = 0; i < 16; ++i) gProdMainVT[i] = nullptr;
    for (size_t i = 0; i < 8; ++i) { gProdUnkVT[i] = nullptr; gProdIdVT[i] = nullptr; }
    for (size_t i = 0; i < 36; ++i) gProdMatVT[i] = nullptr;
    gProdUnkVT[1] = reinterpret_cast<void *>(&FProdAddRef);
    gProdUnkVT[2] = reinterpret_cast<void *>(&FProdRelease);
    gProdMatVT[18] = reinterpret_cast<void *>(&FProdMatGetName);
    gProdMatVT[23] = reinterpret_cast<void *>(&FProdMatIsSelectable);
    gProdIdVT[2] = reinterpret_cast<void *>(&FProdIdGetKey);
}

// Scoped environment installing fake globals, option mask, and highlight strings on both sides.
struct ScopedEnv {
    difftest::Context &mCtx;
    void *savedGlobals = nullptr;
    void *savedMsgSrv = nullptr;
    void *savedStateSvc = nullptr;
    void *savedFw = nullptr;
    void *savedToolbar = nullptr;
    void *savedUIMgr = nullptr;
    void *savedResMgr = nullptr;
    uint32_t savedOptMask = 0;
    uint32_t savedHostOptMask = 0;
    uint8_t savedStrs[0x80]{};
    svcfx::AllocatorScope allocScope;

    explicit ScopedEnv(difftest::Context &ctx) : mCtx(ctx)
    {
        InitVTables();
        gEvents.reserve(2048);
        gRefEvents.reserve(256);
        gStrEvents.reserve(128);
        savedGlobals = *ctx.image.At<void *>(0x10cc288);
        savedMsgSrv = *ctx.image.At<void *>(0x10f519c);
        savedStateSvc = *ctx.image.At<void *>(0x10cc458);
        savedFw = *ctx.image.At<void *>(0x10c9378);
        savedToolbar = *ctx.image.At<void *>(0x10cc28c);
        savedUIMgr = *ctx.image.At<void *>(0x10cc2a0);
        savedResMgr = *ctx.image.At<void *>(0x10f51a8);
        savedOptMask = *ctx.image.At<uint32_t>(0x10faf94);
        savedHostOptMask = ts2_rva_10faf94;
        std::memcpy(savedStrs, ctx.image.At<void>(0x10dcbc0), sizeof(savedStrs));

        new (ctx.image.At<cRZString>(0x10dcbc0)) cRZString("ResidentialLotHighlight");
        new (ctx.image.At<cRZString>(0x10dcbe0)) cRZString("CommunityLotHighlight");
        new (ctx.image.At<cRZString>(0x10dcc00)) cRZString("DormLotHighlight");
        new (ctx.image.At<cRZString>(0x10dcc20)) cRZString("NotOKLotHighlight");

        SyncPointers();
    }

    void SyncPointers()
    {
        *mCtx.image.At<void *>(0x10cc288) = &gGlobalsObj;
        *mCtx.image.At<void *>(0x10f519c) = &gMsgSrvObj;
        *mCtx.image.At<void *>(0x10cc458) = &gStateSvcObj;
        *mCtx.image.At<void *>(0x10c9378) = &gFwObj;
        *mCtx.image.At<void *>(0x10cc28c) = gToolbarNull ? nullptr : &gToolbarObj;
        *mCtx.image.At<void *>(0x10cc2a0) = gUISvcMgrNull ? nullptr : &gUISvcMgrObj;
        *mCtx.image.At<void *>(0x10f51a8) = &gResMgrObj;
        *mCtx.image.At<uint32_t>(0x10faf94) = gOptionMask;
        ts2_rva_10faf94 = gOptionMask;
    }

    ~ScopedEnv()
    {
        mCtx.image.At<cRZString>(0x10dcc20)->~cRZString();
        mCtx.image.At<cRZString>(0x10dcc00)->~cRZString();
        mCtx.image.At<cRZString>(0x10dcbe0)->~cRZString();
        mCtx.image.At<cRZString>(0x10dcbc0)->~cRZString();
        std::memcpy(mCtx.image.At<void>(0x10dcbc0), savedStrs, sizeof(savedStrs));

        *mCtx.image.At<void *>(0x10cc288) = savedGlobals;
        *mCtx.image.At<void *>(0x10f519c) = savedMsgSrv;
        *mCtx.image.At<void *>(0x10cc458) = savedStateSvc;
        *mCtx.image.At<void *>(0x10c9378) = savedFw;
        *mCtx.image.At<void *>(0x10cc28c) = savedToolbar;
        *mCtx.image.At<void *>(0x10cc2a0) = savedUIMgr;
        *mCtx.image.At<void *>(0x10f51a8) = savedResMgr;
        *mCtx.image.At<uint32_t>(0x10faf94) = savedOptMask;
        ts2_rva_10faf94 = savedHostOptMask;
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

template <class T> struct ScopedVTPatch {
    difftest::Context &mCtx;
    void *mSaved[38]{};
    void **mOurVt = nullptr;
    uint32_t mGameVt = 0;
    ScopedVTPatch(difftest::Context &ctx, uint32_t gameVt, const T &probe) : mCtx(ctx), mGameVt(gameVt)
    {
        std::memcpy(&mOurVt, &probe, sizeof(mOurVt));
        std::memcpy(mSaved, mOurVt, sizeof(mSaved));
    }
    void Patch(int slot, void *fn)
    {
        mCtx.image.WriteDword(mGameVt + static_cast<uint32_t>(slot) * 4u, reinterpret_cast<uint32_t>(fn));
        mOurVt[slot] = fn;
    }
    ~ScopedVTPatch()
    {
        std::memcpy(mOurVt, mSaved, sizeof(mSaved));
    }
};

// Keep a temporary writable copy of a game vtable for patched self-dispatch calls.
template <class T> struct ScopedTempVTable {
    void *mGameCopy[38]{};
    void *mOurCopy[38]{};
    ScopedTempVTable(difftest::Context &ctx, uint32_t gameVt, const T &probe)
    {
        std::memcpy(mGameCopy, ctx.image.At<void>(gameVt), sizeof(mGameCopy));
        void **ourVt = nullptr;
        std::memcpy(&ourVt, &probe, sizeof(ourVt));
        std::memcpy(mOurCopy, ourVt, sizeof(mOurCopy));
    }
    void Patch(int slot, void *fn)
    {
        mGameCopy[slot] = fn;
        mOurCopy[slot] = fn;
    }
    void Install(T *obj, bool isOrig)
    {
        void *vt = isOrig ? mGameCopy : mOurCopy;
        std::memcpy(obj, &vt, sizeof(vt));
    }
};

} // namespace

// ---- cTSUserToolEvictFamily tests -------------------------------------------------------------------------------

DIFF_TEST(EvictFamily_LifetimeAndFactory, 0x689fda)
{
    ScopedEnv env(ctx);
    using FactoryFn = cTSUserToolEvictFamily *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    auto origFactory = ctx.Original<FactoryFn>(0x68a803);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x68a08b);

    for (int origBuild = 0; origBuild < 2; ++origBuild) {
        for (int origDestroy = 0; origDestroy < 2; ++origDestroy) {
            ++ctx.cases;
            AllocationCounter ac;
            ResetFakes();
            cTSUserToolEvictFamily *p = origBuild ? origFactory() : cTSUserToolEvictFamily::Create();
            if (!p) { ctx.Fail("EvictFamily factory null"); continue; }
            if (origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Original, cTSUserToolEvictFamily::kVTable))
                ctx.Fail("EvictFamily orig vtable mismatch");
            if (!origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Ours, cTSUserToolEvictFamily::kVTable))
                ctx.Fail("EvictFamily our vtable mismatch");
            if (p->mHoveredLotId != 0 || p->mCanceled || p->mIsUniversity ||
                p->mEvictNeighborhood != nullptr || p->mEvictFamilyManager != nullptr || p->mApartmentPicker != nullptr)
                ctx.Fail("EvictFamily initial fields mismatch");
            if (origDestroy) origDelDtor(p, 1);
            else delete p;
            if (ac.Blocks() != 0) ctx.Fail("EvictFamily lifetime alloc leak");
        }
    }
    // Verify dtor releases +0x88, +0x84, +0x80 in exact order and adapter flags=0/1 work.
    {
        ++ctx.cases;
        alignas(cTSUserToolEvictFamily) uint8_t bOrig[sizeof(cTSUserToolEvictFamily)];
        alignas(cTSUserToolEvictFamily) uint8_t bOurs[sizeof(cTSUserToolEvictFamily)];
        ctx.Original<void(__thiscall *)(void *)>(0x689fda)(bOrig);
        new (bOurs) cTSUserToolEvictFamily();
        auto *pOrig = reinterpret_cast<cTSUserToolEvictFamily *>(bOrig);
        auto *pOurs = reinterpret_cast<cTSUserToolEvictFamily *>(bOurs);
        pOrig->mEvictNeighborhood = pOurs->mEvictNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
        pOrig->mEvictFamilyManager = pOurs->mEvictFamilyManager = reinterpret_cast<cITSFamilyManager *>(&gFamilyMgrObj);
        pOrig->mApartmentPicker = pOurs->mApartmentPicker = reinterpret_cast<cIGZUnknown *>(&gPickerObj);

        ResetFakes();
        ctx.Original<void(__thiscall *)(void *)>(0x68a020)(pOrig);
        const auto refsOrig = gRefEvents;
        ResetFakes();
        cTSUserToolEvictFamilyAdapters::DeletingDestructor(pOurs, nullptr, 0);
        if (refsOrig != gRefEvents) ctx.Fail("EvictFamily dtor release order mismatch");

        AllocationCounter ac;
        cTSUserToolEvictFamily *p = cTSUserToolEvictFamily::Create();
        cTSUserToolEvictFamilyAdapters::DeletingDestructor(p, nullptr, 1);
        if (ac.Blocks() != 0) ctx.Fail("EvictFamily adapter deleting dtor leak");
    }
}

DIFF_TEST(EvictFamily_SlotsAndHelpers, 0x68a971)
{
    ScopedEnv env(ctx);
    shape::StandIn strStand(0x1d0e90u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);
    shape::StandIn freeStand(0x197100u, &FreeThroughAllocatorService, &StandFreeService);
    const cTSUserToolEvictFamily probe;
    ScopedTempVTable<cTSUserToolEvictFamily> vt(ctx, cTSUserToolEvictFamily::kVTable, probe);
    vt.Patch(23, reinterpret_cast<void *>(&FSelfPickLot));
    vt.Patch(24, reinterpret_cast<void *>(&FSelfPickLotName));
    vt.Patch(35, reinterpret_cast<void *>(&FSelfAddHL));
    vt.Patch(36, reinterpret_cast<void *>(&FSelfRemHL));

    auto cmpTool = [&](const char *label, auto &&fn) {
        ctx.Mark(label);
        ++ctx.cases;
        alignas(cTSUserToolEvictFamily) uint8_t bOrig[sizeof(cTSUserToolEvictFamily)];
        alignas(cTSUserToolEvictFamily) uint8_t bOurs[sizeof(cTSUserToolEvictFamily)];
        auto *orig = reinterpret_cast<cTSUserToolEvictFamily *>(bOrig);
        auto *ours = new (bOurs) cTSUserToolEvictFamily();
        ctx.Original<void(__thiscall *)(void *)>(0x689fda)(orig);

        ResetFakes();
        const Snapshot a = fn(orig, true);
        ResetFakes();
        const Snapshot b = fn(ours, false);
        if (!(a == b)) ctx.Fail("EvictFamily mismatch [%s]", label);

        // Clean fields so dtor doesn't double-release static fakes into unrelated state.
        orig->mSceneGraphWin = ours->mSceneGraphWin = nullptr;
        orig->mNeighborhood = ours->mNeighborhood = nullptr;
        orig->mTerrain = ours->mTerrain = nullptr;
        orig->mSGNHoodTerrain = ours->mSGNHoodTerrain = nullptr;
        orig->mEvictNeighborhood = ours->mEvictNeighborhood = nullptr;
        orig->mEvictFamilyManager = ours->mEvictFamilyManager = nullptr;
        orig->mApartmentPicker = ours->mApartmentPicker = nullptr;
        ctx.Original<void(__thiscall *)(void *)>(0x68a020)(orig);
        ours->~cTSUserToolEvictFamily();
    };

    // vf4 (Init): null gsc, null hoodInfo, non-univ kind=1, univ kind=2
    for (int m = 0; m < 4; ++m) {
        cmpTool("vf4", [&, m](cTSUserToolEvictFamily *t, bool isOrig) {
            gGscNull = (m == 0);
            gHoodInfoNull = (m == 1);
            gHoodKind = (m == 3) ? 2u : 1u;
            env.SyncPointers();
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x68a971)(t, 0x77u)
                                      : t->Init(0x77u);
            gEvents.push_back({200, t->mIsUniversity ? 1u : 0u,
                               t->mEvictNeighborhood ? 1u : 0u, t->mEvictFamilyManager ? 1u : 0u});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf5 (Shutdown): no win/no picker, with win/with picker
    for (int m = 0; m < 2; ++m) {
        cmpTool("vf5", [&, m](cTSUserToolEvictFamily *t, bool isOrig) {
            t->mSceneGraphWin = (m == 1) ? reinterpret_cast<cITSWinSceneGraph *>(&gWinObj) : nullptr;
            t->mEvictFamilyManager = reinterpret_cast<cITSFamilyManager *>(&gFamilyMgrObj);
            t->mApartmentPicker = (m == 1) ? reinterpret_cast<cIGZUnknown *>(&gPickerObj) : nullptr;
            t->mInitialized = false;
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x68abbc)(t)
                                      : t->Shutdown();
            gEvents.push_back({201, t->mEvictFamilyManager ? 1u : 0u, t->mApartmentPicker ? 1u : 0u});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf10 (0x68a9f1) & folded vf14 (0x6865bc): wrong msg, cancel w/o picker, cancel w/ picker
    for (int m = 0; m < 3; ++m) {
        cmpTool("vf10_14", [&, m](cTSUserToolEvictFamily *t, bool isOrig) {
            gMsgTypeIn = (m == 0) ? 0x11112222u : 0x8ca297e2u;
            t->mCanceled = false;
            t->mApartmentPicker = (m == 2) ? reinterpret_cast<cIGZUnknown *>(&gPickerObj) : nullptr;
            TaggedFake msg{gMsgVT, 1};
            AllocationCounter ac;
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x68a9f1)(t, reinterpret_cast<uint32_t>(&msg), 0) & 0xffu)
                                      : (t->UnidentifiedSlot10(reinterpret_cast<uint32_t>(&msg), 0) & 0xffu);
            const uint32_t f14 = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6865bc)(t) : t->UnidentifiedSlot14();
            gEvents.push_back({202, f14});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        });
    }

    // vf15 (0x68a838)
    cmpTool("vf15", [&](cTSUserToolEvictFamily *t, bool isOrig) {
        const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x68a838)(t) : t->UnidentifiedSlot15();
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // GetLotHighlightStyle (0x68a83e): null hood, apt conn==0, apt conn>0, fam==null, fam biz!=home,
    // valid res (0), valid comm (1), valid dorm (2), valid second GetLot null
    for (int m = 0; m < 9; ++m) {
        cmpTool("highlight", [&, m](cTSUserToolEvictFamily *t, bool isOrig) {
            t->mEvictFamilyManager = reinterpret_cast<cITSFamilyManager *>(&gFamilyMgrObj);
            gHoodNull = (m == 0);
            gLotTypeA = (m == 1 || m == 2) ? 8u : 0u;
            gLotConnCountA = (m == 2) ? 1 : 0;
            gFamilyNullA = (m == 3);
            gFamHomeLot = 10;
            gFamBizLot = (m == 4) ? 30 : 10;
            gBaseLotTypeA = (m == 6) ? 1u : ((m == 7) ? 2u : 0u);
            gSecondGetLotNull = (m == 8);
            cRZString out("stale");
            const bool ok = isOrig ? ctx.Original<bool(__thiscall *)(void *, int32_t, cRZString *)>(0x68a83e)(t, 10, &out)
                                   : t->GetLotHighlightStyle(10, &out);
            gStrEvents.emplace_back(out.mString);
            return Snapshot{ok ? 1u : 0u, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf17 (0x68aab1): event 3 (same lot, lot 0, valid lot univ/non-univ), event 4 (pick miss, pick hit), event 9
    for (int m = 0; m < 7; ++m) {
        cmpTool("vf17", [&, m](cTSUserToolEvictFamily *t, bool isOrig) {
            vt.Install(t, isOrig);
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mEvictNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            t->mEvictFamilyManager = reinterpret_cast<cITSFamilyManager *>(&gFamilyMgrObj);
            t->mIsUniversity = (m == 3);
            t->mHoveredLotId = (m == 0) ? 10 : 99;
            gPickLotOk = (m != 4);
            gPickLotId = (m == 1) ? 0 : 10;
            gLotAMissing = (m == 5); // keep click test fast and focused on dispatch
            gBaseLotTypeA = 1;
            const uint32_t ev = (m < 4) ? 3u : ((m < 6) ? 4u : 9u);
            const int32_t pos[2] = {33, 44};
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(0x68aab1)(t, 0, ev, pos) & 0xffu)
                                      : (t->OnMouseEventInternal(0, ev, pos) & 0xffu);
            gEvents.push_back({203, static_cast<uint32_t>(t->mHoveredLotId)});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }
}

DIFF_TEST(EvictFamily_ConfirmAndEvictFamily, 0x68a0ad)
{
    ScopedEnv env(ctx);
    shape::StandIn strStand(0x1d0e90u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);
    shape::StandIn freeStand(0x197100u, &FreeThroughAllocatorService, &StandFreeService);

    // 18 cases covering every branch in 0x68a0ad:
    //  0: lot null
    //  1: no family, non-apt lot
    //  2: no family, apt conn==0
    //  3: no family, apt conn==1, unit lot missing
    //  4: no family, apt conn==1, unit family missing
    //  5: no family, apt conn==1, confirm YES -> RemoveConnectionByFirst + msg 0xe3 + refresh(8)
    //  6: no family, apt conn==2, picker returns 0
    //  7: no family, apt conn==2, picker returns 20, unit lot missing
    //  8: no family, apt conn==2, picker returns 20, unit family missing
    //  9: no family, apt conn==2, picker returns 20, confirm YES
    // 10: EXPi blocked (non-univ, opt6=0, alloc block freed)
    // 11: EXPi blocked (univ, toolbar null)
    // 12: business lot != home, biz lot found (non-univ, opt6=1)
    // 13: business lot != home, biz lot null
    // 14: no persist, greek lot (type 3), confirm NO
    // 15: no persist, normal lot, non-univ, confirm NO (icon load fail)
    // 16: no persist, normal lot, univ, confirm YES
    // 17: persist present, no EXPi, home==biz, confirm YES
    for (int m = 0; m < 18; ++m) {
        char markBuf[32];
        std::snprintf(markBuf, sizeof(markBuf), "evict_m%d", m);
        ctx.Mark(markBuf);
        ++ctx.cases;
        auto run = [&](bool isOrig) {
            alignas(cTSUserToolEvictFamily) uint8_t buf[sizeof(cTSUserToolEvictFamily)];
            auto *t = reinterpret_cast<cTSUserToolEvictFamily *>(buf);
            if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x689fda)(t);
            else new (buf) cTSUserToolEvictFamily();

            t->mEvictNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
            t->mEvictFamilyManager = reinterpret_cast<cITSFamilyManager *>(&gFamilyMgrObj);

            ResetFakes();
            gLotAMissing = (m == 0);
            gFamilyNullA = (m >= 1 && m <= 9);
            gLotTypeA = (m >= 2 && m <= 9) ? 8u : ((m == 14) ? 3u : 0u);
            gLotConnCountA = (m >= 3 && m <= 5) ? 1 : ((m >= 6 && m <= 9) ? 2 : 0);
            gLotAptUnitMissing = (m == 3 || m == 7);
            gFamilyNullUnit = (m == 4 || m == 8);
            gPickerReturn = (m == 6) ? 0 : 20;
            gPersistNull = (m >= 14 && m <= 16);
            gHasExpi = (m == 10 || m == 11);
            gExpiAllocBlock = (m == 10);
            gToolbarNull = (m == 11);
            t->mIsUniversity = (m == 11 || m == 16);
            gOptionMask = (m == 12) ? 0x1040u : 0x1000u;
            gFamHomeLot = 10;
            gFamBizLot = (m == 12 || m == 13) ? 30 : 10;
            gBizLotNull = (m == 13);
            gResLoadOk = (m != 15);
            gDialogReturn = (m == 5 || m == 9 || m == 16 || m == 17) ? 0x5301814cu : 0u;
            env.SyncPointers();

            AllocationCounter ac;
            if (isOrig) ctx.Original<void(__thiscall *)(void *, int32_t)>(0x68a0ad)(t, 10);
            else t->ConfirmAndEvictFamily(10);
            const Snapshot snap{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};

            t->mEvictNeighborhood = nullptr;
            t->mEvictFamilyManager = nullptr;
            t->mApartmentPicker = nullptr;
            if (isOrig) ctx.Original<void(__thiscall *)(void *)>(0x68a020)(t);
            else t->~cTSUserToolEvictFamily();
            return snap;
        };
        const Snapshot sO = run(true);
        const Snapshot sU = run(false);
        if (!(sO == sU)) {
            ctx.Fail("ConfirmAndEvictFamily mismatch mode=%d ev=%zu/%zu ref=%zu/%zu str=%zu/%zu alloc=%d/%d",
                     m, sO.events.size(), sU.events.size(), sO.refs.size(), sU.refs.size(),
                     sO.strs.size(), sU.strs.size(), sO.allocDelta, sU.allocDelta);
        }
    }
}

// ---- cTSUserToolNHoodEyedropper tests ---------------------------------------------------------------------------

DIFF_TEST(NHoodEyedropper_LifetimeAndFactory, 0x6c0638)
{
    ScopedEnv env(ctx);
    using FactoryFn = cTSUserToolNHoodEyedropper *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    auto origFactory = ctx.Original<FactoryFn>(0x6c083e);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x6c06c7);

    for (int origBuild = 0; origBuild < 2; ++origBuild) {
        for (int origDestroy = 0; origDestroy < 2; ++origDestroy) {
            ++ctx.cases;
            AllocationCounter ac;
            ResetFakes();
            cTSUserToolNHoodEyedropper *p = origBuild ? origFactory() : cTSUserToolNHoodEyedropper::Create();
            if (!p) { ctx.Fail("NHoodEyedropper factory null"); continue; }
            if (origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Original, cTSUserToolNHoodEyedropper::kVTable))
                ctx.Fail("NHoodEyedropper orig vtable mismatch");
            if (!origBuild && !vtpair::IsTableOf(vtpair::WordAt(p), vtpair::Side::Ours, cTSUserToolNHoodEyedropper::kVTable))
                ctx.Fail("NHoodEyedropper our vtable mismatch");
            if (p->mActive || p->mHasTarget || !p->mShowTooltip || p->mMouseDown ||
                p->mTargetOccupant != nullptr || p->mEyedropperTerrain != nullptr)
                ctx.Fail("NHoodEyedropper initial fields mismatch");
            if (origDestroy) origDelDtor(p, 1);
            else delete p;
            if (ac.Blocks() != 0) ctx.Fail("NHoodEyedropper lifetime alloc leak");
        }
    }
    // Verify dtor releases +0x80 BEFORE +0x7c and adapter flags=0/1 work.
    {
        ++ctx.cases;
        alignas(cTSUserToolNHoodEyedropper) uint8_t bOrig[sizeof(cTSUserToolNHoodEyedropper)];
        alignas(cTSUserToolNHoodEyedropper) uint8_t bOurs[sizeof(cTSUserToolNHoodEyedropper)];
        ctx.Original<void(__thiscall *)(void *)>(0x6c0638)(bOrig);
        new (bOurs) cTSUserToolNHoodEyedropper();
        auto *pOrig = reinterpret_cast<cTSUserToolNHoodEyedropper *>(bOrig);
        auto *pOurs = reinterpret_cast<cTSUserToolNHoodEyedropper *>(bOurs);
        pOrig->mTargetOccupant = pOurs->mTargetOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccA);
        pOrig->mEyedropperTerrain = pOurs->mEyedropperTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);

        ResetFakes();
        ctx.Original<void(__thiscall *)(void *)>(0x6c0675)(pOrig);
        const auto refsOrig = gRefEvents;
        ResetFakes();
        cTSUserToolNHoodEyedropperAdapters::DeletingDestructor(pOurs, nullptr, 0);
        if (refsOrig != gRefEvents) ctx.Fail("NHoodEyedropper dtor release order mismatch");

        AllocationCounter ac;
        cTSUserToolNHoodEyedropper *p = cTSUserToolNHoodEyedropper::Create();
        cTSUserToolNHoodEyedropperAdapters::DeletingDestructor(p, nullptr, 1);
        if (ac.Blocks() != 0) ctx.Fail("NHoodEyedropper adapter deleting dtor leak");
    }
}

DIFF_TEST(NHoodEyedropper_SlotsAndHelpers, 0x6c0879)
{
    ScopedEnv env(ctx);
    const cTSUserToolNHoodEyedropper probe;
    ScopedTempVTable<cTSUserToolNHoodEyedropper> vt(ctx, cTSUserToolNHoodEyedropper::kVTable, probe);
    vt.Patch(25, reinterpret_cast<void *>(&FSelfPickOcc));
    vt.Patch(28, reinterpret_cast<void *>(&FSelfPickGround));

    auto cmpTool = [&](const char *label, auto &&fn) {
        ctx.Mark(label);
        ++ctx.cases;
        alignas(cTSUserToolNHoodEyedropper) uint8_t bOrig[sizeof(cTSUserToolNHoodEyedropper)];
        alignas(cTSUserToolNHoodEyedropper) uint8_t bOurs[sizeof(cTSUserToolNHoodEyedropper)];
        auto *orig = reinterpret_cast<cTSUserToolNHoodEyedropper *>(bOrig);
        auto *ours = new (bOurs) cTSUserToolNHoodEyedropper();
        ctx.Original<void(__thiscall *)(void *)>(0x6c0638)(orig);

        ResetFakes();
        const Snapshot a = fn(orig, true);
        ResetFakes();
        const Snapshot b = fn(ours, false);
        if (!(a == b)) ctx.Fail("NHoodEyedropper mismatch [%s]", label);

        orig->mSceneGraphWin = ours->mSceneGraphWin = nullptr;
        orig->mNeighborhood = ours->mNeighborhood = nullptr;
        orig->mTerrain = ours->mTerrain = nullptr;
        orig->mSGNHoodTerrain = ours->mSGNHoodTerrain = nullptr;
        orig->mTargetOccupant = ours->mTargetOccupant = nullptr;
        orig->mEyedropperTerrain = ours->mEyedropperTerrain = nullptr;
        ctx.Original<void(__thiscall *)(void *)>(0x6c0675)(orig);
        ours->~cTSUserToolNHoodEyedropper();
    };

    // vf4 (Init)
    cmpTool("vf4", [&](cTSUserToolNHoodEyedropper *t, bool isOrig) {
        t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
        t->mMouseDown = true;
        const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6c0879)(t, 0x42u)
                                  : t->Init(0x42u);
        gEvents.push_back({200, t->mActive ? 1u : 0u, t->mMouseDown ? 1u : 0u,
                           t->mEyedropperTerrain ? 1u : 0u});
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // vf5 (Shutdown): inactive and active with target
    for (int active = 0; active < 2; ++active) {
        cmpTool("vf5", [&, active](cTSUserToolNHoodEyedropper *t, bool isOrig) {
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mActive = (active != 0);
            t->mHasTarget = (active != 0);
            t->mTargetOccupant = (active != 0) ? reinterpret_cast<cITSNHoodOccupant *>(&gOccA) : nullptr;
            t->mEyedropperTerrain = (active != 0) ? reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj) : nullptr;
            t->mInitialized = false;
            const uint32_t r = isOrig ? ctx.Original<bool(__thiscall *)(void *)>(0x6c0afc)(t)
                                      : t->Shutdown();
            gEvents.push_back({201, t->mActive ? 1u : 0u, t->mHasTarget ? 1u : 0u,
                               t->mTargetOccupant ? 1u : 0u, t->mEyedropperTerrain ? 1u : 0u});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
        });
    }

    // vf10 (0x6c08b4): non-cancel msg, cancel msg (via CancelTool 0x6c06e9)
    for (uint32_t mt : {0x11112222u, 0x8ca297e2u}) {
        cmpTool("vf10", [&, mt](cTSUserToolNHoodEyedropper *t, bool isOrig) {
            gMsgTypeIn = mt;
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mHasTarget = true;
            t->mTargetOccupant = reinterpret_cast<cITSNHoodOccupant *>(&gOccA);
            TaggedFake msg{gMsgVT, 1};
            AllocationCounter ac;
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x6c08b4)(t, reinterpret_cast<uint32_t>(&msg), 0) & 0xffu)
                                      : (t->UnidentifiedSlot10(reinterpret_cast<uint32_t>(&msg), 0) & 0xffu);
            gEvents.push_back({202, t->mHasTarget ? 1u : 0u, t->mTargetOccupant ? 1u : 0u});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        });
    }

    // vf15 (0x6c0873)
    cmpTool("vf15", [&](cTSUserToolNHoodEyedropper *t, bool isOrig) {
        const uint32_t r = isOrig ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x6c0873)(t) : t->UnidentifiedSlot15();
        return Snapshot{r, gEvents, gRefEvents, gStrEvents, 0};
    });

    // UnhighlightTarget (0x6c079e) & HighlightTarget (0x6c0a48): no target, null occupant, valid
    for (int m = 0; m < 3; ++m) {
        cmpTool("hl_unhl", [&, m](cTSUserToolNHoodEyedropper *t, bool isOrig) {
            t->mHasTarget = (m != 0);
            t->mTargetOccupant = (m == 2) ? reinterpret_cast<cITSNHoodOccupant *>(&gOccA) : nullptr;
            AllocationCounter ac;
            if (isOrig) {
                ctx.Original<void(__thiscall *)(void *)>(0x6c0a48)(t);
                ctx.Original<void(__thiscall *)(void *)>(0x6c079e)(t);
            } else {
                t->HighlightTarget();
                t->UnhighlightTarget();
            }
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        });
    }

    // UpdateTarget (0x6c0b3e):
    //  0: pick ground miss
    //  1: pick occ miss, tooltip on
    //  2: pick occ hit, product null
    //  3: pick occ hit, product not selectable
    //  4: pick occ hit, selectable, same occupant, tooltip on, empty name
    //  5: pick occ hit, selectable, new occupant, tooltip on, non-empty name
    //  6: pick occ hit, selectable, tooltip off
    for (int m = 0; m < 7; ++m) {
        cmpTool("update_target", [&, m](cTSUserToolNHoodEyedropper *t, bool isOrig) {
            vt.Install(t, isOrig);
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mEyedropperTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
            t->mShowTooltip = (m != 6);
            t->mHasTarget = (m == 4);
            t->mTargetOccupant = (m == 4) ? reinterpret_cast<cITSNHoodOccupant *>(&gOccA)
                                          : reinterpret_cast<cITSNHoodOccupant *>(&gOccB);
            gPickGroundOk = (m != 0);
            gPickOccOk = (m >= 2);
            gOccProdNull = (m == 2);
            gProdSelectable = (m != 3);
            gProdDisplayName = (m == 4) ? "" : "PineTree";
            gPickedOcc = &gOccA;
            const int32_t pos[2] = {15, 25};
            AllocationCounter ac;
            if (isOrig) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x6c0b3e)(t, pos);
            else t->UpdateTarget(pos);
            gEvents.push_back({203, t->mHasTarget ? 1u : 0u,
                               t->mTargetOccupant ? reinterpret_cast<TaggedFake *>(t->mTargetOccupant)->tag : 0u});
            return Snapshot{0, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        });
    }

    // vf17 (0x6c08d8): event 3 (move: miss/!down, hit/down, hit/!down), event 4 (down),
    // event 5 (up null prod 1st / up miss / up null prod 2nd / up valid prod), event 9
    for (int m = 0; m < 9; ++m) {
        cmpTool("vf17", [&, m](cTSUserToolNHoodEyedropper *t, bool isOrig) {
            vt.Install(t, isOrig);
            t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
            t->mEyedropperTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
            t->mMouseDown = (m == 1);
            t->mShowTooltip = false;
            gPickGroundOk = (m != 4);
            gPickOccOk = (m != 0 && m != 4);
            gOccProdNull = (m == 3);
            gOccProdNullOnSecond = (m == 6);
            gProdSelectable = true;
            gProdKey = 0xabcdef01u;
            const uint32_t ev = (m < 2 || m == 7) ? 3u : ((m == 2) ? 4u : ((m == 5) ? 9u : 5u));
            const int32_t pos[2] = {20, 30};
            AllocationCounter ac;
            const uint32_t r = isOrig ? (ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *)>(0x6c08d8)(t, 0, ev, pos) & 0xffu)
                                      : (t->OnMouseEventInternal(0, ev, pos) & 0xffu);
            gEvents.push_back({204, t->mHasTarget ? 1u : 0u, t->mMouseDown ? 1u : 0u});
            return Snapshot{r, gEvents, gRefEvents, gStrEvents, static_cast<int32_t>(ac.Blocks())};
        });
    }
}
