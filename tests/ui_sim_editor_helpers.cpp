// Differential tests for cTSUISimEditor (src/ui/cTSUISimEditor.h, lane 261223zz): the undo steps, the edited Sim, the family
// and the lot's events (src/ui/cTSUISimEditorHelpers.size.cpp). The window's side is in ui_sim_editor_window.cpp; the world is
// tests/ui_sim_editor_full_fixture.h.
//
// Narrowings:
//  - 0x5dda33 leaves a saved look's species, age, gender, coat flags and edit number as the memory had them; ours clears them.
//    They are compared once Capture has set them (0x5e032d, 0x5e03d3 and on, before the valid flag).
//  - 0x5e4c5c, 0x5e3c74 and 0x5dec9e run with a class factory that makes outfits, as 0x7534a5 does (0x7535a4 reads the new one
//    unchecked), and the first two with a body part system (0x5e4e3d, 0x5e3dac read it unchecked): Init sets it.
//  - 0x5e6f5b, 0x5e5107, 0x5e6ccb, 0x5e05b5: a Sim is edited: 0x5e6f6b, 0x5e5129, 0x5e6cdf and 0x5e05c3 read it unchecked. The
//    panels that call them are open only then.
//  - 0x5e7830, 0x5e78b6 and 0x5e79e6 run with a character file that has a catalog resource: 0x5e7884, 0x5e7940 and 0x5e7a3f
//    call it unchecked, and the CAS system makes both with the Sim.
//  - 0x5e639f runs with the game's globals there: 0x5e63bb reads them unchecked, and an editor exists only in a running game.

#include "ui_sim_editor_full_fixture.h"

namespace simedit {
namespace {

using Look = Full::SavedLook;

constexpr uint32_t kSim = 0x31, kOther = 0x42;

Look *__fastcall MakeLook(void *memory, void *) { return new (memory) Look; }
void __fastcall DropLook(Look *look, void *) { look->~Look(); }

} // namespace

// ---- a saved look ----

DIFF_TEST(SimEditor_SavedLook, 0x5e02e9) // with 0x5dda33 and 0x5de091
{
    FullStands stands;
    const auto run = [&](const std::string &what, const std::function<void(FullScene &)> &prepare, bool withEditor = true) {
        EachEditor(ctx, what, [&](FullScene &s) {
            void *const memory = ::operator new(sizeof(Look));
            std::memset(memory, 0xa7, sizeof(Look));
            auto *const look = s.On<Look *>(memory, 0x5dda33, Code(&MakeLook));
            Log(look == memory ? "constructed" : "the constructor answers something else");
            Log("empty: " + N(look->mValid) + look->mFirstName.ToChar() + look->mDescription.ToChar() + KeyText(&look->mEyeColor) +
                KeyText(&look->mAltEyeColor) + ShapeText(look->mCoatShape.mName, look->mCoatShape.mAmount));
            for (Names &names : s.collected) names.clear();
            prepare(s);
            for (const uint32_t number : {0x10007u, 0x10008u}) {
                look->mValid = true;
                s.On<void>(look, 0x5e02e9, Body(&Look::Capture), withEditor ? s.e : nullptr, number);
                if (!look->mValid) {
                    Log("not valid");
                    continue;
                }
                Log("look " + Hex(look->mSpecies) + "," + Hex(look->mAge) + "," + Hex(look->mGender) + "," +
                    look->mFirstName.ToChar() + "," + look->mDescription.ToChar() + "," + KeyText(&look->mEyeColor) + "," +
                    KeyText(&look->mAltEyeColor) + "," + LayersText(look->mCoatLayers) + "," + NamesText(look->mPsdNames) +
                    NamesText(look->mPbdNames) + NamesText(look->mPaccNames) +
                    ShapeText(look->mCoatShape.mName, look->mCoatShape.mAmount) + "," + Hex(look->mCoatFlags) + "," +
                    KeyText(&look->mPetBodyOptions[0]) + KeyText(&look->mPetBodyOptions[1]) + "," + Hex(look->mEditNumber));
            }
            s.On<void>(look, 0x5de091, Code(&DropLook));
            ::operator delete(look);
        });
    };
    run("no editor", [](FullScene &) {}, false);
    run("no Sim", [](FullScene &) {});
    for (const bool withBody : {true, false}) {
        run(withBody ? "a pet" : "a pet, no body part system", [withBody](FullScene &s) {
            SimEditorData &sim = s.AddSim(kSim, kEditorElder, 1, 4);
            s.e->SpeciesIs(kEditorSmallDog);
            sim.mDescription.FromChar("a description longer than sixteen");
            sim.mFirstName.FromChar("a first name longer than sixteen");
            difftest::NotCounted notCounted;
            OutfitThing &outfit = s.Of(kSim).outfit;
            outfit.eyeColor = K(1, 2, 3, 4);
            outfit.altEyeColor = K(5, 6, 7, 8);
            for (Names *names : {&outfit.psdNames, &outfit.pbdNames, &outfit.paccNames}) {
                names->resize(2);
                (*names)[0].FromChar(names == &outfit.psdNames ? "psd" : names == &outfit.pbdNames ? "pbd" : "pacc");
                (*names)[1].FromChar("second");
            }
            outfit.coatLayers.resize(2);
            outfit.coatLayers[0].mTexture.FromChar("texture");
            outfit.coatLayers[1].mMask.FromChar("mask");
            outfit.coatLayers[1].mMaskAmount = 4;
            outfit.coatShape.mName.FromChar("shape");
            outfit.coatShape.mAmount = 0.25f;
            outfit.coatFlags = 0x55;
            if (!withBody) s.e->Attach(nullptr, nullptr);
        });
    }
}

// ---- undo steps ----

DIFF_TEST(SimEditor_UndoCounts, 0x5e2f94) // with 0x5e2f51, 0x5e2f39 and 0x5dec52
{
    FullStands stands;
    EachEditor(ctx, "numbers", [](FullScene &s) {
        for (const uint32_t count : {0u, 7u, 0xffffu, 0x10000u, 0x2fffeu}) {
            Access::EditCount(*s.e) = count;
            for (int i = 0; i < 3; ++i) Log(Hex(s.Do<uint32_t>(0x5e2f39, Body(&Full::NextEditNumber))));
            Log("then " + Hex(Access::EditCount(*s.e)));
        }
    });
    EachEditor(ctx, "counts", [](FullScene &s) {
        SimEditorData &sim = s.AddSim(kSim);
        SimEditorData &other = s.AddSim(kOther);
        const auto counts = [&] {
            for (const SimEditorData *each : {static_cast<const SimEditorData *>(nullptr), static_cast<const SimEditorData *>(&sim),
                                              static_cast<const SimEditorData *>(&other)})
                Log(Hex(s.Do<uint32_t>(0x5e2f94, Body(&Full::CountUndoSteps), each)) + "," +
                    Hex(s.Do<uint32_t>(0x5e2f51, Body(&Full::CountRedoSteps), each)));
        };
        counts();
        for (int i = 0; i < 3; ++i) s.AddStep(kSim, i, 5);
        Access::Histories(*s.e)[kSim].mRedo.resize(2);
        counts();
        s.Do(0x5dec52, Body(&Full::ForgetHistory), static_cast<const SimEditorData *>(nullptr));
        s.Do(0x5dec52, Body(&Full::ForgetHistory), static_cast<const SimEditorData *>(&other));
        counts();
        s.Do(0x5dec52, Body(&Full::ForgetHistory), static_cast<const SimEditorData *>(&sim));
        counts();
    });
}

DIFF_TEST(SimEditor_CopySimState, 0x5dec9e)
{
    FullStands stands;
    EachEditor(ctx, "copies", [](FullScene &s) {
        SimEditorData &sim = s.AddSim(kSim, kEditorTeen, 1);
        SimEditorData &other = s.AddSim(kOther, kEditorElder);
        for (uint32_t i = 0; i < std::size(sim.mPersonData); ++i) other.mPersonData[i] = uint16_t(sim.mPersonData[i] = uint16_t(i));
        const auto copy = [&](const char *what, const SimEditorData *source, SimEditorData *target) {
            Log(what);
            s.Do(0x5dec9e, Body(&Full::CopySimState), source, target);
        };
        copy("from nothing", nullptr, &sim);
        copy("to nothing", &sim, nullptr);
        copy("from the edited one", &sim, &other);
        copy("to the edited one", &other, &sim);
    });
}

DIFF_TEST(SimEditor_PushUndoStep, 0x5e4c5c)
{
    FullStands stands;
    const auto push = [](FullScene &s, SimEditorData *sim, int32_t changes) {
        s.Do(0x5e4c5c, Body(&Full::PushUndoStep), sim, changes);
    };
    EachEditor(ctx, "no Sim", [&](FullScene &s) { push(s, nullptr, 1); });
    EachEditor(ctx, "the first steps", [&](FullScene &s) {
        SimEditorData &sim = s.AddSim(kSim, kEditorTeen, 1);
        for (int32_t i = 0; i < 0xe7; ++i) s.Of(kSim).SetAttribute(i, uint32_t(i * 5 + 1));
        Access::EditCount(*s.e) = 0x20;
        push(s, &sim, 0x24);
        sim.mAge = kEditorElder;
        push(s, &sim, -1);
    });
    for (const int count : {99, 100, 101, 102}) {
        for (const bool made : {false, true}) {
            EachEditor(ctx, N(count) + " steps, made " + N(made), [&](FullScene &s) {
                SimEditorData &sim = s.AddSim(kSim);
                Access::EditsMadeSim(*s.e) = made;
                for (int i = 0; i < count; ++i) s.AddStep(kSim, i, uint32_t(0x100 + i));
                push(s, &sim, 8);
            });
        }
    }
}

DIFF_TEST(SimEditor_PopUndoStep, 0x5e3c74)
{
    FullStands stands;
    const auto pop = [](FullScene &s, SimEditorData *sim, uint32_t apply, int32_t changes) {
        s.Do(0x5e3c74, Body(&Full::PopUndoStep), sim, apply, changes);
    };
    EachEditor(ctx, "nothing to undo", [&](FullScene &s) {
        SimEditorData &sim = s.AddSim(kSim);
        pop(s, nullptr, 1, 1);
        pop(s, &sim, 1, 1);
        s.AddStep(kSim, 0x4, 5);
        s.e->MarkChanged(0x1000);
        pop(s, &sim, 1, 0x20); // the Sim as it is now stays the only step, and goes
        pop(s, &sim, 1, 0x20);
    });
    for (const uint32_t apply : {0u, 1u, 0x100u}) {
        for (const uint32_t mode : {0u, 1u}) {
            for (const int32_t undone : {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000}) {
                EachEditor(ctx, "apply " + Hex(apply) + " mode " + Hex(mode) + " undone " + Hex(uint32_t(undone)), [&](FullScene &s) {
                    SimEditorData &sim = s.AddSim(kSim);
                    Access::Mode(*s.e) = mode;
                    s.AddStep(kSim, undone, 0x501);
                    s.AddStep(kSim, 0x4000, 0x502);
                    s.AddStep(kSim, 0x8000, 0x503);
                    pop(s, &sim, apply, 0x2000);
                });
            }
        }
    }
    EachEditor(ctx, "changes asked for", [&](FullScene &s) {
        SimEditorData &sim = s.AddSim(kSim);
        s.AddStep(kSim, 0, 0x501);
        s.AddStep(kSim, 0, 0x502);
        pop(s, &sim, 1, 0x201);
    });
}

DIFF_TEST(SimEditor_RecordNameChanges, 0x5deb50)
{
    FullStands stands;
    const auto run = [&](const std::string &what, const std::function<void(FullScene &, SimEditorData &)> &prepare) {
        for (const uint32_t mode : {0u, 1u, 2u}) {
            for (const bool records : {true, false}) {
                EachEditor(ctx, what + " mode " + Hex(mode) + " records " + N(records), [&](FullScene &s) {
                    SimEditorData &sim = s.AddSim(kSim);
                    Access::Mode(*s.e) = mode;
                    Access::ShowsFamily(*s.e) = false;
                    s.e->recordsSteps = records;
                    s.AddStep(kSim, 0, 1);
                    s.AddStep(kSim, 0, 2).mFirstName.FromChar("older");
                    sim.mFirstName.FromChar("StepFirst");
                    sim.mLastName.FromChar("StepLast");
                    sim.mDescription.FromChar("StepText");
                    prepare(s, sim);
                    Log("records " + N(s.Do<bool>(0x5deb50, Body(&Full::RecordNameChanges))));
                });
            }
        }
    };
    run("the same", [](FullScene &, SimEditorData &) {});
    run("first name", [](FullScene &, SimEditorData &sim) { sim.mFirstName.FromChar("Bella"); });
    run("last name", [](FullScene &, SimEditorData &sim) { sim.mLastName.FromChar("Bella"); });
    run("description", [](FullScene &, SimEditorData &sim) { sim.mDescription.FromChar("Bella"); });
    run("first name's case", [](FullScene &, SimEditorData &sim) { sim.mFirstName.FromChar("STEPFIRST"); });
    run("last name's case", [](FullScene &, SimEditorData &sim) { sim.mLastName.FromChar("STEPLAST"); });
    run("description's case", [](FullScene &, SimEditorData &sim) { sim.mDescription.FromChar("STEPTEXT"); });
    run("the family's view", [](FullScene &s, SimEditorData &sim) {
        Access::ShowsFamily(*s.e) = true;
        sim.mFirstName.FromChar("Bella");
    });
    run("no Sim", [](FullScene &s, SimEditorData &) { s.e->edited = 0x99; });
    run("no steps", [](FullScene &s, SimEditorData &) { Access::Histories(*s.e)[kSim].mUndo.clear(); });
    run("no history", [](FullScene &s, SimEditorData &) { Access::Histories(*s.e).clear(); });
}

// ---- the edited Sim ----

DIFF_TEST(SimEditor_SmallAnswers, 0x5e06cb) // with 0x5e05b5, 0x5e0764, 0x5e06de, 0x5e9287 and 0x5dce79
{
    FullStands stands;
    EachEditor(ctx, "answers", [&](FullScene &s) {
        s.AddSim(kSim, kEditorAdult, 1);
        s.Of(kSim).SetAttribute(0x52, 0x8123);
        s.Of(kSim).SetAttribute(0x51, 0x51);
        Log("fitness " + Hex(s.Do<uint16_t>(0x5e05b5, Body(&Full::GetShownFitness))));
        for (const uint32_t mode : {0u, 1u, 2u}) {
            Access::Mode(*s.e) = mode;
            Log("main tab " + Hex(s.Do<uint32_t>(0x5e06cb, Body(&Full::MainTabId))));
        }
        for (const uint32_t species : {0u, 1u, 2u, 3u}) {
            s.e->SpeciesIs(species);
            Log("gender " + Hex(s.Do<uint32_t>(0x5e0764, Body(&Full::GetHumanGenderCode))));
        }
        s.Do(0x5e9287, Body(&Full::OnRelationshipsChanged), 5u);
    });
    EachEditor(ctx, "handlers", [&](FullScene &s) {
        const auto handler = [](uint32_t code) {
            cTSUIButtonHandler made;
            std::memcpy(&made, &code, 4);
            return made;
        };
        cTSUITabGroup *const tabs = &Access::PanelTabs(*s.e);
        const auto set = [&](uint32_t id, uint32_t enter, uint32_t leave) {
            s.On<void>(tabs, 0x5dce79, Code(&cTSUITabGroupAdapters::SetHandlers), id, handler(enter), handler(leave));
        };
        set(5, 0x1111, 0x2222);
        set(6, 0x3333, 0);
        set(5, 0x4444, 0x5555);
    });
    using Index = int32_t(__cdecl *)(int32_t);
    const Index original = ctx.Original<Index>(0x5e06de);
    const auto same = [&](int32_t category) {
        ++ctx.cases;
        if (original(category) != Full::CategoryIndex(category)) ctx.Fail("the index of category %x", category);
    };
    for (int32_t category = -2; category < 0x2100; ++category) same(category);
    for (int32_t bit = 0x2000; bit > 0; bit <<= 1) same(bit);
}

DIFF_TEST(SimEditor_Names, 0x5e78b6) // with 0x5e79e6 and 0x5e7830
{
    FullStands stands;
    const auto all = [](FullScene &s, const char *text) {
        s.Do(0x5e7830, Body(&Full::SetSimDescription), text);
        s.Do(0x5e78b6, Body(&Full::SetSimFirstName), text);
        s.Do(0x5e79e6, Body(&Full::SetSimLastName), text);
    };
    for (const uint32_t mode : {0u, 1u, 2u}) {
        for (const uint32_t species : {0u, 1u, 3u}) {
            for (const uint32_t missing : {0u, 0x2cb7b3d6u}) {
                EachEditor(ctx, "mode " + Hex(mode) + " species " + Hex(species) + " missing " + Hex(missing), [&](FullScene &s) {
                    Access::Mode(*s.e) = mode;
                    s.e->SpeciesIs(species);
                    s.Lack(missing);
                    all(s, "nobody");
                    s.AddSim(kSim);
                    all(s, nullptr);
                    all(s, "  Bella ");
                    all(s, "");
                    all(s, "a text that is longer than sixteen");
                });
            }
        }
    }
}

DIFF_TEST(SimEditor_SetFitness, 0x5e6f5b)
{
    FullStands stands;
    for (const uint32_t species : {0u, 1u}) {
        for (const int fitness : {-1, 0, 500, 501, 502, 0x7fff}) {
            EachEditor(ctx, "species " + Hex(species) + " fitness " + N(fitness), [&](FullScene &s) {
                s.AddSim(kSim);
                s.e->SpeciesIs(species);
                s.Of(kSim).SetAttribute(0x52, 500);
                s.Do(0x5e6f5b, Body(&Full::SetFitness), int16_t(fitness));
                s.Do(0x5e6f5b, Body(&Full::SetFitness), int16_t(fitness));
            });
        }
    }
}

DIFF_TEST(SimEditor_RandomizeSim, 0x5e5107) // with 0x5e64e1
{
    FullStands stands;
    const auto prepare = [](FullScene &s) {
        s.AddSim(kSim, kEditorTeen, 1);
        s.Of(kSim).SetAttribute(0x52, 3);
        s.e->SpeciesIs(kEditorSmallDog); // fewer outfits
        s.e->MarkChanged(0x44);
    };
    std::vector<uint32_t> parts{0u, 0xffffffffu, 0xfffffffeu, 0x284u, 0x78u, 0x3u};
    for (uint32_t bit = 1; bit != 0 && bit <= 0x1000; bit <<= 1) parts.push_back(bit);
    for (const uint32_t which : parts) {
        EachEditor(ctx, "parts " + Hex(which), [&](FullScene &s) {
            prepare(s);
            s.Do(0x5e5107, Body(&Full::RandomizeSim), which);
        });
    }
    EachEditor(ctx, "everything without genetics", [&](FullScene &s) {
        prepare(s);
        s.hasGenetics = false;
        s.Do(0x5e5107, Body(&Full::RandomizeSim), 0xffffffffu);
    });
    for (const uint32_t keep : {0u, 1u, 0x100u}) {
        EachEditor(ctx, "told, keep " + Hex(keep), [&](FullScene &s) {
            prepare(s);
            s.Do(0x5e64e1, Body(&Full::NotifyChanges), keep);
        });
    }
}

DIFF_TEST(SimEditor_MatchAgeOutfits, 0x5e6ccb)
{
    FullStands stands;
    for (const uint32_t species : {0u, 1u, 2u, 3u}) {
        for (const uint32_t onlySome : {0u, 1u, 0x100u}) {
            for (const uint32_t parts : {0u, 8u, 0x10u, 0x20u, 0x40u, 0x78u, 0x87u}) {
                EachEditor(ctx, "species " + Hex(species) + " some " + Hex(onlySome) + " parts " + Hex(parts), [&](FullScene &s) {
                    s.AddSim(kSim, kEditorAdult, parts & 1);
                    s.e->SpeciesIs(species);
                    s.Do(0x5e6ccb, Body(&Full::MatchAgeOutfits), onlySome, parts);
                });
            }
        }
    }
    // The hair the everyday outfits have, of the Sim's own gender and the other; an empty list; more than one key.
    for (const uint32_t gender : {0u, 1u}) {
        for (const uint32_t count : {0u, 1u, 2u}) {
            for (const int which : {1, 2, 3}) {
                EachEditor(ctx, "gender " + Hex(gender) + " hair " + N(int32_t(count)) + " of " + N(which), [&](FullScene &s) {
                    SimEditorData &sim = s.AddSim(kSim, kEditorTeen, gender);
                    {
                        difftest::NotCounted notCounted;
                        if (which & 1) s.stored.Wear(nTSCASCore::kPartHair, 1, count);
                        if (which & 2) s.outfit.Wear(nTSCASCore::kPartHair, 1, count);
                        s.outfit.partKeys[{nTSCASCore::kPartHair, 8u}]; // no hair for these
                    }
                    sim.mOutfits[kEditorTeen][0] = s.stored.As<Outfit>();
                    sim.mOutfits[kEditorTeen][1] = s.outfit.As<Outfit>();
                    s.Do(0x5e6ccb, Body(&Full::MatchAgeOutfits), 0u, 0u);
                    for (const uint32_t parts : {8u, 0x70u, 0x78u, 1u}) s.Do(0x5e6ccb, Body(&Full::MatchAgeOutfits), 1u, parts);
                });
            }
        }
    }
}

// ---- the family ----

DIFF_TEST(SimEditor_ForgetRelationships, 0x5e639f)
{
    FullStands stands;
    for (const int missing : {0, 1, 2, 3, 4}) {
        EachEditor(ctx, "missing " + N(missing), [&](FullScene &s) {
            s.AddSim(kSim);
            s.AddSim(kOther);
            s.AddSim(0x53);
            s.hasRelations = missing != 1;
            s.Of(kSim).related = missing != 2;
            s.Of(0x53).related = missing != 3;
            s.Do(0x5e639f, Body(&Full::ForgetRelationships), int32_t(missing == 4 ? 0x99 : kSim));
        });
    }
}

DIFF_TEST(SimEditor_SaveFamily, 0x5e65e6)
{
    FullStands stands;
    const auto save = [](FullScene &s) { s.Do(0x5e65e6, Body(&Full::SaveFamily)); };
    for (const int missing : {0, 1, 2, 3, 4}) {
        for (const uint32_t mode : {0u, 1u, 2u}) {
            for (const uint32_t members : {0u, 3u}) {
                EachEditor(ctx, "missing " + N(missing) + " mode " + Hex(mode) + " members " + N(int32_t(members)), [&](FullScene &s) {
                    Access::Mode(*s.e) = mode;
                    s.members = members;
                    s.hasFamilies = missing != 1;
                    if (missing == 2) Access::Family(*s.e) = nullptr;
                    if (missing == 3) s.Lack(0xacb7b555);
                    if (missing == 4) s.hasTuning = false;
                    {
                        difftest::NotCounted notCounted;
                        if (missing != 3) s.Child(s.editorWindow, 0xacb7b555)->caption.FromChar("  about them ");
                    }
                    uint32_t id = 0x10;
                    for (const uint32_t age : {0u, 1u, 2u, 3u, 4u, 5u, 7u}) s.AddSim(id++, age);
                    save(s);
                });
            }
        }
    }
    EachEditor(ctx, "a tuning service that is not there", [&](FullScene &s) {
        s.cells.Set(0x10cc290, nullptr);
        s.AddSim(kSim);
        save(s);
    });
}

DIFF_TEST(SimEditor_LeaveFamily, 0x5e4ef6)
{
    FullStands stands;
    for (const uint32_t keep : {0u, 1u, 0x100u}) {
        for (const int missing : {0, 1, 2, 3, 4}) {
            EachEditor(ctx, "save " + Hex(keep) + " missing " + N(missing), [&](FullScene &s) {
                s.AddSim(kSim);
                s.AddSim(kOther, kEditorChild);
                s.AddSim(0x53);
                if (missing == 1) Access::Family(*s.e) = nullptr;
                s.hasFamilies = missing != 2;
                s.hasSimulator = missing != 3;
                s.hasObjects = missing != 4;
                s.hasWinMgr = true;
                const int32_t answer = s.Do<int32_t>(0x5e4ef6, Body(&Full::LeaveFamily), keep);
                s.hasWinMgr = false;
                Log("answers " + Hex(uint32_t(answer)));
            });
        }
    }
}

DIFF_TEST(SimEditor_SetFamilyFunds, 0x5e7c25)
{
    FullStands stands;
    for (const uint32_t mode : {0u, 1u, 2u}) {
        for (const uint32_t species : {1u, 2u, 4u, 8u}) {
            EachEditor(ctx, "mode " + Hex(mode) + " species " + Hex(species), [&](FullScene &s) {
                Access::Mode(*s.e) = mode;
                s.Do(0x5e7c25, Body(&Full::SetFamilyFunds), 20000);
                uint32_t id = 0x10;
                for (const uint32_t age : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u}) {
                    s.AddSim(id++, age, 0, species);
                    s.Do(0x5e7c25, Body(&Full::SetFamilyFunds), 20000);
                }
            });
        }
    }
}

// ---- the lot ----

DIFF_TEST(SimEditor_RunNextEvent, 0x5e3e1e)
{
    FullStands stands;
    // Every property has a value of its own, so an event with the wrong one shows.
    const auto properties = [](FullScene &s) {
        static constexpr const char *kEvents[] = {
            "TopClothingChanged", "BottomClothingChanged", "BodyClothingChanged", "HairStyleChanged", "AgeChanged",
            "GenderChanged", "EditSim", "DoneEditSim", "EditSimFace", "DoneEditSimFace", "SaveFamily",
            "FamilyRelationshipsChanged", "RotateSimClockwise", "RotateSimCounterClockwise", "RotateSimStop", "SimRotated",
            "PersonalityChanged", "CreateBaby", "DoneCreateBaby", "UsedHeadBin", "UsedSimBin", "SimDeleted", "ZodiacChanged",
            "CAPChangeCameraRequest", "JewelryChangeCameraRequest"};
        int32_t value = 70000;
        for (const char *event : kEvents)
            s.e->mProperties.SetProperty((std::string("CASParamConstant_") + event).c_str(), N(++value).c_str());
        s.e->mProperties.SetProperty("CASTreeId_Main", "69632");
        s.e->mProperties.SetProperty("CASRunObjGUID", "0x1234");
        s.e->mProperties.SetProperty("YACASRunObjGUID", "0x5678");
    };
    const auto run = [](FullScene &s) { Log("answers " + N(s.Do<bool>(0x5e3e1e, Body(&Full::RunNextEvent)))); };
    EachEditor(ctx, "none", [&](FullScene &s) { run(s); });
    for (uint32_t event = 0; event <= 0x20; ++event) {
        for (const uint32_t object : {0u, 0x12345u}) {
            EachEditor(ctx, "event " + Hex(event) + " of " + Hex(object), [&](FullScene &s) {
                properties(s);
                Access::Events(*s.e).push_back({event, object, 0x9876});
                Access::Events(*s.e).push_back({1, 2, 3});
                run(s);
            });
        }
    }
    for (const uint32_t mode : {0u, 1u, 2u}) {
        for (const int missing : {0, 1, 2, 3, 4, 5}) {
            EachEditor(ctx, "mode " + Hex(mode) + " missing " + N(missing), [&](FullScene &s) {
                Access::Mode(*s.e) = mode;
                if (missing != 1) properties(s);
                if (missing == 2) s.e->mProperties.SetProperty("CASTreeId_Main", "65536");
                if (missing == 3) {
                    s.e->mProperties.SetProperty("CASRunObjGUID", "0");
                    s.e->mProperties.SetProperty("YACASRunObjGUID", "0");
                }
                s.hasRunner = missing != 4;
                s.hasTrees = missing != 5;
                s.treeAnswer = false;
                Access::Events(*s.e).push_back({Full::kSimDeleted, 0x77, 0});
                run(s);
            });
        }
    }
}

} // namespace simedit
