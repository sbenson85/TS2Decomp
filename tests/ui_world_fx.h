#pragma once
// F1: the shared fixture for the ui-game differential tests (docs/subsystems/ui-game.md): the small world the UI classes
// reach through game cells, built from the recording fakes of tests/ts_win_cheat_console_fakes.h (cfx::Fake: a table of
// trampolines that log and answer per slot, and abort on a slot nobody asked for).
//
// World puts into the image: the framework cell (0x10c9378), whose GetSystemService answers the window manager, the
// TSGlobals cache (0x10cc288) and the cached main-toolbar singleton (0x10cc28c). Every cell the world writes is saved on first
// write and put back when the world goes out of scope (Cells), whatever a test throws or fails on. Each fake logs its
// calls into cfx::gLog by name; a test compares the two sides' logs.
//
// Slot numbers are the headers' (cIGZWinMgr, cIGZWin, cIGZFrameWork, cITSGlobals, cITSMainToolbar); a test adds a
// fake's handlers with Fake::On(slot, arity, handler).

#include "ts_win_cheat_console_fakes.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace uiworld {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;

// Game cells a world writes.
constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellMsgServer = 0x10f5198;
constexpr uint32_t kCellWinMgrCache = 0x10f51ac;
constexpr uint32_t kCellSoundSys = 0x10f51b4;
constexpr uint32_t kCellPopupOpenSound = 0x10de58c;
constexpr uint32_t kCellPopupCloseSound = 0x10de590;

// The service the window manager is asked for (cIGZWinMgr, iid 0x5a4).
constexpr uint32_t kWinMgrService = 0xa417445e;
constexpr uint32_t kWinMgrIid = 0x5a4;

// Slots.
namespace slot {
constexpr int kQueryInterface = 0, kAddRef = 1, kRelease = 2;
constexpr int kFrameworkGetSystemService = 5;
constexpr int kWinMgrGetMainWindow = 3, kWinMgrSendInputEvent = 7, kWinMgrPostWinMessage = 12,
              kWinMgrGetCursorManager = 33, kWinMgrGetCursorPos = 34, kWinMgrGetCursorPosIn = 35,
              kWinMgrDoModal = 42, kWinMgrScaleUp = 50;
constexpr int kCursorPushAuto = 12, kCursorPopAuto = 13;
constexpr int kWinTeardown = 5, kWinGetParent = 11, kWinInsertChild = 19, kWinRemoveChild = 20,
              kWinDestroyWindow = 21, kWinBringToFront = 28, kWinVisitChildren = 37, kWinGetDirectChildById = 38,
              kWinGetChildById = 39, kWinFindInTree = 41, kWinGetChildInterfaceDirect = 43, kWinGetChildInterface = 45,
              kWinGetWidth = 49, kWinGetHeight = 50, kWinGetLeft = 51, kWinGetTop = 52, kWinGetRight = 53,
              kWinGetBottom = 54, kWinGetArea = 55, kWinGetScreenArea = 58, kWinGetScreenAreaPtr = 59,
              kWinSetWidth = 60, kWinSetHeight = 61, kWinSetSize = 62, kWinSetAreaRect = 63, kWinSetArea = 64,
              kWinMoveTo = 66, kWinMoveBy = 67,
              kWinAddOffset = 75, kWinContainsScreenPoint = 77, kWinGetID = 78, kWinSetID = 79, kWinIsFlagSet = 82,
              kWinSetFlag = 83,
              kWinSetVisible = 84, kWinHide = 85, kWinIsVisible = 86, kWinIsVisibleInTree = 87, kWinGetCaption = 89,
              kWinInvalidate = 105;
constexpr int kWinGenSetWinProc = 7, kWinGenGetWinProc = 8;
constexpr int kScrollbarGetWindow = 3, kScrollbarSetVertical = 4, kScrollbarSetValue = 6, kScrollbarValue = 8,
              kScrollbarSetMinValue = 9, kScrollbarSetMaxValue = 11, kScrollbarGetMaxValue = 12,
              kScrollbarSetVisibleRange = 13, kScrollbarSetContainerImage = 21, kScrollbarGetContainerImage = 22,
              kScrollbarSetThumbImage = 23, kScrollbarGetThumbImage = 24;
constexpr int kMsgServerMessageSend = 3, kMsgServerMessagePost = 4, kMsgServerAddNotification = 5,
              kMsgServerRemoveNotification = 6;
constexpr int kSndSysSendEvent = 7, kSndSysPostEvent = 11;
constexpr int kGlobalsGetObjectTable = 26;
constexpr int kTableFindObject = 29;
constexpr int kToolbarPushPause = 18, kToolbarPopPause = 19, kToolbarPanelMode = 23, kToolbarSeasonView = 64;
constexpr int kThumbGetItemId = 25, kThumbSetSelected = 27;
} // namespace slot

// Writes game cells and puts every one back (the first value seen is the one restored).
class Cells {
public:
    explicit Cells(difftest::Context &ctx) : mCtx(ctx) {}
    Cells(const Cells &) = delete;
    Cells &operator=(const Cells &) = delete;
    ~Cells()
    {
        for (auto it = mSaved.rbegin(); it != mSaved.rend(); ++it) *mCtx.image.At<uint32_t>(it->first) = it->second;
    }
    void Set(uint32_t rva, const void *value) { Set(rva, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(value))); }
    void Set(uint32_t rva, uint32_t value)
    {
        uint32_t *cell = mCtx.image.At<uint32_t>(rva);
        for (const auto &s : mSaved)
            if (s.first == rva) {
                *cell = value;
                return;
            }
        mSaved.emplace_back(rva, *cell);
        *cell = value;
    }

private:
    difftest::Context &mCtx;
    std::vector<std::pair<uint32_t, uint32_t>> mSaved;
};

inline std::string Tag(const std::vector<const Fake *> &names, const void *p)
{
    if (!p) return "null";
    for (const Fake *f : names)
        if (p == &f->obj) return f->obj.label;
    return "<ptr>";
}

// Per-fake mutable reference count state tracked by CountRefs / RefTracker.
struct RefState {
    std::string label;
    uint32_t initial = 1;
    uint32_t count = 1;
    uint32_t addRefs = 0;
    uint32_t releases = 0;
    uint32_t underflows = 0;

    void Reset() { Reset(initial); }
    void Reset(uint32_t init)
    {
        initial = init;
        count = init;
        addRefs = 0;
        releases = 0;
        underflows = 0;
    }
    // Records an implicit AddRef performed by a fake COM out-param getter/QI without emitting a log line.
    void Bump() { ++count; }
    bool HasUnderflow() const { return underflows != 0; }
    bool Balanced() const { return count == initial && underflows == 0; }
};

namespace detail {
inline std::vector<std::string> &RefUnderflowErrors()
{
    static std::vector<std::string> errors;
    return errors;
}
inline void BeginRefUnderflowErrors() { RefUnderflowErrors().clear(); }
inline void ReportRefUnderflowNotes(bool, std::vector<std::string> &) {}
inline void ReportRefUnderflowErrors(std::vector<std::string> &out)
{
    const auto &errors = RefUnderflowErrors();
    out.insert(out.end(), errors.begin(), errors.end());
}
inline const bool gRefUnderflowErrorsHooked =
    (difftest::FailureNoteSources().push_back(
         {&BeginRefUnderflowErrors, &ReportRefUnderflowNotes, &ReportRefUnderflowErrors}),
     true);
inline void RecordRefUnderflow(const std::string &label)
{
    RefUnderflowErrors().push_back("uiworld::CountRefs underflow on " + label + " (Release at refcount 0)");
}
} // namespace detail

// Explicitly clears pending CountRefs underflow errors for the running test.
// Only for tests that intentionally simulate an underflow (e.g. regression tests).
inline void ClearRefUnderflowErrors() { detail::BeginRefUnderflowErrors(); }

inline void AttachCountRefs(Fake &f, const std::shared_ptr<RefState> &state)
{
    state->label = f.obj.label;
    f.On(slot::kAddRef, 0, [state](void *, const uint32_t *) {
        ++state->count;
        ++state->addRefs;
        cc_test::cfx::Log(state->label + ".AddRef");
        return state->count;
    });
    f.On(slot::kRelease, 0, [state](void *, const uint32_t *) {
        ++state->releases;
        if (state->count == 0) {
            ++state->underflows;
            cc_test::cfx::Log(state->label + ".Release.UNDERFLOW");
            detail::RecordRefUnderflow(state->label);
            return 0u;
        }
        --state->count;
        cc_test::cfx::Log(state->label + ".Release");
        return state->count;
    });
}

// Tracks real mutable reference counts on slots 1 (AddRef) and 2 (Release):
// - AddRef returns the real post-increment count and logs `<label>.AddRef`.
// - Release returns the real post-decrement count (including 0 on the final release, never calling delete)
//   and logs `<label>.Release`.
// - Calling Release when the count is already 0 clamps at 0, increments `underflows`, logs
//   `<label>.Release.UNDERFLOW`, and triggers an unconditional FailureNotes.errors test failure.
inline std::shared_ptr<RefState> CountRefs(Fake &f, uint32_t initial = 1)
{
    auto state = std::make_shared<RefState>();
    state->Reset(initial);
    AttachCountRefs(f, state);
    return state;
}

// Tracks refcount states for a group of fakes (used by World and available directly to tests).
struct RefTracker {
    std::vector<std::pair<const Fake *, std::shared_ptr<RefState>>> entries;

    std::shared_ptr<RefState> Track(Fake &f, uint32_t initial = 1)
    {
        auto state = CountRefs(f, initial);
        for (auto &e : entries) {
            if (e.first == &f) {
                e.second = state;
                return state;
            }
        }
        entries.emplace_back(&f, state);
        return state;
    }
    std::shared_ptr<RefState> Find(const Fake &f) const
    {
        for (const auto &e : entries)
            if (e.first == &f) return e.second;
        return nullptr;
    }
    void Reset()
    {
        for (auto &e : entries) e.second->Reset();
    }
    void Reset(uint32_t initial)
    {
        for (auto &e : entries) e.second->Reset(initial);
    }
    void Bump(const Fake &f)
    {
        if (const auto s = Find(f)) s->Bump();
    }
    uint32_t RefCount(const Fake &f) const
    {
        const auto s = Find(f);
        return s ? s->count : 0u;
    }
    uint32_t Underflows() const
    {
        uint32_t total = 0;
        for (const auto &e : entries) total += e.second->underflows;
        return total;
    }
    bool HasUnderflow() const { return Underflows() != 0; }
    bool CheckNoUnderflow(std::string *why = nullptr) const
    {
        for (const auto &e : entries) {
            if (e.second->underflows != 0) {
                if (why)
                    *why = e.second->label + " underflowed " + std::to_string(e.second->underflows) +
                           " time(s) (AddRef=" + std::to_string(e.second->addRefs) +
                           ", Release=" + std::to_string(e.second->releases) + ")";
                return false;
            }
        }
        return true;
    }
    bool CheckRefBalance(std::string *why = nullptr) const
    {
        if (!CheckNoUnderflow(why)) return false;
        for (const auto &e : entries) {
            if (e.second->count != e.second->initial) {
                if (why)
                    *why = e.second->label + " refcount imbalance: initial=" + std::to_string(e.second->initial) +
                           ", final=" + std::to_string(e.second->count) +
                           " (AddRef=" + std::to_string(e.second->addRefs) +
                           ", Release=" + std::to_string(e.second->releases) + ")";
                return false;
            }
        }
        return true;
    }
};

// The world of a dialog: a framework that finds the window manager, a window manager with a main window, a dialog window,
// the globals (with an object table) and the main toolbar. Handlers beyond these are the test's.
struct World {
    Cells cells;
    RefTracker refs;
    Fake framework{"framework"}, winMgr{"winMgr"}, mainWin{"mainWin"}, window{"window"}, parent{"parent"},
        globals{"globals"}, table{"table"}, toolbar{"toolbar"};
    std::vector<const Fake *> all{&framework, &winMgr, &mainWin, &window, &parent, &globals, &table, &toolbar};
    bool haveWinMgr = true; // false: the framework has no window manager
    int mainWidth = 800, mainHeight = 600, windowWidth = 300, windowHeight = 200;

    explicit World(difftest::Context &ctx) : cells(ctx)
    {
        for (Fake *f : {&winMgr, &mainWin, &window, &parent, &globals, &table, &toolbar}) refs.Track(*f);
        framework.On(slot::kFrameworkGetSystemService, 3, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("framework.GetSystemService(" + cc_test::cfx::Hex(a[0]) + "," + cc_test::cfx::Hex(a[1]) + ")");
            if (a[0] != kWinMgrService || a[1] != kWinMgrIid || !haveWinMgr) {
                void *none = nullptr;
                std::memcpy(reinterpret_cast<void *>(a[2]), &none, sizeof none);
                return 0u;
            }
            refs.Bump(winMgr);
            void *service = winMgr.get();
            std::memcpy(reinterpret_cast<void *>(a[2]), &service, sizeof service);
            return 1u;
        });
        winMgr.On(slot::kWinMgrGetMainWindow, 0, [this](void *, const uint32_t *) { return U(mainWin.get()); });
        winMgr.On(slot::kWinMgrSendInputEvent, 3, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("winMgr.SendInputEvent(" + cc_test::cfx::Hex(a[0]) + "," + cc_test::cfx::Hex(a[1]) + "," +
                              cc_test::cfx::Hex(a[2]) + ")");
            return 1u;
        });
        winMgr.On(slot::kWinMgrDoModal, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("winMgr.DoModal(" + Tag(all, reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        mainWin.On(slot::kWinGetWidth, 0, [this](void *, const uint32_t *) { return uint32_t(mainWidth); });
        mainWin.On(slot::kWinGetHeight, 0, [this](void *, const uint32_t *) { return uint32_t(mainHeight); });
        window.On(slot::kWinGetWidth, 0, [this](void *, const uint32_t *) { return uint32_t(windowWidth); });
        window.On(slot::kWinGetHeight, 0, [this](void *, const uint32_t *) { return uint32_t(windowHeight); });
        window.On(slot::kWinMoveTo, 2, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("window.MoveTo(" + std::to_string(int32_t(a[0])) + "," + std::to_string(int32_t(a[1])) + ")");
            return 0u;
        });
        window.On(slot::kWinTeardown, 0, [](void *, const uint32_t *) {
            cc_test::cfx::Log("window.Teardown");
            return 1u;
        });
        globals.On(slot::kGlobalsGetObjectTable, 0, [this](void *, const uint32_t *) { return U(table.get()); });
        toolbar.On(slot::kToolbarPushPause, 0, [](void *, const uint32_t *) {
            cc_test::cfx::Log("toolbar.PushPause");
            return 0u;
        });
        toolbar.On(slot::kToolbarPopPause, 0, [](void *, const uint32_t *) {
            cc_test::cfx::Log("toolbar.PopPause");
            return 0u;
        });
        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellToolbar, toolbar.get());
        gLog.clear();
    }

    static uint32_t U(void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
    std::string Name(const void *p) const { return Tag(all, p); }
    void ResetRefs() { refs.Reset(); }
    void ResetRefs(uint32_t initial) { refs.Reset(initial); }
    uint32_t RefCount(const Fake &f) const { return refs.RefCount(f); }
    uint32_t Underflows() const { return refs.Underflows(); }
    bool HasUnderflow() const { return refs.HasUnderflow(); }
    bool CheckNoUnderflow(std::string *why = nullptr) const { return refs.CheckNoUnderflow(why); }
    bool CheckRefBalance(std::string *why = nullptr) const { return refs.CheckRefBalance(why); }
};

} // namespace uiworld
