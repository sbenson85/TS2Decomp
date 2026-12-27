// Differential tests for the live mode panel for a Sim (tests/ui_winproc_live_panel.cpp): what cTSWinProcLivePanel shows of
// the Sim: the bars of mood, aspiration, lifetime aspiration and influence, the clock, and the days left in an age, a
// semester or a vacation. And 0x54af60, the days a vacation is booked for.
//
// Functions: 0x642f3f UpdateSelectedPerson, 0x642b50 UpdateMood, 0x642e42 UpdateLifetimeScore, 0x643131 UpdateAge, 0x643d7c
// UpdateAspirationScore, 0x644069 UpdateSemester, 0x644646 UpdateInfluence, 0x6447fd UpdateVacation, 0x644ab7
// UpdateDaysLeft, 0x54af60 BookedVacationDays.
//
// Narrowings:
//   - 0x643131: the order in which the parts of the ages are shown and hidden (0x64326e to 0x643474) is not compared, see
//     SortAgeWindows. A Sim is of one age, as its person data 0x3a tells: the original asks for each age by itself.
//   - 0x642f3f: with nobody selected 0x64310c asks a null person for the lifetime score; ours asks nobody (ours alone in
//     TSWinProcLivePanel_NobodySelected).
//   - 0x644069: a student who has not graduated is in one of the four years: 0x6442bd takes the bars of any year; ours
//     shows none for another (ours alone in TSWinProcLivePanel_NoSuchYear).
//   - 0x642b50, 0x642e42, 0x643131, 0x644646 and 0x644ab7 leave something in al, which no caller reads (0x63eebe
//     and 0x643123 set their own after them); ours answer nothing.
#include "ui_winproc_live_panel_fx.h"

#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"

using namespace simpanel;

namespace {

void NameBars(Calls &call)
{
    // By what they show, not by the order they were made in.
    const auto name = [](const auto &held, const std::string &label) {
        difftest::NotCounted quiet;
        if (held.Get()) reinterpret_cast<Obj *>(held.Get())->name = label;
    };
    Panel *const panel = call.subject.get();
    name(panel->mAspirationBar, "aspirationBar");
    name(panel->mLifetimeBar, "lifetimeBar");
    name(panel->mGraduateBar, "graduateBar");
    name(panel->mVacationBar, "vacationBar");
    for (int i = 0; i < 5; ++i) name(panel->mInfluenceBars[i], "influenceBar" + N(i));
    for (int i = 0; i < 2; ++i) name(panel->mMoodBars[i], "moodBar" + N(i));
    for (int i = 0; i < 10; ++i) name(panel->mAgeBars[i], "ageBar" + N(i));
    for (int i = 0; i < 4; ++i) {
        for (int half = 0; half < 2; ++half) {
            name(panel->mSemesterBars[i][half], "semesterBar" + N(i) + "." + N(half));
            name(panel->mExamTakenBars[i][half], "examBar" + N(i) + "." + N(half));
        }
    }
}

template <class Scenario>
void RunNamed(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    RunOpen(ctx, what, expected, tweak, [&](Calls &call) {
        NameBars(call);
        scenario(call);
    });
}

const std::pair<const char *, Age> kAges[] = {{"baby", Age::kBaby}, {"toddler", Age::kToddler}, {"child", Age::kChild},
                                              {"teen", Age::kTeen}, {"young adult", Age::kYoungAdult},
                                              {"adult", Age::kAdult}, {"elder", Age::kElder}};
constexpr bool kBools[] = {false, true};

} // namespace

DIFF_TEST(TSWinProcLivePanel_SelectedPerson, 0x642f3f)
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"another one", [](PanelWorld &w) { w.selected = &w.otherSim; }},
        {"no person data", [](PanelWorld &w) { w.sim.infoObj = nullptr; }},
        {"many wants", [](PanelWorld &w) { w.wantSlots = 6; }},
        {"five wants of a student", [](PanelWorld &w) { w.wantSlots = 5, w.sim.age = Age::kYoungAdult; }},
        {"no wants", [](PanelWorld &w) { w.wantsObj = nullptr; }},
        {"no wants panel", [](PanelWorld &w) { w.noClass = {kWantsClass}; }},
        {"no frame animation", [](PanelWorld &w) { w.Remove(kFrameAnimation); }},
        {"platinum, on level 3", [](PanelWorld &w) { w.score = 90, w.level = 3; }},
        {"a forced Sim", [](PanelWorld &w) { w.sim.autonomyForced = true; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool isShown : kBools) {
            RunNamed(ctx, what + std::string(isShown ? ", wants shown" : ""), "updated true", tweak, [&](Calls &call) {
                if (call->mWantsPanel.mPanel) call.PanelAt(-1).shown = isShown;
                call.Do(0x63f678, &Panel::ShowAspirationCallout);
                call.Do(0x63f84f, &Panel::ShowInfluenceCallout);
                call.Do(0x63fa26, &Panel::ShowLifetimeCallout);
                call.Do(0x63fbfd, &Panel::ShowMoodCallout);
                for (int i = 0; i < 2; ++i) {
                    Log("updated " + B(call.Slot<uint32_t>(28)));
                    call.LogState();
                    call.world.sim.data[0xd8] = 0x8005;
                }
            });
        }
    }
    RunNamed(ctx, "another panel for the wants", "updated true", kAsItIs, [](Calls &call) {
        {
            difftest::NotCounted quiet;
            call.PanelAt(-1).faces.erase(0x4d8fb504);
        }
        Log("updated " + B(call.Slot<uint32_t>(28)));
    });
}

// Ours alone: 0x64310c asks a Sim that is not there.
DIFF_TEST(TSWinProcLivePanel_NobodySelected, 0x642f3f)
{
    PanelStands stands;
    PanelWorld world(ctx);
    Subject<Panel> subject(ctx, Route::kOurs);
    Calls call{ctx, subject, world};
    call.Open();
    call->mLifetimeScoreAtSelection = 5;
    call->mWantsFrame = 7;
    world.selected = nullptr;
    ++ctx.cases;
    if (!call->UpdateSelectedPerson() || call->mPerson || call->mLifetimeScoreAtSelection != 5 || call->mWantsFrame != 7)
        ctx.Fail("something is taken from nobody");
    ++ctx.cases;
    if (std::find(gLog.begin(), gLog.end(), "wants.SetNeighbor(0)") == gLog.end()) ctx.Fail("the wants are still somebody's");
}

DIFF_TEST(TSWinProcLivePanel_Mood, 0x642b50)
{
    PanelStands stands;
    const auto update = [](Calls &call, bool force, bool animate) {
        Log("mood " + N(force) + N(animate));
        call.Do(0x642b50, &Panel::UpdateMood, force, animate);
    };
    for (const int32_t open : {-1, 0, 1, 5}) {
        for (const bool showsWants : kBools) {
            for (const bool isPlatinum : kBools) {
                RunNamed(ctx, "open " + N(open) + ", wants " + N(showsWants) + ", platinum " + N(isPlatinum), "mood 11", kAsItIs,
                         [&](Calls &call) {
                    call->mOpenPanel = open;
                    call->mShowsWants = showsWants;
                    call->mIsPlatinum = isPlatinum;
                    for (const float mood : {37.9f, -37.9f, 0.0f, 100.0f}) {
                        call.world.sim.mood = mood;
                        for (const bool animating : kBools) {
                            for (const auto &bar : call->mMoodBars) call.world.BarOf(bar).animating = animating;
                            for (const bool force : kBools)
                                for (const bool animate : kBools) update(call, force, animate);
                        }
                    }
                });
            }
        }
    }
    for (const bool showsWants : kBools) {
        for (int without = 0; without < 7; ++without) {
            RunNamed(ctx, "wants " + N(showsWants) + ", without " + N(without), "mood", kAsItIs, [&](Calls &call) {
                call->mShowsWants = showsWants;
                if (without == 0) call->mPerson = nullptr;
                if (without == 1) call->mMoodHost = nullptr;
                if (without == 2) call->mFoldedMoodHost = nullptr;
                if (without == 3) call->mMoodBars[0] = nullptr;
                if (without == 4) call->mMoodBars[1] = nullptr;
                if (without == 5) call->mPlatinumMoodMarks[0][showsWants] = nullptr;
                if (without == 6) call->mPlatinumMoodMarks[1][showsWants] = nullptr;
                update(call, true, true);
                update(call, false, false);
            });
        }
    }
    // A host that is shown though the other should be.
    RunNamed(ctx, "both are shown", "mood", kAsItIs, [&](Calls &call) {
        for (const uint32_t id : {kMoodHost, kFoldedMoodHost}) {
            Win &host = call.world.WinAt(id);
            difftest::NotCounted quiet;
            host.On<85, 0>([&host](const uint32_t *) { return Log(host.name + " stays"), 0u; });
        }
        for (const bool showsWants : kBools) {
            call->mShowsWants = showsWants;
            update(call, true, false);
        }
    });
}

DIFF_TEST(TSWinProcLivePanel_LifetimeScore, 0x642e42)
{
    PanelStands stands;
    for (int without = 0; without < 6; ++without) {
        RunNamed(ctx, "without " + N(without), "score", kAsItIs, [&](Calls &call) {
            if (without == 1) call->mPerson = nullptr;
            if (without == 2) call->mLifetimeMark = nullptr;
            if (without == 3) call->mLifetimeBar = nullptr;
            if (without == 4) call->mRisenLifetimeImage = nullptr;
            if (without == 5) call->mLifetimeImage = nullptr;
            call->mLifetimeScoreAtSelection = 6000;
            for (const int32_t score : {0, 299, 300, 5999, 6000, 6001, 29999, 30000, 30001, -1, -30000}) {
                call.world.sim.data[0xd8] = static_cast<uint16_t>(score);
                for (const bool animate : kBools) {
                    Log("score " + N(score));
                    call.Do(0x642e42, &Panel::UpdateLifetimeScore, animate);
                }
            }
        });
    }
}

DIFF_TEST(TSWinProcLivePanel_AspirationScore, 0x643d7c)
{
    PanelStands stands;
    RunNamed(ctx, "aspirations", "aspiration", kAsItIs, [](Calls &call) {
        for (const auto &[data, secondary] : {std::pair{1, -1}, {2, 0}, {4, 1}, {0x10, -1}, {0x20, -1}, {0x40, -1}, {0x80, -1},
                                              {0x100, -1}, {0x101, 1}, {0x101, 0x100}, {0, -1}, {0x200, -1}, {6, -1}}) {
            call.world.sim.data[0x2e] = static_cast<uint16_t>(data);
            call.world.secondary = static_cast<int16_t>(secondary);
            Log("aspiration " + X(data) + ", second " + N(secondary));
            call.Do(0x643d7c, &Panel::UpdateAspirationScore, false);
        }
    });
    for (int without = 0; without < 6; ++without) {
        RunNamed(ctx, "scores without " + N(without), "score", kAsItIs, [&](Calls &call) {
            if (without == 1) call->mPlatinumScoreMark = nullptr;
            if (without == 2) call->mAspirationBar = nullptr;
            if (without == 3) call->mPerson = nullptr;
            if (without == 4) call.world.wantsObj = nullptr;
            if (without == 5) call->mGoldAspirationImage = nullptr;
            for (const bool atOnce : kBools) {
                for (const int32_t score : {0, 49, 50, 74, 75, 76, 100, 75, 74, -100}) {
                    call.world.score = score;
                    Log("score " + N(score) + (atOnce ? " at once" : ""));
                    call.Do(0x643d7c, &Panel::UpdateAspirationScore, atOnce);
                    call.LogState();
                }
            }
        });
    }
}

DIFF_TEST(TSWinProcLivePanel_Influence, 0x644646)
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no bars", [](PanelWorld &w) { w.noClass = {kFillBarClass}; }},
        {"no pictures", [](PanelWorld &w) {
             for (int level = 0; level < 5; ++level)
                 for (const uint32_t id : {0xau, 0xbu, 0xeu}) w.Remove(kFirstInfluence + level, id);
         }},
        {"no wants", [](PanelWorld &w) { w.wantsObj = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool atOnce : kBools) {
            for (const bool animate : kBools) {
                RunNamed(ctx, std::string(what) + ", at once " + N(atOnce) + ", animated " + N(animate), "level", tweak,
                         [&](Calls &call) {
                    for (const int32_t level : {0, 1, 4, 5, 9, 2, -1, 3}) {
                        call.world.level = level;
                        call.world.influence = level * 10 + 3;
                        Log("level " + N(level));
                        call.Do(0x644646, &Panel::UpdateInfluence, atOnce, animate);
                        call.LogState();
                    }
                });
            }
        }
    }
    RunNamed(ctx, "nobody", "nothing", kAsItIs, [](Calls &call) {
        call->mPerson = nullptr;
        call.Do(0x644646, &Panel::UpdateInfluence, true, false);
        Log("nothing");
    });
    // Not every bar is there, and the level's may be another one.
    RunNamed(ctx, "one bar less", "level", [](PanelWorld &w) { w.Remove(kFirstInfluence + 2); }, [](Calls &call) {
        for (const int32_t level : {1, 0, 4}) {
            call.world.level = level;
            Log("level");
            call.Do(0x644646, &Panel::UpdateInfluence, false, false);
        }
    });
}

DIFF_TEST(TSWinProcLivePanel_DaysLeft, 0x644ab7)
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"an adult", kAsItIs},
        {"a student", [](PanelWorld &w) { w.sim.age = Age::kYoungAdult; }},
        {"a student in the last hours", [](PanelWorld &w) { w.sim.age = Age::kYoungAdult, w.sim.hours = 5; }},
        {"a young adult without a major", [](PanelWorld &w) { w.sim.age = Age::kYoungAdult, w.sim.majorObj = nullptr; }},
        {"on vacation", [](PanelWorld &w) { w.onVacation = true; }},
        {"a student on vacation", [](PanelWorld &w) { w.onVacation = true, w.sim.age = Age::kYoungAdult; }},
        {"no person data", [](PanelWorld &w) { w.sim.infoObj = nullptr; }},
        {"no neighbourhood", [](PanelWorld &w) { w.placeObj = nullptr; }},
        {"no game", [](PanelWorld &w) {
             w.cells.Set(0x10cc2a8, nullptr);
             w.globals.On<23, 0>([](const uint32_t *) { return 0u; });
         }},
        {"sunday", [](PanelWorld &w) { w.globalOf[0x22] = 6, w.globalOf[0] = 0; }},
        {"no simulator", [](PanelWorld &w) { w.cells.Set(0x10cc2ac, nullptr); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool force : kBools) {
            for (const bool animate : kBools) {
                RunNamed(ctx, what + std::string(", forced ") + N(force) + ", animated " + N(animate), "days", tweak,
                         [&](Calls &call) {
                    for (int i = 0; i < 3; ++i) {
                        Log("days");
                        call.Do(0x644ab7, &Panel::UpdateDaysLeft, force, animate);
                        call.LogState();
                        if (i == 1) ++call.world.sim.data[0x5b], --call.world.sim.hours, --call.world.sim.vacationDays;
                    }
                });
            }
        }
    }
    for (int without = 0; without < 6; ++without) {
        for (const bool isStudent : kBools) {
            RunNamed(ctx, "student " + N(isStudent) + ", without " + N(without), "days", [&](PanelWorld &w) {
                w.sim.age = isStudent ? Age::kYoungAdult : Age::kAdult;
                w.sim.hours = 3;
            }, [&](Calls &call) {
                if (without == 0) call->mPerson = nullptr;
                if (without == 1) call->mBlinkingButton = nullptr;
                if (without == 2) call->mSemesterPart = nullptr;
                if (without == 3) call->mAgeParts = nullptr;
                if (without == 4) call->mVacationPart = nullptr;
                if (without == 5) call->GetPanelEntry(2)->mPanel = nullptr;
                Log("days");
                call.Do(0x644ab7, &Panel::UpdateDaysLeft, true, false);
            });
        }
    }
    // The job panel has the text of the last hours, and shows it anew when it is the open one.
    for (const int16_t hours : {int16_t{6}, int16_t{5}, int16_t{4}}) {
        for (const int32_t open : {-1, 2, 3}) {
            for (int changes = 0; changes < 4; ++changes) {
                RunNamed(ctx, N(hours) + " hours, open " + N(open) + ", changes " + N(changes), "SetShowsCustomText",
                         [&](PanelWorld &w) { w.sim.age = Age::kYoungAdult, w.sim.hours = hours; }, [&](Calls &call) {
                    call->mOpenPanel = open;
                    call.PanelAt(2).textChanges = (changes & 1) != 0;
                    call.PanelAt(2).showChanges = (changes & 2) != 0;
                    call.Do(0x644ab7, &Panel::UpdateDaysLeft, true, false);
                    call.world.sim.age = Age::kAdult;
                    call.Do(0x644ab7, &Panel::UpdateDaysLeft, true, false);
                });
            }
        }
    }
    RunNamed(ctx, "another job panel", "days", kAsItIs, [](Calls &call) {
        {
            difftest::NotCounted quiet;
            call.PanelAt(2).faces.erase(0x27e17d0a);
        }
        Log("days");
        call.Do(0x644ab7, &Panel::UpdateDaysLeft, true, false);
    });
}

DIFF_TEST(TSWinProcLivePanel_Age, 0x643131)
{
    PanelStands stands;
    for (const auto &[label, age] : kAges) {
        for (const int kind : {0, 1, 2, 3}) { // a PlantSim, a servo
            for (const uint32_t flags : {0u, 0x40u, 0x1000u, 0x2000u, 0x3040u, 0xcfbfu}) {
                const Tweak tweak = [&, a = age](PanelWorld &w) {
                    w.sim.age = a;
                    w.sim.SetPlant((kind & 1) != 0);
                    w.sim.servo = (kind & 2) != 0;
                    w.sim.studyFlags = static_cast<uint16_t>(flags);
                    w.sim.honours = 1;
                };
                RunNamed(ctx, label + std::string(", kind ") + N(kind) + ", flags " + X(flags), "age", tweak, [](Calls &call) {
                    for (const auto &[all, left] : {std::pair{20, 7}, {20, 7}, {20, 0}, {3, 9}, {0, 0}, {-1, 5}}) {
                        call.world.sim.data[0x9c] = static_cast<uint16_t>(all);
                        call.world.sim.data[0x5b] = static_cast<uint16_t>(left);
                        for (const bool animate : kBools) {
                            for (const bool force : kBools) {
                                Log("age " + N(all) + "/" + N(left));
                                call.Do(0x643131, &Panel::UpdateAge, force, animate);
                                call.LogState();
                            }
                        }
                    }
                });
            }
        }
    }
    const std::pair<const char *, Tweak> variants[] = {
        {"no bars", [](PanelWorld &w) { w.noClass = {kStepBarClass}; }},
        {"no button", [](PanelWorld &w) { w.Remove(kAgeButton); }},
        {"no part", [](PanelWorld &w) { w.Remove(kAgeWindows[8]), w.Remove(kAgeWindows[3]); }},
        {"no pictures", [](PanelWorld &w) { w.Remove(kAgeWindows[8], 2), w.Remove(kAgeWindows[3], 3); }},
        {"no honours", [](PanelWorld &w) { w.sim.honours = 0; }},
        {"other flags", [](PanelWorld &w) { w.sim.studyFlags = 0x20; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const uint16_t flags : {uint16_t{0x40}, uint16_t{0}}) {
            RunNamed(ctx, what + std::string(", ") + X(flags), "age", tweak, [&](Calls &call) {
                call.world.sim.honours = 0;
                call.world.sim.studyFlags |= flags;
                Log("age");
                call.Do(0x643131, &Panel::UpdateAge, true, true);
                call.Do(0x643131, &Panel::UpdateAge, false, true);
                call.world.sim.studyFlags ^= 0x100; // other flags alone are a change
                call.Do(0x643131, &Panel::UpdateAge, false, true);
                call.LogState();
            });
        }
    }
    for (const bool hasWindow : kBools) {
        Run(ctx, "nobody, window " + N(hasWindow), "nothing", kAsItIs, [&](Calls &call) {
            if (hasWindow) call->mSecond.Assign(&call.world.window);
            else call->mPerson = call.world.sim.As<cITSPerson>();
            call.Do(0x643131, &Panel::UpdateAge, true, true);
            Log("nothing");
            call.LogState();
        });
    }
}

DIFF_TEST(TSWinProcLivePanel_Semester, 0x644069)
{
    PanelStands stands;
    const auto update = [](Calls &call, bool force) {
        Log("semester of " + N(call.world.sim.hours));
        call.Do(0x644069, &Panel::UpdateSemester, force);
        call.LogState();
    };
    const auto name = [](Calls &call) { call->mPersonName.FromChar("Ada"); };
    for (int16_t year = 1; year <= 4; ++year) {
        for (const uint32_t flags : {0u, 0x20u, 0x40u, 0x60u, 0xff9fu}) {
            for (const bool second : kBools) {
                RunNamed(ctx, "year " + N(year) + ", flags " + X(flags) + ", second " + N(second), "semester", [&](PanelWorld &w) {
                    w.sim.year = year;
                    w.sim.semester = static_cast<int16_t>(year * 2 - (second ? 0 : 1));
                    w.sim.studyFlags = static_cast<uint16_t>(flags);
                }, [&](Calls &call) {
                    name(call);
                    for (const int16_t hours : {int16_t{40}, int16_t{40}, int16_t{1}, int16_t{0}, int16_t{-3}, int16_t{2},
                                                int16_t{48}, int16_t{49}, int16_t{72}, int16_t{100}}) {
                        call.world.sim.hours = hours;
                        update(call, false);
                    }
                    update(call, true);
                    call.world.sim.studyFlags ^= 0x100;
                    update(call, false);
                    call.world.sim.semester ^= 1;
                    update(call, false);
                });
            }
        }
    }
    const std::pair<const char *, Tweak> variants[] = {
        {"no bars", [](PanelWorld &w) { w.noClass = {kStepBarClass}; }},
        {"no button", [](PanelWorld &w) { w.Remove(kSemesterButton); }},
        {"the name first", [](PanelWorld &w) { w.Text_(kTexts, 200, 0x11, "%s for %d hours"); }},
        {"no name in the text", [](PanelWorld &w) { w.Text_(kTexts, 200, 0x11, "%d hours"); }},
        {"a long text", [](PanelWorld &w) { w.Text_(kTexts, 200, 0xf, "%d hours, which is a long time to have for one's studies"); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const uint16_t flags : {uint16_t{0}, uint16_t{0x20}, uint16_t{0x40}}) {
            RunNamed(ctx, what + std::string(", ") + X(flags), "semester", tweak, [&](Calls &call) {
                name(call);
                call.world.sim.studyFlags = flags;
                update(call, true);
            });
        }
    }
    for (const bool hasWindow : kBools) {
        Run(ctx, "nobody, window " + N(hasWindow), "semester", kAsItIs, [&](Calls &call) {
            if (hasWindow) call->mSecond.Assign(&call.world.window);
            else call->mPerson = call.world.sim.As<cITSPerson>();
            update(call, true);
        });
    }
}

// Ours alone: 0x6442bd takes the bars of a year there is not.
DIFF_TEST(TSWinProcLivePanel_NoSuchYear, 0x644069)
{
    PanelStands stands;
    for (const int16_t year : {int16_t{0}, int16_t{5}, int16_t{-1}}) {
        PanelWorld world(ctx);
        Subject<Panel> subject(ctx, Route::kOurs);
        Calls call{ctx, subject, world};
        call.Open();
        world.sim.year = year;
        call->UpdateSemester(true);
        ++ctx.cases;
        for (const std::string &line : gLog)
            if (line.rfind("bar", 0) == 0) ctx.Fail("year %d: %s", year, line.c_str());
        if (call->mShownSemesterHours != 40) ctx.Fail("year %d: the hours are not shown", year);
    }
}

DIFF_TEST(TS_BookedVacationDays, 0x54af60)
{
    using Fn = uint16_t(__cdecl *)();
    const Fn original = ctx.Original<Fn>(0x54af60);
    svcfx::AllocatorScope allocator;
    struct Token {
        bool there;
        int16_t category;
        std::vector<int16_t> properties;
    };
    const std::pair<const char *, std::vector<Token>> inventories[] = {
        {"empty", {}},
        {"a booking", {{true, 2, {9, 1, 5}}}},
        {"two", {{true, 2, {0, 1, 7}}, {true, 2, {0, 1, 8}}}},
        {"others first", {{true, 1, {0, 1, 3}}, {true, 2, {0, 2, 4}}, {true, 2, {1}}, {false}, {true, 2, {0, 1, 6}}}},
        {"none", {{true, 1, {0, 1, 3}}, {true, 2, {1, 0, 4}}, {true, 3, {0, 1, 5}}}},
        {"no days", {{true, 2, {0, 1}}, {true, 2, {0, 1, 8}}}},
        {"negative", {{true, 2, {0, 1, -1}}}},
    };
    enum Without { kNothing, kInventory, kNeighborhood, kGame };
    for (const auto &[what, tokens] : inventories) {
        for (const int without : {kNothing, kInventory, kNeighborhood, kGame}) {
            uint16_t days[2];
            for (int side = 0; side < 2; ++side) {
                PanelWorld world(ctx);
                difftest::NotCounted quiet;
                InventoryTokenList list;
                for (const Token &token : tokens) {
                    list.emplace_back();
                    if (!token.there) continue;
                    list.back() = new cTSInventoryToken;
                    list.back()->SetCategory(token.category);
                    for (const int16_t value : token.properties) list.back()->AddProperty(value);
                }
                Obj inventory{"inventory"};
                inventory.On<28, 1>([&](const uint32_t *a) {
                    return U(new (reinterpret_cast<void *>(a[0])) cITSInventory::Iterator(list.begin()));
                });
                inventory.On<29, 1>([&](const uint32_t *a) {
                    return U(new (reinterpret_cast<void *>(a[0])) cITSInventory::Iterator(list.end()));
                });
                const uint32_t lot = without == kGame ? 0 : 7;
                world.neighborhood.On<37, 1>([&, lot](const uint32_t *a) {
                    return without == kInventory || a[0] != lot ? 0u : U(&inventory);
                });
                world.game.On<12, 0>([](const uint32_t *) { return 7u; });
                if (without == kNeighborhood) world.neighborhoodObj = nullptr;
                if (without == kGame) {
                    world.cells.Set(0x10cc2a8, nullptr);
                    world.globals.On<23, 0>([](const uint32_t *) { return 0u; });
                }
                days[side] = side == 0 ? original() : BookedVacationDays();
            }
            ++ctx.cases;
            if (days[0] != days[1]) ctx.Fail("%s, without %d: original %d, ours %d", what, without, days[0], days[1]);
        }
    }
}

DIFF_TEST(TSWinProcLivePanel_Vacation, 0x6447fd)
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no days booked", [](PanelWorld &w) { w.bookedDays = 0; }},
        {"a flag", [](PanelWorld &w) { w.sim.flag3 = true; }},
        {"no bar", [](PanelWorld &w) { w.noClass = {kStepBarClass}; }},
        {"no bar, a flag", [](PanelWorld &w) { w.noClass = {kStepBarClass}, w.sim.flag3 = true; }},
        {"no button", [](PanelWorld &w) { w.Remove(kVacationButton); }},
        {"no button, a flag", [](PanelWorld &w) { w.Remove(kVacationButton), w.sim.flag3 = true; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool isBarShown : kBools) {
            RunNamed(ctx, what + std::string(", bar shown ") + N(isBarShown), "vacation", tweak, [&](Calls &call) {
                for (const auto &[days, force] : {std::pair{3, false}, {3, false}, {3, true}, {0, false}, {-2, false}, {5, false},
                                                  {6, false}, {1, false}}) {
                    call.world.WinAt(kVacationChild).flags = isBarShown ? 1 : 0;
                    call.world.sim.vacationDays = static_cast<int16_t>(days);
                    Log("vacation of " + N(days));
                    call.Do(0x6447fd, &Panel::UpdateVacation, force);
                    call.LogState();
                }
            });
        }
    }
    RunNamed(ctx, "nobody", "nothing", kAsItIs, [](Calls &call) {
        call->mPerson = nullptr;
        call.Do(0x6447fd, &Panel::UpdateVacation, true);
        Log("nothing");
    });
}
