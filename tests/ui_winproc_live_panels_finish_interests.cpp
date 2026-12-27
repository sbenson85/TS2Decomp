// Differential tests for the interests panel (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcPanelInterests     (0x188 bytes, vtables 0xde64f0, +8 0xde65ac, +0xc 0xde65c0, +0x160 0xde65d4, +0x164
//                                   0xde6618)
//   - cTSWinProcInterestThumbnail  (0x20 bytes, vtables 0xde6648, +8 0xde66b0)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The grid, the panel's base class, is stood in on both sides
// (tests/ui_winproc_panel_fx.h); it has tests of its own. The panel makes real thumbnails, and these real fill bars. Only
// calls with an effect are logged.
//
// Slots of the panel: 3 0x661e7e, 5 0x661d4e, 6 0x6626f3, 7 0x6627b1, 28 0x661d70. Folded bodies, reached through the
// vtables: 0 0x661fd3, 25 0x661eff, 27 0x66235f, 35 0x661f12, 41 0x6627f0; at +0x160 4 and 5 0x660a04, 6 (a jump at 0x6622fd)
// and 14 (at 0x662308) to 0x142080, 7 0x662417, 8 0x661f79, 10 0x662264. Members that are no slots: 0x66213b ListInterests,
// 0x6620ce RefreshCells. Slots of the thumbnail: 0 0x661f8e, 5 0x661d2f, 6 0x662522, 7 0x662780, 13 0x662761; at +8 3
// 0x6622ce, 4 0x662310, 5 0x66204b.
//
// Narrowings:
//   - 0x661a9d: what the grid's constructor leaves unset (called at 0x661ab0) is zero in ours. The heads of the containers
//     are nodes of their own on each side (the last made at 0x661b1d, +0x17c), and of +0x184 only the byte is set
//     (0x661b36).
//   - 0x662522: the globals are there when the window has a bar: 0x662613 uses them unchecked, as ours.
//   - 0x662264: asked with 0 or 1 in its low byte only; the original flips bit 0 alone (0x66228a).
#include "ui_winproc_live_panels_finish_fx.h"
#include "ui_winproc_panel_fx.h"

#include "ui/cTSWinProcInterestThumbnail.h"
#include "ui/cTSWinProcPanelInterests.h"

#include <cstdint>
#include <string>
#include <utility>

using namespace livefx;
using Panel = cTSWinProcPanelInterests;
using Thumbnail = cTSWinProcInterestThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelInterests+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelInterests+8", Panel::kOriginalGridVTable, &Panel::OwnGridVTable},
    {"cTSWinProcPanelInterests+12", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
    {"cTSWinProcPanelInterests+352", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelInterests+356", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcInterestThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcInterestThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x661a9d,
                             0x661c88,
                             {{0, Panel::kOriginalVTable, 46},
                              {8, Panel::kOriginalGridVTable, 4},
                              {0xc, Panel::kOriginalMsgTargetVTable, 4},
                              {0x160, Panel::kOriginalFaceVTable, 16},
                              {0x164, Panel::kOriginalPanelVTable, 3}}};
const ClassFacts kThumbnailFacts{
    Thumbnail::kSize, 0x661a53, 0x661bfe, {{0, Thumbnail::kOriginalVTable, 25}, {8, Thumbnail::kOriginalFaceVTable, 7}}};

bool gForHumans = true; // which panel a scenario is about

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Thumbnail>() { return kThumbnailFacts; }

// The panel's constructor takes an argument.
template <> class Subject<Panel> {
public:
    Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
    {
        std::memset(mMemory, 0, sizeof mMemory);
        livefin::ConstructAt<Panel>(ctx, route, mMemory, gForHumans);
    }
    Subject(const Subject &) = delete;
    Subject &operator=(const Subject &) = delete;
    ~Subject() { livefin::DestructAt<Panel>(mCtx, route, mMemory); }
    Panel *get() { return reinterpret_cast<Panel *>(mMemory); }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(mMemory + offset, slot, a...);
    }

    const Route route;

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(Panel)];
};
} // namespace vacdlg

namespace {

using livefin::B;

constexpr uint32_t kPanelIid = 0x2c4484bf, kThumbnailIid = 0x0caa12a8, kInterestsChanged = 0xec448991, kDragged = 0x2c43a897;
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr bool kBools[] = {true, false};

struct InterestsWorld : panelfx::PanelWorld {
    Win listener{"listener", 0x700};
    bool cellHasButton = true, cellHasBar = true, takesBar = true;
    int cellsMade = 0;

    explicit InterestsWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        Dress(window), Dress(listener);
        Watch(listener);
        for (const uint32_t id : {0xa1u, 0xa2u, 0xb1u, 0xb2u}) AddWin(window, "child" + X(id), id);
        for (uint16_t entry = 0; entry <= 0x20; ++entry) {
            Text_(kTextGroup, 0x8c, entry, "name " + N(entry));
            Text_(kTextGroup, 0x8f, entry, "description " + N(entry));
        }
        for (uint32_t i = 0x70; i < 0x90; ++i) sim.data[i] = static_cast<uint16_t>(i * 7);
        makePanel = [this] { return &MakeCell("cell" + N(cellsMade++) + "."); };
    }
    // The parts of a window that a fill bar uses, and what a size listener is told.
    void Dress(Win &w)
    {
        KeepsVisibility(w);
        w.On<85, 0>([&w](const uint32_t *) { return w.flags &= ~1u, Log(w.name + ".Hide"), 0u; });
        w.On<3, 1>([&w](const uint32_t *a) {
            const auto *const message = reinterpret_cast<const WindowMessage *>(a[0]);
            return Log(w.name + ".DoMessage(" + X(message->id) + "," + X(message->param1) + "," + X(message->param2) + "," +
                       X(message->param3) + ")"),
                   true;
        });
        w.On<104, 0>([&w](const uint32_t *) { return Log(w.name + ".SetNeedsRedraw"), 0u; });
        // The filter is asked for a reference, as a window does, which goes at once.
        w.On<129, 1>([&w](const uint32_t *a) {
            auto *const filter = reinterpret_cast<uint32_t *>(a[0]);
            const uint32_t refs = CallSlot<uint32_t>(filter, 1);
            Log(w.name + ".AddMessageHook(for " + NameOf(filter[1]) + ", " + N(static_cast<int32_t>(refs)) + ")");
            CallSlot<uint32_t>(filter, 2);
            return true;
        });
    }
    Win &MakeCell(const std::string &label)
    {
        Win &cell = Make<Win>(label + "window", 0x4906500e);
        difftest::NotCounted quiet;
        Watch(cell);
        FillCell(cell, label);
        return cell;
    }
    void FillCell(Win &cell, const std::string &label)
    {
        Dress(cell);
        cell.flags = 1;
        if (cellHasButton) {
            Button &button = AddControl<Button>(cell, label + "button", Thumbnail::kButton);
            button.On<49, 1>([&button](const uint32_t *a) {
                return Log(button.name + ".SetCaption(" + Text(a[0]) + ")"), true;
            });
        }
        if (!cellHasBar) return;
        Win &bar = AddWin(cell, label + "bar", Thumbnail::kBar);
        Dress(bar);
        bar.gen.On<7, 1>([this, &bar](const uint32_t *a) {
            Log(bar.name + ".SetWinProc");
            return takesBar && CallSlot<bool>(reinterpret_cast<void *>(a[0]), 6, static_cast<void *>(&bar),
                                              static_cast<void *>(nullptr));
        });
    }
};

struct InterestsStands {
    panelfx::PanelStands panel;
    panelfx::GridStands grid;
};

template <class T> using Calls = livefin::Calls<T, InterestsWorld>;
using Tweak = std::function<void(InterestsWorld &)>;
const Tweak kAsItIs = [](InterestsWorld &) {};

template <class T, class Scenario>
void Run(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    livefin::Run<T, InterestsWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

namespace {

void LogThumbnail(Calls<Thumbnail> &call)
{
    Log("window " + NameOf(U(call->mWindow.Get())) + " " + NameOf(call.Face<uint32_t>(8, 6)) + (call->mBar ? ", bar" : "") +
        ", button " + NameOf(U(call->mButton.Get())) + ", bridge " + NameOf(U(call->mBridge.Get())) + ", interest " +
        X(call->mPersonData));
}
void SetInterest(Calls<Thumbnail> &call, uint32_t personData) { call.Face<void>(8, 3, personData); }
// A window of its own with the parts of a cell.
Win &Attach(Calls<Thumbnail> &call)
{
    Win &cell = call.world.MakeCell("");
    Log("attached " + B(call.Attach(&cell)));
    return cell;
}

} // namespace

DIFF_TEST(TSInterestThumbnail_Lifetime, 0x661a53) // and 0x661bfe, 0x661d2f, 0x661f8e
{
    InterestsStands stands;
    livefin::CheckConstructed<Thumbnail>(ctx, {});
    livefin::CheckDeleted<Thumbnail>(ctx, 5, nullptr);
    livefin::CheckInterfaces<Thumbnail, InterestsWorld>(ctx, {kThumbnailIid, 1u, livefin::kWinProcIid, 0u, 0x6ba17dc8u});
    Run<Thumbnail>(ctx, "the destructor lets go", "button released", kAsItIs, [](Calls<Thumbnail> &call) {
        Attach(call);
        gLogReleases = true;
    });
}

DIFF_TEST(TSInterestThumbnail_Attach, 0x662522) // and 0x662780
{
    InterestsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"with testing cheats", [](InterestsWorld &w) { w.cheats = true; }},
        {"no button", [](InterestsWorld &w) { w.cellHasButton = false; }},
        {"no bar", [](InterestsWorld &w) { w.cellHasBar = false; }},
        {"the bar is refused", [](InterestsWorld &w) { w.takesBar = false; }},
        {"no bridge", [](InterestsWorld &w) { w.RemoveBridge(); }},
        {"no globals", [](InterestsWorld &w) { w.RemoveGlobals(), w.cellHasBar = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Thumbnail>(ctx, what, "attached true", tweak, [](Calls<Thumbnail> &call) {
            Log("attached " + B(call.Attach(nullptr)));
            LogThumbnail(call);
            Win &cell = Attach(call);
            LogThumbnail(call);
            if (call->mBar) {
                cITSWinProcStepFillBar *const bar = call->mBar.Get();
                Log("bar of " + NameOf(U(bar->GetWindow())) + ", value " + N(bar->GetValue()) + ", changed " +
                    N(bar->IsChanged()));
                bar->SetValue(2000, false, false); // up to its maximum
                Log("value " + N(bar->GetValue()));
                bar->SetValue(-5, false, false);
                Log("value " + N(bar->GetValue()));
            }
            Log("detached " + B(call.Detach(&cell)));
            LogThumbnail(call);
        });
    }
}

DIFF_TEST(TSInterestThumbnail_Interest, 0x66204b) // and 0x6622ce, 0x662761
{
    InterestsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"nobody", [](InterestsWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](InterestsWorld &w) { w.RemoveBridge(); }},
        {"no bar", [](InterestsWorld &w) { w.cellHasBar = false; }},
        {"a negative interest", [](InterestsWorld &w) { w.sim.data[0x7c] = 0xfff0; }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Thumbnail>(ctx, what, "interest 0x7d", tweak, [](Calls<Thumbnail> &call) {
            const auto show = [&call](const std::string &when) {
                Log(when + (call->mBar ? ": value " + N(call->mBar->GetValue()) + ", changed " + N(call->mBar->IsChanged()) : ""));
            };
            SetInterest(call, 0x7d); // without a window
            LogThumbnail(call);
            Win &cell = Attach(call);
            for (const uint32_t interest : {0x7cu, 0x7du, 0u, 0x7eu}) {
                SetInterest(call, interest);
                show("interest " + X(interest));
            }
            // Dragged by the player.
            for (const uint32_t slot : {13u, 3u}) {
                for (const uint32_t command : {kDragged, 0x2c43a898u}) {
                    if (call->mBar) call->mBar->SetValue(600 + static_cast<int32_t>(slot), false, false);
                    if (call->mBar) call->mBar->SetChanged(true);
                    Log("answer " + B(call.Send(slot, &cell, WindowMessage::kCommand, command)));
                    show("dragged");
                }
            }
            cell.flags = 0;
            if (call->mBar) call->mBar->SetChanged(true);
            call.Face<void>(8, 5);
            show("hidden");
        });
    }
}

DIFF_TEST(TSInterestThumbnail_Texts, 0x662310)
{
    InterestsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no button", [](InterestsWorld &w) { w.cellHasButton = false; }},
        {"no bar", [](InterestsWorld &w) { w.cellHasBar = false; }},
        {"the bar is refused", [](InterestsWorld &w) { w.takesBar = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Thumbnail>(ctx, what, "Set", tweak, [](Calls<Thumbnail> &call) {
            const cRZString name("cooking"), description("about food");
            const auto set = [&] {
                call.Face<void>(8, 4, static_cast<const cIGZString *>(&name), static_cast<const cIGZString *>(&description));
            };
            set();
            Attach(call);
            set();
        });
    }
}

// ---- the panel -------------------------------------------------------------------------------------------------------

namespace {

void LogPanel(Calls<Panel> &call)
{
    Log("window " + NameOf(U(call->mWindow.Get())) + ", listener " + NameOf(U(call->mSizeListener.Get())) + ", " +
        N(call.Slot<int32_t>(25)) + " interests");
    for (const Panel::Interest &interest : call->mInterests)
        Log(X(interest.mPersonData) + " '" + interest.mName.ToChar() + "' '" + interest.mDescription.ToChar() + "'");
}
// Attached, with `count` cells in its window.
void Open(Calls<Panel> &call, uint32_t count)
{
    call.Attach(&call.world.window);
    call->mCells.reserve(8);
    for (uint32_t i = 0; i < count; ++i) {
        call->mCells.emplace_back();
        Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(&call.world.window), &call->mCells.back())));
    }
    call->mVisibleCellCount = count;
}
// What the bars of the panel's thumbnails show, in steps of 100.
void LogValues(Calls<Panel> &call)
{
    std::string values = "values";
    for (const Panel::GridCell &cell : call->mCells) {
        cRZAutoRefCount<cITSWinProcInterestThumbnail> thumbnail;
        if (cell.mWinProc) cell.mWinProc->QueryInterface(kThumbnailIid, thumbnail.AsPPVoid());
        values += !thumbnail ? " none" : " " + N(static_cast<Thumbnail *>(thumbnail.Get())->mBar->GetValue());
    }
    Log(values);
}

} // namespace

DIFF_TEST(TSPanelInterests_Lifetime, 0x661a9d) // and 0x661c88, 0x661d4e, 0x661eb4, 0x661fd3
{
    InterestsStands stands;
    // What the grid leaves unset, and the heads of the containers.
    const std::set<uint32_t> skipped = {0x2c, 0x30, 0x80, 0x88, 0x8c, 0x90, 0xa0, 0xac, 0xb0, 0xb4, 0xb8, 0xbc, 0xc0, 0xc4,
                                        0xc8, 0xcc, 0xd0, 0xd4, 0xd8, 0xdc, 0xe0, 0xe4, 0xe8, 0xec, 0xf0, 0xf4, 0xf8, 0xfc,
                                        0x100, 0x104, 0x108, 0x10c, 0x110, 0x114, 0x118, 0x17c, 0x184};
    for (const bool forHumans : kBools) {
        livefin::CheckConstructed<Panel>(ctx, skipped, forHumans);
        gForHumans = forHumans;
        Run<Panel>(ctx, "message ids", "window id 0xec448991", kAsItIs, [](Calls<Panel> &call) {
            Log("for humans " + N(call->mForHumans));
            for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        });
    }
    gForHumans = true;
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mWindowMessages.mIds.insert(5); }, true);
    livefin::CheckFactory<Panel>(ctx, 0x661eb4, 0x164, kPanelIid, [](const Panel &panel) { return panel.mForHumans; });
    livefin::CheckInterfaces<Panel, InterestsWorld>(
        ctx, {kPanelIid, livefin::kSubPanelIid, 0x452294aau, 0x2c69749du, 1u, livefin::kWinProcIid, 0u, kThumbnailIid});
    Run<Panel>(ctx, "the destructor lets go", "listener released", kAsItIs, [](Calls<Panel> &call) {
        Open(call, 2);
        call.Face<void>(0x160, 6, static_cast<void *>(&call.world.listener));
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelInterests_Attach, 0x6626f3) // and 0x6627b1, 0x66213b, 0x661eff
{
    InterestsStands stands;
    for (const bool forHumans : kBools) {
        gForHumans = forHumans;
        for (const bool attaches : kBools) {
            Run<Panel>(ctx, forHumans ? "for humans" : "for pets", "detached true",
                       [attaches](InterestsWorld &w) { w.gridAttaches = attaches; }, [](Calls<Panel> &call) {
                call->mFlags = 0xffffffff;
                for (int i = 0; i < 2; ++i)
                    call->mThumbMarginX[i] = call->mThumbMarginY[i] = 9, call->mRows[i] = call->mMaxCells[i] = 77;
                Log("attached " + B(call.Attach(&call.world.window)));
                LogPanel(call);
                call.Do<void>(0x66213b, &Panel::ListInterests); // again, over what it has
                call.Face<void>(0x160, 6, static_cast<void *>(&call.world.listener));
                LogPanel(call);
                gLogReleases = true;
                Log("detached " + B(call.Detach(&call.world.window)));
                gLogReleases = false;
                LogPanel(call);
            });
        }
    }
    gForHumans = true;
}

DIFF_TEST(TSPanelInterests_Cells, 0x661d70) // and 0x6620ce, 0x66235f, 0x661f12
{
    InterestsStands stands;
    for (const bool forHumans : kBools) {
        gForHumans = forHumans;
        Run<Panel>(ctx, "cells", "values 300 -1 900", kAsItIs, [](Calls<Panel> &call) {
            Open(call, 3);
            const auto fill = [&call](Panel::GridCell &cell, uint32_t index) {
                Log("filled " + N(static_cast<int32_t>(index)) + " " + B(call.Slot<uint32_t>(27, &cell, index)));
            };
            for (const uint32_t index : {0u, 8u, 9u, 17u, 18u, 0xffffffffu}) fill(call->mCells[index % 3], index);
            LogValues(call);
            // The first and the third cell have the last interests that were there: a human's and a pet's.
            for (const auto &[interest, value] : {std::pair{0x85u, 300}, {0x8du, 400}, {0x7cu, 300}, {0x84u, 400}})
                call.world.sim.data[interest] = static_cast<uint16_t>(value);
            Panel::GridCell empty;
            fill(empty, 0);
            call.Slot<void>(35, &empty);
            call.Slot<void>(35, &call->mCells[1]);
            call->mVisibleCellCount = 2; // not the third
            call.Do<void>(0x6620ce, &Panel::RefreshCells);
            LogValues(call);
            // A cell with something else in it.
            Obj foreign("other");
            empty.mWinProc = foreign.As<cIGZWinProc>();
            empty.mWindow = call.world.listener.As<ifaces::cIGZWin>();
            fill(empty, 0);
            call.Slot<void>(35, &empty);
            call->mCells.push_back(empty);
            call->mCells.emplace_back();
            call->mVisibleCellCount = 5;
            call.Do<void>(0x6620ce, &Panel::RefreshCells);
            LogValues(call);
            call->mCells.resize(3);
            empty.mWinProc = nullptr;
            Log("foreign " + N(foreign.refs));
        });
    }
    gForHumans = true;
    const std::pair<const char *, Tweak> variants[] = {
        {"no script", [](InterestsWorld &w) { w.scriptsLoad = false; }},
        {"no report", [](InterestsWorld &w) { w.scriptsReport = false; }},
        {"no window", [](InterestsWorld &w) { w.makePanel = [] { return nullptr; }; }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Panel>(ctx, what, "made false", tweak, [](Calls<Panel> &call) {
            Panel::GridCell cell;
            Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(&call.world.window), &cell)));
            Log("window " + NameOf(U(cell.mWindow.Get())) + (cell.mWinProc ? ", procedure" : ""));
        });
    }
}

DIFF_TEST(TSPanelInterests_Messages, 0x661e7e) // and 0x6627f0
{
    InterestsStands stands;
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            Run<Panel>(ctx, "messages", shown && outerShown ? "values 800 500" : "answer ", [=](InterestsWorld &w) {
                w.window.flags = shown, w.outer.flags = outerShown;
            }, [](Calls<Panel> &call) {
                Open(call, 2);
                for (uint32_t i = 0; i < 2; ++i) call.Slot<uint32_t>(27, &call->mCells[i], i);
                call.world.sim.data[0x7d] = 555;
                for (const uint32_t id : {3u, 0xec448992u, kInterestsChanged}) {
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
                    LogValues(call);
                }
            });
        }
    }
    Run<Panel>(ctx, "a new size", "listener.DoMessage(0x3,0x2c6b2ef8", kAsItIs, [](Calls<Panel> &call) {
        Open(call, 0);
        call.Slot<void>(41);
        call.Face<void>(0x160, 6, static_cast<void *>(&call.world.listener));
        call.Slot<void>(41);
        call.Face<void>(0x160, 6, static_cast<void *>(nullptr));
        call.Slot<void>(41);
    });
}

DIFF_TEST(TSPanelInterests_SubPanel, 0x661a9d) // the slots at +0x160, whose bodies are folded
{
    InterestsStands stands;
    Run<Panel>(ctx, "sub-panel", "panel.SetVisible(1)", kAsItIs, [](Calls<Panel> &call) {
        const auto all = [&call](const std::string &when) {
            Log(when);
            LogPanel(call);
            Log("window " + NameOf(call.Face<uint32_t>(0x160, 15)));
            for (const uint32_t shown : {0u, 1u, 0x100u, 1u}) {
                call.Face<void>(0x160, 7, shown);
                Log("shown " + B(call.Face<uint32_t>(0x160, 8)));
            }
            for (const uint32_t look : {1u, 0u}) call.Face<void>(0x160, 10, look);
            for (const uint32_t slot : {3u, 4u, 5u}) call.Face<void>(0x160, slot);
            for (const uint32_t slot : {9u, 11u, 12u, 13u}) call.Face<void>(0x160, slot, 1u);
        };
        all("without a window");
        call.Face<void>(0x160, 14, static_cast<void *>(&call.world.window));
        all("with one");
        call.Face<void>(0x160, 14, static_cast<void *>(nullptr));
        all("without it again");
    });
}
