// Differential tests for Lane 261220o (ui-game Wave 2 Options Panel Batch 1):
//   - cTSWinProcOptionsSubPanel       (0x28 B, +0 0xde53c0, +8 0xde5428, +12 0xde5444)
//   - cTSWinProcOptionsPanelHouse     (0x30 B, +0 0xde5924, +8 0xde5998, +12 0xde59b4, +40 0xde59c8)
//   - cTSWinProcOptionsPanelGameplay  (0x30 B, +0 0xde5828, +8 0xde5898, +12 0xde58b4, +40 0xde58c8)
//   - cTSWinProcOptionsPanelCamera    (0x60 B, +0 0xde5a04, +8 0xde5a7c, +12 0xde5a98, +40 0xde5aac, +44 0xde5abc)
//
// Every class is tested on both sides (original constructor/vtables vs ours/compiler-emitted vtables), via both
// vtable dispatch and direct adapter/hook entries, plus 4-way populated cross-side ctor/dtor lifetime checks with
// AllocationCounter::Blocks() == 0 and Release side-effect log equality.

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/cGZAny.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcCustomObjectDialog.h"
#include "ui/cTSWinProcOptionGroup.h"
#include "ui/cTSWinProcOptionsPanelCamera.h"
#include "ui/cTSWinProcOptionsPanelGameplay.h"
#include "ui/cTSWinProcOptionsPanelHouse.h"
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace opt1_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using uiworld::Cells;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcOptionsSubPanel+0", cTSWinProcOptionsSubPanel::kOriginalVTable,
     &cTSWinProcOptionsSubPanel::OwnVTable},
    {"cTSWinProcOptionsSubPanel+8", cTSWinProcOptionsSubPanel::kOriginalFaceVTable,
     &cTSWinProcOptionsSubPanel::OwnFaceVTable},
    {"cTSWinProcOptionsSubPanel+12", cTSWinProcOptionsSubPanel::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsSubPanel::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelHouse+0", cTSWinProcOptionsPanelHouse::kOriginalVTable,
     &cTSWinProcOptionsPanelHouse::OwnVTable},
    {"cTSWinProcOptionsPanelHouse+8", cTSWinProcOptionsPanelHouse::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelHouse::OwnFaceVTable},
    {"cTSWinProcOptionsPanelHouse+12", cTSWinProcOptionsPanelHouse::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelHouse::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelHouse+40", cTSWinProcOptionsPanelHouse::kOriginalHouseFaceVTable,
     &cTSWinProcOptionsPanelHouse::OwnHouseFaceVTable},
    {"cTSWinProcOptionsPanelGameplay+0", cTSWinProcOptionsPanelGameplay::kOriginalVTable,
     &cTSWinProcOptionsPanelGameplay::OwnVTable},
    {"cTSWinProcOptionsPanelGameplay+8", cTSWinProcOptionsPanelGameplay::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelGameplay::OwnFaceVTable},
    {"cTSWinProcOptionsPanelGameplay+12", cTSWinProcOptionsPanelGameplay::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelGameplay::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelGameplay+40", cTSWinProcOptionsPanelGameplay::kOriginalGameplayFaceVTable,
     &cTSWinProcOptionsPanelGameplay::OwnGameplayFaceVTable},
    {"cTSWinProcOptionsPanelCamera+0", cTSWinProcOptionsPanelCamera::kOriginalVTable,
     &cTSWinProcOptionsPanelCamera::OwnVTable},
    {"cTSWinProcOptionsPanelCamera+8", cTSWinProcOptionsPanelCamera::kOriginalFaceVTable,
     &cTSWinProcOptionsPanelCamera::OwnFaceVTable},
    {"cTSWinProcOptionsPanelCamera+12", cTSWinProcOptionsPanelCamera::kOriginalMsgTargetVTable,
     &cTSWinProcOptionsPanelCamera::OwnMsgTargetVTable},
    {"cTSWinProcOptionsPanelCamera+40", cTSWinProcOptionsPanelCamera::kOriginalCameraFaceVTable,
     &cTSWinProcOptionsPanelCamera::OwnCameraFaceVTable},
    {"cTSWinProcOptionsPanelCamera+44", cTSWinProcOptionsPanelCamera::kOriginalFilterVTable,
     &cTSWinProcOptionsPanelCamera::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// Game image cells.
constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellSimSystem = 0x10cc290;
constexpr uint32_t kCellMsgServerA = 0x10f5198;
constexpr uint32_t kCellMsgServerB = 0x10f519c;
constexpr uint32_t kCellResMgr = 0x10f51a8;
constexpr uint32_t kCellWinMgr = 0x10f51ac;
constexpr uint32_t kCellOptionMask = 0x10faf94;
constexpr uint32_t kCellWarnHighQ = 0x10dc7da;
constexpr uint32_t kCellWarnHighQAudio = 0x10dc7db;
constexpr uint32_t kCellWarnUncomp = 0x10dc7e8;

// Service / interface IDs.
constexpr uint32_t kSvcSettings = 0x0ac1887e, kIidSettings = 0x4bb0d269;
constexpr uint32_t kSvcWinMgr = 0xa417445e, kIidWinMgr = 0x5a4;
constexpr uint32_t kSvcUISvcMgr = 0x0bd09b0b, kIidUISvcMgr = 0xebd09b07;
constexpr uint32_t kSvcMsgServer = 0x04fa845b, kIidMsgServer = 0x652294c7;
constexpr uint32_t kSvcToolbar = 0xe92db716, kIidToolbar = 0x292db38c;
constexpr uint32_t kSvcSimSys = 0xdae3783f, kIidSimSys = 0xdae3783e;

// Original RVAs for all 43 hooked functions + 2 folded bodies.
constexpr uint32_t kRvaSubCtor = 0x64740d, kRvaSubDtor = 0x6475d9, kRvaSubDelDtor = 0x647671;
constexpr uint32_t kRvaSubQI = 0x6487b9, kRvaSubMsg5 = 0x649c59, kRvaSubMsg6 = 0x64a74a;
constexpr uint32_t kRvaSubUpdate = 0x648aab, kRvaSubSetShown = 0x6491e0, kRvaSubRegGroups = 0x6485e4;

constexpr uint32_t kRvaHouseCtor = 0x6514e0, kRvaHouseDtor = 0x65152b, kRvaHouseDelDtor = 0x65157c;
constexpr uint32_t kRvaHouseCreate = 0x65159b, kRvaHouseQI = 0x6515de, kRvaHouseMsg5 = 0x651795;
constexpr uint32_t kRvaHouseClick = 0x6517b7, kRvaHouseSelect = 0x6516be, kRvaHouseReset = 0x651693;
constexpr uint32_t kRvaHouseUpdate = 0x651633;

constexpr uint32_t kRvaGameCtor = 0x650bd2, kRvaGameDtor = 0x650c1d, kRvaGameDelDtor = 0x650c6e;
constexpr uint32_t kRvaGameCreate = 0x650c8d, kRvaGameQI = 0x650cd0, kRvaGameMsg5 = 0x6511db;
constexpr uint32_t kRvaGameClick = 0x651388, kRvaGameReset = 0x650e0d, kRvaGameUpdate = 0x650d25;
constexpr uint32_t kRvaGameKissing = 0x651162;

constexpr uint32_t kRvaCamCtor = 0x651834, kRvaCamDtor = 0x6518a8, kRvaCamDelDtor = 0x651941;
constexpr uint32_t kRvaCamCreate = 0x651c67, kRvaCamQI = 0x651cbd, kRvaCamDoMsg = 0x6519a5;
constexpr uint32_t kRvaCamMsg5 = 0x652750, kRvaCamMsg6 = 0x653216, kRvaCamClick = 0x652a1e;
constexpr uint32_t kRvaCamSelect = 0x652569, kRvaCamReset = 0x652119, kRvaCamIsDigit = 0x651caa;
constexpr uint32_t kRvaCamUpdate = 0x651d1a, kRvaCamFilter = 0x651968, kRvaCamAdjust = 0x652671;

constexpr uint32_t kRvaFoldedMsg6 = 0x6514c0, kRvaFoldedOnCommand = 0x5d6cc9;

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
void CheckMem(difftest::Context &ctx, const char *what, const void *orig, const void *ours, size_t n)
{
    ++ctx.cases;
    if (std::memcmp(orig, ours, n) != 0) ctx.Fail("%s: memory differs over %zu bytes", what, n);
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

// Deterministic stopwatch counter for both original (0x1c95c4) and ours (sPerformanceCounterOverride).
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
        cells.Set(cRZStopwatch::kScalesRva + (cTSWinProcOptionsPanelCamera::kStopwatchModeMs - 2) * 4, oneFloat);
        cRZStopwatch::sPerformanceCounterOverride = &StandCounterOurs;
        gFakeCounter = 1000;
    }
    ~StopwatchScope() { cRZStopwatch::sPerformanceCounterOverride = savedOverride; }
};

// Scripted GZCOM stand-in shared by both sides.
struct ComScript {
    std::vector<std::pair<bool, Fake *>> results;
    size_t cursor = 0;
    Fake *alertMsg = nullptr;
    bool alertOk = true;
};
ComScript *gComScript = nullptr;

struct ComScriptScope {
    ComScript *saved;
    explicit ComScriptScope(ComScript *script) : saved(gComScript) { gComScript = script; }
    ~ComScriptScope() { gComScript = saved; }
};

cIGZCOM *__cdecl StandGZCOM()
{
    static Fake comFake{"GZCOM"};
    static bool init = false;
    if (!init) {
        AddRefHandlers(comFake);
        comFake.On(3, 3, [](void *, const uint32_t *a) {
            LogNC("GZCOM.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!gComScript) {
                WriteOut(a[2], nullptr);
                return 0u;
            }
            if (a[0] == cGZMessageServer2::kStandardMessageClsid && a[1] == cIGZMessage2Standard::kIid) {
                if (gComScript->alertOk && gComScript->alertMsg) {
                    WriteOut(a[2], gComScript->alertMsg->get());
                    LogNC(gComScript->alertMsg->obj.label + ".AddRef");
                    return 1u;
                }
                WriteOut(a[2], nullptr);
                return 0u;
            }
            if (gComScript->cursor < gComScript->results.size()) {
                auto [ok, obj] = gComScript->results[gComScript->cursor++];
                if (ok && obj) {
                    WriteOut(a[2], obj->get());
                    LogNC(obj->obj.label + ".AddRef");
                    return 1u;
                }
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        init = true;
    }
    return static_cast<cIGZCOM *>(comFake.get());
}

// Fake cIGZWin supporting children by id, child interfaces by (id, iid), flags, visibility, message hooks.
struct FakeWinObj {
    Fake fake;
    std::map<uint32_t, FakeWinObj *> children;
    std::map<std::pair<uint32_t, uint32_t>, Fake *> ifaces;
    uint32_t flags = 0;

    explicit FakeWinObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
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
        fake.On(129, 1, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".AddMessageHook");
            return 1u;
        });
        fake.On(130, 1, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".RemoveMessageHook");
            return 1u;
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
            if (a[1] & 0xff) styles |= a[0];
            else styles &= ~a[0];
            return 1u;
        });
        fake.On(6, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".SetOn");
            return 1u;
        });
        fake.On(7, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".SetOff");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeTextEditObj {
    Fake fake;
    std::string text;

    explicit FakeTextEditObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(47, 1, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<cIGZString *>(a[0]);
            out->FromChar(text.c_str());
            LogNC(fake.obj.label + ".GetText(" + text + ")");
            return 0u;
        });
        fake.On(48, 0, [this](void *, const uint32_t *) { return U(text.c_str()); });
        fake.On(50, 2, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            text = s ? s->ToChar() : "";
            LogNC(fake.obj.label + ".SetText(" + text + "," + N(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(72, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetInsertIndex(" + N(a[0]) + ")");
            return 1u;
        });
        fake.On(82, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetFlagBits(" + Hex(a[0]) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeSettings {
    Fake fake{"settings"};
    std::map<std::string, uint32_t> u32vals;
    std::map<std::string, uint8_t> boolvals;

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
    std::map<std::string, uint32_t> defaultU32;
    std::map<std::string, uint8_t> defaultBool;
    std::map<std::string, uint32_t> savedOpts;

    FakeConfigMgr()
    {
        AddRefHandlers(fake);
        fake.On(13, 2, [](void *, const uint32_t *a) {
            const char *name = reinterpret_cast<const char *>(a[0]);
            LogNC("configMgr.SetOpt(" + std::string(name ? name : "<null>") + "," + N(a[1]) + ")");
            return 0u;
        });
        fake.On(16, 2, [this](void *, const uint32_t *a) {
            const char *name = reinterpret_cast<const char *>(a[0]);
            const std::string key(name ? name : "");
            const uint32_t val = savedOpts.count(key) ? savedOpts[key] : 77u;
            *reinterpret_cast<uint32_t *>(a[1]) = val;
            LogNC("configMgr.GetSavedOpt(" + key + ")->" + N(val));
            return 0u;
        });
        fake.On(18, 2, [this](void *, const uint32_t *a) {
            const char *name = reinterpret_cast<const char *>(a[0]);
            auto *any = reinterpret_cast<::cIGZAny *>(a[1]);
            const std::string key(name ? name : "");
            if (any->GetType() == 0xcba908e1u) {
                const uint8_t initVal = static_cast<gz::AnyBoolean *>(any)->mValue;
                const uint8_t out = defaultBool.count(key) ? defaultBool[key] : initVal;
                static_cast<gz::AnyBoolean *>(any)->mValue = out;
                LogNC("configMgr.GetDefBool(" + key + ",init=" + N(uint32_t(initVal)) + ")->" + N(uint32_t(out)));
            } else {
                const uint32_t initVal = static_cast<gz::AnyUint32 *>(any)->mValue;
                const uint32_t out = defaultU32.count(key) ? defaultU32[key] : initVal;
                static_cast<gz::AnyUint32 *>(any)->mValue = out;
                LogNC("configMgr.GetDefU32(" + key + ",init=" + N(initVal) + ")->" + N(out));
            }
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeSimSys {
    Fake fake{"simSys"};
    uint8_t freeWill = 1;
    uint8_t flagA9 = 1;

    FakeSimSys()
    {
        AddRefHandlers(fake);
        fake.On(8, 0, [this](void *, const uint32_t *) {
            LogNC("simSys.GetFreeWill->" + N(uint32_t(freeWill)));
            return uint32_t(freeWill);
        });
        fake.On(9, 1, [this](void *, const uint32_t *a) {
            freeWill = static_cast<uint8_t>(a[0]);
            LogNC("simSys.SetFreeWill(" + N(uint32_t(freeWill)) + ")");
            return 0u;
        });
        fake.On(10, 0, [this](void *, const uint32_t *) {
            LogNC("simSys.GetFlagA9->" + N(uint32_t(flagA9)));
            return uint32_t(flagA9);
        });
        fake.On(11, 1, [this](void *, const uint32_t *a) {
            flagA9 = static_cast<uint8_t>(a[0]);
            LogNC("simSys.SetFlagA9(" + N(uint32_t(flagA9)) + ")");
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
            LogNC("msgServer.Send(type=" + Hex(msg->GetType()) + ",d2=" + Hex(msg->GetData2()) + ")");
            return 1u;
        });
        fake.On(4, 2, [](void *, const uint32_t *a) {
            auto *msg = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            LogNC("msgServer.Post(type=" + Hex(msg->GetType()) + ",d1=" + N(msg->GetData1()) +
                  ",prio=" + N(a[1] & 0xffu) + ")");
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

struct FakeResMgr {
    Fake fake{"resMgr"};
    std::map<uint32_t, cRZString> strings;

    FakeResMgr()
    {
        AddRefHandlers(fake);
        fake.On(3, 5, [this](void *, const uint32_t *a) {
            const uint32_t *key = reinterpret_cast<const uint32_t *>(a[0]);
            const uint32_t inst = key[2];
            auto it = strings.find(inst);
            if (it == strings.end()) {
                WriteOut(a[2], nullptr);
                return 0u;
            }
            LogNC("resMgr.GetString(" + Hex(inst) + ")");
            WriteOut(a[2], &it->second);
            it->second.AddRef();
            return 1u;
        });
    }
    void Put(uint16_t table, uint16_t entry, const char *text)
    {
        cRZString &s = strings[(uint32_t(table) << 16) | entry];
        s.FromChar(text);
        if (s.mRefCount == 0) s.AddRef();
    }
    void *get() { return fake.get(); }
};

struct FakeAlertMsg {
    Fake fake{"alertMsg"};
    uint32_t type = 0, data2 = 0;

    FakeAlertMsg()
    {
        AddRefHandlers(fake);
        fake.On(4, 0, [this](void *, const uint32_t *) { return type; });
        fake.On(5, 1, [this](void *, const uint32_t *a) {
            type = a[0];
            LogNC("alertMsg.SetType(" + Hex(type) + ")");
            return type;
        });
        fake.On(14, 0, [this](void *, const uint32_t *) { return data2; });
        fake.On(16, 1, [this](void *, const uint32_t *a) {
            data2 = a[0];
            LogNC("alertMsg.SetData2(" + Hex(data2) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

// Shared world fixture wiring all game cells & framework services for all 4 option panels.
struct OptWorld {
    Cells cells;
    Fake framework{"framework"}, winMgr{"winMgr"}, globals{"globals"}, toolbar{"toolbar"},
        controller{"controller"}, simulator{"simulator"}, objTable{"objTable"},
        uiSvcMgr{"uiSvcMgr"}, dialogMgr{"dialogMgr"}, kissingDlg{"kissingDlg"}, allocSvc{"allocSvc"};
    FakeSettings settings;
    FakeConfigMgr configMgr;
    FakeSimSys simSys;
    FakeMsgServer msgServer;
    FakeResMgr resMgr;

    bool haveSettings = true, haveWinMgr = true, haveMsgServer = true, haveUISvcMgr = true;
    bool haveController = true, haveConfigMgr = true, haveDialogMgr = true, haveKissingDlg = true;
    uint32_t modeId = 0x12345678u;
    int32_t panelMode = 0;

    explicit OptWorld(difftest::Context &ctx) : cells(ctx)
    {
        for (Fake *f : {&winMgr, &globals, &toolbar, &controller, &simulator, &objTable, &uiSvcMgr, &dialogMgr,
                        &kissingDlg}) {
            AddRefHandlers(*f);
        }
        framework.On(5, 3, [this](void *, const uint32_t *a) {
            void *svc = nullptr;
            if (a[0] == kSvcSettings && a[1] == kIidSettings && haveSettings) svc = settings.get();
            else if (a[0] == kSvcWinMgr && a[1] == kIidWinMgr && haveWinMgr) svc = winMgr.get();
            else if (a[0] == kSvcMsgServer && a[1] == kIidMsgServer && haveMsgServer) svc = msgServer.get();
            else if (a[0] == kSvcUISvcMgr && a[1] == kIidUISvcMgr && haveUISvcMgr) svc = uiSvcMgr.get();
            WriteOut(a[2], svc);
            if (svc) {
                LogNC("fw.GetSvc(" + Hex(a[0]) + ")->ok");
                return 1u;
            }
            LogNC("fw.GetSvc(" + Hex(a[0]) + ")->null");
            return 0u;
        });
        winMgr.On(38, 1, [](void *, const uint32_t *a) {
            LogNC("winMgr.SetFocus(" + std::string(a[0] ? "win" : "null") + ")");
            return 0u;
        });
        globals.On(3, 0, [this](void *, const uint32_t *) { return U(simulator.get()); });
        globals.On(21, 0, [this](void *, const uint32_t *) { return haveConfigMgr ? U(configMgr.get()) : 0u; });
        globals.On(23, 0, [this](void *, const uint32_t *) { return haveController ? U(controller.get()) : 0u; });
        globals.On(26, 0, [this](void *, const uint32_t *) { return U(objTable.get()); });
        controller.On(5, 0, [this](void *, const uint32_t *) { return modeId; });
        toolbar.On(23, 0, [this](void *, const uint32_t *) { return uint32_t(panelMode); });
        toolbar.On(82, 5, [](void *, const uint32_t *a) {
            const auto *body = reinterpret_cast<const cIGZString *>(a[0]);
            const auto *title = reinterpret_cast<const cIGZString *>(a[1]);
            LogNC("toolbar.ShowDialog(body=" + std::string(body ? body->ToChar() : "") +
                  ",title=" + std::string(title ? title->ToChar() : "") + ",f=" + N(a[2]) + "," + N(a[3]) + "," +
                  N(a[4]) + ")");
            return 1u;
        });
        simulator.On(16, 2, [](void *, const uint32_t *a) {
            LogNC("sim.SetGlobal(" + Hex(a[0]) + "," + N(a[1]) + ")");
            return 0u;
        });
        objTable.On(54, 5, [](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC("objTable.Broadcast(" + std::string(s ? s->ToChar() : "") + "," + Hex(a[1]) + "," + Hex(a[2]) + "," +
                  N(a[3]) + "," + N(a[4]) + ")");
            return 0u;
        });
        uiSvcMgr.On(5, 0, [this](void *, const uint32_t *) { return haveDialogMgr ? U(dialogMgr.get()) : 0u; });
        dialogMgr.On(23, 0, [this](void *, const uint32_t *) {
            LogNC("dialogMgr.GetKissingDlg");
            return haveKissingDlg ? U(kissingDlg.get()) : 0u;
        });
        kissingDlg.On(3, 0, [](void *, const uint32_t *) {
            LogNC("kissingDlg.ShowModal");
            return 1u;
        });

        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellToolbar, toolbar.get());
        cells.Set(kCellSimSystem, simSys.get());
        cells.Set(kCellMsgServerA, msgServer.get());
        cells.Set(kCellMsgServerB, msgServer.get());
        cells.Set(kCellResMgr, resMgr.get());
        allocSvc.On(3, 1, [](void *, const uint32_t *a) { return U(::operator new(a[0])); });
        allocSvc.On(4, 1, [](void *, const uint32_t *a) {
            ::operator delete(reinterpret_cast<void *>(a[0]));
            return 0u;
        });
        cells.Set(kCellWinMgr, winMgr.get());
        cells.Set(kCellOptionMask, 0x00010080u);
        cells.Set(0x10c95d4, allocSvc.get());
        cells.Set(0x10c95d8, 1u);
    }
};

// Fake in-place cTSWinProcCustomObjectDialog for testing Gameplay::OnButtonClick(0x2fbc027e) via 0x769d5b.
struct FakeCustomObjDialog {
    static inline uint32_t sVtable[28]{};
    static inline bool sVtableInit = false;
    uint32_t *vtable;
    uint32_t refCount;
    uint8_t pad[cTSWinProcCustomObjectDialog::kSize - 8];

    static uint32_t __fastcall AddRef(FakeCustomObjDialog *self)
    {
        LogNC("customDlg.AddRef");
        return ++self->refCount;
    }
    static uint32_t __fastcall Release(FakeCustomObjDialog *self)
    {
        LogNC("customDlg.Release");
        if (--self->refCount == 0) {
            ::operator delete(self, cTSWinProcCustomObjectDialog::kSize);
            return 0;
        }
        return self->refCount;
    }
    static bool __fastcall LoadDialog(FakeCustomObjDialog *)
    {
        LogNC("customDlg.LoadDialog");
        return true;
    }
    static uint32_t __fastcall ShowModal(FakeCustomObjDialog *, void *, uint32_t forceShow)
    {
        LogNC("customDlg.ShowModal(" + N(forceShow & 0xffu) + ")");
        return 1;
    }
    static FakeCustomObjDialog *__fastcall Construct(void *mem)
    {
        if (!sVtableInit) {
            sVtable[1] = U(reinterpret_cast<const void *>(&AddRef));
            sVtable[2] = U(reinterpret_cast<const void *>(&Release));
            sVtable[26] = U(reinterpret_cast<const void *>(&LoadDialog));
            sVtable[27] = U(reinterpret_cast<const void *>(&ShowModal));
            sVtableInit = true;
        }
        LogNC("customDlg.Ctor");
        auto *d = static_cast<FakeCustomObjDialog *>(mem);
        d->vtable = sVtable;
        d->refCount = 0;
        return d;
    }
};
static_assert(sizeof(FakeCustomObjDialog) == cTSWinProcCustomObjectDialog::kSize,
              "FakeCustomObjDialog size");

// Helper for calling original constructors/destructors and 4-way populated lifetime checks.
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

    for (uint32_t flags : {0u, 1u}) {
        std::vector<std::string> origLog, oursLog;
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            difftest::AllocationCounter allocs;
            void *mem = ::operator new(sizeof(T));
            T *obj = side == 0 ? origCtor(mem) : new (mem) T();
            populate(obj);
            if (side == 0) origDelDtor(obj, flags);
            else adapter(obj, nullptr, flags);
            if ((flags & 1u) == 0) ::operator delete(mem, sizeof(T));
            CheckEq(ctx, name, static_cast<uint32_t>(allocs.Blocks()), 0u);
            (side == 0 ? origLog : oursLog) = gLog;
        }
        SameLogs(ctx, name, origLog, oursLog);
    }
    // Also verify vtable slot 5 dispatch (flags=1) on populated objects.
    std::vector<std::string> origVtLog, oursVtLog;
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        difftest::AllocationCounter allocs;
        void *mem = ::operator new(sizeof(T));
        T *obj = side == 0 ? origCtor(mem) : new (mem) T();
        populate(obj);
        CallSlot<T *>(obj, 5, 1u);
        CheckEq(ctx, name, static_cast<uint32_t>(allocs.Blocks()), 0u);
        (side == 0 ? origVtLog : oursVtLog) = gLog;
    }
    SameLogs(ctx, name, origVtLog, oursVtLog);
}

// ============================================================================
// 1. cTSWinProcOptionsSubPanel
// ============================================================================

DIFF_TEST(ui_win_proc_options_a_subpanel_lifecycle, 0x64740d)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    using Self = cTSWinProcOptionsSubPanel;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = Self *(__thiscall *)(void *, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(kRvaSubCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaSubDtor);
    auto origDelDtor = ctx.Original<DelDtorFn>(kRvaSubDelDtor);

    // Fresh ctor/dtor field parity (vtable words checked via vt_pairs; compare +4 refcount, +0x1c window, and container sizes).
    alignas(Self) uint8_t origBuf[sizeof(Self)], oursBuf[sizeof(Self)];
    std::memset(origBuf, 0xcc, sizeof origBuf);
    std::memset(oursBuf, 0xcc, sizeof oursBuf);
    Self *origObj = origCtor(origBuf);
    Self *oursObj = new (oursBuf) Self();
    CheckEq(ctx, "sub.ref", ReadU32(origObj, 4), ReadU32(oursObj, 4));
    CheckEq(ctx, "sub.win", ReadU32(origObj, 0x1c), ReadU32(oursObj, 0x1c));
    CheckEq(ctx, "sub.vec.size", static_cast<uint32_t>(origObj->mOptionGroups.size()),
            static_cast<uint32_t>(oursObj->mOptionGroups.size()));
    CheckEq(ctx, "sub.msgids.size", static_cast<uint32_t>(origObj->mMessageIds.size()),
            static_cast<uint32_t>(oursObj->mMessageIds.size()));
    origDtor(origObj);
    oursObj->~Self();

    // 4-way populated cross-side ctor/dtor lifetime test.
    FakeWinObj win("win");
    Fake optGrp1("grp1"), optGrp2("grp2");
    AddRefHandlers(optGrp1);
    AddRefHandlers(optGrp2);
    Run4WayLifetime<Self, kRvaSubCtor, kRvaSubDtor>(ctx, "sub.4way", [&](Self *obj) {
        obj->mWindow = static_cast<ifaces::cIGZWin *>(win.get());
        obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
            static_cast<cITSWinProcOptionGroup *>(optGrp1.get())));
        obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
            static_cast<cITSWinProcOptionGroup *>(optGrp2.get())));
        obj->mMessageIds.insert(0x1111u);
        obj->mMessageIds.insert(0x2222u);
    });

    // DeletingDestructor (flags=0 and flags=1) via vtable slot 5 and direct adapter.
    for (uint32_t flags : {0u, 1u}) {
        std::vector<std::string> origLog, oursLog;
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            difftest::AllocationCounter allocs;
            void *mem = ::operator new(sizeof(Self));
            Self *obj = side == 0 ? origCtor(mem) : new (mem) Self();
            obj->mWindow = static_cast<ifaces::cIGZWin *>(win.get());
            if (side == 0) origDelDtor(obj, flags);
            else cTSWinProcOptionsSubPanelAdapters::DeletingDestructor(obj, nullptr, flags);
            if ((flags & 1u) == 0) ::operator delete(mem, sizeof(Self));
            CheckEq(ctx, "sub.deldtor.blocks", static_cast<uint32_t>(allocs.Blocks()), 0u);
            (side == 0 ? origLog : oursLog) = gLog;
        }
        SameLogs(ctx, "sub.deldtor", origLog, oursLog);
    }

    // DeletingDestructor via vtable slot 5 (flags=1).
    {
        difftest::AllocationCounter allocs;
        void *memO = ::operator new(sizeof(Self));
        void *memU = ::operator new(sizeof(Self));
        Self *o = origCtor(memO);
        Self *u = new (memU) Self();
        CallSlot<Self *>(o, 5, 1u);
        CallSlot<Self *>(u, 5, 1u);
        CheckEq(ctx, "sub.deldtor.vt.blocks", static_cast<uint32_t>(allocs.Blocks()), 0u);
    }
}

DIFF_TEST(ui_win_proc_options_a_subpanel_methods, 0x649c59)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    ComScript com;
    ComScriptScope comScope(&com);
    shape::StandIn comStandIn{0x1ae18d, &GZCOM, &StandGZCOM};

    using Self = cTSWinProcOptionsSubPanel;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(kRvaSubCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaSubDtor);

    // QueryInterface on all 3 faces (+0, +8, +12), GetWindow, DoMessage.
    {
        alignas(Self) uint8_t bo[sizeof(Self)], bu[sizeof(Self)];
        Self *o = origCtor(bo);
        Self *u = new (bu) Self();
        const uint32_t iids[] = {cITSWinProcOptionsSubPanel::kIID, cIGZWinProc::kIid, 1u, 0xdeadbeefu};
        for (int faceOff : {0, 8, 12}) {
            void *fo = reinterpret_cast<uint8_t *>(o) + faceOff;
            void *fu = reinterpret_cast<uint8_t *>(u) + faceOff;
            CheckEqBool(ctx, "sub.qi.null", CallSlot<bool>(fo, 0, iids[0], static_cast<void **>(nullptr)),
                        CallSlot<bool>(fu, 0, iids[0], static_cast<void **>(nullptr)));
            for (uint32_t iid : iids) {
                void *po = reinterpret_cast<void *>(0x1111);
                void *pu = reinterpret_cast<void *>(0x1111);
                const bool ro = CallSlot<bool>(fo, 0, iid, &po);
                const bool ru = CallSlot<bool>(fu, 0, iid, &pu);
                CheckEqBool(ctx, "sub.qi.ret", ro, ru);
                CheckEq(ctx, "sub.qi.ref", ReadU32(o, 4), ReadU32(u, 4));
                if (ro) {
                    CheckEq(ctx, "sub.qi.off", static_cast<uint32_t>(static_cast<uint8_t *>(po) - bo),
                            static_cast<uint32_t>(static_cast<uint8_t *>(pu) - bu));
                }
            }
        }
        // DoMessage (+12 slot 3) & GetWindow (+8 slot 5).
        CheckEqBool(ctx, "sub.domsg", CallSlot<bool>(bo + 12, 3, static_cast<void *>(nullptr)),
                    CallSlot<bool>(bu + 12, 3, static_cast<void *>(nullptr)));
        CheckEq(ctx, "sub.getwin.null", U(CallSlot<void *>(bo + 8, 5)), U(CallSlot<void *>(bu + 8, 5)));
        origDtor(o);
        u->~Self();
    }

    // OnGenMessage5 / RegisterOptionGroups / Update / SetShown / OnGenMessage6 (vtable + direct adapters).
    FakeWinObj panelWin("panelWin");
    Fake host0("host0"), host1("host1"), host2("host2"), host3("host3"), host4("host4");
    Fake optGrp1("grp1"), optGrp2("grp2"), optGrp3("grp3"), optGrp4("grp4");
    Fake proc2("proc2"), proc3("proc3"), proc4("proc4");
    for (Fake *f : {&host0, &host1, &host2, &host3, &host4, &optGrp1, &optGrp2, &optGrp3, &optGrp4, &proc2, &proc3,
                    &proc4}) {
        AddRefHandlers(*f);
    }
    // 0xa0: GetClassObject fails; 0xa1: QI(cIGZWinProc) fails; 0xa2: SetWinProc fails; 0xa3 & 0xa4: succeed!
    panelWin.ifaces[{0xa0, cIGZWinProcHost::kIID}] = &host0;
    panelWin.ifaces[{0xa1, cIGZWinProcHost::kIID}] = &host1;
    panelWin.ifaces[{0xa2, cIGZWinProcHost::kIID}] = &host2;
    panelWin.ifaces[{0xa3, cIGZWinProcHost::kIID}] = &host3;
    panelWin.ifaces[{0xa4, cIGZWinProcHost::kIID}] = &host4;
    optGrp2.On(0, 2, [&proc2](void *, const uint32_t *a) {
        if (a[0] == cIGZWinProc::kIid) {
            WriteOut(a[1], proc2.get());
            LogNC("proc2.AddRef");
            return 1u;
        }
        return 0u;
    });
    optGrp3.On(0, 2, [&proc3](void *, const uint32_t *a) {
        if (a[0] == cIGZWinProc::kIid) {
            WriteOut(a[1], proc3.get());
            LogNC("proc3.AddRef");
            return 1u;
        }
        return 0u;
    });
    optGrp4.On(0, 2, [&proc4](void *, const uint32_t *a) {
        if (a[0] == cIGZWinProc::kIid) {
            WriteOut(a[1], proc4.get());
            LogNC("proc4.AddRef");
            return 1u;
        }
        return 0u;
    });
    host2.On(7, 1, [](void *, const uint32_t *) {
        LogNC("host2.SetWinProc->0");
        return 0u;
    });
    host3.On(7, 1, [](void *, const uint32_t *) {
        LogNC("host3.SetWinProc->1");
        return 1u;
    });
    host4.On(7, 1, [](void *, const uint32_t *) {
        LogNC("host4.SetWinProc->1");
        return 1u;
    });
    optGrp3.On(3, 0, [](void *, const uint32_t *) {
        LogNC("grp3.Update");
        return 0u;
    });
    optGrp4.On(3, 0, [](void *, const uint32_t *) {
        LogNC("grp4.Update");
        return 0u;
    });

    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            com.results = {{false, nullptr}, {true, &optGrp1}, {true, &optGrp2}, {true, &optGrp3}, {true, &optGrp4}};
            com.cursor = 0;
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            obj->mMessageIds.insert(0x5555u);
            WindowMessage msg{};

            // 1. RegisterOptionGroups with null mWindow -> early return.
            if (side == 0) ctx.Original<void(__thiscall *)(Self *)>(kRvaSubRegGroups)(obj);
            else if (viaAdapter) cTSWinProcOptionsSubPanelAdapters::RegisterOptionGroups(obj);
            else obj->RegisterOptionGroups();

            // 2. OnGenMessage5 with null window -> false.
            bool rNull = false;
            if (side == 0) {
                rNull = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaSubMsg5)(
                                         obj, nullptr, &msg)
                                   : CallSlot<bool>(obj, 6, static_cast<void *>(nullptr), &msg);
            } else {
                rNull = viaAdapter ? cTSWinProcOptionsSubPanelAdapters::OnGenMessage5(obj, nullptr, nullptr, &msg)
                                   : CallSlot<bool>(obj, 6, static_cast<void *>(nullptr), &msg);
            }
            LogNC("msg5.null=" + N(rNull ? 1u : 0u));

            // 3. SetShown(false) & SetShown(true) while mWindow == nullptr.
            auto *face8 = static_cast<cITSWinProcOptionsSubPanel *>(obj);
            if (side == 0) {
                auto fn = ctx.Original<void(__thiscall *)(void *, bool)>(kRvaSubSetShown);
                if (viaAdapter) { fn(face8, false); fn(face8, true); }
                else { CallSlot<void>(face8, 4, false); CallSlot<void>(face8, 4, true); }
            } else {
                auto *f8 = static_cast<cITSWinProcOptionsSubPanel *>(obj);
                if (viaAdapter) {
                    cTSWinProcOptionsSubPanelAdapters::SetShown(f8, nullptr, false);
                    cTSWinProcOptionsSubPanelAdapters::SetShown(f8, nullptr, true);
                } else {
                    CallSlot<void>(face8, 4, false);
                    CallSlot<void>(face8, 4, true);
                }
            }

            // 4. OnGenMessage5 with panelWin -> true, attaches 2 option groups.
            bool rOk = false;
            if (side == 0) {
                rOk = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaSubMsg5)(
                                       obj, panelWin.get(), &msg)
                                 : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
            } else {
                rOk = viaAdapter ? cTSWinProcOptionsSubPanelAdapters::OnGenMessage5(
                                       obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                 : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
            }
            LogNC("msg5.ok=" + N(rOk ? 1u : 0u) + ",groups=" + N(uint32_t(obj->mOptionGroups.size())));
            CheckEq(ctx, "sub.getwin.set", U(CallSlot<void *>(face8, 5)), U(panelWin.get()));

            // Insert a null slot in mOptionGroups to test null-guard in Update().
            obj->mOptionGroups.emplace_back();
            if (side == 0) {
                if (viaAdapter) ctx.Original<void(__thiscall *)(void *)>(kRvaSubUpdate)(face8);
                else CallSlot<void>(face8, 3);
            } else {
                if (viaAdapter) cTSWinProcOptionsSubPanelAdapters::Update(static_cast<cITSWinProcOptionsSubPanel *>(obj));
                else CallSlot<void>(face8, 3);
            }

            // 5. SetShown(true) & SetShown(false) with mWindow set.
            if (side == 0) {
                auto fn = ctx.Original<void(__thiscall *)(void *, bool)>(kRvaSubSetShown);
                if (viaAdapter) { fn(face8, true); fn(face8, false); }
                else { CallSlot<void>(face8, 4, true); CallSlot<void>(face8, 4, false); }
            } else {
                auto *f8 = static_cast<cITSWinProcOptionsSubPanel *>(obj);
                if (viaAdapter) {
                    cTSWinProcOptionsSubPanelAdapters::SetShown(f8, nullptr, true);
                    cTSWinProcOptionsSubPanelAdapters::SetShown(f8, nullptr, false);
                } else {
                    CallSlot<void>(face8, 4, true);
                    CallSlot<void>(face8, 4, false);
                }
            }

            // 6. OnGenMessage6 clears window, notifications, groups.
            bool r6 = false;
            if (side == 0) {
                r6 = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaSubMsg6)(
                                      obj, panelWin.get(), &msg)
                                : CallSlot<bool>(obj, 7, panelWin.get(), &msg);
            } else {
                r6 = viaAdapter ? cTSWinProcOptionsSubPanelAdapters::OnGenMessage6(
                                      obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                : CallSlot<bool>(obj, 7, panelWin.get(), &msg);
            }
            LogNC("msg6=" + N(r6 ? 1u : 0u) + ",groups=" + N(uint32_t(obj->mOptionGroups.size())) +
                  ",win=" + N(obj->mWindow.Get() ? 1u : 0u));

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "sub.methods.adapter" : "sub.methods.vt", logs[0], logs[1]);
    }
}

// ============================================================================
// 2. cTSWinProcOptionsPanelHouse
// ============================================================================

DIFF_TEST(ui_win_proc_options_a_house, 0x6514e0)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    ComScript com;
    ComScriptScope comScope(&com);
    shape::StandIn comStandIn{0x1ae18d, &GZCOM, &StandGZCOM};

    using Self = cTSWinProcOptionsPanelHouse;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using CreateFn = void *(__cdecl *)();
    auto origCtor = ctx.Original<CtorFn>(kRvaHouseCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaHouseDtor);

    // 4-way populated lifetime test.
    FakeWinObj panelWin("panelWin"), subWin("subWin");
    Fake grp("grp");
    AddRefHandlers(grp);
    grp.On(3, 0, [](void *, const uint32_t *) {
        LogNC("grp.Update");
        return 0u;
    });
    Run4WayLifetime<Self, kRvaHouseCtor, kRvaHouseDtor>(ctx, "house.4way", [&](Self *obj) {
        obj->mWindow = static_cast<ifaces::cIGZWin *>(subWin.get());
        obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
        obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
            static_cast<cITSWinProcOptionGroup *>(grp.get())));
        obj->mMessageIds.insert(0x3333u);
    });

    // Factory Create() (0x65159b) + DeletingDestructor (0x65157c).
    {
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter allocs;
            void *face = side == 0 ? ctx.Original<CreateFn>(kRvaHouseCreate)()
                                   : static_cast<void *>(Self::Create());
            void *primary = nullptr;
            CheckEqBool(ctx, "house.create.qi", CallSlot<bool>(face, 0, cIGZWinProc::kIid, &primary), true);
            CheckEq(ctx, "house.create.off",
                    static_cast<uint32_t>(static_cast<uint8_t *>(face) - static_cast<uint8_t *>(primary)), 0x28u);
            CallSlot<uint32_t>(primary, 2); // Release deletes object
            CheckEq(ctx, "house.create.blocks", static_cast<uint32_t>(allocs.Blocks()), 0u);
        }
        // DeletingDestructor (0x65157c) differential check on populated objects (flags=0, flags=1, and vtable slot 5).
        RunDeletingDtorCheck<Self, kRvaHouseCtor, kRvaHouseDelDtor>(
            ctx, "house.deldtor", &cTSWinProcOptionsPanelHouseAdapters::DeletingDestructor, [&](Self *obj) {
                obj->mWindow = static_cast<ifaces::cIGZWin *>(subWin.get());
                obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
                obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
                    static_cast<cITSWinProcOptionGroup *>(grp.get())));
                obj->mMessageIds.insert(0x3333u);
            });
    }

    // QueryInterface on all 4 faces (+0, +8, +12, +40) + adapter.
    {
        alignas(Self) uint8_t bo[sizeof(Self)], bu[sizeof(Self)];
        Self *o = origCtor(bo);
        Self *u = new (bu) Self();
        const uint32_t iids[] = {cITSWinProcOptionsPanelHouse::kIID, cITSWinProcOptionsSubPanel::kIID, 1u, 0x9999u};
        for (int faceOff : {0, 8, 12, 40}) {
            CheckEqBool(ctx, "house.qi.null",
                        CallSlot<bool>(bo + faceOff, 0, iids[0], static_cast<void **>(nullptr)),
                        CallSlot<bool>(bu + faceOff, 0, iids[0], static_cast<void **>(nullptr)));
            for (uint32_t iid : iids) {
                void *po = nullptr, *pu = nullptr;
                const bool ro = CallSlot<bool>(bo + faceOff, 0, iid, &po);
                const bool ru = CallSlot<bool>(bu + faceOff, 0, iid, &pu);
                CheckEqBool(ctx, "house.qi.ret", ro, ru);
                CheckEq(ctx, "house.qi.ref", ReadU32(o, 4), ReadU32(u, 4));
                if (ro) {
                    CheckEq(ctx, "house.qi.off", static_cast<uint32_t>(static_cast<uint8_t *>(po) - bo),
                            static_cast<uint32_t>(static_cast<uint8_t *>(pu) - bu));
                }
            }
        }
        void *pa = nullptr, *pb = nullptr;
        CheckEqBool(ctx, "house.qi.adapter",
                    ctx.Original<bool(__thiscall *)(Self *, uint32_t, void **)>(kRvaHouseQI)(
                        o, cITSWinProcOptionsPanelHouse::kIID, &pa),
                    cTSWinProcOptionsPanelHouseAdapters::QueryInterface(
                        u, nullptr, cITSWinProcOptionsPanelHouse::kIID, &pb));
        CheckEq(ctx, "house.qi.adapter.ref", ReadU32(o, 4), ReadU32(u, 4));
        origDtor(o);
        u->~Self();
    }

    // Wire buttons for radio pairs 0x11/0x12 and 0x21/0x22.
    FakeBtnObj btn11("btn11"), btn12("btn12"), btn21("btn21"), btn22("btn22");
    panelWin.ifaces[{0x11, cIGZWinBtn::kIID}] = &btn11.fake;
    panelWin.ifaces[{0x12, cIGZWinBtn::kIID}] = &btn12.fake;
    panelWin.ifaces[{0x21, cIGZWinBtn::kIID}] = &btn21.fake;
    panelWin.ifaces[{0x22, cIGZWinBtn::kIID}] = &btn22.fake;

    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            w.cells.Set(kCellSimSystem, w.simSys.get());
            w.simSys.freeWill = 0;
            w.simSys.flagA9 = 1;
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            WindowMessage msg{};

            // SelectRadioButton with null mPanelWindow.
            if (side == 0) {
                if (viaAdapter) ctx.Original<void(__thiscall *)(Self *, uint32_t)>(kRvaHouseSelect)(obj, 0x11);
                else CallSlot<void>(obj, 26, 0x11u);
            } else {
                if (viaAdapter) cTSWinProcOptionsPanelHouseAdapters::SelectRadioButton(obj, nullptr, 0x11);
                else CallSlot<void>(obj, 26, 0x11u);
            }

            // OnGenMessage5.
            bool r5 = false;
            if (side == 0) {
                r5 = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaHouseMsg5)(
                                      obj, panelWin.get(), &msg)
                                : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
            } else {
                r5 = viaAdapter ? cTSWinProcOptionsPanelHouseAdapters::OnGenMessage5(
                                      obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
            }
            LogNC("house.msg5=" + N(r5 ? 1u : 0u));
            obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
                static_cast<cITSWinProcOptionGroup *>(grp.get())));

            // OnCommand (folded 0x5d6cc9): non-click vs click.
            msg.param1 = 0x1234u;
            msg.param2 = 0x11u;
            LogNC("house.cmd.other=" + N(CallSlot<bool>(obj, 13, panelWin.get(), &msg) ? 1u : 0u));
            msg.param1 = Self::kCommandButtonClick;
            LogNC("house.cmd.click=" + N(CallSlot<bool>(obj, 13, panelWin.get(), &msg) ? 1u : 0u));

            // OnButtonClick for all 6 cases (with simSys non-null, then null).
            for (int hasSim : {1, 0}) {
                w.cells.Set(kCellSimSystem, hasSim ? w.simSys.get() : nullptr);
                for (uint32_t id : {0x11u, 0x12u, 0x21u, 0x22u, 0xaabbccddu, 0x999u}) {
                    msg.param2 = id;
                    bool rc = false;
                    if (side == 0) {
                        rc = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(
                                              kRvaHouseClick)(obj, panelWin.get(), &msg)
                                        : CallSlot<bool>(obj, 25, panelWin.get(), &msg);
                    } else {
                        rc = viaAdapter ? cTSWinProcOptionsPanelHouseAdapters::OnButtonClick(
                                              obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                        : CallSlot<bool>(obj, 25, panelWin.get(), &msg);
                    }
                    LogNC("click(" + Hex(id) + ")=" + N(rc ? 1u : 0u));
                }
                // ResetDefaults direct/vt.
                if (side == 0) {
                    if (viaAdapter) ctx.Original<void(__thiscall *)(Self *)>(kRvaHouseReset)(obj);
                    else CallSlot<void>(obj, 27);
                } else {
                    if (viaAdapter) cTSWinProcOptionsPanelHouseAdapters::ResetDefaults(obj);
                    else CallSlot<void>(obj, 27);
                }
            }

            // Update across all 4 (freeWill, flagA9) states + null simSys.
            auto *face8 = static_cast<cITSWinProcOptionsSubPanel *>(obj);
            w.cells.Set(kCellSimSystem, w.simSys.get());
            const uint8_t boolVals[] = {0, 1};
            for (uint8_t fw : boolVals) {
                for (uint8_t fa : boolVals) {
                    w.simSys.freeWill = fw;
                    w.simSys.flagA9 = fa;
                    if (side == 0) {
                        if (viaAdapter) ctx.Original<void(__thiscall *)(void *)>(kRvaHouseUpdate)(face8);
                        else CallSlot<void>(face8, 3);
                    } else {
                        if (viaAdapter)
                            cTSWinProcOptionsPanelHouseAdapters::Update(static_cast<cITSWinProcOptionsSubPanel *>(obj));
                        else CallSlot<void>(face8, 3);
                    }
                }
            }

            // OnGenMessage6 (folded 0x6514c0).
            LogNC("house.msg6=" + N(CallSlot<bool>(obj, 7, panelWin.get(), &msg) ? 1u : 0u) +
                  ",pwin=" + N(obj->mPanelWindow.Get() ? 1u : 0u));

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "house.adapter" : "house.vt", logs[0], logs[1]);
    }
}

// ============================================================================
// 3. cTSWinProcOptionsPanelGameplay
// ============================================================================

DIFF_TEST(ui_win_proc_options_a_gameplay, 0x650bd2)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    ComScript com;
    ComScriptScope comScope(&com);
    shape::StandIn comStandIn{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn customDlgCtor{0x769d5b, const_cast<uint8_t *>(&cTSWinProcCustomObjectDialog_Constructor),
                                 &FakeCustomObjDialog::Construct};

    using Self = cTSWinProcOptionsPanelGameplay;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using CreateFn = void *(__cdecl *)();
    auto origCtor = ctx.Original<CtorFn>(kRvaGameCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaGameDtor);

    // 4-way populated lifetime test.
    FakeWinObj panelWin("panelWin"), subWin("subWin");
    Fake grp("grp");
    AddRefHandlers(grp);
    grp.On(3, 0, [](void *, const uint32_t *) {
        LogNC("grp.Update");
        return 0u;
    });
    Run4WayLifetime<Self, kRvaGameCtor, kRvaGameDtor>(ctx, "gameplay.4way", [&](Self *obj) {
        obj->mWindow = static_cast<ifaces::cIGZWin *>(subWin.get());
        obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
        obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
            static_cast<cITSWinProcOptionGroup *>(grp.get())));
        obj->mMessageIds.insert(0x4444u);
    });

    // Factory Create() (0x650c8d) + DeletingDestructor (0x650c6e).
    {
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter allocs;
            void *face = side == 0 ? ctx.Original<CreateFn>(kRvaGameCreate)()
                                   : static_cast<void *>(Self::Create());
            void *primary = nullptr;
            CheckEqBool(ctx, "gameplay.create.qi", CallSlot<bool>(face, 0, cIGZWinProc::kIid, &primary), true);
            CheckEq(ctx, "gameplay.create.off",
                    static_cast<uint32_t>(static_cast<uint8_t *>(face) - static_cast<uint8_t *>(primary)), 0x28u);
            CallSlot<uint32_t>(primary, 2);
            CheckEq(ctx, "gameplay.create.blocks", static_cast<uint32_t>(allocs.Blocks()), 0u);
        }
        // DeletingDestructor (0x650c6e) differential check on populated objects (flags=0, flags=1, and vtable slot 5).
        RunDeletingDtorCheck<Self, kRvaGameCtor, kRvaGameDelDtor>(
            ctx, "gameplay.deldtor", &cTSWinProcOptionsPanelGameplayAdapters::DeletingDestructor, [&](Self *obj) {
                obj->mWindow = static_cast<ifaces::cIGZWin *>(subWin.get());
                obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
                obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
                    static_cast<cITSWinProcOptionGroup *>(grp.get())));
                obj->mMessageIds.insert(0x4444u);
            });
    }

    // QueryInterface on all 4 faces (+0, +8, +12, +40) + adapter.
    {
        alignas(Self) uint8_t bo[sizeof(Self)], bu[sizeof(Self)];
        Self *o = origCtor(bo);
        Self *u = new (bu) Self();
        const uint32_t iids[] = {cITSWinProcOptionsPanelGameplay::kIID, cITSWinProcOptionsSubPanel::kIID, 1u, 0x8888u};
        for (int faceOff : {0, 8, 12, 40}) {
            CheckEqBool(ctx, "gameplay.qi.null",
                        CallSlot<bool>(bo + faceOff, 0, iids[0], static_cast<void **>(nullptr)),
                        CallSlot<bool>(bu + faceOff, 0, iids[0], static_cast<void **>(nullptr)));
            for (uint32_t iid : iids) {
                void *po = nullptr, *pu = nullptr;
                const bool ro = CallSlot<bool>(bo + faceOff, 0, iid, &po);
                const bool ru = CallSlot<bool>(bu + faceOff, 0, iid, &pu);
                CheckEqBool(ctx, "gameplay.qi.ret", ro, ru);
                CheckEq(ctx, "gameplay.qi.ref", ReadU32(o, 4), ReadU32(u, 4));
                if (ro) {
                    CheckEq(ctx, "gameplay.qi.off", static_cast<uint32_t>(static_cast<uint8_t *>(po) - bo),
                            static_cast<uint32_t>(static_cast<uint8_t *>(pu) - bu));
                }
            }
        }
        void *pa = nullptr, *pb = nullptr;
        CheckEqBool(ctx, "gameplay.qi.adapter",
                    ctx.Original<bool(__thiscall *)(Self *, uint32_t, void **)>(kRvaGameQI)(
                        o, cITSWinProcOptionsPanelGameplay::kIID, &pa),
                    cTSWinProcOptionsPanelGameplayAdapters::QueryInterface(
                        u, nullptr, cITSWinProcOptionsPanelGameplay::kIID, &pb));
        CheckEq(ctx, "gameplay.qi.adapter.ref", ReadU32(o, 4), ReadU32(u, 4));
        origDtor(o);
        u->~Self();
    }

    // OpenKissingPointsCodesDialog (0x651162): all null-guard combinations + success.
    {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            auto call = [&]() {
                if (side == 0) ctx.Original<void(__cdecl *)()>(kRvaGameKissing)();
                else Self::OpenKissingPointsCodesDialog();
            };
            w.haveUISvcMgr = false; call();
            w.haveUISvcMgr = true; w.haveDialogMgr = false; call();
            w.haveDialogMgr = true; w.haveKissingDlg = false; call();
            w.haveKissingDlg = true; call();
            logs[side] = gLog;
        }
        SameLogs(ctx, "gameplay.kissing", logs[0], logs[1]);
    }

    // Wire children for OnGenMessage5 / OnButtonClick / ResetDefaults / Update.
    FakeWinObj lockedGrp("lockedGrp"), activeGrp("activeGrp"), shaderGrp("shaderGrp"), kissingBtnWin("kissingBtn");
    FakeWinObj sh0("sh0"), sh1("sh1"), sh2("sh2");
    shaderGrp.children[0] = &sh0;
    shaderGrp.children[1] = &sh1;
    shaderGrp.children[2] = &sh2;
    FakeBtnObj btnDis("btnDis"), btnEn("btnEn"), btnFwOn("btnFwOn"), btnFwOff("btnFwOff");
    panelWin.children[Self::kChildLockedGroup] = &lockedGrp;
    panelWin.children[Self::kChildActiveGroup] = &activeGrp;
    panelWin.children[Self::kChildShaderOptionsGroup] = &shaderGrp;
    panelWin.children[Self::kBtnKissingPointsCodes] = &kissingBtnWin;
    panelWin.ifaces[{Self::kBtnDisabledWhenUnlocked, cIGZWinBtn::kIID}] = &btnDis.fake;
    panelWin.ifaces[{Self::kBtnEnabledWhenUnlocked, cIGZWinBtn::kIID}] = &btnEn.fake;
    panelWin.ifaces[{Self::kBtnFreeWillOn, cIGZWinBtn::kIID}] = &btnFwOn.fake;
    panelWin.ifaces[{Self::kBtnFreeWillOff, cIGZWinBtn::kIID}] = &btnFwOff.fake;
    panelWin.ifaces[{Self::kChildShaderOptionsGroup, Self::kIidGZWin}] = &shaderGrp.fake;
    w.resMgr.Put(0xcb, 1, "TipsTitle");
    w.resMgr.Put(0xcb, 2, "TipsBody");
    w.configMgr.defaultBool["SimInBackground"] = 1;
    w.configMgr.defaultBool["edgeScrolling"] = 1;
    w.configMgr.defaultBool["quickTips"] = 0;
    w.configMgr.defaultBool["autoLogin"] = 0;
    w.configMgr.defaultBool["allowCustomContent"] = 1;
    w.configMgr.defaultBool["displayCustomObjectInfo"] = 1;
    w.configMgr.defaultBool["rotateCameraSims1Mode"] = 1;
    w.configMgr.defaultBool["clickableLotImposters"] = 1;
    w.configMgr.defaultU32["neighborhoodPropFadeDistance"] = 3;
    w.configMgr.savedOpts["EnableNeighborhoodOccupantsInLot"] = 1;
    w.configMgr.savedOpts["EnableLotImpostersInLot"] = 2;
    w.configMgr.savedOpts["LotSkirtSizeIncrease"] = 3;

    // OnGenMessage5 matrix: controller null, 4 locked modes, unlocked+panelMode 1, unlocked+panelMode 0, shader combos.
    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            struct Case { bool hasCtrl; uint32_t mode; int32_t pmode; uint8_t sh; uint32_t ps; };
            const Case cases[] = {
                {false, 0, 0, 0, 0},
                {true, Self::kModeIdA, 0, 0, 2},
                {true, Self::kModeNeighborhood, 0, 1, 1},
                {true, Self::kModeIdC, 0, 1, 2},
                {true, Self::kModeIdD, 0, 1, 3},
                {true, 0x11111111u, 1, 1, 2},
                {true, 0x11111111u, 0, 1, 2},
            };
            for (const auto &c : cases) {
                w.haveController = c.hasCtrl;
                w.modeId = c.mode;
                w.panelMode = c.pmode;
                w.settings.boolvals["useShaders"] = c.sh;
                w.settings.u32vals["hwMajorPSVersion"] = c.ps;
                lockedGrp.flags = activeGrp.flags = shaderGrp.flags = 0;
                kissingBtnWin.flags = 1; // visible -> toggled off
                alignas(Self) uint8_t buf[sizeof(Self)];
                Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
                WindowMessage msg{};
                bool r5 = false;
                if (side == 0) {
                    r5 = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaGameMsg5)(
                                          obj, panelWin.get(), &msg)
                                    : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
                } else {
                    r5 = viaAdapter ? cTSWinProcOptionsPanelGameplayAdapters::OnGenMessage5(
                                          obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                    : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
                }
                LogNC("gp.msg5=" + N(r5 ? 1u : 0u));
                // Folded OnGenMessage6 (0x6514c0).
                LogNC("gp.msg6=" + N(CallSlot<bool>(obj, 7, panelWin.get(), &msg) ? 1u : 0u));
                if (side == 0) origDtor(obj);
                else obj->~Self();
            }
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "gameplay.msg5.adapter" : "gameplay.msg5.vt", logs[0], logs[1]);
    }

    // OnCommand, OnButtonClick (all 7 branches), ResetDefaults, Update (all branches).
    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            w.haveController = false;
            w.haveUISvcMgr = w.haveDialogMgr = w.haveKissingDlg = true;
            w.cells.Set(kCellSimSystem, w.simSys.get());
            w.cells.Set(kCellOptionMask, 0x00010080u);
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            WindowMessage msg{};
            CallSlot<bool>(obj, 6, panelWin.get(), &msg);
            obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
                static_cast<cITSWinProcOptionGroup *>(grp.get())));

            // Folded OnCommand (0x5d6cc9).
            msg.param1 = 0x99u;
            msg.param2 = Self::kBtnFreeWillOn;
            LogNC("gp.cmd.other=" + N(CallSlot<bool>(obj, 13, panelWin.get(), &msg) ? 1u : 0u));
            msg.param1 = Self::kCommandButtonClick;
            LogNC("gp.cmd.click=" + N(CallSlot<bool>(obj, 13, panelWin.get(), &msg) ? 1u : 0u));

            // All OnButtonClick branches (including real 0x654b14, custom dialog 0x769d5b, kissing, reset, freeWill).
            const uint32_t btnIds[] = {
                Self::kBtnResetGameTips, Self::kBtnCustomContentDialog, Self::kBtnKissingPointsCodes,
                Self::kBtnResetDefaults, Self::kBtnFreeWillOn, Self::kBtnFreeWillOff, 0xdeadbeefu,
            };
            for (uint32_t id : btnIds) {
                msg.param2 = id;
                difftest::AllocationCounter allocs;
                bool rc = false;
                if (side == 0) {
                    rc = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaGameClick)(
                                          obj, panelWin.get(), &msg)
                                    : CallSlot<bool>(obj, 25, panelWin.get(), &msg);
                } else {
                    rc = viaAdapter ? cTSWinProcOptionsPanelGameplayAdapters::OnButtonClick(
                                          obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                    : CallSlot<bool>(obj, 25, panelWin.get(), &msg);
                }
                if (id == Self::kBtnCustomContentDialog) {
                    CheckEq(ctx, "gameplay.customdlg.blocks", static_cast<uint32_t>(allocs.Blocks()), 0u);
                }
                LogNC("gp.click(" + Hex(id) + ")=" + N(rc ? 1u : 0u));
            }

            // Null simSys paths for FreeWill buttons & ResetDefaults.
            w.cells.Set(kCellSimSystem, nullptr);
            for (uint32_t id : {Self::kBtnFreeWillOn, Self::kBtnFreeWillOff}) {
                msg.param2 = id;
                CallSlot<bool>(obj, 25, panelWin.get(), &msg);
            }
            if (side == 0) {
                if (viaAdapter) ctx.Original<void(__thiscall *)(Self *)>(kRvaGameReset)(obj);
                else CallSlot<void>(obj, 26);
            } else {
                if (viaAdapter) cTSWinProcOptionsPanelGameplayAdapters::ResetDefaults(obj);
                else CallSlot<void>(obj, 26);
            }

            // Update branches: simSys null/0/1, HasOptionBits(0x80) 0/1, IsChildVisible 0/1, child iface found/missing.
            auto *face8 = static_cast<cITSWinProcOptionsSubPanel *>(obj);
            auto runUpdate = [&]() {
                if (side == 0) {
                    if (viaAdapter) ctx.Original<void(__thiscall *)(void *)>(kRvaGameUpdate)(face8);
                    else CallSlot<void>(face8, 3);
                } else {
                    if (viaAdapter)
                        cTSWinProcOptionsPanelGameplayAdapters::Update(static_cast<cITSWinProcOptionsSubPanel *>(obj));
                    else CallSlot<void>(face8, 3);
                }
            };
            w.cells.Set(kCellOptionMask, 0x00000080u); // bit set -> skip shader disable
            w.cells.Set(kCellSimSystem, w.simSys.get());
            w.simSys.freeWill = 0; runUpdate();
            w.simSys.freeWill = 1; runUpdate();

            w.cells.Set(kCellOptionMask, 0x00001000u); // non-zero cached mask with bit 0x80 clear -> check 0x935195
            shaderGrp.flags = 0; runUpdate(); // not visible
            shaderGrp.flags = 1; // visible -> disables children 0, 1, 2
            sh0.flags = sh1.flags = sh2.flags = 2; // enabled -> SetFlag(2, 0) fires
            runUpdate();
            // Also test GetChildInterfaceRecursive(0xab) returning false when visible.
            panelWin.ifaces.erase({Self::kChildShaderOptionsGroup, Self::kIidGZWin});
            runUpdate();
            panelWin.ifaces[{Self::kChildShaderOptionsGroup, Self::kIidGZWin}] = &shaderGrp.fake;

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "gameplay.ops.adapter" : "gameplay.ops.vt", logs[0], logs[1]);
    }
}

// ============================================================================
// 4. cTSWinProcOptionsPanelCamera
// ============================================================================

DIFF_TEST(ui_win_proc_options_a_camera_lifecycle_and_filter, 0x651834)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    StopwatchScope sw(ctx);

    using Self = cTSWinProcOptionsPanelCamera;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using CreateFn = void *(__cdecl *)();
    auto origCtor = ctx.Original<CtorFn>(kRvaCamCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaCamDtor);

    // Constructor layout check.
    // Narrowing: +0x40..+0x47 (mMaxRecordingSeconds DEVIATION(init) + alignas(8) pad) and +0x4c..+0x4f
    // (cRZStopwatch::mUnused unwritten by 0x1c9030) are excluded from the raw byte comparison.
    {
        alignas(Self) uint8_t bo[sizeof(Self)], bu[sizeof(Self)];
        std::memset(bo, 0xbb, sizeof bo);
        std::memset(bu, 0xbb, sizeof bu);
        Self *o = origCtor(bo);
        Self *u = new (bu) Self();
        CheckEq(ctx, "cam.ref", ReadU32(o, 4), ReadU32(u, 4));
        CheckMem(ctx, "cam.ptrs", bo + 0x30, bu + 0x30, 0x10);
        CheckEq(ctx, "cam.sw.mode", static_cast<uint32_t>(o->mRepeatTimer.mMode),
                static_cast<uint32_t>(u->mRepeatTimer.mMode));
        CheckMem(ctx, "cam.sw.times", bo + 0x50, bu + 0x50, 0x10);
        origDtor(o);
        u->~Self();
    }

    // 4-way populated cross-side ctor/dtor lifetime test.
    FakeWinObj subWin("subWin"), panelWin("panelWin");
    FakeTextEditObj edit("edit");
    FakeBtnObj upBtn("upBtn"), downBtn("downBtn");
    Fake grp("grp");
    AddRefHandlers(grp);
    Run4WayLifetime<Self, kRvaCamCtor, kRvaCamDtor>(ctx, "camera.4way", [&](Self *obj) {
        obj->mWindow = static_cast<ifaces::cIGZWin *>(subWin.get());
        obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
        obj->mDurationEdit = static_cast<cIGZWinTextEdit *>(edit.get());
        obj->mUpButton = static_cast<cIGZWinBtn *>(upBtn.get());
        obj->mDownButton = static_cast<cIGZWinBtn *>(downBtn.get());
        obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
            static_cast<cITSWinProcOptionGroup *>(grp.get())));
        obj->mMessageIds.insert(0x6666u);
    });

    // Factory Create() (0x651c67) + DeletingDestructor (0x651941).
    {
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter allocs;
            void *face = side == 0 ? ctx.Original<CreateFn>(kRvaCamCreate)()
                                   : static_cast<void *>(Self::Create());
            void *primary = nullptr;
            CheckEqBool(ctx, "cam.create.qi", CallSlot<bool>(face, 0, cIGZWinProc::kIid, &primary), true);
            CheckEq(ctx, "cam.create.off",
                    static_cast<uint32_t>(static_cast<uint8_t *>(face) - static_cast<uint8_t *>(primary)), 0x28u);
            CallSlot<uint32_t>(primary, 2);
            CheckEq(ctx, "cam.create.blocks", static_cast<uint32_t>(allocs.Blocks()), 0u);
        }
        // DeletingDestructor (0x651941) differential check on populated objects (flags=0, flags=1, and vtable slot 5).
        RunDeletingDtorCheck<Self, kRvaCamCtor, kRvaCamDelDtor>(
            ctx, "cam.deldtor", &cTSWinProcOptionsPanelCameraAdapters::DeletingDestructor, [&](Self *obj) {
                obj->mWindow = static_cast<ifaces::cIGZWin *>(subWin.get());
                obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
                obj->mDurationEdit = static_cast<cIGZWinTextEdit *>(edit.get());
                obj->mUpButton = static_cast<cIGZWinBtn *>(upBtn.get());
                obj->mDownButton = static_cast<cIGZWinBtn *>(downBtn.get());
                obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
                    static_cast<cITSWinProcOptionGroup *>(grp.get())));
                obj->mMessageIds.insert(0x6666u);
            });
    }

    // QueryInterface on all 5 faces (+0, +8, +12, +40, +44): confirm cIGZWinMessageFilter::kIid returns false!
    {
        alignas(Self) uint8_t bo[sizeof(Self)], bu[sizeof(Self)];
        Self *o = origCtor(bo);
        Self *u = new (bu) Self();
        const uint32_t iids[] = {
            cITSWinProcOptionsPanelCamera::kIID, cITSWinProcOptionsSubPanel::kIID,
            cIGZWinMessageFilter::kIid, 1u, 0x7777u,
        };
        for (int faceOff : {0, 8, 12, 40, 44}) {
            CheckEqBool(ctx, "cam.qi.null",
                        CallSlot<bool>(bo + faceOff, 0, iids[0], static_cast<void **>(nullptr)),
                        CallSlot<bool>(bu + faceOff, 0, iids[0], static_cast<void **>(nullptr)));
            for (uint32_t iid : iids) {
                void *po = nullptr, *pu = nullptr;
                const bool ro = CallSlot<bool>(bo + faceOff, 0, iid, &po);
                const bool ru = CallSlot<bool>(bu + faceOff, 0, iid, &pu);
                CheckEqBool(ctx, "cam.qi.ret", ro, ru);
                CheckEq(ctx, "cam.qi.ref", ReadU32(o, 4), ReadU32(u, 4));
                if (iid == cIGZWinMessageFilter::kIid) CheckEqBool(ctx, "cam.qi.nofilter", ru, false);
                if (ro) {
                    CheckEq(ctx, "cam.qi.off", static_cast<uint32_t>(static_cast<uint8_t *>(po) - bo),
                            static_cast<uint32_t>(static_cast<uint8_t *>(pu) - bu));
                }
            }
        }
        void *pa = nullptr, *pb = nullptr;
        CheckEqBool(ctx, "cam.qi.adapter",
                    ctx.Original<bool(__thiscall *)(Self *, uint32_t, void **)>(kRvaCamQI)(
                        o, cITSWinProcOptionsPanelCamera::kIID, &pa),
                    cTSWinProcOptionsPanelCameraAdapters::QueryInterface(
                        u, nullptr, cITSWinProcOptionsPanelCamera::kIID, &pb));
        CheckEq(ctx, "cam.qi.adapter.ref", ReadU32(o, 4), ReadU32(u, 4));

        // IsDigitChar (0x651caa) via vtable slot 28 and adapter.
        const uint32_t testChars[] = {static_cast<uint32_t>('/'), static_cast<uint32_t>('0'),
                                      static_cast<uint32_t>('5'), static_cast<uint32_t>('9'),
                                      static_cast<uint32_t>(':'), 0xffffffffu};
        for (uint32_t ch : testChars) {
            CheckEqBool(ctx, "cam.isdigit.vt", CallSlot<bool>(o, 28, ch), CallSlot<bool>(u, 28, ch));
            CheckEqBool(ctx, "cam.isdigit.ad", ctx.Original<bool(__thiscall *)(Self *, uint32_t)>(kRvaCamIsDigit)(o, ch),
                        cTSWinProcOptionsPanelCameraAdapters::IsDigitChar(u, nullptr, ch));
        }

        // FilterMessage (+44 slot 3, 0x651968) via vtable and adapter.
        o->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
        u->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
        for (bool viaAdapter : {false, true}) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                gFakeCounter = 5000;
                Self *obj = side == 0 ? o : u;
                void *face44 = reinterpret_cast<uint8_t *>(obj) + 44;
                for (uint32_t mid : {Self::kMsgMouseDown, 99u, Self::kMsgMouseUp}) {
                    gFakeCounter += 50;
                    WindowMessage msg{};
                    msg.id = mid;
                    bool rf = false;
                    if (side == 0) {
                        rf = viaAdapter ? ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(
                                              kRvaCamFilter)(face44, panelWin.get(), &msg)
                                        : CallSlot<bool>(face44, 3, panelWin.get(), &msg);
                    } else {
                        rf = viaAdapter ? cTSWinProcOptionsPanelCameraAdapters::FilterMessage(
                                              static_cast<cIGZWinMessageFilter *>(obj), nullptr,
                                              static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                        : CallSlot<bool>(face44, 3, panelWin.get(), &msg);
                    }
                    LogNC("filter(" + N(mid) + ")=" + N(rf ? 1u : 0u) + ",run=" +
                          N(obj->mRepeatTimer.IsRunning() ? 1u : 0u) + ",el=" + N(obj->mRepeatTimer.Elapsed()));
                }
                logs[side] = gLog;
            }
            SameLogs(ctx, viaAdapter ? "cam.filter.adapter" : "cam.filter.vt", logs[0], logs[1]);
        }

        origDtor(o);
        u->~Self();
    }
}

DIFF_TEST(ui_win_proc_options_a_camera_attach_msg_and_adjust, 0x652750)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    StopwatchScope sw(ctx);
    ComScript com;
    ComScriptScope comScope(&com);
    shape::StandIn comStandIn{0x1ae18d, &GZCOM, &StandGZCOM};

    using Self = cTSWinProcOptionsPanelCamera;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(kRvaCamCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaCamDtor);

    FakeWinObj panelWin("panelWin"), c01("c01"), c02("c02"), c03("c03"), c11("c11"), c12("c12"), c13("c13");
    FakeTextEditObj edit("edit");
    FakeBtnObj upBtn("upBtn"), downBtn("downBtn");
    panelWin.children[0x01] = &c01; panelWin.children[0x02] = &c02; panelWin.children[0x03] = &c03;
    panelWin.children[0x11] = &c11; panelWin.children[0x12] = &c12; panelWin.children[0x13] = &c13;
    panelWin.ifaces[{Self::kEditMaxRecordingSeconds, cIGZWinTextEdit::kIID}] = &edit.fake;
    panelWin.ifaces[{Self::kBtnDurationUp, cIGZWinBtn::kIID}] = &upBtn.fake;
    panelWin.ifaces[{Self::kBtnDurationDown, cIGZWinBtn::kIID}] = &downBtn.fake;

    // OnGenMessage5 (0x652750) and OnGenMessage6 (0x653216) matrix.
    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            for (int scenario = 0; scenario < 4; ++scenario) {
                w.haveSettings = (scenario != 0);
                w.settings.boolvals.clear();
                if (scenario == 1) {
                    w.settings.boolvals["chooseCameraSpecialEventEnabled"] = 0;
                    w.settings.boolvals["chooseLivePIP"] = 0;
                } else if (scenario == 2) {
                    w.settings.boolvals["chooseCameraSpecialEventEnabled"] = 1;
                    w.settings.boolvals["chooseLivePIP"] = 1;
                }
                // scenario 3: properties absent (default 1) and down button missing.
                if (scenario == 3) panelWin.ifaces.erase({Self::kBtnDurationDown, cIGZWinBtn::kIID});
                else panelWin.ifaces[{Self::kBtnDurationDown, cIGZWinBtn::kIID}] = &downBtn.fake;
                for (FakeWinObj *c : {&c01, &c02, &c03, &c11, &c12, &c13}) c->flags = 2;

                alignas(Self) uint8_t buf[sizeof(Self)];
                Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
                WindowMessage msg{};
                bool r5 = false;
                if (side == 0) {
                    r5 = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaCamMsg5)(
                                          obj, panelWin.get(), &msg)
                                    : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
                } else {
                    r5 = viaAdapter ? cTSWinProcOptionsPanelCameraAdapters::OnGenMessage5(
                                          obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                    : CallSlot<bool>(obj, 6, panelWin.get(), &msg);
                }
                LogNC("cam.msg5[" + N(scenario) + "]=" + N(r5 ? 1u : 0u) + ",sec=" + N(obj->mMaxRecordingSeconds) +
                      ",mode=" + N(obj->mRepeatTimer.mMode));

                bool r6 = false;
                if (side == 0) {
                    r6 = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaCamMsg6)(
                                          obj, panelWin.get(), &msg)
                                    : CallSlot<bool>(obj, 7, panelWin.get(), &msg);
                } else {
                    r6 = viaAdapter ? cTSWinProcOptionsPanelCameraAdapters::OnGenMessage6(
                                          obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                    : CallSlot<bool>(obj, 7, panelWin.get(), &msg);
                }
                LogNC("cam.msg6[" + N(scenario) + "]=" + N(r6 ? 1u : 0u) +
                      ",pwin=" + N(obj->mPanelWindow.Get() ? 1u : 0u) +
                      ",edit=" + N(obj->mDurationEdit.Get() ? 1u : 0u) +
                      ",up=" + N(obj->mUpButton.Get() ? 1u : 0u));

                if (side == 0) origDtor(obj);
                else obj->~Self();
            }
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "cam.attach.adapter" : "cam.attach.vt", logs[0], logs[1]);
    }
    panelWin.ifaces[{Self::kBtnDurationDown, cIGZWinBtn::kIID}] = &downBtn.fake;

    // DoWinProcMessage (0x6519a5) + AdjustMaxRecordingSeconds (0x652671) + SelectRadioButton (0x652569).
    FakeBtnObj r41("r41"), r42("r42"), r43("r43"), r44("r44");
    panelWin.ifaces[{0x41, cIGZWinBtn::kIID}] = &r41.fake;
    panelWin.ifaces[{0x42, cIGZWinBtn::kIID}] = &r42.fake;
    panelWin.ifaces[{0x43, cIGZWinBtn::kIID}] = &r43.fake;
    panelWin.ifaces[{0x44, cIGZWinBtn::kIID}] = &r44.fake;

    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            w.haveSettings = true;
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            WindowMessage msg{};
            CallSlot<bool>(obj, 6, panelWin.get(), &msg);

            auto callDoMsg = [&](WindowMessage &m) {
                if (side == 0) {
                    return viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaCamDoMsg)(
                                            obj, panelWin.get(), &m)
                                      : CallSlot<bool>(obj, 3, panelWin.get(), &m);
                }
                return viaAdapter ? cTSWinProcOptionsPanelCameraAdapters::DoWinProcMessage(
                                        obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &m)
                                  : CallSlot<bool>(obj, 3, panelWin.get(), &m);
            };
            auto callAdjust = [&](int32_t d) {
                if (side == 0) ctx.Original<void(__thiscall *)(Self *, int32_t)>(kRvaCamAdjust)(obj, d);
                else if (viaAdapter) cTSWinProcOptionsPanelCameraAdapters::AdjustMaxRecordingSeconds(obj, nullptr, d);
                else obj->AdjustMaxRecordingSeconds(d);
            };

            // AdjustMaxRecordingSeconds clamping [1, 9999] + null edit / null settings.
            obj->mMaxRecordingSeconds = 5;
            callAdjust(-10); // -> 1
            callAdjust(99999); // -> 9999
            callAdjust(-9); // -> 9990
            w.haveSettings = false;
            callAdjust(5); // -> 9995 (no settings)
            w.haveSettings = true;

            // Tick (0x1c): not running, <300, 301 odd, 300 even (up pressed, down pressed, neither).
            obj->mMaxRecordingSeconds = 50;
            msg = {};
            msg.id = Self::kMsgTick;
            callDoMsg(msg); // not running
            gFakeCounter = 1000;
            obj->mRepeatTimer.Restart();
            gFakeCounter = 1299; callDoMsg(msg); // < 300
            gFakeCounter = 1301; upBtn.styles = cIGZWinBtn::kStylePressed; callDoMsg(msg); // odd
            gFakeCounter = 1300; callDoMsg(msg); // up pressed -> +1
            upBtn.styles = 0; downBtn.styles = cIGZWinBtn::kStylePressed; callDoMsg(msg); // down pressed -> -1
            downBtn.styles = 0; callDoMsg(msg); // neither pressed

            // TextEditKeyDown (0x9b1552d5): non-Return vs Return.
            msg = {};
            msg.id = Self::kMsgTextEditKeyDown;
            msg.param2 = 'A'; callDoMsg(msg);
            msg.param2 = Self::kKeyReturn; callDoMsg(msg);

            // TextEditChanged (0x9b1552d8): trim, digit stripping + ORIGINAL-BUG skip, negative char, empty, "0", valid.
            const char *samples[] = {"  1a!2\x80x3  ", "   ", "0", "042"};
            for (const char *s : samples) {
                edit.text = s;
                msg = {};
                msg.id = Self::kMsgTextEditChanged;
                callDoMsg(msg);
                LogNC("changed->sec=" + N(obj->mMaxRecordingSeconds) + ",txt=" + edit.text);
            }

            // TextEditLostFocus (0x9b1552d9) + unknown message fallback.
            obj->mMaxRecordingSeconds = 12000;
            msg = {};
            msg.id = Self::kMsgTextEditLostFocus;
            callDoMsg(msg);
            LogNC("lostfocus->sec=" + N(obj->mMaxRecordingSeconds));
            msg = {};
            msg.id = 0x12345678u;
            LogNC("fallback=" + N(callDoMsg(msg) ? 1u : 0u));

            // SelectRadioButton (0x652569): offsets +-1..3 and null mPanelWindow.
            if (side == 0) {
                if (viaAdapter) ctx.Original<void(__thiscall *)(Self *, uint32_t)>(kRvaCamSelect)(obj, 0x41);
                else CallSlot<void>(obj, 26, 0x41u);
                if (viaAdapter) ctx.Original<void(__thiscall *)(Self *, uint32_t)>(kRvaCamSelect)(obj, 0x44);
                else CallSlot<void>(obj, 26, 0x44u);
            } else {
                if (viaAdapter) {
                    cTSWinProcOptionsPanelCameraAdapters::SelectRadioButton(obj, nullptr, 0x41);
                    cTSWinProcOptionsPanelCameraAdapters::SelectRadioButton(obj, nullptr, 0x44);
                } else {
                    CallSlot<void>(obj, 26, 0x41u);
                    CallSlot<void>(obj, 26, 0x44u);
                }
            }
            obj->mPanelWindow = nullptr;
            obj->mDurationEdit = nullptr;
            callAdjust(1);
            CallSlot<void>(obj, 26, 0x41u);

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "cam.domsg.adapter" : "cam.domsg.vt", logs[0], logs[1]);
    }
}

DIFF_TEST(ui_win_proc_options_a_camera_update_reset_and_clicks, 0x652a1e)
{
    GameHeapScope heap;
    OptWorld w(ctx);
    StopwatchScope sw(ctx);
    ComScript com;
    FakeAlertMsg alertMsg;
    com.alertMsg = &alertMsg.fake;
    com.alertOk = true;
    ComScriptScope comScope(&com);
    shape::StandIn comStandIn{0x1ae18d, &GZCOM, &StandGZCOM};

    // Save/restore original warning flag bytes and our statics.
    const uint8_t savedHq = *ctx.image.At<uint8_t>(kCellWarnHighQ);
    const uint8_t savedHqA = *ctx.image.At<uint8_t>(kCellWarnHighQAudio);
    const uint8_t savedUnc = *ctx.image.At<uint8_t>(kCellWarnUncomp);
    struct WarnRestore {
        difftest::Context &ctx;
        uint8_t a, b, c;
        ~WarnRestore()
        {
            *ctx.image.At<uint8_t>(kCellWarnHighQ) = a;
            *ctx.image.At<uint8_t>(kCellWarnHighQAudio) = b;
            *ctx.image.At<uint8_t>(kCellWarnUncomp) = c;
            cTSWinProcOptionsPanelCamera::sShownHighQualityWarning = false;
            cTSWinProcOptionsPanelCamera::sShownHighQualityAudioWarning = false;
            cTSWinProcOptionsPanelCamera::sShownUncompressedWarning = false;
        }
    } restoreWarn{ctx, savedHq, savedHqA, savedUnc};

    using Self = cTSWinProcOptionsPanelCamera;
    using CtorFn = Self *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(kRvaCamCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaCamDtor);

    FakeWinObj panelWin("panelWin");
    FakeTextEditObj edit("edit");
    FakeBtnObj b01("b01"), b02("b02"), b11("b11"), b12("b12"), b31("b31"), b32("b32");
    FakeBtnObj b41("b41"), b42("b42"), b43("b43"), b61("b61"), b62("b62");
    FakeBtnObj b71("b71"), b72("b72"), b73("b73"), b81("b81"), b82("b82"), b83("b83");
    FakeBtnObj b91("b91"), b92("b92"), b93("b93"), b94("b94");
    Fake grp("grp");
    AddRefHandlers(grp);
    grp.On(3, 0, [](void *, const uint32_t *) {
        LogNC("grp.Update");
        return 0u;
    });
    panelWin.ifaces[{Self::kEditMaxRecordingSeconds, cIGZWinTextEdit::kIID}] = &edit.fake;
    for (auto [id, b] : std::vector<std::pair<uint32_t, FakeBtnObj *>>{
             {0x01, &b01}, {0x02, &b02}, {0x11, &b11}, {0x12, &b12}, {0x31, &b31}, {0x32, &b32},
             {0x41, &b41}, {0x42, &b42}, {0x43, &b43}, {0x61, &b61}, {0x62, &b62}, {0x71, &b71},
             {0x72, &b72}, {0x73, &b73}, {0x81, &b81}, {0x82, &b82}, {0x83, &b83}, {0x91, &b91},
             {0x92, &b92}, {0x93, &b93}, {0x94, &b94}}) {
        panelWin.ifaces[{id, cIGZWinBtn::kIID}] = &b->fake;
    }
    w.resMgr.Put(0xa9, 0x2a, "UncompTitle");
    w.resMgr.Put(0xa9, 0x59, "UncompBody");

    // 1. Update (0x651d1a) across all enum values, booleans, null settings, null mDurationEdit.
    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
            obj->mDurationEdit = static_cast<cIGZWinTextEdit *>(edit.get());
            obj->mOptionGroups.push_back(cRZAutoRefCount<cITSWinProcOptionGroup>(
                static_cast<cITSWinProcOptionGroup *>(grp.get())));
            auto *face8 = static_cast<cITSWinProcOptionsSubPanel *>(obj);
            auto runUpd = [&]() {
                if (side == 0) {
                    if (viaAdapter) ctx.Original<void(__thiscall *)(void *)>(kRvaCamUpdate)(face8);
                    else CallSlot<void>(face8, 3);
                } else {
                    if (viaAdapter)
                        cTSWinProcOptionsPanelCameraAdapters::Update(static_cast<cITSWinProcOptionsSubPanel *>(obj));
                    else CallSlot<void>(face8, 3);
                }
            };

            // Null settings + null edit.
            w.haveSettings = false;
            obj->mDurationEdit = nullptr;
            runUpd();
            obj->mDurationEdit = static_cast<cIGZWinTextEdit *>(edit.get());
            w.haveSettings = true;

            for (uint32_t v = 0; v <= 4; ++v) {
                w.settings.u32vals["snapshotPictureQuality"] = v;
                w.settings.u32vals["snapshotPictureSize"] = v;
                w.settings.u32vals["videoCaptureSize"] = v;
                w.settings.u32vals["videoCaptureQuality"] = v;
                w.settings.u32vals["videoCaptureMaxRecordingSeconds"] = 10 + v;
                w.settings.boolvals["CameraDriftCamEnabled"] = static_cast<uint8_t>(v & 1);
                w.settings.boolvals["videoCaptureAudioOn"] = static_cast<uint8_t>((v + 1) & 1);
                w.settings.boolvals["CameraSpecialEventEnabled"] = static_cast<uint8_t>(v & 1);
                w.settings.boolvals["livePIP"] = static_cast<uint8_t>((v + 1) & 1);
                runUpd();
            }

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "cam.update.adapter" : "cam.update.vt", logs[0], logs[1]);
    }

    // 2. ResetDefaults (0x652119): configMgr null, chooseSpecial=0 + livePIPDefault present, chooseSpecial=1 + absent.
    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            w.settings.boolvals.clear();
            w.settings.u32vals.clear();
            w.haveSettings = true;
            w.configMgr.defaultBool["livePIP"] = 1;
            w.configMgr.defaultBool["CameraSpecialEventEnabled"] = 1;
            w.configMgr.defaultBool["CameraDriftCamEnabled"] = 0;
            w.configMgr.defaultBool["videoCaptureAudioOn"] = 1;
            w.configMgr.defaultU32["videoCaptureSize"] = 2;
            w.configMgr.defaultU32["snapshotPictureQuality"] = 3;
            w.configMgr.defaultU32["snapshotPictureSize"] = 2;
            w.configMgr.defaultU32["videoCaptureMaxRecordingSeconds"] = 60;
            w.configMgr.defaultU32["videoCaptureQuality"] = 2;

            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
            obj->mDurationEdit = static_cast<cIGZWinTextEdit *>(edit.get());
            auto runReset = [&]() {
                if (side == 0) {
                    if (viaAdapter) ctx.Original<void(__thiscall *)(Self *)>(kRvaCamReset)(obj);
                    else CallSlot<void>(obj, 27);
                } else {
                    if (viaAdapter) cTSWinProcOptionsPanelCameraAdapters::ResetDefaults(obj);
                    else CallSlot<void>(obj, 27);
                }
            };

            w.haveConfigMgr = false;
            runReset();
            w.haveConfigMgr = true;
            w.settings.boolvals["chooseCameraSpecialEventEnabled"] = 0;
            w.settings.boolvals["livePIPDefault"] = 0;
            runReset();
            w.settings.boolvals["chooseCameraSpecialEventEnabled"] = 1;
            w.settings.boolvals.erase("livePIPDefault");
            runReset();

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "cam.reset.adapter" : "cam.reset.vt", logs[0], logs[1]);
    }

    // 3. OnCommand (folded 0x5d6cc9) + OnButtonClick (0x652a1e): every button id + warning once-flags & null guards.
    for (bool viaAdapter : {false, true}) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            w.settings.boolvals.clear();
            w.settings.u32vals.clear();
            w.haveSettings = w.haveMsgServer = w.haveConfigMgr = true;
            w.cells.Set(kCellMsgServerB, w.msgServer.get());
            w.cells.Set(kCellToolbar, w.toolbar.get());
            *ctx.image.At<uint8_t>(kCellWarnHighQ) = 0;
            *ctx.image.At<uint8_t>(kCellWarnHighQAudio) = 0;
            *ctx.image.At<uint8_t>(kCellWarnUncomp) = 0;
            Self::sShownHighQualityWarning = false;
            Self::sShownHighQualityAudioWarning = false;
            Self::sShownUncompressedWarning = false;

            alignas(Self) uint8_t buf[sizeof(Self)];
            Self *obj = side == 0 ? origCtor(buf) : new (buf) Self();
            obj->mPanelWindow = static_cast<ifaces::cIGZWin *>(panelWin.get());
            obj->mDurationEdit = static_cast<cIGZWinTextEdit *>(edit.get());
            obj->mMaxRecordingSeconds = 30;
            WindowMessage msg{};

            // Folded OnCommand: non-click vs click.
            msg.param1 = 0x55u;
            msg.param2 = 0x01u;
            LogNC("cam.cmd.other=" + N(CallSlot<bool>(obj, 13, panelWin.get(), &msg) ? 1u : 0u));
            msg.param1 = Self::kCommandButtonClick;
            LogNC("cam.cmd.click=" + N(CallSlot<bool>(obj, 13, panelWin.get(), &msg) ? 1u : 0u));

            auto click = [&](uint32_t id) {
                msg.param2 = id;
                bool r = false;
                if (side == 0) {
                    r = viaAdapter ? ctx.Original<bool(__thiscall *)(Self *, void *, WindowMessage *)>(kRvaCamClick)(
                                         obj, panelWin.get(), &msg)
                                   : CallSlot<bool>(obj, 25, panelWin.get(), &msg);
                } else {
                    r = viaAdapter ? cTSWinProcOptionsPanelCameraAdapters::OnButtonClick(
                                         obj, nullptr, static_cast<ifaces::cIGZWin *>(panelWin.get()), &msg)
                                   : CallSlot<bool>(obj, 25, panelWin.get(), &msg);
                }
                LogNC("cam.click(" + Hex(id) + ")=" + N(r ? 1u : 0u));
            };

            // Sweep all plain buttons + duration +/- + reset + default.
            const uint32_t plainIds[] = {
                0x01, 0x02, 0x11, 0x12, 0x31, 0x32, 0x41, 0x42, 0x43, 0x51, 0x52,
                0x62, 0x71, 0x72, 0x73, 0x81, 0x82, 0x83, 0x91, 0x92, 0xaabbccdd, 0x777,
            };
            for (uint32_t id : plainIds) click(id);

            // 0x61 (videoAudioOn): quality != 3, quality == 3 with flag=0 (sends alert + sets flag), flag=1 (suppressed).
            w.settings.u32vals["videoCaptureQuality"] = 2;
            click(0x61);
            w.settings.u32vals["videoCaptureQuality"] = 3;
            click(0x61); // fires alert!
            click(0x61); // suppressed by once-flag
            // Also test 0x61 with null msgServer from framework and null settings.
            *ctx.image.At<uint8_t>(kCellWarnHighQAudio) = 0;
            Self::sShownHighQualityAudioWarning = false;
            w.haveMsgServer = false;
            click(0x61);
            w.haveMsgServer = true;
            w.haveSettings = false;
            click(0x61);
            w.haveSettings = true;

            // 0x93 (videoQualityHigh): flag=0 -> alert, flag=1 -> suppressed; also GZCOM fail & null settings.
            click(0x93); // fires alert + sets flag
            click(0x93); // suppressed
            *ctx.image.At<uint8_t>(kCellWarnHighQ) = 0;
            Self::sShownHighQualityWarning = false;
            com.alertOk = false;
            click(0x93); // GZCOM fail -> no send, still sets flag
            com.alertOk = true;
            w.haveSettings = false;
            click(0x93);
            w.haveSettings = true;

            // 0x94 (videoQualityUncompressed): flag=0 -> ShowDialog, flag=1 -> suppressed; also null toolbar & null settings.
            click(0x94); // fires ShowDialog + sets flag
            click(0x94); // suppressed
            *ctx.image.At<uint8_t>(kCellWarnUncomp) = 0;
            Self::sShownUncompressedWarning = false;
            w.cells.Set(kCellToolbar, nullptr);
            click(0x94); // null toolbar -> skips ShowDialog, still sets flag
            w.cells.Set(kCellToolbar, w.toolbar.get());
            w.haveSettings = false;
            click(0x94);
            w.haveSettings = true;

            // Verify once-flags were set identically on both sides.
            LogNC("warns=" + N(side == 0 ? uint32_t(*ctx.image.At<uint8_t>(kCellWarnHighQ))
                                         : uint32_t(Self::sShownHighQualityWarning)) +
                  "," + N(side == 0 ? uint32_t(*ctx.image.At<uint8_t>(kCellWarnHighQAudio))
                                    : uint32_t(Self::sShownHighQualityAudioWarning)) +
                  "," + N(side == 0 ? uint32_t(*ctx.image.At<uint8_t>(kCellWarnUncomp))
                                    : uint32_t(Self::sShownUncompressedWarning)));

            if (side == 0) origDtor(obj);
            else obj->~Self();
            logs[side] = gLog;
        }
        SameLogs(ctx, viaAdapter ? "cam.clicks.adapter" : "cam.clicks.vt", logs[0], logs[1]);
    }
}

} // namespace opt1_test
