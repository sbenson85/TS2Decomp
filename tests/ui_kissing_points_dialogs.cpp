// Differential tests for the dialogs of the rewards that a code unlocks ("kissing points"):
//   - cTSKissingPointsCodesDialog          (0x1c bytes, vtable 0xdecf0c, +0x14 0xdecf8c): the codes the player has
//   - cTSKissingPointsCodesGrid            (0x170 bytes, vtable 0xe02fe8, +8 0xe030a8, +0xc 0xe030bc): its list
//   - cTSKissingPointsCodeThumbnail        (0x48 bytes, vtable 0xe030d0): a cell of the list
//   - cTSKissingPointsEnterCodeDialog      (0x18 bytes, vtable 0xe00644, +0x14 0xe006c4)
//   - cTSKissingPointsPersonalStringDialog (0x1c bytes, vtable 0xe0365c, +0x14 0xe036dc)
//   - kissing_points::ShowMessage          (0x7b255d), which their messages go through
//
// The world is tests/ui_kissing_points_dialogs_fx.h. None of the classes has hook rows of its own: every object is made by
// our code, so the third route (tests/ui_inventory_routes.h) only shows that the game's bodies run on our objects.
//
// Narrowings:
//   - Getters are not logged, so neither their number nor their order is compared: they change nothing (0x7d9ade and 0x7d9b25
//     ask a reward for its picture and its text, for instance).
//   - 0x7d9aa1: whether the rewards service is asked for when the cell has no control for the code is not compared: 0x7d9b8c
//     asks for it before 0x7d9ba5 looks at the control.
#include "ui_kissing_points_dialogs_fx.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

using namespace kissfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSKissingPointsCodesDialog+0", CodesDialog::kOriginalVTable, &CodesDialog::OwnVTable},
    {"cTSKissingPointsCodesDialog+20", CodesDialog::kOriginalFaceVTable, &CodesDialog::OwnFaceVTable},
    {"cTSKissingPointsEnterCodeDialog+0", EnterDialog::kOriginalVTable, &EnterDialog::OwnVTable},
    {"cTSKissingPointsEnterCodeDialog+20", EnterDialog::kOriginalFaceVTable, &EnterDialog::OwnFaceVTable},
    {"cTSKissingPointsPersonalStringDialog+0", TextDialog::kOriginalVTable, &TextDialog::OwnVTable},
    {"cTSKissingPointsPersonalStringDialog+20", TextDialog::kOriginalFaceVTable, &TextDialog::OwnFaceVTable},
    {"cTSKissingPointsCodeThumbnail+0", CodeCell::kOriginalVTable, &CodeCell::OwnVTable},
    {"cTSKissingPointsCodesGrid+0", CodesGrid::kOriginalVTable, &CodesGrid::OwnVTable},
    {"cTSKissingPointsCodesGrid+8", CodesGrid::kOriginalGridVTable, &CodesGrid::OwnGridVTable},
    {"cTSKissingPointsCodesGrid+12", CodesGrid::kOriginalMsgTargetVTable, &CodesGrid::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const KissingBuild kThree = [](KissingParts &parts) { parts.AddThree(); };
KissingBuild ThreeAnd(const KissingBuild &build)
{
    return [build](KissingParts &parts) {
        parts.AddThree();
        build(parts);
    };
}

// Which of the class's tables a new object has.
template <class T> void LogTables(const T &object)
{
    for (const FaceTable &face : FactsFor<T>().faces)
        Log("table at +" + Count(face.offset) + ": " + N(vtpair::IsTable(vtpair::WordAt(&object, face.offset), face.rva)));
}
void LogDialog(const cTSWinProcBaseUIDialog &dialog)
{
    Log("window " + NameOf(U(dialog.mWindow.mObject)) + ", controls " + N(static_cast<bool>(dialog.mControls)) + ", running " +
        N(dialog.mIsRunning));
}
template <class T> void Load(Tested<T> &dialog)
{
    Log("loaded " + N(dialog.Member(0x7baac4, &cTSWinProcBaseUIDialog::LoadWindow)));
}
template <class T> void RunDialog(Tested<T> &dialog)
{
    Log("ran " + N(dialog.template CallFace<bool>(kDialogFace, 3)));
}

// ---- the messages ----------------------------------------------------------------------------------------------------

DIFF_TEST(KissingPoints_ShowMessage, 0x7b255d)
{
    using MessageFn = bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    struct Texts {
        uint32_t words[6];
    };
    const Texts cases[] = {{{0xe6, 0xc, kissing_points::kTexts, 0, 0, 0}},
                           {{0xd7, 0xe, 0x7f3a262a, 0xe6, 0xe, kissing_points::kTexts}},
                           {{0x10e6, 0xe, kissing_points::kTexts, 0xe6, 0x100c, kissing_points::kTexts}}};
    KissingStands stands;
    for (const bool hasToolbar : {true, false}) {
        for (const Texts &texts : cases) {
            const uint32_t *const w = texts.words;
            std::vector<std::string> original;
            for (const bool isOriginal : {true, false}) {
                InventoryWorld world(ctx);
                KissingParts parts(world);
                if (!hasToolbar) world.cells.Set(0x10cc28c, nullptr);
                gLog.clear();
                const bool shown = isOriginal
                                       ? ctx.Original<MessageFn>(0x7b255d)(&world, w[0], w[1], w[2], w[3], w[4], w[5])
                                       : kissing_points::ShowMessage(w[0], w[1], w[2], w[3], w[4], w[5]);
                Log("shown " + N(shown));
                world.LogReferences();
                if (isOriginal) {
                    original = gLog;
                    Expect(ctx, hasToolbar, shown, "message shown");
                } else {
                    SameLogs(ctx, "message", original, gLog);
                }
            }
        }
    }
}

// ---- the dialog that asks for a code ---------------------------------------------------------------------------------

DIFF_TEST(cTSKissingPointsEnterCodeDialog_Lifetime, 0x7bfec6)
{
    KissingStands stands;
    FactsFor<EnterDialog>(); // made outside the count of blocks
    CheckLifetime<EnterDialog>(
        ctx, "enter code",
        [](EnterDialog &dialog, World &world) {
            dialog.mWindow.Assign(&world.Make<Obj>("itsWindow"));
            Fill(world, dialog.mControls, "itsControls");
        },
        [](const EnterDialog &dialog) { LogTables(dialog), LogDialog(dialog); });
    CompareKissing<EnterDialog>(
        ctx, "enter code script", "script 0xfeed3204", kNothing,
        [](Tested<EnterDialog> &dialog, KissingParts &) { Log("script " + X(dialog.Call<uint32_t>(25))); }); // slot 25, 0x7bff0b
}
DIFF_TEST(cTSKissingPointsEnterCodeDialog_DeletingDestructor, 0x7bfeec)
{
    KissingStands stands;
    CheckDeleting<EnterDialog>(ctx, "enter code",
                               [](EnterDialog &dialog, World &world) { Fill(world, dialog.mControls, "itsControls"); });
}
DIFF_TEST(cTSKissingPointsEnterCodeDialog_QueryInterface, 0x7d9f97)
{
    KissingStands stands;
    CheckInterfaces<EnterDialog>(ctx, "enter code", {EnterDialog::kIid, TextDialog::kIid, CodesDialog::kIid});
}

DIFF_TEST(cTSKissingPointsEnterCodeDialog_OnCommandA, 0x7d9e9d)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<EnterDialog>(ctx, "enter code: " + what, expected, build,
                                    [](Tested<EnterDialog> &dialog, KissingParts &parts) {
                                        parts.world.modal = [&parts] {
                                            Press(parts.enterWindow, kAccept);
                                            Press(parts.enterWindow, kCancel);
                                            Press(parts.enterWindow, 0x77);
                                        };
                                        Load(dialog);
                                        LogDialog(*dialog.get());
                                        RunDialog(dialog);
                                        LogDialog(*dialog.get());
                                    });
    };
    run("a good one", "RedeemCode(ABC-12)", kNothing);
    run("a bad one", "message 12", [](KissingParts &parts) { parts.rewards.redeems = false; });
    run("no toolbar for the message", "RedeemCode", [](KissingParts &parts) {
        parts.rewards.redeems = false;
        parts.world.cells.Set(0x10cc28c, nullptr);
    });
    run("a long one", "RedeemCode(A LONG", [](KissingParts &parts) {
        parts.enterEdit.text.mString = "a long code, longer than a short string";
    });
    run("no service", "winMgr.SendInputEvent", [](KissingParts &parts) { parts.TakeServiceAway(); });
    run("the service from the framework", "RedeemCode",
        [](KissingParts &parts) { parts.world.cells.Set(kRewardsCell, nullptr); });
    run("no line of text", "winMgr.SendInputEvent", [](KissingParts &parts) { parts.enterPanel.children.clear(); });
    run("cancelled", "ran 0", [](KissingParts &parts) { parts.dialogs.answer = 0; });
    run("no window", "loaded 0", [](KissingParts &parts) { parts.world.scriptsLoad = false; });
}

// ---- the dialog that asks for a reward's text ------------------------------------------------------------------------

DIFF_TEST(cTSKissingPointsPersonalStringDialog_Lifetime, 0x7dc929)
{
    KissingStands stands;
    FactsFor<TextDialog>();
    CheckLifetime<TextDialog>(
        ctx, "reward's text",
        [](TextDialog &dialog, World &world) {
            dialog.mWindow.Assign(&world.Make<Obj>("itsWindow"));
            Fill(world, dialog.mControls, "itsControls");
            Fill(world, dialog.mReward, "itsReward");
        },
        [](const TextDialog &dialog) { LogTables(dialog), LogDialog(dialog), Log(Names({dialog.mReward.Get()})); });
    CompareKissing<TextDialog>(
        ctx, "reward's text script", "script 0xfeed3202", kNothing,
        [](Tested<TextDialog> &dialog, KissingParts &) { Log("script " + X(dialog.Call<uint32_t>(25))); }); // slot 25, 0x7dc9d6
}
DIFF_TEST(cTSKissingPointsPersonalStringDialog_Destructor, 0x7dc966)
{
    KissingStands stands;
    CompareKissing<TextDialog>(ctx, "reward's text let go", "reward5 released", kThree,
                               [](Tested<TextDialog> &dialog, KissingParts &parts) {
                                   const std::vector<Reward *> &rewards = parts.rewards.list;
                                   gLogReleases = true;
                                   for (Reward *reward : {rewards[0], rewards[1], rewards[1]})
                                       dialog.CallFace<void>(kDialogFace, 4, reward);
                                   dialog.CallFace<void>(kDialogFace, 4, static_cast<Reward *>(nullptr));
                                   dialog.CallFace<void>(kDialogFace, 4, rewards[2]);
                                   Log(Names({dialog->mReward.Get()}));
                                   gLogReleases = false;
                               });
}
DIFF_TEST(cTSKissingPointsPersonalStringDialog_DeletingDestructor, 0x7dc9b7)
{
    KissingStands stands;
    CheckDeleting<TextDialog>(ctx, "reward's text",
                              [](TextDialog &dialog, World &world) { Fill(world, dialog.mReward, "itsReward"); });
}
DIFF_TEST(cTSKissingPointsPersonalStringDialog_QueryInterface, 0x7dcb25)
{
    KissingStands stands;
    CheckInterfaces<TextDialog>(ctx, "reward's text", {EnterDialog::kIid, TextDialog::kIid, CodesDialog::kIid});
}

DIFF_TEST(cTSKissingPointsPersonalStringDialog_OnCommandA, 0x7dc9dc)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build,
                         bool hasReward = true) {
        CompareKissing<TextDialog>(ctx, "reward's text: " + what, expected, ThreeAnd(build),
                                   [hasReward](Tested<TextDialog> &dialog, KissingParts &parts) {
                                       parts.world.modal = [&parts] {
                                           Press(parts.textWindow, kAccept);
                                           Press(parts.textWindow, kCancel);
                                       };
                                       Reward &reward = *parts.rewards.list[1];
                                       Load(dialog);
                                       if (hasReward) dialog.CallFace<void>(kDialogFace, 4, &reward);
                                       RunDialog(dialog);
                                       LogDialog(*dialog.get());
                                       Log("code " + std::string(reward.code.ToChar()));
                                   });
    };
    run("a good one", "reward6.SetCode(kept 6)", kNothing);
    run("a bad one", "bad text", [](KissingParts &parts) { parts.rewards.isValid = false; });
    run("not saved", "message 14", [](KissingParts &parts) { parts.rewards.saves = false; });
    run("no service", "winMgr.SendInputEvent", [](KissingParts &parts) { parts.TakeServiceAway(); });
    run("no line of text", "winMgr.SendInputEvent", [](KissingParts &parts) { parts.textPanel.children.clear(); });
    run("no reward", "winMgr.SendInputEvent", kNothing, false);
    run("cancelled", "ran 0", [](KissingParts &parts) { parts.dialogs.answer = 0; });
}

// ---- a cell of the list ----------------------------------------------------------------------------------------------

void LogCell(const CodeCell &cell)
{
    Log(Names({cell.mWindow.Get(), cell.mReward.Get(), cell.mNameText.Get(), cell.mCodeText.Get(), cell.mIcon.Get()}) + " at " +
        N(static_cast<int32_t>(cell.mIndex)) + " with '" + cell.mCodeFormat.ToChar() + "'");
}
void Show(Tested<CodeCell> &cell, uint32_t index, Reward *reward)
{
    cell.Member(0x7d9ce9, &CodeCell::SetReward, index, reinterpret_cast<cITSTradeableRewardInfo *>(reward));
}

// And the destructor, 0x7d9845.
DIFF_TEST(cTSKissingPointsCodeThumbnail_Lifetime, 0x7d9792)
{
    KissingStands stands;
    FactsFor<CodeCell>();
    CheckLifetime<CodeCell>(
        ctx, "cell",
        [](CodeCell &cell, World &world) {
            Fill(world, cell.mWindow, "itsWindow");
            Fill(world, cell.mPicture, "itsPicture");
            Fill(world, cell.mButton, "itsButton");
            Fill(world, cell.mReward, "itsReward");
            Fill(world, cell.mNameText, "itsName");
            Fill(world, cell.mCodeText, "itsCode");
            Fill(world, cell.mIcon, "itsIcon");
            cell.mCodeFormat.mString = "a format that does not fit in the string itself";
        },
        [](const CodeCell &cell) { LogTables(cell), LogCell(cell); });
}
DIFF_TEST(cTSKissingPointsCodeThumbnail_DeletingDestructor, 0x7d9937)
{
    KissingStands stands;
    CheckDeleting<CodeCell>(ctx, "cell", [](CodeCell &cell, World &world) { Fill(world, cell.mIcon, "itsIcon"); });
}
DIFF_TEST(cTSKissingPointsCodeThumbnail_QueryInterface, 0x7d9a39)
{
    KissingStands stands;
    CompareKissing<CodeCell>(
        ctx, "cell interfaces", "known 1", kNothing, [](Tested<CodeCell> &cell, KissingParts &) {
            const uint32_t iids[] = {CodeCell::kIID, GridThumbnail::kIID, CodesGrid::kIID, cIGZWinProc::kIid, 1, 0x999};
            for (const uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = cell.Call<bool>(0, iid, &out);
                Log(X(iid) + " known " + N(known) + (known ? " here " + N(out == cell.get()) : " " + X(U(out))));
                // cRZWinProc4's own are written without a look.
                if (iid == CodeCell::kIID || iid == GridThumbnail::kIID)
                    Log("without out " + N(cell.Call<bool>(0, iid, static_cast<void **>(nullptr))));
            }
            Log("references " + Count(cell.Call<uint32_t>(1)));
        });
}

const std::pair<const char *, KissingBuild> kCellWindows[] = {
    {"whole", kNothing},
    {"no name", [](KissingParts &parts) { parts.cellHasName = false; }},
    {"no code", [](KissingParts &parts) { parts.cellHasCode = false; }},
    {"no icon", [](KissingParts &parts) { parts.cellHasIcon = false; }},
};
// Attaches the cell to a window made for it.
Win &AttachCell(Tested<CodeCell> &cell, KissingParts &parts)
{
    Win &window = parts.world.AddPanel().window;
    Attach(cell, &window);
    LogCell(*cell.get());
    return window;
}

DIFF_TEST(cTSKissingPointsCodeThumbnail_OnGenMessage5, 0x7d9d8b)
{
    KissingStands stands;
    for (const auto &[name, build] : kCellWindows) {
        CompareKissing<CodeCell>(ctx, std::string("cell attached: ") + name, "attached 1", build,
                                 [](Tested<CodeCell> &cell, KissingParts &parts) {
                                     Attach(cell, nullptr);
                                     LogCell(*cell.get());
                                     Win &window = AttachCell(cell, parts);
                                     AttachCell(cell, parts); // and to another
                                     Detach(cell, &window);
                                     LogCell(*cell.get());
                                 });
    }
}

DIFF_TEST(cTSKissingPointsCodeThumbnail_Update, 0x7d9aa1)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<CodeCell>(ctx, "cell shows: " + what, expected, ThreeAnd(build),
                                 [](Tested<CodeCell> &cell, KissingParts &parts) {
                                     AttachCell(cell, parts);
                                     cell.Member(0x7d9aa1, &CodeCell::Update); // no reward yet
                                     for (Reward *reward : parts.rewards.list) {
                                         Show(cell, reward->id * 2, reward);
                                         Log("item " + N(cell.Call<uint32_t>(25)));
                                     }
                                     cell.Member(0x7d9aa1, &CodeCell::Update);
                                     Show(cell, 3, nullptr);
                                     LogCell(*cell.get());
                                 });
    };
    for (const auto &[name, build] : kCellWindows) run(name, "attached 1", build);
    run("the texts", "SetCaption(Red Lamp)", kNothing);
    run("the code", "SetCaption(Code: <c-5>)", kNothing);
    run("no picture", "LoadUIImage", [](KissingParts &parts) { parts.world.missingImages = {0x9005, 0x9007}; });
    run("no codes", "MakeCode", [](KissingParts &parts) { parts.rewards.makesCodes = false; });
    run("no service", "SetCaption(Red Lamp)", [](KissingParts &parts) { parts.TakeServiceAway(); });
    run("no format", "SetCaption(plain)", [](KissingParts &parts) { parts.codeFormat = "plain"; });
}
DIFF_TEST(cTSKissingPointsCodeThumbnail_SetReward, 0x7d9ce9)
{
    KissingStands stands;
    CompareKissing<CodeCell>(ctx, "cell's reward", "reward5 released", ThreeAnd([](KissingParts &parts) { parts.TakeServiceAway(); }),
                             [](Tested<CodeCell> &cell, KissingParts &parts) {
                                 gLogReleases = true;
                                 for (const uint32_t at : {0u, 1u, 1u, 2u}) {
                                     Show(cell, at + 40, parts.rewards.list[at]);
                                     LogCell(*cell.get());
                                 }
                                 gLogReleases = false;
                             });
}

DIFF_TEST(cTSKissingPointsCodeThumbnail_OnCommand, 0x7d9e50)
{
    KissingStands stands;
    CompareKissing<CodeCell>(ctx, "cell's commands", "runs textWindow", kThree,
                             [](Tested<CodeCell> &cell, KissingParts &parts) {
                                 constexpr uint32_t kChange = CodeCell::kChangeButton;
                                 Win &window = AttachCell(cell, parts);
                                 Show(cell, 1, parts.rewards.list[0]);
                                 Tell(cell, 13, &window, 3, kSignal, kChange);
                                 Tell(cell, 13, &window, 3, kSignal + 1, kChange);
                                 for (const uint32_t button : {kChange + 1, 3u, 0xa003u})
                                     Tell(cell, 13, &window, 3, kSignal, button);
                             });
}
DIFF_TEST(cTSKissingPointsCodeThumbnail_ChangeText, 0x7d99aa)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<CodeCell>(ctx, "cell's text: " + what, expected, ThreeAnd(build),
                                 [](Tested<CodeCell> &cell, KissingParts &parts) {
                                     parts.world.modal = [&parts] { Press(parts.textWindow, kAccept); };
                                     AttachCell(cell, parts);
                                     Show(cell, 1, parts.rewards.list[0]);
                                     Log("changed " + N(cell.Member(0x7d99aa, &CodeCell::ChangeText)));
                                 });
    };
    run("changed", "SetCaption(kept 5 Lamp)", kNothing);
    run("no window", "changed 1", [](KissingParts &parts) { parts.world.scriptsLoad = false; });
}

// ---- the list --------------------------------------------------------------------------------------------------------

void LogGrid(const CodesGrid &grid)
{
    std::string line = Names({grid.mWindow.Get(), grid.mService.Get()}) + ", rewards";
    for (const TradeableRewardRef &reward : grid.mRewards) line += " " + NameOf(U(reward.Get()));
    Log(line + ", cells " + Count(grid.mCells.size()));
}

// And the destructor, 0x7d98d1.
DIFF_TEST(cTSKissingPointsCodesGrid_Lifetime, 0x7d97d9)
{
    KissingStands stands;
    FactsFor<CodesGrid>();
    CheckLifetime<CodesGrid>(
        ctx, "list",
        [](CodesGrid &grid, World &world) {
            Fill(world, grid.mWindow, "itsWindow");
            Fill(world, grid.mService, "itsService");
            for (const char *name : {"first", "second"})
                grid.mRewards.push_back(TradeableRewardRef(world.Make<Obj>(name).As<cITSTradeableRewardInfo>()));
        },
        [](const CodesGrid &grid) { LogTables(grid), LogGrid(grid); });
    // With a window, whose procedure it becomes.
    const auto run = [&](const std::string &what, const KissingBuild &build) {
        CompareKissing<CodesGrid>(
            ctx, "list on a window: " + what, "its procedure 1",
            [&](KissingParts &parts) {
                parts.AddThree();
                build(parts);
                KissingParts::sGridHost = U(&parts.world.grid.gen);
            },
            [](Tested<CodesGrid> &grid, KissingParts &parts) {
                Log("its procedure " + N(parts.world.grid.proc == grid.get()));
                LogGrid(*grid.get());
                CallSlot<bool>(&parts.world.grid, 5);
                LogGrid(*grid.get());
            });
    };
    run("whole", kNothing);
    run("no service", [](KissingParts &parts) { parts.TakeServiceAway(); });
}
DIFF_TEST(cTSKissingPointsCodesGrid_DeletingDestructor, 0x7d9956)
{
    KissingStands stands;
    CheckDeleting<CodesGrid>(ctx, "list", [](CodesGrid &grid, World &world) { Fill(world, grid.mService, "itsService"); });
}
DIFF_TEST(cTSKissingPointsCodesGrid_QueryInterface, 0x7d9a63)
{
    KissingStands stands;
    CheckInterfaces<CodesGrid>(ctx, "list", {CodesGrid::kIID, CodeCell::kIID, cTSWinProcGrid::kIID, cIGZMessageTarget::kIid});
}

DIFF_TEST(cTSKissingPointsCodesGrid_OnGenMessage, 0x7d9e1d)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<CodesGrid>(ctx, "list attached: " + what, expected, build,
                                  [](Tested<CodesGrid> &grid, KissingParts &parts) {
                                      Attach(grid, nullptr);
                                      LogGrid(*grid.get());
                                      Attach(grid, &parts.world.grid);
                                      LogGrid(*grid.get());
                                      Detach(grid, &parts.world.grid); // slot 7, 0x7d9e7c
                                      LogGrid(*grid.get());
                                  });
    };
    run("three", "rewards reward5 reward6 reward7", kThree);
    run("none", "noRewards.SetVisible(1)", kNothing);
    run("no service", "attached 1", [](KissingParts &parts) { parts.TakeServiceAway(); });
    run("no text for an empty one", "attached 1",
        [](KissingParts &parts) { std::erase(parts.world.grid.children, static_cast<Obj *>(&parts.noRewards)); });
}
DIFF_TEST(cTSKissingPointsCodesGrid_UpdateLayout, 0x7d9c49)
{
    KissingStands stands;
    CompareKissing<CodesGrid>(ctx, "list again", "GetRewards(0x2) over 0", kThree,
                              [](Tested<CodesGrid> &grid, KissingParts &parts) {
                                  std::vector<Reward *> &rewards = parts.rewards.list;
                                  const std::vector<Reward *> all = rewards;
                                  Attach(grid, &parts.world.grid);
                                  for (const size_t left : {1u, 0u, 3u}) {
                                      {
                                          difftest::NotCounted quiet;
                                          rewards.assign(all.begin(), all.begin() + left);
                                      }
                                      grid.CallFace<void>(8, 3);
                                      LogGrid(*grid.get());
                                      Log("items " + N(grid.Call<uint32_t>(25)));
                                  }
                                  grid->mService = nullptr; // keeps what it has
                                  grid.CallFace<void>(8, 3);
                                  LogGrid(*grid.get());
                                  Detach(grid, &parts.world.grid);
                              });
}
DIFF_TEST(cTSKissingPointsCodesGrid_PopulateCell, 0x7d9d0a)
{
    KissingStands stands;
    CompareKissing<CodesGrid>(
        ctx, "list's cells", "filled 1",
        [](KissingParts &parts) {
            parts.AddThree();
            parts.rewards.list.push_back(nullptr);
        },
        [](Tested<CodesGrid> &grid, KissingParts &parts) {
            Attach(grid, &parts.world.grid);
            cTSWinProcGrid::GridCell &cell = grid->mCells[0];
            for (const uint32_t index : {2u, 3u, 4u, 0xffffffffu}) {
                Log("filled " + N(grid.Call<bool>(27, &cell, index)));
                Log("shows " + N(static_cast<int32_t>(CallSlot<uint32_t>(cell.mWinProc.Get(), 25))));
            }
            cTSWinProcGrid::GridCell none, other;
            Log("filled without a procedure " + N(grid.Call<bool>(27, &none, 0u)));
            other.mWinProc = reinterpret_cast<decltype(other.mWinProc.Get())>(&parts.world.Make<Obj>("another"));
            Log("filled another's " + N(grid.Call<bool>(27, &other, 0u)));
            Detach(grid, &parts.world.grid);
        });
}
DIFF_TEST(cTSKissingPointsCodesGrid_CreateThumbnail, 0x7d9978)
{
    KissingStands stands;
    FactsFor<CodeCell>(); // made outside the count of blocks
    CompareKissing<CodesGrid>(ctx, "list's new cell", "table at +0: 1", kNothing,
                              [](Tested<CodesGrid> &grid, KissingParts &) {
                                  auto *const cell = static_cast<CodeCell *>(grid.Call<cTSWinProcGridThumbnail *>(46));
                                  LogTables(*cell);
                                  LogCell(*cell);
                                  CallSlot<uint32_t>(cell, 1);
                                  Log("left " + Count(CallSlot<uint32_t>(cell, 2)));
                              });
}

// ---- the dialog with the list ----------------------------------------------------------------------------------------

DIFF_TEST(cTSKissingPointsCodesDialog_Destructor, 0x6c9421)
{
    KissingStands stands;
    FactsFor<CodesDialog>();
    CheckLifetime<CodesDialog>(
        ctx, "codes",
        [](CodesDialog &dialog, World &world) {
            dialog.mWindow.Assign(&world.Make<Obj>("itsWindow"));
            Fill(world, dialog.mControls, "itsControls");
            Fill(world, dialog.mGrid, "itsGrid");
        },
        [](const CodesDialog &dialog) { LogTables(dialog), LogDialog(dialog), Log(Names({dialog.mGrid.Get()})); });
    CompareKissing<CodesDialog>(
        ctx, "codes script", "script 0xfeed3200", kNothing,
        [](Tested<CodesDialog> &dialog, KissingParts &) { Log("script " + X(dialog.Call<uint32_t>(25))); }); // slot 25, 0x6ca3a6
}
DIFF_TEST(cTSKissingPointsCodesDialog_DeletingDestructor, 0x6c96e1)
{
    KissingStands stands;
    CheckDeleting<CodesDialog>(ctx, "codes", [](CodesDialog &dialog, World &world) { Fill(world, dialog.mGrid, "itsGrid"); });
}
DIFF_TEST(cTSKissingPointsCodesDialog_QueryInterface, 0x7bffbf)
{
    KissingStands stands;
    CheckInterfaces<CodesDialog>(ctx, "codes", {EnterDialog::kIid, TextDialog::kIid, CodesDialog::kIid});
}

DIFF_TEST(cTSKissingPointsCodesDialog_OnGenMessage5, 0x7c001b)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<CodesDialog>(ctx, "codes attached: " + what, expected, ThreeAnd(build),
                                    [](Tested<CodesDialog> &dialog, KissingParts &parts) {
                                        Attach(dialog, nullptr);
                                        Attach(dialog, &parts.dialogs.window);
                                        LogDialog(*dialog.get());
                                        if (dialog->mGrid) LogGrid(*dialog->mGrid.Get());
                                        parts.CloseWindows();
                                    });
    };
    run("whole", "rewards reward5 reward6 reward7", kNothing);
    run("no list", "attached 1", [](KissingParts &parts) { parts.world.grid.id = 0x1002; });
}

DIFF_TEST(cTSKissingPointsCodesDialog_Run, 0x7bfff5)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<CodesDialog>(ctx, "codes: " + what, expected, ThreeAnd(build),
                                    [](Tested<CodesDialog> &dialog, KissingParts &parts) {
                                        Load(dialog);
                                        parts.AddLate(); // it shows what there is now
                                        RunDialog(dialog);
                                        LogDialog(*dialog.get());
                                        parts.CloseWindows();
                                    });
    };
    run("run", "ran 1", kNothing);
    run("cancelled", "ran 0", [](KissingParts &parts) { parts.dialogs.answer = 0; });
    run("no list", "ran 1", [](KissingParts &parts) { parts.world.grid.id = 0x1002; });
    run("no window", "ran 0", [](KissingParts &parts) { parts.world.scriptsLoad = false; });
}

DIFF_TEST(cTSKissingPointsCodesDialog_OnCommandId, 0x7bff11)
{
    KissingStands stands;
    CompareKissing<CodesDialog>(ctx, "codes' commands", "runs enterWindow", kThree,
                                [](Tested<CodesDialog> &dialog, KissingParts &parts) {
                                    constexpr uint32_t kEnter = CodesDialog::kEnterCodeButton;
                                    Load(dialog);
                                    for (const uint32_t button : {kEnter, kEnter + 1, kAccept, kCancel})
                                        Log(X(button) + " " + N(dialog.Call<bool>(26, button)));
                                    parts.CloseWindows();
                                });
}
DIFF_TEST(cTSKissingPointsCodesDialog_EnterCode, 0x7bff29)
{
    KissingStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const KissingBuild &build) {
        CompareKissing<CodesDialog>(ctx, "codes, another: " + what, expected, ThreeAnd(build),
                                    [](Tested<CodesDialog> &dialog, KissingParts &parts) {
                                        Load(dialog);
                                        parts.world.modal = [&parts] {
                                            Press(parts.enterWindow, kAccept);
                                            parts.AddLate();
                                        };
                                        Log("entered " + N(dialog.Member(0x7bff29, &CodesDialog::EnterCode)));
                                        parts.CloseWindows();
                                    });
    };
    run("whole", "RedeemCode(ABC-12)", kNothing);
    run("no list", "entered 1", [](KissingParts &parts) { parts.world.grid.id = 0x1002; });
}

} // namespace
