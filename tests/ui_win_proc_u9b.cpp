// Differential tests for cTSWinProcTutorialProgressDialog (+ 0x935247) and cTSWinProcGraphicsOptionsDialog
// (+ 0x7ae97d, 0x7af189, 0x7af5ca, 0x7af88c).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cIGZWinText.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSUIPaintingService.h" // ui_image::LoadUIImageResource
#include "ui/cTSWinProcGraphicsOptionsDialog.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"
#include "ui_world_fx.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

constexpr uint32_t kCellUIDefaults = 0x10f51b0;
constexpr uint32_t kCellWinMgrD = 0x10f51ac;
constexpr uint32_t kCellResourceMgr = 0x10f51a8;
constexpr uint32_t kRvaGZCOM = 0x1ae18d;
constexpr uint32_t kRvaLoadUIScript = 0xb41b50;
constexpr uint32_t kRvaLoadUIImage = 0x743877;
constexpr uint32_t kRvaServiceCallWithHeld = 0xb41750;
constexpr uint32_t kRvaGetAppOptionList = 0x1d0c60;
constexpr uint32_t kRvaPathExists = 0x1c1242;
constexpr uint32_t kRvaIniForEachKey = 0x9c5ef2;

constexpr uint32_t kSettingsSvcId = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr uint32_t kGraphicSysSvcId = 0xc416025c;
constexpr uint32_t kGraphicSysIid = 0x0073283c;

const vtpair::Entry kU9bVtPairs[] = {
    {"cTSWinProcTutorialProgressDialog", cTSWinProcTutorialProgressDialog::kOriginalVTable,
     &cTSWinProcTutorialProgressDialog::OwnVTable},
    {"cTSWinProcGraphicsOptionsDialog", cTSWinProcGraphicsOptionsDialog::kOriginalVTable,
     &cTSWinProcGraphicsOptionsDialog::OwnVTable},
    {"cTSWinProcGraphicsOptionsDialog_face", cTSWinProcGraphicsOptionsDialog::kOriginalFaceVTable,
     &cTSWinProcGraphicsOptionsDialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kU9bVtPairs);

void Check(difftest::Context &ctx, bool cond, const char *msg)
{
    if (!cond) ctx.Fail("%s", msg);
}

template <class A, class B>
void CheckEq(difftest::Context &ctx, const A &a, const B &b, const char *msg)
{
    if (!(a == b)) ctx.Fail("%s: mismatch", msg);
}

void CheckLogs(difftest::Context &ctx, const std::vector<std::string> &orig, const std::vector<std::string> &ours,
               const char *msg)
{
    if (orig == ours) return;
    size_t n = orig.size() < ours.size() ? orig.size() : ours.size();
    size_t i = 0;
    for (; i < n && orig[i] == ours[i]; ++i) {}
    ctx.Fail("%s: log diff at %zu (orig=%zu ours=%zu; orig='%s' ours='%s')", msg, i, orig.size(), ours.size(),
             i < orig.size() ? orig[i].c_str() : "<end>", i < ours.size() ? ours[i].c_str() : "<end>");
}

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

cIGZCOM *gActiveCom = nullptr;
cIGZCOM *__cdecl StandCom() { return gActiveCom; }

// Stand-in hooks
struct ScriptMock {
    bool ok = true;
    void *outSet = nullptr;
};
ScriptMock *gScript = nullptr;

bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                             bool sized)
{
    Log("LoadUIScript(" + Hex(instance) + "," + std::to_string(arg != nullptr) + "," + std::to_string(proc != nullptr) +
        "," + std::to_string(sized ? 1 : 0) + ")");
    if (gScript && gScript->ok) {
        if (out) *out = static_cast<cIGZScriptableControlSet *>(gScript->outSet);
        return true;
    }
    return false;
}

struct ImageMock {
    std::function<bool(uint32_t, uint32_t, void **, uint32_t)> fn;
};
ImageMock *gImgMock = nullptr;

bool __cdecl StandLoadImage(uint32_t inst, uint32_t iid, void **out, uint32_t grp)
{
    Log("LoadUIImage(" + Hex(inst) + "," + Hex(iid) + "," + Hex(grp) + ")");
    if (gImgMock && gImgMock->fn) return gImgMock->fn(inst, iid, out, grp);
    return false;
}

void __cdecl StandServiceCallWithHeld(const void *a1, uint32_t a2)
{
    Log("ServiceCallWithHeld(" + std::to_string(a1 != 0) + "," + Hex(a2) + ")");
}

struct OptionListMock {
    std::vector<std::string> paths;
};
OptionListMock *gOptList = nullptr;

struct OptListNode {
    OptListNode *next;
    OptListNode *prev;
    GZServiceString text;
};

bool __cdecl StandGetAppOptionList(uint32_t id, void *listPtr, uint32_t a, uint32_t b, int32_t mask)
{
    Log("GetAppOptionList(" + Hex(id) + "," + std::to_string(a) + "," + std::to_string(b) + "," +
        std::to_string(mask) + ")");
    auto *hdr = static_cast<appdebugger::ListHeader *>(listPtr);
    auto *sentinel = static_cast<OptListNode *>(hdr->mHead);
    if (gOptList) {
        for (const auto &s : gOptList->paths) {
            auto *node = static_cast<OptListNode *>(appdebugger::AllocateListNodes(1, 0));
            ::new (&node->text) GZServiceString(s.c_str());
            node->next = sentinel;
            node->prev = sentinel->prev;
            sentinel->prev->next = node;
            sentinel->prev = node;
            ++hdr->mSize;
        }
    }
    return true;
}

struct PathExistsMock {
    std::string existingPath;
};
PathExistsMock *gPathExists = nullptr;

bool __cdecl StandPathExists(const cIGZString &path)
{
    std::string s = path.ToChar();
    bool ok = (gPathExists && s == gPathExists->existingPath);
    Log("PathExists(" + s + ")=" + std::to_string(ok));
    return ok;
}

bool __fastcall StandIniForEachKey(void *, void *, const cIGZString &section, cRZIniFile::KeyCallback cb, void *ctx)
{
    Log("Ini.ForEachKey(" + std::string(section.ToChar()) + "," + std::to_string(cb != nullptr) + "," +
        std::to_string(ctx != nullptr) + ")");
    return true;
}

bool __fastcall StandAddOptionControl(void *, void *, uint32_t type, const cIGZString *key, const cIGZString *label,
                                      int32_t minVal, int32_t maxVal)
{
    Log("AddOption(" + std::to_string(type) + "," + std::string(key ? key->ToChar() : "<null>") + "," +
        std::string(label ? label->ToChar() : "<null>") + "," + std::to_string(minVal) + "," + std::to_string(maxVal) +
        ")");
    return true;
}

// Reusable Fake window state
struct WinState {
    int32_t left = 0, top = 0, right = 200, bottom = 100;
    uint32_t flags = 0;
    cRZString caption;
    Fake *parent = nullptr;
    bool insertOk = true;
    std::vector<std::pair<uint32_t, Fake *>> children;
    std::vector<std::pair<uint32_t, Fake *>> recChildren;
    struct IfaceRec {
        uint32_t id, iid;
        Fake *target;
    };
    std::vector<IfaceRec> ifaces;
    std::vector<IfaceRec> recIfaces;
    Fake *hostFace = nullptr;
};

void AttachWin(Fake &f, WinState &s)
{
    uiworld::CountRefs(f);
    f.On(uiworld::slot::kQueryInterface, 2, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".QI(" + Hex(a[0]) + ")");
        void *out = nullptr;
        bool ok = false;
        if (a[0] == cIGZWinProcHost::kIID && s.hostFace) {
            out = s.hostFace->get();
            ok = true;
        }
        std::memcpy(reinterpret_cast<void *>(a[1]), &out, sizeof(out));
        return ok ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinGetParent, 0, [&s](void *, const uint32_t *) { return U(s.parent ? s.parent->get() : nullptr); });
    f.On(uiworld::slot::kWinInsertChild, 1, [&f, &s](void *, const uint32_t *a) {
        auto *c = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
        Log(f.obj.label + ".InsertChild(" + (c ? c->label : "null") + ")");
        return s.insertOk ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinRemoveChild, 1, [&f](void *, const uint32_t *a) {
        auto *c = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
        Log(f.obj.label + ".RemoveChild(" + (c ? c->label : "null") + ")");
        return 1u;
    });
    f.On(uiworld::slot::kWinGetDirectChildById, 1, [&s](void *, const uint32_t *a) {
        for (auto &p : s.children)
            if (p.first == a[0]) return U(p.second ? p.second->get() : nullptr);
        return 0u;
    });
    f.On(uiworld::slot::kWinGetChildById, 1, [&s](void *, const uint32_t *a) {
        for (auto &p : s.recChildren)
            if (p.first == a[0]) return U(p.second ? p.second->get() : nullptr);
        for (auto &p : s.children)
            if (p.first == a[0]) return U(p.second ? p.second->get() : nullptr);
        return 0u;
    });
    f.On(uiworld::slot::kWinGetChildInterfaceDirect, 3, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".GetChildIface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        void *out = nullptr;
        bool ok = false;
        for (auto &r : s.ifaces) {
            if (r.id == a[0] && r.iid == a[1] && r.target) {
                out = r.target->get();
                ok = true;
                break;
            }
        }
        std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof(out));
        return ok ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinGetChildInterface, 3, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".GetChildIfaceRec(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        void *out = nullptr;
        bool ok = false;
        for (auto &r : s.recIfaces) {
            if (r.id == a[0] && r.iid == a[1] && r.target) {
                out = r.target->get();
                ok = true;
                break;
            }
        }
        std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof(out));
        return ok ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinGetWidth, 0, [&s](void *, const uint32_t *) { return uint32_t(s.right - s.left); });
    f.On(uiworld::slot::kWinGetHeight, 0, [&s](void *, const uint32_t *) { return uint32_t(s.bottom - s.top); });
    f.On(uiworld::slot::kWinGetLeft, 0, [&s](void *, const uint32_t *) { return uint32_t(s.left); });
    f.On(uiworld::slot::kWinGetTop, 0, [&s](void *, const uint32_t *) { return uint32_t(s.top); });
    f.On(uiworld::slot::kWinGetRight, 0, [&s](void *, const uint32_t *) { return uint32_t(s.right); });
    f.On(uiworld::slot::kWinGetBottom, 0, [&s](void *, const uint32_t *) { return uint32_t(s.bottom); });
    f.On(uiworld::slot::kWinSetWidth, 1, [&f, &s](void *, const uint32_t *a) {
        int32_t w = static_cast<int32_t>(a[0]);
        Log(f.obj.label + ".SetWidth(" + std::to_string(w) + ")");
        s.right = s.left + w;
        return 0u;
    });
    f.On(uiworld::slot::kWinSetHeight, 1, [&f, &s](void *, const uint32_t *a) {
        int32_t h = static_cast<int32_t>(a[0]);
        Log(f.obj.label + ".SetHeight(" + std::to_string(h) + ")");
        s.bottom = s.top + h;
        return 0u;
    });
    f.On(uiworld::slot::kWinSetSize, 2, [&f, &s](void *, const uint32_t *a) {
        int32_t w = static_cast<int32_t>(a[0]), h = static_cast<int32_t>(a[1]);
        Log(f.obj.label + ".SetSize(" + std::to_string(w) + "," + std::to_string(h) + ")");
        s.right = s.left + w;
        s.bottom = s.top + h;
        return 0u;
    });
    f.On(uiworld::slot::kWinSetArea, 4, [&f, &s](void *, const uint32_t *a) {
        s.left = static_cast<int32_t>(a[0]);
        s.top = static_cast<int32_t>(a[1]);
        s.right = static_cast<int32_t>(a[2]);
        s.bottom = static_cast<int32_t>(a[3]);
        Log(f.obj.label + ".SetArea(" + std::to_string(s.left) + "," + std::to_string(s.top) + "," +
            std::to_string(s.right) + "," + std::to_string(s.bottom) + ")");
        return 0u;
    });
    f.On(uiworld::slot::kWinMoveTo, 2, [&f, &s](void *, const uint32_t *a) {
        int32_t x = static_cast<int32_t>(a[0]), y = static_cast<int32_t>(a[1]);
        Log(f.obj.label + ".MoveTo(" + std::to_string(x) + "," + std::to_string(y) + ")");
        int32_t w = s.right - s.left, h = s.bottom - s.top;
        s.left = x;
        s.top = y;
        s.right = x + w;
        s.bottom = y + h;
        return 0u;
    });
    f.On(uiworld::slot::kWinSetID, 1, [&f](void *, const uint32_t *a) {
        Log(f.obj.label + ".SetID(" + Hex(a[0]) + ")");
        return 0u;
    });
    f.On(uiworld::slot::kWinIsFlagSet, 1, [&s](void *, const uint32_t *a) { return (s.flags & a[0]) != 0 ? 1u : 0u; });
    f.On(uiworld::slot::kWinSetFlag, 2, [&f](void *, const uint32_t *a) {
        Log(f.obj.label + ".SetFlag(" + Hex(a[0]) + "," + std::to_string(a[1]) + ")");
        return 0u;
    });
    f.On(uiworld::slot::kWinSetVisible, 1, [&f](void *, const uint32_t *a) {
        Log(f.obj.label + ".SetVisible(" + std::to_string(a[0]) + ")");
        return 0u;
    });
    f.On(uiworld::slot::kWinHide, 0, [&f](void *, const uint32_t *) {
        Log(f.obj.label + ".Hide");
        return 0u;
    });
    f.On(uiworld::slot::kWinGetCaption, 0, [&s](void *, const uint32_t *) { return U(s.caption.AsInterface()); });
    f.On(90, 1, [&f, &s](void *, const uint32_t *a) {
        auto *str = reinterpret_cast<const cIGZString *>(a[0]);
        Log(f.obj.label + ".SetCaption(" + std::string(str ? str->ToChar() : "<null>") + ")");
        if (str) s.caption = *str;
        return 1u;
    });
    f.On(uiworld::slot::kWinInvalidate, 0, [&f](void *, const uint32_t *) {
        Log(f.obj.label + ".Invalidate");
        return 0u;
    });
    f.On(127, 2, [&f](void *, const uint32_t *a) {
        auto *v = reinterpret_cast<cRZVariant *>(a[1]);
        Log(f.obj.label + ".SetProperty(" + Hex(a[0]) + ",type=" + std::to_string(v ? v->mType : 0) +
            ",val=" + std::to_string(v ? v->mBool : 0) + ")");
        // Free the newly allocated cRZVariant so tests stay leak-free.
        if (v) delete v;
        return 1u;
    });
}

} // namespace

// =============================================================================
// PART A: cTSWinProcTutorialProgressDialog + 0x935247 (SetChildCaption)
// =============================================================================

DIFF_TEST(TSWinProcTutorialProgressDialog_SetChildCaption, 0x935247)
{
    using OrigFn = bool(__cdecl *)(ifaces::cIGZWin *, uint32_t, const cIGZString *);
    auto orig = ctx.Original<OrigFn>(0x935247);

    cRZString cap("Tutorial Title");
    for (int found = 0; found <= 1; ++found) {
        auto run = [&](bool ours) {
            gLog.clear();
            Fake root{"root"}, child{"child"};
            WinState rS, cS;
            if (found) rS.recChildren.push_back({0xa9000001u, &child});
            AttachWin(root, rS);
            AttachWin(child, cS);
            auto *w = reinterpret_cast<ifaces::cIGZWin *>(root.get());
            bool r = ours ? ui_text::SetChildCaption(w, 0xa9000001u, cap.AsInterface())
                          : orig(w, 0xa9000001u, cap.AsInterface());
            return std::make_pair(r, gLog);
        };
        auto [rO, lO] = run(false);
        auto [rN, lN] = run(true);
        CheckEq(ctx, rO, rN, "SetChildCaption ret");
        Check(ctx, lO == lN, "SetChildCaption log");
    }
}

DIFF_TEST(TSWinProcTutorialProgressDialog_CrossSidePopulated, 0x7c8773)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelFn = void *(__thiscall *)(void *, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(0x7c8773);
    auto origDtor = ctx.Original<DtorFn>(0x7c87b1);
    auto origDel = ctx.Original<DelFn>(0x7c881d);
    auto ourCtor = reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&cTSWinProcTutorialProgressDialog_Constructor));
    auto ourDtor = reinterpret_cast<DtorFn>(const_cast<uint8_t *>(&cTSWinProcTutorialProgressDialog_Destructor));

    std::vector<std::string> baseLog;
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            Fake win{"win"}, ctrl{"ctrl"};
            uiworld::CountRefs(win);
            uiworld::CountRefs(ctrl);
            gLog.clear();
            gLog.reserve(64);
            difftest::AllocationCounter allocs;
            {
                void *buf = ::operator new(cTSWinProcTutorialProgressDialog::kSize);
                std::memset(buf, 0xaa, cTSWinProcTutorialProgressDialog::kSize);
                if (ctorOurs) ourCtor(buf);
                else origCtor(buf);
                auto *dlg = static_cast<cTSWinProcTutorialProgressDialog *>(buf);
                CheckEq(ctx, dlg->mLoaded, uint8_t(0), "mLoaded zero");
                Check(ctx, dlg->mWindow.mObject == nullptr, "mWindow null");
                Check(ctx, dlg->mControls.mObject == nullptr, "mControls null");
                dlg->mWindow.mObject = win.get();
                dlg->mControls.mObject = ctrl.get();
                dlg->mText.mString = "Step %d of %d — long heap string past SSO";
                if (dtorOurs) ourDtor(buf);
                else origDtor(buf);
                ::operator delete(buf);
            }
            allocs.Stop();
            CheckEq(ctx, allocs.Blocks(), 0, "4-way populated blocks == 0");
            if (ctorOurs == 0 && dtorOurs == 0) baseLog = gLog;
            else Check(ctx, gLog == baseLog, "4-way Release order");
        }
    }

    // DeletingDestruct flags=0 and flags=1.
    for (uint32_t flags : {0u, 1u}) {
        auto run = [&](bool ours) {
            Fake win{"w"}, ctrl{"c"};
            uiworld::CountRefs(win);
            uiworld::CountRefs(ctrl);
            gLog.clear();
            gLog.reserve(32);
            difftest::AllocationCounter delAllocs;
            void *buf = ::operator new(cTSWinProcTutorialProgressDialog::kSize);
            if (ours) ourCtor(buf);
            else origCtor(buf);
            auto *dlg = static_cast<cTSWinProcTutorialProgressDialog *>(buf);
            dlg->mWindow.mObject = win.get();
            dlg->mControls.mObject = ctrl.get();
            void *ret = ours ? cTSWinProcTutorialProgressDialogAdapters::DeletingDestruct(buf, nullptr, flags)
                             : origDel(buf, flags);
            Check(ctx, ret == buf, "DeletingDestruct returns self");
            if (flags == 0u) ::operator delete(buf);
            delAllocs.Stop();
            CheckEq(ctx, delAllocs.Blocks(), 0, "DeletingDestruct frees iff flags&1");
            return gLog;
        };
        Check(ctx, run(false) == run(true), "DeletingDestruct log");
    }
}

DIFF_TEST(TSWinProcTutorialProgressDialog_SmallSlots, 0x7c883c)
{
    shape::StandIn standHeld(kRvaServiceCallWithHeld, &ServiceCallWithHeld, &StandServiceCallWithHeld);

    using MsgFn = bool(__thiscall *)(void *, ifaces::cIGZWin *, WindowMessage *);
    using NoArgBoolFn = bool(__thiscall *)(void *);
    using SetShownFn = void(__thiscall *)(void *, uint32_t);
    auto origDoMsg = ctx.Original<MsgFn>(0x7c883c);
    auto origGen5 = ctx.Original<MsgFn>(0x7c9350);
    auto origGen6 = ctx.Original<MsgFn>(0x674378);
    auto origCmd = ctx.Original<MsgFn>(0x7c9361);
    auto origDismiss = ctx.Original<NoArgBoolFn>(0x7c9348);
    auto origUnload = ctx.Original<NoArgBoolFn>(0x7c8891);
    auto origShown = ctx.Original<SetShownFn>(0x7c8924);

    // DoWinProcMessage (0x7c883c)
    for (int sc = 0; sc < 3; ++sc) {
        auto run = [&](bool ours) {
            gLog.clear();
            Fake win{"win"}, content{"content"};
            WinState wS, cS;
            if (sc == 0) wS.recChildren.push_back({0xa900000au, &content});
            AttachWin(win, wS);
            AttachWin(content, cS);
            cTSWinProcTutorialProgressDialog dlg;
            dlg.mWindow.mObject = win.get();
            WindowMessage msg{};
            msg.id = (sc < 2) ? 0x4b42dcc7u : 0x12345678u;
            msg.param3 = 42u;
            bool r = ours ? cTSWinProcTutorialProgressDialogAdapters::DoWinProcMessage(
                                &dlg, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                          : origDoMsg(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            dlg.mWindow.mObject = nullptr;
            return std::make_pair(r, gLog);
        };
        auto [rO, lO] = run(false);
        auto [rN, lN] = run(true);
        CheckEq(ctx, rO, rN, "DoWinProcMessage ret");
        Check(ctx, lO == lN, "DoWinProcMessage log");
    }

    // OnGenMessage5 (0x7c9350) + OnGenMessage6 (slot 7, folded 0x674378) + slot 25
    {
        auto run = [&](bool ours) {
            gLog.clear();
            Fake win{"win"};
            WinState wS;
            AttachWin(win, wS);
            cTSWinProcTutorialProgressDialog dlg;
            WindowMessage msg{};
            bool r5 = ours ? cTSWinProcTutorialProgressDialogAdapters::OnGenMessage5(
                                 &dlg, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                           : origGen5(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            if (ours) {
                auto savedLog = gLog;
                cRZWinProc4 *baseProc = &dlg;
                Check(ctx, !baseProc->OnGenMessage5(reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg),
                      "vtable OnGenMessage5");
                dlg.mWindow.Assign(win.get());
                gLog = std::move(savedLog);
            }
            bool heldAfter5 = (dlg.mWindow.mObject == win.get());
            bool r6 = ours ? dlg.OnGenMessage6(reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                           : origGen6(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            bool nullAfter6 = (dlg.mWindow.mObject == nullptr);
            bool r25 = dlg.UnidentifiedProgress25();
            return std::make_tuple(r5, heldAfter5, r6, nullAfter6, r25, gLog);
        };
        Check(ctx, run(false) == run(true), "Gen5/Gen6/slot25");
    }

    // OnCommand (0x7c9361)
    for (uint32_t p1 : {0x1111u, 0x287259f6u}) {
        for (uint32_t p2 : {0xa9000005u, 0xa9000006u, 0x9999u}) {
            for (uint32_t fl : {0u, 0x1000u}) {
                auto run = [&](bool ours) {
                    gLog.clear();
                    Fake win{"win"};
                    WinState wS;
                    wS.flags = fl;
                    AttachWin(win, wS);
                    cTSWinProcTutorialProgressDialog dlg;
                    dlg.mWindow.mObject = win.get();
                    WindowMessage msg{};
                    msg.param1 = p1;
                    msg.param2 = p2;
                    bool r = ours ? cTSWinProcTutorialProgressDialogAdapters::OnCommand(
                                        &dlg, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                                  : origCmd(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
                    dlg.mWindow.mObject = nullptr;
                    return std::make_pair(r, gLog);
                };
                auto [rO, lO] = run(false);
                auto [rN, lN] = run(true);
                CheckEq(ctx, rO, rN, "OnCommand ret");
                Check(ctx, lO == lN, "OnCommand log");
            }
        }
    }

    // Dismiss (0x7c9348) & Unload (0x7c8891)
    for (int sc = 0; sc < 4; ++sc) {
        auto run = [&](bool ours) {
            gLog.clear();
            Fake win{"win"}, ctrl{"ctrl"}, host{"host"};
            uiworld::CountRefs(ctrl);
            uiworld::CountRefs(host);
            host.On(7, 1, [](void *, const uint32_t *a) {
                Log("host.SetWinProc(" + std::to_string(a[0] != 0) + ")");
                return 1u;
            });
            WinState wS;
            if (sc == 1 || sc == 3) wS.hostFace = &host;
            AttachWin(win, wS);
            cTSWinProcTutorialProgressDialog dlg;
            if (sc != 0) dlg.mWindow.mObject = win.get();
            dlg.mControls.mObject = ctrl.get();
            bool r = false;
            if (sc == 3) {
                r = ours ? cTSWinProcTutorialProgressDialogAdapters::Dismiss(&dlg, nullptr) : origDismiss(&dlg);
                if (ours) {
                    cTSWinProcTutorialProgressDialog *vptr = &dlg;
                    Check(ctx, vptr->Dismiss(), "vtable Dismiss");
                }
            } else {
                r = ours ? cTSWinProcTutorialProgressDialogAdapters::Unload(&dlg, nullptr) : origUnload(&dlg);
            }
            bool cleared = (dlg.mWindow.mObject == nullptr && dlg.mControls.mObject == nullptr);
            return std::make_tuple(r, cleared, gLog);
        };
        Check(ctx, run(false) == run(true), ("Dismiss/Unload " + std::to_string(sc)).c_str());
    }

    // SetShown (0x7c8924) with low-byte truncation values.
    for (int hasWin = 0; hasWin <= 1; ++hasWin) {
        for (uint32_t shown : {0u, 1u, 0x100u, 0x101u}) {
            auto run = [&](bool ours) {
                gLog.clear();
                Fake win{"win"};
                WinState wS;
                AttachWin(win, wS);
                cTSWinProcTutorialProgressDialog dlg;
                if (hasWin) dlg.mWindow.mObject = win.get();
                if (ours) cTSWinProcTutorialProgressDialogAdapters::SetShown(&dlg, nullptr, shown);
                else origShown(&dlg, shown);
                dlg.mWindow.mObject = nullptr;
                return gLog;
            };
            Check(ctx, run(false) == run(true), "SetShown log");
        }
    }
}

DIFF_TEST(TSWinProcTutorialProgressDialog_Show, 0x7c8947)
{
    uiworld::World world(ctx);
    shape::StandIn standScript(kRvaLoadUIScript, &LoadUIScript, &StandLoadScript);
    shape::StandIn standImg(kRvaLoadUIImage, &ui_image::LoadUIImageResource, &StandLoadImage);

    using ShowFn = bool(__thiscall *)(void *, uint32_t, const cIGZString *, const cRZString *, uint32_t, int32_t,
                                      int32_t, uint32_t);
    auto origShow = ctx.Original<ShowFn>(0x7c8947);

    struct Case {
        bool haveWinMgr;
        bool preControls;
        bool scriptOk;
        bool nonNullCtrl;
        bool nonNullRoot;
        bool hostOk;
        bool preText;
        int32_t step;
        int32_t total;
        bool hasPicChild;
        uint32_t picInst;
        bool imgOk;
        bool modal;
        bool hasBtnA;
        bool hasBtnB;
        bool hasTexts;
        bool primaryFont;
        uint32_t besideLines;
        int32_t contentH;
        int32_t viewportH;
        bool hasFrame;
        bool hasScrollbar;
        bool hasWmMain;
    };
    const std::vector<Case> cases = {
        // 0: no winMgr
        {false, false, true, true, true, true, false, 1, 3, false, 0, false, false, false, false, false, true, 1, 80, 60, false, false, true},
        // 1: script fail with preControls
        {true, true, false, true, true, true, false, 1, 3, false, 0, false, false, false, false, false, true, 1, 80, 60, false, false, true},
        // 2: null ctrlSet
        {true, false, true, false, true, true, false, 1, 3, false, 0, false, false, false, false, false, true, 1, 80, 60, false, false, true},
        // 3: null rootWin
        {true, false, true, true, false, true, false, 1, 3, false, 0, false, false, false, false, false, true, 1, 80, 60, false, false, true},
        // 4: host QI fail
        {true, false, true, true, true, false, false, 1, 3, false, 0, false, false, false, false, false, true, 1, 80, 60, false, false, true},
        // 5: no picture, primary font missing -> fallback font, total==1, contentH < viewportH (growth=0), no frame/sb/wmMain
        {true, false, true, true, true, true, false, 1, 1, true, 0, false, false, false, false, true, false, 2, 40, 80, false, false, false},
        // 6: picture loaded, boundary text (== besideLines + 2 -> no split!), total > 1, frame + scrollbar + wmMain, contentH > 0x100 cap
        {true, false, true, true, true, true, false, 2, 5, true, 0x777u, true, false, false, false, true, true, 6, 300, 100, true, true, true},
        // 7: picture loaded, long text (> besideLines + 2 -> split via 0x6c76d9!), preText cached, modal=true
        {true, false, true, true, true, true, true, 3, 4, true, 0x888u, true, true, true, true, true, true, 7, 180, 90, true, true, true},
        // 8: picture child present, picInst!=0, imgOk=false, no text children
        {true, false, true, true, true, true, false, 1, 2, true, 0x999u, false, true, false, false, false, true, 1, 120, 100, false, false, true},
    };

    cRZString title("Step Title");
    cRZString body("This is the tutorial progress body text that wraps around the illustration image cleanly.");

    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &tc = cases[ci];
        auto run = [&](bool ours) {
            world.ResetRefs();
            gLog.clear();
            world.haveWinMgr = tc.haveWinMgr;
            world.cells.Set(kCellWinMgrD, world.winMgr.get());
            world.cells.Set(kCellResourceMgr, 0u); // cTSString leaves text empty deterministically

            Fake wmMain{"wmMain"};
            WinState wmMainS;
            wmMainS.right = 1024; wmMainS.bottom = 768;
            AttachWin(wmMain, wmMainS);
            world.winMgr.On(uiworld::slot::kWinMgrGetMainWindow, 0, [&](void *, const uint32_t *) {
                return tc.hasWmMain ? U(wmMain.get()) : 0u;
            });

            Fake preCtrl{"preCtrl"}, ctrlSet{"ctrlSet"}, root{"root"}, host{"host"};
            Fake vp{"vp"}, content{"content"}, stepLbl{"stepLbl"}, frame{"frame"};
            Fake titleWin{"titleWin"}, btnA{"btnA"}, btnB{"btnB"}, btnBWin{"btnBWin"};
            Fake picFace{"picFace"}, picWin{"picWin"}, img{"img"};
            Fake topFace{"topFace"}, topWin{"topWin"}, botFace{"botFace"}, botWin{"botWin"};
            Fake sbFace{"sbFace"}, sbWin{"sbWin"};
            Fake uiDef{"uiDef"}, font{"font"};

            uiworld::CountRefs(preCtrl);
            uiworld::CountRefs(ctrlSet);
            uiworld::CountRefs(host);
            uiworld::CountRefs(img);
            uiworld::CountRefs(picFace);
            uiworld::CountRefs(btnB);
            uiworld::CountRefs(topFace);
            uiworld::CountRefs(botFace);
            uiworld::CountRefs(sbFace);

            ctrlSet.On(8, 1, [&](void *, const uint32_t *) { return tc.nonNullRoot ? U(root.get()) : 0u; });
            host.On(7, 1, [](void *, const uint32_t *a) {
                Log("host.SetWinProc(" + std::to_string(a[0] != 0) + ")");
                return 1u;
            });

            WinState rootS, vpS, contS, stepS, frameS, titleS, btnAS, btnBS, picS, topS, botS, sbS;
            rootS.right = 320; rootS.bottom = 200;
            if (tc.hostOk) rootS.hostFace = &host;
            vpS.right = 280; vpS.bottom = tc.viewportH;
            contS.right = 280; contS.bottom = tc.contentH;
            stepS.left = 10; stepS.top = 170; stepS.right = 120; stepS.bottom = 190;
            stepS.caption.FromChar("Step %d of %d");
            frameS.right = 320; frameS.bottom = 200;
            topS.left = 10; topS.top = 12; topS.right = 260; topS.bottom = 40;
            botS.left = 10; botS.top = 40; botS.right = 260; botS.bottom = tc.contentH;
            sbS.right = 16; sbS.bottom = tc.viewportH;

            rootS.recChildren = {
                {0xa9000009u, &vp}, {0xa900000au, &content}, {0xa9000007u, &stepLbl}, {0xa9000001u, &titleWin},
            };
            if (tc.hasFrame) rootS.recChildren.push_back({0x4d90effcu, &frame});
            if (tc.hasBtnA) rootS.recChildren.push_back({0xa9000005u, &btnA});
            if (tc.hasPicChild) rootS.recIfaces.push_back({0xa9000003u, cIGZWinBitmap::kIID, &picFace});
            if (tc.hasBtnB) rootS.recIfaces.push_back({0xa9000006u, cIGZWinBtn::kIID, &btnB});
            if (tc.hasTexts) {
                rootS.recIfaces.push_back({0xa900000bu, cIGZWinText::kIID, &topFace});
                rootS.recIfaces.push_back({0xa9000004u, cIGZWinText::kIID, &botFace});
            }
            if (tc.hasScrollbar) rootS.recIfaces.push_back({0xa9000008u, cIGZWinScrollbar2::kIID, &sbFace});

            for (auto [f, s] : std::vector<std::pair<Fake *, WinState *>>{
                     {&root, &rootS}, {&vp, &vpS}, {&content, &contS}, {&stepLbl, &stepS}, {&frame, &frameS},
                     {&titleWin, &titleS}, {&btnA, &btnAS}, {&btnBWin, &btnBS}, {&picWin, &picS},
                     {&topWin, &topS}, {&botWin, &botS}, {&sbWin, &sbS}})
                AttachWin(*f, *s);

            // Preserve contentH on SetSize only when testing cap/growth cases without text resizing overriding it
            if (tc.hasTexts && tc.contentH > 200) {
                botWin.On(uiworld::slot::kWinGetBottom, 0, [&tc](void *, const uint32_t *) { return uint32_t(tc.contentH); });
            }

            img.On(9, 0, [](void *, const uint32_t *) { return 48u; });
            img.On(10, 0, [](void *, const uint32_t *) { return 36u; });
            picFace.On(3, 0, [&picWin](void *, const uint32_t *) { return U(picWin.get()); });
            picFace.On(4, 1, [](void *, const uint32_t *a) { Log("pic.SetImage(" + std::to_string(a[0] != 0) + ")"); return 0u; });

            btnB.On(49, 1, [](void *, const uint32_t *a) {
                auto *str = reinterpret_cast<const cIGZString *>(a[0]);
                Log("btnB.SetCaption(" + std::string(str ? str->ToChar() : "<null>") + ")");
                return 1u;
            });

            topFace.On(3, 0, [&topWin](void *, const uint32_t *) { return U(topWin.get()); });
            topFace.On(20, 1, [](void *, const uint32_t *a) { *reinterpret_cast<uint32_t *>(a[0]) = 0x123u; return 1u; });
            topFace.On(24, 2, [](void *, const uint32_t *a) {
                *reinterpret_cast<int8_t *>(a[0]) = 2;
                *reinterpret_cast<int8_t *>(a[1]) = 3;
                return 1u;
            });
            botFace.On(3, 0, [&botWin](void *, const uint32_t *) { return U(botWin.get()); });

            sbFace.On(3, 0, [&sbWin](void *, const uint32_t *) { return U(sbWin.get()); });
            sbFace.On(6, 2, [](void *, const uint32_t *a) { Log("sb.SetValue(" + std::to_string(int32_t(a[0])) + "," + std::to_string(a[1] & 0xffu) + ")"); return 1u; });
            sbFace.On(11, 2, [](void *, const uint32_t *a) { Log("sb.SetMax(" + std::to_string(int32_t(a[0])) + "," + std::to_string(a[1] & 0xffu) + ")"); return 1u; });
            sbFace.On(13, 2, [](void *, const uint32_t *a) { Log("sb.SetVisRange(" + std::to_string(int32_t(a[0])) + "," + std::to_string(a[1] & 0xffu) + ")"); return 1u; });
            sbFace.On(15, 1, [](void *, const uint32_t *a) { Log("sb.SetPageOverlap(" + std::to_string(int32_t(a[0])) + ")"); return 1u; });
            sbFace.On(17, 1, [](void *, const uint32_t *a) { Log("sb.SetInc(" + std::to_string(int32_t(a[0])) + ")"); return 1u; });

            font.On(35, 0, [](void *, const uint32_t *) { return 12u; });
            font.On(41, 5, [](void *, const uint32_t *a) { return a[1] >= 10u ? 10u : a[1]; });
            font.On(44, 3, [&tc](void *, const uint32_t *a) {
                Log("font.CountLines(len=" + std::to_string(a[1]) + ",w=" + std::to_string(a[2]) + ")");
                return tc.besideLines;
            });
            uiDef.On(5, 1, [&](void *, const uint32_t *a) {
                Log("uiDef.GetFont(" + Hex(a[0]) + ")");
                if (a[0] == 0x68963c4cu || tc.primaryFont) return U(font.get());
                return 0u;
            });
            world.cells.Set(kCellUIDefaults, uiDef.get());

            ScriptMock sMock{tc.scriptOk, tc.nonNullCtrl ? ctrlSet.get() : nullptr};
            gScript = &sMock;
            ImageMock iMock{[&](uint32_t, uint32_t, void **out, uint32_t) {
                if (tc.imgOk && out) {
                    *out = img.get();
                    return true;
                }
                return false;
            }};
            gImgMock = &iMock;

            cTSWinProcTutorialProgressDialog dlg;
            if (tc.preControls) dlg.mControls.mObject = preCtrl.get();
            if (tc.preText) dlg.mText.mString = "Cached %d/%d";

            bool r = ours ? cTSWinProcTutorialProgressDialogAdapters::Show(&dlg, nullptr, 0, title.AsInterface(), &body,
                                                                           tc.picInst, tc.step, tc.total,
                                                                           tc.modal ? 0x101u : 0x100u)
                          : origShow(&dlg, 0, title.AsInterface(), &body, tc.picInst, tc.step, tc.total,
                                     tc.modal ? 0x101u : 0x100u);
            uint8_t loaded = dlg.mLoaded;
            std::string savedFmt = dlg.mText.mString;
            dlg.mControls.mObject = nullptr;
            dlg.mWindow.mObject = nullptr;

            gScript = nullptr;
            gImgMock = nullptr;
            return std::make_tuple(r, loaded, savedFmt, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("Show ret " + std::to_string(ci)).c_str());
        CheckEq(ctx, std::get<1>(o), std::get<1>(n), ("Show loaded " + std::to_string(ci)).c_str());
        Check(ctx, std::get<2>(o) == std::get<2>(n), ("Show fmt " + std::to_string(ci)).c_str());
        Check(ctx, std::get<3>(o) == std::get<3>(n), ("Show log " + std::to_string(ci)).c_str());
    }
}

// =============================================================================
// PART B: cTSWinProcGraphicsOptionsDialog + helpers
// =============================================================================

DIFF_TEST(TSWinProcGraphicsOptionsDialog_CrossSidePopulated, 0x7ae819)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelFn = void *(__thiscall *)(void *, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(0x7ae819);
    auto origDtor = ctx.Original<DtorFn>(0x7ae8d7);
    auto origDel = ctx.Original<DelFn>(0x7ae935);
    auto ourCtor = reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&cTSWinProcGraphicsOptionsDialog_Constructor));
    auto ourDtor = reinterpret_cast<DtorFn>(const_cast<uint8_t *>(&cTSWinProcGraphicsOptionsDialog_Destructor));

    std::vector<std::string> baseLog;
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            Fake checkImg{"chk"}, sliderImg{"sld"};
            uiworld::CountRefs(checkImg);
            uiworld::CountRefs(sliderImg);
            gLog.clear();
            gLog.reserve(64);
            difftest::AllocationCounter allocs;
            {
                void *buf = ::operator new(cTSWinProcGraphicsOptionsDialog::kSize);
                std::memset(buf, 0xcc, cTSWinProcGraphicsOptionsDialog::kSize);
                if (ctorOurs) ourCtor(buf);
                else origCtor(buf);
                auto *dlg = static_cast<cTSWinProcGraphicsOptionsDialog *>(buf);
                Check(ctx, dlg->mWindow == nullptr, "mWindow null");
                CheckEq(ctx, dlg->mModalActive, uint8_t(0), "mModalActive 0");
                Check(ctx, dlg->mCheckImage.mObject == nullptr, "mCheckImage null");
                Check(ctx, dlg->mSliderImage.mObject == nullptr, "mSliderImage null");
                dlg->mCheckImage.mObject = checkImg.get();
                dlg->mSliderImage.mObject = sliderImg.get();

                cTSWinProcGraphicsOptionsDialog::OptionEntry e1;
                e1.mType = 1;
                e1.mKey.mString = "boolOptionKeyWithLongHeapAllocation";
                e1.mControlId = 0xb000;
                cTSWinProcGraphicsOptionsDialog::OptionEntry e2;
                e2.mType = 3;
                e2.mKey.mString = "sliderOptionKeyWithLongHeapAllocation";
                e2.mControlId = 0xb001;
                dlg->mOptions.push_back(e1);
                dlg->mOptions.push_back(e2);

                if (dtorOurs) ourDtor(buf);
                else origDtor(buf);
                ::operator delete(buf);
            }
            allocs.Stop();
            CheckEq(ctx, allocs.Blocks(), 0, "4-way populated blocks == 0");
            if (ctorOurs == 0 && dtorOurs == 0) baseLog = gLog;
            else Check(ctx, gLog == baseLog, "4-way Release order matches");
        }
    }

    for (uint32_t flags : {0u, 1u}) {
        auto run = [&](bool ours) {
            Fake cImg{"c"}, sImg{"s"};
            uiworld::CountRefs(cImg);
            uiworld::CountRefs(sImg);
            gLog.clear();
            gLog.reserve(32);
            difftest::AllocationCounter delAllocs;
            void *buf = ::operator new(cTSWinProcGraphicsOptionsDialog::kSize);
            if (ours) ourCtor(buf);
            else origCtor(buf);
            auto *dlg = static_cast<cTSWinProcGraphicsOptionsDialog *>(buf);
            dlg->mCheckImage.mObject = cImg.get();
            dlg->mSliderImage.mObject = sImg.get();
            void *ret = ours ? cTSWinProcGraphicsOptionsDialogAdapters::DeletingDestruct(buf, nullptr, flags)
                             : origDel(buf, flags);
            Check(ctx, ret == buf, "DeletingDestruct returns self");
            if (flags == 0u) ::operator delete(buf);
            delAllocs.Stop();
            CheckEq(ctx, delAllocs.Blocks(), 0, "DeletingDestruct frees iff flags&1");
            return gLog;
        };
        Check(ctx, run(false) == run(true), "DeletingDestruct log");
    }
}

DIFF_TEST(TSWinProcGraphicsOptionsDialog_SlotsAndCommands, 0x7af847)
{
    uiworld::World world(ctx);
    shape::StandIn standHeld(kRvaServiceCallWithHeld, &ServiceCallWithHeld, &StandServiceCallWithHeld);
    shape::StandIn standScript(kRvaLoadUIScript, &LoadUIScript, &StandLoadScript);

    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    using MsgFn = bool(__thiscall *)(void *, ifaces::cIGZWin *, WindowMessage *);
    using LoadDlgFn = bool(__thiscall *)(void *, cIGZScriptableControlSet **);
    using ShowModalFn = void(__thiscall *)(void *);

    auto origQI = ctx.Original<QIFn>(0x7af847);
    auto origDoMsg = ctx.Original<MsgFn>(0x7af3ae);
    auto origGen6 = ctx.Original<MsgFn>(0x7afeee);
    auto origCmd = ctx.Original<MsgFn>(0x7afebb);
    auto origBtnCmd = ctx.Original<MsgFn>(0x7afdea);
    auto origSldCmd = ctx.Original<MsgFn>(0x7afef7);
    auto origLoadDlg = ctx.Original<LoadDlgFn>(0x7af45b);
    auto origShowModal = ctx.Original<ShowModalFn>(0x7afb98);

    // QueryInterface (0x7af847) and its face adjustor thunk (0x7af884 at +8)
    auto origQIFaceThunk = ctx.Original<QIFn>(0x7af884);
    for (uint32_t iid : {cITSWinProcGraphicsOptionsDialog::kIid, 0x00000001u, 0x22e85d8eu, 0xdeadbeefu}) {
        for (int nullOut = 0; nullOut <= 1; ++nullOut) {
            cTSWinProcGraphicsOptionsDialog a, b;
            void *pA = nullptr, *pB = nullptr;
            bool rA = origQI(&a, iid, nullOut ? nullptr : &pA);
            bool rB = cTSWinProcGraphicsOptionsDialogAdapters::QueryInterface(&b, nullptr, iid, nullOut ? nullptr : &pB);
            CheckEq(ctx, rA, rB, "QI ret");
            if (!nullOut && rA) {
                CheckEq(ctx, static_cast<uint8_t *>(pA) - reinterpret_cast<uint8_t *>(&a),
                        static_cast<uint8_t *>(pB) - reinterpret_cast<uint8_t *>(&b), "QI offset");
                CheckEq(ctx, a.mRefCount, b.mRefCount, "QI refcount");
                a.mRefCount = 0;
                b.mRefCount = 0;
            }
            if (!nullOut) {
                void *fA = nullptr, *fB = nullptr;
                bool frA = origQIFaceThunk(reinterpret_cast<uint8_t *>(&a) + cTSWinProcGraphicsOptionsDialog::kFaceOffset,
                                           iid, &fA);
                bool frB = static_cast<cITSWinProcGraphicsOptionsDialog *>(&b)->QueryInterface(iid, &fB);
                CheckEq(ctx, frA, frB, "QI face thunk ret");
                if (frA) {
                    CheckEq(ctx, static_cast<uint8_t *>(fA) - reinterpret_cast<uint8_t *>(&a),
                            static_cast<uint8_t *>(fB) - reinterpret_cast<uint8_t *>(&b), "QI face thunk offset");
                    a.mRefCount = 0;
                    b.mRefCount = 0;
                }
            }
        }
    }

    // DoWinProcMessage (0x7af3ae) & OnGenMessage6 (0x7afeee)
    for (int sc = 0; sc < 4; ++sc) {
        auto run = [&](bool ours) {
            gLog.clear();
            Fake win{"win"}, child{"child"};
            WinState wS, cS;
            wS.right = 400; wS.bottom = 300;
            cS.right = 80; cS.bottom = 30;
            if (sc == 2) wS.children.push_back({0xc000u, &child});
            AttachWin(win, wS);
            AttachWin(child, cS);
            cTSWinProcGraphicsOptionsDialog dlg;
            if (sc != 0) dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
            WindowMessage msg{};
            msg.id = (sc == 3) ? 0x1111u : 0xa2bf8ad3u;
            bool r = ours ? cTSWinProcGraphicsOptionsDialogAdapters::DoWinProcMessage(
                                &dlg, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                          : origDoMsg(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            bool r6 = ours ? cTSWinProcGraphicsOptionsDialogAdapters::OnGenMessage6(
                                 &dlg, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                           : origGen6(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            if (ours) {
                cRZWinProc4 *baseProc = &dlg;
                Check(ctx, baseProc->OnGenMessage6(reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg),
                      "vtable OnGenMessage6");
            }
            Check(ctx, dlg.mWindow == nullptr, "Gen6 cleared mWindow");
            return std::make_tuple(r, r6, gLog);
        };
        Check(ctx, run(false) == run(true), ("DoWinProcMessage/Gen6 " + std::to_string(sc)).c_str());
    }

    // OnCommand (0x7afebb), OnButtonCommand (0x7afdea), OnSliderCommand (0x7afef7)
    {
        struct CmdCase {
            bool nullWin;
            uint32_t param1;
            uint32_t param2;
            bool foundChild;
            uint32_t mismatchCtrlId;
        };
        const std::vector<CmdCase> cases = {
            {true, 0x287259f6u, 0xa000u, true, 0},
            {false, 0x12345678u, 0xa000u, true, 0},
            {false, 0x287259f6u, 0xa000u, true, 0},
            {false, 0x287259f6u, 0xa001u, true, 0},
            {false, 0x287259f6u, 0xa002u, true, 0},
            {false, 0x287259f6u, 0xa999u, true, 0},
            {false, 0x287259f6u, 0xb000u, true, 0},
            {false, 0x287259f6u, 0xb000u, false, 0},
            {false, 0x287259f6u, 0xb005u, true, 0},
            {false, 0x287259f6u, 0xb000u, true, 0xb999u},
            {true, 0x887113a4u, 0xb001u, true, 0},
            {false, 0x887113a4u, 0xa000u, true, 0},
            {false, 0x887113a4u, 0xb001u, true, 0},
            {false, 0x887113a4u, 0xb005u, true, 0},
            {false, 0x887113a4u, 0xb001u, true, 0xb999u},
        };
        for (size_t ci = 0; ci < cases.size(); ++ci) {
            const auto &tc = cases[ci];
            auto run = [&](bool ours) {
                gLog.clear();
                Fake win{"win"}, btn{"btn"}, sld{"sld"};
                uiworld::CountRefs(btn);
                // OnCommand and direct OnSliderCommand each acquire sld via GetChildInterfaceDirect (no implicit AddRef).
                uiworld::CountRefs(sld, ci == 12 ? 2u : 1u);
                btn.On(10, 0, [](void *, const uint32_t *) { return 1u; });
                sld.On(4, 0, [](void *, const uint32_t *) { return 7u; });
                sld.On(5, 1, [](void *, const uint32_t *a) {
                    Log("sld.SetValue(" + std::to_string(int32_t(a[0])) + ")");
                    return 1u;
                });
                WinState wS;
                if (tc.foundChild) {
                    wS.ifaces.push_back({0xb000u, cIGZWinBtn::kIID, &btn});
                    wS.ifaces.push_back({0xb001u, cIGZWinSlider::kIID, &sld});
                }
                AttachWin(win, wS);

                alignas(cTSWinProcGraphicsOptionsDialog) uint8_t dlgBuf[cTSWinProcGraphicsOptionsDialog::kSize]{};
                using CtorFn = void *(__thiscall *)(void *);
                using DtorFn = void(__thiscall *)(void *);
                auto origCtor = ctx.Original<CtorFn>(0x7ae819);
                auto origDtor = ctx.Original<DtorFn>(0x7ae8d7);
                if (ours) ::new (dlgBuf) cTSWinProcGraphicsOptionsDialog();
                else origCtor(dlgBuf);
                auto &dlg = *reinterpret_cast<cTSWinProcGraphicsOptionsDialog *>(dlgBuf);
                dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
                cTSWinProcGraphicsOptionsDialog::OptionEntry e0, e1;
                e0.mType = 1; e0.mKey.mString = "opt0"; e0.mControlId = tc.mismatchCtrlId ? tc.mismatchCtrlId : 0xb000u;
                e1.mType = 3; e1.mKey.mString = "opt1"; e1.mControlId = tc.mismatchCtrlId ? tc.mismatchCtrlId : 0xb001u;
                dlg.mOptions.push_back(e0);
                dlg.mOptions.push_back(e1);

                WindowMessage msg{};
                msg.param1 = tc.param1;
                msg.param2 = tc.param2;
                auto *wArg = tc.nullWin ? nullptr : reinterpret_cast<ifaces::cIGZWin *>(win.get());
                bool r = ours ? cTSWinProcGraphicsOptionsDialogAdapters::OnCommand(&dlg, nullptr, wArg, &msg)
                              : origCmd(&dlg, wArg, &msg);
                // Also test direct adapter calls on valid cases.
                if (tc.param1 == 0x287259f6u && ci == 2) {
                    bool rb = ours ? cTSWinProcGraphicsOptionsDialogAdapters::OnButtonCommand(&dlg, nullptr, wArg, &msg)
                                   : origBtnCmd(&dlg, wArg, &msg);
                    CheckEq(ctx, r, rb, "direct OnButtonCommand matches");
                }
                if (tc.param1 == 0x887113a4u && ci == 12) {
                    bool rs = ours ? cTSWinProcGraphicsOptionsDialogAdapters::OnSliderCommand(&dlg, nullptr, wArg, &msg)
                                   : origSldCmd(&dlg, wArg, &msg);
                    CheckEq(ctx, r, rs, "direct OnSliderCommand matches");
                }
                auto res = std::make_tuple(r, dlg.mOptions[0].mBoolValue, dlg.mOptions[0].mDirty,
                                           dlg.mOptions[1].mIntValue, dlg.mOptions[1].mDirty, gLog);
                if (ours) dlg.~cTSWinProcGraphicsOptionsDialog();
                else origDtor(dlgBuf);
                return res;
            };
            Check(ctx, run(false) == run(true), ("Commands case " + std::to_string(ci)).c_str());
        }
        // UB-guard check on our OnSliderCommand when slider child is missing (original dereferences null at 0x7aff76).
        {
            Fake win{"win"};
            WinState wS;
            AttachWin(win, wS);
            cTSWinProcGraphicsOptionsDialog dlg;
            dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
            cTSWinProcGraphicsOptionsDialog::OptionEntry e0;
            e0.mType = 3; e0.mControlId = 0xb000u;
            dlg.mOptions.push_back(e0);
            WindowMessage msg{};
            msg.param2 = 0xb000u;
            bool r = dlg.OnSliderCommand(reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            Check(ctx, r, "UB-guarded OnSliderCommand returns true without crashing");
        }
    }

    // LoadDialog (0x7af45b)
    for (int sc = 0; sc < 8; ++sc) {
        auto run = [&](bool ours) {
            world.ResetRefs();
            gLog.clear();
            world.haveWinMgr = (sc != 5);
            Fake ctrl{"ctrl"}, root{"root"}, parent{"parent"}, host{"host"}, wmMain{"wmMain"};
            uiworld::CountRefs(ctrl);
            uiworld::CountRefs(host);
            ctrl.On(8, 1, [&](void *, const uint32_t *) { return (sc == 3) ? 0u : U(root.get()); });
            host.On(7, 1, [sc](void *, const uint32_t *a) {
                Log("host.SetWinProc(" + std::to_string(a[0] != 0) + ")");
                return (sc == 4) ? 0u : 1u;
            });
            WinState rS, pS, mS;
            rS.right = 300; rS.bottom = 200;
            mS.right = 1024; mS.bottom = 768;
            if (sc >= 6) rS.parent = &parent;
            if (sc != 2) rS.hostFace = &host;
            AttachWin(root, rS);
            AttachWin(parent, pS);
            AttachWin(wmMain, mS);
            world.winMgr.On(uiworld::slot::kWinMgrGetMainWindow, 0, [&](void *, const uint32_t *) {
                return (sc == 6) ? 0u : U(wmMain.get());
            });
            ScriptMock sm{sc != 1, (sc == 1) ? nullptr : ctrl.get()};
            gScript = &sm;

            cTSWinProcGraphicsOptionsDialog dlg;
            cIGZScriptableControlSet *outSet = nullptr;
            auto *face = reinterpret_cast<uint8_t *>(&dlg) + cTSWinProcGraphicsOptionsDialog::kFaceOffset;
            bool r = ours ? cTSWinProcGraphicsOptionsDialogAdapters::LoadDialog(face, nullptr, sc == 0 ? nullptr : &outSet)
                          : origLoadDlg(face, sc == 0 ? nullptr : &outSet);
            gScript = nullptr;
            return std::make_tuple(r, outSet != nullptr, gLog);
        };
        Check(ctx, run(false) == run(true), ("LoadDialog " + std::to_string(sc)).c_str());
    }

    // ShowModal (0x7afb98)
    for (int sc = 0; sc < 4; ++sc) {
        auto run = [&](bool ours) {
            gLog.clear();
            world.haveWinMgr = (sc != 2);
            Fake win{"win"};
            WinState wS;
            AttachWin(win, wS);
            cTSWinProcGraphicsOptionsDialog dlg;
            if (sc != 0) dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
            if (sc == 1) dlg.mModalActive = 1u;
            world.winMgr.On(uiworld::slot::kWinMgrDoModal, 1, [&dlg](void *, const uint32_t *a) {
                Log("winMgr.DoModal(active=" + std::to_string(dlg.mModalActive) + ",w=" + std::to_string(a[0] != 0) + ")");
                return 1u;
            });
            auto *face = reinterpret_cast<uint8_t *>(&dlg) + cTSWinProcGraphicsOptionsDialog::kFaceOffset;
            if (ours) cTSWinProcGraphicsOptionsDialogAdapters::ShowModal(face, nullptr);
            else origShowModal(face);
            return std::make_pair(dlg.mModalActive, gLog);
        };
        Check(ctx, run(false) == run(true), ("ShowModal " + std::to_string(sc)).c_str());
    }
}

DIFF_TEST(TSWinProcGraphicsOptionsDialog_Helpers, 0x7ae97d)
{
    uiworld::World world(ctx);
    adt::AllocatorFake allocFake(ctx);
    shape::StandIn standCom(kRvaGZCOM, &GZCOM, &StandCom);
    shape::StandIn standImg(kRvaLoadUIImage, &ui_image::LoadUIImageResource, &StandLoadImage);
    shape::StandIn standOptList(kRvaGetAppOptionList, &appinit::GetAppOptionList, &StandGetAppOptionList);
    shape::StandIn standExists(kRvaPathExists, &cRZFile::PathExists, &StandPathExists);
    shape::StandIn standIni(kRvaIniForEachKey, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey),
                            &StandIniForEachKey);

    using AddOptFn = bool(__thiscall *)(void *, uint32_t, const cIGZString *, const cIGZString *, int32_t, int32_t);
    using VoidFn = void(__thiscall *)(void *);
    using ParseCbFn = void(__cdecl *)(const cIGZString *, const cIGZString *, void *);
    using Gen5Fn = bool(__thiscall *)(void *, ifaces::cIGZWin *, WindowMessage *);

    auto origAddOpt = ctx.Original<AddOptFn>(0x7ae97d);
    auto origApply = ctx.Original<VoidFn>(0x7af189);
    auto origSync = ctx.Original<VoidFn>(0x7af88c);
    auto origParse = ctx.Original<ParseCbFn>(0x7af5ca);
    auto origGen5 = ctx.Original<Gen5Fn>(0x7afc79);

    // 1. AddOptionControl (0x7ae97d)
    struct AddCase {
        uint32_t type;
        bool hasWin;
        bool hasContainer;
        bool comOk;
        bool insertOk;
        bool hasUIDef;
        bool hasGfx;
        int32_t minV, maxV;
    };
    const std::vector<AddCase> addCases = {
        {1, false, true, true, true, true, true, 0, 1},
        {1, true, false, true, true, true, true, 0, 1},
        {9, true, true, true, true, true, true, 0, 1},
        {1, true, true, false, true, true, true, 0, 1},
        {1, true, true, true, false, true, true, 0, 1},
        {1, true, true, true, true, true, true, 0, 1},
        {2, true, true, true, true, false, true, 0, 1},
        {3, true, true, false, true, true, true, 0, 5},
        {3, true, true, true, true, true, true, 0, 4},   // <= 20: creates tick marks!
        {3, true, true, true, true, false, false, 0, 30}, // > 20: no ticks, no gfx/uiDef
    };
    for (size_t ci = 0; ci < addCases.size(); ++ci) {
        const auto &tc = addCases[ci];
        auto run = [&](bool ours) {
            gLog.clear();
            Fake win{"win"}, cont{"cont"}, chkImg{"chkImg"}, sldImg{"sldImg"};
            Fake btn{"btn"}, btnWin{"btnWin"}, txt{"txt"}, txtWin{"txtWin"};
            Fake rect{"rect"}, rectWin{"rectWin"}, tick{"tick"}, tickWin{"tickWin"};
            Fake sld{"sld"}, sldWin{"sldWin"}, com{"com"}, uiDef{"uiDef"}, gfx{"gfx"};

            uiworld::CountRefs(chkImg);
            uiworld::CountRefs(sldImg);
            uiworld::CountRefs(btn);
            uiworld::CountRefs(txt);
            uiworld::CountRefs(rect);
            auto tickRef = uiworld::CountRefs(tick);
            uiworld::CountRefs(sld);
            uiworld::CountRefs(gfx);

            WinState wS, cS, bS, tS, rS, tkS, slS;
            wS.right = 300; wS.bottom = 120; wS.insertOk = tc.insertOk;
            cS.left = 10; cS.top = 20; cS.right = 210; cS.bottom = 60;
            bS.bottom = 18;
            tS.bottom = 14;
            slS.bottom = 20;
            if (tc.hasContainer) wS.children.push_back({0xa003u, &cont});
            for (auto [f, s] : std::vector<std::pair<Fake *, WinState *>>{
                     {&win, &wS}, {&cont, &cS}, {&btnWin, &bS}, {&txtWin, &tS},
                     {&rectWin, &rS}, {&tickWin, &tkS}, {&sldWin, &slS}})
                AttachWin(*f, *s);

            chkImg.On(10, 0, [](void *, const uint32_t *) { return 18u; });

            btn.On(3, 0, [&btnWin](void *, const uint32_t *) { return U(btnWin.get()); });
            btn.On(12, 3, [](void *, const uint32_t *a) { Log("btn.SetImg(" + std::to_string(a[0]) + ")"); return 1u; });
            btn.On(19, 1, [](void *, const uint32_t *a) { Log("btn.SetFont(" + Hex(a[0]) + ")"); return 1u; });
            btn.On(22, 2, [](void *, const uint32_t *a) { Log("btn.SetColor(" + std::to_string(a[0]) + "," + Hex(a[1]) + ")"); return 1u; });
            btn.On(30, 2, [](void *, const uint32_t *a) { Log("btn.SetMargins2(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")"); return 1u; });
            btn.On(49, 1, [](void *, const uint32_t *a) { Log("btn.SetCaption(" + std::string(reinterpret_cast<const cIGZString *>(a[0])->ToChar()) + ")"); return 1u; });

            txt.On(3, 0, [&txtWin](void *, const uint32_t *) { return U(txtWin.get()); });
            txt.On(4, 1, [](void *, const uint32_t *a) { Log("txt.SetCaption(" + std::string(reinterpret_cast<const cIGZString *>(a[0])->ToChar()) + ")"); return 1u; });
            txt.On(5, 2, [](void *, const uint32_t *a) { Log("txt.SizeToText(" + std::to_string(a[0] & 0xffu) + "," + std::to_string(a[1] & 0xffu) + ")"); return 1u; });
            txt.On(10, 1, [](void *, const uint32_t *a) { Log("txt.SetTextColor(" + Hex(a[0]) + ")"); return 1u; });
            txt.On(16, 1, [](void *, const uint32_t *a) { Log("txt.SetFill(" + std::to_string(a[0] & 0xffu) + ")"); return 1u; });
            txt.On(18, 1, [](void *, const uint32_t *a) { Log("txt.SetFont(" + Hex(a[0]) + ")"); return 1u; });
            txt.On(21, 1, [](void *, const uint32_t *a) { Log("txt.SetAlign(" + std::to_string(a[0]) + ")"); return 1u; });

            rect.On(3, 0, [&rectWin](void *, const uint32_t *) { return U(rectWin.get()); });
            rect.On(12, 1, [](void *, const uint32_t *a) { Log("rect.SetStyle(" + Hex(a[0]) + ")"); return 1u; });
            tick.On(3, 0, [&tickWin](void *, const uint32_t *) { return U(tickWin.get()); });
            tick.On(5, 3, [](void *, const uint32_t *a) { Log("tick.SetBg(" + std::to_string(a[0] & 0xffu) + "," + std::to_string(a[1] & 0xffu) + "," + std::to_string(a[2] & 0xffu) + ")"); return 0u; });

            sld.On(3, 0, [&sldWin](void *, const uint32_t *) { return U(sldWin.get()); });
            sld.On(6, 1, [](void *, const uint32_t *a) { Log("sld.SetMin(" + std::to_string(int32_t(a[0])) + ")"); return 0u; });
            sld.On(8, 1, [](void *, const uint32_t *a) { Log("sld.SetMax(" + std::to_string(int32_t(a[0])) + ")"); return 0u; });
            sld.On(10, 1, [](void *, const uint32_t *a) { Log("sld.SetDir(" + std::to_string(a[0]) + ")"); return 0u; });
            sld.On(12, 2, [](void *, const uint32_t *a) { Log("sld.SetImg(" + std::to_string(a[0] != 0) + ")"); return 1u; });

            int flatCalls = 0;
            com.On(3, 3, [&](void *, const uint32_t *a) {
                Log("COM.Create(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                void *out = nullptr;
                bool ok = tc.comOk;
                if (ok) {
                    if (a[0] == 0x22ecfc47u) out = btn.get();
                    else if (a[0] == 0x592u) out = txt.get();
                    else if (a[0] == cIGZWinFlatRect::kClassID) {
                        if (flatCalls++ == 0) {
                            out = rect.get();
                        } else {
                            tickRef->Bump();
                            out = tick.get();
                        }
                    }
                    else if (a[0] == 0x21325208u) out = sld.get();
                    else ok = false;
                }
                std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof(out));
                return ok ? 1u : 0u;
            });
            uiDef.On(5, 1, [](void *, const uint32_t *a) { Log("uiDef.GetFont(" + Hex(a[0]) + ")"); return 0x4444u; });
            gfx.On(34, 3, [](void *, const uint32_t *a) {
                Log("gfx.RGB(" + std::to_string(a[0] & 0xffu) + "," + std::to_string(a[1] & 0xffu) + "," +
                    std::to_string(a[2] & 0xffu) + ")");
                return 0xabcdef01u;
            });

            gActiveCom = reinterpret_cast<cIGZCOM *>(com.get());
            world.cells.Set(kCellUIDefaults, tc.hasUIDef ? uiDef.get() : nullptr);
            world.framework.On(uiworld::slot::kFrameworkGetSystemService, 3, [&](void *, const uint32_t *a) {
                void *svc = nullptr;
                if (a[0] == kGraphicSysSvcId && a[1] == kGraphicSysIid && tc.hasGfx) svc = gfx.get();
                std::memcpy(reinterpret_cast<void *>(a[2]), &svc, sizeof(svc));
                return svc ? 1u : 0u;
            });

            cTSWinProcGraphicsOptionsDialog dlg;
            if (tc.hasWin) dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
            dlg.mCheckImage.mObject = chkImg.get();
            dlg.mSliderImage.mObject = sldImg.get();

            cRZString k("optKey"), lbl("Opt Label");
            bool r = ours ? cTSWinProcGraphicsOptionsDialogAdapters::AddOptionControl(
                                &dlg, nullptr, tc.type, k.AsInterface(), lbl.AsInterface(), tc.minV, tc.maxV)
                          : origAddOpt(&dlg, tc.type, k.AsInterface(), lbl.AsInterface(), tc.minV, tc.maxV);
            size_t count = dlg.mOptions.size();
            uint32_t firstId = count ? dlg.mOptions[0].mControlId : 0u;
            dlg.mCheckImage.mObject = nullptr;
            dlg.mSliderImage.mObject = nullptr;
            gActiveCom = nullptr;
            return std::make_tuple(r, count, firstId, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("AddOptionControl ret " + std::to_string(ci)).c_str());
        CheckEq(ctx, std::get<1>(o), std::get<1>(n), ("AddOptionControl cnt " + std::to_string(ci)).c_str());
        CheckEq(ctx, std::get<2>(o), std::get<2>(n), ("AddOptionControl id " + std::to_string(ci)).c_str());
        CheckLogs(ctx, std::get<3>(o), std::get<3>(n), ("AddOptionControl log " + std::to_string(ci)).c_str());
    }

    // 2. ApplySettings (0x7af189) & SyncFromSettings (0x7af88c)
    for (int haveSettings = 0; haveSettings <= 1; ++haveSettings) {
        for (int propFound = 0; propFound <= 1; ++propFound) {
            auto run = [&](bool ours) {
                gLog.clear();
                Fake props{"props"}, win{"win"}, b1{"b1"}, b2{"b2"}, b2f{"b2f"}, s3{"s3"};
                auto propsRef = uiworld::CountRefs(props);
                uiworld::CountRefs(b1);
                uiworld::CountRefs(b2);
                uiworld::CountRefs(b2f);
                uiworld::CountRefs(s3);

                b1.On(9, 1, [](void *, const uint32_t *a) { Log("b1.SetOn(" + std::to_string(a[0] & 0xffu) + ")"); return 1u; });
                b2.On(9, 1, [](void *, const uint32_t *a) { Log("b2.SetOn(" + std::to_string(a[0] & 0xffu) + ")"); return 1u; });
                b2f.On(9, 1, [](void *, const uint32_t *a) { Log("b2f.SetOn(" + std::to_string(a[0] & 0xffu) + ")"); return 1u; });
                s3.On(5, 1, [](void *, const uint32_t *a) { Log("s3.SetVal(" + std::to_string(int32_t(a[0])) + ")"); return 1u; });
                s3.On(7, 0, [](void *, const uint32_t *) { return 2u; });

                props.On(3, 2, [](void *, const uint32_t *a) {
                    auto *k = reinterpret_cast<const GZServiceString *>(a[0]);
                    auto *any = reinterpret_cast<const cIGZAny *>(a[1]);
                    std::string valStr;
                    if (std::string(k->c_str()) == "kBool") {
                        valStr = "bool=" + std::to_string(static_cast<const gz::AnyBoolean *>(any)->mValue);
                    } else if (std::string(k->c_str()) == "kStrT" || std::string(k->c_str()) == "kStrF") {
                        auto *as = static_cast<const gz::AnyString *>(any);
                        valStr = std::string("str=") + (as->mString ? as->mString->ToChar() : "<null>");
                    } else {
                        valStr = "u32=" + std::to_string(static_cast<const gz::AnyUint32 *>(any)->mValue);
                    }
                    Log("props.Set(" + std::string(k->c_str()) + "," + valStr + ")");
                    return 1u;
                });
                props.On(9, 2, [propFound](void *, const uint32_t *a) {
                    auto *k = reinterpret_cast<const GZServiceString *>(a[0]);
                    std::string ks = k->c_str();
                    Log("props.Get(" + ks + ")");
                    if (!propFound) return 0u;
                    if (ks == "kBool") {
                        reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = 1u;
                    } else if (ks == "kStrT") {
                        auto *s = new cRZString("true");
                        s->AddRef();
                        reinterpret_cast<gz::AnyString *>(a[1])->mString = s;
                    } else if (ks == "kStrF") {
                        auto *s = new cRZString("false");
                        s->AddRef();
                        reinterpret_cast<gz::AnyString *>(a[1])->mString = s;
                    } else if (ks == "kSld") {
                        reinterpret_cast<gz::AnyUint32 *>(a[1])->mValue = 9u;
                    }
                    return 1u;
                });

                world.framework.On(uiworld::slot::kFrameworkGetSystemService, 3, [&](void *, const uint32_t *a) {
                    void *svc = (haveSettings && a[0] == kSettingsSvcId && a[1] == kSettingsIid) ? props.get() : nullptr;
                    if (svc) propsRef->Bump();
                    std::memcpy(reinterpret_cast<void *>(a[2]), &svc, sizeof(svc));
                    return svc ? 1u : 0u;
                });

                WinState wS;
                wS.ifaces = {
                    {0xb000u, cIGZWinBtn::kIID, &b1},
                    {0xb001u, cIGZWinBtn::kIID, &b2},
                    {0xb002u, cIGZWinBtn::kIID, &b2f},
                    {0xb003u, cIGZWinSlider::kIID, &s3},
                };
                AttachWin(win, wS);

                cTSWinProcGraphicsOptionsDialog dlg;
                dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
                auto addE = [&](uint32_t t, const char *key, uint32_t id, uint8_t bv, uint32_t iv, uint8_t dirty) {
                    cTSWinProcGraphicsOptionsDialog::OptionEntry e;
                    e.mType = t; e.mKey.mString = key; e.mControlId = id;
                    e.mBoolValue = bv; e.mIntValue = iv; e.mDirty = dirty;
                    dlg.mOptions.push_back(e);
                };
                addE(1, "kBool", 0xb000u, 1, 0, 1);
                addE(2, "kStrT", 0xb001u, 1, 0, 1);
                addE(2, "kStrF", 0xb002u, 0, 0, 1);
                addE(3, "kSld", 0xb003u, 0, 5, 1);
                addE(1, "kClean", 0xb004u, 1, 0, 0);

                if (ours) cTSWinProcGraphicsOptionsDialogAdapters::ApplySettings(&dlg, nullptr);
                else origApply(&dlg);

                if (ours) cTSWinProcGraphicsOptionsDialogAdapters::SyncFromSettings(&dlg, nullptr);
                else origSync(&dlg);

                std::vector<uint32_t> state;
                for (const auto &e : dlg.mOptions) {
                    state.push_back(e.mBoolValue);
                    state.push_back(e.mIntValue);
                    state.push_back(e.mDirty);
                }
                return std::make_pair(state, gLog);
            };
            Check(ctx, run(false) == run(true), "Apply/Sync settings");
        }
    }

    // 3. ParseOptionKeyCallback (0x7af5ca)
    {
        shape::StandIn standAdd(0x7ae97d, &cTSWinProcGraphicsOptionsDialog::AddOptionControl, &StandAddOptionControl);
        struct ParseCase {
            bool nullCtx;
            const char *key;
            const char *val;
        };
        const std::vector<ParseCase> pCases = {
            {true, "AddOption", "1, k, L, 0, 1"},
            {false, "OtherKey", "1, k, L, 0, 1"},
            {false, "AddOption", " 1 , boolKey , Bool Label , 0 , 1 "},
            {false, "ADDOPTION", "2, strKey, Str Label, 0, 1"},
            {false, "addoption", "3, sldKey, Sld Label, 2, 0x10"},
            {false, "addoption", "9, defKey, Def Label, 0, 1"},
        };
        for (size_t ci = 0; ci < pCases.size(); ++ci) {
            const auto &pc = pCases[ci];
            auto run = [&](bool ours) {
                gLog.clear();
                Fake win{"win"};
                WinState wS;
                AttachWin(win, wS);
                cTSWinProcGraphicsOptionsDialog dlg;
                dlg.mWindow = reinterpret_cast<ifaces::cIGZWin *>(win.get());
                cRZString k(pc.key), v(pc.val);
                void *ctxArg = pc.nullCtx ? nullptr : &dlg;
                if (ours) cTSWinProcGraphicsOptionsDialog::ParseOptionKeyCallback(k.AsInterface(), v.AsInterface(), ctxArg);
                else origParse(k.AsInterface(), v.AsInterface(), ctxArg);
                return gLog;
            };
            Check(ctx, run(false) == run(true), ("ParseOptionKeyCallback " + std::to_string(ci)).c_str());
        }
    }

    // 4. OnGenMessage5 (0x7afc79)
    for (int found = 0; found <= 1; ++found) {
        auto run = [&](bool ours) {
            gLog.clear();
            Fake win{"win"}, img1{"img1"}, img2{"img2"}, old1{"old1"}, old2{"old2"};
            uiworld::CountRefs(img1);
            uiworld::CountRefs(img2);
            uiworld::CountRefs(old1);
            uiworld::CountRefs(old2);
            WinState wS;
            AttachWin(win, wS);

            ImageMock im{[&](uint32_t inst, uint32_t, void **out, uint32_t) {
                if (out) *out = (inst == 0x1005u) ? img1.get() : img2.get();
                return true;
            }};
            gImgMock = &im;
            OptionListMock olm{{"missing.ini", "present.ini"}};
            gOptList = &olm;
            PathExistsMock pem{found ? "present.ini" : "none.ini"};
            gPathExists = &pem;

            world.framework.On(uiworld::slot::kFrameworkGetSystemService, 3, [](void *, const uint32_t *a) {
                void *svc = nullptr;
                std::memcpy(reinterpret_cast<void *>(a[2]), &svc, sizeof(svc));
                return 0u;
            });

            cTSWinProcGraphicsOptionsDialog dlg;
            dlg.mCheckImage.mObject = old1.get();
            dlg.mSliderImage.mObject = old2.get();
            WindowMessage msg{};
            bool r = ours ? cTSWinProcGraphicsOptionsDialogAdapters::OnGenMessage5(
                                &dlg, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                          : origGen5(&dlg, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            bool imgsSet = (dlg.mCheckImage.mObject == img1.get() && dlg.mSliderImage.mObject == img2.get());
            dlg.mCheckImage.mObject = nullptr;
            dlg.mSliderImage.mObject = nullptr;
            gImgMock = nullptr;
            gOptList = nullptr;
            gPathExists = nullptr;
            return std::make_tuple(r, imgsSet, gLog);
        };
        Check(ctx, run(false) == run(true), ("OnGenMessage5 found=" + std::to_string(found)).c_str());
    }
}
