// Differential tests for the live mode panel for a Sim (tests/ui_winproc_live_panel.cpp): what of cTSWinProcLivePanel is
// shown and where, the sub-panels, the part with the wants, the pictures that play over the influence bars, and the callouts.
//
// Functions: 0x63e91a TogglePanel, 0x63e9c9, 0x63f31e and 0x63f292 of the control panel's face, 0x63f372 SelectPanel,
// 0x63f599 ShowWantsPart, 0x63fe52 AnimateInfluenceLevel, 0x640294 Layout, 0x640a68 UpdateRewardButtons, 0x640c90 UpdateRank,
// 0x640d67 AnimateWantsFrame, 0x640f68 ShowWantsFrame, 0x63f678, 0x63f84f, 0x63fa26 and 0x63fbfd (the callouts shown),
// 0x63f24d, 0x63f264, 0x63f27b and 0x5da174 (hidden). Inline in ours: 0x63f144 (the left end that is shown), 0x63f15a (a
// sub-panel's button).
//
// Narrowings:
//   - 0x640294: the windows of the layout are there, as in the game's one script: 0x64071b and its like use them unchecked,
//     as ours.
//   - 0x63ede1, 0x640294: the picture over the wants' frame is there when that changes its width or folds away: 0x63ef6f
//     and 0x64084e use it unchecked, as ours.
//   - 0x63fe52: in the states 5 and 6 the last picture is there: 0x63ff91 hides it unchecked; ours asks (ours alone in
//     TSWinProcLivePanel_LevelWithoutPictures).
//   - 0x640a68: both rows of buttons are there, as every part of the one script: 0x640bdd uses them unchecked.
//   - 0x640c90: the rank window is there: 0x640d30 uses it unchecked, as ours.
//   - 0x63f372: SelectPanel gets kNoPanel or a sub-panel: every caller (0x63f2b4, 0x63e932, 0x63e988, 0x6424f6,
//     0x64255b, 0x640abd) passes one of these.
#include "ui_winproc_live_panel_fx.h"

using namespace simpanel;

namespace {

void LogPlaces(Calls &call)
{
    std::string line = "places:";
    for (Obj *child : call.world.parts->children) {
        const Win &w = *child->win;
        line += " " + w.name + "(" + N(w.left) + "," + N(w.top) + "," + N(w.width) + "," + N(w.height) + "," + N(w.flags & 1) + ")";
    }
    Log(line + ", panel " + N(call.world.window.width));
}

const char *const kPanelNames[] = {"none", "motives", "relationships", "job", "simology", "rewards", "satisfaction"};

} // namespace

DIFF_TEST(TSWinProcLivePanel_NarrowScreen, 0x63e9c9)
{
    PanelStands stands;
    for (const int32_t width : {0x3ff, 0x400, 0x401, 0, 800}) {
        Run(ctx, "a screen of " + N(width), "narrow", [width](PanelWorld &w) { w.main.width = width; }, [](Calls &call) {
            for (int i = 0; i < 2; ++i) {
                call.Face<void>(8, 3);
                call.LogState();
                call.world.main.width = 0x400;
            }
        });
    }
    for (const bool hasManager : {true, false}) {
        Run(ctx, hasManager ? "no main window" : "no windows", "narrow 0", [hasManager](PanelWorld &w) {
            if (hasManager) w.mainWindow = nullptr;
            else w.winMgrService = nullptr, w.cells.Set(0x10f51ac, nullptr);
        }, [](Calls &call) {
            call->mIsScreenNarrow = true;
            call.Face<void>(8, 3);
            call.LogState();
        });
    }
}

DIFF_TEST(TSWinProcLivePanel_SelectPanel, 0x63f372)
{
    PanelStands stands;
    for (const bool showsWants : {true, false}) {
        for (const bool isNarrow : {false, true}) {
            for (const bool sound : {true, false}) {
                RunOpen(ctx, "wants " + N(showsWants) + ", narrow " + N(isNarrow) + ", sound " + N(sound), "SetShown(true)",
                        kAsItIs, [&](Calls &call) {
                    call->mShowsWants = showsWants;
                    call->mIsScreenNarrow = isNarrow;
                    call->mClosedByToggle = true;
                    for (const int32_t index : {-1, 0, 0, 4, 2, 5, -1, 1, 3, 4, -1}) {
                        Log(std::string("select ") + kPanelNames[index + 1]);
                        call.Slot<void>(25, index, sound);
                        call.LogState();
                        LogPlaces(call);
                    }
                });
            }
        }
    }
    for (const uint32_t mode : {2u, 0xbu, 3u}) {
        RunOpen(ctx, "in mode " + S(mode), "open 4", kAsItIs, [&](Calls &call) {
            for (const int32_t index : {4, 1, -1}) {
                call.world.panelMode = mode;
                call.Slot<void>(25, index, true);
                call.LogState();
            }
        });
    }
    const std::pair<const char *, Tweak> variants[] = {
        {"no buttons", [](PanelWorld &w) {
             for (const uint32_t button : kButtonIds) w.Remove(kButtons, button), w.Remove(kFoldedButtons, button);
         }},
        {"no sub-panels", [](PanelWorld &w) { w.noClass = {std::begin(kPanelClasses), std::end(kPanelClasses)}; }},
        {"a high sub-panel", [](PanelWorld &w) { w.scriptHeight = 500, w.scriptWidth = 700; }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpen(ctx, what, "select", tweak, [](Calls &call) {
            for (const int32_t index : {1, 4, -1}) {
                Log("select");
                call.Slot<void>(25, index, true);
                LogPlaces(call);
            }
        });
    }
    RunOpen(ctx, "without its parts", "select", kAsItIs, [](Calls &call) {
        call->mPanelButtons = nullptr;
        call.Slot<void>(25, 1, false);
        call->mFoldedPanelButtons = nullptr;
        call.Slot<void>(25, 2, false);
        call->mSubPanelHost = nullptr;
        Log("select");
        call.Slot<void>(25, 3, false);
        call.world.RemoveToolbar();
        call.Slot<void>(25, 4, false);
        call.LogState();
    });
}

DIFF_TEST(TSWinProcLivePanel_Toggle, 0x63e91a)
{
    PanelStands stands;
    for (const bool showsWants : {true, false}) {
        for (const int32_t open : {-1, 2, 4}) {
            RunOpen(ctx, "wants " + N(showsWants) + ", open " + N(open), "closed 1", kAsItIs, [&](Calls &call) {
                call->mShowsWants = showsWants;
                call.Slot<void>(25, open, false);
                for (int i = 0; i < 3; ++i) {
                    Log("toggle");
                    call.Face<void>(0x14, 3);
                    call.LogState();
                }
            });
        }
    }
}

DIFF_TEST(TSWinProcLivePanel_ControlPanelShows, 0x63f31e) // and 0x63f292
{
    PanelStands stands;
    for (const int32_t open : {-1, 0, 4, 5}) {
        for (const bool showsWants : {true, false}) {
            RunOpen(ctx, "open " + N(open) + ", wants " + N(showsWants), "open " + N(open), kAsItIs, [&](Calls &call) {
                call->mShowsWants = showsWants;
                call->mOpenPanel = open;
                call.LogState();
                call.Face<void>(8, 4);
                call.LogState();
                for (const uint32_t shown : {1u, 0x100u, 0x80u, 0u}) {
                    Log("shown " + X(shown));
                    call.Face<void>(8, 9, shown);
                    call.LogState();
                    call->mOpenPanel = open;
                }
            });
        }
    }
}

DIFF_TEST(TSWinProcLivePanel_Layout, 0x640294)
{
    PanelStands stands;
    for (const bool showsWants : {true, false}) {
        for (const bool second : {false, true}) {
            for (const int32_t open : {-1, 0, 3}) {
                RunOpen(ctx, "wants " + N(showsWants) + ", second end " + N(second) + ", open " + N(open), "panel.SetWidth(",
                        kAsItIs, [&](Calls &call) {
                    call->mShowsWants = showsWants;
                    call->mUsesSecondLeftEnd = second;
                    call->mOpenPanel = open;
                    for (int i = 0; i < 2; ++i) {
                        call.Face<void>(8, 5);
                        LogPlaces(call);
                    }
                    if (open >= 0) call->GetPanelEntry(open)->mPanel = nullptr;
                    call.Face<void>(8, 5);
                });
            }
        }
    }
    Run(ctx, "no window", "laid out", kAsItIs, [](Calls &call) {
        call.Face<void>(8, 5);
        Log("laid out");
    });
}

DIFF_TEST(TSWinProcLivePanel_WantsPart, 0x63f599) // and 0x640f68
{
    PanelStands stands;
    for (const bool isNarrow : {false, true}) {
        for (const int32_t frame : {Panel::kNarrowFrame, Panel::kFrameOpens, Panel::kFrameIsOpen, Panel::kWideFrame}) {
            RunOpen(ctx, "narrow " + N(isNarrow) + ", frame " + N(frame), "wants.Update", kAsItIs, [&](Calls &call) {
                call->mIsScreenNarrow = isNarrow;
                call->mClosedByToggle = true;
                call.Slot<void>(25, 1, false);
                for (const bool show : {true, false, false, true, true}) {
                    call->mWantsFrame = frame;
                    Log("show " + N(show));
                    call.Do(0x63f599, &Panel::ShowWantsPart, show);
                    call.LogState();
                }
            });
        }
    }
    for (int without = 0; without < 6; ++without) {
        RunOpen(ctx, "the frame without " + N(without), "frame ", kAsItIs, [&](Calls &call) {
            if (without == 1) call->mWantsPanel.mPanel = nullptr;
            if (without == 2) call->mWantsFrameAnimation = nullptr;
            if (without == 3) call->mNarrowWantsFrame = nullptr;
            if (without == 4) call->mWideWantsFrame = nullptr;
            if (without == 5) call->mWantsFrameEnd = nullptr;
            for (int32_t frame = 0; frame < 5; ++frame) {
                for (const bool show : {true, false}) {
                    call->mWantsFrame = frame;
                    call.Do(0x640f68, &Panel::ShowWantsFrame, show);
                    call.LogState();
                }
            }
        });
    }
    RunOpen(ctx, "missing sub-panels", "10(1)", kAsItIs, [](Calls &call) {
        call->GetPanelEntry(3)->mPanel = nullptr;
        call.Do(0x63f599, &Panel::ShowWantsPart, true);
    });
}

DIFF_TEST(TSWinProcLivePanel_WantSlots, 0x63ede1) // the message of another number of slots; 0x63fde4
{
    PanelStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"four", kAsItIs},
        {"five", [](PanelWorld &w) { w.wantSlots = 5; }},
        {"none", [](PanelWorld &w) { w.wantSlots = 0; }},
        {"no counts", [](PanelWorld &w) { w.hasCounts = false, w.wantSlots = 9; }},
        {"no wants", [](PanelWorld &w) { w.wantsObj = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool showsWants : {true, false}) {
            for (const bool isPlaying : {true, false}) {
                for (const bool hasAnimation : {true, false}) {
                    RunOpen(ctx, std::string(what) + ", wants " + N(showsWants) + ", playing " + N(isPlaying) + ", animation " +
                                     N(hasAnimation), "frame ", tweak, [&](Calls &call) {
                        call.PanelAt(-1).shown = true;
                        if (!hasAnimation && (!showsWants || call.world.wantSlots > 4)) return Log("frame needs the animation");
                        if (!hasAnimation) call->mWantsFrameAnimation = nullptr;
                        for (int32_t frame = 0; frame < 5; ++frame) {
                            call->mShowsWants = showsWants;
                            call->mWantsFrame = frame;
                            call.world.WinAt(kFrameAnimation).flags = isPlaying ? 1 : 0;
                            Log("answer " + B(call.Send(3, Message(0x8fce6d74, 12))));
                            call.LogState();
                        }
                    });
                }
            }
        }
    }
}

DIFF_TEST(TSWinProcLivePanel_WantsFrameAnimation, 0x640d67)
{
    PanelStands stands;
    for (const bool isShown : {true, false}) {
        for (const bool isRunning : {true, false}) {
            for (const bool isVisible : {true, false}) {
                for (int without = 0; without < 6; ++without) {
                    RunOpen(ctx, "shown " + N(isShown) + ", running " + N(isRunning) + ", visible " + N(isVisible) + ", without " +
                                     N(without), "frame ", kAsItIs, [&](Calls &call) {
                        call.PanelAt(-1).shown = isShown;
                        if (without == 1) call->mWantsFrameAnimation = nullptr;
                        if (without == 2) call->mNarrowWantsFrame = nullptr;
                        if (without == 3) call->mWideWantsFrame = nullptr;
                        if (without == 4) call->mWantsFrameEnd = nullptr;
                        if (without == 5) call->mWantsPanel.mPanel = nullptr;
                        for (int32_t frame = 0; frame < 5; ++frame) {
                            call->mWantsFrame = frame;
                            auto &animation = static_cast<Picture &>(call.world.At(kFrameAnimation));
                            animation.running = isRunning;
                            animation.window.flags = isVisible ? 1 : 0;
                            call.Do(0x640d67, &Panel::AnimateWantsFrame);
                            call.LogState();
                        }
                    });
                }
            }
        }
    }
    RunOpen(ctx, "another panel", "frame 3", kAsItIs, [](Calls &call) {
        call.PanelAt(-1).shown = true;
        {
            difftest::NotCounted quiet;
            call.PanelAt(-1).faces.erase(0x4d8fb504);
        }
        call->mWantsFrame = Panel::kFrameIsOpen;
        call.Do(0x640d67, &Panel::AnimateWantsFrame);
        call.LogState();
    });
}

DIFF_TEST(TSWinProcLivePanel_InfluenceLevel, 0x63fe52)
{
    PanelStands stands;
    const auto step = [](Calls &call, bool running) {
        for (int level = 0; level < 5; ++level)
            for (uint32_t id = 0xa; id < 0x10; ++id)
                if (Obj *const bar = call.world.window.Find(kFirstInfluence + level, true))
                    if (Obj *const picture = bar->win->Find(id, true)) static_cast<Picture *>(picture)->running = running;
        call.Do(0x63fe52, &Panel::AnimateInfluenceLevel);
        call.LogState();
    };
    for (const auto &[from, to] : {std::pair{0, 1}, {0, 4}, {4, 0}, {3, 2}, {2, 2}}) {
        RunOpen(ctx, "from " + N(from) + " to " + N(to), "level ", kAsItIs, [&](Calls &call) {
            call->mShownInfluenceLevel = from;
            call->mInfluenceLevel = to;
            for (int i = 0; i < 16; ++i) {
                step(call, true); // nothing goes on while a picture plays
                step(call, false);
            }
        });
    }
    for (int32_t state = 0; state < 7; ++state) {
        RunOpen(ctx, "state " + N(state), "level ", [](PanelWorld &w) {
            w.Remove(kFirstInfluence + 3); // a bar less
            for (const uint32_t id : {0xcu, 0xeu, 0xfu, 0xbu}) w.Remove(kFirstInfluence + 1, id);
        }, [&](Calls &call) {
            for (const auto &[shown, level] : {std::pair{2, 1}, {2, 4}, {1, 0}, {1, 2}, {3, 4}, {1, 1}}) {
                call->mShownInfluenceLevel = shown;
                call->mInfluenceLevel = level;
                call->mLevelState = state;
                step(call, false);
            }
        });
    }
}

// Ours alone: 0x63ff91 hides a picture that is not there.
DIFF_TEST(TSWinProcLivePanel_LevelWithoutPictures, 0x63fe52)
{
    PanelStands stands;
    PanelWorld world(ctx);
    for (uint32_t id = 0xa; id < 0x10; ++id) world.Remove(kFirstInfluence + 1, id);
    Subject<Panel> subject(ctx, Route::kOurs);
    Calls call{ctx, subject, world};
    call.Open();
    for (const int32_t state : {5, 6}) {
        call->mShownInfluenceLevel = call->mInfluenceLevel = 1;
        call->mLevelState = state;
        call->AnimateInfluenceLevel();
        ++ctx.cases;
        if (call->mLevelState != Panel::kLevelStill) ctx.Fail("state %d stays", state);
    }
}

DIFF_TEST(TSWinProcLivePanel_Rank, 0x640c90)
{
    PanelStands stands;
    RunOpen(ctx, "ranks", "rank0xc0a4.SetVisible(1)", kAsItIs, [](Calls &call) {
        for (const int32_t rank : {2, 2, 0, 1, 3, 4, 5, -1, 0x10002}) {
            call.world.sim.rank = rank;
            call.Do(0x640c90, &Panel::UpdateRank);
            call.LogState();
        }
        call->mPerson = nullptr;
        call.world.sim.rank = 3;
        call.Do(0x640c90, &Panel::UpdateRank);
        call.LogState();
        call->mRankWindow = nullptr;
        call.Do(0x640c90, &Panel::UpdateRank);
        call.LogState();
    });
    RunOpen(ctx, "a mark is missing", "rank0xc0a4.SetVisible(0)", [](PanelWorld &w) { w.Remove(kRankWindow, 0xc0a1); },
            [](Calls &call) {
        call.world.sim.rank = 1;
        call.Do(0x640c90, &Panel::UpdateRank);
    });
}

DIFF_TEST(TSWinProcLivePanel_RewardButtons, 0x640a68)
{
    PanelStands stands;
    for (const bool flag3 : {true, false}) {
        for (const bool forced : {true, false}) {
            for (const int32_t open : {-1, 1, 4, 5}) {
                RunOpen(ctx, "flag " + N(flag3) + ", forced " + N(forced) + ", open " + N(open), "updated",
                        [&](PanelWorld &w) { w.sim.flag3 = flag3, w.sim.autonomyForced = forced; }, [&](Calls &call) {
                    call.Slot<void>(25, open, true);
                    ForgetLog();
                    // Hidden or not to be used, the buttons come back.
                    for (const uint32_t flags : {3u, 2u, 1u, 0u}) {
                        for (const uint32_t row : {kButtons, kFoldedButtons})
                            call.world.WinAt(row).Find(kButtonIds[4], true)->win->flags = row == kButtons ? flags : flags ^ 1;
                        call.Do(0x640a68, &Panel::UpdateRewardButtons);
                        Log("updated");
                        call.LogState();
                    }
                });
            }
        }
    }
    RunOpen(ctx, "nobody", "updated", kAsItIs, [](Calls &call) {
        call->mPerson = nullptr;
        call.Do(0x640a68, &Panel::UpdateRewardButtons);
        Log("updated");
    });
}

DIFF_TEST(TSWinProcLivePanel_Callouts, 0x63f678) // and 0x63f84f, 0x63fa26, 0x63fbfd, 0x63f24d, 0x63f264, 0x63f27b, 0x5da174
{
    PanelStands stands;
    const auto show = [](Calls &call) {
        call.Do(0x63f678, &Panel::ShowAspirationCallout);
        call.Do(0x63f84f, &Panel::ShowInfluenceCallout);
        call.Do(0x63fa26, &Panel::ShowLifetimeCallout);
        call.Do(0x63fbfd, &Panel::ShowMoodCallout);
    };
    const auto hide = [](Calls &call) {
        call.Do(0x63f24d, &Panel::HideAspirationCallout);
        call.Do(0x63f264, &Panel::HideInfluenceCallout);
        call.Do(0x63f27b, &Panel::HideMoodCallout);
        call.Do(0x5da174, &Panel::HideLifetimeCallout);
    };
    const std::pair<const char *, Tweak> variants[] = {
        {"all there", kAsItIs},
        {"no windows load", [](PanelWorld &w) { w.calloutsLoad = false; }},
        {"no anchors", [](PanelWorld &w) {
             for (const uint32_t id : {0xcd8b8b20u, 0x8e9b1ab7u, 0x8e9b1ab8u, 0x4906480du}) w.Remove(id);
         }},
        {"no triggers", [](PanelWorld &w) {
             for (const uint32_t id : {kAspirationTrigger, kInfluenceTrigger, kLifetimeTrigger, kMoodTrigger + 1}) w.Remove(id);
         }},
        {"the wide frame is hidden", [](PanelWorld &w) { w.WinAt(kWideFrame).flags = 0; }},
        {"no wide frame", [](PanelWorld &w) { w.Remove(kWideFrame); }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpen(ctx, what, "new aspiration callout(0), 0xc0 bytes", tweak, [&](Calls &call) {
            hide(call);
            for (const bool showsWants : {true, false}) {
                call->mShowsWants = showsWants;
                show(call);
                Log("hide");
                hide(call);
            }
            call.LogHeld();
        });
    }
    Run(ctx, "no window", "shown", kAsItIs, [&](Calls &call) {
        show(call);
        Log("shown");
        call.LogHeld();
    });
}
