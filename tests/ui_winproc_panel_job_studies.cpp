// Differential tests for the job panel's page of a college student or graduate (src/ui/cTSWinProcPanelJobStudies.size.cpp).
// How they run: tests/ui_winproc_panel_job.cpp.
//
// Narrowings, of what the original does without a look whether it can; only ours is run there:
//   - 0x655e2b: a major without any semesters divides by 0 (0x657119): TSWinProcPanelJob_NoSemesters.
//   - 0x655e2b: when the semester changes and a window that shows the level is there without the one that takes its place,
//     that one's area is asked for all the same (0x657295 and 0x657301): TSWinProcPanelJob_NoNextLevel.
// The game's page and its majors have both.
// testselect: src/ui/PanelJobParts.size.cpp
#include "ui_winproc_panel_job_fx.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace jobfx;

namespace {

constexpr uint32_t kStudent = 0xaa, kGraduate = 0xab, kStudies = 0x2ea70169;
constexpr uint32_t kBufferClass = cGZBuffer::kClassId, kStepBarClass = 0xcc30c4fb;

void Show(PanelCalls &call, uint32_t newSim, uint32_t page = kStudent)
{
    call.Rva<void>(0x655e2b, call.Page({page, kStudies}), newSim);
    LogPanel(call);
    Log("shown semester " + N(call->mShownSemester) + " of " + N(call->mShownSemesterCount));
}

// Another Sim, then news of the same one after each of the changes.
auto Follow(std::vector<Tweak> changes)
{
    return [changes = std::move(changes)](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        Show(call, 1);
        for (size_t i = 0; i < changes.size(); ++i) {
            changes[i](world);
            Log("news " + S(static_cast<uint32_t>(i)));
            Show(call, 0);
        }
    };
}

Tweak Semester(int16_t semester)
{
    return [semester](JobWorld &world) { world.sim.semester = semester; };
}
Tweak Performance(int16_t performance)
{
    return [performance](JobWorld &world) { world.sim.classPerformance = performance; };
}
Tweak Semesters(int16_t count)
{
    return [count](JobWorld &world) { world.sim.semesters = count; };
}

} // namespace

DIFF_TEST(TSWinProcPanelJob_ShowStudent, 0x659d4b)
{
    JobStands stands;
    const auto show = [](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        call.Rva<void>(0x659d4b, call.Page({kStudent}), 1u);
        call.Rva<void>(0x659d4b, call.Page({kStudent}), 0u);
    };
    Run<Panel>(ctx, "a major", "student.studies.SetVisible(1)", kAsItIs, show);
    Run<Panel>(ctx, "no major", "student.studies.Hide", [](JobWorld &world) { world.sim.majorObj = nullptr; }, show);
    Run<Panel>(ctx, "no studies", "friends.SetFlag(0x1,0)", [](JobWorld &world) {
        world.Remove({kStudent}, kStudies);
        for (const uint32_t id : {0xa5u, 0xa7u, 0xa8u}) world.WinAt({id}).flags = 1;
    }, show);
    for (const uint32_t rva : {0x659d4bu, 0x655e2bu}) {
        Run<Panel>(ctx, "nothing to show", "done", kAsItIs, [rva](PanelCalls &call, JobWorld &world) {
            Start(call, world);
            call.Rva<void>(rva, static_cast<void *>(nullptr), 1u);
            call->mPerson = nullptr;
            call.Rva<void>(rva, call.Page({kStudent}), 1u);
            Log("done");
        });
    }
}

DIFF_TEST(TSWinProcPanelJob_Major, 0x655e2b)
{
    JobStands stands;
    for (const int16_t year : {-1, 0, 1, 2, 3, 4, 5}) {
        Run<Panel>(ctx, "year " + N(year), "student.year.SetCaption(", [year](JobWorld &world) { world.sim.year = year; },
                   Follow({}));
    }
    for (const int16_t honours : {-1, 0, 1, 2, 3, 4}) {
        Run<Panel>(ctx, "honours " + N(honours), honours ? "graduate.year.SetCaption(with " : "graduate.year.SetCaption(a graduate",
                   [honours](JobWorld &world) {
                       world.sim.studyFlags = 0x40;
                       world.sim.honours = honours;
                       world.Text_(kTextGroup, 200, 0x1a, "a graduate");
                   },
                   [](PanelCalls &call, JobWorld &world) {
                       Start(call, world);
                       Show(call, 1, kGraduate);
                   });
    }
    Run<Panel>(ctx, "no picture", "student.majorPicture.win.Hide", [](JobWorld &world) { world.wholePictureObj = nullptr; }, Follow({}));
}

DIFF_TEST(TSWinProcPanelJob_GradePoints, 0x655e2b)
{
    JobStands stands;
    const std::pair<const char *, const char *> scales[] = {
        {"0.5,4.0,2.5", "53(0.5,4,2.5)"}, {"", "53(0,4,-1)"},       {",", "53(0,4,-1)"},       {"1", "53("},
        {"1,", "53("},                    {"1,3", "53(1,3,0)"},     {"1,3,", "53("},           {"1,3,2", "53(1,3,2)"},
        {"3,1", "53(3,1,0)"},             {"0,4,9,8", "53("},       {",2,3", "53("},           {"a,b,c", "53("},
        {" 1 , 2 , 1.5 ", "53("},
    };
    for (const auto &[text, expected] : scales) {
        Run<Panel>(ctx, std::string("scale '") + text + "'", expected,
                   [text = text](JobWorld &world) { world.Text_(kTextGroup, 200, 0x22, text); }, Follow({}));
    }
    for (const int16_t tenths : {0, 9, 10, 40, -5, -15}) {
        Run<Panel>(ctx, "grade points " + N(tenths), "student.gradePoints.SetCaption(",
                   [tenths](JobWorld &world) { world.sim.gradePoints = tenths; }, Follow({}));
    }
    Run<Panel>(ctx, "no grades", "student.gradePoints.SetCaption(no grades)", [](JobWorld &world) { world.sim.hasGradePoints = false; },
               Follow({}));
}

DIFF_TEST(TSWinProcPanelJob_SemesterWork, 0x655e2b)
{
    JobStands stands;
    const Tweak examTaken = [](JobWorld &world) { world.sim.studyFlags = 0x20; };
    Run<Panel>(ctx, "exam to come", "student.finalGrade.SetFlag(0x1,0)", kAsItIs, Follow({examTaken}));
    for (const int16_t grade : {-1, 0, 1, 13, 14}) {
        Run<Panel>(ctx, "exam taken, grade " + N(grade), "student.finalGradeButton.SetTooltip(a grade ", [&](JobWorld &world) {
            examTaken(world);
            world.sim.finalGrade = world.sim.currentGrade = grade;
        }, Follow({}));
    }
    Run<Panel>(ctx, "all other flags", "student.finalGrade.SetFlag(0x1,0)", [](JobWorld &world) { world.sim.studyFlags = 0x9f; }, Follow({}));
    for (const auto &[start, end] : {std::pair<int16_t, int16_t>{0, 3}, {1, 1}, {23, 26}, {13, 10}}) {
        Run<Panel>(ctx, "exam at " + N(start), "student.examHours", [start = start, end = end](JobWorld &world) {
            world.sim.examStart = start, world.sim.examEnd = end;
        }, Follow({}));
    }
    Run<Panel>(ctx, "no hours", "student.examHours.win.SetCaption( to )", [](JobWorld &world) { world.languagesThere = false; }, Follow({}));
    Run<Panel>(ctx, "a text of its own", "student.task.SetCaption(party)", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        const cRZString text("party");
        call.Face<uint32_t>(0x14, 6, static_cast<const cIGZString *>(&text));
        call.Face<uint32_t>(0x14, 5, 1u);
        Show(call, 1);
        call.Face<uint32_t>(0x14, 5, 0u);
        Show(call, 0);
    });
}

DIFF_TEST(TSWinProcPanelJob_Progress, 0x655e2b)
{
    JobStands stands;
    Run<Panel>(ctx, "the same again", "student.animation.Stop", kAsItIs, Follow({kAsItIs}));
    Run<Panel>(ctx, "the next semester", "student.animation.Start", kAsItIs, Follow({Semester(4), Semester(5)}));
    Run<Panel>(ctx, "better and worse", "student.failing", kAsItIs,
               Follow({Performance(400), Performance(500), Performance(501), Performance(1000), Performance(1001), Performance(499)}));
    Run<Panel>(ctx, "an image that is another by now", "student.failing", kAsItIs, Follow({[](JobWorld &world) {
        for (const uint32_t id : {0x2ea70185u, 0x6ece8347u, 0x8ece8354u})
            static_cast<PanelBitmap &>(world.At({kStudent, kStudies, id})).image = &world.Make<Canvas>("another", 12u, 12u);
        Performance(320)(world);
    }}));
    Run<Panel>(ctx, "both at once", "student.animation.Start", kAsItIs, Follow({[](JobWorld &world) {
        Semester(4)(world);
        Performance(700)(world);
    }}));
    Run<Panel>(ctx, "a longer study", "student.lines.SetImage(buffer", kAsItIs, Follow({Semesters(10), Semesters(2)}));
    for (const int16_t semesters : {1, 3, 7, 162, 163, 164, 500}) {
        for (const int16_t semester : {0, 1, 3, 600}) {
            Run<Panel>(ctx, "semester " + N(semester) + " of " + N(semesters), "student.classBarHost.SetAreaRect(", [=](JobWorld &world) {
                Semesters(semesters)(world);
                Semester(semester)(world);
            }, Follow({Semester(1)}));
        }
    }
    for (const int16_t passing : {-100, 0, 1, 333, 1000, 1200}) {
        Run<Panel>(ctx, "to pass: " + N(passing), "student.passMark.win.MoveTo(", [passing](JobWorld &world) { world.sim.passing = passing; },
                   Follow({}));
    }
    Run<Panel>(ctx, "fewer points to have", "bar", [](JobWorld &world) { world.sim.mostPerformance = 200; }, Follow({Performance(150)}));
    Run<Panel>(ctx, "from the first performance", "student.failing", Performance(-1), Follow({Performance(5)}));
    Run<Panel>(ctx, "another student", "student.animation.Stop", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        Show(call, 1);
        Show(call, 1);
        world.sim.semester = 5;
        Show(call, 1);
        world.sim.classPerformance = 900;
        Show(call, 1);
    });
}

DIFF_TEST(TSWinProcPanelJob_MissingParts, 0x655e2b)
{
    JobStands stands;
    const Tweak examTaken = [](JobWorld &world) { world.sim.studyFlags = 0x20; };
    const auto news = Follow({Semester(4), Performance(700), Semesters(9)});
    for (const uint32_t id : {0x2ea70170u, 0x2ea70171u, 0x2ea70172u, 0x2ea70173u, 0x2ea70174u, 0x2ea70175u, 0x2ea70176u, 0x2ea70177u,
                              0x2ea70178u, 0x2ea70180u, 0x2ea70181u, 0x2ea70182u, 0x2ea70183u, 0x2ea70184u, 0x2ea70185u, 0x2ea70187u,
                              0x2ea7018au, 0x2ecd4029u, 0x6ece8347u, 0x8ece8354u}) {
        Run<Panel>(ctx, "without " + X(id), "student.", [&](JobWorld &world) {
            examTaken(world);
            world.Remove({kStudent, kStudies}, id);
        }, news);
    }
    Run<Panel>(ctx, "without the next levels", "student.shown1.SetAreaRect(", [](JobWorld &world) {
        for (const uint32_t id : {0x2ea70188u, 0x2ea70189u}) world.Remove({kStudent, kStudies}, id);
    }, Follow({Performance(700)}));
    Run<Panel>(ctx, "without step bars", "student.", [](JobWorld &world) { world.noClass.insert(kStepBarClass); }, news);
    Run<Panel>(ctx, "without buffers", "student.", [](JobWorld &world) { world.noClass.insert(kBufferClass); }, news);
    Run<Panel>(ctx, "with buffers that do not start", "Init(", [](JobWorld &world) {
        world.newBuffer = [](Canvas &canvas) { canvas.starts = false; };
    }, news);
    Run<Panel>(ctx, "with buffers that do not lock", "Lock(", [](JobWorld &world) {
        world.newBuffer = [](Canvas &canvas) { canvas.locks = false; };
    }, news);
    for (const uint32_t id : {0x2ea70185u, 0x6ece8347u, 0x8ece8354u}) {
        Run<Panel>(ctx, "without the image of " + X(id), "student.", [id](JobWorld &world) {
            static_cast<PanelBitmap &>(world.At({kStudent, kStudies, id})).image = nullptr;
        }, news);
    }
    Run<Panel>(ctx, "bars without images", "student.", kAsItIs, [&](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        Performance(-1)(world);
        Show(call, 1);
        for (FillBar *bar : world.bars) bar->image = nullptr;
        call->mClassBar = nullptr;
        Show(call, 1);
    });
}

// The animation's end after a semester has changed, by the panel's own messages.
DIFF_TEST(TSWinProcPanelJob_LevelAnimation, 0x655488)
{
    JobStands stands;
    Run<Panel>(ctx, "played", "student.shown2.Hide", kAsItIs, [](PanelCalls &call, JobWorld &world) {
        Start(call, world);
        Show(call, 1);
        for (const int16_t semester : {4, 5}) {
            world.sim.semester = semester;
            Show(call, 0);
            Log("end");
            Log(B(call.Send(3, &world.window, Message(0xad9ddd08, 0x2ea70187))));
        }
    });
}

// Ours alone: 0x657119 divides by the number of semesters.
DIFF_TEST(TSWinProcPanelJob_NoSemesters, 0x655e2b)
{
    JobStands stands;
    JobWorld world(ctx);
    world.sim.semesters = 0;
    Subject<Panel> subject(ctx, Route::kOurs);
    PanelCalls call{ctx, subject, world};
    Start(call, world);
    call.Rva<void>(0x655e2b, call.Page({kStudent, kStudies}), 1u);
    ++ctx.cases;
    // The rest of the page is there; of the progress nothing is.
    if (gLog.empty() || gLog.back() != "student.grade.SetCaption(grade 11)") ctx.Fail("the last is %s", gLog.empty() ? "none" : gLog.back().c_str());
    ++ctx.cases;
    if (call->mClassBar || call->mShownPerformance != -1) ctx.Fail("there is progress");
    call.Detach(&world.window);
}

// Ours alone: 0x657295 and 0x657301 ask a window that is not there for its area.
DIFF_TEST(TSWinProcPanelJob_NoNextLevel, 0x655e2b)
{
    JobStands stands;
    JobWorld world(ctx);
    for (const uint32_t id : {0x2ea70188u, 0x2ea70189u}) world.Remove({kStudent, kStudies}, id);
    Subject<Panel> subject(ctx, Route::kOurs);
    PanelCalls call{ctx, subject, world};
    Start(call, world);
    call.Rva<void>(0x655e2b, call.Page({kStudent, kStudies}), 1u);
    world.sim.semester = 4;
    ForgetLog();
    call.Rva<void>(0x655e2b, call.Page({kStudent, kStudies}), 0u);
    std::vector<std::string> shown;
    for (const std::string &line : gLog)
        if (line.find("student.shown") == 0) shown.push_back(line);
    ++ctx.cases;
    if (shown != std::vector<std::string>{"student.shown1.SetFlag(0x20,0)", "student.shown1.SetVisible(1)",
                                          "student.shown2.SetFlag(0x20,0)", "student.shown2.SetVisible(1)"}) {
        for (const std::string &line : shown) ctx.Fail("%s", line.c_str());
    }
    call.Detach(&world.window);
}
