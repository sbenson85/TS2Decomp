// Differential tests for Lane 261220w (ui-game Wave 2 Options Panel Batch 2b):
//   - cTSWinProcOptionsPanelPerformance (0xf0 B, +0 0xde5588, +8 0xde5618, +12 0xde5634, +40 0xde5648)
//   - cTSWinProcOptionsPanel            (0x48 B, +0 0xde52d0, +8 0xde533c, +20 0xde5380, +24 0xde5390)
//
// Both classes are tested on both sides (original ctor/vtables vs ours/compiler-emitted vtables), via both
// vtable dispatch and direct adapter entries, with 4-way populated ctor/dtor and deleting-dtor lifetime checks,
// AllocationCounter::Blocks() == 0, FreeRecorder verification, and exact Release/call log equality.

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIPixelFormat.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ts/cTSConfigDevice.h"
#include "ts/cTSString.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcOptionsPanel.h"
#include "ui/cTSWinProcOptionsPanelPerformance.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace optc_test {

using cc_test::cfx::Fake;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using uiworld::Cells;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcOptionsPanelPerformance+0", cTSWinProcOptionsPanelPerformance::kOriginalVTable,
     &cTSWinProcOptionsPanelPerformance::OwnVTable},
    {"cTSWinProcOptionsPanelPerformance+8", cTSWinProcOptionsPanelPerformance::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelPerformance::OwnFaceVTable},
    {"cTSWinProcOptionsPanelPerformance+12", cTSWinProcOptionsPanelPerformance::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelPerformance::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelPerformance+40", cTSWinProcOptionsPanelPerformance::kOriginalPerfFaceVTable,
     &cTSWinProcOptionsPanelPerformance::OwnPerfFaceVTable},
    {"cTSWinProcOptionsPanel+0", cTSWinProcOptionsPanel::kOriginalVTable,
     &cTSWinProcOptionsPanel::OwnVTable},
    {"cTSWinProcOptionsPanel+8", cTSWinProcOptionsPanel::kOriginalFaceVTable,
     &cTSWinProcOptionsPanel::OwnFaceVTable},
    {"cTSWinProcOptionsPanel+20", cTSWinProcOptionsPanel::kOriginalOptionsFaceVTable,
     &cTSWinProcOptionsPanel::OwnOptionsFaceVTable},
    {"cTSWinProcOptionsPanel+24", cTSWinProcOptionsPanel::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanel::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// Game image cells.
constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellUISvcMgr = 0x10cc2a0;
constexpr uint32_t kCellGameStateCtrl = 0x10cc2a8;
constexpr uint32_t kCellWinMgr = 0x10cc2e4;
constexpr uint32_t kCellMsgServer = 0x10f519c;
constexpr uint32_t kCellResMgr = 0x10f51a8;
constexpr uint32_t kSvcWinMgr = 0xa417445e, kIidWinMgr = 0x5a4;
constexpr uint32_t kSvcUISvcMgr = 0x0bd09b0b, kIidUISvcMgr = 0xebd09b07;
constexpr uint32_t kSvcMsgServer = 0x04fa845b, kIidMsgServer = 0x652294c7;
constexpr uint32_t kSvcToolbar = 0xe92db716, kIidToolbar = 0x292db38c;
constexpr uint32_t kCellOptionMask = 0x10faf94;
constexpr uint32_t kCellMsgServerA = 0x10f5198;
constexpr uint32_t kCellAllocSvc = 0x10c95d4;
constexpr uint32_t kCellAllocGuard = 0x10c95d8;
constexpr uint32_t kCellGraphicSys = 0x10ca87c;
constexpr uint32_t kCellPixelFormats = 0x10ca830;

// Service / interface IDs.
constexpr uint32_t kSvcSettings = 0x0ac1887e, kIidSettings = 0x4bb0d269;
constexpr uint32_t kSvcFontMgr = 0xc2c2eb0f, kIidFontMgr = 0x22c2eb1f;
constexpr uint32_t kSvcCanvas = 0xa3460deb, kIidCanvas = 0x66b217a1;
constexpr uint32_t kSvcB = 0x2084b680, kIidB = 0x2084b681;

// Original RVAs for Performance.
constexpr uint32_t kRvaPerfCtor = 0x64ab12, kRvaPerfDtor = 0x64ac80, kRvaPerfDelDtor = 0x64ad9c;
constexpr uint32_t kRvaPerfCreate = 0x64c256, kRvaPerfQI = 0x64caec, kRvaPerfDoWinMsg = 0x64b9a5;
constexpr uint32_t kRvaPerfMsg5 = 0x64d92b, kRvaPerfMsg6 = 0x64dd46, kRvaPerfOnCmd = 0x64db5b;
constexpr uint32_t kRvaPerfClick = 0x64db2b, kRvaPerfSelect = 0x64d72b, kRvaPerfReset = 0x64d186;
constexpr uint32_t kRvaPerfApplyOpt = 0x64d4ad, kRvaPerfSetupLB = 0x64c29c, kRvaPerfPopRes = 0x64bf29;
constexpr uint32_t kRvaPerfSetupRes = 0x64b854, kRvaPerfSetupRef = 0x64b780, kRvaPerfPopRef = 0x64bb6d;
constexpr uint32_t kRvaPerfInitAA = 0x64d80d, kRvaPerfUpdate = 0x64cb41, kRvaPerfDoMsg = 0x64b928;
constexpr uint32_t kRvaPerfSetAA = 0x64d3f7;

// Original RVAs for Panel.
constexpr uint32_t kRvaPanelCtor = 0x64735b, kRvaPanelDtor = 0x647521, kRvaPanelDelDtor = 0x647652;
constexpr uint32_t kRvaPanelCreate = 0x647c27, kRvaPanelQI = 0x648764, kRvaPanelMsg5 = 0x64986b;
constexpr uint32_t kRvaPanelMsg6 = 0x64a6f5, kRvaPanelClick = 0x649eef, kRvaPanelVf8_4 = 0x648a41;
constexpr uint32_t kRvaPanelSetShown = 0x6491b9, kRvaPanelVf8_11 = 0x6476e1, kRvaPanelVf8_12 = 0x64915f;
constexpr uint32_t kRvaPanelDoMsg = 0x64785e, kRvaPanelPostSave = 0x647afd, kRvaPanelSetBtns = 0x647b83;
constexpr uint32_t kRvaFoldedOnCmd = 0x5d6cc9;

// Helper stand-in targets.
constexpr uint32_t kRvaTickRevert = 0x64dd9a;
constexpr uint32_t kRvaSetShadows = 0x64b9c7;
constexpr uint32_t kRvaApplyChanges = 0x64adc6;
constexpr uint32_t kRvaNotifyCfg = 0x64c42a;
constexpr uint32_t kRvaIsSupportedMode = 0x64c8f8;
constexpr uint32_t kRvaSelectTab = 0x648adf;
constexpr uint32_t kRvaAcquireSvcB = 0x2365be;
constexpr uint32_t kRvaQueryWithIdsB = 0x2365e3;

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
std::string N(int32_t v) { return std::to_string(v); }
std::string N(uint32_t v) { return std::to_string(v); }

uint32_t ReadU32(const void *base, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(base) + off, 4);
    return v;
}
void WriteOut(uint32_t addr, void *value)
{
    if (auto *dst = reinterpret_cast<void *>(addr)) std::memcpy(dst, &value, sizeof value);
}

void LogNC(const std::string &s)
{
    difftest::NotCounted nc;
    Log(s);
}

bool SameLogs(difftest::Context &ctx, const char *what, const std::vector<std::string> &orig,
              const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < orig.size() && i < ours.size(); ++i) {
        if (orig[i] != ours[i]) {
            ctx.Fail("%s differs at log[%zu]:\n  orig=%s\n  ours=%s", what, i, orig[i].c_str(), ours[i].c_str());
            return false;
        }
    }
    if (orig.size() != ours.size()) {
        const char *extra = orig.size() > ours.size() ? orig[ours.size()].c_str() : ours[orig.size()].c_str();
        ctx.Fail("%s log length mismatch: orig=%zu ours=%zu (first extra: %s)", what, orig.size(), ours.size(), extra);
        return false;
    }
    return true;
}

void CheckEq(difftest::Context &ctx, const char *what, uint32_t a, uint32_t b)
{
    ++ctx.cases;
    if (a != b) ctx.Fail("%s: orig=0x%x ours=0x%x", what, a, b);
}
void CheckEqBool(difftest::Context &ctx, const char *what, bool a, bool b)
{
    ++ctx.cases;
    if (a != b) ctx.Fail("%s: orig=%s ours=%s", what, a ? "true" : "false", b ? "true" : "false");
}
void CheckEqStr(difftest::Context &ctx, const char *what, const std::string &a, const std::string &b)
{
    ++ctx.cases;
    if (a != b) ctx.Fail("%s: orig='%s' ours='%s'", what, a.c_str(), b.c_str());
}

void AddRefHandlers(Fake &f)
{
    f.On(0, 2, [](void *, const uint32_t *a) {
        WriteOut(a[1], nullptr);
        return 0u;
    });
    f.On(1, 0, [&f](void *, const uint32_t *) {
        LogNC(f.obj.label + ".AddRef");
        return 2u;
    });
    f.On(2, 0, [&f](void *, const uint32_t *) {
        LogNC(f.obj.label + ".Release");
        return 1u;
    });
}

// Tracked game heap / RZMemory / Service allocator redirects.
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
int __cdecl StubAtexit(void (*)()) { return 0; }
void *__cdecl HeapRZMalloc(uint32_t n) { return ::operator new(n); }
void __cdecl HeapRZFree(void *p) { ::operator delete(p); }

struct GameHeapScope {
    shape::CodePatch newPatch{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch delPatch{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch atexitPatch{0x824cbe, shape::CodeOf(&StubAtexit)};
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &HeapRZMalloc};
    shape::StandIn rzFree{0x1be3a1, &RZMemory::Free, &HeapRZFree};
};

// Deterministic stopwatch counter.
uint64_t gFakeCounter = 1000;
int32_t __cdecl StandCounterOrig(uint64_t *out)
{
    *out = gFakeCounter;
    return 1;
}
void StandCounterOurs(uint64_t *out) { *out = gFakeCounter; }

struct StopwatchScope {
    Cells cells;
    shape::CodePatch counterPatch{0x1c95c4, shape::CodeOf(&StandCounterOrig)};
    cRZStopwatch::CounterFn savedOverride;

    explicit StopwatchScope(difftest::Context &ctx) : cells(ctx), savedOverride(cRZStopwatch::sPerformanceCounterOverride)
    {
        cells.Set(cRZStopwatch::kOverheadRva, 0u);
        cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
        uint32_t oneFloat = 0;
        const float one = 1.0f;
        std::memcpy(&oneFloat, &one, 4);
        cells.Set(cRZStopwatch::kScalesRva + (cTSWinProcOptionsPanelPerformance::kStopwatchModeMs - 2) * 4, oneFloat);
        cRZStopwatch::sPerformanceCounterOverride = &StandCounterOurs;
        gFakeCounter = 1000;
    }
    ~StopwatchScope() { cRZStopwatch::sPerformanceCounterOverride = savedOverride; }
};

// Stand-in for LoadUIImageResource (0x743877) shared by both sides.
std::map<uint32_t, Fake *> gUiImages;
void __cdecl StandLoadUIImage(uint32_t resId, uint32_t iid, void **out, uint32_t group)
{
    LogNC("LoadUIImage(" + Hex(resId) + "," + Hex(iid) + "," + Hex(group) + ")");
    auto it = gUiImages.find(resId);
    if (it != gUiImages.end() && it->second) {
        *out = it->second->get();
        LogNC(it->second->obj.label + ".AddRef");
    } else {
        *out = nullptr;
    }
}

// Stand-ins for external/private helpers called via OriginalFunction.
void __fastcall StandTickRevert(void *, void *) { LogNC("helper.TickRevert"); }
void __fastcall StandSetShadows(void *, void *, uint32_t enabled)
{
    LogNC(std::string("helper.SetShadows(") + ((enabled & 0xffu) ? "1" : "0") + ")");
}
void __fastcall StandApplyChanges(void *, void *) { LogNC("helper.ApplyChanges"); }
void __cdecl StandNotifyCfg() { LogNC("helper.NotifyCfg"); }
uint32_t gSupportedModeMask = 0xffffffffu;
uint32_t gSupportedCallIdx = 0;
bool __fastcall StandIsSupportedMode(void *, void *, const cTSWinProcOptionsPanelPerformance::DisplayMode *m)
{
    const bool ok = ((gSupportedModeMask >> (gSupportedCallIdx & 31u)) & 1u) != 0u;
    ++gSupportedCallIdx;
    LogNC("helper.IsSupportedMode(" + N(m->mWidth) + "x" + N(m->mHeight) + "@" + N(m->mRefreshRate) + ")->" +
          (ok ? "1" : "0"));
    return ok;
}
void __fastcall StandSelectTab(void *, void *, uint32_t tab) { LogNC("helper.SelectTab(" + N(tab) + ")"); }
void __cdecl StandServiceCallWithHeld(const void *obj, uint32_t arg)
{
    LogNC(std::string("ServiceCallWithHeld(") + (obj ? "nonnull" : "null") + "," + N(arg) + ")");
}
Fake *gSvcBReturn = nullptr;
Fake *gSvcQueryBReturn = nullptr;
ScopedRef *__fastcall StandAcquireSvcB(ScopedRef *out)
{
    LogNC("helper.AcquireSvcB->" + std::string(gSvcBReturn ? "nonnull" : "null"));
    out->mObject = gSvcBReturn ? gSvcBReturn->get() : nullptr;
    return out;
}
void *__fastcall StandQueryWithIdsB(ScopedRef *out, void *)
{
    LogNC("helper.QueryWithIdsB->" + std::string(gSvcQueryBReturn ? "nonnull" : "null"));
    out->mObject = gSvcQueryBReturn ? gSvcQueryBReturn->get() : nullptr;
    return out;
}

struct FakeWinObj {
    Fake fake;
    std::map<uint32_t, FakeWinObj *> children;
    std::map<std::pair<uint32_t, uint32_t>, Fake *> ifaces;
    uint32_t flags = 0;
    int32_t width = 200;
    int32_t height = 100;

    explicit FakeWinObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(38, 1, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            if (it == children.end() || !it->second) return 0u;
            return U(it->second->get());
        });
        fake.On(39, 1, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            if (it == children.end() || !it->second) return 0u;
            return U(it->second->get());
        });
        fake.On(45, 3, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".GetChildIface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            auto it = ifaces.find({a[0], a[1]});
            if (it != ifaces.end() && it->second) {
                WriteOut(a[2], it->second->get());
                LogNC(it->second->obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        fake.On(49, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(width); });
        fake.On(50, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(height); });
        fake.On(82, 1, [this](void *, const uint32_t *a) { return (flags & a[0]) ? 1u : 0u; });
        fake.On(83, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetFlag(" + Hex(a[0]) + "," + N(a[1] & 0xffu) + ")");
            if (a[1] & 0xffu) flags |= a[0];
            else flags &= ~a[0];
            return 1u;
        });
        fake.On(84, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetVisible(" + N(a[0]) + ")");
            return 0u;
        });
        fake.On(85, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".Hide");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeBtnObj {
    Fake fake;
    FakeWinObj win;
    uint32_t styles = 0;

    explicit FakeBtnObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(4, 1, [this](void *, const uint32_t *a) { return (styles & a[0]) ? 1u : 0u; });
        fake.On(5, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetStyle(" + Hex(a[0]) + "," + N(a[1] & 0xffu) + ")");
            if (a[1] & 0xffu) styles |= a[0];
            else styles &= ~a[0];
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeImageObj {
    Fake fake;
    int32_t width = 32;
    int32_t height = 16;

    explicit FakeImageObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(9, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(width); });
        fake.On(10, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(height); });
    }
    void *get() { return fake.get(); }
};

struct FakeScrollbarObj {
    Fake fake;
    explicit FakeScrollbarObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(6, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetValue(" + N(int32_t(a[0])) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(9, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMin(" + N(int32_t(a[0])) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(11, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMax(" + N(int32_t(a[0])) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

uint32_t __fastcall FakeSetScrollbar6(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                                      uint32_t e, uint32_t f)
{
    uint32_t args[6] = {a, b, c, d, e, f};
    return cc_test::cfx::Dispatch(self, 52, args);
}

struct FakeListBoxObj {
    Fake fake;
    FakeWinObj win;
    uint32_t rowHeight = 14;
    uint32_t colCount = 0;
    int32_t selectedRow = 0;
    std::vector<std::string> rows;
    bool qiOk = true;

    explicit FakeListBoxObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(0, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".QI(" + Hex(a[0]) + ")->" + (qiOk ? "1" : "0"));
            if (qiOk) {
                WriteOut(a[1], fake.get());
                LogNC(fake.obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[1], nullptr);
            return 0u;
        });
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(4, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetVisibleRows(" + N(a[0]) + ")");
            return 1u;
        });
        fake.On(5, 1, [this](void *, const uint32_t *a) {
            rowHeight = a[0];
            LogNC(fake.obj.label + ".SetRowHeight(" + N(a[0]) + ")");
            return 1u;
        });
        fake.On(6, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetFont(" + (a[0] ? "nonnull" : "null") + ")");
            return 1u;
        });
        fake.On(7, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetTransparent(" + N(a[0] & 0xffu) + ")");
            return 1u;
        });
        fake.On(12, 0, [this](void *, const uint32_t *) { return rowHeight; });
        fake.On(13, 1, [this](void *, const uint32_t *a) {
            ++colCount;
            LogNC(fake.obj.label + ".AddColumn(" + N(a[0]) + ")");
            return 1u;
        });
        fake.On(14, 0, [this](void *, const uint32_t *) { return colCount; });
        fake.On(19, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(rows.size()); });
        fake.On(20, 4, [this](void *, const uint32_t *a) {
            rows.emplace_back();
            LogNC(fake.obj.label + ".AddImageRow(flag=" + N(a[3] & 0xffu) + ")");
            return 1u;
        });
        fake.On(24, 5, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[1]);
            const std::string t = s ? s->ToChar() : "";
            if (a[0] < rows.size()) rows[a[0]] = t;
            const uint32_t *colors = reinterpret_cast<const uint32_t *>(a[2]);
            LogNC(fake.obj.label + ".AddTextCell(" + N(a[0]) + "," + t + ",c0=" + Hex(colors ? colors[0] : 0) + ")");
            return 1u;
        });
        fake.On(26, 1, [this](void *, const uint32_t *a) {
            rows.clear();
            LogNC(fake.obj.label + ".ClearRows(" + N(a[0] & 0xffu) + ")");
            return 1u;
        });
        fake.On(28, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetRowEnabled(" + N(a[0]) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(32, 3, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<cIGZString *>(a[2]);
            const std::string t = (a[0] < rows.size()) ? rows[a[0]] : "";
            if (out) out->FromChar(t.c_str());
            LogNC(fake.obj.label + ".GetCellText(" + N(a[0]) + "," + N(a[1]) + ")->" + t);
            return 1u;
        });
        fake.On(38, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMultiSelect(" + N(a[0] & 0xffu) + "," + N(a[1] & 0xffu) + ")");
            return 0u;
        });
        fake.On(41, 4, [this](void *, const uint32_t *a) {
            selectedRow = static_cast<int32_t>(a[0]);
            LogNC(fake.obj.label + ".SelectRow(" + N(a[0]) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(43, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(selectedRow); });
        fake.On(48, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetSelectedBgColor(" + Hex(a[0]) + "," + N(a[1] & 0xffu) + ")");
            return 0u;
        });
        fake.obj.table[52] = reinterpret_cast<void *>(&FakeSetScrollbar6);
        fake.obj.handlers[52] = [](void *self, const uint32_t *a) {
            const auto *o = static_cast<cc_test::cfx::Obj *>(self);
            LogNC(o->label + ".SetScrollbar(" + N(a[0] & 0xffu) + "," + N(a[1] & 0xffu) + ",pad=" + N(a[5]) + ")");
            return 0u;
        };
    }
    void *get() { return fake.get(); }
};

struct FakeModeIter {
    Fake fake;
    const std::vector<cTSWinProcOptionsPanelPerformance::DisplayMode> *modes = nullptr;
    size_t idx = 0;

    explicit FakeModeIter(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(4, 1, [this](void *, const uint32_t *) {
            return (!modes || idx >= modes->size()) ? 1u : 0u;
        });
        fake.On(5, 1, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<cTSWinProcOptionsPanelPerformance::DisplayMode *>(a[0]);
            if (modes && idx < modes->size()) *out = (*modes)[idx];
            else *out = {};
            return 0u;
        });
        fake.On(6, 0, [this](void *, const uint32_t *) {
            ++idx;
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeDeviceEnum {
    Fake fake{"deviceEnum"};
    std::vector<cTSWinProcOptionsPanelPerformance::DisplayMode> modes;
    FakeModeIter iter{"modeIter"};
    Fake modeEnd{"modeEnd"};
    uint32_t maxAA = 2;

    FakeDeviceEnum()
    {
        AddRefHandlers(fake);
        AddRefHandlers(modeEnd);
        iter.modes = &modes;
        fake.On(7, 2, [this](void *, const uint32_t *a) {
            iter.idx = 0;
            uint32_t *out = reinterpret_cast<uint32_t *>(a[0]);
            out[0] = U(iter.get());
            out[1] = 0;
            out[2] = U(modeEnd.get());
            LogNC("deviceEnum.EnumModes(pf=" + Hex(a[1]) + ")");
            return 0u;
        });
        fake.On(18, 3, [this](void *, const uint32_t *a) {
            LogNC("deviceEnum.MaxAA(" + N(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + ")->" + N(maxAA));
            return maxAA;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeDevice {
    Fake fake{"device"};
    FakeDeviceEnum devEnum;
    bool windowed = true;

    FakeDevice()
    {
        AddRefHandlers(fake);
        fake.On(16, 0, [this](void *, const uint32_t *) { return U(devEnum.get()); });
        fake.On(37, 0, [this](void *, const uint32_t *) { return windowed ? 1u : 0u; });
    }
    void *get() { return fake.get(); }
};

struct FakeGraphicSys {
    Fake fake{"graphicSys"};
    FakeDevice *curDevice = nullptr;

    FakeGraphicSys()
    {
        AddRefHandlers(fake);
        fake.On(21, 0, [this](void *, const uint32_t *) { return curDevice ? 0u : 0xffffffffu; });
        fake.On(24, 1, [this](void *, const uint32_t *) { return U(curDevice ? curDevice->get() : nullptr); });
    }
    void *get() { return fake.get(); }
};

struct FakePixelFormats {
    Fake fake{"pixelFormats"};
    uint32_t fmt = 0x3232;

    FakePixelFormats()
    {
        AddRefHandlers(fake);
        fake.On(6, 5, [this](void *, const uint32_t *a) {
            LogNC("pixelFormats.GetARGB(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[4]) +
                  ")");
            return fmt;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeCanvas {
    Fake fake{"canvas"};
    bool captionless = false;

    FakeCanvas()
    {
        AddRefHandlers(fake);
        fake.On(10, 0, [this](void *, const uint32_t *) { return captionless ? 1u : 0u; });
    }
    void *get() { return fake.get(); }
};

struct FakeSettings {
    Fake fake{"settings"};
    std::map<std::string, uint32_t> u32vals;
    std::map<std::string, uint8_t> boolvals;
    cRZString modeStr;
    bool hasModeStr = true;

    FakeSettings()
    {
        AddRefHandlers(fake);
        modeStr.mRefCount = 1;
        fake.On(3, 2, [this](void *, const uint32_t *a) {
            const auto *k = reinterpret_cast<const std::string *>(a[0]);
            const auto *any = reinterpret_cast<const ::cIGZAny *>(a[1]);
            if (any->GetType() == 0xcba908e1u) {
                const uint8_t v = static_cast<const gz::AnyBoolean *>(any)->mValue;
                boolvals[*k] = v;
                LogNC("settings.SetBool(" + *k + "," + N(uint32_t(v)) + ")");
            } else {
                const uint32_t v = static_cast<const gz::AnyUint32 *>(any)->mValue;
                u32vals[*k] = v;
                LogNC("settings.SetU32(" + *k + "," + N(v) + ")");
            }
            return 1u;
        });
        fake.On(9, 2, [this](void *, const uint32_t *a) {
            const auto *k = reinterpret_cast<const std::string *>(a[0]);
            auto *any = reinterpret_cast<::cIGZAny *>(a[1]);
            if (any->GetType() == 0x0b8bea18u) {
                if (!hasModeStr) {
                    LogNC("settings.GetStr(" + *k + ")->MISS");
                    return 0u;
                }
                static_cast<gz::AnyString *>(any)->mString = modeStr.AsInterface();
                modeStr.AddRef();
                LogNC("settings.GetStr(" + *k + ")->" + modeStr.mString);
                return 1u;
            }
            if (any->GetType() == 0xcba908e1u) {
                auto it = boolvals.find(*k);
                if (it == boolvals.end()) {
                    LogNC("settings.GetBool(" + *k + ")->MISS");
                    return 0u;
                }
                static_cast<gz::AnyBoolean *>(any)->mValue = it->second;
                LogNC("settings.GetBool(" + *k + ")->" + N(uint32_t(it->second)));
                return 1u;
            }
            auto it = u32vals.find(*k);
            if (it == u32vals.end()) {
                LogNC("settings.GetU32(" + *k + ")->MISS");
                return 0u;
            }
            static_cast<gz::AnyUint32 *>(any)->mValue = it->second;
            LogNC("settings.GetU32(" + *k + ")->" + N(it->second));
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeConfigMgr {
    Fake fake{"configMgr"};
    std::map<std::string, uint32_t> opts;
    std::map<std::string, uint32_t> defOpts;

    FakeConfigMgr()
    {
        AddRefHandlers(fake);
        fake.On(13, 2, [this](void *, const uint32_t *a) {
            const std::string k = reinterpret_cast<const char *>(a[0]);
            opts[k] = a[1];
            LogNC("configMgr.SetOpt(" + k + "," + N(a[1]) + ")");
            return 0u;
        });
        fake.On(14, 2, [this](void *, const uint32_t *a) {
            const std::string k = reinterpret_cast<const char *>(a[0]);
            const uint32_t v = opts.count(k) ? opts[k] : 99u;
            *reinterpret_cast<uint32_t *>(a[1]) = v;
            LogNC("configMgr.GetOpt(" + k + ")->" + N(v));
            return 0u;
        });
        fake.On(16, 2, [this](void *, const uint32_t *a) {
            const std::string k = reinterpret_cast<const char *>(a[0]);
            const uint32_t v = defOpts.count(k) ? defOpts[k] : 99u;
            *reinterpret_cast<uint32_t *>(a[1]) = v;
            LogNC("configMgr.GetDefOpt(" + k + ")->" + N(v));
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeMsgServer {
    Fake fake{"msgServer"};

    FakeMsgServer()
    {
        AddRefHandlers(fake);
        fake.On(3, 1, [](void *, const uint32_t *a) {
            auto *msg = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            LogNC("msgServer.Send(type=" + Hex(msg->GetType()) + ",d1=" + Hex(msg->GetData1()) + ")");
            return 1u;
        });
        fake.On(4, 2, [](void *, const uint32_t *a) {
            auto *msg = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            LogNC("msgServer.Post(type=" + Hex(msg->GetType()) + ",d1=" + Hex(msg->GetData1()) + ",d2=" +
                  Hex(msg->GetData2()) + ",unk=" + Hex(U(msg->GetIGZUnknown())) + ",p=" + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(5, 2, [](void *, const uint32_t *a) {
            LogNC("msgServer.AddNotif(" + Hex(a[1]) + ")");
            return 1u;
        });
        fake.On(6, 2, [](void *, const uint32_t *a) {
            LogNC("msgServer.RemoveNotif(" + Hex(a[1]) + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeUcpState {
    Fake fake{"ucpState"};
    uint32_t storedTab = 0;

    FakeUcpState()
    {
        AddRefHandlers(fake);
        fake.On(4, 2, [this](void *, const uint32_t *a) {
            storedTab = a[1];
            LogNC("ucpState.Save(" + Hex(a[0]) + "," + N(a[1]) + ")");
            return 0u;
        });
        fake.On(7, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[1]) = storedTab;
            LogNC("ucpState.Load(" + Hex(a[0]) + ")->" + N(storedTab));
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeToolbar {
    Fake fake{"toolbar"};
    FakeUcpState *ucpState = nullptr;
    int32_t panelMode = 0;
    uint32_t dialogResult = cTSWinProcOptionsPanel::kSaveDialogConfirmed;

    FakeToolbar()
    {
        AddRefHandlers(fake);
        fake.On(4, 0, [](void *, const uint32_t *) {
            LogNC("toolbar.Notify4");
            return 0u;
        });
        fake.On(14, 0, [this](void *, const uint32_t *) { return U(ucpState ? ucpState->get() : nullptr); });
        fake.On(23, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(panelMode); });
        fake.On(45, 0, [](void *, const uint32_t *) {
            LogNC("toolbar.HelpText");
            return 0x77u;
        });
        fake.On(82, 5, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cTSString *>(a[0]);
            LogNC("toolbar.ShowDialog(" + std::string(s ? s->mString.ToChar() : "") + ",title=" + Hex(a[1]) +
                  ",flags=" + N(a[2]) + "," + N(a[3]) + "," + N(a[4]) + ")->" + Hex(dialogResult));
            return dialogResult;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeLotInfo {
    Fake fake{"lotInfo"};
    bool isTutorial = false;

    FakeLotInfo()
    {
        AddRefHandlers(fake);
        fake.On(16, 1, [this](void *, const uint32_t *a) {
            LogNC("lotInfo.Flag(" + std::string(reinterpret_cast<const char *>(a[0])) + ")->" +
                  (isTutorial ? "1" : "0"));
            return isTutorial ? 1u : 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeSubInfo {
    Fake fake{"subInfo"};
    uint32_t lotId = 42;

    FakeSubInfo()
    {
        AddRefHandlers(fake);
        fake.On(18, 0, [this](void *, const uint32_t *) { return lotId; });
    }
    void *get() { return fake.get(); }
};

struct FakeGameStateCtrl {
    Fake fake{"gsc"};
    uint32_t modeId = 0x1234;
    FakeLotInfo *lotInfo = nullptr;
    FakeSubInfo subInfo;
    uint32_t activeFamily = 100;
    bool slot24 = false;
    bool slot25 = false;
    bool slot26 = false;

    FakeGameStateCtrl()
    {
        AddRefHandlers(fake);
        fake.On(5, 0, [this](void *, const uint32_t *) { return modeId; });
        fake.On(6, 0, [this](void *, const uint32_t *) { return U(lotInfo ? lotInfo->get() : nullptr); });
        fake.On(9, 0, [this](void *, const uint32_t *) { return U(subInfo.get()); });
        fake.On(14, 0, [this](void *, const uint32_t *) { return activeFamily; });
        fake.On(24, 0, [this](void *, const uint32_t *) { return slot24 ? 1u : 0u; });
        fake.On(25, 0, [this](void *, const uint32_t *) { return slot25 ? 1u : 0u; });
        fake.On(26, 0, [this](void *, const uint32_t *) { return slot26 ? 1u : 0u; });
    }
    void *get() { return fake.get(); }
};

struct FakeFamilyMgr {
    Fake fake{"familyMgr"};
    uint32_t aptFamily = 100;

    FakeFamilyMgr()
    {
        AddRefHandlers(fake);
        fake.On(12, 1, [this](void *, const uint32_t *a) {
            LogNC("familyMgr.GetAptFamily(" + N(a[0]) + ")->" + N(aptFamily));
            return aptFamily;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeGlobals {
    Fake fake{"globals"};
    FakeGameStateCtrl *gsc = nullptr;
    FakeConfigMgr *cfgMgr = nullptr;
    FakeFamilyMgr *familyMgr = nullptr;

    FakeGlobals()
    {
        AddRefHandlers(fake);
        fake.On(9, 0, [this](void *, const uint32_t *) { return U(familyMgr ? familyMgr->get() : nullptr); });
        fake.On(21, 0, [this](void *, const uint32_t *) { return U(cfgMgr ? cfgMgr->get() : nullptr); });
        fake.On(23, 0, [this](void *, const uint32_t *) { return U(gsc ? gsc->get() : nullptr); });
    }
    void *get() { return fake.get(); }
};

struct FakeCmdLine {
    Fake fake{"cmdLine"};
    bool present = false;
    std::string val;

    FakeCmdLine()
    {
        AddRefHandlers(fake);
        fake.On(8, 3, [this](void *, const uint32_t *a) {
            // Narrowed in lane 261221o per docs/contracts/xbreak-drm.md (user-approved 2026-12-21): report XBreak
            // absent so the original runs its real unpatched dispatchers on the authentic-copy path (no stand-ins).
            const auto *key = reinterpret_cast<const cIGZString *>(a[0]);
            if (key && key->IsEqual("XBreak", true)) return 0u;
            if (!present) return 0u;
            reinterpret_cast<cIGZString *>(a[1])->FromChar(val.c_str());
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeFontMgr {
    Fake fake{"fontMgr"};
    Fake font{"font"};
    bool hasFont = true;

    FakeFontMgr()
    {
        AddRefHandlers(fake);
        AddRefHandlers(font);
        fake.On(5, 1, [this](void *, const uint32_t *a) {
            LogNC("fontMgr.GetFont(" + Hex(a[0]) + ")");
            return hasFont ? U(font.get()) : 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeProgressDlg {
    Fake fake{"progressDlg"};
    FakeProgressDlg()
    {
        AddRefHandlers(fake);
        fake.On(4, 0, [](void *, const uint32_t *) {
            LogNC("progressDlg.Show");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeDialogMgr {
    Fake fake{"dialogMgr"};
    FakeProgressDlg *progressDlg = nullptr;
    FakeDialogMgr()
    {
        AddRefHandlers(fake);
        fake.On(20, 0, [this](void *, const uint32_t *) { return U(progressDlg ? progressDlg->get() : nullptr); });
    }
    void *get() { return fake.get(); }
};

struct FakeSvc10 {
    Fake fake{"svc10"};
    uint32_t value = 0;
    FakeSvc10()
    {
        AddRefHandlers(fake);
        fake.On(19, 0, [this](void *, const uint32_t *) { return value; });
    }
    void *get() { return fake.get(); }
};

struct FakeUISvcMgr {
    Fake fake{"uiSvcMgr"};
    FakeDialogMgr *dialogMgr = nullptr;
    FakeSvc10 *svc10 = nullptr;
    FakeUISvcMgr()
    {
        AddRefHandlers(fake);
        fake.On(5, 0, [this](void *, const uint32_t *) { return U(dialogMgr ? dialogMgr->get() : nullptr); });
        fake.On(12, 0, [this](void *, const uint32_t *) { return U(svc10 ? svc10->get() : nullptr); });
    }
    void *get() { return fake.get(); }
};

struct FakeWinMgr {
    Fake fake{"winMgr"};
    FakeWinObj *mainWin = nullptr;
    bool modal = false;

    FakeWinMgr()
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(mainWin ? mainWin->get() : nullptr); });
        fake.On(38, 1, [](void *, const uint32_t *a) {
            LogNC(std::string("winMgr.SetFocus(") + (a[0] ? "nonnull" : "null") + ")");
            return 0u;
        });
        fake.On(43, 0, [this](void *, const uint32_t *) { return modal ? 1u : 0u; });
    }
    void *get() { return fake.get(); }
};

struct FakeResMgr {
    Fake fake{"resMgr"};
    std::map<uint32_t, cRZString> strings;

    FakeResMgr()
    {
        AddRefHandlers(fake);
        fake.On(3, 5, [this](void *, const uint32_t *a) {
            const uint32_t *key = reinterpret_cast<const uint32_t *>(a[0]);
            auto it = strings.find(key[2]);
            if (it == strings.end()) {
                WriteOut(a[2], nullptr);
                return 0u;
            }
            if (it->second.mRefCount == 0) it->second.mRefCount = 1;
            it->second.AddRef();
            WriteOut(a[2], it->second.AsInterface());
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeFramework {
    Fake fake{"framework"};
    FakeSettings *settings = nullptr;
    FakeFontMgr *fontMgr = nullptr;
    FakeCanvas *canvas = nullptr;
    FakeCmdLine *cmdLine = nullptr;
    FakeMsgServer *msgServer = nullptr;
    FakeWinMgr *winMgr = nullptr;
    FakeUISvcMgr *uiSvcMgr = nullptr;
    FakeToolbar *toolbar = nullptr;

    FakeFramework()
    {
        AddRefHandlers(fake);
        fake.On(5, 3, [this](void *, const uint32_t *a) {
            void *svc = nullptr;
            const char *lbl = nullptr;
            if (a[0] == kSvcSettings && a[1] == kIidSettings && settings) { svc = settings->get(); lbl = "settings.AddRef"; }
            else if (a[0] == kSvcFontMgr && a[1] == kIidFontMgr && fontMgr) { svc = fontMgr->get(); lbl = "fontMgr.AddRef"; }
            else if (a[0] == kSvcCanvas && a[1] == kIidCanvas && canvas) { svc = canvas->get(); lbl = "canvas.AddRef"; }
            else if (a[0] == kSvcMsgServer && a[1] == kIidMsgServer && msgServer) { svc = msgServer->get(); lbl = "msgServer.AddRef"; }
            else if (a[0] == kSvcWinMgr && a[1] == kIidWinMgr && winMgr) { svc = winMgr->get(); lbl = "winMgr.AddRef"; }
            else if (a[0] == kSvcUISvcMgr && a[1] == kIidUISvcMgr && uiSvcMgr) { svc = uiSvcMgr->get(); lbl = "uiSvcMgr.AddRef"; }
            else if (a[0] == kSvcToolbar && a[1] == kIidToolbar && toolbar) { svc = toolbar->get(); lbl = "toolbar.AddRef"; }
            WriteOut(a[2], svc);
            if (svc) {
                if (lbl) LogNC(lbl);
                return 1u;
            }
            return 0u;
        });
        fake.On(21, 0, [this](void *, const uint32_t *) { return U(cmdLine ? cmdLine->get() : nullptr); });
    }
    void *get() { return fake.get(); }
};

struct FakeMsgStd {
    Fake fake{"stdMsg"};
    uint32_t type = 0;
    bool qiOk = true;
    FakeMsgStd()
    {
        AddRefHandlers(fake);
        fake.On(0, 2, [this](void *, const uint32_t *a) {
            if (qiOk && a[0] == cIGZMessage2Standard::kIid) {
                WriteOut(a[1], fake.get());
                LogNC("stdMsg.AddRef");
                return 1u;
            }
            WriteOut(a[1], nullptr);
            return 0u;
        });
        fake.On(4, 0, [this](void *, const uint32_t *) { return type; });
    }
    void *get() { return fake.get(); }
};

struct World {
    Cells cells;
    GameHeapScope heap;
    StopwatchScope sw;
    FakeFramework fw;
    FakeGlobals globals;
    FakeGameStateCtrl gsc;
    FakeConfigMgr cfgMgr;
    FakeFamilyMgr familyMgr;
    FakeSettings settings;
    FakeFontMgr fontMgr;
    FakeCanvas canvas;
    FakeCmdLine cmdLine;
    FakeToolbar toolbar;
    FakeUcpState ucpState;
    FakeMsgServer msgServer;
    FakeWinMgr winMgr;
    FakeUISvcMgr uiSvcMgr;
    FakeDialogMgr dialogMgr;
    FakeSvc10 svc10;
    FakeResMgr resMgr;
    FakeGraphicSys graphicSys;
    FakePixelFormats pixelFormats;
    FakeDevice device;
    Fake allocSvc{"allocSvc"};

    shape::StandIn loadImgPatch{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    std::optional<shape::StandIn> tickPatch;
    std::optional<shape::StandIn> shadowsPatch;
    std::optional<shape::StandIn> applyPatch;
    std::optional<shape::StandIn> notifyCfgPatch;
    std::optional<shape::StandIn> isSuppPatch;
    std::optional<shape::StandIn> selectTabPatch;
    shape::StandIn svcHeldPatch{0xb41750, &ServiceCallWithHeld, &StandServiceCallWithHeld};
    shape::StandIn acqSvcBStandIn{kRvaAcquireSvcB, &AcquireAudioMusicManager, &StandAcquireSvcB};
    shape::StandIn qrySvcBPatch{kRvaQueryWithIdsB, &ServiceQueryHolder::QueryWithIdsB, &StandQueryWithIdsB};

    explicit World(difftest::Context &ctx, bool stubHelpers = true, bool stubIsSupported = true) : cells(ctx), sw(ctx)
    {
        if (stubIsSupported) {
            isSuppPatch.emplace(kRvaIsSupportedMode, &cTSWinProcOptionsPanelPerformance::IsSupportedDisplayMode,
                                &StandIsSupportedMode);
        }
        if (stubHelpers) {
            tickPatch.emplace(kRvaTickRevert, &cTSWinProcOptionsPanelPerformance::TickRevertTimer, &StandTickRevert);
            shadowsPatch.emplace(kRvaSetShadows, &cTSWinProcOptionsPanelPerformance::SetShadowsEnabled,
                                 &StandSetShadows);
            applyPatch.emplace(kRvaApplyChanges, &cTSWinProcOptionsPanelPerformance::ApplyChanges, &StandApplyChanges);
            notifyCfgPatch.emplace(kRvaNotifyCfg, &cTSWinProcOptionsPanelPerformance::NotifyConfigChanged,
                                   &StandNotifyCfg);
            selectTabPatch.emplace(kRvaSelectTab, &cTSWinProcOptionsPanel::SelectTab, &StandSelectTab);
        }
        fw.settings = &settings;
        fw.fontMgr = &fontMgr;
        fw.canvas = &canvas;
        fw.cmdLine = &cmdLine;
        fw.msgServer = &msgServer;
        fw.winMgr = &winMgr;
        fw.uiSvcMgr = &uiSvcMgr;
        fw.toolbar = &toolbar;
        globals.gsc = &gsc;
        globals.cfgMgr = &cfgMgr;
        globals.familyMgr = &familyMgr;
        toolbar.ucpState = &ucpState;
        uiSvcMgr.dialogMgr = &dialogMgr;
        uiSvcMgr.svc10 = &svc10;
        graphicSys.curDevice = &device;

        allocSvc.On(3, 1, [](void *, const uint32_t *a) { return U(::operator new(a[0])); });
        allocSvc.On(4, 1, [](void *, const uint32_t *a) {
            ::operator delete(reinterpret_cast<void *>(a[0]));
            return 0u;
        });

        cells.Set(kCellFramework, U(fw.get()));
        cells.Set(kCellGlobals, U(globals.get()));
        cells.Set(kCellToolbar, U(toolbar.get()));
        cells.Set(kCellUISvcMgr, U(uiSvcMgr.get()));
        cells.Set(kCellGameStateCtrl, U(gsc.get()));
        cells.Set(kCellWinMgr, U(winMgr.get()));
        cells.Set(kCellMsgServerA, U(msgServer.get()));
        cells.Set(kCellMsgServer, U(msgServer.get()));
        cells.Set(kCellResMgr, U(resMgr.get()));
        cells.Set(0x10faf94, 0xffffffffu);
        cells.Set(kCellGraphicSys, U(graphicSys.get()));
        cells.Set(kCellPixelFormats, U(pixelFormats.get()));
        cells.Set(kCellAllocSvc, U(allocSvc.get()));
        cells.Set(kCellAllocGuard, 1u);

        gUiImages.clear();
        cc_test::cfx::gLog.clear();
        gSupportedModeMask = 0xffffffffu;
        gSupportedCallIdx = 0;
        gSvcBReturn = nullptr;
        gSvcQueryBReturn = nullptr;
    }
};

constexpr uint32_t kIidMsgTarget2 = 0x452294aa;

// Direct call helpers for orig vs ours (using ctx.Original).
template <class R, class... A> R CallOrigThis(difftest::Context &ctx, uint32_t rva, void *self, A... a)
{
    return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(self, a...);
}
template <class R, class... A> R CallOrigCdecl(difftest::Context &ctx, uint32_t rva, A... a)
{
    return ctx.Original<R(__cdecl *)(A...)>(rva)(a...);
}
void *OrigCtor(difftest::Context &ctx, uint32_t rva, void *mem) { return CallOrigThis<void *>(ctx, rva, mem); }
void OrigDtor(difftest::Context &ctx, uint32_t rva, void *obj) { CallOrigThis<void>(ctx, rva, obj); }
void *OrigDelDtor(difftest::Context &ctx, uint32_t rva, void *obj, uint32_t flags)
{
    return CallOrigThis<void *>(ctx, rva, obj, flags);
}

} // namespace optc_test

using namespace optc_test;

DIFF_TEST(OptionsPanelPerf_Lifetime4Way, 0x64ab12)
{
    World w(ctx);
    Fake fC{"c"}, f80{"f80"}, fArr{"arr"}, fSel{"sel"}, fRes{"res"}, fRef{"ref"}, fAA{"aa"}, fBtn{"btn"}, fWin{"win"};
    Fake fBaseWin{"baseWin"};
    Fake *allFakes[] = {&fC, &f80, &fArr, &fSel, &fRes, &fRef, &fAA, &fBtn, &fWin, &fBaseWin};
    for (Fake *f : allFakes) AddRefHandlers(*f);

    auto populate = [&](void *obj) {
        auto *p = static_cast<cTSWinProcOptionsPanelPerformance *>(obj);
        p->mWindow = static_cast<ifaces::cIGZWin *>(fBaseWin.get());
        p->mModeMap.emplace(1u, cTSWinProcOptionsPanelPerformance::DisplayMode{800, 600, 0, 60, 0});
        p->mModeMap.emplace(2u, cTSWinProcOptionsPanelPerformance::DisplayMode{1024, 768, 0, 75, 0});
        p->mScrollbarContainer = static_cast<cIGZLegacyImage *>(fC.get());
        p->mUnidentified80 = static_cast<cIGZUnknown *>(f80.get());
        p->mScrollbarArrows = static_cast<cIGZLegacyImage *>(fArr.get());
        p->mSelectionImage = static_cast<cIGZLegacyImage *>(fSel.get());
        p->mResolutionList = static_cast<cITSWinListBox *>(fRes.get());
        p->mRefreshRateList = static_cast<cITSWinListBox *>(fRef.get());
        p->mAAScrollbar = static_cast<cIGZWinScrollbar2 *>(fAA.get());
        p->mApplyButton = static_cast<cIGZWinBtn *>(fBtn.get());
        p->mPanelWindow = static_cast<ifaces::cIGZWin *>(fWin.get());
    };

    const std::vector<std::string> expectedReleases = {
        "win.Release", "btn.Release", "aa.Release", "ref.Release", "res.Release",
        "sel.Release", "arr.Release", "f80.Release", "c.Release", "baseWin.Release",
    };

    // 4-way ctor x dtor on populated objects.
    for (int ci = 0; ci < 2; ++ci) {
        for (int di = 0; di < 2; ++di) {
            alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize];
            std::memset(buf, 0xa5, sizeof buf);
            cc_test::cfx::gLog.clear();
            std::vector<std::string> log;
            {
                difftest::AllocationCounter ac;
                if (ci == 0) OrigCtor(ctx, kRvaPerfCtor, buf);
                else new (buf) cTSWinProcOptionsPanelPerformance();
                CheckEq(ctx, "perf.colors[0]", ReadU32(buf, 0x9c), 0xff000000u);
                CheckEq(ctx, "perf.colors[4]", ReadU32(buf, 0xac), 0xff000000u);
                CheckEq(ctx, "perf.sw.mode", ReadU32(buf, 0xb0), 4u);
                CheckEq(ctx, "perf.unidD8[0]", ReadU32(buf, 0xd8), 0u);
                CheckEq(ctx, "perf.unidD8[4]", ReadU32(buf, 0xe8), 0u);
                populate(buf);
                cc_test::cfx::gLog.clear();
                if (di == 0) OrigDtor(ctx, kRvaPerfDtor, buf);
                else reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->~cTSWinProcOptionsPanelPerformance();
                CheckEq(ctx, "perf.4way.blocks", static_cast<uint32_t>(ac.Blocks()), 0u);
            }
            log = cc_test::cfx::gLog;
            SameLogs(ctx, "perf.4way.dtor", expectedReleases, log);
        }
    }

    // 4-way ctor x deleting dtor (flags=0 and flags=1).
    for (uint32_t flags : {0u, 1u}) {
        for (int ci = 0; ci < 2; ++ci) {
            for (int di = 0; di < 2; ++di) {
                cc_test::cfx::gLog.clear();
                std::vector<std::string> log;
                void *mem = nullptr;
                void *ret = nullptr;
                bool wasFreed = false;
                {
                    difftest::AllocationCounter ac;
                    mem = ::operator new(cTSWinProcOptionsPanelPerformance::kSize);
                    std::memset(mem, 0x5a, cTSWinProcOptionsPanelPerformance::kSize);
                    if (ci == 0) OrigCtor(ctx, kRvaPerfCtor, mem);
                    else new (mem) cTSWinProcOptionsPanelPerformance();
                    populate(mem);

                    {
                        difftest::NotCounted nc;
                        cc_test::cfx::gLog.clear();
                    }
                    difftest::FreeRecorder fr;
                    ret = (di == 0)
                              ? OrigDelDtor(ctx, kRvaPerfDelDtor, mem, flags)
                              : cTSWinProcOptionsPanelPerformanceAdapters::DeletingDestructor(
                                    static_cast<cTSWinProcOptionsPanelPerformance *>(mem), nullptr, flags);
                    wasFreed = fr.Freed(mem);
                    if (flags == 0 && !wasFreed) {
                        ::operator delete(mem);
                    }
                    CheckEq(ctx, "perf.delDtor.blocks", static_cast<uint32_t>(ac.Blocks()), 0u);
                }
                log = cc_test::cfx::gLog;
                CheckEq(ctx, "perf.delDtor.ret", U(ret), U(mem));
                SameLogs(ctx, "perf.delDtor.log", expectedReleases, log);
                if (flags == 0) {
                    CheckEqBool(ctx, "perf.delDtor.notFreed", wasFreed, false);
                } else {
                    CheckEqBool(ctx, "perf.delDtor.freed", wasFreed, true);
                }
            }
        }
    }

    // Create() factory check.
    auto *origFace = CallOrigCdecl<cITSWinProcOptionsPanelPerformance *>(ctx, kRvaPerfCreate);
    auto *ourFace = cTSWinProcOptionsPanelPerformance::Create();
    CheckEqBool(ctx, "perf.create.orig", origFace != nullptr, true);
    CheckEqBool(ctx, "perf.create.ours", ourFace != nullptr, true);
    OrigDelDtor(ctx, kRvaPerfDelDtor, reinterpret_cast<uint8_t *>(origFace) - 0x28, 1);
    cTSWinProcOptionsPanelPerformanceAdapters::DeletingDestructor(
        static_cast<cTSWinProcOptionsPanelPerformance *>(ourFace), nullptr, 1);
}

DIFF_TEST(OptionsPanelPerf_QIAndBasicSlots, 0x64caec)
{
    World w(ctx);
    alignas(8) uint8_t origBuf[cTSWinProcOptionsPanelPerformance::kSize]{};
    alignas(8) uint8_t ourBuf[cTSWinProcOptionsPanelPerformance::kSize]{};
    OrigCtor(ctx, kRvaPerfCtor, origBuf);
    auto *ours = new (ourBuf) cTSWinProcOptionsPanelPerformance();

    // QI on all faces and IIDs.
    const uint32_t iids[] = {0u, 1u, cITSWinProcOptionsPanelPerformance::kIID, cITSWinProcOptionsSubPanel::kIID,
                             kIidMsgTarget2, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        void *oOut = nullptr, *uOut = nullptr;
        const bool okO = CallOrigThis<bool>(ctx, kRvaPerfQI, origBuf, iid, &oOut);
        const bool okU = ours->QueryInterface(iid, &uOut);
        CheckEqBool(ctx, "perf.qi.ok", okO, okU);
        CheckEqBool(ctx, "perf.qi.null", oOut == nullptr, uOut == nullptr);
        if (okO && okU) {
            CheckEq(ctx, "perf.qi.off", U(oOut) - U(origBuf), U(uOut) - U(ourBuf));
        }
    }
    CheckEqBool(ctx, "perf.qi.nullPpv",
                CallOrigThis<bool>(ctx, kRvaPerfQI, origBuf, cITSWinProcOptionsPanelPerformance::kIID, nullptr),
                ours->QueryInterface(cITSWinProcOptionsPanelPerformance::kIID, nullptr));

    // DoWinProcMessage.
    WindowMessage timerMsg{cTSWinProcOptionsPanelPerformance::kMsgTimerTick, 0, 0, 0};
    WindowMessage otherMsg{0x12345678u, 0, 0, 0};
    for (WindowMessage *m : {&timerMsg, &otherMsg}) {
        cc_test::cfx::gLog.clear();
        const bool rO = CallOrigThis<bool>(ctx, kRvaPerfDoWinMsg, origBuf, nullptr, m);
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        const bool rU = ours->DoWinProcMessage(nullptr, m);
        const auto logU = cc_test::cfx::gLog;
        CheckEqBool(ctx, "perf.doWinMsg.ret", rO, rU);
        SameLogs(ctx, "perf.doWinMsg.log", logO, logU);
    }

    // DoMessage (+12 face).
    FakeMsgStd stdMsg;
    for (uint32_t mode = 0; mode < 4; ++mode) {
        stdMsg.qiOk = (mode != 0);
        stdMsg.type = (mode == 1) ? 0x9999u
                      : (mode == 2) ? cTSWinProcOptionsPanelPerformance::kMsgDisplayChangeA
                                    : cTSWinProcOptionsPanelPerformance::kMsgDisplayChangeB;
        auto run = [&](bool isOrig) {
            cc_test::cfx::gLog.clear();
            FakeWinObj win("pw");
            FakeListBoxObj resLB("resLB");
            FakeListBoxObj refLB("refLB");
            FakeScrollbarObj aa("aa");
            void *p = isOrig ? static_cast<void *>(origBuf) : static_cast<void *>(ourBuf);
            auto *obj = static_cast<cTSWinProcOptionsPanelPerformance *>(p);
            obj->mDevice = static_cast<cIGZUnknown *>(w.device.get());
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(win.get());
            obj->mResolutionList = static_cast<cITSWinListBox *>(resLB.get());
            obj->mRefreshRateList = static_cast<cITSWinListBox *>(refLB.get());
            obj->mAAScrollbar = static_cast<cIGZWinScrollbar2 *>(aa.get());
            const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPerfDoMsg, static_cast<cIGZMessageTarget2 *>(reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(origBuf)), stdMsg.get())
                                  : static_cast<cIGZMessageTarget2 *>(ours)->DoMessage(stdMsg.get());
            obj->mPanelWindow = nullptr;
            obj->mResolutionList = nullptr;
            obj->mRefreshRateList = nullptr;
            obj->mAAScrollbar = nullptr;
            return std::make_pair(r, cc_test::cfx::gLog);
        };
        auto [rO, logO] = run(true);
        auto [rU, logU] = run(false);
        CheckEqBool(ctx, "perf.doMsg.ret", rO, rU);
        SameLogs(ctx, "perf.doMsg.log", logO, logU);
    }

    // SetAntialiasingQuality (original assumes settings service exists).
    w.fw.settings = &w.settings;
    {
        cc_test::cfx::gLog.clear();
        CallOrigThis<void>(ctx, kRvaPerfSetAA, origBuf, 3u);
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        ours->SetAntialiasingQuality(3u);
        const auto logU = cc_test::cfx::gLog;
        SameLogs(ctx, "perf.setAA.log", logO, logU);
        CheckEq(ctx, "perf.setAA.val", ReadU32(origBuf, 0xcc), ReadU32(ourBuf, 0xcc));
    }

    OrigDtor(ctx, kRvaPerfDtor, origBuf);
    ours->~cTSWinProcOptionsPanelPerformance();
}

DIFF_TEST(OptionsPanelPerf_Msg5Msg6AndButtons, 0x64d92b)
{
    World w(ctx);
    FakeWinObj panel("panel");
    FakeImageObj imgArr("imgArr"), imgCon("imgCon"), imgSel("imgSel");
    FakeScrollbarObj aa("aa");
    FakeBtnObj applyBtn("applyBtn");
    FakeListBoxObj resLB("resLB"), refLB("refLB");
    gUiImages[cTSWinProcOptionsPanelPerformance::kImageScrollbarArrows] = &imgArr.fake;
    gUiImages[cTSWinProcOptionsPanelPerformance::kImageScrollbarContainer] = &imgCon.fake;
    gUiImages[cTSWinProcOptionsPanelPerformance::kImageSelection] = &imgSel.fake;
    panel.ifaces[{cTSWinProcOptionsPanelPerformance::kCtrlAAScrollbar, cIGZWinScrollbar2::kIID}] = &aa.fake;
    panel.ifaces[{cTSWinProcOptionsPanelPerformance::kCtrlApplyButton, cIGZWinBtn::kIID}] = &applyBtn.fake;
    panel.ifaces[{cTSWinProcOptionsPanelPerformance::kCtrlListResolution, cITSWinListBox::kIid}] = &resLB.fake;
    panel.ifaces[{cTSWinProcOptionsPanelPerformance::kCtrlListRefreshRate, cITSWinListBox::kIid}] = &refLB.fake;

    const uint32_t modes[] = {
        cTSWinProcOptionsPanelPerformance::kModeIdA,
        cTSWinProcOptionsPanelPerformance::kModeNeighborhood,
        cTSWinProcOptionsPanelPerformance::kModeIdC,
        cTSWinProcOptionsPanelPerformance::kModeIdD,
        0x9999u,
    };
    WindowMessage msg{};
    for (uint32_t mode : modes) {
        w.gsc.modeId = mode;
        auto run = [&](bool isOrig) {
            resLB.rowHeight = 14;
            refLB.rowHeight = 14;
            resLB.colCount = 0;
            refLB.colCount = 0;
            alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            cc_test::cfx::gLog.clear();
            const bool r5 = isOrig ? CallOrigThis<bool>(ctx, kRvaPerfMsg5, buf, panel.get(), &msg)
                                   : reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->OnGenMessage5(
                                         static_cast<ifaces::cIGZWin *>(panel.get()), &msg);
            const bool r6 = isOrig ? CallOrigThis<bool>(ctx, kRvaPerfMsg6, buf, panel.get(), &msg)
                                   : reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->OnGenMessage6(
                                         static_cast<ifaces::cIGZWin *>(panel.get()), &msg);
            const auto log = cc_test::cfx::gLog;
            const uint32_t c0 = ReadU32(buf, 0x9c), c4 = ReadU32(buf, 0xac), gm = ReadU32(buf, 0xd0);
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->~cTSWinProcOptionsPanelPerformance();
            return std::make_tuple(r5, r6, c0, c4, gm, log);
        };
        auto [r5O, r6O, c0O, c4O, gmO, logO] = run(true);
        auto [r5U, r6U, c0U, c4U, gmU, logU] = run(false);
        CheckEqBool(ctx, "perf.msg5.ret", r5O, r5U);
        CheckEqBool(ctx, "perf.msg6.ret", r6O, r6U);
        CheckEq(ctx, "perf.msg5.c0", c0O, c0U);
        CheckEq(ctx, "perf.msg5.c4", c4O, c4U);
        CheckEq(ctx, "perf.msg5.mode", gmO, gmU);
        SameLogs(ctx, "perf.msg56.log", logO, logU);
    }

    // SelectRadioButton + OnButtonClick.
    FakeBtnObj b1("b1"), b2("b2"), b3("b3");
    panel.ifaces[{0x41, cIGZWinBtn::kIID}] = &b1.fake;
    panel.ifaces[{0x42, cIGZWinBtn::kIID}] = &b2.fake;
    panel.ifaces[{0x43, cIGZWinBtn::kIID}] = &b3.fake;
    for (uint32_t id : {0x41u, 0x42u, 0x99u, cTSWinProcOptionsPanelPerformance::kBtnResetDefaults,
                        cTSWinProcOptionsPanelPerformance::kBtnApplyChanges}) {
        auto run = [&](bool isOrig) {
            resLB.rowHeight = 14;
            refLB.rowHeight = 14;
            resLB.colCount = 0;
            refLB.colCount = 0;
            alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
            WindowMessage m{0, cTSWinProcOptionsPanelPerformance::kCommandButtonClick, id, 0};
            cc_test::cfx::gLog.clear();
            const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPerfClick, buf, panel.get(), &m)
                                  : obj->OnButtonClick(static_cast<ifaces::cIGZWin *>(panel.get()), &m);
            const auto log = cc_test::cfx::gLog;
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else obj->~cTSWinProcOptionsPanelPerformance();
            return std::make_pair(r, log);
        };
        auto [rO, logO] = run(true);
        auto [rU, logU] = run(false);
        CheckEqBool(ctx, "perf.click.ret", rO, rU);
        SameLogs(ctx, "perf.click.log", logO, logU);
    }
}

DIFF_TEST(OptionsPanelPerf_OptionsAndCommands, 0x64d186)
{
    World w(ctx);
    FakeWinObj panel("panel"), dlg("dlg"), mainWin("mainWin");
    mainWin.children[cTSWinProcOptionsPanelPerformance::kRevertDialogId] = &dlg;
    w.winMgr.mainWin = &mainWin;
    FakeBtnObj applyBtn("applyBtn");
    FakeListBoxObj resLB("resLB"), refLB("refLB");
    FakeScrollbarObj aa("aa");
    resLB.rows = {"800x600", "1280x720"};
    refLB.rows = {"60", "75"};

    // ResetDefaults covering all value arms.
    for (uint32_t v = 0; v < 4; ++v) {
        w.cfgMgr.defOpts["OpaqueUI"] = v;
        w.cfgMgr.defOpts["MaterialDetail"] = v;
        w.cfgMgr.defOpts["EffectsQuality"] = v;
        w.cfgMgr.defOpts["LightingQuality"] = v;
        w.cfgMgr.defOpts["ObjectDetail"] = v;
        w.cfgMgr.defOpts["ObjectHiding"] = v;
        w.cfgMgr.defOpts["SnowOnGround"] = v;
        w.cfgMgr.defOpts["Reflection"] = v;
        w.cfgMgr.defOpts["Shadows"] = v;
        w.settings.boolvals["usePixelAspectRatio"] = static_cast<uint8_t>(v);
        auto run = [&](bool isOrig) {
            resLB.rowHeight = 14;
            refLB.rowHeight = 14;
            resLB.colCount = 0;
            refLB.colCount = 0;
            alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
            obj->mAAScrollbar = (v != 3) ? static_cast<cIGZWinScrollbar2 *>(aa.get()) : nullptr;
            cc_test::cfx::gLog.clear();
            if (isOrig) CallOrigThis<void>(ctx, kRvaPerfReset, buf);
            else obj->ResetDefaults();
            const auto log = cc_test::cfx::gLog;
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else obj->~cTSWinProcOptionsPanelPerformance();
            return log;
        };
        SameLogs(ctx, "perf.reset.log", run(true), run(false));
    }

    // ApplyOption covering every single control ID.
    const uint32_t applyIds[] = {
        0x11, 0x12, 0x21, 0x22, 0x41, 0x42, 0x43, 0x51, 0x52, 0x53, 0x61, 0x62,
        0x71, 0x72, 0x81, 0x82, 0x83, 0x91, 0x92, 0x93, 0xa1, 0xa2, 0xc1, 0xc2, 0x999,
    };
    for (uint32_t id : applyIds) {
        auto run = [&](bool isOrig) {
            resLB.rowHeight = 14;
            refLB.rowHeight = 14;
            resLB.colCount = 0;
            refLB.colCount = 0;
            alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            cc_test::cfx::gLog.clear();
            if (isOrig) CallOrigThis<void>(ctx, kRvaPerfApplyOpt, buf, id);
            else reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->ApplyOption(id);
            const auto log = cc_test::cfx::gLog;
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->~cTSWinProcOptionsPanelPerformance();
            return log;
        };
        SameLogs(ctx, "perf.applyOpt.log", run(true), run(false));
    }
    w.globals.cfgMgr = nullptr;
    {
        alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
        new (buf) cTSWinProcOptionsPanelPerformance();
        cc_test::cfx::gLog.clear();
        reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->ApplyOption(0x41);
        CheckEq(ctx, "perf.applyOpt.nullCfg", static_cast<uint32_t>(cc_test::cfx::gLog.size()), 0u);
        reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf)->~cTSWinProcOptionsPanelPerformance();
    }
    w.globals.cfgMgr = &w.cfgMgr;

    // OnCommand covering list selection, button click, revert display, and unknown.
    for (int windowed : {0, 1}) {
        w.device.windowed = (windowed != 0);
        const WindowMessage cmds[] = {
            {0, cTSWinProcOptionsPanelPerformance::kCommandListSelection,
             cTSWinProcOptionsPanelPerformance::kCtrlListResolution, 1},
            {0, cTSWinProcOptionsPanelPerformance::kCommandListSelection,
             cTSWinProcOptionsPanelPerformance::kCtrlListRefreshRate, 1},
            {0, cTSWinProcOptionsPanelPerformance::kCommandListSelection, 0x99, 0},
            {0, cTSWinProcOptionsPanelPerformance::kCommandButtonClick, 0x99, 0},
            {0, cTSWinProcOptionsPanelPerformance::kCommandRevertDisplay, 0, 0},
            {0, 0xdeadbeefu, 0, 0},
        };
        for (const auto &cmd : cmds) {
            auto run = [&](bool isOrig) {
                alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
                if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
                else new (buf) cTSWinProcOptionsPanelPerformance();
                auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
                obj->mDevice = static_cast<cIGZUnknown *>(w.device.get());
                obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
                obj->mResolutionList = static_cast<cITSWinListBox *>(resLB.get());
                obj->mRefreshRateList = static_cast<cITSWinListBox *>(refLB.get());
                obj->mApplyButton = static_cast<cIGZWinBtn *>(applyBtn.get());
                w.device.devEnum.modes = {{1280, 720, 0, 60, 0}, {1280, 720, 0, 75, 0}};
                WindowMessage m = cmd;
                cc_test::cfx::gLog.clear();
                const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPerfOnCmd, buf, panel.get(), &m)
                                      : obj->OnCommand(static_cast<ifaces::cIGZWin *>(panel.get()), &m);
                const auto log = cc_test::cfx::gLog;
                const uint32_t mw = obj->mCurrentMode.mWidth, mh = obj->mCurrentMode.mHeight;
                const uint32_t mr = obj->mCurrentMode.mRefreshRate, rf = obj->mRevertFlag;
                if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
                else obj->~cTSWinProcOptionsPanelPerformance();
                return std::make_tuple(r, mw, mh, mr, rf, log);
            };
            auto [rO, mwO, mhO, mrO, rfO, logO] = run(true);
            auto [rU, mwU, mhU, mrU, rfU, logU] = run(false);
            CheckEqBool(ctx, "perf.onCmd.ret", rO, rU);
            CheckEq(ctx, "perf.onCmd.w", mwO, mwU);
            CheckEq(ctx, "perf.onCmd.h", mhO, mhU);
            CheckEq(ctx, "perf.onCmd.hz", mrO, mrU);
            CheckEq(ctx, "perf.onCmd.rev", rfO, rfU);
            SameLogs(ctx, "perf.onCmd.log", logO, logU);
        }
    }
}

DIFF_TEST(OptionsPanelPerf_ListsAndUpdate, 0x64c29c)
{
    World w(ctx);
    FakeWinObj panel("panel");
    FakeImageObj imgArr("imgArr"), imgCon("imgCon"), imgSel("imgSel");
    imgSel.height = 20;
    FakeListBoxObj resLB("resLB"), refLB("refLB");
    FakeScrollbarObj aa("aa");
    FakeBtnObj applyBtn("applyBtn");
    panel.ifaces[{cTSWinProcOptionsPanelPerformance::kCtrlListResolution, cITSWinListBox::kIid}] = &resLB.fake;
    panel.ifaces[{cTSWinProcOptionsPanelPerformance::kCtrlListRefreshRate, cITSWinListBox::kIid}] = &refLB.fake;
    w.resMgr.strings[0x0f].FromChar("Default");

    // SetupListBox + SetupResolutionList + SetupRefreshRateList.
    for (uint32_t fontId : {0u, 0x1234u}) {
        for (int colCount : {0, 2}) {
            resLB.colCount = static_cast<uint32_t>(colCount);
            refLB.colCount = static_cast<uint32_t>(colCount);
            resLB.rowHeight = 10;
            refLB.rowHeight = 30;
            auto run = [&](bool isOrig) {
                resLB.colCount = static_cast<uint32_t>(colCount);
                refLB.colCount = static_cast<uint32_t>(colCount);
                resLB.rowHeight = 10;
                refLB.rowHeight = 30;
                alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
                if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
                else new (buf) cTSWinProcOptionsPanelPerformance();
                auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
                obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
                obj->mScrollbarArrows = static_cast<cIGZLegacyImage *>(imgArr.get());
                obj->mScrollbarContainer = static_cast<cIGZLegacyImage *>(imgCon.get());
                obj->mSelectionImage = static_cast<cIGZLegacyImage *>(imgSel.get());
                void *outPtr = nullptr;
                cc_test::cfx::gLog.clear();
                const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPerfSetupLB, buf, 0x35u, fontId, 4,
                                                                     cITSWinListBox::kIid, &outPtr)
                                      : obj->SetupListBox(0x35u, fontId, 4, cITSWinListBox::kIid, &outPtr);
                if (outPtr) static_cast<cIGZUnknown *>(outPtr)->Release();
                if (isOrig) {
                    CallOrigThis<void>(ctx, kRvaPerfSetupRes, buf);
                    CallOrigThis<void>(ctx, kRvaPerfSetupRef, buf);
                } else {
                    obj->SetupResolutionList();
                    obj->SetupRefreshRateList();
                }
                const auto log = cc_test::cfx::gLog;
                if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
                else obj->~cTSWinProcOptionsPanelPerformance();
                return std::make_pair(r, log);
            };
            auto [rO, logO] = run(true);
            auto [rU, logU] = run(false);
            CheckEqBool(ctx, "perf.setupLB.ret", rO, rU);
            SameLogs(ctx, "perf.setupLB.log", logO, logU);
        }
    }

    // InitAntialiasingSlider.
    for (uint32_t maxAA : {0u, 2u}) {
        for (uint32_t curAA : {0u, 5u}) {
            w.device.devEnum.maxAA = maxAA;
            auto run = [&](bool isOrig) {
                w.settings.u32vals["antialiasingQuality"] = curAA;
                alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
                if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
                else new (buf) cTSWinProcOptionsPanelPerformance();
                auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
                obj->mDevice = static_cast<cIGZUnknown *>(w.device.get());
                obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
                obj->mAAScrollbar = static_cast<cIGZWinScrollbar2 *>(aa.get());
                cc_test::cfx::gLog.clear();
                if (isOrig) CallOrigThis<void>(ctx, kRvaPerfInitAA, buf);
                else obj->InitAntialiasingSlider();
                const auto log = cc_test::cfx::gLog;
                const uint32_t cached = obj->mAAQuality;
                if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
                else obj->~cTSWinProcOptionsPanelPerformance();
                return std::make_pair(cached, log);
            };
            auto [cO, logO] = run(true);
            auto [cU, logU] = run(false);
            CheckEq(ctx, "perf.initAA.cached", cO, cU);
            SameLogs(ctx, "perf.initAA.log", logO, logU);
        }
    }

    // PopulateResolutions + PopulateRefreshRates (normal, duplicate, empty fallback, rate 0, rate 75, windowed/fullscreen).
    const std::vector<cTSWinProcOptionsPanelPerformance::DisplayMode> modeSets[] = {
        {{800, 600, 0, 0, 0}, {800, 600, 0, 60, 0}, {800, 600, 0, 60, 0}, {1024, 768, 0, 75, 0}},
        {{1024, 768, 0, 0, 0}},
        {{1024, 768, 0, 75, 0}},
    };
    for (int setIdx = 0; setIdx < 3; ++setIdx) {
        w.device.devEnum.modes = modeSets[setIdx];
        for (bool windowed : {true, false}) {
            w.device.windowed = windowed;
            for (uint32_t mask : {0xffffffffu, 0u}) {
                for (int selInit : {0, -1}) {
                    auto run = [&](bool isOrig) {
                        gSupportedModeMask = mask;
                        gSupportedCallIdx = 0;
                        resLB.selectedRow = selInit;
                        refLB.selectedRow = selInit;
                        alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
                        if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
                        else new (buf) cTSWinProcOptionsPanelPerformance();
                        auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
                        obj->mDevice = static_cast<cIGZUnknown *>(w.device.get());
                        obj->mResolutionList = static_cast<cITSWinListBox *>(resLB.get());
                        obj->mRefreshRateList = static_cast<cITSWinListBox *>(refLB.get());
                        obj->mApplyButton = static_cast<cIGZWinBtn *>(applyBtn.get());
                        obj->mCurrentMode = {800, 600, 0, 60, 0};
                        cc_test::cfx::gLog.clear();
                        if (isOrig) CallOrigThis<void>(ctx, kRvaPerfPopRes, buf, true);
                        else obj->PopulateResolutions(true);
                        const auto log = cc_test::cfx::gLog;
                        const uint32_t mw = obj->mCurrentMode.mWidth, mh = obj->mCurrentMode.mHeight;
                        const uint32_t mr = obj->mCurrentMode.mRefreshRate;
                        if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
                        else obj->~cTSWinProcOptionsPanelPerformance();
                        return std::make_tuple(mw, mh, mr, log);
                    };
                    auto [mwO, mhO, mrO, logO] = run(true);
                    auto [mwU, mhU, mrU, logU] = run(false);
                    CheckEq(ctx, "perf.popRes.w", mwO, mwU);
                    CheckEq(ctx, "perf.popRes.h", mhO, mhU);
                    CheckEq(ctx, "perf.popRes.hz", mrO, mrU);
                    SameLogs(ctx, "perf.popRes.log", logO, logU);
                }
            }
        }
    }
    w.device.windowed = true;

    // Update (+8 slot 3): new device vs cached device, option values, Ceiling 0/1/2, PAR 0/1, captionless 0/1.
    FakeWinObj objDetMed("objDetMed"), objDetHigh("objDetHigh");
    FakeWinObj objHideOff("objHideOff"), objHideOn("objHideOn");
    FakeWinObj snowOff("snowOff"), snowOn("snowOn"), snowGrp("snowGrp");
    panel.children[cTSWinProcOptionsPanelPerformance::kBtnObjectDetailMed] = &objDetMed;
    panel.children[cTSWinProcOptionsPanelPerformance::kBtnObjectDetailHigh] = &objDetHigh;
    panel.children[cTSWinProcOptionsPanelPerformance::kBtnObjectHidingOff] = &objHideOff;
    panel.children[cTSWinProcOptionsPanelPerformance::kBtnObjectHidingOn] = &objHideOn;
    panel.children[cTSWinProcOptionsPanelPerformance::kBtnSnowOff] = &snowOff;
    panel.children[cTSWinProcOptionsPanelPerformance::kBtnSnowOn] = &snowOn;
    panel.children[cTSWinProcOptionsPanelPerformance::kCtrlSnowGroup] = &snowGrp;
    w.device.devEnum.modes = {{1024, 768, 0, 60, 0}};
    w.settings.modeStr.FromChar("1024x768x32x60");
    w.settings.hasModeStr = true;
    for (int cap : {0, 1}) {
        w.canvas.captionless = (cap != 0);
        w.cfgMgr.opts["OpaqueUI"] = cap;
        w.cfgMgr.opts["ObjectDetail"] = cap ? 3 : 2;
        w.cfgMgr.opts["ObjectHiding"] = cap;
        w.cfgMgr.opts["SnowOnGround"] = cap;
        w.cfgMgr.opts["EffectsQuality"] = cap ? 3 : 1;
        w.cfgMgr.opts["LightingQuality"] = cap ? 2 : 1;
        w.cfgMgr.opts["Shadows"] = cap ? 3 : 2;
        w.cfgMgr.opts["MaterialDetail"] = cap ? 2 : 3;
        w.cfgMgr.opts["Reflection"] = cap;
        w.cfgMgr.opts["Ceiling"] = cap;
        w.settings.boolvals["usePixelAspectRatio"] = static_cast<uint8_t>(cap);
        w.settings.u32vals["antialiasingQuality"] = static_cast<uint32_t>(cap + 1);
        w.toolbar.panelMode = cap;
        w.cells.Set(kCellOptionMask, cap ? 0x1000u : 0x80u);
        auto run = [&](bool isOrig) {
            objDetMed.flags = objDetHigh.flags = 0;
            objHideOff.flags = objHideOn.flags = 0;
            snowOff.flags = snowOn.flags = 0;
            snowGrp.flags = 2;
            gSupportedModeMask = 0xffffffffu;
            gSupportedCallIdx = 0;
            alignas(8) uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            auto *obj = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
            obj->mResolutionList = static_cast<cITSWinListBox *>(resLB.get());
            obj->mRefreshRateList = static_cast<cITSWinListBox *>(refLB.get());
            obj->mAAScrollbar = static_cast<cIGZWinScrollbar2 *>(aa.get());
            obj->mApplyButton = static_cast<cIGZWinBtn *>(applyBtn.get());
            cc_test::cfx::gLog.clear();
            if (isOrig) {
                CallOrigThis<void>(ctx, kRvaPerfUpdate, static_cast<cITSWinProcOptionsSubPanel *>(obj));
                CallOrigThis<void>(ctx, kRvaPerfUpdate, static_cast<cITSWinProcOptionsSubPanel *>(obj));
            } else {
                static_cast<cITSWinProcOptionsSubPanel *>(obj)->Update();
                static_cast<cITSWinProcOptionsSubPanel *>(obj)->Update();
            }
            const auto log = cc_test::cfx::gLog;
            const uint32_t savedW = obj->mSavedMode.mWidth;
            const uint32_t savedAA = obj->mAAQuality;
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else obj->~cTSWinProcOptionsPanelPerformance();
            return std::make_tuple(savedW, savedAA, log);
        };
        auto [wO, aaO, logO] = run(true);
        auto [wU, aaU, logU] = run(false);
        CheckEq(ctx, "perf.update.savedW", wO, wU);
        CheckEq(ctx, "perf.update.aa", aaO, aaU);
        SameLogs(ctx, "perf.update.log", logO, logU);
    }
}

DIFF_TEST(OptionsPanel_Lifetime4Way, 0x64735b)
{
    World w(ctx);
    Fake fSub{"sub"}, f0{"w0"}, f1{"w1"}, f2{"w2"}, f4{"w4"}, f5{"w5"}, fBase1{"b1"}, fBase2{"b2"};
    Fake *allFakes[] = {&fSub, &f0, &f1, &f2, &f4, &f5, &fBase1, &fBase2};
    for (Fake *f : allFakes) AddRefHandlers(*f);

    auto populate = [&](void *obj) {
        auto *p = static_cast<cTSWinProcOptionsPanel *>(obj);
        p->mFirst.mObject = fBase1.get();
        p->mSecond.mObject = fBase2.get();
        p->mActiveSub = static_cast<cITSWinProcOptionsSubPanel *>(fSub.get());
        p->mWinA000 = static_cast<ifaces::cIGZWin *>(f0.get());
        p->mWinA100 = static_cast<ifaces::cIGZWin *>(f1.get());
        p->mWinA200 = static_cast<ifaces::cIGZWin *>(f2.get());
        p->mWinA240 = static_cast<ifaces::cIGZWin *>(f4.get());
        p->mWinA250 = static_cast<ifaces::cIGZWin *>(f5.get());
    };

    const std::vector<std::string> expectedReleases = {
        "w5.Release", "w4.Release", "w2.Release", "w1.Release", "w0.Release", "sub.Release", "b2.Release", "b1.Release",
    };

    for (int ci = 0; ci < 2; ++ci) {
        for (int di = 0; di < 2; ++di) {
            uint8_t buf[cTSWinProcOptionsPanel::kSize];
            std::memset(buf, 0xa5, sizeof buf);
            cc_test::cfx::gLog.clear();
            std::vector<std::string> log;
            {
                difftest::AllocationCounter ac;
                if (ci == 0) OrigCtor(ctx, kRvaPanelCtor, buf);
                else new (buf) cTSWinProcOptionsPanel();
                auto *p = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
                CheckEq(ctx, "panel.msgIds.size", static_cast<uint32_t>(p->mMessageIds.size()), 4u);
                populate(buf);
                cc_test::cfx::gLog.clear();
                if (di == 0) OrigDtor(ctx, kRvaPanelDtor, buf);
                else p->~cTSWinProcOptionsPanel();
                CheckEq(ctx, "panel.4way.blocks", static_cast<uint32_t>(ac.Blocks()), 0u);
            }
            log = cc_test::cfx::gLog;
            SameLogs(ctx, "panel.4way.dtor", expectedReleases, log);
        }
    }

    for (uint32_t flags : {0u, 1u}) {
        for (int ci = 0; ci < 2; ++ci) {
            for (int di = 0; di < 2; ++di) {
                cc_test::cfx::gLog.clear();
                std::vector<std::string> log;
                void *mem = nullptr;
                void *ret = nullptr;
                bool wasFreed = false;
                {
                    difftest::AllocationCounter ac;
                    mem = ::operator new(cTSWinProcOptionsPanel::kSize);
                    std::memset(mem, 0x5a, cTSWinProcOptionsPanel::kSize);
                    if (ci == 0) OrigCtor(ctx, kRvaPanelCtor, mem);
                    else new (mem) cTSWinProcOptionsPanel();
                    populate(mem);

                    {
                        difftest::NotCounted nc;
                        cc_test::cfx::gLog.clear();
                    }
                    difftest::FreeRecorder fr;
                    ret = (di == 0)
                              ? OrigDelDtor(ctx, kRvaPanelDelDtor, mem, flags)
                              : cTSWinProcOptionsPanelAdapters::DeletingDestructor(
                                    static_cast<cTSWinProcOptionsPanel *>(mem), nullptr, flags);
                    wasFreed = fr.Freed(mem);
                    if (flags == 0 && !wasFreed) {
                        ::operator delete(mem);
                    }
                    CheckEq(ctx, "panel.delDtor.blocks", static_cast<uint32_t>(ac.Blocks()), 0u);
                }
                log = cc_test::cfx::gLog;
                CheckEq(ctx, "panel.delDtor.ret", U(ret), U(mem));
                SameLogs(ctx, "panel.delDtor.log", expectedReleases, log);
                if (flags == 0) {
                    CheckEqBool(ctx, "panel.delDtor.notFreed", wasFreed, false);
                } else {
                    CheckEqBool(ctx, "panel.delDtor.freed", wasFreed, true);
                }
            }
        }
    }

    // Create() factory check.
    auto *origFace = CallOrigCdecl<cITSWinProcOptionsPanel *>(ctx, kRvaPanelCreate);
    auto *ourFace = cTSWinProcOptionsPanel::Create();
    CheckEqBool(ctx, "panel.create.orig", origFace != nullptr, true);
    CheckEqBool(ctx, "panel.create.ours", ourFace != nullptr, true);
    OrigDelDtor(ctx, kRvaPanelDelDtor, reinterpret_cast<uint8_t *>(origFace) - 0x14, 1);
    cTSWinProcOptionsPanelAdapters::DeletingDestructor(static_cast<cTSWinProcOptionsPanel *>(ourFace), nullptr, 1);
}

DIFF_TEST(OptionsPanel_QIAndSimpleSlots, 0x648764)
{
    World w(ctx);
    uint8_t origBuf[cTSWinProcOptionsPanel::kSize]{};
    uint8_t ourBuf[cTSWinProcOptionsPanel::kSize]{};
    OrigCtor(ctx, kRvaPanelCtor, origBuf);
    auto *ours = new (ourBuf) cTSWinProcOptionsPanel();

    // QI across all IIDs.
    const uint32_t iids[] = {0u, 1u, cITSWinProcOptionsPanel::kIID, cITSWinProcUCPSubPanel::kIID,
                             kIidMsgTarget2, 0xbad00001u};
    for (uint32_t iid : iids) {
        void *oOut = nullptr, *uOut = nullptr;
        const bool okO = CallOrigThis<bool>(ctx, kRvaPanelQI, origBuf, iid, &oOut);
        const bool okU = ours->QueryInterface(iid, &uOut);
        CheckEqBool(ctx, "panel.qi.ok", okO, okU);
        CheckEqBool(ctx, "panel.qi.null", oOut == nullptr, uOut == nullptr);
        if (okO && okU) CheckEq(ctx, "panel.qi.off", U(oOut) - U(origBuf), U(uOut) - U(ourBuf));
    }
    CheckEqBool(ctx, "panel.qi.nullPpv",
                CallOrigThis<bool>(ctx, kRvaPanelQI, origBuf, cITSWinProcOptionsPanel::kIID, nullptr),
                ours->QueryInterface(cITSWinProcOptionsPanel::kIID, nullptr));

    // PostSaveCompleteMessage.
    for (uint8_t completed : {uint8_t(0), uint8_t(1)}) {
        cc_test::cfx::gLog.clear();
        CallOrigCdecl<void>(ctx, kRvaPanelPostSave, static_cast<uint32_t>(completed));
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        cTSWinProcOptionsPanel::PostSaveCompleteMessage(completed);
        SameLogs(ctx, "panel.postSave.log", logO, cc_test::cfx::gLog);
    }

    // Folded OnCommand (0x5d6cc9) vs C++ override.
    for (uint32_t param1 : {cTSWinProcOptionsPanel::kCommandButtonClick, 0x1111u}) {
        WindowMessage m{0, param1, cTSWinProcOptionsPanel::kBtnExitGame, 0};
        cc_test::cfx::gLog.clear();
        const bool rO = CallOrigThis<bool>(ctx, kRvaFoldedOnCmd, origBuf, nullptr, &m);
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        const bool rU = ours->OnCommand(nullptr, &m);
        CheckEqBool(ctx, "panel.onCmd.ret", rO, rU);
        SameLogs(ctx, "panel.onCmd.log", logO, cc_test::cfx::gLog);
    }

    // UnidentifiedPanel11 & 12 (all 7 tab ids + unknown).
    const uint32_t tabCmds[] = {
        cTSWinProcOptionsPanel::kTabCmd0, cTSWinProcOptionsPanel::kTabCmd1, cTSWinProcOptionsPanel::kTabCmd2,
        cTSWinProcOptionsPanel::kTabCmd3, cTSWinProcOptionsPanel::kTabCmd5, cTSWinProcOptionsPanel::kTabCmd6,
        cTSWinProcOptionsPanel::kTabCmd7, 0x55555555u,
    };
    for (uint32_t cmd : tabCmds) {
        const bool rO = CallOrigThis<bool>(ctx, kRvaPanelVf8_11, static_cast<cITSWinProcUCPSubPanel *>(reinterpret_cast<cTSWinProcOptionsPanel *>(origBuf)), cmd);
        const bool rU = static_cast<cITSWinProcUCPSubPanel *>(ours)->UnidentifiedPanel11(cmd) != 0u;
        CheckEqBool(ctx, "panel.vf11.ret", rO, rU);

        cc_test::cfx::gLog.clear();
        CallOrigThis<void>(ctx, kRvaPanelVf8_12, static_cast<cITSWinProcUCPSubPanel *>(reinterpret_cast<cTSWinProcOptionsPanel *>(origBuf)), cmd);
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        static_cast<cITSWinProcUCPSubPanel *>(ours)->UnidentifiedPanel12(cmd);
        SameLogs(ctx, "panel.vf12.log", logO, cc_test::cfx::gLog);
    }

    // SetShown + UnidentifiedPanel4.
    Fake subPanel("subPanel");
    AddRefHandlers(subPanel);
    subPanel.On(4, 1, [](void *, const uint32_t *a) {
        LogNC("subPanel.SetShown(" + N(a[0] & 0xffu) + ")");
        return 0u;
    });
    FakeWinObj panelWin("panelWin"), btnA230("btnA230"), btnSave("btnSave"), btnQuit("btnQuit");
    panelWin.children[cTSWinProcOptionsPanel::kBtnActionA230] = &btnA230;
    panelWin.children[cTSWinProcOptionsPanel::kBtnSave] = &btnSave;
    panelWin.children[cTSWinProcOptionsPanel::kBtnQuitToNeighborhood] = &btnQuit;
    for (int shown : {0, 1}) {
        auto run = [&](bool isOrig) {
            void *p = isOrig ? static_cast<void *>(origBuf) : static_cast<void *>(ourBuf);
            auto *obj = static_cast<cTSWinProcOptionsPanel *>(p);
            obj->mSecond.mObject = panelWin.get();
            obj->mActiveSub = static_cast<cITSWinProcOptionsSubPanel *>(subPanel.get());
            obj->mActiveTab = 3;
            w.gsc.slot25 = (shown != 0);
            cc_test::cfx::gLog.clear();
            if (isOrig) {
                CallOrigThis<void>(ctx, kRvaPanelSetShown, static_cast<cITSWinProcUCPSubPanel *>(reinterpret_cast<cTSWinProcOptionsPanel *>(origBuf)), static_cast<uint32_t>(shown));
                CallOrigThis<void>(ctx, kRvaPanelVf8_4, static_cast<cITSWinProcUCPSubPanel *>(reinterpret_cast<cTSWinProcOptionsPanel *>(origBuf)));
            } else {
                static_cast<cITSWinProcUCPSubPanel *>(obj)->SetShown(shown != 0);
                static_cast<cITSWinProcUCPSubPanel *>(obj)->UnidentifiedPanel4();
            }
            obj->mSecond.mObject = nullptr;
            obj->mActiveSub = nullptr;
            return cc_test::cfx::gLog;
        };
        SameLogs(ctx, "panel.setShownAndVf4.log", run(true), run(false));
    }

    OrigDtor(ctx, kRvaPanelDtor, origBuf);
    ours->~cTSWinProcOptionsPanel();
}

DIFF_TEST(OptionsPanel_Msg5Msg6DoMsgAndButtons, 0x64986b)
{
    World w(ctx);
    FakeWinObj panelWin("panelWin"), w0("w0"), w1("w1"), w2("w2"), w4("w4"), w5("w5");
    FakeWinObj btnA230("btnA230"), btnA211("btnA211"), btnA210("btnA210"), btnA241("btnA241");
    FakeWinObj btnA220("btnA220"), btnA247("btnA247");
    FakeBtnObj btnA242("btnA242");
    FakeLotInfo lotInfo;
    FakeProgressDlg progressDlg;
    Fake svcB("svcB"), svcQB("svcQB");
    AddRefHandlers(svcB);
    AddRefHandlers(svcQB);

    panelWin.ifaces[{cTSWinProcOptionsPanel::kChildA000, cTSWinProcOptionsPanel::kIidGZWin}] = &w0.fake;
    panelWin.ifaces[{cTSWinProcOptionsPanel::kChildA100, cTSWinProcOptionsPanel::kIidGZWin}] = &w1.fake;
    panelWin.ifaces[{cTSWinProcOptionsPanel::kChildA200, cTSWinProcOptionsPanel::kIidGZWin}] = &w2.fake;
    panelWin.ifaces[{cTSWinProcOptionsPanel::kChildA240, cTSWinProcOptionsPanel::kIidGZWin}] = &w4.fake;
    panelWin.ifaces[{cTSWinProcOptionsPanel::kChildA250, cTSWinProcOptionsPanel::kIidGZWin}] = &w5.fake;
    panelWin.ifaces[{cTSWinProcOptionsPanel::kBtnTab2, cIGZWinBtn::kIID}] = &btnA242.fake;
    panelWin.children[cTSWinProcOptionsPanel::kBtnActionA230] = &btnA230;
    panelWin.children[cTSWinProcOptionsPanel::kBtnSaveAndQuit] = &btnA211;
    panelWin.children[cTSWinProcOptionsPanel::kBtnSave] = &btnA210;
    panelWin.children[cTSWinProcOptionsPanel::kBtnTab1] = &btnA241;
    panelWin.children[cTSWinProcOptionsPanel::kBtnQuitToNeighborhood] = &btnA220;
    panelWin.children[cTSWinProcOptionsPanel::kBtnTab7] = &btnA247;
    w.dialogMgr.progressDlg = &progressDlg;

    // OnGenMessage5 + OnGenMessage6.
    for (int cfg = 0; cfg < 4; ++cfg) {
        w.gsc.lotInfo = (cfg & 1) ? &lotInfo : nullptr;
        lotInfo.isTutorial = (cfg == 3);
        gSvcBReturn = (cfg & 1) ? &svcB : nullptr;
        gSvcQueryBReturn = (cfg & 2) ? &svcQB : nullptr;
        w.cells.Set(kCellOptionMask, (cfg == 0) ? 0x1000u : (cfg == 1) ? 0x10000u : 0x02u);
        WindowMessage msg{};
        auto run = [&](bool isOrig) {
            w.ucpState.storedTab = 2;
            uint8_t buf[cTSWinProcOptionsPanel::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPanelCtor, buf);
            else new (buf) cTSWinProcOptionsPanel();
            auto *obj = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
            cc_test::cfx::gLog.clear();
            const bool r5 = isOrig ? CallOrigThis<bool>(ctx, kRvaPanelMsg5, buf, panelWin.get(), &msg)
                                   : obj->OnGenMessage5(static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg);
            const uint32_t tab = obj->mActiveTab, defW = obj->mDefaultWidth;
            const bool r6 = isOrig ? CallOrigThis<bool>(ctx, kRvaPanelMsg6, buf, panelWin.get(), &msg)
                                   : obj->OnGenMessage6(static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg);
            const auto log = cc_test::cfx::gLog;
            if (isOrig) OrigDtor(ctx, kRvaPanelDtor, buf);
            else obj->~cTSWinProcOptionsPanel();
            return std::make_tuple(r5, r6, tab, defW, log);
        };
        auto [r5O, r6O, tO, dwO, logO] = run(true);
        auto [r5U, r6U, tU, dwU, logU] = run(false);
        CheckEqBool(ctx, "panel.msg5.ret", r5O, r5U);
        CheckEqBool(ctx, "panel.msg6.ret", r6O, r6U);
        CheckEq(ctx, "panel.msg5.tab", tO, tU);
        CheckEq(ctx, "panel.msg5.defW", dwO, dwU);
        SameLogs(ctx, "panel.msg56.log", logO, logU);
    }

    // DoMessage (+24 face).
    FakeMsgStd stdMsg;
    const uint32_t msgIds[] = {
        cTSWinProcOptionsPanel::kMsgTabRequest, cTSWinProcOptionsPanel::kMsgSaveComplete,
        cTSWinProcOptionsPanel::kMsgModeReset, cTSWinProcOptionsPanel::kMsgRefreshButtons, 0x9999u,
    };
    for (uint32_t msgId : msgIds) {
        stdMsg.type = msgId;
        stdMsg.qiOk = true;
        for (uint32_t activeTab : {0u, 2u}) {
            auto run = [&](bool isOrig) {
                uint8_t buf[cTSWinProcOptionsPanel::kSize]{};
                if (isOrig) OrigCtor(ctx, kRvaPanelCtor, buf);
                else new (buf) cTSWinProcOptionsPanel();
                auto *obj = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
                obj->mSecond.mObject = panelWin.get();
                obj->mActiveTab = activeTab;
                cc_test::cfx::gLog.clear();
                const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPanelDoMsg, static_cast<cIGZMessageTarget2 *>(obj), stdMsg.get())
                                      : static_cast<cIGZMessageTarget2 *>(obj)->DoMessage(stdMsg.get());
                const auto log = cc_test::cfx::gLog;
                obj->mSecond.mObject = nullptr;
                if (isOrig) OrigDtor(ctx, kRvaPanelDtor, buf);
                else obj->~cTSWinProcOptionsPanel();
                return std::make_pair(r, log);
            };
            auto [rO, logO] = run(true);
            auto [rU, logU] = run(false);
            CheckEqBool(ctx, "panel.doMsg.ret", rO, rU);
            SameLogs(ctx, "panel.doMsg.log", logO, logU);
        }
    }
    {
        uint8_t origBuf[cTSWinProcOptionsPanel::kSize]{}, ourBuf[cTSWinProcOptionsPanel::kSize]{};
        OrigCtor(ctx, kRvaPanelCtor, origBuf);
        auto *ours = new (ourBuf) cTSWinProcOptionsPanel();
        CheckEqBool(ctx, "panel.doMsg.null",
                    CallOrigThis<bool>(ctx, kRvaPanelDoMsg, static_cast<cIGZMessageTarget2 *>(reinterpret_cast<cTSWinProcOptionsPanel *>(origBuf)), nullptr),
                    static_cast<cIGZMessageTarget2 *>(ours)->DoMessage(nullptr));
        stdMsg.qiOk = false;
        CheckEqBool(ctx, "panel.doMsg.qiFail",
                    CallOrigThis<bool>(ctx, kRvaPanelDoMsg, static_cast<cIGZMessageTarget2 *>(reinterpret_cast<cTSWinProcOptionsPanel *>(origBuf)), stdMsg.get()),
                    static_cast<cIGZMessageTarget2 *>(ours)->DoMessage(stdMsg.get()));
        OrigDtor(ctx, kRvaPanelDtor, origBuf);
        ours->~cTSWinProcOptionsPanel();
    }

    // OnButtonClick covering all tabs, Save, SaveAndQuit, QuitToNeighborhood, ExitGame, ActionA230, unknown.
    const uint32_t btnIds[] = {
        cTSWinProcOptionsPanel::kBtnTab1, cTSWinProcOptionsPanel::kBtnTab2, cTSWinProcOptionsPanel::kBtnTab3,
        cTSWinProcOptionsPanel::kBtnTab5, cTSWinProcOptionsPanel::kBtnTab6, cTSWinProcOptionsPanel::kBtnTab7,
        cTSWinProcOptionsPanel::kBtnTabClose, cTSWinProcOptionsPanel::kBtnSave,
        cTSWinProcOptionsPanel::kBtnSaveAndQuit, cTSWinProcOptionsPanel::kBtnQuitToNeighborhood,
        cTSWinProcOptionsPanel::kBtnExitGame, cTSWinProcOptionsPanel::kBtnActionA230, 0xdeadbeefu,
    };
    for (uint32_t id : btnIds) {
        for (uint32_t activeTab : {0u, 1u, 2u, 3u, 5u, 6u, 7u}) {
            if (id != cTSWinProcOptionsPanel::kBtnTab1 && id != cTSWinProcOptionsPanel::kBtnTab2 &&
                id != cTSWinProcOptionsPanel::kBtnTab3 && id != cTSWinProcOptionsPanel::kBtnTab5 &&
                id != cTSWinProcOptionsPanel::kBtnTab6 && id != cTSWinProcOptionsPanel::kBtnTab7 && activeTab > 0) {
                continue;
            }
            WindowMessage m{0, cTSWinProcOptionsPanel::kCommandButtonClick, id, 0};
            auto run = [&](bool isOrig) {
                uint8_t buf[cTSWinProcOptionsPanel::kSize]{};
                if (isOrig) OrigCtor(ctx, kRvaPanelCtor, buf);
                else new (buf) cTSWinProcOptionsPanel();
                auto *obj = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
                obj->mActiveTab = activeTab;
                cc_test::cfx::gLog.clear();
                const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPanelClick, buf, panelWin.get(), &m)
                                      : obj->OnButtonClick(static_cast<ifaces::cIGZWin *>(panelWin.get()), &m);
                const auto log = cc_test::cfx::gLog;
                if (isOrig) OrigDtor(ctx, kRvaPanelDtor, buf);
                else obj->~cTSWinProcOptionsPanel();
                return std::make_pair(r, log);
            };
            auto [rO, logO] = run(true);
            auto [rU, logU] = run(false);
            CheckEqBool(ctx, "panel.click.ret", rO, rU);
            SameLogs(ctx, "panel.click.log", logO, logU);
        }
    }

    // Extra Save / SaveAndQuit / XBreak / Modal branch sweep.
    Fake svc10Unk("svc10Unk");
    AddRefHandlers(svc10Unk);
    w.cmdLine.present = true;
    w.cmdLine.val = "1,2,3";
    w.svc10.value = U(svc10Unk.get());
    w.gsc.slot24 = false;
    w.gsc.slot25 = false;
    w.gsc.slot26 = true;
    w.familyMgr.aptFamily = 999;
    w.toolbar.dialogResult = cTSWinProcOptionsPanel::kSaveDialogConfirmed;
    for (uint32_t id : {cTSWinProcOptionsPanel::kBtnSave, cTSWinProcOptionsPanel::kBtnSaveAndQuit,
                        cTSWinProcOptionsPanel::kBtnQuitToNeighborhood, cTSWinProcOptionsPanel::kBtnActionA230}) {
        for (int alt : {0, 1}) {
            w.cmdLine.present = (alt != 0);
            w.gsc.slot24 = (alt != 0);
            w.toolbar.dialogResult = alt ? cTSWinProcOptionsPanel::kSaveDialogConfirmed : 0u;
            w.winMgr.modal = (alt != 0);
            WindowMessage m{0, cTSWinProcOptionsPanel::kCommandButtonClick, id, 0};
            auto run = [&](bool isOrig) {
                uint8_t buf[cTSWinProcOptionsPanel::kSize]{};
                if (isOrig) OrigCtor(ctx, kRvaPanelCtor, buf);
                else new (buf) cTSWinProcOptionsPanel();
                auto *obj = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
                cc_test::cfx::gLog.clear();
                const bool r = isOrig ? CallOrigThis<bool>(ctx, kRvaPanelClick, buf, panelWin.get(), &m)
                                      : obj->OnButtonClick(static_cast<ifaces::cIGZWin *>(panelWin.get()), &m);
                const auto log = cc_test::cfx::gLog;
                if (isOrig) OrigDtor(ctx, kRvaPanelDtor, buf);
                else obj->~cTSWinProcOptionsPanel();
                return std::make_pair(r, log);
            };
            auto [rO, logO] = run(true);
            auto [rU, logU] = run(false);
            CheckEqBool(ctx, "panel.clickExt.ret", rO, rU);
            SameLogs(ctx, "panel.clickExt.log", logO, logU);
        }
    }
    w.gsc.slot24 = false;
    w.gsc.slot26 = false;
    w.toolbar.dialogResult = 0u;
    {
        WindowMessage m{0, cTSWinProcOptionsPanel::kCommandButtonClick, cTSWinProcOptionsPanel::kBtnSave, 0};
        uint8_t origBuf[cTSWinProcOptionsPanel::kSize]{}, ourBuf[cTSWinProcOptionsPanel::kSize]{};
        OrigCtor(ctx, kRvaPanelCtor, origBuf);
        auto *ours = new (ourBuf) cTSWinProcOptionsPanel();
        CheckEqBool(ctx, "panel.save.cancel",
                    CallOrigThis<bool>(ctx, kRvaPanelClick, origBuf, panelWin.get(), &m),
                    ours->OnButtonClick(static_cast<ifaces::cIGZWin *>(panelWin.get()), &m));
        w.gsc.slot24 = true;
        cc_test::cfx::gLog.clear();
        const bool rO = CallOrigThis<bool>(ctx, kRvaPanelClick, origBuf, panelWin.get(), &m);
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        const bool rU = ours->OnButtonClick(static_cast<ifaces::cIGZWin *>(panelWin.get()), &m);
        CheckEqBool(ctx, "panel.save.direct.ret", rO, rU);
        SameLogs(ctx, "panel.save.direct.log", logO, cc_test::cfx::gLog);
        w.gsc.slot24 = false;
        OrigDtor(ctx, kRvaPanelDtor, origBuf);
        ours->~cTSWinProcOptionsPanel();
    }
}

namespace {

constexpr uint32_t kRvaLoadSubPanel = 0x64771e;
constexpr uint32_t kRvaIsAAChanged = 0x64c3f4;
constexpr uint32_t kRvaIsModeChanged = 0x64c40d;
constexpr uint32_t kRvaApplyDispMode = 0x64d46f;
constexpr uint32_t kRvaAcquireCanvas = 0x5b7e68;

Fake *gLoadSubComFake = nullptr;
bool gLoadSubComOk = true;
bool gLoadUIScriptOk = true;
Fake *gLoadUIScriptControls = nullptr;
Fake *gLoadSubPanelResult = nullptr;
bool gLoadSubPanelCalled = false;

cIGZCOM *__cdecl StandGZCOMForLoad()
{
    LogNC("GZCOM()");
    return reinterpret_cast<cIGZCOM *>(gLoadSubComFake ? gLoadSubComFake->get() : nullptr);
}

bool __cdecl StandLoadUIScriptForPanel(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *winProc,
                                       cIGZScriptableControlSet **out, bool screenSized)
{
    LogNC("LoadUIScript(" + Hex(instance) + "," + std::string(scriptArg ? "parent" : "null") + "," +
          (winProc ? "proc" : "null") + "," + N(screenSized ? 1u : 0u) + ")");
    if (!gLoadUIScriptOk) {
        *out = nullptr;
        return false;
    }
    *out = reinterpret_cast<cIGZScriptableControlSet *>(gLoadUIScriptControls ? gLoadUIScriptControls->get() : nullptr);
    return true;
}

bool __fastcall StandLoadSubPanel(cTSWinProcOptionsPanel *, void *, ifaces::cIGZWin *parentWin, uint32_t scriptId,
                                    uint32_t clsid, uint32_t iid, void **out)
{
    gLoadSubPanelCalled = true;
    LogNC("helper.LoadSubPanel(" + std::string(parentWin ? "parent" : "null") + "," + Hex(scriptId) + "," +
          Hex(clsid) + "," + Hex(iid) + ")");
    if (gLoadSubPanelResult != nullptr) {
        *out = gLoadSubPanelResult->get();
        LogNC(gLoadSubPanelResult->obj.label + ".AddRef");
        return true;
    }
    *out = nullptr;
    return false;
}

bool __cdecl StandSetDeviceMode(nGZGraphic4::cIDeviceDX *device, const nGZGraphic4::cDisplayMode *mode,
                                nGZGraphic4::cIPixelFormat *fmt, bool fullscreen)
{
    const auto *m = reinterpret_cast<const cTSWinProcOptionsPanelPerformance::DisplayMode *>(mode);
    LogNC("SetDeviceMode(" + std::string(device ? "dev" : "null") + "," + N(m->mWidth) + "x" + N(m->mHeight) + "@" +
          N(m->mRefreshRate) + ",fmt=" + std::string(fmt ? "nonnull" : "null") + ",fs=" + N(fullscreen ? 1u : 0u) +
          ")");
    return true;
}

void __cdecl StandPostWinMsgWords(ifaces::cIGZWin *win, uint32_t msgId, uint32_t p1, uint32_t p2, uint32_t p3)
{
    LogNC("PostWinMsgWords(" + std::string(win ? "win" : "null") + "," + N(msgId) + "," + Hex(p1) + "," + N(p2) +
          "," + N(p3) + ")");
}

void __fastcall StandPerfUpdate(cITSWinProcOptionsSubPanel *)
{
    LogNC("perf.Update()");
}

std::map<FakeWinObj *, FakeWinObj *> gWinParents;

void AddWinLayoutHandlers(FakeWinObj &w)
{
    w.fake.On(11, 0, [&w](void *, const uint32_t *) {
        LogNC(w.fake.obj.label + ".GetParent");
        auto it = gWinParents.find(&w);
        return (it != gWinParents.end() && it->second) ? U(it->second->get()) : 0u;
    });
    w.fake.On(21, 1, [&w](void *, const uint32_t *a) {
        LogNC(w.fake.obj.label + ".DestroyWindow(" + std::string(a[0] ? "nonnull" : "null") + ")");
        return 1u;
    });
    w.fake.On(35, 2, [&w](void *, const uint32_t *a) {
        LogNC(w.fake.obj.label + ".MoveNextTo(" + std::string(a[0] ? "nonnull" : "null") + "," + N(a[1] & 0xffu) +
              ")");
        return 1u;
    });
    w.fake.On(51, 0, [&w](void *, const uint32_t *) {
        LogNC(w.fake.obj.label + ".GetLeft");
        return 17u;
    });
    w.fake.On(53, 0, [&w](void *, const uint32_t *) {
        LogNC(w.fake.obj.label + ".GetRight");
        return 123u;
    });
    w.fake.On(60, 1, [&w](void *, const uint32_t *a) {
        LogNC(w.fake.obj.label + ".SetWidth(" + N(int32_t(a[0])) + ")");
        return 0u;
    });
    w.fake.On(61, 1, [&w](void *, const uint32_t *a) {
        LogNC(w.fake.obj.label + ".SetHeight(" + N(int32_t(a[0])) + ")");
        return 0u;
    });
    w.fake.On(66, 2, [&w](void *, const uint32_t *a) {
        LogNC(w.fake.obj.label + ".MoveTo(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
        return 0u;
    });
    w.fake.On(67, 2, [&w](void *, const uint32_t *a) {
        LogNC(w.fake.obj.label + ".MoveBy(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
        return 0u;
    });
    w.fake.On(78, 0, [&w](void *, const uint32_t *) { return w.flags; }); // reuse flags for custom ID where set
}

} // namespace

DIFF_TEST(OptionsPanel_LoadSubPanel, 0x64771e)
{
    World w(ctx);
    shape::StandIn comPatch{0x1ae18du, &GZCOM, &StandGZCOMForLoad};
    shape::StandIn loadPatch{0xb41b50u, &LoadUIScript, &StandLoadUIScriptForPanel};

    Fake comObj{"com"}, procObj{"proc"}, controlsObj{"controls"};
    FakeWinObj parentWin{"parent"}, rootWin{"root"}, winA200{"a200"};
    AddRefHandlers(comObj);
    AddRefHandlers(procObj);
    AddRefHandlers(controlsObj);
    AddWinLayoutHandlers(rootWin);

    bool procQiOk = true;
    bool hasRootWin = true;
    comObj.On(3, 3, [&](void *, const uint32_t *a) {
        LogNC("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        if (gLoadSubComOk) {
            WriteOut(a[2], procObj.get());
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });
    procObj.On(0, 2, [&](void *, const uint32_t *a) {
        LogNC("proc.QI(" + Hex(a[0]) + ")->" + (procQiOk ? "1" : "0"));
        if (procQiOk) {
            WriteOut(a[1], procObj.get());
            return 1u;
        }
        WriteOut(a[1], nullptr);
        return 0u;
    });
    controlsObj.On(8, 1, [&](void *, const uint32_t *a) {
        LogNC("controls.GetWindowAt(" + N(a[0]) + ")");
        return hasRootWin ? U(rootWin.get()) : 0u;
    });
    controlsObj.On(9, 1, [&](void *, const uint32_t *a) {
        LogNC("controls.SetOwnsWindows(" + N(a[0] & 0xffu) + ")");
        return 0u;
    });
    gLoadSubComFake = &comObj;
    gLoadUIScriptControls = &controlsObj;

    struct Case {
        bool hasParent, comOk, loadOk, hasRoot, hasA200, qiOk;
    };
    const Case cases[] = {
        {false, true, true, true, true, true},
        {true, false, true, true, true, true},
        {true, true, false, true, true, true},
        {true, true, true, false, true, true},
        {true, true, true, true, false, true},
        {true, true, true, true, true, true},
        {true, true, true, true, true, false},
    };
    for (const Case &c : cases) {
        gLoadSubComOk = c.comOk;
        gLoadUIScriptOk = c.loadOk;
        hasRootWin = c.hasRoot;
        procQiOk = c.qiOk;
        auto run = [&](bool isOrig) {
            uint8_t buf[cTSWinProcOptionsPanel::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPanelCtor, buf);
            else new (buf) cTSWinProcOptionsPanel();
            auto *obj = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
            if (c.hasA200) obj->mWinA200 = static_cast<ifaces::cIGZWin *>(winA200.get());
            void *out = nullptr;
            cc_test::cfx::gLog.clear();
            bool r = false;
            int64_t blocks = 0;
            {
                difftest::AllocationCounter ac;
                r = isOrig ? (CallOrigThis<uint32_t>(ctx, kRvaLoadSubPanel, buf,
                                                     c.hasParent ? parentWin.get() : nullptr, 0x49060f01u, 0x6c980aebu,
                                                     cITSWinProcOptionsSubPanel::kIID, &out) & 0xffu) != 0
                           : obj->LoadSubPanel(c.hasParent ? static_cast<ifaces::cIGZWin *>(parentWin.get()) : nullptr,
                                               0x49060f01u, 0x6c980aebu, cITSWinProcOptionsSubPanel::kIID, &out);
                blocks = ac.Blocks();
            }
            const auto log = cc_test::cfx::gLog;
            obj->mWinA200 = nullptr;
            if (isOrig) OrigDtor(ctx, kRvaPanelDtor, buf);
            else obj->~cTSWinProcOptionsPanel();
            if (blocks != 0) ctx.Fail("LoadSubPanel leaked %lld blocks", blocks);
            return std::tuple<bool, bool, std::vector<std::string>>(r, out != nullptr, log);
        };
        auto [rO, oO, logO] = run(true);
        auto [rU, oU, logU] = run(false);
        CheckEqBool(ctx, "panel.loadSub.ret", rO, rU);
        CheckEqBool(ctx, "panel.loadSub.out", oO, oU);
        SameLogs(ctx, "panel.loadSub.log", logO, logU);
    }
    gLoadSubComFake = nullptr;
    gLoadUIScriptControls = nullptr;
}

DIFF_TEST(OptionsPanel_SelectTab, 0x648adf)
{
    World w(ctx, false);
    shape::StandIn loadSubPatch{kRvaLoadSubPanel, &cTSWinProcOptionsPanel::LoadSubPanel, &StandLoadSubPanel};

    FakeWinObj panelWin{"panel"}, parentA200{"parentA200"}, a000{"a000"}, a100{"a100"}, a200{"a200"}, a240{"a240"},
        a250{"a250"}, subWin{"subWin"};
    Fake subObj{"sub"}, prevSubObj{"prevSub"};
    FakeWinObj prevSubWin{"prevSubWin"};
    AddRefHandlers(subObj);
    AddRefHandlers(prevSubObj);
    for (FakeWinObj *fw : {&panelWin, &parentA200, &a000, &a100, &a200, &a240, &a250, &subWin, &prevSubWin}) {
        AddWinLayoutHandlers(*fw);
    }
    panelWin.height = 300;
    a000.height = 40;
    a100.height = 50;
    a200.height = 120;
    subWin.height = 200;
    gWinParents[&a200] = &parentA200;

    FakeBtnObj tabBtns[6]{FakeBtnObj{"t1"}, FakeBtnObj{"t2"}, FakeBtnObj{"t3"},
                          FakeBtnObj{"t5"}, FakeBtnObj{"t6"}, FakeBtnObj{"t7"}};
    const uint32_t tabIds[6] = {0xa241, 0xa242, 0xa243, 0xa245, 0xa246, 0xa247};
    for (int i = 0; i < 6; ++i) {
        tabBtns[i].fake.On(6, 0, [&, i](void *, const uint32_t *) {
            LogNC(tabBtns[i].fake.obj.label + ".SetOn");
            return 1u;
        });
        tabBtns[i].fake.On(7, 0, [&, i](void *, const uint32_t *) {
            LogNC(tabBtns[i].fake.obj.label + ".SetOff");
            return 1u;
        });
        panelWin.ifaces[{tabIds[i], cIGZWinBtn::kIID}] = &tabBtns[i].fake;
    }

    bool subHasWin = true;
    subObj.On(3, 0, [](void *, const uint32_t *) { LogNC("sub.Update"); return 0u; });
    subObj.On(5, 0, [&](void *, const uint32_t *) { return subHasWin ? U(subWin.get()) : 0u; });
    prevSubObj.On(5, 0, [&](void *, const uint32_t *) { return U(prevSubWin.get()); });

    struct Case {
        uint32_t tab;
        bool hasPanel;
        bool hasPrev;
        bool loadReturnsSub;
        bool hasSubWin;
        uint32_t subWinId;
        uint32_t modeId;
        int32_t toolbarMode;
        bool withExtras;
    };
    const Case cases[] = {
        {1, false, false, false, false, 0, 0, 0, true},
        {0, true, false, false, false, 0, 0, 0, true},
        {0, true, true, false, false, 0, 0, 0, false},
        {1, true, true, true, true, 0x1234, 0, 0, true},
        {2, true, false, true, false, 0, 0, 0, true},
        {3, true, false, true, true, 0x800600, 0x0bea28c2, 0, true},
        {4, true, false, true, true, 0x800600, 0x2c1805b0, 1, true},
        {5, true, false, true, true, 0x800600, 0x0c18059a, 0, true},
        {6, true, false, true, true, 0x800600, 0xabea28c7, 0, true},
        {7, true, false, true, true, 0x800600, 0xcbea28f9, 0, true},
        {7, true, false, true, true, 0x800600, 0xcc18134a, 0, true},
        {7, true, false, true, true, 0x800600, 0x99999999, 1, true},
        {99, true, false, true, true, 0x1234, 0, 0, false},
    };
    for (const Case &c : cases) {
        gLoadSubPanelResult = c.loadReturnsSub ? &subObj : nullptr;
        subHasWin = c.hasSubWin;
        subWin.flags = c.subWinId;
        w.toolbar.panelMode = c.toolbarMode;
        auto run = [&](bool isOrig) {
            uint8_t buf[cTSWinProcOptionsPanel::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPanelCtor, buf);
            else new (buf) cTSWinProcOptionsPanel();
            auto *obj = reinterpret_cast<cTSWinProcOptionsPanel *>(buf);
            if (c.hasPanel) obj->mSecond.Assign(panelWin.get());
            if (c.hasPrev) obj->mActiveSub = reinterpret_cast<cITSWinProcOptionsSubPanel *>(prevSubObj.get());
            obj->mGameModeId = c.modeId;
            obj->mDefaultWidth = 222;
            if (c.withExtras) {
                obj->mWinA000 = static_cast<ifaces::cIGZWin *>(a000.get());
                obj->mWinA100 = static_cast<ifaces::cIGZWin *>(a100.get());
                obj->mWinA200 = static_cast<ifaces::cIGZWin *>(a200.get());
                obj->mWinA240 = static_cast<ifaces::cIGZWin *>(a240.get());
                obj->mWinA250 = static_cast<ifaces::cIGZWin *>(a250.get());
            }
            cc_test::cfx::gLog.clear();
            int64_t blocks = 0;
            {
                difftest::AllocationCounter ac;
                if (isOrig) CallOrigThis<void>(ctx, kRvaSelectTab, buf, c.tab);
                else obj->SelectTab(c.tab);
                blocks = ac.Blocks();
            }
            const uint32_t activeTab = obj->mActiveTab;
            const auto log = cc_test::cfx::gLog;
            obj->mWinA000 = nullptr;
            obj->mWinA100 = nullptr;
            obj->mWinA200 = nullptr;
            obj->mWinA240 = nullptr;
            obj->mWinA250 = nullptr;
            obj->mActiveSub = nullptr;
            obj->mSecond.Assign(nullptr);
            if (isOrig) OrigDtor(ctx, kRvaPanelDtor, buf);
            else obj->~cTSWinProcOptionsPanel();
            if (blocks != 0) ctx.Fail("SelectTab(%u) leaked %lld blocks", c.tab, blocks);
            return std::make_pair(activeTab, log);
        };
        auto [tO, logO] = run(true);
        auto [tU, logU] = run(false);
        CheckEq(ctx, "panel.selectTab.active", tO, tU);
        SameLogs(ctx, "panel.selectTab.log", logO, logU);
    }
    gLoadSubPanelResult = nullptr;
}

DIFF_TEST(OptionsPanelPerf_SmallHelpers, 0x64c3f4)
{
    World w(ctx, false);
    shape::StandIn setModePatch{0xb6fb30u, &cTSConfigDeviceSettings::SetDeviceMode, &StandSetDeviceMode};

    // 0x64c3f4 IsAntialiasingChanged
    FakeScrollbarObj aa{"aa"};
    uint32_t aaVal = 0;
    aa.fake.On(8, 0, [&](void *, const uint32_t *) { return aaVal; });
    for (uint32_t cur : {0u, 2u, 4u}) {
        for (uint32_t cached : {0u, 2u, 4u}) {
            aaVal = cur;
            uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            new (buf) cTSWinProcOptionsPanelPerformance();
            auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            p->mAAScrollbar = static_cast<cIGZWinScrollbar2 *>(aa.get());
            p->mAAQuality = cached;
            CheckEqBool(ctx, "perf.isAAChanged", (CallOrigThis<uint32_t>(ctx, kRvaIsAAChanged, buf) & 0xffu) != 0,
                        p->IsAntialiasingChanged());
            p->mAAScrollbar = nullptr;
            p->~cTSWinProcOptionsPanelPerformance();
        }
    }

    // 0x64c40d IsDisplayModeChanged
    Fake pfA{"pfA"}, pfB{"pfB"};
    auto *pfAPtr = reinterpret_cast<nGZGraphic4::cIPixelFormat *>(pfA.get());
    auto *pfBPtr = reinterpret_cast<nGZGraphic4::cIPixelFormat *>(pfB.get());
    const cTSWinProcOptionsPanelPerformance::DisplayMode base{800, 600, 0, 60, pfAPtr};
    const cTSWinProcOptionsPanelPerformance::DisplayMode modes[] = {
        {800, 600, 0, 60, pfAPtr},
        {800, 600, 9, 60, pfBPtr}, // only unidentified/pixelFormat differ -> false!
        {1024, 600, 0, 60, pfAPtr},
        {800, 768, 0, 60, pfAPtr},
        {800, 600, 0, 75, pfAPtr},
    };
    for (const auto &m : modes) {
        uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
        new (buf) cTSWinProcOptionsPanelPerformance();
        auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
        p->mSavedMode = base;
        p->mCurrentMode = m;
        CheckEqBool(ctx, "perf.isModeChanged", (CallOrigThis<uint32_t>(ctx, kRvaIsModeChanged, buf) & 0xffu) != 0,
                    p->IsDisplayModeChanged());
        p->~cTSWinProcOptionsPanelPerformance();
    }

    // 0x64d46f ApplyDisplayMode
    for (bool fs : {false, true}) {
        w.device.windowed = fs;
        auto run = [&](bool isOrig) {
            uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            new (buf) cTSWinProcOptionsPanelPerformance();
            auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            p->mDevice = reinterpret_cast<cIGZUnknown *>(w.device.get());
            cc_test::cfx::gLog.clear();
            if (isOrig) CallOrigThis<void>(ctx, kRvaApplyDispMode, buf, &base);
            else p->ApplyDisplayMode(&base);
            const auto log = cc_test::cfx::gLog;
            p->~cTSWinProcOptionsPanelPerformance();
            return log;
        };
        SameLogs(ctx, "perf.applyDispMode", run(true), run(false));
    }

    // 0x64c42a NotifyConfigChanged
    Fake cfgChgMgr{"cfgChgMgr"}, cfgChgSub{"cfgChgSub"};
    cfgChgMgr.On(20, 0, [&](void *, const uint32_t *) { LogNC("cfgChgMgr.GetSub"); return U(cfgChgSub.get()); });
    cfgChgSub.On(6, 0, [](void *, const uint32_t *) { LogNC("cfgChgSub.Notify"); return 0u; });
    w.globals.fake.On(22, 0, [&](void *, const uint32_t *) { LogNC("globals.GetCfgChgMgr"); return U(cfgChgMgr.get()); });
    {
        cc_test::cfx::gLog.clear();
        CallOrigCdecl<void>(ctx, kRvaNotifyCfg);
        const auto logO = cc_test::cfx::gLog;
        cc_test::cfx::gLog.clear();
        cTSWinProcOptionsPanelPerformance::NotifyConfigChanged();
        SameLogs(ctx, "perf.notifyCfg", logO, cc_test::cfx::gLog);
    }

    // 0x5b7e68 AcquireCanvas
    for (bool hasFw : {false, true}) {
        w.cells.Set(kCellFramework, hasFw ? U(w.fw.get()) : 0u);
        auto run = [&](bool isOrig) {
            cRZAutoRefCount<nGZGraphic4::cIGZCanvas> out;
            void *sentinel = reinterpret_cast<void *>(0xdeadbeefu);
            std::memcpy(out.AsPPVoid(), &sentinel, sizeof(sentinel)); // overwritten without release
            cc_test::cfx::gLog.clear();
            void *ret = isOrig ? CallOrigThis<void *>(ctx, kRvaAcquireCanvas, &out) : AcquireCanvas(&out);
            const uint32_t held = U(out.Get());
            void *zero = nullptr;
            std::memcpy(out.AsPPVoid(), &zero, sizeof(zero));
            return std::tuple<bool, uint32_t, std::vector<std::string>>(ret == &out, held, cc_test::cfx::gLog);
        };
        auto [rO, hO, logO] = run(true);
        auto [rU, hU, logU] = run(false);
        CheckEqBool(ctx, "acquireCanvas.ret", rO, rU);
        CheckEq(ctx, "acquireCanvas.held", hO, hU);
        SameLogs(ctx, "acquireCanvas.log", logO, logU);
    }
    w.cells.Set(kCellFramework, U(w.fw.get()));
}

DIFF_TEST(OptionsPanelPerf_SetShadowsEnabled, 0x64b9c7)
{
    World w(ctx, false);
    FakeWinObj panel{"panel"};
    FakeBtnObj b94{"b94"}, b91{"b91"}, b92{"b92"}, b93{"b93"};
    const uint32_t ids[4] = {0x94, 0x91, 0x92, 0x93};
    FakeBtnObj *btns[4] = {&b94, &b91, &b92, &b93};

    for (uint32_t mask = 0; mask < 16; ++mask) {
        panel.ifaces.clear();
        for (int i = 0; i < 4; ++i) {
            if ((mask >> i) & 1u) panel.ifaces[{ids[i], cIGZWinBtn::kIID}] = &btns[i]->fake;
        }
        for (uint32_t en : {0u, 1u, 0x100u}) {
            auto run = [&](bool isOrig, bool hasPanel) {
                uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
                new (buf) cTSWinProcOptionsPanelPerformance();
                auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
                if (hasPanel) p->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
                cc_test::cfx::gLog.clear();
                if (isOrig) CallOrigThis<void>(ctx, kRvaSetShadows, buf, en);
                else p->SetShadowsEnabled(en);
                const auto log = cc_test::cfx::gLog;
                p->mPanelWindow = nullptr;
                p->~cTSWinProcOptionsPanelPerformance();
                return log;
            };
            SameLogs(ctx, "perf.setShadows", run(true, true), run(false, true));
            if (mask == 0 && en == 0) SameLogs(ctx, "perf.setShadows.null", run(true, false), run(false, false));
        }
    }
}

DIFF_TEST(OptionsPanelPerf_TickRevertTimer, 0x64dd9a)
{
    World w(ctx, false);
    shape::StandIn postPatch{0xb6dfe0u, &PostWindowMessageWords, &StandPostWinMsgWords};

    FakeWinObj mainWin{"main"}, dialog{"dialog"}, panelWin{"panel"};
    Fake textCtrl{"textCtrl"};
    AddRefHandlers(textCtrl);
    textCtrl.On(10, 1, [](void *, const uint32_t *a) {
        const auto *s = reinterpret_cast<const cRZString *>(a[0]);
        LogNC("textCtrl.SetCaption(" + std::string(s ? s->ToChar() : "") + ")");
        return 0u;
    });
    bool qiTextOk = true;
    dialog.fake.On(0, 2, [&](void *, const uint32_t *a) {
        LogNC("dialog.QI(" + Hex(a[0]) + ")->" + (qiTextOk ? "1" : "0"));
        if (qiTextOk && a[0] == 0x2797d85au) {
            WriteOut(a[1], textCtrl.get());
            return 1u;
        }
        WriteOut(a[1], nullptr);
        return 0u;
    });
    mainWin.children[cTSWinProcOptionsPanelPerformance::kRevertDialogId] = &dialog;
    w.resMgr.strings[(0x80u << 16) | 0x10u].mString = "Revert in";

    struct Case {
        bool running;
        uint64_t elapsed;
        bool hasWinMgr;
        bool hasMainWin;
        bool hasDialog;
        bool qiOk;
        uint32_t countdown;
    };
    const Case cases[] = {
        {false, 2000, true, true, true, true, 16},
        {true, 999, true, true, true, true, 16},
        {true, 1000, false, true, true, true, 1},
        {true, 1000, true, true, false, true, 0},
        {true, 1000, true, true, true, false, 1},
        {true, 1000, true, true, true, true, 16},
        {true, 1500, true, true, true, true, 1},
    };
    for (const Case &c : cases) {
        w.winMgr.mainWin = c.hasMainWin ? &mainWin : nullptr;
        w.fw.winMgr = c.hasWinMgr ? &w.winMgr : nullptr;
        mainWin.children[cTSWinProcOptionsPanelPerformance::kRevertDialogId] = c.hasDialog ? &dialog : nullptr;
        qiTextOk = c.qiOk;
        w.cells.Set(kCellWinMgr, c.hasWinMgr ? U(w.winMgr.get()) : 0u);
        auto run = [&](bool isOrig) {
            uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            p->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
            p->mRevertCountdown = c.countdown;
            gFakeCounter = 1000;
            if (c.running) {
                p->mRevertTimer.Restart();
                gFakeCounter = 1000 + c.elapsed;
            }
            cc_test::cfx::gLog.clear();
            int64_t blocks = 0;
            {
                difftest::AllocationCounter ac;
                if (isOrig) CallOrigThis<void>(ctx, kRvaTickRevert, buf);
                else p->TickRevertTimer();
                blocks = ac.Blocks();
            }
            const uint32_t cd = p->mRevertCountdown;
            const auto log = cc_test::cfx::gLog;
            p->mPanelWindow = nullptr;
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else p->~cTSWinProcOptionsPanelPerformance();
            if (blocks != 0) ctx.Fail("TickRevertTimer leaked %lld blocks", blocks);
            return std::make_pair(cd, log);
        };
        auto [cdO, logO] = run(true);
        auto [cdU, logU] = run(false);
        CheckEq(ctx, "perf.tickRevert.countdown", cdO, cdU);
        SameLogs(ctx, "perf.tickRevert.log", logO, logU);
    }
    w.cells.Set(kCellWinMgr, U(w.winMgr.get()));
}

DIFF_TEST(OptionsPanelPerf_ApplyChanges, 0x64adc6)
{
    World w(ctx, false);
    shape::StandIn setModePatch{0xb6fb30u, &cTSConfigDeviceSettings::SetDeviceMode, &StandSetDeviceMode};
    shape::StandIn updatePatch{kRvaPerfUpdate,
                               shape::VirtualMemberCode(&cTSWinProcOptionsPanelPerformance::Update,
                                                        static_cast<void *const *>(const_cast<void *>(
                                                            cTSWinProcOptionsPanelPerformance::OwnFaceVTable()))),
                               &StandPerfUpdate};

    Fake svcD{"svcD"}, svcDSub{"svcDSub"}, cfgChgMgr{"cfgChgMgr"}, cfgChgSub{"cfgChgSub"}, pfObj{"pfObj"};
    AddRefHandlers(svcD);
    AddRefHandlers(svcDSub);
    AddRefHandlers(pfObj);
    svcD.On(33, 0, [&](void *, const uint32_t *) { LogNC("svcD.GetSub"); return U(svcDSub.get()); });
    svcDSub.On(12, 1, [](void *, const uint32_t *a) { LogNC("svcDSub.Begin(" + Hex(a[0]) + ")"); return 0u; });
    svcDSub.On(13, 0, [](void *, const uint32_t *) { LogNC("svcDSub.End"); return 0u; });
    w.cells.Set(0x10f51acu, U(svcD.get()));
    cfgChgMgr.On(20, 0, [&](void *, const uint32_t *) { LogNC("cfgChgMgr.GetSub"); return U(cfgChgSub.get()); });
    cfgChgSub.On(6, 0, [](void *, const uint32_t *) { LogNC("cfgChgSub.Notify"); return 0u; });
    w.globals.fake.On(22, 0, [&](void *, const uint32_t *) { LogNC("globals.GetCfgChgMgr"); return U(cfgChgMgr.get()); });
    pfObj.On(6, 0, [](void *, const uint32_t *) { LogNC("pf.GetBpp"); return 32u; });
    w.resMgr.strings[(0x80u << 16) | 0x10u].mString = "Keep settings?";

    // Hook settings.SetProperty to also log AnyString values.
    w.settings.fake.On(3, 2, [&](void *, const uint32_t *a) {
        const auto *k = reinterpret_cast<const std::string *>(a[0]);
        const auto *any = reinterpret_cast<const ::cIGZAny *>(a[1]);
        if (any->GetType() == 0xcba908e1u) {
            const uint8_t v = static_cast<const gz::AnyBoolean *>(any)->mValue;
            w.settings.boolvals[*k] = v;
            LogNC("settings.SetBool(" + *k + "," + N(uint32_t(v)) + ")");
        } else if (any->GetType() == 0x0b8bea18u) {
            const auto *s = static_cast<const gz::AnyString *>(any)->mString;
            LogNC("settings.SetStr(" + *k + "," + std::string(s ? s->ToChar() : "") + ")");
        } else {
            const uint32_t v = static_cast<const gz::AnyUint32 *>(any)->mValue;
            w.settings.u32vals[*k] = v;
            LogNC("settings.SetU32(" + *k + "," + N(v) + ")");
        }
        return 1u;
    });

    FakeWinObj panel{"panel"};
    std::map<uint32_t, std::unique_ptr<FakeBtnObj>> btns;
    const uint32_t allBtnIds[] = {0x91, 0x92, 0x93, 0x81, 0x82, 0x83, 0x51, 0x52, 0x53, 0x61, 0x62,
                                  0xa1, 0xa2, 0xc1, 0xc2, 0x41, 0x42, 0x43, 0x71, 0x72, 0x21, 0x22, 0x11, 0x12};
    for (uint32_t id : allBtnIds) {
        auto b = std::make_unique<FakeBtnObj>("btn_" + Hex(id));
        const uint32_t capId = id;
        b->fake.On(8, 0, [&, capId](void *, const uint32_t *) {
            return (btns[capId]->styles & cIGZWinBtn::kStyleOn) ? 1u : 0u;
        });
        panel.ifaces[{id, cIGZWinBtn::kIID}] = &b->fake;
        btns[id] = std::move(b);
    }
    FakeScrollbarObj aa{"aa"};
    uint32_t aaScrollVal = 0;
    aa.fake.On(8, 0, [&](void *, const uint32_t *) { return aaScrollVal; });

    auto setOptDefaults = [&]() {
        w.cfgMgr.opts["Shadows"] = 1;
        w.cfgMgr.opts["LightingQuality"] = 1;
        w.cfgMgr.opts["EffectsQuality"] = 1;
        w.cfgMgr.opts["ObjectDetail"] = 2;
        w.cfgMgr.opts["ObjectHiding"] = 0;
        w.cfgMgr.opts["SnowOnGround"] = 0;
        w.cfgMgr.opts["MaterialDetail"] = 1;
        w.cfgMgr.opts["Reflection"] = 1;
        w.cfgMgr.opts["OpaqueUI"] = 0;
        w.settings.boolvals["usePixelAspectRatio"] = 1;
        w.settings.u32vals["antialiasingQuality"] = 0;
        for (auto &kv : btns) kv.second->styles = 0;
    };

    struct Case {
        const char *name;
        bool hasGlobals = true, hasCfg = true, hasSettings = true;
        uint32_t onBtns[10]{};
        uint32_t modeW = 800, aaCur = 0;
        uint32_t dlgRes = 0x5301814cu; // accept
        bool flipRevert = false;
    };
    const Case cases[] = {
        {"null_globals", false},
        {"null_cfg", true, false},
        {"null_settings", true, true, false},
        {"no_changes", true, true, true, {0x91, 0x81, 0x51, 0x61, 0xa1, 0xc1, 0x41, 0x72, 0x22, 0x11}},
        {"accept_all_arm2", true, true, true, {0x92, 0x82, 0x52, 0x62, 0xa2, 0xc2, 0x42, 0x71, 0x21, 0x12}, 1024, 2,
         0x5301814cu, false},
        {"revert_all_arm3", true, true, true, {0x93, 0x83, 0x53, 0x62, 0xa2, 0xc2, 0x43, 0x71, 0x21, 0x12}, 1024, 2,
         0x53018149u, false},
        {"revert_by_flag", true, true, true, {0x92, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 800, 0, 0x5301814cu, true},
    };
    for (const Case &c : cases) {
        w.cells.Set(kCellGlobals, c.hasGlobals ? U(w.globals.get()) : 0u);
        w.globals.cfgMgr = c.hasCfg ? &w.cfgMgr : nullptr;
        w.fw.settings = c.hasSettings ? &w.settings : nullptr;
        w.toolbar.dialogResult = c.dlgRes;
        auto run = [&](bool isOrig) {
            setOptDefaults();
            for (uint32_t id : c.onBtns) {
                if (id != 0) btns[id]->styles = cIGZWinBtn::kStyleOn;
            }
            aaScrollVal = c.aaCur;
            uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
            if (isOrig) OrigCtor(ctx, kRvaPerfCtor, buf);
            else new (buf) cTSWinProcOptionsPanelPerformance();
            auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
            p->mPanelWindow = static_cast<ifaces::cIGZWin *>(panel.get());
            p->mAAScrollbar = static_cast<cIGZWinScrollbar2 *>(aa.get());
            p->mDevice = reinterpret_cast<cIGZUnknown *>(w.device.get());
            p->mSavedMode = {800, 600, 0, 60, reinterpret_cast<nGZGraphic4::cIPixelFormat *>(pfObj.get())};
            p->mCurrentMode = {c.modeW, 600, 0, 60, reinterpret_cast<nGZGraphic4::cIPixelFormat *>(pfObj.get())};
            p->mAAQuality = 0;
            w.toolbar.fake.On(82, 5, [&, p, c](void *, const uint32_t *a) {
                const auto *s = reinterpret_cast<const cTSString *>(a[0]);
                LogNC("toolbar.ShowRevert(" + std::string(s ? s->mString.ToChar() : "") + ",flags=" + N(a[2]) +
                      ",id=" + Hex(a[3]) + "," + N(a[4]) + ")->" + Hex(c.dlgRes));
                if (c.flipRevert) p->mRevertFlag = 1;
                return c.dlgRes;
            });
            cc_test::cfx::gLog.clear();
            int64_t blocks = 0;
            {
                difftest::AllocationCounter ac;
                if (isOrig) CallOrigThis<void>(ctx, kRvaApplyChanges, buf);
                else p->ApplyChanges();
                blocks = ac.Blocks();
            }
            const auto log = cc_test::cfx::gLog;
            const uint32_t savedW = p->mSavedMode.mWidth;
            const uint32_t curW = p->mCurrentMode.mWidth;
            p->mAAScrollbar = nullptr;
            p->mPanelWindow = nullptr;
            if (isOrig) OrigDtor(ctx, kRvaPerfDtor, buf);
            else p->~cTSWinProcOptionsPanelPerformance();
            if (blocks != 0) ctx.Fail("ApplyChanges(%s) leaked %lld blocks", c.name, blocks);
            return std::tuple<uint32_t, uint32_t, std::vector<std::string>>(savedW, curW, log);
        };
        auto [sO, cO, logO] = run(true);
        auto [sU, cU, logU] = run(false);
        CheckEq(ctx, "perf.apply.savedW", sO, sU);
        CheckEq(ctx, "perf.apply.curW", cO, cU);
        SameLogs(ctx, c.name, logO, logU);
    }
    w.cells.Set(kCellGlobals, U(w.globals.get()));
    w.globals.cfgMgr = &w.cfgMgr;
    w.fw.settings = &w.settings;
}

DIFF_TEST(OptionsPanelPerf_IsSupportedDisplayMode, 0x64c8f8)
{
    // Diff against the real unpatched 0x64c8f8 (with real unpatched SecuROM XBreak dispatchers
    // 0x64c444/0x64c49c/0x64c4f4/0x64c54c and FakeCmdLine reporting "XBreak" absent so the original
    // executes its authentic-copy path).
    World w(ctx, false, false); // leave 0x64c8f8 unpatched

    Fake pfA{"pfA"}, pfB{"pfB"};
    auto *pfAPtr = reinterpret_cast<nGZGraphic4::cIPixelFormat *>(pfA.get());
    auto *pfBPtr = reinterpret_cast<nGZGraphic4::cIPixelFormat *>(pfB.get());

    struct SettingCase {
        const char *label;
        bool hasSettings;
        bool hasMaxW;
        uint32_t maxW;
        bool hasMaxH;
        uint32_t maxH;
    };
    const SettingCase settingCases[] = {
        {"no_settings", false, false, 0, false, 0},
        {"defaults_missing_keys", true, false, 0, false, 0},
        {"custom_1280x960", true, true, 1280, true, 960},
        {"custom_16000x16000", true, true, 16000, true, 16000},
    };
    const cTSWinProcOptionsPanelPerformance::DisplayMode modeCases[] = {
        {800, 600, 0, 0, pfAPtr},       // min valid, refresh 0
        {800, 600, 0, 45, pfAPtr},      // min valid, min refresh
        {800, 600, 0, 100, pfAPtr},     // min valid, max refresh
        {800, 600, 0, 44, pfAPtr},      // refresh below 45
        {800, 600, 0, 101, pfAPtr},     // refresh above 100
        {799, 600, 0, 60, pfAPtr},      // width below 800
        {800, 599, 0, 60, pfAPtr},      // height below 600
        {800, 800, 0, 60, pfAPtr},      // width == height (not landscape)
        {900, 1000, 0, 60, pfAPtr},     // width < height
        {1024, 768, 0, 60, pfBPtr},     // pixel format mismatch
        {1280, 960, 0, 60, pfAPtr},     // exact custom max
        {1281, 960, 0, 60, pfAPtr},     // width above custom max
        {1280, 961, 0, 60, pfAPtr},     // height above custom max
        {16000, 15999, 0, 60, pfAPtr},  // exact default max landscape
        {16001, 16000, 0, 60, pfAPtr},  // width above default max
        {16000, 15999, 0, 0, pfAPtr},   // default max + refresh 0
        {16002, 16001, 0, 60, pfAPtr},  // both above default max
    };

    for (const auto &sc : settingCases) {
        w.fw.settings = sc.hasSettings ? &w.settings : nullptr;
        w.settings.u32vals.clear();
        if (sc.hasMaxW) w.settings.u32vals["maxResWidth"] = sc.maxW;
        if (sc.hasMaxH) w.settings.u32vals["maxResHeight"] = sc.maxH;

        uint8_t buf[cTSWinProcOptionsPanelPerformance::kSize]{};
        new (buf) cTSWinProcOptionsPanelPerformance();
        auto *p = reinterpret_cast<cTSWinProcOptionsPanelPerformance *>(buf);
        p->mCurrentMode.mPixelFormat = pfAPtr;

        for (const auto &m : modeCases) {
            int64_t blocks = 0;
            cc_test::cfx::gLog.clear();
            const bool gotOrig = (CallOrigThis<uint32_t>(ctx, kRvaIsSupportedMode, buf, &m) & 0xffu) != 0;
            auto logO = cc_test::cfx::gLog;
            bool gotOurs = false;
            cc_test::cfx::gLog.clear();
            {
                difftest::AllocationCounter ac;
                gotOurs = p->IsSupportedDisplayMode(&m);
                blocks = ac.Blocks();
            }
            auto logU = cc_test::cfx::gLog;
            ++ctx.cases;
            if (gotOrig != gotOurs || blocks != 0) {
                ctx.Fail("IsSupportedDisplayMode(%s, %ux%u@%u, fmt=%s): orig=%d ours=%d blocks=%lld",
                         sc.label, m.mWidth, m.mHeight, m.mRefreshRate,
                         m.mPixelFormat == pfAPtr ? "A" : "B", gotOrig ? 1 : 0, gotOurs ? 1 : 0, blocks);
            }
            SameLogs(ctx, sc.label, logO, logU);
        }
        p->~cTSWinProcOptionsPanelPerformance();
    }
    w.fw.settings = &w.settings;
}
