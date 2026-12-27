// Differential tests of what nTSSG::cPerson wears and how it ages (lane 261223zzf; src/sg/cPersonOutfit.cpp): every body
// of that file, on a whole person in a drawn world of fakes (tests/sg_person_fx.h says what is compared and what is not).
//
// The person's own virtuals the bodies call (ChangeOutfit, StartDynamics, ApplyMorphs, PrepareForAge, SaveOutfit,
// LoadModel, UpdateLayerTags, ...) are fakes and only logged; each has its own test here or in the sister files. The
// functions of the class that no table reaches (ReapplyOutfit, SetUpSkeleton, RegenerateOutfit, HasFaceSkins, MayBeSaved,
// BinCatalogRef) run for real under their callers, and are tested alone too. Stood in for on both sides, as
// they have their own tests: the scene graph's UndoAllSkins (0xaea5c0), UndoSkinsWithWord (0xaea4b0), ScaleSkeleton
// (0xae3cd0), ShapeRefOfNodeOrSubtree (0xaeba70), and cObject's SetupShadowAndLayers (0x263100).
//
// Narrowings: a sim object (0x28e4ea), a skeleton's queue (0x28ad34), a class object and so on that the game uses unchecked
// are always there where it does (each test says which); the skins' mesh has at least one shape when it is a shape node.
#include "sg_person_fx.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "sg/cPersonInternals.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

using namespace personfx;

namespace {

// ---- skins, meshes and shapes ----
constexpr unsigned kSkins = 5, kShapes = 3;
struct SkinWorld {
    Fake entries[kSkins], bases[kSkins], meshes[kSkins], shapeRefs[kSkins], shapes[kShapes], resources[kShapes];
    Key families[2];     // the one asked for and another
    Key entryKey[kSkins]; // the key of each entry's base
    const void *shapeList[kShapes];
    unsigned found, shapeCount;
    bool hasSkin[kSkins], hasMesh[kSkins], hasShapeRef[kSkins];
    const char *materials[kShapes];
    Key listed[4]; // the package's keys (GetResourceKeyList)
    unsigned listedCount;
    uint32_t ages[4];
    Fake skins[4];
    bool hasListed[4];
};
SkinWorld gs;

uint32_t SkinIndex(const Fake &fake, const Fake *first) { return uint32_t(&fake - first); }

uint32_t FindSkins(Fake &, const uint32_t *a)
{
    // (the questions are not compared; what is asked for here is)
    Note("skins of", {a[1] & 0xff, a[2] & 0xff, Ptr(a[3]), Ptr(a[4]), a[5] & 0xff, a[6], a[7] & 0xffff, a[8]});
    auto *const out = reinterpret_cast<nTSCASCore::SkinPtrVector *>(uintptr_t(a[0]));
    for (unsigned i = 0; i < gs.found; ++i) out->push_back(&gs.entries[i]);
    return 0;
}
uint32_t EntryKey(Fake &self, const uint32_t *a)
{
    *reinterpret_cast<Key *>(uintptr_t(a[0])) = gs.entryKey[SkinIndex(self, gs.bases)];
    return a[0];
}
// A skin's mesh is named by the skin's number.
uint32_t MeshKey(Fake &self, const uint32_t *a)
{
    *reinterpret_cast<Key *>(uintptr_t(a[0])) = {0x5ce7, SkinIndex(self, gs.entries), 0, 0};
    return a[0];
}
uint32_t Shapes(Fake &, const uint32_t *a)
{
    auto *const range = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    range[0] = range[1] = P(gs.shapeList);
    range[2] = P(gs.shapeList + gs.shapeCount);
    return a[0];
}
uint32_t MaterialOf(Fake &self, const uint32_t *a)
{
    const char *const subset = reinterpret_cast<const char *>(uintptr_t(a[0]));
    return std::strcmp(subset, "face") == 0 ? P(gs.materials[SkinIndex(self, gs.shapes)]) : P("not the face");
}
uint32_t SkinResources(const uint32_t *a)
{
    const Key key = KeyAt(a[0]);
    if (a[1] == nTSCASCore::cITSSkinEntryBase::kInterfaceId) { // a listed face skin
        for (unsigned i = 0; i < gs.listedCount; ++i)
            if (std::memcmp(&key, &gs.listed[i], sizeof key) == 0) return gs.hasListed[i] ? Give(a[2], gs.skins[i]) : 0;
        return 0;
    }
    if (a[1] == 0xe519c92c) { // the mesh of a skin
        const unsigned skin = key.group;
        return skin < kSkins && gs.hasMesh[skin] ? Give(a[2], gs.meshes[skin]) : 0;
    }
    for (unsigned i = 0; i < 4; ++i)
        if (std::memcmp(&key, &gw.keys[i], sizeof key) == 0) return gs.hasSkin[i] ? Give(a[2], gs.entries[i]) : 0;
    Note("unknown skin", key.group);
    return 0;
}
uint32_t KeyList(Fake &, const uint32_t *a)
{
    auto *const filter = reinterpret_cast<cIGZPersistResourceKeyFilter *>(uintptr_t(a[1]));
    uint32_t count = 0;
    for (unsigned i = 0; i < gs.listedCount; ++i)
        if (filter->IsKeyIncluded(&gs.listed[i].type)) {
            Note("face skin", i);
            ++count;
        }
    return count;
}

void __cdecl StandUndoAllSkins(void *node) { Note("UndoAllSkins", Ptr(node)); }
void __cdecl StandUndoSkinsWithWord(void *node, uint32_t word) { Note("UndoSkinsWithWord", {Ptr(node), word}); }
bool __cdecl StandScaleSkeleton(void *skeleton, float scale, uint32_t skipModel)
{
    Note("ScaleSkeleton", {Ptr(skeleton), std::bit_cast<uint32_t>(scale), skipModel});
    return true;
}
void *__cdecl StandShapeRef(void *node)
{
    Note("ShapeRefOfNodeOrSubtree", Ptr(node));
    for (unsigned i = 0; i < kSkins; ++i)
        if (node == &gs.meshes[i]) return gs.hasShapeRef[i] ? &gs.shapeRefs[i] : nullptr;
    return nullptr;
}
void __fastcall StandSetupShadow(void *object, void *, uint32_t wasUnloaded)
{
    Note("cObject::SetupShadowAndLayers", {Ptr(object), wasUnloaded & 0xff});
}
// (its own test: tests/sg_person_scene.cpp; here only that it is called)
void __fastcall StandAddCensorBoxes(void *person) { Note("AddCensorBoxes", {Ptr(person)}); }

struct Stands {
    Services services;
    shape::StandIn censor{0x290380, shape::MemberCode(&cPerson::AddCensorBoxes), &StandAddCensorBoxes};
    shape::StandIn undoAll{0xaea5c0, &nGZSceneGraph::UndoAllSkins, &StandUndoAllSkins};
    shape::StandIn undoWord{0xaea4b0, &nGZSceneGraph::UndoSkinsWithWord, &StandUndoSkinsWithWord};
    shape::StandIn scale{0xae3cd0, &nGZSceneGraph::ScaleSkeleton, &StandScaleSkeleton};
    shape::StandIn shapeRef{0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShapeRef};
    BaseStandIn setupShadow{0x263100, kPrimary0, 5, &StandSetupShadow};
};

void DrawSkins(Rng &rng)
{
    SkinWorld &s = gs;
    s.families[0] = DrawKey(rng, 0);
    s.families[1] = DrawKey(rng, 0);
    s.found = rng() % (kSkins + 1);
    s.shapeCount = 1 + rng() % kShapes;
    static constexpr uint32_t kCategories[] = {1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 3, 0xffff, 0};
    for (unsigned i = 0; i < kSkins; ++i) {
        s.entries[i].Reset<kSkinEntry>(100 + i);
        s.bases[i].Reset<kSkinBase>(110 + i);
        s.meshes[i].Reset<kNode>(120 + i);
        s.shapeRefs[i].Reset<kShapeRef>(130 + i);
        s.entryKey[i] = DrawKey(rng, 0xebcf3e27);
        s.entries[i].Returns(3, &s.bases[i]);
        s.entries[i].Returns(4, &s.families[Often(rng) ? 0 : 1]);
        s.entries[i].Returns(7, Half(rng, Pick(rng, kCategories)));
        s.entries[i].On(10, &MeshKey);
        s.bases[i].On(3, &EntryKey);
        s.shapeRefs[i].On(93, &Shapes);
        s.hasSkin[i] = Often(rng);
        s.hasMesh[i] = Often(rng);
        s.hasShapeRef[i] = Often(rng);
    }
    static const char *const kMaterials[] = {nullptr, "", "sim-face-material-of-its-own", "face_std"};
    for (unsigned i = 0; i < kShapes; ++i) {
        s.shapes[i].Reset<kShape>(140 + i);
        s.resources[i].Reset<kSgResource>(150 + i);
        s.shapes[i].Returns(33, &s.resources[i]);
        s.shapes[i].On(53, &MaterialOf);
        s.shapes[i].AddFace(nGZSceneGraph::cIShape::kIid, s.shapes[i]);
        s.materials[i] = Pick(rng, kMaterials);
        s.shapeList[i] = &s.shapes[i];
    }
    s.listedCount = rng() % 5;
    static constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x40};
    for (unsigned i = 0; i < 4; ++i) {
        s.listed[i] = DrawKey(rng, Often(rng) ? 0xebcf3e27 : 0x4c697e5a);
        s.skins[i].Reset<kSkinBase>(160 + i);
        s.skins[i].Returns(19, Pick(rng, kAges));
        s.hasListed[i] = Mostly(rng);
    }
    drawfx::AddRange(&s.families, sizeof s.families, 0x7a200000);
    gw.skinCatalog.On(11, &FindSkins);
    gw.segment.On(19, &KeyList);
    gw.moreResources = &SkinResources;
}

void Nothing(Rng &) {}
bool IsAnAge(uint32_t code) { return code <= 4 || code == 0xd || code == 0xe; }

} // namespace

// The person data's outfit put on (the person is there: the game asks it unchecked).
DIFF_TEST(SG_Person_ReapplyOutfit, 0x28e4a0)
{
    Stands stands;
    const Body body{0x28e4a0, &cPersonAdapters::ReapplyOutfit, kPrimary0, kNoSlot};
    Check(ctx, "ReapplyOutfit", 400,
          [](Rng &rng) {
              gw.hasPerson = true;
              if (Coin(rng)) gw.data[0x77] = gw.data[0x78] = 0;
          },
          [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_PreloadOutfit, 0x28dee0)
{
    Stands stands;
    const Body body{0x28dee0, &cPersonAdapters::PreloadOutfit, kPerson0, 7};
    Check(ctx, "PreloadOutfit", 300, &Nothing, [&](Rng &rng) { body(rng() % 12); });
}

DIFF_TEST(SG_Person_DropKeptSkins, 0x28b950)
{
    Stands stands;
    const Body body{0x28b950, &cPersonAdapters::DropKeptSkins, kPerson0, 5};
    Check(ctx, "DropKeptSkins", 200, &Nothing, [&](Rng &) { body(); });
}

// (The person is there, and the first copy's class object: both used unchecked.)
DIFF_TEST(SG_Person_ChangeOutfit, 0x28b160)
{
    Stands stands;
    const Body body{0x28b160, &cPersonAdapters::ChangeOutfit, kPerson0, 8};
    Check(ctx, "ChangeOutfit", 6000, [](Rng &) { gw.hasPerson = true; },
          [&](Rng &rng) {
              static constexpr uint32_t kSpecials[] = {0, 1, 0x7fff, 0x8000, 0x12345678, 0x51bfb2cd, 0xffffffff, 0x42};
              static constexpr int16_t kParts[] = {0, 0, -1, 1, 2, 4, 0x18, 0x21};
              const uint32_t index = rng() % 12;
              const bool useSpecial = Often(rng);
              const uint32_t special = Pick(rng, kSpecials);
              const int16_t parts = Pick(rng, kParts);
              body(index, useSpecial, special, parts, Coin(rng));
          });
}

DIFF_TEST(SG_Person_WearOverrideHair, 0x28ee10)
{
    Stands stands;
    const Body body{0x28ee10, &cPersonAdapters::WearOverrideHair, kPerson0, 0};
    Check(ctx, "WearOverrideHair", 3000,
          [](Rng &rng) {
              gw.hasPerson = true;
              DrawSkins(rng);
          },
          [&](Rng &) { body(&gs.families[0]); });
}

DIFF_TEST(SG_Person_ClearOverrideHair, 0x28e230)
{
    Stands stands;
    const Body body{0x28e230, &cPersonAdapters::ClearOverrideHair, kPerson0, 1};
    Check(ctx, "ClearOverrideHair", 1000, [](Rng &) { gw.hasPerson = true; }, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_UpdateFitness, 0x290cb0)
{
    Stands stands;
    const Body body{0x290cb0, &cPersonAdapters::UpdateFitness, kPerson0, 2};
    Check(ctx, "UpdateFitness", 2000,
          [](Rng &rng) {
              static constexpr uint16_t kBodyShapes[] = {0, 1, 0x10, 0x11, 0x20, 0xffff};
              gw.data[0x51] = Pick(rng, kBodyShapes);
          },
          [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_ToggleFaceOverlay, 0x28e720)
{
    Stands stands;
    const Body body{0x28e720, &cPersonAdapters::ToggleFaceOverlay, kPerson0, 3};
    Check(ctx, "ToggleFaceOverlay", 6000,
          [](Rng &rng) {
              gw.hasPerson = true;
              gw.hasCharacter = Mostly(rng);
              DrawSkins(rng);
              for (bool &has : gs.hasSkin) has = Mostly(rng);
              for (bool &has : gs.hasMesh) has = Mostly(rng);
              if (Often(rng)) gw.sim.Returns(21, 1u); // a human
              gw.bodyParts.Returns(40, rng() % 3 ? rng() % 2 : 2u);
              gw.bodyParts.Returns(25, Byte(rng, Often(rng)));
              gw.bodyParts.Returns(52, &gs.shapes[0]);
              gw.bodyParts.Returns(26, Often(rng) ? "a new skin material" : nullptr);
          },
          [&](Rng &rng) { body(&gs.families[0], Coin(rng)); });
}

DIFF_TEST(SG_Person_SaveOutfit, 0x28b9a0)
{
    Stands stands;
    const Body body{0x28b9a0, &cPersonAdapters::SaveOutfit, kPerson0, 4};
    Check(ctx, "SaveOutfit", 2000,
          [](Rng &rng) {
              gw.hasPerson = true;
              gw.hasStored = Coin(rng);
          },
          [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_RegenerateOutfit, 0x290ab0)
{
    Stands stands;
    const Body body{0x290ab0, &cPersonAdapters::RegenerateOutfit, kPrimary0, kNoSlot};
    Check(ctx, "RegenerateOutfit", 1000,
          [](Rng &rng) {
              gw.hasCharacter = true;
              // A service that is not there: the cell empty, and the framework without it.
              const unsigned missing = rng() % 8;
              if (missing < 3)
                  *GameAddress<uint32_t>(missing == 0 ? kCasCell : missing == 1 ? kPersistCell : kBodyPartsCell) = 0;
              if (missing < 3)
                  gw.framework.On(5, [](Fake &, const uint32_t *) { return 0u; });
          },
          [&](Rng &) { Note("result", body()); });
}

DIFF_TEST(SG_Person_PrepareForAge, 0x28bb20)
{
    Stands stands;
    const Body body{0x28bb20, &cPersonAdapters::PrepareForAge, kPerson0, 6};
    Check(ctx, "PrepareForAge", 4000, [](Rng &rng) { gw.hasFileRef = Mostly(rng); }, [&](Rng &rng) {
        static constexpr int32_t kAges[] = {-1, 0, 1, 2, 3, 4, 0xf, 0x10, 0x12, 0x13, 0x32, 0x33, 0x34, 100, -2};
        body(Pick(rng, kAges));
    });
}

// The held objects are put down and taken up, the person data changed, the body made again; whoever answers
// PrepareForAge may have prepared an outfit or not.
DIFF_TEST(SG_Person_ChangeAge, 0x28fd40)
{
    Stands stands;
    const Body body{0x28fd40, &cPersonAdapters::ChangeAge, kPrimary0, kNoSlot};
    Check(ctx, "ChangeAge", 6000,
          [](Rng &rng) {
              DrawSkins(rng);
              gw.hasFileRef = Mostly(rng);
              gw.owner.Returns(66, rng() % 4);
              for (unsigned i = 0; i < 3; ++i) gw.held[i].value[0] = Often(rng);
              gw.owner.On(69, [](Fake &, const uint32_t *a) {
                  return a[0] < 3 && gw.held[a[0]].value[0] ? P(&gw.held[a[0]]) : 0u;
              });
              gw.node.On(78, [](Fake &, const uint32_t *) { // (LoadModel: what the new body starts from)
                  NotePerson();
                  return 1u;
              });
              if (Often(rng))
                  gw.face.On(6, [](Fake &, const uint32_t *) {
                      Person().mNextAgeOutfit = reinterpret_cast<nTSCASCore::cITSSimOutfitData *>(&gw.outfits[kMade]);
                      return 0u;
                  });
          },
          [&](Rng &rng) {
              uint32_t code = rng() % 0x11;
              if (Often(rng)) while (!IsAnAge(code)) code = rng() % 0x11;
              Note("result", body(code));
          });
}

DIFF_TEST(SG_Person_RunChangeAge, 0x28fd10)
{
    Stands stands;
    const Body body{0x28fd10, &cPersonAdapters::RunChangeAge, kPrimary0, kNoSlot};
    Check(ctx, "RunChangeAge", 500, &DrawSkins, [&](Rng &rng) {
        uint8_t operands[16];
        for (uint8_t &operand : operands) operand = uint8_t(rng());
        if (Often(rng)) operands[4] = uint8_t(rng() % 5);
        Note("result", uint32_t(body(nullptr, operands)));
    });
}

// The body: the finished outfit's model or the stored one's hung under the node, the skeleton set up, the clothes put on.
DIFF_TEST(SG_Person_SetupShadowAndLayers, 0x28d9a0)
{
    Stands stands;
    const Body body{0x28d9a0, &cPersonAdapters::SetupShadowAndLayers, kPrimary0, 5};
    Check(ctx, "SetupShadowAndLayers", 4000,
          [](Rng &rng) {
              gw.hasPerson = gw.hasCharacter = gw.hasFileRef = true;
              gw.hasQueue = true;
              *GameAddress<uint8_t>(0xff97e4) = Coin(rng); // the walk styles are still to be loaded
              gw.settings.On(9, [](Fake &, const uint32_t *a) {
                  sgfx::NoteText("setting", reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]))->c_str());
                  if (gw.hasSetting) reinterpret_cast<gz::AnyBoolean *>(uintptr_t(a[1]))->mValue = gw.setting;
                  return uint32_t(gw.hasSetting);
              });
          },
          [&](Rng &rng) {
              body(uint8_t(rng() % 2));
              Note("walk styles to load", *GameAddress<uint8_t>(0xff97e4));
          });
}

// The skeleton's setup alone (the queue is used unchecked).
DIFF_TEST(SG_Person_SetUpSkeleton, 0x28ace0)
{
    Stands stands;
    const Body body{0x28ace0, &cPersonAdapters::SetUpSkeleton, kPrimary0, kNoSlot};
    Check(ctx, "SetUpSkeleton", 500,
          [](Rng &rng) {
              gw.hasQueue = true;
              *GameAddress<uint8_t>(0xff97e4) = Coin(rng);
          },
          [&](Rng &rng) {
              body(uint8_t(rng() % 2), DrawFloat(rng));
              Note("walk styles to load", *GameAddress<uint8_t>(0xff97e4));
          });
}

// ---- the packages ----
DIFF_TEST(SG_Person_BinCatalogRef, 0x28a630)
{
    Stands stands;
    Check(ctx, "BinCatalogRef", 100,
          [](Rng &rng) {
              if (Coin(rng)) *GameAddress<uint32_t>(kFrameworkCell) = 0;
          },
          [&](Rng &) {
              using Fn = void **(__fastcall *)(void **);
              void *holder = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
              const Fn fn = gw.original ? gCtx->Original<Fn>(0x28a630) : &cPersonAdapters::MakeBinCatalogRef;
              Note("returns the holder", fn(&holder) == &holder);
              Note("holds", Ptr(holder));
          });
}

DIFF_TEST(SG_Person_MayBeSaved, 0x28b000)
{
    Stands stands;
    Check(ctx, "MayBeSaved", 1000, &Nothing, [&](Rng &rng) {
        using Fn = bool(__cdecl *)(nTSCASCore::cITSSimOutfitData *);
        const Fn fn = gw.original ? gCtx->Original<Fn>(0x28b000) : &nTSSG::person::MayBeSaved;
        auto *const outfit = reinterpret_cast<nTSCASCore::cITSSimOutfitData *>(&gw.outfits[kStored]);
        Note("may be saved", fn(Mostly(rng) ? outfit : nullptr));
    });
}

// The package's keys go through the filter of the function under test: the skins it asks for, and its answer to each.
DIFF_TEST(SG_Person_HasFaceSkins, 0x28cc00)
{
    Stands stands;
    Check(ctx, "HasFaceSkins", 1000, &DrawSkins, [&](Rng &rng) {
        using Fn = bool(__cdecl *)(const Key *, uint32_t);
        const Fn fn = gw.original ? gCtx->Original<Fn>(0x28cc00) : &nTSSG::person::HasFaceSkins;
        static constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x40};
        Note("has face skins", fn(&gw.keys[0], Pick(rng, kAges)));
    });
}

// The filter alone, on a block laid out as the game's: its slot 3 on a run of keys (the first face skin of the age ends it),
// then its deleting destructor with flags 0 and 1.
DIFF_TEST(SG_Person_FaceFilter, 0x28cf20)
{
    Stands stands;
    static_assert(sizeof(nTSSG::person::cFaceFilter) == 0x14);
    Check(ctx, "face filter", 1000, &DrawSkins, [&](Rng &rng) {
        using Filter = nTSSG::person::cFaceFilter;
        using Included = bool(__fastcall *)(Filter *, void *, const uint32_t *);
        using Delete = void *(__fastcall *)(Filter *, void *, uint32_t);
        static constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x40};
        auto *const filter = new Filter(Pick(rng, kAges));
        Included included = gCtx->Original<Included>(0x28cf20);
        Delete destroy = gCtx->Original<Delete>(0x28aba0);
        if (!gw.original) {
            included = &cPersonAdapters::FaceFilterIsKeyIncluded;
            destroy = &cPersonAdapters::FaceFilterDeletingDestructor;
            if (gw.throughTable) {
                included = reinterpret_cast<Included>(vtfaces::SlotOf(filter, 3));
                destroy = reinterpret_cast<Delete>(vtfaces::SlotOf(filter, 4));
            }
        }
        for (unsigned i = 0; i < gs.listedCount; ++i)
            Note("included", included(filter, nullptr, &gs.listed[i].type));
        if (Coin(rng)) {
            Note("returns the filter", destroy(filter, nullptr, 0) == filter);
            ::operator delete(filter);
            return;
        }
        shape::DeleteRecorder &deletes = stands.services.deletes;
        deletes.Begin();
        const bool same = destroy(filter, nullptr, 1) == filter;
        deletes.End();
        Note("returns the filter", same);
        Note("deleted once", deletes.Is(0, filter, 0x14));
        deletes.Release();
    });
}
