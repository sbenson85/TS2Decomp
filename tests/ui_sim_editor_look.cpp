// cTSUISimEditor's look of the edited Sim (src/ui/cTSUISimEditorLook.size.cpp): its tones, hair and clothes, and how they
// get onto its model on the lot (lane 261226zb). The world: tests/ui_sim_editor_full_fixture.h. Each function is entered past
// the test's own overrides, with the original's at its face; the functions of the editor that it calls are logged.
//
// Narrowings:
//  - 0x5e4102: the linked parts of a human's face are never null (0x5e4838 hands them on unchecked, the body part system
//    lists none), and a Sim with a model has its person (0x5e45e5).
//  - 0x5e85af: a category is 16 bits, as the outfit's masks are and as 0x5e85ce stores it. The original hands a longer one
//    on whole; ours keeps what mActiveCategory holds.
//  - 0x5e05ce, 0x5e704c, 0x5e6974 and the like: a Sim is edited (0x5e05fa reads it unchecked).
#include "ui_sim_editor_full_fixture.h"

#include "cas/BodyPartIds.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "sg/SGUtilities.h"
#include "sg/cILightingManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cLightSettings.h"
#include "simantics/ServiceRefVector.h"

#include <array>

namespace simedit {
namespace {

constexpr uint32_t kSim = 0x31;

bool __cdecl StandFindNode(const char *name, void *node, int32_t skipFlag, uint32_t iid, void **out);
void __cdecl StandUndoWord(void *node, uint32_t word) { Log("UndoSkinsWithWord(" + Tag(node) + "," + Hex(word) + ")"); }

// An overlay of the skin catalog.
struct OverlayThing : Thing {
    Thing base;
    Key family;
    uint32_t subtype, flags;
    OverlayThing(const std::string &name, uint32_t kind, uint32_t itsFlags)
        : Thing(name), base(name + ".base"), family(K(0x60 + kind, itsFlags, 2, 3)), subtype(kind), flags(itsFlags)
    {
        using Overlay = nTSCASCore::cITSTextureOverlayEntry;
        Answer(&Overlay::GetSkinEntryBase, [this] { return U(base.get()); });
        Answer(&Overlay::GetSubtype, [this] { return subtype; });
        Answer(&Overlay::GetFamily, [this] { return U(&family); });
        base.Answer(&nTSCASCore::cITSSkinEntryBase::GetFlags, [this] { return flags; });
    }
};

struct LookScene : FullScene {
    Thing skeleton{"skeleton"}, faceShape{"faceShape"}, linkedA{"linkedA"}, linkedB{"linkedB"}, catalog{"catalog"},
        scene{"scene"}, lighting{"lighting"}, lightSettings{"lightSettings"};
    OverlayThing overlays[3]{{"overlay0", 2, 0}, {"overlay1", 1, 1}, {"overlay2", 1, 2}};
    nTSCASCore::IdVector partIds;
    bool hasSkeleton = true, hasParts = true, hasLinked = true, showsFace = true, hasTone = true, queries = true;
    uint32_t overlayCount = 3;
    cRZString toneText;
    std::map<uint32_t, std::array<cRZString, 2>> childGenes; // by gene

    LookScene(difftest::Context &context, int whichSide, bool directRoute) : FullScene(context, whichSide, directRoute)
    {
        for (Thing *thing : std::initializer_list<Thing *>{&skeleton, &faceShape, &linkedA, &linkedB, &catalog, &scene, &lighting,
                                                           &lightSettings, &overlays[0], &overlays[0].base, &overlays[1],
                                                           &overlays[1].base, &overlays[2], &overlays[2].base})
            Know(*thing);
        cells.Set(0x10faf74, catalog.get()); // the skin catalog's cache
        cells.Set(0x10cc458, scene.get());   // GetCachedStateService, which ours asks
        cells.Set(0x10cc29c, scene.get());   // GetCachedSgSystem, another cache of the same service, which 0x5e4b81 asks
        scene.Answer(&nTSSG::cITSSGSystem::GetLightingManager, [this] { return U(lighting.get()); });
        lighting.Answer(&nTSSG::cILightingManager::LightSettings, [this] { return U(lightSettings.get()); });
        lightSettings.Says(&nTSSG::cILightSettings::Apply, "Apply", "p");
        SetBodyParts();
        SetCatalogs();
        toneText.AddRef(); // the scene's own
        newDNA.On(&nTSGenetics::cITSSimDNA::GetGene, [this](const uint32_t *a) {
            Log("newDNA.GetGene(" + Hex(a[1]) + ")");
            auto *const pair = static_cast<cIGZString **>(reinterpret_cast<void *>(uintptr_t(a[0])));
            for (int i = 0; i < 2; ++i) {
                cRZString &text = ChildGene(a[1], i);
                text.AddRef();
                pair[i] = &text;
            }
            return a[0];
        });
        for (const uint32_t id : {0u, 1u, 7u, 0xbu}) partIds.push_back(id);
    }

    // One of the two alleles of the child: by default a key that names its gene and place.
    cRZString &ChildGene(uint32_t gene, int place)
    {
        difftest::NotCounted notCounted;
        const auto [found, isNew] = childGenes.try_emplace(gene);
        if (isNew)
            for (int i = 0; i < 2; ++i) {
                char text[40];
                std::snprintf(text, sizeof text, "%08x-0001-0002-0003-000400050006", 0x10 + gene * 2 + i);
                found->second[i].FromChar(text);
                found->second[i].AddRef(); // the scene's own
            }
        return found->second[place];
    }
    void SetChildGene(uint32_t gene, int place, const char *text)
    {
        difftest::NotCounted notCounted;
        ChildGene(gene, place).FromChar(text);
    }
    void SetBodyParts()
    {
        using Body = nTSCASCore::cITSCASBodyPartSystem;
        body.On(&Body::GetPart, [this](const uint32_t *a) {
            Log(body.Text("GetPart", "xxx", a));
            return hasParts && a[2] != 7 ? U(faceShape.get()) : 0u;
        });
        body.OnWide<53>(&Body::CollectLinkedParts, [this](const uint32_t *a) {
            Log("body.CollectLinkedParts(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[5]) + ")");
            if (!hasLinked) return 1u;
            auto &objects = *reinterpret_cast<ServiceRefVector *>(uintptr_t(a[3]));
            auto &categories = *reinterpret_cast<nTSCASCore::IdVector *>(uintptr_t(a[4]));
            for (const auto &[thing, category] : {std::pair{&linkedA, 1u}, {&linkedB, 6u}, {&linkedA, 0x21u}}) {
                objects.PushBack(thing->get());
                categories.push_back(category);
            }
            return 1u;
        });
        body.Answer(&Body::GetIds, [this] { return U(&partIds); });
    }
    void SetCatalogs()
    {
        using CAS = nTSCASCore::cITSCASSystem;
        cas.On(&CAS::ShowFace, [this](const uint32_t *a) { return Log(cas.Text("ShowFace", "pb", a)), Al(showsFace); });
        catalog.OnWide<25>(&nTSCASCore::cITSSkinCatalog::FindType4, [this](const uint32_t *a) {
            Log("catalog.FindType4(" + Low(a[1]) + "," + Low(a[2]) + "," + Low(a[3]) + "," +
                KeyText(reinterpret_cast<void *>(uintptr_t(a[4]))) + "," + KeyText(reinterpret_cast<void *>(uintptr_t(a[5]))) +
                "," + Tag(a[6]) + "," + Hex(a[7] & 0xffff) + "," + Hex(a[8] & 0xffff) + ")");
            auto &out = *reinterpret_cast<nTSCASCore::SkinPtrVector *>(uintptr_t(a[0]));
            for (uint32_t i = 0; i < overlayCount; ++i) out.push_back(overlays[i].As<nTSCASCore::cITSSkinEntryBase>());
            return 1u;
        });
        genetics.On(&nTSGenetics::cITSGeneticsManager::GetExpressedHairTone, [this](const uint32_t *a) {
            Log("genetics.GetExpressedHairTone(" + Low(a[0]) + "," + Tag(a[1]) + ")");
            if (!hasTone) return Al(false);
            toneText.FromChar("00000003-0000-0000-0000-000000000000");
            toneText.AddRef();
            Out(a[2], static_cast<cIGZString *>(&toneText));
            return Al(true);
        });
    }
    void EditNobody() { e->edited = Access::SelectedSim(*e) = 0; }
    // The Sim that is edited, with its model.
    SimEditorData &Edit(uint32_t age = kEditorAdult, uint32_t gender = 0, uint32_t species = kEditorHuman)
    {
        SimEditorData &sim = AddSim(kSim, age, gender, 1u << (species ? species - 1 : 0));
        e->SpeciesIs(species);
        HoldModel(sim, model);
        Access::SelectedSim(*e) = kSim; // some of the original's functions look it up themselves
        ClearLog();
        return sim;
    }
};

bool __cdecl StandFindNode(const char *name, void *node, int32_t skipFlag, uint32_t iid, void **out)
{
    Log(std::string("FindNodeOfKindByName(") + name + "," + Tag(node) + "," + N(skipFlag) + "," + Hex(iid) + ")");
    auto &scene = static_cast<LookScene &>(*gFull);
    if (!scene.hasSkeleton) return false;
    scene.skeleton.HandOut(U(out));
    return true;
}

struct LookStands : FullStands {
    shape::StandIn findNode{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindNode};
    shape::StandIn undoWord{0xaea4b0, &nGZSceneGraph::UndoSkinsWithWord, &StandUndoWord};
};

void EachLook(difftest::Context &ctx, const std::string &what, const std::function<void(LookScene &)> &body)
{
    const auto whole = [&body](LookScene &s) {
        s.Counted([&] {
            body(s);
            s.Dump("end");
        });
    };
    Both<LookScene>(ctx, what, whole, true);
}

const Key kTone = K(0x77, 1, 2, 3), kNoTone = K(0);
constexpr const char *kZeroKey = "00000000-0000-0000-0000-000000000000";

} // namespace

// ---- the model on the lot ----

DIFF_TEST(SimEditorLook_Refresh, 0x5e9299) // with 0x5e6514
{
    LookStands stands;
    for (const uint32_t rebuild : {0u, 1u, 0x100u})
        for (const uint32_t repaint : {0u, 1u})
            EachLook(ctx, "refresh " + N(rebuild) + N(repaint), [&](LookScene &s) {
                s.Edit();
                s.Slot(0x5e9299, [](Full &e, uint32_t a, uint32_t b) { e.Full::Refresh(uint8_t(a) != 0, uint8_t(b) != 0); }, rebuild,
                       repaint);
                Access::WornParts(*s.e) = 4;
                s.Slot(0x5e6514, [](Full &e) { e.Full::ClearChanged(); });
            });
}

DIFF_TEST(SimEditorLook_DressModel, 0x5e4102)
{
    LookStands stands;
    const auto dress = [](LookScene &s) { s.Slot(0x5e4102, [](Full &e) { e.Full::DressModel(); }); };
    const auto run = [&](const std::string &what, int32_t changes, uint32_t worn, uint32_t species, uint32_t age,
                         const std::function<void(LookScene &)> &prepare = {}) {
        EachLook(ctx, what + " changes " + Hex(uint32_t(changes)) + " worn " + Hex(worn) + " species " + Hex(species) + " age " +
                          Hex(age),
                 [&](LookScene &s) {
                     SimEditorData &sim = s.Edit(age, 1, species);
                     for (int32_t field = 0; field < 0xd0; ++field) s.Of(kSim).SetAttribute(field, uint32_t(field * 5 + 1));
                     sim.mGender = 1;
                     Access::ShowsFamily(*s.e) = false;
                     Access::WornParts(*s.e) = uint16_t(worn);
                     Access::ActiveCategory(*s.e) = 0x20;
                     s.e->SetChangesTo(changes);
                     if (prepare) prepare(s);
                     ClearLog();
                     dress(s);
                 });
    };
    // Every change alone, some together, and all of them.
    for (int32_t bit = 0; bit < 13; ++bit)
        for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorCat)}) run("one", 1 << bit, 4, species, kEditorAdult);
    for (const int32_t changes : {0, 0x480, 0x28, 0x29, 0x228, 0x6, -1})
        for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorLargeDog)})
            run("some", changes, 0xffff, species, kEditorAdult);
    for (const uint32_t worn : {4u, 8u, 0x10u, 0x1cu, 0xffffu}) run("worn", 0x200, worn, kEditorHuman, kEditorAdult);
    for (uint32_t age = 0; age < 6; ++age)
        for (uint32_t species = 0; species < 4; ++species) run("age", 1, 4, species, age);

    using Case = std::function<void(LookScene &)>;
    const std::pair<const char *, Case> cases[] = {
        {"no Sim", [](LookScene &s) { s.EditNobody(); }},
        {"the family's view", [](LookScene &s) { Access::ShowsFamily(*s.e) = true; }},
        {"no model", [](LookScene &s) {
             void *none = nullptr;
             std::memcpy(static_cast<void *>(&Access::Sims(*s.e)[kSim].mModel), &none, sizeof none);
             --s.model.net;
         }},
        {"neither person nor model", [](LookScene &s) {
             SimEditorData &sim = Access::Sims(*s.e)[kSim];
             void *none = nullptr;
             std::memcpy(static_cast<void *>(&sim.mModel), &none, sizeof none);
             --s.model.net;
             sim.mPerson = nullptr;
         }},
        {"no skeleton", [](LookScene &s) { s.hasSkeleton = false; }},
        {"no part", [](LookScene &s) { s.hasParts = false; }},
        {"nothing linked", [](LookScene &s) { s.hasLinked = false; }},
        {"keeps no skins", [](LookScene &s) { s.Of(kSim).outfit.keepsSkins = false; }},
        {"an everyday category", [](LookScene &s) { Access::ActiveCategory(*s.e) = 1; }},
    };
    for (const auto &[what, prepare] : cases)
        for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorSmallDog)}) run(what, 0x19, 4, species, kEditorAdult, prepare);
}

// ---- a whole outfit ----

DIFF_TEST(SimEditorLook_MergeOutfit, 0x5e35f9)
{
    LookStands stands;
    const auto merge = [](LookScene &s, Outfit *outfit) {
        s.Slot(0x5e35f9, [](Full &e, Outfit *merged) { e.Full::MergeOutfit(merged); }, outfit);
    };
    const auto run = [&](const std::string &what, uint32_t age, uint32_t aspects, const std::function<void(LookScene &)> &prepare) {
        EachLook(ctx, what + " age " + Hex(age) + " aspects " + Hex(aspects), [&](LookScene &s) {
            s.Edit(age);
            s.stored.validParts = aspects;
            prepare(s);
            merge(s, s.stored.As<Outfit>());
        });
    };
    const auto withHair = [](LookScene &s) {
        for (const uint32_t category : {1u, 8u, 0x10u, 0x80u}) s.stored.Wear(1, category, 1);
        s.stored.Wear(1, 0x40, 0);
        s.stored.Wear(1, 1u << nTSCASCore::kOutfitCategoryCount, 1); // past the last category
    };
    run("everything", kEditorAdult, 0x7ff, withHair);
    for (int bit = 0; bit < 11; ++bit) run("an aspect", kEditorAdult, 1u << bit, withHair);
    run("no hair", kEditorTeen, 0x7ff, [](LookScene &) {});
    run("no everyday hair", kEditorTeen, 0x7ff, [](LookScene &s) { s.stored.Wear(1, 0x20, 1); });
    run("hair that is not there", kEditorAdult, 4, [&](LookScene &s) {
        withHair(s);
        s.skinLoads = false;
    });
    run("hair that does not fit", kEditorAdult, 4, [&](LookScene &s) {
        withHair(s);
        s.skinFits = false;
    });
    run("fat", kEditorAdult, 0x40, [](LookScene &s) { s.stored.fitness = 2; });
    run("no face", kEditorAdult, 8, [](LookScene &s) { s.showsFace = false; });
    // The Sim's own outfit for its age is what the tones come from.
    for (const uint32_t age : {uint32_t(kEditorAdult), uint32_t(kEditorElder)})
        for (int tones = 0; tones < 5; ++tones)
            EachLook(ctx, "tones " + N(tones) + " age " + Hex(age), [&](LookScene &s) {
                SimEditorData &sim = s.Edit(age);
                {
                    difftest::NotCounted notCounted;
                    sim.mOutfits[age][0] = s.stored.As<Outfit>();
                }
                s.stored.skinTone = tones == 1 ? kNoTone : tones == 2 ? s.Of(kSim).outfit.skinTone : K(0x99, 1, 2, 3);
                s.stored.eyeColor = tones == 1 ? kNoTone : K(0x9a, 1, 2, 3);
                s.stored.hairTone = tones == 1 ? kNoTone : tones == 3 ? K(5) : K(0x9b, 1, 2, 3);
                s.created.personDataId = 7;
                merge(s, s.stored.As<Outfit>());
            });
    EachLook(ctx, "none", [&](LookScene &s) {
        s.Edit();
        merge(s, nullptr);
    });
}

DIFF_TEST(SimEditorLook_SetChildDNA, 0x5e704c)
{
    LookStands stands;
    const auto run = [&](const std::string &what, const std::function<void(LookScene &)> &prepare, bool hasDNA = true) {
        EachLook(ctx, what, [&](LookScene &s) {
            s.Edit(kEditorToddler);
            prepare(s);
            s.Slot(0x5e704c, [](Full &e, nTSGenetics::cITSSimDNA *dna) { e.Full::SetChildDNA(dna); },
                   hasDNA ? s.newDNA.As<nTSGenetics::cITSSimDNA>() : nullptr);
        });
    };
    run("a child", [](LookScene &) {});
    run("no genes", [](LookScene &) {}, false);
    run("zero genes", [](LookScene &s) {
        for (uint32_t gene = 0; gene < 0x20; ++gene)
            for (int i = 0; i < 2; ++i) s.SetChildGene(gene, i, kZeroKey);
    });
    run("a zero second gene", [](LookScene &s) {
        for (uint32_t gene = 0; gene < 0x20; ++gene) s.SetChildGene(gene, 1, kZeroKey);
    });
    run("no overlay", [](LookScene &s) { s.overlayCount = 0; });
    run("one Sim's own", [](LookScene &s) { s.overlayCount = 2; });
}

// ---- tones ----

DIFF_TEST(SimEditorLook_HairTone, 0x5e7613) // with 0x5e067d and 0x5e05ce
{
    LookStands stands;
    for (const uint32_t gender : {0u, 1u})
        for (int kind = 0; kind < 5; ++kind)
            EachLook(ctx, "hair tone " + N(int32_t(gender)) + "/" + N(kind), [&](LookScene &s) {
                SimEditorData &sim = s.Edit(kEditorTeen, gender);
                for (const uint32_t category : {0u, 1u, 3u, 4u, 5u, 6u, 8u, 9u, 12u}) {
                    const Key hair = K(0x500 + category, 1, 2, 3);
                    if (kind != 1) sim.SetHairKey(category, &hair, SimEditorData::kHairOfOwnGender);
                }
                ClearLog();
                if (kind == 2) s.e->shownHairTone = kTone;
                if (kind == 3) sim.mDNA = nullptr;
                if (kind == 4) s.hasTone = false;
                const Key tone = kTone;
                s.Slot(0x5e7613, [](Full &e, const Key *t) { e.Full::SetHairTone(t); }, &tone);
                Log(KeyText(s.Slot<const Key *>(0x5e067d, [](Full &e) { return e.Full::GetHairTone(); })));
                Log(KeyText(s.Slot<const Key *>(0x5e05ce, [](Full &e) { return e.Full::GetShownHairTone(); })));
            });
}

DIFF_TEST(SimEditorLook_SetSkinTone, 0x5e7aec)
{
    LookStands stands;
    for (int kind = 0; kind < 4; ++kind)
        EachLook(ctx, "skin tone " + N(kind), [&](LookScene &s) {
            SimEditorData &sim = s.Edit();
            if (kind == 1) sim.mDNA = nullptr;
            const Key tone = kind == 2 ? s.Of(kSim).outfit.skinTone : kTone; // the one it has
            if (kind == 3) s.EditNobody();
            s.e->SetChangesTo(0);
            s.Slot(0x5e7aec, [](Full &e, const Key *t) { e.Full::SetSkinTone(t); }, &tone);
        });
}

// ---- hair and clothes ----

DIFF_TEST(SimEditorLook_ApplyHair, 0x5e7512) // with 0x5e77dc
{
    LookStands stands;
    for (const uint32_t gender : {0u, 1u})
        for (const uint32_t category : {0u, 5u, 12u, 0xffffffffu, 13u})
            EachLook(ctx, "hair " + Hex(category) + " gender " + N(int32_t(gender)), [&](LookScene &s) {
                SimEditorData &sim = s.Edit(kEditorAdult, gender);
                {
                    difftest::NotCounted notCounted;
                    sim.mOutfits[kEditorAdult][gender] = s.stored.As<Outfit>();
                }
                s.stored.Wear(1, 1, 1);
                s.stored.Wear(1, 0x20, 2);
                s.stored.Wear(1, 0x40, 0);
                s.stored.Wear(1, 0x1000, 1);
                s.Slot(0x5e7512, [](Full &e, const Key *k, uint32_t c) { e.Full::ApplyHair(k, c); }, &kTone, category);
                s.Slot(0x5e77dc, [](Full &e, Key k, uint32_t c, uint32_t l) { e.Full::ApplyOverlay(k, c, l); }, kTone, category,
                       gender + 4);
            });
}

DIFF_TEST(SimEditorLook_WearsPart, 0x5e210c)
{
    LookStands stands;
    for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorCat)})
        EachLook(ctx, "wears " + Hex(species), [&](LookScene &s) {
            SimEditorData &sim = s.Edit(kEditorAdult, 1, species);
            const auto ask = [&](const Key &key, uint32_t parts, uint32_t category) {
                Log(N(s.Slot<bool>(0x5e210c, [](Full &e, const Key *k, uint32_t p, uint32_t c) { return e.Full::WearsPart(*k, p, c); },
                                   &key, parts, category)));
            };
            ask(K(4, 2, 0, 0x100), 4, 2); // no outfit yet
            {
                difftest::NotCounted notCounted;
                sim.mOutfits[kEditorAdult][species == kEditorHuman ? 1 : 0] = s.stored.As<Outfit>();
            }
            s.stored.Wear(4, 2, 3);
            for (uint32_t i = 0; i < 4; ++i) ask(K(4, 2, i, 0x100 + i), 4, 2);
            ask(K(4, 2, 0, 0x101), 4, 2);
            ask(K(4, 2, 0, 0x100), 8, 2);
            ask(K(4, 2, 0, 0x100), 4, 1);
        });
}

DIFF_TEST(SimEditorLook_WearPart, 0x5e6974)
{
    LookStands stands;
    for (const uint32_t category : {1u, 0x800u, 0x400u, 0x1000u})
        for (const uint32_t parts : {4u, 8u, 0x10u, 0x20u})
            for (int kind = 0; kind < 5; ++kind)
                EachLook(ctx, "wear " + Hex(parts) + " in " + Hex(category) + " kind " + N(kind), [&](LookScene &s) {
                    SimEditorData &sim = s.Edit(kEditorAdult, 1);
                    {
                        difftest::NotCounted notCounted;
                        sim.mOutfits[kEditorAdult][1] = s.stored.As<Outfit>();
                        s.fragments.resize(kind == 2 ? 0 : 3);
                        if (kind != 2) {
                            // The first has no skin.
                            s.fragments[1].refs[nTSCASCore::CASItem::kRefBinSkin] = s.fittingSkin.As<cIGZUnknown>();
                            s.fragments[2].refs[nTSCASCore::CASItem::kRefBinSkin] = s.loadedSkin.As<cIGZUnknown>();
                        }
                    }
                    if (kind == 1) s.e->wears = true;
                    if (kind == 3) s.stored.Wear(4, category, 1), s.stored.Wear(8, category, 1), s.stored.Wear(0x10, category, 1);
                    s.Slot(0x5e6974, [](Full &e, const Key *k, uint32_t c, uint32_t p) { e.Full::WearPart(*k, c, p); }, &kTone, category,
                           parts);
                    difftest::NotCounted notCounted;
                    s.fragments.clear();
                });
}

DIFF_TEST(SimEditorLook_SetActiveCategory, 0x5e85af)
{
    LookStands stands;
    for (int kind = 0; kind < 4; ++kind)
        for (const uint32_t category : {1u, 0x20u, 0x1000u})
            EachLook(ctx, "category " + Hex(category) + " kind " + N(kind), [&](LookScene &s) {
                SimEditorData &sim = s.Edit(kEditorAdult, 1);
                {
                    difftest::NotCounted notCounted;
                    sim.mOutfits[kEditorAdult][1] = s.stored.As<Outfit>();
                }
                if (kind == 1) s.stored.meshOverlays = false;
                if (kind == 2) s.EditNobody();
                Access::ActiveCategory(*s.e) = kind == 3 ? 0x20 : 1;
                s.Slot(0x5e85af, [](Full &e, uint32_t c) { e.Full::SetActiveCategory(c); }, category);
            });
}

} // namespace simedit
