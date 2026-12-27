// Differential tests for cTSWinProcMain (0x28 bytes, vtables 0xde1774, +4 0xde17a8, +8 0xde17b8), the procedure of the game's
// main window. docs/subsystems/ui-game.md, "The main window procedure".
//
// Each scenario runs on an object the original built and on ours, each called through its own vtables; the logs hold every
// call with an effect and, after each step, all the procedure holds.
//
// Narrowings:
//   - 0x6145fe (0x614894, 0x61489d), 0x61396b (0x613ad6) and 0x614096 (0x614103, 0x614111) ask the same getter again for each
//     use, ours keep the answer: how often a getter is asked is not compared.
//   - 0x6149d7 uses the settings service without asking whether there is one (0x614a87), ours reads the setting as false: it is
//     always there. It keeps the service until the dialog is gone (0x614afc), ours only while it reads: nothing is told in between.
//   - 0x61453c uses the toolbar (0x6145a7) without asking whether there is one: it is missing only where 0x613d82 and 0x614373
//     look for it first.
#include "ui_winproc_main_fx.h"

#include "ts/cTSGameStateControllerParts.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using namespace mainfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcMain+0", Main::kOriginalVTable, &Main::OwnVTable},
    {"cTSWinProcMain+4", Main::kOriginalMainVTable, &Main::OwnMainVTable},
    {"cTSWinProcMain+8", Main::kOriginalMessageTargetVTable, &Main::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kMainFace = 4, kTargetFace = 8;
constexpr uint32_t kSlotWindowMessage = 3, kSlotHandlesMessage = 4, kSlotDelete = 10;

constexpr uint32_t kLoadingScreenWanted = 0x6ca3d06e, kLeavingCas = 0x8cb67b84;
constexpr uint32_t kScreenMessages[] = {
    gsc::kNotifyEnteringChooser,         gsc::kNotifyNeighborhoodEntered, gsc::kNotifyNeighborhoodInTransition,
    gsc::kNotifyLotEntered,              gsc::kNotifyCasEntered,          gsc::kNotifyQuitting,
    kLoadingScreenWanted,                gsc::kNotifyToLot,               gsc::kNotifyToCas,
    kLeavingCas,                         gsc::kNotifyToChooser,           gsc::kNotifyToNeighborhood,
    gsc::kNotifyMakingNeighborhood,      Main::kMsgTransitionOver,        Main::kMsgCoverScreen,
};
constexpr uint32_t kCommands[] = {
    0x6ca03a36, // the window's caption
    0x0ca03a08, 0x2ca039f0,
    0x2ca03a66, 0xeca168dc, // two dialogs
    0x6818c3c7, 0x6818c3c8, // two consoles
    0xaca03a67, 0xeca03a43, // the family's funds
    0xeca039c8, // the debug display
    0x6ca03a8b, // neighbourhood objects
    0x6ca03a37, 0x123,
};
constexpr uint32_t kWindowMessages[] = {0xa2bf8acd, 0xa2bf8ace, 0xa2bf8acf, 0xa2bf8ad0, 0xa2bf8ad1, 0xa2bf8ad3,
                                        0xa2bf8ad5, 0xa2bf8ad6, 0x1b,       0x1b,       0x1b,       3,
                                        0xa2bf8ad2, 0xa2bf8ad4, 0x77};

template <class Build, class Scenario>
void CompareMains(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build, Scenario scenario)
{
    CompareSides<Main, MainWorld>(ctx, what, expected, build, [&](Subject<Main> &proc, MainWorld &world) {
        world.subject = U(proc.get());
        scenario(proc, world);
    });
}

void SendWindowMessage(Subject<Main> &proc, MainWorld &world, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0,
                       uint32_t param3 = 0, bool hasWindow = true)
{
    WindowMessage message = Message(id, param1, param2, param3);
    const bool answer = proc.Call<bool>(kSlotWindowMessage, hasWindow ? &world.desk : nullptr, &message);
    Log("window message " + X(id) + " answered " + N(answer));
    LogMain(*proc.get());
}
void SendGameMessage(Subject<Main> &proc, uint32_t type, const uint32_t *data1 = nullptr, const uint32_t *data2 = nullptr)
{
    const gsc::MessageRef message = gsc::NewMessage(type);
    if (data1) message->SetData1(*data1);
    if (data2) message->SetData2(*data2);
    const bool answer = proc.CallFace<bool>(kTargetFace, 3, static_cast<void *>(message.Get()));
    Log("message " + X(type) + " answered " + N(answer));
    LogMain(*proc.get());
}

// A world with things missing here and there.
void Disturb(MainWorld &world, std::mt19937 &rng)
{
    const auto now = [&rng](uint32_t in) { return rng() % in == 0; };
    world.makePanel = [] { return static_cast<Win *>(&gMain->MakeWindow("neighborhood")); };
    for (uint32_t id : kScreenWindows)
        if (now(3)) world.Show(id);
    difftest::NotCounted quiet;
    for (uint32_t id : {kGenericClass, kNeighborhoodClass, kTransitionClass, uint32_t{Loader::kClassId}, uint32_t{kFlatRectClass}})
        if (now(10)) world.missingClasses.insert(id);
    world.transitions = !now(8);
    world.haveProcManager = !now(10);
    world.procWindows = !now(8);
    world.scriptsLoad = !now(8);
    world.haveGraphics = !now(6);
    world.chooserStarts = !now(6);
    world.cheats = !now(3);
    world.keysLoad = !now(6);
    world.translates = !now(3);
    world.displayVisible = now(2);
    world.consoleVisible = now(2);
    world.panelMode = static_cast<int32_t>(rng() % 4);
    world.funds = static_cast<int32_t>(rng() % 50000);
    if (now(6)) world.simulatorPtr = nullptr;
    if (now(6)) world.toolsObj = nullptr;
    if (now(6)) world.controllerObj = nullptr;
    if (now(6)) world.dialogsObj = nullptr;
    if (now(8)) world.acceleratorsObj = nullptr;
    if (now(4)) world.mode = 0x1234;
    if (now(8)) world.cells.Set(kDebugDisplayCell, nullptr);
    world.cells.Set(kNoticesCell, now(3) ? 0u : 1u);
    world.noDialogs = now(4);
    world.customContent = now(2);
    if (now(6)) world.MakePlain(world.desk);
}

} // namespace

DIFF_TEST(TSWinProcMain_Interfaces, 0x614d81) // and 0x15e520 on every face
{
    HoodStands stands;
    CheckInterfaces<Main>(ctx, "main window procedure", {0x57aa295eu, 0xaba0dd27u, 0x452294aau});
}

DIFF_TEST(TSWinProcMain_Lifetime, 0x6144be) // and 0x613856, 0x6138af, 0x61394c
{
    MainStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        MainWorld world(ctx);
        gLog.clear();
        const auto create = route == Route::kOriginal ? ctx.Original<uint8_t *(__cdecl *)()>(0x6144be)
                                                      : reinterpret_cast<uint8_t *(__cdecl *)()>(&Main::Create);
        for (int way = 0; way < 4; ++way) {
            difftest::AllocationCounter counter;
            uint8_t *const object = create() - kMainFace;
            auto &proc = *reinterpret_cast<Main *>(object);
            Log(N(static_cast<int32_t>(_msize(object))) + " bytes");
            LogMain(proc);
            Log("handles " + N(CallSlot<bool>(object, kSlotHandlesMessage, 0u, 1u, 2u, 3u, 4u)));
            Fill(world, proc.mGraphicSystem, "graphic system");
            Fill(world, proc.mAccelerators, "accelerator manager");
            Fill(world, proc.mCheatKeys, "cheat keys");
            Fill(world, proc.mKeys, "other keys");
            Fill(world, proc.mCover, "own cover");
            gLogReleases = true;
            bool freed;
            {
                difftest::FreeRecorder frees;
                if (way < 2) {
                    uint8_t *const face = object + (way ? kTargetFace : kMainFace);
                    CallSlot<uint32_t>(face, 1), CallSlot<uint32_t>(face, 1);
                    Log("one less " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
                    Log("none " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
                } else {
                    const uint32_t flags = way == 2 ? 0u : 1u;
                    Log("deleted " + N(CallSlot<uint8_t *>(object, kSlotDelete, flags) == object));
                }
                frees.Stop();
                freed = frees.Freed(object);
            }
            gLogReleases = false;
            Log(freed ? "freed" : "kept");
            if (!freed) ::operator delete(object);
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left, way " + N(way));
        }
        world.LogReferences();
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "main window procedure lifetime", original, gLog);
    }
}

// Each message and command once, with everything there.
// and 0x613c55, 0x6145fe, 0x613e64, 0x613f76, 0x614187, 0x614f15, 0x614f6e, 0x614fc7, 0x614fd1
DIFF_TEST(TSWinProcMain_Each, 0x61396b)
{
    MainStands stands;
    const auto build = [](MainWorld &world) {
        std::mt19937 rng(1);
        world.makePanel = [] { return static_cast<Win *>(&gMain->MakeWindow("neighborhood")); };
        for (uint32_t id : kScreenWindows) world.Show(id);
        world.panelMode = 3;
    };
    const auto check = [&](uint32_t type) {
        CompareMains(ctx, "message " + X(type), "answered", build, [&](Subject<Main> &proc, MainWorld &) {
            for (uint32_t data : {1u, 0u, 2u}) SendGameMessage(proc, type, &data, &data);
            SendGameMessage(proc, type);
        });
    };
    for (uint32_t type : kScreenMessages) check(type);
    for (uint32_t type : kCommands) check(type);
    CompareMains(ctx, "attached", "AddNotifications(+8 0x6ca3d06e", build, [&](Subject<Main> &proc, MainWorld &world) {
        for (uint32_t id : kWindowMessages) SendWindowMessage(proc, world, id);
        world.cheats = true;
        const int32_t area[4] = {1, 2, 801, 602};
        for (uint32_t id : {0xa2bf8ad5u, 0xa2bf8ad3u, 0xa2bf8aceu, 0xa2bf8aceu, 0xa2bf8ad0u, 0xa2bf8ad1u, 0xa2bf8ad0u, 0xa2bf8ad6u,
                            0xa2bf8ad6u})
            SendWindowMessage(proc, world, id, id == 0xa2bf8ad3 ? U(area) : 0);
        for (uint32_t id : kWindowMessages) SendWindowMessage(proc, world, id, 0, 0, 0, false);
    });
}

// Only the main window's own children are its screens: windows with the same ids further down stay as they are.
DIFF_TEST(TSWinProcMain_NestedWindows, 0x61453c) // and 0x614187, 0x614f6e
{
    MainStands stands;
    const auto build = [](MainWorld &world) {
        Win &frame = world.Show(0x999);
        for (uint32_t id : kScreenWindows) world.ShowIn(frame, id);
    };
    CompareMains(ctx, "nested windows, laid out", "cursors.PushAutoCursor(", build, [](Subject<Main> &proc, MainWorld &world) {
        const int32_t area[4] = {1, 2, 801, 602};
        SendWindowMessage(proc, world, 0xa2bf8ad3, U(area));
    });
    CompareMains(ctx, "nested windows, the chooser", "chooser.Show(", build, [](Subject<Main> &proc, MainWorld &) {
        SendGameMessage(proc, gsc::kNotifyEnteringChooser);
    });
}

// Whole games: the window's messages, the game's and the commands in any order, with things missing.
DIFF_TEST(TSWinProcMain_Play, 0x613c55) // and 0x613e64, 0x613f76, 0x614187, 0x614f15, 0x614f6e, 0x614fc7, 0x614fd1
{
    MainStands stands;
    static WindowMessage key = Message(5, 0x41);
    static const int32_t area[4] = {3, 4, 1203, 904};
    uint64_t translated = 0, covered = 0, screens = 0, choosers = 0, lots = 0, cas = 0, black = 0, tools = 0, notices = 0;
    for (uint32_t seed : fuzz::Seeds(500)) {
        CompareMains(ctx, "game, seed " + std::to_string(seed), "answered", [&](MainWorld &world) {
            std::mt19937 rng(seed);
            Disturb(world, rng);
        }, [&](Subject<Main> &proc, MainWorld &world) {
            std::mt19937 rng(seed ^ 0x5555);
            if (rng() % 8) SendWindowMessage(proc, world, 0xa2bf8ad5);
            for (int step = 0; step < 12; ++step) {
                switch (rng() % 4) {
                case 0: {
                    const uint32_t id = kWindowMessages[rng() % std::size(kWindowMessages)];
                    uint32_t param1 = 0, param2 = 0;
                    if (id == 3) param1 = kCommands[rng() % std::size(kCommands)];
                    if (id == 0x1b) param2 = rng() % 5 ? 5 + rng() % 2 : 7;
                    if (id == 0xa2bf8ad3 && rng() % 4) param1 = U(area);
                    SendWindowMessage(proc, world, id, param1, param2, U(&key), rng() % 12 != 0);
                    break;
                }
                case 1: {
                    const uint32_t data = rng() % 3;
                    SendGameMessage(proc, kCommands[rng() % std::size(kCommands)], rng() % 2 ? &data : nullptr);
                    break;
                }
                default: {
                    const uint32_t data[2] = {static_cast<uint32_t>(rng() % 3), static_cast<uint32_t>(rng() % 3)};
                    const uint32_t type = kScreenMessages[rng() % std::size(kScreenMessages)];
                    // The cover's message always has its word; in the others it may be missing.
                    const bool hasFirst = rng() % 3 != 0 || type == Main::kMsgCoverScreen;
                    SendGameMessage(proc, type, hasFirst ? &data[0] : nullptr, rng() % 3 ? &data[1] : nullptr);
                }
                }
            }
            translated += Holds("translate "), covered += Holds("SetCursor(cursor"), screens += Holds("SetTransition(");
            choosers += Holds("chooser.Show("), lots += Holds("send 0xcc"), cas += Holds("UnregisterCameraTools");
            black += Holds("SetBackgroundColor(0,0,0)"), tools += Holds("tools.Register("), notices += Holds("switch ");
        });
    }
    fuzz::RequireOccurred(ctx, "a key was translated", translated, 40);
    fuzz::RequireOccurred(ctx, "the screen was covered", covered, 100);
    fuzz::RequireOccurred(ctx, "a transition screen was shown", screens, 200);
    fuzz::RequireOccurred(ctx, "the chooser was shown", choosers, 100);
    fuzz::RequireOccurred(ctx, "a lot was shown", lots, 100);
    fuzz::RequireOccurred(ctx, "create-a-Sim was shown", cas, 100);
    fuzz::RequireOccurred(ctx, "the black screen was shown", black, 100);
    fuzz::RequireOccurred(ctx, "the tool for neighbourhood objects was registered", tools, 30);
    fuzz::RequireOccurred(ctx, "the notices were due", notices, 60);
}

// The chooser's notices: which packs the neighbourhoods need, and what the player answers.
DIFF_TEST(TSWinProcMain_Notices, 0x6149d7) // and 0x614b22, 0x614501, 0x614be8
{
    MainStands stands;
    uint64_t asked = 0, quit = 0, wentOn = 0, shown = 0, nothing = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        CompareMains(ctx, "notices, seed " + std::to_string(seed), "chooser made", [&](MainWorld &world) {
            std::mt19937 rng(seed);
            world.customContent = rng() % 2 != 0;
            world.noDialogs = rng() % 8 == 0;
            world.cells.Set(kPacksCell, rng() % 6 == 0 ? 0x7ffffu + (rng() % 2 << 20) : (rng() & rng()) | 0x1000u);
            const uint32_t hoods = rng() % 6;
            for (uint32_t i = 0; i < hoods; ++i)
                world.AddHood(static_cast<int32_t>(i), 1, "N00" + N(static_cast<int32_t>(i)), static_cast<int32_t>(rng() % 19));
            difftest::NotCounted quiet;
            for (int i = 0; i < 8; ++i) world.answers.push_back(rng() % 4 ? rng() % 2 : 2);
            if (rng() % 12 == 0) world.missingClasses.insert(cITSWinPictureDialog::kIID);
        }, [&](Subject<Main> &proc, MainWorld &) {
            SendGameMessage(proc, gsc::kNotifyEnteringChooser);
            SendGameMessage(proc, gsc::kNotifyEnteringChooser); // they come once
            asked += Holds("RunPaused("), quit += Holds("post 0x4beb45bb"), shown += Holds("notice.ShowModal(0)");
            wentOn += Holds("RunPaused(") && !Holds("post 0x4beb45bb"), nothing += !Holds("setting displayCustomObjectInfo");
        });
    }
    fuzz::RequireOccurred(ctx, "a missing pack was asked about", asked, 150);
    fuzz::RequireOccurred(ctx, "the player quit", quit, 50);
    fuzz::RequireOccurred(ctx, "the player went on", wentOn, 50);
    fuzz::RequireOccurred(ctx, "the custom content notice was shown", shown, 100);
    fuzz::RequireOccurred(ctx, "the notices were switched off", nothing, 20);
}

// What is looked for before it is used: the toolbar, the globals, the UI's services and the window manager's window.
DIFF_TEST(TSWinProcMain_WithoutServices, 0x614373) // and 0x613d82, 0x614096, 0x6145fe, 0x614db9
{
    MainStands stands;
    CompareMains(ctx, "no toolbar", "SetTransition(2)", [](MainWorld &world) { world.cells.Set(kToolbarCell, nullptr); },
                 [](Subject<Main> &proc, MainWorld &) {
                     for (uint32_t type : {kLoadingScreenWanted, gsc::kNotifyCasEntered, 0x6ca03a8bu}) SendGameMessage(proc, type);
                 });
    CompareMains(ctx, "no globals", "answered", [](MainWorld &world) { world.cells.Set(kGlobalsCell, nullptr); },
                 [](Subject<Main> &proc, MainWorld &) {
                     for (uint32_t type : {0x6ca03a8bu, 0xaca03a67u, 0xeca03a43u}) SendGameMessage(proc, type);
                 });
    CompareMains(ctx, "no UI services", "SetFocus(desk)", [](MainWorld &world) {
        world.cells.Set(kUiServicesCell, nullptr);
        world.haveServices = false;
    }, [](Subject<Main> &proc, MainWorld &world) {
        for (uint32_t type : {0x2ca03a66u, 0xeca168dcu}) SendGameMessage(proc, type);
        SendWindowMessage(proc, world, 0xa2bf8ad5);
        SendWindowMessage(proc, world, 0xa2bf8ad6);
    });
    for (bool hasWindow : {false, true}) {
        CompareMains(ctx, "another window manager", "message 0x4c45e476", [](MainWorld &) {}, [&](Subject<Main> &proc, MainWorld &world) {
            Obj another("another window manager");
            Obj *const window = hasWindow ? &world.MakeWindow("another window") : nullptr;
            another.On<3, 0>([window](const uint32_t *) { return U(window); });
            world.cells.Set(kWinMgrCell, &another);
            SendGameMessage(proc, gsc::kNotifyQuitting);
        });
    }
}
