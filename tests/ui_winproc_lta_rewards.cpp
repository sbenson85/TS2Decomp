// Differential tests for the lifetime aspiration benefits' dialog (docs/subsystems/ui-game.md):
//   - cTSWinProcLTARewards      (0x108 bytes, vtables 0xdfd29c, +8 0xdfd310)
//   - cTSWinProcLTARewardPopup  (0xd8 bytes, 0xdfd324, +8 0xdfd3a4)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h); functions without a slot are called at their RVA, on our
// side through their hook row. The image functions (0x7444d5, 0x74206a, 0x7422fc, 0x741d03), the UI scripts' loader
// (0xb41b50) and the two calls that load and run the secondary aspiration's chooser (0x7baac4, 0x7baa5c; its own tests:
// tests/ui_winproc_secondary_aspiration_chooser.cpp) are stood in on both sides; everything else runs, down to the fakes
// of the game's interfaces. The Sim's inventory is a real one of ours.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - 0x786387 (at 0x7864ae), 0x786537 (at 0x786655), 0x786b06 (at 0x786cc4), 0x7870dd (at 0x7871a5),
//     0x787650 (at 0x7876f8), 0x78798f (at 0x78799f), 0x787ef3 (at 0x787f1c), 0x787d93 (at 0x787e35):
//     getters without an effect are not compared, neither how often nor in which order they are asked; their answers
//     show in what the code does.
//   - 0x78607f: the two aspirations' indices (+0xb8, +0xba) are not compared: the original leaves them as the block had
//     them (its last own store is at 0x78612e). The fixture sets them to ours on the original's side.
//   - 0x786387 (AcceptRewards) without a controller object calls through null at 0x78642e; not run with a reward chosen.
//     Ours records the reward and runs no script.
// Preconditions (the original reads through these unchecked): the benefits' object and its tracks once there is a Sim
// (0x786537); a toolbar when the choice is accepted (0x786387); a neighbour manager (0x787650).
#include "ui_winproc_lta_rewards_fx.h"
#include "vt_pairs.h"

#include "gz/cGZScriptableControlSet.h"
#include "ui/cTSWinProcBaseUIDialog.h"
#include "ui/cTSWinProcSecondaryAspirationChooser.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace ltafx;
using Rewards = cTSWinProcLTARewards;
using RewardPopup = cTSWinProcLTARewardPopup;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLTARewards+0", Rewards::kOriginalVTable, &Rewards::OwnVTable},
    {"cTSWinProcLTARewards+8", Rewards::kOriginalFilterVTable, &Rewards::OwnFilterVTable},
    {"cTSWinProcLTARewardPopup+0", RewardPopup::kOriginalVTable, &RewardPopup::OwnVTable},
    {"cTSWinProcLTARewardPopup+8", RewardPopup::kOriginalFaceVTable, &RewardPopup::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- the dialog's world ----------------------------------------------------------------------------------------------

struct RewardsWorld : SimWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, title{"title", Rewards::kTitleText}, points{"points", Rewards::kPointsText};
    Win primary{"primary", Rewards::kPrimaryAspirationText}, secondary{"secondary", Rewards::kSecondaryAspirationText};
    Win track1{"track1", 0xab01}, track2{"track2", 0xab02}, track3{"track3", 0xab03}, track4{"track4", 0xab04};
    Buffer panelMask{"panelMask", 32, 32};
    int32_t panels = 0;
    std::function<void(Win &)> tweakPanel = [](Win &) {};
    bool isModified = false; // the lot, as the toolbar knows it
    std::function<uint32_t()> choose = [] { return 0u; }; // what the player does in the chooser, and its answer

    explicit RewardsWorld(difftest::Context &ctx) : SimWorld(ctx)
    {
        scripts[Rewards::kScriptInstance] = &dialog;
        makePanel = [this] { return MakePanel(); };
        dialog.parent = &host;
        dialog.width = 401, dialog.height = 300;
        for (Win *window : {&host, &dialog, &title, &points, &primary, &secondary, &track1, &track2, &track3, &track4})
            Watch(*window);
        dialog.children = {&title, &points, &primary, &secondary, &track1, &track2, &track3, &track4};
        watched.push_back(&panelMask);
        captions[&title].mString = "Benefits of %s";
        properties = {{"kNumRewardTracks", "4"}, {"kNumRewardsPerTrack", "4"}};
        winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("winMgr.DoModal(" + NameOf(a[0]) + ")");
            modal();
            return 0x1234u;
        });
        toolbar.On<4, 0>([](const uint32_t *) { return Log("toolbar.MarkModified"), 0u; });
        toolbar.On<5, 0>([this](const uint32_t *) { return Junk(isModified); });
        controller.On<239, 2>([this](const uint32_t *a) {
            Log("controller.RunTree(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + N(a[1] & 0xff) + ")");
            return 0u;
        });
    }
    Win *MakePanel()
    {
        difftest::NotCounted quiet;
        const std::string name = "panel" + N(++panels);
        Win &panel = Make<Win>(name, 0x99u);
        panel.width = 80 + panels;
        panel.height = 60 + panels;
        const auto control = [&](Control &made) {
            Watch(made.window);
            made.window.screen[0] += panels;
            panel.children.push_back(&made);
        };
        control(Make<Button>(name + ".button", static_cast<uint32_t>(Rewards::kPanelButton)));
        control(Make<Button>(name + ".ownedButton", static_cast<uint32_t>(Rewards::kPanelOwnedButton)));
        Bitmap &icon = Make<Bitmap>(name + ".icon", static_cast<uint32_t>(Rewards::kPanelIcon));
        Bitmap &ownedIcon = Make<Bitmap>(name + ".ownedIcon", static_cast<uint32_t>(Rewards::kPanelOwnedIcon));
        Bitmap &mask = Make<Bitmap>(name + ".mask", static_cast<uint32_t>(Rewards::kPanelMask));
        icon.window.width = icon.window.height = ownedIcon.window.width = ownedIcon.window.height = 32;
        mask.image = &panelMask;
        control(icon);
        control(ownedIcon);
        control(mask);
        for (uint32_t mark : {0xaa01u, 0xaa02u, 0xaa0bu, 0xaa10u, 0xaa11u}) {
            Win &window = Make<Win>(name + "." + X(mark), mark);
            window.flags = mark & 1; // some are shown in the script
            panel.children.push_back(&window);
        }
        tweakPanel(panel);
        return &panel;
    }
    // A reward's button, once its panel is made.
    Button *ButtonOf(uint32_t track, uint32_t reward)
    {
        return static_cast<Button *>(dialog.Find(0x10000000 | track << 16 | reward, true));
    }
};
RewardsWorld &TheWorld() { return *static_cast<RewardsWorld *>(gWorld); }

using Tweak = std::function<void(RewardsWorld &)>;
const Tweak kPlain = [](RewardsWorld &) {};
const Tweak kNoSecondary = [](RewardsWorld &w) {
    w.SetSecondary(-1);
    w.TokenOf(kBenefitsToken)->SetProperty(6, 0);
};

// The chooser of the secondary aspiration: made for real, but loaded and run by the test.
bool __fastcall StandChooserLoad(cTSWinProcBaseUIDialog *self, void *)
{
    const auto *const chooser = static_cast<cTSWinProcSecondaryAspirationChooser *>(self);
    Log("chooser " + X(CallSlot<uint32_t>(self, 25)) + " of " + NameOf(U(chooser->mNeighbor.Get())) + " and " +
        NameOf(U(chooser->mPerson.Get())) + " loads");
    return true;
}
uint32_t __fastcall StandChooserRun(cTSWinProcBaseUIDialog *, void *, uint32_t placement)
{
    Log("chooser runs at " + X(placement));
    return TheWorld().choose();
}
struct RewardsStands : SimStands {
    shape::StandIn chooserLoad{0x7baac4, &cTSWinProcBaseUIDialog::LoadWindow, &StandChooserLoad};
    shape::StandIn chooserRun{0x7baa5c, &cTSWinProcBaseUIDialog::RunModal, &StandChooserRun};
};

std::string CountsOf(const Rewards::RewardCounts &counts)
{
    std::string text;
    for (const auto &count : std::map<int32_t, int32_t>(counts.begin(), counts.end()))
        text += " " + N(count.first) + ":" + N(count.second);
    return text;
}
void LogRewards(Rewards *dialog)
{
    difftest::NotCounted quiet;
    Log(std::string(dialog->mShowing ? "showing" : "not showing") + ", id " + N(dialog->mNeighborId) + ", window " +
        NameOf(U(dialog->mWindow.Get())) + ", controls " + NameOf(U(dialog->mControls.Get())) + ", format '" +
        dialog->mTitleFormat.mString + "', " + N(dialog->mTrackCount) + " tracks of " + N(dialog->mRewardsPerTrack) +
        ", points " + N(dialog->mPoints));
    Log("owned" + CountsOf(dialog->mOwned) + ", chosen" + CountsOf(dialog->mChosen) + ", aspirations " +
        N(dialog->mPrimaryAspiration) + " and " + N(dialog->mSecondaryAspiration));
    Log("of " + NameOf(U(dialog->mPerson.Get())) + ", object " + NameOf(U(dialog->mRewardObject.Get())) + ", tracks " +
        NameOf(U(dialog->mTracks.Get())) + ", costs " + NameOf(U(dialog->mCosts.Get())) + ", token " +
        X(dialog->mToken ? dialog->mToken->GetGuid() : 0) + ", popup " + N(static_cast<bool>(dialog->mPopup)) + ", unknown " +
        N(static_cast<int32_t>(dialog->mUnidentifiedC8.size() + dialog->mUnidentifiedE8.size())));
}

void Open(Subject<Rewards> &dialog)
{
    if (dialog.route == Route::kOriginal) // what its constructor leaves unset
        dialog->mPrimaryAspiration = dialog->mSecondaryAspiration = Rewards::kNoAspiration;
    Log("loaded " + N(dialog.Call<bool>(26, 41)));
}
bool Load(difftest::Context &ctx, Subject<Rewards> &dialog)
{
    const bool loaded = CallAt<bool>(ctx, dialog, 0x786537);
    Log("rewards loaded " + N(loaded));
    return loaded;
}
void Close(Subject<Rewards> &dialog, RewardsWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(dialog.Call<bool>(7, &world.dialog, &message)));
    world.LogInventory();
}
void Click(Subject<Rewards> &dialog, RewardsWorld &world, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, Rewards::kCommandButtonClick, id);
    const bool handled = dialog.Call<bool>(13, &world.dialog, &message);
    Log("clicked " + X(id) + ": " + N(handled));
}
// A reward's button as the player turns it on or off.
void Toggle(Subject<Rewards> &dialog, RewardsWorld &world, uint32_t track, uint32_t reward, bool on)
{
    world.ButtonOf(track, reward)->isOn = on;
    Click(dialog, world, 0x10000000 | track << 16 | reward);
}

template <class Scenario>
void CompareRewards(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                    Scenario scenario)
{
    Compare<Rewards, RewardsWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcLTARewards_Lifetime, 0x78607f) // and 0x786203, 0x786365
{
    RewardsStands stands;
    const auto fill = [](Rewards &dialog, World &world) {
        Fill(world, dialog.mWindow, "window");
        Fill(world, dialog.mControls, "controls");
        Fill(world, dialog.mPopup, "popup");
        Fill(world, dialog.mRewardObject, "rewardObject");
        Fill(world, dialog.mToken, "token");
        Fill(world, dialog.mPerson, "person");
        Fill(world, dialog.mTracks, "tracks");
        Fill(world, dialog.mCosts, "costs");
        Fill(world, dialog.mUnidentifiedC8[1], "list1");
        dialog.mTitleFormat.mString = kLongText;
        dialog.mOwned[1] = dialog.mChosen[2] = 3;
        dialog.mUnidentifiedE8[7] = "seven";
    };
    CheckDeleting<Rewards>(ctx, "LTARewards", fill);
    CheckLifetime<Rewards>(
        ctx, "LTARewards", fill,
        [](const Rewards &dialog) {
            Log("state " + N(dialog.mShowing) + ", id " + N(dialog.mNeighborId) + ", " + N(dialog.mTrackCount) + " of " +
                N(dialog.mRewardsPerTrack) + ", points " + N(dialog.mPoints) + " '" + dialog.mTitleFormat.mString + "' " +
                N(static_cast<bool>(dialog.mWindow)) + N(static_cast<bool>(dialog.mControls)) +
                N(static_cast<bool>(dialog.mPopup)) + N(static_cast<bool>(dialog.mRewardObject)) +
                N(static_cast<bool>(dialog.mToken)) + N(static_cast<bool>(dialog.mPerson)) +
                N(static_cast<bool>(dialog.mTracks)) + N(static_cast<bool>(dialog.mCosts)) + " " +
                N(static_cast<int32_t>(dialog.mOwned.size() + dialog.mChosen.size() + dialog.mUnidentifiedC8.size() +
                                       dialog.mUnidentifiedE8.size())));
        });
    // Ours alone: no aspirations, which the original leaves unset.
    {
        RewardsWorld world(ctx);
        Subject<Rewards> dialog(ctx, Route::kOurs);
        ++ctx.cases;
        if (dialog->mPrimaryAspiration != -1 || dialog->mSecondaryAspiration != -1) ctx.Fail("aspirations at first");
    }
    // The interfaces, through both faces.
    CompareRewards(ctx, "interfaces", "0x34a1b5", kPlain, [](Subject<Rewards> &dialog, RewardsWorld &) {
        dialog.Call<uint32_t>(1);
        for (uint32_t offset : {0u, 8u}) {
            for (uint32_t iid : {1u, static_cast<uint32_t>(cIGZWinProc::kIid), 0x999u, 0x34a1b5u}) {
                void *out = nullptr;
                const bool known = dialog.CallFace<bool>(offset, 0, iid, &out);
                Log(X(iid) + ": " + N(known) + (out ? " +" + N(static_cast<int32_t>(U(out) - U(dialog.get()))) : ""));
                if (known) Log("references " + N(static_cast<int32_t>(dialog.CallFace<uint32_t>(offset, 2))));
            }
            Log("references " + N(static_cast<int32_t>(dialog.CallFace<uint32_t>(offset, 1))));
        }
    });
}

DIFF_TEST(TSWinProcLTARewards_LoadAndDetach, 0x78757a) // and 0x788039; the folded 0x77e0df
{
    RewardsStands stands;
    const Variant<RewardsWorld> variants[] = {
        {"as it is", kPlain},
        {"no property host", [](RewardsWorld &w) { w.haveProperties = false; }},
        {"no title", [](RewardsWorld &w) { Remove(w.dialog, Rewards::kTitleText); }},
        {"no parent", [](RewardsWorld &w) { w.dialog.parent = nullptr; }},
        {"no window procedure to be", [](RewardsWorld &w) { w.dialog.faces.erase(kIidWinGen); }},
        {"no script", [](RewardsWorld &w) { w.scriptsLoad = false; }},
        {"a script that failed halfway", [](RewardsWorld &w) { w.scriptsReport = false; }},
        {"a script without a window", [](RewardsWorld &w) {
             w.scripts.erase(Rewards::kScriptInstance);
             w.makePanel = nullptr;
         }},
    };
    for (const auto &variant : variants) {
        CompareRewards(ctx, std::string("load: ") + variant.name, "LoadUIScript(0xbb40008", variant.tweak,
                       [](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           LogRewards(dialog.get());
                           // What a detach drops, besides the window and its controls.
                           Fill(world, dialog->mTracks, "tracks");
                           Fill(world, dialog->mCosts, "costs");
                           Fill(world, dialog->mUnidentifiedC8[3], "list3");
                           gLogReleases = true;
                           Open(dialog); // again, without the controls it had
                           Close(dialog, world);
                           gLogReleases = false;
                           LogRewards(dialog.get());
                       });
    }
    CompareRewards(ctx, "attach: null window", "attached 0", kPlain, [](Subject<Rewards> &dialog, RewardsWorld &world) {
        WindowMessage message{};
        Open(dialog);
        dialog->mWindow = world.host.As<ifaces::cIGZWin>();
        Log("attached " + N(dialog.Call<bool>(6, static_cast<void *>(nullptr), &message)));
        LogRewards(dialog.get());
    });
}

DIFF_TEST(TSWinProcLTARewards_LoadRewards, 0x786537) // and 0x78702f, 0x786f6c, 0x786b06
{
    RewardsStands stands;
    const auto dropFromPanels = [](uint32_t id) {
        return [id](RewardsWorld &w) { w.tweakPanel = [id](Win &panel) { Remove(panel, id); }; };
    };
    const auto aspirations = [](uint16_t bits) { return [bits](RewardsWorld &w) { w.SetPrimaryOnly(bits); }; };
    const Variant<RewardsWorld> variants[] = {
        {"as it is", kPlain},
        {"no token", [](RewardsWorld &w) { w.DropToken(kBenefitsToken); }},
        {"all owned", [](RewardsWorld &w) {
             for (int16_t p = 3; p < 7; ++p) w.TokenOf(kBenefitsToken)->SetProperty(p, 4);
         }},
        {"a negative count", [](RewardsWorld &w) { w.TokenOf(kBenefitsToken)->SetProperty(4, -2); }},
        {"no points", [](RewardsWorld &w) { w.person.data[kDataSpent] = 20; }},
        {"less than no points", [](RewardsWorld &w) { w.person.data[kDataEarned] = 0xfff0; }},
        {"no secondary aspiration", kNoSecondary},
        {"a secondary aspiration of 0", [](RewardsWorld &w) { w.SetSecondary(0); }},
        {"the first aspiration as the secondary one", [](RewardsWorld &w) { w.SetSecondary(1); }},
        {"never a secondary aspiration", [](RewardsWorld &w) {
             w.DropToken(kSecondaryToken);
             w.person.data[kDataAspirations] = 0x10;
         }},
        {"growing up", aspirations(0x40)},
        {"growing up and more", aspirations(0x41)},
        {"no aspiration", aspirations(0)},
        {"a toddler", [](RewardsWorld &w) { w.person.isToddler = true; }},
        {"a child", [](RewardsWorld &w) { w.person.isChild = true; }},
        {"a child, of all things a toddler", [](RewardsWorld &w) { w.person.isChild = w.person.isToddler = true; }},
        {"no costs", [](RewardsWorld &w) { w.constants.erase(0x101a); }},
        {"no place for track 2", [](RewardsWorld &w) { Remove(w.dialog, 0xab02); }},
        {"no points text", [](RewardsWorld &w) { Remove(w.dialog, Rewards::kPointsText); }},
        {"no title", [](RewardsWorld &w) { Remove(w.dialog, Rewards::kTitleText); }},
        {"no aspiration texts", [](RewardsWorld &w) {
             Remove(w.dialog, Rewards::kPrimaryAspirationText);
             Remove(w.dialog, Rewards::kSecondaryAspirationText);
         }},
        {"five tracks of five", [](RewardsWorld &w) { w.haveProperties = false; }},
        {"no tracks", [](RewardsWorld &w) { w.properties["kNumRewardTracks"] = "0"; }},
        {"no buttons in the panels", dropFromPanels(Rewards::kPanelButton)},
        {"no owned buttons in the panels", dropFromPanels(Rewards::kPanelOwnedButton)},
        {"no icons in the panels", dropFromPanels(Rewards::kPanelIcon)},
        {"no owned icons in the panels", dropFromPanels(Rewards::kPanelOwnedIcon)},
        {"no masks in the panels", dropFromPanels(Rewards::kPanelMask)},
        {"no chosen marks in the panels", dropFromPanels(Rewards::kPanelChosenMark)},
        {"masks higher than the icons", [](RewardsWorld &w) { w.panelMask.height = 40; }},
        {"masks lower than the icons", [](RewardsWorld &w) { w.panelMask.height = 24; }},
        {"masks wider than the icons", [](RewardsWorld &w) { w.panelMask.width = 40; }},
        {"no pictures", [](RewardsWorld &w) { w.pictures.clear(); }},
        {"nobody selected", [](RewardsWorld &w) { w.selected = nullptr; }},
        {"no neighbour", [](RewardsWorld &w) { w.neighborById.clear(); }},
        {"no inventory", [](RewardsWorld &w) { w.inventory = nullptr; }},
        {"a neighbour of another id", [](RewardsWorld &w) { w.person.data[kDataId] = 0x8021; }},
    };
    for (const auto &variant : variants) {
        CompareRewards(ctx, std::string("rewards: ") + variant.name, "rewards loaded", variant.tweak,
                       [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Load(ctx, dialog);
                           LogRewards(dialog.get());
                           gLogReleases = true;
                           Close(dialog, world);
                           gLogReleases = false;
                           LogRewards(dialog.get());
                       });
    }
    CompareRewards(ctx, "rewards: no window", "rewards loaded 0", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &) {
                       Open(dialog);
                       dialog->mWindow = nullptr;
                       Load(ctx, dialog);
                       LogRewards(dialog.get());
                   });
    CompareRewards(ctx, "rewards: no globals", "rewards loaded 0", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       world.cells.Set(0x10cc288, nullptr);
                       Load(ctx, dialog);
                       world.cells.Set(0x10cc288, &world.globals);
                       Close(dialog, world);
                   });
    // Loaded twice: the panels are made anew, and what the Sim has got since then counts.
    CompareRewards(ctx, "rewards: again", "track1.DestroyChildren", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       Load(ctx, dialog);
                       world.person.data[kDataEarned] = 40;
                       world.TokenOf(kBenefitsToken)->SetProperty(3, 3);
                       Log("again");
                       Load(ctx, dialog);
                       LogRewards(dialog.get());
                       Close(dialog, world);
                   });
}

DIFF_TEST(TSWinProcLTARewards_Panels, 0x786f6c) // and 0x78702f, 0x787ef3, 0x786b06 by themselves
{
    RewardsStands stands;
    CompareRewards(ctx, "panels", "one panel", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        Load(ctx, dialog);
        Log("anew");
        CallAt<void>(ctx, dialog, 0x78702f);
        Log("one track");
        dialog->mRewardsPerTrack = 2;
        CallAt<void>(ctx, dialog, 0x786f6c, 1, &world.track4);
        dialog->mRewardsPerTrack = 4;
        Log("one panel");
        Win *const panel = world.MakePanel();
        CallAt<void>(ctx, dialog, 0x786b06, 3, 3, panel);
        CallAt<void>(ctx, dialog, 0x786b06, 3, 3, panel); // its button is known by the reward now
        CallAt<void>(ctx, dialog, 0x786b06, 3, 4, panel); // another's panel: no such button
        dialog->mChosen[1] = 3, dialog->mPoints = 0;
        CallAt<void>(ctx, dialog, 0x786b06, 1, 3, world.MakePanel()); // new, and chosen already
        Log("all of them");
        CallAt<void>(ctx, dialog, 0x787ef3);
        Log("no panel script");
        world.scriptsLoad = false;
        CallAt<void>(ctx, dialog, 0x786f6c, 1, &world.track4);
        dialog->mTrackCount = 0;
        dialog->mPoints = -12;
        CallAt<void>(ctx, dialog, 0x787ef3);
        Remove(world.dialog, Rewards::kPointsText);
        CallAt<void>(ctx, dialog, 0x787ef3);
        Close(dialog, world);
    });
    CompareRewards(ctx, "panels: no place for one of the tracks", "updated", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       Load(ctx, dialog);
                       Remove(world.dialog, 0xab01);
                       Log("updated");
                       CallAt<void>(ctx, dialog, 0x787ef3);
                       Close(dialog, world);
                   });
}

// ---- choosing --------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcLTARewards_Choosing, 0x787650) // and 0x787fce, 0x78798f, 0x787ef3; the folded 0x5d6cc9, 0x77d9d1
{
    RewardsStands stands;
    const Variant<RewardsWorld> sims[] = {
        {"12 points", kPlain},
        {"1 point", [](RewardsWorld &w) { w.person.data[kDataSpent] = 19; }},
        {"2 points", [](RewardsWorld &w) { w.person.data[kDataSpent] = 18; }},
        {"no points", [](RewardsWorld &w) { w.person.data[kDataSpent] = 20; }},
        {"no costs", [](RewardsWorld &w) { w.constants.erase(0x101a); }},
        {"no secondary aspiration", kNoSecondary},
        {"growing up", [](RewardsWorld &w) { w.SetPrimaryOnly(0x40); }},
        {"a child", [](RewardsWorld &w) { w.person.isChild = true; }},
        {"a toddler", [](RewardsWorld &w) { w.person.isToddler = true; }},
    };
    for (const auto &sim : sims) {
        CompareRewards(ctx, std::string("choosing: ") + sim.name, "clicked 0x10010002: 1", sim.tweak,
                       [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Load(ctx, dialog);
                           const auto answers = [&] {
                               std::string line = "choosable and chosen:";
                               for (int32_t track = 1; track <= 4; ++track)
                                   for (int32_t reward = 0; reward <= 5; ++reward)
                                       line += " " + N(CallAt<bool>(ctx, dialog, 0x78798f, track, reward)) +
                                               N(CallAt<bool>(ctx, dialog, 0x77d9d1, track, reward));
                               Log(line);
                               LogRewards(dialog.get());
                           };
                           answers();
                           Toggle(dialog, world, 1, 2, true);
                           answers();
                           Toggle(dialog, world, 1, 3, true);
                           Toggle(dialog, world, 1, 4, true);
                           Toggle(dialog, world, 2, 1, true);
                           Toggle(dialog, world, 3, 3, true);
                           answers();
                           Toggle(dialog, world, 1, 2, false); // and with it the two after it
                           answers();
                           Toggle(dialog, world, 4, 2, true);
                           Toggle(dialog, world, 4, 2, false);
                           Toggle(dialog, world, 1, 3, true); // both at once
                           Toggle(dialog, world, 3, 1, false); // the Sim's already
                           answers();
                           Close(dialog, world);
                       });
    }
    CompareRewards(ctx, "rewards by id", "set 1", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        Load(ctx, dialog);
        for (bool chosen : {true, false}) {
            Log("set " + N(CallAt<bool>(ctx, dialog, 0x787650, 0x20003u, Junk(chosen))));
            LogRewards(dialog.get());
        }
        Close(dialog, world);
    });
    CompareRewards(ctx, "other clicks", "other 0", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        Load(ctx, dialog);
        WindowMessage other = Message(WindowMessage::kCommand, 7, Rewards::kCancelButton);
        Log("other " + N(dialog.Call<bool>(13, &world.dialog, &other)));
        for (uint32_t id : {0u, 0xa6001u, 0xa6004u, 0x20000000u, 0x0fffffffu}) Click(dialog, world, id);
        for (uint32_t id : {Rewards::kAcceptButton + 0u, Rewards::kCancelButton + 0u, 0x10010002u}) {
            WindowMessage click = Message(WindowMessage::kCommand, Rewards::kCommandButtonClick, id);
            Log("no window " + N(dialog.Call<bool>(25, static_cast<void *>(nullptr), &click)));
        }
        Click(dialog, world, 0x10010009); // a button that is not there is off
        LogRewards(dialog.get());
        Close(dialog, world);
    });
}

DIFF_TEST(TSWinProcLTARewards_SecondaryAspiration, 0x787650) // the chooser, and taking the aspiration back
{
    RewardsStands stands;
    struct Case {
        const char *name;
        const char *expected;
        Tweak tweak;
    };
    const auto choosing = [](int16_t aspiration, uint32_t answer) {
        return [=](RewardsWorld &w) {
            kNoSecondary(w);
            w.choose = [&w, aspiration, answer] {
                if (aspiration > 0) w.SetSecondary(aspiration);
                return answer;
            };
        };
    };
    const Case cases[] = {
        {"one is chosen", "chooser runs at 0x100", choosing(0x20, 1)},
        {"the last one is chosen", "chooser runs at 0x100", choosing(0x100, 0xabcd00)},
        {"the first one is chosen", "chooser runs at 0x100", choosing(1, 1)},
        {"accepted without one", "chooser runs at 0x100", choosing(-1, 1)},
        {"given up", "chooser runs at 0x100", choosing(-1, 0)},
        {"given up after all", "chooser runs at 0x100", choosing(0x20, 0)},
        {"nobody selected any more", "clicked 0x10040001: 1", [](RewardsWorld &w) {
             kNoSecondary(w);
             w.bridgeSelected = nullptr;
         }},
        {"somebody else selected", "chooser 0xbb40007 of neighbor41 and null loads", [](RewardsWorld &w) {
             kNoSecondary(w);
             Person &other = w.Make<Person>("other sim");
             other.data = {{kDataId, uint16_t{41}}};
             other.items = &w.items;
             w.bridgeSelected = &other;
             w.AddNeighbor(41, 141, "Bo", "Ash");
             w.choose = [&w] { return w.SetSecondary(0x10), 1u; };
         }},
        {"somebody without a neighbour selected", "clicked 0x10040001: 1", [](RewardsWorld &w) {
             kNoSecondary(w);
             Person &other = w.Make<Person>("other sim");
             other.data = {{kDataId, uint16_t{0x8029}}};
             w.bridgeSelected = &other;
         }},
        {"no costs", "clicked 0x10040001: 1", [](RewardsWorld &w) {
             kNoSecondary(w);
             w.constants.erase(0x101a);
         }},
        {"no texts for it", "chooser runs at 0x100", [=](RewardsWorld &w) {
             choosing(2, 1)(w);
             Remove(w.dialog, Rewards::kSecondaryAspirationText);
         }},
    };
    for (const Case &c : cases) {
        CompareRewards(ctx, std::string("secondary: ") + c.name, c.expected, c.tweak,
                       [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Load(ctx, dialog);
                           Toggle(dialog, world, 4, 1, true);
                           LogRewards(dialog.get());
                           if (dialog->mSecondaryAspiration >= 0) Toggle(dialog, world, 4, 2, true);
                           Toggle(dialog, world, 4, 1, false);
                           LogRewards(dialog.get());
                           Toggle(dialog, world, 4, 1, true); // and once more
                           LogRewards(dialog.get());
                           Click(dialog, world, Rewards::kCancelButton);
                           Close(dialog, world);
                       });
    }
    // The first reward of the other tracks asks nothing.
    CompareRewards(ctx, "secondary: other tracks", "clicked 0x10020001: 1", kNoSecondary,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       Load(ctx, dialog);
                       for (uint32_t track : {1u, 2u, 3u})
                           for (bool on : {true, false}) Toggle(dialog, world, track, 1, on);
                       Close(dialog, world);
                   });
}

DIFF_TEST(TSWinProcLTARewards_Accept, 0x786387) // and 0x787fce
{
    RewardsStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const Tweak &tweak,
                         std::map<int32_t, int32_t> chosen) {
        CompareRewards(ctx, "accept: " + what, expected, tweak,
                       [&ctx, &chosen](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Load(ctx, dialog);
                           for (const auto &track : chosen) dialog->mChosen[track.first] = track.second;
                           dialog->mPoints = 5;
                           Log("accept");
                           Click(dialog, world, Rewards::kAcceptButton);
                           LogRewards(dialog.get());
                           Close(dialog, world);
                       });
    };
    run("some rewards", "CT - GiveBenefits", kPlain, {{1, 3}, {2, 2}, {3, 4}, {4, 3}});
    run("some rewards, nothing to save before", "toolbar.MarkModified", kPlain, {{2, 1}});
    run("some rewards, something to save already", "sim.SetPersonData(0xda,0xf,1)",
        [](RewardsWorld &w) { w.isModified = true; }, {{2, 1}});
    run("a secondary aspiration", "CT - GiveBenefits", // which no script gives, unlike the reward of track 1
        [](RewardsWorld &w) { w.TokenOf(kBenefitsToken)->SetProperty(6, 0); }, {{1, 2}, {4, 1}});
    run("a secondary aspiration that is not there", "[33,36,0,0]", kNoSecondary, {{4, 3}});
    run("benefits at the end of those with a script", "CT - GiveBenefits",
        [](RewardsWorld &w) { w.AddConstants(0x1019, {8, 9, 10, -1, 9, 0, 0, 0, 0, 0, 0}); },
        {{1, 4}, {2, 4}, {3, 4}, {4, 4}});
    run("nothing chosen", "sim.SetPersonData(0xda,0xf,1)", kPlain, {});
    run("fewer than the Sim has", "sim.SetPersonData(0xda,0xf,1)", kPlain, {{3, 0}});
    run("nothing chosen, no controller", "sim.SetPersonData(0xda,0xf,1)", [](RewardsWorld &w) { w.lotObjects.clear(); }, {});
    CompareRewards(ctx, "accept: by itself", "CT - GiveBenefits", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       Load(ctx, dialog);
                       dialog->mChosen[2] = 1;
                       CallAt<void>(ctx, dialog, 0x786387);
                       Close(dialog, world);
                   });

    // Ours alone: without a controller the reward is still the Sim's (the original crashes, see above).
    RewardsWorld world(ctx);
    Subject<Rewards> dialog(ctx, Route::kOurs);
    Open(dialog);
    dialog->LoadRewards();
    world.lotObjects.clear();
    dialog->mChosen[2] = 1;
    gLog.clear();
    dialog->AcceptRewards();
    ++ctx.cases;
    if (gLog != std::vector<std::string>{"sim.SetPersonData(0xda,0x8,1)", "toolbar.MarkModified"} ||
        world.TokenOf(kBenefitsToken)->GetProperty(4) != 1)
        ctx.Fail("no controller: ours does something else");
    Close(dialog, world);
}

DIFF_TEST(TSWinProcLTARewards_Cancel, 0x7864ee)
{
    RewardsStands stands;
    for (int32_t trackCount : {4, 3, 2}) {
        for (int32_t owned : {0, 1, -1}) {
            for (int32_t chosen : {0, 1, 3, -1}) {
                CompareRewards(ctx, "cancel: " + N(owned) + " and " + N(chosen) + " of track " + N(trackCount), "cancelled",
                               kPlain, [&](Subject<Rewards> &dialog, RewardsWorld &world) {
                                   Open(dialog);
                                   Load(ctx, dialog);
                                   dialog->mTrackCount = trackCount;
                                   dialog->mOwned[trackCount] = owned;
                                   dialog->mChosen[trackCount] = chosen;
                                   CallAt<void>(ctx, dialog, 0x7864ee);
                                   Log("cancelled");
                                   Close(dialog, world);
                               });
            }
        }
    }
    CompareRewards(ctx, "cancel: the button", "winMgr.SendInputEvent(0xf,dialog,0)", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       Load(ctx, dialog);
                       dialog->mChosen[2] = 2;
                       Click(dialog, world, Rewards::kCancelButton);
                       Close(dialog, world);
                   });
}

// ---- what a reward is ------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcLTARewards_Indices, 0x787345) // and 0x78730c
{
    RewardsStands stands;
    CompareRewards(ctx, "indices", "rewards", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        Load(ctx, dialog);
        Log("rewards");
        for (int32_t perTrack : {4, 5}) {
            dialog->mRewardsPerTrack = perTrack;
            for (int16_t aspiration : {-1, 0, 1, 3, 8}) {
                dialog->mPrimaryAspiration = static_cast<int16_t>(aspiration < 0 ? 2 : aspiration);
                dialog->mSecondaryAspiration = aspiration;
                std::string line = N(perTrack) + " per track, aspiration " + N(aspiration) + ":";
                for (int32_t track = 1; track <= 5; ++track)
                    for (int32_t reward = 0; reward <= 5; ++reward)
                        line += " " + N(CallAt<int32_t>(ctx, dialog, 0x787345, track, reward));
                Log(line);
            }
        }
        std::string line = "aspirations:"; // every run of the same answer
        int32_t last = -2;
        for (uint32_t bits = 0; bits < 0x10000; ++bits) {
            const int32_t index = CallAt<int16_t>(ctx, dialog, 0x78730c, 0x77770000u | bits);
            if (index != last) line += " " + X(bits) + ":" + N(index);
            last = index;
        }
        Log(line);
        Close(dialog, world);
    });
}

DIFF_TEST(TSWinProcLTARewards_TextsAndImages, 0x7873dc) // and 0x7874e9
{
    RewardsStands stands;
    const Variant<RewardsWorld> sims[] = {
        {"as it is", kPlain},
        {"no secondary aspiration", [](RewardsWorld &w) {
             kNoSecondary(w);
             w.Text_(kLtaGroup, 0x95, 0xffff, "nothing|at all");
         }},
        {"growing up", [](RewardsWorld &w) { w.SetPrimaryOnly(0x40); }},
        {"a child", [](RewardsWorld &w) { w.person.isChild = true; }},
        {"a toddler", [](RewardsWorld &w) { w.person.isToddler = true; }},
        {"odd texts", [](RewardsWorld &w) {
             w.Text_(kLtaGroup, 0x95, 1, "no description");
             w.Text_(kLtaGroup, 0x95, 2, "");
             w.Text_(kLtaGroup, 0x95, 3, "|only a description");
             w.pictures.erase(5);
         }},
    };
    for (const auto &sim : sims) {
        CompareRewards(ctx, std::string("texts: ") + sim.name, "texts 1", sim.tweak,
                       [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Load(ctx, dialog);
                           for (int32_t track = 1; track <= 4; ++track) {
                               for (int32_t reward = 1; reward <= 4; ++reward) {
                                   cRZString title("old"), description("old");
                                   Log("texts " + N(CallAt<bool>(ctx, dialog, 0x7873dc, track, reward, &title, &description)) +
                                       " '" + title.mString + "' '" + description.mString + "'");
                                   void *image = nullptr;
                                   const bool found = CallAt<bool>(ctx, dialog, 0x7874e9, track, reward, kIidBuffer, &image);
                                   Log("picture " + N(found) + NameOf(U(image)));
                                   if (image) CallSlot<uint32_t>(image, 2);
                               }
                           }
                           Close(dialog, world);
                       });
    }
}

DIFF_TEST(TSWinProcLTARewards_FilterMessage, 0x7870dd) // and 0x7873dc, 0x7874e9
{
    RewardsStands stands;
    const auto send = [](Subject<Rewards> &dialog, uint32_t id, void *window) {
        WindowMessage message = Message(id);
        Log("message " + X(id) + ": " + N(dialog.CallFace<bool>(8, 3, window, &message)));
        Log(PopupText(dialog->mPopup.Get()));
    };
    const Variant<RewardsWorld> sims[] = {
        {"as it is", kPlain},
        {"no secondary aspiration", kNoSecondary},
        {"the first aspiration as the secondary one", [](RewardsWorld &w) { w.SetSecondary(1); }},
        {"growing up", [](RewardsWorld &w) { w.SetPrimaryOnly(0x40); }},
        {"a child", [](RewardsWorld &w) { w.person.isChild = true; }},
        {"a toddler", [](RewardsWorld &w) { w.person.isToddler = true; }},
        {"no pictures", [](RewardsWorld &w) { w.pictures.clear(); }},
    };
    for (const auto &sim : sims) {
        CompareRewards(ctx, std::string("pointer over the rewards: ") + sim.name, "'title 2' 'gives 2'", sim.tweak,
                       [&](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Load(ctx, dialog);
                           send(dialog, WindowMessage::kMouseMove, &world.ButtonOf(1, 1)->window);
                           send(dialog, WindowMessage::kMouseEnter, nullptr);
                           send(dialog, WindowMessage::kMouseEnter, &world.dialog); // no button
                           send(dialog, WindowMessage::kMouseExit, &world.dialog);
                           for (uint32_t track = 1; track <= 4; ++track) {
                               for (uint32_t reward = 1; reward <= 4; ++reward) {
                                   Win &button = world.ButtonOf(track, reward)->window;
                                   send(dialog, WindowMessage::kMouseEnter, &button);
                                   send(dialog, WindowMessage::kMouseExit, &button);
                               }
                           }
                           Close(dialog, world); // and the popup's window with it
                           LogRewards(dialog.get());
                       });
    }
    CompareRewards(ctx, "leaving first", "'' ''", kPlain, [&](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        Load(ctx, dialog);
        send(dialog, WindowMessage::kMouseExit, &world.ButtonOf(1, 3)->window);
        Close(dialog, world);
    });
}

DIFF_TEST(TSWinProcLTARewards_ShowModal, 0x787d93)
{
    RewardsStands stands;
    const Variant<RewardsWorld> variants[] = {
        {"as it is", kPlain},
        {"no toolbar", [](RewardsWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"no controller", [](RewardsWorld &w) { w.lotObjects.clear(); }},
        {"no main window", [](RewardsWorld &w) { w.mainWindow = nullptr; }},
        {"no window manager", [](RewardsWorld &w) { w.winMgrService = nullptr; }},
        {"nobody selected", [](RewardsWorld &w) { w.selected = nullptr; }},
        {"no script", [](RewardsWorld &w) { w.scriptsLoad = false; }},
        {"odd sizes", [](RewardsWorld &w) { w.dialog.width = 1101, w.dialog.height = 772; }},
    };
    for (const auto &variant : variants) {
        CompareRewards(ctx, std::string("show: ") + variant.name, "shown", variant.tweak,
                       [](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           world.dialog.On<5, 0>([&dialog, &world](const uint32_t *) {
                               Log("dialog.Teardown, showing " + N(dialog->mShowing));
                               world.dialog.proc = nullptr;
                               WindowMessage message{};
                               dialog.Call<bool>(7, &world.dialog, &message);
                               return 1u;
                           });
                           // The player chooses a reward, looks at it, and accepts.
                           world.modal = [&dialog, &world] {
                               Log("modal, showing " + N(dialog->mShowing));
                               if (!world.mainWindow || world.lotObjects.empty()) return;
                               Toggle(dialog, world, 1, 2, true);
                               WindowMessage enter = Message(WindowMessage::kMouseEnter);
                               dialog.CallFace<bool>(8, 3, &world.ButtonOf(1, 2)->window, &enter);
                               // Accepting asks the toolbar.
                               const bool toolbar = *GameAddress<void *>(0x10cc28c) != nullptr;
                               Click(dialog, world, toolbar ? Rewards::kAcceptButton : Rewards::kCancelButton);
                           };
                           Log("shown " + X(dialog.Call<uint32_t>(27)));
                           LogRewards(dialog.get());
                           if (dialog->mWindow) Close(dialog, world);
                           world.LogInventory();
                       });
    }
    CompareRewards(ctx, "show: already", "shown 0x0", kPlain, [](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        dialog->mShowing = true;
        Log("shown " + X(dialog.Call<uint32_t>(27)));
        LogRewards(dialog.get());
        Close(dialog, world);
    });
}

DIFF_TEST(TSWinProcLTARewardPopup_LifetimeAndContent, 0x787a7a) // and 0x786029, 0x78617e, 0x786343; the folded 0x70eb5f,
                                                                // 0x70d571
{
    Stands stands;
    CheckPopup<RewardPopup>(ctx, "LTARewardPopup", false);
}
