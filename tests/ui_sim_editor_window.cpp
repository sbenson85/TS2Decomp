// Differential tests for cTSUISimEditor's window (src/ui/cTSUISimEditorWindow.size.cpp, lane 261223zz): the family's view,
// the panels and their tabs, and what the family's buttons do. The world is tests/ui_sim_editor_full_fixture.h.
//
// Narrowings:
//  - 0x5e7d45 runs with a main window that has the panels of its species: 0x5e7de8 and 0x5e8059 ask them for their
//    children unchecked, and the human ones have the panel 0xcb980e88 (0x5e7f8e). The script has them all. The same for 0x5e04d2 (0x5e0501) and 0x5de704 (0x5de72b).
//  - 0x5e1da2 runs with a Sim being edited, whose character file has a catalog resource: 0x5e1e5a and 0x5e2006 read them
//    unchecked. The panels' tabs are set up only for a Sim.
//  - 0x5e2174 runs with a model: 0x5e21ad reads it unchecked. Every Sim made (0x5df56b) has one.
//  - 0x5e6b86 selects a Sim only while one is edited (0x5e6c3c reads it unchecked), and 0x5e1025 the same (0x5e11e2).
//
// The slots and constants it uses of the panels, which nothing names by an RVA:
// testselect: src/ui/SimEditorPanels.h

#include "ui_sim_editor_full_fixture.h"

#include "ui/WindowCollector.h"

namespace simedit {
namespace {


constexpr uint32_t kSim = 0x31;
constexpr uint32_t kFirstTab = 0x8c6b0000;
constexpr uint32_t kHumans = 0x8c6b1ca2, kPets = 0xd136a1c7;

// The panels of a species, as SetUpSimPanels leaves them.
void SetUp(FullScene &s) { s.Do(0x5e7d45, Body(&Full::SetUpSimPanels)); }

} // namespace

// ---- the views ----

DIFF_TEST(SimEditorWindow_SetUpSimPanels, 0x5e7d45) // with 0x5dfdaa
{
    FullStands stands;
    for (const uint32_t species : {0u, 1u, 2u, 3u}) {
        for (const uint32_t mode : {0u, 1u, 2u}) {
            for (const bool made : {false, true}) {
                EachEditor(ctx, "species " + Hex(species) + " mode " + Hex(mode) + " made " + N(made), [&](FullScene &s) {
                    s.AddSim(kSim);
                    s.e->SpeciesIs(species);
                    Access::Mode(*s.e) = mode;
                    Access::EditsMadeSim(*s.e) = made;
                    Access::RotatesSim(*s.e) = true;
                    Access::Panels(*s.e)[7] = s.mainWindow.As<ifaces::cIGZWin>();
                    Access::PanelTabs(*s.e).mEnterHandlers[9] = nullptr;
                    SetUp(s);
                    s.Do(0x5dfdaa, Body(&Full::EnterSimView));
                });
            }
        }
        // A window that is not there.
        for (const uint32_t missing : {0x4c6b1d69u, 0xcb980e81u, 0xfeedca01u, 0xfeedca02u,
                                       nTSUICAS::cITSUICASComponentBin::kIid,
                                       cITSUICASPetBin::kIid, 0u}) {
            EachEditor(ctx, "species " + Hex(species) + " missing " + Hex(missing), [&](FullScene &s) {
                s.AddSim(kSim);
                s.e->SpeciesIs(species);
                s.Lack(missing);
                if (missing == 0) Access::Chooser(*s.e) = nullptr;
                SetUp(s);
            });
        }
    }
}

DIFF_TEST(SimEditorWindow_ShowFamilyView, 0x5dfdc3)
{
    FullStands stands;
    for (const uint32_t mode : {0u, 1u, 2u}) {
        for (const int missing : {0, 1, 2, 3, 4}) {
            EachEditor(ctx, "mode " + Hex(mode) + " missing " + N(missing), [&](FullScene &s) {
                Access::Mode(*s.e) = mode;
                s.AddSim(kSim);
                if (missing != 1) {
                    Access::Panels(*s.e)[kFirstTab | 2] = s.Child(s.mainWindow, 0x1234)->As<ifaces::cIGZWin>();
                    if (missing != 2) Access::PanelTabs(*s.e).mSelected = kFirstTab | 2;
                }
                if (missing == 3) s.Lack(nTSUICAS::cITSUICASComponent::kIid);
                if (missing == 4) {
                    Access::Chooser(*s.e) = nullptr;
                    Access::Panels(*s.e)[kFirstTab | 2] = nullptr;
                }
                Access::EditsMadeSim(*s.e) = true;
                Access::ShowsFamily(*s.e) = false;
                Access::SavedLook(*s.e).mValid = true;
                s.hasWinMgr = true;
                s.Do(0x5dfdc3, Body(&Full::ShowFamilyView));
                s.hasWinMgr = false;
            });
        }
    }
}

DIFF_TEST(SimEditorWindow_OnPanelTab, 0x5e1da2)
{
    FullStands stands;
    // The texts there are, by bit: the first name, the last name, the description.
    for (const uint32_t mode : {0u, 1u, 2u}) {
        for (const uint32_t texts : {0u, 1u, 2u, 4u, 7u}) {
            for (const uint32_t tab : {kFirstTab, kFirstTab | 3}) {
                for (const int variant : {0, 1, 2, 3}) { // open already; the button on; and it stays on
                    EachEditor(ctx,
                               "mode " + Hex(mode) + " texts " + Hex(texts) + " tab " + Hex(tab) + " variant " + N(variant),
                               [&](FullScene &s) {
                                   SimEditorData &sim = s.AddSim(kSim);
                                   Access::Mode(*s.e) = mode;
                                   if (!(texts & 1)) sim.mFirstName.FromChar("");
                                   if (!(texts & 2)) sim.mLastName.FromChar("");
                                   {
                                       difftest::NotCounted notCounted;
                                       if (texts & 4) s.Of(kSim).neighbor.description = "about";
                                   }
                                   SetUp(s);
                                   s.active = variant == 1;
                                   s.buttonOn = variant >= 2;
                                   s.buttonSticks = variant == 3;
                                   Access::PanelTabs(*s.e).mSelected = tab;
                                   s.Do(0x5e1da2, Body(&Full::OnPanelTab), tab);        // entered
                                   s.Do(0x5e1da2, Body(&Full::OnPanelTab), tab ^ 1);    // left
                                   s.Do(0x5e1da2, Body(&Full::OnPanelTab), 0x12345678u); // none
                               });
                }
            }
        }
    }
    for (const uint32_t missing : {nTSUICAS::cITSUICASComponent::kIid, cIGZWinGen::kIID, cITSWinProcRequiredText::kIid,
                                   uint32_t(cIGZWinBtn::kIID), 0x8c6b1eb9u, 0x4e9701edu, 0x4cd0fdd9u, 0x8cb7c11fu, 0xad06600au,
                                   0xcb980e81u}) {
        EachEditor(ctx, "missing " + Hex(missing), [&](FullScene &s) {
            s.AddSim(kSim);
            Access::Mode(*s.e) = 1;
            SetUp(s);
            s.Lack(missing);
            s.buttonOn = true;
            if (missing == 0xcb980e81) Access::Panels(*s.e)[kFirstTab] = nullptr;
            s.Do(0x5e1da2, Body(&Full::OnPanelTab), kFirstTab);
            s.Do(0x5e1da2, Body(&Full::OnPanelTab), kFirstTab | 1);
        });
    }
}

DIFF_TEST(SimEditorWindow_PetPanels, 0x5e8653) // with 0x5de704 and 0x5e04d2
{
    FullStands stands;
    const auto all = [](FullScene &s) {
        s.Do(0x5de704, Body(&Full::OpenPetFeaturePanel));
        for (const uint32_t show : {1u, 0u, 0x100u}) s.Do(0x5e8653, Body(&Full::ShowPetHeadBin), show);
    };
    for (const uint32_t missing : {0u, kPets, 0xfeedca05u, nTSUICAS::cITSUICASComponent::kIid, 0xfeedca03u,
                                   nTSUICAS::cITSUICASComponentBin::kIid, 1u}) {
        for (const bool toFront : {false, true}) {
            bool *const flag = ctx.image.At<bool>(0x10dc1f4);
            const bool saved[] = {*flag, ts2_rva_10dc1f4};
            *flag = ts2_rva_10dc1f4 = toFront;
            EachEditor(ctx, "missing " + Hex(missing) + " to the front " + N(toFront), [&](FullScene &s) {
                if (missing != kPets && missing != nTSUICAS::cITSUICASComponent::kIid) s.Lack(missing);
                if (missing == nTSUICAS::cITSUICASComponent::kIid) {
                    s.Lack(missing);
                    s.Do(0x5de704, Body(&Full::OpenPetFeaturePanel));
                    s.LackNothing();
                }
                all(s);
                if (missing == kPets) { // the editor's window without them
                    s.Lack(kPets);
                    s.Do(0x5e8653, Body(&Full::ShowPetHeadBin), 1u);
                }
                if (missing == 1) {
                    Access::MainWindow(*s.e) = nullptr;
                    s.Do(0x5e8653, Body(&Full::ShowPetHeadBin), 1u);
                }
            });
            *flag = saved[0];
            ts2_rva_10dc1f4 = saved[1];
        }
    }
    EachEditor(ctx, "a panel's child", [](FullScene &s) {
        s.Lack(0x99);
        for (const uint32_t pet : {0u, 1u, 0x100u})
            for (const uint32_t id : {0x98u, 0x99u})
                Log(Tag(s.Do<ifaces::cIGZWin *>(0x5e04d2, Body(&Full::FindPanelChild), id, pet)));
    });
}

DIFF_TEST(SimEditorWindow_RotateSim, 0x5e2174)
{
    FullStands stands;
    const auto turn = [&](const std::string &what, float angle, int missing) {
        EachEditor(ctx, what, [&](FullScene &s) {
            if (missing != 1) s.model.parent = s.holder.get();
            s.isHeld = missing != 2;
            s.isTransform = missing != 3;
            HoldModel(s.AddSim(kSim), s.model);
            Access::ShowsFamily(*s.e) = missing == 4;
            if (missing == 5) s.e->edited = 0x99;
            s.Do(0x5e2174, Body(&Full::RotateSim), angle);
        });
    };
    for (const float angle : {0.0f, 0.25f, -1.5f, 3.0f, 100.0f}) turn("angle " + FloatText(angle), angle, 0);
    for (const int missing : {1, 2, 3, 4, 5}) turn("missing " + N(missing), 1.0f, missing);
}

// ---- the family's Sims ----

DIFF_TEST(SimEditorWindow_SelectSim, 0x5e6b86)
{
    FullStands stands;
    for (const uint32_t mode : {0u, 1u}) {
        for (const uint32_t kind : {1u, 2u, 4u, 8u}) {
            for (const uint32_t missing : {0u, 1u, 2u, 0x2cb7b3d6u}) {
                EachEditor(ctx, "mode " + Hex(mode) + " kind " + Hex(kind) + " missing " + Hex(missing), [&](FullScene &s) {
                    s.AddSim(kSim);
                    Access::Mode(*s.e) = mode;
                    s.selectedKind = kind;
                    s.hasBridge = missing != 1;
                    if (missing == 2) s.cells.Set(kCellGlobals, nullptr);
                    s.Lack(missing);
                    s.Do(0x5e6b86, Body(&Full::SelectSim), kSim);
                    s.Do(0x5e6b86, Body(&Full::SelectSim), 0u);
                });
            }
            for (const uint32_t panels : {kHumans, kPets}) { // the name's text is missing from one species' panels only
                EachEditor(ctx, "mode " + Hex(mode) + " kind " + Hex(kind) + " no name in " + Hex(panels), [&](FullScene &s) {
                    s.AddSim(kSim);
                    Access::Mode(*s.e) = mode;
                    s.selectedKind = kind;
                    {
                        difftest::NotCounted notCounted;
                        s.Child(s.mainWindow, panels)->Answer(&ifaces::cIGZWin::GetChildWindowFromIDRecursive, [] { return 0u; });
                    }
                    s.Do(0x5e6b86, Body(&Full::SelectSim), kSim);
                });
            }
        }
    }
}

DIFF_TEST(SimEditorWindow_EditSelectedSim, 0x5dfa9d)
{
    FullStands stands;
    for (const uint32_t species : {1u, 2u, 4u, 8u}) {
        for (const uint32_t gender : {0u, 1u}) {
            for (const bool worn : {false, true}) {
                EachEditor(ctx, "species " + Hex(species) + " gender " + Hex(gender) + " outfits " + N(worn), [&](FullScene &s) {
                    SimEditorData &sim = s.AddSim(kSim, kEditorTeen, gender, species);
                    Access::SelectedSim(*s.e) = kSim;
                    Access::ActiveCategory(*s.e) = 0x40;
                    Access::EditCount(*s.e) = 0x30;
                    if (worn)
                        for (uint32_t age = 0; age < std::size(sim.mOutfits); ++age)
                            for (uint32_t g = 0; g < 2; ++g)
                                sim.mOutfits[age][g] = (age + g) % 2 ? s.stored.As<Outfit>() : s.outfit.As<Outfit>();
                    s.Do(0x5dfa9d, Body(&Full::EditSelectedSim));
                });
            }
        }
    }
    EachEditor(ctx, "no Sim", [](FullScene &s) { s.Do(0x5dfa9d, Body(&Full::EditSelectedSim)); });
    EachEditor(ctx, "with as many steps as there can be", [](FullScene &s) {
        s.AddSim(kSim);
        for (int i = 0; i < 101; ++i) s.AddStep(kSim, i, uint32_t(0x100 + i));
        s.Do(0x5dfa9d, Body(&Full::EditSelectedSim));
    });
}

DIFF_TEST(SimEditorWindow_OnCreateSim, 0x5e0c7a)
{
    FullStands stands;
    for (const uint32_t mode : {0u, 1u, 2u}) {
        for (const uint32_t button : {0x8d014f91u, 0x1234u}) {
            for (const uint32_t species : {0u, 2u}) {
                for (const int drawn : {0, 1, 2, 3, 4, 5}) {
                    EachEditor(ctx,
                               "mode " + Hex(mode) + " button " + Hex(button) + " species " + Hex(species) + " drawn " + N(drawn),
                               [&](FullScene &s) {
                                   s.AddSim(kSim);
                                   s.AddSim(0x41, kEditorAdult, 0);
                                   s.AddSim(0x42, kEditorAdult, 1);
                                   Access::SelectedSim(*s.e) = kSim;
                                   s.e->DrawNumbers(drawn);
                                   Access::ShowsFamily(*s.e) = true;
                                   s.Do(0x5e0c7a, Body(&Full::OnCreateSim), button, species);
                                   s.Do(0x5e0c7a, Body(&Full::OnCreateSim), button, species); // no longer the family's view
                               });
                }
            }
        }
    }
}

DIFF_TEST(SimEditorWindow_OnDeleteSim, 0x5e0d28)
{
    FullStands stands;
    for (const uint32_t button : {0xac33c6feu, 0u}) {
        for (const uint32_t species : {1u, 2u, 8u}) {
            for (const uint32_t answer : {0u, 0x53018149u}) {
                for (const uint32_t sims : {0u, 1u, 2u}) {
                    for (const bool family : {true, false}) {
                        EachEditor(ctx,
                                   "button " + Hex(button) + " species " + Hex(species) + " answer " + Hex(answer) + " Sims " +
                                       N(int32_t(sims)) + " family view " + N(family),
                                   [&](FullScene &s) {
                                       if (sims > 0) s.AddSim(kSim, kEditorAdult, 0, species);
                                       if (sims > 1) s.AddSim(0x42, kEditorAdult, 1, species);
                                       Access::SelectedSim(*s.e) = kSim;
                                       Access::ShowsFamily(*s.e) = family;
                                       if (sims == 2) s.e->edited = 0x42;
                                       if (!family) Access::Chooser(*s.e) = nullptr;
                                       s.dialogAnswer = answer;
                                       s.e->SpeciesIs(sims == 0 ? species - 1 : 0);
                                       s.Do(0x5e0d28, Body(&Full::OnDeleteSim), button);
                                   });
                    }
                }
            }
        }
    }
}

DIFF_TEST(SimEditorWindow_StartBaby, 0x5e1025)
{
    FullStands stands;
    struct Member {
        uint32_t id, age, gender, species;
        bool dressed = true;
    };
    const auto run = [&](const std::string &what, const std::vector<Member> &family, uint32_t missing = 0) {
        EachEditor(ctx, what, [&](FullScene &s) {
            for (const Member &member : family) {
                SimEditorData &sim = s.AddSim(member.id, member.age, member.gender, member.species);
                if (!member.dressed) sim.mOutfit = nullptr;
            }
            Access::SelectedSim(*s.e) = kSim;
            s.Lack(missing);
            s.Do(0x5e1025, Body(&Full::StartBaby), 0u);
        });
    };
    const Member baby{kSim, kEditorChild, 1, 1}, father{0x41, kEditorAdult, 0, 1}, mother{0x42, kEditorAdult, 1, 1};
    for (const uint32_t missing : {0u, kHumans, 0xcb980e87u, cITSUICASBabyMaker::kIid})
        run("missing " + Hex(missing), {baby, father, mother}, missing);
    run("two Sims", {baby, father});
    run("two parents without the Sim", {father, mother});
    run("two men", {baby, father, {0x43, kEditorAdult, 0, 1}});
    run("two women", {baby, mother, {0x43, kEditorAdult, 1, 1}});
    run("a teenager", {baby, father, {0x42, kEditorTeen, 1, 1}});
    run("an elder", {baby, {0x41, kEditorElder, 0, 1}, mother});
    run("a dog", {baby, father, {0x42, kEditorAdult, 1, 2}});
    run("no outfit", {baby, father, {0x42, kEditorAdult, 1, 1, false}});
    run("a gender past the two", {baby, father, {0x42, kEditorAdult, 2, 1}});
    run("the edited one an adult", {{kSim, kEditorAdult, 1, 1}, father, {0x43, kEditorChild, 1, 1}});
    run("more adults", {baby, father, mother, {0x43, kEditorAdult, 0, 1}, {0x44, kEditorAdult, 1, 1}});
}

DIFF_TEST(SimEditorWindow_CheckFamily, 0x5e99d6)
{
    FullStands stands;
    struct Member {
        uint32_t age, species;
        std::set<int32_t> ties{};
        bool related = true;
    };
    const Member adult{kEditorAdult, 1}, young{kEditorYoungAdult, 1}, elder{kEditorElder, 1}, orphan{kEditorChild, 1};
    const std::vector<std::pair<std::string, std::vector<Member>>> families = {
        {"nobody", {}},
        {"an adult", {adult}},
        {"a young adult", {young}},
        {"an elder", {elder}},
        {"an orphan", {orphan}},
        {"an elder and an orphan", {elder, orphan}},
        {"a young adult and an orphan", {young, orphan}},
        {"an adult and an orphan", {adult, orphan}},
        {"a mother's child", {adult, {kEditorTeen, 1, {0}}}},
        {"a father's child", {adult, {kEditorTeen, 1, {1}}}},
        {"a child with other relatives", {adult, {kEditorTeen, 1, {2, 3, 4, 5}}}},
        {"a child without a record", {adult, {kEditorTeen, 1, {0, 1}, false}}},
        {"dogs and a cat", {{kEditorAdult, 2}, {kEditorElder, 4}, {kEditorAdult, 8}}},
        {"a puppy", {{kEditorChild, 2, {0}}}},
        {"an adult and a dog", {adult, {kEditorAdult, 2}}},
        {"another species", {{kEditorAdult, 16}}},
        {"an elder and a mother's child", {elder, {kEditorTeen, 1, {0}}}},
    };
    for (const auto &[what, family] : families) {
        for (const uint32_t mode : {0u, 1u, 2u}) {
            for (const char *name : {"Goth", ""}) {
                for (const int variant : {0, 1, 2, 3, 4, 5}) {
                    EachEditor(ctx, what + " mode " + Hex(mode) + " name " + name + " variant " + N(variant), [&](FullScene &s) {
                        uint32_t id = kSim;
                        for (const Member &member : family) {
                            s.AddSim(id, member.age, 0, member.species);
                            difftest::NotCounted notCounted;
                            s.Of(id).tieKinds = member.ties;
                            s.Of(id).related = member.related;
                            ++id;
                        }
                        Access::Mode(*s.e) = mode;
                        Access::FamilyName(*s.e).FromChar(name);
                        Access::ShowsFamily(*s.e) = variant != 1;
                        s.validName = variant != 2;
                        if (variant == 3) Access::Chooser(*s.e) = nullptr;
                        if (variant == 4) s.Lack(0x6c6ae0bd);
                        Access::MainTabs(*s.e).mSelected = variant == 5 ? 0xccb70003 : 0xccb70000;
                        for (const uint32_t tell : {0u, 1u, 0x100u})
                            Log("complete " + N(s.Do<bool>(0x5e99d6, Body(&Full::CheckFamily), tell)));
                    });
                }
            }
        }
    }
}

// ---- the collector of a window's descendants ----

DIFF_TEST(SimEditorWindow_WindowCollector, 0x5dff9c)
{
    FullStands stands;
    using Win = ifaces::cIGZWin;
    using Visit = bool(__cdecl *)(Win *, uint32_t, void *, void *);
    constexpr uint32_t kWanted = 0x1234567; // the interface asked for
    for (const uint32_t wanted : {0u, 2u, 5u}) {
        EachEditor(ctx, "wanted " + Hex(wanted), [&](FullScene &s) {
            // Window 1 has the others below it; 3 is hidden, 4 disabled, 5 of another kind.
            const Visit visit = s.side == 0 ? ctx.Original<Visit>(0x5dff9c) : &WindowCollector::Visit;
            const auto window = [&](uint32_t id) { return s.Child(s.mainWindow, id); };
            for (uint32_t id = 1; id <= 6; ++id) {
                difftest::NotCounted notCounted;
                WinThing *const each = window(id);
                each->On(&Win::IsFlagSet, [each, id](const uint32_t *a) {
                    Log(each->Text("IsFlagSet", "x", a));
                    return Al(!(id == 3 && a[0] == 1) && !(id == 4 && a[0] == 2));
                });
                each->On(&Win::QueryInterface, [each, id](const uint32_t *a) {
                    if (a[0] != kWanted) Log(each->Text("QueryInterface", "xx", a));
                    if (id == 5) return Al(false);
                    each->HandOut(a[1]);
                    return Al(true);
                });
                each->On(&Win::VisitChildren, [&, each, id](const uint32_t *a) {
                    Log(each->obj.label + ".VisitChildren(" + Hex(a[0]) + "," +
                        N(reinterpret_cast<const void *>(uintptr_t(a[1])) == Code(visit)) + ")");
                    if (id == 1)
                        for (uint32_t child = 2; child <= 6; ++child)
                            visit(each->As<Win>(), child, window(child)->get(), reinterpret_cast<void *>(uintptr_t(a[2])));
                    return 1u;
                });
            }
            WindowCollector collector;
            collector.mIid = kWanted;
            collector.mWanted = wanted ? window(wanted)->As<Win>() : nullptr;
            Log("answers " + N(visit(nullptr, 1, window(1)->get(), &collector)));
            for (const Win *found : collector.mFound) Log(Tag(found));
            Log("index " + N(collector.mWantedIndex));
        });
    }
}

} // namespace simedit
