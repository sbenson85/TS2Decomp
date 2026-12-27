// Differential tests for Lane 261220q (ui-game Wave 2 U10b):
//   - cTSWinProcProductCustomizationLiteDialog (0x7c B, +0 0xdf2d9c, +8 0xdf2e08)
//   - cTSWinProcTrackItem                      (0x98 B, +0 0xdfc298, +8 0xdfc300)
//   - cTSWinProcAlbumBlogBinThumbnail          (0x30 B, +0 0xdf9280, +8 0xdf92e8)
//   - cTSWinProcAlbumShotsThumbnail            (0x5c B, +0 0xdf8c44, +8 0xdf8cac)
//
// Each class is constructed on both sides (original constructor/vtables vs ours/compiler-emitted vtables)
// and tested on both vtable dispatch and direct adapter/hook entry routes, with explicit cell isolation,
// AllocationCounter checks, and populated 4-way cross-side ctor/dtor lifetime verification.

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/LoadUIScript.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSString.h"
#include "ui/ElideText.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"
#include "ui/cTSWinProcAlbumShotsThumbnail.h"
#include "ui/cTSWinProcProductCustomizationLiteDialog.h"
#include "ui/cTSWinProcTrackItem.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace u10b_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using uiworld::Cells;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcProductCustomizationLiteDialog+0", cTSWinProcProductCustomizationLiteDialog::kOriginalVTable,
     &cTSWinProcProductCustomizationLiteDialog::OwnVTable},
    {"cTSWinProcProductCustomizationLiteDialog+8", cTSWinProcProductCustomizationLiteDialog::kOriginalFaceVTable,
     &cTSWinProcProductCustomizationLiteDialog::OwnFaceVTable},
    {"cTSWinProcTrackItem+0", cTSWinProcTrackItem::kOriginalVTable, &cTSWinProcTrackItem::OwnVTable},
    {"cTSWinProcTrackItem+8", cTSWinProcTrackItem::kOriginalFaceVTable, &cTSWinProcTrackItem::OwnFaceVTable},
    {"cTSWinProcAlbumBlogBinThumbnail+0", cTSWinProcAlbumBlogBinThumbnail::kOriginalVTable,
     &cTSWinProcAlbumBlogBinThumbnail::OwnVTable},
    {"cTSWinProcAlbumBlogBinThumbnail+8", cTSWinProcAlbumBlogBinThumbnail::kOriginalFaceVTable,
     &cTSWinProcAlbumBlogBinThumbnail::OwnFaceVTable},
    {"cTSWinProcAlbumShotsThumbnail+0", cTSWinProcAlbumShotsThumbnail::kOriginalVTable,
     &cTSWinProcAlbumShotsThumbnail::OwnVTable},
    {"cTSWinProcAlbumShotsThumbnail+8", cTSWinProcAlbumShotsThumbnail::kOriginalFaceVTable,
     &cTSWinProcAlbumShotsThumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// Game image cells initialized explicitly in every test.
constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellWorldDB = 0x10cc45c;
constexpr uint32_t kCellMsgServer = 0x10f5198;
constexpr uint32_t kCellResMgr = 0x10f51a8;
constexpr uint32_t kCellWinMgr = 0x10f51ac;
constexpr uint32_t kCellServiceB = 0x10f51b0;
constexpr uint32_t kCellSoundSys = 0x10f51b4;
constexpr uint32_t kCellLangSvc = 0x10f51c8;
constexpr uint32_t kCellCatSvc = 0x10cc648;

// Original RVAs.
constexpr uint32_t kRvaCustCtor = 0x71a0c3;
constexpr uint32_t kRvaCustDtor = 0x71a12f;
constexpr uint32_t kRvaCustCreate = 0x71a43a;
constexpr uint32_t kRvaCustQI = 0x71a7b0;
constexpr uint32_t kRvaCustMsg = 0x71a233;
constexpr uint32_t kRvaCustDelDtor = 0x71a214;
constexpr uint32_t kRvaCustGen5 = 0x71ac13;
constexpr uint32_t kRvaCustGen6 = 0x6ebe9f;
constexpr uint32_t kRvaCustCmd = 0x71ae81;
constexpr uint32_t kRvaCustTick = 0x6ebed0;
constexpr uint32_t kRvaCustLoad = 0x71a4d7;
constexpr uint32_t kRvaCustSetTarget = 0x71a7ff;
constexpr uint32_t kRvaCustBind = 0x71a80b;
constexpr uint32_t kRvaCustGetState = 0x22fca0;
constexpr uint32_t kRvaCustShow = 0x71aa60;
constexpr uint32_t kRvaCustAccept = 0x6d4e3b;
constexpr uint32_t kRvaCustGetName = 0x71a47d;
constexpr uint32_t kRvaCustGetTarget = 0x254bb0;

constexpr uint32_t kRvaTrackCtor = 0x779b21;
constexpr uint32_t kRvaTrackDtor = 0x779ccd;
constexpr uint32_t kRvaTrackQI = 0x77a3ff;
constexpr uint32_t kRvaTrackDelDtor = 0x779e09;
constexpr uint32_t kRvaTrackGen5 = 0x77acd3;
constexpr uint32_t kRvaTrackGen6 = 0x674378;
constexpr uint32_t kRvaTrackCmd = 0x77b207;
constexpr uint32_t kRvaTrackHide = 0x761dd3;
constexpr uint32_t kRvaTrackShow = 0x76264c;
constexpr uint32_t kRvaTrackSetSelected = 0x77a6b4;
constexpr uint32_t kRvaTrackSetHighlighted = 0x77a680;
constexpr uint32_t kRvaTrackSetInfo = 0x77a7ee;
constexpr uint32_t kRvaTrackGetWin = 0x147a30;
constexpr uint32_t kRvaTrackSetIndex = 0x239740;
constexpr uint32_t kRvaTrackGetIndex = 0x238f10;
constexpr uint32_t kRvaTrackHideCtrls = 0x77a1ca;
constexpr uint32_t kRvaTrackGetSlot = 0x231570;
constexpr uint32_t kRvaTrackIsSelected = 0x77a211;

constexpr uint32_t kRvaBlogCtor = 0x764ced;
constexpr uint32_t kRvaBlogDtor = 0x764da9;
constexpr uint32_t kRvaBlogQI = 0x76545a;
constexpr uint32_t kRvaBlogMsg = 0x764fc5;
constexpr uint32_t kRvaBlogDelDtor = 0x764e6d;
constexpr uint32_t kRvaBlogGen5 = 0x765a4a;
constexpr uint32_t kRvaBlogGen6 = 0x765d0b;
constexpr uint32_t kRvaBlogCmd = 0x765c8b;
constexpr uint32_t kRvaBlogSetSelected = 0x7657c5;
constexpr uint32_t kRvaBlogSetEntry = 0x7657aa;

constexpr uint32_t kRvaShotsCtor = 0x761a01;
constexpr uint32_t kRvaShotsDtor = 0x761ae5;
constexpr uint32_t kRvaShotsQI = 0x76201e;
constexpr uint32_t kRvaShotsDelDtor = 0x761bde;
constexpr uint32_t kRvaShotsGen5 = 0x76278a;
constexpr uint32_t kRvaShotsGen6 = 0x762b7d;
constexpr uint32_t kRvaShotsCmd = 0x762aee;
constexpr uint32_t kRvaShotsSetSelected = 0x7624f4;
constexpr uint32_t kRvaShotsSetEntry = 0x7624d9;

// Service / IID constants.
constexpr uint32_t kSvcWinMgr = 0xa417445e;
constexpr uint32_t kIidWinMgr = 0x5a4;
constexpr uint32_t kSvcMusic = 0x4bb90be0;
constexpr uint32_t kIidMusic = 0xabb90bdb;
constexpr uint32_t kSvcCat = 0xcba95d2d;
constexpr uint32_t kIidCat = 0x4ba8123a;

constexpr uint32_t kIidWin = 0x22ba0121;
constexpr uint32_t kIidWinGen = 0x5386d516;
constexpr uint32_t kIidTextEdit = 0x231a1c57;
constexpr uint32_t kIidText = 0x212cdc1f;
constexpr uint32_t kIidBtn = 0x8810;
constexpr uint32_t kIidIcon = 0xc12cea13;

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
std::string N(int32_t v) { return std::to_string(v); }
std::string N(uint32_t v) { return std::to_string(v); }
std::string B(bool v) { return v ? "true" : "false"; }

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
void WriteOut(uint32_t addr, void *value)
{
    if (addr != 0) std::memcpy(reinterpret_cast<void *>(addr), &value, sizeof(value));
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

void ClearAllCells(Cells &cells)
{
    cells.Set(kCellFramework, nullptr);
    cells.Set(kCellGlobals, nullptr);
    cells.Set(kCellToolbar, nullptr);
    cells.Set(kCellWorldDB, nullptr);
    cells.Set(kCellMsgServer, nullptr);
    cells.Set(kCellResMgr, nullptr);
    cells.Set(kCellWinMgr, nullptr);
    cells.Set(kCellServiceB, nullptr);
    cells.Set(kCellSoundSys, nullptr);
    cells.Set(kCellLangSvc, nullptr);
    cells.Set(kCellCatSvc, nullptr);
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

void SameLogs(difftest::Context &ctx, const char *what, const std::vector<std::string> &orig,
              const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < orig.size() && i < ours.size(); ++i) {
        if (orig[i] != ours[i]) {
            ctx.Fail("%s differs at log[%zu]:\n  orig=%s\n  ours=%s", what, i, orig[i].c_str(), ours[i].c_str());
            return;
        }
    }
    if (orig.size() != ours.size()) {
        const char *extra = orig.size() > ours.size() ? orig[ours.size()].c_str() : ours[orig.size()].c_str();
        ctx.Fail("%s log len mismatch: orig=%zu ours=%zu (first extra: %s)", what, orig.size(), ours.size(), extra);
    }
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

// Tracked game operator new / delete / atexit patches.
std::vector<void *> gAllocatedBlocks;
std::vector<size_t> gFreedSizes;

void *__cdecl GameNew(size_t n)
{
    void *p = operator new(n);
    {
        difftest::NotCounted nc;
        gAllocatedBlocks.push_back(p);
    }
    LogNC("game_new(" + N(uint32_t(n)) + ")");
    return p;
}

void __cdecl GameDelete(void *p, size_t n)
{
    {
        difftest::NotCounted nc;
        gFreedSizes.push_back(n);
    }
    LogNC("game_delete(" + N(uint32_t(n)) + ")");
    operator delete(p, n);
}

int __cdecl StubAtexit(void(__cdecl *)()) { return 0; }

void __cdecl StubElideLabel(cRZString *out, uint32_t fontId, int32_t maxW, int32_t maxH, bool wrap)
{
    LogNC("ElideLabel(" + std::string(out->ToChar()) + "," + N(fontId) + "," + N(maxW) + "," + N(maxH) + "," +
          (wrap ? "1" : "0") + ")");
    out->FromChar("elided");
}

void __fastcall StubRefreshBlog(void *) { LogNC("RefreshBlog()"); }
void __fastcall StubRefreshShots(void *) { LogNC("RefreshShots()"); }

// Scripted LoadUIScript / ServiceCallWithHeld / PostWindowMessageWords / cTSString::Construct stubs.
bool gLoadOk = true;
void *gLoadSet = nullptr;
bool __cdecl StandLoadUIScript(uint32_t inst, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                               bool screenSized)
{
    LogNC("LoadUIScript(" + Hex(inst) + "," + N(uint32_t(uintptr_t(arg))) + "," + (proc ? "proc" : "null") + "," +
          (out ? "out" : "null") + "," + (screenSized ? "1" : "0") + ")");
    if (out != nullptr) *out = static_cast<cIGZScriptableControlSet *>(gLoadSet);
    return gLoadOk;
}

struct CommonPatches {
    shape::CodePatch pNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch pDel{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch pAtexit{0x824cbe, shape::CodeOf(&StubAtexit)};
    shape::StandIn pElide{0x74190e, &ui_text::ElideText, &StubElideLabel};
    shape::StandIn pBlogRef{0x76548d, &cTSWinProcAlbumBlogBinThumbnail::ShowEntry, &StubRefreshBlog};
    shape::StandIn pShotsRef{0x762051, &cTSWinProcAlbumShotsThumbnail::ShowEntry, &StubRefreshShots};
};

struct FakeResMgr {
    Fake f{"resMgr"};
    std::map<uint32_t, cRZString> strings;

    FakeResMgr()
    {
        AddRefHandlers(f);
        f.On(3, 5, [this](void *, const uint32_t *a) {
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
    void *get() { return f.get(); }
};

// Note: our own C++ code calls LoadUIScript / ServiceCallWithHeld / PostWindowMessageWords / cTSString::Construct
// directly (not through OriginalFunction), so verify their real implementations work via our fakes as well.
// For tests needing deterministic string-table/script output on BOTH sides simultaneously, we patch both or configure
// the fakes directly! Here we keep real LoadUIScript/ServiceCallWithHeld/PostWindowMessageWords/cTSString::Construct
// unpatched in separate helper tests so we verify real end-to-end behavior on both sides.

struct FakeWindow {
    Fake f;
    bool visible = true;
    int32_t left = 10, top = 20, right = 210, bottom = 120, width = 200, height = 100;
    uint32_t flags = 3;
    Fake *parent = nullptr;
    Fake *winMgr = nullptr;
    cRZString caption;
    std::map<uint32_t, Fake *> children;
    std::vector<Fake *> visitList;

    explicit FakeWindow(const char *name) : f(name)
    {
        AddRefHandlers(f);
        f.On(11, 0, [this](void *, const uint32_t *) { return parent ? U(parent->get()) : 0u; });
        f.On(20, 1, [this](void *, const uint32_t *a) {
            LogNC(f.obj.label + ".RemoveChild(" + (a[0] ? "child" : "null") + ")");
            return 1u;
        });
        f.On(37, 3, [this](void *, const uint32_t *a) {
            using VisitFn = bool(__cdecl *)(void *, uint32_t, void *, void *);
            auto cb = reinterpret_cast<VisitFn>(a[1]);
            for (size_t i = 0; i < visitList.size(); ++i) {
                Fake *child = visitList[i];
                if (!cb(f.get(), uint32_t(i + 1), child->get(), reinterpret_cast<void *>(a[2]))) break;
            }
            return 1u;
        });
        f.On(38, 1, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            LogNC(f.obj.label + ".GetDirectChild(" + Hex(a[0]) + ")");
            return it != children.end() ? U(it->second->get()) : 0u;
        });
        f.On(39, 1, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            LogNC(f.obj.label + ".GetChild(" + Hex(a[0]) + ")");
            return it != children.end() ? U(it->second->get()) : 0u;
        });
        f.On(43, 3, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            LogNC(f.obj.label + ".GetChildIface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (it != children.end()) {
                WriteOut(a[2], it->second->get());
                LogNC(it->second->obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        f.On(45, 3, [this](void *, const uint32_t *a) {
            auto it = children.find(a[0]);
            LogNC(f.obj.label + ".GetChildIfaceRec(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (it != children.end()) {
                WriteOut(a[2], it->second->get());
                LogNC(it->second->obj.label + ".AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        f.On(49, 0, [this](void *, const uint32_t *) { return uint32_t(width); });
        f.On(50, 0, [this](void *, const uint32_t *) { return uint32_t(height); });
        f.On(51, 0, [this](void *, const uint32_t *) { return uint32_t(left); });
        f.On(52, 0, [this](void *, const uint32_t *) { return uint32_t(top); });
        f.On(53, 0, [this](void *, const uint32_t *) { return uint32_t(right); });
        f.On(54, 0, [this](void *, const uint32_t *) { return uint32_t(bottom); });
        f.On(62, 2, [this](void *, const uint32_t *a) {
            width = int32_t(a[0]);
            height = int32_t(a[1]);
            LogNC(f.obj.label + ".SetSize(" + N(width) + "," + N(height) + ")");
            return 1u;
        });
        f.On(66, 2, [this](void *, const uint32_t *a) {
            left = int32_t(a[0]);
            top = int32_t(a[1]);
            right = left + width;
            bottom = top + height;
            LogNC(f.obj.label + ".MoveTo(" + N(left) + "," + N(top) + ")");
            return 1u;
        });
        f.On(82, 1, [this](void *, const uint32_t *a) { return (flags & a[0]) != 0 ? 1u : 0u; });
        f.On(83, 2, [this](void *, const uint32_t *a) {
            const uint32_t on = (a[1] & 0xffu) != 0 ? 1u : 0u;
            LogNC(f.obj.label + ".SetFlag(" + Hex(a[0]) + "," + N(on) + ")");
            if (on)
                flags |= a[0];
            else
                flags &= ~a[0];
            return 1u;
        });
        f.On(84, 1, [this](void *, const uint32_t *a) {
            visible = a[0] != 0;
            LogNC(f.obj.label + ".SetVisible(" + N(a[0]) + ")");
            return 1u;
        });
        f.On(85, 0, [this](void *, const uint32_t *) {
            visible = false;
            LogNC(f.obj.label + ".Hide");
            return 1u;
        });
        f.On(86, 0, [this](void *, const uint32_t *) { return visible ? 1u : 0u; });
        f.On(89, 0, [this](void *, const uint32_t *) { return U(&caption); });
        f.On(90, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cRZString *>(a[0]);
            LogNC(f.obj.label + ".SetCaption(" + std::string(s->ToChar()) + ")");
            return 1u;
        });
        f.On(129, 1, [this](void *, const uint32_t *a) {
            LogNC(f.obj.label + ".AddMessageHook(" + (a[0] ? "filter" : "null") + ")");
            return 1u;
        });
        f.On(5, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".Teardown");
            return 1u;
        });
        f.On(6, 0, [this](void *, const uint32_t *) { return winMgr ? U(winMgr->get()) : 0u; });
    }
    void *get() { return f.get(); }
};

struct FakeTextEdit {
    Fake f;
    FakeWindow win;
    cRZString text;
    uint32_t editFlags = 0;

    explicit FakeTextEdit(const char *name) : f(name), win((std::string(name) + ".win").c_str())
    {
        AddRefHandlers(f);
        f.On(5, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        f.On(29, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".ScrollToBottom");
            return 1u;
        });
        f.On(45, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".Autofit");
            return 1u;
        });
        f.On(47, 1, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<cRZString *>(a[0]);
            out->Copy(text);
            LogNC(f.obj.label + ".GetText(" + std::string(text.ToChar()) + ")");
            return 0u;
        });
        f.On(49, 0, [this](void *, const uint32_t *) { return text.Strlen(); });
        f.On(50, 2, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cRZString *>(a[0]);
            text.Copy(*s);
            win.caption.Copy(*s);
            LogNC(f.obj.label + ".SetText(" + std::string(s->ToChar()) + "," + N(a[1]) + ")");
            return 1u;
        });
        f.On(72, 1, [this](void *, const uint32_t *a) {
            LogNC(f.obj.label + ".SetInsertIndex(" + N(a[0]) + ")");
            return 1u;
        });
        f.On(81, 2, [this](void *, const uint32_t *a) {
            LogNC(f.obj.label + ".SetSelection(" + N(a[0]) + "," + N(a[1]) + ")");
            return 1u;
        });
        f.On(82, 1, [this](void *, const uint32_t *a) {
            editFlags |= a[0];
            LogNC(f.obj.label + ".SetFlagBits(" + Hex(a[0]) + ")");
            return 0u;
        });
    }
    void SetValue(const char *s)
    {
        text.FromChar(s);
        win.caption.FromChar(s);
    }
    void *get() { return f.get(); }
};

struct FakeButton {
    Fake f;
    FakeWindow win;
    uint32_t fontId = 0x42;

    explicit FakeButton(const char *name) : f(name), win((std::string(name) + ".win").c_str())
    {
        AddRefHandlers(f);
        f.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        f.On(5, 2, [this](void *, const uint32_t *a) {
            LogNC(f.obj.label + ".SetStyle(" + Hex(a[0]) + "," + N(a[1]) + ")");
            return 1u;
        });
        f.On(6, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".SetOn");
            return 1u;
        });
        f.On(7, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".SetOff");
            return 1u;
        });
        f.On(8, 0, [](void *, const uint32_t *) { return 0xabcdef00u; }); // is it on? No: only al counts
        f.On(20, 1, [this](void *, const uint32_t *a) {
            fontId = a[0];
            LogNC(f.obj.label + ".SetFontID(" + Hex(a[0]) + ")");
            return 1u;
        });
        f.On(21, 1, [this](void *, const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[0]) = fontId;
            return 1u;
        });
        f.On(49, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cRZString *>(a[0]);
            LogNC(f.obj.label + ".SetCaption(" + std::string(s->ToChar()) + ")");
            return 1u;
        });
    }
    void *get() { return f.get(); }
};

struct FakeIcon {
    Fake f;
    FakeWindow win;
    Fake *snapshot = nullptr;

    explicit FakeIcon(const char *name) : f(name), win((std::string(name) + ".win").c_str())
    {
        AddRefHandlers(f);
        f.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        f.On(5, 2, [this](void *, const uint32_t *a) {
            LogNC(f.obj.label + ".QuerySnapshot(" + Hex(a[0]) + ")");
            if (snapshot != nullptr) {
                WriteOut(a[1], snapshot->get());
                LogNC(snapshot->obj.label + ".AddRef");
            } else {
                WriteOut(a[1], nullptr);
            }
            return 1u;
        });
        f.On(6, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".SetActive");
            return 1u;
        });
        f.On(7, 0, [this](void *, const uint32_t *) {
            LogNC(f.obj.label + ".SetInactive");
            return 1u;
        });
    }
    void *get() { return f.get(); }
};

struct FakeWinMgr {
    Fake f{"winMgr"};
    FakeWindow mainWin{"mainWin"};
    Fake *focused = nullptr;
    int32_t cursorX = 50, cursorY = 60;
    bool hasMainWin = true;

    FakeWinMgr()
    {
        AddRefHandlers(f);
        mainWin.left = 0;
        mainWin.top = 0;
        mainWin.width = 800;
        mainWin.height = 600;
        mainWin.right = 800;
        mainWin.bottom = 600;
        f.On(3, 0, [this](void *, const uint32_t *) { return hasMainWin ? U(mainWin.get()) : 0u; });
        f.On(7, 3, [](void *, const uint32_t *a) {
            LogNC("winMgr.SendInputEvent(" + Hex(a[0]) + "," + (a[1] ? "win" : "null") + "," + N(a[2]) + ")");
            return 1u;
        });
        f.On(12, 5, [this](void *, const uint32_t *a) {
            LogNC("winMgr.PostWinMsg(" + Hex(a[1]) + "," + Hex(a[2]) + "," + N(a[3]) + "," + N(a[4]) + ")");
            return 1u;
        });
        f.On(13, 2, [this](void *, const uint32_t *a) {
            const auto *m = reinterpret_cast<const WindowMessage *>(a[1]);
            LogNC("winMgr.PostWinMsgStruct(" + Hex(m->id) + "," + Hex(m->param1) + "," + N(m->param2) + "," +
                  N(m->param3) + ")");
            return 1u;
        });
        f.On(34, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = cursorX;
            *reinterpret_cast<int32_t *>(a[1]) = cursorY;
            return 1u;
        });
        f.On(37, 0, [this](void *, const uint32_t *) { return focused ? U(focused->get()) : 0u; });
        f.On(38, 1, [this](void *, const uint32_t *a) {
            LogNC(std::string("winMgr.SetFocus(") + (a[0] ? "win" : "null") + ")");
            return 1u;
        });
        f.On(42, 1, [this](void *, const uint32_t *a) {
            LogNC(std::string("winMgr.DoModal(") + (a[0] ? "win" : "null") + ")");
            return 1u;
        });
        f.On(43, 2, [this](void *, const uint32_t *a) {
            LogNC(std::string("winMgr.EndModal(") + (a[0] ? "win" : "null") + "," + N(a[1]) + ")");
            return 1u;
        });
    }
    void *get() { return f.get(); }
};

struct FakeToolbar {
    Fake f{"toolbar"};
    FakeToolbar()
    {
        AddRefHandlers(f);
        f.On(18, 0, [](void *, const uint32_t *) {
            LogNC("toolbar.PushPause");
            return 1u;
        });
        f.On(19, 0, [](void *, const uint32_t *) {
            LogNC("toolbar.PopPause");
            return 1u;
        });
    }
    void *get() { return f.get(); }
};

// ============================================================================
// 1. cTSWinProcProductCustomizationLiteDialog
// ============================================================================

void *BuildOrigCust(difftest::Context &ctx)
{
    void *buf = ::operator new(cTSWinProcProductCustomizationLiteDialog::kSize);
    std::memset(buf, 0xaa, cTSWinProcProductCustomizationLiteDialog::kSize);
    ctx.Original<void *(__thiscall *)(void *)>(kRvaCustCtor)(buf);
    return buf;
}

cTSWinProcProductCustomizationLiteDialog *BuildOursCust()
{
    return new cTSWinProcProductCustomizationLiteDialog();
}

void DeleteOrigCust(difftest::Context &ctx, void *obj, uint32_t flags)
{
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaCustDelDtor)(obj, flags);
    if (flags == 0) ::operator delete(obj);
}

void DeleteOursCust(cTSWinProcProductCustomizationLiteDialog *obj, uint32_t flags)
{
    if (flags == 1) {
        cTSWinProcProductCustomizationLiteDialogAdapters::DeletingDestructor(obj, nullptr, 1);
    } else {
        obj->~cTSWinProcProductCustomizationLiteDialog();
        ::operator delete(obj);
    }
}

// ============================================================================
// Test 1: 4-way populated ctor/dtor lifetime + deleting dtor (flags=0/1) for all 4 classes
// ============================================================================

DIFF_TEST(TSWinProcU10b_CtorDtorLifetime, kRvaCustCtor)
{
    Cells cells(ctx);
    ClearAllCells(cells);
    CommonPatches patches;
    (void)patches;

    auto filterAlloc = [](const std::vector<std::string> &v) {
        std::vector<std::string> out;
        for (const auto &s : v)
            if (s.rfind("game_new(", 0) != 0 && s.rfind("game_delete(", 0) != 0) out.push_back(s);
        return out;
    };

    auto CheckFourWay = [&](const char *name, size_t size, uint32_t ctorRva, uint32_t dtorRva, uint32_t delDtorRva,
                            auto makeOurs, auto delDtorOurs, auto populate) {
        // Check deleting destructor flags=0 and flags=1 on both sides.
        for (uint32_t flags : {0u, 1u}) {
            std::vector<std::string> logOrig, logOurs;
            {
                gLog.clear();
                gFreedSizes.clear();
                difftest::AllocationCounter ac;
                void *o = ::operator new(size);
                std::memset(o, 0, size);
                ctx.Original<void *(__thiscall *)(void *)>(ctorRva)(o);
                populate(o);
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(delDtorRva)(o, flags);
                if (flags == 0) ::operator delete(o);
                CheckEq(ctx, (std::string(name) + ".delDtor.blocks.orig").c_str(), uint32_t(ac.Blocks()), 0u);
                if (flags == 1) {
                    CheckEq(ctx, (std::string(name) + ".delDtor.freedSize").c_str(),
                            gFreedSizes.empty() ? 0u : uint32_t(gFreedSizes.back()), uint32_t(size));
                }
                logOrig = filterAlloc(gLog);
            }
            {
                gLog.clear();
                gFreedSizes.clear();
                difftest::AllocationCounter ac;
                void *o = makeOurs();
                populate(o);
                // Invoke the hooked deleting destructor adapter directly so mutants in Adapters::DeletingDestructor
                // are exercised for both flags=0 and flags=1.
                delDtorOurs(o, flags);
                if (flags == 0) ::operator delete(o);
                CheckEq(ctx, (std::string(name) + ".delDtor.blocks.ours").c_str(), uint32_t(ac.Blocks()), 0u);
                logOurs = filterAlloc(gLog);
            }
            SameLogs(ctx, (std::string(name) + ".delDtor.f" + N(flags)).c_str(), logOrig, logOurs);
        }

        // 4-way cross-side ctor/dtor: (orig->orig, orig->ours, ours->orig, ours->ours).
        std::vector<std::string> refLog;
        for (int combo = 0; combo < 4; ++combo) {
            const bool origCtor = (combo & 2) == 0;
            const bool origDtor = (combo & 1) == 0;
            gLog.clear();
            difftest::AllocationCounter ac;
            void *o = nullptr;
            if (origCtor) {
                o = ::operator new(size);
                std::memset(o, 0, size);
                ctx.Original<void *(__thiscall *)(void *)>(ctorRva)(o);
            } else {
                o = makeOurs();
            }
            populate(o);
            if (origDtor) {
                ctx.Original<void(__thiscall *)(void *)>(dtorRva)(o);
                ::operator delete(o);
            } else {
                CallSlot<void *>(o, 5, 1u);
            }
            CheckEq(ctx, (std::string(name) + ".4way" + N(combo) + ".blocks").c_str(), uint32_t(ac.Blocks()), 0u);
            if (combo == 0) {
                refLog = filterAlloc(gLog);
            } else {
                SameLogs(ctx, (std::string(name) + ".4way" + N(combo)).c_str(), refLog, filterAlloc(gLog));
            }
        }
    };

    // Populate helpers attach fake counted pointers & non-SSO strings to test full dtor release order + heap freeing.
    Fake custWin("cWin"), custTab("cTab"), custName("cName"), custDesc("cDesc"), custLabel("cLabel"),
        custHost("cHost"), custTgt("cTgt"), custCont("cCont");
    for (Fake *f : {&custWin, &custTab, &custName, &custDesc, &custLabel, &custHost, &custTgt, &custCont})
        AddRefHandlers(*f);

    CheckFourWay(
        "ProductCustomizationLiteDialog", cTSWinProcProductCustomizationLiteDialog::kSize, kRvaCustCtor, kRvaCustDtor,
        kRvaCustDelDtor, []() -> void * { return new cTSWinProcProductCustomizationLiteDialog(); },
        [](void *o, uint32_t flags) {
            cTSWinProcProductCustomizationLiteDialogAdapters::DeletingDestructor(
                static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), nullptr, flags);
        },
        [&](void *o) {
            WritePtr(o, 0x18, custWin.get());
            WritePtr(o, 0x1c, custTab.get());
            WritePtr(o, 0x20, custName.get());
            WritePtr(o, 0x24, custDesc.get());
            WritePtr(o, 0x28, custLabel.get());
            reinterpret_cast<cRZString *>(static_cast<uint8_t *>(o) + 0x2c)
                ->FromChar("a long customization title string exceeding sso buffer");
            reinterpret_cast<cRZString *>(static_cast<uint8_t *>(o) + 0x4c)
                ->FromChar("a long customization description string exceeding sso buffer");
            WritePtr(o, 0x70, custHost.get());
            WritePtr(o, 0x74, custTgt.get());
            WritePtr(o, 0x78, custCont.get());
        });

    Fake trkWin("tWin"), trkPlay("tPlay"), trkStop("tStop"), trkC1("tC1"), trkC2("tC2"), trkC3("tC3"), trkName("tName");
    for (Fake *f : {&trkWin, &trkPlay, &trkStop, &trkC1, &trkC2, &trkC3, &trkName}) AddRefHandlers(*f);
    CheckFourWay(
        "TrackItem", cTSWinProcTrackItem::kSize, kRvaTrackCtor, kRvaTrackDtor, kRvaTrackDelDtor,
        []() -> void * { return new cTSWinProcTrackItem(); },
        [](void *o, uint32_t flags) {
            cTSWinProcTrackItemAdapters::DeletingDestructor(static_cast<cTSWinProcTrackItem *>(o), nullptr, flags);
        },
        [&](void *o) {
            WritePtr(o, 0x0c, trkWin.get());
            WritePtr(o, 0x10, trkPlay.get());
            WritePtr(o, 0x14, trkStop.get());
            WritePtr(o, 0x18, trkC1.get());
            WritePtr(o, 0x1c, trkC2.get());
            WritePtr(o, 0x20, trkC3.get());
            WritePtr(o, 0x24, trkName.get());
            reinterpret_cast<cRZString *>(static_cast<uint8_t *>(o) + 0x28)
                ->FromChar("a long track info title exceeding small string storage");
            reinterpret_cast<cRZString *>(static_cast<uint8_t *>(o) + 0x68)
                ->FromChar("a long track display title exceeding small string storage");
        });

    Fake bWin("bWin"), bThumb("bThumb"), bBtn("bBtn"), bEdit("bEdit"), bHi("bHi"), bEntry("bEntry");
    for (Fake *f : {&bWin, &bThumb, &bBtn, &bEdit, &bHi, &bEntry}) AddRefHandlers(*f);
    CheckFourWay(
        "AlbumBlogBinThumbnail", cTSWinProcAlbumBlogBinThumbnail::kSize, kRvaBlogCtor, kRvaBlogDtor, kRvaBlogDelDtor,
        []() -> void * { return new cTSWinProcAlbumBlogBinThumbnail(); },
        [](void *o, uint32_t flags) {
            cTSWinProcAlbumBlogBinThumbnailAdapters::DeletingDestructor(
                static_cast<cTSWinProcAlbumBlogBinThumbnail *>(o), nullptr, flags);
        },
        [&](void *o) {
            WritePtr(o, 0x0c, bWin.get());
            WritePtr(o, 0x18, bThumb.get());
            WritePtr(o, 0x1c, bBtn.get());
            WritePtr(o, 0x20, bEdit.get());
            WritePtr(o, 0x24, bHi.get());
            WritePtr(o, 0x2c, bEntry.get());
        });

    Fake sWin("sWin"), sThumb("sThumb"), sBtn("sBtn"), sBmp("sBmp"), sB1("sB1"), sB2("sB2"), sB3("sB3"), sEntry("sEntry");
    for (Fake *f : {&sWin, &sThumb, &sBtn, &sBmp, &sB1, &sB2, &sB3, &sEntry}) AddRefHandlers(*f);
    CheckFourWay(
        "AlbumShotsThumbnail", cTSWinProcAlbumShotsThumbnail::kSize, kRvaShotsCtor, kRvaShotsDtor, kRvaShotsDelDtor,
        []() -> void * { return new cTSWinProcAlbumShotsThumbnail(); },
        [](void *o, uint32_t flags) {
            cTSWinProcAlbumShotsThumbnailAdapters::DeletingDestructor(
                static_cast<cTSWinProcAlbumShotsThumbnail *>(o), nullptr, flags);
        },
        [&](void *o) {
            WritePtr(o, 0x0c, sWin.get());
            WritePtr(o, 0x14, sThumb.get());
            WritePtr(o, 0x18, sBtn.get());
            WritePtr(o, 0x1c, sBmp.get());
            WritePtr(o, 0x20, sB1.get());
            WritePtr(o, 0x24, sB2.get());
            WritePtr(o, 0x28, sB3.get());
            reinterpret_cast<cRZString *>(static_cast<uint8_t *>(o) + 0x2c)
                ->FromChar("a long shots thumbnail caption exceeding sso buffer");
            WritePtr(o, 0x58, sEntry.get());
        });
}

// ============================================================================
// Test 2: cTSWinProcProductCustomizationLiteDialog full behavior
// ============================================================================

DIFF_TEST(TSWinProcProductCustomizationLiteDialog_All, kRvaCustCreate)
{
    Cells cells(ctx);
    ClearAllCells(cells);
    CommonPatches patches;
    (void)patches;

    auto filterAlloc = [](const std::vector<std::string> &v) {
        std::vector<std::string> out;
        for (const auto &s : v)
            if (s.rfind("game_new(", 0) != 0 && s.rfind("game_delete(", 0) != 0) out.push_back(s);
        return out;
    };

    // 2a. Factory (0x71a43a)
    {
        gLog.clear();
        void *origFace = ctx.Original<void *(__cdecl *)()>(kRvaCustCreate)();
        void *origPrimary = static_cast<uint8_t *>(origFace) - 8;
        CheckEq(ctx, "Create.refCount", ReadU32(origPrimary, 4), 0u);
        void *oursFace = cTSWinProcProductCustomizationLiteDialogAdapters::Create();
        void *oursPrimary = static_cast<uint8_t *>(oursFace) - 8;
        CheckEq(ctx, "Create.ours.refCount", ReadU32(oursPrimary, 4), 0u);
        DeleteOrigCust(ctx, origPrimary, 1);
        DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(oursPrimary), 1);
    }

    // 2b. QueryInterface on +0 and +8 faces (including null ppv)
    {
        void *orig = BuildOrigCust(ctx);
        auto *ours = BuildOursCust();
        const uint32_t iids[] = {1u, 0x22e85d8eu, 0x797ea13u, 0xf4191028u, 0xdeadbeefu};
        for (uint32_t riid : iids) {
            void *pO = nullptr, *pR = nullptr;
            bool rO = CallSlot<bool>(orig, 0, riid, &pO);
            bool rR = CallSlot<bool>(ours, 0, riid, &pR);
            CheckEqBool(ctx, "cust.qi.ok", rO, rR);
            CheckEq(ctx, "cust.qi.off", pO ? uint32_t(static_cast<uint8_t *>(pO) - static_cast<uint8_t *>(orig)) : 99u,
                    pR ? uint32_t(static_cast<uint8_t *>(pR) - reinterpret_cast<uint8_t *>(ours)) : 99u);
            // +8 adjustor thunk
            pO = pR = nullptr;
            rO = CallSlot<bool>(static_cast<uint8_t *>(orig) + 8, 0, riid, &pO);
            rR = CallSlot<bool>(static_cast<cITSObjectDialog *>(ours), 0, riid, &pR);
            CheckEqBool(ctx, "cust.qi8.ok", rO, rR);
        }
        CheckEqBool(ctx, "cust.qi.nullppv", CallSlot<bool>(orig, 0, 0x797ea13u, static_cast<void **>(nullptr)),
                    CallSlot<bool>(ours, 0, 0x797ea13u, static_cast<void **>(nullptr)));
        DeleteOrigCust(ctx, orig, 1);
        DeleteOursCust(ours, 1);
    }

    // 2c. SetTarget, GetTarget, GetState, Accept, MarkClosed, GetName
    {
        void *orig = BuildOrigCust(ctx);
        auto *ours = BuildOursCust();
        Fake host("host");
        AddRefHandlers(host);
        WriteU32(orig, 0x6c, 9);
        ours->mState = 9;
        CallSlot<void>(static_cast<uint8_t *>(orig) + 8, 5, U(host.get()));
        CallSlot<void>(static_cast<cITSObjectDialog *>(ours), 5, U(host.get()));
        CheckEq(ctx, "cust.getState.afterSetTarget", CallSlot<uint32_t>(static_cast<uint8_t *>(orig) + 8, 7),
                CallSlot<uint32_t>(static_cast<cITSObjectDialog *>(ours), 7));
        CheckEq(ctx, "cust.getTarget", CallSlot<uint32_t>(static_cast<uint8_t *>(orig) + 8, 12),
                CallSlot<uint32_t>(static_cast<cITSObjectDialog *>(ours), 12));
        CallSlot<void>(static_cast<uint8_t *>(orig) + 8, 9);
        CallSlot<void>(static_cast<cITSObjectDialog *>(ours), 9);
        CheckEq(ctx, "cust.accept.state", CallSlot<uint32_t>(static_cast<uint8_t *>(orig) + 8, 7),
                CallSlot<uint32_t>(static_cast<cITSObjectDialog *>(ours), 7));
        WriteU32(orig, 0x6c, 2);
        ours->mState = 2;
        CallSlot<void>(static_cast<uint8_t *>(orig) + 8, 10);
        CallSlot<void>(static_cast<cITSObjectDialog *>(ours), 10);
        CheckEq(ctx, "cust.markClosed.state", CallSlot<uint32_t>(static_cast<uint8_t *>(orig) + 8, 7),
                CallSlot<uint32_t>(static_cast<cITSObjectDialog *>(ours), 7));
        auto *nO = CallSlot<cRZString *>(static_cast<uint8_t *>(orig) + 8, 11);
        auto *nR = CallSlot<cRZString *>(static_cast<cITSObjectDialog *>(ours), 11);
        CheckEqStr(ctx, "cust.getName", nO->ToChar(), nR->ToChar());
        DeleteOrigCust(ctx, orig, 1);
        DeleteOursCust(ours, 1);
    }

    // 2d. OnGenMessage5 (null win, null target, full populated window) & OnGenMessage6
    {
        FakeWindow win("win"), tabActive("tabA"), tabInactive("tabI");
        tabActive.width = 400;
        tabActive.height = 300;
        FakeTextEdit nameEdit("nameEdit"), descEdit("descEdit");
        Fake label("label");
        AddRefHandlers(label);
        label.On(4, 1, [](void *, const uint32_t *a) {
            LogNC("label.SetCaption(" + std::string(reinterpret_cast<const cRZString *>(a[0])->ToChar()) + ")");
            return 1u;
        });
        // Plain wide-vtable object for target (slots 0x188/4=98, 0x4ac/4=299, 0x4b0/4=300 exceed Fake's 280-slot cap).
        struct TargetFns {
            static uint32_t __fastcall AddRef(void *)
            {
                LogNC("target.AddRef");
                return 2u;
            }
            static uint32_t __fastcall Release(void *)
            {
                LogNC("target.Release");
                return 1u;
            }
            static void __fastcall Prepare(void *) { LogNC("target.Prepare"); }
            static void __fastcall GetTitle(void *, void *, cRZString *out, uint32_t)
            {
                out->FromChar("Widget");
                LogNC("target.GetTitle");
            }
            static void __fastcall GetDesc(void *, void *, cRZString *out, uint32_t)
            {
                out->FromChar("Nice widget");
                LogNC("target.GetDesc");
            }
        };
        static void *targetVt[310]{};
        targetVt[1] = reinterpret_cast<void *>(&TargetFns::AddRef);
        targetVt[2] = reinterpret_cast<void *>(&TargetFns::Release);
        targetVt[0x188 / 4] = reinterpret_cast<void *>(&TargetFns::Prepare);
        targetVt[0x4ac / 4] = reinterpret_cast<void *>(&TargetFns::GetTitle);
        targetVt[0x4b0 / 4] = reinterpret_cast<void *>(&TargetFns::GetDesc);
        struct TargetObj {
            void **vt;
        } targetObj{targetVt};
        win.children[0x2002] = &nameEdit.f;
        win.children[0x2003] = &descEdit.f;
        win.children[0x7068ec1a] = &tabActive.f;
        win.children[0x7068ec1b] = &tabInactive.f;
        win.children[0xa6001] = &label;

        auto runGen5 = [&](bool oursSide, void *w, void *t, const char *titleStr) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            WritePtr(o, 0x74, t);
            static_cast<uint8_t *>(o)[0x0e] = 0; // DEVIATION(init): orig ctor leaves mReady uninitialized; start from 0.
            reinterpret_cast<cRZString *>(static_cast<uint8_t *>(o) + 0x2c)->FromChar(titleStr);
            WindowMessage msg{0xa2bf8ad5, 0, 0, 0};
            bool ret = CallSlot<bool>(o, 6, w, &msg);
            const bool readyAfter = static_cast<const uint8_t *>(o)[0x0e] != 0;
            // Also verify OnGenMessage6 clears window/tab/edits while leaving label (0x28).
            bool ret6 = CallSlot<bool>(o, 7, w, &msg);
            void *labelAfter = ReadPtr(o, 0x28);
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            LogNC("ret=" + B(ret) + " ready=" + B(readyAfter) + " ret6=" + B(ret6) +
                  " labelLeft=" + B(labelAfter != nullptr));
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.gen5.nullWin", runGen5(false, nullptr, &targetObj, ""),
                 runGen5(true, nullptr, &targetObj, ""));
        SameLogs(ctx, "cust.gen5.nullTgt", runGen5(false, win.get(), nullptr, ""),
                 runGen5(true, win.get(), nullptr, ""));
        SameLogs(ctx, "cust.gen5.emptyTitle", runGen5(false, win.get(), &targetObj, ""),
                 runGen5(true, win.get(), &targetObj, ""));
        SameLogs(ctx, "cust.gen5.withTitle", runGen5(false, win.get(), &targetObj, "CustomTitle"),
                 runGen5(true, win.get(), &targetObj, "CustomTitle"));
    }

    // 2e. OnCommand (0x71ae81)
    {
        Cells sc(ctx);
        ClearAllCells(sc);
        FakeWinMgr wm;
        Fake fw("fw");
        AddRefHandlers(fw);
        fw.On(5, 3, [&](void *, const uint32_t *a) {
            if (a[0] == kSvcWinMgr && a[1] == kIidWinMgr) {
                WriteOut(a[2], wm.get());
                LogNC("winMgr.AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        sc.Set(kCellFramework, fw.get());
        sc.Set(kCellWinMgr, wm.get());
        FakeWindow win("win");
        auto runCmd = [&](bool oursSide, void *w, uint32_t p1, uint32_t p2, uint8_t ready) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            WritePtr(o, 0x18, win.get());
            WriteU8(o, 0x0e, ready);
            WindowMessage msg{3, p1, p2, 0};
            bool ret = CallSlot<bool>(o, 13, w, &msg);
            LogNC("ret=" + B(ret) + " state=" + N(ReadU32(o, 0x6c)));
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.cmd.wrongP1", runCmd(false, win.get(), 0x1234, 0xa6002, 1),
                 runCmd(true, win.get(), 0x1234, 0xa6002, 1));
        SameLogs(ctx, "cust.cmd.nullWin", runCmd(false, nullptr, 0x287259f6, 0xa6002, 1),
                 runCmd(true, nullptr, 0x287259f6, 0xa6002, 1));
        SameLogs(ctx, "cust.cmd.ok.r0", runCmd(false, win.get(), 0x287259f6, 0xa6002, 0),
                 runCmd(true, win.get(), 0x287259f6, 0xa6002, 0));
        SameLogs(ctx, "cust.cmd.ok.r1", runCmd(false, win.get(), 0x287259f6, 0xa6002, 1),
                 runCmd(true, win.get(), 0x287259f6, 0xa6002, 1));
        SameLogs(ctx, "cust.cmd.cancel", runCmd(false, win.get(), 0x287259f6, 0xa6003, 1),
                 runCmd(true, win.get(), 0x287259f6, 0xa6003, 1));
        SameLogs(ctx, "cust.cmd.other", runCmd(false, win.get(), 0x287259f6, 0xa9999, 1),
                 runCmd(true, win.get(), 0x287259f6, 0xa9999, 1));
    }

    // 2f. DoWinProcMessage (0x71a233): 0x11 focus gain, 0x9b1552d8 validation, 0x1a Tab wrap & no-match
    {
        Cells sc(ctx);
        ClearAllCells(sc);
        FakeWinMgr wm;
        sc.Set(kCellWinMgr, wm.get());
        FakeWindow win("win"), okBtn("okBtn"), otherWin("otherWin");
        FakeTextEdit nameEdit("nameEdit"), descEdit("descEdit");
        win.children[0xa6002] = &okBtn.f;
        win.visitList = {&nameEdit.win.f, &descEdit.win.f};
        nameEdit.win.flags = 3;
        descEdit.win.flags = 3;
        nameEdit.win.f.On(0, 2, [&](void *, const uint32_t *a) {
            if (a[0] == kIidTextEdit) {
                WriteOut(a[1], nameEdit.get());
                LogNC("nameEdit.win.QI_ok");
                return 1u;
            }
            WriteOut(a[1], nullptr);
            return 0u;
        });
        descEdit.win.f.On(0, 2, [&](void *, const uint32_t *a) {
            if (a[0] == kIidTextEdit) {
                WriteOut(a[1], descEdit.get());
                LogNC("descEdit.win.QI_ok");
                return 1u;
            }
            WriteOut(a[1], nullptr);
            return 0u;
        });

        auto runMsg = [&](bool oursSide, void *srcWin, WindowMessage msg, const char *nameText, Fake *focused) {
            gLog.clear();
            nameEdit.SetValue(nameText);
            wm.focused = focused;
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            WritePtr(o, 0x18, win.get());
            WritePtr(o, 0x20, nameEdit.get());
            bool ret = CallSlot<bool>(o, 3, srcWin, &msg);
            LogNC("ret=" + B(ret));
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.msg.focusMain", runMsg(false, win.get(), {0x11, 0, 0, 0}, "GoodName", nullptr),
                 runMsg(true, win.get(), {0x11, 0, 0, 0}, "GoodName", nullptr));
        SameLogs(ctx, "cust.msg.focusOther", runMsg(false, otherWin.get(), {0x11, 0, 0, 0}, "GoodName", nullptr),
                 runMsg(true, otherWin.get(), {0x11, 0, 0, 0}, "GoodName", nullptr));
        SameLogs(ctx, "cust.msg.changed.valid", runMsg(false, win.get(), {0x9b1552d8, 0, 0, 0}, "GoodName", nullptr),
                 runMsg(true, win.get(), {0x9b1552d8, 0, 0, 0}, "GoodName", nullptr));
        SameLogs(ctx, "cust.msg.changed.invalid", runMsg(false, win.get(), {0x9b1552d8, 0, 0, 0}, "Bad/Name", nullptr),
                 runMsg(true, win.get(), {0x9b1552d8, 0, 0, 0}, "Bad/Name", nullptr));
        uint32_t tabKey[3] = {5, 9, 0};
        SameLogs(ctx, "cust.msg.tab.wrap0",
                 runMsg(false, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &nameEdit.win.f),
                 runMsg(true, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &nameEdit.win.f));
        SameLogs(ctx, "cust.msg.tab.prev1",
                 runMsg(false, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &descEdit.win.f),
                 runMsg(true, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &descEdit.win.f));
        SameLogs(ctx, "cust.msg.tab.none",
                 runMsg(false, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &otherWin.f),
                 runMsg(true, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &otherWin.f));
        // Hidden child filtered out
        nameEdit.win.flags = 2;
        SameLogs(ctx, "cust.msg.tab.hidden",
                 runMsg(false, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &descEdit.win.f),
                 runMsg(true, win.get(), {0x1a, 0, 0, U(tabKey)}, "Good", &descEdit.win.f));
        nameEdit.win.flags = 3;
    }

    // 2g. OnTick (0x6ebed0) drag & clamp
    {
        Cells sc(ctx);
        ClearAllCells(sc);
        FakeWinMgr wm;
        sc.Set(kCellWinMgr, wm.get());
        auto runTick = [&](bool oursSide, bool vis, bool drag, int32_t cx, int32_t cy, int32_t wl, int32_t wt,
                           bool hasMain) {
            gLog.clear();
            FakeWindow win("win");
            win.visible = vis;
            win.left = wl;
            win.top = wt;
            win.width = 200;
            win.height = 100;
            win.right = wl + 200;
            win.bottom = wt + 100;
            wm.cursorX = cx;
            wm.cursorY = cy;
            wm.hasMainWin = hasMain;
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            WritePtr(o, 0x18, win.get());
            WriteU8(o, 0x0d, drag ? 1 : 0);
            WriteU32(o, 0x10, 10);
            WriteU32(o, 0x14, 20);
            bool ret = CallSlot<bool>(o, 24, win.get());
            LogNC("ret=" + B(ret) + " pos=" + N(win.left) + "," + N(win.top));
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.tick.hidden", runTick(false, false, true, 50, 60, 10, 20, true),
                 runTick(true, false, true, 50, 60, 10, 20, true));
        SameLogs(ctx, "cust.tick.notDrag", runTick(false, true, false, 50, 60, 10, 20, true),
                 runTick(true, true, false, 50, 60, 10, 20, true));
        SameLogs(ctx, "cust.tick.samePos", runTick(false, true, true, 20, 40, 10, 20, true),
                 runTick(true, true, true, 20, 40, 10, 20, true));
        SameLogs(ctx, "cust.tick.clampLT", runTick(false, true, true, -50, -30, 10, 20, true),
                 runTick(true, true, true, -50, -30, 10, 20, true));
        SameLogs(ctx, "cust.tick.clampRB", runTick(false, true, true, 900, 700, 10, 20, true),
                 runTick(true, true, true, 900, 700, 10, 20, true));
        SameLogs(ctx, "cust.tick.noMain", runTick(false, true, true, 100, 120, 10, 20, false),
                 runTick(true, true, true, 100, 120, 10, 20, false));
    }

    // 2h. Bind (0x71a80b): flags 0, 1, 0x40, null checks (no definition, no text file), unaligned msgEntry
    {
        Cells sc(ctx);
        ClearAllCells(sc);
        Fake globals("globals"), objTable("objTable"), defTable("defTable"), defRec("defRec"), defRef("defRef");
        Fake str0("str0"), str1("str1"), strC("strC"), obj("obj"), tObj("tObj"), cObj("cObj");
        for (Fake *f : {&globals, &objTable, &defTable, &defRec, &defRef, &str0, &str1, &strC, &obj, &tObj, &cObj})
            AddRefHandlers(*f);
        struct HostFns {
            static uint32_t __fastcall AddRef(void *)
            {
                LogNC("host.AddRef");
                return 2u;
            }
            static uint32_t __fastcall Release(void *)
            {
                LogNC("host.Release");
                return 1u;
            }
            // Matches cTSObject::ExpandStringTokens (slot 262 / +0x418, 0x535130, ret 0x14, 5 stack args);
            // obj.slot12 (GetObjectId, +0x30) is ret 0 (called with zero pushes at 0x71a858).
            static void __fastcall ExpandStringTokens(void *, void *, cRZString *s, uint32_t id, void *objPtr,
                                                      uint32_t a3, uint32_t a4)
            {
                LogNC("host.ExpandStringTokens(" + std::string(s->ToChar()) + "," + N(id) + "," +
                      (objPtr ? "obj" : "null") + "," + N(a3) + "," + N(a4) + ")");
            }
        };
        static void *hostVt[270]{};
        hostVt[1] = reinterpret_cast<void *>(&HostFns::AddRef);
        hostVt[2] = reinterpret_cast<void *>(&HostFns::Release);
        hostVt[0x418 / 4] = reinterpret_cast<void *>(&HostFns::ExpandStringTokens);
        struct HostObj {
            void **vt;
        } hostObj{hostVt};
        bool hasRecord = true;
        bool hasTextFile = true;
        globals.On(26, 0, [&](void *, const uint32_t *) { return U(objTable.get()); });
        globals.On(24, 0, [&](void *, const uint32_t *) { return U(defTable.get()); });
        objTable.On(29, 1, [&](void *, const uint32_t *a) {
            LogNC("objTable.Find(" + N(int32_t(a[0])) + ")");
            return a[0] == 7 ? U(tObj.get()) : U(cObj.get());
        });
        defTable.On(6, 0, [&](void *, const uint32_t *) { return U(strC.get()); });
        defTable.On(14, 1, [&](void *, const uint32_t *a) {
            LogNC("defTable.FindRec(" + Hex(a[0]) + ")");
            return hasRecord ? U(defRec.get()) : 0u;
        });
        defRef.On(0x98 / 4, 0, [](void *, const uint32_t *) { return 0x12345u; });
        defRec.On(0x10c / 4, 0, [&](void *, const uint32_t *) { return hasTextFile ? U(str0.get()) : 0u; });
        defRec.On(0x118 / 4, 0, [&](void *, const uint32_t *) { return U(str1.get()); });
        str0.On(11, 0, [](void *, const uint32_t *) {
            LogNC("str0.GetGroup");
            return 0x111u;
        });
        str1.On(11, 0, [](void *, const uint32_t *) {
            LogNC("str1.GetGroup");
            return 0x222u;
        });
        strC.On(11, 0, [](void *, const uint32_t *) {
            LogNC("strC.GetGroup");
            return 0x333u;
        });
        obj.On(3, 0, [](void *, const uint32_t *) { return 0xabcdfff7u; }); // -9: only ax counts, sign-extended (0x71a87e)
        obj.On(12, 0, [](void *, const uint32_t *) { return 7u; });
        obj.On(20, 0, [&](void *, const uint32_t *) { return U(defRef.get()); });
        FakeResMgr resMgr;
        resMgr.Put(0x12d, 5, "CustTitle");
        resMgr.Put(0x12d, 0x1234, "CustMessage");
        sc.Set(kCellGlobals, globals.get());
        sc.Set(kCellResMgr, resMgr.get());

        auto runBind = [&](bool oursSide, uint8_t flags, void *hostPtr, void *objPtr) {
            gLog.clear();
            uint8_t param[0x20]{};
            param[0x0a] = 5;
            param[0x0c] = flags;
            param[0x11] = 0x34;
            param[0x12] = 0x12; // 0x1234 unaligned
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            WritePtr(o, 0x70, hostPtr);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 6, objPtr, U(param));
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.bind.nullHost", runBind(false, 0, nullptr, obj.get()),
                 runBind(true, 0, nullptr, obj.get()));
        SameLogs(ctx, "cust.bind.flags0", runBind(false, 0, &hostObj, obj.get()),
                 runBind(true, 0, &hostObj, obj.get()));
        SameLogs(ctx, "cust.bind.flags1", runBind(false, 1, &hostObj, obj.get()),
                 runBind(true, 1, &hostObj, obj.get()));
        SameLogs(ctx, "cust.bind.flags40", runBind(false, 0x40, &hostObj, obj.get()),
                 runBind(true, 0x40, &hostObj, obj.get()));
        hasTextFile = false;
        SameLogs(ctx, "cust.bind.noTextFile", runBind(false, 0, &hostObj, obj.get()),
                 runBind(true, 0, &hostObj, obj.get()));
        hasRecord = false;
        SameLogs(ctx, "cust.bind.noRecord", runBind(false, 0, &hostObj, obj.get()),
                 runBind(true, 0, &hostObj, obj.get()));
    }

    // 2i. Show (0x71aa60) & LoadWindows (0x71a4d7)
    {
        Cells sc(ctx);
        ClearAllCells(sc);
        FakeWinMgr wm;
        FakeToolbar tb;
        Fake fw("fw");
        AddRefHandlers(fw);
        fw.On(5, 3, [&](void *, const uint32_t *a) {
            if (a[0] == kSvcWinMgr && a[1] == kIidWinMgr) {
                WriteOut(a[2], wm.get());
                LogNC("winMgr.AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        sc.Set(kCellFramework, fw.get());
        sc.Set(kCellToolbar, tb.get());

        auto runShow = [&](bool oursSide, bool busy, bool hasWin) {
            gLog.clear();
            FakeWindow win("win");
            win.width = 200;
            win.height = 100;
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            WriteU8(o, 0x0c, busy ? 1 : 0);
            if (hasWin) WritePtr(o, 0x18, win.get());
            gLoadOk = false;
            gLoadSet = nullptr;
            bool ret = CallSlot<bool>(static_cast<uint8_t *>(o) + 8, 8);
            LogNC("ret=" + B(ret) + " busy=" + N(ReadU8(o, 0x0c)) + " state=" + N(ReadU32(o, 0x6c)));
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.show.busy", runShow(false, true, true), runShow(true, true, true));
        SameLogs(ctx, "cust.show.ok", runShow(false, false, true), runShow(true, false, true));
        sc.Set(kCellToolbar, nullptr);
        SameLogs(ctx, "cust.show.noToolbar", runShow(false, false, true), runShow(true, false, true));
    }

    // 2j. LoadWindows (0x71a4d7) & lazy Show
    {
        Cells sc(ctx);
        ClearAllCells(sc);
        shape::StandIn loadStand(0xb41b50, &LoadUIScript, &StandLoadUIScript);
        FakeWinMgr wm;
        Fake fw("fw");
        AddRefHandlers(fw);
        fw.On(5, 3, [&](void *, const uint32_t *a) {
            if (a[0] == kSvcWinMgr && a[1] == kIidWinMgr) {
                WriteOut(a[2], wm.get());
                LogNC("winMgr.AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        sc.Set(kCellFramework, fw.get());

        FakeWindow win("win"), parent("parent");
        Fake winGen("winGen");
        AddRefHandlers(winGen);
        bool setProcRet = true;
        bool qiOk = true;
        winGen.On(7, 1, [&](void *, const uint32_t *a) {
            LogNC("winGen.SetWinProc(" + std::string(a[0] ? "proc" : "null") + ")");
            return setProcRet ? 1u : 0u;
        });
        win.f.On(0, 2, [&](void *, const uint32_t *a) {
            if (a[0] == kIidWinGen && qiOk) {
                WriteOut(a[1], winGen.get());
                LogNC("winGen.AddRef");
                return 1u;
            }
            WriteOut(a[1], nullptr);
            return 0u;
        });
        Fake ctrlSet("ctrlSet");
        AddRefHandlers(ctrlSet);
        FakeWindow *setWin = &win.f ? &win : nullptr;
        ctrlSet.On(8, 1, [&](void *, const uint32_t *a) {
            LogNC("ctrlSet.GetWindowAt(" + N(a[0]) + ")");
            return setWin ? U(setWin->get()) : 0u;
        });
        ctrlSet.On(9, 1, [](void *, const uint32_t *a) {
            LogNC("ctrlSet.SetOwnsWindows(" + N(a[0]) + ")");
            return 1u;
        });

        auto runLoad = [&](bool oursSide, bool hasExisting, bool ok, Fake *cs, FakeWindow *sw, bool hasParent,
                           bool qOk, bool spRet) {
            gLog.clear();
            gLoadOk = ok;
            gLoadSet = cs ? cs->get() : nullptr;
            setWin = sw;
            win.parent = hasParent ? &parent.f : nullptr;
            qiOk = qOk;
            setProcRet = spRet;
            void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
            if (hasExisting) WritePtr(o, 0x18, win.get());
            bool ret = CallSlot<bool>(o, 25);
            LogNC("ret=" + B(ret));
            if (oursSide)
                DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
            else
                DeleteOrigCust(ctx, o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "cust.load.exists", runLoad(false, true, true, &ctrlSet, &win, false, true, true),
                 runLoad(true, true, true, &ctrlSet, &win, false, true, true));
        SameLogs(ctx, "cust.load.fail", runLoad(false, false, false, &ctrlSet, &win, false, true, true),
                 runLoad(true, false, false, &ctrlSet, &win, false, true, true));
        SameLogs(ctx, "cust.load.nullSet", runLoad(false, false, true, nullptr, nullptr, false, true, true),
                 runLoad(true, false, true, nullptr, nullptr, false, true, true));
        SameLogs(ctx, "cust.load.nullWin", runLoad(false, false, true, &ctrlSet, nullptr, false, true, true),
                 runLoad(true, false, true, &ctrlSet, nullptr, false, true, true));
        SameLogs(ctx, "cust.load.qiFail", runLoad(false, false, true, &ctrlSet, &win, false, false, true),
                 runLoad(true, false, true, &ctrlSet, &win, false, false, true));
        SameLogs(ctx, "cust.load.parentOk", runLoad(false, false, true, &ctrlSet, &win, true, true, true),
                 runLoad(true, false, true, &ctrlSet, &win, true, true, true));
        SameLogs(ctx, "cust.load.spFalse", runLoad(false, false, true, &ctrlSet, &win, false, true, false),
                 runLoad(true, false, true, &ctrlSet, &win, false, true, false));
        // Lazy load failure from Show (hasWin = false)
        {
            gLoadOk = false;
            gLoadSet = nullptr;
            auto runLazy = [&](bool oursSide) {
                gLog.clear();
                void *o = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
                bool ret = CallSlot<bool>(static_cast<uint8_t *>(o) + 8, 8);
                LogNC("ret=" + B(ret) + " busy=" + N(ReadU8(o, 0x0c)));
                if (oursSide)
                    DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(o), 1);
                else
                    DeleteOrigCust(ctx, o, 1);
                return filterAlloc(gLog);
            };
            SameLogs(ctx, "cust.show.lazyFail", runLazy(false), runLazy(true));
        }
    }
}

// ============================================================================
// Test 2b: what OK writes into the object's "Sales Info" data table (0x71a5c7)
// ============================================================================

std::string ShowValue(const DataTableValue &value)
{
    if (value.GetKind() == DataTableValue::kString) return std::string("'") + value.GetString() + "'";
    return N(static_cast<int32_t>(value.GetKind())) + ":" + N(value.AsInt());
}

// fakes: cTSObject (the target and its container, wider than Fake), cITSDataTables, cITSCommonSystem, cITSStringPool
struct SalesInfoWorld {
    struct WideObject {
        void **vtable;
        const char *label;
        void *tables;
        static uint32_t __fastcall AddRef(WideObject *self)
        {
            LogNC(std::string(self->label) + ".AddRef");
            return 2;
        }
        static uint32_t __fastcall Release(WideObject *self)
        {
            LogNC(std::string(self->label) + ".Release");
            return 1;
        }
        static void *__fastcall GetDataTables(WideObject *self)
        {
            LogNC(std::string(self->label) + ".GetDataTables");
            return self->tables;
        }
        static void __fastcall GetNameInto(WideObject *self, void *, cRZString *out, uint32_t flag)
        {
            LogNC(std::string(self->label) + ".GetNameInto('" + out->ToChar() + "'," + N(flag) + ")");
            out->FromChar("a container name that is long enough for a heap buffer");
        }
    };
    void *vtable[310]{};
    Fake tables{"tables"}, pool{"pool"}, common{"common"};
    WideObject target{vtable, "target", nullptr}, container{vtable, "container", nullptr};
    FakeTextEdit nameEdit{"nameEdit"}, descEdit{"descEdit"};
    std::set<std::string> texts;
    int32_t held = 0;
    bool hasTable = false;

    SalesInfoWorld()
    {
        vtable[1] = reinterpret_cast<void *>(&WideObject::AddRef);
        vtable[2] = reinterpret_cast<void *>(&WideObject::Release);
        vtable[299] = reinterpret_cast<void *>(&WideObject::GetNameInto);
        vtable[307] = reinterpret_cast<void *>(&WideObject::GetDataTables);
        target.tables = tables.get();
        AddRefHandlers(tables);
        tables.On(18, 2, [](void *, const uint32_t *a) {
            LogNC("tables.AddTable(" + N(a[0]) + ",'" + reinterpret_cast<const cRZString *>(a[1])->ToChar() + "')");
            return 0u;
        });
        // Junk above the answer's low byte: only al is the bool.
        tables.On(21, 1, [this](void *, const uint32_t *a) {
            LogNC("tables.HasTable(" + N(a[0]) + ")");
            return 0xabcd00u | (hasTable ? 1u : 0u);
        });
        tables.On(27, 3, [](void *, const uint32_t *a) {
            LogNC("tables.SetValue(" + N(a[0]) + "," + ShowValue(*reinterpret_cast<const DataTableValue *>(a[1])) + "," +
                  ShowValue(*reinterpret_cast<const DataTableValue *>(a[2])) + ")");
            return 1u;
        });
        common.On(20, 0, [this](void *, const uint32_t *) { return U(pool.get()); });
        pool.On(6, 1, [this](void *, const uint32_t *a) {
            difftest::NotCounted nc;
            ++held;
            return U(texts.insert(reinterpret_cast<const char *>(a[0])).first->c_str());
        });
        pool.On(7, 1, [this](void *, const uint32_t *) { return static_cast<uint32_t>(--held); });
    }
};

DIFF_TEST(TSWinProcProductCustomizationLiteDialog_CommitCustomization, 0x71a5c7)
{
    Cells cells(ctx);
    ClearAllCells(cells);
    CommonPatches patches;
    SalesInfoWorld world;
    cells.Set(0x10faf64, world.common.get());
    cells.Set(0x10fc59c, world.pool.get()); // the original's cached string pool, with its guard
    cells.Set(0x10fc5a0, 0x80000000u);
    FakeWinMgr winMgr;
    Fake framework("framework");
    AddRefHandlers(framework);
    framework.On(5, 3, [&](void *, const uint32_t *a) {
        const bool known = a[0] == kSvcWinMgr && a[1] == kIidWinMgr;
        WriteOut(a[2], known ? winMgr.get() : nullptr);
        return known ? 1u : 0u;
    });
    cells.Set(kCellFramework, framework.get());
    cells.Set(kCellWinMgr, winMgr.get());
    FakeWindow win("win");

    enum Parts { kTarget = 1, kName = 2, kDescription = 4, kHasTable = 8, kThroughOk = 16 };
    auto run = [&](bool oursSide, int parts, const char *name, const char *description, const char *suffix) {
        gLog.clear();
        world.held = 0;
        world.hasTable = (parts & kHasTable) != 0;
        world.nameEdit.SetValue(name);
        world.descEdit.SetValue(description);
        difftest::AllocationCounter blocks;
        void *dialog = oursSide ? static_cast<void *>(BuildOursCust()) : BuildOrigCust(ctx);
        if (parts & kTarget) WritePtr(dialog, 0x74, &world.target);
        WritePtr(dialog, 0x78, &world.container);
        if (parts & kName) WritePtr(dialog, 0x20, world.nameEdit.get());
        if (parts & kDescription) WritePtr(dialog, 0x24, world.descEdit.get());
        reinterpret_cast<cRZString *>(static_cast<uint8_t *>(dialog) + 0x4c)->FromChar(suffix);
        if (parts & kThroughOk) {
            WritePtr(dialog, 0x18, win.get());
            WriteU8(dialog, 0x0e, 0);
            WindowMessage message{3, 0x287259f6, 0xa6002, 0};
            LogNC("ret=" + B(CallSlot<bool>(dialog, 13, win.get(), &message)) + " state=" + N(ReadU32(dialog, 0x6c)));
        } else if (oursSide) {
            cTSWinProcProductCustomizationLiteDialogAdapters::CommitCustomization(
                static_cast<cTSWinProcProductCustomizationLiteDialog *>(dialog));
        } else {
            ctx.Original<void(__thiscall *)(void *)>(0x71a5c7)(dialog);
        }
        if (oursSide)
            DeleteOursCust(static_cast<cTSWinProcProductCustomizationLiteDialog *>(dialog), 1);
        else
            DeleteOrigCust(ctx, dialog, 1);
        LogNC("strings held " + N(world.held) + ", blocks " + N(static_cast<int32_t>(blocks.Blocks())));
        std::vector<std::string> out;
        for (const auto &s : gLog)
            if (s.rfind("game_new(", 0) != 0 && s.rfind("game_delete(", 0) != 0) out.push_back(s);
        return out;
    };
    const char *longName = "a sculpture name that is too long for the small string buffer";
    for (int parts = 0; parts < 32; ++parts) {
        const std::string what = "cust.commit." + N(parts);
        SameLogs(ctx, what.c_str(), run(false, parts, "Statue", "Made of clay", " (signed)"),
                 run(true, parts, "Statue", "Made of clay", " (signed)"));
        SameLogs(ctx, (what + ".long").c_str(), run(false, parts, longName, "", longName),
                 run(true, parts, longName, "", longName));
    }
    // Without a table and with both edits, all of it is written.
    const auto log = run(true, kTarget | kName | kDescription, "Statue", "Made of clay", " (signed)");
    ctx.cases += 3;
    for (const char *wanted : {"tables.AddTable(1,'Sales Info')", "tables.SetValue(1,1:3,'Statue (signed)')",
                               "tables.SetValue(1,1:4,'Made of clay')"})
        if (std::find(log.begin(), log.end(), wanted) == log.end()) ctx.Fail("not written: %s", wanted);
}

// ============================================================================
// Test 3: cTSWinProcTrackItem full behavior
// ============================================================================

void *BuildOrigTrack(difftest::Context &ctx)
{
    void *buf = ::operator new(cTSWinProcTrackItem::kSize);
    std::memset(buf, 0xaa, cTSWinProcTrackItem::kSize);
    ctx.Original<void *(__thiscall *)(void *)>(kRvaTrackCtor)(buf);
    return buf;
}

DIFF_TEST(TSWinProcTrackItem_All, kRvaTrackGen5)
{
    Cells cells(ctx);
    ClearAllCells(cells);
    CommonPatches patches;
    (void)patches;

    auto filterAlloc = [](const std::vector<std::string> &v) {
        std::vector<std::string> out;
        for (const auto &s : v)
            if (s.rfind("game_new(", 0) != 0 && s.rfind("game_delete(", 0) != 0) out.push_back(s);
        return out;
    };

    // 3a. QueryInterface + simple getters/setters
    {
        void *orig = BuildOrigTrack(ctx);
        auto *ours = new cTSWinProcTrackItem();
        for (uint32_t riid : {1u, 0x22e85d8eu, 0x8cc4766eu, 0x99999999u}) {
            void *pO = nullptr, *pR = nullptr;
            CheckEqBool(ctx, "trk.qi", CallSlot<bool>(orig, 0, riid, &pO), CallSlot<bool>(ours, 0, riid, &pR));
        }
        CheckEqBool(ctx, "trk.qi.nullppv", CallSlot<bool>(orig, 0, 0x8cc4766eu, static_cast<void **>(nullptr)),
                    CallSlot<bool>(ours, 0, 0x8cc4766eu, static_cast<void **>(nullptr)));
        CallSlot<void>(static_cast<uint8_t *>(orig) + 8, 9, 42u);
        CallSlot<void>(static_cast<cITSWinProcTrackItem *>(ours), 9, 42u);
        CheckEq(ctx, "trk.idx", CallSlot<uint32_t>(static_cast<uint8_t *>(orig) + 8, 10),
                CallSlot<uint32_t>(static_cast<cITSWinProcTrackItem *>(ours), 10));
        CheckEq(ctx, "trk.slot", CallSlot<uint32_t>(static_cast<uint8_t *>(orig) + 8, 12),
                CallSlot<uint32_t>(static_cast<cITSWinProcTrackItem *>(ours), 12));
        CheckEqBool(ctx, "trk.sel0", CallSlot<bool>(static_cast<uint8_t *>(orig) + 8, 13),
                    CallSlot<bool>(static_cast<cITSWinProcTrackItem *>(ours), 13));
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaTrackDelDtor)(orig, 1);
        delete ours;
    }

    // 3b. OnGenMessage5 (router creation + attach) & OnGenMessage6
    {
        FakeWindow win("win");
        FakeIcon play("play"), stop("stop");
        FakeButton c1("c1"), c2("c2"), c3("c3"), nm("nm");
        win.children[6] = &play.f;
        win.children[5] = &stop.f;
        win.children[1] = &c1.f;
        win.children[2] = &c2.f;
        win.children[3] = &c3.f;
        win.children[4] = &nm.f;

        auto runGen5 = [&](bool oursSide, void *w) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(new cTSWinProcTrackItem()) : BuildOrigTrack(ctx);
            WindowMessage m{0xa2bf8ad5, 0, 0, 0};
            bool r5 = CallSlot<bool>(o, 6, w, &m);
            bool r6 = CallSlot<bool>(o, 7, w, &m);
            void *winAfter = ReadPtr(o, 0x0c);
            LogNC(std::string("r5=") + B(r5) + " r6=" + B(r6) + " win=" + (winAfter ? "set" : "null"));
            if (oursSide)
                delete static_cast<cTSWinProcTrackItem *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaTrackDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "trk.gen5.null", runGen5(false, nullptr), runGen5(true, nullptr));
        SameLogs(ctx, "trk.gen5.full", runGen5(false, win.get()), runGen5(true, win.get()));
    }

    // 3c. OnCommand (hover enter/exit, button click, unknown)
    {
        FakeIcon play("play"), stop("stop");
        FakeButton enabled("enabled"); // of the row's buttons, which ui_winproc_song_track_item_button presses
        auto runCmd = [&](bool oursSide, uint32_t p1, bool stopVis) {
            gLog.clear();
            stop.win.visible = stopVis;
            void *o = oursSide ? static_cast<void *>(new cTSWinProcTrackItem()) : BuildOrigTrack(ctx);
            WritePtr(o, 0x10, play.get());
            WritePtr(o, 0x14, stop.get());
            WritePtr(o, 0x18, enabled.get());
            WindowMessage m{3, p1, 0x123, 0};
            bool ret = CallSlot<bool>(o, 13, nullptr, &m);
            LogNC("ret=" + B(ret));
            if (oursSide)
                delete static_cast<cTSWinProcTrackItem *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaTrackDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "trk.cmd.enter.hid", runCmd(false, 0x1000, false), runCmd(true, 0x1000, false));
        SameLogs(ctx, "trk.cmd.enter.vis", runCmd(false, 0x1000, true), runCmd(true, 0x1000, true));
        SameLogs(ctx, "trk.cmd.exit.hid", runCmd(false, 0x2000, false), runCmd(true, 0x2000, false));
        SameLogs(ctx, "trk.cmd.exit.vis", runCmd(false, 0x2000, true), runCmd(true, 0x2000, true));
        SameLogs(ctx, "trk.cmd.btn", runCmd(false, 0x287259f6, false), runCmd(true, 0x287259f6, false));
        SameLogs(ctx, "trk.cmd.other", runCmd(false, 0x7777, false), runCmd(true, 0x7777, false));
    }

    // 3d. SetSelected (with category service active/inactive), SetHighlighted, Hide/Show, HideControls, SetTrackInfo
    {
        Fake fw("fw"), music("music"), cat("cat");
        AddRefHandlers(fw);
        AddRefHandlers(music);
        AddRefHandlers(cat);
        bool catActive = false;
        bool musicEnabled = true;
        fw.On(5, 3, [&](void *, const uint32_t *a) {
            if (a[0] == kSvcCat && a[1] == kIidCat) {
                WriteOut(a[2], cat.get());
                LogNC("cat.AddRef");
                return 1u;
            }
            if (a[0] == kSvcMusic && a[1] == kIidMusic) {
                WriteOut(a[2], music.get());
                LogNC("music.AddRef");
                return 1u;
            }
            WriteOut(a[2], nullptr);
            return 0u;
        });
        cat.On(41, 1, [&](void *, const uint32_t *a) {
            LogNC("cat.IsActive(" + N(a[0]) + ")");
            return catActive ? 1u : 0u;
        });
        music.On(18, 4, [&](void *, const uint32_t *a) {
            LogNC("music.IsEnabled(" + Hex(a[0]) + "," + Hex(a[2]) + ")");
            return musicEnabled ? 1u : 0u;
        });
        cells.Set(kCellFramework, fw.get());

        FakeWindow win("win"), bg("bg");
        bg.width = 120;
        bg.height = 24;
        FakeIcon play("play"), stop("stop");
        stop.win.width = 100;
        FakeButton c1("c1"), c2("c2"), c3("c3"), nm("nm");
        win.children[7] = &bg.f;

        auto runSel = [&](bool oursSide, bool sel, bool upd, bool active) {
            gLog.clear();
            catActive = active;
            void *o = oursSide ? static_cast<void *>(new cTSWinProcTrackItem()) : BuildOrigTrack(ctx);
            WritePtr(o, 0x0c, win.get());
            WritePtr(o, 0x10, play.get());
            WritePtr(o, 0x14, stop.get());
            WritePtr(o, 0x18, c1.get());
            WritePtr(o, 0x1c, c2.get());
            WritePtr(o, 0x20, c3.get());
            WritePtr(o, 0x24, nm.get());
            WriteU32(o, 0x50, 77);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 5, sel, upd);
            LogNC("sel=" + B(CallSlot<bool>(static_cast<uint8_t *>(o) + 8, 13)));
            if (oursSide)
                delete static_cast<cTSWinProcTrackItem *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaTrackDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "trk.sel.false", runSel(false, false, false, false), runSel(true, false, false, false));
        SameLogs(ctx, "trk.sel.t.noup", runSel(false, true, false, false), runSel(true, true, false, false));
        SameLogs(ctx, "trk.sel.t.act", runSel(false, true, true, true), runSel(true, true, true, true));
        SameLogs(ctx, "trk.sel.t.inact", runSel(false, true, true, false), runSel(true, true, true, false));

        auto runInfo = [&](bool oursSide, bool hasWin, bool hidePlay, bool enabled) {
            gLog.clear();
            musicEnabled = enabled;
            cTSTrackInfo info;
            info.mName.FromChar("Track One");
            info.mTrackGuid = 0x1122334455667788ULL;
            info.mStationGuid = 0x99aabbccddeeff00ULL;
            info.mCategoryId = 3;
            void *o = oursSide ? static_cast<void *>(new cTSWinProcTrackItem()) : BuildOrigTrack(ctx);
            if (hasWin) WritePtr(o, 0x0c, win.get());
            WritePtr(o, 0x10, play.get());
            WritePtr(o, 0x14, stop.get());
            WritePtr(o, 0x18, c1.get());
            WritePtr(o, 0x1c, c2.get());
            WritePtr(o, 0x20, c3.get());
            WritePtr(o, 0x24, nm.get());
            bool ret = CallSlot<bool>(static_cast<uint8_t *>(o) + 8, 7, &info, 9u, hidePlay);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 6, enabled);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 3);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 4);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 11);
            LogNC("ret=" + B(ret) + " idx=" + N(ReadU32(o, 0x8c)) + " slot=" + N(ReadU32(o, 0x90)) +
                  " en=" + N(ReadU8(o, 0x88)));
            if (oursSide)
                delete static_cast<cTSWinProcTrackItem *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaTrackDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "trk.info.nullWin", runInfo(false, false, false, true), runInfo(true, false, false, true));
        SameLogs(ctx, "trk.info.hidePlay", runInfo(false, true, true, true), runInfo(true, true, true, true));
        SameLogs(ctx, "trk.info.en1", runInfo(false, true, false, true), runInfo(true, true, false, true));
        SameLogs(ctx, "trk.info.en0", runInfo(false, true, false, false), runInfo(true, true, false, false));
    }
}

// ============================================================================
// Test 4: cTSWinProcAlbumBlogBinThumbnail full behavior
// ============================================================================

void *BuildOrigBlog(difftest::Context &ctx)
{
    void *buf = ::operator new(cTSWinProcAlbumBlogBinThumbnail::kSize);
    std::memset(buf, 0xaa, cTSWinProcAlbumBlogBinThumbnail::kSize);
    ctx.Original<void *(__thiscall *)(void *)>(kRvaBlogCtor)(buf);
    return buf;
}

DIFF_TEST(TSWinProcAlbumBlogBinThumbnail_All, kRvaBlogMsg)
{
    Cells cells(ctx);
    ClearAllCells(cells);
    CommonPatches patches;
    (void)patches;

    FakeWinMgr wm;
    FakeResMgr resMgr;
    resMgr.Put(0xa9, 0x22, "DefaultCaption");
    cells.Set(kCellWinMgr, wm.get());
    cells.Set(kCellResMgr, resMgr.get());

    auto filterAlloc = [](const std::vector<std::string> &v) {
        std::vector<std::string> out;
        for (const auto &s : v)
            if (s.rfind("game_new(", 0) != 0 && s.rfind("game_delete(", 0) != 0) out.push_back(s);
        return out;
    };

    // 4a. QueryInterface + accessors + Hide/Show/SetSelected/SetAlbumEntry
    {
        FakeWindow win("win"), parent("parent");
        win.parent = &parent.f;
        parent.winMgr = &wm.f;
        FakeIcon hi("hi");
        FakeButton btn("btn");
        FakeTextEdit edit("edit");
        Fake entry("entry");
        AddRefHandlers(entry);

        void *orig = BuildOrigBlog(ctx);
        auto *ours = new cTSWinProcAlbumBlogBinThumbnail();
        for (uint32_t riid : {1u, 0x22e85d8eu, 0xedee471bu, 0x12345678u}) {
            void *pO = nullptr, *pR = nullptr;
            CheckEqBool(ctx, "blog.qi", CallSlot<bool>(orig, 0, riid, &pO), CallSlot<bool>(ours, 0, riid, &pR));
        }
        auto runOps = [&](bool oursSide) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(new cTSWinProcAlbumBlogBinThumbnail()) : BuildOrigBlog(ctx);
            WritePtr(o, 0x0c, win.get());
            WritePtr(o, 0x1c, btn.get());
            WritePtr(o, 0x20, edit.get());
            WritePtr(o, 0x24, hi.get());
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 7, 11u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 9, 22u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 3);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 4);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 5, true);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 5, false);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 11, entry.get());
            LogNC("a=" + N(CallSlot<uint32_t>(static_cast<uint8_t *>(o) + 8, 8)) +
                  " s=" + N(CallSlot<uint32_t>(static_cast<uint8_t *>(o) + 8, 10)));
            if (oursSide)
                delete static_cast<cTSWinProcAlbumBlogBinThumbnail *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaBlogDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "blog.ops", runOps(false), runOps(true));
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaBlogDelDtor)(orig, 1);
        delete ours;
    }

    // 4b. OnGenMessage5 / OnGenMessage6 / OnCommand
    {
        FakeWindow win("win"), parent("parent");
        win.parent = &parent.f;
        parent.winMgr = &wm.f;
        FakeIcon thumb("thumb"), hi("hi");
        FakeButton btn("btn");
        FakeTextEdit edit("edit");
        Fake entry("entry");
        AddRefHandlers(entry);
        win.children[0x2dee4991] = &thumb.f;
        win.children[0x4dee49be] = &edit.f;
        win.children[0x4dee49b3] = &btn.f;
        win.children[0x0dee5360] = &hi.f;

        auto runGen = [&](bool oursSide) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(new cTSWinProcAlbumBlogBinThumbnail()) : BuildOrigBlog(ctx);
            WindowMessage m{0xa2bf8ad5, 0, 0, 0};
            CallSlot<bool>(o, 6, win.get(), &m);
            WritePtr(o, 0x2c, entry.get());
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 7, 5u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 9, 7u);
            WindowMessage cmd1{3, 0x287259f6, 0x4dee49b3, 0};
            WindowMessage cmd2{3, 0x287259f6, 0x9999, 0};
            WindowMessage cmd3{3, 0x1111, 0x4dee49b3, 0};
            LogNC("c1=" + B(CallSlot<bool>(o, 13, win.get(), &cmd1)) +
                  " c2=" + B(CallSlot<bool>(o, 13, win.get(), &cmd2)) +
                  " c3=" + B(CallSlot<bool>(o, 13, win.get(), &cmd3)));
            CallSlot<bool>(o, 7, win.get(), &m);
            LogNC("entryAfter=" + B(ReadPtr(o, 0x2c) != nullptr));
            if (oursSide)
                delete static_cast<cTSWinProcAlbumBlogBinThumbnail *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaBlogDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "blog.genCmd", runGen(false), runGen(true));
    }

    // 4c. DoWinProcMessage (submit, focus lost, focus gain selected/unselected, fallback)
    {
        FakeWindow win("win"), parent("parent");
        win.parent = &parent.f;
        parent.winMgr = &wm.f;
        FakeTextEdit edit("edit");
        Fake entry("entry");
        AddRefHandlers(entry);
        entry.On(15, 1, [](void *, const uint32_t *a) {
            LogNC("entry.SetCaption(" + std::string(reinterpret_cast<const char *>(a[0])) + ")");
            return 0u;
        });

        auto runMsg = [&](bool oursSide, uint32_t id, bool matchEdit, bool sel, const char *txt) {
            gLog.clear();
            edit.SetValue(txt);
            void *o = oursSide ? static_cast<void *>(new cTSWinProcAlbumBlogBinThumbnail()) : BuildOrigBlog(ctx);
            WritePtr(o, 0x0c, win.get());
            WritePtr(o, 0x20, edit.get());
            WriteU8(o, 0x28, sel ? 1 : 0);
            WritePtr(o, 0x2c, entry.get());
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 7, 3u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 9, 4u);
            WindowMessage m{id, matchEdit ? U(edit.get()) : 0x1111u, 0, 0};
            bool ret = CallSlot<bool>(o, 3, win.get(), &m);
            LogNC("ret=" + B(ret));
            if (oursSide)
                delete static_cast<cTSWinProcAlbumBlogBinThumbnail *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaBlogDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "blog.submit.txt", runMsg(false, 0x9b1552d8, true, true, "MyBlog"),
                 runMsg(true, 0x9b1552d8, true, true, "MyBlog"));
        SameLogs(ctx, "blog.submit.empty", runMsg(false, 0x9b1552d8, true, true, ""),
                 runMsg(true, 0x9b1552d8, true, true, ""));
        SameLogs(ctx, "blog.submit.other", runMsg(false, 0x9b1552d8, false, true, "MyBlog"),
                 runMsg(true, 0x9b1552d8, false, true, "MyBlog"));
        SameLogs(ctx, "blog.lost.empty", runMsg(false, 0x9b1552d9, true, true, ""),
                 runMsg(true, 0x9b1552d9, true, true, ""));
        SameLogs(ctx, "blog.lost.txt", runMsg(false, 0x9b1552d9, true, true, "Keep"),
                 runMsg(true, 0x9b1552d9, true, true, "Keep"));
        SameLogs(ctx, "blog.gain.unsel", runMsg(false, 0x9b1552da, true, false, "Keep"),
                 runMsg(true, 0x9b1552da, true, false, "Keep"));
        SameLogs(ctx, "blog.gain.sel.def", runMsg(false, 0x9b1552da, true, true, "DefaultCaption"),
                 runMsg(true, 0x9b1552da, true, true, "DefaultCaption"));
        SameLogs(ctx, "blog.gain.sel.custom", runMsg(false, 0x9b1552da, true, true, "Custom"),
                 runMsg(true, 0x9b1552da, true, true, "Custom"));
        SameLogs(ctx, "blog.msg.other", runMsg(false, 0x123456, true, true, "X"),
                 runMsg(true, 0x123456, true, true, "X"));
    }
}

// ============================================================================
// Test 5: cTSWinProcAlbumShotsThumbnail full behavior
// ============================================================================

void *BuildOrigShots(difftest::Context &ctx)
{
    void *buf = ::operator new(cTSWinProcAlbumShotsThumbnail::kSize);
    std::memset(buf, 0xaa, cTSWinProcAlbumShotsThumbnail::kSize);
    ctx.Original<void *(__thiscall *)(void *)>(kRvaShotsCtor)(buf);
    return buf;
}

DIFF_TEST(TSWinProcAlbumShotsThumbnail_All, kRvaShotsGen5)
{
    Cells cells(ctx);
    ClearAllCells(cells);
    CommonPatches patches;
    (void)patches;

    FakeWinMgr wm;
    FakeResMgr resMgr;
    resMgr.Put(0xa9, 0x22, "DefaultCaption");
    cells.Set(kCellWinMgr, wm.get());
    cells.Set(kCellResMgr, resMgr.get());

    auto filterAlloc = [](const std::vector<std::string> &v) {
        std::vector<std::string> out;
        for (const auto &s : v)
            if (s.rfind("game_new(", 0) != 0 && s.rfind("game_delete(", 0) != 0) out.push_back(s);
        return out;
    };

    // 5a. QueryInterface + Hide/Show/SetSelected/SetAlbumEntry + accessors
    {
        FakeWindow win("win"), parent("parent");
        win.parent = &parent.f;
        parent.winMgr = &wm.f;
        FakeIcon thumb("thumb");
        FakeButton btn("btn");
        Fake entry("entry");
        AddRefHandlers(entry);

        void *orig = BuildOrigShots(ctx);
        auto *ours = new cTSWinProcAlbumShotsThumbnail();
        for (uint32_t riid : {1u, 0x22e85d8eu, 0x2debcbacu, 0x12345678u}) {
            void *pO = nullptr, *pR = nullptr;
            CheckEqBool(ctx, "shots.qi", CallSlot<bool>(orig, 0, riid, &pO), CallSlot<bool>(ours, 0, riid, &pR));
        }
        auto runOps = [&](bool oursSide) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(new cTSWinProcAlbumShotsThumbnail()) : BuildOrigShots(ctx);
            WritePtr(o, 0x0c, win.get());
            WritePtr(o, 0x14, thumb.get());
            WritePtr(o, 0x18, btn.get());
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 7, 13u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 9, 17u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 3);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 4);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 5, true);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 5, false);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 11, entry.get());
            LogNC("sh=" + N(CallSlot<uint32_t>(static_cast<uint8_t *>(o) + 8, 8)) +
                  " al=" + N(CallSlot<uint32_t>(static_cast<uint8_t *>(o) + 8, 10)));
            if (oursSide)
                delete static_cast<cTSWinProcAlbumShotsThumbnail *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaShotsDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "shots.ops", runOps(false), runOps(true));
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaShotsDelDtor)(orig, 1);
        delete ours;
    }

    // 5b. OnGenMessage5 / OnGenMessage6 (badges retained!) / OnCommand
    {
        FakeWindow win("win"), parent("parent");
        win.parent = &parent.f;
        parent.winMgr = &wm.f;
        FakeIcon thumb("thumb"), b1("b1"), b2("b2"), b3("b3"), host("host");
        Fake snap("snap");
        AddRefHandlers(snap);
        host.snapshot = &snap;
        FakeButton btn("btn");
        win.children[1] = &thumb.f;
        win.children[2] = &b1.f;
        win.children[3] = &b2.f;
        win.children[4] = &b3.f;
        win.children[0x4c916d2b] = &btn.f;
        win.children[0x2c8006cc] = &host.f;

        auto runGen = [&](bool oursSide) {
            gLog.clear();
            void *o = oursSide ? static_cast<void *>(new cTSWinProcAlbumShotsThumbnail()) : BuildOrigShots(ctx);
            WindowMessage m{0xa2bf8ad5, 0, 0, 0};
            CallSlot<bool>(o, 6, win.get(), &m);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 7, 8u);
            CallSlot<void>(static_cast<uint8_t *>(o) + 8, 9, 9u);
            WindowMessage cmd1{3, 0x287259f6, 0x4c916d2b, 0};
            WindowMessage cmd2{3, 0x287259f6, 0x9999, 0};
            WindowMessage cmd3{3, 0x1111, 0x4c916d2b, 0};
            LogNC("c1=" + B(CallSlot<bool>(o, 13, win.get(), &cmd1)) +
                  " c2=" + B(CallSlot<bool>(o, 13, win.get(), &cmd2)) +
                  " c3=" + B(CallSlot<bool>(o, 13, win.get(), &cmd3)));
            CallSlot<bool>(o, 7, win.get(), &m);
            LogNC("b1=" + B(ReadPtr(o, 0x20) != nullptr) + " b2=" + B(ReadPtr(o, 0x24) != nullptr) +
                  " b3=" + B(ReadPtr(o, 0x28) != nullptr) + " bmp=" + B(ReadPtr(o, 0x1c) != nullptr));
            if (oursSide)
                delete static_cast<cTSWinProcAlbumShotsThumbnail *>(o);
            else
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaShotsDelDtor)(o, 1);
            return filterAlloc(gLog);
        };
        SameLogs(ctx, "shots.genCmd", runGen(false), runGen(true));
    }
}

} // namespace u10b_test
