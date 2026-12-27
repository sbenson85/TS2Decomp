// Differential tests for the build/buy-mode user tools (src/ts/UserTools.h):
//   - cTSUserToolBase (vtable 0xdfde3c, 38 slots, 0x1c bytes) — full standalone-shape class
//   - cTSUserToolOneButton (vtable 0xdfdeec, 50 slots, 0x30 bytes) — full standalone-shape class
//   - cTSUserToolBuyBuild (partial, slot 44) & cTSUserToolGroundBased (partial, slots 38/44/49/59/60/62)
//
// Each trial compares original and ours on identical state with recording fakes and vtpair-normalized object bytes.
// For cTSUserToolBase and cTSUserToolOneButton, all 4 (orig/ours ctor) x (orig/ours deleting dtor) combinations are
// tested for flags=0 and flags=1 with populated refs / std::set nodes, wrapped in AllocationCounter asserting 0 leaks.
//
// Narrowings (docs/verification.md):
//   - vf23 (0x78d916) tail-jumps to cITSWinSceneGraph::SetCursor (void) or returns early when mSceneGraphWin is null;
//     eax is untouched and ignored by callers: return value not compared.
//   - vf31/vf32 (0x78d6c3/0x78d6f0) and SetActive/OnKeyEvent/QueryInterface compare the returned bool (al).
//   - vf16 (0x78d5d4/0x78dc27) and Release (0x78d8e9) on heap copies route through the side's own deleting dtor.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts/EffectsTransform.h"
#include "ts/UserTools.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using difftest::AllocationCounter;

// ---- Vtable pair registration ----------------------------------------------------------------------------------

const void *UserToolBaseOwnVTable()
{
    static const cTSUserToolBase probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const void *UserToolOneButtonOwnVTable()
{
    static const cTSUserToolOneButton probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const void *UserToolBuyBuildOwnVTable()
{
    static const cTSUserToolBuyBuild probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const void *UserToolGroundBasedOwnVTable()
{
    static const cTSUserToolGroundBased probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kUserToolVtPairs[] = {
    {"cTSUserToolBase", cTSUserToolBase::kVTable, &UserToolBaseOwnVTable},
    {"cTSUserToolOneButton", cTSUserToolOneButton::kVTable, &UserToolOneButtonOwnVTable},
    {"cTSUserToolBuyBuild", cTSUserToolBuyBuild::kVTable, &UserToolBuyBuildOwnVTable},
    {"cTSUserToolGroundBased", cTSUserToolGroundBased::kVTable, &UserToolGroundBasedOwnVTable},
};
REGISTER_VT_PAIRS(kUserToolVtPairs);

constexpr int kTrials = 4000;
constexpr int kBaseSlots = 38;
constexpr int kOneBtnSlots = 50;
constexpr int kGroundSlots = 63;
constexpr int kDelSlots = 64;
constexpr uint32_t kBaseVTable = cTSUserToolBase::kVTable;
constexpr uint32_t kOneBtnVTable = cTSUserToolOneButton::kVTable;
constexpr uint32_t kGroundVTable = cTSUserToolGroundBased::kVTable;
constexpr uint32_t kObjSize = 0x80;
constexpr uint32_t kDelSize = 0x20;

// ---- Recording fakes -------------------------------------------------------------------------------------------

using Event = std::array<uint32_t, 8>;
enum : uint32_t {
    kDelQI = 1,
    kDelAddRef,
    kDelRelease,
    kDel15AsWin,
    kDel17,
    kDel23,
    kDel24,
    kDel25,
    kDel26,
    kDel27,
    kDel28,
    kDel31,
    kDel32,
    kDel33,
    kDel36,
    kDel37,
    kSelf17,
    kSelf18,
    kSelf19,
    kSelf25,
    kSelf26,
    kSelf38,
    kSelf42,
    kSelf43,
    kSelf44,
    kSelf45,
    kSelf46,
    kSelf47,
    kSelf48,
    kSelf49,
    kSelf57,
    kSelf59,
    kSelf60,
    kWinMgrSlot6,
    kWinWidth,
    kWinHeight,
    kWinLeft,
    kWinTop,
    kWinSetCap,
    kWinRelCap,
    kDirAddRef,
    kDirRemoveRef,
    kCommonFxMgr,
    kFxMgrCreate,
    kFxStart,
    kFxStop,
    kFxIsRunning,
    kFxUpdateFrom,
    kFxGetBlockB,
    kFxRelease,
    kStrIsEmpty,
    kKinds,
};

std::vector<Event> gEvents;
uintptr_t gBase = 0;
uint32_t gRet[kKinds];
uint32_t gFxRunning = 0;
uint32_t gFxCreateOk = 1;
uint32_t gQIOk = 1;
uint32_t gCapturedWinMgr[4];
uint32_t gCapturedWin[64];
uint32_t gCapturedFx[32];
uint32_t gCapturedFxMgr[32];
uint32_t gCapturedCommon[16];
uint32_t gCapturedDir[16];
uint32_t gCapturedStr[16];
fx::EffectsTransform gFxTransformIn{};
fx::EffectsTransform gFxTransformOut{};
bool gFxSetOut = false;

uint32_t Rel(const void *p)
{
    if (!p) return 0;
    const uintptr_t a = reinterpret_cast<uintptr_t>(p);
    if (gBase && a >= gBase && a < gBase + 0x400) return static_cast<uint32_t>(a - gBase);
    return 0xbeef0000u;
}

uint32_t __fastcall DelQI(void *self, void *, uint32_t iid, void **out)
{
    gEvents.push_back({kDelQI, Rel(self), iid});
    if (gQIOk && out) *out = self;
    return gQIOk;
}

uint32_t __fastcall DelAddRef(void *self, void *)
{
    gEvents.push_back({kDelAddRef, Rel(self)});
    return gRet[kDelAddRef];
}

uint32_t __fastcall DelRelease(void *self, void *)
{
    gEvents.push_back({kDelRelease, Rel(self)});
    return gRet[kDelRelease];
}

void *__fastcall DelSlot15AsWin(void *self, void *)
{
    gEvents.push_back({kDel15AsWin, Rel(self)});
    return gCapturedWin;
}

void __fastcall DelSlot17(void *self, void *, uint32_t a1)
{
    gEvents.push_back({kDel17, Rel(self), a1});
}

uint32_t __fastcall DelSlot23(void *self, void *, int32_t a1, int32_t a2, bool a3, float *a4, float *a5)
{
    gEvents.push_back({kDel23, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2), a3 ? 1u : 0u,
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a4)),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a5))});
    return gRet[kDel23];
}

uint32_t __fastcall DelSlot24(void *self, void *, int32_t a1, int32_t a2, float *a3)
{
    gEvents.push_back({kDel24, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a3))});
    return gRet[kDel24];
}

bool __fastcall DelSlot25(void *self, void *, int32_t a1, int32_t a2, float *a3, bool a4, bool a5)
{
    gEvents.push_back({kDel25, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a3)), a4 ? 1u : 0u, a5 ? 1u : 0u});
    return (gRet[kDel25] & 0xffu) != 0;
}

bool __fastcall DelSlot26(void *self, void *, int32_t a1, int32_t a2, int32_t a3, float *a4, bool a5)
{
    gEvents.push_back({kDel26, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2),
                       static_cast<uint32_t>(a3), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a4)),
                       a5 ? 1u : 0u});
    return (gRet[kDel26] & 0xffu) != 0;
}

bool __fastcall DelSlot27(void *self, void *, int32_t a1, int32_t a2, bool a3, bool a4, bool a5, int32_t a6,
                          float *a7, float *a8)
{
    gEvents.push_back({kDel27, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2), a3 ? 1u : 0u,
                       a4 ? 1u : 0u, a5 ? 1u : 0u, static_cast<uint32_t>(a6)});
    gEvents.push_back({kDel27 | 0x100u, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a7)),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a8))});
    return (gRet[kDel27] & 0xffu) != 0;
}

bool __fastcall DelSlot28(void *self, void *, int32_t a1, int32_t a2, void *a3, uint32_t *a4)
{
    gEvents.push_back({kDel28, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a3)),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a4))});
    return (gRet[kDel28] & 0xffu) != 0;
}

uint32_t __fastcall DelSlot31(void *self, void *, int32_t a1, int32_t a2, float *a3)
{
    gEvents.push_back({kDel31, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a3))});
    return gRet[kDel31];
}

bool __fastcall DelSlot32(void *self, void *, int32_t a1, int32_t a2, float *a3)
{
    gEvents.push_back({kDel32, Rel(self), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2),
                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a3))});
    return (gRet[kDel32] & 0xffu) != 0;
}

uint32_t __fastcall DelSlot33(void *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                              uint32_t a6, uint32_t a7, uint32_t a8)
{
    gEvents.push_back({kDel33, Rel(self), a1, a2, a3, a4, a5, a6});
    gEvents.push_back({kDel33 | 0x100u, a7, a8});
    return gRet[kDel33];
}

uint32_t __fastcall DelSlot36(void *self, void *, const float *pos, const void *text, uint32_t dur, int32_t style,
                              const char *title, uint32_t icon)
{
    uint32_t px = 0, py = 0, pz = 0;
    if (pos) {
        std::memcpy(&px, &pos[0], 4);
        std::memcpy(&py, &pos[1], 4);
        std::memcpy(&pz, &pos[2], 4);
    }
    gEvents.push_back({kDel36, px, py, pz, dur, static_cast<uint32_t>(style), title ? 1u : 0u, icon});
    (void)text;
    return gRet[kDel36];
}

void __fastcall DelSlot37(void *self, void *)
{
    gEvents.push_back({kDel37, Rel(self)});
}

uint32_t __fastcall SelfSlot17(void *self, void *, uint32_t a1, uint32_t a2, const int32_t *a3)
{
    gEvents.push_back({kSelf17, Rel(self), a1, a2, Rel(a3)});
    return gRet[kSelf17];
}

uint32_t __fastcall SelfSlot18(void *self, void *, uint32_t a1, uint32_t a2, uint32_t a3)
{
    gEvents.push_back({kSelf18, Rel(self), a1, a2, a3});
    return gRet[kSelf18];
}

void __fastcall SelfSlot19(void *self, void *, const void *text, const float *pos, uint32_t a3, int32_t a4,
                           const char *a5, uint32_t a6)
{
    uint32_t px = 0, py = 0, pz = 0;
    if (pos) {
        std::memcpy(&px, &pos[0], 4);
        std::memcpy(&py, &pos[1], 4);
        std::memcpy(&pz, &pos[2], 4);
    }
    gEvents.push_back({kSelf19, text ? 1u : 0u, px, py, pz, a3, static_cast<uint32_t>(a4), a5 ? 1u : a6});
}

float gSelf30World[3] = {1.5f, 2.5f, 3.5f};
nGZSceneGraph::cICompositionTreeNode *__fastcall SelfSlot30(void *self, void *, int32_t x, int32_t y, float *out)
{
    gEvents.push_back({kDel24, Rel(self), static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    if (gRet[kDel24] && out) {
        out[0] = gSelf30World[0];
        out[1] = gSelf30World[1];
        out[2] = gSelf30World[2];
    }
    return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(static_cast<uintptr_t>(gRet[kDel24]));
}

void __fastcall SelfSlot25(void *self, void *, const char *name, void **out)
{
    gEvents.push_back({kSelf25, name ? static_cast<uint32_t>(name[0]) : 0u});
    if (out) *out = gFxCreateOk ? gCapturedFx : nullptr;
}

void __fastcall SelfSlot26(void *self, void *, const float *pos, void *fxPtr)
{
    uint32_t px = 0, py = 0, pz = 0;
    if (pos) {
        std::memcpy(&px, &pos[0], 4);
        std::memcpy(&py, &pos[1], 4);
        std::memcpy(&pz, &pos[2], 4);
    }
    gEvents.push_back({kSelf26, px, py, pz, fxPtr ? 1u : 0u});
}

void __fastcall SelfSlot38(void *self, void *) { gEvents.push_back({kSelf38, Rel(self)}); }
void __fastcall SelfSlot42(void *self, void *, uint32_t e, const int32_t *p)
{
    gEvents.push_back({kSelf42, Rel(self), e, Rel(p)});
}
void __fastcall SelfSlot43(void *self, void *, const int32_t *p)
{
    gEvents.push_back({kSelf43, Rel(self), Rel(p)});
}
void __fastcall SelfSlot44(void *self, void *, const int32_t *p)
{
    gEvents.push_back({kSelf44, Rel(self), Rel(p)});
}
void __fastcall SelfSlot45(void *self, void *, const int32_t *p)
{
    gEvents.push_back({kSelf45, Rel(self), Rel(p)});
}
uint32_t __fastcall SelfSlot46(void *self, void *, uint32_t k)
{
    gEvents.push_back({kSelf46, Rel(self), k});
    return gRet[kSelf46];
}
uint32_t __fastcall SelfSlot47(void *self, void *, uint32_t k)
{
    gEvents.push_back({kSelf47, Rel(self), k});
    return gRet[kSelf47];
}
void __fastcall SelfSlot48(void *self, void *) { gEvents.push_back({kSelf48, Rel(self)}); }
void __fastcall SelfSlot49(void *self, void *) { gEvents.push_back({kSelf49, Rel(self)}); }
void __fastcall SelfSlot57(void *self, void *, uint32_t a1)
{
    gEvents.push_back({kSelf57, Rel(self), Rel(reinterpret_cast<void *>(a1))});
}
void __fastcall SelfSlot59(void *self, void *) { gEvents.push_back({kSelf59, Rel(self)}); }
void __fastcall SelfSlot60(void *self, void *) { gEvents.push_back({kSelf60, Rel(self)}); }

void *__fastcall WinGetWinMgr(void *, void *)
{
    gEvents.push_back({kWinMgrSlot6});
    return gCapturedWinMgr;
}
int32_t __fastcall WinGetWidth(void *, void *) { gEvents.push_back({kWinWidth}); return static_cast<int32_t>(gRet[kWinWidth]); }
int32_t __fastcall WinGetHeight(void *, void *) { gEvents.push_back({kWinHeight}); return static_cast<int32_t>(gRet[kWinHeight]); }
int32_t __fastcall WinGetLeft(void *, void *) { gEvents.push_back({kWinLeft}); return static_cast<int32_t>(gRet[kWinLeft]); }
int32_t __fastcall WinGetTop(void *, void *) { gEvents.push_back({kWinTop}); return static_cast<int32_t>(gRet[kWinTop]); }
bool __fastcall WinMgrSetCapture(void *, void *, void *w)
{
    gEvents.push_back({kWinSetCap, w == gCapturedWin ? 1u : 0u});
    return true;
}
bool __fastcall WinMgrReleaseCapture(void *, void *, void *w)
{
    gEvents.push_back({kWinRelCap, w == gCapturedWin ? 1u : 0u});
    return true;
}
uint32_t __fastcall DirAddRef(void *, void *) { gEvents.push_back({kDirAddRef}); return 1; }
uint32_t __fastcall DirRemoveRef(void *, void *) { gEvents.push_back({kDirRemoveRef}); return 1; }
void *__fastcall CommonGetFxMgr(void *, void *)
{
    gEvents.push_back({kCommonFxMgr});
    return gRet[kCommonFxMgr] ? gCapturedFxMgr : nullptr;
}
bool __fastcall FxMgrCreate(void *, void *, const char *name, void **out)
{
    gEvents.push_back({kFxMgrCreate, name ? static_cast<uint32_t>(name[0]) : 0u});
    if (gFxCreateOk && out) *out = gCapturedFx;
    return gFxCreateOk != 0;
}
uint32_t __fastcall FxRelease(void *, void *) { gEvents.push_back({kFxRelease}); return 0; }
void __fastcall FxStart(void *, void *, uint32_t how) { gEvents.push_back({kFxStart, how}); }
void __fastcall FxStop(void *, void *, uint32_t how) { gEvents.push_back({kFxStop, how}); }
bool __fastcall FxIsRunning(void *, void *) { gEvents.push_back({kFxIsRunning}); return gFxRunning != 0; }
void __fastcall FxUpdateFrom(void *, void *, const fx::EffectsTransform *xf)
{
    gEvents.push_back({kFxUpdateFrom, xf->flags, xf->pad[1], xf->pad[2]});
    gFxTransformOut = *xf;
    gFxSetOut = true;
}
fx::EffectsTransform *__fastcall FxGetBlockB(void *, void *, fx::EffectsTransform *out)
{
    gEvents.push_back({kFxGetBlockB});
    *out = gFxTransformIn;
    return out;
}
bool __fastcall StrIsEmpty(void *, void *)
{
    gEvents.push_back({kStrIsEmpty});
    return gRet[kStrIsEmpty] != 0;
}

// ---- Vtables ---------------------------------------------------------------------------------------------------

const void *gBaseVT[kBaseSlots];
const void *gOneBtnVT[kOneBtnSlots];
const void *gGroundVT[kGroundSlots];
const void *gDelVT[kDelSlots];
const void *gWinVT[64];
const void *gWinMgrVT[36];
const void *gDirVT[16];
const void *gCommonVT[8];
const void *gFxMgrVT[20];
const void *gFxVT[24];
const void *gStrVT[12];
bool gTablesReady = false;

void SetUpTables(difftest::Context &ctx)
{
    if (gTablesReady) return;
    std::memcpy(gBaseVT, ctx.image.At(kBaseVTable), sizeof(gBaseVT));
    gBaseVT[17] = reinterpret_cast<const void *>(&SelfSlot17);
    gBaseVT[18] = reinterpret_cast<const void *>(&SelfSlot18);

    std::memcpy(gOneBtnVT, ctx.image.At(kOneBtnVTable), sizeof(gOneBtnVT));
    gOneBtnVT[38] = reinterpret_cast<const void *>(&SelfSlot38);
    gOneBtnVT[42] = reinterpret_cast<const void *>(&SelfSlot42);
    gOneBtnVT[43] = reinterpret_cast<const void *>(&SelfSlot43);
    gOneBtnVT[44] = reinterpret_cast<const void *>(&SelfSlot44);
    gOneBtnVT[45] = reinterpret_cast<const void *>(&SelfSlot45);
    gOneBtnVT[46] = reinterpret_cast<const void *>(&SelfSlot46);
    gOneBtnVT[47] = reinterpret_cast<const void *>(&SelfSlot47);
    gOneBtnVT[48] = reinterpret_cast<const void *>(&SelfSlot48);
    gOneBtnVT[49] = reinterpret_cast<const void *>(&SelfSlot49);

    std::memcpy(gGroundVT, ctx.image.At(kGroundVTable), sizeof(gGroundVT));
    gGroundVT[57] = reinterpret_cast<const void *>(&SelfSlot57);
    gGroundVT[59] = reinterpret_cast<const void *>(&SelfSlot59);
    gGroundVT[60] = reinterpret_cast<const void *>(&SelfSlot60);

    std::memset(gDelVT, 0, sizeof(gDelVT));
    gDelVT[0] = reinterpret_cast<const void *>(&DelQI);
    gDelVT[1] = reinterpret_cast<const void *>(&DelAddRef);
    gDelVT[2] = reinterpret_cast<const void *>(&DelRelease);
    gDelVT[15] = reinterpret_cast<const void *>(&DelSlot15AsWin);
    gDelVT[17] = reinterpret_cast<const void *>(&DelSlot17);
    gDelVT[23] = reinterpret_cast<const void *>(&DelSlot23);
    gDelVT[24] = reinterpret_cast<const void *>(&DelSlot24);
    gDelVT[25] = reinterpret_cast<const void *>(&DelSlot25);
    gDelVT[26] = reinterpret_cast<const void *>(&DelSlot26);
    gDelVT[27] = reinterpret_cast<const void *>(&DelSlot27);
    gDelVT[28] = reinterpret_cast<const void *>(&DelSlot28);
    gDelVT[31] = reinterpret_cast<const void *>(&DelSlot31);
    gDelVT[32] = reinterpret_cast<const void *>(&DelSlot32);
    gDelVT[33] = reinterpret_cast<const void *>(&DelSlot33);
    gDelVT[36] = reinterpret_cast<const void *>(&DelSlot36);
    gDelVT[37] = reinterpret_cast<const void *>(&DelSlot37);

    std::memset(gWinVT, 0, sizeof(gWinVT));
    gWinVT[6] = reinterpret_cast<const void *>(&WinGetWinMgr);
    gWinVT[49] = reinterpret_cast<const void *>(&WinGetWidth);
    gWinVT[50] = reinterpret_cast<const void *>(&WinGetHeight);
    gWinVT[51] = reinterpret_cast<const void *>(&WinGetLeft);
    gWinVT[52] = reinterpret_cast<const void *>(&WinGetTop);
    gCapturedWin[0] = reinterpret_cast<uint32_t>(gWinVT);

    std::memset(gWinMgrVT, 0, sizeof(gWinMgrVT));
    gWinMgrVT[30] = reinterpret_cast<const void *>(&WinMgrSetCapture);
    gWinMgrVT[31] = reinterpret_cast<const void *>(&WinMgrReleaseCapture);
    gCapturedWinMgr[0] = reinterpret_cast<uint32_t>(gWinMgrVT);

    std::memset(gDirVT, 0, sizeof(gDirVT));
    gDirVT[1] = reinterpret_cast<const void *>(&DirAddRef);
    gDirVT[10] = reinterpret_cast<const void *>(&DirRemoveRef);
    gCapturedDir[0] = reinterpret_cast<uint32_t>(gDirVT);

    std::memset(gCommonVT, 0, sizeof(gCommonVT));
    gCommonVT[4] = reinterpret_cast<const void *>(&CommonGetFxMgr);
    gCapturedCommon[0] = reinterpret_cast<uint32_t>(gCommonVT);

    std::memset(gFxMgrVT, 0, sizeof(gFxMgrVT));
    gFxMgrVT[14] = reinterpret_cast<const void *>(&FxMgrCreate);
    gCapturedFxMgr[0] = reinterpret_cast<uint32_t>(gFxMgrVT);

    std::memset(gFxVT, 0, sizeof(gFxVT));
    gFxVT[2] = reinterpret_cast<const void *>(&FxRelease);
    gFxVT[3] = reinterpret_cast<const void *>(&FxStart);
    gFxVT[4] = reinterpret_cast<const void *>(&FxStop);
    gFxVT[5] = reinterpret_cast<const void *>(&FxIsRunning);
    gFxVT[10] = reinterpret_cast<const void *>(&FxUpdateFrom);
    gFxVT[19] = reinterpret_cast<const void *>(&FxGetBlockB);
    gCapturedFx[0] = reinterpret_cast<uint32_t>(gFxVT);

    std::memset(gStrVT, 0, sizeof(gStrVT));
    gStrVT[8] = reinterpret_cast<const void *>(&StrIsEmpty);
    gCapturedStr[0] = reinterpret_cast<uint32_t>(gStrVT);
    gTablesReady = true;
}

// Scoped COM director & CommonSystem global overrides.
struct FakeGlobalsScope {
    uint8_t savedDir[0x64];
    int savedGuard;
    void *savedCommon;

    FakeGlobalsScope()
    {
        std::memcpy(savedDir, GameAddress<void>(0x10c9390), sizeof(savedDir));
        savedGuard = *GameAddress<int>(0x10c93f4);
        savedCommon = *GameAddress<void *>(0x10faf64);
        *GameAddress<int>(0x10c93f4) = 1;
        std::memcpy(GameAddress<void>(0x10c9390), gCapturedDir, sizeof(void *));
        *GameAddress<void *>(0x10faf64) = gCapturedCommon;
    }
    ~FakeGlobalsScope()
    {
        std::memcpy(GameAddress<void>(0x10c9390), savedDir, sizeof(savedDir));
        *GameAddress<int>(0x10c93f4) = savedGuard;
        *GameAddress<void *>(0x10faf64) = savedCommon;
    }
};

// ---- Sides -----------------------------------------------------------------------------------------------------

struct Side {
    uint8_t front[16];
    uint8_t object[kObjSize];
    uint8_t delegate[kDelSize];
    uint8_t scratch[8];
    uint8_t back[16];
};

void StoreWord(uint8_t *at, uintptr_t v) { std::memcpy(at, &v, sizeof(v)); }
uintptr_t LoadWord(const uint8_t *at)
{
    uintptr_t v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

void FillRandom(Side &s, std::mt19937 &rng)
{
    uint8_t *p = reinterpret_cast<uint8_t *>(&s);
    for (size_t i = 0; i < sizeof(s); ++i) p[i] = static_cast<uint8_t>(rng());
}

void Prepare(Side &s, const Side &seed, const void *vt, bool hasDelegate)
{
    s = seed;
    StoreWord(s.object, reinterpret_cast<uintptr_t>(vt));
    StoreWord(s.object + 4, hasDelegate ? reinterpret_cast<uintptr_t>(s.delegate) : 0);
    StoreWord(s.delegate, reinterpret_cast<uintptr_t>(gDelVT));
}

struct Outcome {
    uint32_t ret = 0;
    std::vector<Event> events;
};

template <typename Call> Outcome Run(Side &s, Call call)
{
    gBase = reinterpret_cast<uintptr_t>(&s);
    gEvents.clear();
    Outcome o;
    o.ret = call(s);
    o.events = gEvents;
    return o;
}

// Compares the whole side using vtpair::SameBytes for the vtable word at object+0 (no raw vtable-word memcmp).
bool SameState(const Side &a, const Side &b)
{
    if (!vtpair::SameBytes(a.object, b.object, 4)) return false;
    if (std::memcmp(a.object + 8, b.object + 8, kObjSize - 8) != 0) return false;
    const uintptr_t pa = LoadWord(a.object + 4), pb = LoadWord(b.object + 4);
    if ((pa == 0) != (pb == 0)) return false;
    if (pa && pa - reinterpret_cast<uintptr_t>(&a) != pb - reinterpret_cast<uintptr_t>(&b)) return false;
    return std::memcmp(a.delegate, b.delegate, kDelSize) == 0 &&
           std::memcmp(a.scratch, b.scratch, sizeof(a.scratch)) == 0 &&
           std::memcmp(a.front, b.front, sizeof(a.front)) == 0 && std::memcmp(a.back, b.back, sizeof(a.back)) == 0;
}

template <typename Orig, typename Mine>
void Compare(difftest::Context &ctx, const char *name, const void *vt, bool hasDelegate, bool compareRet,
             std::mt19937 &rng, Orig orig, Mine mine)
{
    Side seed;
    FillRandom(seed, rng);
    for (uint32_t &r : gRet) {
        switch (rng() % 5) {
        case 0: r = 0; break;
        case 1: r = 1; break;
        case 2: r = 0x100; break;
        case 3: r = 0xff; break;
        default: r = static_cast<uint32_t>(rng()); break;
        }
    }

    Side a, b;
    Prepare(a, seed, vt, hasDelegate);
    Prepare(b, seed, vt, hasDelegate);
    const Outcome oa = Run(a, orig);
    const Outcome ob = Run(b, mine);
    ctx.cases++;

    if (compareRet && oa.ret != ob.ret)
        ctx.Fail("%s: returned %08x, reimplementation %08x", name, oa.ret, ob.ret);
    if (oa.events != ob.events)
        ctx.Fail("%s: recorded calls differ (original %zu, reimplementation %zu)", name, oa.events.size(),
                 ob.events.size());
    if (!SameState(a, b)) ctx.Fail("%s: state after the call differs", name);
}

constexpr bool kNoResult = false;

} // namespace

// ---- cTSUserToolBase existing verified slots -------------------------------------------------------------------

DIFF_TEST(ts_user_base_vf22, 0x78d745)
{
    std::mt19937 rng(0x22);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const bool hasDelegate = rng() & 1;
        Compare(
            ctx, "vf22", gBaseVT, hasDelegate, kNoResult, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *)>(0x78d745)(s.object); return 0u; },
            [&](Side &s) { cTSUserToolBaseAdapters::RemoveAllTooltips(reinterpret_cast<cTSUserToolBase *>(s.object), nullptr); return 0u; });
    }
}

DIFF_TEST(ts_user_base_vf23, 0x78d916)
{
    std::mt19937 rng(0x23);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const bool hasDelegate = rng() & 1;
        const uint32_t a1 = static_cast<uint32_t>(rng());
        Compare(
            ctx, "vf23", gBaseVT, hasDelegate, kNoResult, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x78d916)(s.object, a1); return 0u; },
            [&](Side &s) { cTSUserToolBaseAdapters::SetCursor(reinterpret_cast<cTSUserToolBase *>(s.object), nullptr, a1); return 0u; });
    }
}

DIFF_TEST(ts_user_base_vf29, 0x78d789)
{
    std::mt19937 rng(0x29);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const bool hasDelegate = rng() & 1;
        const int32_t x = static_cast<int32_t>(rng());
        const int32_t y = static_cast<int32_t>(rng());
        const bool allowStructureNear = (rng() & 1) != 0;
        float pt[3] = {};
        float dist = 0.0f;
        float *const outPoint = (rng() & 1) ? pt : nullptr;
        float *const outHitDist = (rng() & 1) ? &dist : nullptr;
        Compare(
            ctx, "vf29", gBaseVT, hasDelegate, true, rng,
            [&](Side &s) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                    ctx.Original<void *(__thiscall *)(void *, int32_t, int32_t, bool, float *, float *)>(0x78d789)(
                        s.object, x, y, allowStructureNear, outPoint, outHitDist)));
            },
            [&](Side &s) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cTSUserToolBaseAdapters::PickObject(
                    reinterpret_cast<cTSUserToolBase *>(s.object), nullptr, x, y, allowStructureNear, outPoint,
                    outHitDist)));
            });
    }
}

DIFF_TEST(ts_user_base_vf30, 0x78d64d)
{
    std::mt19937 rng(0x30);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const bool hasDelegate = rng() & 1;
        const int32_t x = static_cast<int32_t>(rng());
        const int32_t y = static_cast<int32_t>(rng());
        float pt[3] = {};
        float *const outPoint = (rng() & 1) ? pt : nullptr;
        Compare(
            ctx, "vf30", gBaseVT, hasDelegate, true, rng,
            [&](Side &s) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                    ctx.Original<void *(__thiscall *)(void *, int32_t, int32_t, float *)>(0x78d64d)(s.object, x, y,
                                                                                                    outPoint)));
            },
            [&](Side &s) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cTSUserToolBaseAdapters::PickPoint(
                    reinterpret_cast<cTSUserToolBase *>(s.object), nullptr, x, y, outPoint)));
            });
    }
}

DIFF_TEST(ts_user_base_vf31, 0x78d6c3)
{
    std::mt19937 rng(0x31);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const bool hasDelegate = rng() & 1;
        const int32_t x = static_cast<int32_t>(rng());
        const int32_t y = static_cast<int32_t>(rng());
        float pt[3] = {};
        float *const outPoint = (rng() & 1) ? pt : nullptr;
        const bool includeUnderground = (rng() & 1) != 0;
        Compare(
            ctx, "vf31", gBaseVT, hasDelegate, true, rng,
            [&](Side &s) {
                return static_cast<uint32_t>(
                    ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, float *, bool)>(0x78d6c3)(
                        s.object, x, y, outPoint, includeUnderground));
            },
            [&](Side &s) {
                return static_cast<uint32_t>(cTSUserToolBaseAdapters::PickFloorOrTerrain(
                    reinterpret_cast<cTSUserToolBase *>(s.object), nullptr, x, y, outPoint, includeUnderground));
            });
    }
}

DIFF_TEST(ts_user_base_vf32, 0x78d6f0)
{
    std::mt19937 rng(0x32);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const bool hasDelegate = rng() & 1;
        const int32_t x = static_cast<int32_t>(rng());
        const int32_t y = static_cast<int32_t>(rng());
        const int32_t targetLevel = static_cast<int32_t>(rng());
        float pt[3] = {};
        float *const outPoint = (rng() & 1) ? pt : nullptr;
        Compare(
            ctx, "vf32", gBaseVT, hasDelegate, true, rng,
            [&](Side &s) {
                return static_cast<uint32_t>(
                    ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, int32_t, float *)>(0x78d6f0)(
                        s.object, x, y, targetLevel, outPoint));
            },
            [&](Side &s) {
                return static_cast<uint32_t>(cTSUserToolBaseAdapters::PickFloorAtLevel(
                    reinterpret_cast<cTSUserToolBase *>(s.object), nullptr, x, y, targetLevel, outPoint));
            });
    }
}

DIFF_TEST(ts_user_base_vf9, 0x78d755)
{
    std::mt19937 rng(0x09);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const uint32_t a[4] = {rng(), rng(), rng(), rng()};
        Compare(
            ctx, "vf9", gBaseVT, rng() & 1, true, rng,
            [&](Side &s) {
                return ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(0x78d755)(
                    s.object, a[0], a[1], a[2], a[3]);
            },
            [&](Side &s) {
                return cTSUserToolBaseAdapters::OnKeyEvent(reinterpret_cast<cTSUserToolBase *>(s.object), nullptr,
                                                           a[0], a[1], a[2], a[3]);
            });
    }
}

DIFF_TEST(ts_user_base_vf8, 0x78d769)
{
    std::mt19937 rng(0x08);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const uint32_t a1 = rng(), a2 = rng(), a4 = rng();
        Compare(
            ctx, "vf8", gBaseVT, rng() & 1, true, rng,
            [&](Side &s) {
                const auto *p = reinterpret_cast<const int32_t *>(s.scratch);
                return ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *, uint32_t)>(
                    0x78d769)(s.object, a1, a2, p, a4);
            },
            [&](Side &s) {
                const auto *p = reinterpret_cast<const int32_t *>(s.scratch);
                return cTSUserToolBaseAdapters::OnMouseEvent(reinterpret_cast<cTSUserToolBase *>(s.object), nullptr,
                                                             a1, a2, p, a4);
            });
    }
}

// ---- cTSUserToolBase standalone-shape methods & 4-way lifetime -------------------------------------------------

DIFF_TEST(ts_user_base_ctor_dtor_4way, 0x78d57f)
{
    SetUpTables(ctx);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x78d57f);
    auto origDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x78d5d4);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x78d5a3);

    // Ctor byte comparison (with vtable word normalized via vtpair::SameBytes).
    {
        uint8_t a[sizeof(cTSUserToolBase)], b[sizeof(cTSUserToolBase)];
        std::memset(a, 0xcd, sizeof(a));
        std::memset(b, 0xcd, sizeof(b));
        origCtor(a);
        cTSUserToolBaseAdapters::Construct(reinterpret_cast<cTSUserToolBase *>(b), nullptr);
        ++ctx.cases;
        if (!vtpair::SameBytes(a, b, sizeof(cTSUserToolBase)))
            ctx.Fail("cTSUserToolBase ctor: object bytes differ");
        origDtor(a);
        cTSUserToolBaseAdapters::Destruct(reinterpret_cast<cTSUserToolBase *>(b), nullptr);
    }

    // 4-way (orig/ours ctor) x (orig/ours deleting dtor) x (flags 0/1) with populated delegate.
    for (int ctorMine = 0; ctorMine < 2; ++ctorMine) {
        for (int dtorMine = 0; dtorMine < 2; ++dtorMine) {
            for (uint32_t flags : {0u, 1u}) {
                uint8_t fakeDel[kDelSize];
                std::memset(fakeDel, 0, sizeof(fakeDel));
                StoreWord(fakeDel, reinterpret_cast<uintptr_t>(gDelVT));
                gEvents.reserve(64);
                gEvents.clear();
                gBase = 0;
                uint64_t blocks = 0;
                void *afterWord = nullptr;
                {
                    AllocationCounter alloc;
                    void *mem = ::operator new(sizeof(cTSUserToolBase));
                    if (ctorMine) {
                        cTSUserToolBaseAdapters::Construct(static_cast<cTSUserToolBase *>(mem), nullptr);
                    } else {
                        origCtor(mem);
                    }
                    static_cast<cTSUserToolBase *>(mem)->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(fakeDel);
                    if (dtorMine) {
                        cTSUserToolBaseAdapters::DeletingDestructor(static_cast<cTSUserToolBase *>(mem), nullptr, flags);
                    } else {
                        origDel(mem, flags);
                    }
                    if (!(flags & 1)) {
                        std::memcpy(&afterWord, mem, sizeof(afterWord));
                        ::operator delete(mem, sizeof(cTSUserToolBase));
                    }
                    blocks = alloc.Blocks();
                }
                ++ctx.cases;
                if (blocks != 0)
                    ctx.Fail("Base 4-way (ctor=%d dtor=%d flags=%u): leaked %llu blocks", ctorMine, dtorMine, flags,
                             static_cast<unsigned long long>(blocks));
                if (gEvents.size() != 1 || gEvents[0][0] != kDelRelease)
                    ctx.Fail("Base 4-way (ctor=%d dtor=%d flags=%u): expected 1 Release, got %zu", ctorMine, dtorMine,
                             flags, gEvents.size());
                if (!(flags & 1)) {
                    const uint32_t w = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(afterWord));
                    if (!vtpair::IsTable(w, cTSUserToolBase::kVTable))
                        ctx.Fail("Base 4-way flags=0 (ctor=%d dtor=%d): bad vtable %08x", ctorMine, dtorMine, w);
                }
            }
        }
    }
}

DIFF_TEST(ts_user_base_qi_addref_release, 0x78d8be)
{
    SetUpTables(ctx);
    FakeGlobalsScope globals;
    auto origQI = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x78d8be);
    auto origAddRef = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78d60a);
    auto origRelease = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78d8e9);

    const uint32_t iids[] = {0u, 1u, cITSUserTool::kIid, cITSUserTool::kMessageTargetIid, 0x12345678u};
    for (uint32_t iid : iids) {
        cTSUserToolBase a, b;
        StoreWord(reinterpret_cast<uint8_t *>(&a), reinterpret_cast<uintptr_t>(gBaseVT));
        void *outA = reinterpret_cast<void *>(0xdeadbeefu);
        void *outB = reinterpret_cast<void *>(0xdeadbeefu);
        gEvents.clear();
        const uint8_t ra = origQI(&a, iid, &outA);
        const auto ea = gEvents;
        gEvents.clear();
        const uint8_t rb = b.QueryInterface(iid, &outB) ? 1 : 0;
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb || ((outA == &a) != (outB == &b)) || a.mRefCount != b.mRefCount)
            ctx.Fail("Base QI iid=%08x mismatch", iid);
    }

    // AddRef & Release (refcount 0->1, 1->2, 2->1, 1->0, 0->delete).
    for (uint32_t startRef : {0u, 1u, 2u}) {
        auto *a = static_cast<cTSUserToolBase *>(::operator new(sizeof(cTSUserToolBase)));
        auto *b = static_cast<cTSUserToolBase *>(::operator new(sizeof(cTSUserToolBase)));
        new (a) cTSUserToolBase();
        new (b) cTSUserToolBase();
        StoreWord(reinterpret_cast<uint8_t *>(a), reinterpret_cast<uintptr_t>(gBaseVT));
        a->mRefCount = startRef;
        b->mRefCount = startRef;

        gEvents.clear();
        const uint32_t addA = origAddRef(a);
        const auto eaAdd = gEvents;
        gEvents.clear();
        const uint32_t addB = b->AddRef();
        const auto ebAdd = gEvents;
        ++ctx.cases;
        if (addA != addB || eaAdd != ebAdd) ctx.Fail("Base AddRef mismatch");

        if (startRef == 2) {
            gEvents.clear();
            const uint32_t relA = origRelease(a);
            const auto eaRel = gEvents;
            gEvents.clear();
            const uint32_t relB = b->Release();
            const auto ebRel = gEvents;
            ++ctx.cases;
            if (relA != relB || eaRel != ebRel || a->mRefCount != b->mRefCount) ctx.Fail("Base Release (keep) mismatch");
            delete a;
            delete b;
        } else {
            // startRef == 0 or 1 after AddRef becomes 1 or 2; drain to 0.
            const uint32_t ra = origRelease(a);
            const uint32_t rb = b->Release();
            ++ctx.cases;
            if (ra != rb) ctx.Fail("Base Release mismatch");
            if (ra != 0) {
                if (origRelease(a) != 0 || b->Release() != 0) ctx.Fail("Base final Release did not return 0");
            }
        }
    }

    // Release when mRefCount == 0 deletes immediately without calling dir->RemoveRef.
    {
        auto *a = static_cast<cTSUserToolBase *>(::operator new(sizeof(cTSUserToolBase)));
        auto *b = static_cast<cTSUserToolBase *>(::operator new(sizeof(cTSUserToolBase)));
        new (a) cTSUserToolBase();
        new (b) cTSUserToolBase();
        StoreWord(reinterpret_cast<uint8_t *>(a), reinterpret_cast<uintptr_t>(gBaseVT));
        gEvents.clear();
        const uint32_t ra = origRelease(a);
        const auto ea = gEvents;
        gEvents.clear();
        const uint32_t rb = b->Release();
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb) ctx.Fail("Base Release(0) mismatch");
    }
}

DIFF_TEST(ts_user_base_shutdown_and_win, 0x78d5f3)
{
    SetUpTables(ctx);
    auto origSetActive = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x78d5f3);
    auto origCapture = ctx.Original<void(__thiscall *)(void *)>(0x78db29);
    auto origReleaseCap = ctx.Original<void(__thiscall *)(void *)>(0x78db5c);

    // Shutdown (shared 0x78db1c) & SetSceneGraphWin (shared 0x78d9a2) via our vtable vs original.
    for (int hasOld = 0; hasOld < 2; ++hasOld) {
        for (int qiOk = 0; qiOk < 2; ++qiOk) {
            gQIOk = static_cast<uint32_t>(qiOk);
            Side a, b;
            Side seed{};
            Prepare(a, seed, gBaseVT, hasOld != 0);
            Prepare(b, seed, gBaseVT, hasOld != 0);
            auto *win = reinterpret_cast<cIGZUnknown *>(b.delegate);
            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint8_t ra = ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0x78d9a2)(a.object, a.delegate);
            const auto ea = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint8_t rb =
                reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::SetSceneGraphWin(win) ? 1 : 0;
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb || !SameState(a, b))
                ctx.Fail("Base SetSceneGraphWin mismatch (hasOld=%d qiOk=%d)", hasOld, qiOk);
        }
    }

    // Shutdown (0x78db1c).
    for (int hasWin = 0; hasWin < 2; ++hasWin) {
        Side a, b, seed{};
        Prepare(a, seed, gBaseVT, hasWin != 0);
        Prepare(b, seed, gBaseVT, hasWin != 0);
        gBase = reinterpret_cast<uintptr_t>(&a);
        gEvents.clear();
        const uint8_t ra = ctx.Original<uint8_t(__thiscall *)(void *)>(0x78db1c)(a.object);
        const auto ea = gEvents;
        gBase = reinterpret_cast<uintptr_t>(&b);
        gEvents.clear();
        const uint8_t rb = reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::Shutdown() ? 1 : 0;
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb || !SameState(a, b)) ctx.Fail("Base Shutdown mismatch");
    }

    // SetActive (0x78d5f3), CaptureMouse (0x78db29), ReleaseMouse (0x78db5c).
    for (uint32_t active : {0u, 1u, 0x100u}) {
        for (int cap = 0; cap < 2; ++cap) {
            Side a, b, seed{};
            Prepare(a, seed, gBaseVT, true);
            Prepare(b, seed, gBaseVT, true);
            reinterpret_cast<cTSUserToolBase *>(a.object)->mMouseCaptured = (cap != 0);
            reinterpret_cast<cTSUserToolBase *>(b.object)->mMouseCaptured = (cap != 0);
            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint8_t ra = origSetActive(a.object, active);
            const auto ea = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint8_t rb = reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::SetActive(active) ? 1 : 0;
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb || !SameState(a, b)) ctx.Fail("Base SetActive mismatch");
        }
    }
    for (int cap = 0; cap < 2; ++cap) {
        Side a, b, seed{};
        Prepare(a, seed, gBaseVT, true);
        Prepare(b, seed, gBaseVT, true);
        reinterpret_cast<cTSUserToolBase *>(a.object)->mMouseCaptured = (cap != 0);
        reinterpret_cast<cTSUserToolBase *>(b.object)->mMouseCaptured = (cap != 0);
        gBase = reinterpret_cast<uintptr_t>(&a);
        gEvents.clear();
        origCapture(a.object);
        const auto ea = gEvents;
        gBase = reinterpret_cast<uintptr_t>(&b);
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->CaptureMouse();
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || !SameState(a, b)) ctx.Fail("CaptureMouse mismatch");

        gBase = reinterpret_cast<uintptr_t>(&a);
        gEvents.clear();
        origReleaseCap(a.object);
        const auto ea2 = gEvents;
        gBase = reinterpret_cast<uintptr_t>(&b);
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->ReleaseMouse();
        const auto eb2 = gEvents;
        ++ctx.cases;
        if (ea2 != eb2 || !SameState(a, b)) ctx.Fail("ReleaseMouse mismatch");
    }
}

DIFF_TEST(ts_user_base_tooltips_and_picks, 0x78d9cb)
{
    SetUpTables(ctx);
    auto origShowAt = ctx.Original<void(__thiscall *)(void *, const void *, const float *, uint32_t, int32_t,
                                                      const char *, uint32_t)>(0x78d9cb);
    auto origShowLast = ctx.Original<void(__thiscall *)(void *, const void *, int32_t)>(0x78dac5);
    auto origShowCenter = ctx.Original<void(__thiscall *)(void *, const void *, int32_t)>(0x78da03);
    auto origPickCeil = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, float *)>(0x78d621);
    auto origPickWall = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, void *, uint32_t *)>(0x78db93);
    auto origPickSurf = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, float *)>(0x78d71d);
    auto origPickFC = ctx.Original<uint32_t(__thiscall *)(void *, int32_t, int32_t, float *)>(0x78d6b2);
    auto origPickEl = ctx.Original<uint32_t(__thiscall *)(void *, int32_t, int32_t, float *, void *, void *, void *,
                                                          uint32_t *, float *)>(0x78d79f);

    const void *vtTooltip[kBaseSlots];
    std::memcpy(vtTooltip, gBaseVT, sizeof(vtTooltip));
    vtTooltip[19] = reinterpret_cast<const void *>(&SelfSlot19);
    vtTooltip[30] = reinterpret_cast<const void *>(&SelfSlot30);

    // vf19 (empty & non-empty string).
    for (uint32_t empty : {0u, 1u}) {
        gRet[kStrIsEmpty] = empty;
        Side a, b, seed{};
        Prepare(a, seed, gBaseVT, true);
        Prepare(b, seed, gBaseVT, true);
        const float pos[3] = {1.0f, -2.5f, 3.25f};
        gEvents.clear();
        origShowAt(a.object, gCapturedStr, pos, 999u, 7, "title", 42u);
        const auto ea = gEvents;
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::ShowTooltipAt(
            reinterpret_cast<const cIGZString *>(gCapturedStr), pos, 999u, 7, "title", 42u);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb) ctx.Fail("Base ShowTooltipAt mismatch");
    }

    // vf20 (pick hit/miss) & vf21 (signed odd width/height + pick hit/miss).
    for (uint32_t pickHit : {0u, 1u}) {
        gRet[kDel24] = pickHit;
        gRet[kWinWidth] = 101u;
        gRet[kWinHeight] = 55u;
        gRet[kWinLeft] = static_cast<uint32_t>(-10);
        gRet[kWinTop] = 20u;
        Side a, b, seed{};
        Prepare(a, seed, vtTooltip, true);
        Prepare(b, seed, vtTooltip, true);
        reinterpret_cast<cTSUserToolBase *>(a.object)->mLastMouseX = 17;
        reinterpret_cast<cTSUserToolBase *>(a.object)->mLastMouseY = -9;
        reinterpret_cast<cTSUserToolBase *>(b.object)->mLastMouseX = 17;
        reinterpret_cast<cTSUserToolBase *>(b.object)->mLastMouseY = -9;

        gBase = reinterpret_cast<uintptr_t>(&a);
        gEvents.clear();
        origShowLast(a.object, gCapturedStr, 3);
        const auto ea = gEvents;
        gBase = reinterpret_cast<uintptr_t>(&b);
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::ShowTooltipAtLastMouse(
            reinterpret_cast<const cIGZString *>(gCapturedStr), 3);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb) ctx.Fail("Base ShowTooltipAtLastMouse mismatch");

        gBase = reinterpret_cast<uintptr_t>(&a);
        gEvents.clear();
        origShowCenter(a.object, gCapturedStr, 5);
        const auto ea2 = gEvents;
        gBase = reinterpret_cast<uintptr_t>(&b);
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::ShowTooltipAtCenter(
            reinterpret_cast<const cIGZString *>(gCapturedStr), 5);
        const auto eb2 = gEvents;
        ++ctx.cases;
        if (ea2 != eb2) ctx.Fail("Base ShowTooltipAtCenter mismatch");
    }

    // vf33..vf37 (null and non-null delegate, bool nonzero high-byte returns).
    std::mt19937 rng(0x3337);
    for (int hasDel = 0; hasDel < 2; ++hasDel) {
        for (uint32_t ret : {0u, 1u, 0x100u, 0x12345678u}) {
            gRet[kDel27] = gRet[kDel28] = gRet[kDel31] = gRet[kDel32] = gRet[kDel33] = ret;
            Side a, b, seed{};
            Prepare(a, seed, gBaseVT, hasDel != 0);
            Prepare(b, seed, gBaseVT, hasDel != 0);
            float pt[3] = {};
            uint32_t wallId = 0;
            void *seg = reinterpret_cast<void *>(0x1111);
            void *awn = reinterpret_cast<void *>(0x2222);
            void *obj = reinterpret_cast<void *>(0x3333);
            float dist = 0.0f;
            const int32_t x = static_cast<int32_t>(rng()), y = static_cast<int32_t>(rng());

            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint8_t cA = origPickCeil(a.object, x, y, pt);
            const auto ecA = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint8_t cB = reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::PickCeiling(x, y, pt) ? 1 : 0;
            const auto ecB = gEvents;
            ++ctx.cases;
            if (cA != cB || ecA != ecB) ctx.Fail("PickCeiling mismatch");

            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint8_t wA = origPickWall(a.object, x, y, seg, &wallId);
            const auto ewA = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint8_t wB = reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::PickWall(
                                   x, y, seg, &wallId)
                                   ? 1
                                   : 0;
            const auto ewB = gEvents;
            ++ctx.cases;
            if (wA != wB || ewA != ewB) ctx.Fail("PickWall mismatch");

            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint8_t sA = origPickSurf(a.object, x, y, pt);
            const auto esA = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint8_t sB =
                reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::PickSurfaceOrWall(x, y, pt) ? 1 : 0;
            const auto esB = gEvents;
            ++ctx.cases;
            if (sA != sB || esA != esB) ctx.Fail("PickSurfaceOrWall mismatch");

            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint32_t fA = origPickFC(a.object, x, y, pt);
            const auto efA = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint32_t fB = reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::PickFloorOrCeiling(x, y, pt);
            const auto efB = gEvents;
            ++ctx.cases;
            if (fA != fB || efA != efB) ctx.Fail("PickFloorOrCeiling mismatch");

            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint32_t eA = origPickEl(a.object, x, y, pt, seg, awn, obj, &wallId, &dist);
            const auto eeA = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint32_t eB = reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::PickElement(
                x, y, pt, seg, static_cast<worlditer::TileCoord *>(awn),
                static_cast<nTSSG::cIObject **>(obj), &wallId, &dist);
            const auto eeB = gEvents;
            ++ctx.cases;
            if (eA != eB || eeA != eeB) ctx.Fail("PickElement mismatch");
        }
    }
}

DIFF_TEST(ts_user_base_effects, 0x78d854)
{
    SetUpTables(ctx);
    FakeGlobalsScope globals;
    auto origSpawn = ctx.Original<void(__thiscall *)(void *, const char *, const fx::Vector3 *)>(0x78d854);
    auto origCreate = ctx.Original<void(__thiscall *)(void *, const char *, void **)>(0x78d65e);
    auto origSetPos = ctx.Original<void(__thiscall *)(void *, const fx::Vector3 *, void *)>(0x78d80e);
    auto origSetRot = ctx.Original<void(__thiscall *)(void *, const float *, void *)>(0x78d7b8);
    auto origReplace = ctx.Original<void(__thiscall *)(void *, const char *, void **)>(0x78d925);

    const void *vtFx[kBaseSlots];
    std::memcpy(vtFx, gBaseVT, sizeof(vtFx));
    vtFx[25] = reinterpret_cast<const void *>(&SelfSlot25);
    vtFx[26] = reinterpret_cast<const void *>(&SelfSlot26);

    const fx::Vector3 pos{3.5f, -4.25f, 8.0f};
    const float quat[4] = {0.0f, 0.70710678f, 0.0f, 0.70710678f};

    // vf24: null, empty, non-empty.
    for (const char *name : {static_cast<const char *>(nullptr), "", "sparkle"}) {
        for (uint32_t ok : {0u, 1u}) {
            gFxCreateOk = ok;
            Side a, b, seed{};
            Prepare(a, seed, vtFx, false);
            Prepare(b, seed, vtFx, false);
            gEvents.clear();
            origSpawn(a.object, name, &pos);
            const auto ea = gEvents;
            gEvents.clear();
            reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::SpawnOneShotEffect(name, &pos);
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb) ctx.Fail("SpawnOneShotEffect mismatch");
        }
    }

    // vf25: no mgr, mgr fail, mgr succeed.
    for (uint32_t hasMgr : {0u, 1u}) {
        for (uint32_t ok : {0u, 1u}) {
            gRet[kCommonFxMgr] = hasMgr;
            gFxCreateOk = ok;
            void *outA = nullptr;
            cITSVisualEffect *outB = nullptr;
            Side a, b, seed{};
            Prepare(a, seed, gBaseVT, false);
            Prepare(b, seed, gBaseVT, false);
            gEvents.clear();
            origCreate(a.object, "boom", &outA);
            const auto ea = gEvents;
            gEvents.clear();
            reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::CreateAndStartEffect("boom", &outB);
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb || outA != static_cast<void *>(outB)) ctx.Fail("CreateAndStartEffect mismatch");
        }
    }

    // vf26 & vf27 (null and non-null effect).
    gFxTransformIn.Reset();
    gFxTransformIn.flags = 1;
    gFxTransformIn.Version() = 5;
    gFxTransformIn.translation = {1.0f, 2.0f, 3.0f};
    for (int hasFx = 0; hasFx < 2; ++hasFx) {
        void *fxPtr = hasFx ? gCapturedFx : nullptr;
        Side a, b, seed{};
        Prepare(a, seed, gBaseVT, false);
        Prepare(b, seed, gBaseVT, false);
        fx::EffectsTransform outA{}, outB{};
        gFxSetOut = false;
        gEvents.clear();
        origSetPos(a.object, &pos, fxPtr);
        outA = gFxTransformOut;
        const auto ea = gEvents;
        gFxSetOut = false;
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::SetEffectPosition(
            &pos, static_cast<cITSVisualEffect *>(fxPtr));
        outB = gFxTransformOut;
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || std::memcmp(&outA, &outB, sizeof(outA)) != 0) ctx.Fail("SetEffectPosition mismatch");

        gFxSetOut = false;
        gEvents.clear();
        origSetRot(a.object, quat, fxPtr);
        outA = gFxTransformOut;
        const auto ea2 = gEvents;
        gFxSetOut = false;
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::SetEffectRotation(
            quat, static_cast<cITSVisualEffect *>(fxPtr));
        outB = gFxTransformOut;
        const auto eb2 = gEvents;
        ++ctx.cases;
        if (ea2 != eb2 || std::memcmp(&outA, &outB, sizeof(outA)) != 0) ctx.Fail("SetEffectRotation mismatch");
    }

    // vf28: null slot, running, stopped.
    for (int mode = 0; mode < 3; ++mode) {
        gFxRunning = (mode == 2) ? 1u : 0u;
        gFxCreateOk = 1u;
        void *slotA = (mode == 0) ? nullptr : gCapturedFx;
        cITSVisualEffect *slotB = (mode == 0) ? nullptr : reinterpret_cast<cITSVisualEffect *>(gCapturedFx);
        Side a, b, seed{};
        Prepare(a, seed, vtFx, false);
        Prepare(b, seed, vtFx, false);
        gEvents.clear();
        origReplace(a.object, "next", &slotA);
        const auto ea = gEvents;
        gEvents.clear();
        reinterpret_cast<cTSUserToolBase *>(b.object)->cTSUserToolBase::ReplaceEffect("next", &slotB);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb || slotA != static_cast<void *>(slotB)) ctx.Fail("ReplaceEffect mismatch (mode=%d)", mode);
    }
}

// ---- cTSUserToolOneButton --------------------------------------------------------------------------------------

DIFF_TEST(ts_user_one_button_4way_and_slots, 0x78dbbc)
{
    SetUpTables(ctx);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x78dbbc);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x78dc0d);
    auto origDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x78dc27);
    auto origSetActive = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x78dc46);
    auto origMouse =
        ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, const int32_t *, uint32_t)>(0x78dc91);
    auto origKey = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(0x78dc62);
    auto origBlock = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x78ddc9);
    auto origAllow10 = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x78ddbf);

    // 4-way populated (mBlockedEvents with 3 entries + mSceneGraphWin) x (flags 0/1).
    for (int ctorMine = 0; ctorMine < 2; ++ctorMine) {
        for (int dtorMine = 0; dtorMine < 2; ++dtorMine) {
            for (uint32_t flags : {0u, 1u}) {
                uint8_t fakeDel[kDelSize]{};
                StoreWord(fakeDel, reinterpret_cast<uintptr_t>(gDelVT));
                gEvents.reserve(64);
                gEvents.clear();
                uint64_t blocks = 0;
                void *afterWord = nullptr;
                {
                    AllocationCounter alloc;
                    void *mem = ::operator new(sizeof(cTSUserToolOneButton));
                    if (ctorMine) {
                        cTSUserToolOneButtonAdapters::Construct(static_cast<cTSUserToolOneButton *>(mem), nullptr);
                    } else {
                        origCtor(mem);
                    }
                    auto *obj = static_cast<cTSUserToolOneButton *>(mem);
                    obj->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(fakeDel);
                    if (ctorMine) {
                        obj->BlockEvent(3);
                        obj->BlockEvent(-5);
                        obj->BlockEvent(10);
                    } else {
                        origBlock(obj, 3);
                        origBlock(obj, -5);
                        origBlock(obj, 10);
                    }
                    if (dtorMine) {
                        cTSUserToolOneButtonAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDel(obj, flags);
                    }
                    if (!(flags & 1)) {
                        std::memcpy(&afterWord, mem, sizeof(afterWord));
                        ::operator delete(mem, sizeof(cTSUserToolOneButton));
                    }
                    blocks = alloc.Blocks();
                }
                ++ctx.cases;
                if (blocks != 0)
                    ctx.Fail("OneButton 4-way (ctor=%d dtor=%d flags=%u): leaked %llu blocks", ctorMine, dtorMine,
                             flags, static_cast<unsigned long long>(blocks));
                if (gEvents.size() != 1 || gEvents[0][0] != kDelRelease)
                    ctx.Fail("OneButton 4-way: expected 1 Release, got %zu", gEvents.size());
                if (!(flags & 1)) {
                    const uint32_t w = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(afterWord));
                    if (!vtpair::IsTable(w, cTSUserToolBase::kVTable))
                        ctx.Fail("OneButton 4-way flags=0: expected base vtable after dtor, got %08x", w);
                }
            }
        }
    }

    // vf7, vf9, vf40, vf41.
    for (uint32_t active : {0u, 1u, 0x100u}) {
        Side a, b, seed{};
        Prepare(a, seed, gOneBtnVT, true);
        Prepare(b, seed, gOneBtnVT, true);
        gBase = reinterpret_cast<uintptr_t>(&a);
        gEvents.clear();
        const uint8_t ra = origSetActive(a.object, active);
        const auto ea = gEvents;
        gBase = reinterpret_cast<uintptr_t>(&b);
        gEvents.clear();
        const uint8_t rb = cTSUserToolOneButtonAdapters::SetActive(reinterpret_cast<cTSUserToolOneButton *>(b.object),
                                                                    nullptr, active)
                               ? 1
                               : 0;
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb) ctx.Fail("OneButton vf7 mismatch");
    }

    for (uint32_t et : {0u, 1u, 2u, 3u, 0xffffffffu}) {
        for (uint32_t rv : {0u, 1u, 0x100u}) {
            gRet[kSelf46] = gRet[kSelf47] = rv;
            Side a, b, seed{};
            Prepare(a, seed, gOneBtnVT, true);
            Prepare(b, seed, gOneBtnVT, true);
            gBase = reinterpret_cast<uintptr_t>(&a);
            gEvents.clear();
            const uint8_t ra = static_cast<uint8_t>(origKey(a.object, 1, et, 0x41, 9));
            const auto ea = gEvents;
            gBase = reinterpret_cast<uintptr_t>(&b);
            gEvents.clear();
            const uint8_t rb = static_cast<uint8_t>(cTSUserToolOneButtonAdapters::OnKeyEvent(
                reinterpret_cast<cTSUserToolOneButton *>(b.object), nullptr, 1, et, 0x41, 9));
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb) ctx.Fail("OneButton vf9 mismatch (et=%u rv=%u)", et, rv);
        }
    }

    // vf8 across all event types, mask hits/misses, modifiers, blocked set, mHandleEvent10.
    const uint32_t eventTypes[] = {0u, 3u, 4u, 5u, 6u, 7u, 10u, 11u};
    for (uint32_t et : eventTypes) {
        for (uint32_t maskHit : {0u, 1u}) {
            for (uint32_t mod : {0u, 1u, 0x100u}) {
                for (uint32_t blockThis : {0u, 1u}) {
                    for (uint32_t allow10 : {0u, 1u}) {
                        auto *a = static_cast<cTSUserToolOneButton *>(::operator new(sizeof(cTSUserToolOneButton)));
                        auto *b = static_cast<cTSUserToolOneButton *>(::operator new(sizeof(cTSUserToolOneButton)));
                        origCtor(a);
                        cTSUserToolOneButtonAdapters::Construct(b, nullptr);
                        uint8_t fakeDel[kDelSize]{};
                        StoreWord(fakeDel, reinterpret_cast<uintptr_t>(gDelVT));
                        StoreWord(reinterpret_cast<uint8_t *>(a), reinterpret_cast<uintptr_t>(gOneBtnVT));
                        StoreWord(reinterpret_cast<uint8_t *>(b), reinterpret_cast<uintptr_t>(gOneBtnVT));
                        a->mSceneGraphWin = b->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(fakeDel);
                        a->mButtonMask = b->mButtonMask = 0x2u;
                        a->mMouseCaptured = b->mMouseCaptured = (et == 5);
                        if (blockThis) {
                            origBlock(a, static_cast<int32_t>(et));
                            cTSUserToolOneButtonAdapters::BlockEvent(b, nullptr, static_cast<int32_t>(et));
                        }
                        origAllow10(a, allow10);
                        cTSUserToolOneButtonAdapters::SetHandleEvent10(b, nullptr, allow10);

                        const int32_t pt[2] = {12, -34};
                        const uint32_t flags = maskHit ? 0x2u : 0x4u;
                        gBase = 0;
                        gEvents.clear();
                        const uint8_t ra = static_cast<uint8_t>(origMouse(a, flags, et, pt, mod));
                        const auto ea = gEvents;
                        gBase = 0;
                        gEvents.clear();
                        const uint8_t rb = static_cast<uint8_t>(
                            cTSUserToolOneButtonAdapters::OnMouseEvent(b, nullptr, flags, et, pt, mod));
                        const auto eb = gEvents;
                        ++ctx.cases;
                        if (ra != rb || ea != eb || a->mButtonDown != b->mButtonDown ||
                            a->mMouseCaptured != b->mMouseCaptured || a->mLastMouseX != b->mLastMouseX ||
                            a->mLastMouseY != b->mLastMouseY)
                            ctx.Fail("OneButton vf8 mismatch (et=%u mask=%u mod=%u blk=%u a10=%u)", et, maskHit, mod,
                                     blockThis, allow10);
                        a->mSceneGraphWin = nullptr;
                        b->mSceneGraphWin = nullptr;
                        origDtor(a);
                        cTSUserToolOneButtonAdapters::Destruct(b, nullptr);
                        ::operator delete(a, sizeof(cTSUserToolOneButton));
                        ::operator delete(b, sizeof(cTSUserToolOneButton));
                    }
                }
            }
        }
    }
}

// ---- cTSUserToolBuyBuild / cTSUserToolGroundBased --------------------------------------------------------------

DIFF_TEST(ts_user_buybuild_vf44, 0x78e747)
{
    std::mt19937 rng(0x44);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const int32_t pos[2] = {static_cast<int32_t>(rng()), static_cast<int32_t>(rng())};
        Compare(
            ctx, "BuyBuild vf44", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x78e747)(s.object, pos); return 0u; },
            [&](Side &s) { cTSUserToolBuyBuildAdapters::OnEventUp(reinterpret_cast<cTSUserToolBuyBuild *>(s.object), nullptr, pos); return 0u; });
    }
}

// Slot 51 (folded, 4 bytes), through each side's own table.
DIFF_TEST(ts_user_buybuild_undo_cost_suppressed, 0x78e677)
{
    using Fn = bool(__thiscall *)(void *);
    std::mt19937 rng(0x51);
    int suppressed = 0;
    for (int i = 0; i < kTrials; ++i) {
        alignas(8) uint8_t object[sizeof(cTSUserToolBuyBuild)];
        for (uint8_t &byte : object) byte = static_cast<uint8_t>(rng() & 1);
        const bool original = reinterpret_cast<Fn>(shape::GameVTable(cTSUserToolBuyBuild::kVTable)[51])(object);
        const bool ours = reinterpret_cast<Fn>(static_cast<void *const *>(UserToolBuyBuildOwnVTable())[51])(object);
        ++ctx.cases;
        suppressed += original;
        if (original != ours) ctx.Fail("trial %d: original %d ours %d", i, original, ours);
    }
    fuzz::RequireOccurred(ctx, "the cost was suppressed", suppressed, 100);
}

DIFF_TEST(ts_user_ground_vf38, 0x78eb3c)
{
    std::mt19937 rng(0x38);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        Compare(
            ctx, "GroundBased vf38", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *)>(0x78eb3c)(s.object); return 0u; },
            [&](Side &s) { cTSUserToolGroundBasedAdapters::OnActivateTool(reinterpret_cast<cTSUserToolGroundBased *>(s.object), nullptr); return 0u; });
    }
}

DIFF_TEST(ts_user_ground_vf44, 0x78ec49)
{
    std::mt19937 rng(0x45);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const int32_t pos[2] = {static_cast<int32_t>(rng()), static_cast<int32_t>(rng())};
        Compare(
            ctx, "GroundBased vf44", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x78ec49)(s.object, pos); return 0u; },
            [&](Side &s) { cTSUserToolGroundBasedAdapters::OnEventUp(reinterpret_cast<cTSUserToolGroundBased *>(s.object), nullptr, pos); return 0u; });
    }
}

DIFF_TEST(ts_user_ground_vf49, 0x78eb4b)
{
    std::mt19937 rng(0x49);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        Compare(
            ctx, "GroundBased vf49", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *)>(0x78eb4b)(s.object); return 0u; },
            [&](Side &s) { cTSUserToolGroundBasedAdapters::OnDeactivateTool(reinterpret_cast<cTSUserToolGroundBased *>(s.object), nullptr); return 0u; });
    }
}

DIFF_TEST(ts_user_ground_vf59, 0x67d331)
{
    std::mt19937 rng(0x59);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        Compare(
            ctx, "GroundBased vf59", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *)>(0x67d331)(s.object); return 0u; },
            [&](Side &s) { cTSUserToolGroundBasedAdapters::UnidentifiedSlot59(reinterpret_cast<cTSUserToolGroundBased *>(s.object), nullptr); return 0u; });
    }
}

DIFF_TEST(ts_user_ground_vf60, 0x67d336)
{
    std::mt19937 rng(0x60);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        Compare(
            ctx, "GroundBased vf60", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *)>(0x67d336)(s.object); return 0u; },
            [&](Side &s) { cTSUserToolGroundBasedAdapters::UnidentifiedSlot60(reinterpret_cast<cTSUserToolGroundBased *>(s.object), nullptr); return 0u; });
    }
}

DIFF_TEST(ts_user_ground_vf62, 0x78eca1)
{
    std::mt19937 rng(0x62);
    SetUpTables(ctx);
    for (int i = 0; i < kTrials; ++i) {
        const uint32_t a1 = rng();
        Compare(
            ctx, "GroundBased vf62", gGroundVT, false, false, rng,
            [&](Side &s) { ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x78eca1)(s.object, a1); return 0u; },
            [&](Side &s) { cTSUserToolGroundBasedAdapters::SetLockFloorLevel(reinterpret_cast<cTSUserToolGroundBased *>(s.object), nullptr, a1); return 0u; });
    }
}

// ---- Full standalone-shape tests for cTSUserToolBuyBuild & cTSUserToolGroundBased -----------------------------

namespace {

using BBEvent = std::array<uint32_t, 8>;
std::vector<BBEvent> gBBEvents;

struct TaggedObj {
    void **vt;
    uint32_t tag;
};

void *gFakeUnkVT[8];
void *gFakeWorldVT[80];
void *gFakeSettingsVT[16];
void *gFakeToolbarVT[56];
void *gFakeUndoMgrVT[8];
void *gFakeUndoableVT[20];
void *gFakeGlobalsVT[32];
void *gFakeObjTableVT[48];
void *gFakeDoorVT[96];
void *gFakeBhavVT[36];
void *gFakeStackCtxVT[20];
void *gFakeMainDoorVT[272];
void *gFakeGscVT[20];
void *gFakeUIBridgeVT[16];
void *gFakeSvcCVT[36];
void *gFakeMsgVT[8];
void *gFakeFwVT[8];
void *gFakeWinSGVT[50];
void *gFakeToolStrVT[8];

TaggedObj gFakeWorldObj{gFakeWorldVT, 100};
TaggedObj gFakeSettingsObj{gFakeSettingsVT, 200};
TaggedObj gFakeToolbarObj{gFakeToolbarVT, 300};
TaggedObj gFakeUndoMgrObj{gFakeUndoMgrVT, 400};
TaggedObj gFakeUndoableObj{gFakeUndoableVT, 500};
TaggedObj gFakeGlobalsObj{gFakeGlobalsVT, 600};
TaggedObj gFakeObjTableObj{gFakeObjTableVT, 700};
TaggedObj gFakeDoorObj{gFakeDoorVT, 800};
TaggedObj gFakeBhavObj{gFakeBhavVT, 810};
TaggedObj gFakeStackCtxObj{gFakeStackCtxVT, 820};
TaggedObj gFakeMainDoorObj{gFakeMainDoorVT, 830};
TaggedObj gFakeGscObj{gFakeGscVT, 900};
TaggedObj gFakeUIBridgeObj{gFakeUIBridgeVT, 910};
TaggedObj gFakeSvcCObj{gFakeSvcCVT, 920};
TaggedObj gFakeMsgObj{gFakeMsgVT, 930};
TaggedObj gFakeFwObj{gFakeFwVT, 940};
TaggedObj gFakeWinSGObj{gFakeWinSGVT, 950};
TaggedObj gFakeToolStrObj{gFakeToolStrVT, 960};

bool gBBSubDisabled = false;
bool gBBBaseDisabled = false;
bool gBBHasSettings = true;
bool gBBDoorExists = true;
uint16_t gBBTreeId = 7;
bool gBBRunTreeOk = true;
uint16_t gBBMainDoorId = 42;
bool gBBMainDoorExists = true;
std::vector<int16_t> gBBDisabledVec;
const std::vector<int16_t> *gBBDisabledVecPtr = &gBBDisabledVec;
bool gBBHasGsc = true;
void *gBBActiveFamily = nullptr;
bool gBBHasUIBridge = true;
uint32_t gBBSandboxAllowed = 0;
uint32_t gBBMsgType = 0x8ca297e2u;
int32_t gBBUndoCost = 0;
bool gBBHasSvcC = true;
bool gBBSvcCGetOk = true;
bool gBBIsInWorld = true;
bool gBBPickOk = true;
float gBBPickOut[3] = {1.0f, 2.0f, 0.0f};
int32_t gBBPickOutLevel = 3;
uint32_t gBBSelf50Ret = 0;
std::vector<BBEvent> gBBRefEvents;

uint32_t __fastcall BBAddRef(TaggedObj *self, void *)
{
    gBBRefEvents.push_back({1001, self->tag});
    return 1;
}
uint32_t __fastcall BBRelease(TaggedObj *self, void *)
{
    gBBRefEvents.push_back({1002, self->tag});
    return 0;
}
void *__fastcall BBWorldIsInWorld(TaggedObj *, void *, const float *pos)
{
    uint32_t bx, by, bl;
    std::memcpy(&bx, &pos[0], 4);
    std::memcpy(&by, &pos[1], 4);
    std::memcpy(&bl, &pos[2], 4);
    gBBEvents.push_back({10, bx, by, bl});
    return reinterpret_cast<void *>(gBBIsInWorld ? 1u : 0u);
}
bool __fastcall BBSettingsGetProp(TaggedObj *, void *, const GZString *key, cIGZAny *out)
{
    const bool isSub = (key->compare("aptSubLotSpecificToolsDisabled") == 0);
    const bool isBase = (key->compare("aptBaseLotSpecificToolsDisabled") == 0);
    gBBEvents.push_back({11, isSub ? 1u : (isBase ? 2u : 99u)});
    auto *const bytes = reinterpret_cast<uint8_t *>(out);
    if (isSub) bytes[4] = gBBSubDisabled ? 1u : 0u;
    if (isBase) bytes[4] = gBBBaseDisabled ? 1u : 0u;
    return true;
}
bool __fastcall BBFwGetService(TaggedObj *, void *, uint32_t sid, uint32_t iid, void **out)
{
    gBBEvents.push_back({12, sid, iid});
    if (gBBHasSettings && sid == 0x0ac1887eu && iid == 0x4bb0d269u) {
        *out = &gFakeSettingsObj;
        return true;
    }
    *out = nullptr;
    return false;
}
void *__fastcall BBToolbarGetUndoMgr(TaggedObj *, void *)
{
    gBBEvents.push_back({13});
    return &gFakeUndoMgrObj;
}
void *__fastcall BBGlobalsGetUIBridge(TaggedObj *, void *)
{
    gBBEvents.push_back({14});
    return gBBHasUIBridge ? &gFakeUIBridgeObj : nullptr;
}
void *__fastcall BBGlobalsGetGsc(TaggedObj *, void *)
{
    return gBBHasGsc ? &gFakeGscObj : nullptr;
}
void *__fastcall BBGlobalsGetObjTable(TaggedObj *, void *)
{
    gBBEvents.push_back({15});
    return &gFakeObjTableObj;
}
void *__fastcall BBObjTableFindGuid(TaggedObj *, void *, uint32_t guid)
{
    gBBEvents.push_back({16, guid});
    return gBBDoorExists ? &gFakeDoorObj : nullptr;
}
void *__fastcall BBObjTableFindId(TaggedObj *, void *, int32_t id)
{
    gBBEvents.push_back({17, static_cast<uint32_t>(id)});
    return gBBMainDoorExists ? &gFakeMainDoorObj : nullptr;
}
void *__fastcall BBDoorGetCtx(TaggedObj *, void *)
{
    gBBEvents.push_back({18});
    return &gFakeStackCtxObj;
}
uint16_t __fastcall BBDoorGetMainId(TaggedObj *, void *, uint32_t a)
{
    gBBEvents.push_back({19, a});
    return gBBMainDoorId;
}
uint16_t __fastcall BBDoorGetObjId(TaggedObj *, void *)
{
    gBBEvents.push_back({20});
    return 0x1234u;
}
void *__fastcall BBDoorGetBhav(TaggedObj *, void *)
{
    gBBEvents.push_back({21});
    return &gFakeBhavObj;
}
uint16_t __fastcall BBBhavFindTree(TaggedObj *, void *, const cRZString *name, uint32_t a2, uint32_t a3)
{
    gBBEvents.push_back({22, static_cast<uint32_t>(name->mString.size()), a2, a3,
                         static_cast<uint32_t>(name->mString.compare(*GameAddress<const char *>(0x1047b18)) == 0)});
    return gBBTreeId;
}
bool __fastcall BBCtxRunTree(TaggedObj *, void *, void *owner, uint32_t a2, uint32_t tid, uint32_t oid,
                             uint32_t argc, int32_t *stack, uint32_t a7, uint32_t a8)
{
    gBBEvents.push_back({23, owner == &gFakeBhavObj ? 1u : 0u, a2, tid, oid, argc,
                         stack ? static_cast<uint32_t>(stack[0]) : 99u, a7 | (a8 << 8)});
    return gBBRunTreeOk;
}
const std::vector<int16_t> *__fastcall BBMainDoorGetVec(TaggedObj *, void *, uint32_t a)
{
    gBBEvents.push_back({24, a});
    return gBBDisabledVecPtr;
}
void *__fastcall BBGscGetActiveFamily(TaggedObj *, void *)
{
    gBBEvents.push_back({25});
    return gBBActiveFamily;
}
uint32_t __fastcall BBUIBridgeSandbox(TaggedObj *, void *)
{
    gBBEvents.push_back({26});
    return gBBSandboxAllowed;
}
int32_t __fastcall BBUndoableGetCost(TaggedObj *, void *)
{
    gBBEvents.push_back({27});
    return gBBUndoCost;
}
void __fastcall BBUndoMgrPushAndDo(TaggedObj *, void *, void *u)
{
    gBBEvents.push_back({28, u == &gFakeUndoableObj ? 1u : 0u});
}
void __fastcall BBWinFloatCost(TaggedObj *, void *, int32_t amount)
{
    gBBEvents.push_back({29, static_cast<uint32_t>(amount)});
}
bool __fastcall BBSvcCGetStr(TaggedObj *, void *, uint32_t id, void **out)
{
    gBBEvents.push_back({30, id});
    if (gBBSvcCGetOk) {
        *out = &gFakeToolStrObj;
        return true;
    }
    *out = nullptr;
    return false;
}
uint32_t __fastcall BBMsgGetType(TaggedObj *, void *)
{
    gBBEvents.push_back({31});
    return gBBMsgType;
}
void __fastcall BBSelfSlot50(void *, void *)
{
    gBBEvents.push_back({40});
}
void __fastcall BBSelfSlot20(void *, void *, void *s, int32_t style)
{
    gBBEvents.push_back({41, s == &gFakeToolStrObj ? 1u : 0u, static_cast<uint32_t>(style)});
}
void __fastcall BBSelfSlot21(void *, void *, void *s, int32_t style)
{
    gBBEvents.push_back({42, s == &gFakeToolStrObj ? 1u : 0u, static_cast<uint32_t>(style)});
}
bool __fastcall BBSelfPickFloorOrTerrain(void *, void *, int32_t x, int32_t y, float *out, bool inc)
{
    gBBEvents.push_back({43, static_cast<uint32_t>(x), static_cast<uint32_t>(y), inc ? 1u : 0u});
    out[0] = gBBPickOut[0];
    out[1] = gBBPickOut[1];
    std::memcpy(&out[2], &gBBPickOutLevel, sizeof(gBBPickOutLevel));
    return gBBPickOk;
}
bool __fastcall BBSelfPickFloorAtLevel(void *, void *, int32_t x, int32_t y, int32_t level, float *out)
{
    gBBEvents.push_back({44, static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(level)});
    out[0] = gBBPickOut[0];
    out[1] = gBBPickOut[1];
    std::memcpy(&out[2], &gBBPickOutLevel, sizeof(gBBPickOutLevel));
    return gBBPickOk;
}
void __fastcall BBSelfSlot55(void *, void *, const GroundCursorPos *p)
{
    uint32_t bx, by;
    std::memcpy(&bx, &p->x, 4);
    std::memcpy(&by, &p->y, 4);
    gBBEvents.push_back({45, bx, by, static_cast<uint32_t>(p->level)});
}
void __fastcall BBSelfSlot56(void *, void *, const GroundCursorPos *p)
{
    uint32_t bx, by;
    std::memcpy(&bx, &p->x, 4);
    std::memcpy(&by, &p->y, 4);
    gBBEvents.push_back({46, bx, by, static_cast<uint32_t>(p->level)});
}
void __fastcall BBSelfSlot58(void *, void *, const GroundCursorPos *p)
{
    uint32_t bx, by;
    std::memcpy(&bx, &p->x, 4);
    std::memcpy(&by, &p->y, 4);
    gBBEvents.push_back({48, bx, by, static_cast<uint32_t>(p->level)});
}
void __fastcall BBSelfSlot59(void *, void *) { gBBEvents.push_back({49}); }
void __fastcall BBSelfSlot60(void *, void *) { gBBEvents.push_back({50}); }

void InitBBFakes()
{
    static bool ready = false;
    if (ready) return;
    ready = true;
    gBBEvents.reserve(256);
    gBBRefEvents.reserve(256);
    auto fillRef = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[1] = reinterpret_cast<void *>(&BBAddRef);
        vt[2] = reinterpret_cast<void *>(&BBRelease);
    };
    fillRef(gFakeUnkVT, 8);
    fillRef(gFakeWorldVT, 80);
    gFakeWorldVT[69] = reinterpret_cast<void *>(&BBWorldIsInWorld);
    fillRef(gFakeSettingsVT, 16);
    gFakeSettingsVT[9] = reinterpret_cast<void *>(&BBSettingsGetProp);
    fillRef(gFakeToolbarVT, 56);
    gFakeToolbarVT[47] = reinterpret_cast<void *>(&BBToolbarGetUndoMgr);
    fillRef(gFakeUndoMgrVT, 8);
    gFakeUndoMgrVT[4] = reinterpret_cast<void *>(&BBUndoMgrPushAndDo);
    fillRef(gFakeUndoableVT, 20);
    gFakeUndoableVT[13] = reinterpret_cast<void *>(&BBUndoableGetCost);
    fillRef(gFakeGlobalsVT, 32);
    gFakeGlobalsVT[15] = reinterpret_cast<void *>(&BBGlobalsGetUIBridge);
    gFakeGlobalsVT[23] = reinterpret_cast<void *>(&BBGlobalsGetGsc);
    gFakeGlobalsVT[26] = reinterpret_cast<void *>(&BBGlobalsGetObjTable);
    fillRef(gFakeObjTableVT, 48);
    gFakeObjTableVT[29] = reinterpret_cast<void *>(&BBObjTableFindId);
    gFakeObjTableVT[42] = reinterpret_cast<void *>(&BBObjTableFindGuid);
    fillRef(gFakeDoorVT, 96);
    gFakeDoorVT[6] = reinterpret_cast<void *>(&BBDoorGetCtx);
    gFakeDoorVT[19] = reinterpret_cast<void *>(&BBDoorGetMainId);
    gFakeDoorVT[47] = reinterpret_cast<void *>(&BBDoorGetObjId);
    gFakeDoorVT[89] = reinterpret_cast<void *>(&BBDoorGetBhav);
    fillRef(gFakeBhavVT, 36);
    gFakeBhavVT[31] = reinterpret_cast<void *>(&BBBhavFindTree);
    fillRef(gFakeStackCtxVT, 20);
    gFakeStackCtxVT[15] = reinterpret_cast<void *>(&BBCtxRunTree);
    fillRef(gFakeMainDoorVT, 272);
    gFakeMainDoorVT[265] = reinterpret_cast<void *>(&BBMainDoorGetVec);
    fillRef(gFakeGscVT, 20);
    gFakeGscVT[14] = reinterpret_cast<void *>(&BBGscGetActiveFamily);
    fillRef(gFakeUIBridgeVT, 16);
    gFakeUIBridgeVT[9] = reinterpret_cast<void *>(&BBUIBridgeSandbox);
    fillRef(gFakeSvcCVT, 36);
    gFakeSvcCVT[32] = reinterpret_cast<void *>(&BBSvcCGetStr);
    fillRef(gFakeMsgVT, 8);
    gFakeMsgVT[4] = reinterpret_cast<void *>(&BBMsgGetType);
    fillRef(gFakeFwVT, 8);
    gFakeFwVT[5] = reinterpret_cast<void *>(&BBFwGetService);
    fillRef(gFakeWinSGVT, 50);
    gFakeWinSGVT[45] = reinterpret_cast<void *>(&BBWinFloatCost);
    fillRef(gFakeToolStrVT, 8);
}

struct BBServicesGuard {
    void *savedWorld;
    void *savedTb;
    void *savedFw;
    void *savedGlob;
    void *savedGsc;
    void *savedSvcC;
    uint32_t savedStyle;
    BBServicesGuard()
    {
        InitBBFakes();
        savedWorld = *GameAddress<void *>(0x10cc45c);
        savedTb = *GameAddress<void *>(0x10cc28c);
        savedFw = *GameAddress<void *>(0x10c9378);
        savedGlob = *GameAddress<void *>(0x10cc288);
        savedGsc = *GameAddress<void *>(0x10cc2a8);
        savedSvcC = *GameAddress<void *>(0x10cc290);
        savedStyle = *GameAddress<uint32_t>(0x10dec68);
        *GameAddress<void *>(0x10cc45c) = &gFakeWorldObj;
        *GameAddress<void *>(0x10cc28c) = &gFakeToolbarObj;
        *GameAddress<void *>(0x10c9378) = &gFakeFwObj;
        *GameAddress<void *>(0x10cc288) = &gFakeGlobalsObj;
        *GameAddress<void *>(0x10cc2a8) = gBBHasGsc ? &gFakeGscObj : nullptr;
        *GameAddress<void *>(0x10cc290) = gBBHasSvcC ? &gFakeSvcCObj : nullptr;
    }
    ~BBServicesGuard()
    {
        *GameAddress<void *>(0x10cc45c) = savedWorld;
        *GameAddress<void *>(0x10cc28c) = savedTb;
        *GameAddress<void *>(0x10c9378) = savedFw;
        *GameAddress<void *>(0x10cc288) = savedGlob;
        *GameAddress<void *>(0x10cc2a8) = savedGsc;
        *GameAddress<void *>(0x10cc290) = savedSvcC;
        *GameAddress<uint32_t>(0x10dec68) = savedStyle;
    }
};

} // namespace

DIFF_TEST(ts_user_buybuild_4way_and_ctor, 0x78dfab)
{
    InitBBFakes();
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x78dfab);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x78dff9);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x78e102);

    // Direct non-deleting dtor parity (0x78dff9 vs Destruct adapter) on populated objects.
    const std::vector<BBEvent> expectedDirectRefOrder = {{1002, 100}, {1002, 950}};
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            int64_t liveBlocks = 0;
            bool refOrderOk = false;
            {
                AllocationCounter alloc;
                gBBRefEvents.clear();
                alignas(8) uint8_t buf[sizeof(cTSUserToolBuyBuild)];
                auto *obj = reinterpret_cast<cTSUserToolBuyBuild *>(buf);
                if (ctorOurs) {
                    cTSUserToolBuyBuildAdapters::Construct(obj, nullptr);
                } else {
                    origCtor(obj);
                }
                obj->mDisabledObjectIds.push_back(11);
                obj->mBlockedEvents.insert(3);
                obj->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&gFakeWorldObj);
                obj->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gFakeWinSGObj);
                if (dtorOurs) {
                    cTSUserToolBuyBuildAdapters::Destruct(obj, nullptr);
                } else {
                    origDtor(obj);
                }
                refOrderOk = (gBBRefEvents == expectedDirectRefOrder);
                liveBlocks = alloc.Blocks();
            }
            ++ctx.cases;
            if (!refOrderOk || liveBlocks != 0) {
                ctx.Fail("BuyBuild direct dtor 0x78dff9 mismatch (c=%d d=%d refOk=%d blocks=%lld)", ctorOurs, dtorOurs,
                         refOrderOk, static_cast<long long>(liveBlocks));
            }
        }
    }

    // 4-way (orig/ours ctor) x (orig/ours deleting dtor) x (flags 0/1) on populated objects.
    gBBRefEvents.reserve(64);
    const std::vector<BBEvent> expectedRefOrder = {
        {1002, 100}, // Assign(nullptr) releases mWorldDB
        {1002, 950}, // base ~cTSUserToolBase releases mSceneGraphWin
    };
    const cTSUserToolBuyBuild refObj;
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            for (uint32_t flags = 0; flags <= 1; ++flags) {
                int64_t liveBlocks = 0;
                bool vtableWordMatch = false;
                bool refOrderOk = false;
                uint32_t deleteCalls = 0;
                {
                    AllocationCounter alloc;
                    gBBRefEvents.clear();
                    void *mem = ::operator new(sizeof(cTSUserToolBuyBuild));
                    auto *obj = static_cast<cTSUserToolBuyBuild *>(mem);
                    if (ctorOurs) {
                        cTSUserToolBuyBuildAdapters::Construct(obj, nullptr);
                    } else {
                        origCtor(obj);
                    }
                    const bool ctorFieldsOk = obj->mDisabledObjectIds.empty() && !obj->mAptSubLotToolsDisabled &&
                                              !obj->mAptBaseLotToolsDisabled && !obj->mAptToolsDisabled &&
                                              obj->mAptDoorObjectId == 0xffffu && obj->mWorldDB == nullptr &&
                                              obj->mUndoManager == nullptr && obj->mUnidentified4C == 0 &&
                                              !obj->mSuppressUndoCost;
                    vtableWordMatch = ctorFieldsOk && vtpair::SameBytes(obj, &refObj, 4);
                    // Populate mDisabledObjectIds (CRT), mBlockedEvents (CRT set), mWorldDB, mSceneGraphWin.
                    obj->mDisabledObjectIds.push_back(11);
                    obj->mDisabledObjectIds.push_back(22);
                    obj->mBlockedEvents.insert(3);
                    obj->mBlockedEvents.insert(7);
                    obj->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&gFakeWorldObj);
                    obj->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gFakeWinSGObj);
                    obj->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&gFakeUndoMgrObj);

                    if (dtorOurs) {
                        cTSUserToolBuyBuildAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDelDtor(obj, flags);
                    }
                    if (flags == 0) {
                        ::operator delete(mem, sizeof(cTSUserToolBuyBuild));
                    }
                    refOrderOk = (gBBRefEvents == expectedRefOrder);
                    liveBlocks = alloc.Blocks();
                }
                {
                    void *mem = ::operator new(sizeof(cTSUserToolBuyBuild));
                    auto *obj = static_cast<cTSUserToolBuyBuild *>(mem);
                    if (ctorOurs) {
                        cTSUserToolBuyBuildAdapters::Construct(obj, nullptr);
                    } else {
                        origCtor(obj);
                    }
                    shape::DeleteRecorder del;
                    del.Begin();
                    if (dtorOurs) {
                        cTSUserToolBuyBuildAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDelDtor(obj, flags);
                    }
                    del.End();
                    deleteCalls = del.Deleted(mem) ? 1u : 0u;
                    del.Release();
                    if (flags == 0) ::operator delete(mem, sizeof(cTSUserToolBuyBuild));
                }
                ++ctx.cases;
                if (!vtableWordMatch || !refOrderOk || liveBlocks != 0 || deleteCalls != flags) {
                    ctx.Fail("BuyBuild 4-way mismatch (c=%d d=%d f=%u ok=%d ref=%d blocks=%lld del=%u)", ctorOurs,
                             dtorOurs, flags, vtableWordMatch, refOrderOk, static_cast<long long>(liveBlocks),
                             deleteCalls);
                }
            }
        }
    }
}

DIFF_TEST(ts_user_buybuild_vf4, 0x78e15f)
{
    svcfx::AllocatorScope allocator;
    InitBBFakes();
    auto origInit = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x78e15f);
    for (int sub = 0; sub <= 1; ++sub) {
        for (int base = 0; base <= 1; ++base) {
            for (int hasSettings : {0, 1}) {
                for (int hasDoor : {0, 1}) {
                    for (uint16_t treeId : {uint16_t(0), uint16_t(7)}) {
                        for (int runOk : {0, 1}) {
                            for (int mainOk : {0, 1}) {
                                for (int vecMode : {0, 1, 2}) {
                                    if ((sub == 0 && base == 0) &&
                                        (hasDoor == 0 || treeId == 0 || runOk == 0 || mainOk == 0 || vecMode != 0))
                                        continue;
                                    for (int gscMode : {0, 1, 2}) {
                                        for (int uiMode : {0, 1, 2}) {
                                            if (gscMode == 2 && uiMode != 0) continue;
                                            gBBSubDisabled = (sub != 0);
                                            gBBBaseDisabled = (base != 0);
                                            gBBHasSettings = (hasSettings != 0);
                                            gBBDoorExists = (hasDoor != 0);
                                            gBBTreeId = treeId;
                                            gBBRunTreeOk = (runOk != 0);
                                            gBBMainDoorExists = (mainOk != 0);
                                            gBBDisabledVec.clear();
                                            if (vecMode == 2) {
                                                gBBDisabledVec = {-5, 12, 300};
                                                gBBDisabledVecPtr = &gBBDisabledVec;
                                            } else if (vecMode == 1) {
                                                gBBDisabledVecPtr = &gBBDisabledVec;
                                            } else {
                                                gBBDisabledVecPtr = nullptr;
                                            }
                                            gBBHasGsc = (gscMode != 0);
                                            gBBActiveFamily = (gscMode == 2) ? &gFakeGscObj : nullptr;
                                            gBBHasUIBridge = (uiMode != 0);
                                            gBBSandboxAllowed = (uiMode == 2) ? 1u : 0u;

                                            BBServicesGuard guard;
                                            cTSUserToolBuyBuild a, b;
                                            a.mDisabledObjectIds.push_back(999);
                                            b.mDisabledObjectIds.push_back(999);
                                            a.mAptDoorObjectId = b.mAptDoorObjectId = 0x1111u;

                                            gBBEvents.clear();
                                            gBBRefEvents.clear();
                                            const uint8_t ra = origInit(&a, 0);
                                            const auto ea = gBBEvents;
                                            const auto refa = gBBRefEvents;

                                            gBBEvents.clear();
                                            gBBRefEvents.clear();
                                            const uint8_t rb =
                                                cTSUserToolBuyBuildAdapters::Init(&b, nullptr, 0) ? 1u : 0u;
                                            const auto eb = gBBEvents;
                                            const auto refb = gBBRefEvents;

                                            ++ctx.cases;
                                            if (ra != rb || ea != eb || refa != refb ||
                                                a.mAptSubLotToolsDisabled != b.mAptSubLotToolsDisabled ||
                                                a.mAptBaseLotToolsDisabled != b.mAptBaseLotToolsDisabled ||
                                                a.mAptToolsDisabled != b.mAptToolsDisabled ||
                                                a.mAptDoorObjectId != b.mAptDoorObjectId ||
                                                a.mDisabledObjectIds != b.mDisabledObjectIds ||
                                                a.mWorldDB != b.mWorldDB || a.mUndoManager != b.mUndoManager ||
                                                a.mSuppressUndoCost != b.mSuppressUndoCost) {
                                                ctx.Fail("BuyBuild vf4 mismatch (sub=%d base=%d set=%d door=%d tid=%u run=%d main=%d vec=%d gsc=%d ui=%d r=%u/%u ev=%d ref=%d sub=%d/%d base=%d/%d dis=%d/%d id=%x/%x sup=%d/%d w=%d um=%d)",
                                                         sub, base, hasSettings, hasDoor, treeId, runOk, mainOk, vecMode,
                                                         gscMode, uiMode, ra, rb, ea == eb, refa == refb,
                                                         a.mAptSubLotToolsDisabled, b.mAptSubLotToolsDisabled,
                                                         a.mAptBaseLotToolsDisabled, b.mAptBaseLotToolsDisabled,
                                                         a.mAptToolsDisabled, b.mAptToolsDisabled,
                                                         a.mAptDoorObjectId, b.mAptDoorObjectId,
                                                         a.mSuppressUndoCost, b.mSuppressUndoCost,
                                                         a.mWorldDB == b.mWorldDB, a.mUndoManager == b.mUndoManager);
                                                return;
                                            }
                                            // Avoid double-Release of fake world DB in local dtor.
                                            a.mWorldDB = nullptr;
                                            b.mWorldDB = nullptr;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

DIFF_TEST(ts_user_buybuild_vf10_52_53_54, 0x78e56c)
{
    InitBBFakes();
    auto origVf10 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x78e56c);
    auto origVf52 = ctx.Original<nTSSG::cIObject *(__thiscall *)(void *, int32_t, int32_t, float *, float *)>(0x78e67b);
    auto origVf53 = ctx.Original<void(__thiscall *)(void *, cITSUserToolUndoable *)>(0x78e9e6);
    auto origVf54 = ctx.Original<void(__thiscall *)(void *, bool)>(0x78e766);

    void *buyVT[55];
    std::memcpy(buyVT, ctx.image.At(cTSUserToolBuyBuild::kVTable), sizeof(buyVT));
    buyVT[50] = reinterpret_cast<void *>(&BBSelfSlot50);
    buyVT[20] = reinterpret_cast<void *>(&BBSelfSlot20);
    buyVT[21] = reinterpret_cast<void *>(&BBSelfSlot21);

    // vf10 (0x78e56c)
    for (uint32_t msgType : {0u, 0x8ca297e2u, 0x12345678u}) {
        for (bool down : {false, true}) {
            gBBMsgType = msgType;
            cTSUserToolBuyBuild a, b;
            StoreWord(reinterpret_cast<uint8_t *>(&a), reinterpret_cast<uintptr_t>(buyVT));
            StoreWord(reinterpret_cast<uint8_t *>(&b), reinterpret_cast<uintptr_t>(buyVT));
            a.mButtonDown = b.mButtonDown = down;
            a.mUnidentified4C = b.mUnidentified4C = 0;

            gBBEvents.clear();
            const uint8_t ra = origVf10(&a, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gFakeMsgObj)), 0);
            const auto ea = gBBEvents;
            gBBEvents.clear();
            const uint8_t rb = static_cast<uint8_t>(cTSUserToolBuyBuildAdapters::UnidentifiedSlot10(
                &b, nullptr, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gFakeMsgObj)), 0));
            const auto eb = gBBEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb || a.mUnidentified4C != b.mUnidentified4C)
                ctx.Fail("BuyBuild vf10 mismatch (msg=%x down=%d)", msgType, down);
        }
    }

    // vf52 (0x78e67b): calls PickObject(x, y, true, outPoint, outHitDist)
    {
        float ptA[3]{}, ptB[3]{}, dA = 0.0f, dB = 0.0f;
        uint8_t delFake[kDelSize]{};
        SetUpTables(ctx);
        StoreWord(delFake, reinterpret_cast<uintptr_t>(gDelVT));
        cTSUserToolBuyBuild a, b;
        a.mSceneGraphWin = b.mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(delFake);
        gRet[kDel23] = 0x55667788u;
        gEvents.clear();
        auto *ra = origVf52(&a, 11, 22, ptA, &dA);
        const auto ea = gEvents;
        gEvents.clear();
        auto *rb = cTSUserToolBuyBuildAdapters::PickObjectNear(&b, nullptr, 11, 22, ptB, &dB);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea.size() != eb.size() || ea.empty() || ea[0][0] != eb[0][0] || ea[0][2] != eb[0][2] ||
            ea[0][3] != eb[0][3] || ea[0][4] != eb[0][4] || ea[0][4] != 1u)
            ctx.Fail("BuyBuild vf52 mismatch");
        a.mSceneGraphWin = nullptr;
        b.mSceneGraphWin = nullptr;
    }

    // vf53 (0x78e9e6)
    for (bool suppress : {false, true}) {
        for (int32_t cost : {0, 125, -40}) {
            for (bool hasWin : {false, true}) {
                gBBUndoCost = cost;
                cTSUserToolBuyBuild a, b;
                StoreWord(reinterpret_cast<uint8_t *>(&a), reinterpret_cast<uintptr_t>(buyVT));
                StoreWord(reinterpret_cast<uint8_t *>(&b), reinterpret_cast<uintptr_t>(buyVT));
                a.mSuppressUndoCost = b.mSuppressUndoCost = suppress;
                a.mUndoManager = b.mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&gFakeUndoMgrObj);
                a.mSceneGraphWin = b.mSceneGraphWin =
                    hasWin ? reinterpret_cast<cITSWinSceneGraph *>(&gFakeWinSGObj) : nullptr;
                gBBEvents.clear();
                origVf53(&a, reinterpret_cast<cITSUserToolUndoable *>(&gFakeUndoableObj));
                const auto ea = gBBEvents;
                gBBEvents.clear();
                cTSUserToolBuyBuildAdapters::PushUndoable(&b, nullptr,
                                                          reinterpret_cast<cITSUserToolUndoable *>(&gFakeUndoableObj));
                const auto eb = gBBEvents;
                ++ctx.cases;
                if (ea != eb)
                    ctx.Fail("BuyBuild vf53 mismatch (sup=%d cost=%d win=%d)", suppress, cost, hasWin);
                a.mSceneGraphWin = nullptr;
                b.mSceneGraphWin = nullptr;
            }
        }
    }

    // vf54 (0x78e766)
    for (bool hasSvc : {false, true}) {
        for (bool getOk : {false, true}) {
            for (bool atCenter : {false, true}) {
                gBBHasSvcC = hasSvc;
                gBBSvcCGetOk = getOk;
                BBServicesGuard guard;
                *GameAddress<uint32_t>(0x10dec68) = atCenter ? 5u : 9u;
                cTSUserToolBuyBuild a, b;
                StoreWord(reinterpret_cast<uint8_t *>(&a), reinterpret_cast<uintptr_t>(buyVT));
                StoreWord(reinterpret_cast<uint8_t *>(&b), reinterpret_cast<uintptr_t>(buyVT));
                gBBEvents.clear();
                gBBRefEvents.clear();
                origVf54(&a, atCenter);
                const auto ea = gBBEvents;
                const auto refa = gBBRefEvents;
                gBBEvents.clear();
                gBBRefEvents.clear();
                cTSUserToolBuyBuildAdapters::ShowErrorTooltip(&b, nullptr, atCenter);
                const auto eb = gBBEvents;
                const auto refb = gBBRefEvents;
                ++ctx.cases;
                if (ea != eb || refa != refb)
                    ctx.Fail("BuyBuild vf54 mismatch (svc=%d ok=%d ctr=%d)", hasSvc, getOk, atCenter);
            }
        }
    }
}

DIFF_TEST(ts_user_ground_4way_and_slots, 0x78eabd)
{
    InitBBFakes();
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x78eabd);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x78eb0e);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x78eb1d);

    // Direct non-deleting dtor parity (0x78eb0e vs Destruct adapter) on populated objects.
    const std::vector<BBEvent> expectedDirectGroundRefOrder = {{1002, 100}, {1002, 950}};
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            int64_t liveBlocks = 0;
            bool ok = false;
            {
                AllocationCounter alloc;
                gBBRefEvents.clear();
                alignas(8) uint8_t buf[sizeof(cTSUserToolGroundBased)];
                auto *obj = reinterpret_cast<cTSUserToolGroundBased *>(buf);
                if (ctorOurs) {
                    cTSUserToolGroundBasedAdapters::Construct(obj, nullptr);
                } else {
                    origCtor(obj);
                }
                obj->mDisabledObjectIds.push_back(42);
                obj->mBlockedEvents.insert(9);
                obj->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&gFakeWorldObj);
                obj->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gFakeWinSGObj);
                obj->mCursorOnLot = 1;
                if (dtorOurs) {
                    cTSUserToolGroundBasedAdapters::Destruct(obj, nullptr);
                } else {
                    origDtor(obj);
                }
                ok = (obj->mCursorOnLot == 0) && (gBBRefEvents == expectedDirectGroundRefOrder);
                liveBlocks = alloc.Blocks();
            }
            ++ctx.cases;
            if (!ok || liveBlocks != 0) {
                ctx.Fail("GroundBased direct dtor 0x78eb0e mismatch (c=%d d=%d ok=%d blocks=%lld)", ctorOurs, dtorOurs,
                         ok, static_cast<long long>(liveBlocks));
            }
        }
    }
    auto origVf42 = ctx.Original<void(__thiscall *)(void *, uint32_t, const int32_t *)>(0x78eb62);
    auto origVf43 = ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x78ec25);
    auto origVf45 = ctx.Original<void(__thiscall *)(void *, const int32_t *)>(0x78ec75);
    auto origVf48 = ctx.Original<void(__thiscall *)(void *)>(0x78ec6d);
    auto origVf61 = ctx.Original<void(__thiscall *)(void *, const GroundCursorPos *)>(0x67ebca);

    // 4-way (orig/ours ctor) x (orig/ours deleting dtor) x (flags 0/1) on populated objects.
    gBBRefEvents.reserve(64);
    const std::vector<BBEvent> expectedGroundRefOrder = {{1002, 100}, {1002, 950}};
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            for (uint32_t flags = 0; flags <= 1; ++flags) {
                int64_t liveBlocks = 0;
                bool ok = false;
                uint32_t deleteCalls = 0;
                {
                    AllocationCounter alloc;
                    gBBRefEvents.clear();
                    void *mem = ::operator new(sizeof(cTSUserToolGroundBased));
                    auto *obj = static_cast<cTSUserToolGroundBased *>(mem);
                    if (ctorOurs) {
                        cTSUserToolGroundBasedAdapters::Construct(obj, nullptr);
                    } else {
                        origCtor(obj);
                    }
                    ok = obj->mCursorOnLot == 0 && obj->mCursorPos.x == -1.0f && obj->mCursorPos.y == -1.0f &&
                         obj->mCursorPos.level == 0 && !obj->mHasValidPos && !obj->mLockFloorLevel &&
                         obj->mButtonMask == 1u;
                    obj->mDisabledObjectIds.push_back(42);
                    obj->mBlockedEvents.insert(9);
                    obj->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&gFakeWorldObj);
                    obj->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gFakeWinSGObj);
                    obj->mCursorOnLot = 1;

                    if (dtorOurs) {
                        cTSUserToolGroundBasedAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDelDtor(obj, flags);
                    }
                    if (flags == 0) ::operator delete(mem, sizeof(cTSUserToolGroundBased));
                    ok = ok && (gBBRefEvents == expectedGroundRefOrder);
                    liveBlocks = alloc.Blocks();
                }
                {
                    void *mem = ::operator new(sizeof(cTSUserToolGroundBased));
                    auto *obj = static_cast<cTSUserToolGroundBased *>(mem);
                    if (ctorOurs) {
                        cTSUserToolGroundBasedAdapters::Construct(obj, nullptr);
                    } else {
                        origCtor(obj);
                    }
                    shape::DeleteRecorder del;
                    del.Begin();
                    if (dtorOurs) {
                        cTSUserToolGroundBasedAdapters::DeletingDestructor(obj, nullptr, flags);
                    } else {
                        origDelDtor(obj, flags);
                    }
                    del.End();
                    deleteCalls = del.Deleted(mem) ? 1u : 0u;
                    del.Release();
                    if (flags == 0) ::operator delete(mem, sizeof(cTSUserToolGroundBased));
                }
                ++ctx.cases;
                if (!ok || liveBlocks != 0 || deleteCalls != flags) {
                    ctx.Fail("GroundBased 4-way mismatch (c=%d d=%d f=%u ok=%d blocks=%lld del=%u)", ctorOurs, dtorOurs,
                             flags, ok, static_cast<long long>(liveBlocks), deleteCalls);
                }
            }
        }
    }

    // vf42, vf43, vf45, vf48, vf61
    void *gbVT[63];
    std::memcpy(gbVT, ctx.image.At(cTSUserToolGroundBased::kVTable), sizeof(gbVT));
    gbVT[31] = reinterpret_cast<void *>(&BBSelfPickFloorOrTerrain);
    gbVT[32] = reinterpret_cast<void *>(&BBSelfPickFloorAtLevel);
    gbVT[55] = reinterpret_cast<void *>(&BBSelfSlot55);
    gbVT[56] = reinterpret_cast<void *>(&BBSelfSlot56);
    gbVT[58] = reinterpret_cast<void *>(&BBSelfSlot58);
    gbVT[59] = reinterpret_cast<void *>(&BBSelfSlot59);
    gbVT[60] = reinterpret_cast<void *>(&BBSelfSlot60);

    const int32_t pt[2] = {320, 240};
    for (bool down : {false, true}) {
        for (bool lock : {false, true}) {
            for (bool valid : {false, true}) {
                for (bool pickOk : {false, true}) {
                    for (bool inWorld : {false, true}) {
                        for (uint8_t u50 : {uint8_t(0), uint8_t(1)}) {
                            gBBPickOk = pickOk;
                            gBBIsInWorld = inWorld;
                            gBBPickOut[0] = 12.5f;
                            gBBPickOut[1] = -3.25f;
                            gBBPickOutLevel = 2;
                            cTSUserToolGroundBased a, b;
                            StoreWord(reinterpret_cast<uint8_t *>(&a), reinterpret_cast<uintptr_t>(gbVT));
                            StoreWord(reinterpret_cast<uint8_t *>(&b), reinterpret_cast<uintptr_t>(gbVT));
                            a.mWorldDB = b.mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&gFakeWorldObj);
                            a.mButtonDown = b.mButtonDown = down;
                            a.mLockFloorLevel = b.mLockFloorLevel = lock ? 1u : 0u;
                            a.mHasValidPos = b.mHasValidPos = valid;
                            a.mCursorOnLot = b.mCursorOnLot = u50;
                            a.mCursorPos = b.mCursorPos = {5.0f, 6.0f, 4};

                            gBBEvents.clear();
                            origVf42(&a, 0, pt);
                            const auto ea = gBBEvents;
                            gBBEvents.clear();
                            cTSUserToolGroundBasedAdapters::OnButtonEvent(&b, nullptr, 0, pt);
                            const auto eb = gBBEvents;
                            ++ctx.cases;
                            if (ea != eb || a.mHasValidPos != b.mHasValidPos ||
                                std::memcmp(&a.mCursorPos, &b.mCursorPos, sizeof(GroundCursorPos)) != 0)
                                ctx.Fail("GroundBased vf42 mismatch");
                            a.mWorldDB = nullptr;
                            b.mWorldDB = nullptr;
                        }
                    }
                }
            }
        }
    }

    for (bool valid : {false, true}) {
        for (bool down : {false, true}) {
            cTSUserToolGroundBased a, b;
            StoreWord(reinterpret_cast<uint8_t *>(&a), reinterpret_cast<uintptr_t>(gbVT));
            StoreWord(reinterpret_cast<uint8_t *>(&b), reinterpret_cast<uintptr_t>(gbVT));
            a.mHasValidPos = b.mHasValidPos = valid;
            a.mButtonDown = b.mButtonDown = down;
            a.mCursorPos = b.mCursorPos = {7.0f, 8.0f, 1};

            gBBEvents.clear();
            origVf43(&a, pt);
            const auto ea43 = gBBEvents;
            gBBEvents.clear();
            cTSUserToolGroundBasedAdapters::OnEventDown(&b, nullptr, pt);
            const auto eb43 = gBBEvents;

            gBBEvents.clear();
            origVf45(&a, pt);
            const auto ea45 = gBBEvents;
            gBBEvents.clear();
            cTSUserToolGroundBasedAdapters::OnEventMove(&b, nullptr, pt);
            const auto eb45 = gBBEvents;

            gBBEvents.clear();
            origVf48(&a);
            const auto ea48 = gBBEvents;
            gBBEvents.clear();
            cTSUserToolGroundBasedAdapters::OnEventCancel(&b, nullptr);
            const auto eb48 = gBBEvents;

            ++ctx.cases;
            if (ea43 != eb43 || ea45 != eb45 || ea48 != eb48)
                ctx.Fail("GroundBased vf43/45/48 mismatch (valid=%d down=%d)", valid, down);
        }
    }

    // vf61 (0x67ebca)
    {
        cTSUserToolGroundBased a, b;
        const GroundCursorPos pos{1.5f, -2.5f, 3};
        origVf61(&a, &pos);
        cTSUserToolGroundBasedAdapters::SetCursorPos(&b, nullptr, &pos);
        ++ctx.cases;
        if (!a.mHasValidPos || !b.mHasValidPos ||
            std::memcmp(&a.mCursorPos, &b.mCursorPos, sizeof(GroundCursorPos)) != 0)
            ctx.Fail("GroundBased vf61 mismatch");
    }
}
