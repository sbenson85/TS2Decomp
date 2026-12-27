// Differential tests for what cTSUISimEditor's buttons and tabs do (src/ui/cTSUISimEditorHandlers.size.cpp, lane 261226zb).
// The world: tests/ui_sim_editor_ui_fixture.h. The editor's virtual functions are logged (tests/ui_sim_editor_look.cpp and
// _helpers.cpp test them); the others that a handler calls run on both sides.
//
// Narrowings:
//  - 0x5e0b68, 0x5e0f2f, 0x5e085f and the tabs run with a Sim being edited: their buttons are on a Sim's panels, and
//    0x5e08e8, 0x5e0bcf and the setters read it unchecked.
//  - 0x5e19c2 runs with a neighbour for each Sim of the family (0x5e1a8a reads it unchecked); the CAS system makes both.
//  - 0x5dfbe0 and 0x5e085f go back to the family only with the panels of the script there (0x5e054f reads them unchecked).
//  - 0x5e9ef7 runs with a neighbour for the Sim (0x5e9fb2 and on).
#include "ui_sim_editor_ui_fixture.h"

namespace simedit {
namespace {

constexpr uint32_t kSim = 0x31, kOther = 0x42, kThird = 0x53;
constexpr uint32_t kHumans = 0x8c6b1ca2, kFirstTab = 0x8c6b0000, kPersonalityTab = 0x8c6b0005;

SimEditorData &Edit(FullScene &s, uint32_t species = kEditorHuman, uint32_t age = kEditorAdult, uint32_t gender = 1)
{
    SimEditorData &sim = s.AddSim(kSim, age, gender, 1u << (species ? species - 1 : 0));
    s.e->SpeciesIs(species);
    s.e->SetChangesTo(0);
    Access::SelectedSim(*s.e) = kSim;
    Access::ShowsFamily(*s.e) = false;
    ClearLog();
    return sim;
}
// The panel of the tab that is selected.
void OpenPanel(FullScene &s, uint32_t tab = kPersonalityTab)
{
    WinThing *const panel = s.Child(s.mainWindow, 0xcb980e88);
    Access::Panels(*s.e)[tab] = panel->As<ifaces::cIGZWin>();
    Access::PanelTabs(*s.e).mSelected = tab;
}

} // namespace

// ---- the family's buttons ----

DIFF_TEST(SimEditorHandlers_OnCancelFamily, 0x5e0789)
{
    UIStands stands;
    for (const uint32_t mode : {0u, 1u, 2u})
        for (const uint32_t answer : {0x5301814cu, 0x53018149u, 0u})
            EachUI(ctx, "mode " + Hex(mode) + " answer " + Hex(answer), [&](UIScene &s) {
                Edit(s);
                Access::Mode(*s.e) = mode;
                s.dialogAnswer = answer;
                s.Run("OnCancelFamily", 0x105);
            });
}

DIFF_TEST(SimEditorHandlers_OnFamilyDone, 0x5e12af)
{
    UIStands stands;
    for (int kind = 0; kind < 6; ++kind)
        EachUI(ctx, "kind " + N(kind), [&](UIScene &s) {
            Edit(s, kEditorHuman, kind == 1 ? kEditorChild : kEditorAdult);
            if (kind == 2) s.validName = false;
            if (kind == 3) s.hasCommon = false;
            if (kind == 4) s.hasFlash = false;
            Access::ShowsFamily(*s.e) = kind != 5;
            s.Run("OnFamilyDone", 0x122);
            Log("state " + Hex(Access::SaveState(*s.e)) + " flash " + Tag(Access::CameraFlash(*s.e).Get()));
        });
}

DIFF_TEST(SimEditorHandlers_Descriptions, 0x5e1394) // with 0x5e1356
{
    UIStands stands;
    for (const bool visible : {false, true})
        EachUI(ctx, "the family's, visible " + N(visible), [&](UIScene &s) {
            s.Child(s.mainWindow, 0x6cb7da9a)->visible = visible;
            s.Run("OnFamilyDescription", 0x8cb7b638);
        });
    EachUI(ctx, "no family's", [](UIScene &s) {
        s.Lack(0x6cb7da9a);
        s.Run("OnFamilyDescription", 0x8cb7b638);
    });

    constexpr uint32_t kButton = 0x8cb7c11f, kField = 0x4cd0fdd9, kClosed = 0xad06600a;
    for (const bool open : {false, true})
        for (const bool hasText : {false, true})
            for (const uint32_t missing : {0u, kButton, uint32_t(cIGZWinBtn::kIID), kField, uint32_t(cIGZWinGen::kIID),
                                           uint32_t(cITSWinProcRequiredText::kIid), kClosed})
                EachUI(ctx, "a Sim's, open " + N(open) + " text " + N(hasText) + " missing " + Hex(missing), [&](UIScene &s) {
                    Edit(s);
                    OpenPanel(s);
                    s.buttonOn = open;
                    s.hasText = hasText;
                    if (missing) s.Lack(missing);
                    s.Run("OnSimDescription", kButton);
                });
    for (const bool empty : {false, true})
        EachUI(ctx, "no panel " + N(empty), [&](UIScene &s) {
            Edit(s);
            OpenPanel(s);
            if (empty) Access::Panels(*s.e)[kPersonalityTab] = nullptr;
            else Access::PanelTabs(*s.e).mSelected = kFirstTab;
            s.Run("OnSimDescription", kButton);
        });
}

// ---- a Sim's buttons ----

DIFF_TEST(SimEditorHandlers_OnCancelSim, 0x5e085f) // with 0x5de7cd
{
    UIStands stands;
    enum Kind { kPlain, kNoSteps, kSaved, kSavedSame, kNoChooser, kNew, kKinds };
    for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorLargeDog), uint32_t(kEditorCat)})
        for (int kind = 0; kind < kKinds; ++kind)
            for (const uint32_t answer : {0x53018149u, 0x5301814cu})
                EachUI(ctx, "species " + Hex(species) + " kind " + N(kind) + " answer " + Hex(answer), [&](UIScene &s) {
                    Edit(s, species);
                    if (kind != kNoSteps)
                        for (uint32_t i = 0; i < 3; ++i) s.AddStep(kSim, int32_t(i), 5 + i);
                    Access::EditsMadeSim(*s.e) = kind != kNew;
                    auto &look = Access::SavedLook(*s.e);
                    if (kind == kSaved || kind == kSavedSame) {
                        look.mValid = true;
                        look.mSpecies = kind == kSaved ? uint32_t(kEditorSmallDog) : species;
                        look.mAge = kEditorElder;
                        look.mGender = 0;
                        look.mFirstName.FromChar("Rex");
                    }
                    if (kind == kNoChooser) Access::Chooser(*s.e) = nullptr;
                    s.nextSim = kOther;
                    s.dialogAnswer = answer;
                    s.Run("OnCancelSim", 0xed012a1c);
                });
}

DIFF_TEST(SimEditorHandlers_OnSimDone, 0x5e0b68)
{
    UIStands stands;
    for (int kind = 0; kind < 5; ++kind)
        EachUI(ctx, "kind " + N(kind), [&](UIScene &s) {
            // A pet needs no more than its name.
            SimEditorData &sim = Edit(s, kEditorCat);
            Access::ActiveCategory(*s.e) = 0x20;
            s.AddStep(kSim, 1, 5);
            if (kind == 1) sim.mFirstName.FromChar("");
            if (kind == 2) Access::SelectedSim(*s.e) = 1; // which is not dressed again
            if (kind == 3) Access::Chooser(*s.e) = nullptr;
            if (kind == 4) {
                difftest::NotCounted notCounted;
                sim.mOutfits[kEditorAdult][0] = s.stored.As<Outfit>();
                s.stored.meshOverlays = false;
            }
            // The Sim is saved while its undo steps are still there.
            s.body.On(&nTSCASCore::cITSCASBodyPartSystem::SaveSnapshot, [&s](const uint32_t *a) {
                Log("SaveSnapshot(" + Hex(a[0]) + ") with " + N(Access::Histories(*s.e)[int32_t(kSim)].mUndo.size()) + " undo steps");
                return Al(true);
            });
            s.Run("OnSimDone", 0xec6b2109);
        });
}

DIFF_TEST(SimEditorHandlers_OnRandomize, 0x5e0f2f)
{
    UIStands stands;
    for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorLargeDog), uint32_t(kEditorCat), uint32_t(kEditorSmallDog)})
        for (const bool breeds : {false, true})
            EachUI(ctx, "species " + Hex(species) + " breeds " + N(breeds), [&](UIScene &s) {
                Edit(s, species);
                s.storedLoads = breeds;
                s.Run("OnRandomize", 0xac3405df);
            });
}

DIFF_TEST(SimEditorHandlers_OpenOverHumanPanels, 0x5e1518) // with 0x5e15df
{
    UIStands stands;
    for (const char *const handler : {"OnOpenSimBin", "OnOpenSkinTones"})
        for (const uint32_t missing : {0u, kHumans, 0xcb980e86u, 0xcb980e92u, uint32_t(nTSUICAS::cITSUICASComponentBin::kIid),
                                       uint32_t(nTSUICAS::cITSUICASComponentSkinTone::kIid)})
            EachUI(ctx, std::string(handler) + " missing " + Hex(missing), [&](UIScene &s) {
                Edit(s);
                if (missing) s.Lack(missing);
                s.Run(handler, 0x8d014f8d);
            });
}

DIFF_TEST(SimEditorHandlers_UnidentifiedSlot8, 0x5dfbe0)
{
    UIStands stands;
    const auto done = [](UIScene &s, uint32_t accepted, uint32_t cancelled) {
        s.Slot(0x5dfbe0, [](Full &e, uint32_t a, uint32_t c) { e.Full::OnCoveringPanelClosed(a, c); }, accepted,
            cancelled);
    };
    for (uint32_t category = 1; category < 0x10000; category <<= 1)
        EachUI(ctx, "category " + Hex(category), [&](UIScene &s) {
            Edit(s);
            Access::ActiveCategory(*s.e) = uint16_t(category);
            done(s, 1, 0);
        });
    for (const uint32_t accepted : {0u, 1u, 0x100u})
        for (const uint32_t cancelled : {0u, 1u, 0x100u})
            for (const bool panels : {false, true}) {
                if (!panels && cancelled == 1) continue;
                EachUI(ctx, "accepted " + Hex(accepted) + " cancelled " + Hex(cancelled) + " panels " + N(panels), [&](UIScene &s) {
                    Edit(s);
                    s.AddSim(kOther);
                    Access::ActiveCategory(*s.e) = 0x20;
                    if (!panels) s.Lack(kHumans);
                    s.dialogAnswer = 0x5301814a;
                    done(s, accepted, cancelled);
                });
            }
}

DIFF_TEST(SimEditorHandlers_UndoRedo, 0x5e16a6) // with 0x5e1286
{
    UIStands stands;
    for (const bool family : {false, true})
        for (const bool edited : {false, true})
            EachUI(ctx, "family " + N(family) + " edited " + N(edited), [&](UIScene &s) {
                Edit(s);
                Access::ShowsFamily(*s.e) = family;
                if (!edited) s.e->edited = 0;
                s.Run("OnUndo", 0x8d24d87a);
                s.Run("OnRedo", 0x8d24d88d);
            });
}

// ---- the main tabs ----

DIFF_TEST(SimEditorHandlers_MainTabs, 0x5e19c2) // with 0x5e1c75
{
    UIStands stands;
    for (int kind = 0; kind < 6; ++kind)
        for (const uint32_t mode : {0u, 1u})
            EachUI(ctx, "relationships " + N(kind) + " mode " + Hex(mode), [&](UIScene &s) {
                Edit(s);
                s.AddSim(kOther);
                s.AddSim(kThird);
                Access::Mode(*s.e) = mode;
                Access::MainTabs(*s.e).mSelected = kind == 1 ? 0xccb70002 : 0xccb70001;
                if (kind == 2) s.classes[0xcc337864] = nullptr;
                if (kind == 3) s.scriptLoads = false;
                if (kind == 4) s.Lack(cIGZWinGen::kIID);
                if (kind == 5) s.Lack(0x2000);
                s.Run("OnRelationshipsTab", 0xccb70001);
            });
    for (const uint32_t selected : {0xccb70001u, 0xccb70002u})
        for (const uint32_t missing : {0u, 0x6cb7bf0du, uint32_t(cITSWinProcUCPSubPanel::kIID)})
            EachUI(ctx, "options, selected " + Hex(selected) + " missing " + Hex(missing), [&](UIScene &s) {
                Access::MainTabs(*s.e).mSelected = selected;
                if (missing) s.Lack(missing);
                s.Run("OnOptionsTab", 0xccb70001);
            });
}

// ---- the tabs of what a Sim is ----

DIFF_TEST(SimEditorHandlers_HumanTabs, 0x5e18f9) // with 0x5e1c1b and 0x5e1baa
{
    UIStands stands;
    const auto run = [&](const char *handler, auto &(*tabs)(Full &), uint32_t id, uint32_t age, uint32_t gender) {
        for (const bool selected : {true, false})
            EachUI(ctx, std::string(handler) + " " + Hex(id) + " age " + Hex(age) + " gender " + N(int32_t(gender)) + " selected " +
                              N(selected),
                     [&](UIScene &s) {
                         Edit(s, kEditorHuman, age, gender);
                         tabs(*s.e).mSelected = selected ? id : id + 1;
                         s.Run(handler, id);
                         // A second time nothing changes, but what was marked stays so.
                         s.Run(handler, id);
                         s.e->SetChangesTo(0);
                         s.Run(handler, id);
                     });
    };
    for (uint32_t id = 0x200; id <= 0x206; ++id)
        for (const uint32_t age : {uint32_t(kEditorToddler), uint32_t(kEditorAdult)}) run("OnAgeTab", &Access::AgeTabs, id, age, 0);
    for (uint32_t id = 0x400; id <= 0x404; ++id)
        for (const uint32_t gender : {0u, 1u}) run("OnGenderTab", &Access::GenderTabs, id, kEditorAdult, gender);
    for (uint32_t id = 0x2c720000; id <= 0x2c720002; ++id) run("OnFitnessTab", &Access::FitnessTabs, id, kEditorTeen, 1);
    for (const int32_t changes : {0x80, 0x10, 0x90, 0x20})
        EachUI(ctx, "fitness left, changes " + Hex(uint32_t(changes)), [&](UIScene &s) {
            Edit(s);
            s.e->SetChangesTo(changes);
            Access::FitnessTabs(*s.e).mSelected = 0x2c720001;
            s.Run("OnFitnessTab", 0x2c720000);
        });
}

DIFF_TEST(SimEditorHandlers_OnSkinToneTab, 0x5e1d11)
{
    UIStands stands;
    constexpr uint32_t kTab = 0x2cb70002;
    for (int kind = 0; kind < 6; ++kind)
        EachUI(ctx, "kind " + N(kind), [&](UIScene &s) {
            Edit(s);
            Access::SkinToneTabs(*s.e).mSelected = kind == 1 ? kTab + 1 : kTab;
            WinThing *const button = s.Child(s.mainWindow, kTab);
            {
                difftest::NotCounted notCounted;
                button->caption.FromChar(kind == 3   ? ""
                                         : kind == 4 ? "00000005-0000-0006-0000-000700000008" // the one it has
                                         : kind == 5 ? "not a key"
                                                     : "00000077-0000-0001-0000-000200000003");
            }
            if (kind == 2) s.Lack(kTab);
            s.Run("OnSkinToneTab", kTab);
            difftest::NotCounted notCounted;
            button->caption.FromChar("");
        });
}

DIFF_TEST(SimEditorHandlers_PetTabs, 0x5e16d5) // with 0x5e173c
{
    UIStands stands;
    for (const bool selected : {true, false}) {
        for (uint32_t id = 0x31372000; id <= 0x31372004; ++id)
            for (const uint32_t age : {uint32_t(kEditorElder), uint32_t(kEditorAdult)})
                EachUI(ctx, "age " + Hex(id) + " of " + Hex(age) + " selected " + N(selected), [&](UIScene &s) {
                    Edit(s, kEditorCat, age);
                    Access::PetAgeTabs(*s.e).mSelected = selected ? id : 0;
                    s.Run("OnPetAgeTab", id);
                });
        for (const uint32_t id : {0x31371000u, 0x31371001u})
            for (const uint32_t gender : {0u, 1u})
                EachUI(ctx, "gender " + Hex(id) + " of " + Hex(gender) + " selected " + N(selected), [&](UIScene &s) {
                    Edit(s, kEditorLargeDog, kEditorAdult, gender);
                    Access::PetGenderTabs(*s.e).mSelected = selected ? id : 0;
                    s.Run("OnPetGenderTab", id);
                });
    }
}

DIFF_TEST(SimEditorHandlers_OnPetSpeciesTab, 0x5e1790)
{
    UIStands stands;
    for (const uint32_t species : {uint32_t(kEditorLargeDog), uint32_t(kEditorSmallDog), uint32_t(kEditorCat)})
        for (uint32_t id = 0x31374000; id <= 0x31374003; ++id)
            for (int kind = 0; kind < 4; ++kind)
                EachUI(ctx, "from " + Hex(species) + " to " + Hex(id) + " kind " + N(kind), [&](UIScene &s) {
                    Edit(s, species, kEditorElder);
                    if (kind == 3) Access::Histories(*s.e)[int32_t(kOther)].mUndo.resize(1); // of an earlier Sim with the new one's id
                    Access::PetSpeciesTabs(*s.e).mSelected = kind == 1 ? 0 : id;
                    s.nextSim = kind == 2 ? 0 : kOther; // the new Sim cannot be made
                    s.Run("OnPetSpeciesTab", id);
                });
}

// ---- what a Sim has to have ----

DIFF_TEST(SimEditorHandlers_ValidateSim, 0x5e9ef7)
{
    UIStands stands;
    const auto validate = [](UIScene &s, bool tell) {
        Log("valid " + N(s.Do<bool>(0x5e9ef7, Body(&Full::ValidateSim), tell)));
    };
    // A Sim that has everything.
    const auto fill = [](FullScene &s) {
        for (const int32_t trait : {6, 2, 5, 7, 3}) s.Of(kSim).SetAttribute(trait, 500);
        s.Of(kSim).SetAttribute(0x2e, 1);
        s.Of(kSim).SetAttribute(0xb6, 0x11);
        s.Of(kSim).SetAttribute(0xb9, 4);
    };
    const auto run = [&](const std::string &what, uint32_t species, uint32_t age, uint32_t mode,
                         const std::function<void(UIScene &, SimEditorData &)> &spoil) {
        for (const bool tell : {false, true})
            EachUI(ctx, what + " species " + Hex(species) + " age " + Hex(age) + " mode " + Hex(mode) + " tell " + N(tell),
                     [&](UIScene &s) {
                         SimEditorData &sim = Edit(s, species, age);
                         Access::Mode(*s.e) = mode;
                         fill(s);
                         for (const uint32_t tab : {kFirstTab, kPersonalityTab})
                             Access::Panels(*s.e)[tab] =
                                 s.Child(s.mainWindow, tab == kFirstTab ? 0xcb980e81 : 0xcb980e84)->As<ifaces::cIGZWin>();
                         spoil(s, sim);
                         validate(s, tell);
                     });
    };
    const auto nothing = [](UIScene &, SimEditorData &) {};
    using Spoil = std::function<void(UIScene &, SimEditorData &)>;
    const auto field = [](int32_t index, uint32_t value) -> Spoil {
        return [=](UIScene &s, SimEditorData &) { s.Of(kSim).SetAttribute(index, value); };
    };
    const std::pair<const char *, Spoil> spoils[] = {
        {"complete", nothing},
        {"no first name", [](UIScene &, SimEditorData &sim) { sim.mFirstName.FromChar(""); }},
        {"no last name", [](UIScene &, SimEditorData &sim) { sim.mLastName.FromChar(""); }},
        {"no names", [](UIScene &, SimEditorData &sim) { sim.mFirstName.FromChar(""), sim.mLastName.FromChar(""); }},
        {"bad names", [](UIScene &s, SimEditorData &) { s.validName = false; }},
        {"bad first name", [](UIScene &s, SimEditorData &) { s.badName = "First0x31"; }},
        {"bad last name", [](UIScene &s, SimEditorData &) { s.badName = "Last0x31"; }},
        {"no aspiration", field(0x2e, 0)},
        {"one turn-on", field(0xb6, 0x10)},
        {"no turn-ons", field(0xb6, 0)},
        {"a high turn-on", field(0xb6, 0x8000)},
        {"high turn-ons", [](UIScene &s, SimEditorData &) { s.Of(kSim).SetAttribute(0xb6, 0), s.Of(kSim).SetAttribute(0xb7, 0x8001); }},
        {"another turn-on", [](UIScene &s, SimEditorData &) { s.Of(kSim).SetAttribute(0xb6, 1), s.Of(kSim).SetAttribute(0xc9, 2); }},
        {"a negative turn-on", [](UIScene &s, SimEditorData &) { s.Of(kSim).SetAttribute(0xb6, 0), s.Of(kSim).SetAttribute(0xc9, 0x8000); }},
        {"no turn-off", field(0xb9, 0)},
        {"the first turn-off", [](UIScene &s, SimEditorData &) { s.Of(kSim).SetAttribute(0xb9, 0), s.Of(kSim).SetAttribute(0xb8, 1); }},
        {"the last turn-off", [](UIScene &s, SimEditorData &) { s.Of(kSim).SetAttribute(0xb9, 0), s.Of(kSim).SetAttribute(0xca, 1); }},
        {"little personality", field(3, 415)},
        {"just enough personality", field(3, 420)},
        {"a high minimum", [](UIScene &s, SimEditorData &) { s.e->SetProperty("kMinPersonalityTraitsValue", "2501"); }},
        {"a low minimum", [](UIScene &s, SimEditorData &) {
             s.e->SetProperty("kMinPersonalityTraitsValue", "300");
             for (const int32_t trait : {6, 2, 5, 7}) s.Of(kSim).SetAttribute(trait, 0);
         }},
        {"no panels", [](UIScene &s, SimEditorData &sim) { Access::Panels(*s.e).clear(), sim.mFirstName.FromChar(""); }},
        {"no field", [](UIScene &s, SimEditorData &sim) { s.Lack(0x8c6b1eb9), sim.mFirstName.FromChar(""); }},
        {"no component", [](UIScene &s, SimEditorData &sim) {
             s.Lack(nTSUICAS::cITSUICASComponent::kIid);
             sim.mFirstName.FromChar("");
         }},
        {"no Sim", [](UIScene &s, SimEditorData &) { s.e->edited = 0; }},
    };
    for (const auto &[what, spoil] : spoils) {
        for (uint32_t age = 0; age < 7; ++age) run(what, kEditorHuman, age, 0, spoil);
        run(what, kEditorHuman, kEditorYoungAdult, 1, spoil);
        for (const uint32_t species : {uint32_t(kEditorLargeDog), uint32_t(kEditorCat)})
            for (const uint32_t mode : {0u, 1u}) run(what, species, kEditorAdult, mode, spoil);
    }
}

// ---- a saved look ----

DIFF_TEST(SimEditorHandlers_RestoreLook, 0x5de7cd)
{
    UIStands stands;
    using Look = Full::SavedLook;
    const auto fill = [](Look &look) {
        look.mValid = true;
        look.mAge = kEditorElder;
        look.mGender = 0;
        look.mFirstName.FromChar("Rex");
        look.mDescription.FromChar("A good dog");
        look.mEyeColor = K(1, 2, 3, 4);
        look.mAltEyeColor = K(5, 6, 7, 8);
        look.mCoatFlags = 0x55;
        look.mCoatShape.mName.FromChar("shape");
        look.mCoatShape.mAmount = 0.25f;
        look.mCoatLayers.resize(2);
        look.mCoatLayers[1].mTexture.FromChar("texture");
        look.mPetBodyOptions[0] = K(9, 9, 9, 9);
        look.mPetBodyOptions[1] = K(8, 8, 8, 8);
        const std::pair<Names *, const char *> lists[] = {{&look.mPsdNames, "psd"}, {&look.mPbdNames, "pbd"}, {&look.mPaccNames, "pacc"}};
        for (const auto &[names, text] : lists) names->emplace_back(cRZString(text));
    };
    for (uint32_t from = 0; from < 4; ++from)
        for (uint32_t species = 0; species < 4; ++species)
            EachUI(ctx, "from " + Hex(from) + " to " + Hex(species), [&](UIScene &s) {
                Edit(s, species);
                Look look;
                fill(look);
                look.mSpecies = from;
                s.On<void>(&look, 0x5de7cd, Body(&Look::Restore), static_cast<Full *>(s.e));
            });
    for (int kind = 0; kind < 3; ++kind)
        EachUI(ctx, "nothing " + N(kind), [&](UIScene &s) {
            Edit(s, kEditorCat);
            Look look;
            fill(look);
            if (kind == 0) look.mValid = false;
            if (kind == 1) s.e->edited = 0;
            s.On<void>(&look, 0x5de7cd, Body(&Look::Restore), kind == 2 ? nullptr : static_cast<Full *>(s.e));
        });
}

} // namespace simedit
