// Differential tests for the pages of the job panel (src/ui/cTSWinProcPanelJobPages.size.cpp): the tabs of a teen and a
// pensioner, the job, the school, the pension and the days of the week. How they run: tests/ui_winproc_panel_job.cpp.
// testselect: src/ui/PanelJobParts.size.cpp
#include "ui_winproc_panel_job_fx.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace jobfx;

namespace {

using Variant = std::pair<const char *, Tweak>;

constexpr uint32_t kDays = 0x47e74b6e, kFirstDay = 0x0c1fc411, kToday = 0x0c1fc421;

// Shows a page by the function at `rva`: with a new Sim, then with news of the same one.
void ShowPage(PanelCalls &call, JobWorld &world, uint32_t rva, std::initializer_list<uint32_t> path)
{
    Start(call, world);
    void *const page = call.Page(path);
    call.Rva<void>(rva, page, 1u);
    call.Rva<void>(rva, page, 0u);
}

// What the functions do without a page or a Sim.
void CheckNothingToShow(difftest::Context &ctx, uint32_t rva, std::initializer_list<uint32_t> path)
{
    Run<Panel>(ctx, "without a page", "done", kAsItIs, [&](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        call.Rva<void>(rva, static_cast<void *>(nullptr), 1u);
        Log("done");
    });
    Run<Panel>(ctx, "without a Sim", "done", kAsItIs, [&](PanelCalls &call, JobWorld &world) {
        call.Attach(&world.window);
        ForgetLog();
        call.Rva<void>(rva, call.Page(path), 1u);
        Log("done");
    });
}

const Variant kPictures[] = {
    {"no whole picture", [](JobWorld &world) { world.wholePictureObj = nullptr; }},
    {"no tab picture", [](JobWorld &world) { world.buttonPictureObj = nullptr; }},
    {"no thumbnails", [](JobWorld &world) { world.thumbnailsObj = nullptr; }},
    {"no UI services", [](JobWorld &world) { world.RemoveUIServices(); }},
};

void CheckTabs(difftest::Context &ctx, uint32_t rva, uint32_t pageId, int32_t firstTab, uint32_t firstButton)
{
    const auto show = [=](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        void *const page = call.Page({pageId});
        for (const int32_t tab : {firstTab, firstTab + 1, firstTab + 2, 0}) {
            Log("tab " + N(tab));
            call.Rva<void>(rva, page, tab, 1u);
            call.Rva<void>(rva, page, tab, 0u);
            LogPanel(call);
        }
    };
    const auto withoutJob = [](JobWorld &world) { world.sim.careerObj = nullptr; };
    Run<Panel>(ctx, "with a job", "obButton.SetTooltip(Medicine)", kAsItIs, show);
    Run<Panel>(ctx, "without a job", "Only.SetFlag(0x1,1)", withoutJob, show);
    for (const bool hasJob : {true, false}) {
        Run<Panel>(ctx, "with all shown before", ".SetFlag(0x1,0)", [&](JobWorld &world) {
            if (!hasJob) withoutJob(world);
            JobWorld::ShowAll(world.window);
        }, show);
    }
    Run<Panel>(ctx, "a job lost and found", "Only.SetFlag(0x1,0)", kAsItIs, [=](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        for (Obj *const career : {world.sim.careerObj, static_cast<Obj *>(nullptr), world.sim.careerObj}) {
            Log(career ? "with a job" : "without a job");
            world.sim.careerObj = career;
            call.Rva<void>(rva, call.Page({pageId}), firstTab, 1u);
        }
        LogPanel(call);
    });
    for (const auto &[what, tweak] : kPictures) Run<Panel>(ctx, what, "obButton.SetImage(3,null,null)",
        [tweak = tweak](JobWorld &world) { tweak(world), world.buttonPictureObj = nullptr; }, show);
    Run<Panel>(ctx, "no button", "Button.SizeToFit", [=](JobWorld &world) { world.Remove({pageId}, firstButton); }, show);
    Run<Panel>(ctx, "no other button", "", [=](JobWorld &world) { world.Remove({pageId}, firstButton + 1); }, show);
    for (uint32_t page = 1; page <= 3; ++page) {
        const Tweak removed = [=](JobWorld &world) { world.Remove({pageId}, firstButton - 4 + page); };
        Run<Panel>(ctx, "a page less", "tab", removed, show);
        Run<Panel>(ctx, "a page less, no job", "tab", [=](JobWorld &world) { removed(world), withoutJob(world); }, show);
    }
    Run<Panel>(ctx, "without a page", "tabs", kAsItIs, [=](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        call.Rva<void>(rva, static_cast<void *>(nullptr), firstTab + 1, 1u);
        LogPanel(call);
        call->mPerson = nullptr;
        call.Rva<void>(rva, call.Page({pageId}), firstTab, 1u);
        LogPanel(call);
    });
}

} // namespace

DIFF_TEST(TSWinProcPanelJob_ShowTeen, 0x6599d3)
{
    JobStands stands;
    CheckTabs(ctx, 0x6599d3, 0xa3, 1, 0xb4);
}

DIFF_TEST(TSWinProcPanelJob_ShowPensioner, 0x657f64)
{
    JobStands stands;
    CheckTabs(ctx, 0x657f64, 0xa9, 3, 0xc4);
}

DIFF_TEST(TSWinProcPanelJob_ShowPension, 0x658f06)
{
    JobStands stands;
    const auto show = [](PanelCalls &call, JobWorld &world) { ShowPage(call, world, 0x658f06, {0xa9, 0xc1}); };
    CheckNothingToShow(ctx, 0x658f06, {0xa9, 0xc1});
    for (const uint16_t pension : {0, 90, 0x7fff, 0xffff}) {
        Run<Panel>(ctx, "a pension of " + N(pension), "formerJob.SetCaption(retired)",
                   [pension](JobWorld &world) { world.sim.data[0x7b] = pension; }, show);
    }
    Run<Panel>(ctx, "a former job", "was a Nurse", [](JobWorld &world) { world.sim.formerObj = &world.sim.formerJob; }, show);
    Run<Panel>(ctx, "no line for the job", "amount.SetCaption($0)",
               [](JobWorld &world) { world.Remove({0xa9, 0xc1}, 0x2d0a50a7); }, show);
    Run<Panel>(ctx, "no line for the amount", "formerJob.SetCaption",
               [](JobWorld &world) { world.Remove({0xa9, 0xc1}, 0x2d0a50a6); }, show);
}

DIFF_TEST(TSWinProcPanelJob_ShowJob, 0x6581ca)
{
    JobStands stands;
    const auto show = [](PanelCalls &call, JobWorld &world) { ShowPage(call, world, 0x6581ca, {0xa4}); };
    CheckNothingToShow(ctx, 0x6581ca, {0xa4});
    Run<Panel>(ctx, "a job", "job.title.win.SetCaption(Nurse)", kAsItIs, show);
    Run<Panel>(ctx, "no job", "job.SetFlag(0x1,0)", [](JobWorld &world) { world.sim.careerObj = nullptr; }, show);
    Run<Panel>(ctx, "no job with all shown before", "friends.SetFlag(0x1,0)", [](JobWorld &world) {
        world.sim.careerObj = nullptr;
        JobWorld::ShowAll(world.window);
    }, show);
    Run<Panel>(ctx, "a job lost and found", "friends.SetFlag(0x1,1)", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        for (Obj *const career : {world.sim.careerObj, static_cast<Obj *>(nullptr), world.sim.careerObj}) {
            Log(career ? "with a job" : "without a job");
            world.sim.careerObj = career;
            call.Rva<void>(0x6581ca, call.Page({0xa4}), 1u);
        }
        LogPanel(call);
    });
    Run<Panel>(ctx, "no languages", "done", [](JobWorld &world) { world.languagesThere = false; },
               [&](PanelCalls &call, JobWorld &world) { show(call, world), Log("done"); });
    for (const auto &[what, tweak] : kPictures) Run<Panel>(ctx, what, "job.", tweak, show);
    for (const uint32_t id : {0x4c2d86dfu, 0xccc728cdu, 0x77e74b47u, 0x27e74b64u, 0x47e74b6du, 0xec2cfcfdu, 0x47e74b6eu})
        Run<Panel>(ctx, "without " + X(id), "job.", [id](JobWorld &world) { world.Remove({0xa4}, id); }, show);
    Run<Panel>(ctx, "a performance bar without its button", "bar7.SetValue(35,true,false)",
               [](JobWorld &world) { world.Remove({0xa7}, 0x0c1fc419); }, show);
    Run<Panel>(ctx, "no performance bar", "job.salary", [](JobWorld &world) { world.Remove({}, 0xa7); }, show);
    // The hours: the bus or the car comes an hour before, at the 23rd for midnight.
    for (const auto &[start, length] : {std::pair<int16_t, int16_t>{0, 8}, {1, 5}, {22, 6}, {23, 0}, {-1, 3}}) {
        Run<Panel>(ctx, "from " + N(start), "job.hours", [start = start, length = length](JobWorld &world) {
            world.sim.workStart = start, world.sim.workHours = length;
        }, show);
    }
    for (const int32_t salary : {0, 0x7fff, 0x8000, 0x10005}) {
        Run<Panel>(ctx, "a salary of " + N(salary), "job.salary.SetCaption($", [salary](JobWorld &world) { world.sim.salary = salary; },
                   show);
    }
    for (const int16_t performance : {-100, 0, 100, 32767}) {
        Run<Panel>(ctx, "a performance of " + N(performance), "bar7.SetValue(" + N(performance) + ",true,false)",
                   [performance](JobWorld &world) { world.sim.performance = performance; }, show);
    }
}

DIFF_TEST(TSWinProcPanelJob_TimeOff, 0x6581ca)
{
    JobStands stands;
    const auto show = [](PanelCalls &call, JobWorld &world) { ShowPage(call, world, 0x6581ca, {0xa4}); };
    for (const int16_t days : {0, 99, 100, 199, 1000, 32767, -1, -100, -250}) {
        const std::string whole = N(days < 0 ? 0 : days / 100);
        Run<Panel>(ctx, N(days) + " hundredths of a day off", "ElideText('#" + whole + " days off'",
                   [days](JobWorld &world) { world.sim.timeOff = days; }, show);
    }
    Run<Panel>(ctx, "on vacation", "ElideText('Three Lakes'", [](JobWorld &world) { world.sim.data[0xc3] = 3; }, show);
    Run<Panel>(ctx, "in a place that is gone", "ElideText(''", [](JobWorld &world) { world.sim.data[0xc3] = 4; }, show);
    Run<Panel>(ctx, "without places", "ElideText(''", [](JobWorld &world) {
        world.sim.data[0xc3] = 3;
        world.lotsObj = nullptr;
    }, show);
}

DIFF_TEST(TSWinProcPanelJob_Friends, 0x6581ca)
{
    JobStands stands;
    const auto show = [](PanelCalls &call, JobWorld &world) { ShowPage(call, world, 0x6581ca, {0xa4}); };
    struct Case {
        const char *what, *expected;
        Tweak tweak;
    };
    const Case cases[] = {
        {"the family's and the Sim's own", "needsFriends.SetCaption(needs #0)", kAsItIs},
        {"one too few", "needsFriends.SetCaption(needs #1)", [](JobWorld &world) { world.sim.friendsNeeded = 7; }},
        {"just enough", "needsFriends.SetCaption(needs #0)", [](JobWorld &world) { world.sim.friendsNeeded = 6; }},
        {"none needed", "needsFriends.SetCaption(needs #0)", [](JobWorld &world) { world.sim.friendsNeeded = 0; }},
        {"a need below none", "needsFriends.SetCaption(needs ", [](JobWorld &world) { world.sim.friendsNeeded = -3; }},
        {"at the top", "friends.Hide", [](JobWorld &world) { world.sim.level = world.sim.topLevel; }},
        {"below the top", "friends.SetVisible(1)", [](JobWorld &world) { world.sim.level = 9; }},
        {"above the top", "friends.Hide", [](JobWorld &world) { world.sim.level = 11; }},
        {"Bigfoot", "needsFriends.SetCaption(needs #0)",
         [](JobWorld &world) { world.sim.friendsNeeded = 60, world.sim.data[0x54] = 0x200; }},
        {"no family", "hasFriends.SetCaption(has #3 friends)", [](JobWorld &world) { world.familyById.clear(); }},
        {"a family of townies", "hasFriends.SetCaption(has #3 friends)", [](JobWorld &world) { world.AddFamily(5, 0x7d00, 4); }},
        {"the last played family", "hasFriends.SetCaption(has #6 friends)", [](JobWorld &world) { world.AddFamily(5, 0x7cff, 4); }},
        {"a family with a negative id", "hasFriends.SetCaption(has #6 friends)",
         [](JobWorld &world) { world.sim.data[0x3d] = 0xfffe, world.AddFamily(-2, 0xfffffffe, 4); }},
        {"nobody known", "hasFriends.SetCaption(has #2 friends)",
         [](JobWorld &world) { world.familyById.clear(), world.neighborById.clear(); }},
        {"no families", "hasFriends.SetCaption(has #2 friends)", [](JobWorld &world) { world.familiesObj = nullptr; }},
        {"no bridge", "hasFriends.SetCaption(has #4 friends)", [](JobWorld &world) { world.bridgeObj = nullptr; }},
        {"no line for those there are", "needsFriends.SetCaption(needs #0)", [](JobWorld &world) { world.Remove({0xa8}, 0x4c3cc65c); }},
        {"no line for those it needs", "hasFriends.SetCaption(has #6 friends)", [](JobWorld &world) { world.Remove({0xa8}, 0x4c3cc65d); }},
        {"no friends", "bar7.", [](JobWorld &world) { world.Remove({}, 0xa8); }},
    };
    for (const Case &c : cases) Run<Panel>(ctx, c.what, c.expected, c.tweak, show);
    Run<Panel>(ctx, "no globals", "hasFriends.SetCaption(has #0 friends)", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        world.RemoveGlobals();
        call.Rva<void>(0x6581ca, call.Page({0xa4}), 1u);
    });
}

DIFF_TEST(TSWinProcPanelJob_ShowSchool, 0x6590eb)
{
    JobStands stands;
    const auto show = [](PanelCalls &call, JobWorld &world) { ShowPage(call, world, 0x6590eb, {0xa2}); };
    CheckNothingToShow(ctx, 0x6590eb, {0xa2});
    Run<Panel>(ctx, "a school", "child.name.SetCaption(Oak School)", kAsItIs, show);
    Run<Panel>(ctx, "no languages", "done", [](JobWorld &world) { world.languagesThere = false; },
               [&](PanelCalls &call, JobWorld &world) { show(call, world), Log("done"); });
    for (const auto &[what, tweak] : kPictures) Run<Panel>(ctx, what, "child.", tweak, show);
    for (const uint32_t id : {0xac2d3a85u, 0xec2d3bbau, 0x0db4b9d5u, 0x0db4b9d6u, 0x0db4b9d7u, 0x47e74b6eu})
        Run<Panel>(ctx, "without " + X(id), "child.", [id](JobWorld &world) { world.Remove({0xa2}, id); }, show);
    Run<Panel>(ctx, "no performance bar", "child.grade", [](JobWorld &world) { world.Remove({}, 0xa7); }, show);
    for (const int16_t grade : {-1, 0, 1, 2, 6, 12, 13, 14, 32767}) {
        Run<Panel>(ctx, "grade " + N(grade), "child.grade.SetCaption(grade ", [grade](JobWorld &world) { world.sim.grade = grade; },
                   show);
    }
    for (const int16_t start : {0, 1, 23}) {
        Run<Panel>(ctx, "from " + N(start), "child.hours", [start](JobWorld &world) { world.sim.schoolStart = start; }, show);
    }
}

DIFF_TEST(TSWinProcPanelJob_ShowWorkDays, 0x657d17)
{
    JobStands stands;
    const auto show = [](int32_t days) {
        return [days](PanelCalls &call, JobWorld &world) {
            using Fn = void(__stdcall *)(void *, int32_t, uint32_t);
            Fn const shown = call.subject.route == Route::kOriginal
                                 ? call.ctx.template Original<Fn>(0x657d17)
                                 : reinterpret_cast<Fn>(BaseStand<void()>::Replacement(0x657d17));
            shown(call.Page({0xa4, kDays}), days, 1u);
            shown(nullptr, days, 1u);
        };
    };
    for (const uint32_t language : {0u, 1u, 2u, 3u, 0x12u, 0x13u, 0x14u}) {
        for (const int32_t today : {-1, 0, 3, 6, 7, 0x10002}) {
            for (const int32_t days : {0x3e, 0x41, -1}) {
                Run<Panel>(ctx, "language " + S(language) + ", day " + N(today) + ", days " + X(static_cast<uint32_t>(days)), "job.day6.SetCaption(day",
                           [=](JobWorld &world) { world.languageId = language, world.today = today; }, show(days));
            }
        }
    }
    Run<Panel>(ctx, "no simulator", "job.days.SetWidth", [](JobWorld &world) { world.RemoveSimulator(); }, show(0x3e));
    Run<Panel>(ctx, "no names", "job.day0.SetCaption()", [](JobWorld &world) { world.dayNamesThere = false; }, show(0x3e));
    Run<Panel>(ctx, "no mark", "job.days.SetWidth", [](JobWorld &world) { world.Remove({0xa4, kDays}, kToday); }, show(0x3e));
    for (const uint32_t day : {0u, 2u, 6u}) {
        Run<Panel>(ctx, "no button " + S(day), "job.days.SetWidth",
                   [day](JobWorld &world) { world.Remove({0xa4, kDays}, kFirstDay + day); }, show(0x3e));
    }
}
