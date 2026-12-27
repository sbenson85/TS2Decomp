// Differential tests for the live mode panel for a Sim (docs/subsystems/ui-game.md, "Live mode panel for a Sim"):
//   - cTSWinProcLivePanel  (0x2f0 bytes, vtables 0xde506c, +8 0xde50f0, +0x14 0xde5134, +0x18 0xde5148, +0xb8 0xde515c)
// Here: how it is made, attached and detached, its messages, commands and buttons. Where its parts go and which are shown is
// in tests/ui_winproc_live_panel_layout.cpp, what they say of the Sim in tests/ui_winproc_live_panel_person.cpp.
//
// Create (0x63f0fb) is hooked; everything else of the class is reached from there through our vtables and members, so a
// scenario runs on an object the original's constructor made and on ours (tests/ui_winproc_live_panel_fx.h, where the
// stand-ins are as well). Slots: 0 0x63f2bb, 3 0x63ede1, 5 0x63e8d0, 6 0x641055, 7 0x6427ca, 13 0x642608, 24 0x644a90,
// 25 0x63f372, 26 0x64248e, 28 0x642f3f; at +8 3 0x63e9c9, 4 0x63f31e, 5 0x640294, 9 0x63f292; at +0x14 3 0x63e91a; at +0xb8
// 3 0x63f069, 4 0x63fd9c.
//
// Of the functions that are no slots these are inlined into, or only called by, the ones tested: 0x63ea12 (a sub-panel by
// its index, from the attaching), 0x63f144 (the left end that is shown), 0x63f15a, 0x63f1ab and 0x63f1fc (the ids of a
// sub-panel's button, class and window) and 0x63fde4 (the number of wants).
//
// Narrowings:
//   - 0x63de93: the original leaves +0x255, +0x257, +0x26e, +0x272, +0x274 and +0x2e8 unset (0x63e086 to 0x63e124 write
//     their neighbours), and +0x2ec, of which only the size at 0x63f106 tells; ours are 0. The heads of the base's two sets
//     (+0x44, +0x50, made by 0x778514) are nodes of their own on each side.
//   - 0x641055, 0x6427ca: the toolbar is there: 0x642315 and 0x6427dc use it unchecked, as ours.
#include "ui_winproc_live_panel_fx.h"

using namespace simpanel;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLivePanel+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcLivePanel+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcLivePanel+20", Panel::kOriginalToggleVTable, &Panel::OwnToggleVTable},
    {"cTSWinProcLivePanel+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
    {"cTSWinProcLivePanel+184", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kWantChanged = 0x8fce6d68, kFearChanged = 0x8fce6d6e, kWantsAndFearsChanged = 0x8fce6d62,
                   kWantSlotCountChanged = 0x8fce6d74, kPersonInfoChanged = 0x4c4f2887, kAspirationScoreChanged = 0xcda61347,
                   kInfluenceChanged = 0x0e938f4a, kRefreshMood = 0x7ab56431, kPersonSelected = 0x2d1bd953,
                   kAgeChanged = 0x326eea86, kLifetimeScoreChanged = 0xd41607e6;
constexpr uint32_t kCommand = 3, kClicked = 0x287259f6, kEntered = 0x1000, kLeft = 0x2000, kResized = 0x2c6b2ef8;

void *Construct(difftest::Context &ctx, Route route, void *memory)
{
    if (route == Route::kOriginal) return ctx.Original<void *(__thiscall *)(void *)>(0x63de93)(memory);
    return ::new (memory) Panel;
}
void Destruct(difftest::Context &ctx, Route route, void *memory)
{
    if (route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *)>(0x63e1f7)(memory);
    else static_cast<Panel *>(memory)->~Panel();
}

} // namespace

DIFF_TEST(TSWinProcLivePanel_Construct, 0x63de93) // and 0x63e1f7
{
    PanelStands stands;
    alignas(8) uint8_t memory[2][sizeof(Panel)];
    std::memset(memory, 0xcd, sizeof memory);
    for (const Route route : {Route::kOriginal, Route::kOurs}) {
        ++ctx.cases;
        uint8_t *const at = memory[route == Route::kOurs];
        if (Construct(ctx, route, at) != at) ctx.Fail("%s: does not return the object", RouteName(route));
    }
    const std::map<uint32_t, uint32_t> masks = {{0x44, 0},          {0x50, 0},     {0x254, 0x00ff00ff}, {0x26c, 0xffff},
                                                {0x270, 0xffff},    {0x274, 0},    {0x2e8, 0},          {0x2ec, 0}};
    for (uint32_t offset = 0; offset < sizeof(Panel); offset += 4) {
        const uint32_t original = vtpair::WordAt(memory[0], offset), ours = vtpair::WordAt(memory[1], offset);
        const auto found = masks.find(offset);
        const uint32_t mask = found == masks.end() ? 0xffffffff : found->second;
        ++ctx.cases;
        if (mask == 0xffffffff ? !vtpair::Same(original, ours) : ((original ^ ours) & mask) != 0)
            ctx.Fail("+0x%x is %x, ours %x", offset, original, ours);
    }
    for (const Route route : {Route::kOriginal, Route::kOurs}) Destruct(ctx, route, memory[route == Route::kOurs]);

    Run(ctx, "message ids", "window id 0x8fce6d68", kAsItIs, [](Calls &call) {
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        call.LogState();
    });
    // Without a detach the destructor gives back all it holds, the callouts too.
    Run(ctx, "the destructor lets go", "lifetime gone", kAsItIs, [](Calls &call) {
        call.Open();
        call.Do(0x63f678, &Panel::ShowAspirationCallout);
        call.Do(0x63f84f, &Panel::ShowInfluenceCallout);
        call.Do(0x63fa26, &Panel::ShowLifetimeCallout);
        call.Do(0x63fbfd, &Panel::ShowMoodCallout);
        call->mSemesterText.FromChar("a text that is too long to be kept in its place");
        call->mVacationText.FromChar("another text that is too long to be kept in its place");
        Obj &held = call.world.Make<Obj>("held");
        call->mUnidentified2D8 = held.As<cIGZUnknown>();
        call->mUnidentified2DC = held.As<cIGZUnknown>();
        call.Slot<uint32_t>(24, static_cast<void *>(nullptr)); // the rank window
        call.LogHeld();
    });
}

DIFF_TEST(TSWinProcLivePanel_Create, 0x63f0fb) // and 0x63e8d0
{
    PanelStands stands;
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        difftest::AllocationCounter counter;
        void *const face = CallFree<void *>(ctx, route, 0x63f0fb);
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, 0x77d98e47u, &out) || out != face) ctx.Fail("%s: not the face it hands out", RouteName(route));
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(static_cast<uint8_t *>(face) - 0xb8), side, Panel::kOriginalVTable))
            ctx.Fail("%s: no panel", RouteName(route));
        const uint32_t left = CallSlot<uint32_t>(face, 2); // the last reference deletes it
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (left != 0 || blocks != 0)
            ctx.Fail("%s: %u references, %d blocks left", RouteName(route), left, static_cast<int>(blocks));
    }
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        for (const Route route : {Route::kOriginal, Route::kOurs}) {
            void *const block = ::operator new(sizeof(Panel));
            shape::DeleteRecorder deletes;
            Construct(ctx, route, block);
            deletes.Begin();
            void *const result = CallSlot<void *>(block, 5, flags);
            deletes.End();
            const bool isDeleted = deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, block, sizeof(Panel));
            ++ctx.cases;
            if (result != block || isDeleted != ((flags & 1) != 0))
                ctx.Fail("deleting destructor (%s, flags %u): deleted %d", RouteName(route), flags, isDeleted);
            deletes.Release();
            if (!isDeleted) ::operator delete(block);
        }
    }
}

DIFF_TEST(TSWinProcLivePanel_QueryInterface, 0x63f2bb)
{
    PanelStands stands;
    Run(ctx, "interfaces", " true +0xb8", kAsItIs, [](Calls &call) {
        call.Slot<uint32_t>(1); // never down to none: that deletes it
        const uint32_t iids[] = {0x77d98e47, 0x9154a270, 0x452294aa, 0xcbb39432, 1, 0x22e85d8e, 0, 0x77d98e46};
        for (const FaceTable &face : FactsOf<Panel>().faces) {
            for (const uint32_t iid : iids) {
                void *out = &call;
                const uint32_t found = call.Face<uint32_t>(face.offset, 0, iid, &out);
                Log(X(face.offset) + ": " + X(iid) + " " + B(found) +
                    ((found & 0xff) ? " +" + X(U(out) - U(call.subject.get())) : "") + ", " +
                    S(call.Face<uint32_t>(face.offset, 1)));
                call.Face<uint32_t>(face.offset, 2);
                if ((found & 0xff) != 0) call.Face<uint32_t>(face.offset, 2);
                Log("none " + B(call.Face<uint32_t>(face.offset, 0, iid, static_cast<void **>(nullptr))));
            }
        }
    });
}

DIFF_TEST(TSWinProcLivePanel_Attach, 0x641055) // and 0x6427ca
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"all there", kAsItIs},
        {"no fill bars", [](PanelWorld &w) { w.noClass.insert(kFillBarClass); }},
        {"no step bars", [](PanelWorld &w) { w.noClass.insert(kStepBarClass); }},
        {"no places for the bars", [](PanelWorld &w) {
             for (const uint32_t id : {0x4bdeffa1u, 0x4bdeffb1u, kFirstInfluence + 1, 0x49064803u, kAgeWindows[2], kFirstYear + 1,
                                       kVacationChild})
                 w.Remove(id);
             w.Remove(kAgeWindows[3], 1);
         }},
        {"not its own children", [](PanelWorld &w) { // looked for among the panel's children only
             for (const uint32_t id : {0x4bdeffa1u, 0x4bdeffb1u, kAspirationTrigger, kInfluenceTrigger}) {
                 Win &child = w.WinAt(id);
                 w.Remove(id);
                 w.parts->children.push_back(&child);
             }
         }},
        {"no triggers and pictures", [](PanelWorld &w) {
             for (const uint32_t id : {kAspirationTrigger, kMoodTrigger, kMoodTrigger + 1}) w.Remove(id);
             for (const uint32_t id : {0xau, 0xdu, 0xfu}) w.Remove(kFirstInfluence + 2, id);
         }},
        {"a window after those of the five levels", [](PanelWorld &w) { // is left alone
             w.AddWin(*w.parts, "sixth", kFirstInfluence + 5);
         }},
        {"no wide frame", [](PanelWorld &w) { w.Remove(kWideFrame); }},
        {"no other frames", [](PanelWorld &w) { w.Remove(kNarrowFrame), w.Remove(kFrameEnd); }},
        {"no frame animation", [](PanelWorld &w) { w.Remove(kFrameAnimation); }},
        {"no images", [](PanelWorld &w) { w.missingImages = {0xb0141, 0xb0142, 0xb0143, 0xbb41092}; }},
        {"no hosts for the sub-panels", [](PanelWorld &w) { w.Remove(kWantsHost), w.Remove(kSubPanelHost); }},
        {"some sub-panels are missing", [](PanelWorld &w) {
             w.noClass = {kPanelClasses[0]};
             w.noScript = {kPanelScripts[1]};
             w.noScriptWindow = {kPanelScripts[2]};
             w.noFace = {kPanelClasses[3]};
         }},
        {"no wants", [](PanelWorld &w) { w.noClass = {kWantsClass}; }},
        {"a small window of the wants", [](PanelWorld &w) { w.scriptWidth = 5, w.scriptHeight = 5; }},
        {"no state", [](PanelWorld &w) { w.stateObj = nullptr; }},
        {"a saved state", [](PanelWorld &w) {
             w.saved = {{0x8daf6450, 1}, {0x8daf6456, 2}, {0x8daf6457, 3}, {0x8daf6458, 0}, {0x8daf6459, 1}, {0x6df67c13, 0}};
         }},
        {"another saved state", [](PanelWorld &w) {
             w.saved = {{0x8daf6450, 0}, {0x8daf6456, 6}, {0x8daf6457, -1}, {0x8daf6458, 1}, {0x8daf6459, 0}, {0x6df67c13, 1}};
         }},
    };
    for (const auto &[what, tweak] : variants) {
        Run(ctx, what, "attached true", tweak, [](Calls &call) {
            Log("attached " + B(call.Attach(&call.world.window)));
            call.LogHeld();
            call.LogState();
            Log("detached " + B(call.Detach()));
            call.LogHeld();
            call.LogState();
        });
    }
    Run(ctx, "no window", "attached false", kAsItIs, [](Calls &call) {
        Log("attached " + B(call.Attach(nullptr)));
        call.LogHeld();
    });
    Run(ctx, "used and detached", "mood.DestroyWindow", kAsItIs, [](Calls &call) {
        call.Open();
        call.Slot<void>(25, 2, true);
        call.Do(0x63f678, &Panel::ShowAspirationCallout);
        call.Do(0x63f84f, &Panel::ShowInfluenceCallout);
        call.Do(0x63fa26, &Panel::ShowLifetimeCallout);
        call.Do(0x63fbfd, &Panel::ShowMoodCallout);
        call->mShowedWants = true;
        call->mClosedByToggle = true;
        call->mRewardsEnabled = false;
        call->mLastOpenPanel = 4;
        Log("detached " + B(call.Detach()));
        Log(std::string("callouts") + (call->mAspirationCallout ? " a" : "") + (call->mInfluenceCallout ? " i" : "") +
            (call->mLifetimeCallout ? " l" : "") + (call->mMoodCallout ? " m" : ""));
        call.LogState();
    });
}

// 0x6427ca does not let go of everything (ORIGINAL-BUG in OnGenMessage6): what it keeps, for how long, and what the panel does
// with it when it is attached again.
DIFF_TEST(TSWinProcLivePanel_DetachAndAttachAgain, 0x6427ca)
{
    PanelStands stands;
    const auto logKept = [](Calls &call, const char *when) {
        Panel *const panel = call.operator->();
        const auto entry = [](const auto &held) {
            Obj *const object = reinterpret_cast<Obj *>(held.Get());
            return object ? " " + object->name + "/" + N(object->refs) : std::string(" null");
        };
        Log(std::string(when) + ":" + entry(panel->mSubPanelFrame) + entry(panel->mFoldedClosedMark) + entry(panel->mClosedMark) +
            entry(panel->mAgeBars[Panel::kPlantToddlerPart]) + entry(panel->mAgeBars[Panel::kPlantAdultPart]) +
            entry(panel->mAgeBars[Panel::kPlantElderPart]) + entry(panel->mRankWindow));
    };
    const auto tick = [](Calls &call) { call.Slot<uint32_t>(24, static_cast<void *>(nullptr)); }; // finds the rank window
    Run(ctx, "kept until it is destroyed", "detached: subPanelFrame/1 foldedClosedMark/1 closedMark/1 bar", kAsItIs,
        [&](Calls &call) {
        call.Open();
        tick(call);
        logKept(call, "attached");
        call.LogHeld();
        call.Detach();
        logKept(call, "detached");
        call.LogHeld();
        call.Detach(); // a second one changes nothing
        logKept(call, "detached twice");
    });
    // The windows it kept are given back for the new ones, but for the rank's, which is looked for only when there is none.
    Run(ctx, "attached again to other windows", "attached again: newFrame/1 newFolded/1 newClosed/1 bar", kAsItIs,
        [&](Calls &call) {
        call.world.sim.rank = 1;
        call.Open();
        tick(call);
        call.Detach();
        const std::pair<uint32_t, const char *> replaced[] = {
            {0xa94e97f5, "newFrame"}, {0x4906480b, "newFolded"}, {0x4906480c, "newClosed"}, {kRankWindow, "newRank"}};
        for (const auto &[id, name] : replaced) {
            call.world.Remove(id);
            call.world.AddWin(*call.world.parts, name, id);
        }
        ForgetLog();
        call.Attach(&call.world.window);
        logKept(call, "attached again");
        call.LogHeld();
        call.world.sim.rank = 2;
        tick(call);
        logKept(call, "ticked");
        call.LogState();
    });
}

DIFF_TEST(TSWinProcLivePanel_SubPanels, 0x63ea55)
{
    PanelStands stands;
    RunOpen(ctx, "a sub-panel's window", "loaded true", kAsItIs, [](Calls &call) {
        Panel::PanelEntry entry;
        const auto load = [&](Win *host, uint32_t classId, uint32_t script, uint32_t windowId) {
            Log("loaded " + B(call.Do(0x63ea55, &Panel::LoadSubPanel, reinterpret_cast<cIGZWin *>(host), classId, script, windowId,
                                      &entry)));
            Log("entry " + NameOf(U(entry.mWindow.Get())) + ", " + NameOf(U(entry.mPanel.Get())));
        };
        Win &host = call.world.WinAt(kSubPanelHost);
        load(&host, kPanelClasses[0], kPanelScripts[0], kPanelScripts[0]);
        load(&host, kPanelClasses[0], kPanelScripts[0], 0x1234); // another window than the script's
        load(&host, kPanelClasses[0], kPanelScripts[0], kPanelScripts[0]);
        load(nullptr, kPanelClasses[0], kPanelScripts[0], kPanelScripts[0]);
        // The host grows with the wants only, in each direction by itself.
        for (const auto &[width, height] : {std::pair{10, 300}, {300, 10}, {200, 200}, {10, 10}}) {
            host.width = 200, host.height = 200;
            call.world.scriptWidth = width, call.world.scriptHeight = height;
            host.children.clear();
            load(&host, kWantsClass, kWantsScript, kWantsScript);
        }
    });
}

DIFF_TEST(TSWinProcLivePanel_StepBars, 0x63ec59) // and 0x63edcb
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no bars", [](PanelWorld &w) { w.noClass.insert(kStepBarClass); }},
        {"no host", [](PanelWorld &w) { w.Remove(kFirstYear, 0x101); }},
        {"no window", [](PanelWorld &w) { w.Remove(kFirstYear); }},
    };
    const auto make = [](Calls &call, uint32_t windowId, uint32_t childId, uint32_t iid) {
        void *out = nullptr;
        Log("made " + B(call.Do(0x63ec59, &Panel::MakeStepBar, windowId, childId, iid, &out)) + " " + NameOf(U(out)));
        if (out) CallSlot<uint32_t>(out, 2);
    };
    const auto makeForAge = [](Calls &call, uint32_t windowId) {
        void *out = nullptr;
        Log("made " + B(call.Do(0x63edcb, &Panel::MakeAgeBar, windowId, uint32_t{0xcc30c503}, &out)) + " " + NameOf(U(out)));
        if (out) CallSlot<uint32_t>(out, 2);
    };
    for (const auto &[what, tweak] : variants) {
        Run(ctx, what, "made ", tweak, [&](Calls &call) {
            make(call, kFirstYear, 0x101, 0xcc30c503); // without a window
            call->mSecond.Assign(&call.world.window);
            make(call, kFirstYear, 0x101, 0xcc30c503);
            make(call, kFirstYear, 0x101, 0x6bdf04ba);
            make(call, kFirstYear, 0x101, 0x12345678); // a face the bar has not
            make(call, 0x2e9af849, 0x101, 0xcc30c503); // the child is a grandchild
            makeForAge(call, kAgeWindows[2]);
            makeForAge(call, kFirstYear); // has no child 1
        });
    }
}

DIFF_TEST(TSWinProcLivePanel_WindowMessages, 0x63ede1)
{
    PanelStands stands;
    constexpr uint32_t kIds[] = {kWantChanged,      kFearChanged, kWantsAndFearsChanged, kWantSlotCountChanged,
                                 kPersonInfoChanged, kAspirationScoreChanged, kInfluenceChanged, kRefreshMood,
                                 kPersonSelected,   kAgeChanged,  kLifetimeScoreChanged, 0x2d924258, 0x12345678};
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"hidden", [](PanelWorld &w) { w.window.flags = 0; }},
        {"in a hidden window", [](PanelWorld &w) { w.outer.flags = 0; }},
        {"nobody selected", [](PanelWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](PanelWorld &w) { w.bridgeObj = nullptr; }},
        {"many wants", [](PanelWorld &w) { w.wantSlots = 6, w.level = 3, w.score = 80; }},
        {"a negative row", [](PanelWorld &w) { w.sim.row = 0xfffd; }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpen(ctx, what, "answer ", [&tweak](PanelWorld &w) { tweak(w), w.toolbar.On<43, 0>([](const uint32_t *) { return 0u; }); },
                [&](Calls &call) {
            call.PanelAt(-1).shown = true;
            for (const uint32_t id : kIds) {
                for (const uint32_t row : {12u, 0xfffffffdu, 0xfffdu, 0u}) {
                    Log(X(id) + " for " + S(row));
                    Log("answer " + B(call.Send(3, Message(id, row))));
                    call.world.sim.data[0x5b] += 1; // the ages change from one message to the next
                }
            }
            call.LogState();
        });
    }
    RunOpen(ctx, "the wants are not shown", "answer true", [](PanelWorld &w) { w.wantSlots = 6; }, [](Calls &call) {
        Log("answer " + B(call.Send(3, Message(kWantSlotCountChanged, 12))));
        call.LogState();
        call->mWantsPanel.mPanel = nullptr;
        Log("answer " + B(call.Send(3, Message(kWantSlotCountChanged, 12))));
        call.LogState();
    });
    Run(ctx, "no window", "answer ", kAsItIs, [&](Calls &call) {
        for (const uint32_t id : kIds) Log("answer " + B(call.Send(3, Message(id, 12))));
    });
}

DIFF_TEST(TSWinProcLivePanel_Commands, 0x642608) // and 0x64248e
{
    PanelStands stands;
    const std::vector<uint32_t> windows = [] {
        std::vector<uint32_t> ids = {kAspirationTrigger, kInfluenceTrigger, kLifetimeTrigger, kMoodTrigger, kMoodTrigger + 1,
                                     0x27d7258f, 0x1234};
        ids.insert(ids.end(), std::begin(kMarks), std::end(kMarks));
        ids.insert(ids.end(), std::begin(kButtonIds), std::end(kButtonIds));
        return ids;
    }();
    for (const uint32_t command : {kEntered, kLeft, kClicked, 0x1001u}) {
        RunOpen(ctx, "command " + X(command), "answer ", kAsItIs, [&](Calls &call) {
            for (int round = 0; round < 2; ++round) {
                for (const uint32_t window : windows) {
                    Log("window " + X(window));
                    Log("answer " + B(call.Send(13, Message(kCommand, command, window))));
                    call.LogState();
                }
            }
        });
    }
    RunOpen(ctx, "the callouts go again", "mood.Hide", kAsItIs, [&](Calls &call) {
        for (const uint32_t window : windows) {
            call.Send(13, Message(kCommand, kEntered, window));
            call.Send(13, Message(kCommand, kLeft, window));
        }
    });
    for (const int32_t open : {-1, 0, 2, 5}) {
        RunOpen(ctx, "resized with " + N(open), "answer true", kAsItIs, [&](Calls &call) {
            call->mOpenPanel = open;
            Log("answer " + B(call.Send(13, Message(kCommand, kResized, 0x1234))));
        });
    }
    const std::pair<const char *, Tweak> variants[] = {
        {"control without cheats", [](PanelWorld &w) { w.keysDown = {0x11}; }},
        {"cheats without control", [](PanelWorld &w) { w.cheats = true, w.keysDown = {0x10}; }},
        {"control", [](PanelWorld &w) { w.cheats = true, w.keysDown = {0x11}; }},
        {"control and shift", [](PanelWorld &w) { w.cheats = true, w.keysDown = {0x11, 0x10}, w.sim.row = 0xfffd; }},
        {"control and nobody", [](PanelWorld &w) { w.cheats = true, w.keysDown = {0x11}, w.selected = nullptr; }},
        {"control and no wants", [](PanelWorld &w) { w.cheats = true, w.keysDown = {0x11}, w.wantsObj = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpen(ctx, what, "answer true", tweak, [&](Calls &call) {
            for (const uint32_t window : {kMarks[0], kMarks[7], kAspirationTrigger, kInfluenceTrigger}) {
                Log("answer " + B(call.Send(26, Message(kCommand, kClicked, window))));
                call.LogState();
            }
        });
    }
}

DIFF_TEST(TSWinProcLivePanel_Tick, 0x644a90)
{
    PanelStands stands;
    RunOpen(ctx, "ticks", "tick true", [](PanelWorld &w) { w.level = 2, w.wantSlots = 6; }, [](Calls &call) {
        call.PanelAt(-1).shown = true;
        call->mInfluenceLevel = 2;
        call->mWantsFrame = Panel::kFrameOpens;
        for (int i = 0; i < 20; ++i) {
            Log("tick " + B(call.Slot<uint32_t>(24, static_cast<void *>(nullptr))));
            call.LogState();
            if (i % 2) {
                for (int level = 0; level < 5; ++level)
                    for (uint32_t id = 0xa; id < 0x10; ++id) call.world.PictureIn(kFirstInfluence + level, id).running = false;
            }
        }
    });
}

DIFF_TEST(TSWinProcLivePanel_ControlPanelFace, 0x63f069) // and 0x63fd9c
{
    PanelStands stands;
    RunOpen(ctx, "rewards", "panel4.SetEnabled(true)", kAsItIs, [](Calls &call) {
        for (const uint32_t enabled : {1u, 0u}) {
            call.Face<void>(0xb8, 3, enabled);
            call.LogState();
        }
        {
            difftest::NotCounted quiet;
            call.PanelAt(4).faces.erase(0x0d98cf28);
        }
        call.Face<void>(0xb8, 3, 1u);
        call->GetPanelEntry(4)->mPanel = nullptr;
        call.Face<void>(0xb8, 3, 1u);
        call.LogState();
    });
    RunOpen(ctx, "rewards of nobody", "open -1", kAsItIs, [](Calls &call) {
        call->mPerson = nullptr;
        call.Face<void>(0xb8, 3, 0u);
        call.LogState();
    });
    RunOpen(ctx, "the left end", "secondLeftEnd.SetFlag(0x1,1)", kAsItIs, [](Calls &call) {
        for (const uint32_t second : {1u, 0u}) {
            call.Face<void>(0xb8, 4, second);
            call.LogState();
        }
        call->mLeftEnd = nullptr;
        call.Face<void>(0xb8, 4, 1u);
        call->mSecondLeftEnd = nullptr;
        call.Face<void>(0xb8, 4, 0u);
        call.LogState();
    });
}
