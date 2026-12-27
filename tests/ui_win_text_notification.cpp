// Differential tests for cTSWinTextNotification (src/ui/cTSWinTextNotification.h) and ui_text::MeasureCharsFittingLines
// (0x6c76d9).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "rz/cRZString.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cTSWinTextNotification.h"
#include "ui_world_fx.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

constexpr uint32_t kCellUIDefaults = 0x10f51b0;
constexpr uint32_t kCellWinMgrCache = 0x10f51ac;
constexpr uint32_t kRvaLoadUIScript = 0xb41b50;
constexpr uint32_t kRvaThumbnailCtor = 0x75e6d8;

constexpr uint32_t kTextNotifSize = cTSWinTextNotification::kSize;
constexpr uint32_t kFaceOffset = cTSWinTextNotification::kTextFaceOffset;

const vtpair::Entry kTextNotifVtPairs[] = {
    {"cTSWinTextNotification", cTSWinTextNotification::kOriginalVTable, &cTSWinTextNotification::OwnVTable},
    {"cTSWinTextNotification_notif", cTSWinTextNotification::kOriginalNotifVTable, &cTSWinTextNotification::OwnNotifVTable},
    {"cTSWinTextNotification_text", cTSWinTextNotification::kOriginalTextVTable, &cTSWinTextNotification::OwnTextVTable},
};
REGISTER_VT_PAIRS(kTextNotifVtPairs);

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

// 8-arg fake for cTSTreeSim::CallTree (slot 15, ret 0x20; cfx::Fake only supports arities 0..5).
struct SimFake {
    void *vt[20]{};
    void **vptr = nullptr;
    uint32_t retVal = 1u;
    bool detailed = true;
    static SimFake *&Current()
    {
        static SimFake *p = nullptr;
        return p;
    }
    static uint32_t __fastcall CallTree(void *, void *, uint32_t, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                                        const uint16_t *args, uint32_t a6, uint32_t a7)
    {
        auto *self = Current();
        if (self->detailed) {
            Log("sim.CallTree(" + std::to_string(a1) + "," + Hex(a2) + "," + Hex(a3) + "," + std::to_string(a4) + "," +
                std::to_string(args[0] | args[1] | args[2] | args[3]) + "," + std::to_string(a6) + "," +
                std::to_string(a7) + ")");
        } else {
            Log("sim.CallTree");
        }
        return self->retVal;
    }
    SimFake()
    {
        vt[15] = reinterpret_cast<void *>(&CallTree);
        vptr = vt;
    }
    void *get() { return &vptr; }
};

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

struct LoadUIScriptMock {
    bool result = true;
    void *outSet = nullptr;
    uint32_t lastInstance = 0;
    uint32_t lastArg = 0;
    uint32_t lastScreenSized = 0;
    std::string logTag;
};
LoadUIScriptMock *gLoadScript = nullptr;

bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *winProc,
                               cIGZScriptableControlSet **out, bool screenSized)
{
    Log("LoadUIScript(" + Hex(instance) + "," + std::to_string(winProc != nullptr) + "," +
        std::to_string(screenSized ? 1 : 0) + ")");
    if (gLoadScript) {
        gLoadScript->lastInstance = instance;
        gLoadScript->lastArg = U(scriptArg);
        gLoadScript->lastScreenSized = screenSized ? 1u : 0u;
        if (out && gLoadScript->result) *out = static_cast<cIGZScriptableControlSet *>(gLoadScript->outSet);
        return gLoadScript->result;
    }
    return false;
}

struct ThumbFakeObj {
    void **vt;
    uint32_t tag;
};

struct ThumbCtorMock {
    uint32_t nextTag = 0;
    bool returnNull = false;

    static std::string Label(void *face)
    {
        auto *o = static_cast<ThumbFakeObj *>(face);
        return (o->tag == 0) ? "tProcA" : "tProcB";
    }
    static uint32_t __fastcall AddRef(void *face, void *)
    {
        Log(Label(face) + ".AddRef");
        return 2u;
    }
    static uint32_t __fastcall Release(void *face, void *)
    {
        Log(Label(face) + ".Release");
        return 1u;
    }
    static uint32_t __fastcall AttachToChild(void *face, void *, void *parent, uint32_t childId)
    {
        auto *w = reinterpret_cast<cc_test::cfx::Obj *>(parent);
        Log(Label(face) + ".AttachToChild(" + (w ? w->label : "null") + "," + Hex(childId) + ")");
        return 1u;
    }
    static void **Table()
    {
        static void *vt[12]{};
        static bool init = false;
        if (!init) {
            vt[1] = reinterpret_cast<void *>(&AddRef);
            vt[2] = reinterpret_cast<void *>(&Release);
            vt[4] = reinterpret_cast<void *>(&AttachToChild);
            init = true;
        }
        return vt;
    }
};
ThumbCtorMock *gThumbMock = nullptr;

void *__fastcall StandThumbCtor(void *mem, void *)
{
    Log("ThumbCtor");
    if (!gThumbMock || gThumbMock->returnNull) return nullptr;
    return new (mem) cTSWinProcThumbnail();
}

// Helper to configure a Fake as a simple window with geometry and visibility.
struct WinState {
    int32_t left = 0, top = 0, right = 100, bottom = 50;
    bool visible = true;
    cRZString caption;
    std::vector<std::pair<uint32_t, Fake *>> children;
    std::vector<std::pair<uint32_t, Fake *>> recursiveChildren;
    struct IfaceEntry {
        uint32_t id;
        uint32_t iid;
        Fake *target;
    };
    std::vector<IfaceEntry> childIfaces;
    std::vector<Fake *> visitChildren;
};

void AttachWin(Fake &f, WinState &s)
{
    uiworld::CountRefs(f);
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
    f.On(uiworld::slot::kWinSetSize, 2, [&f, &s](void *, const uint32_t *a) {
        int32_t w = static_cast<int32_t>(a[0]), h = static_cast<int32_t>(a[1]);
        Log(f.obj.label + ".SetSize(" + std::to_string(w) + "," + std::to_string(h) + ")");
        s.right = s.left + w;
        s.bottom = s.top + h;
        return 0u;
    });
    f.On(uiworld::slot::kWinSetAreaRect, 1, [&f, &s](void *, const uint32_t *a) {
        const auto *r = reinterpret_cast<const int32_t *>(a[0]);
        Log(f.obj.label + ".SetAreaRect(" + std::to_string(r[0]) + "," + std::to_string(r[1]) + "," +
            std::to_string(r[2]) + "," + std::to_string(r[3]) + ")");
        s.left = r[0];
        s.top = r[1];
        s.right = r[2];
        s.bottom = r[3];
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
    f.On(uiworld::slot::kWinMoveBy, 2, [&f, &s](void *, const uint32_t *a) {
        int32_t dx = static_cast<int32_t>(a[0]), dy = static_cast<int32_t>(a[1]);
        Log(f.obj.label + ".MoveBy(" + std::to_string(dx) + "," + std::to_string(dy) + ")");
        s.left += dx;
        s.right += dx;
        s.top += dy;
        s.bottom += dy;
        return 0u;
    });
    f.On(uiworld::slot::kWinIsFlagSet, 1, [&s](void *, const uint32_t *a) {
        return (a[0] == 1u && s.visible) ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinSetFlag, 2, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".SetFlag(" + Hex(a[0]) + "," + std::to_string(a[1]) + ")");
        if (a[0] == 1u) s.visible = (a[1] & 0xffu) != 0;
        return 0u;
    });
    f.On(uiworld::slot::kWinSetVisible, 1, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".SetVisible(" + std::to_string(a[0]) + ")");
        s.visible = (a[0] & 0xffu) != 0;
        return 0u;
    });
    f.On(uiworld::slot::kWinHide, 0, [&f, &s](void *, const uint32_t *) {
        Log(f.obj.label + ".Hide");
        s.visible = false;
        return 0u;
    });
    f.On(uiworld::slot::kWinIsVisible, 0, [&s](void *, const uint32_t *) { return s.visible ? 1u : 0u; });
    f.On(uiworld::slot::kWinGetCaption, 0, [&s](void *, const uint32_t *) { return U(s.caption.AsInterface()); });
    f.On(90, 1, [&f, &s](void *, const uint32_t *a) {
        auto *str = reinterpret_cast<const cIGZString *>(a[0]);
        Log(f.obj.label + ".SetCaption(" + std::string(str ? str->ToChar() : "<null>") + ")");
        if (str) s.caption = *str;
        return 1u;
    });
    f.On(uiworld::slot::kWinDestroyWindow, 1, [&f](void *, const uint32_t *a) {
        auto *target = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
        Log(f.obj.label + ".DestroyWindow(" + (target ? target->label : "null") + ")");
        return 1u;
    });
    f.On(uiworld::slot::kWinGetDirectChildById, 1, [&s](void *, const uint32_t *a) {
        for (const auto &p : s.children)
            if (p.first == a[0]) return U(p.second ? p.second->get() : nullptr);
        return 0u;
    });
    f.On(uiworld::slot::kWinGetChildById, 1, [&s](void *, const uint32_t *a) {
        for (const auto &p : s.recursiveChildren)
            if (p.first == a[0]) return U(p.second ? p.second->get() : nullptr);
        for (const auto &p : s.children)
            if (p.first == a[0]) return U(p.second ? p.second->get() : nullptr);
        return 0u;
    });
    f.On(uiworld::slot::kWinGetChildInterfaceDirect, 3, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".GetChildInterface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        void *out = nullptr;
        bool ok = false;
        for (const auto &e : s.childIfaces) {
            if (e.id == a[0] && e.iid == a[1] && e.target) {
                out = e.target->get();
                ok = true;
                break;
            }
        }
        std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof(out));
        return ok ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinGetChildInterface, 3, [&f, &s](void *, const uint32_t *a) {
        Log(f.obj.label + ".GetChildInterfaceRecursive(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        void *out = nullptr;
        bool ok = false;
        for (const auto &e : s.childIfaces) {
            if (e.id == a[0] && e.iid == a[1] && e.target) {
                out = e.target->get();
                static_cast<cIGZUnknown *>(out)->AddRef();
                ok = true;
                break;
            }
        }
        std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof(out));
        return ok ? 1u : 0u;
    });
    f.On(uiworld::slot::kWinVisitChildren, 3, [&s](void *, const uint32_t *a) {
        using VisitFn = bool(__cdecl *)(void *, uint32_t, void *, void *);
        auto fn = reinterpret_cast<VisitFn>(a[1]);
        void *ctx = reinterpret_cast<void *>(a[2]);
        for (Fake *child : s.visitChildren) {
            if (!fn(nullptr, a[0], child->get(), ctx)) break;
        }
        return 1u;
    });
}

void AttachBtnFace(Fake &btnFace, Fake &btnWin)
{
    uiworld::CountRefs(btnFace);
    btnFace.On(3, 0, [&btnWin](void *, const uint32_t *) { return U(btnWin.get()); });
    btnFace.On(35, 1, [&btnFace](void *, const uint32_t *a) {
        auto *str = reinterpret_cast<const cIGZString *>(a[0]);
        Log(btnFace.obj.label + ".SetTooltip(" + std::string(str ? str->ToChar() : "<null>") + ")");
        return 1u;
    });
}

void AttachTextFace(Fake &textFace, Fake &textWin, uint32_t fontId, int8_t mx, int8_t my)
{
    uiworld::CountRefs(textFace);
    textFace.On(3, 0, [&textWin](void *, const uint32_t *) { return U(textWin.get()); });
    textFace.On(4, 1, [&textFace](void *, const uint32_t *a) {
        auto *str = reinterpret_cast<const cIGZString *>(a[0]);
        Log(textFace.obj.label + ".SetCaption(" + std::string(str ? str->ToChar() : "<null>") + ")");
        return 1u;
    });
    textFace.On(20, 1, [fontId](void *, const uint32_t *a) {
        *reinterpret_cast<uint32_t *>(a[0]) = fontId;
        return 1u;
    });
    textFace.On(24, 2, [mx, my](void *, const uint32_t *a) {
        *reinterpret_cast<int8_t *>(a[0]) = mx;
        *reinterpret_cast<int8_t *>(a[1]) = my;
        return 1u;
    });
}

} // namespace

// -----------------------------------------------------------------------------
// 1. Shared helper 0x6c76d9 (ui_text::MeasureCharsFittingLines)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinTextNotification_MeasureCharsFittingLines, 0x6c76d9)
{
    using OrigFn = int32_t(__cdecl *)(cIGZFont *, const cIGZString *, int32_t, int32_t);
    auto orig = ctx.Original<OrigFn>(0x6c76d9);

    const char *textBuf = "Hello world, this is a multi-line wrapping test string!";
    cRZString text(textBuf);

    struct Case {
        int32_t width;
        int32_t maxLines;
        std::vector<uint32_t> breaks;
    };
    const std::vector<Case> cases = {
        {100, -2, {10}},
        {100, 0, {10}},
        {100, 3, {0}},
        {120, 1, {12, 10}},
        {80, 3, {6, 5, 7, 9}},
        {60, 5, {8, 4, 0, 10}},
        {200, 4, {10, 10, 10, 25}},
    };

    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &tc = cases[ci];
        auto run = [&](bool ours) {
            gLog.clear();
            Fake font{"font"};
            size_t callIdx = 0;
            font.On(41, 5, [&](void *, const uint32_t *a) {
                const char *ptr = reinterpret_cast<const char *>(a[0]);
                const ptrdiff_t offset = ptr - text.ToChar();
                Log("BreakLine(off=" + std::to_string(offset) + ",rem=" + std::to_string(a[1]) +
                    ",w=" + std::to_string(static_cast<int32_t>(a[2])) + ",out=" + Hex(a[3]) +
                    ",mode=" + std::to_string(a[4]) + ")");
                uint32_t res = (callIdx < tc.breaks.size()) ? tc.breaks[callIdx] : 0u;
                ++callIdx;
                return res;
            });
            auto *f = reinterpret_cast<cIGZFont *>(font.get());
            int32_t r = ours ? ui_text::MeasureCharsFittingLines(f, text.AsInterface(), tc.width, tc.maxLines)
                             : orig(f, text.AsInterface(), tc.width, tc.maxLines);
            return std::make_pair(r, gLog);
        };
        auto [rOrig, logOrig] = run(false);
        auto [rOurs, logOurs] = run(true);
        CheckEq(ctx, rOrig, rOurs, ("ret case " + std::to_string(ci)).c_str());
        Check(ctx, logOrig == logOurs, ("log case " + std::to_string(ci)).c_str());
    }
}

// -----------------------------------------------------------------------------
// 2. Populated 4-way cross-side ctor / dtor / Create / DeletingDestruct
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinTextNotification_CrossSidePopulated, 0x6c72e8)
{
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);
    cells.Set(uiworld::kCellFramework, 0u);

    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using CreateFn = cITSWinTextNotification *(__cdecl *)();
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(0x6c72e8);
    auto origDtor = ctx.Original<DtorFn>(0x6c7393);
    auto origCreate = ctx.Original<CreateFn>(0x6c7633);
    auto origDelDtor = ctx.Original<DelDtorFn>(0x6c7530);
    auto ourCtor = reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&cTSWinTextNotification_Constructor));
    auto ourDtor = reinterpret_cast<DtorFn>(const_cast<uint8_t *>(&cTSWinTextNotification_Destructor));

    // Warm any first-call allocations.
    {
        auto *warm = new cTSWinTextNotification();
        delete warm;
    }

    // 4-way populated lifecycle with all 16 RZUnknownSlots filled.
    std::vector<std::string> baselineLog;
    for (int ctorOurs = 0; ctorOurs <= 1; ++ctorOurs) {
        for (int dtorOurs = 0; dtorOurs <= 1; ++dtorOurs) {
            std::array<Fake, 16> slotFakes = {
                Fake{"s00"}, Fake{"s01"}, Fake{"s02"}, Fake{"s03"},
                Fake{"s04"}, Fake{"s05"}, Fake{"s06"}, Fake{"s07"},
                Fake{"s08"}, Fake{"s09"}, Fake{"s10"}, Fake{"s11"},
                Fake{"s12"}, Fake{"s13"}, Fake{"s14"}, Fake{"s15"},
            };
            for (auto &f : slotFakes) uiworld::CountRefs(f);

            gLog.clear();
            gLog.reserve(128);
            difftest::AllocationCounter allocs;
            {
                void *buf = ::operator new(kTextNotifSize);
                // DEVIATION(init): 0x6c72e8 leaves +0x150..+0x18e unwritten; zero buffer before construction.
                std::memset(buf, 0, kTextNotifSize);
                if (ctorOurs) ourCtor(buf);
                else origCtor(buf);

                // Verify all 16 slots are null right after construction.
                auto *slots = reinterpret_cast<RZUnknownSlot *>(static_cast<uint8_t *>(buf) + 0x190);
                for (int i = 0; i < 16; ++i) {
                    Check(ctx, slots[i].mObject == nullptr, "slot null after ctor");
                    slots[i].mObject = slotFakes[i].get();
                }

                if (dtorOurs) ourDtor(buf);
                else origDtor(buf);
                ::operator delete(buf);
            }
            allocs.Stop();
            CheckEq(ctx, allocs.Blocks(), 0, "4-way populated net blocks == 0");
            if (ctorOurs == 0 && dtorOurs == 0) baselineLog = gLog;
            else Check(ctx, gLog == baselineLog, "4-way populated Release order matches");
        }
    }

    // Create (0x6c7633) and DeletingDestruct (0x6c7530, flags=0 and flags=1).
    {
        difftest::AllocationCounter delAllocs;
        auto *oFace = origCreate();
        auto *nFace = cTSWinTextNotification::Create();
        Check(ctx, oFace != nullptr && nFace != nullptr, "Create non-null");
        auto *oObj = reinterpret_cast<uint8_t *>(oFace) - kFaceOffset;
        auto *nObj = reinterpret_cast<uint8_t *>(nFace) - kFaceOffset;
        origDelDtor(oObj, 1u);
        cTSWinTextNotificationAdapters::DeletingDestruct(nObj, nullptr, 1u);
        delAllocs.Stop();
        CheckEq(ctx, delAllocs.Blocks(), 0, "Create + DeletingDestruct(1) frees block");
    }
    {
        // flags=0: runs dtor without freeing.
        Fake s0{"f0"}, s15{"f15"};
        auto r0 = uiworld::CountRefs(s0);
        auto r15 = uiworld::CountRefs(s15);
        auto runDel0 = [&](bool ours) {
            r0->Reset();
            r15->Reset();
            gLog.clear();
            void *buf = ::operator new(kTextNotifSize);
            std::memset(buf, 0, kTextNotifSize);
            if (ours) ourCtor(buf);
            else origCtor(buf);
            auto *slots = reinterpret_cast<RZUnknownSlot *>(static_cast<uint8_t *>(buf) + 0x190);
            slots[0].mObject = s0.get();
            slots[15].mObject = s15.get();
            void *ret = ours ? cTSWinTextNotificationAdapters::DeletingDestruct(buf, nullptr, 0u)
                             : origDelDtor(buf, 0u);
            Check(ctx, ret == buf, "DeletingDestruct(0) returns self");
            ::operator delete(buf);
            return gLog;
        };
        Check(ctx, runDel0(false) == runDel0(true), "DeletingDestruct(0) log");
    }
}

// -----------------------------------------------------------------------------
// 3. QueryInterface, Teardown, AsNotification, GetText, OnMouseDown, OnCommand,
//    FocusObject, TriggerActionTree, ConfigureThumbnail
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinTextNotification_SlotsAndHelpers, 0x6c7ce8)
{
    uiworld::World world(ctx);
    world.haveWinMgr = false;
    world.cells.Set(kCellWinMgrCache, 0u);

    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    using TeardownFn = bool(__thiscall *)(void *);
    using MouseFn = bool(__thiscall *)(void *, int32_t, int32_t, uint32_t);
    using CmdFn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    using AsNotifFn = cITSWinNotification *(__thiscall *)(void *);
    using GetTextFn = void(__thiscall *)(void *, cIGZString *);
    using FocusFn = void(__thiscall *)(void *);
    using TriggerFn = bool(__thiscall *)(void *);
    using ConfigThumbFn = bool(__thiscall *)(void *, cITSWinProcThumbnail *, cIGZWinBtn *, void *,
                                             cITSObjectSelector *, uint32_t);

    auto origQI = ctx.Original<QIFn>(0x6c7ce8);
    auto origTeardown = ctx.Original<TeardownFn>(0x6c8654);
    auto origMouse = ctx.Original<MouseFn>(0x6c76ca);
    auto origCmd = ctx.Original<CmdFn>(0x6c767c);
    auto origAsNotif = ctx.Original<AsNotifFn>(0x6c755d);
    auto origGetText = ctx.Original<GetTextFn>(0x6c772b);
    auto origFocus = ctx.Original<FocusFn>(0x6c756c);
    auto origTrigger = ctx.Original<TriggerFn>(0x7ad0fa);
    auto origConfigThumb = ctx.Original<ConfigThumbFn>(0x6c8556);

    // QueryInterface (0x6c7ce8) and its face adjustor thunks (0x6c7d33 at +0xf8, 0x6c7d28 at +0x14c)
    auto origQINotifThunk = ctx.Original<QIFn>(0x6c7d33);
    auto origQITextThunk = ctx.Original<QIFn>(0x6c7d28);
    for (uint32_t iid : {cITSWinTextNotification::kIid, cITSWinNotification::kIid, 0x00000001u, 0xdeadbeefu}) {
        for (int nullOut = 0; nullOut <= 1; ++nullOut) {
            cTSWinTextNotification a, b;
            void *pA = reinterpret_cast<void *>(0x1111u), *pB = reinterpret_cast<void *>(0x1111u);
            bool rA = origQI(&a, iid, nullOut ? nullptr : &pA);
            bool rB = cTSWinTextNotificationAdapters::QueryInterface(&b, nullptr, iid, nullOut ? nullptr : &pB);
            CheckEq(ctx, rA, rB, "QI return");
            if (!nullOut && rA) {
                ptrdiff_t offA = static_cast<uint8_t *>(pA) - reinterpret_cast<uint8_t *>(&a);
                ptrdiff_t offB = static_cast<uint8_t *>(pB) - reinterpret_cast<uint8_t *>(&b);
                CheckEq(ctx, offA, offB, "QI face offset");
                CheckEq(ctx, a.mRefCount, b.mRefCount, "QI refcount");
                a.mRefCount = 0;
                b.mRefCount = 0;
            }
            if (!nullOut) {
                void *tA = nullptr, *tB = nullptr;
                bool trA = origQINotifThunk(reinterpret_cast<uint8_t *>(&a) + 0xf8, iid, &tA);
                bool trB = static_cast<cITSWinNotification *>(&b)->QueryInterface(iid, &tB);
                CheckEq(ctx, trA, trB, "QI notif thunk return");
                if (trA) {
                    CheckEq(ctx, static_cast<uint8_t *>(tA) - reinterpret_cast<uint8_t *>(&a),
                            static_cast<uint8_t *>(tB) - reinterpret_cast<uint8_t *>(&b), "QI notif thunk offset");
                    a.mRefCount = 0;
                    b.mRefCount = 0;
                }
                void *xA = nullptr, *xB = nullptr;
                bool xrA = origQITextThunk(reinterpret_cast<uint8_t *>(&a) + kFaceOffset, iid, &xA);
                bool xrB = static_cast<cITSWinTextNotification *>(&b)->QueryInterface(iid, &xB);
                CheckEq(ctx, xrA, xrB, "QI text thunk return");
                if (xrA) {
                    CheckEq(ctx, static_cast<uint8_t *>(xA) - reinterpret_cast<uint8_t *>(&a),
                            static_cast<uint8_t *>(xB) - reinterpret_cast<uint8_t *>(&b), "QI text thunk offset");
                    a.mRefCount = 0;
                    b.mRefCount = 0;
                }
            }
        }
    }

    // AsNotification (0x6c755d): normal face and sentinel (void*)0x14c.
    {
        cTSWinTextNotification a, b;
        auto *rA = origAsNotif(reinterpret_cast<uint8_t *>(&a) + kFaceOffset);
        auto *rB = cTSWinTextNotificationAdapters::AsNotification(reinterpret_cast<uint8_t *>(&b) + kFaceOffset, nullptr);
        CheckEq(ctx, reinterpret_cast<uint8_t *>(rA) - reinterpret_cast<uint8_t *>(&a),
                reinterpret_cast<uint8_t *>(rB) - reinterpret_cast<uint8_t *>(&b), "AsNotification offset");
        Check(ctx, origAsNotif(reinterpret_cast<void *>(kFaceOffset)) == nullptr, "orig AsNotification(0x14c)==null");
        Check(ctx, cTSWinTextNotificationAdapters::AsNotification(reinterpret_cast<void *>(kFaceOffset), nullptr) == nullptr,
              "our AsNotification(0x14c)==null");
    }

    // Teardown (0x6c8654): verifies exact slot release order (procs before buttons).
    {
        std::array<Fake, 16> slotFakes = {
            Fake{"t0"}, Fake{"t1"}, Fake{"t2"}, Fake{"t3"}, Fake{"t4"}, Fake{"t5"}, Fake{"t6"}, Fake{"t7"},
            Fake{"t8"}, Fake{"t9"}, Fake{"t10"}, Fake{"t11"}, Fake{"t12"}, Fake{"t13"}, Fake{"t14"}, Fake{"t15"},
        };
        std::array<std::shared_ptr<uiworld::RefState>, 16> slotRefs;
        for (int i = 0; i < 16; ++i) slotRefs[i] = uiworld::CountRefs(slotFakes[i]);
        auto runTD = [&](bool ours) {
            for (auto &r : slotRefs) r->Reset();
            gLog.clear();
            cTSWinTextNotification obj;
            auto *slots = reinterpret_cast<RZUnknownSlot *>(reinterpret_cast<uint8_t *>(&obj) + 0x190);
            for (int i = 0; i < 16; ++i) slots[i].mObject = slotFakes[i].get();
            bool r = ours ? cTSWinTextNotificationAdapters::Teardown(&obj, nullptr) : origTeardown(&obj);
            for (int i = 0; i < 16; ++i) Check(ctx, slots[i].mObject == nullptr, "Teardown cleared slot");
            return std::make_pair(r, gLog);
        };
        auto [rO, lO] = runTD(false);
        auto [rN, lN] = runTD(true);
        CheckEq(ctx, rO, rN, "Teardown ret");
        Check(ctx, lO == lN, "Teardown release order");
    }

    // GetText (0x6c772b): all 4 combinations of primary/overflow text.
    for (int mask = 0; mask < 4; ++mask) {
        Fake pFace{"pFace"}, pWin{"pWin"}, oFace{"oFace"}, oWin{"oWin"};
        WinState pSt, oSt;
        pSt.caption.FromChar("First");
        oSt.caption.FromChar(" Second");
        AttachWin(pWin, pSt);
        AttachWin(oWin, oSt);
        AttachTextFace(pFace, pWin, 0, 0, 0);
        AttachTextFace(oFace, oWin, 0, 0, 0);

        auto runGT = [&](bool ours) {
            cTSWinTextNotification obj;
            if (mask & 1) obj.mPrimaryText.mObject = pFace.get();
            if (mask & 2) obj.mOverflowText.mObject = oFace.get();
            cRZString out("init");
            if (ours) cTSWinTextNotificationAdapters::GetText(reinterpret_cast<uint8_t *>(&obj) + kFaceOffset, nullptr, out.AsInterface());
            else origGetText(reinterpret_cast<uint8_t *>(&obj) + kFaceOffset, out.AsInterface());
            obj.mPrimaryText.mObject = nullptr;
            obj.mOverflowText.mObject = nullptr;
            return out.mString;
        };
        Check(ctx, runGT(false) == runGT(true), ("GetText mask " + std::to_string(mask)).c_str());
    }

    // FocusObject (0x6c756c) & OnMouseDown (0x6c76ca)
    for (int scenario = 0; scenario < 10; ++scenario) {
        auto runFocus = [&](bool ours) {
            gLog.clear();
            Fake info{"info"}, obj1{"obj1"}, obj2{"obj2"}, tb{"tb"}, gl{"gl"}, tbl{"tbl"};
            uiworld::CountRefs(info);
            info.On(28, 0, [](void *, const uint32_t *) { return 0x12345678u; });
            info.On(38, 0, [scenario](void *, const uint32_t *) { return (scenario == 4 || scenario == 5) ? 1u : 0u; });
            obj1.On(47, 0, [](void *, const uint32_t *) { return 0x8002u; }); // negative int16!
            obj2.On(47, 0, [](void *, const uint32_t *) { return 0x0042u; });

            tb.On(37, 1, [](void *, const uint32_t *a) {
                Log("tb.Slot37(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                return 0u;
            });
            tb.On(38, 1, [](void *, const uint32_t *a) {
                Log("tb.Slot38(" + Hex(a[0]) + ")");
                return 0u;
            });
            tbl.On(29, 1, [&](void *, const uint32_t *a) {
                Log("tbl.FindObject(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                return (scenario == 6) ? U(obj1.get()) : 0u;
            });
            tbl.On(42, 1, [&](void *, const uint32_t *a) {
                Log("tbl.FindObjectWithGuid(" + Hex(a[0]) + ")");
                return (scenario == 7 || scenario == 8) ? U(obj2.get()) : 0u;
            });
            tbl.On(43, 1, [&](void *, const uint32_t *a) {
                Log("tbl.FindObjectByHandle(" + Hex(a[0]) + ")");
                return (scenario == 4) ? 0x55550001u : 0u;
            });
            gl.On(26, 0, [&](void *, const uint32_t *) { return (scenario == 3) ? 0u : U(tbl.get()); });

            world.cells.Set(uiworld::kCellToolbar, (scenario == 1) ? nullptr : tb.get());
            world.cells.Set(uiworld::kCellGlobals, (scenario == 2) ? nullptr : gl.get());

            cTSWinTextNotification notif;
            if (scenario != 0) notif.mTokenInfo.mObject = info.get();
            notif.mObjectId = (scenario == 6 || scenario == 7) ? static_cast<int16_t>(-5) : 0;

            bool mRet = true;
            if (scenario == 9) {
                if (ours) {
                    mRet = cTSWinTextNotificationAdapters::OnMouseDown(&notif, nullptr, 1, 2, 3);
                    auto savedLog = gLog;
                    // Also hit our own vtable slot bodies for slots 155 and 156.
                    cGZWin *baseWin = &notif;
                    Check(ctx, baseWin->OnMouseDown(1, 2, 3), "vtable OnMouseDown");
                    Check(ctx, baseWin->OnMouseDownR(1, 2, 3), "vtable OnMouseDownR");
                    gLog = std::move(savedLog);
                } else {
                    mRet = origMouse(&notif, 1, 2, 3);
                }
            } else {
                if (ours) cTSWinTextNotificationAdapters::FocusObject(&notif, nullptr);
                else origFocus(&notif);
            }
            notif.mTokenInfo.mObject = nullptr;
            return std::make_pair(mRet, gLog);
        };
        auto [rO, lO] = runFocus(false);
        auto [rN, lN] = runFocus(true);
        CheckEq(ctx, rO, rN, "Focus/Mouse ret");
        Check(ctx, lO == lN, ("Focus scenario " + std::to_string(scenario)).c_str());
    }

    // TriggerActionTree (0x7ad0fa) & OnCommand (0x6c767c)
    for (int scenario = 0; scenario < 7; ++scenario) {
        auto runTrig = [&](bool ours) {
            gLog.clear();
            Fake gl{"gl"}, tbl{"tbl"}, obj{"obj"}, owner{"owner"};
            SimFake sim;
            sim.detailed = true;
            sim.retVal = (scenario == 5) ? 1u : 0u;
            SimFake::Current() = &sim;
            obj.On(6, 0, [&sim](void *, const uint32_t *) { return U(sim.get()); });
            obj.On(89, 0, [&owner](void *, const uint32_t *) { return U(owner.get()); });
            tbl.On(29, 1, [&](void *, const uint32_t *a) {
                Log("tbl.FindObject(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                return (scenario >= 5) ? U(obj.get()) : 0u;
            });
            gl.On(26, 0, [&](void *, const uint32_t *) { return (scenario == 3) ? 0u : U(tbl.get()); });
            world.cells.Set(uiworld::kCellGlobals, (scenario == 2) ? nullptr : gl.get());

            cTSWinTextNotification notif;
            notif.SetPair(scenario == 0 ? 0u : 0x1042u, scenario == 1 ? 0u : 0xfffdu); // negative int16 (-3)!
            bool r = ours ? cTSWinTextNotificationAdapters::TriggerActionTree(&notif, nullptr) : origTrigger(&notif);
            return std::make_pair(r, gLog);
        };
        auto [rO, lO] = runTrig(false);
        auto [rN, lN] = runTrig(true);
        CheckEq(ctx, rO, rN, ("Trigger ret " + std::to_string(scenario)).c_str());
        CheckLogs(ctx, lO, lN, ("Trigger log " + std::to_string(scenario)).c_str());
    }

    // OnCommand (0x6c767c): all branches.
    {
        struct CmdCase {
            uint32_t cmd, id;
        };
        const std::vector<CmdCase> cmdCases = {
            {0x11111111u, 0x2000u}, {0x287259f6u, 0x2000u}, {0x287259f6u, 0x8000u},
            {0x287259f6u, 0x3000u}, {0x287259f6u, 0x9000u}, {0x287259f6u, 0x4444u},
        };
        for (const auto &cc : cmdCases) {
            auto runCmd = [&](bool ours) {
                gLog.clear();
                Fake gl{"gl"}, tbl{"tbl"}, obj{"obj"}, owner{"owner"}, info{"info"}, tb{"tb"};
                SimFake sim;
                sim.detailed = false;
                sim.retVal = 1u;
                SimFake::Current() = &sim;
                info.On(28, 0, [](void *, const uint32_t *) { return 0x99u; });
                info.On(38, 0, [](void *, const uint32_t *) { return 1u; });
                tb.On(38, 1, [](void *, const uint32_t *a) { Log("tb.38(" + Hex(a[0]) + ")"); return 0u; });
                obj.On(6, 0, [&sim](void *, const uint32_t *) { return U(sim.get()); });
                obj.On(89, 0, [&owner](void *, const uint32_t *) { return U(owner.get()); });
                tbl.On(29, 1, [&obj](void *, const uint32_t *) { return U(obj.get()); });
                tbl.On(43, 1, [](void *, const uint32_t *) { return 0x777u; });
                gl.On(26, 0, [&tbl](void *, const uint32_t *) { return U(tbl.get()); });
                world.cells.Set(uiworld::kCellGlobals, gl.get());
                world.cells.Set(uiworld::kCellToolbar, tb.get());

                cTSWinTextNotification notif;
                notif.mTokenInfo.mObject = info.get();
                notif.SetPair(10u, 20u);
                bool r = ours ? cTSWinTextNotificationAdapters::OnCommand(&notif, nullptr, cc.cmd, cc.id)
                              : origCmd(&notif, cc.cmd, cc.id);
                bool timedOut = notif.CheckTimeout(0);
                notif.mTokenInfo.mObject = nullptr;
                return std::make_tuple(r, timedOut, gLog);
            };
            auto o = runCmd(false);
            auto n = runCmd(true);
            CheckEq(ctx, std::get<0>(o), std::get<0>(n), "OnCommand ret");
            CheckEq(ctx, std::get<1>(o), std::get<1>(n), "OnCommand timedOut");
            CheckLogs(ctx, std::get<2>(o), std::get<2>(n), "OnCommand log");
        }
    }

    // ConfigureThumbnail (0x6c8556)
    for (int sc = 0; sc < 8; ++sc) {
        auto runCT = [&](bool ours) {
            gLog.clear();
            Fake proc{"proc"}, btnFace{"btnFace"}, btnWin{"btnWin"}, info{"info"}, obj{"obj"};
            Fake gl{"gl"}, nbrMgr{"nbrMgr"}, nbr{"nbr"};
            WinState bSt;
            AttachWin(btnWin, bSt);
            AttachBtnFace(btnFace, btnWin);

            proc.On(10, 1, [](void *, const uint32_t *a) {
                Log("proc.SetSmall(" + std::to_string(a[0] & 0xffu) + ")");
                return 0u;
            });
            proc.On(6, 1, [sc](void *, const uint32_t *) {
                Log("proc.SetObject");
                return (sc == 2) ? 0u : 1u;
            });
            proc.On(7, 1, [sc](void *, const uint32_t *) {
                Log("proc.SetObjectInfo");
                return (sc == 3) ? 0u : 1u;
            });
            info.On(28, 0, [](void *, const uint32_t *) { return 0xabcdu; });
            info.On(38, 0, [sc](void *, const uint32_t *) { return (sc == 6) ? 1u : 0u; });
            info.On(49, 1, [](void *, const uint32_t *a) {
                auto *s = reinterpret_cast<cIGZString *>(a[0]);
                s->FromChar("CatalogItem");
                return 1u;
            });
            nbr.On(40, 1, [](void *, const uint32_t *a) {
                auto *s = reinterpret_cast<cIGZString *>(a[0]);
                s->FromChar("Bella Goth");
                return 1u;
            });
            nbrMgr.On(17, 1, [&nbr](void *, const uint32_t *a) {
                Log("nbrMgr.Find(" + Hex(a[0]) + ")");
                return U(nbr.get());
            });
            gl.On(10, 0, [&nbrMgr](void *, const uint32_t *) { return U(nbrMgr.get()); });
            world.cells.Set(uiworld::kCellGlobals, gl.get());

            cTSWinTextNotification notif;
            auto *pArg = (sc == 0) ? nullptr : reinterpret_cast<cITSWinProcThumbnail *>(proc.get());
            auto *bArg = (sc == 1) ? nullptr : reinterpret_cast<cIGZWinBtn *>(btnFace.get());
            void *oArg = (sc == 2 || sc == 4) ? obj.get() : nullptr;
            auto *iArg = (sc == 4) ? nullptr : reinterpret_cast<cITSObjectSelector *>(info.get());
            uint32_t smallFlag = (sc == 5) ? 0x100u : 0x101u; // test low-byte truncation

            bool r = ours ? cTSWinTextNotificationAdapters::ConfigureThumbnail(&notif, nullptr, pArg, bArg, oArg, iArg,
                                                                               smallFlag)
                          : origConfigThumb(&notif, pArg, bArg, oArg, iArg, smallFlag);
            return std::make_pair(r, gLog);
        };
        auto [rO, lO] = runCT(false);
        auto [rN, lN] = runCT(true);
        CheckEq(ctx, rO, rN, ("ConfigureThumbnail ret " + std::to_string(sc)).c_str());
        Check(ctx, lO == lN, ("ConfigureThumbnail log " + std::to_string(sc)).c_str());
    }
}

// Custom vtable overlay for `cTSWinTextNotification` +0 so cGZWin virtuals called on `this` in LoadLayout/SetContent
// route to a WinState without corrupting `this` layout (cfx::Fake assumes `this` is cfx::Obj).
struct SelfWinHooks {
    static inline WinState *state = nullptr;
    static inline void *table[175]{};
    static inline bool init = false;

    static uint32_t __fastcall DestroyWin(void *, void *, void *child)
    {
        auto *target = reinterpret_cast<cc_test::cfx::Obj *>(child);
        Log("selfWin.DestroyWindow(" + (target ? target->label : "null") + ")");
        return 1u;
    }
    static void *__fastcall GetDirectChild(void *, void *, uint32_t id)
    {
        for (const auto &p : state->children)
            if (p.first == id) return p.second ? p.second->get() : nullptr;
        return nullptr;
    }
    static void *__fastcall GetRecChild(void *, void *, uint32_t id)
    {
        for (const auto &p : state->recursiveChildren)
            if (p.first == id) return p.second ? p.second->get() : nullptr;
        for (const auto &p : state->children)
            if (p.first == id) return p.second ? p.second->get() : nullptr;
        return nullptr;
    }
    static int32_t __fastcall GetW(void *, void *) { return state->right - state->left; }
    static int32_t __fastcall GetH(void *, void *) { return state->bottom - state->top; }
    static void __fastcall SetSz(void *, void *, int32_t w, int32_t h)
    {
        Log("selfWin.SetSize(" + std::to_string(w) + "," + std::to_string(h) + ")");
        state->right = state->left + w;
        state->bottom = state->top + h;
    }
    static void __fastcall SetFl(void *, void *, uint32_t f, uint32_t v)
    {
        Log("selfWin.SetFlag(" + Hex(f) + "," + std::to_string(v) + ")");
    }
    static void **Table()
    {
        if (!init) {
            std::memcpy(table, cTSWinTextNotification::OwnVTable(), sizeof(table));
            table[uiworld::slot::kWinDestroyWindow] = reinterpret_cast<void *>(&DestroyWin);
            table[uiworld::slot::kWinGetDirectChildById] = reinterpret_cast<void *>(&GetDirectChild);
            table[uiworld::slot::kWinGetChildById] = reinterpret_cast<void *>(&GetRecChild);
            table[uiworld::slot::kWinGetWidth] = reinterpret_cast<void *>(&GetW);
            table[uiworld::slot::kWinGetHeight] = reinterpret_cast<void *>(&GetH);
            table[uiworld::slot::kWinSetSize] = reinterpret_cast<void *>(&SetSz);
            table[uiworld::slot::kWinSetFlag] = reinterpret_cast<void *>(&SetFl);
            init = true;
        }
        return table;
    }
};

// -----------------------------------------------------------------------------
// 4. LoadLayout (0x6c777b)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinTextNotification_LoadLayout, 0x6c777b)
{
    uiworld::World world(ctx);
    world.haveWinMgr = false;
    world.cells.Set(kCellWinMgrCache, 0u);

    shape::StandIn standLoad(kRvaLoadUIScript, &LoadUIScript, &StandLoadUIScript);
    shape::CodePatch standThumb(kRvaThumbnailCtor, reinterpret_cast<const void *>(&StandThumbCtor));

    using LoadFn = bool(__thiscall *)(void *, uint32_t);
    auto origLoad = ctx.Original<LoadFn>(0x6c777b);

    struct Case {
        uint32_t layoutId;
        bool scriptOk;
        bool hasRoot;
        bool hasProp;
        bool hasMaxW;
        bool hasPThumb;
        bool hasSThumb;
        bool hasPText;
        bool hasOText;
        bool hasFrame;
        bool preControlSet;
    };
    const std::vector<Case> cases = {
        {0, false, true, false, false, false, false, true, false, false, true},
        {3, true, false, false, false, false, false, true, false, false, false},
        {0, true, true, true, true, true, true, true, true, true, false},
        {1, true, true, true, false, true, false, true, false, true, false},
        {2, true, true, false, false, false, true, false, false, false, false},
        {2, true, true, false, false, false, false, true, true, false, false},
    };

    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &tc = cases[ci];
        auto run = [&](bool ours) {
            gLog.clear();
            Fake oldCtrl{"oldCtrl"}, newCtrl{"newCtrl"};
            uiworld::CountRefs(oldCtrl);
            uiworld::CountRefs(newCtrl);

            Fake b0{"b0"}, b1{"b1"}, b2{"b2"};
            WinState b0s, b1s, b2s;
            b0s.left = 0; b0s.top = 0; b0s.right = 200; b0s.bottom = 100; b0s.visible = (tc.layoutId == 0);
            b1s.left = 0; b1s.top = 0; b1s.right = 240; b1s.bottom = 120; b1s.visible = (tc.layoutId == 1);
            b2s.left = 0; b2s.top = 0; b2s.right = 260; b2s.bottom = 130; b2s.visible = (tc.layoutId == 2);

            Fake bar{"bar"}, cls{"cls"}, dis{"dis"}, act{"act"}, frm{"frm"}, fa{"fa"}, fb{"fb"};
            WinState barS, clsS, disS, actS, frmS, faS, fbS;
            frmS.left = 10; frmS.top = 12; frmS.right = 170; frmS.bottom = 82;
            for (auto [f, s] : std::vector<std::pair<Fake *, WinState *>>{
                     {&bar, &barS}, {&cls, &clsS}, {&dis, &disS}, {&act, &actS},
                     {&frm, &frmS}, {&fa, &faS}, {&fb, &fbS}})
                AttachWin(*f, *s);

            Fake pBtnFace{"pBtn"}, pBtnWin{"pBtnWin"}, sBtnFace{"sBtn"}, sBtnWin{"sBtnWin"};
            Fake pTxtFace{"pTxt"}, pTxtWin{"pTxtWin"}, oTxtFace{"oTxt"}, oTxtWin{"oTxtWin"};
            WinState pBtnS, sBtnS, pTxtS, oTxtS;
            pTxtS.left = 15; pTxtS.top = 18; pTxtS.right = 160; pTxtS.bottom = 78;
            AttachWin(pBtnWin, pBtnS);
            AttachWin(sBtnWin, sBtnS);
            AttachWin(pTxtWin, pTxtS);
            AttachWin(oTxtWin, oTxtS);
            Fake pGen{"pGen"}, sGen{"sGen"};
            uiworld::CountRefs(pGen);
            uiworld::CountRefs(sGen);
            void *pAttached = nullptr;
            void *sAttached = nullptr;
            pGen.On(uiworld::slot::kWinGenSetWinProc, 1, [&pAttached](void *, const uint32_t *a) {
                pAttached = reinterpret_cast<void *>(a[0]);
                Log("pGen.SetWinProc(" + Hex(0x3001u) + ")");
                return a[0] != 0 ? 1u : 0u;
            });
            sGen.On(uiworld::slot::kWinGenSetWinProc, 1, [&sAttached](void *, const uint32_t *a) {
                sAttached = reinterpret_cast<void *>(a[0]);
                Log("sGen.SetWinProc(" + Hex(0x3101u) + ")");
                return a[0] != 0 ? 1u : 0u;
            });
            pBtnS.childIfaces.push_back({0x3001u, 0x5386d516u, &pGen});
            sBtnS.childIfaces.push_back({0x3101u, 0x5386d516u, &sGen});
            AttachBtnFace(pBtnFace, pBtnWin);
            AttachBtnFace(sBtnFace, sBtnWin);
            AttachTextFace(pTxtFace, pTxtWin, 1, 0, 0);
            AttachTextFace(oTxtFace, oTxtWin, 1, 0, 0);

            Fake propWin{"propWin"}, propEntry{"propEntry"};
            WinState propS, propEntryS;
            propEntryS.caption.FromChar(tc.hasMaxW ? "kMaxWidth=350" : "kOther=10");
            AttachWin(propEntry, propEntryS);
            propS.visitChildren.push_back(&propEntry);
            AttachWin(propWin, propS);

            Fake *activeRoot = (tc.layoutId == 0) ? &b0 : (tc.layoutId == 1 ? &b1 : &b2);
            WinState *activeState = (tc.layoutId == 0) ? &b0s : (tc.layoutId == 1 ? &b1s : &b2s);
            activeState->children = {
                {0x1000u, &bar}, {0x2000u, &cls}, {0x8000u, &dis}, {0x9000u, &act},
                {0x5000u, &fa},  {0x7000u, &fb},
            };
            if (tc.hasFrame) activeState->children.push_back({0x4000u, &frm});
            if (tc.hasProp) activeState->recursiveChildren.push_back({0xa000u, &propWin});
            if (tc.hasPThumb) activeState->childIfaces.push_back({0x3000u, cIGZWinBtn::kIID, &pBtnFace});
            if (tc.hasSThumb) activeState->childIfaces.push_back({0x3100u, cIGZWinBtn::kIID, &sBtnFace});
            if (tc.hasPText) activeState->childIfaces.push_back({0x6000u, cIGZWinText::kIID, &pTxtFace});
            if (tc.hasOText) activeState->childIfaces.push_back({0x6001u, cIGZWinText::kIID, &oTxtFace});

            AttachWin(b0, b0s);
            AttachWin(b1, b1s);
            AttachWin(b2, b2s);

            ThumbCtorMock tMock;
            gThumbMock = &tMock;

            LoadUIScriptMock lMock;
            lMock.result = tc.scriptOk;
            lMock.outSet = newCtrl.get();
            gLoadScript = &lMock;

            cTSWinTextNotification notif;
            if (tc.preControlSet) notif.mControlSet.mObject = oldCtrl.get();

            WinState selfSt;
            selfSt.left = 0; selfSt.top = 0; selfSt.right = 100; selfSt.bottom = 50;
            if (tc.hasRoot) {
                selfSt.children = {{0xa0000000u, &b0}, {0xb0000000u, &b1}, {0xc0000000u, &b2}};
                selfSt.recursiveChildren = selfSt.children;
            }
            SelfWinHooks::state = &selfSt;
            void *savedVt = nullptr;
            void *customVt = SelfWinHooks::Table();
            std::memcpy(&savedVt, &notif, sizeof(savedVt));
            std::memcpy(&notif, &customVt, sizeof(customVt));

            bool r = ours ? cTSWinTextNotificationAdapters::LoadLayout(reinterpret_cast<uint8_t *>(&notif) + kFaceOffset,
                                                                       nullptr, tc.layoutId)
                          : origLoad(reinterpret_cast<uint8_t *>(&notif) + kFaceOffset, tc.layoutId);

            // Capture geometry fields + clean up heap-allocated thumbnail stubs before restoring vtable.
            std::vector<int32_t> geom = {
                notif.mInitialWidth, notif.mMaxWidth, notif.mInitialHeight,
                notif.mTextMarginLeft, notif.mTextMarginTop, notif.mTextMarginRight, notif.mTextMarginBottom,
                notif.mFrameDeltaLeft, notif.mFrameDeltaTop, notif.mFrameDeltaRight, notif.mFrameDeltaBottom,
                notif.mMinTextHeight, notif.mMinTextWidth, notif.mMaxTextWidth,
                static_cast<int32_t>(notif.mLayoutType),
            };
            if (notif.mPrimaryThumbProc.mObject) {
                Check(ctx, static_cast<uint8_t *>(pAttached) + 8 == notif.mPrimaryThumbProc.mObject,
                      "primary thumb +8 face offset");
                static_cast<cIGZUnknown *>(notif.mPrimaryThumbProc.mObject)->Release();
                notif.mPrimaryThumbProc.mObject = nullptr;
            }
            if (notif.mSecondaryThumbProc.mObject) {
                Check(ctx, static_cast<uint8_t *>(sAttached) + 8 == notif.mSecondaryThumbProc.mObject,
                      "secondary thumb +8 face offset");
                static_cast<cIGZUnknown *>(notif.mSecondaryThumbProc.mObject)->Release();
                notif.mSecondaryThumbProc.mObject = nullptr;
            }
            // Clear all other fake slots before dtor runs.
            auto *slots = reinterpret_cast<RZUnknownSlot *>(reinterpret_cast<uint8_t *>(&notif) + 0x190);
            for (int i = 0; i < 16; ++i) slots[i].mObject = nullptr;
            std::memcpy(&notif, &savedVt, sizeof(savedVt));

            gLoadScript = nullptr;
            gThumbMock = nullptr;
            return std::make_tuple(r, geom, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("LoadLayout ret " + std::to_string(ci)).c_str());
        Check(ctx, std::get<1>(o) == std::get<1>(n), ("LoadLayout geom " + std::to_string(ci)).c_str());
        auto stripCtorLog = [](std::vector<std::string> log) {
            std::vector<std::string> out;
            for (auto &s : log) {
                if (s != "ThumbCtor") out.push_back(std::move(s));
            }
            return out;
        };
        CheckLogs(ctx, stripCtorLog(std::get<2>(o)), std::get<2>(n), ("LoadLayout log " + std::to_string(ci)).c_str());
    }
}

// -----------------------------------------------------------------------------
// 5. SetContent (0x6c7d49)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinTextNotification_SetContent, 0x6c7d49)
{
    uiworld::World world(ctx);
    world.haveWinMgr = false;
    world.cells.Set(kCellWinMgrCache, 0u);

    using SetContentFn = bool(__thiscall *)(void *, const cIGZString *, void *, uint32_t);
    auto origSetContent = ctx.Original<SetContentFn>(0x6c7d49);

    struct Case {
        bool hasCtrl;
        bool hasRoot;
        uint32_t layoutType;
        uint32_t objectId;
        bool objFound;
        bool sameInfo;
        bool hasPrimaryText;
        bool hasFont;
        bool hasOverflow;
        bool hasFrame;
        bool hasBottomBar;
        bool hasCloseBtn;
        bool hasFooterA;
        bool hasFooterB;
        bool hasActionDismiss;
        bool secThumbVisible;
        bool priThumbVisible;
        int32_t minTextW;
        int32_t maxTextW;
        int32_t minTextH;
        uint32_t baseLines;
        bool shrinkWithWidth;
        bool forceNoDelta;
    };
    const std::vector<Case> cases = {
        // 0: missing controlSet -> false
        {false, true, 0, 5, true, false, true, true, false, false, false, false, false, false, false, false, false, 100, 100, 30, 1, false, false},
        // 1: missing layoutRoot -> false
        {true, false, 0, 0, false, true, true, true, false, false, false, false, false, false, false, false, false, 100, 100, 30, 1, false, false},
        // 2: no primaryText, no delta -> early epilogue skip
        {true, true, 0, 0, false, true, false, false, false, false, true, true, true, true, true, false, false, 100, 100, 30, 1, false, true},
        // 3: null font -> skips measurement, updates frame + epilogue
        {true, true, 0, 0, false, true, true, false, false, true, true, true, true, true, false, false, false, 100, 100, 30, 1, false, false},
        // 4: layout 0, same info, primary thumb visible (NOT side-thumb in layout 0), grow width loop, non-split
        {true, true, 0, 7, true, true, true, true, true, true, true, true, true, true, false, false, true, 80, 92, 24, 3, true, false},
        // 5: layout 1, different info (secondary thumb visible!), split two-column path!
        {true, true, 1, 9, true, false, true, true, true, true, true, true, true, true, true, true, true, 120, 130, 20, 6, false, false},
        // 6: layout 2, primary thumb visible (side-thumb in layout 2!), boundary lineCount == thumbLines + 1 -> non-split!
        {true, true, 2, 0, false, true, true, true, true, true, false, false, false, false, true, false, true, 120, 120, 20, 4, false, false},
        // 7: layout 1, primary thumb visible, split path with no frame & no optional epilogue buttons
        {true, true, 1, 0, false, true, true, true, true, false, false, false, false, false, false, false, true, 120, 120, 20, 7, false, false},
        // 8: layout 2, primary thumb visible (thumbLines == 3), exact boundary lineCount == thumbLines + 2 (5) -> split!
        {true, true, 2, 0, false, true, true, true, true, true, false, false, false, false, true, false, true, 120, 120, 20, 5, false, false},
    };

    cRZString sampleText("This is a sample notification text string that wraps cleanly across lines!");

    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &tc = cases[ci];
        auto run = [&](bool ours) {
            gLog.clear();
            Fake ctrl{"ctrl"}, root{"root"}, selfWin{"selfWin"};
            Fake pBtn{"pBtn"}, pBtnWin{"pBtnWin"}, pProc{"pProc"};
            Fake sBtn{"sBtn"}, sBtnWin{"sBtnWin"}, sProc{"sProc"};
            Fake pTxt{"pTxt"}, pTxtWin{"pTxtWin"}, oTxt{"oTxt"}, oTxtWin{"oTxtWin"};
            Fake frm{"frm"}, bar{"bar"}, cls{"cls"}, fa{"fa"}, fb{"fb"}, act{"act"}, dis{"dis"};
            Fake infoArg{"infoArg"}, infoObj{"infoObj"}, foundObj{"foundObj"};
            Fake uiDef{"uiDef"}, font{"font"}, gl{"gl"}, tbl{"tbl"};

            uiworld::CountRefs(ctrl);
            uiworld::CountRefs(infoArg);
            uiworld::CountRefs(infoObj);
            for (Fake *f : {&infoArg, &infoObj}) {
                f->On(38, 0, [](void *, const uint32_t *) { return 0u; });
                f->On(49, 1, [](void *, const uint32_t *a) {
                    reinterpret_cast<cIGZString *>(a[0])->FromChar("ObjTip");
                    return 1u;
                });
            }
            foundObj.On(61, 0, [&](void *, const uint32_t *) { return U(tc.sameInfo ? infoArg.get() : infoObj.get()); });
            tbl.On(29, 1, [&](void *, const uint32_t *a) {
                Log("tbl.Find(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                return tc.objFound ? U(foundObj.get()) : 0u;
            });
            gl.On(26, 0, [&tbl](void *, const uint32_t *) { return U(tbl.get()); });
            world.cells.Set(uiworld::kCellGlobals, gl.get());

            WinState rootS, selfS, pBtnS, sBtnS, pTxtS, oTxtS, frmS, barS, clsS, faS, fbS, actS, disS;
            selfS.left = 0; selfS.top = 0; selfS.right = 200; selfS.bottom = 100;
            rootS.left = 0; rootS.top = 0; rootS.right = 200; rootS.bottom = 100;
            pBtnS.left = 0; pBtnS.top = 0; pBtnS.right = 32; pBtnS.bottom = 30; pBtnS.visible = tc.priThumbVisible;
            sBtnS.left = 0; sBtnS.top = 0; sBtnS.right = 28; sBtnS.bottom = 26; sBtnS.visible = tc.secThumbVisible;
            pTxtS.left = 10; pTxtS.top = 10; pTxtS.right = 150; pTxtS.bottom = 50;
            oTxtS.left = 10; oTxtS.top = 50; oTxtS.right = 150; oTxtS.bottom = 80;
            clsS.left = 170; clsS.top = 80; clsS.right = 190; clsS.bottom = 95;
            actS.left = 10; actS.top = 75; actS.right = 60; actS.bottom = 95;
            disS.left = 80; disS.top = 75; disS.right = 130; disS.bottom = 95;

            for (auto [f, s] : std::vector<std::pair<Fake *, WinState *>>{
                     {&root, &rootS}, {&selfWin, &selfS}, {&pBtnWin, &pBtnS}, {&sBtnWin, &sBtnS},
                     {&pTxtWin, &pTxtS}, {&oTxtWin, &oTxtS}, {&frm, &frmS}, {&bar, &barS},
                     {&cls, &clsS}, {&fa, &faS}, {&fb, &fbS}, {&act, &actS}, {&dis, &disS}})
                AttachWin(*f, *s);
            AttachBtnFace(pBtn, pBtnWin);
            AttachBtnFace(sBtn, sBtnWin);
            AttachTextFace(pTxt, pTxtWin, 0x42u, 2, 3);
            AttachTextFace(oTxt, oTxtWin, 0x42u, 2, 3);

            auto setupProc = [](Fake &p, bool ok) {
                uiworld::CountRefs(p);
                p.On(10, 1, [&p](void *, const uint32_t *a) {
                    Log(p.obj.label + ".SetSmall(" + std::to_string(a[0] & 0xffu) + ")");
                    return 0u;
                });
                p.On(6, 1, [&p, ok](void *, const uint32_t *) { Log(p.obj.label + ".SetObj"); return ok ? 1u : 0u; });
                p.On(7, 1, [&p, ok](void *, const uint32_t *) { Log(p.obj.label + ".SetInfo"); return ok ? 1u : 0u; });
            };
            setupProc(pProc, tc.priThumbVisible);
            setupProc(sProc, tc.secThumbVisible);

            font.On(35, 0, [](void *, const uint32_t *) { return 10u; }); // lineSpacing = 10
            font.On(41, 5, [](void *, const uint32_t *a) {
                uint32_t rem = a[1];
                return rem >= 8u ? 8u : rem;
            });
            font.On(44, 3, [&tc](void *, const uint32_t *a) {
                uint32_t w = a[2];
                Log("font.CountLines(len=" + std::to_string(a[1]) + ",w=" + std::to_string(w) + ")");
                if (tc.shrinkWithWidth && w >= 85u) return 2u;
                return tc.baseLines;
            });
            uiDef.On(5, 1, [&font, &tc](void *, const uint32_t *a) {
                Log("uiDef.GetFont(" + Hex(a[0]) + ")");
                return tc.hasFont ? U(font.get()) : 0u;
            });
            world.cells.Set(kCellUIDefaults, uiDef.get());

            cTSWinTextNotification notif;
            notif.mLayoutType = tc.layoutType;
            notif.mMinTextWidth = tc.minTextW;
            notif.mMaxTextWidth = tc.maxTextW;
            notif.mMinTextHeight = tc.minTextH;
            notif.mTextMarginRight = 20;
            notif.mTextMarginBottom = 15;
            notif.mFrameDeltaLeft = 4;
            notif.mFrameDeltaTop = 5;
            notif.mFrameDeltaRight = 6;
            notif.mFrameDeltaBottom = 7;
            if (tc.hasCtrl) notif.mControlSet.mObject = ctrl.get();
            if (tc.hasRoot) notif.mLayoutRoot.mObject = root.get();
            notif.mPrimaryThumbBtn.mObject = pBtn.get();
            notif.mPrimaryThumbProc.mObject = pProc.get();
            notif.mSecondaryThumbBtn.mObject = sBtn.get();
            notif.mSecondaryThumbProc.mObject = sProc.get();
            if (tc.hasPrimaryText) notif.mPrimaryText.mObject = pTxt.get();
            if (tc.hasOverflow) notif.mOverflowText.mObject = oTxt.get();
            if (tc.hasFrame) notif.mTextFrame.mObject = frm.get();
            if (tc.hasBottomBar) notif.mBottomBar.mObject = bar.get();
            if (tc.hasCloseBtn) notif.mCloseBtn.mObject = cls.get();
            if (tc.hasFooterA) notif.mFooterA.mObject = fa.get();
            if (tc.hasFooterB) notif.mFooterB.mObject = fb.get();
            if (tc.hasActionDismiss) {
                notif.mActionBtn.mObject = act.get();
                notif.mDismissBtn.mObject = dis.get();
            }

            SelfWinHooks::state = &selfS;
            void *savedVt = nullptr;
            void *customVt = SelfWinHooks::Table();
            std::memcpy(&savedVt, &notif, sizeof(savedVt));
            std::memcpy(&notif, &customVt, sizeof(customVt));

            bool r = ours ? cTSWinTextNotificationAdapters::SetContent(
                                reinterpret_cast<uint8_t *>(&notif) + kFaceOffset, nullptr, sampleText.AsInterface(),
                                infoArg.get(), tc.objectId)
                          : origSetContent(reinterpret_cast<uint8_t *>(&notif) + kFaceOffset, sampleText.AsInterface(),
                                           infoArg.get(), tc.objectId);

            int16_t storedObjId = notif.mObjectId;
            auto *slots = reinterpret_cast<RZUnknownSlot *>(reinterpret_cast<uint8_t *>(&notif) + 0x190);
            for (int i = 0; i < 16; ++i) slots[i].mObject = nullptr;
            std::memcpy(&notif, &savedVt, sizeof(savedVt));
            return std::make_tuple(r, storedObjId, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("SetContent ret " + std::to_string(ci)).c_str());
        CheckEq(ctx, std::get<1>(o), std::get<1>(n), ("SetContent objId " + std::to_string(ci)).c_str());
        CheckLogs(ctx, std::get<2>(o), std::get<2>(n), ("SetContent log " + std::to_string(ci)).c_str());
    }
}
