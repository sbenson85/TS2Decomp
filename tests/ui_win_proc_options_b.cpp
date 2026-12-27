// Differential tests for Lane 261220v (ui-game Wave 2 Options Panel Batch 2a):
//   - cTSWinProcOptionsPanelCredits  (0x70 B, +0 0xde5b5c, +8 0xde5bcc, +12 0xde5be8, +40 0xde5bfc)
//   - cTSWinProcOptionsPanelGameTips (0x54 B, +0 0xde5c8c, +8 0xde5cf4, +12 0xde5d10, +40 0xde5d24)
//   - cTSWinProcOptionsPanelSound    (0xf0 B, +0 0xde56d4, +8 0xde575c, +12 0xde5778, +40 0xde578c)
//
// Every class is tested on both sides (original constructor/vtables vs ours/compiler-emitted vtables), via both
// vtable dispatch and direct adapter/hook entries, plus true 4-way populated cross-side ctor/dtor lifetime checks
// with AllocationCounter::Blocks() == 0 and Release side-effect log equality.

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "audio/cTSAudioEvent.h"
#include "gz/cGZAny.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinHTML.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZWin.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ts/cTSGameTip.h"
#include "ts/cTSGameTipService.h"
#include "ui/ChildWindows.h"
#include "ui/CloneControl.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcCustomPlaylistDialog.h"
#include "ui/cTSWinProcOptionGroup.h"
#include "ui/cTSWinProcOptionsPanelCredits.h"
#include "ui/cTSWinProcOptionsPanelGameTips.h"
#include "ui/cTSWinProcOptionsPanelSound.h"

#include <cstdint>
#include <cstring>
#include <list>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace opt2a_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using uiworld::Cells;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcOptionsPanelCredits+0", cTSWinProcOptionsPanelCredits::kOriginalVTable,
     &cTSWinProcOptionsPanelCredits::OwnVTable},
    {"cTSWinProcOptionsPanelCredits+8", cTSWinProcOptionsPanelCredits::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelCredits::OwnFaceVTable},
    {"cTSWinProcOptionsPanelCredits+12", cTSWinProcOptionsPanelCredits::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelCredits::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelCredits+40", cTSWinProcOptionsPanelCredits::kOriginalCreditsFaceVTable,
     &cTSWinProcOptionsPanelCredits::OwnCreditsFaceVTable},
    {"cTSWinProcOptionsPanelGameTips+0", cTSWinProcOptionsPanelGameTips::kOriginalVTable,
     &cTSWinProcOptionsPanelGameTips::OwnVTable},
    {"cTSWinProcOptionsPanelGameTips+8", cTSWinProcOptionsPanelGameTips::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelGameTips::OwnFaceVTable},
    {"cTSWinProcOptionsPanelGameTips+12", cTSWinProcOptionsPanelGameTips::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelGameTips::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelGameTips+40", cTSWinProcOptionsPanelGameTips::kOriginalGameTipsFaceVTable,
     &cTSWinProcOptionsPanelGameTips::OwnGameTipsFaceVTable},
    {"cTSWinProcOptionsPanelSound+0", cTSWinProcOptionsPanelSound::kOriginalVTable,
     &cTSWinProcOptionsPanelSound::OwnVTable},
    {"cTSWinProcOptionsPanelSound+8", cTSWinProcOptionsPanelSound::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelSound::OwnFaceVTable},
    {"cTSWinProcOptionsPanelSound+12", cTSWinProcOptionsPanelSound::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelSound::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelSound+40", cTSWinProcOptionsPanelSound::kOriginalSoundFaceVTable,
     &cTSWinProcOptionsPanelSound::OwnSoundFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// Game image cells.
constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellAllocSvc = 0x10c95d4;
constexpr uint32_t kCellAllocGuard = 0x10c95d8;
constexpr uint32_t kCellCommonImpl = 0x10cc040;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellMsgServerA = 0x10f5198;
constexpr uint32_t kCellMsgServerB = 0x10f519c;
constexpr uint32_t kCellResMgr = 0x10f51a8;
constexpr uint32_t kCellGameTipSvc = 0x10faf8c;
constexpr uint32_t kCellOptionMask = 0x10faf94;
constexpr uint32_t kCellKeyBuild = 0x10dc798;
constexpr uint32_t kCellKeyBuy = 0x10dc7a0;
constexpr uint32_t kCellKeyNhood = 0x10dc7a8;
constexpr uint32_t kCellKeyCas = 0x10dc7b0;
constexpr uint32_t kCellSoundQuality = 0x1021304;

// Service / interface IDs.
constexpr uint32_t kSvcSettings = 0x0ac1887e, kIidSettings = 0x4bb0d269, kIidTesting = 0x6bb22f38;
constexpr uint32_t kSvcSoundMgr = 0xcba95d2d, kIidSoundMgr = 0x4ba8123a;
constexpr uint32_t kSvcMusicMgr = 0x4bb90be0, kIidMusicMgr = 0xabb90bdb;
constexpr uint32_t kSvcMsgServer = 0x04fa845b, kIidMsgServer = 0x652294c7;
constexpr uint32_t kSvcSoundRenderer = 0x0bc79570; // via GetSoundRendererService stand-in

// Original RVAs.
constexpr uint32_t kRvaCredCtor = 0x6532a4, kRvaCredDtor = 0x65331a, kRvaCredDelDtor = 0x6533a1;
constexpr uint32_t kRvaCredCreate = 0x6533ea, kRvaCredQI = 0x65342d, kRvaCredDoMsg = 0x6533c0;
constexpr uint32_t kRvaCredMsg5 = 0x653742, kRvaCredMsg6 = 0x653c23, kRvaCredTick = 0x653c9a;
constexpr uint32_t kRvaCredStartMus = 0x6534a8, kRvaCredStopMus = 0x6535f8, kRvaCredSetShown = 0x653482;
constexpr uint32_t kRvaCredFmtLine = 0x653668;
constexpr uint32_t kRvaFoldedNoop = 0x140fe0;

constexpr uint32_t kRvaTipsCtor = 0x654716, kRvaTipsDtor = 0x6547c0, kRvaTipsDelDtor = 0x654866;
constexpr uint32_t kRvaTipsCreate = 0x6548c3, kRvaTipsQI = 0x654aa1, kRvaTipsDoMsg = 0x6548a1;
constexpr uint32_t kRvaTipsMsg5 = 0x654e0e, kRvaTipsMsg6 = 0x65503c, kRvaTipsCmd = 0x655018;
constexpr uint32_t kRvaTipsUpdate = 0x654af6, kRvaTipsReset = 0x654b14;
constexpr uint32_t kRvaTipsLoaded = 0x654a1f, kRvaTipsCatAvail = 0x654a27, kRvaTipsBtnClick = 0x654a47;
constexpr uint32_t kRvaTipsSelectCat = 0x654a81, kRvaTipsLoad = 0x654906, kRvaTipsUpdBtns = 0x654c19;
constexpr uint32_t kRvaTipsApplyCat = 0x654c6a, kRvaTipsRefresh = 0x654ca8;

constexpr uint32_t kRvaSndCtor = 0x64e05e, kRvaSndDtor = 0x64e17a, kRvaSndDelDtor = 0x64e3f7;
constexpr uint32_t kRvaSndCreate = 0x64e7c2, kRvaSndQI = 0x64e886, kRvaSndDoMsg = 0x64e64c;
constexpr uint32_t kRvaSndMsg5 = 0x64f582, kRvaSndMsg6 = 0x650ac6, kRvaSndCmd = 0x650954;
constexpr uint32_t kRvaSndClick = 0x64fefb, kRvaSndReset = 0x64ec93, kRvaSndListMode = 0x64f0fe;
constexpr uint32_t kRvaSndSelCat = 0x64f39a, kRvaSndSelStn = 0x64f30d, kRvaSndPreview = 0x64e808;
constexpr uint32_t kRvaSndPlayPrev = 0x64f24c, kRvaSndStopPrev = 0x64f2b5, kRvaSndUpdate = 0x64e8db;
constexpr uint32_t kRvaSndSetShown = 0x64f14d, kRvaSndMsgTarget = 0x64e419;
constexpr uint32_t kRvaSndLayout = 0x64f455, kRvaSndPostVol = 0x64f170;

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

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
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

// Game heap & RZMemory redirects so both sides share our tracked allocator.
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

// Deterministic stopwatch counter for both sides.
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
        cells.Set(cRZStopwatch::kScalesRva + (cTSWinProcOptionsPanelCredits::kStopwatchModeMs - 2) * 4, oneFloat);
        cells.Set(cRZStopwatch::kInverseScalesRva + (cTSWinProcOptionsPanelCredits::kStopwatchModeMs - 2) * 4, oneFloat);
        cRZStopwatch::sPerformanceCounterOverride = &StandCounterOurs;
        gFakeCounter = 1000;
    }
    ~StopwatchScope() { cRZStopwatch::sPerformanceCounterOverride = savedOverride; }
};

// Shared fakes for Credits / GameTips / Sound.
struct FakeWinObj {
    Fake fake;
    FakeWinObj *parent = nullptr;
    std::map<uint32_t, FakeWinObj *> children;
    std::map<std::pair<uint32_t, uint32_t>, Fake *> ifaces;
    std::map<std::pair<uint32_t, uint32_t>, Fake *> directIfaces;
    uint32_t flags = 0;
    int32_t area[4] = {10, 20, 110, 220};

    explicit FakeWinObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(11, 0, [this](void *, const uint32_t *) { return U(parent ? parent->get() : nullptr); });
        fake.On(19, 1, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".InsertChild");
            return 1u;
        });
        fake.On(21, 1, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".DestroyWindow");
            return 1u;
        });
        fake.On(37, 3, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".VisitChildren");
            return 1u;
        });
        fake.On(39, 1, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            return (it != children.end() && it->second) ? U(it->second->get()) : 0u;
        });
        fake.On(43, 3, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".GetChildDirect(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            auto it = directIfaces.find({a[0], a[1]});
            if (it != directIfaces.end() && it->second) {
                WriteOut(a[2], it->second->get());
                LogNC(it->second->obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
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
        fake.On(50, 0, [this](void *, const uint32_t *) { return uint32_t(area[3] - area[1]); });
        fake.On(51, 0, [this](void *, const uint32_t *) { return uint32_t(area[0]); });
        fake.On(52, 0, [this](void *, const uint32_t *) { return uint32_t(area[1]); });
        fake.On(53, 0, [this](void *, const uint32_t *) { return uint32_t(area[2]); });
        fake.On(56, 0, [this](void *, const uint32_t *) { return U(area); });
        fake.On(63, 1, [this](void *, const uint32_t *a) {
            const int32_t *r = reinterpret_cast<const int32_t *>(a[0]);
            LogNC(fake.obj.label + ".SetAreaRect(" + N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]) + ")");
            return 0u;
        });
        fake.On(66, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".MoveTo(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
            return 0u;
        });
        fake.On(28, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".BringToFront");
            return 1u;
        });
        fake.On(82, 1, [this](void *, const uint32_t *a) { return (flags & a[0]) ? 1u : 0u; });
        fake.On(83, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetFlag(" + Hex(a[0]) + "," + N(a[1] & 0xffu) + ")");
            if (a[1] & 0xff) flags |= a[0];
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
        fake.On(90, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC(fake.obj.label + ".SetCaption(" + std::string(s ? s->ToChar() : "") + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeBtnObj {
    Fake fake;
    FakeWinObj win;
    bool isOn = false;

    explicit FakeBtnObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(6, 0, [this](void *, const uint32_t *) {
            isOn = true;
            LogNC(fake.obj.label + ".SetOn");
            return 1u;
        });
        fake.On(7, 0, [this](void *, const uint32_t *) {
            isOn = false;
            LogNC(fake.obj.label + ".SetOff");
            return 1u;
        });
        fake.On(8, 0, [this](void *, const uint32_t *) { return isOn ? 1u : 0u; });
        fake.On(9, 1, [this](void *, const uint32_t *a) {
            isOn = (a[0] & 0xffu) != 0;
            LogNC(fake.obj.label + ".SetOnState(" + N(a[0] & 0xffu) + ")");
            return 1u;
        });
        fake.On(47, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetBtnId(" + Hex(a[0]) + ")");
            return a[0];
        });
        fake.On(49, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC(fake.obj.label + ".SetCaption(" + std::string(s ? s->ToChar() : "") + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeScrollbarObj {
    Fake fake;
    int32_t value = 0;

    explicit FakeScrollbarObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(6, 2, [this](void *, const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            LogNC(fake.obj.label + ".SetValue(" + N(value) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(8, 0, [this](void *, const uint32_t *) { return uint32_t(value); });
        fake.On(11, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMax(" + N(int32_t(a[0])) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(13, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetRange(" + N(int32_t(a[0])) + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeBitmapObj {
    Fake fake;
    FakeWinObj win;

    explicit FakeBitmapObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(4, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetImage(" + std::string(a[0] ? "img" : "null") + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeTextEditObj {
    Fake fake;

    explicit FakeTextEditObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(28, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".BringToFront");
            return 1u;
        });
        fake.On(50, 2, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC(fake.obj.label + ".SetText(" + std::string(s ? s->ToChar() : "") + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeHtmlObj {
    Fake fake;
    FakeWinObj win;
    int32_t scrollX = 0, scrollY = 0;
    int32_t contentW = 300, contentH = 800;

    explicit FakeHtmlObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(4, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetWWW(" + std::string(a[0] ? "ok" : "null") + ")");
            return 0u;
        });
        fake.On(6, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = scrollX;
            *reinterpret_cast<int32_t *>(a[1]) = scrollY;
            return 0u;
        });
        fake.On(7, 2, [this](void *, const uint32_t *a) {
            scrollX = int32_t(a[0]);
            scrollY = int32_t(a[1]);
            LogNC(fake.obj.label + ".SetScroll(" + N(scrollX) + "," + N(scrollY) + ")");
            return 0u;
        });
        fake.On(10, 1, [this](void *, const uint32_t *a) {
            int32_t *out = reinterpret_cast<int32_t *>(a[0]);
            out[0] = contentW;
            out[1] = contentH;
            return 0u;
        });
        fake.On(22, 2, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const std::string *>(a[0]);
            LogNC(fake.obj.label + ".LoadHTML(" + (s ? *s : std::string()) + ")");
            return 0u;
        });
        fake.On(28, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".ClearPageFlag(" + Hex(a[0]) + ")");
            return 0u;
        });
        fake.On(32, 4, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMargins(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + "," +
                  N(int32_t(a[2])) + "," + N(int32_t(a[3])) + ")");
            return 0u;
        });
        fake.On(34, 2, [this](void *, const uint32_t *a) {
            const auto *f = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC(fake.obj.label + ".SetFont(" + std::string(f ? f->ToChar() : "") + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeWWWObj {
    Fake fake{"www"};

    FakeWWWObj()
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [](void *, const uint32_t *) {
            LogNC("www.Init");
            return 1u;
        });
        fake.On(4, 0, [](void *, const uint32_t *) {
            LogNC("www.Shutdown");
            return 1u;
        });
        fake.On(5, 0, [](void *, const uint32_t *) {
            LogNC("www.ApplySettings");
            return 0u;
        });
        fake.On(11, 1, [](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC("www.SetProxy(" + std::string(s ? s->ToChar() : "") + ")");
            return 0u;
        });
        fake.On(12, 1, [](void *, const uint32_t *a) {
            LogNC("www.SetPort(" + N(a[0]) + ")");
            return 0u;
        });
        fake.On(14, 1, [](void *, const uint32_t *a) {
            LogNC("www.SetOffline(" + N(a[0]) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeAudioEvent {
    Fake fake{"audioEv"};

    FakeAudioEvent()
    {
        AddRefHandlers(fake);
        fake.On(5, 1, [](void *, const uint32_t *a) {
            LogNC("ev.SetEventId(" + Hex(a[0]) + ")");
            return a[0];
        });
        fake.On(9, 2, [](void *, const uint32_t *a) {
            float f = 0;
            std::memcpy(&f, &a[1], 4);
            LogNC("ev.SetFloat(" + Hex(a[0]) + "," + N(int32_t(f * 100.0f + 0.5f)) + ")");
            return 0u;
        });
        fake.On(12, 2, [](void *, const uint32_t *a) {
            LogNC("ev.SetU32(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeSettings {
    Fake fake{"settings"};
    std::map<std::string, uint32_t> u32vals;
    std::map<std::string, uint8_t> boolvals;
    std::map<std::string, std::string> strvals;

    FakeSettings()
    {
        AddRefHandlers(fake);
        fake.On(3, 2, [this](void *, const uint32_t *a) {
            const auto *k = reinterpret_cast<const std::string *>(a[0]);
            const auto *any = reinterpret_cast<const ::cIGZAny *>(a[1]);
            if (any->GetType() == 0xcba908e1u) {
                const uint8_t v = static_cast<const gz::AnyBoolean *>(any)->mValue;
                boolvals[*k] = v;
                LogNC("settings.SetBool(" + *k + "," + N(uint32_t(v)) + ")");
            } else if (any->GetType() == 0x0b8bea18u) {
                const auto *s = static_cast<const gz::AnyString *>(any)->mString;
                strvals[*k] = s ? s->ToChar() : "";
                LogNC("settings.SetStr(" + *k + "," + strvals[*k] + ")");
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
            if (any->GetType() == 0x0b8bea18u) {
                auto it = strvals.find(*k);
                if (it == strvals.end()) {
                    LogNC("settings.GetStr(" + *k + ")->MISS");
                    return 0u;
                }
                gz::AnyString tmp(it->second.c_str());
                any->Assign(tmp);
                LogNC("settings.GetStr(" + *k + ")->" + it->second);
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

struct FakePropMgr {
    Fake fake{"propMgr"};

    FakePropMgr()
    {
        AddRefHandlers(fake);
        fake.On(4, 4, [](void *, const uint32_t *a) {
            const auto *k = reinterpret_cast<const std::string *>(a[2]);
            LogNC("propMgr.AddNotif(" + Hex(a[1]) + "," + (k ? *k : "") + ")");
            return 1u;
        });
        fake.On(6, 1, [](void *, const uint32_t *) {
            LogNC("propMgr.RemoveAll");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeConfigMgr {
    Fake fake{"configMgr"};
    uint32_t quality = 2;
    uint32_t savedQuality = 1;

    FakeConfigMgr()
    {
        AddRefHandlers(fake);
        fake.On(13, 2, [this](void *, const uint32_t *a) {
            quality = a[1];
            LogNC("cfg.SetOpt(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + N(a[1]) + ")");
            return 0u;
        });
        fake.On(14, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[1]) = quality;
            LogNC("cfg.GetOpt(" + std::string(reinterpret_cast<const char *>(a[0])) + ")->" + N(quality));
            return 0u;
        });
        fake.On(16, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[1]) = savedQuality;
            LogNC("cfg.GetSaved(" + std::string(reinterpret_cast<const char *>(a[0])) + ")->" + N(savedQuality));
            return 0u;
        });
        fake.On(18, 2, [](void *, const uint32_t *a) {
            const char *name = reinterpret_cast<const char *>(a[0]);
            auto *any = reinterpret_cast<::cIGZAny *>(a[1]);
            if (any->GetType() == 0xcba908e1u) static_cast<gz::AnyBoolean *>(any)->mValue = 1;
            else if (any->GetType() == 0x0b8bea18u) {
                gz::AnyString tmp("stereo");
                any->Assign(tmp);
            }
            else static_cast<gz::AnyUint32 *>(any)->mValue = 65;
            LogNC("cfg.GetDef(" + std::string(name ? name : "") + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeSoundMgr {
    Fake fake{"soundMgr"};
    bool supports40 = true, supports51 = false;

    static uint32_t __fastcall Req25(void *, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t, uint32_t,
                                     uint32_t)
    {
        LogNC("snd.Req25(" + Hex(a0) + "," + Hex(a1) + "," + Hex(a2) + ")");
        return 0u;
    }

    FakeSoundMgr()
    {
        AddRefHandlers(fake);
        fake.On(22, 4, [](void *, const uint32_t *a) {
            LogNC("snd.Req22(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 1u;
        });
        fake.obj.table[25] = reinterpret_cast<void *>(&Req25);
        fake.On(26, 4, [](void *, const uint32_t *a) {
            LogNC("snd.Req26(" + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
            return 0u;
        });
        fake.On(27, 2, [](void *, const uint32_t *a) {
            LogNC("snd.Req27(" + N(a[1]) + ")");
            return 0u;
        });
        fake.On(51, 2, [](void *, const uint32_t *a) {
            LogNC("snd.SetGroupEnabled(" + N(a[0]) + "," + N(a[1] & 0xffu) + ")");
            return 0u;
        });
        fake.On(52, 1, [](void *, const uint32_t *a) {
            LogNC("snd.SetAudioPerf(" + N(a[0]) + ")");
            return 0u;
        });
        fake.On(56, 1, [this](void *, const uint32_t *a) {
            const bool ok = (a[0] == 2) ? supports40 : (a[0] == 3 ? supports51 : true);
            return ok ? 1u : 0u;
        });
        fake.On(58, 1, [](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC("snd.SetSpeaker(" + std::string(s ? s->ToChar() : "") + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeMusicMgr {
    Fake fake{"musicMgr"};
    std::list<AudioRef> stations;
    std::map<uint64_t, std::list<AudioRef>> tracks;
    std::map<std::string, uint64_t> ids;

    static FakeMusicMgr *sSelf;
    static uint64_t __fastcall FindStationId64(void *, void *, const cIGZString *s)
    {
        const std::string name = s ? s->ToChar() : "";
        auto it = sSelf->ids.find(name);
        return it != sSelf->ids.end() ? it->second : 0ull;
    }
    static uint64_t __fastcall FindTrackId64(void *, void *, uint32_t, uint32_t, const cIGZString *s)
    {
        const std::string name = s ? s->ToChar() : "";
        return 0x10000ull + static_cast<uint32_t>(name.size());
    }

    FakeMusicMgr()
    {
        sSelf = this;
        AddRefHandlers(fake);
        fake.On(12, 0, [this](void *, const uint32_t *) { return U(&stations); });
        fake.obj.table[13] = reinterpret_cast<void *>(&FindStationId64);
        fake.On(14, 2, [this](void *, const uint32_t *a) {
            const uint64_t key = uint64_t(a[0]) | (uint64_t(a[1]) << 32);
            return U(&tracks[key]);
        });
        fake.obj.table[15] = reinterpret_cast<void *>(&FindTrackId64);
        fake.On(17, 5, [](void *, const uint32_t *a) {
            LogNC("mus.SetTrackEnabled(" + Hex(a[0]) + "," + Hex(a[2]) + "," + N(a[4]) + ")");
            return 0u;
        });
        fake.On(19, 1, [](void *, const uint32_t *a) {
            float f = 0;
            std::memcpy(&f, &a[0], 4);
            LogNC("mus.FadeOut(" + N(int32_t(f * 100.0f + 0.5f)) + ")");
            return 0u;
        });
        fake.On(20, 1, [](void *, const uint32_t *a) {
            float f = 0;
            std::memcpy(&f, &a[0], 4);
            LogNC("mus.FadeIn(" + N(int32_t(f * 100.0f + 0.5f)) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};
FakeMusicMgr *FakeMusicMgr::sSelf = nullptr;

struct FakeSoundRenderer {
    Fake fake{"sndRend"};

    FakeSoundRenderer()
    {
        AddRefHandlers(fake);
        fake.On(12, 1, [](void *, const uint32_t *) {
            LogNC("sndRend.PostEvent");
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
        fake.On(4, 2, [](void *, const uint32_t *a) {
            auto *msg = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            LogNC("msgServer.Post(type=" + Hex(msg->GetType()) + ",prio=" + N(a[1] & 0xffu) + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeResMgr {
    Fake fake{"resMgr"};
    std::map<uint32_t, cRZString> strings;
    std::map<uint32_t, Fake *> images;

    FakeResMgr()
    {
        AddRefHandlers(fake);
        fake.On(3, 5, [this](void *, const uint32_t *a) {
            const uint32_t *key = reinterpret_cast<const uint32_t *>(a[0]);
            const uint32_t inst = key[2];
            if (a[1] == cTSWinProcOptionsPanelGameTips::kIidGZBuffer) {
                auto it = images.find(inst);
                if (it == images.end() || !it->second) {
                    WriteOut(a[2], nullptr);
                    return 0u;
                }
                LogNC("resMgr.GetImg(" + Hex(inst) + ")");
                WriteOut(a[2], it->second->get());
                LogNC(it->second->obj.label + ".AddRef");
                return 1u;
            }
            auto it = strings.find(inst);
            if (it == strings.end()) {
                WriteOut(a[2], nullptr);
                return 0u;
            }
            LogNC("resMgr.GetStr(" + Hex(inst) + ")");
            WriteOut(a[2], &it->second);
            it->second.AddRef();
            return 1u;
        });
    }
    void PutStr(uint16_t table, uint16_t entry, const char *text)
    {
        cRZString &s = strings[(uint32_t(table) << 16) | entry];
        s.FromChar(text);
        if (s.mRefCount == 0) s.AddRef();
    }
    void *get() { return fake.get(); }
};

struct FakeTip {
    Fake fake;
    uint32_t sortOrder = 0, category = 0, iconId = 0;
    std::string s1, s2;

    FakeTip(const std::string &name, uint32_t cat, uint32_t order, uint32_t icon, const std::string &t1,
            const std::string &t2)
        : fake(name.c_str()), sortOrder(order), category(cat), iconId(icon), s1(t1), s2(t2)
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return sortOrder; });
        fake.On(4, 0, [this](void *, const uint32_t *) { return category; });
        fake.On(5, 0, [this](void *, const uint32_t *) { return sortOrder; });
        fake.On(8, 0, [this](void *, const uint32_t *) { return iconId; });
        fake.On(10, 1, [this](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(s1.c_str());
            return 1u;
        });
        fake.On(11, 1, [this](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(s2.c_str());
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeTipService {
    Fake fake{"tipSvc"};
    std::vector<FakeTip *> allTips;

    FakeTipService()
    {
        AddRefHandlers(fake);
        fake.On(5, 3, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<GameTipList *>(a[0]);
            auto *filter = reinterpret_cast<cGameTipFilterIface *>(a[1]);
            if ((a[2] & 0xffu) == 0) out->clear();
            uint32_t added = 0;
            for (FakeTip *t : allTips) {
                if (!filter || filter->IsIncluded(static_cast<cITSGameTip *>(t->get()))) {
                    out->emplace_back(static_cast<cITSGameTip *>(t->get()));
                    ++added;
                }
            }
            LogNC("tipSvc.GetTips->" + N(added));
            return added;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeSongTrack {
    Fake fake{"songTrack"};

    FakeSongTrack()
    {
        AddRefHandlers(fake);
        fake.On(4, 2, [](void *, const uint32_t *a) {
            LogNC("songTrack.SetStation(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 0u;
        });
        fake.On(5, 1, [](void *, const uint32_t *a) {
            LogNC("songTrack.SetWidth(" + N(int32_t(a[0])) + ")");
            return 0u;
        });
        fake.On(6, 0, [](void *, const uint32_t *) {
            LogNC("songTrack.Refresh");
            return 0u;
        });
        fake.On(8, 1, [](void *, const uint32_t *a) {
            LogNC("songTrack.SetSpacing(" + N(a[0]) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

// Global stand-in hooks for GZCOM and unreplaced external helpers.
struct ExternalState {
    FakeWWWObj *wwwObj = nullptr;
    FakeAudioEvent *audioEv = nullptr;
    FakeMusicMgr *musicMgr = nullptr;
    FakeSoundRenderer *sndRend = nullptr;
    FakeTip *selectedTip = nullptr;
    FakeBtnObj *clonedBtn = nullptr;
    FakeSongTrack *songTrack = nullptr;
    Fake *tipsGrid = nullptr;
    Fake *playlistDlg = nullptr;
    bool comWWWOk = false, comEventOk = true, haveMusic = true, haveSndRend = true;
};
ExternalState *gExt = nullptr;

struct ExternalScope {
    ExternalState *saved;
    explicit ExternalScope(ExternalState *s) : saved(gExt) { gExt = s; }
    ~ExternalScope() { gExt = saved; }
};

cIGZCOM *__cdecl StandGZCOM()
{
    static Fake comFake{"GZCOM"};
    static bool init = false;
    if (!init) {
        AddRefHandlers(comFake);
        comFake.On(3, 3, [](void *, const uint32_t *a) {
            LogNC("GZCOM.GetClass(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!gExt) {
                WriteOut(a[2], nullptr);
                return 0u;
            }
            if (a[0] == cIGZWWWSystem::kCLSID && a[1] == cIGZWWWSystem::kIID && gExt->comWWWOk && gExt->wwwObj) {
                WriteOut(a[2], gExt->wwwObj->get());
                LogNC(gExt->wwwObj->fake.obj.label + ".AddRef");
                return 1u;
            }
            if (a[0] == 0xcbc79579u && a[1] == cITSAudioEvent::kIid && gExt->comEventOk && gExt->audioEv) {
                WriteOut(a[2], gExt->audioEv->get());
                LogNC(gExt->audioEv->fake.obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        init = true;
    }
    return static_cast<cIGZCOM *>(comFake.get());
}

ScopedRef *__fastcall StandAcquireMusic(ScopedRef *out)
{
    out->mObject = (gExt && gExt->haveMusic && gExt->musicMgr) ? gExt->musicMgr->get() : nullptr;
    if (out->mObject) LogNC("musicMgr.AddRef");
    return out;
}

ScopedRef *__fastcall StandGetSndRend(ScopedRef *out)
{
    out->mObject = (gExt && gExt->haveSndRend && gExt->sndRend) ? gExt->sndRend->get() : nullptr;
    if (out->mObject) LogNC("sndRend.AddRef");
    return out;
}

void *__fastcall StandCtorWWW(void *mem)
{
    ::operator delete(mem);
    LogNC("orig.WWW.Ctor");
    // Returns object base such that +4 is cIGZWWWSystem*.
    return gExt && gExt->wwwObj ? static_cast<uint8_t *>(gExt->wwwObj->get()) - 4 : nullptr;
}

void *gHtmlFakePtr = nullptr;
void *__fastcall StandCtorHtmlActual(void *mem)
{
    ::operator delete(mem);
    LogNC("orig.HTML.Ctor");
    return gHtmlFakePtr ? static_cast<uint8_t *>(gHtmlFakePtr) - 0xf8 : nullptr;
}

cIGZUnknown *__fastcall StandCtorTipsGrid(void *mem, void *, ifaces::cIGZWinGen *)
{
    ::operator delete(mem);
    LogNC("orig.TipsGrid.Ctor");
    return gExt && gExt->tipsGrid ? static_cast<cIGZUnknown *>(gExt->tipsGrid->get()) : nullptr;
}

cITSGameTip *__fastcall StandGetSelectedTip(cTSWinProcGameTipsGrid *)
{
    return gExt && gExt->selectedTip ? static_cast<cITSGameTip *>(gExt->selectedTip->get()) : nullptr;
}

void __fastcall StandSetGridTipList(cTSWinProcGameTipsGrid *, void *, GameTipList *list, uint32_t refresh)
{
    LogNC("grid.SetTipList(n=" + N(static_cast<uint32_t>(list ? list->size() : 0)) + ",r=" + N(refresh & 0xffu) + ")");
}

void *__fastcall StandCtorSongTrack(void *mem)
{
    ::operator delete(mem);
    LogNC("SongTrack.Ctor");
    return gExt && gExt->songTrack ? static_cast<uint8_t *>(gExt->songTrack->get()) - 8 : nullptr;
}

bool __cdecl StandAttachWinProc(::cIGZWin *, uint32_t id, cIGZUnknown *)
{
    LogNC("win.AttachWinProc(" + Hex(id) + ")");
    return true;
}

void __cdecl StandCloneBtn(cIGZWinBtn *, uint32_t iid, void **out)
{
    LogNC("CloneControl(" + Hex(iid) + ")");
    if (gExt && gExt->clonedBtn) {
        *out = gExt->clonedBtn->get();
        LogNC(gExt->clonedBtn->fake.obj.label + ".AddRef");
    } else {
        *out = nullptr;
    }
}

cIGZUnknown *__fastcall StandCtorPlaylistDlg(void *mem)
{
    ::operator delete(mem);
    LogNC("PlaylistDlg.Ctor");
    return gExt && gExt->playlistDlg ? static_cast<cIGZUnknown *>(gExt->playlistDlg->get()) : nullptr;
}

uint32_t __fastcall StandShowPlaylistDlg(cIGZUnknown *)
{
    LogNC("PlaylistDlg.ShowModal");
    return 1u;
}

// Shared test world fixture for all 3 classes.
struct Opt2World {
    Cells cells;
    Fake framework{"framework"}, allocSvc{"allocSvc"}, commonImpl{"commonImpl"}, globals{"globals"},
        toolbar{"toolbar"}, simulator{"simulator"}, objTable{"objTable"};
    FakeSettings settings;
    FakePropMgr propMgr;
    FakeConfigMgr configMgr;
    FakeSoundMgr soundMgr;
    FakeMusicMgr musicMgr;
    FakeSoundRenderer sndRend;
    FakeMsgServer msgServer;
    FakeResMgr resMgr;
    FakeTipService tipSvc;
    FakeWWWObj wwwObj;
    FakeAudioEvent audioEv;
    FakeSongTrack songTrack;
    Fake tipsGrid{"tipsGrid"};
    Fake playlistDlg{"playlistDlg"};
    FakeWinObj playlistDlgWin{"playlistDlg.win"};

    bool haveSettings = true, haveSoundMgr = true, haveTipSvc = true;
    std::string proxyText;

    shape::StandIn gzcomStandIn{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn musicStandIn{0x2365be, &AcquireAudioMusicManager, &StandAcquireMusic};
    shape::StandIn sndRendStandIn{0x20db8e, &GetSoundRendererService, &StandGetSndRend};
    shape::CodePatch wwwPatch{0x9749b2, shape::CodeOf(&StandCtorWWW)};
    shape::CodePatch wwwPatchOurs{const_cast<uint8_t *>(&cGZWWWSystem_Constructor), shape::CodeOf(&StandCtorWWW)};
    shape::CodePatch htmlPatch{0x978bd1, shape::CodeOf(&StandCtorHtmlActual)};
    shape::CodePatch htmlPatchOurs{const_cast<uint8_t *>(&cGZWinHTML_Constructor), shape::CodeOf(&StandCtorHtmlActual)};
    shape::CodePatch tipsGridPatch{0x77bf7a, shape::CodeOf(&StandCtorTipsGrid)};
    shape::CodePatch tipsGridPatchOurs{const_cast<uint8_t *>(&cTSWinProcGameTipsGrid_Constructor),
                                       shape::CodeOf(&StandCtorTipsGrid)};
    shape::StandIn getSelTipPatch{0x77c143, &cTSWinProcGameTipsGrid::GetSelectedTip, &StandGetSelectedTip};
    shape::StandIn setTipListPatch{0x77c326, &cTSWinProcGameTipsGrid::SetTips, &StandSetGridTipList};
    shape::CodePatch songTrackPatch{0x779a94, shape::CodeOf(&StandCtorSongTrack)};
    shape::CodePatch songTrackPatchOurs{const_cast<uint8_t *>(&cTSWinProcSongTrack_Constructor),
                                        shape::CodeOf(&StandCtorSongTrack)};
    shape::StandIn attachWinPatch{0x741f4e, &AttachChildWinProc, &StandAttachWinProc};
    shape::StandIn cloneBtnPatch{0x742402, &CloneControl, &StandCloneBtn};
    shape::CodePatch dlgCtorPatch{0x77b254, shape::CodeOf(&StandCtorPlaylistDlg)};
    shape::CodePatch dlgCtorPatchOurs{const_cast<uint8_t *>(&cTSWinProcCustomPlaylistDialog_Constructor),
                                      shape::CodeOf(&StandCtorPlaylistDlg)};
    shape::StandIn dlgShowPatch{0x77ba97, &cTSWinProcCustomPlaylistDialog::Show, &StandShowPlaylistDlg};

    explicit Opt2World(difftest::Context &ctx) : cells(ctx)
    {
        AddRefHandlers(globals);
        AddRefHandlers(toolbar);
        AddRefHandlers(simulator);
        AddRefHandlers(objTable);
        AddRefHandlers(tipsGrid);
        AddRefHandlers(playlistDlg);

        playlistDlg.On(26, 1, [this](void *, const uint32_t *a) {
            WriteOut(a[0], playlistDlgWin.get());
            LogNC(playlistDlgWin.fake.obj.label + ".AddRef");
            return 1u;
        });

        framework.On(5, 3, [this](void *, const uint32_t *a) {
            void *svc = nullptr;
            if (a[0] == kSvcSettings && a[1] == kIidSettings && haveSettings) svc = settings.get();
            else if (a[0] == kSvcSettings && a[1] == kIidTesting) svc = propMgr.get();
            else if (a[0] == kSvcSoundMgr && a[1] == kIidSoundMgr && haveSoundMgr) svc = soundMgr.get();
            else if (a[0] == kSvcMusicMgr && a[1] == kIidMusicMgr) svc = musicMgr.get();
            else if (a[0] == kSvcMsgServer && a[1] == kIidMsgServer) svc = msgServer.get();
            WriteOut(a[2], svc);
            return svc ? 1u : 0u;
        });

        commonImpl.On(4, 5, [this](void *, const uint32_t *a) {
            if (a[0] == cTSWinProcOptionsPanelCredits::kOptionProxyServer) {
                reinterpret_cast<cIGZString *>(a[1])->FromChar(proxyText.c_str());
            }
            return 1u;
        });

        globals.On(3, 0, [this](void *, const uint32_t *) { return U(simulator.get()); });
        globals.On(21, 0, [this](void *, const uint32_t *) { return U(configMgr.get()); });
        globals.On(26, 0, [this](void *, const uint32_t *) { return U(objTable.get()); });
        simulator.On(16, 2, [](void *, const uint32_t *a) {
            LogNC("sim.SetGlobal(" + Hex(a[0]) + "," + N(a[1]) + ")");
            return 0u;
        });
        objTable.On(54, 5, [](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC("objTable.Broadcast(" + std::string(s ? s->ToChar() : "") + "," + Hex(a[1]) + "," + Hex(a[2]) + ")");
            return 0u;
        });
        toolbar.On(82, 5, [](void *, const uint32_t *a) {
            const auto *b = reinterpret_cast<const cIGZString *>(a[0]);
            const auto *t = reinterpret_cast<const cIGZString *>(a[1]);
            LogNC("toolbar.ShowDialog(" + std::string(b ? b->ToChar() : "") + "," + std::string(t ? t->ToChar() : "") +
                  ")");
            return 1u;
        });

        allocSvc.On(3, 1, [](void *, const uint32_t *a) {
            LogNC("allocSvc.Alloc(" + N(a[0]) + ")");
            return U(::operator new(a[0]));
        });
        allocSvc.On(4, 1, [](void *, const uint32_t *a) {
            ::operator delete(reinterpret_cast<void *>(a[0]));
            return 0u;
        });

        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellAllocSvc, allocSvc.get());
        cells.Set(kCellAllocGuard, 1u);
        cells.Set(kCellCommonImpl, commonImpl.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellToolbar, toolbar.get());
        cells.Set(kCellMsgServerA, msgServer.get());
        cells.Set(kCellMsgServerB, msgServer.get());
        cells.Set(kCellResMgr, resMgr.get());
        cells.Set(kCellGameTipSvc, tipSvc.get());
        cells.Set(kCellOptionMask, 0x00001007u);

        auto setKeyPair = [&](uint32_t rva, const char *name) {
            cells.Set(rva, StringKeyParser::Crc24(name, false) | 0xff000000u);
            cells.Set(rva + 4, StringKeyParser::Crc32(name, true));
        };
        setKeyPair(kCellKeyBuild, "build");
        setKeyPair(kCellKeyBuy, "buy");
        setKeyPair(kCellKeyNhood, "nhood");
        setKeyPair(kCellKeyCas, "cas");
    }
};

// Helpers for 4-way populated ctor/dtor lifetime and deleting destructor parity.
template <class T, uint32_t CtorRva, uint32_t DtorRva, class PopulateFn>
void Run4WayLifetime(difftest::Context &ctx, const char *name, PopulateFn &&populate)
{
    using CtorFn = T *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(CtorRva);
    auto origDtor = ctx.Original<DtorFn>(DtorRva);

    std::vector<std::string> logs[4];
    for (int mode = 0; mode < 4; ++mode) {
        const bool origC = (mode & 1) == 0;
        const bool origD = (mode & 2) == 0;
        gLog.clear();
        difftest::AllocationCounter allocs;
        {
            alignas(T) uint8_t buf[sizeof(T)];
            std::memset(buf, 0xa5, sizeof buf);
            T *obj = origC ? origCtor(buf) : new (buf) T();
            populate(obj);
            if (origD) origDtor(obj);
            else obj->~T();
        }
        CheckEq(ctx, name, static_cast<uint32_t>(allocs.Blocks()), 0u);
        logs[mode] = gLog;
    }
    SameLogs(ctx, name, logs[0], logs[1]);
    SameLogs(ctx, name, logs[0], logs[2]);
    SameLogs(ctx, name, logs[0], logs[3]);
}

template <class T, uint32_t CtorRva, uint32_t DelDtorRva, class AdapterFn, class PopulateFn>
void RunDeletingDtorCheck(difftest::Context &ctx, const char *name, AdapterFn &&adapter, PopulateFn &&populate)
{
    using CtorFn = T *(__thiscall *)(void *);
    using DelDtorFn = T *(__thiscall *)(void *, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(CtorRva);
    auto origDelDtor = ctx.Original<DelDtorFn>(DelDtorRva);

    shape::DeleteRecorder deletes;
    for (uint32_t flags : {0u, 1u}) {
        std::vector<std::string> logs[4];
        for (int mode = 0; mode < 4; ++mode) {
            const bool origC = (mode & 1) == 0;
            const bool origD = (mode & 2) == 0;
            gLog.clear();
            difftest::AllocationCounter allocs;
            void *mem = ::operator new(sizeof(T));
            T *obj = origC ? origCtor(mem) : new (mem) T();
            populate(obj);
            deletes.Begin();
            T *ret = origD ? origDelDtor(obj, flags) : adapter(obj, nullptr, flags);
            deletes.End();
            CheckEq(ctx, name, U(ret), U(mem));
            const bool freedSelf = deletes.Deleted(mem);
            CheckEqBool(ctx, name, freedSelf, (flags & 1u) != 0);
            if ((flags & 1u) != 0) {
                bool sizeOk = false;
                for (int i = 0; i < deletes.Count(); ++i) {
                    if (deletes.At(i).block == mem) {
                        sizeOk = (deletes.At(i).size == sizeof(T) || deletes.At(i).size == 0);
                    }
                }
                CheckEqBool(ctx, name, sizeOk, true);
            }
            deletes.Release();
            if ((flags & 1u) == 0) ::operator delete(mem, sizeof(T));
            CheckEq(ctx, name, static_cast<uint32_t>(allocs.Blocks()), 0u);
            logs[mode] = gLog;
        }
        SameLogs(ctx, name, logs[0], logs[1]);
        SameLogs(ctx, name, logs[0], logs[2]);
        SameLogs(ctx, name, logs[0], logs[3]);
    }
    // Also verify vtable slot 5 dispatch (flags=1).
    std::vector<std::string> origVtLog, oursVtLog;
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        difftest::AllocationCounter allocs;
        void *mem = ::operator new(sizeof(T));
        T *obj = side == 0 ? origCtor(mem) : new (mem) T();
        populate(obj);
        deletes.Begin();
        T *ret = CallSlot<T *>(obj, 5, 1u);
        deletes.End();
        CheckEq(ctx, name, U(ret), U(mem));
        CheckEqBool(ctx, name, deletes.Deleted(mem), true);
        deletes.Release();
        CheckEq(ctx, name, static_cast<uint32_t>(allocs.Blocks()), 0u);
        (side == 0 ? origVtLog : oursVtLog) = gLog;
    }
    SameLogs(ctx, name, origVtLog, oursVtLog);
}

// Shared QueryInterface parity across all 4 faces (+0, +8, +12, +40) + direct adapter.
template <class T, uint32_t CtorRva, uint32_t DtorRva, uint32_t QIRva, class AdapterFn>
void RunQICheck(difftest::Context &ctx, const char *name, uint32_t panelIid, AdapterFn &&adapter)
{
    using CtorFn = T *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    auto origCtor = ctx.Original<CtorFn>(CtorRva);
    auto origDtor = ctx.Original<DtorFn>(DtorRva);
    auto origQI = ctx.Original<QIFn>(QIRva);

    alignas(T) uint8_t origBuf[sizeof(T)], oursBuf[sizeof(T)];
    T *origObj = origCtor(origBuf);
    T *oursObj = new (oursBuf) T();

    const uint32_t iids[] = {panelIid, cITSWinProcOptionsSubPanel::kIID, cIGZWinProc::kIid, 0x452294aau,
                             0x12345678u};
    const size_t offsets[] = {0, 8, 12, 40};

    for (size_t off : offsets) {
        void *origFace = reinterpret_cast<uint8_t *>(origObj) + off;
        void *oursFace = reinterpret_cast<uint8_t *>(oursObj) + off;
        for (uint32_t iid : iids) {
            void *op = reinterpret_cast<void *>(0xdeadbeefu);
            void *np = reinterpret_cast<void *>(0xdeadbeefu);
            const bool orv = CallSlot<bool>(origFace, 0, iid, &op);
            const bool nrv = CallSlot<bool>(oursFace, 0, iid, &np);
            CheckEqBool(ctx, name, orv, nrv);
            if (orv) {
                CheckEq(ctx, name, static_cast<uint32_t>(reinterpret_cast<uint8_t *>(op) - origBuf),
                        static_cast<uint32_t>(reinterpret_cast<uint8_t *>(np) - oursBuf));
            }
        }
        void *nullOut = nullptr;
        CheckEqBool(ctx, name, CallSlot<bool>(origFace, 0, panelIid, &nullOut) == true,
                    CallSlot<bool>(oursFace, 0, panelIid, &nullOut) == true);
        CheckEqBool(ctx, name, CallSlot<bool>(origFace, 0, panelIid, static_cast<void **>(nullptr)),
                    CallSlot<bool>(oursFace, 0, panelIid, static_cast<void **>(nullptr)));
    }
    CheckEq(ctx, name, ReadU32(origObj, 4), ReadU32(oursObj, 4));

    // Direct adapter check.
    void *op = nullptr, *np = nullptr;
    CheckEqBool(ctx, name, origQI(origObj, panelIid, &op), adapter(oursObj, nullptr, panelIid, &np));
    CheckEq(ctx, name, static_cast<uint32_t>(reinterpret_cast<uint8_t *>(op) - origBuf),
            static_cast<uint32_t>(reinterpret_cast<uint8_t *>(np) - oursBuf));

    origDtor(origObj);
    oursObj->~T();
}

// ============================================================================
// 1. cTSWinProcOptionsPanelCredits
// ============================================================================

DIFF_TEST(ui_win_proc_options_b_credits, 0x6532a4)
{
    GameHeapScope heap;
    StopwatchScope sw(ctx);
    Opt2World w(ctx);
    ExternalState ext;
    ext.wwwObj = &w.wwwObj;
    ext.audioEv = &w.audioEv;
    ext.musicMgr = &w.musicMgr;
    ext.sndRend = &w.sndRend;
    ExternalScope extScope(&ext);

    using Self = cTSWinProcOptionsPanelCredits;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(kRvaCredCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaCredDtor);

    // 1. 4-way populated ctor/dtor lifetime.
    FakeWinObj popWin("cred.win");
    FakeHtmlObj popHtml("cred.html");
    FakeScrollbarObj popSb("cred.sb");
    auto populate = [&](Self *obj) {
        obj->mWindow = static_cast<ifaces::cIGZWin *>(popWin.get());
        obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(popWin.get());
        obj->mHtmlView = static_cast<cIGZWinHTML *>(popHtml.get());
        obj->mScrollbar = static_cast<cIGZWinScrollbar2 *>(popSb.get());
        obj->mMessageIds.insert(0x1111u);
        obj->mMessageIds.insert(0x2222u);
    };
    Run4WayLifetime<Self, kRvaCredCtor, kRvaCredDtor>(ctx, "cred.4way", populate);
    RunDeletingDtorCheck<Self, kRvaCredCtor, kRvaCredDelDtor>(ctx, "cred.deldtor",
                                                              &cTSWinProcOptionsPanelCreditsAdapters::DeletingDestructor,
                                                              populate);

    // 2. Create() factory returns +0x28 face; QI back & Release frees cleanly.
    {
        using CreateFn = cITSWinProcOptionsPanelCredits *(__cdecl *)();
        auto origCreate = ctx.Original<CreateFn>(kRvaCredCreate);
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter allocs;
            cITSWinProcOptionsPanelCredits *face = side == 0 ? origCreate() : Self::Create();
            void *primary = nullptr;
            CheckEqBool(ctx, "cred.create.qi",
                        CallSlot<bool>(face, 0, cIGZWinProc::kIid, &primary), true);
            CheckEq(ctx, "cred.create.offset",
                    static_cast<uint32_t>(reinterpret_cast<uint8_t *>(face) - static_cast<uint8_t *>(primary)), 0x28u);
            CallSlot<uint32_t>(primary, 2);
            CheckEq(ctx, "cred.create.leaks", static_cast<uint32_t>(allocs.Blocks()), 0u);
        }
    }

    // 3. QueryInterface parity across all 4 faces.
    RunQICheck<Self, kRvaCredCtor, kRvaCredDtor, kRvaCredQI>(ctx, "cred.qi", cITSWinProcOptionsPanelCredits::kIID,
                                                             &cTSWinProcOptionsPanelCreditsAdapters::QueryInterface);

    // 4. Functional parity via vtable and adapters.
    w.resMgr.PutStr(0x100c, 1, "EP:$0!");
    w.resMgr.PutStr(0x100c, 2, "Pets");
    w.resMgr.PutStr(0x1001, 1, "EP1");
    w.resMgr.PutStr(1, 1, "Base:$0/$99");
    w.resMgr.PutStr(2, 1, "Team");
    w.proxyText = "proxy:8080";

    auto runBoth = [&](const char *tag, auto &&fn) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            fn(side, obj);
            if (side == 0) origDtor(obj);
            else obj->~cTSWinProcOptionsPanelCredits();
            logs[side] = gLog;
        }
        SameLogs(ctx, tag, logs[0], logs[1]);
    };

    // AppendFormattedCreditsLine: plain, $0, $12, trailing $, empty, heap string (>15 bytes).
    runBoth("cred.fmt", [&](int side, Self *obj) {
        auto origFmt = ctx.Original<void(__thiscall *)(Self *, cRZString *, const cRZString *, uint32_t, uint32_t)>(
            kRvaCredFmtLine);
        const char *inputs[] = {"plain", "EP:$0!", "X:$12:end", "no$digits", "$", "long-prefix-for-heap-string-$0!"};
        for (const char *text : inputs) {
            cRZString out, in(text);
            if (side == 0) origFmt(obj, &out, &in, 0x7fe10cb9u, 0x100cu);
            else obj->AppendFormattedCreditsLine(&out, &in, 0x7fe10cb9u, 0x100cu);
            LogNC(std::string("fmt=") + out.ToChar());
        }
    });

    // DoWinProcMessage (scrollbar vs passthrough).
    {
        FakeWinObj win("cw");
        FakeHtmlObj html("ch");
        runBoth("cred.domsg", [&](int side, Self *obj) {
            html.scrollY = 0;
            obj->mHtmlView = static_cast<cIGZWinHTML *>(html.get());
            WindowMessage m1{Self::kMsgScrollbarValueChanged, 0, 0, 123};
            WindowMessage m2{0x9999u, 0, 0, 0};
            const bool r1 = CallSlot<bool>(obj, 3, static_cast<ifaces::cIGZWin *>(win.get()), &m1);
            const bool r2 = CallSlot<bool>(obj, 3, static_cast<ifaces::cIGZWin *>(win.get()), &m2);
            LogNC("domsg=" + N(uint32_t(r1)) + "," + N(uint32_t(r2)) + ",y=" + N(html.scrollY));
            (void)side;
        });
    }

    // StartCreditsMusic / StopCreditsMusic / SetShown / folded Update (0x140fe0).
    runBoth("cred.music", [&](int, Self *obj) {
        ext.haveMusic = false;
        CallSlot<void>(obj, 25); // null music
        ext.haveMusic = true;
        ext.comEventOk = false;
        CallSlot<void>(obj, 25); // null event
        ext.comEventOk = true;
        CallSlot<void>(obj, 25); // start OK
        CallSlot<void>(obj, 25); // already playing (no-op)
        void *subFace = reinterpret_cast<uint8_t *>(obj) + 8;
        CallSlot<void>(subFace, 3); // folded Update 0x140fe0 (must be no-op)
        CallSlot<void>(subFace, 4, true);
        CallSlot<void>(subFace, 4, false);
        CallSlot<void>(obj, 26); // already stopped (no-op)
        LogNC("playing=" + N(uint32_t(obj->mMusicPlaying)));
    });

    // OnGenMessage5 (with/without container, with/without GZCOM WWW, with/without scrollbar) + OnGenMessage6.
    for (int cfg = 0; cfg < 4; ++cfg) {
        FakeWinObj panel("panel"), container("container"), parent("parent");
        FakeHtmlObj html("html");
        FakeScrollbarObj sb("sb");
        container.parent = &parent;
        html.win.parent = &parent;
        if ((cfg & 1) == 0) panel.children[Self::kChildHtmlContainer] = &container;
        if ((cfg & 2) == 0) panel.ifaces[{Self::kChildScrollbar, cIGZWinScrollbar2::kIID}] = &sb.fake;
        runBoth("cred.msg5_6", [&](int, Self *obj) {
            html.scrollX = 0;
            html.scrollY = 0;
            sb.value = 0;
            gHtmlFakePtr = html.get();
            ext.comWWWOk = (cfg == 2);
            WindowMessage msg{};
            CallSlot<bool>(obj, 6, static_cast<ifaces::cIGZWin *>(panel.get()), &msg);
            CallSlot<bool>(obj, 7, static_cast<ifaces::cIGZWin *>(panel.get()), &msg);
            gHtmlFakePtr = nullptr;
        });
    }

    // OnTick (all branches of pause/scroll timers and scrollbar present/null).
    {
        FakeHtmlObj html("html");
        FakeScrollbarObj sb("sb");
        runBoth("cred.tick", [&](int, Self *obj) {
            html.scrollX = 0;
            html.scrollY = 0;
            sb.value = 0;
            obj->mHtmlView = static_cast<cIGZWinHTML *>(html.get());
            obj->mScrollbar = static_cast<cIGZWinScrollbar2 *>(sb.get());

            // Branch 1: scrollTimer stopped, pauseTimer running <= 3000.
            gFakeCounter = 1000;
            obj->mPauseTimer.Restart();
            obj->mScrollTimer.Stop();
            html.scrollY = 40;
            obj->mScrollPos = 0;
            CallSlot<bool>(obj, 24, nullptr);
            LogNC("t1.pos=" + N(obj->mScrollPos));

            // Branch 2: pauseTimer > 3000 -> starts scrollTimer.
            gFakeCounter = 5000;
            CallSlot<bool>(obj, 24, nullptr);
            LogNC("t2.run=" + N(uint32_t(obj->mScrollTimer.IsRunning())));

            // Branch 3: scrollTimer running, scrollY == mScrollPos -> advances by elapsed * 40 / 1000.
            gFakeCounter = 5500;
            CallSlot<bool>(obj, 24, nullptr);
            LogNC("t3.pos=" + N(obj->mScrollPos));

            // Branch 4: scrollTimer running, scrollY != mScrollPos -> resets pauseTimer, stops scrollTimer.
            html.scrollY = 99;
            obj->mScrollbar = nullptr;
            CallSlot<bool>(obj, 24, nullptr);
            LogNC("t4.pauseRun=" + N(uint32_t(obj->mPauseTimer.IsRunning())) + ",pos=" + N(obj->mScrollPos));
        });
    }

    // Direct adapter check for folded Update no-op parity with original 0x140fe0.
    {
        auto origNoop = ctx.Original<void(__thiscall *)(void *)>(kRvaFoldedNoop);
        alignas(Self) uint8_t buf[sizeof(Self)];
        Self *obj = new (buf) Self();
        gLog.clear();
        origNoop(reinterpret_cast<uint8_t *>(obj) + 8);
        std::vector<std::string> olog = gLog;
        gLog.clear();
        obj->Update();
        SameLogs(ctx, "cred.folded_update", olog, gLog);
        obj->~cTSWinProcOptionsPanelCredits();
    }
}

// ============================================================================
// 2. cTSWinProcOptionsPanelGameTips
// ============================================================================

DIFF_TEST(ui_win_proc_options_b_gametips, 0x654716)
{
    GameHeapScope heap;
    Opt2World w(ctx);
    ExternalState ext;
    ext.tipsGrid = &w.tipsGrid;
    ExternalScope extScope(&ext);

    using Self = cTSWinProcOptionsPanelGameTips;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(kRvaTipsCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaTipsDtor);

    // 1. 4-way populated ctor/dtor lifetime (CRT map + GZServiceAllocator vectors!).
    FakeBitmapObj popImg("tips.img");
    FakeWinObj popTitle("tips.title");
    FakeTextEditObj popBody("tips.body");
    FakeTip tipA("tipA", 0, 20, 0x111, "TitleA", "BodyA");
    FakeTip tipB("tipB", 0, 10, 0x222, "TitleB", "BodyB");
    FakeTip tipC("tipC", 1, 5, 0x333, "TitleC", "BodyC");
    w.tipSvc.allTips = {&tipA, &tipB, &tipC};
    auto populate = [&](Self *obj) {
        obj->mWindow = static_cast<ifaces::cIGZWin *>(popTitle.get());
        obj->mTipImage = static_cast<cIGZWinBitmap *>(popImg.get());
        obj->mTipTitle = static_cast<ifaces::cIGZWin *>(popTitle.get());
        obj->mTipBody = static_cast<cIGZWinTextEdit *>(popBody.get());
        obj->mTipsGrid = static_cast<cTSWinProcGameTipsGrid *>(w.tipsGrid.get());
        obj->mTipService = static_cast<cITSGameTipService *>(w.tipSvc.get());
        obj->mTipsByCategory[0].emplace_back(static_cast<cITSGameTip *>(tipA.get()));
        obj->mTipsByCategory[0].emplace_back(static_cast<cITSGameTip *>(tipB.get()));
        obj->mTipsByCategory[1].emplace_back(static_cast<cITSGameTip *>(tipC.get()));
        obj->mMessageIds.insert(0x3333u);
    };
    Run4WayLifetime<Self, kRvaTipsCtor, kRvaTipsDtor>(ctx, "tips.4way", populate);
    RunDeletingDtorCheck<Self, kRvaTipsCtor, kRvaTipsDelDtor>(
        ctx, "tips.deldtor", &cTSWinProcOptionsPanelGameTipsAdapters::DeletingDestructor, populate);

    // 2. Create() factory.
    {
        using CreateFn = cITSWinProcOptionsPanelGameTips *(__cdecl *)();
        auto origCreate = ctx.Original<CreateFn>(kRvaTipsCreate);
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter allocs;
            cITSWinProcOptionsPanelGameTips *face = side == 0 ? origCreate() : Self::Create();
            void *primary = nullptr;
            CheckEqBool(ctx, "tips.create.qi", CallSlot<bool>(face, 0, cIGZWinProc::kIid, &primary), true);
            CheckEq(ctx, "tips.create.offset",
                    static_cast<uint32_t>(reinterpret_cast<uint8_t *>(face) - static_cast<uint8_t *>(primary)), 0x28u);
            CallSlot<uint32_t>(primary, 2);
            CheckEq(ctx, "tips.create.leaks", static_cast<uint32_t>(allocs.Blocks()), 0u);
        }
    }

    // 3. QueryInterface parity.
    RunQICheck<Self, kRvaTipsCtor, kRvaTipsDtor, kRvaTipsQI>(ctx, "tips.qi", cITSWinProcOptionsPanelGameTips::kIID,
                                                             &cTSWinProcOptionsPanelGameTipsAdapters::QueryInterface);

    w.resMgr.PutStr(0xcb, 1, "ResetTitle");
    w.resMgr.PutStr(0xcb, 2, "ResetBody");
    Fake resImg("resImg");
    AddRefHandlers(resImg);
    w.resMgr.images[0x111] = &resImg;

    auto runBoth = [&](const char *tag, auto &&fn) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            fn(side, obj);
            if (side == 0) origDtor(obj);
            else obj->~cTSWinProcOptionsPanelGameTips();
            logs[side] = gLog;
        }
        SameLogs(ctx, tag, logs[0], logs[1]);
    };

    // ResetGameTips (0x654b14).
    runBoth("tips.reset", [&](int side, Self *) {
        auto origReset = ctx.Original<void(__cdecl *)()>(kRvaTipsReset);
        if (side == 0) origReset();
        else Self::ResetGameTips();
    });

    // OnGenMessage5 / OnGenMessage6 / Update / LoadTips / RefreshSelectedTip / OnCommand / DoWinProcMessage.
    {
        FakeWinObj panel("tp"), tab0("tab0"), tab1("tab1"), title("title"), gridWin("gridWin");
        FakeBtnObj tabBtn0("tabBtn0"), tabBtn1("tabBtn1");
        FakeBitmapObj img("img");
        FakeTextEditObj body("body");
        panel.ifaces[{0xe000u, Self::kIidGZWin}] = &tab0.fake;
        panel.ifaces[{0xe001u, Self::kIidGZWin}] = &tab1.fake;
        panel.ifaces[{0xe000u, cIGZWinBtn::kIID}] = &tabBtn0.fake;
        panel.ifaces[{0xe001u, cIGZWinBtn::kIID}] = &tabBtn1.fake;
        panel.ifaces[{Self::kChildTipImage, cIGZWinBitmap::kIID}] = &img.fake;
        panel.ifaces[{Self::kChildTipTitle, Self::kIidGZWin}] = &title.fake;
        panel.ifaces[{Self::kChildTipBody, cIGZWinTextEdit::kIID}] = &body.fake;
        panel.ifaces[{Self::kChildTipsGrid, Self::kIidGZWinGen}] = &gridWin.fake;
        panel.children[0xe000u] = &tab0;
        panel.children[0xe001u] = &tab1;
        auto isTipRefLog = [](const std::string &s) {
            return (s.rfind("tipA.", 0) == 0 || s.rfind("tipB.", 0) == 0 || s.rfind("tipC.", 0) == 0);
        };
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            tab0.flags = 0;
            tab1.flags = 0;
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            WindowMessage msg{};
            CheckEqBool(ctx, "tips.msg5.ok", CallSlot<bool>(obj, 6, static_cast<ifaces::cIGZWin *>(panel.get()), &msg),
                        true);
            LogNC("sel=" + N(obj->mSelectedCategory) + ",mask=" + Hex(obj->mAvailableCategoriesMask));

            // Update loads tips (null service first, then valid service).
            w.cells.Set(kCellGameTipSvc, static_cast<void *>(nullptr));
            CallSlot<void>(reinterpret_cast<uint8_t *>(obj) + 8, 3);
            w.cells.Set(kCellGameTipSvc, w.tipSvc.get());
            CallSlot<void>(reinterpret_cast<uint8_t *>(obj) + 8, 3);
            // Verify sorted order inside mTipsByCategory directly (MSVC 7.1 vs 14.40 std::sort swaps differ).
            if (obj->mTipsByCategory[0].size() == 2) {
                LogNC("cat0=" + N(obj->mTipsByCategory[0][0]->GetId()) + "," +
                      N(obj->mTipsByCategory[0][1]->GetId()));
            } else {
                ctx.Fail("tips.flow: expected 2 tips in cat0, got %zu", obj->mTipsByCategory[0].size());
            }
            if (obj->mTipsByCategory[1].size() == 1) {
                LogNC("cat1=" + N(obj->mTipsByCategory[1][0]->GetId()));
            } else {
                ctx.Fail("tips.flow: expected 1 tip in cat1, got %zu", obj->mTipsByCategory[1].size());
            }
            // Second Update sees IsTipsLoaded == true.
            CallSlot<void>(reinterpret_cast<uint8_t *>(obj) + 8, 3);

            // IsCategoryAvailable boundary checks (0, 1, 5, 31, 32).
            auto origAvail = ctx.Original<bool(__thiscall *)(Self *, uint32_t)>(kRvaTipsCatAvail);
            const uint32_t savedMask = obj->mAvailableCategoriesMask;
            obj->mAvailableCategoriesMask |= (1u << 31);
            for (uint32_t c : {0u, 1u, 5u, 31u, 32u}) {
                const bool a = (side == 0) ? origAvail(obj, c) : obj->IsCategoryAvailable(c);
                LogNC("avail(" + N(c) + ")=" + N(uint32_t(a)));
            }
            obj->mAvailableCategoriesMask = savedMask;

            // DoWinProcMessage (selection changed + passthrough).
            ext.selectedTip = &tipA;
            WindowMessage selMsg{Self::kMsgTipSelectionChanged, 0, 0, 0};
            WindowMessage otherMsg{0x4444u, 0, 0, 0};
            const bool rSel = CallSlot<bool>(obj, 3, static_cast<ifaces::cIGZWin *>(panel.get()), &selMsg);
            const bool rOther = CallSlot<bool>(obj, 3, static_cast<ifaces::cIGZWin *>(panel.get()), &otherMsg);
            LogNC("domsg=" + N(uint32_t(rSel)) + "," + N(uint32_t(rOther)));

            // OnCommand (same tab, different tab, invalid tab, reset, non-click).
            WindowMessage c1{0, Self::kCommandButtonClick, 0xe000u, 0};
            WindowMessage c2{0, Self::kCommandButtonClick, 0xe001u, 0};
            WindowMessage c3{0, Self::kCommandButtonClick, 0xe01fu, 0};
            WindowMessage c4{0, Self::kCommandButtonClick, Self::kBtnResetGameTips, 0};
            WindowMessage c5{0, 0x1234u, 0, 0};
            for (WindowMessage *cm : {&c1, &c2, &c3, &c4, &c5}) {
                const bool r = CallSlot<bool>(obj, 13, static_cast<ifaces::cIGZWin *>(panel.get()), cm);
                LogNC("cmd=" + N(uint32_t(r)));
            }

            // OnGenMessage6 clears map and tip service.
            CallSlot<bool>(obj, 7, static_cast<ifaces::cIGZWin *>(panel.get()), &msg);
            LogNC("after6.map=" + N(uint32_t(obj->mTipsByCategory.size())) +
                  ",svc=" + N(uint32_t(obj->mTipService.Get() != nullptr)));
            ext.selectedTip = nullptr;
            if (side == 0) origDtor(obj);
            else obj->~cTSWinProcOptionsPanelGameTips();

            // Check tip refcount balance and strip std::sort internal AddRef/Release ordering noise.
            int32_t bal = 0;
            for (const std::string &s : gLog) {
                if (isTipRefLog(s)) {
                    if (s.find(".AddRef") != std::string::npos) ++bal;
                    else if (s.find(".Release") != std::string::npos) --bal;
                } else {
                    logs[side].push_back(s);
                }
            }
            CheckEq(ctx, "tips.flow.tip_ref_bal", static_cast<uint32_t>(bal), 0u);
        }
        SameLogs(ctx, "tips.flow", logs[0], logs[1]);
    }

    // Direct adapter spot-checks for private helpers.
    {
        FakeWinObj hPanel("hp"), hTab0("ht0"), hTab1("ht1");
        FakeBtnObj hBtn0("hBtn0"), hBtn1("hBtn1");
        hPanel.children[0xe000u] = &hTab0;
        hPanel.children[0xe001u] = &hTab1;
        hPanel.ifaces[{0xe000u, cIGZWinBtn::kIID}] = &hBtn0.fake;
        hPanel.ifaces[{0xe001u, cIGZWinBtn::kIID}] = &hBtn1.fake;
        std::vector<std::string> logs[2];
        auto isTipRefLog = [](const std::string &s) {
            return (s.rfind("tipA.", 0) == 0 || s.rfind("tipB.", 0) == 0 || s.rfind("tipC.", 0) == 0);
        };
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            hTab0.flags = 0;
            hTab1.flags = 0;
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            obj->mWindow = static_cast<ifaces::cIGZWin *>(hPanel.get());

            auto origLoaded = ctx.Original<bool(__thiscall *)(Self *)>(kRvaTipsLoaded);
            auto origClick = ctx.Original<bool(__thiscall *)(Self *, uint32_t)>(kRvaTipsBtnClick);
            auto origSel = ctx.Original<void(__thiscall *)(Self *, uint32_t)>(kRvaTipsSelectCat);
            auto origLoad = ctx.Original<void(__thiscall *)(Self *)>(kRvaTipsLoad);
            auto origBtns = ctx.Original<void(__thiscall *)(Self *)>(kRvaTipsUpdBtns);
            auto origApply = ctx.Original<void(__thiscall *)(Self *)>(kRvaTipsApplyCat);
            auto origRefresh = ctx.Original<void(__thiscall *)(Self *)>(kRvaTipsRefresh);

            LogNC("loaded=" + N(uint32_t(side == 0 ? origLoaded(obj) : obj->IsTipsLoaded())));
            obj->mAvailableCategoriesMask = 0x3u;
            if (side == 0) origLoad(obj);
            else obj->LoadTips();
            LogNC("loaded2=" + N(uint32_t(side == 0 ? origLoaded(obj) : obj->IsTipsLoaded())));
            if (side == 0) {
                origClick(obj, 0xe005u);
                origSel(obj, 1u);
                origBtns(obj);
                origApply(obj);
                origRefresh(obj);
            } else {
                obj->HandleButtonClick(0xe005u);
                obj->SelectCategory(1u);
                obj->UpdateCategoryButtons();
                obj->ApplySelectedCategory();
                obj->RefreshSelectedTip();
            }
            if (side == 0) origDtor(obj);
            else obj->~cTSWinProcOptionsPanelGameTips();

            int32_t bal = 0;
            for (const std::string &s : gLog) {
                if (isTipRefLog(s)) {
                    if (s.find(".AddRef") != std::string::npos) ++bal;
                    else if (s.find(".Release") != std::string::npos) --bal;
                } else {
                    logs[side].push_back(s);
                }
            }
            CheckEq(ctx, "tips.helpers.tip_ref_bal", static_cast<uint32_t>(bal), 0u);
        }
        SameLogs(ctx, "tips.helpers", logs[0], logs[1]);
    }
}

// ============================================================================
// 3. cTSWinProcOptionsPanelSound
// ============================================================================

DIFF_TEST(ui_win_proc_options_b_sound, 0x64e05e)
{
    GameHeapScope heap;
    Opt2World w(ctx);
    ExternalState ext;
    ext.audioEv = &w.audioEv;
    ext.musicMgr = &w.musicMgr;
    ext.sndRend = &w.sndRend;
    ext.songTrack = &w.songTrack;
    ext.playlistDlg = &w.playlistDlg;
    ExternalScope extScope(&ext);

    using Self = cTSWinProcOptionsPanelSound;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(kRvaSndCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaSndDtor);

    // 1. 4-way populated ctor/dtor lifetime populating ALL 28 counted slots (+0x2c..+0x98) + unordered_map (+0xb0).
    Fake slotFakes[28] = {
        Fake{"s2c"}, Fake{"s30"}, Fake{"s34"}, Fake{"s38"}, Fake{"s3c"}, Fake{"s40"}, Fake{"s44"},
        Fake{"s48"}, Fake{"s4c"}, Fake{"s50"}, Fake{"s54"}, Fake{"s58"}, Fake{"s5c"}, Fake{"s60"},
        Fake{"s64"}, Fake{"s68"}, Fake{"s6c"}, Fake{"s70"}, Fake{"s74"}, Fake{"s78"}, Fake{"s7c"},
        Fake{"s80"}, Fake{"s84"}, Fake{"s88"}, Fake{"s8c"}, Fake{"s90"}, Fake{"s94"}, Fake{"s98"},
    };
    for (Fake &f : slotFakes) AddRefHandlers(f);
    auto populate = [&](Self *obj) {
        obj->mUnidentified2c = static_cast<cIGZUnknown *>(slotFakes[0].get());
        obj->mUnidentified30 = static_cast<cIGZUnknown *>(slotFakes[1].get());
        obj->mUnidentified34 = static_cast<cIGZUnknown *>(slotFakes[2].get());
        obj->mUnidentified38 = static_cast<cIGZUnknown *>(slotFakes[3].get());
        obj->mUnidentified3c = static_cast<cIGZUnknown *>(slotFakes[4].get());
        obj->mUnidentified40 = static_cast<cIGZUnknown *>(slotFakes[5].get());
        obj->mSongTrack = static_cast<cITSWinProcSongTrack *>(slotFakes[6].get());
        obj->mUnidentified48 = static_cast<cIGZUnknown *>(slotFakes[7].get());
        obj->mBtnStationHeader = static_cast<cIGZWinBtn *>(slotFakes[8].get());
        obj->mBtnMuteVox = static_cast<cIGZWinBtn *>(slotFakes[9].get());
        obj->mBtnMuteFX = static_cast<cIGZWinBtn *>(slotFakes[10].get());
        obj->mBtnMuteAmbience = static_cast<cIGZWinBtn *>(slotFakes[11].get());
        obj->mBtnMuteMusic = static_cast<cIGZWinBtn *>(slotFakes[12].get());
        obj->mBtnStationTemplate = static_cast<cIGZWinBtn *>(slotFakes[13].get());
        obj->mBmpSpeakerIcon = static_cast<cIGZWinBitmap *>(slotFakes[14].get());
        obj->mBmpMusicIcon = static_cast<cIGZWinBitmap *>(slotFakes[15].get());
        obj->mSliderVox = static_cast<cIGZWinScrollbar2 *>(slotFakes[16].get());
        obj->mSliderMusic = static_cast<cIGZWinScrollbar2 *>(slotFakes[17].get());
        obj->mSliderFX = static_cast<cIGZWinScrollbar2 *>(slotFakes[18].get());
        obj->mSliderAmbience = static_cast<cIGZWinScrollbar2 *>(slotFakes[19].get());
        obj->mSliderQuality = static_cast<cIGZWinScrollbar2 *>(slotFakes[20].get());
        obj->mBtnStereo = static_cast<cIGZWinBtn *>(slotFakes[21].get());
        obj->mBtn40 = static_cast<cIGZWinBtn *>(slotFakes[22].get());
        obj->mBtn51 = static_cast<cIGZWinBtn *>(slotFakes[23].get());
        obj->mBtnScrollDown = static_cast<cIGZWinBtn *>(slotFakes[24].get());
        obj->mBtnScrollUp = static_cast<cIGZWinBtn *>(slotFakes[25].get());
        obj->mBtnPlaylistA = static_cast<cIGZWinBtn *>(slotFakes[26].get());
        obj->mBtnPlaylistB = static_cast<cIGZWinBtn *>(slotFakes[27].get());
        obj->mStationIndexToKey[0] = 0x1111222233334444ull;
        obj->mStationIndexToKey[1] = 0x5555666677778888ull;
        obj->mStationIndexToKey[2] = 0x9999aaaabbbbccccull;
        obj->mMessageIds.insert(0x4444u);
    };
    Run4WayLifetime<Self, kRvaSndCtor, kRvaSndDtor>(ctx, "snd.4way", populate);
    RunDeletingDtorCheck<Self, kRvaSndCtor, kRvaSndDelDtor>(
        ctx, "snd.deldtor", &cTSWinProcOptionsPanelSoundAdapters::DeletingDestructor, populate);

    // 2. Create() factory.
    {
        using CreateFn = cITSWinProcOptionsPanelSound *(__cdecl *)();
        auto origCreate = ctx.Original<CreateFn>(kRvaSndCreate);
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter allocs;
            cITSWinProcOptionsPanelSound *face = side == 0 ? origCreate() : Self::Create();
            void *primary = nullptr;
            CheckEqBool(ctx, "snd.create.qi", CallSlot<bool>(face, 0, cIGZWinProc::kIid, &primary), true);
            CheckEq(ctx, "snd.create.offset",
                    static_cast<uint32_t>(reinterpret_cast<uint8_t *>(face) - static_cast<uint8_t *>(primary)), 0x28u);
            CallSlot<uint32_t>(primary, 2);
            CheckEq(ctx, "snd.create.leaks", static_cast<uint32_t>(allocs.Blocks()), 0u);
        }
    }

    // 3. QueryInterface parity.
    RunQICheck<Self, kRvaSndCtor, kRvaSndDtor, kRvaSndQI>(ctx, "snd.qi", cITSWinProcOptionsPanelSound::kIID,
                                                          &cTSWinProcOptionsPanelSoundAdapters::QueryInterface);

    // Build full Sound panel control hierarchy reused across tests.
    struct SoundRig {
        FakeWinObj panel{"snd.panel"}, listParent{"snd.listParent"};
        FakeBtnObj hdr{"hdr"}, muteVox{"mVox"}, muteFX{"mFX"}, muteMus{"mMus"}, muteAmb{"mAmb"};
        FakeBtnObj stereo{"st"}, s40{"s40"}, s51{"s51"}, up{"up"}, down{"dn"}, plA{"plA"}, plB{"plB"};
        FakeBtnObj stnTpl{"stn0"}, stnClone{"stnC"}, cat1{"cat1"}, cat6{"cat6"};
        FakeBitmapObj bmpSpk{"bmpSpk"}, bmpMus{"bmpMus"};
        FakeScrollbarObj slVox{"slVox"}, slMus{"slMus"}, slFX{"slFX"}, slAmb{"slAmb"}, slQual{"slQ"};

        SoundRig()
        {
            stnTpl.win.parent = &listParent;
            stnTpl.win.area[0] = 5;
            stnTpl.win.area[1] = 10;
            stnTpl.win.area[2] = 105;
            stnTpl.win.area[3] = 30;
            listParent.area[1] = 0;
            listParent.area[3] = 25;
            hdr.win.area[0] = 12;
            hdr.win.area[2] = 240;

            panel.directIfaces[{Self::kBtnStationHeader, cIGZWinBtn::kIID}] = &hdr.fake;
            panel.ifaces[{Self::kBtnMuteVox, cIGZWinBtn::kIID}] = &muteVox.fake;
            panel.ifaces[{Self::kBtnMuteFX, cIGZWinBtn::kIID}] = &muteFX.fake;
            panel.ifaces[{Self::kBtnMuteMusic, cIGZWinBtn::kIID}] = &muteMus.fake;
            panel.ifaces[{Self::kBtnMuteAmbience, cIGZWinBtn::kIID}] = &muteAmb.fake;
            panel.ifaces[{Self::kBtnStereo, cIGZWinBtn::kIID}] = &stereo.fake;
            panel.ifaces[{Self::kBtn40, cIGZWinBtn::kIID}] = &s40.fake;
            panel.ifaces[{Self::kBtn51, cIGZWinBtn::kIID}] = &s51.fake;
            panel.ifaces[{Self::kBtnScrollUp, cIGZWinBtn::kIID}] = &up.fake;
            panel.ifaces[{Self::kBtnScrollDown, cIGZWinBtn::kIID}] = &down.fake;
            panel.ifaces[{Self::kBtnPlaylistA, cIGZWinBtn::kIID}] = &plA.fake;
            panel.ifaces[{Self::kBtnPlaylistB, cIGZWinBtn::kIID}] = &plB.fake;
            panel.directIfaces[{Self::kSliderVox, cIGZWinScrollbar2::kIID}] = &slVox.fake;
            panel.ifaces[{Self::kSliderFX, cIGZWinScrollbar2::kIID}] = &slFX.fake;
            panel.ifaces[{Self::kSliderMusic, cIGZWinScrollbar2::kIID}] = &slMus.fake;
            panel.ifaces[{Self::kSliderAmbience, cIGZWinScrollbar2::kIID}] = &slAmb.fake;
            panel.ifaces[{Self::kSliderQuality, cIGZWinScrollbar2::kIID}] = &slQual.fake;
            panel.ifaces[{Self::kBmpSpeakerIcon, cIGZWinBitmap::kIID}] = &bmpSpk.fake;
            panel.ifaces[{Self::kBmpMusicIcon, cIGZWinBitmap::kIID}] = &bmpMus.fake;
            panel.ifaces[{Self::kBtnStationFirst, cIGZWinBtn::kIID}] = &stnTpl.fake;
            panel.ifaces[{Self::kBtnStationFirst + 1, cIGZWinBtn::kIID}] = &stnClone.fake;
            panel.ifaces[{Self::kBtnCategoryFirst, cIGZWinBtn::kIID}] = &cat1.fake;
            panel.ifaces[{Self::kBtnCategoryStations, cIGZWinBtn::kIID}] = &cat6.fake;
            panel.children[0x200] = &panel;
            panel.children[0x400] = &panel;
            panel.children[0x100] = &panel;
            panel.children[Self::kBtnPlaylistA] = &plA.win;
            panel.children[Self::kBtnPlaylistB] = &plB.win;
        }
        void Bind(Self *obj)
        {
            obj->mWindow = static_cast<ifaces::cIGZWin *>(panel.get());
            obj->mSongTrack = static_cast<cITSWinProcSongTrack *>(wPtr);
            obj->mBtnStationHeader = static_cast<cIGZWinBtn *>(hdr.get());
            obj->mBtnMuteVox = static_cast<cIGZWinBtn *>(muteVox.get());
            obj->mBtnMuteFX = static_cast<cIGZWinBtn *>(muteFX.get());
            obj->mBtnMuteAmbience = static_cast<cIGZWinBtn *>(muteAmb.get());
            obj->mBtnMuteMusic = static_cast<cIGZWinBtn *>(muteMus.get());
            obj->mBtnStationTemplate = static_cast<cIGZWinBtn *>(stnTpl.get());
            obj->mBmpSpeakerIcon = static_cast<cIGZWinBitmap *>(bmpSpk.get());
            obj->mBmpMusicIcon = static_cast<cIGZWinBitmap *>(bmpMus.get());
            obj->mSliderVox = static_cast<cIGZWinScrollbar2 *>(slVox.get());
            obj->mSliderMusic = static_cast<cIGZWinScrollbar2 *>(slMus.get());
            obj->mSliderFX = static_cast<cIGZWinScrollbar2 *>(slFX.get());
            obj->mSliderAmbience = static_cast<cIGZWinScrollbar2 *>(slAmb.get());
            obj->mSliderQuality = static_cast<cIGZWinScrollbar2 *>(slQual.get());
            obj->mBtnStereo = static_cast<cIGZWinBtn *>(stereo.get());
            obj->mBtn40 = static_cast<cIGZWinBtn *>(s40.get());
            obj->mBtn51 = static_cast<cIGZWinBtn *>(s51.get());
            obj->mBtnScrollDown = static_cast<cIGZWinBtn *>(down.get());
            obj->mBtnScrollUp = static_cast<cIGZWinBtn *>(up.get());
            obj->mBtnPlaylistA = static_cast<cIGZWinBtn *>(plA.get());
            obj->mBtnPlaylistB = static_cast<cIGZWinBtn *>(plB.get());
            obj->mTotalStationCount = 2;
            obj->mFilteredStationCount = 2;
            obj->mVisibleStationCount = 1;
            obj->mFirstVisibleBtnId = Self::kBtnStationFirst;
            obj->mFirstStationKey = 0x1111222233334444ull;
            obj->mStationIndexToKey[0] = 0x1111222233334444ull;
            obj->mStationIndexToKey[1] = 0x5555666677778888ull;
        }
        void *wPtr = nullptr;
    };

    // Prepare music stations: "build" (skipped), "empty" (skipped), "pop" (kept), "rock" (kept).
    cRZString sBuild("build"), sEmpty("empty"), sPop("pop"), sRock("rock"), sTrack("song1");
    sBuild.mRefCount = 10;
    sEmpty.mRefCount = 10;
    sPop.mRefCount = 10;
    sRock.mRefCount = 10;
    sTrack.mRefCount = 10;
    w.musicMgr.ids["build"] = uint64_t(StringKeyParser::Crc24("build", false) | 0xff000000u) |
                              (uint64_t(StringKeyParser::Crc32("build", true)) << 32);
    w.musicMgr.ids["empty"] = 0x2222ull;
    w.musicMgr.ids["pop"] = 0x3333ull;
    w.musicMgr.ids["rock"] = 0x4444ull;
    w.musicMgr.tracks[0x2222ull] = {};
    w.musicMgr.tracks[0x3333ull].emplace_back(reinterpret_cast<cIGZUnknown *>(sTrack.AsInterface()));
    w.musicMgr.tracks[0x4444ull].emplace_back(reinterpret_cast<cIGZUnknown *>(sTrack.AsInterface()));
    w.musicMgr.stations.emplace_back(reinterpret_cast<cIGZUnknown *>(sBuild.AsInterface()));
    w.musicMgr.stations.emplace_back(reinterpret_cast<cIGZUnknown *>(sEmpty.AsInterface()));
    w.musicMgr.stations.emplace_back(reinterpret_cast<cIGZUnknown *>(sPop.AsInterface()));
    w.musicMgr.stations.emplace_back(reinterpret_cast<cIGZUnknown *>(sRock.AsInterface()));

    auto runBoth = [&](const char *tag, auto &&fn) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            fn(side, obj);
            if (side == 0) origDtor(obj);
            else obj->~cTSWinProcOptionsPanelSound();
            logs[side] = gLog;
        }
        SameLogs(ctx, tag, logs[0], logs[1]);
    };

    auto runBothRig = [&](const char *tag, auto &&fn) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            SoundRig rig;
            rig.wPtr = w.songTrack.get();
            gLog.clear();
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            fn(side, obj, rig);
            if (side == 0) origDtor(obj);
            else obj->~cTSWinProcOptionsPanelSound();
            logs[side] = gLog;
        }
        SameLogs(ctx, tag, logs[0], logs[1]);
    };

    // OnGenMessage5 + OnGenMessage6.
    runBothRig("snd.msg5_6", [&](int, Self *obj, SoundRig &rig) {
        ext.clonedBtn = &rig.stnClone;
        w.soundMgr.supports40 = false;
        w.soundMgr.supports51 = false;
        WindowMessage msg{};
        CheckEqBool(ctx, "snd.msg5", CallSlot<bool>(obj, 6, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &msg),
                    true);
        LogNC("tot=" + N(obj->mTotalStationCount) + ",flt=" + N(obj->mFilteredStationCount) +
              ",vis=" + N(obj->mVisibleStationCount));
        CheckEqBool(ctx, "snd.msg6", CallSlot<bool>(obj, 7, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &msg),
                    true);
        ext.clonedBtn = nullptr;
    });

    // DoWinProcMessage (all 5 sliders + unknown slider + non-scrollbar).
    runBothRig("snd.domsg", [&](int, Self *obj, SoundRig &rig) {
        rig.Bind(obj);
        rig.slFX.value = 11;
        rig.slQual.value = 2;
        rig.slAmb.value = 33;
        rig.slVox.value = 44;
        rig.slMus.value = 55;
        for (uint32_t id : {Self::kSliderFX, Self::kSliderQuality, Self::kSliderAmbience, Self::kSliderVox,
                            Self::kSliderMusic, 0x9999u}) {
            WindowMessage m{Self::kMsgScrollbarValueChanged, 0, id, 0};
            CallSlot<bool>(obj, 3, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &m);
        }
        WindowMessage other{0x1234u, 0, 0, 0};
        CallSlot<bool>(obj, 3, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &other);
    });

    // OnCommand (stop, click, play with music off/on, unknown).
    runBothRig("snd.cmd", [&](int, Self *obj, SoundRig &rig) {
        rig.Bind(obj);
        WindowMessage mStop{0, Self::kMsgTrackPreviewStop, 77, 0};
        WindowMessage mPlay{0, Self::kMsgTrackPreviewPlay, 88, 99};
        WindowMessage mUnk{0, 0x5555u, 0, 0};
        w.settings.boolvals["SoundMasterGroupMusicEnabled"] = 0;
        CallSlot<bool>(obj, 13, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &mPlay);
        w.settings.boolvals["SoundMasterGroupMusicEnabled"] = 1;
        CallSlot<bool>(obj, 13, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &mPlay);
        CallSlot<bool>(obj, 13, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &mStop);
        CheckEqBool(ctx, "snd.cmd.unk",
                    CallSlot<bool>(obj, 13, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &mUnk), false);
    });

    // OnButtonClick (mute toggles, scroll, speaker modes, categories, playlist, reset, unknown).
    runBothRig("snd.click", [&](int, Self *obj, SoundRig &rig) {
        rig.Bind(obj);
        rig.muteVox.isOn = true;
        rig.muteFX.isOn = false;
        rig.muteMus.isOn = false;
        rig.muteAmb.isOn = false;
        w.settings.strvals["SoundOutputMode"] = "4.0";

        const uint32_t ids[] = {
            Self::kBtnStationFirst + 1, Self::kBtnMuteVox,    Self::kBtnMuteFX,       Self::kBtnMuteMusic,
            Self::kBtnMuteAmbience,     Self::kBtnScrollDown, Self::kBtnScrollUp,     Self::kBtnStereo,
            Self::kBtn40,               Self::kBtn51,         Self::kBtnCategoryBuy,  Self::kBtnCategoryBuild,
            Self::kBtnCategoryNhood,    Self::kBtnCategoryCas, Self::kBtnCategoryStations, Self::kBtnPlaylistA,
            Self::kBtnPlaylistB,        Self::kBtnResetDefaults, 0x7777u,
        };
        for (uint32_t id : ids) {
            WindowMessage m{0, Self::kMsgCommandButtonClick, id, 1};
            const bool r = CallSlot<bool>(obj, 25, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &m);
            LogNC("clk(" + Hex(id) + ")=" + N(uint32_t(r)));
        }
        // checked == 0 matching current mode ("5.1" was just written by kBtn51 above).
        WindowMessage mUnchk{0, Self::kMsgCommandButtonClick, Self::kBtn51, 0};
        CallSlot<bool>(obj, 25, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &mUnchk);
        WindowMessage mUnchkOther{0, Self::kMsgCommandButtonClick, Self::kBtnStereo, 0};
        CallSlot<bool>(obj, 25, static_cast<ifaces::cIGZWin *>(rig.panel.get()), &mUnchkOther);
    });

    // Update (missing SoundOutputMode -> defaults stereo; then stereo, 4.0, 5.1, unknown).
    runBothRig("snd.update", [&](int, Self *obj, SoundRig &rig) {
        rig.Bind(obj);
        void *subFace = reinterpret_cast<uint8_t *>(obj) + 8;

        w.settings.strvals.erase("SoundOutputMode");
        CallSlot<void>(subFace, 3);
        for (const char *mode : {"stereo", "4.0", "5.1", "weird"}) {
            w.settings.strvals["SoundOutputMode"] = mode;
            CallSlot<void>(subFace, 3);
        }
        CallSlot<void>(subFace, 4, false);
        CallSlot<void>(subFace, 4, true);
    });

    // DoMessage (face +12): null, non-msg2, all 5 property messages, unknown message type.
    runBoth("snd.msgtarget", [&](int, Self *obj) {
        void *msgFace = reinterpret_cast<uint8_t *>(obj) + 12;
        CheckEqBool(ctx, "snd.dm.null", CallSlot<bool>(msgFace, 3, static_cast<void *>(nullptr)), false);

        Fake nonMsg{"nonMsg"};
        AddRefHandlers(nonMsg);
        CheckEqBool(ctx, "snd.dm.non", CallSlot<bool>(msgFace, 3, nonMsg.get()), false);

        uint32_t payload[2] = {0, 75};
        const uint32_t types[] = {Self::kPropMsgFXVolume,    Self::kPropMsgAudioPerformance,
                                  Self::kPropMsgAmbienceVolume, Self::kPropMsgVoxVolume,
                                  Self::kPropMsgMusicVolume, 0x99999u};
        for (uint32_t t : types) {
            auto *m = new cRZMessage2Standard();
            m->AddRef();
            m->SetType(t);
            m->SetVoid2(payload);
            const bool r = CallSlot<bool>(msgFace, 3, static_cast<cIGZMessage2Standard *>(m));
            LogNC("dm(" + Hex(t) + ")=" + N(uint32_t(r)));
            m->Release();
        }
        // Also test missing renderer in PostVolumeChangeEvent.
        ext.haveSndRend = false;
        auto *m2 = new cRZMessage2Standard();
        m2->AddRef();
        m2->SetType(Self::kPropMsgFXVolume);
        m2->SetVoid2(payload);
        CallSlot<bool>(msgFace, 3, static_cast<cIGZMessage2Standard *>(m2));
        m2->Release();
        ext.haveSndRend = true;
    });

    // SetPreviewActive / PlayTrackPreview / StopTrackPreview / LayoutStationButtons / PostVolumeChangeEvent.
    {
        SoundRig rig;
        rig.wPtr = w.songTrack.get();
        runBoth("snd.helpers", [&](int side, Self *obj) {
            rig.Bind(obj);
            obj->mScrollOffset = 1;
            auto origLayout = ctx.Original<void(__thiscall *)(Self *)>(kRvaSndLayout);
            auto origPostVol = ctx.Original<bool(__thiscall *)(Self *, uint32_t, float)>(kRvaSndPostVol);

            if (side == 0) origLayout(obj);
            else obj->LayoutStationButtons();

            CallSlot<void>(obj, 30, true);  // false->true
            CallSlot<void>(obj, 30, true);  // true->true (no-op)
            CallSlot<void>(obj, 31, 0x11u, 0x22u, 55u);
            CallSlot<void>(obj, 31, 0x33u, 0x44u, 66u); // stops 55 first
            CallSlot<void>(obj, 30, false); // true->false (stops 66)
            CallSlot<void>(obj, 32, 0u);
            CallSlot<void>(obj, 32, 99u);

            const bool pv = (side == 0) ? origPostVol(obj, 2, 0.5f) : obj->PostVolumeChangeEvent(2, 0.5f);
            LogNC("pv=" + N(uint32_t(pv)));
            ext.comEventOk = false;
            const bool pv2 = (side == 0) ? origPostVol(obj, 2, 0.5f) : obj->PostVolumeChangeEvent(2, 0.5f);
            LogNC("pv2=" + N(uint32_t(pv2)));
            ext.comEventOk = true;
        });
    }
}

} // namespace opt2a_test
