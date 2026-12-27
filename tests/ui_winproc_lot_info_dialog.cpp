// Differential tests for cTSWinProcLotInfoDialog (lane 261225zl; src/ui/cTSWinProcLotInfoDialog.h): the constructor, the
// destructors, how it is made and loaded, its interfaces, and the three setters of the cone. Its pages, its opening and
// closing, and its buttons are in the files beside this one; tests/ui_winproc_lot_info_dialog_fx.h has the scene.
//
// Preconditions: 0x7b87e1 and 0x7b8c66 use the message server unchecked (0x7b8b9a, 0x7b8cf6).

#include "ui_winproc_lot_info_dialog_fx.h"

namespace lot_info_dialog_test {

using namespace lotinfo;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLotInfoDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcLotInfoDialog+c", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcLotInfoDialog+10", Dialog::kOriginalTargetVTable, &Dialog::OwnTargetVTable},
    {"cTSWinProcLotInfoDialog+14", Dialog::kOriginalFilterVTable, &Dialog::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x7b6ed7, 0, 0, Code(&A::QueryInterface)};
const Entry kGetScriptInstance{0x7b647e, 0, 25, Code(&A::GetScriptInstance)};
const Entry kCreate{0x7b6662, 0xc, 3, Code(&A::Create)};
const Entry kGetWindow{0x7b647a, 0xc, 7, nullptr}; // 4 bytes: no hook

DIFF_TEST(LotInfoDialog_Constructor, 0x7b288a)
{
    InfoStands stands;
    Both<InfoScene>(ctx, "made", [](InfoScene &s) { s.Make(); });
}

void Fill(InfoScene &s)
{
    s.FillPages();
    s.Make();
    WindowMessage created{};
    s.Call<bool>(kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
    LotThing &lot = s.AddLot(kLot, nhood_ui::kHomeLot);
    s.Hold(&lot);
    for (int i = 0; i < Dialog::kFamilies; ++i) s.d->mFamilies[i] = s.AddFamily(uint32_t(i) + 1, kLot).As<cITSFamily>();
    s.d->mFormats[7].FromChar("a format longer than a string holds in itself");
    s.d->mPackageDialog = s.nameDialog.As<cITSWinProcPackageChoiceDialog>(); // any counted object
    s.d->mCone = s.picture.As<cIGZWin>();
    gLog.clear();
}
// Covers 0x7b2a6f
// Covers 0x7b2ba8
DIFF_TEST(LotInfoDialog_Destructors, 0x7b2a6f)
{
    InfoStands stands;
    DestroyedEitherWay<InfoScene>(ctx, 0x7b2a6f, cTSWinProcLotInfoDialog_Destructor, kDeletingDestructor,
                                  [](InfoScene &s) { s.Make(); });
    DestroyedEitherWay<InfoScene>(ctx, 0x7b2a6f, cTSWinProcLotInfoDialog_Destructor, kDeletingDestructor, &Fill);
}

DIFF_TEST(LotInfoDialog_QueryInterface, 0x7b6ed7)
{
    InfoStands stands;
    Both<InfoScene>(ctx, "interfaces", [](InfoScene &s) {
        s.Make();
        for (const uint32_t iid : {0xaca3a85eu, 0xc6ae7085u, 0x22e85d8eu, 1u, 0x0u, 0xffffffffu, 0xaca3a85fu, 0x4bbfc1f7u,
                                   0x65297976u, 0x2d07d7f1u, 0xe5f07a02u}) {
            void *found = nullptr;
            s.CallBool("query", kQueryInterface, iid, &found);
            Log(Hex(iid) + ": " + Tag(found));
        }
        s.CallBool("nowhere", kQueryInterface, 0xaca3a85eu, static_cast<void **>(nullptr));
    });
}

// Covers 0x7b647e
DIFF_TEST(LotInfoDialog_ScriptInstance, 0x7b647e)
{
    InfoStands stands;
    Both<InfoScene>(ctx, "script and window", [](InfoScene &s) {
        s.Make();
        Log("script " + Hex(s.Call<uint32_t>(kGetScriptInstance)));
        Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(0xc), 7)));
        s.d->mWindow.mObject = s.window.get();
        Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(0xc), 7)));
        s.d->mWindow.mObject = nullptr;
    });
}

// As the game's LoadUIScript, which gives the dialog the window it built.
bool gGivesWindow = true;
bool __cdecl StandLoads(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *procedure, cIGZScriptableControlSet **out,
                        bool screenSized)
{
    const bool loads = StandLoadUIScript(instance, argument, procedure, out, screenSized);
    WindowMessage created{};
    if (loads && gGivesWindow) cc_test::CallSlot<bool>(procedure, 6, Now().window.get(), &created);
    return loads;
}
struct LoadingStands : InfoStands {
    shape::StandIn loads{0xb41b50, &LoadUIScript, &StandLoads};
};

DIFF_TEST(LotInfoDialog_Create, 0x7b6662)
{
    LoadingStands stands;
    for (int kind = 0; kind < 6; ++kind) {
        Both<InfoScene>(ctx, "loaded " + N(kind), [kind](InfoScene &s) {
            s.FillPages();
            s.scriptLoads = kind != 1;
            gGivesWindow = kind != 2;
            s.hasMainWindow = kind != 3;
            if (kind == 4) s.services.clear();
            s.windowShown.isShown = kind == 5;
            s.Make();
            cIGZScriptableControlSet *controls = nullptr;
            s.CallBool("create", kCreate, &controls);
            Log("controls " + Tag(controls));
        });
    }
}

DIFF_TEST(LotInfoDialog_OnGenMessage5, 0x7b87e1)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"SetWinProc(details0)", "SetFlagBits(0x20000)", "AddNotification(dialog+16,0x6cc07514)"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<InfoScene>(ctx, "window comes, seed " + N(int32_t(seed)), [seed](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            s.Make();
            WindowMessage created{};
            s.CallBool("comes", kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
            // Another window: what the first gave is replaced.
            if (OneIn(rng, 4)) s.CallBool("comes again", kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
        });
    }
}

DIFF_TEST(LotInfoDialog_OnGenMessage6, 0x7b8c66)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"winMgr.DestroyWindow(cone)", "window.DestroyWindow(detailsWindow)", "window.DestroyWindow(null)",
                              "window.DestroyWindow(packageWindow)", "RemoveNotification(dialog+16,0x6cc07514)"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<InfoScene>(ctx, "window goes, seed " + N(int32_t(seed)), [seed](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            MixWorld(s, rng);
            s.MakeLoaded();
            LotThing &lot = s.AddLot(kLot, nhood_ui::kHomeLot);
            const bool shows = !OneIn(rng, 3);
            if (OneIn(rng, 2)) s.AddFamily(3, kLot);
            if (shows) s.ShowLot();
            else if (OneIn(rng, 2)) s.Hold(&lot);
            s.centerIsSet = shows;
            if (OneIn(rng, 2)) {
                s.packageAnswer = 0;
                s.d->mPackageDialog = nullptr;
                s.windowShown.isShown = true;
                s.CallBool("asks", kOnCommandId, 0xd006u);
            }
            for (auto &family : s.d->mFamilies)
                if (OneIn(rng, 2)) family = s.AddFamily(rng() % 100 + 10, 99).As<cITSFamily>();
            WindowMessage gone{};
            gLogRefs = true;
            s.CallBool("goes", kOnGenMessage6, s.window.As<ifaces::cIGZWin>(), &gone);
            gLogRefs = false;
        });
    }
}

// The dialog manager's: 0x6c9cbc makes the dialog when first asked.
DIFF_TEST(LotInfoDialog_GetFrom, 0x6c9cbc)
{
    LoadingStands stands;
    gGivesWindow = true;
    for (const bool loads : {true, false}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            InfoScene s(ctx, side, true);
            s.FillPages();
            s.scriptLoads = loads;
            Dialog::DialogManagerPart manager{};
            const auto get = side == 0 ? ctx.Original<cITSWinProcLotInfoDialog *(__fastcall *)(Dialog::DialogManagerPart *)>(0x6c9cbc)
                                       : &Dialog::GetFrom;
            difftest::AllocationCounter counter;
            cITSWinProcLotInfoDialog *const first = get(&manager);
            Log(std::string("made ") + N(first != nullptr && first == manager.mLotInfo.Get()) + " controls " +
                Tag(manager.mControls.Get()));
            Log("again " + N(get(&manager) == first));
            s.object = reinterpret_cast<uint8_t *>(first) - 0xc;
            s.d = static_cast<Dialog *>(static_cast<cRZWinProc4 *>(s.object));
            s.d->mShowsPrompt = false;
            s.d->mSinceClick.mUnused = 0;
            s.Dump("got");
            s.names[s.object] = "dialog";
            manager.mLotInfo = nullptr;
            manager.mControls = nullptr;
            Log("counts " + s.Counts() + "blocks " + N(int32_t(counter.Blocks())));
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, std::string("asked for, loads ") + N(loads), logs[0], logs[1]);
    }
}

// ---- the cone's setters, and the test for one of its floats -----------------------------------------------------------

// Covers 0x7b7780
// Covers 0x7b766b
DIFF_TEST(LotInfoDialog_ConeSetters, 0x7b77bb)
{
    using SetApex = void(__thiscall *)(void *, float, float);
    using SetRect = void(__thiscall *)(void *, float, float, float, float);
    using SetRadius = void(__thiscall *)(void *, float);
    for (const uint32_t seed : fuzz::Seeds(20)) {
        std::mt19937 rng(seed);
        float values[7];
        for (float &value : values) value = float(int32_t(rng() % 4001) - 2000) * 0.25f;
        uint8_t cones[2][cTSWinZoomConePyramid::kSize];
        for (const int side : {0, 1}) {
            std::memset(cones[side], 0xa7, sizeof cones[side]);
            const auto of = [&](uint32_t rva, const void *ours) {
                return side == 0 ? ctx.Original<void *>(rva) : const_cast<void *>(ours);
            };
            reinterpret_cast<SetApex>(of(0x7b77bb, Code(&A::SetConeApex)))(cones[side], values[0], values[1]);
            reinterpret_cast<SetRect>(of(0x7b7780, Code(&A::SetConeRect)))(cones[side], values[2], values[3], values[4], values[5]);
            reinterpret_cast<SetRadius>(of(0x7b766b, Code(&A::SetConeCornerRadius)))(cones[side], values[6]);
        }
        ++ctx.cases;
        if (std::memcmp(cones[0], cones[1], sizeof cones[0]) != 0) ctx.Fail("the cones differ, seed %u", seed);
    }
}

} // namespace lot_info_dialog_test
