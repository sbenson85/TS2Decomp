// Differential tests for Lane 261220k (ui-game Wave 2 U10a):
//   - cTSWinProcOptionGroup        (0x48 B, +0 0xde546c, +8 0xde54d8)
//   - cTSWinProcPlaceLotDialog     (0x2c B, +0 0xdff66c, +8 0xdff6d8, +12 0xdff6f8)
//   - cTSWinProcSimlessLotValueUI  (0x30 B, +0 0xde48b8, +8 0xde4924, +12 0xde4958)
//   - cTSWinProcVacationCollection (0x58 B, +0 0xdf1ea0, +8 0xdf1f20)
//
// Each class is constructed on both sides (original constructor/vtables vs ours/compiler-emitted vtables)
// and tested on both vtable dispatch and direct hook/adapter entry routes, plus populated 4-way cross-side
// ctor/dtor lifetime checks with AllocationCounter.

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "ts/cTSString.h"
#include "ui/cTSWinProcOptionGroup.h"
#include "ui/cTSWinProcPlaceLotDialog.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcVacationCollection.h"
#include "ui/cTSWinSceneGraph.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>

namespace u10a_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using uiworld::Cells;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcOptionGroup+0", cTSWinProcOptionGroup::kOriginalVTable, &cTSWinProcOptionGroup::OwnVTable},
    {"cTSWinProcOptionGroup+8", cTSWinProcOptionGroup::kOriginalFaceVTable, &cTSWinProcOptionGroup::OwnFaceVTable},
    {"cTSWinProcPlaceLotDialog+0", cTSWinProcPlaceLotDialog::kOriginalVTable, &cTSWinProcPlaceLotDialog::OwnVTable},
    {"cTSWinProcPlaceLotDialog+8", cTSWinProcPlaceLotDialog::kOriginalFaceVTable,
     &cTSWinProcPlaceLotDialog::OwnFaceVTable},
    {"cTSWinProcPlaceLotDialog+12", cTSWinProcPlaceLotDialog::kOriginalFilterVTable,
     &cTSWinProcPlaceLotDialog::OwnFilterVTable},
    {"cTSWinProcSimlessLotValueUI+0", cTSWinProcSimlessLotValueUI::kOriginalVTable,
     &cTSWinProcSimlessLotValueUI::OwnVTable},
    {"cTSWinProcSimlessLotValueUI+8", cTSWinProcSimlessLotValueUI::kOriginalFaceVTable,
     &cTSWinProcSimlessLotValueUI::OwnFaceVTable},
    {"cTSWinProcSimlessLotValueUI+12", cTSWinProcSimlessLotValueUI::kOriginalMsgTargetVTable,
     &cTSWinProcSimlessLotValueUI::OwnMsgTargetVTable},
    {"cTSWinProcVacationCollection+0", cTSWinProcVacationCollection::kOriginalVTable,
     &cTSWinProcVacationCollection::OwnVTable},
    {"cTSWinProcVacationCollection+8", cTSWinProcVacationCollection::kOriginalFaceVTable,
     &cTSWinProcVacationCollection::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// Game image cells used by these 4 classes and their callees.
constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellWorldDB = 0x10cc45c;
constexpr uint32_t kCellMsgServer = 0x10f5198;
constexpr uint32_t kCellResMgr = 0x10f51a8;
constexpr uint32_t kCellWinMgr = 0x10f51ac;
constexpr uint32_t kCellLangSvc = 0x10f51c8;

// Service / interface IDs.
constexpr uint32_t kSvcSettings = 0x0ac1887e;
constexpr uint32_t kIidSettings = 0x4bb0d269;
constexpr uint32_t kSvcWinMgr = 0xa417445e;
constexpr uint32_t kIidWinMgr = 0x5a4;
constexpr uint32_t kSvcUISvcMgr = 0x0bd09b0b;
constexpr uint32_t kIidUISvcMgr = 0xebd09b07;

// Original function RVAs.
constexpr uint32_t kRvaOptionGroupCtor = 0x647309;
constexpr uint32_t kRvaOptionGroupDtor = 0x6474b4;
constexpr uint32_t kRvaOptionGroupDelDtor = 0x647633;
constexpr uint32_t kRvaOptionGroupCreate = 0x647bea;
constexpr uint32_t kRvaOptionGroupQI = 0x64871f;
constexpr uint32_t kRvaOptionGroupMsg = 0x647a38;
constexpr uint32_t kRvaOptionGroupAttach = 0x649404;
constexpr uint32_t kRvaOptionGroupDetach = 0x64a6e6;
constexpr uint32_t kRvaOptionGroupClick = 0x649c97;
constexpr uint32_t kRvaOptionGroupUpdate = 0x648806;

constexpr uint32_t kRvaPlaceLotCtor = 0x7b0796;
constexpr uint32_t kRvaPlaceLotDtor = 0x7b07f9;
constexpr uint32_t kRvaPlaceLotDelDtor = 0x7b088f;
constexpr uint32_t kRvaPlaceLotQI = 0x7b0d90;
constexpr uint32_t kRvaPlaceLotMsg = 0x7b0a43;
constexpr uint32_t kRvaPlaceLotAttach = 0x7b0fb6;
constexpr uint32_t kRvaPlaceLotDetach = 0x7b1738;
constexpr uint32_t kRvaPlaceLotKeyDown = 0x7b17bf;
constexpr uint32_t kRvaPlaceLotClick = 0x7b13c3;
constexpr uint32_t kRvaPlaceLotLoad = 0x7b0cbc;
constexpr uint32_t kRvaPlaceLotShowModal = 0x7b0ddd;
constexpr uint32_t kRvaPlaceLotGetName = 0x7b0d7e;
constexpr uint32_t kRvaPlaceLotIsComm = 0x7b0c8e;
constexpr uint32_t kRvaPlaceLotFilter = 0x7b08ae;
constexpr uint32_t kRvaIsValidLotName = 0x744884;

constexpr uint32_t kRvaSimlessCtor = 0x62d1e6;
constexpr uint32_t kRvaSimlessDtor = 0x62d26b;
constexpr uint32_t kRvaSimlessDelDtor = 0x62d2de;
constexpr uint32_t kRvaSimlessCreate = 0x62d322;
constexpr uint32_t kRvaSimlessQI = 0x62d41e;
constexpr uint32_t kRvaSimlessAttach = 0x62de12;
constexpr uint32_t kRvaSimlessDetach = 0x62df03;
constexpr uint32_t kRvaSimlessClick = 0x62de90;
constexpr uint32_t kRvaSimlessLoadUI = 0x62d38c;
constexpr uint32_t kRvaSimlessUpdatePos = 0x62d3d0;
constexpr uint32_t kRvaSimlessShow = 0x62d4f0;
constexpr uint32_t kRvaSimlessHide = 0x62d365;
constexpr uint32_t kRvaSimlessSetEnabled = 0x62d4c5;
constexpr uint32_t kRvaSimlessSetFlagA = 0x62d470;
constexpr uint32_t kRvaSimlessSetFlagB = 0x62d49a;
constexpr uint32_t kRvaSimlessCloseModal = 0x62d2fd;
constexpr uint32_t kRvaSimlessPopulate = 0x62d520;
constexpr uint32_t kRvaFormatInt = 0x743d7e;

constexpr uint32_t kRvaVacCtor = 0x70bbab;
constexpr uint32_t kRvaVacDtor = 0x70bc31;
constexpr uint32_t kRvaVacDelDtor = 0x70bd48;
constexpr uint32_t kRvaVacCreate = 0x70bd67;
constexpr uint32_t kRvaVacQI = 0x70bea4;
constexpr uint32_t kRvaVacAttach = 0x70c279;
constexpr uint32_t kRvaVacDetach = 0x70c7fa;
constexpr uint32_t kRvaVacClick = 0x70c730;
constexpr uint32_t kRvaVacAccept = 0x70be8c;
constexpr uint32_t kRvaVacCancel = 0x70be74;
constexpr uint32_t kRvaVacLoad = 0x70bdaa;
constexpr uint32_t kRvaVacLabels = 0x70bfa2;
constexpr uint32_t kRvaVacStars = 0x70bee9;
constexpr uint32_t kRvaVacShowModal = 0x70c149;
constexpr uint32_t kRvaTokenize = 0x1ad41d;

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
std::string B(bool v) { return v ? "true" : "false"; }
std::string N(int32_t v) { return std::to_string(v); }
std::string N(uint32_t v) { return std::to_string(v); }

void *ReadPtr(const void *base, size_t off)
{
    void *p = nullptr;
    std::memcpy(&p, static_cast<const uint8_t *>(base) + off, 4);
    return p;
}

uint32_t ReadU32(const void *base, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(base) + off, 4);
    return v;
}

uint8_t ReadU8(const void *base, size_t off) { return static_cast<const uint8_t *>(base)[off]; }

void WritePtr(void *base, size_t off, void *p) { std::memcpy(static_cast<uint8_t *>(base) + off, &p, 4); }
void WriteU32(void *base, size_t off, uint32_t v) { std::memcpy(static_cast<uint8_t *>(base) + off, &v, 4); }
void WriteU8(void *base, size_t off, uint8_t v) { static_cast<uint8_t *>(base)[off] = v; }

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

void CheckMem(difftest::Context &ctx, const char *what, const void *orig, const void *ours, size_t n)
{
    ++ctx.cases;
    if (std::memcmp(orig, ours, n) != 0) {
        ctx.Fail("%s: memory differs over %zu bytes", what, n);
    }
}

void WriteOut(uint32_t addr, void *value)
{
    void *dst = reinterpret_cast<void *>(addr);
    if (dst != nullptr) std::memcpy(dst, &value, sizeof value);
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

// Scripted stand-in state shared by both sides for GZCOM / LoadUIScript / UIMakeMoneyString.
Fake *gStandComObj = nullptr;
bool gStandComOk = true;
bool gStandLoadOk = true;
void *gStandLoadSet = nullptr;
cRZString *gStandMoneyOut = nullptr;

cIGZCOM *__cdecl StandGZCOM()
{
    static Fake comFake{"GZCOM"};
    static bool init = false;
    if (!init) {
        AddRefHandlers(comFake);
        comFake.On(3, 3, [](void *, const uint32_t *a) {
            LogNC("GZCOM.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (gStandComOk && gStandComObj != nullptr) {
                WriteOut(a[2], gStandComObj->get());
                LogNC(gStandComObj->obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        init = true;
    }
    return static_cast<cIGZCOM *>(comFake.get());
}

bool __cdecl StandLoadUIScript(uint32_t inst, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                               bool screenSized)
{
    LogNC("LoadUIScript(" + Hex(inst) + "," + (arg ? "arg" : "0") + "," + (proc ? "proc" : "0") + "," +
          (out ? "out" : "0") + "," + (screenSized ? "1" : "0") + ")");
    if (out != nullptr) {
        *out = static_cast<cIGZScriptableControlSet *>(gStandLoadSet);
        if (gStandLoadSet != nullptr) LogNC("scriptSet.AddRef");
    }
    return gStandLoadOk;
}

cRZString *__cdecl StandMakeMoney(int32_t amount)
{
    LogNC("UIMakeMoneyString(" + N(amount) + ")");
    gStandMoneyOut->Sprintf("$%d", amount);
    return gStandMoneyOut;
}

// Helper: populate a fake resource manager returning formatted strings for cTSString::Construct.
struct FakeResMgr {
    Fake fake{"resMgr"};
    std::map<uint32_t, cRZString> strings; // key = (table << 16) | entry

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

// Simple fake property set recording SetProperty/GetPropertyValue.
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
            const uint32_t tid = any->GetType();
            if (tid == 0xcba908e1u) {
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
            const uint32_t tid = any->GetType();
            if (tid == 0xcba908e1u) {
                const uint8_t v = boolvals.count(*k) ? boolvals[*k] : 0;
                static_cast<gz::AnyBoolean *>(any)->mValue = v;
                LogNC("settings.GetBool(" + *k + ")->" + N(uint32_t(v)));
                return boolvals.count(*k) ? 1u : 0u;
            }
            const uint32_t v = u32vals.count(*k) ? u32vals[*k] : 0;
            static_cast<gz::AnyUint32 *>(any)->mValue = v;
            LogNC("settings.GetU32(" + *k + ")->" + N(v));
            return u32vals.count(*k) ? 1u : 0u;
        });
    }
    void *get() { return fake.get(); }
};

// Simple fake cIGZWin with child-interface map, caption, geometry, flags, parent, winMgr.
struct FakeWinObj {
    Fake fake;
    cRZString caption;
    std::map<uint32_t, void *> children;
    std::map<uint32_t, bool> hasChild;
    void *parent = nullptr;
    void *winMgr = nullptr;
    int32_t left = 0, top = 0, width = 200, height = 100;
    uint32_t flags = 0;
    bool qiGenOk = true;
    void *genPtr = nullptr;

    explicit FakeWinObj(const std::string &name) : fake(name.c_str())
    {
        AddRefHandlers(fake);
        fake.On(0, 2, [this](void *, const uint32_t *a) {
            if (a[0] == 0x5386d516u && qiGenOk && genPtr != nullptr) {
                WriteOut(a[1], genPtr);
                LogNC(fake.obj.label + ".QI(WinGen)->ok");
                return 1u;
            }
            WriteOut(a[1], nullptr);
            LogNC(fake.obj.label + ".QI(" + Hex(a[0]) + ")->0");
            return 0u;
        });
        fake.On(5, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".Teardown");
            return 1u;
        });
        fake.On(6, 0, [this](void *, const uint32_t *) { return U(winMgr); });
        fake.On(11, 0, [this](void *, const uint32_t *) { return U(parent); });
        fake.On(20, 1, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".RemoveChild");
            return 1u;
        });
        fake.On(24, 1, [this](void *, const uint32_t *a) { return hasChild[a[0]] ? 1u : 0u; });
        fake.On(43, 3, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            if (it == children.end() || it->second == nullptr) {
                LogNC(fake.obj.label + ".GetChild(" + Hex(a[0]) + "," + Hex(a[1]) + ")->0");
                WriteOut(a[2], nullptr);
                return 0u;
            }
            LogNC(fake.obj.label + ".GetChild(" + Hex(a[0]) + "," + Hex(a[1]) + ")->ok");
            WriteOut(a[2], it->second);
            CallSlot<uint32_t>(it->second, 1);
            return 1u;
        });
        fake.On(45, 3, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            if (it == children.end() || it->second == nullptr) {
                LogNC(fake.obj.label + ".GetChildRec(" + Hex(a[0]) + ")->0");
                WriteOut(a[2], nullptr);
                return 0u;
            }
            LogNC(fake.obj.label + ".GetChildRec(" + Hex(a[0]) + ")->ok");
            WriteOut(a[2], it->second);
            CallSlot<uint32_t>(it->second, 1);
            return 1u;
        });
        fake.On(49, 0, [this](void *, const uint32_t *) { return uint32_t(width); });
        fake.On(50, 0, [this](void *, const uint32_t *) { return uint32_t(height); });
        fake.On(51, 0, [this](void *, const uint32_t *) { return uint32_t(left); });
        fake.On(52, 0, [this](void *, const uint32_t *) { return uint32_t(top); });
        fake.On(66, 2, [this](void *, const uint32_t *a) {
            left = int32_t(a[0]);
            top = int32_t(a[1]);
            LogNC(fake.obj.label + ".MoveTo(" + N(left) + "," + N(top) + ")");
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
        fake.On(89, 0, [this](void *, const uint32_t *) { return U(&caption); });
        fake.On(90, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            caption.Copy(*s);
            LogNC(fake.obj.label + ".SetCaption(" + std::string(caption.ToChar()) + ")");
            return 1u;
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
    bool checked = false;

    explicit FakeBtnObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(5, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetStyle(" + Hex(a[0]) + "," + N(a[1]) + ")");
            return 1u;
        });
        fake.On(9, 1, [this](void *, const uint32_t *a) {
            checked = (a[0] & 0xff) != 0;
            LogNC(fake.obj.label + ".SetOnState(" + N(a[0]) + ")");
            return 1u;
        });
        fake.On(10, 0, [this](void *, const uint32_t *) { return checked ? 1u : 0u; });
    }
    void *get() { return fake.get(); }
};

struct FakeTextObj {
    Fake fake;
    FakeWinObj win;
    explicit FakeTextObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(4, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            LogNC(fake.obj.label + ".SetCaption(" + std::string(s->ToChar()) + ")");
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
    }
    void *get() { return fake.get(); }
};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
int __cdecl StubAtexit(void (*)()) { return 0; }

struct GameHeapScope {
    shape::CodePatch newPatch{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch delPatch{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch atexitPatch{0x824cbe, shape::CodeOf(&StubAtexit)};
};

struct FakeScrollbarObj {
    Fake fake;
    FakeWinObj win;
    int32_t value = 42;
    explicit FakeScrollbarObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(6, 2, [this](void *, const uint32_t *a) {
            value = int32_t(a[0]);
            LogNC(fake.obj.label + ".SetValue(" + N(value) + "," + N(a[1]) + ")");
            return 1u;
        });
        fake.On(8, 0, [this](void *, const uint32_t *) { return uint32_t(value); });
        fake.On(9, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMin(" + N(int32_t(a[0])) + "," + N(a[1]) + ")");
            return 1u;
        });
        fake.On(11, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMax(" + N(int32_t(a[0])) + "," + N(a[1]) + ")");
            return 1u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeTextEditObj {
    Fake fake;
    FakeWinObj win;
    cRZString text;
    explicit FakeTextEditObj(const std::string &name) : fake(name.c_str()), win(name + ".win")
    {
        AddRefHandlers(fake);
        fake.On(5, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(28, 0, [this](void *, const uint32_t *) {
            LogNC(fake.obj.label + ".ScrollToTop");
            return 1u;
        });
        fake.On(33, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetMaxText(" + N(a[0]) + ")");
            return 0u;
        });
        fake.On(47, 1, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<cIGZString *>(a[0]);
            out->Copy(text);
            LogNC(fake.obj.label + ".GetText");
            return 0u;
        });
        fake.On(50, 2, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            text.Copy(*s);
            LogNC(fake.obj.label + ".SetText(" + std::string(text.ToChar()) + "," + N(a[1]) + ")");
            return 1u;
        });
        fake.On(72, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetInsertIndex(" + Hex(a[0]) + ")");
            return 1u;
        });
        fake.On(81, 2, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetSelection(" + N(a[0]) + "," + Hex(a[1]) + ")");
            return 1u;
        });
        fake.On(82, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetFlagBits(" + Hex(a[0]) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeWinGenObj {
    Fake fake;
    FakeWinObj *win;
    bool setProcOk = true;
    explicit FakeWinGenObj(const std::string &name, FakeWinObj *w) : fake(name.c_str()), win(w)
    {
        AddRefHandlers(fake);
        fake.On(3, 0, [this](void *, const uint32_t *) { return U(win ? win->get() : nullptr); });
        fake.On(7, 1, [this](void *, const uint32_t *a) {
            LogNC(fake.obj.label + ".SetWinProc(" + (a[0] ? "proc" : "null") + ")");
            return setProcOk ? 1u : 0u;
        });
    }
    void *get() { return fake.get(); }
};

struct FakeScriptSetObj {
    Fake fake{"scriptSet"};
    FakeWinObj *win;
    explicit FakeScriptSetObj(FakeWinObj *w) : win(w)
    {
        AddRefHandlers(fake);
        fake.On(8, 1, [this](void *, const uint32_t *a) {
            LogNC("scriptSet.GetWindowAt(" + N(a[0]) + ")");
            return U(win ? win->get() : nullptr);
        });
        fake.On(9, 1, [](void *, const uint32_t *a) {
            LogNC("scriptSet.SetOwnsWindows(" + N(a[0]) + ")");
            return 0u;
        });
    }
    void *get() { return fake.get(); }
};

// ===========================================================================
// 1. cTSWinProcOptionGroup
// ===========================================================================

DIFF_TEST(TSWinProcOptionGroup_LifetimeAndSlots, 0x647309)
{
    GameHeapScope heapScope;
    auto *origCreate = ctx.Original<cITSWinProcOptionGroup *(__cdecl *)()>(kRvaOptionGroupCreate);
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaOptionGroupCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaOptionGroupDtor);
    auto *origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaOptionGroupDelDtor);
    auto *origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(kRvaOptionGroupQI);
    auto *origDetach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaOptionGroupDetach);

    // Factory 0x647bea returns +8 face.
    {
        difftest::AllocationCounter ac;
        cITSWinProcOptionGroup *o = origCreate();
        cITSWinProcOptionGroup *m = cTSWinProcOptionGroup::Create();
        void *oBase = static_cast<uint8_t *>(static_cast<void *>(o)) - 8;
        void *mBase = static_cast<uint8_t *>(static_cast<void *>(m)) - 8;
        CheckEq(ctx, "OptionGroup.Create QI mismatch",
                CallSlot<uint32_t>(oBase, 0, cITSWinProcOptionGroup::kIID, &o),
                CallSlot<uint32_t>(mBase, 0, cITSWinProcOptionGroup::kIID, &m));
        CallSlot<uint32_t>(oBase, 2); // Release from 1 -> 0 frees oBase via DeletingDestructor(1).
        CallSlot<uint32_t>(mBase, 2); // Release from 1 -> 0 frees mBase via DeletingDestructor(1).
        CheckEq(ctx, "OptionGroup.Create leaks", ac.Blocks(), 0);
    }

    // QueryInterface on both routes (null ppv, kIID, kIid, unknown).
    for (uint32_t iid : {cITSWinProcOptionGroup::kIID, cIGZWinProc::kIid, 1u, 0xdeadbeefu}) {
        uint8_t ob[cTSWinProcOptionGroup::kSize]{}, mb[cTSWinProcOptionGroup::kSize]{};
        origCtor(ob);
        ::new (mb) cTSWinProcOptionGroup();
        void *op = nullptr, *mp = nullptr;
        bool or1 = origQI(ob, iid, &op);
        bool mr1 = CallSlot<bool>(mb, 0, iid, &mp);
        CheckEqBool(ctx, "OptionGroup.QI result", or1, mr1);
        CheckEqBool(ctx, "OptionGroup.QI nullness", op != nullptr, mp != nullptr);
        if (iid == cITSWinProcOptionGroup::kIID) {
            CheckEq(ctx, "OptionGroup.QI +8 offset", static_cast<uint8_t *>(op) - ob,
                    static_cast<uint8_t *>(mp) - mb);
        }
        bool orNull = origQI(ob, iid, nullptr);
        bool mrNull = CallSlot<bool>(mb, 0, iid, nullptr);
        CheckEqBool(ctx, "OptionGroup.QI null ppv", orNull, mrNull);
        origDtor(ob);
        reinterpret_cast<cTSWinProcOptionGroup *>(mb)->~cTSWinProcOptionGroup();
    }

    // Populated 4-way cross-side ctor/dtor lifetime test (CRT std::vector<OptionEntry> + long cRZString).
    auto runFourWay = [&](bool ctorOrig, bool dtorOrig, const char *label) {
        gLog.clear();
        FakeBtnObj b0("btn0"), b1("btn1"), b2("btn2");
        FakeWinObj win("optWin");
        FakeScrollbarObj slider("slider");
        difftest::AllocationCounter ac;
        uint8_t *buf = static_cast<uint8_t *>(GameNew(cTSWinProcOptionGroup::kSize));
        std::memset(buf, 0, cTSWinProcOptionGroup::kSize);
        if (ctorOrig) origCtor(buf);
        else ::new (buf) cTSWinProcOptionGroup();

        auto *obj = reinterpret_cast<cTSWinProcOptionGroup *>(buf);
        obj->mOptionName.FromChar("aVeryLongOptionNameExceedingSSO123456");
        obj->mOptions.resize(3);
        obj->mOptions[0].mButton = static_cast<cIGZWinBtn *>(b0.get());
        obj->mOptions[1].mButton = static_cast<cIGZWinBtn *>(b1.get());
        obj->mOptions[2].mButton = static_cast<cIGZWinBtn *>(b2.get());
        obj->mWindow = static_cast<ifaces::cIGZWin *>(win.get());
        obj->mSlider = static_cast<cIGZWinScrollbar2 *>(slider.get());

        // Clear setup AddRefs so we compare Release sequence only.
        {
            difftest::NotCounted nc;
            gLog.clear();
        }
        if (dtorOrig) origDelDtor(buf, 1);
        else cTSWinProcOptionGroupAdapters::DeletingDestructor(obj, nullptr, 1);
        CheckEq(ctx, label, ac.Blocks(), 0);
        return gLog;
    };

    const auto lOO = runFourWay(true, true, "OptGrp OO leaks");
    const auto lOM = runFourWay(true, false, "OptGrp OM leaks");
    const auto lMO = runFourWay(false, true, "OptGrp MO leaks");
    const auto lMM = runFourWay(false, false, "OptGrp MM leaks");
    SameLogs(ctx, "OptGrp 4-way OM", lOO, lOM);
    SameLogs(ctx, "OptGrp 4-way MO", lOO, lMO);
    SameLogs(ctx, "OptGrp 4-way MM", lOO, lMM);

    // Direct adapter calls for QueryInterface, DoWinProcMessage, Update, and Detach.
    {
        FakeWinObj win("optAdaptWin");
        uint8_t ob[cTSWinProcOptionGroup::kSize]{}, mb[cTSWinProcOptionGroup::kSize]{};
        origCtor(ob);
        ::new (mb) cTSWinProcOptionGroup();
        auto *mo = reinterpret_cast<cTSWinProcOptionGroup *>(mb);
        void *op = nullptr, *mp = nullptr;
        CheckEqBool(ctx, "OptGrp adapter QI", origQI(ob, cITSWinProcOptionGroup::kIID, &op),
                    cTSWinProcOptionGroupAdapters::QueryInterface(mo, nullptr, cITSWinProcOptionGroup::kIID, &mp));
        WindowMessage unkMsg{0x12345678, 0, 0, 0};
        CheckEqBool(ctx, "OptGrp adapter DoWinProcMessage",
                    CallSlot<bool>(ob, 3, win.get(), &unkMsg),
                    cTSWinProcOptionGroupAdapters::DoWinProcMessage(mo, nullptr,
                                                                      static_cast<ifaces::cIGZWin *>(win.get()),
                                                                      &unkMsg));
        cTSWinProcOptionGroupAdapters::Update(static_cast<cITSWinProcOptionGroup *>(mo));
        WritePtr(ob, 0x40, win.get());
        CallSlot<uint32_t>(win.get(), 1);
        WritePtr(mb, 0x40, win.get());
        CallSlot<uint32_t>(win.get(), 1);
        gLog.clear();
        bool r1 = origDetach(ob, nullptr, nullptr);
        auto l1 = gLog;
        gLog.clear();
        bool r2 = cTSWinProcOptionGroupAdapters::OnGenMessage6(reinterpret_cast<cTSWinProcOptionGroup *>(mb), nullptr,
                                                               nullptr, nullptr);
        CheckEqBool(ctx, "OptGrp Detach result", r1, r2);
        SameLogs(ctx, "OptGrp Detach log", l1, gLog);
        origDtor(ob);
        reinterpret_cast<cTSWinProcOptionGroup *>(mb)->~cTSWinProcOptionGroup();
    }
}

DIFF_TEST(TSWinProcOptionGroup_ParseAndControls, 0x649404)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaOptionGroupCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaOptionGroupDtor);
    auto *origAttach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaOptionGroupAttach);
    auto *origMsg = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaOptionGroupMsg);
    auto *origUpdate = ctx.Original<void(__thiscall *)(void *)>(kRvaOptionGroupUpdate);

    Cells cells(ctx);
    Fake framework{"fw"};
    AddRefHandlers(framework);
    FakeSettings settings;
    Fake configMgr{"cfgMgr"};
    AddRefHandlers(configMgr);
    configMgr.On(13, 2, [](void *, const uint32_t *a) {
        LogNC("cfgMgr.SetOption(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + N(a[1]) + ")");
        return 0u;
    });
    configMgr.On(14, 2, [](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<uint32_t *>(a[1]);
        *out = 1;
        LogNC("cfgMgr.GetOption(" + std::string(reinterpret_cast<const char *>(a[0])) + ")");
        return 0u;
    });
    Fake globals{"globals"};
    AddRefHandlers(globals);
    globals.On(21, 0, [&](void *, const uint32_t *) { return U(configMgr.get()); });

    framework.On(5, 3, [&](void *, const uint32_t *a) {
        if (a[0] == kSvcSettings && a[1] == kIidSettings) {
            WriteOut(a[2], settings.get());
            LogNC("settings.AddRef");
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });
    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellGlobals, globals.get());

    const char *captions[] = {
        "radio:myBool:bool:0:1",
        "RADIO:myInt:INT:10:20:30",
        "radiooption:cfgBool:bool:0:1",
        "radiooption:cfgInt:int:2:4",
        "slider:mySlider:0:100",
        "radio:autoLogin:bool:0:1",
        "radio:trail:bool:0:",
        "unknown:foo:bar",
        "",
    };

    for (const char *cap : captions) {
        FakeWinObj win("optWin");
        win.caption.FromChar(cap);
        FakeBtnObj b1("b1"), b2("b2"), b3("b3");
        FakeScrollbarObj sb("sb");
        if (std::strstr(cap, "slider") != nullptr) {
            win.children[1] = sb.get();
        } else {
            win.children[1] = b1.get();
            win.children[2] = b2.get();
            win.children[3] = b3.get();
        }

        uint8_t ob[cTSWinProcOptionGroup::kSize]{}, mb[cTSWinProcOptionGroup::kSize]{};
        origCtor(ob);
        ::new (mb) cTSWinProcOptionGroup();

        gLog.clear();
        bool r1 = origAttach(ob, win.get(), nullptr);
        auto l1 = gLog;
        gLog.clear();
        bool r2 = CallSlot<bool>(mb, 6, win.get(), nullptr);
        CheckEqBool(ctx, cap, r1, r2);
        SameLogs(ctx, cap, l1, gLog);
        CheckEq(ctx, "OptionGroup.controlType", ReadU32(ob, 0x0c), ReadU32(mb, 0x0c));
        CheckEq(ctx, "OptionGroup.valueType", ReadU32(ob, 0x10), ReadU32(mb, 0x10));

        // Update (+8 slot 3).
        settings.boolvals["myBool"] = 1;
        settings.u32vals["myInt"] = 20;
        settings.u32vals["mySlider"] = 55;
        gLog.clear();
        origUpdate(ob + 8);
        l1 = gLog;
        gLog.clear();
        CallSlot<void>(mb + 8, 3);
        SameLogs(ctx, "OptionGroup.Update", l1, gLog);

        // Slider scrollbar-changed message (slot 3).
        if (std::strstr(cap, "slider") != nullptr) {
            WindowMessage msg{cTSWinProcOptionGroup::kMsgScrollbarChanged, 0, 0, 0};
            gLog.clear();
            bool mr1 = origMsg(ob, win.get(), &msg);
            l1 = gLog;
            gLog.clear();
            bool mr2 = CallSlot<bool>(mb, 3, win.get(), &msg);
            CheckEqBool(ctx, "OptionGroup.SliderMsg", mr1, mr2);
            SameLogs(ctx, "OptionGroup.SliderMsg log", l1, gLog);
        }

        // Unknown message falls back to cRZWinProc4::DoWinProcMessage.
        {
            WindowMessage msg{0x12345678, 0, 0, 0};
            CheckEqBool(ctx, "OptionGroup.MsgFallback", origMsg(ob, win.get(), &msg),
                        CallSlot<bool>(mb, 3, win.get(), &msg));
        }

        origDtor(ob);
        reinterpret_cast<cTSWinProcOptionGroup *>(mb)->~cTSWinProcOptionGroup();
    }

    // Null window on Attach returns false.
    {
        uint8_t ob[cTSWinProcOptionGroup::kSize]{}, mb[cTSWinProcOptionGroup::kSize]{};
        origCtor(ob);
        ::new (mb) cTSWinProcOptionGroup();
        CheckEqBool(ctx, "OptGrp Attach null", origAttach(ob, nullptr, nullptr),
                    cTSWinProcOptionGroupAdapters::OnGenMessage5(reinterpret_cast<cTSWinProcOptionGroup *>(mb),
                                                                  nullptr, nullptr, nullptr));
        origDtor(ob);
        reinterpret_cast<cTSWinProcOptionGroup *>(mb)->~cTSWinProcOptionGroup();
    }
}

DIFF_TEST(TSWinProcOptionGroup_ClickAndAutoLogin, 0x649c97)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaOptionGroupCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaOptionGroupDtor);
    auto *origAttach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaOptionGroupAttach);
    auto *origClick = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaOptionGroupClick);

    Cells cells(ctx);
    Fake framework{"fw"};
    AddRefHandlers(framework);
    FakeSettings settings;
    FakeResMgr resMgr;
    resMgr.Put(0x16, 0x0d, "Enable auto login?");
    resMgr.Put(1, 18, "TS2");
    uint32_t dlgReply = 0x5301814cu; // Yes
    Fake toolbar{"toolbar"};
    AddRefHandlers(toolbar);
    toolbar.On(82, 5, [&](void *, const uint32_t *) {
        LogNC("toolbar.ShowDialog->" + Hex(dlgReply));
        return dlgReply;
    });
    Fake configMgr{"cfgMgr"};
    AddRefHandlers(configMgr);
    configMgr.On(13, 2, [](void *, const uint32_t *a) {
        LogNC("cfgMgr.SetOption(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + N(a[1]) + ")");
        return 0u;
    });
    configMgr.On(14, 2, [](void *, const uint32_t *a) {
        *reinterpret_cast<uint32_t *>(a[1]) = 0;
        LogNC("cfgMgr.GetOption");
        return 0u;
    });
    Fake globals{"globals"};
    AddRefHandlers(globals);
    globals.On(21, 0, [&](void *, const uint32_t *) { return U(configMgr.get()); });

    framework.On(5, 3, [&](void *, const uint32_t *a) {
        if (a[0] == kSvcSettings && a[1] == kIidSettings) {
            WriteOut(a[2], settings.get());
            LogNC("settings.AddRef");
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });
    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellGlobals, globals.get());
    cells.Set(kCellToolbar, toolbar.get());
    cells.Set(kCellResMgr, resMgr.get());

    auto testCase = [&](const char *cap, uint32_t btnId, uint32_t reply, bool withToolbar, uint32_t cmdParam1) {
        dlgReply = reply;
        cells.Set(kCellToolbar, withToolbar ? toolbar.get() : nullptr);
        FakeWinObj win("clickWin");
        win.caption.FromChar(cap);
        FakeBtnObj b1("b1"), b2("b2");
        FakeScrollbarObj sb("sb");
        if (std::strstr(cap, "slider") != nullptr) {
            win.children[1] = sb.get();
        } else {
            win.children[1] = b1.get();
            win.children[2] = b2.get();
        }

        uint8_t ob[cTSWinProcOptionGroup::kSize]{}, mb[cTSWinProcOptionGroup::kSize]{};
        origCtor(ob);
        ::new (mb) cTSWinProcOptionGroup();
        origAttach(ob, win.get(), nullptr);
        CallSlot<bool>(mb, 6, win.get(), nullptr);

        WindowMessage msg{3, cmdParam1, btnId, 1};
        gLog.clear();
        bool r1 = CallSlot<bool>(ob, 13, win.get(), &msg);
        auto l1 = gLog;
        gLog.clear();
        bool r2 = CallSlot<bool>(mb, 13, win.get(), &msg);
        CheckEqBool(ctx, cap, r1, r2);
        SameLogs(ctx, cap, l1, gLog);

        // Also invoke adapter directly on slot 25.
        gLog.clear();
        bool a1 = origClick(ob, win.get(), &msg);
        l1 = gLog;
        gLog.clear();
        bool a2 = cTSWinProcOptionGroupAdapters::OnButtonClick(reinterpret_cast<cTSWinProcOptionGroup *>(mb), nullptr,
                                                               static_cast<ifaces::cIGZWin *>(win.get()), &msg);
        CheckEqBool(ctx, "OptGrp adapter click", a1, a2);
        SameLogs(ctx, "OptGrp adapter click log", l1, gLog);

        origDtor(ob);
        reinterpret_cast<cTSWinProcOptionGroup *>(mb)->~cTSWinProcOptionGroup();
    };

    testCase("radio:optBool:bool:0:1", 2, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:optInt:int:5:9", 1, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radiooption:cfgBool:bool:0:1", 2, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radiooption:cfgInt:int:3:7", 2, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:autoLogin:bool:0:1", 2, 0x5301814cu, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:autoLogin:bool:0:1", 2, 0x12345678u, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:autoLogin:bool:0:1", 2, 0, false, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:autoLogin:bool:0:1", 1, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:optBool:bool:0:1", 99, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
    testCase("radio:optBool:bool:0:1", 1, 0, true, 0x99999999u);
    testCase("slider:s:0:10", 1, 0, true, cTSWinProcOptionGroup::kCommandButtonClick);
}

// ===========================================================================
// 2. cTSWinProcPlaceLotDialog
// ===========================================================================

DIFF_TEST(TSWinProcPlaceLotDialog_IsValidLotName, 0x744884)
{
    auto *origFn = ctx.Original<bool(__cdecl *)(const cIGZString *)>(kRvaIsValidLotName);
    const char *names[] = {
        "My Nice Lot", "", "a\\b", "a/b", "a:b", "a;b", "a*b", "a?b", "a<b", "a>b", "a|b",
    };
    for (const char *s : names) {
        cRZString str(s);
        CheckEqBool(ctx, s, origFn(str.AsInterface()), IsValidLotName(str.AsInterface()));
    }
}

DIFF_TEST(TSWinProcPlaceLotDialog_IsValidNonEmptyName, 0x7448c5)
{
    auto *origFn = ctx.Original<bool(__cdecl *)(const cIGZString *)>(0x7448c5);
    for (const char *s : {"My Nice Lot", "", " ", "x", "a|b", "/"}) {
        cRZString str(s);
        CheckEqBool(ctx, s, origFn(str.AsInterface()), IsValidNonEmptyName(str.AsInterface()));
    }
}

DIFF_TEST(TSWinProcPlaceLotDialog_LifetimeAndSlots, 0x7b0796)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaPlaceLotCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaPlaceLotDtor);
    auto *origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaPlaceLotDelDtor);
    auto *origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(kRvaPlaceLotQI);

    // QI checks on all IIDs including null ppv.
    for (uint32_t iid : {cITSWinProcPlaceLotDialog::kIID, cIGZWinProc::kIid, cIGZWinMessageFilter::kIid, 1u, 0xbadu}) {
        uint8_t ob[cTSWinProcPlaceLotDialog::kSize]{}, mb[cTSWinProcPlaceLotDialog::kSize]{};
        origCtor(ob);
        ::new (mb) cTSWinProcPlaceLotDialog();
        void *op = nullptr, *mp = nullptr;
        CheckEqBool(ctx, "PlaceLot.QI", origQI(ob, iid, &op), CallSlot<bool>(mb, 0, iid, &mp));
        CheckEqBool(ctx, "PlaceLot.QI ptr", op != nullptr, mp != nullptr);
        CheckEqBool(ctx, "PlaceLot.QI null", origQI(ob, iid, nullptr), CallSlot<bool>(mb, 0, iid, nullptr));
        origDtor(ob);
        reinterpret_cast<cTSWinProcPlaceLotDialog *>(mb)->~cTSWinProcPlaceLotDialog();
    }

    // Populated 4-way cross-side ctor/dtor lifetime test.
    auto runFourWay = [&](bool ctorOrig, bool dtorOrig, const char *label) {
        gLog.clear();
        FakeBtnObj res("res"), comm("comm"), ok("ok");
        FakeTextEditObj edit("edit");
        Fake cmd("cmd");
        AddRefHandlers(cmd);
        difftest::AllocationCounter ac;
        uint8_t *buf = static_cast<uint8_t *>(GameNew(cTSWinProcPlaceLotDialog::kSize));
        std::memset(buf, 0, cTSWinProcPlaceLotDialog::kSize);
        if (ctorOrig) origCtor(buf);
        else ::new (buf) cTSWinProcPlaceLotDialog();

        auto *obj = reinterpret_cast<cTSWinProcPlaceLotDialog *>(buf);
        obj->mResBtn = static_cast<cIGZWinBtn *>(res.get());
        obj->mCommBtn = static_cast<cIGZWinBtn *>(comm.get());
        obj->mOkBtn = static_cast<cIGZWinBtn *>(ok.get());
        obj->mNameEdit = static_cast<cIGZWinTextEdit *>(edit.get());
        obj->mCommandTarget = static_cast<cITSUICommandTarget *>(cmd.get());
        {
            difftest::NotCounted nc;
            gLog.clear();
        }
        if (dtorOrig) origDelDtor(buf, 1);
        else cTSWinProcPlaceLotDialogAdapters::DeletingDestructor(obj, nullptr, 1);
        CheckEq(ctx, label, ac.Blocks(), 0);
        return gLog;
    };
    const auto lOO = runFourWay(true, true, "PlaceLot OO leaks");
    const auto lOM = runFourWay(true, false, "PlaceLot OM leaks");
    const auto lMO = runFourWay(false, true, "PlaceLot MO leaks");
    const auto lMM = runFourWay(false, false, "PlaceLot MM leaks");
    SameLogs(ctx, "PlaceLot 4-way OM", lOO, lOM);
    SameLogs(ctx, "PlaceLot 4-way MO", lOO, lMO);
    SameLogs(ctx, "PlaceLot 4-way MM", lOO, lMM);
}

DIFF_TEST(TSWinProcPlaceLotDialog_MessagesAndFilter, 0x7b0a43)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaPlaceLotCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaPlaceLotDtor);
    auto *origMsg = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaPlaceLotMsg);
    auto *origKeyDown = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaPlaceLotKeyDown);
    auto *origFilter = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaPlaceLotFilter);
    auto *origGetName = ctx.Original<void(__thiscall *)(void *, cIGZString *)>(kRvaPlaceLotGetName);
    auto *origIsComm = ctx.Original<bool(__thiscall *)(void *)>(kRvaPlaceLotIsComm);

    Cells cells(ctx);
    Fake framework{"fw"};
    AddRefHandlers(framework);
    Fake winMgr{"winMgr"};
    AddRefHandlers(winMgr);
    void *focusedWin = nullptr;
    winMgr.On(37, 0, [&](void *, const uint32_t *) { return U(focusedWin); });
    winMgr.On(38, 1, [](void *, const uint32_t *) {
        LogNC("winMgr.SetFocus");
        return 0u;
    });
    winMgr.On(7, 3, [](void *, const uint32_t *a) {
        LogNC("winMgr.EndModal(" + Hex(a[0]) + "," + N(a[2]) + ")");
        return 1u;
    });
    framework.On(5, 3, [&](void *, const uint32_t *a) {
        if (a[0] == kSvcWinMgr && a[1] == kIidWinMgr) {
            WriteOut(a[2], winMgr.get());
            LogNC("winMgr.AddRef");
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });
    FakeResMgr resMgr;
    resMgr.Put(0x83, 0x1d, "Default Lot");
    Fake nb{"nb"};
    AddRefHandlers(nb);
    nb.On(56, 1, [](void *, const uint32_t *) { return 0u; });
    Fake globals{"globals"};
    AddRefHandlers(globals);
    globals.On(6, 0, [&](void *, const uint32_t *) { return U(nb.get()); });
    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellWinMgr, winMgr.get());
    cells.Set(kCellGlobals, globals.get());
    cells.Set(kCellResMgr, resMgr.get());

    FakeBtnObj res("res"), comm("comm"), ok("ok");
    FakeTextEditObj edit("edit");
    FakeWinObj dlgWin("dlgWin");

    uint8_t ob[cTSWinProcPlaceLotDialog::kSize]{}, mb[cTSWinProcPlaceLotDialog::kSize]{};
    origCtor(ob);
    ::new (mb) cTSWinProcPlaceLotDialog();
    auto setup = [&](uint8_t *b) {
        auto *p = reinterpret_cast<cTSWinProcPlaceLotDialog *>(b);
        p->mResBtn = static_cast<cIGZWinBtn *>(res.get());
        p->mCommBtn = static_cast<cIGZWinBtn *>(comm.get());
        p->mOkBtn = static_cast<cIGZWinBtn *>(ok.get());
        p->mNameEdit = static_cast<cIGZWinTextEdit *>(edit.get());
    };
    setup(ob);
    setup(mb);

    // GetLotName (populated + null mNameEdit) & IsCommunityLot
    edit.text.FromChar("Oakwood");
    cRZString on, mn;
    origGetName(ob + 8, on.AsInterface());
    CallSlot<void>(mb + 8, 5, mn.AsInterface());
    CheckEqStr(ctx, "PlaceLot.GetLotName", on.ToChar(), mn.ToChar());
    {
        uint8_t obN[cTSWinProcPlaceLotDialog::kSize]{}, mbN[cTSWinProcPlaceLotDialog::kSize]{};
        origCtor(obN);
        ::new (mbN) cTSWinProcPlaceLotDialog();
        cRZString onN("keep"), mnN("keep");
        origGetName(obN + 8, onN.AsInterface());
        CallSlot<void>(mbN + 8, 5, mnN.AsInterface());
        CheckEqStr(ctx, "PlaceLot.GetLotName null", onN.ToChar(), mnN.ToChar());
        origDtor(obN);
        reinterpret_cast<cTSWinProcPlaceLotDialog *>(mbN)->~cTSWinProcPlaceLotDialog();
    }

    for (int mask = 0; mask < 4; ++mask) {
        res.checked = (mask & 1) != 0;
        comm.checked = (mask & 2) != 0;
        CheckEqBool(ctx, "PlaceLot.IsComm", origIsComm(ob + 8), CallSlot<bool>(mb + 8, 6));
    }

    // DoWinProcMessage: KeyDown Esc/Enter/other, 0x11, EditKeyDown Enter(empty/nonempty)/Esc, EditTextChanged.
    edit.text.FromChar("  Lot  ");
    WindowMessage msgs[] = {
        {5, 0x1b, 0, 0},
        {5, 0x0d, 0, 0},
        {5, 'A', 0, 0},
        {0x11, 0, 0, 0},
        {cTSWinProcPlaceLotDialog::kMsgEditKeyDown, 0, 0x0d, 0},
        {cTSWinProcPlaceLotDialog::kMsgEditKeyDown, 0, 0x1b, 0},
        {cTSWinProcPlaceLotDialog::kMsgEditTextChanged, 0, 0, 0},
        {0x9999, 0, 0, 0},
    };
    for (auto &msg : msgs) {
        gLog.clear();
        bool r1 = origMsg(ob, dlgWin.get(), &msg);
        auto l1 = gLog;
        gLog.clear();
        bool r2 = CallSlot<bool>(mb, 3, dlgWin.get(), &msg);
        CheckEqBool(ctx, "PlaceLot.Msg", r1, r2);
        SameLogs(ctx, "PlaceLot.Msg log", l1, gLog);
    }
    // kMsgEditKeyDown Return with empty edit text falls through and returns true.
    {
        edit.text.FromChar("");
        WindowMessage emptyRet{cTSWinProcPlaceLotDialog::kMsgEditKeyDown, 0, 0x0d, 0};
        CheckEqBool(ctx, "PlaceLot.EditKeyDown empty Ret", origMsg(ob, dlgWin.get(), &emptyRet),
                    CallSlot<bool>(mb, 3, dlgWin.get(), &emptyRet));
        edit.text.FromChar("  Lot  ");
    }
    // OnCommand with non-button-click param1 returns false.
    {
        WindowMessage nonBtn{3, 0x1111, 1, 1};
        CheckEqBool(ctx, "PlaceLot.OnCommand nonBtn", CallSlot<bool>(ob, 13, dlgWin.get(), &nonBtn),
                    CallSlot<bool>(mb, 13, dlgWin.get(), &nonBtn));
    }

    // OnKeyDown (slot 15): Enter enabled/disabled, Esc, other.
    for (uint32_t key : {0x0du, 0x1bu, 0x41u}) {
        for (uint32_t fl : {0u, 2u}) {
            ok.win.flags = fl;
            WindowMessage msg{0, 0, 0, key};
            gLog.clear();
            bool r1 = origKeyDown(ob, dlgWin.get(), &msg);
            auto l1 = gLog;
            gLog.clear();
            bool r2 = CallSlot<bool>(mb, 15, dlgWin.get(), &msg);
            CheckEqBool(ctx, "PlaceLot.KeyDown", r1, r2);
            SameLogs(ctx, "PlaceLot.KeyDown log", l1, gLog);
        }
    }

    // FilterMessage (+12 slot 3): non-key, modifier keys, focused matching default, focused non-matching, unfocused.
    for (uint32_t mid : {1u, 5u, 7u}) {
        for (uint32_t key : {0x10u, 0x11u, 0x12u, 0x41u}) {
            focusedWin = edit.win.get();
            edit.text.FromChar("Default Lot");
            WindowMessage msg{mid, key, 0, 0};
            gLog.clear();
            bool r1 = origFilter(ob + 12, dlgWin.get(), &msg);
            auto l1 = gLog;
            gLog.clear();
            bool r2 = CallSlot<bool>(mb + 12, 3, dlgWin.get(), &msg);
            CheckEqBool(ctx, "PlaceLot.Filter", r1, r2);
            SameLogs(ctx, "PlaceLot.Filter log", l1, gLog);
        }
    }
    focusedWin = nullptr;
    {
        WindowMessage msg{5, 'X', 0, 0};
        CheckEqBool(ctx, "PlaceLot.Filter unfocused", origFilter(ob + 12, dlgWin.get(), &msg),
                    CallSlot<bool>(mb + 12, 3, dlgWin.get(), &msg));
    }
    focusedWin = edit.win.get();
    edit.text.FromChar("Custom Lot");
    {
        WindowMessage msg{5, 'X', 0, 0};
        CheckEqBool(ctx, "PlaceLot.Filter nondefault", origFilter(ob + 12, dlgWin.get(), &msg),
                    CallSlot<bool>(mb + 12, 3, dlgWin.get(), &msg));
    }

    origDtor(ob);
    reinterpret_cast<cTSWinProcPlaceLotDialog *>(mb)->~cTSWinProcPlaceLotDialog();
}

DIFF_TEST(TSWinProcPlaceLotDialog_ClickLoadAndModal, 0x7b13c3)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaPlaceLotCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaPlaceLotDtor);
    auto *origAttach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaPlaceLotAttach);
    auto *origDetach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaPlaceLotDetach);
    auto *origClick = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaPlaceLotClick);
    auto *origLoad = ctx.Original<bool(__thiscall *)(void *, cIGZScriptableControlSet **)>(kRvaPlaceLotLoad);
    auto *origModal = ctx.Original<bool(__thiscall *)(void *)>(kRvaPlaceLotShowModal);

    Cells cells(ctx);
    Fake framework{"fw"}, winMgr{"winMgr"}, mainWin{"mainWin"}, uiSvcMgr{"uiSvcMgr"}, targetStack{"targetStack"};
    AddRefHandlers(framework);
    AddRefHandlers(winMgr);
    AddRefHandlers(mainWin);
    AddRefHandlers(uiSvcMgr);
    AddRefHandlers(targetStack);
    mainWin.On(49, 0, [](void *, const uint32_t *) { return 800u; });
    mainWin.On(50, 0, [](void *, const uint32_t *) { return 600u; });
    winMgr.On(3, 0, [&](void *, const uint32_t *) { return U(mainWin.get()); });
    winMgr.On(7, 3, [](void *, const uint32_t *a) {
        LogNC("winMgr.SendInput(" + Hex(a[0]) + "," + N(a[2]) + ")");
        return 1u;
    });
    winMgr.On(42, 1, [](void *, const uint32_t *) {
        LogNC("winMgr.DoModal");
        return 1u;
    });
    targetStack.On(4, 1, [](void *, const uint32_t *) {
        LogNC("targetStack.Push");
        return 0u;
    });
    targetStack.On(5, 1, [](void *, const uint32_t *) {
        LogNC("targetStack.Pop");
        return 0u;
    });
    uiSvcMgr.On(6, 0, [&](void *, const uint32_t *) { return U(targetStack.get()); });
    bool serveWinMgr = true;
    framework.On(5, 3, [&](void *, const uint32_t *a) {
        if (serveWinMgr && a[0] == kSvcWinMgr && a[1] == kIidWinMgr) {
            WriteOut(a[2], winMgr.get());
            LogNC("winMgr.AddRef");
            return 1u;
        }
        if (a[0] == kSvcUISvcMgr && a[1] == kIidUISvcMgr) {
            WriteOut(a[2], uiSvcMgr.get());
            LogNC("uiSvcMgr.AddRef");
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });

    FakeResMgr resMgr;
    resMgr.Put(0x99, 9, "Bad");
    resMgr.Put(0x99, 10, "Chars");
    resMgr.Put(0x99, 11, "Error");
    resMgr.Put(0x82, 8, "Exists");
    resMgr.Put(0x82, 9, "Dup");
    resMgr.Put(0x83, 0x1d, "New Lot");

    bool dupFound = false;
    Fake nb{"nb"};
    AddRefHandlers(nb);
    nb.On(56, 1, [&](void *, const uint32_t *) {
        LogNC("nb.FindLotByName");
        return dupFound ? 1u : 0u;
    });
    Fake globals{"globals"};
    AddRefHandlers(globals);
    globals.On(6, 0, [&](void *, const uint32_t *) { return U(nb.get()); });
    Fake toolbar{"toolbar"};
    AddRefHandlers(toolbar);
    toolbar.On(82, 5, [](void *, const uint32_t *a) {
        const auto *b = reinterpret_cast<const cIGZString *>(a[0]);
        const auto *t = reinterpret_cast<const cIGZString *>(a[1]);
        LogNC("toolbar.ShowDialog(" + std::string(t->ToChar()) + "|" + std::string(b->ToChar()) + ")");
        return 0u;
    });

    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellWinMgr, winMgr.get());
    cells.Set(kCellGlobals, globals.get());
    cells.Set(kCellToolbar, toolbar.get());
    cells.Set(kCellResMgr, resMgr.get());

    Fake cmdTarget{"cmdTarget"}, cmdTargetWin{"cmdTargetWin"};
    AddRefHandlers(cmdTarget);
    AddRefHandlers(cmdTargetWin);
    cmdTarget.On(8, 1, [](void *, const uint32_t *) {
        LogNC("cmd.SetName");
        return 0u;
    });
    cmdTarget.On(10, 1, [](void *, const uint32_t *) {
        LogNC("cmd.SetDesc");
        return 0u;
    });
    cmdTarget.On(11, 5, [](void *, const uint32_t *a) {
        LogNC("cmd.CreateCommand(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        return 0u;
    });
    cmdTargetWin.On(3, 0, [&](void *, const uint32_t *) { return U(cmdTarget.get()); });
    cmdTargetWin.On(4, 2, [](void *, const uint32_t *) {
        LogNC("cmdWin.SetWindow");
        return 1u;
    });

    shape::StandIn comStand{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadStand{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    gStandComObj = &cmdTargetWin;
    gStandComOk = true;

    FakeBtnObj res("res"), comm("comm"), ok("ok");
    FakeTextEditObj edit("edit");
    FakeWinObj dlgWin("dlgWin");
    FakeWinGenObj dlgGen("dlgGen", &dlgWin);
    FakeWinObj parentWin("parentWin");
    dlgWin.genPtr = dlgGen.get();
    dlgWin.parent = parentWin.get();
    dlgWin.children[1] = res.get();
    dlgWin.children[2] = comm.get();
    dlgWin.children[0xa000] = ok.get();
    dlgWin.children[3] = edit.get();
    FakeScriptSetObj scriptSet(&dlgWin);

    uint8_t ob[cTSWinProcPlaceLotDialog::kSize]{}, mb[cTSWinProcPlaceLotDialog::kSize]{};
    origCtor(ob);
    ::new (mb) cTSWinProcPlaceLotDialog();

    // LoadDialog (+8 slot 3)
    gStandLoadOk = true;
    gStandLoadSet = scriptSet.get();
    cIGZScriptableControlSet *os = nullptr, *ms = nullptr;
    gLog.clear();
    bool lr1 = origLoad(ob + 8, &os);
    auto l1 = gLog;
    gLog.clear();
    bool lr2 = CallSlot<bool>(mb + 8, 3, &ms);
    CheckEqBool(ctx, "PlaceLot.LoadDialog", lr1, lr2);
    SameLogs(ctx, "PlaceLot.LoadDialog log", l1, gLog);

    // Attach (slot 6)
    gLog.clear();
    bool ar1 = origAttach(ob, dlgWin.get(), nullptr);
    l1 = gLog;
    gLog.clear();
    bool ar2 = CallSlot<bool>(mb, 6, dlgWin.get(), nullptr);
    CheckEqBool(ctx, "PlaceLot.Attach", ar1, ar2);
    SameLogs(ctx, "PlaceLot.Attach log", l1, gLog);

    // ShowModal (+8 slot 4)
    gLog.clear();
    bool sm1 = origModal(ob + 8);
    l1 = gLog;
    gLog.clear();
    bool sm2 = CallSlot<bool>(mb + 8, 4);
    CheckEqBool(ctx, "PlaceLot.ShowModal", sm1, sm2);
    SameLogs(ctx, "PlaceLot.ShowModal log", l1, gLog);

    // ShowModal with null winMgr returns false and resets mShowing.
    serveWinMgr = false;
    cells.Set(kCellWinMgr, nullptr);
    {
        bool nr1 = origModal(ob + 8);
        bool nr2 = CallSlot<bool>(mb + 8, 4);
        CheckEqBool(ctx, "PlaceLot.ShowModal null winMgr orig=false", false, nr1);
        CheckEqBool(ctx, "PlaceLot.ShowModal null winMgr ours=false", false, nr2);
    }
    serveWinMgr = true;
    cells.Set(kCellWinMgr, winMgr.get());

    // OnButtonClick (slot 25): res, comm, cancel, ok empty, ok invalid, ok dup, ok valid, unknown, null win.
    struct ClickCase {
        uint32_t id;
        const char *text;
        bool dup;
        bool useWin;
    };
    ClickCase cases[] = {
        {1, "A", false, true},   {2, "A", false, true},    {0xa001, "A", false, true},
        {0xa000, "", false, true}, {0xa000, "a:b", false, true}, {0xa000, "Good", true, true},
        {0xa000, "Good", false, true}, {0x999, "Good", false, true}, {1, "A", false, false},
    };
    for (const auto &cc : cases) {
        dupFound = cc.dup;
        edit.text.FromChar(cc.text);
        WindowMessage msg{3, cTSWinProcPlaceLotDialog::kCommandButtonClick, cc.id, 1};
        void *w = cc.useWin ? dlgWin.get() : nullptr;
        gLog.clear();
        bool cr1 = origClick(ob, w, &msg);
        l1 = gLog;
        gLog.clear();
        bool cr2 = CallSlot<bool>(mb, 25, w, &msg);
        CheckEqBool(ctx, cc.text, cr1, cr2);
        SameLogs(ctx, cc.text, l1, gLog);
    }

    // Detach (slot 7)
    gLog.clear();
    bool dr1 = origDetach(ob, nullptr, nullptr);
    l1 = gLog;
    gLog.clear();
    bool dr2 = CallSlot<bool>(mb, 7, nullptr, nullptr);
    CheckEqBool(ctx, "PlaceLot.Detach", dr1, dr2);
    SameLogs(ctx, "PlaceLot.Detach log", l1, gLog);
    CheckEq(ctx, "PlaceLot.Detach mWindow cleared", U(ReadPtr(ob, 0x10)), U(ReadPtr(mb, 0x10)));
    CheckEq(ctx, "PlaceLot.Detach mWindow is null", 0u, U(ReadPtr(mb, 0x10)));

    origDtor(ob);
    reinterpret_cast<cTSWinProcPlaceLotDialog *>(mb)->~cTSWinProcPlaceLotDialog();
}

// ===========================================================================
// 3. cTSWinProcSimlessLotValueUI
// ===========================================================================

DIFF_TEST(TSWinProcSimlessLotValueUI_FormatIntegerLocalized, 0x743d7e)
{
    GameHeapScope heapScope;
    auto *origFn = ctx.Original<cRZString *(__cdecl *)(int32_t)>(kRvaFormatInt);
    Cells cells(ctx);
    // Pre-initialize the original image's function-local static (0x10de4d8, guard 0x10de4f8) so it doesn't call
    // _register_onexit_function on the uninitialized original CRT.
    auto *origStr = ctx.image.At<cRZString>(0x10de4d8);
    cells.Set(0x10de4f8, uint32_t(0));
    origStr->Construct();
    struct StrGuard {
        cRZString *s;
        ~StrGuard() { s->Destruct(); }
    } strGuard{origStr};
    Fake langSvc{"langSvc"}, fmt{"fmt"};
    AddRefHandlers(langSvc);
    AddRefHandlers(fmt);
    bool fmtOk = true;
    fmt.On(18, 3, [&](void *, const uint32_t *a) {
        const int64_t val = int64_t(a[0]) | (int64_t(a[1]) << 32);
        auto *out = reinterpret_cast<cIGZString *>(a[2]);
        if (fmtOk) {
            cRZString s;
            s.Sprintf("[%lld]", static_cast<long long>(val));
            out->Copy(s);
            return 1u;
        }
        return 0u;
    });
    langSvc.On(38, 1, [&](void *, const uint32_t *) { return U(fmt.get()); });

    for (bool haveSvc : {false, true}) {
        for (bool ok : {false, true}) {
            fmtOk = ok;
            cells.Set(kCellLangSvc, haveSvc ? langSvc.get() : nullptr);
            for (int32_t v : {0, 42, -17, 12345}) {
                cRZString *o = origFn(v);
                cRZString *m = FormatIntegerLocalized(v);
                CheckEqStr(ctx, "FormatInt", o->ToChar(), m->ToChar());
            }
        }
    }
}

DIFF_TEST(TSWinProcSimlessLotValueUI_LifetimeAndSlots, 0x62d1e6)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaSimlessCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessDtor);
    auto *origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaSimlessDelDtor);
    auto *origCreate = ctx.Original<cITSWinProcSimlessLotValueUI *(__cdecl *)()>(kRvaSimlessCreate);
    auto *origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(kRvaSimlessQI);

    // Create + QI
    {
        difftest::AllocationCounter ac;
        cITSWinProcSimlessLotValueUI *o = origCreate();
        cITSWinProcSimlessLotValueUI *m = cTSWinProcSimlessLotValueUI::Create();
        void *oBase = static_cast<uint8_t *>(static_cast<void *>(o)) - 8;
        void *mBase = static_cast<uint8_t *>(static_cast<void *>(m)) - 8;
        for (uint32_t iid : {1u, cITSWinProcSimlessLotValueUI::kIID, cIGZWinProc::kIid, 0x1234u}) {
            void *op = nullptr, *mp = nullptr;
            CheckEqBool(ctx, "Simless.QI", origQI(oBase, iid, &op), CallSlot<bool>(mBase, 0, iid, &mp));
            CheckEqBool(ctx, "Simless.QI ptr", op != nullptr, mp != nullptr);
            CheckEqBool(ctx, "Simless.QI null", origQI(oBase, iid, nullptr), CallSlot<bool>(mBase, 0, iid, nullptr));
        }
        // Folded overrides on +0 slot 8, +8 slot 3, +8 slot 4, +12 slot 3.
        CheckEqBool(ctx, "Simless.slot8", CallSlot<bool>(oBase, 8, nullptr, 0), CallSlot<bool>(mBase, 8, nullptr, 0));
        auto *ob = static_cast<uint8_t *>(oBase);
        auto *mb = static_cast<uint8_t *>(mBase);
        CheckEq(ctx, "Simless.AsWinProc",
                reinterpret_cast<uint8_t *>(CallSlot<void *>(ob + 8, 3)) - ob,
                reinterpret_cast<uint8_t *>(CallSlot<void *>(mb + 8, 3)) - mb);
        {
            difftest::NotCounted nc;
            FakeWinObj dummyWin("dummyWin");
            WritePtr(ob, 0x18, dummyWin.get());
            WritePtr(mb, 0x18, dummyWin.get());
            CheckEq(ctx, "Simless.GetWindow", U(CallSlot<void *>(ob + 8, 4)), U(CallSlot<void *>(mb + 8, 4)));
            WritePtr(ob, 0x18, nullptr);
            WritePtr(mb, 0x18, nullptr);
        }
        CheckEqBool(ctx, "Simless.DoMessage", CallSlot<bool>(ob + 12, 3, nullptr),
                    CallSlot<bool>(mb + 12, 3, nullptr));
        origDelDtor(oBase, 1);
        cTSWinProcSimlessLotValueUIAdapters::DeletingDestructor(static_cast<cTSWinProcSimlessLotValueUI *>(mBase),
                                                                nullptr, 1);
        CheckEq(ctx, "Simless.Create leaks", ac.Blocks(), 0);
    }

    // Populated 4-way cross-side ctor/dtor lifetime test (CRT std::set<uint32_t>!).
    auto runFourWay = [&](bool ctorOrig, bool dtorOrig, const char *label) {
        gLog.clear();
        FakeWinObj w("win"), p("popup");
        difftest::AllocationCounter ac;
        uint8_t *buf = static_cast<uint8_t *>(GameNew(cTSWinProcSimlessLotValueUI::kSize));
        std::memset(buf, 0, cTSWinProcSimlessLotValueUI::kSize); // DEVIATION(init): +0x10/+0x14/+0x24 left unset
        if (ctorOrig) origCtor(buf);
        else ::new (buf) cTSWinProcSimlessLotValueUI();
        auto *obj = reinterpret_cast<cTSWinProcSimlessLotValueUI *>(buf);
        obj->mWindow = static_cast<ifaces::cIGZWin *>(w.get());
        obj->mPopupWin = static_cast<ifaces::cIGZWin *>(p.get());
        obj->mMessageIds.insert(0x200);
        obj->mMessageIds.insert(0x300);
        {
            difftest::NotCounted nc;
            gLog.clear();
        }
        if (dtorOrig) origDelDtor(buf, 1);
        else cTSWinProcSimlessLotValueUIAdapters::DeletingDestructor(obj, nullptr, 1);
        CheckEq(ctx, label, ac.Blocks(), 0);
        return gLog;
    };
    const auto lOO = runFourWay(true, true, "Simless OO leaks");
    const auto lOM = runFourWay(true, false, "Simless OM leaks");
    const auto lMO = runFourWay(false, true, "Simless MO leaks");
    const auto lMM = runFourWay(false, false, "Simless MM leaks");
    SameLogs(ctx, "Simless 4-way OM", lOO, lOM);
    SameLogs(ctx, "Simless 4-way MO", lOO, lMO);
    SameLogs(ctx, "Simless 4-way MM", lOO, lMM);
}

DIFF_TEST(TSWinProcSimlessLotValueUI_VisibilityAndModal, 0x62de12)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaSimlessCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessDtor);
    auto *origAttach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaSimlessAttach);
    auto *origDetach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaSimlessDetach);
    auto *origClick = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaSimlessClick);
    auto *origLoad = ctx.Original<bool(__thiscall *)(void *)>(kRvaSimlessLoadUI);
    auto *origPos = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessUpdatePos);
    auto *origShow = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessShow);
    auto *origHide = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessHide);
    auto *origEn = ctx.Original<void(__thiscall *)(void *, bool)>(kRvaSimlessSetEnabled);
    auto *origFA = ctx.Original<void(__thiscall *)(void *, bool)>(kRvaSimlessSetFlagA);
    auto *origFB = ctx.Original<void(__thiscall *)(void *, bool)>(kRvaSimlessSetFlagB);
    auto *origClose = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessCloseModal);

    Cells cells(ctx);
    Fake framework{"fw"}, msgSrv{"msgSrv"}, winMgr{"winMgr"}, mainWin{"mainWin"}, toolbar{"toolbar"};
    AddRefHandlers(framework);
    AddRefHandlers(msgSrv);
    AddRefHandlers(winMgr);
    AddRefHandlers(mainWin);
    AddRefHandlers(toolbar);
    msgSrv.On(5, 2, [](void *, const uint32_t *a) {
        LogNC("msgSrv.Add(" + Hex(a[1]) + ")");
        return 1u;
    });
    msgSrv.On(6, 2, [](void *, const uint32_t *a) {
        LogNC("msgSrv.Rem(" + Hex(a[1]) + ")");
        return 1u;
    });
    framework.On(5, 3, [&](void *, const uint32_t *a) {
        if (a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) {
            WriteOut(a[2], msgSrv.get());
            LogNC("msgSrv.AddRef");
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });
    winMgr.On(3, 0, [&](void *, const uint32_t *) { return U(mainWin.get()); });
    winMgr.On(7, 3, [](void *, const uint32_t *a) {
        LogNC("winMgr.EndModal(" + Hex(a[0]) + "," + N(a[2]) + ")");
        return 1u;
    });
    winMgr.On(42, 1, [](void *, const uint32_t *) {
        LogNC("winMgr.DoModal");
        return 1u;
    });
    FakeWinObj overlayParent("overlayParent");
    toolbar.On(13, 0, [&](void *, const uint32_t *) { return U(overlayParent.get()); });

    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellMsgServer, msgSrv.get());
    cells.Set(kCellWinMgr, winMgr.get());
    cells.Set(kCellToolbar, toolbar.get());
    cells.Set(kCellGlobals, nullptr);
    cells.Set(kCellWorldDB, nullptr);
    void *savedOwnedWorldDB = ts2_rva_10cc45c;
    ts2_rva_10cc45c = nullptr;
    struct OwnedWorldGuard {
        void *saved;
        ~OwnedWorldGuard() { ts2_rva_10cc45c = saved; }
    } ownedWorldGuard{savedOwnedWorldDB};

    shape::StandIn loadStand{0xb41b50, &LoadUIScript, &StandLoadUIScript};

    FakeWinObj win("simWin"), popup("popup");
    win.winMgr = winMgr.get();
    win.children[cTSWinProcSimlessLotValueUI::kPopupChildId] = popup.get();

    uint8_t ob[cTSWinProcSimlessLotValueUI::kSize]{}, mb[cTSWinProcSimlessLotValueUI::kSize]{};
    origCtor(ob);
    ::new (mb) cTSWinProcSimlessLotValueUI();

    // LoadUI (+8 slot 5): with toolbar + parent, null toolbar.
    gStandLoadOk = true;
    gStandLoadSet = nullptr;
    gLog.clear();
    bool lr1 = origLoad(ob + 8);
    auto l1 = gLog;
    gLog.clear();
    bool lr2 = CallSlot<bool>(mb + 8, 5);
    CheckEqBool(ctx, "Simless.LoadUI", lr1, lr2);
    SameLogs(ctx, "Simless.LoadUI log", l1, gLog);
    cells.Set(kCellToolbar, nullptr);
    CheckEqBool(ctx, "Simless.LoadUI null", origLoad(ob + 8), CallSlot<bool>(mb + 8, 5));
    cells.Set(kCellToolbar, toolbar.get());

    // Attach (slot 6) & UpdatePosition (+8 slot 6)
    win.left = 10;
    win.top = 10;
    gLog.clear();
    bool ar1 = origAttach(ob, win.get(), nullptr);
    l1 = gLog;
    win.left = 10;
    win.top = 10;
    gLog.clear();
    bool ar2 = CallSlot<bool>(mb, 6, win.get(), nullptr);
    CheckEqBool(ctx, "Simless.Attach", ar1, ar2);
    SameLogs(ctx, "Simless.Attach log", l1, gLog);

    win.left = 0;
    win.top = 0x28;
    origPos(ob + 8);
    CallSlot<void>(mb + 8, 6);

    // Show/Hide & SetEnabled/SetFlagA/SetFlagB truth table
    for (int i = 0; i < 8; ++i) {
        bool a = (i & 1) != 0, b = (i & 2) != 0, e = (i & 4) != 0;
        gLog.clear();
        origFA(ob + 8, a);
        origFB(ob + 8, b);
        origEn(ob + 8, e);
        l1 = gLog;
        gLog.clear();
        CallSlot<void>(mb + 8, 10, a);
        CallSlot<void>(mb + 8, 11, b);
        CallSlot<void>(mb + 8, 9, e);
        SameLogs(ctx, "Simless.Flags", l1, gLog);
    }
    origShow(ob + 8);
    CallSlot<void>(mb + 8, 7);
    origHide(ob + 8);
    CallSlot<void>(mb + 8, 8);

    // OnCommand (+0 slot 13 folded 0x62d007) + OnButtonClick (slot 25) + CloseModal (0x62d2fd)
    {
        WindowMessage openMsg{3, cTSWinProcSimlessLotValueUI::kCommandButtonClick, 10, 1};
        gLog.clear();
        bool r1 = CallSlot<bool>(ob, 13, win.get(), &openMsg);
        l1 = gLog;
        gLog.clear();
        bool r2 = CallSlot<bool>(mb, 13, win.get(), &openMsg);
        CheckEqBool(ctx, "Simless.OnCommand open", r1, r2);
        SameLogs(ctx, "Simless.OnCommand open log", l1, gLog);

        // Re-entrant click while mInModal == true calls CloseModal.
        WriteU8(ob, 0x20, 1);
        WriteU8(mb, 0x20, 1);
        gLog.clear();
        bool c1 = origClick(ob, win.get(), &openMsg);
        l1 = gLog;
        gLog.clear();
        bool c2 = CallSlot<bool>(mb, 25, win.get(), &openMsg);
        CheckEqBool(ctx, "Simless.Click inModal", c1, c2);
        SameLogs(ctx, "Simless.Click inModal log", l1, gLog);

        WindowMessage closeMsg{3, cTSWinProcSimlessLotValueUI::kCommandButtonClick, 0xacb50200u, 1};
        gLog.clear();
        c1 = origClick(ob, win.get(), &closeMsg);
        l1 = gLog;
        gLog.clear();
        c2 = CallSlot<bool>(mb, 25, win.get(), &closeMsg);
        CheckEqBool(ctx, "Simless.Click close", c1, c2);
        SameLogs(ctx, "Simless.Click close log", l1, gLog);

        origClose(ob);
        cTSWinProcSimlessLotValueUIAdapters::CloseModal(reinterpret_cast<cTSWinProcSimlessLotValueUI *>(mb));
        WriteU8(ob, 0x20, 0);
        WriteU8(mb, 0x20, 0);

        WindowMessage unkMsg{3, cTSWinProcSimlessLotValueUI::kCommandButtonClick, 999, 1};
        CheckEqBool(ctx, "Simless.Click unk", origClick(ob, win.get(), &unkMsg),
                    CallSlot<bool>(mb, 25, win.get(), &unkMsg));
        WindowMessage nonCmd{3, 0x1111, 10, 1};
        CheckEqBool(ctx, "Simless.OnCommand nonCmd", CallSlot<bool>(ob, 13, win.get(), &nonCmd),
                    CallSlot<bool>(mb, 13, win.get(), &nonCmd));
    }

    // Detach (slot 7)
    WriteU8(ob, 0x20, 1);
    WriteU8(mb, 0x20, 1);
    gLog.clear();
    bool dr1 = origDetach(ob, nullptr, nullptr);
    l1 = gLog;
    gLog.clear();
    bool dr2 = CallSlot<bool>(mb, 7, nullptr, nullptr);
    CheckEqBool(ctx, "Simless.Detach", dr1, dr2);
    SameLogs(ctx, "Simless.Detach log", l1, gLog);
    CheckEq(ctx, "Simless.Detach mInModal cleared", uint32_t(ReadU8(ob, 0x20)), uint32_t(ReadU8(mb, 0x20)));

    origDtor(ob);
    reinterpret_cast<cTSWinProcSimlessLotValueUI *>(mb)->~cTSWinProcSimlessLotValueUI();
}

DIFF_TEST(TSWinProcSimlessLotValueUI_PopulateLotInfo, 0x62d520)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaSimlessCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessDtor);
    auto *origPop = ctx.Original<void(__thiscall *)(void *)>(kRvaSimlessPopulate);

    Cells cells(ctx);
    cRZString moneyBuf;
    gStandMoneyOut = &moneyBuf;
    shape::StandIn moneyStand{0x743c47, &UIMakeMoneyString, &StandMakeMoney};

    FakeResMgr resMgr;
    resMgr.Put(0xd3, 4, "Val: %s");
    resMgr.Put(0xd3, 5, "%s x %s");
    resMgr.Put(0xd3, 6, "NH: %s");
    resMgr.Put(0xd3, 7, "Type: %s");
    resMgr.Put(0xd3, 9, "Owner: %s");
    for (uint16_t e : {0x0bu, 0x0cu, 0x0du, 0x0eu, 0x10u, 0x37u, 0x38u, 0x39u, 0x3au, 0x3bu, 0x3cu}) {
        cRZString s;
        s.Sprintf("LotType_%u", e);
        resMgr.Put(0xd3, e, s.ToChar());
    }

    cRZString nhName("Pleasantview"), lotName("123 Main"), ownerName("Goth");
    int32_t lotType = 0;
    int16_t ownerId = 5;
    Fake nbInfo{"nbInfo"}, nbSubInfo{"nbSubInfo"}, gsc{"gsc"}, nbMgr{"nbMgr"}, neighbor{"neighbor"}, sim{"sim"},
        lot{"lot"}, globals{"globals"};
    for (Fake *f : {&nbInfo, &nbSubInfo, &gsc, &nbMgr, &neighbor, &sim, &lot, &globals}) AddRefHandlers(*f);

    nbInfo.On(4, 0, [&](void *, const uint32_t *) { return U(&nhName); });
    nbSubInfo.On(20, 0, [&](void *, const uint32_t *) { return U(&lotName); });
    nbSubInfo.On(32, 0, [&](void *, const uint32_t *) { return uint32_t(lotType); });
    nbSubInfo.On(33, 0, [&](void *, const uint32_t *) { return uint32_t(uint16_t(ownerId)); });
    gsc.On(6, 0, [&](void *, const uint32_t *) { return U(nbInfo.get()); });
    gsc.On(9, 0, [&](void *, const uint32_t *) { return U(nbSubInfo.get()); });
    neighbor.On(40, 1, [&](void *, const uint32_t *a) {
        reinterpret_cast<cIGZString *>(a[0])->Copy(ownerName);
        return 0u;
    });
    nbMgr.On(16, 2, [&](void *, const uint32_t *) { return U(neighbor.get()); });
    lot.On(11, 0, [](void *, const uint32_t *) {
        LogNC("lot.PrepareValue");
        return 0u;
    });
    sim.On(40, 1, [](void *, const uint32_t *) { return 45000u; });
    globals.On(3, 0, [&](void *, const uint32_t *) { return U(sim.get()); });
    globals.On(8, 0, [&](void *, const uint32_t *) { return 1u; });
    globals.On(10, 0, [&](void *, const uint32_t *) { return U(nbMgr.get()); });
    globals.On(13, 0, [&](void *, const uint32_t *) { return U(lot.get()); });
    globals.On(23, 0, [&](void *, const uint32_t *) { return U(gsc.get()); });
    struct RealFloatWorldDB {
        void *vtbl[81]{};
        void **vptr;
        static float __fastcall GetW(void *, void *) { return 3.0f; }
        static float __fastcall GetH(void *, void *) { return 4.0f; }
        RealFloatWorldDB() : vptr(vtbl)
        {
            vtbl[79] = reinterpret_cast<void *>(&GetW);
            vtbl[80] = reinterpret_cast<void *>(&GetH);
        }
        void *get() { return &vptr; }
    } worldDB;

    cells.Set(kCellGlobals, globals.get());
    cells.Set(kCellResMgr, resMgr.get());
    cells.Set(kCellWorldDB, worldDB.get());
    cells.Set(kCellLangSvc, nullptr);

    FakeWinObj win("popWin"), popup("popup");
    FakeTextObj t1("t1001"), t2("t1002"), t3("t1003"), t4("t1004"), t5("t1005"), t7("t1007");
    win.children[0x1001] = t1.get();
    win.children[0x1002] = t2.get();
    win.children[0x1003] = t3.get();
    win.children[0x1004] = t4.get();
    win.children[0x1005] = t5.get();
    win.children[0x1007] = t7.get();

    uint8_t ob[cTSWinProcSimlessLotValueUI::kSize]{}, mb[cTSWinProcSimlessLotValueUI::kSize]{};
    origCtor(ob);
    ::new (mb) cTSWinProcSimlessLotValueUI();
    auto *oo = reinterpret_cast<cTSWinProcSimlessLotValueUI *>(ob);
    auto *mo = reinterpret_cast<cTSWinProcSimlessLotValueUI *>(mb);
    oo->mWindow = static_cast<ifaces::cIGZWin *>(win.get());
    oo->mPopupWin = static_cast<ifaces::cIGZWin *>(popup.get());
    mo->mWindow = static_cast<ifaces::cIGZWin *>(win.get());
    mo->mPopupWin = static_cast<ifaces::cIGZWin *>(popup.get());

    for (int32_t lt = 0; lt <= 11; ++lt) {
        lotType = lt;
        ownerId = (lt == 0) ? 0 : 5;
        gLog.clear();
        origPop(ob);
        auto l1 = gLog;
        gLog.clear();
        mo->PopulateLotInfo();
        SameLogs(ctx, "Simless.PopulateLotInfo", l1, gLog);
    }

    origDtor(ob);
    mo->~cTSWinProcSimlessLotValueUI();
}

// ===========================================================================
// 4. cTSWinProcVacationCollection
// ===========================================================================

DIFF_TEST(TSWinProcVacationCollection_TokenizeRZString, 0x1ad41d)
{
    GameHeapScope heapScope;
    auto *origFn = ctx.Original<bool(__thiscall *)(const cIGZString *, const char *, cRZStringVector *)>(kRvaTokenize);
    const char *inputs[] = {"0,10,20,30,45", "", "single", "a,b,,c", "x;y,z"};
    const char *delims[] = {",", ",;"};
    for (const char *in : inputs) {
        for (const char *d : delims) {
            cRZString src(in);
            cRZStringVector ov{nullptr, nullptr, nullptr}, mv{nullptr, nullptr, nullptr};
            bool r1 = origFn(src.AsInterface(), d, &ov);
            bool r2 = TokenizeRZString(src.AsInterface(), nullptr, d, &mv);
            CheckEqBool(ctx, in, r1, r2);
            CheckEq(ctx, "Tokenize.count", uint32_t(ov.Count()), uint32_t(mv.Count()));
            for (int32_t i = 0; i < ov.Count() && i < mv.Count(); ++i) {
                CheckEqStr(ctx, "Tokenize.elem", ov.mFirst[i].ToChar(), mv.mFirst[i].ToChar());
            }
            ov.Tidy();
            mv.Tidy();
        }
    }
    // Null delimiter
    {
        cRZString src("1,2");
        cRZStringVector ov{nullptr, nullptr, nullptr}, mv{nullptr, nullptr, nullptr};
        CheckEqBool(ctx, "Tokenize.nullDelim", origFn(src.AsInterface(), nullptr, &ov),
                    TokenizeRZString(src.AsInterface(), nullptr, nullptr, &mv));
        ov.Tidy();
        mv.Tidy();
    }
}

DIFF_TEST(TSWinProcVacationCollection_LifetimeAndSlots, 0x70bbab)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaVacCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaVacDtor);
    auto *origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaVacDelDtor);
    auto *origCreate = ctx.Original<cITSWinProcVacationCollection *(__cdecl *)()>(kRvaVacCreate);
    auto *origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(kRvaVacQI);

    // Create + QI
    {
        difftest::AllocationCounter ac;
        cITSWinProcVacationCollection *o = origCreate();
        cITSWinProcVacationCollection *m = cTSWinProcVacationCollection::Create();
        void *oBase = static_cast<uint8_t *>(static_cast<void *>(o)) - 8;
        void *mBase = static_cast<uint8_t *>(static_cast<void *>(m)) - 8;
        for (uint32_t iid : {cITSWinProcVacationCollection::kIID, cIGZWinProc::kIid, 1u, 0x999u}) {
            void *op = nullptr, *mp = nullptr;
            CheckEqBool(ctx, "Vac.QI", origQI(oBase, iid, &op), CallSlot<bool>(mBase, 0, iid, &mp));
            CheckEqBool(ctx, "Vac.QI ptr", op != nullptr, mp != nullptr);
            CheckEqBool(ctx, "Vac.QI null", origQI(oBase, iid, nullptr), CallSlot<bool>(mBase, 0, iid, nullptr));
        }
        origDelDtor(oBase, 1);
        cTSWinProcVacationCollectionAdapters::DeletingDestructor(static_cast<cTSWinProcVacationCollection *>(mBase),
                                                                 nullptr, 1);
        CheckEq(ctx, "Vac.Create leaks", ac.Blocks(), 0);
    }

    // Populated 4-way cross-side ctor/dtor lifetime test (all 12 counted members including mStarImages[5]!).
    auto runFourWay = [&](bool ctorOrig, bool dtorOrig, const char *label) {
        gLog.clear();
        FakeWinObj win("win"), p1("p1"), p2("p2");
        FakeBtnObj closeB("close"), prevB("prev"), nextB("next");
        FakeTextObj tTitle("title"), tSub("sub"), tDesc("desc");
        FakeBitmapObj stars[5] = {FakeBitmapObj("s0"), FakeBitmapObj("s1"), FakeBitmapObj("s2"), FakeBitmapObj("s3"),
                                  FakeBitmapObj("s4")};
        Fake meter("meter"), person("person");
        AddRefHandlers(meter);
        AddRefHandlers(person);
        difftest::AllocationCounter ac;
        uint8_t *buf = static_cast<uint8_t *>(GameNew(cTSWinProcVacationCollection::kSize));
        std::memset(buf, 0, cTSWinProcVacationCollection::kSize);
        if (ctorOrig) origCtor(buf);
        else ::new (buf) cTSWinProcVacationCollection();
        auto *obj = reinterpret_cast<cTSWinProcVacationCollection *>(buf);
        obj->mWindow = static_cast<ifaces::cIGZWin *>(win.get());
        obj->mCloseBtn = static_cast<cIGZWinBtn *>(closeB.get());
        obj->mPrevBtn = static_cast<cIGZWinBtn *>(prevB.get());
        obj->mNextBtn = static_cast<cIGZWinBtn *>(nextB.get());
        obj->mTitleText = static_cast<cIGZWinText *>(tTitle.get());
        obj->mSubtitleText = static_cast<cIGZWinText *>(tSub.get());
        obj->mDescText = static_cast<cIGZWinText *>(tDesc.get());
        for (int i = 0; i < 5; ++i) obj->mStarImages[i] = static_cast<cIGZWinBitmap *>(stars[i].get());
        obj->mProgressBar = static_cast<cIGZUnknown *>(meter.get());
        obj->mPage1 = static_cast<ifaces::cIGZWin *>(p1.get());
        obj->mPage2 = static_cast<ifaces::cIGZWin *>(p2.get());
        obj->mPerson = static_cast<cIGZUnknown *>(person.get());
        {
            difftest::NotCounted nc;
            gLog.clear();
        }
        if (dtorOrig) origDelDtor(buf, 1);
        else cTSWinProcVacationCollectionAdapters::DeletingDestructor(obj, nullptr, 1);
        CheckEq(ctx, label, ac.Blocks(), 0);
        return gLog;
    };
    const auto lOO = runFourWay(true, true, "Vac OO leaks");
    const auto lOM = runFourWay(true, false, "Vac OM leaks");
    const auto lMO = runFourWay(false, true, "Vac MO leaks");
    const auto lMM = runFourWay(false, false, "Vac MM leaks");
    SameLogs(ctx, "Vac 4-way OM", lOO, lOM);
    SameLogs(ctx, "Vac 4-way MO", lOO, lMO);
    SameLogs(ctx, "Vac 4-way MM", lOO, lMM);
}

DIFF_TEST(TSWinProcVacationCollection_LabelsStarsAndModal, 0x70c279)
{
    GameHeapScope heapScope;
    auto *origCtor = ctx.Original<void *(__thiscall *)(void *)>(kRvaVacCtor);
    auto *origDtor = ctx.Original<void(__thiscall *)(void *)>(kRvaVacDtor);
    auto *origAttach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaVacAttach);
    auto *origDetach = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(kRvaVacDetach);
    auto *origClick = ctx.Original<bool(__thiscall *)(void *, void *, WindowMessage *)>(kRvaVacClick);
    auto *origAccept = ctx.Original<bool(__thiscall *)(void *)>(kRvaVacAccept);
    auto *origCancel = ctx.Original<bool(__thiscall *)(void *)>(kRvaVacCancel);
    auto *origLoad = ctx.Original<bool(__thiscall *)(void *)>(kRvaVacLoad);
    auto *origLabels = ctx.Original<void(__thiscall *)(void *)>(kRvaVacLabels);
    auto *origStars = ctx.Original<void(__thiscall *)(void *)>(kRvaVacStars);
    auto *origModal = ctx.Original<bool(__thiscall *)(void *)>(kRvaVacShowModal);

    Cells cells(ctx);
    FakeResMgr resMgr;
    resMgr.Put(0x259, 1, "%d/%d");
    resMgr.Put(0x259, 2, "Mementos");
    resMgr.Put(0x25a, 1, "0,12,23,34,45");
    for (uint16_t e = 2; e <= 6; ++e) {
        cRZString s;
        s.Sprintf("Rank_%u", e - 2);
        resMgr.Put(0x25a, e, s.ToChar());
    }

    Fake framework{"fw"}, winMgr{"winMgr"}, mainWin{"mainWin"}, toolbar{"toolbar"}, globals{"globals"},
        objTable{"objTable"}, person{"person"}, meter{"meter"};
    for (Fake *f : {&framework, &winMgr, &mainWin, &toolbar, &globals, &objTable, &person, &meter}) AddRefHandlers(*f);

    mainWin.On(49, 0, [](void *, const uint32_t *) { return 800u; });
    mainWin.On(50, 0, [](void *, const uint32_t *) { return 600u; });
    winMgr.On(3, 0, [&](void *, const uint32_t *) { return U(mainWin.get()); });
    winMgr.On(7, 3, [](void *, const uint32_t *a) {
        LogNC("winMgr.SendInput(" + Hex(a[0]) + "," + N(a[2]) + ")");
        return 1u;
    });
    winMgr.On(42, 1, [](void *, const uint32_t *) {
        LogNC("winMgr.DoModal");
        return 1u;
    });
    toolbar.On(18, 0, [](void *, const uint32_t *) {
        LogNC("toolbar.PushPause");
        return 0u;
    });
    toolbar.On(19, 0, [](void *, const uint32_t *) {
        LogNC("toolbar.PopPause");
        return 0u;
    });
    bool serveWinMgr = true;
    framework.On(5, 3, [&](void *, const uint32_t *a) {
        if (serveWinMgr && a[0] == kSvcWinMgr && a[1] == kIidWinMgr) {
            WriteOut(a[2], winMgr.get());
            LogNC("winMgr.AddRef");
            return 1u;
        }
        WriteOut(a[2], nullptr);
        return 0u;
    });
    static uint32_t sEarnedLimit = 15;
    sEarnedLimit = 15;
    struct WidePersonFake {
        void *vtbl[170]{};
        void **vptr;
        static uint32_t __fastcall AddRef(void *, void *) { LogNC("person.AddRef"); return 2u; }
        static uint32_t __fastcall Release(void *, void *) { LogNC("person.Release"); return 1u; }
        static bool __fastcall HasMemento(void *, void *, uint32_t idx) { return idx < sEarnedLimit; }
        WidePersonFake() : vptr(vtbl)
        {
            vtbl[1] = reinterpret_cast<void *>(&AddRef);
            vtbl[2] = reinterpret_cast<void *>(&Release);
            vtbl[168] = reinterpret_cast<void *>(&HasMemento);
        }
        void *get() { return &vptr; }
    } widePerson;
    objTable.On(39, 0, [&](void *, const uint32_t *) { return U(widePerson.get()); });
    globals.On(26, 0, [&](void *, const uint32_t *) { return U(objTable.get()); });

    Fake dummyProc{"meterProc"};
    AddRefHandlers(dummyProc);
    meter.On(3, 0, [&](void *, const uint32_t *) { return U(dummyProc.get()); });
    for (unsigned s : {4u, 6u, 7u, 9u, 10u, 11u, 12u, 14u}) {
        meter.On(s, 1, [s](void *, const uint32_t *a) {
            LogNC("meter.slot" + N(s) + "(" + N(a[0]) + ")");
            return 0u;
        });
    }
    meter.On(8, 3, [](void *, const uint32_t *a) {
        LogNC("meter.SetProgress(" + N(a[0]) + ")");
        return 0u;
    });

    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellWinMgr, winMgr.get());
    cells.Set(kCellToolbar, toolbar.get());
    cells.Set(kCellGlobals, globals.get());
    cells.Set(kCellResMgr, resMgr.get());

    shape::StandIn comStand{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadStand{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    gStandComObj = &meter;
    gStandComOk = true;

    FakeWinObj win("vacWin"), p1("page1"), p2("page2"), parentWin("parentWin");
    FakeWinGenObj winGen("vacGen", &win), meterHost("meterHost", nullptr);
    win.genPtr = winGen.get();
    win.parent = parentWin.get();
    FakeBtnObj closeB("close"), prevB("prev"), nextB("next");
    win.children[0x3000] = meterHost.get();
    FakeTextObj tTitle("title"), tSub("sub"), tDesc("desc");
    FakeBitmapObj stars[5] = {FakeBitmapObj("s0"), FakeBitmapObj("s1"), FakeBitmapObj("s2"), FakeBitmapObj("s3"),
                              FakeBitmapObj("s4")};

    std::vector<FakeBtnObj *> icons;
    for (int i = 1; i <= 90; ++i) {
        auto *b = new FakeBtnObj("ico" + N(uint32_t(i)));
        icons.push_back(b);
        if (i <= 44) {
            p1.hasChild[uint32_t(i)] = true;
            p1.children[uint32_t(i)] = b->get();
        } else {
            p2.hasChild[uint32_t(i)] = true;
            p2.children[uint32_t(i)] = b->get();
        }
    }

    win.children[0xaaaa] = closeB.get();
    win.children[0x1004] = prevB.get();
    win.children[0x1005] = nextB.get();
    win.children[0x1000] = tTitle.get();
    win.children[0x2000] = tSub.get();
    win.children[0x2001] = tDesc.get();
    for (int i = 0; i < 5; ++i) win.children[0x1501 + i] = stars[i].get();
    win.children[0xa001] = p1.get();
    win.children[0xa002] = p2.get();

    FakeScriptSetObj scriptSet(&win);
    gStandLoadOk = true;
    gStandLoadSet = scriptSet.get();

    uint8_t ob[cTSWinProcVacationCollection::kSize]{}, mb[cTSWinProcVacationCollection::kSize]{};
    origCtor(ob);
    ::new (mb) cTSWinProcVacationCollection();

    // LoadDialog (slot 28)
    gLog.clear();
    bool ld1 = origLoad(ob);
    auto l1 = gLog;
    gLog.clear();
    bool ld2 = CallSlot<bool>(mb, 28);
    CheckEqBool(ctx, "Vac.LoadDialog", ld1, ld2);
    SameLogs(ctx, "Vac.LoadDialog log", l1, gLog);

    // Attach (slot 6)
    gLog.clear();
    bool ar1 = origAttach(ob, win.get(), nullptr);
    l1 = gLog;
    gLog.clear();
    bool ar2 = CallSlot<bool>(mb, 6, win.get(), nullptr);
    CheckEqBool(ctx, "Vac.Attach", ar1, ar2);
    SameLogs(ctx, "Vac.Attach log", l1, gLog);

    // UpdateStars (slot 30) & UpdateLabels (slot 29) across every star/rank boundary.
    for (uint32_t cnt : {0u, 11u, 12u, 22u, 23u, 33u, 34u, 44u, 45u}) {
        WriteU32(ob, 0x50, cnt);
        WriteU32(mb, 0x50, cnt);
        gLog.clear();
        origStars(ob);
        l1 = gLog;
        gLog.clear();
        CallSlot<void>(mb, 30);
        SameLogs(ctx, "Vac.UpdateStars", l1, gLog);

        gLog.clear();
        origLabels(ob);
        l1 = gLog;
        gLog.clear();
        CallSlot<void>(mb, 29);
        SameLogs(ctx, "Vac.UpdateLabels", l1, gLog);
    }

    // ORIGINAL-BUG(0x70c068): when mEarnedCount < tokens[0], original leaves `tier` holding `this`;
    // verify our side initializes tier = 0 (Rank_0) cleanly without calling the buggy original path.
    {
        resMgr.Put(0x25a, 1, "10,20,30");
        WriteU32(mb, 0x50, 0);
        gLog.clear();
        CallSlot<void>(mb, 29);
        bool sawRank0 = false;
        for (const auto &entry : gLog) {
            if (entry.find("desc.SetCaption(Rank_0)") != std::string::npos) sawRank0 = true;
        }
        CheckEqBool(ctx, "Vac.UpdateLabels tier default 0", true, sawRank0);
        resMgr.Put(0x25a, 1, "0,12,23,34,45");
    }

    // DoWinProcMessage (folded 0x6f6b44): Esc calls Cancel, 0x11 returns true, other falls back.
    {
        WindowMessage esc{5, 0x1b, 0, 0}, act{0x11, 0, 0, 0}, unk{0x999, 0, 0, 0};
        for (auto &msg : {esc, act, unk}) {
            gLog.clear();
            bool r1 = CallSlot<bool>(ob, 3, win.get(), &msg);
            l1 = gLog;
            gLog.clear();
            bool r2 = CallSlot<bool>(mb, 3, win.get(), &msg);
            CheckEqBool(ctx, "Vac.DoWinProcMessage", r1, r2);
            SameLogs(ctx, "Vac.DoWinProcMessage log", l1, gLog);
        }
    }

    // OnCommand (slot 13 folded 0x5d6cc9) + OnButtonClick (slot 25) + Accept/Cancel (slots 26/27)
    for (uint32_t id : {0x1004u, 0x1005u, 0xaaaau, 0x999u}) {
        WindowMessage msg{3, cTSWinProcVacationCollection::kCommandButtonClick, id, 1};
        gLog.clear();
        bool r1 = CallSlot<bool>(ob, 13, win.get(), &msg);
        l1 = gLog;
        gLog.clear();
        bool r2 = CallSlot<bool>(mb, 13, win.get(), &msg);
        CheckEqBool(ctx, "Vac.OnCommand", r1, r2);
        SameLogs(ctx, "Vac.OnCommand log", l1, gLog);
    }
    // OnCommand with non-button-click param1 returns false.
    {
        WindowMessage nonBtn{3, 0x1111, 0x1004, 1};
        CheckEqBool(ctx, "Vac.OnCommand nonBtn", CallSlot<bool>(ob, 13, win.get(), &nonBtn),
                    CallSlot<bool>(mb, 13, win.get(), &nonBtn));
    }
    CheckEqBool(ctx, "Vac.Click null win", origClick(ob, nullptr, nullptr), CallSlot<bool>(mb, 25, nullptr, nullptr));
    CheckEqBool(ctx, "Vac.Accept", origAccept(ob), CallSlot<bool>(mb, 26));
    CheckEqBool(ctx, "Vac.Cancel", origCancel(ob), CallSlot<bool>(mb, 27));

    // ShowModal (+8 slot 3)
    WriteU8(ob, 0x2c, 0);
    WriteU8(mb, 0x2c, 0);
    gLog.clear();
    bool sm1 = origModal(ob + 8);
    l1 = gLog;
    gLog.clear();
    bool sm2 = CallSlot<bool>(mb + 8, 3);
    CheckEqBool(ctx, "Vac.ShowModal", sm1, sm2);
    SameLogs(ctx, "Vac.ShowModal log", l1, gLog);

    // ShowModal with null winMgr returns false.
    serveWinMgr = false;
    cells.Set(kCellWinMgr, nullptr);
    {
        bool nr1 = origModal(ob + 8);
        bool nr2 = CallSlot<bool>(mb + 8, 3);
        CheckEqBool(ctx, "Vac.ShowModal null winMgr orig=false", false, nr1);
        CheckEqBool(ctx, "Vac.ShowModal null winMgr ours=false", false, nr2);
    }
    serveWinMgr = true;
    cells.Set(kCellWinMgr, winMgr.get());

    // Detach (slot 7) + Accept/Cancel with null mWindow
    WriteU32(ob, 0x50, 7);
    WriteU32(mb, 0x50, 7);
    gLog.clear();
    bool dr1 = origDetach(ob, nullptr, nullptr);
    l1 = gLog;
    gLog.clear();
    bool dr2 = CallSlot<bool>(mb, 7, nullptr, nullptr);
    CheckEqBool(ctx, "Vac.Detach", dr1, dr2);
    SameLogs(ctx, "Vac.Detach log", l1, gLog);
    CheckEq(ctx, "Vac.Detach mEarnedCount cleared", ReadU32(ob, 0x50), ReadU32(mb, 0x50));
    CheckEqBool(ctx, "Vac.Accept null", origAccept(ob), CallSlot<bool>(mb, 26));
    CheckEqBool(ctx, "Vac.Cancel null", origCancel(ob), CallSlot<bool>(mb, 27));

    origDtor(ob);
    reinterpret_cast<cTSWinProcVacationCollection *>(mb)->~cTSWinProcVacationCollection();
    for (FakeBtnObj *b : icons) delete b;
}

} // namespace u10a_test
