// Differential tests for the live mode panel with the selected Sim's career (docs/subsystems/ui-game.md, "Job panel"):
//   - cTSWinProcPanelJob  (0xb0 bytes, vtables 0xde5dac, +8 0xde5e18, +0x14 0xde5e5c, +0x18 0xde5e7c)
// Its pages are in tests/ui_winproc_panel_job_pages.cpp and tests/ui_winproc_panel_job_studies.cpp.
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. The world and what is stood in on both sides: tests/ui_winproc_panel_job_fx.h. That has stand-ins for the
// two child widget classes (0x77e2fa and 0x77c6b4, now ours with tests of their own) and the popups' base class.
//
// Getters are not logged, in no test of the panel: how often and in which order a function asks is not compared, their
// answers show in what is done.
//
// Narrowings:
//   - 0x6550a4: the heads of the two sets (+0x20, made at 0x6550f2, and +0x28, at 0x655106) are nodes of their own on each
//     side; the ids in them are compared instead. The original leaves +0xa4 and +0xa8 unset (0x655171 writes the word before
//     them, 0x65517b the one after); they are 0 in ours. ShowStudies sets them before it reads them.
//   - 0x655488: with the Sim gone before the animation of its semester has ended, the original asks a null person for its
//     flags (0x655544). Only ours is run then (TSWinProcPanelJob_AnimationWithoutSim).
#include "ui_winproc_panel_job_fx.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace jobfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelJob+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelJob+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelJob+20", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcPanelJob+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kAnimation = 0x2ea70187;
constexpr uint32_t kMajorName = 0x2ea70171;

// Attached to the window, with the selected Sim shown.
void Open(PanelCalls &call, JobWorld &world)
{
    call.Attach(&world.window);
    call.Face<void>(8, 4);
}

const Tweak kStudent = [](JobWorld &world) { world.sim.age = Age::kYoungAdult; };

} // namespace

DIFF_TEST(TSWinProcPanelJob_Lifetime, 0x6550a4) // and 0x6551dd, 0x655352, 0x655682, 0x6556c2
{
    JobStands stands;
    CheckConstructor<Panel>(ctx, 0x6550a4, 0x6551dd, {0x20, 0x28, 0xa4, 0xa8});
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mMessageIds.insert(5); });
    CheckRelease<Panel>(ctx);
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        ++ctx.cases;
        if (CallFree<uint32_t>(ctx, route, 0x6556c2) != 0x77e17d08) ctx.Fail("0x6556c2: another class id");
        difftest::AllocationCounter counter;
        void *const face = CallFree<void *>(ctx, route, 0x655682);
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, 0x27e17d0au, &out) || out != face)
            ctx.Fail("0x655682 (%s): not the face it hands out", RouteName(route));
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(static_cast<uint8_t *>(face) - 0x14), side, Panel::kOriginalVTable))
            ctx.Fail("0x655682 (%s): no panel", RouteName(route));
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (left != 0 || blocks != 0)
            ctx.Fail("0x655682 (%s): %u references, %d blocks left", RouteName(route), left, static_cast<int>(blocks));
    }
    Run<Panel>(ctx, "message ids", "id 0x82", kAsItIs, [](PanelCalls &call, JobWorld &) {
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        LogPanel(call);
    });
    // Without a detach the destructor gives back all it holds.
    Run<Panel>(ctx, "the destructor lets go", "object of 0x174 gone", kStudent, [](PanelCalls &call, JobWorld &world) {
        Open(call, world);
        call.Rva<void>(0x658d8c);
        call.Face<uint32_t>(0x14, 6, static_cast<const cIGZString *>(&world.placeName));
        LogPanel(call);
    });
}

DIFF_TEST(TSWinProcPanelJob_QueryInterface, 0x655ce9)
{
    JobStands stands;
    CheckInterfaces<Panel>(ctx, {1u, 0x27e17d0au, 0x452294aau, 0xcbb39432u, 0x65297976u});
}

DIFF_TEST(TSWinProcPanelJob_Attach, 0x659dfb) // and 0x65a3be
{
    JobStands stands;
    const auto attachAndDetach = [](PanelCalls &call, JobWorld &world) {
        Log("attached " + B(call.Attach(&world.window)));
        LogPanel(call);
        Log("detached " + B(call.Detach(&world.window)));
        LogPanel(call);
    };
    const std::pair<const char *, Tweak> variants[] = {
        {"all there", kAsItIs},
        {"with cheats", [](JobWorld &world) { world.cheats = true; }},
        {"no third skill", [](JobWorld &world) { world.Remove({0xa6}, 0x4bdeff03); }},
        {"no performance bar", [](JobWorld &world) { world.Remove({}, 0xa7); }},
        {"no major's name", [](JobWorld &world) {
             world.Remove({0xaa, 0x2ea70169}, kMajorName);
             world.Remove({0xab, 0x2ea70169}, kMajorName);
         }},
        {"no step bars", [](JobWorld &world) { world.noClass.insert(0xcc30c4fb); }},
        {"no fill bars", [](JobWorld &world) { world.noClass.insert(0x4bdf049e); }},
    };
    for (const auto &[what, tweak] : variants) Run<Panel>(ctx, what, "InstallHoverProxies(panel)", tweak, attachAndDetach);
    Run<Panel>(ctx, "no badges", "performance bar7", [](JobWorld &world) { world.Remove({}, 0xae); }, attachAndDetach);
    Run<Panel>(ctx, "no window", "attached false", kAsItIs, [](PanelCalls &call, JobWorld &) {
        Log("attached " + B(call.Attach(nullptr)));
        LogPanel(call);
    });
    Run<Panel>(ctx, "attached twice", "bar15.SetOrientation", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        call.Attach(&world.window);
        LogPanel(call);
        call.Detach(&world.window);
    });
    Run<Panel>(ctx, "detached with a student", "popup.DestroyWindow", kStudent, [](PanelCalls &call, JobWorld &world) {
        Open(call, world);
        call.Rva<void>(0x658d8c);
        LogPanel(call);
        Log("detached " + B(call.Detach(&world.window)));
        LogPanel(call);
    });
}

DIFF_TEST(TSWinProcPanelJob_WindowMessages, 0x655488)
{
    JobStands stands;
    const auto send = [](uint32_t id, uint32_t param1) {
        return [id, param1](PanelCalls &call, JobWorld &world) {
            Open(call, world);
            ForgetLog();
            world.sim.performance = 50;
            world.sim.data[10] = 700;
            Log("answer " + B(call.Send(3, &world.window, Message(id, param1))));
            LogPanel(call);
        };
    };
    Run<Panel>(ctx, "another career", "bar7.SetValue(50,true,false)", kAsItIs, send(kCareerChanged, 0));
    Run<Panel>(ctx, "other skills", "bar0.SetValue(700,false,false)", kAsItIs, send(kSkillsChanged, 0));
    Run<Panel>(ctx, "another message", "answer false", kAsItIs, send(0x12345678, kAnimation));
    for (const uint32_t id : {kCareerChanged, kSkillsChanged}) {
        Run<Panel>(ctx, "a hidden panel", "answer true", [](JobWorld &world) { world.window.flags = 0; }, send(id, 0));
        Run<Panel>(ctx, "a hidden parent", "answer true", [](JobWorld &world) { world.outer.flags = 0; }, send(id, 0));
        Run<Panel>(ctx, "no Sim", "answer true", [](JobWorld &world) { world.selected = nullptr; }, send(id, 0));
        Run<Panel>(ctx, "no window", "answer true", kAsItIs, [id](PanelCalls &call, JobWorld &world) {
            Log("answer " + B(call.Send(3, &world.window, Message(id))));
        });
    }

    const std::pair<const char *, Tweak> pages[] = {
        {"a student's animation", kStudent},
        {"a graduate's animation", [](JobWorld &world) { world.sim.age = Age::kYoungAdult, world.sim.studyFlags = 0x40; }},
        {"an animation without the page", [](JobWorld &world) {
             kStudent(world);
             world.Remove({}, 0xaa);
         }},
        {"an animation without the studies", [](JobWorld &world) {
             kStudent(world);
             world.Remove({0xaa}, 0x2ea70169);
         }},
        {"an animation without some windows", [](JobWorld &world) {
             kStudent(world);
             world.Remove({0xaa, 0x2ea70169}, 0x2ea70184);
             world.Remove({0xaa, 0x2ea70169}, 0x2ea70188);
         }},
        {"an animation without the bars", [](JobWorld &world) {
             kStudent(world);
             world.Remove({0xaa, 0x2ea70169}, 0x2ea70183);
             world.Remove({0xaa, 0x2ea70169}, 0x2ea7018a);
         }},
    };
    for (const auto &[what, tweak] : pages) {
        for (const uint32_t id : {0xad9ddd08u, 0xee963b5eu}) {
            Run<Panel>(ctx, what, "answer true", tweak, send(id, kAnimation));
            Run<Panel>(ctx, std::string(what) + ", of another window", "answer true", tweak, send(id, kAnimation + 1));
        }
    }
    Run<Panel>(ctx, "the levels fade over", "student.next1.SetVisible(1)", kStudent, send(0xad9ddd08, kAnimation));
    Run<Panel>(ctx, "an animation's end after the window's", "answer true", kStudent, [](PanelCalls &call, JobWorld &world) {
        Log("answer " + B(call.Send(3, &world.window, Message(0xad9ddd08, kAnimation))));
    });
}

// Ours alone: 0x655544 asks a Sim that is no longer there.
DIFF_TEST(TSWinProcPanelJob_AnimationWithoutSim, 0x655488)
{
    JobStands stands;
    JobWorld world(ctx);
    world.sim.age = Age::kYoungAdult;
    Subject<Panel> subject(ctx, Route::kOurs);
    PanelCalls call{ctx, subject, world};
    Open(call, world);
    call->mPerson = nullptr;
    ForgetLog();
    ++ctx.cases;
    if ((call.Send(3, &world.window, Message(0xad9ddd08, kAnimation)) & 0xff) != 1) ctx.Fail("the message is not taken");
    ++ctx.cases;
    // The two bars fade, nothing else is touched: three calls on the window of each.
    if (gLog != std::vector<std::string>{"student.oldClassBarHost.SetFlag(0x20,1)", "student.oldClassBarHost.Hide",
                                         "student.classBarHost.SetFlag(0x20,1)", "student.classBarHost.SetVisible(1)"}) {
        for (const std::string &line : gLog) ctx.Fail("%s", line.c_str());
    }
}

DIFF_TEST(TSWinProcPanelJob_GameMessages, 0x655374)
{
    JobStands stands;
    struct Case {
        const char *what;
        uint32_t type, data1;
        bool hasData1;
        const char *expected;
        Tweak tweak;
    };
    const Case cases[] = {
        {"the Sim is deleted", 0x82, 40, true, "person null", kAsItIs},
        {"another is deleted", 0x82, 41, true, "person sim", kAsItIs},
        {"an id with the same low half", 0x82, 0x10028, true, "person sim", kAsItIs},
        {"the Sim's badges", 0x90896788, 40, true, "grid.SetBadges(", kAsItIs},
        {"another's badges", 0x90896788, 41, true, "answer true", kAsItIs},
        {"badges of nobody", 0x90896788, 40, false, "answer true", kAsItIs},
        {"another message", 0x83, 40, true, "answer false", kAsItIs},
        {"a hidden panel", 0x82, 40, true, "answer false", [](JobWorld &world) { world.outer.flags = 0; }},
        {"no Sim", 0x82, 40, true, "answer true", [](JobWorld &world) { world.selected = nullptr; }},
        {"no Sim's badges", 0x90896788, 40, true, "answer true", [](JobWorld &world) { world.selected = nullptr; }},
        {"a negative id", 0x82, 0xffffffd8, true, "person null", [](JobWorld &world) { world.selected = &world.otherSim; }},
        {"the low half of it", 0x82, 0xffd8, true, "person otherSim", [](JobWorld &world) { world.selected = &world.otherSim; }},
    };
    for (const Case &c : cases) {
        Run<Panel>(ctx, c.what, c.expected, c.tweak, [&c](PanelCalls &call, JobWorld &world) {
            Open(call, world);
            ForgetLog();
            GameMessage &message = world.Make<GameMessage>(c.type, c.data1);
            message.hasData1 = c.hasData1;
            Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&message))));
            LogPanel(call);
        });
    }
    Run<Panel>(ctx, "no message", "answer false", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Open(call, world);
        Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(nullptr))));
        Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&world.Make<Obj>("other")))));
    });
}

DIFF_TEST(TSWinProcPanelJob_Commands, 0x65a361) // and 0x65a15d
{
    JobStands stands;
    const auto send = [](uint32_t command, uint32_t id) {
        return [command, id](PanelCalls &call, JobWorld &world) {
            Open(call, world);
            ForgetLog();
            Log("answer " + B(call.Send(13, &world.window, Message(3, command, id))));
            LogPanel(call);
            if (command != kClicked) return;
            Log("directly");
            Log("answer " + B(call.Send(25, &world.window, Message(3, command, id))));
        };
    };
    const Tweak teen = [](JobWorld &world) { world.sim.age = Age::kTeen; };
    const Tweak pensioner = [](JobWorld &world) { world.sim.age = Age::kElder, world.sim.data[0x7b] = 90; };
    Run<Panel>(ctx, "the school tab", "schoolTab.name.SetCaption(Oak School)", teen, send(kClicked, 0xb4));
    Run<Panel>(ctx, "the job tab", "jobTab.salary.SetCaption($520)", teen, send(kClicked, 0xb5));
    Run<Panel>(ctx, "the pension tab", "pensionTab.amount.SetCaption($90)", pensioner, send(kClicked, 0xc4));
    Run<Panel>(ctx, "the old job tab", "oldJobTab.salary.SetCaption($520)", pensioner, send(kClicked, 0xc5));
    for (const uint32_t id : {0xb4u, 0xb5u, 0xc4u, 0xc5u}) {
        Run<Panel>(ctx, "a tab without pages", "answer true",
                   [](JobWorld &world) { world.Remove({}, 0xa3), world.Remove({}, 0xa9); }, send(kClicked, id));
        Run<Panel>(ctx, "a tab without a Sim", "answer true", [](JobWorld &world) { world.selected = nullptr; },
                   send(kClicked, id));
    }
    Run<Panel>(ctx, "the skills", "skillsButton.SetOn", kAsItIs, send(kClicked, 0x506e0940));
    Run<Panel>(ctx, "the badges", "badgesButton.SetOn", kAsItIs, send(kClicked, 0x506e0941));
    Run<Panel>(ctx, "the rewards", "rewards.SetNeighbor(21)", kAsItIs, send(kClicked, 0x106e0919));
    Run<Panel>(ctx, "a negative neighbour's rewards", "rewards.SetNeighbor(-2)",
               [](JobWorld &world) { world.sim.data[0x1f] = 0xfffe; }, send(kClicked, 0x106e0919));
    Run<Panel>(ctx, "nobody's rewards", "answer true", [](JobWorld &world) { world.selected = nullptr; },
               send(kClicked, 0x106e0919));
    Run<Panel>(ctx, "another button", "answer false", kAsItIs, send(kClicked, 0xb6));
    Run<Panel>(ctx, "a skill the player set", "sim.SetPersonData(0xc,777,1)", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Open(call, world);
        world.bars[1]->changed = true;
        world.bars[1]->value = 777;
        Log("answer " + B(call.Send(13, &world.window, Message(3, kBarMoved, 0x4bdeff02))));
    });
    Run<Panel>(ctx, "another command", "answer false", kAsItIs, send(0x1001, kMajorName));
    Run<Panel>(ctx, "the mouse over the major", "popup.RequestShow(student.majorName,500) in panel", kAsItIs,
               send(kMouseEntered, kMajorName));
    Run<Panel>(ctx, "the mouse over something", "answer true", kAsItIs, send(kMouseEntered, kMajorName + 1));
    for (const uint32_t id : {kMajorName, kMajorName + 1}) {
        Run<Panel>(ctx, "the mouse leaves", id == kMajorName ? "popup.Hide" : "answer true", kAsItIs,
                   [id](PanelCalls &call, JobWorld &world) {
                       Open(call, world);
                       call.Send(13, &world.window, Message(3, kMouseEntered, kMajorName));
                       Log("answer " + B(call.Send(13, &world.window, Message(3, kMouseLeft, id))));
                   });
    }
    Run<Panel>(ctx, "the mouse leaves without a popup", "answer true", kAsItIs, send(kMouseLeft, kMajorName));
}

DIFF_TEST(TSWinProcPanelJob_MajorDescription, 0x658d8c) // and 0x6556d9
{
    JobStands stands;
    const auto showTwice = [](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        call.Rva<void>(0x6556d9);
        for (int i = 0; i < 2; ++i) {
            call.Rva<void>(0x658d8c);
            LogPanel(call);
        }
        call.Rva<void>(0x6556d9);
    };
    const auto withoutName = [](JobWorld &world) {
        for (const uint32_t page : {0xaau, 0xabu}) world.Remove({page, 0x2ea70169}, kMajorName);
    };
    Run<Panel>(ctx, "shown", "popup.SetAnchorPosition(10,70,100)", kAsItIs, showTwice);
    Run<Panel>(ctx, "without the name", "popup.Show in panel", withoutName, showTwice);
    Run<Panel>(ctx, "without the anchor", "popup.SetAvoidRect([10,20,110,70])", [](JobWorld &world) {
        for (const uint32_t page : {0xaau, 0xabu}) world.Remove({page, 0x2ea70169}, 0x2ea70186);
    }, showTwice);
    Run<Panel>(ctx, "without a window of its own", "popup.LoadWindow 0x4906502f",
               [](JobWorld &world) { world.popupLoads = false; }, showTwice);
    Run<Panel>(ctx, "without a panel", "window null", kAsItIs, [](PanelCalls &call, JobWorld &) {
        call.Rva<void>(0x658d8c);
        LogPanel(call);
    });
}

DIFF_TEST(TSWinProcPanelJob_SetLook, 0x655d5d)
{
    JobStands stands;
    for (const uint32_t look : {0u, 1u, 2u}) {
        Run<Panel>(ctx, "look " + S(look), "look0x", kAsItIs, [look](PanelCalls &call, JobWorld &world) {
            call.Attach(&world.window);
            call.Face<void>(8, 10, look);
            Log("by the other face");
            call.Face<void>(0x14, 4, look);
        });
    }
}

DIFF_TEST(TSWinProcPanelJob_CustomText, 0x655e01) // and 0x659d30
{
    JobStands stands;
    Run<Panel>(ctx, "texts", "'graduation'", kAsItIs, [](PanelCalls &call, JobWorld &) {
        for (const char *text : {"", "party", "party", "Party", "graduation", ""}) {
            const cRZString string(text);
            Log(B(call.Face<uint32_t>(0x14, 6, static_cast<const cIGZString *>(&string))));
            LogPanel(call);
        }
        for (const uint32_t shows : {0u, 1u, 1u, 0u, 0u}) {
            Log(B(call.Face<uint32_t>(0x14, 5, shows)));
            LogPanel(call);
        }
    });
}

DIFF_TEST(TSWinProcPanelJob_ShowSim, 0x65a64f) // and 0x65a60e
{
    JobStands stands;
    struct Case {
        const char *what;
        Age age;
        const char *expected;
        Tweak tweak;
    };
    const auto pension = [](JobWorld &world) { world.sim.data[0x7b] = 90; };
    const Case cases[] = {
        {"a baby", Age::kBaby, "tooYoung.SetFlag(0x1,1)", kAsItIs},
        {"a toddler", Age::kToddler, "toddler.SetFlag(0x1,1)", kAsItIs},
        {"a child", Age::kChild, "child.name.SetCaption(Oak School)", kAsItIs},
        {"a teen", Age::kTeen, "schoolTab.name.SetCaption(Oak School)", kAsItIs},
        {"an adult", Age::kAdult, "job.salary.SetCaption($520)", kAsItIs},
        {"a student", Age::kYoungAdult, "student.year.SetCaption(sophomore)", kAsItIs},
        {"a graduate", Age::kYoungAdult, "graduate.year.SetCaption(graduate)", [](JobWorld &world) { world.sim.studyFlags = 0x40; }},
        {"a working elder", Age::kElder, "job.salary.SetCaption($520)", kAsItIs},
        {"an elder with a debt", Age::kElder, "job.salary.SetCaption($520)", [](JobWorld &world) { world.sim.data[0x7b] = 0xffff; }},
        {"a pensioner", Age::kElder, "pensionTab.amount.SetCaption($90)", pension},
    };
    for (const Case &c : cases) {
        const Tweak tweak = [&c](JobWorld &world) {
            world.sim.age = c.age;
            c.tweak(world);
        };
        Run<Panel>(ctx, c.what, c.expected, tweak, [](PanelCalls &call, JobWorld &world) {
            Open(call, world);
            LogPanel(call);
            Log("the same Sim");
            call.Rva<void>(0x65a64f, 0u);
            Log("by the other face");
            call.Face<void>(0x14, 3);
            Log("by itself");
            call.Rva<void>(0x65a60e);
        });
        Run<Panel>(ctx, std::string(c.what) + " after all the others", ".SetFlag(0x1,0)", [&](JobWorld &world) {
            tweak(world);
            JobWorld::ShowAll(world.window);
        }, Open);
        Run<Panel>(ctx, std::string(c.what) + " without pages", "", [&](JobWorld &world) {
            tweak(world);
            for (const uint32_t page : {0xa1u, 0xa2u, 0xa3u, 0xa4u, 0xa9u, 0xaau, 0xabu}) world.Remove({}, page);
        }, Open);
    }
    Run<Panel>(ctx, "nobody", "person null", [](JobWorld &world) { world.selected = nullptr; },
               [](PanelCalls &call, JobWorld &world) {
                   Open(call, world);
                   LogPanel(call);
               });
    for (const bool globals : {false, true}) {
        Run<Panel>(ctx, "no bridge", "person null", kAsItIs, [globals](PanelCalls &call, JobWorld &world) {
            Open(call, world);
            if (globals) world.RemoveGlobals();
            else world.RemoveBridge();
            call.Face<void>(8, 4);
            LogPanel(call);
        });
    }
    Run<Panel>(ctx, "another Sim", "job.title", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Open(call, world);
        world.selected = &world.otherSim;
        call.Face<void>(8, 4);
        LogPanel(call);
    });
}

DIFF_TEST(TSWinProcPanelJob_UpdateSkills, 0x65a98d)
{
    JobStands stands;
    const auto update = [](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        call->mPerson = world.sim.As<cITSPerson>();
        for (const auto &[teenTab, pensionerTab] : {std::pair{1, 3}, std::pair{2, 4}}) {
            call->mTeenTab = teenTab;
            call->mPensionerTab = pensionerTab;
            call.Rva<void>(0x65a98d);
        }
        world.bars[2]->changed = true;
        world.bars[2]->value = -5;
        call.Rva<void>(0x65a98d);
    };
    const char *const marked = "needed0.MoveTo(0,3)", *const hidden = "needed0.Hide";
    const std::pair<Age, bool> ages[] = {{Age::kChild, true}, {Age::kTeen, true}, {Age::kAdult, true},
                                         {Age::kYoungAdult, true}, {Age::kElder, true}};
    for (const auto &[age, seen] : ages) {
        const Tweak ofAge = [age = age](JobWorld &world) { world.sim.age = age; };
        const auto with = [&](Tweak tweak) {
            return [ofAge, tweak](JobWorld &world) { ofAge(world), tweak(world); };
        };
        const bool student = age == Age::kYoungAdult;
        Run<Panel>(ctx, "a job", student ? "needed0.MoveTo(25,3)" : marked, ofAge, update);
        Run<Panel>(ctx, "no job", student ? "needed0.MoveTo(25,3)" : hidden,
                   with([](JobWorld &world) { world.sim.careerObj = nullptr; }), update);
        Run<Panel>(ctx, "no major", marked, with([](JobWorld &world) { world.sim.majorObj = nullptr; }), update);
        Run<Panel>(ctx, "neither", hidden,
                   with([](JobWorld &world) { world.sim.careerObj = world.sim.majorObj = nullptr; }), update);
        Run<Panel>(ctx, "the top", student ? "needed0.MoveTo(25,3)" : hidden,
                   with([](JobWorld &world) { world.sim.level = 10; }), update);
        Run<Panel>(ctx, "graduated", student ? hidden : marked, with([](JobWorld &world) { world.sim.studyFlags = 0x40; }),
                   update);
        Run<Panel>(ctx, "a pension", age == Age::kElder ? hidden : "needed", with([](JobWorld &world) { world.sim.data[0x7b] = 1; }),
                   update);
        (void)seen;
    }
    // Where the mark goes: nothing is needed, less than a step, all there is, and more.
    for (const int16_t needed : {-100, 0, 99, 100, 101, 199, 1000, 1099, 1100, 32767}) {
        for (const int32_t width : {250, 9, 1000}) {
            Run<Panel>(ctx, "needs " + N(needed) + " in " + N(width), "needed0.", [needed, width](JobWorld &world) {
                for (int16_t &need : world.sim.needs) need = needed;
                for (uint32_t i = 0; i < 7; ++i) world.WinAt({0xa6, 0x4bdeff01 + i}).width = width;
            }, update);
        }
    }
    Run<Panel>(ctx, "a mark missing", "needed1.", [](JobWorld &world) { world.Remove({0xa6, 0x4bdeff01}, 5); }, update);
    Run<Panel>(ctx, "bars missing", "bar2.", [](JobWorld &world) { world.Remove({0xa6}, 0x4bdeff06); }, update);
    Run<Panel>(ctx, "a window gone", "needed1.", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        call->mPerson = world.sim.As<cITSPerson>();
        world.Remove({0xa6}, 0x4bdeff01);
        call.Rva<void>(0x65a98d);
    });
    Run<Panel>(ctx, "a pet", "grid.Attach(", [](JobWorld &world) { world.sim.human = false; }, update);
    Run<Panel>(ctx, "a toddler", "grid.Attach(", [](JobWorld &world) { world.sim.age = Age::kToddler; }, update);
    Run<Panel>(ctx, "nobody", "grid.Attach(", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        call.Rva<void>(0x65a98d);
    });
}

DIFF_TEST(TSWinProcPanelJob_UpdateBadges, 0x65a48e)
{
    JobStands stands;
    const auto update = [](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        call.Rva<void>(0x65a48e);
    };
    for (const Age age : {Age::kBaby, Age::kToddler, Age::kChild, Age::kTeen, Age::kAdult, Age::kYoungAdult, Age::kElder}) {
        for (const int earned : {0, 3}) {
            Run<Panel>(ctx, "badges at " + N(static_cast<int>(age)), "grid.SetBadges(", [age, earned](JobWorld &world) {
                world.sim.age = age;
                world.earnedBadges = earned;
            }, update);
        }
    }
    const std::pair<const char *, Tweak> without[] = {
        {"hidden", [](JobWorld &world) { world.WinAt({0xae}).flags = 0; }},
        {"without a Sim", [](JobWorld &world) { world.selected = nullptr; }},
        {"without a neighbour", [](JobWorld &world) { world.neighborById[21] = nullptr; }},
        {"without the grid", [](JobWorld &world) { world.Remove({}, 0xae); }},
    };
    for (const auto &[what, tweak] : without) Run<Panel>(ctx, what, "InstallHoverProxies", tweak, update);
    // The badges are those of the Sim that is selected now.
    Run<Panel>(ctx, "of another Sim", "grid.SetBadges( badge0)", [](JobWorld &world) {
        world.earnedBadges = 1;
        world.selected = &world.otherSim;
        world.otherSim.data[0x1f] = 0xfffd;
        world.AddNeighbor(-3, 0x101, "Bo", "Low");
    }, update);
}
