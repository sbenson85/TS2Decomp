// Differential tests for the three cTSUIWinListBox-derived wrapper classes
// (src/ui/cTSUIWinListBox.h / .cpp):
//   cTSUIWinListBox (8B, vtable 0xe02aa4, 2 slots): 0x7d58e8 ctor, 0x7d59bd Init, 0x7d590e GetCellStyle,
//     0x7d59a7 IsListBoxEmpty; helpers 0x744ac0 GetNumericProperty, 0x744b34 ParseColorProperty thunk.
//   cTSWinSimListBox (0x40B, vtable 0xe03210): 0x7da30a ctor, 0x7da367 dtor, 0x7da6c3 Init,
//     0x7da41a GetSimListIconKey (via Init), 0x6ecdb8 CompareNeighborsByName.
//   cTSWinLearnedBehaviorsListBox (0x14B, primary 0xe02ab4, secondary 0xe02ac0): 0x7d5d9a ctor,
//     0x7d5de4 dtor, 0x7d600c Init, 0x7d5e3d DeletingDtor, 0x7d5e5c Refresh,
//     0x7d4eaa QueryBehaviorListA, 0x7d4ef6 QueryBehaviorListB.
//   Also covered: 0x60d915 FreeLocalServiceRefVector (via Refresh).
//
// Narrowings:
//   - Init tests run without a live cIGZWinCtrlMgr (the service is unavailable in the diff-test
//     environment), so the font slot is exercised via the null-ctrlMgr path only.
//   - IsListBoxEmpty: null mListBox branch tested without mocking all 63 cITSWinListBox vtable slots.
//   - ParseColorProperty (0x744b8f): writes only the low 24 bits (RGB) into *out, leaving the high
//     byte (alpha) from the caller's pre-initialisation unchanged.  Init always pre-initialises
//     'colour' to kDefaultBgColor (alpha=0xff), so only the RGB portion is effectively overridden.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinListBox.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

// ── Recording primitive ─────────────────────────────────────────────────────

using Word = uint32_t;
using Log  = std::vector<Word>;

Log gLog;
void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0) { gLog.push_back(tag); gLog.push_back(a); gLog.push_back(b); gLog.push_back(c); }

// ── Fake cIGZWin (GetWidth at slot 49, GetHeight at slot 50) ───────────────

static void __fastcall FakeNoOp(void *, void *);  // defined below

static constexpr size_t kWinSlots = 173;
static void *gWinVt[kWinSlots];

struct FakeWin {
    void **vptr = gWinVt;
    int32_t width  = 300;
    int32_t height = 200;  // ≠ width so GetHeight vs GetWidth mutants are distinguishable
};

static int32_t __fastcall FakeWinGetWidth(FakeWin *self, void *)  { return self->width; }
static int32_t __fastcall FakeWinGetHeight(FakeWin *self, void *) { return self->height; }

static void InitWinVt()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (size_t i = 0; i < kWinSlots; ++i) gWinVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gWinVt[49] = reinterpret_cast<void *>(&FakeWinGetWidth);  // GetWidth
    gWinVt[50] = reinterpret_cast<void *>(&FakeWinGetHeight); // GetHeight
}

// ── Fake cITSWinListBox (63 usable slots + 3 cIGZUnknown) ──────────────────

// We model cITSWinListBox vtable as cIGZUnknown(0,1,2) + cITSWinListBox(3..65).
// The vtable has 66 entries total (63 + 3 inherited).
static constexpr size_t kLBSlots = 66;
static void *gListBoxVt[kLBSlots];

struct FakeListBox {
    void   **vptr = gListBoxVt;
    uint32_t refs = 1;
    FakeWin  win;
    uint32_t rowHeight = 20;
    uint32_t rowCount  = 0;
};

static uint32_t __fastcall FBLB_AddRef(FakeListBox *self, void *)
{
    Emit(0x200, ++self->refs);
    return self->refs;
}
static uint32_t __fastcall FBLB_Release(FakeListBox *self, void *)
{
    Emit(0x201, --self->refs);
    return self->refs;
}
static cIGZWin *__fastcall FBLB_AsIGZWin(FakeListBox *self, void *)      { return reinterpret_cast<cIGZWin *>(&self->win); }
static bool     __fastcall FBLB_SetVisibleRowCount(FakeListBox *, void *, uint32_t n) { Emit(0x204, n); return true; }
static bool     __fastcall FBLB_SetRowHeight(FakeListBox *self, void *, uint32_t h)   { self->rowHeight = h; Emit(0x205, h); return true; }
static bool     __fastcall FBLB_SetFont(FakeListBox *, void *, void *)                { Emit(0x206); return true; }
static bool     __fastcall FBLB_SetTransparentBg(FakeListBox *, void *, bool t)       { Emit(0x207, t ? 1u : 0u); return true; }
static uint32_t __fastcall FBLB_GetVisibleRowCount(FakeListBox *, void *)             { return 0; }
static uint32_t __fastcall FBLB_GetRowHeight(FakeListBox *self, void *)               { return self->rowHeight; }
static bool     __fastcall FBLB_AddColumn(FakeListBox *, void *, uint32_t w)          { Emit(0x20d, w); return true; }
static uint32_t __fastcall FBLB_GetRowCount(FakeListBox *self, void *)                { return self->rowCount; }
static bool     __fastcall FBLB_AddTextRow(FakeListBox *, void *, const cIGZString *s, void *, uint32_t cd, uint32_t key)
{
    Emit(0x216, s ? static_cast<uint32_t>(s->Strlen()) : 0u, cd, key);
    return true;
}
static bool     __fastcall FBLB_ClearRows(FakeListBox *self, void *, bool send)       { self->rowCount = 0; Emit(0x21a, send ? 1u : 0u); return true; }
static bool     __fastcall FBLB_GetCellText(FakeListBox *, void *, uint32_t, uint32_t, cIGZString *out)
{
    if (out) {
        static cRZString kCell("cell");
        out->Copy(kCell);
    }
    return true;
}
static bool     __fastcall FBLB_SetCellText(FakeListBox *, void *, uint32_t row, uint32_t col, const cIGZString *s)
{
    Emit(0x223, row, col, s ? static_cast<uint32_t>(s->Strlen()) : 0u);
    return true;
}
static void     __fastcall FBLB_SetDefaultTextColor(FakeListBox *, void *, uint32_t state, uint32_t color) { Emit(0x22f, state, color); }
static void     __fastcall FBLB_SetSelectedBgColor(FakeListBox *, void *, uint32_t color, bool en)         { Emit(0x230, color, en ? 1u : 0u); }
static void     __fastcall FBLB_SetHoverBgColor(FakeListBox *, void *, uint32_t color, bool en)            { Emit(0x231, color, en ? 1u : 0u); }
static void     __fastcall FBLB_SetNormalBgColor(FakeListBox *, void *, uint32_t color, bool en)           { Emit(0x232, color, en ? 1u : 0u); }
static void     __fastcall FBLB_SetDisabledBgColor(FakeListBox *, void *, uint32_t color, bool en)         { Emit(0x233, color, en ? 1u : 0u); }
static void     __fastcall FBLB_SetScrollbar(FakeListBox *, void *, bool autoS, bool alwS, void *a, void *c, void *t, int32_t pad)
{
    Emit(0x234, autoS ? 1u : 0u, alwS ? 1u : 0u, static_cast<uint32_t>(pad));
}
static void     __fastcall FBLB_Sort(FakeListBox *, void *)                           { Emit(0x23d); }
static void *gLastSortCompareFn = nullptr;
static void     __fastcall FBLB_AddSortCriterion(FakeListBox *, void *, uint32_t col, bool asc, void *cmp)
{
    gLastSortCompareFn = cmp;
    Emit(0x23e, col, asc ? 1u : 0u, cmp ? 1u : 0u);
}

static void __fastcall FakeNoOp(void *, void *) {}

static void InitListBoxVt()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (size_t i = 0; i < kLBSlots; ++i) gListBoxVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gListBoxVt[0]  = reinterpret_cast<void *>(&FakeNoOp);        // QI
    gListBoxVt[1]  = reinterpret_cast<void *>(&FBLB_AddRef);     // AddRef
    gListBoxVt[2]  = reinterpret_cast<void *>(&FBLB_Release);    // Release
    gListBoxVt[3]  = reinterpret_cast<void *>(&FBLB_AsIGZWin);   // slot 3
    gListBoxVt[4]  = reinterpret_cast<void *>(&FBLB_SetVisibleRowCount);
    gListBoxVt[5]  = reinterpret_cast<void *>(&FBLB_SetRowHeight);
    gListBoxVt[6]  = reinterpret_cast<void *>(&FBLB_SetFont);
    gListBoxVt[7]  = reinterpret_cast<void *>(&FBLB_SetTransparentBg);
    gListBoxVt[11] = reinterpret_cast<void *>(&FBLB_GetVisibleRowCount);
    gListBoxVt[12] = reinterpret_cast<void *>(&FBLB_GetRowHeight);
    gListBoxVt[13] = reinterpret_cast<void *>(&FBLB_AddColumn);
    gListBoxVt[19] = reinterpret_cast<void *>(&FBLB_GetRowCount);
    gListBoxVt[22] = reinterpret_cast<void *>(&FBLB_AddTextRow);
    gListBoxVt[26] = reinterpret_cast<void *>(&FBLB_ClearRows);
    gListBoxVt[32] = reinterpret_cast<void *>(&FBLB_GetCellText);
    gListBoxVt[35] = reinterpret_cast<void *>(&FBLB_SetCellText);
    gListBoxVt[47] = reinterpret_cast<void *>(&FBLB_SetDefaultTextColor);
    gListBoxVt[48] = reinterpret_cast<void *>(&FBLB_SetSelectedBgColor);
    gListBoxVt[49] = reinterpret_cast<void *>(&FBLB_SetHoverBgColor);
    gListBoxVt[50] = reinterpret_cast<void *>(&FBLB_SetNormalBgColor);
    gListBoxVt[51] = reinterpret_cast<void *>(&FBLB_SetDisabledBgColor);
    gListBoxVt[52] = reinterpret_cast<void *>(&FBLB_SetScrollbar);
    gListBoxVt[61] = reinterpret_cast<void *>(&FBLB_Sort);
    gListBoxVt[62] = reinterpret_cast<void *>(&FBLB_AddSortCriterion);
}

cITSWinListBox *AsListBox(FakeListBox *fb) { return reinterpret_cast<cITSWinListBox *>(fb); }

// ── Fake cIGZLegacyImage + LoadUIImageResource stand-in ─────────────────────

static void *gLegacyImgVt[13];

struct FakeLegacyImage {
    void **vptr = gLegacyImgVt;
    uint32_t refs = 1;
    uint32_t id = 0;
    int32_t width = 16;
};

static uint32_t __fastcall FLI_AddRef(FakeLegacyImage *self, void *)
{
    Emit(0x301, self->id, ++self->refs);
    return self->refs;
}
static uint32_t __fastcall FLI_Release(FakeLegacyImage *self, void *)
{
    Emit(0x302, self->id, --self->refs);
    return self->refs;
}
static int32_t __fastcall FLI_GetWidth(FakeLegacyImage *self, void *)
{
    Emit(0x303, self->id, static_cast<uint32_t>(self->width));
    return self->width;
}
static void InitLegacyImgVt()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (size_t i = 0; i < 13; ++i) gLegacyImgVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gLegacyImgVt[1] = reinterpret_cast<void *>(&FLI_AddRef);
    gLegacyImgVt[2] = reinterpret_cast<void *>(&FLI_Release);
    gLegacyImgVt[9] = reinterpret_cast<void *>(&FLI_GetWidth);
}

static FakeLegacyImage gIconImages[9];

// ── Fake cIGZFont + cIGZWinCtrlMgr for live GetFont refcount test ───────────

static void *gFakeFontVt[8];
static void *gFakeCtrlMgrVt[12];

struct FakeFont {
    void **vptr = gFakeFontVt;
    uint32_t refs = 1;
};
struct FakeCtrlMgr {
    void **vptr = gFakeCtrlMgrVt;
    uint32_t refs = 1;
    FakeFont *font = nullptr;
};
static FakeCtrlMgr *gActiveCtrlMgr = nullptr;

static uint32_t __fastcall FF_AddRef(FakeFont *self, void *) { Emit(0x501, ++self->refs); return self->refs; }
static uint32_t __fastcall FF_Release(FakeFont *self, void *) { Emit(0x502, --self->refs); return self->refs; }
static uint32_t __fastcall FCM_Release(FakeCtrlMgr *self, void *) { Emit(0x503, --self->refs); return self->refs; }
static cIGZUnknown *__fastcall FCM_GetFont(FakeCtrlMgr *self, void *, uint32_t fontId)
{
    Emit(0x500, fontId);
    return reinterpret_cast<cIGZUnknown *>(self->font);
}
static void __fastcall StandQueryWithIdsC(ServiceQueryHolder *self, void *)
{
    self->mObject = gActiveCtrlMgr ? reinterpret_cast<cIGZUnknown *>(gActiveCtrlMgr) : nullptr;
    if (gActiveCtrlMgr) ++gActiveCtrlMgr->refs;
}
static void InitFontCtrlVts()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (size_t i = 0; i < 8; ++i) gFakeFontVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gFakeFontVt[1] = reinterpret_cast<void *>(&FF_AddRef);
    gFakeFontVt[2] = reinterpret_cast<void *>(&FF_Release);
    for (size_t i = 0; i < 12; ++i) gFakeCtrlMgrVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gFakeCtrlMgrVt[2] = reinterpret_cast<void *>(&FCM_Release);
    gFakeCtrlMgrVt[5] = reinterpret_cast<void *>(&FCM_GetFont);
}
static bool __cdecl StandLoadUIImageResource(uint32_t instanceId, uint32_t iid, void **out, uint32_t groupId)
{
    Emit(0x300, instanceId, iid, groupId);
    if (instanceId >= 101 && instanceId <= 109) {
        FakeLegacyImage &img = gIconImages[instanceId - 101];
        img.refs = 1;
        img.id = instanceId;
        img.width = static_cast<int32_t>(10 + (instanceId - 100) * 3);
        *out = &img;
        return true;
    }
    *out = nullptr;
    return false;
}

// ── Fake Sim & Behavior Services (A: 0x3b43bf8a slot 50, B: 0x5a69d3d5 slot 162) ─

static void *gBehaviorSvcAVt[64];
static void *gBehaviorSvcBVt[170];
static void *gFakeSimVt[8];

struct FakeBehaviorSvc {
    void **vptr = nullptr;
    uint32_t kind = 0; // 1=A, 2=B
    uint32_t refs = 1;
};
struct FakeSim {
    void **vptr = gFakeSimVt;
    FakeBehaviorSvc *svcA = nullptr;
    FakeBehaviorSvc *svcB = nullptr;
};

static uint32_t __fastcall FBS_AddRef(FakeBehaviorSvc *self, void *)
{
    Emit(0x401, self->kind, ++self->refs);
    return self->refs;
}
static uint32_t __fastcall FBS_Release(FakeBehaviorSvc *self, void *)
{
    Emit(0x402, self->kind, --self->refs);
    return self->refs;
}
static void __fastcall FBS_Collect(FakeBehaviorSvc *self, void *, ServiceRefVector *, uint32_t mask, int32_t order)
{
    Emit(0x403, self->kind, mask, static_cast<uint32_t>(order));
}
static bool __fastcall FSim_QueryInterface(FakeSim *self, void *, uint32_t riid, void **out)
{
    Emit(0x400, riid);
    if (riid == 0x3b43bf8a && self->svcA) {
        *out = self->svcA;
        FBS_AddRef(self->svcA, nullptr);
        return true;
    }
    if (riid == 0x5a69d3d5 && self->svcB) {
        *out = self->svcB;
        FBS_AddRef(self->svcB, nullptr);
        return true;
    }
    *out = nullptr;
    return false;
}
static void InitBehaviorVts()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (size_t i = 0; i < 64; ++i) gBehaviorSvcAVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gBehaviorSvcAVt[1] = reinterpret_cast<void *>(&FBS_AddRef);
    gBehaviorSvcAVt[2] = reinterpret_cast<void *>(&FBS_Release);
    gBehaviorSvcAVt[50] = reinterpret_cast<void *>(&FBS_Collect);
    for (size_t i = 0; i < 170; ++i) gBehaviorSvcBVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gBehaviorSvcBVt[1] = reinterpret_cast<void *>(&FBS_AddRef);
    gBehaviorSvcBVt[2] = reinterpret_cast<void *>(&FBS_Release);
    gBehaviorSvcBVt[162] = reinterpret_cast<void *>(&FBS_Collect);
    for (size_t i = 0; i < 8; ++i) gFakeSimVt[i] = reinterpret_cast<void *>(&FakeNoOp);
    gFakeSimVt[0] = reinterpret_cast<void *>(&FSim_QueryInterface);
}

// ── Helpers ─────────────────────────────────────────────────────────────────

void FillProps(cTSUIPropertyTable &t, uint32_t seed)
{
    if (seed & 1) t.SetProperty("kListBoxFont", "0x68963c4c");
    if (seed & 2) t.SetProperty("kListBoxRowHeight", "15");
    if (seed & 4) t.SetProperty("kListBoxTextColorNormal", "0xff112233");
    if (seed & 8) t.SetProperty("kListBoxSelectedRowColor", "0xff445566");
    if (seed & 16) t.SetProperty("kListBoxBgColorNormal", "0xff778899");
    if (seed & 32) t.SetProperty("kLearnedBehaviorsTypeMask", "3");
}

} // namespace

// ── GetNumericProperty / ParseColorProperty ──────────────────────────────────

DIFF_TEST(cTSUIWinListBox_GetNumericProperty, 0x744ac0)
{
    // Also covers ParseColorProperty (0x744b34 / 0x744b8f): same logic, different RVA.
    auto origNum = ctx.Original<bool(__thiscall *)(cTSUIPropertyTable *, const char *, uint32_t *)>(0x744ac0);
    auto origColor = ctx.Original<bool(__thiscall *)(cTSUIPropertyTable *, const char *, uint32_t *)>(0x744b34);

    const struct { const char *key; const char *val; } kCases[] = {
        {"k", "0"},          {"k", "255"},       {"k", "0xff"},  {"k", "0x1abc"},
        {"k", "12345"},      {"k", "abc"},       {"k", "-1"},    {"other", "0"},
        {"k", "100,200,50"}, {"k", "0,255,128"}, {"k", "255,0,0"},
    };
    for (const auto &c : kCases) {
        cTSUIPropertyTable t;
        t.SetProperty("k", c.val);

        uint32_t origOut = 0xdeadbeef, oursOut = 0xdeadbeef;
        bool origRet = origNum(&t, c.key, &origOut);
        bool oursRet = cTSUIWinListBoxAdapters::GetNumericProperty(&t, nullptr, c.key, &oursOut);
        if (origRet != oursRet || origOut != oursOut) {
            ctx.Fail("GetNumericProperty key=%s val=%s: orig(%d,0x%x) ours(%d,0x%x)",
                     c.key, c.val, origRet, origOut, oursRet, oursOut);
            return;
        }
        // ParseColorProperty at thunk 0x744b34
        origOut = 0xdeadbeef; oursOut = 0xdeadbeef;
        origRet = origColor(&t, c.key, &origOut);
        oursRet = cTSUIWinListBoxAdapters::ParseColorProperty(&t, nullptr, c.key, &oursOut);
        if (origRet != oursRet || origOut != oursOut) {
            ctx.Fail("ParseColorProperty key=%s val=%s: orig(%d,0x%x) ours(%d,0x%x)",
                     c.key, c.val, origRet, origOut, oursRet, oursOut);
            return;
        }
    }
}

// ── cTSUIWinListBox: GetCellStyle + IsListBoxEmpty ───────────────────────────

DIFF_TEST(cTSUIWinListBox_GetCellStyle, 0x7d590e)
{
    InitWinVt();
    InitListBoxVt();

    auto origGetCellStyle = ctx.Original<uint32_t(__thiscall *)(void *)>(0x7d590e);
    auto origIsEmpty      = ctx.Original<bool(__thiscall *)(const void *)>(0x7d59a7);

    FakeListBox lb;
    cITSWinListBox *lbPtr = AsListBox(&lb);

    // ctor: original then ours; compare vtable pointer and mListBox
    alignas(cTSUIWinListBox) uint8_t origBuf[sizeof(cTSUIWinListBox)];
    alignas(cTSUIWinListBox) uint8_t oursBuf[sizeof(cTSUIWinListBox)];
    std::memset(origBuf, 0xcd, sizeof(origBuf));
    std::memset(oursBuf, 0xcd, sizeof(oursBuf));

    gLog.clear();
    auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d58e8);
    origCtor(origBuf, lbPtr);
    Log origCtorLog = gLog;

    lb.refs = 1;  // reset before ours so AddRef produces the same ref count
    gLog.clear();
    cTSUIWinListBoxAdapters::Ctor(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr, lbPtr);
    Log oursCtorLog = gLog;

    if (origCtorLog != oursCtorLog) { ctx.Fail("ctor: AddRef log mismatch"); return; }

    // Both should have called AddRef once (0x200, refs=2)
    if (origCtorLog.size() != 4 || origCtorLog[0] != 0x200 || origCtorLog[1] != 2) {
        ctx.Fail("ctor: expected AddRef once to refs=2, got log size=%zu", origCtorLog.size());
        return;
    }

    // GetCellStyle
    uint32_t origGs = origGetCellStyle(origBuf);
    uint32_t oursGs = cTSUIWinListBoxAdapters::GetCellStyle(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr);
    if (origGs != oursGs) { ctx.Fail("GetCellStyle: orig=0x%x ours=0x%x", origGs, oursGs); return; }
    if (oursGs != 0xcccc) { ctx.Fail("GetCellStyle: expected 0xcccc, got 0x%x", oursGs); return; }

    // IsListBoxEmpty: non-empty list (GetRowCount returns 0 by default in our mock → empty)
    bool origEmp = origIsEmpty(origBuf);
    bool oursEmp = cTSUIWinListBoxAdapters::IsListBoxEmpty(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr);
    if (origEmp != oursEmp) { ctx.Fail("IsListBoxEmpty(0 rows): orig=%d ours=%d", origEmp, oursEmp); return; }

    // IsListBoxEmpty with null mListBox (ctor with null)
    alignas(cTSUIWinListBox) uint8_t origNull[sizeof(cTSUIWinListBox)];
    alignas(cTSUIWinListBox) uint8_t oursNull[sizeof(cTSUIWinListBox)];
    std::memset(origNull, 0xcd, sizeof(origNull));
    std::memset(oursNull, 0xcd, sizeof(oursNull));
    origCtor(origNull, nullptr);
    cTSUIWinListBoxAdapters::Ctor(reinterpret_cast<cTSUIWinListBox *>(oursNull), nullptr, nullptr);

    origEmp = origIsEmpty(origNull);
    oursEmp = cTSUIWinListBoxAdapters::IsListBoxEmpty(reinterpret_cast<cTSUIWinListBox *>(oursNull), nullptr);
    if (origEmp != oursEmp) { ctx.Fail("IsListBoxEmpty(null): orig=%d ours=%d", origEmp, oursEmp); return; }
}

// ── cTSUIWinListBox::Init ────────────────────────────────────────────────────

DIFF_TEST(cTSUIWinListBox_Init, 0x7d59bd)
{
    InitWinVt();
    InitListBoxVt();

    auto origInit = ctx.Original<bool(__thiscall *)(void *, cTSUIPropertyTable *)>(0x7d59bd);

    for (uint32_t seed = 0; seed < 64; ++seed) {
        cTSUIPropertyTable props;
        FillProps(props, seed);

        FakeListBox lb;
        cITSWinListBox *lbPtr = AsListBox(&lb);

        alignas(cTSUIWinListBox) uint8_t origBuf[sizeof(cTSUIWinListBox)];
        alignas(cTSUIWinListBox) uint8_t oursBuf[sizeof(cTSUIWinListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d58e8);
        origCtor(origBuf, lbPtr);
        lb.refs = 1; // reset ref count after ctor

        gLog.clear();
        lb.rowHeight = 20;
        bool origRet = origInit(origBuf, &props);
        Log origLog = gLog;

        cTSUIWinListBoxAdapters::Ctor(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr, lbPtr);
        lb.refs = 1; // reset again

        gLog.clear();
        lb.rowHeight = 20;
        bool oursRet = cTSUIWinListBoxAdapters::Init(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr, &props);
        Log oursLog = gLog;

        if (origRet != oursRet) { ctx.Fail("Init seed=%u: ret orig=%d ours=%d", seed, origRet, oursRet); return; }
        if (origLog != oursLog) {
            size_t firstDiff = 0;
            while (firstDiff < origLog.size() && firstDiff < oursLog.size() && origLog[firstDiff] == oursLog[firstDiff])
                ++firstDiff;
            uint32_t oTag = firstDiff < origLog.size() ? origLog[firstDiff] : 0;
            uint32_t oA   = firstDiff+1 < origLog.size() ? origLog[firstDiff+1] : 0;
            uint32_t uTag = firstDiff < oursLog.size() ? oursLog[firstDiff] : 0;
            uint32_t uA   = firstDiff+1 < oursLog.size() ? oursLog[firstDiff+1] : 0;
            ctx.Fail("Init seed=%u len=%zu/%zu first diff word %zu: orig(0x%x,0x%x) ours(0x%x,0x%x)",
                     seed, origLog.size(), oursLog.size(), firstDiff, oTag, oA, uTag, uA);
            return;
        }
    }

    // Live cIGZWinCtrlMgr GetFont path: verify balanced AddRef + SetFont + Release on borrowed font pointer.
    InitFontCtrlVts();
    shape::StandIn queryCtrlMgr{0x20dbb3, &ServiceQueryHolder::QueryWithIdsC, &StandQueryWithIdsC};
    {
        cTSUIPropertyTable props;
        props.SetProperty("kListBoxFont", "0x68963c4c");
        props.SetProperty("kListBoxRowHeight", "20");

        FakeFont font;
        FakeCtrlMgr ctrlMgr{gFakeCtrlMgrVt, 1, &font};
        gActiveCtrlMgr = &ctrlMgr;

        FakeListBox lb;
        cITSWinListBox *lbPtr = AsListBox(&lb);
        alignas(cTSUIWinListBox) uint8_t origBuf[sizeof(cTSUIWinListBox)];
        alignas(cTSUIWinListBox) uint8_t oursBuf[sizeof(cTSUIWinListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d58e8);
        origCtor(origBuf, lbPtr);
        lb.refs = 1; lb.rowHeight = 20; font.refs = 1; ctrlMgr.refs = 1;
        gLog.clear();
        bool origRet = origInit(origBuf, &props);
        Log origLog = gLog;
        uint32_t origFontRefs = font.refs;

        cTSUIWinListBoxAdapters::Ctor(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr, lbPtr);
        lb.refs = 1; lb.rowHeight = 20; font.refs = 1; ctrlMgr.refs = 1;
        gLog.clear();
        bool oursRet = cTSUIWinListBoxAdapters::Init(reinterpret_cast<cTSUIWinListBox *>(oursBuf), nullptr, &props);
        Log oursLog = gLog;
        uint32_t oursFontRefs = font.refs;
        gActiveCtrlMgr = nullptr;

        if (origRet != oursRet || origFontRefs != oursFontRefs || origFontRefs != 1 || origLog != oursLog) {
            ctx.Fail("Init live GetFont: ret %d/%d fontRefs %u/%u log %zu/%zu",
                     origRet, oursRet, origFontRefs, oursFontRefs, origLog.size(), oursLog.size());
            return;
        }
    }
}

// ── cTSWinSimListBox: ctor/dtor + Init ──────────────────────────────────────

DIFF_TEST(cTSWinSimListBox_CtorDtor, 0x7da30a)
{
    InitWinVt();
    InitListBoxVt();

    auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7da30a);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x7da367);

    FakeListBox lb;
    cITSWinListBox *lbPtr = AsListBox(&lb);

    alignas(cTSWinSimListBox) uint8_t origBuf[sizeof(cTSWinSimListBox)];
    alignas(cTSWinSimListBox) uint8_t oursBuf[sizeof(cTSWinSimListBox)];

    // ctor
    std::memset(origBuf, 0xcd, sizeof(origBuf));
    std::memset(oursBuf, 0xcd, sizeof(oursBuf));
    lb.refs = 1;

    gLog.clear();
    origCtor(origBuf, lbPtr);
    Log origCtorLog = gLog;

    lb.refs = 1;
    gLog.clear();
    cTSWinSimListBoxAdapters::Ctor(reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr, lbPtr);
    Log oursCtorLog = gLog;

    if (origCtorLog != oursCtorLog) { ctx.Fail("SimListBox ctor: log mismatch"); return; }

    // dtor
    lb.refs = 2; // ctor AddRef'd once; expect Release once
    gLog.clear();
    origDtor(origBuf);
    Log origDtorLog = gLog;

    lb.refs = 2;
    gLog.clear();
    cTSWinSimListBoxAdapters::Dtor(reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr);
    Log oursDtorLog = gLog;

    if (origDtorLog != oursDtorLog) { ctx.Fail("SimListBox dtor: log mismatch"); return; }
}

DIFF_TEST(cTSWinSimListBox_Init, 0x7da6c3)
{
    InitWinVt();
    InitListBoxVt();

    auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7da30a);
    auto origInit = ctx.Original<bool(__thiscall *)(void *, cTSUIPropertyTable *)>(0x7da6c3);

    for (uint32_t seed = 0; seed < 64; ++seed) {
        cTSUIPropertyTable props;
        FillProps(props, seed);

        FakeListBox lb;
        cITSWinListBox *lbPtr = AsListBox(&lb);

        alignas(cTSWinSimListBox) uint8_t origBuf[sizeof(cTSWinSimListBox)];
        alignas(cTSWinSimListBox) uint8_t oursBuf[sizeof(cTSWinSimListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        lb.refs = 1;
        origCtor(origBuf, lbPtr);
        lb.refs = 1; lb.rowHeight = 20;
        gLog.clear();
        bool origRet = origInit(origBuf, &props);
        Log origLog = gLog;

        cTSWinSimListBoxAdapters::Ctor(reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr, lbPtr);
        lb.refs = 1; lb.rowHeight = 20;
        gLog.clear();
        gLastSortCompareFn = nullptr;
        bool oursRet = cTSWinSimListBoxAdapters::Init(
            reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr, &props);
        Log oursLog = gLog;

        if (origRet != oursRet) { ctx.Fail("SimInit seed=%u: ret orig=%d ours=%d", seed, origRet, oursRet); return; }
        if (origLog != oursLog) {
            ctx.Fail("SimInit seed=%u: log mismatch (orig len=%zu ours len=%zu)", seed, origLog.size(), oursLog.size());
            return;
        }
        if (oursRet && gLastSortCompareFn != reinterpret_cast<void *>(&cTSWinSimListBox::CompareNeighborsByName)) {
            ctx.Fail("SimInit seed=%u: unexpected comparator %p", seed, gLastSortCompareFn);
            return;
        }
    }

    // Exercise all 9 relationship icon keys (0..8) with LoadUIImageResource stand-in.
    InitLegacyImgVt();
    shape::StandIn loadImg{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImageResource};
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x7da367);
    const char *const kIconKeys[9] = {
        "kListBoxIconBestFriend", "kListBoxIconFriend", "kListBoxIconPetFriend",
        "kListBoxIconEnemy",      "kListBoxIconCrush",  "kListBoxIconLove",
        "kListBoxIconMine",       "kListBoxIconPack",   "kListBoxIconMaster",
    };
    for (int single = 0; single < 9; ++single) {
        cTSUIPropertyTable props;
        props.SetProperty("kListBoxRowHeight", "20");
        char val[16];
        std::snprintf(val, sizeof(val), "%d", 101 + single);
        props.SetProperty(kIconKeys[single], val);

        FakeListBox lb;
        cITSWinListBox *lbPtr = AsListBox(&lb);
        alignas(cTSWinSimListBox) uint8_t origBuf[sizeof(cTSWinSimListBox)];
        alignas(cTSWinSimListBox) uint8_t oursBuf[sizeof(cTSWinSimListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        lb.refs = 1;
        origCtor(origBuf, lbPtr);
        lb.refs = 1; lb.rowHeight = 20;
        gLog.clear();
        bool origRet = origInit(origBuf, &props);
        origDtor(origBuf);
        Log origLog = gLog;

        cTSWinSimListBoxAdapters::Ctor(reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr, lbPtr);
        lb.refs = 1; lb.rowHeight = 20;
        gLog.clear();
        bool oursRet = cTSWinSimListBoxAdapters::Init(
            reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr, &props);
        cTSWinSimListBoxAdapters::Dtor(reinterpret_cast<cTSWinSimListBox *>(oursBuf), nullptr);
        Log oursLog = gLog;

        if (origRet != oursRet || origLog != oursLog) {
            ctx.Fail("SimInit icon[%d]: mismatch (ret %d/%d, log %zu/%zu)",
                     single, origRet, oursRet, origLog.size(), oursLog.size());
            return;
        }
    }
}

// ── cTSWinLearnedBehaviorsListBox: ctor/dtor ─────────────────────────────────

DIFF_TEST(cTSWinLearnedBehaviorsListBox_CtorDtor, 0x7d5d9a)
{
    InitWinVt();
    InitListBoxVt();

    auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d5d9a);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x7d5de4);

    FakeListBox lb;
    cITSWinListBox *lbPtr = AsListBox(&lb);

    alignas(cTSWinLearnedBehaviorsListBox) uint8_t origBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
    alignas(cTSWinLearnedBehaviorsListBox) uint8_t oursBuf[sizeof(cTSWinLearnedBehaviorsListBox)];

    std::memset(origBuf, 0xcd, sizeof(origBuf));
    std::memset(oursBuf, 0xcd, sizeof(oursBuf));
    lb.refs = 1;

    gLog.clear();
    origCtor(origBuf, lbPtr);
    Log origCtorLog = gLog;

    lb.refs = 1;
    gLog.clear();
    cTSWinLearnedBehaviorsListBoxAdapters::Ctor(
        reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, lbPtr);
    Log oursCtorLog = gLog;

    if (origCtorLog != oursCtorLog) { ctx.Fail("LearnedListBox ctor: log mismatch"); return; }

    // After ctor, mTypeMask at +0x10 should be 0xffffffff in both
    uint32_t origMask = 0, oursMask = 0;
    std::memcpy(&origMask, origBuf + 0x10, 4);
    std::memcpy(&oursMask, oursBuf + 0x10, 4);
    if (origMask != oursMask) { ctx.Fail("ctor mTypeMask: orig=0x%x ours=0x%x", origMask, oursMask); return; }
    if (oursMask != 0xffffffff) { ctx.Fail("ctor mTypeMask: expected 0xffffffff, got 0x%x", oursMask); return; }

    // dtor
    lb.refs = 2;
    gLog.clear();
    origDtor(origBuf);
    Log origDtorLog = gLog;

    lb.refs = 2;
    gLog.clear();
    cTSWinLearnedBehaviorsListBoxAdapters::Dtor(
        reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr);
    Log oursDtorLog = gLog;

    if (origDtorLog != oursDtorLog) { ctx.Fail("LearnedListBox dtor: log mismatch"); return; }
}

// ── cTSWinLearnedBehaviorsListBox::Init ─────────────────────────────────────

DIFF_TEST(cTSWinLearnedBehaviorsListBox_Init, 0x7d600c)
{
    InitWinVt();
    InitListBoxVt();

    auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d5d9a);
    auto origInit = ctx.Original<bool(__thiscall *)(void *, cTSUIPropertyTable *)>(0x7d600c);

    for (uint32_t seed = 0; seed < 64; ++seed) {
        cTSUIPropertyTable props;
        FillProps(props, seed);

        FakeListBox lb;
        cITSWinListBox *lbPtr = AsListBox(&lb);

        alignas(cTSWinLearnedBehaviorsListBox) uint8_t origBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
        alignas(cTSWinLearnedBehaviorsListBox) uint8_t oursBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        lb.refs = 1;
        origCtor(origBuf, lbPtr);
        lb.refs = 1;
        lb.rowHeight = 20;
        gLog.clear();
        bool origRet = origInit(origBuf, &props);
        Log origLog = gLog;

        lb.refs = 1;
        cTSWinLearnedBehaviorsListBoxAdapters::Ctor(
            reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, lbPtr);
        lb.refs = 1;
        lb.rowHeight = 20;
        gLog.clear();
        bool oursRet = cTSWinLearnedBehaviorsListBoxAdapters::Init(
            reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, &props);
        Log oursLog = gLog;

        if (origRet != oursRet) { ctx.Fail("Init seed=%u: ret orig=%d ours=%d", seed, origRet, oursRet); return; }
        if (origLog != oursLog) {
            ctx.Fail("Init seed=%u: log mismatch (orig len=%zu ours len=%zu)",
                     seed, origLog.size(), oursLog.size());
            return;
        }

        // mTypeMask: if "kLearnedBehaviorsTypeMask" property set (seed&32), it should be 3
        uint32_t origMask = 0, oursMask = 0;
        std::memcpy(&origMask, origBuf + 0x10, 4);
        std::memcpy(&oursMask, oursBuf + 0x10, 4);
        if (origMask != oursMask) {
            ctx.Fail("Init seed=%u: mTypeMask orig=0x%x ours=0x%x", seed, origMask, oursMask);
            return;
        }
    }
}

// ── cTSWinLearnedBehaviorsListBox: DeletingDtor, Refresh, QueryBehaviorList ──

DIFF_TEST(cTSWinLearnedBehaviorsListBox_DeletingDtor, 0x7d5e3d)
{
    // 0x7d5e3d is called with the FULL object ptr (vtable thunk at the secondary face
    // pre-adjusts cTSUISimCtrl* by -8 before calling here).
    // flags=0: stack buffer, compare logs.
    // flags=1: heap buffers; shape::DeleteRecorder intercepts image delete 0x824624 (original)
    //          and ::operator delete (ours), verifying each side frees exactly 1 block of 0x14.
    InitWinVt();
    InitListBoxVt();

    using New = void *(__cdecl *)(size_t);
    auto origCtor         = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d5d9a);
    auto origDeletingDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x7d5e3d);
    auto imageNew         = ctx.Original<New>(0x824632);

    FakeListBox lb;
    cITSWinListBox *lbPtr = AsListBox(&lb);

    // ── flags=0 ──────────────────────────────────────────────────────────────
    {
        alignas(cTSWinLearnedBehaviorsListBox) uint8_t origBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
        alignas(cTSWinLearnedBehaviorsListBox) uint8_t oursBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        lb.refs = 1;
        origCtor(origBuf, lbPtr);
        lb.refs = 2;
        gLog.clear();
        origDeletingDtor(origBuf, 0u);
        Log origLog = gLog;

        cTSWinLearnedBehaviorsListBoxAdapters::Ctor(
            reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, lbPtr);
        lb.refs = 2;
        gLog.clear();
        cTSWinLearnedBehaviorsListBoxAdapters::DeletingDtor(
            reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, 0u);
        Log oursLog = gLog;

        if (origLog != oursLog) { ctx.Fail("DeletingDtor flags=0: log mismatch"); return; }
    }

    // ── flags=1 ──────────────────────────────────────────────────────────────
    Log origFlags1Log, oursFlags1Log;
    shape::DeleteRecorder deletes;
    {
        auto *block = static_cast<uint8_t *>(imageNew(sizeof(cTSWinLearnedBehaviorsListBox)));
        std::memset(block, 0xcd, sizeof(cTSWinLearnedBehaviorsListBox));
        lb.refs = 1;
        origCtor(block, lbPtr);
        lb.refs = 2;
        gLog.clear();
        deletes.Begin();
        origDeletingDtor(block, 1u); // dtor + delete via image operator delete 0x824624
        deletes.End();
        origFlags1Log = gLog;
        if (!deletes.Is(0, block, sizeof(cTSWinLearnedBehaviorsListBox)))
            ctx.Fail("origDeletingDtor flags=1: wrong delete (count=%d)", deletes.Count());
        deletes.Release();
    }
    {
        auto *block = static_cast<cTSWinLearnedBehaviorsListBox *>(
            ::operator new(sizeof(cTSWinLearnedBehaviorsListBox)));
        std::memset(block, 0xcd, sizeof(cTSWinLearnedBehaviorsListBox));
        lb.refs = 1;
        cTSWinLearnedBehaviorsListBoxAdapters::Ctor(block, nullptr, lbPtr);
        lb.refs = 2;
        gLog.clear();
        deletes.Begin();
        cTSWinLearnedBehaviorsListBoxAdapters::DeletingDtor(block, nullptr, 1u); // dtor + ::operator delete
        deletes.End();
        oursFlags1Log = gLog;
        if (!deletes.Is(0, block, sizeof(cTSWinLearnedBehaviorsListBox)))
            ctx.Fail("oursDeletingDtor flags=1: wrong delete (count=%d)", deletes.Count());
        deletes.Release();
    }
    if (origFlags1Log != oursFlags1Log) { ctx.Fail("DeletingDtor flags=1: log mismatch"); return; }
}

DIFF_TEST(cTSWinLearnedBehaviorsListBox_Refresh, 0x7d5e5c)
{
    // 0x7d5e5c is called with the cTSUISimCtrl sub-object ptr (full+8); it subtracts 8
    // internally. With null mSim, both query fns return null → empty vec → no log entries.
    // Also tests ClearRows when rowCount > 0 (changed=true path).
    InitWinVt();
    InitListBoxVt();

    auto origCtor    = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d5d9a);
    auto origRefresh = ctx.Original<void(__thiscall *)(void *)>(0x7d5e5c);

    for (int variant = 0; variant < 2; ++variant) {
        FakeListBox lb;
        cITSWinListBox *lbPtr = AsListBox(&lb);
        if (variant == 1) lb.rowCount = 5; // ClearRows path

        alignas(cTSWinLearnedBehaviorsListBox) uint8_t origBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
        alignas(cTSWinLearnedBehaviorsListBox) uint8_t oursBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
        std::memset(origBuf, 0xcd, sizeof(origBuf));
        std::memset(oursBuf, 0xcd, sizeof(oursBuf));

        lb.refs = 1;
        origCtor(origBuf, lbPtr);
        gLog.clear();
        origRefresh(origBuf + 8); // sub-object ptr (full+8)
        Log origLog = gLog;

        lb.rowCount = (variant == 1) ? 5 : 0;
        cTSWinLearnedBehaviorsListBoxAdapters::Ctor(
            reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, lbPtr);
        gLog.clear();
        cTSWinLearnedBehaviorsListBoxAdapters::Refresh(
            reinterpret_cast<cTSUISimCtrl *>(oursBuf + 8), nullptr);
        Log oursLog = gLog;

        if (origLog != oursLog) {
            ctx.Fail("Refresh variant=%d: log mismatch (orig=%zu ours=%zu)", variant,
                     origLog.size(), oursLog.size());
            return;
        }
    }

    // Exercise live mSim with Service B hit vs Service A fallback, and mTypeMask bit 1 (order +1000 vs -1000).
    InitBehaviorVts();
    for (int maskBit = 0; maskBit < 2; ++maskBit) {
        for (int useB = 0; useB < 2; ++useB) {
            FakeBehaviorSvc svcA{gBehaviorSvcAVt, 1, 1};
            FakeBehaviorSvc svcB{gBehaviorSvcBVt, 2, 1};
            FakeSim sim{gFakeSimVt, &svcA, useB ? &svcB : nullptr};

            FakeListBox lb;
            cITSWinListBox *lbPtr = AsListBox(&lb);
            alignas(cTSWinLearnedBehaviorsListBox) uint8_t origBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
            alignas(cTSWinLearnedBehaviorsListBox) uint8_t oursBuf[sizeof(cTSWinLearnedBehaviorsListBox)];
            std::memset(origBuf, 0xcd, sizeof(origBuf));
            std::memset(oursBuf, 0xcd, sizeof(oursBuf));

            const uint32_t mask = maskBit ? 0x03u : 0x01u;
            void *simPtr = &sim;

            lb.refs = 1;
            origCtor(origBuf, lbPtr);
            std::memcpy(origBuf + 0x0c, &simPtr, 4);
            std::memcpy(origBuf + 0x10, &mask, 4);
            svcA.refs = 1; svcB.refs = 1;
            gLog.clear();
            origRefresh(origBuf + 8);
            Log origLog = gLog;

            cTSWinLearnedBehaviorsListBoxAdapters::Ctor(
                reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBuf), nullptr, lbPtr);
            std::memcpy(oursBuf + 0x0c, &simPtr, 4);
            std::memcpy(oursBuf + 0x10, &mask, 4);
            svcA.refs = 1; svcB.refs = 1;
            gLog.clear();
            cTSWinLearnedBehaviorsListBoxAdapters::Refresh(
                reinterpret_cast<cTSUISimCtrl *>(oursBuf + 8), nullptr);
            Log oursLog = gLog;

            if (origLog != oursLog) {
                ctx.Fail("Refresh live sim maskBit=%d useB=%d: log mismatch (orig=%zu ours=%zu)",
                         maskBit, useB, origLog.size(), oursLog.size());
                return;
            }
        }
    }
}

DIFF_TEST(cTSWinLearnedBehaviorsListBox_QueryBehaviorListAB, 0x7d4eaa)
{
    // Both QueryBehaviorListA (0x7d4eaa) and QueryBehaviorListB (0x7d4ef6) are cTSUISimCtrl methods:
    // ecx is cTSUISimCtrl* (sub-object at full+8), reading mSim at [ecx + 4].
    InitListBoxVt();
    InitBehaviorVts();

    auto origCtor = ctx.Original<void(__thiscall *)(void *, cITSWinListBox *)>(0x7d5d9a);
    auto origQA   = ctx.Original<cIGZUnknown *(__thiscall *)(void *)>(0x7d4eaa);
    auto origQB   = ctx.Original<cIGZUnknown *(__thiscall *)(void *)>(0x7d4ef6);

    // 1) Null mSim (with non-null sentinel in neighboring bytes to catch wrong this-offset!)
    {
        struct PaddedBox {
            alignas(cTSWinLearnedBehaviorsListBox) uint8_t buf[sizeof(cTSWinLearnedBehaviorsListBox)];
            uint32_t sentinel = 0xdeadbeef;
        };
        PaddedBox origBox, oursBox;
        std::memset(origBox.buf, 0xcd, sizeof(origBox.buf));
        std::memset(oursBox.buf, 0xcd, sizeof(oursBox.buf));
        origCtor(origBox.buf, nullptr);
        cTSWinLearnedBehaviorsListBoxAdapters::Ctor(
            reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(oursBox.buf), nullptr, nullptr);

        cIGZUnknown *origA = origQA(origBox.buf + 8);
        cIGZUnknown *oursA = cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListA(
            reinterpret_cast<cTSUISimCtrl *>(oursBox.buf + 8), nullptr);
        if (origA != oursA || origA != nullptr) {
            ctx.Fail("QueryBehaviorListA null-mSim: orig=%p ours=%p", origA, oursA);
            return;
        }
        cIGZUnknown *origB = origQB(origBox.buf + 8);
        cIGZUnknown *oursB = cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListB(
            reinterpret_cast<cTSUISimCtrl *>(oursBox.buf + 8), nullptr);
        if (origB != oursB || origB != nullptr) {
            ctx.Fail("QueryBehaviorListB null-mSim: orig=%p ours=%p", origB, oursB);
            return;
        }
    }

    // 2) Live mSim (cTSUISimCtrl* with mSim at +4) returning Service A / B with borrow-and-release refcounts.
    for (int hasA = 0; hasA < 2; ++hasA) {
        for (int hasB = 0; hasB < 2; ++hasB) {
            FakeBehaviorSvc svcA{gBehaviorSvcAVt, 1, 1};
            FakeBehaviorSvc svcB{gBehaviorSvcBVt, 2, 1};
            FakeSim sim{gFakeSimVt, hasA ? &svcA : nullptr, hasB ? &svcB : nullptr};
            cTSUISimCtrl ctrl;
            ctrl.mSim.mObject = &sim;

            svcA.refs = 1; svcB.refs = 1; gLog.clear();
            cIGZUnknown *origA = origQA(&ctrl);
            Log origALog = gLog;
            svcA.refs = 1; svcB.refs = 1; gLog.clear();
            cIGZUnknown *oursA = cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListA(&ctrl, nullptr);
            Log oursALog = gLog;
            if (origA != oursA || origALog != oursALog) {
                ctx.Fail("QueryBehaviorListA live hasA=%d hasB=%d: orig=%p ours=%p", hasA, hasB, origA, oursA);
                return;
            }

            svcA.refs = 1; svcB.refs = 1; gLog.clear();
            cIGZUnknown *origB = origQB(&ctrl);
            Log origBLog = gLog;
            svcA.refs = 1; svcB.refs = 1; gLog.clear();
            cIGZUnknown *oursB = cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListB(&ctrl, nullptr);
            Log oursBLog = gLog;
            if (origB != oursB || origBLog != oursBLog) {
                ctx.Fail("QueryBehaviorListB live hasA=%d hasB=%d: orig=%p ours=%p", hasA, hasB, origB, oursB);
                return;
            }
            ctrl.mSim.mObject = nullptr; // avoid ~cTSUISimCtrl releasing stack FakeSim
        }
    }
}

// ── cTSWinSimListBox::CompareNeighborsByName (0x6ecdb8) ─────────────────────

namespace {

struct FakeNeighbor;
struct FakeNeighborMgr;
struct FakeCmpGlobals;

static void *gFakeNeighborVt[41];
static void *gFakeNeighborMgrVt[17];
static void *gFakeCmpGlobalsVt[11];

struct FakeNeighbor {
    void **vptr = gFakeNeighborVt;
    uint32_t tag = 0;
    const char *displayName = "";
};

struct FakeNeighborMgr {
    void **vptr = gFakeNeighborMgrVt;
    FakeNeighbor *a = nullptr;
    FakeNeighbor *b = nullptr;
    uint32_t keyA = 0;
    uint32_t keyB = 0;
};

struct FakeCmpGlobals {
    void **vptr = gFakeCmpGlobalsVt;
    FakeNeighborMgr *mgr = nullptr;
};

static FakeCmpGlobals *gActiveCmpGlobals = nullptr;

static bool __fastcall FNbr_GetDisplayName(FakeNeighbor *self, void *, cIGZString *out)
{
    Emit(0x310, self->tag);
    if (out && self->displayName) out->FromChar(self->displayName);
    return true;
}

static FakeNeighbor *__fastcall FNbrMgr_GetNeighbor(FakeNeighborMgr *self, void *, int32_t id, uint8_t includeAll)
{
    Emit(0x302, static_cast<uint32_t>(id), includeAll);
    if (static_cast<uint32_t>(id) == self->keyA) return self->a;
    if (static_cast<uint32_t>(id) == self->keyB) return self->b;
    return nullptr;
}

static FakeNeighborMgr *__fastcall FCmpGlobals_GetNeighborManager(FakeCmpGlobals *self, void *)
{
    Emit(0x301);
    return self->mgr;
}

static FakeCmpGlobals *__cdecl FakeGetCmpGlobals()
{
    return gActiveCmpGlobals;
}

static void InitNeighborCmpVts()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (auto &s : gFakeNeighborVt) s = reinterpret_cast<void *>(&FakeNoOp);
    for (auto &s : gFakeNeighborMgrVt) s = reinterpret_cast<void *>(&FakeNoOp);
    for (auto &s : gFakeCmpGlobalsVt) s = reinterpret_cast<void *>(&FakeNoOp);
    gFakeNeighborVt[40] = reinterpret_cast<void *>(&FNbr_GetDisplayName);
    gFakeNeighborMgrVt[16] = reinterpret_cast<void *>(&FNbrMgr_GetNeighbor);
    gFakeCmpGlobalsVt[10] = reinterpret_cast<void *>(&FCmpGlobals_GetNeighborManager);
}

} // namespace

DIFF_TEST(cTSWinSimListBox_CompareNeighborsByName, 0x6ecdb8)
{
    InitNeighborCmpVts();
    shape::StandIn globals{0x20ddfb, &TSGlobals, &FakeGetCmpGlobals};
    auto origCmp = ctx.Original<cITSWinListBox::SortCompareFn>(0x6ecdb8);

    auto runCase = [&](const char *label, bool hasMgr, bool hasA, bool hasB, const char *nameA, const char *nameB,
                       uint32_t cellA, uint32_t cellB, uint32_t keyA, uint32_t keyB, bool asc) -> bool {
        FakeNeighbor nA{gFakeNeighborVt, 1, nameA};
        FakeNeighbor nB{gFakeNeighborVt, 2, nameB};
        FakeNeighborMgr mgr{gFakeNeighborMgrVt, hasA ? &nA : nullptr, hasB ? &nB : nullptr, keyA, keyB};
        FakeCmpGlobals gl{gFakeCmpGlobalsVt, hasMgr ? &mgr : nullptr};
        gActiveCmpGlobals = &gl;

        gLog.clear();
        const int8_t origRet = origCmp(cellA, cellB, keyA, keyB, asc);
        Log origLog = gLog;

        gLog.clear();
        difftest::AllocationCounter allocs;
        const int8_t oursRet = cTSWinSimListBox::CompareNeighborsByName(cellA, cellB, keyA, keyB, asc);
        const auto leaked = allocs.Blocks();
        Log oursLog = gLog;

        if (origRet != oursRet) {
            ctx.Fail("CompareNeighborsByName(%s): ret orig=%d ours=%d", label, int(origRet), int(oursRet));
            return false;
        }
        if (origLog != oursLog) {
            ctx.Fail("CompareNeighborsByName(%s): log mismatch (orig=%zu ours=%zu)", label, origLog.size(),
                     oursLog.size());
            return false;
        }
        if (leaked != 0) {
            ctx.Fail("CompareNeighborsByName(%s): leaked %u blocks", label, leaked);
            return false;
        }
        return true;
    };

    const std::string longA(140, 'a');
    const std::string longB = "a";

    if (!runCase("nullMgr", false, true, true, "Alice", "Bob", 1, 2, 10, 20, true)) return;
    if (!runCase("nullA", true, false, true, "Alice", "Bob", 1, 2, 10, 20, true)) return;
    if (!runCase("nullB", true, true, false, "Alice", "Bob", 1, 2, 10, 20, true)) return;
    if (!runCase("bothNull", true, false, false, "Alice", "Bob", 1, 2, 10, 20, false)) return;
    if (!runCase("equal", true, true, true, "Alice", "Alice", 111, 222, 10, 20, true)) return;
    if (!runCase("less", true, true, true, "Alice", "Bob", 0, 99, 10, 20, false)) return;
    if (!runCase("greater", true, true, true, "Bob", "Alice", 99, 0, 10, 20, true)) return;
    if (!runCase("caseUpperVsLower", true, true, true, "Alice", "alice", 3, 4, 10, 20, true)) return;
    if (!runCase("caseLowerVsUpper", true, true, true, "alice", "Bob", 5, 6, 10, 20, false)) return;
    if (!runCase("prefixShorter", true, true, true, "Ann", "Anne", 7, 8, 10, 20, true)) return;
    if (!runCase("prefixLonger", true, true, true, "Anne", "Ann", 8, 7, 10, 20, true)) return;
    if (!runCase("emptyEqual", true, true, true, "", "", 0, 0, 10, 20, true)) return;
    if (!runCase("emptyVsNonEmpty", true, true, true, "", "A", 0, 0, 10, 20, true)) return;
    if (!runCase("nonEmptyVsEmpty", true, true, true, "A", "", 0, 0, 10, 20, true)) return;
    if (!runCase("longHeapStrings", true, true, true, longA.c_str(), longB.c_str(), 1, 2, 100, 200, true)) return;
    if (!runCase("longHeapReversed", true, true, true, longB.c_str(), longA.c_str(), 2, 1, 200, 100, false)) return;
    if (!runCase("distinctRowKeys", true, true, true, "Charlie", "Bravo", 0, 0, 0x1234, 0x5678, true)) return;
}
